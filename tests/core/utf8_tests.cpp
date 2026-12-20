#include <doctest/doctest.h>

#include "engine/core/utf8.h"

#include <string>

using namespace labrador;

namespace
{
	std::string encoded(char32_t code_point)
	{
		std::string text;
		append_utf8(text, code_point);
		return text;
	}
}

TEST_CASE("UTF-8 encoding uses one to four bytes at each boundary")
{
	CHECK(encoded(U'A') == "A");
	CHECK(encoded(0x7Fu) == "\x7F");
	CHECK(encoded(0x80u) == "\xC2\x80");
	CHECK(encoded(0x7FFu) == "\xDF\xBF");
	CHECK(encoded(0x800u) == "\xE0\xA0\x80");
	CHECK(encoded(0xFFFFu) == "\xEF\xBF\xBF");
	CHECK(encoded(0x10000u) == "\xF0\x90\x80\x80");
	CHECK(encoded(0x10FFFFu) == "\xF4\x8F\xBF\xBF");
}

TEST_CASE("UTF-8 encoding replaces surrogates and values past U+10FFFF")
{
	const std::string replacement = "\xEF\xBF\xBD";
	CHECK(encoded(0xD800u) == replacement);
	CHECK(encoded(0xDFFFu) == replacement);
	CHECK(encoded(0x110000u) == replacement);
	CHECK(encoded(0xD7FFu) == "\xED\x9F\xBF");
	CHECK(encoded(0xE000u) == "\xEE\x80\x80");
}

TEST_CASE("UTF-8 encoding appends to what the text already holds")
{
	std::string text = "x";
	append_utf8(text, 0xE9u);
	append_utf8(text, U'y');
	CHECK(text == "x\xC3\xA9y");
}

TEST_CASE("UTF-8 decoding returns U+FFFD without advancing at or past end")
{
	const std::string text = "A";
	std::size_t index = 1u;
	CHECK(next_utf8_code_point(text, index) == 0xFFFDu);
	CHECK(index == 1u);
	index = 5u;
	CHECK(next_utf8_code_point(text, index) == 0xFFFDu);
	CHECK(index == 5u);
}

TEST_CASE("UTF-8 decoding reads valid one-to-four-byte sequences")
{
	const std::string text = "A\xC3\xA9\xE2\x82\xAC\xF0\x90\x80\x80";
	std::size_t index = 0u;
	CHECK(next_utf8_code_point(text, index) == U'A');
	CHECK(index == 1u);
	CHECK(next_utf8_code_point(text, index) == 0xE9u);
	CHECK(index == 3u);
	CHECK(next_utf8_code_point(text, index) == 0x20ACu);
	CHECK(index == 6u);
	CHECK(next_utf8_code_point(text, index) == 0x10000u);
	CHECK(index == 10u);
}

TEST_CASE("UTF-8 decoding follows MultiByteToWideChar ill-formed sequence boundaries")
{
	std::size_t index = 0u;
	CHECK(next_utf8_code_point("\xE0\x80\xAF", index) == 0xFFFDu);
	CHECK(index == 2u);
	CHECK(next_utf8_code_point("\xE0\x80\xAF", index) == 0xFFFDu);
	CHECK(index == 3u);

	index = 0u;
	CHECK(next_utf8_code_point("\xED\xA0\x80", index) == 0xFFFDu);
	CHECK(index == 2u);
	CHECK(next_utf8_code_point("\xED\xA0\x80", index) == 0xFFFDu);
	CHECK(index == 3u);

	index = 0u;
	CHECK(next_utf8_code_point("\x80", index) == 0xFFFDu);
	CHECK(index == 1u);
}
