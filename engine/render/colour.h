#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace labrador
{
	namespace detail
	{
		// Colour's constructors clamp, and they are constexpr so that the
		// palette below costs no initialisation at all. NaN maps to 0, as
		// anything below 0 does, so a 0/0 channel from Colour division is in
		// [0, 1] like every other channel.
		constexpr float clamp01(float value)
		{
			return !(value > 0.0f) ? 0.0f : (value > 1.0f ? 1.0f : value);
		}
	}

	// An RGBA colour, each channel clamped to [0, 1].
	//
	// NOT IN LabradorMath, whose job is shapes and vectors and which is documented
	// as depending on nothing. A colour is not geometry - it is what a renderer
	// tints a sprite with - so it lives here, and so does the palette.
	struct Colour
	{
		float r = 0.0f;
		float g = 0.0f;
		float b = 0.0f;
		float a = 0.0f;

		constexpr Colour() = default;
		constexpr Colour(const Colour&) = default;
		constexpr Colour(float r, float g, float b)
			: Colour(r, g, b, 1.0f) {}
		constexpr Colour(float r, float g, float b, float a)
			: r(detail::clamp01(r)), g(detail::clamp01(g)),
			  b(detail::clamp01(b)), a(detail::clamp01(a)) {}
		constexpr Colour(int r, int g, int b, int a = 255)
			: Colour(static_cast<float>(r) / 255.0f,
				static_cast<float>(g) / 255.0f,
				static_cast<float>(b) / 255.0f,
				static_cast<float>(a) / 255.0f) {}
		// Uses set_from_hex's syntax and opaque-black fallback. Prefer
		// colour_from_hex() for checked parsing that reports invalid strings.
		explicit Colour(const std::string& hex);

		Colour& operator=(const Colour&) = default;

		bool operator==(const Colour& other) const;
		bool operator!=(const Colour& other) const;

		Colour& operator+=(const Colour& other);
		Colour& operator-=(const Colour& other);
		Colour& operator*=(const Colour& other);
		Colour& operator*=(float scalar);
		Colour& operator/=(const Colour& other);
		Colour& operator/=(float scalar);

		// Assigns the whole colour from `hex`: RRGGBB or RRGGBBAA, hex digits of
		// either case and no leading '#'. Any other string makes it opaque
		// black. There are no per-channel accessors or setters beside this: the
		// fields are the interface, and a whole colour is assigned, not four
		// channels.
		void set_from_hex(const std::string& hex);

		// Returns this colour with its alpha channel replaced and clamped to
		// [0, 1] (NaN maps to 0). RGB channels are left untouched (straight
		// alpha); for premultiplied blending use premultiplied().
		constexpr Colour with_alpha(float alpha) const noexcept
		{
			return Colour(this->r, this->g, this->b, alpha);
		}

		// Returns RGB multiplied by alpha (for premultiplied DrawList blending).
		constexpr Colour premultiplied() const noexcept
		{
			return Colour(this->r * this->a, this->g * this->a,
				this->b * this->a, this->a);
		}

		// Replaces alpha (clamped to [0, 1], NaN -> 0) and multiplies RGB by it
		// for premultiplied DrawList blending.
		constexpr Colour premultiplied(float alpha) const noexcept
		{
			const float clamped = detail::clamp01(alpha);
			return Colour(this->r * clamped, this->g * clamped,
				this->b * clamped, clamped);
		}

		// The CSS named colours. Declared here and defined once in colour.cpp,
		// constant-initialised, so there is one set however many translation
		// units include this header.
		//
		// CONVENTIONS names `Colour::white` as what a constant looks like.
		static const Colour alice_blue;
		static const Colour antique_white;
		static const Colour aqua;
		static const Colour aquamarine;
		static const Colour azure;
		static const Colour beige;
		static const Colour bisque;
		static const Colour black;
		static const Colour blanched_almond;
		static const Colour blue;
		static const Colour blue_violet;
		static const Colour brown;
		static const Colour burlywood;
		static const Colour cadet_blue;
		static const Colour chartreuse;
		static const Colour chocolate;
		static const Colour coral;
		static const Colour cornflower_blue;
		static const Colour cornsilk;
		static const Colour crimson;
		static const Colour cyan;
		static const Colour dark_blue;
		static const Colour dark_cyan;
		static const Colour dark_goldenrod;
		static const Colour dark_gray;
		static const Colour dark_green;
		static const Colour dark_grey;
		static const Colour dark_khaki;
		static const Colour dark_magenta;
		static const Colour dark_olive_green;
		static const Colour dark_orange;
		static const Colour dark_orchid;
		static const Colour dark_red;
		static const Colour dark_salmon;
		static const Colour dark_sea_green;
		static const Colour dark_slate_blue;
		static const Colour dark_slate_gray;
		static const Colour dark_slate_grey;
		static const Colour dark_turquoise;
		static const Colour dark_violet;
		static const Colour deep_pink;
		static const Colour deep_sky_blue;
		static const Colour dim_gray;
		static const Colour dim_grey;
		static const Colour dodger_blue;
		static const Colour fire_brick;
		static const Colour floral_white;
		static const Colour forest_green;
		static const Colour fuchsia;
		static const Colour gainsboro;
		static const Colour ghost_white;
		static const Colour gold;
		static const Colour goldenrod;
		static const Colour gray;
		static const Colour green;
		static const Colour green_yellow;
		static const Colour grey;
		static const Colour honeydew;
		static const Colour hot_pink;
		static const Colour indian_red;
		static const Colour indigo;
		static const Colour ivory;
		static const Colour khaki;
		static const Colour lavender;
		static const Colour lavender_blush;
		static const Colour lawn_green;
		static const Colour lemon_chiffon;
		static const Colour light_blue;
		static const Colour light_coral;
		static const Colour light_cyan;
		static const Colour light_goldenrod_yellow;
		static const Colour light_gray;
		static const Colour light_green;
		static const Colour light_grey;
		static const Colour light_pink;
		static const Colour light_salmon;
		static const Colour light_sea_green;
		static const Colour light_sky_blue;
		static const Colour light_slate_gray;
		static const Colour light_slate_grey;
		static const Colour light_steel_blue;
		static const Colour light_yellow;
		static const Colour lime;
		static const Colour lime_green;
		static const Colour linen;
		static const Colour magenta;
		static const Colour maroon;
		static const Colour medium_aquamarine;
		static const Colour medium_blue;
		static const Colour medium_orchid;
		static const Colour medium_purple;
		static const Colour medium_sea_green;
		static const Colour medium_slate_blue;
		static const Colour medium_spring_green;
		static const Colour medium_turquoise;
		static const Colour medium_violet_red;
		static const Colour midnight_blue;
		static const Colour mint_cream;
		static const Colour misty_rose;
		static const Colour moccasin;
		static const Colour navajo_white;
		static const Colour navy;
		static const Colour old_lace;
		static const Colour olive;
		static const Colour olive_drab;
		static const Colour orange;
		static const Colour orange_red;
		static const Colour orchid;
		static const Colour pale_goldenrod;
		static const Colour pale_green;
		static const Colour pale_turquoise;
		static const Colour pale_violet_red;
		static const Colour papaya_whip;
		static const Colour peach_puff;
		static const Colour peru;
		static const Colour pink;
		static const Colour plum;
		static const Colour powder_blue;
		static const Colour purple;
		static const Colour rebecca_purple;
		static const Colour red;
		static const Colour rosy_brown;
		static const Colour royal_blue;
		static const Colour saddle_brown;
		static const Colour salmon;
		static const Colour sandy_brown;
		static const Colour sea_green;
		static const Colour seashell;
		static const Colour sienna;
		static const Colour silver;
		static const Colour sky_blue;
		static const Colour slate_blue;
		static const Colour slate_gray;
		static const Colour slate_grey;
		static const Colour snow;
		static const Colour spring_green;
		static const Colour steel_blue;
		static const Colour tan;
		static const Colour teal;
		static const Colour thistle;
		static const Colour tomato;
		static const Colour turquoise;
		static const Colour violet;
		static const Colour wheat;
		static const Colour white;
		static const Colour white_smoke;
		static const Colour yellow;
		static const Colour yellow_green;

		// Not one of the 148 CSS named colours above (excluded from colour_from_name).
		static const Colour transparent;

	private:
		// Restores the [0, 1] invariant after the compound operators.
		void clamp_colours();
	};

	Colour operator+ (const Colour& left, const Colour& right);
	Colour operator- (const Colour& left, const Colour& right);
	Colour operator* (const Colour& left, const Colour& right);
	Colour operator* (const Colour& colour, float scalar);
	Colour operator/ (const Colour& left, const Colour& right);
	Colour operator/ (const Colour& colour, float scalar);
	Colour operator* (float scalar, const Colour& colour);

	// Looks up one of the 148 CSS names above, spelt as content files spell
	// them (SCREAMING_SNAKE - "DARK_SLATE_GREY" for dark_slate_grey).
	// Colour::transparent is not in the table. Returns nothing for a name that
	// is not one of them; the caller decides whether that is a default or an
	// error.
	std::optional<Colour> colour_from_name(std::string_view name);

	// Parses exactly RRGGBB or RRGGBBAA using hex digits of either case.
	// No '#', '0x', whitespace or shortened forms are accepted. Six digits
	// are opaque; the final pair of eight digits is straight alpha (00 is
	// transparent, ff opaque). Channels are byte values divided by 255.
	// Returns nothing for malformed input, including an embedded null.
	std::optional<Colour> colour_from_hex(std::string_view hex);
}
