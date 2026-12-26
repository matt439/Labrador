#include "engine/assets/json.h"
#include "engine/assets/json_object_keys.h"
#include "engine/core/file_path.h"

#include <rapidjson/document.h>
#include <rapidjson/error/en.h>

#include <algorithm>
#include <cmath>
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
		constexpr size_t max_json_bytes = 64u * 1024u * 1024u;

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
			const size_t size_limit = std::min<size_t>(
				max_json_bytes,
				static_cast<size_t>(std::numeric_limits<rapidjson::SizeType>::max()));
			if (length > size_limit)
			{
				throw std::runtime_error(
					std::string(caller) + " - '" + source +
					"' exceeds maximum JSON size limit.");
			}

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
			// of brackets overflows the stack instead of throwing. Validate
			// UTF-8 strictly to match RFC 8259 and JsonWriter.
			document.Parse<rapidjson::kParseDefaultFlags |
				rapidjson::kParseIterativeFlag |
				rapidjson::kParseValidateEncodingFlag>(text, length);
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

		const std::filesystem::path native = path_from_utf8(path);
		std::error_code status_error;
		const std::filesystem::file_status status =
			std::filesystem::status(native, status_error);
		if (!status_error && status.type() == std::filesystem::file_type::directory)
		{
			throw std::runtime_error(
				std::string("read_json_file - '") + path + "' is a directory");
		}
		if (!status_error &&
			status.type() != std::filesystem::file_type::not_found &&
			status.type() != std::filesystem::file_type::regular)
		{
			throw std::runtime_error(
				std::string("read_json_file - '") + path + "' is not a regular file");
		}

		// A path, not a narrow string, so the UTF-8 name reaches the platform
		// as UTF-8 wherever narrow is not already that - wide on Windows.
		// Not read_file_bytes: a missing document is a runtime_error here,
		// caught with the parse and shape errors every loader reports, where
		// read_file_bytes answers out_of_range for a name nobody produced.
		std::ifstream file(native, std::ios::binary);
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
			const size_t got = static_cast<size_t>(file.gcount());
			if (got > max_json_bytes || text.size() > max_json_bytes - got)
			{
				throw std::runtime_error(
					std::string("read_json_file - '") + path +
					"' exceeds maximum JSON size limit.");
			}
			text.append(chunk.data(), got);
		}
		if (file.bad() || !file.eof())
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
		if (key == nullptr)
		{
			throw std::invalid_argument("JsonValue: null key");
		}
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

		const std::string segment = (*key == '\0')
			? std::string("\"\"")
			: std::string(key);
		return JsonValue(&member->value, this->source_path_,
			this->context_.empty() ? segment :
				this->context_ + "." + segment);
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
		return this->child(key).as_string();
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
		return this->child(key).as_integer();
	}

	std::int64_t JsonValue::integer64(const char* key) const
	{
		return this->child(key).as_integer64();
	}

	std::uint64_t JsonValue::uinteger64(const char* key) const
	{
		return this->child(key).as_uinteger64();
	}

	// Any JSON number, not only one written with a decimal point: `0` and `0.0`
	// mean the same thing to a person editing a level file, and IsFloat() is
	// false for the first of them. Read as a double and checked before the
	// narrowing, because converting a double beyond float's range is undefined
	// and in practice an infinity that reaches positions and timings.
	float JsonValue::number(const char* key) const
	{
		return this->child(key).as_number();
	}

	double JsonValue::number_double(const char* key) const
	{
		return this->child(key).as_number_double();
	}

	bool JsonValue::boolean(const char* key) const
	{
		return this->child(key).as_boolean();
	}

	std::string JsonValue::string_or(const char* key,
		std::string_view fallback) const
	{
		return this->has(key) ? this->string(key) : std::string(fallback);
	}

	int JsonValue::integer_or(const char* key, int fallback) const
	{
		return this->has(key) ? this->integer(key) : fallback;
	}

	std::int64_t JsonValue::integer64_or(const char* key,
		std::int64_t fallback) const
	{
		return this->has(key) ? this->integer64(key) : fallback;
	}

	float JsonValue::number_or(const char* key, float fallback) const
	{
		return this->has(key) ? this->number(key) : fallback;
	}

	double JsonValue::number_double_or(const char* key, double fallback) const
	{
		return this->has(key) ? this->number_double(key) : fallback;
	}

	bool JsonValue::boolean_or(const char* key, bool fallback) const
	{
		return this->has(key) ? this->boolean(key) : fallback;
	}

	bool JsonValue::is_null() const
	{
		return value_of(this->value_).IsNull();
	}

	bool JsonValue::is_boolean() const
	{
		return value_of(this->value_).IsBool();
	}

	bool JsonValue::is_integer() const
	{
		return value_of(this->value_).IsInt64();
	}

	bool JsonValue::is_uinteger64() const
	{
		return value_of(this->value_).IsUint64();
	}

	bool JsonValue::is_number() const
	{
		return value_of(this->value_).IsNumber();
	}

	bool JsonValue::is_string() const
	{
		return value_of(this->value_).IsString();
	}

	bool JsonValue::is_array() const
	{
		return value_of(this->value_).IsArray();
	}

	bool JsonValue::is_object() const
	{
		return value_of(this->value_).IsObject();
	}

	bool JsonValue::has(const char* key) const
	{
		if (key == nullptr)
		{
			throw std::invalid_argument("JsonValue: null key");
		}
		const rapidjson::Value& value = value_of(this->value_);
		if (!value.IsObject())
		{
			this->fail("is not an object");
		}
		return value.FindMember(key) != value.MemberEnd();
	}

	void JsonValue::reject_unknown_keys(
		std::span<const std::string_view> allowed) const
	{
		const std::vector<std::string> names = this->keys();
		for (size_t index = 0; index < names.size(); ++index)
		{
			const std::string& name = names[index];
			if (std::find(allowed.begin(), allowed.end(),
				std::string_view(name)) == allowed.end())
			{
				throw std::runtime_error(this->where() + " has unknown key '" +
					detail::json_key_label(name) + "'.");
			}
			const std::vector<std::string>::const_iterator end =
				names.begin() + static_cast<std::ptrdiff_t>(index);
			if (std::find(names.begin(), end, name) != end)
			{
				throw std::runtime_error(this->where() + " repeats key '" +
					detail::json_key_label(name) + "'.");
			}
		}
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

	std::int64_t JsonValue::as_integer64() const
	{
		const rapidjson::Value& value = value_of(this->value_);
		if (!value.IsInt64())
		{
			this->fail("is not a signed 64-bit whole number");
		}
		return value.GetInt64();
	}

	std::uint64_t JsonValue::as_uinteger64() const
	{
		const rapidjson::Value& value = value_of(this->value_);
		if (!value.IsUint64())
		{
			this->fail("is not an unsigned 64-bit whole number");
		}
		return value.GetUint64();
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

	double JsonValue::as_number_double() const
	{
		const rapidjson::Value& value = value_of(this->value_);
		if (!value.IsNumber())
		{
			this->fail("is not a number");
		}
		const double wide = value.GetDouble();
		if (!std::isfinite(wide))
		{
			this->fail("is not a finite number");
		}
		return wide;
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
		if (!this->impl_)
		{
			throw std::logic_error(
				"JsonDocument::root - document has been moved from.");
		}
		// Upcast to the base before the pointer becomes a void*: Document is a
		// GenericValue, but only the compiler may say by how much.
		const rapidjson::Value* root = &this->impl_->document;
		return JsonValue(root, &this->impl_->source_path, std::string());
	}

	const std::string& JsonDocument::source_path() const
	{
		if (!this->impl_)
		{
			throw std::logic_error(
				"JsonDocument::source_path - document has been moved from.");
		}
		return this->impl_->source_path;
	}
}
