#include "engine/assets/json.h"

#include "engine/core/file_path.h"
#include "engine/core/utf8.h"

#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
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

		// Write to a sibling temporary file and rename into place so a failed
		// or interrupted write never leaves a truncated target file behind.
		// Include a per-process 64-bit random hex salt so concurrent processes
		// writing the same target path do not collide on `.tmp.0`.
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
					std::error_code ignored;
					std::filesystem::remove(this->path, ignored);
				}
			}
		};
		TempGuard guard{ temp, true };

		std::ofstream output(temp, std::ios::binary | std::ios::trunc);
		if (!output.is_open())
		{
			throw std::runtime_error(
				std::string("write_json_file - could not open temporary file for '") +
				path + "'.");
		}
		if (!json.empty())
		{
			output.write(json.data(), static_cast<std::streamsize>(json.size()));
		}
		output.flush();
		const bool flushed = output.good();
		output.close();
		if (!flushed || !output || output.fail())
		{
			throw std::runtime_error(
				std::string("write_json_file - failed while writing '") + path +
				"'.");
		}

		std::error_code rename_error;
		std::filesystem::rename(temp, target, rename_error);
		if (rename_error)
		{
			throw std::runtime_error(
				std::string("write_json_file - could not replace '") + path +
				"': " + rename_error.message());
		}
		guard.active = false;
	}
}
