#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace labrador
{
	// Appends `code_point` to `text` as UTF-8, in one to four bytes.
	//
	// A surrogate (U+D800 to U+DFFF) or a value past U+10FFFF is not a
	// character, so it is appended as U+FFFD REPLACEMENT CHARACTER: one that
	// arrived broken stays visible as broken rather than silently missing.
	// The keyboard's typed text and render/text_encoding.h's narrowing share
	// this one encoder, so the two cannot disagree about a byte.
	void append_utf8(std::string& text, char32_t code_point);

	// Decodes one UTF-8 code point starting at `utf8[index]` and advances
	// `index` past the consumed sequence (at least one byte when
	// `index < utf8.size()`; returns U+FFFD without advancing when
	// `index >= utf8.size()`). Ill-formed sequences yield U+FFFD following the
	// MultiByteToWideChar-compatible boundary rule shared with
	// render/text_encoding.h's widen() (a rejected second continuation byte is
	// consumed with its lead byte as one replacement character).
	char32_t next_utf8_code_point(std::string_view utf8, std::size_t& index);
}
