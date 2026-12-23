#pragma once

#include "engine/core/utf8.h"
#include "engine/math/rectanglei.h"
#include "engine/math/vector2f.h"
#include "engine/render/renderer.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// A font, as engine data.
//
// WHY IT IS ENGINE DATA AND NOT A PHANTOM TYPE. Leave a Font to the backend
// and the pen arithmetic, the glyph table, the line spacing and the
// measurement of every string this engine draws sit inside whatever library
// that backend links. A second backend then has to find or write all of it
// again with no way to check its answers match, because the answers are
// nowhere written down.
//
// So a Font is what a SpriteSheet already is: engine data over a
// TextureHandle. The atlas is still the backend's - it is a texture, and only
// the backend knows what one of those is - but where each glyph sits in it,
// how far the pen moves and how tall a line is are the engine's, in this file,
// in arithmetic a backend cannot get wrong because it never performs any of
// it. Texture remains phantom; Font does not.
//
// THE ARITHMETIC IS DirectXTK'S, DELIBERATELY AND EXACTLY. Every quirk below
// is SpriteFont::Impl::ForEachGlyph's, unchanged, and RenderPixelTests pins
// what they produce. They are written down here rather than merely
// reproduced, so the next person to simplify one is doing it on purpose:
//
//   - x_advance is an ADJUSTMENT to the advance, not the advance. The pen
//     moves by the glyph's width plus x_advance, so a negative value - which
//     most glyphs in the template's atlas have - is normal and not corruption.
//   - x_offset is a left bearing, and it DOES accumulate: for_each_glyph adds
//     it to the running pen and then advances from there, so glyph N's bearing
//     is inside glyph N+1's position. The walk and measure() agree because
//     both do this, so a change to one is a change to both.
//   - a whitespace glyph no larger than one texel in both axes steps the pen
//     and draws nothing. MakeSpriteFont writes exactly such a glyph for U+0020,
//     and it is not required to be transparent.
//   - a line is the taller of the glyph's own extent and the font's line
//     spacing, so a line of full stops measures as tall as a line of capitals.
//
// WHAT THE WALK DOES NOT DO, AND SO WHICH LANGUAGES IT CAN DRAW. It places
// one glyph per code unit of a std::wstring, left to right, and moves the pen
// by that glyph alone. There is no kerning between pairs, no ligature or
// shaping, no right-to-left or bidirectional ordering, no combining mark
// placed over the character before it (a mark is a glyph of its own that
// steps the pen), and no line break but U+000A. A script whose characters
// each draw as one precomposed glyph is in reach given an atlas that holds
// them: Latin with precomposed accents, Greek, Cyrillic, and Chinese,
// Japanese kana and kanji, and Korean Hangul syllables. Arabic, Hebrew, the
// Indic scripts, Thai, decomposed accents and emoji are not.
//
// A character outside the basic plane is not supported by the wide-string walk.
// widen() makes it two UTF-16 code units on every platform, neither of which is
// a character, so it draws as two stand-ins (a wide literal in source is
// different: wchar_t is 16 bits under MSVC and 32 under clang, so the browser
// build holds such a literal as one unit and draws one stand-in where Windows
// draws two). The zero-allocation UTF-8 std::string_view overloads
// (for_each_glyph, measure, wrap, first_unrenderable) decode UTF-8 directly to
// char32_t code points, so a non-BMP character is treated as one code point
// rather than two surrogates.
//
// ONE THING UPSTREAM HAS THAT THIS DOES NOT. SpriteFont's walk takes an
// ignoreWhitespace flag; both callers in this engine want the same value, so
// there is no flag (T3). MeasureDrawBounds, the upstream caller that wants the
// other value, has no counterpart here.

namespace labrador
{
	// One character's cell in a font's atlas.
	//
	// Public fields and no accessors: this is a record read straight out of a
	// file, and the four numbers beside the rectangle are the only reason a
	// glyph is not just a rectangle.
	struct Glyph
	{
		char32_t character = 0;

		// Where in the atlas, in texels.
		RectangleI subrect;

		// Added to the pen before drawing, and carried forward with it: the
		// walk writes it into the pen variable itself and nothing takes it out
		// again. See the paragraph at the top of this file.
		float x_offset = 0.0f;

		// Added to the line's y before drawing, and not carried forward.
		float y_offset = 0.0f;

		// Added to the glyph's width to make the step to the next pen
		// position. Usually negative - see the file header.
		float x_advance = 0.0f;
	};

	class Font
	{
	public:
		// `glyphs` need not be sorted; this sorts them, because the lookup is a
		// binary search and a file is not obliged to be in order.
		Font(TextureHandle atlas, std::vector<Glyph> glyphs,
			float line_spacing);

		// The texture every glyph is cut from. A handle, so a device loss that
		// empties the slot and a reload that refills it are invisible here -
		// which is why a Font is not itself a device resource.
		TextureHandle atlas() const { return this->atlas_; }

		float line_spacing() const { return this->line_spacing_; }

		// The glyph the font has for `character`, with no substitution, or
		// nullptr. This is the question can_render asks of every character
		// that is looked up at all - which is every character but the two
		// is_layout_control names.
		const Glyph* find(char32_t character) const;

		bool contains(char32_t character) const
		{
			return this->find(character) != nullptr;
		}

		// The glyph to draw for `character`: its own, or the stand-in.
		//
		// Throws std::runtime_error naming the character when the font has
		// neither - which is a font with no stand-in installed, and means an
		// atlas that is not a text font at all.
		const Glyph& drawn(char32_t character) const;

		// What `drawn` falls back to. Throws std::out_of_range naming the
		// character if the font has no glyph for it, which is the throw the
		// stand-in exists to prevent and so must not itself cause.
		void set_stand_in(char32_t character);

		// The unscaled extent of `text`: the width of the longest line, and the
		// bottom of the lowest one. Both wide and zero-allocation UTF-8 views
		// use the same glyph walk.
		Vector2F measure(std::wstring_view text) const;
		Vector2F measure(std::string_view utf8) const;

		// An owned copy with selected U+0020 spaces replaced by LF so each line
		// fits width under measure(), except a word with no space that is wider
		// by itself. Width is in unscaled font texels, finite and greater than
		// zero; otherwise throws std::invalid_argument, even for empty text.
		//
		// Other units and unselected spaces are preserved. LF starts a new line;
		// CR is ignored by the walk and preserved. Leading, trailing and repeated
		// spaces can become empty lines at narrow widths. Tabs, other whitespace
		// and hyphens are not break points. Unspaced scripts are left unbroken:
		// the glyph walk supplies no language-aware line-breaking rules.
		// Glyph lookup uses drawn()'s stand-in or throw behavior, as measure does.
		// Recompute when text, font or width changes, rather than every frame.
		std::wstring wrap(std::wstring_view text, float width) const;
		std::string wrap(std::string_view utf8, float width) const;

		// Where the first character with no glyph of its own is, or npos.
		// The wide overload reports the UTF-16 unit index; the UTF-8 overload
		// reports the starting byte index of the unrenderable code point.
		//
		// LAYOUT CONTROLS ARE NOT LOOKED UP, HERE OR ANYWHERE. No atlas holds
		// a glyph for U+000A, because the walk below answers a line feed
		// itself before it ever looks a character up. So asking the atlas
		// about one would condemn every string with a newline in it - and a
		// caller asking "will this string draw" about text it has laid out in
		// two lines wants "yes", which is also the truth.
		size_t first_unrenderable(std::wstring_view text) const;
		size_t first_unrenderable(std::string_view utf8) const;

		// The pen walk measure() above and every draw_text share. first_
		// unrenderable does not: it walks the string against the glyph table
		// and never moves a pen.
		//
		// `action` is called as action(glyph, pen) for each glyph that is to be
		// drawn, where pen.x is the pen position with the glyph's left bearing
		// already added and pen.y is the TOP OF THE LINE - the glyph's own
		// y_offset is not in it, because measurement and drawing want it at
		// different moments. Whitespace that draws nothing is not reported.
		//
		// A template, and therefore in the header, because it is the one piece
		// of this file the frame path walks: a HUD redraws every string it
		// shows every frame, and an out-of-line call plus an indirection per
		// glyph is a cost T8 does not ask anyone to pay for a callback that is
		// always one of two lambdas.
		template <typename Action>
		void for_each_glyph(std::wstring_view text, Action action) const
		{
			float x = 0.0f;
			float y = 0.0f;

			for (size_t i = 0; i < text.size(); i++)
			{
				const char32_t character =
					static_cast<char32_t>(text[i]);
				this->walk_glyph(character, x, y, action);
			}
		}

		// Zero-allocation UTF-8 overload: decodes each UTF-8 sequence directly
		// to char32_t via next_utf8_code_point() without widening to wstring.
		template <typename Action>
		void for_each_glyph(std::string_view utf8, Action action) const
		{
			float x = 0.0f;
			float y = 0.0f;
			std::size_t index = 0;

			while (index < utf8.size())
			{
				const char32_t character = next_utf8_code_point(utf8, index);
				this->walk_glyph(character, x, y, action);
			}
		}

	private:
		template <typename TextView>
		Vector2F measure_text(TextView text) const;

		template <typename StringType, typename TextView, typename DecodeFn>
		StringType wrap_text(TextView text, float width,
			DecodeFn decode_next) const;

		// Continue the same pen walk for one unit. Action is the public entry's
		// existing copy, or wrap's local callback, and is never copied here.
		template <typename Action>
		void walk_glyph(char32_t character, float& x, float& y,
			Action& action) const
		{
			// Layout, not glyphs. Neither of the two is ever looked up,
			// which is the fact first_unrenderable has to agree with -
			// hence one definition of the set rather than two.
			if (is_layout_control(character))
			{
				if (character == U'\n')
				{
					x = 0.0f;
					y += this->line_spacing_;
				}
				return;
			}

			const Glyph& glyph = this->drawn(character);

			x += glyph.x_offset;
			if (x < 0.0f)
			{
				x = 0.0f;
			}

			// A space steps the pen and marks nothing. The test is on the
			// character asked for rather than on the glyph found, so a tab
			// no font has draws the stand-in - a question mark is wider
			// than a texel, and the stand-in is meant to be seen.
			if (!is_blank(character) || glyph.subrect.width > 1 ||
				glyph.subrect.height > 1)
			{
				action(glyph, Vector2F(x, y));
			}

			x += static_cast<float>(glyph.subrect.width) + glyph.x_advance;
		}

		// The characters that position text rather than being drawn in it.
		// The walk consumes both without a lookup, so no font is ever asked
		// for a glyph for either, and nothing that reports on the atlas may
		// ask about one.
		static bool is_layout_control(char32_t character)
		{
			return character == U'\n' || character == U'\r';
		}

		// The whitespace the walk skips.
		//
		// SPELT OUT RATHER THAN ASKED OF <cwctype>. SpriteFont asks iswspace,
		// which answers by the process's current C locale - so which characters
		// step the pen without drawing would depend on whether anything in the
		// process had ever called setlocale, and a client that localised its
		// number formatting could move its own text. This set is the C
		// standard's six white-space characters, whatever the locale.
		static bool is_blank(char32_t character)
		{
			return character == U' ' || character == U'\t' ||
				character == U'\v' || character == U'\f' ||
				character == U'\n' || character == U'\r';
		}

		std::vector<Glyph> glyphs_;
		TextureHandle atlas_;
		float line_spacing_ = 0.0f;

		// Index into glyphs_, or -1. Not a pointer: the vector is sorted in the
		// constructor and never changes afterwards, but an index says plainly
		// that this refers to a slot in it.
		int stand_in_ = -1;
	};
}
