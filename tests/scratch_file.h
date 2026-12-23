#pragma once

#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#include <process.h>
#else
#include <unistd.h>
#endif

namespace labrador_tests
{
	// A little-endian DWORD written over `bytes` at `at`, for a test that
	// edits a real file's header in place or builds one from nothing.
	inline void put_u32_le(std::vector<unsigned char>& bytes, size_t at,
		uint32_t value)
	{
		REQUIRE(at + 4 <= bytes.size());
		for (size_t i = 0; i < 4; i++)
		{
			bytes[at + i] =
				static_cast<unsigned char>((value >> (8 * i)) & 0xFFu);
		}
	}

	// A process-unique identifier for every scratch file and folder.
	inline std::string next_scratch_prefix()
	{
		static const std::string run_tag = []()
		{
#if defined(_WIN32)
			const unsigned long pid = static_cast<unsigned long>(_getpid());
#else
			const unsigned long pid = static_cast<unsigned long>(getpid());
#endif
			const std::uint64_t stamp = static_cast<std::uint64_t>(
				std::chrono::steady_clock::now().time_since_epoch().count());
			return "labrador_" + std::to_string(pid) + "_" + std::to_string(stamp) + "_";
		}();
		static std::atomic<std::uint64_t> counter{ 0 };
		return run_tag + std::to_string(++counter) + "_";
	}

	// A file in the temporary directory, removed when the test leaves. The
	// readers under test take a path, so testing them means writing files.
	//
	// `name` ends the file's name, so a failure message reads as the case
	// that wrote it; a number before it gives every file in the run a name
	// of its own, so a leftover from a crashed run is never read as this
	// run's input.
	class ScratchFile
	{
	public:
		ScratchFile(const std::string& name, std::string_view contents)
		{
			this->write(name, contents.data(), contents.size());
		}

		ScratchFile(const std::string& name,
			const std::vector<unsigned char>& bytes)
		{
			this->write(name, reinterpret_cast<const char*>(bytes.data()),
				bytes.size());
		}

		~ScratchFile()
		{
			std::error_code ignored;
			std::filesystem::remove(this->native_path_, ignored);
		}

		ScratchFile(const ScratchFile&) = delete;
		ScratchFile& operator=(const ScratchFile&) = delete;

		const std::string& path() const { return this->path_; }
		const std::filesystem::path& native_path() const { return this->native_path_; }

	private:
		void write(const std::string& name, const char* data, size_t size)
		{
			this->native_path_ = std::filesystem::temp_directory_path() /
				(next_scratch_prefix() + name);
			const std::u8string utf8 = this->native_path_.u8string();
			this->path_.assign(reinterpret_cast<const char*>(utf8.data()), utf8.size());

			std::ofstream file(this->native_path_, std::ios::binary);
			if (!file.good())
			{
				std::error_code ignored;
				std::filesystem::remove(this->native_path_, ignored);
				FAIL("could not open scratch file: ", this->path_);
			}
			if (size != 0)
			{
				file.write(data, static_cast<std::streamsize>(size));
			}
			file.flush();
			if (!file.good())
			{
				file.close();
				std::error_code ignored;
				std::filesystem::remove(this->native_path_, ignored);
				FAIL("could not write scratch file: ", this->path_);
			}
		}

		std::filesystem::path native_path_;
		std::string path_;
	};

	// A folder in the temporary directory, removed with everything in it when
	// the test leaves - including by a failed REQUIRE - and named as
	// ScratchFile names a file, so a leftover from a crashed run is never
	// read as this run's content.
	class ScratchFolder
	{
	public:
		explicit ScratchFolder(const std::filesystem::path& name)
		{
			std::filesystem::path leaf(next_scratch_prefix());
			leaf += name;
			this->path_ = std::filesystem::temp_directory_path() / leaf;
			// A crashed run's folder of the same name is emptied first, so
			// none of its content is read as this run's.
			std::error_code ignored;
			std::filesystem::remove_all(this->path_, ignored);
			std::filesystem::create_directories(this->path_);
		}

		~ScratchFolder()
		{
			std::error_code ignored;
			std::filesystem::remove_all(this->path_, ignored);
		}

		ScratchFolder(const ScratchFolder&) = delete;
		ScratchFolder& operator=(const ScratchFolder&) = delete;

		const std::filesystem::path& path() const { return this->path_; }

	private:
		std::filesystem::path path_;
	};
}
