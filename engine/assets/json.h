#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace labrador
{
	class JsonDocument;

	// Reads the UTF-8 file path in full and parses it as JSON. Raw NUL bytes
	// are rejected at their byte offset; JSON `\u0000` string escapes are valid.
	//
	// Throws std::invalid_argument for a null path, and std::runtime_error
	// naming the path if the file cannot be opened, cannot be read, or does
	// not parse. The returned document is therefore always valid - callers
	// never have to test for a parse error.
	// Nesting depth is bounded by memory, not by the stack: a deeply nested
	// file parses or throws like any other.
	JsonDocument read_json_file(const char* path);

	// Parses the bytes in `text` as JSON; the view need not end at a NUL.
	// Raw NUL bytes within the view are rejected at their byte offset; JSON
	// `\u0000` string escapes are valid. `source_name` names the source in every
	// diagnostic in place of a path - a content filename, say. The document
	// copies what it needs; neither argument is borrowed. The parse is the one
	// read_json_file makes, so the same bytes give the same document either way.
	//
	// Throws std::invalid_argument for an empty source_name, and
	// std::runtime_error naming source_name if the text does not parse.
	JsonDocument parse_json(std::string_view text, std::string source_name);

	// A borrowed view of one node inside a JsonDocument.
	//
	// Every accessor checks two things and throws naming the source, the
	// position in it and the key when either fails: that this node is the kind
	// the accessor needs, and that what it asks for is present and of the right
	// type. rapidjson's own accessors assert instead, and NDEBUG disarms the
	// assert - so a hand-edited content file that a debug build catches with a
	// dialog box is a null dereference in a Release build. Content files are
	// the one input a person types by hand, so every read of one is checked
	// (T6).
	//
	// This is a pointer, not a copy: it is valid only while the document it
	// came from is alive.
	class JsonValue
	{
	public:
		// Required members of an object.
		JsonValue object(const char* key) const;
		JsonValue array(const char* key) const;
		std::string string(const char* key) const;
		// Identifier/path strings cannot contain NULs; errors name the field.
		std::string identifier(const char* key) const;
		int integer(const char* key) const;
		std::int64_t integer64(const char* key) const;
		std::uint64_t uinteger64(const char* key) const;
		// Any JSON number, whole or not. One beyond float's range - `1e40` -
		// throws naming the source and key rather than becoming infinity.
		float number(const char* key) const;
		// Any finite JSON number as double.
		double number_double(const char* key) const;
		bool boolean(const char* key) const;

		// Optional members: return `fallback` only when `!has(key)`. If the
		// key is present with the wrong type, these still throw.
		std::string string_or(const char* key,
			std::string_view fallback) const;
		int integer_or(const char* key, int fallback) const;
		std::int64_t integer64_or(const char* key,
			std::int64_t fallback) const;
		float number_or(const char* key, float fallback) const;
		double number_double_or(const char* key, double fallback) const;
		bool boolean_or(const char* key, bool fallback) const;

		// Type predicates for this node.
		bool is_null() const;
		bool is_boolean() const;
		// True for signed 64-bit JSON integers in [INT64_MIN, INT64_MAX].
		bool is_integer() const;
		// True for unsigned 64-bit JSON integers in [0, UINT64_MAX], including
		// values above INT64_MAX for which is_integer() returns false.
		bool is_uinteger64() const;
		bool is_number() const;
		bool is_string() const;
		bool is_array() const;
		bool is_object() const;

		// True if `key` is present, whatever its type, so callers can check a
		// field a file is allowed to leave out. Throws std::invalid_argument
		// for a null `key` and std::runtime_error unless this is an object.
		bool has(const char* key) const;

		// Throws std::runtime_error unless this is an object whose member names
		// are all in `allowed` with no duplicates.
		void reject_unknown_keys(
			std::span<const std::string_view> allowed) const;

		// Copies this object's member names in stored order, including duplicate
		// names and the full decoded bytes of empty or NUL-containing names.
		// Throws unless this is an object. The copies survive the document's
		// destruction; this JsonValue remains a borrowed view.
		std::vector<std::string> keys() const;

		// Arrays. Both throw unless this node is one.
		size_t size() const;
		JsonValue at(size_t index) const;

		// This node read as a scalar, for array elements, which have no key.
		std::string as_string() const;
		std::string as_identifier() const;
		int as_integer() const;
		std::int64_t as_integer64() const;
		std::uint64_t as_uinteger64() const;
		float as_number() const;
		double as_number_double() const;
		bool as_boolean() const;

		// Where this node is, as `'./manifest.json': assets[1]`, for a caller
		// with its own reason to reject what it read. An unknown
		// colour name or object type is a content mistake exactly like a
		// missing key, and it deserves the same sentence pointing at it (T6).
		std::string where() const;

	private:
		friend class JsonDocument;

		// `value` is the rapidjson::Value this views, as void* because that
		// type is a template instantiation which cannot be forward-declared
		// without naming its allocator - and naming it here would put rapidjson
		// back into the header this class exists to keep it out of. Every use
		// of it is one static_cast in json.cpp.
		JsonValue(const void* value, const std::string* source_path,
			std::string context);

		JsonValue child(const char* key) const;
		JsonValue element(size_t index) const;

		// `what` completes "<file>: <where in it> ..." - "is not an array",
		// "has no 'kind'".
		[[noreturn]] void fail(const std::string& what) const;

		const void* value_;

		// Owned by the document, and only ever read to name the source.
		const std::string* source_path_;

		// Where this node sits, written the way a person would point at it:
		// `assets[0].names`. Empty at the root, which prints as "the document".
		std::string context_;
	};

	// A parsed JSON document, and the owner of every JsonValue taken out of it.
	//
	// Move-only: a document is a parse of its text, and copying one would copy
	// the arena it parsed into.
	class JsonDocument
	{
	public:
		~JsonDocument();
		JsonDocument(JsonDocument&&) noexcept;
		JsonDocument& operator=(JsonDocument&&) noexcept;

		// The top of the document. Its own type is not checked here - the first
		// accessor used on it is what says which type it needed and did not
		// get.
		JsonValue root() const;

		// The path given to read_json_file, or the name given to parse_json.
		const std::string& source_path() const;

	private:
		friend JsonDocument read_json_file(const char* path);
		friend JsonDocument parse_json(std::string_view text,
			std::string source_name);

		struct Impl;
		explicit JsonDocument(std::unique_ptr<Impl> impl);

		std::unique_ptr<Impl> impl_;
	};

	// Builds UTF-8 JSON text without exposing RapidJSON in public headers.
	//
	// Move-only. Every structural mistake (writing a key outside an object,
	// closing a container that is not open, writing after finish(), or
	// finishing with unclosed containers) throws std::logic_error. Non-finite
	// floating-point values throw std::invalid_argument.
	class JsonWriter
	{
	public:
		explicit JsonWriter(bool pretty = true);
		~JsonWriter();

		JsonWriter(JsonWriter&&) noexcept;
		JsonWriter& operator=(JsonWriter&&) noexcept;
		JsonWriter(const JsonWriter&) = delete;
		JsonWriter& operator=(const JsonWriter&) = delete;

		void begin_object();
		void end_object();
		void begin_array();
		void end_array();
		void key(std::string_view name);
		void string(std::string_view value);
		void integer(std::int64_t value);
		void uinteger(std::uint64_t value);
		void number(double value);
		void boolean(bool value);
		void null_value();

		// Completes the document and returns its UTF-8 JSON text.
		std::string finish();

	private:
		struct Impl;
		std::unique_ptr<Impl> impl_;
	};

	// Writes UTF-8 JSON text to `path`, creating missing parent directories.
	// Writes to a newly created salted sibling temporary file without
	// following symlinks at the temporary path, flushes OS file buffers before
	// closing, and atomically replaces `path` (write-through rename on Windows;
	// rename plus parent-directory sync on desktop POSIX; macOS uses
	// F_FULLFSYNC with fallback to fsync).
	//
	// This does not refuse symlinked target paths or provide multi-file
	// power-loss transactions. In browser builds, callers must still call
	// sync_user_save_directory() afterward to persist `/save` to IndexedDB.
	//
	// Throws std::invalid_argument for a null path, an empty path, or a path
	// with no valid filename (for example, "dir/", ".", or ".."). Throws
	// std::runtime_error naming the path if parent directories cannot be
	// created or the file cannot be written, flushed, or replaced.
	void write_json_file(const char* path, std::string_view json);
}
