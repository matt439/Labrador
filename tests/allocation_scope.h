#pragma once

// Counts the Debug CRT's normal-block allocation attempts on one thread, for
// the warmed-frame tests that hold per-frame code to no heap allocation
// (docs/design/PHILOSOPHY.md, Performance), and can refuse one chosen attempt
// for the backends' allocation-failure regressions. ASan builds instead
// observe their intercepted allocator and refuse C++ new through the test
// executable's replacement operators. A requested raw-C refusal there marks
// a conflict: its post-allocation hook cannot refuse that call. Only a Debug build
// against the DLL CRT has the hook; elsewhere this header declares nothing,
// and the tests that use it compile out with it.
//
// Only the thread that opened the scope is counted: work a pool runs on
// other threads is not. It cannot observe every driver or system heap, and
// it says nothing about time.

#if defined(_MSC_VER) && defined(_DEBUG) && defined(_DLL)

#include <doctest/doctest.h>

#if defined(LABRADOR_ASAN)
#include "tests/asan_allocation.h"
#endif

#include <crtdbg.h>

#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <optional>
#include <stdexcept>
#include <vector>

namespace labrador_tests
{
	struct AllocationSample
	{
		size_t attempts = 0;
		size_t bytes = 0;
		bool hook_conflict = false;

		// Optional. Attempts of exactly `watched_bytes` are counted, and the
		// last one's 1-based ordinal among all attempts is kept, so a
		// successful run can locate one allocation in a repeatable sequence.
		size_t watched_bytes = 0;
		size_t watched_attempts = 0;
		size_t watched_attempt = 0;

		// Optional. The attempt with this 1-based ordinal is refused, so its
		// operator new throws std::bad_alloc; zero refuses nothing.
		size_t refused_attempt = 0;
		size_t refused = 0;
		size_t refused_bytes = 0;

		// Optional. Ignore requests smaller than `minimum_bytes` when counting
		// or refusing attempts.
		size_t minimum_bytes = 0;

		// Optional. Disarm after refusing once so reporting/unwinding never
		// encounters a second refusal inside the same scope.
		bool single_shot = false;

		// Optional. Suppress the Debug CRT warning dialog for the scope.
		bool suppress_warning_dialog = false;
	};

	inline thread_local AllocationSample* active_sample = nullptr;
	inline std::atomic_flag hook_owned = ATOMIC_FLAG_INIT;

	// Saves/restores `_CRT_WARN` dialog suppression when requested.
	class WarningModeGuard
	{
	public:
		explicit WarningModeGuard(AllocationSample& sample) : sample_(sample)
		{
			if (!sample.suppress_warning_dialog)
			{
				return;
			}
			const int expected = _CrtSetReportMode(_CRT_WARN, _CRTDBG_REPORT_MODE);
			if (expected < 0)
			{
				throw std::logic_error("Could not read the CRT warning mode");
			}
			this->warning_mode_ = expected & ~_CRTDBG_MODE_WNDW;
			this->previous_mode_ = _CrtSetReportMode(_CRT_WARN, this->warning_mode_);
			this->installed_ = true;
			if (this->previous_mode_ != expected)
			{
				throw std::logic_error("CRT warning mode changed concurrently");
			}
		}

		~WarningModeGuard() noexcept
		{
			if (!this->installed_)
			{
				return;
			}
			if (_CrtSetReportMode(_CRT_WARN, _CRTDBG_REPORT_MODE) == this->warning_mode_)
			{
				_CrtSetReportMode(_CRT_WARN, this->previous_mode_);
			}
			else
			{
				this->sample_.hook_conflict = true;
			}
		}

		WarningModeGuard(const WarningModeGuard&) = delete;
		WarningModeGuard& operator=(const WarningModeGuard&) = delete;

	private:
		AllocationSample& sample_;
		int previous_mode_ = 0;
		int warning_mode_ = 0;
		bool installed_ = false;
	};

#if !defined(LABRADOR_ASAN)
	inline std::atomic<_CRT_ALLOC_HOOK> previous_hook = nullptr;
	static_assert(std::atomic<_CRT_ALLOC_HOOK>::is_always_lock_free);

	inline int __cdecl observe_allocation(int operation, void* data, size_t bytes,
		int block_type, long request, const unsigned char* file, int line)
	{
		if (active_sample != nullptr && _BLOCK_TYPE(block_type) == _NORMAL_BLOCK &&
			(operation == _HOOK_ALLOC || operation == _HOOK_REALLOC) &&
			bytes >= active_sample->minimum_bytes)
		{
			AllocationSample& sample = *active_sample;
			++sample.attempts;
			sample.bytes += bytes;
			if (sample.watched_bytes != 0 && bytes == sample.watched_bytes)
			{
				++sample.watched_attempts;
				sample.watched_attempt = sample.attempts;
			}
			if (sample.attempts == sample.refused_attempt)
			{
				++sample.refused;
				sample.refused_bytes = bytes;
				if (sample.single_shot)
				{
					active_sample = nullptr;
				}
				return 0;
			}
		}
		const _CRT_ALLOC_HOOK previous = previous_hook.load(std::memory_order_relaxed);
		return previous == nullptr ? 1 : previous(operation, data, bytes,
			block_type, request, file, line);
	}

	// Counts into `sample` while it lives. The thread-local pointer limits
	// what is counted, not who owns the process-wide hook: these scopes
	// serialize their installations and keep any prior hook, which must
	// obey the CRT's rule against recursive heap operations. Other
	// instrumentation must not replace the hook concurrently.
	class AllocationScope
	{
	public:
		explicit AllocationScope(AllocationSample& sample) : sample_(sample)
		{
			if (hook_owned.test_and_set(std::memory_order_acquire))
			{
				throw std::logic_error("Allocation probes cannot overlap");
			}
			try
			{
				this->warning_guard_.emplace(sample);
				this->previous_ = _CrtGetAllocHook();
				if (this->previous_ == observe_allocation)
				{
					throw std::logic_error("Unexpected allocation probe hook");
				}
				previous_hook.store(this->previous_, std::memory_order_relaxed);
				const _CRT_ALLOC_HOOK replaced = _CrtSetAllocHook(observe_allocation);
				this->hook_installed_ = true;
				if (replaced != this->previous_)
				{
					if (_CrtGetAllocHook() == observe_allocation)
					{
						_CrtSetAllocHook(replaced);
						this->hook_installed_ = false;
					}
					throw std::logic_error("Allocation hook changed concurrently");
				}
				active_sample = &sample;
			}
			catch (...)
			{
				if (this->hook_installed_)
				{
					if (_CrtGetAllocHook() == observe_allocation)
					{
						_CrtSetAllocHook(this->previous_);
					}
					else
					{
						this->sample_.hook_conflict = true;
					}
				}
				this->warning_guard_.reset();
				hook_owned.clear(std::memory_order_release);
				throw;
			}
		}

		~AllocationScope()
		{
			active_sample = nullptr;
			if (_CrtGetAllocHook() == observe_allocation)
			{
				_CrtSetAllocHook(this->previous_);
			}
			else
			{
				this->sample_.hook_conflict = true;
			}
			this->warning_guard_.reset();
			hook_owned.clear(std::memory_order_release);
		}

		AllocationScope(const AllocationScope&) = delete;
		AllocationScope& operator=(const AllocationScope&) = delete;

	private:
		AllocationSample& sample_;
		_CRT_ALLOC_HOOK previous_ = nullptr;
		std::optional<WarningModeGuard> warning_guard_;
		bool hook_installed_ = false;
	};
#else
	inline bool observe_asan_new(size_t bytes) noexcept
	{
		if (active_sample == nullptr || bytes < active_sample->minimum_bytes)
		{
			return true;
		}
		AllocationSample& sample = *active_sample;
		++sample.attempts;
		sample.bytes += bytes;
		if (sample.watched_bytes != 0 && bytes == sample.watched_bytes)
		{
			++sample.watched_attempts;
			sample.watched_attempt = sample.attempts;
		}
		if (sample.attempts != sample.refused_attempt) return true;
		++sample.refused;
		sample.refused_bytes = bytes;
		if (sample.single_shot)
		{
			active_sample = nullptr;
		}
		return false;
	}

	inline void observe_asan_malloc(size_t bytes) noexcept
	{
		if (active_sample == nullptr)
		{
			return;
		}
		AllocationSample& sample = *active_sample;
		if (!observe_asan_new(bytes))
		{
			// Allocation already succeeded. Refusing a raw C allocation is
			// unsupported; flag it so the test cannot trust this failpoint.
			sample.hook_conflict = true;
		}
	}

	class AllocationScope
	{
	public:
		explicit AllocationScope(AllocationSample& sample) : sample_(sample)
		{
			if (hook_owned.test_and_set(std::memory_order_acquire))
			{
				throw std::logic_error("Allocation probes cannot overlap");
			}
			try
			{
				this->warning_guard_.emplace(sample);
				this->previous_ = asan_allocation_hooks();
				if (this->previous_ != AsanAllocationHooks{})
				{
					throw std::logic_error("Unexpected ASan allocation probe hook");
				}
				set_asan_allocation_hooks({ observe_asan_new, observe_asan_malloc });
				this->hook_installed_ = true;
				active_sample = &sample;
			}
			catch (...)
			{
				if (this->hook_installed_)
				{
					if (asan_allocation_hooks() == AsanAllocationHooks{ observe_asan_new, observe_asan_malloc })
					{
						set_asan_allocation_hooks(this->previous_);
					}
					else
					{
						this->sample_.hook_conflict = true;
					}
				}
				this->warning_guard_.reset();
				hook_owned.clear(std::memory_order_release);
				throw;
			}
		}

		~AllocationScope()
		{
			active_sample = nullptr;
			if (asan_allocation_hooks() == AsanAllocationHooks{ observe_asan_new, observe_asan_malloc })
			{
				set_asan_allocation_hooks(this->previous_);
			}
			else
			{
				this->sample_.hook_conflict = true;
			}
			this->warning_guard_.reset();
			hook_owned.clear(std::memory_order_release);
		}

		AllocationScope(const AllocationScope&) = delete;
		AllocationScope& operator=(const AllocationScope&) = delete;

	private:
		AllocationSample& sample_;
		AsanAllocationHooks previous_;
		std::optional<WarningModeGuard> warning_guard_;
		bool hook_installed_ = false;
	};
#endif

	// Runs `work` inside one scope and returns what it counted, after
	// requiring that the hook was this probe's alone and is restored.
	template <typename Work>
	AllocationSample count_allocations(Work&& work)
	{
		const _CRT_ALLOC_HOOK initial = _CrtGetAllocHook();
#if defined(LABRADOR_ASAN)
		const AsanAllocationHooks initial_asan = asan_allocation_hooks();
#endif
		AllocationSample sample;
		{
			AllocationScope scope(sample);
			work();
		}
		REQUIRE_FALSE(sample.hook_conflict);
		REQUIRE(_CrtGetAllocHook() == initial);
#if defined(LABRADOR_ASAN)
		REQUIRE(asan_allocation_hooks() == initial_asan);
#endif
		return sample;
	}

	// Proves the probe sees an allocation it should, and leaves the hook as
	// it found it, before a test trusts it to report zero.
	inline void require_allocation_scope_counts()
	{
		const _CRT_ALLOC_HOOK initial = _CrtGetAllocHook();
		AllocationSample calibration;
		size_t control_value = 0;
		{
			AllocationScope scope(calibration);
			const std::vector<size_t> control(32, 7);
			control_value = control[9];
		}
		REQUIRE_FALSE(calibration.hook_conflict);
		REQUIRE(_CrtGetAllocHook() == initial);
		REQUIRE(calibration.attempts > 0);
		REQUIRE(calibration.bytes >= 32 * sizeof(size_t));
		REQUIRE(control_value == 7);
#if defined(LABRADOR_ASAN)
		// A new-only probe could report a false zero for a frame using malloc.
		// Check the runtime's allocator hook independently of replacement new.
		AllocationSample raw_calibration;
		void* raw = nullptr;
		{
			AllocationScope scope(raw_calibration);
			raw = std::malloc(71);
		}
		std::free(raw);
		REQUIRE(raw != nullptr);
		REQUIRE_FALSE(raw_calibration.hook_conflict);
		REQUIRE(raw_calibration.attempts > 0);
		REQUIRE(raw_calibration.bytes >= 71);
#endif
	}
}

#endif
