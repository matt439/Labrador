#include <doctest/doctest.h>

#include "engine/assets/json.h"
#include "engine/core/file_path.h"
#include "tests/scratch_file.h"

#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

using namespace labrador;

TEST_SUITE("JsonTests")
{

	TEST_CASE("JsonWriter writes pretty and compact JSON that round-trips through parse_json")
	{
		for (bool pretty : { true, false })
		{
			JsonWriter writer(pretty);
			writer.begin_object();
			writer.key("name");
			writer.string("Labrador");
			writer.key("escaped");
			writer.string("line1\n\"quoted\"\t\\slash");
			writer.key("int_min");
			writer.integer(std::numeric_limits<std::int64_t>::min());
			writer.key("uint_max");
			writer.uinteger(std::numeric_limits<std::uint64_t>::max());
			writer.key("level");
			writer.integer(-7);
			writer.key("score");
			writer.uinteger(42000u);
			writer.key("volume");
			writer.number(0.75);
			writer.key("muted");
			writer.boolean(false);
			writer.key("note");
			writer.null_value();
			writer.key("values");
			writer.begin_array();
			writer.integer(10);
			writer.number(2.5);
			writer.boolean(true);
			writer.string("ok");
			writer.end_array();
			writer.end_object();

			const std::string text = writer.finish();
			CHECK(text.find("-9223372036854775808") != std::string::npos);
			CHECK(text.find("18446744073709551615") != std::string::npos);
			if (pretty)
			{
				CHECK(text.find('\n') != std::string::npos);
			}
			else
			{
				CHECK(text.find('\n') == std::string::npos);
			}

			const JsonDocument document = parse_json(text, "roundtrip.json");
			const JsonValue root = document.root();
			CHECK(root.string("name") == "Labrador");
			CHECK(root.string("escaped") == "line1\n\"quoted\"\t\\slash");
			CHECK(root.has("int_min"));
			CHECK(root.has("uint_max"));
			CHECK(root.integer("level") == -7);
			CHECK(root.integer("score") == 42000);
			CHECK(root.number("volume") == doctest::Approx(0.75f));
			CHECK_FALSE(root.boolean("muted"));
			CHECK(root.has("note"));

			const JsonValue values = root.array("values");
			REQUIRE(values.size() == 4);
			CHECK(values.at(0).as_integer() == 10);
			CHECK(values.at(1).as_number() == doctest::Approx(2.5f));
			CHECK(values.at(2).as_boolean());
			CHECK(values.at(3).as_string() == "ok");
			CHECK_THROWS_AS(values.at(3).as_integer(), std::runtime_error);
			CHECK_THROWS_AS(values.at(3).as_number(), std::runtime_error);
			CHECK_THROWS_AS(values.at(3).as_boolean(), std::runtime_error);
		}
	}

	TEST_CASE("JsonWriter rejects non-finite numbers and malformed structure")
	{
		JsonWriter writer;
		writer.begin_object();
		writer.key("bad");
		CHECK_THROWS_AS(writer.number(std::numeric_limits<double>::quiet_NaN()),
			std::invalid_argument);
		CHECK_THROWS_AS(writer.number(std::numeric_limits<double>::infinity()),
			std::invalid_argument);
		CHECK_THROWS_AS(writer.number(-std::numeric_limits<double>::infinity()),
			std::invalid_argument);
		CHECK_THROWS_AS(writer.end_object(), std::logic_error);
		writer.integer(1);
		CHECK_THROWS_AS(writer.integer(2), std::logic_error);
		CHECK_THROWS_AS(writer.end_array(), std::logic_error);
		CHECK_THROWS_AS(writer.finish(), std::logic_error);
		writer.end_object();
		CHECK_FALSE(writer.finish().empty());
		CHECK_THROWS_AS(writer.finish(), std::logic_error);
		CHECK_THROWS_AS(writer.begin_object(), std::logic_error);

		JsonWriter empty;
		CHECK_THROWS_AS(empty.key("x"), std::logic_error);
		CHECK_THROWS_AS(empty.finish(), std::logic_error);
		CHECK_THROWS_AS(empty.end_object(), std::logic_error);
		CHECK_THROWS_AS(empty.end_array(), std::logic_error);

		JsonWriter arr;
		arr.begin_array();
		CHECK_THROWS_AS(arr.key("k"), std::logic_error);
		CHECK_THROWS_AS(arr.finish(), std::logic_error);

		JsonWriter obj;
		obj.begin_object();
		obj.key("a");
		CHECK_THROWS_AS(obj.key("b"), std::logic_error);
		CHECK_THROWS_AS(obj.finish(), std::logic_error);
	}

	TEST_CASE("write_json_file creates parent directories and round-trips UTF-8 JSON")
	{
		const labrador_tests::ScratchFolder scratch("json_write_test");
		const std::filesystem::path target =
			scratch.path() / labrador::path_from_utf8("caf\xC3\xA9") /
			labrador::path_from_utf8("save_\xC3\xA9.json");
		const std::string utf8_path = labrador::path_to_utf8(target);

		JsonWriter writer(true);
		writer.begin_object();
		writer.key("player");
		writer.string("Ren\xC3\xA9");
		writer.key("best");
		writer.integer(99);
		writer.end_object();

		JsonWriter moved(std::move(writer));
		write_json_file(utf8_path.c_str(), moved.finish());

		const JsonDocument loaded = read_json_file(utf8_path.c_str());
		CHECK(loaded.root().string("player") == "Ren\xC3\xA9");
		CHECK(loaded.root().integer("best") == 99);

		CHECK_THROWS_AS(write_json_file(nullptr, "{}"), std::invalid_argument);
		CHECK_THROWS_AS(write_json_file("", "{}"), std::invalid_argument);
		const std::string dir_path = labrador::path_to_utf8(scratch.path()) + "/";
		CHECK_THROWS_AS(write_json_file(dir_path.c_str(), "{}"), std::invalid_argument);
		const std::filesystem::path existing_subdir = scratch.path() / "existing_dir";
		std::filesystem::create_directory(existing_subdir);
		const std::string existing_dir = labrador::path_to_utf8(existing_subdir);
		CHECK_THROWS_AS(write_json_file(existing_dir.c_str(), "{}"), std::runtime_error);
		for (const std::filesystem::directory_entry& entry :
			std::filesystem::directory_iterator(scratch.path()))
		{
			CHECK(entry.path().filename().string().find(".tmp.") == std::string::npos);
		}

		// Overwriting replaces cleanly without leaving a sibling temp file.
		write_json_file(utf8_path.c_str(), R"({"player":"Grace","best":100})");
		const JsonDocument overwritten = read_json_file(utf8_path.c_str());
		CHECK(overwritten.root().string("player") == "Grace");
		CHECK(overwritten.root().integer("best") == 100);
		size_t file_count = 0;
		for (const std::filesystem::directory_entry& entry :
			std::filesystem::directory_iterator(target.parent_path()))
		{
			(void)entry;
			++file_count;
		}
		CHECK(file_count == 1u);
	}

	TEST_CASE("JsonWriter accepts default-constructed empty string_view")
	{
		JsonWriter writer(false);
		writer.begin_object();
		writer.key(std::string_view{});
		writer.string(std::string_view{});
		writer.end_object();
		CHECK(writer.finish() == R"({"":""})");
	}

	TEST_CASE("JsonWriter rejects invalid UTF-8 and write_json_file rejects dot paths")
	{
		JsonWriter writer(false);
		writer.begin_object();
		CHECK_THROWS_AS(writer.key(std::string_view("\xC3", 1)),
			std::invalid_argument);
		writer.key("ok");
		CHECK_THROWS_AS(writer.string(std::string_view("\xFF", 1)),
			std::invalid_argument);
		// Valid literal U+FFFD remains accepted.
		CHECK_NOTHROW(writer.string("\xEF\xBF\xBD"));
		writer.end_object();
		CHECK(writer.finish() == "{\"ok\":\"\xEF\xBF\xBD\"}");

		CHECK_THROWS_AS(write_json_file(".", "{}"), std::invalid_argument);
		CHECK_THROWS_AS(write_json_file("..", "{}"), std::invalid_argument);
		CHECK_THROWS_AS(write_json_file("dir/.", "{}"), std::invalid_argument);
		CHECK_THROWS_AS(write_json_file("dir/..", "{}"), std::invalid_argument);
	}
}
