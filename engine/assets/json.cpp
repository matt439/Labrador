#include "engine/assets/json.h"
#include "engine/core/file_path.h"

#include <rapidjson/document.h>
#include <rapidjson/error/en.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace labrador
{
	struct JsonDocument::Impl
	{
		rapidjson::Document document;
		std::string source_path;
	};

	namespace
	{
		// Big enough that every asset in the project is read in one or two calls
		// without reserving 64 KiB on the calling thread's stack.
		constexpr size_t read_chunk_size = 64 * 1024;

		// The one place rapidjson is recovered from the void* that keeps it out
		// of json.h. The pointer always came from a rapidjson::Value in this
		// file, so the cast is a formality rather than a bet.
		const rapidjson::Value& value_of(const void* value)
		{
			return *static_cast<const rapidjson::Value*>(value);
		}

		// The one parse both doors into a JsonDocument share, so the same bytes
		// make the same document whichever door they came through. `caller`
		// begins the message, so each door's errors still say which call made
		// them. Parse copies out of `text` rather than parsing in place, so the
		// document does not borrow the caller's buffer.
		void parse_into(rapidjson::Document& document, const char* text,
			size_t length, const std::string& source, const char* caller)
		{
			// The parser treats a raw NUL as end-of-input even in a bounded
			// buffer, so refuse it before it can hide a valid root's suffix.
			const size_t nul_offset = std::string_view(text, length).find('\0');
			if (nul_offset != std::string_view::npos)
			{
				throw std::runtime_error(
					std::string(caller) + " - '" + source +
					"' is not valid JSON: raw NUL byte (offset " +
					std::to_string(nul_offset) + ")");
			}

			// Iterative, so the parser's stack is on the heap: the recursive
			// default spends a native frame per nesting level, and a small file
			// of brackets overflows the stack instead of throwing.
			document.Parse<rapidjson::kParseDefaultFlags |
				rapidjson::kParseIterativeFlag>(text, length);
			if (document.HasParseError())
			{
				throw std::runtime_error(
					std::string(caller) + " - '" + source +
					"' is not valid JSON: " +
					rapidjson::GetParseError_En(document.GetParseError()) +
					" (offset " + std::to_string(document.GetErrorOffset()) +
					")");
			}
		}
	}

	JsonDocument read_json_file(const char* path)
	{
		if (path == nullptr)
		{
			throw std::invalid_argument("read_json_file - null path");
		}

		// A path, not a narrow string, so the UTF-8 name reaches the platform
		// as UTF-8 wherever narrow is not already that - wide on Windows.
		// Not read_file_bytes: a missing document is a runtime_error here,
		// caught with the parse and shape errors every loader reports, where
		// read_file_bytes answers out_of_range for a name nobody produced.
		std::ifstream file(path_from_utf8(path), std::ios::binary);
		if (!file)
		{
			throw std::runtime_error(
				std::string("read_json_file - cannot open '") + path + "'");
		}

		std::string text;
		std::vector<char> chunk(read_chunk_size);
		while (file.read(chunk.data(),
				static_cast<std::streamsize>(chunk.size())) ||
			file.gcount() > 0)
		{
			text.append(chunk.data(), static_cast<size_t>(file.gcount()));
		}
		if (file.bad())
		{
			throw std::runtime_error(
				std::string("read_json_file - read error in '") + path + "'");
		}

		std::unique_ptr<JsonDocument::Impl> impl =
			std::make_unique<JsonDocument::Impl>();
		impl->source_path = path;
		parse_into(impl->document, text.data(), text.size(), impl->source_path,
			"read_json_file");
		return JsonDocument(std::move(impl));
	}

	JsonDocument parse_json(std::string_view text, std::string source_name)
	{
		if (source_name.empty())
		{
			throw std::invalid_argument("parse_json - empty source name");
		}
		std::unique_ptr<JsonDocument::Impl> impl =
			std::make_unique<JsonDocument::Impl>();
		impl->source_path = std::move(source_name);
		parse_into(impl->document, text.data(), text.size(), impl->source_path,
			"parse_json");
		return JsonDocument(std::move(impl));
	}

	JsonValue::JsonValue(const void* value, const std::string* source_path,
		std::string context) :
		value_(value),
		source_path_(source_path),
		context_(std::move(context))
	{
	}

	std::string JsonValue::where() const
	{
		return "'" + *this->source_path_ + "': " +
			(this->context_.empty() ? std::string("the document") :
				this->context_);
	}

	void JsonValue::fail(const std::string& what) const
	{
		throw std::runtime_error(this->where() + " " + what);
	}

	JsonValue JsonValue::child(const char* key) const
	{
		const rapidjson::Value& value = value_of(this->value_);
		if (!value.IsObject())
		{
			this->fail("is not an object");
		}

		const rapidjson::Value::ConstMemberIterator member =
			value.FindMember(key);
		if (member == value.MemberEnd())
		{
			this->fail(std::string("has no '") + key + "'");
		}

		return JsonValue(&member->value, this->source_path_,
			this->context_.empty() ? std::string(key) :
				this->context_ + "." + key);
	}

	JsonValue JsonValue::element(size_t index) const
	{
		const rapidjson::Value& value = value_of(this->value_);
		return JsonValue(&value[static_cast<rapidjson::SizeType>(index)],
			this->source_path_,
			this->context_ + "[" + std::to_string(index) + "]");
	}

	JsonValue JsonValue::object(const char* key) const
	{
		const JsonValue value = this->child(key);
		if (!value_of(value.value_).IsObject())
		{
			value.fail("is not an object");
		}
		return value;
	}

	JsonValue JsonValue::array(const char* key) const
	{
		const JsonValue value = this->child(key);
		if (!value_of(value.value_).IsArray())
		{
			value.fail("is not an array");
		}
		return value;
	}

	std::string JsonValue::string(const char* key) const
	{
		const JsonValue value = this->child(key);
		const rapidjson::Value& raw = value_of(value.value_);
		if (!raw.IsString())
		{
			value.fail("is not a string");
		}
		return std::string(raw.GetString(), raw.GetStringLength());
	}

	std::string JsonValue::identifier(const char* key) const
	{
		return this->child(key).as_identifier();
	}

	std::string JsonValue::as_identifier() const
	{
		const std::string value = this->as_string();
		if (value.find('\0') != std::string::npos)
		{
			this->fail("contains an embedded NUL in an identifier or path");
		}
		return value;
	}

	int JsonValue::integer(const char* key) const
	{
		const JsonValue value = this->child(key);
		const rapidjson::Value& raw = value_of(value.value_);
		if (!raw.IsInt())
		{
			value.fail("is not a whole number");
		}
		return raw.GetInt();
	}

	// Any JSON number, not only one written with a decimal point: `0` and `0.0`
	// mean the same thing to a person editing a level file, and IsFloat() is
	// false for the first of them. Read as a double and checked before the
	// narrowing, because converting a double beyond float's range is undefined
	// and in practice an infinity that reaches positions and timings.
	float JsonValue::number(const char* key) const
	{
		const JsonValue value = this->child(key);
		const rapidjson::Value& raw = value_of(value.value_);
		if (!raw.IsNumber())
		{
			value.fail("is not a number");
		}
		const double wide = raw.GetDouble();
		if (!std::isfinite(wide) ||
			std::fabs(wide) > static_cast<double>((std::numeric_limits<float>::max)()))
		{
			value.fail("is out of range for a float");
		}
		return static_cast<float>(wide);
	}

	bool JsonValue::boolean(const char* key) const
	{
		const JsonValue value = this->child(key);
		const rapidjson::Value& raw = value_of(value.value_);
		if (!raw.IsBool())
		{
			value.fail("is not true or false");
		}
		return raw.GetBool();
	}

	bool JsonValue::has(const char* key) const
	{
		const rapidjson::Value& value = value_of(this->value_);
		if (!value.IsObject())
		{
			this->fail("is not an object");
		}
		return value.FindMember(key) != value.MemberEnd();
	}

	std::vector<std::string> JsonValue::keys() const
	{
		const rapidjson::Value& value = value_of(this->value_);
		if (!value.IsObject())
		{
			this->fail("is not an object");
		}

		std::vector<std::string> names;
		names.reserve(value.MemberCount());
		for (rapidjson::Value::ConstMemberIterator member = value.MemberBegin();
			member != value.MemberEnd(); ++member)
		{
			names.emplace_back(member->name.GetString(),
				member->name.GetStringLength());
		}
		return names;
	}

	size_t JsonValue::size() const
	{
		const rapidjson::Value& value = value_of(this->value_);
		if (!value.IsArray())
		{
			this->fail("is not an array");
		}
		return value.Size();
	}

	JsonValue JsonValue::at(size_t index) const
	{
		const rapidjson::Value& value = value_of(this->value_);
		if (!value.IsArray())
		{
			this->fail("is not an array");
		}
		if (index >= value.Size())
		{
			this->fail("has no element " + std::to_string(index));
		}
		return this->element(index);
	}

	std::string JsonValue::as_string() const
	{
		const rapidjson::Value& value = value_of(this->value_);
		if (!value.IsString())
		{
			this->fail("is not a string");
		}
		return std::string(value.GetString(), value.GetStringLength());
	}

	int JsonValue::as_integer() const
	{
		const rapidjson::Value& value = value_of(this->value_);
		if (!value.IsInt())
		{
			this->fail("is not a whole number");
		}
		return value.GetInt();
	}

	float JsonValue::as_number() const
	{
		const rapidjson::Value& value = value_of(this->value_);
		if (!value.IsNumber())
		{
			this->fail("is not a number");
		}
		const double wide = value.GetDouble();
		if (!std::isfinite(wide) ||
			std::fabs(wide) > static_cast<double>((std::numeric_limits<float>::max)()))
		{
			this->fail("is out of range for a float");
		}
		return static_cast<float>(wide);
	}

	bool JsonValue::as_boolean() const
	{
		const rapidjson::Value& value = value_of(this->value_);
		if (!value.IsBool())
		{
			this->fail("is not true or false");
		}
		return value.GetBool();
	}

	JsonDocument::JsonDocument(std::unique_ptr<Impl> impl) :
		impl_(std::move(impl))
	{
	}

	JsonDocument::~JsonDocument() = default;
	JsonDocument::JsonDocument(JsonDocument&&) noexcept = default;
	JsonDocument& JsonDocument::operator=(JsonDocument&&) noexcept = default;

	JsonValue JsonDocument::root() const
	{
		// Upcast to the base before the pointer becomes a void*: Document is a
		// GenericValue, but only the compiler may say by how much.
		const rapidjson::Value* root = &this->impl_->document;
		return JsonValue(root, &this->impl_->source_path, std::string());
	}

	const std::string& JsonDocument::source_path() const
	{
		return this->impl_->source_path;
	}

	struct JsonWriter::Impl
	{
		enum class Container
		{
			object,
			array,
		};

		explicit Impl(bool pretty_mode) :
			pretty(pretty_mode),
			pretty_writer(buffer),
			compact_writer(buffer)
		{
		}

		void require_value_slot(const char* caller)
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
				this->root_written = true;
				return;
			}
			if (this->stack.back() == Container::object)
			{
				if (!this->has_key)
				{
					throw std::logic_error(std::string("JsonWriter::") + caller +
						" - expected key() before writing an object member value.");
				}
				this->has_key = false;
			}
		}

		bool pretty = true;
		rapidjson::StringBuffer buffer;
		rapidjson::PrettyWriter<rapidjson::StringBuffer> pretty_writer;
		rapidjson::Writer<rapidjson::StringBuffer> compact_writer;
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

	void JsonWriter::begin_object()
	{
		this->impl_->require_value_slot("begin_object");
		const bool ok = this->impl_->pretty
			? this->impl_->pretty_writer.StartObject()
			: this->impl_->compact_writer.StartObject();
		if (!ok)
		{
			throw std::logic_error("JsonWriter::begin_object failed.");
		}
		this->impl_->stack.push_back(Impl::Container::object);
	}

	void JsonWriter::end_object()
	{
		if (this->impl_->finished || this->impl_->stack.empty() ||
			this->impl_->stack.back() != Impl::Container::object ||
			this->impl_->has_key)
		{
			throw std::logic_error(
				"JsonWriter::end_object - no complete object is open.");
		}
		const bool ok = this->impl_->pretty
			? this->impl_->pretty_writer.EndObject()
			: this->impl_->compact_writer.EndObject();
		if (!ok)
		{
			throw std::logic_error("JsonWriter::end_object failed.");
		}
		this->impl_->stack.pop_back();
	}

	void JsonWriter::begin_array()
	{
		this->impl_->require_value_slot("begin_array");
		const bool ok = this->impl_->pretty
			? this->impl_->pretty_writer.StartArray()
			: this->impl_->compact_writer.StartArray();
		if (!ok)
		{
			throw std::logic_error("JsonWriter::begin_array failed.");
		}
		this->impl_->stack.push_back(Impl::Container::array);
	}

	void JsonWriter::end_array()
	{
		if (this->impl_->finished || this->impl_->stack.empty() ||
			this->impl_->stack.back() != Impl::Container::array)
		{
			throw std::logic_error(
				"JsonWriter::end_array - no array is open.");
		}
		const bool ok = this->impl_->pretty
			? this->impl_->pretty_writer.EndArray()
			: this->impl_->compact_writer.EndArray();
		if (!ok)
		{
			throw std::logic_error("JsonWriter::end_array failed.");
		}
		this->impl_->stack.pop_back();
	}

	void JsonWriter::key(std::string_view name)
	{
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
		const char* data = name.empty() ? "" : name.data();
		const rapidjson::SizeType length =
			static_cast<rapidjson::SizeType>(name.size());
		const bool ok = this->impl_->pretty
			? this->impl_->pretty_writer.Key(data, length)
			: this->impl_->compact_writer.Key(data, length);
		if (!ok)
		{
			throw std::logic_error("JsonWriter::key failed.");
		}
		this->impl_->has_key = true;
	}

	void JsonWriter::string(std::string_view value)
	{
		this->impl_->require_value_slot("string");
		if (value.size() > std::numeric_limits<rapidjson::SizeType>::max())
		{
			throw std::length_error(
				"JsonWriter::string - string exceeds RapidJSON maximum length.");
		}
		const char* data = value.empty() ? "" : value.data();
		const rapidjson::SizeType length =
			static_cast<rapidjson::SizeType>(value.size());
		const bool ok = this->impl_->pretty
			? this->impl_->pretty_writer.String(data, length)
			: this->impl_->compact_writer.String(data, length);
		if (!ok)
		{
			throw std::logic_error("JsonWriter::string failed.");
		}
	}

	void JsonWriter::integer(std::int64_t value)
	{
		this->impl_->require_value_slot("integer");
		const bool ok = this->impl_->pretty
			? this->impl_->pretty_writer.Int64(value)
			: this->impl_->compact_writer.Int64(value);
		if (!ok)
		{
			throw std::logic_error("JsonWriter::integer failed.");
		}
	}

	void JsonWriter::uinteger(std::uint64_t value)
	{
		this->impl_->require_value_slot("uinteger");
		const bool ok = this->impl_->pretty
			? this->impl_->pretty_writer.Uint64(value)
			: this->impl_->compact_writer.Uint64(value);
		if (!ok)
		{
			throw std::logic_error("JsonWriter::uinteger failed.");
		}
	}

	void JsonWriter::number(double value)
	{
		if (!std::isfinite(value))
		{
			throw std::invalid_argument(
				"JsonWriter::number - JSON numbers must be finite.");
		}
		this->impl_->require_value_slot("number");
		const bool ok = this->impl_->pretty
			? this->impl_->pretty_writer.Double(value)
			: this->impl_->compact_writer.Double(value);
		if (!ok)
		{
			throw std::logic_error("JsonWriter::number failed.");
		}
	}

	void JsonWriter::boolean(bool value)
	{
		this->impl_->require_value_slot("boolean");
		const bool ok = this->impl_->pretty
			? this->impl_->pretty_writer.Bool(value)
			: this->impl_->compact_writer.Bool(value);
		if (!ok)
		{
			throw std::logic_error("JsonWriter::boolean failed.");
		}
	}

	void JsonWriter::null_value()
	{
		this->impl_->require_value_slot("null_value");
		const bool ok = this->impl_->pretty
			? this->impl_->pretty_writer.Null()
			: this->impl_->compact_writer.Null();
		if (!ok)
		{
			throw std::logic_error("JsonWriter::null_value failed.");
		}
	}

	std::string JsonWriter::finish()
	{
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
		if (target.filename().empty())
		{
			throw std::invalid_argument(
				std::string("write_json_file - path '") + path +
				"' has no filename.");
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
		static std::atomic<std::uint64_t> temp_counter{ 0 };
		const std::uint64_t token =
			temp_counter.fetch_add(1, std::memory_order_relaxed);
		const std::filesystem::path temp = parent / (
			target.filename().native() +
			path_from_utf8(".tmp." + std::to_string(token)).native());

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
