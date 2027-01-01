#include "engine/assets/json.h"

#include "engine/core/file_path.h"
#include "engine/core/utf8.h"

#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace labrador
{
	struct JsonWriter::Impl
	{
		enum class Container
		{
			object,
			array,
		};

		using CompactWriter = rapidjson::Writer<rapidjson::StringBuffer>;
		using PrettyWriter = rapidjson::PrettyWriter<rapidjson::StringBuffer>;
		using WriterVariant = std::variant<std::monostate, CompactWriter, PrettyWriter>;

		explicit Impl(bool pretty_mode)
		{
			if (pretty_mode)
			{
				this->writer.emplace<PrettyWriter>(this->buffer);
			}
			else
			{
				this->writer.emplace<CompactWriter>(this->buffer);
			}
		}

		template <typename WriteOp>
		void dispatch_write(const char* caller, WriteOp&& op)
		{
			const bool ok = std::visit(
				[&op](auto& active_writer) -> bool
				{
					using Active = std::decay_t<decltype(active_writer)>;
					if constexpr (std::is_same_v<Active, std::monostate>)
					{
						return false;
					}
					else
					{
						return std::forward<WriteOp>(op)(active_writer);
					}
				},
				this->writer);
			if (!ok)
			{
				throw std::logic_error(
					std::string("JsonWriter::") + caller + " failed.");
			}
		}

		void check_value_slot(const char* caller) const
		{
			if (this->finished)
			{
				throw std::logic_error(std::string("JsonWriter::") + caller +
					" - writer has already finished.");
			}
			if (this->stack.empty())
			{
				if (this->root_written)
				{
					throw std::logic_error(std::string("JsonWriter::") + caller +
						" - document already has a root value.");
				}
				return;
			}
			if (this->stack.back() == Container::object && !this->has_key)
			{
				throw std::logic_error(std::string("JsonWriter::") + caller +
					" - expected key() before writing an object member value.");
			}
		}

		void commit_value_slot() noexcept
		{
			if (this->stack.empty())
			{
				this->root_written = true;
			}
			else if (this->stack.back() == Container::object)
			{
				this->has_key = false;
			}
		}

		void reserve_stack()
		{
			if (this->stack.size() < this->stack.capacity())
			{
				return;
			}
			const std::size_t current = this->stack.capacity();
			const std::size_t max_size = this->stack.max_size();
			if (current == max_size)
			{
				throw std::length_error(
					"JsonWriter nesting stack has reached maximum capacity.");
			}
			const std::size_t grown = current < 16 ? 16 :
				(current > max_size / 2 ? max_size : current * 2);
			this->stack.reserve(grown);
		}

		rapidjson::StringBuffer buffer;
		WriterVariant writer;
		std::vector<Container> stack;
		bool has_key = false;
		bool root_written = false;
		bool finished = false;
	};

	JsonWriter::JsonWriter(bool pretty) :
		impl_(std::make_unique<Impl>(pretty))
	{
	}

	JsonWriter::~JsonWriter() = default;
	JsonWriter::JsonWriter(JsonWriter&&) noexcept = default;
	JsonWriter& JsonWriter::operator=(JsonWriter&&) noexcept = default;

	namespace
	{
		template <typename ImplType>
		void require_writer_impl(const std::unique_ptr<ImplType>& impl,
			const char* caller)
		{
			if (!impl)
			{
				throw std::logic_error(
					std::string("JsonWriter::") + caller +
					" - writer has been moved from.");
			}
		}

		void require_valid_utf8(std::string_view text, const char* caller)
		{
			std::size_t index = 0;
			while (index < text.size())
			{
				const std::size_t start = index;
				const char32_t code_point = next_utf8_code_point(text, index);
				if (code_point == 0xFFFDu &&
					text.substr(start, index - start) != "\xEF\xBF\xBD")
				{
					throw std::invalid_argument(
						std::string("JsonWriter::") + caller +
						" - input is not valid UTF-8.");
				}
			}
		}
	}

	void JsonWriter::begin_object()
	{
		require_writer_impl(this->impl_, "begin_object");
		this->impl_->check_value_slot("begin_object");
		this->impl_->reserve_stack();
		this->impl_->dispatch_write("begin_object",
			[](auto& w) { return w.StartObject(); });
		this->impl_->commit_value_slot();
		this->impl_->stack.push_back(Impl::Container::object);
	}

	void JsonWriter::end_object()
	{
		require_writer_impl(this->impl_, "end_object");
		if (this->impl_->finished || this->impl_->stack.empty() ||
			this->impl_->stack.back() != Impl::Container::object ||
			this->impl_->has_key)
		{
			throw std::logic_error(
				"JsonWriter::end_object - no complete object is open.");
		}
		this->impl_->dispatch_write("end_object",
			[](auto& w) { return w.EndObject(); });
		this->impl_->stack.pop_back();
	}

	void JsonWriter::begin_array()
	{
		require_writer_impl(this->impl_, "begin_array");
		this->impl_->check_value_slot("begin_array");
		this->impl_->reserve_stack();
		this->impl_->dispatch_write("begin_array",
			[](auto& w) { return w.StartArray(); });
		this->impl_->commit_value_slot();
		this->impl_->stack.push_back(Impl::Container::array);
	}

	void JsonWriter::end_array()
	{
		require_writer_impl(this->impl_, "end_array");
		if (this->impl_->finished || this->impl_->stack.empty() ||
			this->impl_->stack.back() != Impl::Container::array)
		{
			throw std::logic_error(
				"JsonWriter::end_array - no array is open.");
		}
		this->impl_->dispatch_write("end_array",
			[](auto& w) { return w.EndArray(); });
		this->impl_->stack.pop_back();
	}

	void JsonWriter::key(std::string_view name)
	{
		require_writer_impl(this->impl_, "key");
		if (this->impl_->finished || this->impl_->stack.empty() ||
			this->impl_->stack.back() != Impl::Container::object ||
			this->impl_->has_key)
		{
			throw std::logic_error(
				"JsonWriter::key - key() is only valid inside an object before a value.");
		}
		if (name.size() > std::numeric_limits<rapidjson::SizeType>::max())
		{
			throw std::length_error(
				"JsonWriter::key - key exceeds RapidJSON maximum length.");
		}
		require_valid_utf8(name, "key");
		const char* data = name.empty() ? "" : name.data();
		const rapidjson::SizeType length =
			static_cast<rapidjson::SizeType>(name.size());
		this->impl_->dispatch_write("key",
			[data, length](auto& w) { return w.Key(data, length); });
		this->impl_->has_key = true;
	}

	void JsonWriter::string(std::string_view value)
	{
		require_writer_impl(this->impl_, "string");
		this->impl_->check_value_slot("string");
		if (value.size() > std::numeric_limits<rapidjson::SizeType>::max())
		{
			throw std::length_error(
				"JsonWriter::string - string exceeds RapidJSON maximum length.");
		}
		require_valid_utf8(value, "string");
		const char* data = value.empty() ? "" : value.data();
		const rapidjson::SizeType length =
			static_cast<rapidjson::SizeType>(value.size());
		this->impl_->dispatch_write("string",
			[data, length](auto& w) { return w.String(data, length); });
		this->impl_->commit_value_slot();
	}

	void JsonWriter::integer(std::int64_t value)
	{
		require_writer_impl(this->impl_, "integer");
		this->impl_->check_value_slot("integer");
		this->impl_->dispatch_write("integer",
			[value](auto& w) { return w.Int64(value); });
		this->impl_->commit_value_slot();
	}

	void JsonWriter::uinteger(std::uint64_t value)
	{
		require_writer_impl(this->impl_, "uinteger");
		this->impl_->check_value_slot("uinteger");
		this->impl_->dispatch_write("uinteger",
			[value](auto& w) { return w.Uint64(value); });
		this->impl_->commit_value_slot();
	}

	void JsonWriter::number(double value)
	{
		require_writer_impl(this->impl_, "number");
		this->impl_->check_value_slot("number");
		if (!std::isfinite(value))
		{
			throw std::invalid_argument(
				"JsonWriter::number - JSON numbers must be finite.");
		}
		this->impl_->dispatch_write("number",
			[value](auto& w) { return w.Double(value); });
		this->impl_->commit_value_slot();
	}

	void JsonWriter::boolean(bool value)
	{
		require_writer_impl(this->impl_, "boolean");
		this->impl_->check_value_slot("boolean");
		this->impl_->dispatch_write("boolean",
			[value](auto& w) { return w.Bool(value); });
		this->impl_->commit_value_slot();
	}

	void JsonWriter::null_value()
	{
		require_writer_impl(this->impl_, "null_value");
		this->impl_->check_value_slot("null_value");
		this->impl_->dispatch_write("null_value",
			[](auto& w) { return w.Null(); });
		this->impl_->commit_value_slot();
	}

	std::string JsonWriter::finish()
	{
		require_writer_impl(this->impl_, "finish");
		if (this->impl_->finished)
		{
			throw std::logic_error("JsonWriter::finish - writer has already finished.");
		}
		if (!this->impl_->root_written || !this->impl_->stack.empty() ||
			this->impl_->has_key)
		{
			throw std::logic_error(
				"JsonWriter::finish - JSON document is incomplete.");
		}
		this->impl_->finished = true;
		return std::string(this->impl_->buffer.GetString(),
			this->impl_->buffer.GetSize());
	}

	namespace
	{
		constexpr std::size_t write_chunk_limit = 16u * 1024u * 1024u;

#if defined(_WIN32)
		std::string format_win32_error(DWORD error_number)
		{
			std::string message = std::error_code(
				static_cast<int>(error_number),
				std::system_category()).message();
			while (!message.empty() &&
				(message.back() == '\r' || message.back() == '\n' ||
					message.back() == ' '))
			{
				message.pop_back();
			}
			if (message.empty())
			{
				return "Win32 error " + std::to_string(error_number);
			}
			return message + " (Win32 error " + std::to_string(error_number) + ")";
		}

		struct ScopedWin32Handle
		{
			HANDLE handle = INVALID_HANDLE_VALUE;

			~ScopedWin32Handle()
			{
				if (this->handle != INVALID_HANDLE_VALUE)
				{
					CloseHandle(this->handle);
				}
			}

			bool close_checked(DWORD& out_error) noexcept
			{
				const HANDLE current = this->handle;
				this->handle = INVALID_HANDLE_VALUE;
				if (!CloseHandle(current))
				{
					out_error = GetLastError();
					return false;
				}
				return true;
			}
		};
#else
		std::string format_errno(int error_number)
		{
			return std::error_code(
				error_number, std::generic_category()).message() +
				" (errno " + std::to_string(error_number) + ")";
		}

#if !defined(__EMSCRIPTEN__)
		bool is_unsupported_file_sync_errno(int error_number) noexcept
		{
			return error_number == EINVAL || error_number == ENOSYS ||
				error_number == ENOTSUP
#if defined(EOPNOTSUPP) && EOPNOTSUPP != ENOTSUP
				|| error_number == EOPNOTSUPP
#endif
				;
		}

		bool is_unsupported_directory_sync_errno(int error_number) noexcept
		{
			return is_unsupported_file_sync_errno(error_number) ||
				error_number == EROFS || error_number == EBADF;
		}

		bool is_ignorable_directory_open_errno(int error_number) noexcept
		{
			return error_number == EACCES || error_number == EPERM ||
				error_number == EINVAL || error_number == EISDIR ||
				error_number == ENOSYS || error_number == ENOTSUP
#if defined(EOPNOTSUPP) && EOPNOTSUPP != ENOTSUP
				|| error_number == EOPNOTSUPP
#endif
				;
		}

		bool sync_file_descriptor(int descriptor, bool is_directory,
			int& out_error) noexcept
		{
#if defined(__APPLE__)
			int full_sync_result = -1;
			do
			{
				full_sync_result = ::fcntl(descriptor, F_FULLFSYNC);
			}
			while (full_sync_result != 0 && errno == EINTR);
			if (full_sync_result == 0)
			{
				return true;
			}
			const int full_sync_error = errno;
			if (full_sync_error != ENOTSUP &&
#if defined(EOPNOTSUPP) && EOPNOTSUPP != ENOTSUP
				full_sync_error != EOPNOTSUPP &&
#endif
				full_sync_error != EINVAL && full_sync_error != ENOTTY)
			{
				const bool ignored = is_directory
					? is_unsupported_directory_sync_errno(full_sync_error)
					: is_unsupported_file_sync_errno(full_sync_error);
				if (ignored)
				{
					return true;
				}
				out_error = full_sync_error;
				return false;
			}
#endif
			int sync_result = -1;
			do
			{
				sync_result = ::fsync(descriptor);
			}
			while (sync_result != 0 && errno == EINTR);
			if (sync_result == 0)
			{
				return true;
			}
			const int sync_error = errno;
			const bool ignored = is_directory
				? is_unsupported_directory_sync_errno(sync_error)
				: is_unsupported_file_sync_errno(sync_error);
			if (ignored)
			{
				return true;
			}
			out_error = sync_error;
			return false;
		}
#endif

		struct ScopedPosixDescriptor
		{
			int descriptor = -1;

			~ScopedPosixDescriptor()
			{
				if (this->descriptor >= 0)
				{
					::close(this->descriptor);
				}
			}

			bool close_checked(int& out_error) noexcept
			{
				// Never retry close() on EINTR: Linux releases the descriptor
				// before returning EINTR, so retrying races with reuse on
				// another thread.
				const int current = this->descriptor;
				this->descriptor = -1;
				if (::close(current) != 0 && errno != EINTR)
				{
					out_error = errno;
					return false;
				}
				return true;
			}
		};
#endif
	}

	void write_json_file(const char* path, std::string_view json)
	{
		if (path == nullptr || *path == '\0')
		{
			throw std::invalid_argument(
				"write_json_file - path must not be null or empty.");
		}
		const std::filesystem::path target = path_from_utf8(path);
		const std::filesystem::path filename = target.filename();
		if (filename.empty() || filename == "." || filename == "..")
		{
			throw std::invalid_argument(
				std::string("write_json_file - path '") + path +
				"' has no valid filename.");
		}
		const std::filesystem::path parent = target.parent_path();
		if (!parent.empty())
		{
			std::error_code error;
			std::filesystem::create_directories(parent, error);
			if (error)
			{
				throw std::runtime_error(
					std::string("write_json_file - could not create directory for '") +
					path + "': " + error.message());
			}
		}

		// Write to a sibling temporary file, flush OS buffers, and rename into
		// place so a failed or interrupted write never leaves a truncated
		// target file behind. Include a per-process 64-bit random hex salt so
		// concurrent processes writing the same target path do not collide on
		// `.tmp.0`.
		static const std::string process_salt = []()
		{
			std::random_device device;
			std::uint64_t value = (static_cast<std::uint64_t>(device()) << 32) ^
				static_cast<std::uint64_t>(device());
			value ^= static_cast<std::uint64_t>(
				std::chrono::steady_clock::now().time_since_epoch().count());
			static constexpr char hex[] = "0123456789abcdef";
			std::string text(16, '0');
			for (size_t i = 0; i < 16; ++i)
			{
				text[15 - i] = hex[(value >> (i * 4)) & 0xFu];
			}
			return text;
		}();
		static std::atomic<std::uint64_t> temp_counter{ 0 };
		const std::uint64_t token =
			temp_counter.fetch_add(1, std::memory_order_relaxed);
		const std::filesystem::path temp = parent / (
			target.filename().native() +
			path_from_utf8(".tmp." + process_salt + "." + std::to_string(token)).native());

		struct TempGuard
		{
			std::filesystem::path path;
			bool active = true;

			~TempGuard()
			{
				if (this->active)
				{
#if defined(_WIN32)
					DeleteFileW(this->path.c_str());
#else
					::unlink(this->path.c_str());
#endif
				}
			}
		};
		TempGuard guard{ temp, true };

#if defined(_WIN32)
		// FILE_FLAG_OPEN_REPARSE_POINT ensures CREATE_NEW fails with
		// ERROR_FILE_EXISTS if a dangling symlink sits at `temp` instead of
		// following it and creating the target elsewhere.
		const HANDLE opened = CreateFileW(temp.c_str(), GENERIC_WRITE, 0,
			nullptr, CREATE_NEW,
			FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
		if (opened == INVALID_HANDLE_VALUE)
		{
			const DWORD open_error = GetLastError();
			guard.active = false;
			throw std::runtime_error(
				std::string("write_json_file - could not create temporary file for '") +
				path + "': " + format_win32_error(open_error));
		}
		ScopedWin32Handle file{ opened };

		std::size_t total_written = 0;
		while (total_written < json.size())
		{
			const std::size_t remaining = json.size() - total_written;
			const DWORD chunk_size = static_cast<DWORD>(
				std::min<std::size_t>(remaining, write_chunk_limit));
			DWORD written_now = 0;
			if (!WriteFile(file.handle, json.data() + total_written, chunk_size,
					&written_now, nullptr))
			{
				const DWORD write_error = GetLastError();
				throw std::runtime_error(
					std::string("write_json_file - failed while writing '") +
					path + "': " + format_win32_error(write_error));
			}
			if (written_now == 0)
			{
				throw std::runtime_error(
					std::string("write_json_file - write made no progress for '") +
					path + "'.");
			}
			total_written += written_now;
		}
		if (!FlushFileBuffers(file.handle))
		{
			const DWORD flush_error = GetLastError();
			throw std::runtime_error(
				std::string("write_json_file - failed while flushing '") +
				path + "': " + format_win32_error(flush_error));
		}
		DWORD close_error = 0;
		if (!file.close_checked(close_error))
		{
			throw std::runtime_error(
				std::string("write_json_file - failed while closing temporary file for '") +
				path + "': " + format_win32_error(close_error));
		}
		// Omit MOVEFILE_COPY_ALLOWED so cross-volume copies cannot break
		// atomicity.
		if (!MoveFileExW(temp.c_str(), target.c_str(),
				MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
		{
			const DWORD move_error = GetLastError();
			throw std::runtime_error(
				std::string("write_json_file - could not replace '") + path +
				"': " + format_win32_error(move_error));
		}
		guard.active = false;
#else
		int opened = -1;
		do
		{
			opened = ::open(temp.c_str(),
				O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0666);
		}
		while (opened < 0 && errno == EINTR);
		if (opened < 0)
		{
			const int open_error = errno;
			guard.active = false;
			throw std::runtime_error(
				std::string("write_json_file - could not create temporary file for '") +
				path + "': " + format_errno(open_error));
		}
		ScopedPosixDescriptor file{ opened };

		std::size_t total_written = 0;
		while (total_written < json.size())
		{
			const std::size_t remaining = json.size() - total_written;
			const std::size_t chunk_size =
				std::min<std::size_t>(remaining, write_chunk_limit);
			const ssize_t written_now = ::write(
				file.descriptor, json.data() + total_written, chunk_size);
			if (written_now < 0)
			{
				if (errno == EINTR)
				{
					continue;
				}
				const int write_error = errno;
				throw std::runtime_error(
					std::string("write_json_file - failed while writing '") +
					path + "': " + format_errno(write_error));
			}
			if (written_now == 0)
			{
				throw std::runtime_error(
					std::string("write_json_file - write made no progress for '") +
					path + "'.");
			}
			total_written += static_cast<std::size_t>(written_now);
		}
#if !defined(__EMSCRIPTEN__)
		int sync_error = 0;
		if (!sync_file_descriptor(file.descriptor, false, sync_error))
		{
			throw std::runtime_error(
				std::string("write_json_file - failed while flushing '") +
				path + "': " + format_errno(sync_error));
		}
#endif
		int close_error = 0;
		if (!file.close_checked(close_error))
		{
			throw std::runtime_error(
				std::string("write_json_file - failed while closing temporary file for '") +
				path + "': " + format_errno(close_error));
		}
		if (::rename(temp.c_str(), target.c_str()) != 0)
		{
			const int rename_error = errno;
			throw std::runtime_error(
				std::string("write_json_file - could not replace '") + path +
				"': " + format_errno(rename_error));
		}
		guard.active = false;
#if !defined(__EMSCRIPTEN__)
		const std::filesystem::path directory_path =
			parent.empty() ? std::filesystem::path(".") : parent;
		int opened_directory = -1;
		do
		{
			opened_directory = ::open(directory_path.c_str(),
				O_RDONLY | O_DIRECTORY | O_CLOEXEC);
		}
		while (opened_directory < 0 && errno == EINTR);
		if (opened_directory < 0)
		{
			const int open_error = errno;
			if (!is_ignorable_directory_open_errno(open_error))
			{
				throw std::runtime_error(
					std::string("write_json_file - could not open directory for '") +
					path + "': " + format_errno(open_error));
			}
		}
		else
		{
			ScopedPosixDescriptor directory_handle{ opened_directory };
			int directory_sync_error = 0;
			if (!sync_file_descriptor(
					directory_handle.descriptor, true, directory_sync_error))
			{
				throw std::runtime_error(
					std::string("write_json_file - failed while flushing directory for '") +
					path + "': " + format_errno(directory_sync_error));
			}
		}
#endif
#endif
	}
}
