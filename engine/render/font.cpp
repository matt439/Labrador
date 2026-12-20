#include "engine/render/font.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace labrador
{
	namespace
	{
		// A character in a message, without assuming it is printable. The
		// commonest one to report is exactly the one a terminal cannot show.
		std::string describe(char32_t character)
		{
			const char* digits = "0123456789ABCDEF";
			const unsigned int value = static_cast<unsigned int>(character);

			std::string text;
			// Four digits at least, which is how a code point is written, and
			// more only when the character needs them.
			for (int shift = 28; shift >= 0; shift -= 4)
			{
				const unsigned int nibble =
					(value >> shift) & 0xFu;
				if (text.empty() && nibble == 0 && shift >= 16)
				{
					continue;
				}
				text += digits[nibble];
			}
			return "U+" + text;
		}
	}

	Font::Font(TextureHandle atlas, std::vector<Glyph> glyphs,
		float line_spacing)
		: glyphs_(std::move(glyphs)), atlas_(atlas),
		line_spacing_(line_spacing)
	{
		std::sort(this->glyphs_.begin(), this->glyphs_.end(),
			[](const Glyph& left, const Glyph& right)
			{
				return left.character < right.character;
			});
	}

	const Glyph* Font::find(char32_t character) const
	{
		// A binary search, which is what makes the lookup affordable on the
		// frame path: a HUD line is a few dozen of these and an atlas is a
		// hundred glyphs, so the alternative is a few thousand comparisons per
		// string per view per frame.
		const std::vector<Glyph>::const_iterator found = std::lower_bound(
			this->glyphs_.begin(), this->glyphs_.end(), character,
			[](const Glyph& glyph, char32_t sought)
			{
				return glyph.character < sought;
			});

		if (found == this->glyphs_.end() || found->character != character)
		{
			return nullptr;
		}
		return &*found;
	}

	const Glyph& Font::drawn(char32_t character) const
	{
		const Glyph* glyph = this->find(character);
		if (glyph != nullptr)
		{
			return *glyph;
		}

		if (this->stand_in_ >= 0)
		{
			return this->glyphs_[static_cast<size_t>(this->stand_in_)];
		}

		// Reachable only for a font nobody installed a stand-in on, which the
		// resource factory does to every font it loads that has a candidate.
		// An atlas with neither a question mark nor a space is not a text font.
		throw std::runtime_error("This font has no glyph for " +
			describe(character) + " and no stand-in to draw instead.");
	}

	void Font::set_stand_in(char32_t character)
	{
		const Glyph* glyph = this->find(character);
		if (glyph == nullptr)
		{
			throw std::out_of_range("This font has no glyph for " +
				describe(character) + ", so it cannot stand in for one.");
		}
		this->stand_in_ =
			static_cast<int>(glyph - this->glyphs_.data());
	}

	namespace
	{
		// Matches Font::is_blank: the C standard's six whitespace characters.
		bool is_blank_character(char32_t character)
		{
			return character == U' ' || character == U'\t' ||
				character == U'\v' || character == U'\f' ||
				character == U'\n' || character == U'\r';
		}

		template <typename TextView>
		Vector2F measure_text_impl(const Font& font, TextView text)
		{
			Vector2F extent = Vector2F::zero;

			font.for_each_glyph(text,
				[&extent, &font](const Glyph& glyph, const Vector2F& pen)
				{
					const float width = static_cast<float>(glyph.subrect.width);

					// A LINE IS AT LEAST A LINE TALL. Measuring a line of full
					// stops as four pixels high would collapse every layout that
					// stacks measured text, so the glyph's own extent only wins
					// when it is the taller of the two. Whitespace wide enough to
					// be reported at all contributes the line spacing and nothing
					// of its own - it has no ink to be tall.
					float height = static_cast<float>(glyph.subrect.height) +
						glyph.y_offset;
					height = is_blank_character(glyph.character)
						? font.line_spacing()
						: (height > font.line_spacing() ? height
							: font.line_spacing());

					const float right = pen.x + width;
					const float bottom = pen.y + height;
					if (right > extent.x)
					{
						extent.x = right;
					}
					if (bottom > extent.y)
					{
						extent.y = bottom;
					}
				});

			return extent;
		}

		template <typename StringType, typename TextView, typename DecodeFn,
			typename WalkFn>
		StringType wrap_text_impl(TextView text, float width,
			DecodeFn decode_next, WalkFn walk_glyph)
		{
			if (!std::isfinite(width) || width <= 0.0f)
			{
				throw std::invalid_argument(
					"Text wrap width must be finite and greater than zero.");
			}

			StringType wrapped(text);
			using CharType = typename StringType::value_type;
			float x = 0.0f;
			float y = 0.0f;
			float line_right = 0.0f;
			size_t last_space = TextView::npos;
			size_t index = 0;
			const auto measure_right = [&line_right](const Glyph& glyph,
				const Vector2F& pen)
				{
					const float right = pen.x +
						static_cast<float>(glyph.subrect.width);
					if (right > line_right)
					{
						line_right = right;
					}
				};

			while (index < wrapped.size())
			{
				const size_t char_start = index;
				const char32_t character = decode_next(wrapped, index);
				if (character == U' ')
				{
					last_space = char_start;
				}
				walk_glyph(character, x, y, measure_right);

				if (character == U'\n')
				{
					x = 0.0f;
					y = 0.0f;
					line_right = 0.0f;
					last_space = TextView::npos;
				}
				else if (line_right > width && last_space != TextView::npos)
				{
					wrapped[last_space] = static_cast<CharType>('\n');
					index = last_space + 1;
					x = 0.0f;
					y = 0.0f;
					line_right = 0.0f;
					last_space = TextView::npos;
					// Replay only the current word from its new origin: bearing
					// clamps and float rounding cannot be rebased. The replay has
					// no spaces, so each unit is visited at most twice overall.
				}
			}
			return wrapped;
		}
	}

	Vector2F Font::measure(std::wstring_view text) const
	{
		return measure_text_impl(*this, text);
	}

	Vector2F Font::measure(std::string_view utf8) const
	{
		return measure_text_impl(*this, utf8);
	}

	std::wstring Font::wrap(std::wstring_view text, float width) const
	{
		return wrap_text_impl<std::wstring>(text, width,
			[](std::wstring_view s, size_t& index) -> char32_t
			{
				return static_cast<char32_t>(s[index++]);
			},
			[this](char32_t character, float& x, float& y, auto& action)
			{
				this->walk_glyph(character, x, y, action);
			});
	}

	std::string Font::wrap(std::string_view utf8, float width) const
	{
		return wrap_text_impl<std::string>(utf8, width,
			[](std::string_view s, size_t& index) -> char32_t
			{
				return next_utf8_code_point(s, index);
			},
			[this](char32_t character, float& x, float& y, auto& action)
			{
				this->walk_glyph(character, x, y, action);
			});
	}

	size_t Font::first_unrenderable(std::wstring_view text) const
	{
		for (size_t i = 0; i < text.size(); i++)
		{
			const char32_t character = static_cast<char32_t>(text[i]);

			if (is_layout_control(character))
			{
				continue;
			}

			if (this->find(character) == nullptr)
			{
				return i;
			}
		}
		return std::wstring_view::npos;
	}

	size_t Font::first_unrenderable(std::string_view utf8) const
	{
		size_t index = 0;
		while (index < utf8.size())
		{
			const size_t char_start = index;
			const char32_t character = next_utf8_code_point(utf8, index);
			if (is_layout_control(character))
			{
				continue;
			}
			if (this->find(character) == nullptr)
			{
				return char_start;
			}
		}
		return std::string_view::npos;
	}
}
