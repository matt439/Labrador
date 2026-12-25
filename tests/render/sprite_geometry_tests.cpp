#include <doctest/doctest.h>

#include "engine/render/sprite_geometry.h"
#include "engine/render/colour.h"
#include "engine/render/font.h"
#include "engine/render/renderer.h"
#include "engine/render/sprite_vertex.h"
#include "engine/math/rectanglef.h"
#include "engine/math/rectanglei.h"
#include "engine/math/scalar.h"
#include "engine/math/vector2f.h"

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <tuple>
#include <vector>

// Where a sprite's corners go, with no device.
//
// THE SAME TERMS RenderPixelTests PINS, ASKED A DIFFERENT WAY. That file draws
// and reads the pixels back, which is the only proof that the whole path agrees
// - but it can only see a term through a rasteriser, at whole-pixel resolution,
// on a machine that can build a rasterising device. This file reads the four
// corners directly, so it can assert a fractional position, a rotation, and a
// texture coordinate, none of which a 64x64 read-back can separate from its
// neighbours.
//
// NEITHER REPLACES THE OTHER. If these pass and the pixel tests fail, the
// backend is wrong; if these fail, the arithmetic is, and every backend is
// wrong at once. That is the whole reason the arithmetic moved out of the
// backend.

namespace
{
	using namespace labrador;

	// A texture big enough that a source rectangle inside it gives texture
	// coordinates worth reading: 16 texels means a quarter is 0.25 exactly, so
	// nothing below is comparing against a repeating fraction.
	const Vector2F texture_size(16.0f, 16.0f);

	// The whole of a 16x16 texture, for the cases that are not about the
	// source rectangle.
	RectangleI whole() { return RectangleI(0, 0, 16, 16); }

	// A glyph four texels by eight with the bearing the case is about. Four by
	// eight rather than square so a term applied to the wrong axis shows as a
	// wrong number and not as a coincidence.
	Glyph bearing(float y_offset)
	{
		Glyph glyph;
		glyph.character = U'A';
		glyph.subrect = RectangleI(0, 0, 4, 8);
		glyph.y_offset = y_offset;
		return glyph;
	}
}

TEST_CASE("CONTRACT: the corners are the destination's, in the fixed order")
{
	SpriteVertex corners[4];
	build_sprite_quad(RectangleF(5.0f, 7.0f, 10.0f, 20.0f), whole(), texture_size,
		Colour::white, 0.0f, Vector2F::zero, SpriteFlip::none, corners);

	// Top left, top right, bottom left, bottom right - which is what the
	// backend's index buffer is built from, and the one thing about this
	// function a backend cannot discover for itself.
	CHECK(corners[0].position.x == doctest::Approx(5.0f));
	CHECK(corners[0].position.y == doctest::Approx(7.0f));
	CHECK(corners[1].position.x == doctest::Approx(15.0f));
	CHECK(corners[1].position.y == doctest::Approx(7.0f));
	CHECK(corners[2].position.x == doctest::Approx(5.0f));
	CHECK(corners[2].position.y == doctest::Approx(27.0f));
	CHECK(corners[3].position.x == doctest::Approx(15.0f));
	CHECK(corners[3].position.y == doctest::Approx(27.0f));
}

TEST_CASE("CONTRACT: the source rectangle is in texels and texel (0,0) is top left")
{
	SpriteVertex corners[4];
	build_sprite_quad(RectangleF(0.0f, 0.0f, 8.0f, 8.0f),
		RectangleI(4, 8, 4, 4), texture_size, Colour::white, 0.0f, Vector2F::zero,
		SpriteFlip::none, corners);

	// A source of (4,8) size 4x4 out of a 16x16 texture is the quarter starting
	// at a quarter across and half way down. The top-left corner of the
	// destination samples the top-left corner of the source, which is the
	// assertion a y-inverted texture coordinate fails.
	CHECK(corners[0].texcoord.x == doctest::Approx(0.25f));
	CHECK(corners[0].texcoord.y == doctest::Approx(0.5f));
	CHECK(corners[3].texcoord.x == doctest::Approx(0.5f));
	CHECK(corners[3].texcoord.y == doctest::Approx(0.75f));
}

TEST_CASE("CONTRACT: a flip mirrors the texture and leaves the rectangle alone")
{
	const RectangleF destination(0.0f, 0.0f, 8.0f, 8.0f);
	const RectangleI source(0, 0, 8, 8);

	SpriteVertex plain[4];
	build_sprite_quad(destination, source, texture_size, Colour::white, 0.0f,
		Vector2F::zero, SpriteFlip::none, plain);

	SpriteVertex flipped[4];

	SUBCASE("horizontal swaps the left and right coordinates")
	{
		build_sprite_quad(destination, source, texture_size, Colour::white, 0.0f,
			Vector2F::zero, SpriteFlip::horizontal, flipped);

		// THE POSITIONS DO NOT MOVE. Mirroring by negating the destination size
		// would put the sprite somewhere else entirely and look identical for a
		// symmetrical texture, which is most of them.
		for (int i = 0; i < 4; i++)
		{
			CHECK(flipped[i].position.x ==
				doctest::Approx(plain[i].position.x));
			CHECK(flipped[i].position.y ==
				doctest::Approx(plain[i].position.y));
		}

		CHECK(flipped[0].texcoord.x == doctest::Approx(plain[1].texcoord.x));
		CHECK(flipped[0].texcoord.y == doctest::Approx(plain[0].texcoord.y));
	}

	SUBCASE("vertical swaps the top and bottom coordinates")
	{
		build_sprite_quad(destination, source, texture_size, Colour::white, 0.0f,
			Vector2F::zero, SpriteFlip::vertical, flipped);

		CHECK(flipped[0].texcoord.x == doctest::Approx(plain[0].texcoord.x));
		CHECK(flipped[0].texcoord.y == doctest::Approx(plain[2].texcoord.y));
	}

	SUBCASE("both is the diagonally opposite corner")
	{
		build_sprite_quad(destination, source, texture_size, Colour::white, 0.0f,
			Vector2F::zero, SpriteFlip::both, flipped);

		CHECK(flipped[0].texcoord.x == doctest::Approx(plain[3].texcoord.x));
		CHECK(flipped[0].texcoord.y == doctest::Approx(plain[3].texcoord.y));
	}
}

TEST_CASE("CONTRACT: each destination edge truncates, and the size follows")
{
	SpriteVertex corners[4];
	build_sprite_quad(RectangleF(10.9f, 0.0f, 8.5f, 4.0f), whole(), texture_size,
		Colour::white, 0.0f, Vector2F::zero, SpriteFlip::none, corners);

	// THE EDGES TRUNCATE, NOT THE POSITION AND THE SIZE, and this rectangle is
	// chosen so the two answers differ. Its right edge is 19.4, which truncates
	// to 19, so the width is 9 - where truncating the size would give 8 and be
	// a pixel narrow for every sprite whose position has a fraction. The pixel
	// tests cannot tell those apart without a case built for it; this can.
	CHECK(corners[0].position.x == doctest::Approx(10.0f));
	CHECK(corners[1].position.x == doctest::Approx(19.0f));

	// And it rounds towards zero rather than to nearest: 10.9 is 10, not 11.
	CHECK(corners[0].position.x < 10.5f);
}

TEST_CASE("CONTRACT: the origin is in unscaled source texels")
{
	SpriteVertex corners[4];
	build_sprite_quad(RectangleF(8.0f, 8.0f, 8.0f, 8.0f),
		RectangleI(0, 0, 2, 2), Vector2F(2.0f, 2.0f), Colour::white, 0.0f,
		Vector2F(2.0f, 2.0f), SpriteFlip::none, corners);

	// An 8x8 destination over a 2x2 source is a scale of four, so an origin of
	// two source texels shifts the sprite eight destination pixels up and left -
	// putting its top-left corner exactly at the origin of the view. If origin
	// were measured in destination pixels the shift would be two.
	CHECK(corners[0].position.x == doctest::Approx(0.0f));
	CHECK(corners[0].position.y == doctest::Approx(0.0f));
	CHECK(corners[3].position.x == doctest::Approx(8.0f));
}

TEST_CASE("CONTRACT: rotation turns about the position, clockwise on screen")
{
	SpriteVertex corners[4];
	const float quarter_turn = labrador::pi_over_2;

	build_sprite_quad(RectangleF(0.0f, 0.0f, 10.0f, 4.0f), whole(), texture_size,
		Colour::white, quarter_turn, Vector2F::zero, SpriteFlip::none,
		corners);

	// Exact corner positions are pinned here, where a rotation has no
	// rasteriser smear: a quarter turn takes the top-right corner from ten
	// pixels right of the position to ten pixels below it, which is clockwise
	// when y runs down.
	CHECK(corners[1].position.x == doctest::Approx(0.0f).epsilon(0.001));
	CHECK(corners[1].position.y == doctest::Approx(10.0f).epsilon(0.001));

	// And the corner opposite the pivot ends up where both offsets take it.
	CHECK(corners[2].position.x == doctest::Approx(-4.0f).epsilon(0.001));
	CHECK(corners[2].position.y == doctest::Approx(0.0f).epsilon(0.001));

	// The pivot itself does not move, which is what "about the position" means.
	CHECK(corners[0].position.x == doctest::Approx(0.0f));
	CHECK(corners[0].position.y == doctest::Approx(0.0f));
}

TEST_CASE("CONTRACT: the tint is on every corner, unchanged")
{
	SpriteVertex corners[4];
	const Colour tint(0.25f, 0.5f, 0.75f, 0.5f);

	build_sprite_quad(RectangleF(0.0f, 0.0f, 4.0f, 4.0f), whole(), texture_size,
		tint, 0.0f, Vector2F::zero, SpriteFlip::none, corners);

	// Flat, not interpolated. A tint that varied across the quad would be a
	// gradient, and the seam offers one colour per draw.
	for (int i = 0; i < 4; i++)
	{
		CHECK(corners[i].colour.r == doctest::Approx(0.25f));
		CHECK(corners[i].colour.g == doctest::Approx(0.5f));
		CHECK(corners[i].colour.b == doctest::Approx(0.75f));
		CHECK(corners[i].colour.a == doctest::Approx(0.5f));
	}
}

TEST_CASE("CONTRACT: the scaled form keeps its fraction, and scales the source")
{
	SpriteVertex corners[4];
	build_scaled_quad(Vector2F(1.5f, 2.5f), 2.0f, RectangleI(0, 0, 3, 4),
		texture_size, Colour::white, 0.0f, Vector2F::zero, corners);

	// NO TRUNCATION, WHICH IS THE WHOLE DIFFERENCE FROM THE FORM ABOVE. Text is
	// laid out through this: a pen advance is fractional in most fonts, and
	// rounding each glyph to a whole pixel would make a line drift against its
	// own measurement.
	CHECK(corners[0].position.x == doctest::Approx(1.5f));
	CHECK(corners[0].position.y == doctest::Approx(2.5f));

	// The size is the source's, scaled - not the texture's.
	CHECK(corners[3].position.x == doctest::Approx(7.5f));
	CHECK(corners[3].position.y == doctest::Approx(10.5f));
}

TEST_CASE("a source rectangle with no area does not divide by nothing")
{
	SpriteVertex corners[4];
	build_scaled_quad(Vector2F(4.0f, 4.0f), 1.0f, RectangleI(0, 0, 0, 0),
		texture_size, Colour::white, 0.0f, Vector2F(1.0f, 1.0f), corners);

	// The origin is divided by the source size to become a fraction of the
	// destination, so a zero-area source is a division by nothing. It draws
	// nothing whatever the answer is - the destination is zero-sized too - but
	// "nothing" and "a NaN in a vertex buffer" are different things to hand a
	// driver.
	for (int i = 0; i < 4; i++)
	{
		CHECK(std::isfinite(corners[i].position.x));
		CHECK(std::isfinite(corners[i].position.y));
	}
}

// --- the glyph form ---------------------------------------------------------
//
// THE TERM BELOW IS PINNED ONLY HERE, though the obvious reading of the test
// suite says otherwise. RenderPixelTests draws nine strings; every one
// of them compares two ink boxes drawn by the same code, so a term added
// equally to every glyph in both cancels out of the comparison. The one case
// that measures against an absolute rectangle cannot fail either, because a
// line is at least line_spacing tall and RectangleI::contains is inclusive, so
// the ink has room to move inside its own promised box. The null backend's
// record test compares 'A' against 'B', which in a real font carry the SAME
// bearing. Deleting glyph.y_offset from any one backend would leave every
// other configuration green.

TEST_CASE("CONTRACT: a glyph's bearing lowers it, and scales with the text")
{
	SpriteVertex flush[4];
	SpriteVertex dropped[4];

	// Same pen, same everything, one bearing apart. So the difference between
	// the two is the bearing and can be nothing else.
	build_glyph_quad(Vector2F(100.0f, 200.0f), 3.0f, bearing(0.0f),
		Vector2F(10.0f, 20.0f), texture_size, Colour::white, 0.0f, Vector2F::zero,
		flush);
	build_glyph_quad(Vector2F(100.0f, 200.0f), 3.0f, bearing(5.0f),
		Vector2F(10.0f, 20.0f), texture_size, Colour::white, 0.0f, Vector2F::zero,
		dropped);

	// A BEARING IS IN UNSCALED SOURCE TEXELS LIKE EVERY OTHER ORIGIN TERM, so
	// five texels at a scale of three is fifteen pixels and not five. This is
	// the assertion that fails if the term is dropped from the quad, and the
	// reason it is stated as a difference rather than as a position.
	CHECK(dropped[0].position.y - flush[0].position.y ==
		doctest::Approx(15.0f));

	// Down, not up. The walk reports pen.y as the top of the LINE, and the
	// bearing is how far below that top this particular glyph's cell begins -
	// so a capital with a large bearing sits lower, not higher.
	CHECK(dropped[0].position.y > flush[0].position.y);

	// It is a y term alone. Nothing about a bearing moves a glyph sideways.
	CHECK(dropped[0].position.x == doctest::Approx(flush[0].position.x));
}

TEST_CASE("CONTRACT: the pen places the glyph and the cell rides with it")
{
	SpriteVertex corners[4];
	build_glyph_quad(Vector2F(100.0f, 200.0f), 3.0f, bearing(5.0f),
		Vector2F(10.0f, 20.0f), texture_size, Colour::white, 0.0f, Vector2F::zero,
		corners);

	// The pen and the bearing are both scaled: x is 100 + 10*3, y is
	// 200 + (20 + 5)*3. An implementation that scaled the cell but not the pen
	// would pass every relative assertion in RenderPixelTests and fail here.
	CHECK(corners[0].position.x == doctest::Approx(130.0f));
	CHECK(corners[0].position.y == doctest::Approx(275.0f));

	// And the cell is still the cell: four by eight source texels at three.
	CHECK(corners[3].position.x - corners[0].position.x ==
		doctest::Approx(12.0f));
	CHECK(corners[3].position.y - corners[0].position.y ==
		doctest::Approx(24.0f));
}

TEST_CASE("CONTRACT: the caller's origin is the string's, in unscaled texels")
{
	SpriteVertex at_zero[4];
	SpriteVertex shifted[4];

	build_glyph_quad(Vector2F(100.0f, 200.0f), 3.0f, bearing(5.0f),
		Vector2F(10.0f, 20.0f), texture_size, Colour::white, 0.0f, Vector2F::zero,
		at_zero);
	build_glyph_quad(Vector2F(100.0f, 200.0f), 3.0f, bearing(5.0f),
		Vector2F(10.0f, 20.0f), texture_size, Colour::white, 0.0f,
		Vector2F(2.0f, 3.0f), shifted);

	// An origin moves the string against its position, so it subtracts - and
	// it is in the same unscaled source texels the pen and the bearing are, so
	// two texels at a scale of three is six pixels. The whole reason the pen
	// rides in the origin is that the two compose without a conversion; this
	// is the case that says so.
	CHECK(at_zero[0].position.x - shifted[0].position.x ==
		doctest::Approx(6.0f));
	CHECK(at_zero[0].position.y - shifted[0].position.y ==
		doctest::Approx(9.0f));
}

TEST_CASE("CONTRACT: a rotated line turns about the string, not each glyph")
{
	SpriteVertex corners[4];
	const float quarter_turn = labrador::pi_over_2;

	build_glyph_quad(Vector2F(100.0f, 200.0f), 2.0f, bearing(0.0f),
		Vector2F(10.0f, 0.0f), texture_size, Colour::white, quarter_turn,
		Vector2F::zero, corners);

	// Ten texels along the pen at a scale of two is twenty pixels, and a
	// quarter turn about the STRING'S position puts them below it rather than
	// right of it. Baking the pen into the position instead of the origin -
	// which is the obvious simplification, and reads identically at a rotation
	// of zero - turns each glyph about its own cell and leaves this at
	// (120, 200).
	CHECK(corners[0].position.x == doctest::Approx(100.0f).epsilon(0.001));
	CHECK(corners[0].position.y == doctest::Approx(220.0f).epsilon(0.001));
}

// THE BOX A CULL SEES, held to the corners a draw produces. The sprite case
// is sprite_world_bounds at zero units per pixel, because Visual::bounds()
// once reported the destination rectangle, which is where a sprite lands only
// with no origin and no turn; these cases are the review's three
// reproductions (docs/review/INDEX.md, G6-04; frozen review on tag archive/reviews-2026) and then the general
// statement, which is that the box is the bounding box of the four corners
// for any combination of the terms.

namespace
{
	// The tight box around what build_sprite_quad writes, so the two can be
	// compared on the same inputs.
	RectangleF box_around(const SpriteVertex* corners)
	{
		Point2F points[4];
		for (int i = 0; i < 4; i++)
		{
			points[i] = corners[i].position;
		}
		return RectangleF::bounding_box_of(points);
	}

	bool close(const RectangleF& left, const RectangleF& right)
	{
		const float tolerance = 0.001f;
		return std::fabs(left.x - right.x) < tolerance &&
			std::fabs(left.y - right.y) < tolerance &&
			std::fabs(left.width - right.width) < tolerance &&
			std::fabs(left.height - right.height) < tolerance;
	}
}

TEST_CASE("BOUNDS: an origin of the source's own width lands the sprite left of its rectangle")
{
	// A 20-wide destination over an 8-wide source, with an origin of eight
	// texels: the sprite's right edge sits at the destination's left, so the
	// box is x=80..100 and not the x=100..120 the rectangle says. This is the
	// first row of the review's table, and the one an authored frame origin
	// produces without the caller writing any origin at all.
	const RectangleF box = sprite_world_bounds(
		RectangleF(100.0f, 20.0f, 20.0f, 20.0f), RectangleI(0, 0, 8, 8),
		0.0f, Vector2F(8.0f, 8.0f));

	CHECK(close(box, RectangleF(80.0f, 0.0f, 20.0f, 20.0f)));
}

TEST_CASE("BOUNDS: a half turn about the top left lands the sprite up and left of it")
{
	const float half_turn = labrador::pi;
	const RectangleF box = sprite_world_bounds(
		RectangleF(100.0f, 20.0f, 20.0f, 20.0f), RectangleI(0, 0, 8, 8),
		half_turn, Vector2F::zero);

	CHECK(close(box, RectangleF(80.0f, 0.0f, 20.0f, 20.0f)));
}

TEST_CASE("BOUNDS: without an origin or a turn, the box is the truncated rectangle")
{
	// The unturned case, truncated: x=10.9 draws from 10.
	SpriteVertex corners[4];
	build_sprite_quad(RectangleF(10.9f, 5.0f, 8.0f, 8.0f), whole(), texture_size,
		Colour::white, 0.0f, Vector2F::zero, SpriteFlip::none, corners);
	const RectangleF box = box_around(corners);

	CHECK(box == RectangleF(10.0f, 5.0f, 8.0f, 8.0f));
}

TEST_CASE("BOUNDS: the box is the box around the corners, for every combination")
{
	// Origins inside and outside the source, turns through every quadrant,
	// a fractional destination: whatever the terms, the answer is the tight
	// box around what build_sprite_quad writes - which is the only definition
	// a cull can be held to. build_sprite_quad truncates the destination's
	// edges and sprite_world_bounds does not, so the box is asked for the
	// truncated rectangle the draw lands on.
	const Vector2F origins[] = { Vector2F::zero, Vector2F(8.0f, 8.0f),
		Vector2F(4.0f, 2.0f), Vector2F(-3.0f, 12.0f) };
	const float turns[] = { 0.0f, 0.3f, labrador::pi_over_2, 2.5f, labrador::pi,
		4.0f, -0.7f };
	const RectangleF destinations[] = {
		RectangleF(100.0f, 20.0f, 20.0f, 20.0f),
		RectangleF(10.4f, 7.9f, 33.0f, 9.0f),
		RectangleF(-5.0f, -5.0f, 3.0f, 12.0f) };

	int checked = 0;
	for (const RectangleF& destination : destinations)
	{
		for (const Vector2F& origin : origins)
		{
			for (float turn : turns)
			{
				SpriteVertex corners[4];
				build_sprite_quad(destination, RectangleI(0, 0, 8, 8), texture_size,
					Colour::white, turn, origin, SpriteFlip::both, corners);

				const float left = std::trunc(destination.left());
				const float top = std::trunc(destination.top());
				const RectangleF drawn(left, top,
					std::trunc(destination.right()) - left,
					std::trunc(destination.bottom()) - top);
				const RectangleF box = sprite_world_bounds(drawn,
					RectangleI(0, 0, 8, 8), turn, origin);
				if (close(box, box_around(corners)))
				{
					checked++;
				}
			}
		}
	}
	CHECK(checked == 3 * 4 * 7);
}

TEST_CASE("BOUNDS: a string's box turns about its position, scaled")
{
	// The third row of the review's table: a label at (100, 20) measuring
	// 20x20, turned a half turn, drawn across x=80..100 while its unrotated
	// box said x=100..120.
	const float half_turn = labrador::pi;
	const RectangleF turned = text_quad_bounds(Vector2F(100.0f, 20.0f), 1.0f,
		Vector2F(20.0f, 20.0f), half_turn, Vector2F::zero);
	CHECK(close(turned, RectangleF(80.0f, 0.0f, 20.0f, 20.0f)));

	// Unturned, it is the box text_bounds_at always gave: the measurement
	// scaled, sitting the scaled origin up and left of the position.
	const RectangleF flat = text_quad_bounds(Vector2F(100.0f, 50.0f), 2.0f,
		Vector2F(20.0f, 20.0f), 0.0f, Vector2F(5.0f, 0.0f));
	CHECK(flat == RectangleF(90.0f, 50.0f, 40.0f, 40.0f));

	// And a quarter turn of a scaled, origin-shifted string is the box
	// around where build_glyph_quad puts its glyphs - checked against one
	// glyph at the far end of the pen, whose corners must all fall inside.
	const float quarter_turn = labrador::pi_over_2;
	const RectangleF box = text_quad_bounds(Vector2F(100.0f, 200.0f), 2.0f,
		Vector2F(14.0f, 8.0f), quarter_turn, Vector2F(2.0f, 1.0f));
	SpriteVertex corners[4];
	build_glyph_quad(Vector2F(100.0f, 200.0f), 2.0f, bearing(0.0f),
		Vector2F(10.0f, 0.0f), texture_size, Colour::white, quarter_turn,
		Vector2F(2.0f, 1.0f), corners);
	for (int i = 0; i < 4; i++)
	{
		CHECK(corners[i].position.x >= box.left() - 0.001f);
		CHECK(corners[i].position.x <= box.right() + 0.001f);
		CHECK(corners[i].position.y >= box.top() - 0.001f);
		CHECK(corners[i].position.y <= box.bottom() + 0.001f);
	}
}

TEST_CASE("world cull bounds contain camera-snapped corners with distant pivots")
{
	const RectangleI source(0, 0, 8, 6);
	for (float scale : { 0.1f, 1.0f, 10.0f })
	for (float rotation : { 0.0f, 0.7f, labrador::pi_over_2, labrador::pi })
	for (const Vector2F origin : { Vector2F::zero, Vector2F(4, 3), Vector2F(-40, 90) })
	for (const Vector2F translation : { Vector2F(0.2f, 0.2f), Vector2F(-2.3f, 5.7f) })
	{
		const RectangleF world(0.1f, 0.1f, 0.8f, 0.7f);
		const RectangleF view((world.x - translation.x) * scale,
			(world.y - translation.y) * scale, world.width * scale, world.height * scale);
		SpriteVertex corners[4];
		build_sprite_quad(view, source, Vector2F(8, 6), Colour::white,
			rotation, origin, SpriteFlip::none, corners);
		const RectangleF box = sprite_world_bounds(world, source, rotation,
			origin, 1.0f / scale);
		for (const SpriteVertex& corner : corners)
		{
			const Vector2F position = corner.position / scale + translation;
			CHECK(position.x >= box.left() - 0.001f);
			CHECK(position.x <= box.right() + 0.001f);
			CHECK(position.y >= box.top() - 0.001f);
			CHECK(position.y <= box.bottom() + 0.001f);
		}
	}
}

TEST_CASE("unrotated world cull bounds are the destination, shifted and padded exactly")
{
	// The unrotated branch takes no cos/sin. Its box is the destination
	// moved back by its origin, padded on each side by one unit per pixel
	// plus twice the farther origin fraction - every value here exact.
	const RectangleI source(0, 0, 8, 6);
	const RectangleF destination(10.0f, 20.0f, 30.0f, 40.0f);
	const Vector2F origin(4.0f, 3.0f);
	const RectangleF box = sprite_world_bounds(destination, source, 0.0f,
		origin, 0.25f);
	CHECK(box.x == -5.5f);
	CHECK(box.y == -0.5f);
	CHECK(box.width == 31.0f);
	CHECK(box.height == 41.0f);

	const RectangleF negative_zero = sprite_world_bounds(destination, source,
		-0.0f, origin, 0.25f);
	CHECK(negative_zero.x == box.x);
	CHECK(negative_zero.y == box.y);
	CHECK(negative_zero.width == box.width);
	CHECK(negative_zero.height == box.height);
}

TEST_CASE("quad_indices builds two triangles per sprite in the corner order")
{
	// The winding is (0,1,2) and (1,3,2) from each sprite's first corner,
	// which is what the corner order this file pins means to a backend.
	const std::vector<unsigned short> indices = quad_indices(2);
	const std::vector<unsigned short> expected = {
		0, 1, 2, 1, 3, 2,
		4, 5, 6, 5, 7, 6,
	};
	CHECK(indices == expected);
	CHECK(quad_indices(0).empty());

	// The most sprites a 16-bit index reaches ends on corner 65535.
	const std::vector<unsigned short> largest = quad_indices(16384);
	REQUIRE(largest.size() == static_cast<std::size_t>(16384 * indices_per_sprite));
	CHECK(largest[largest.size() - 2] == 65535);

	CHECK_THROWS_AS(std::ignore = quad_indices(16385), std::invalid_argument);
	CHECK_THROWS_AS(std::ignore = quad_indices(-1), std::invalid_argument);
}

TEST_CASE("pixels_to_clip maps a pane's corners to clip space with y running up")
{
	// 64 and 32 make every value exact: 2/64 and 2/32 are powers of two.
	const PixelsToClip transform = pixels_to_clip(64.0f, 32.0f);
	CHECK(transform.x_scale == 2.0f / 64.0f);
	CHECK(transform.y_scale == -2.0f / 32.0f);
	CHECK(transform.x_offset == -1.0f);
	CHECK(transform.y_offset == 1.0f);

	// The pane's top left is clip (-1, 1) and its bottom right is (1, -1).
	CHECK(0.0f * transform.x_scale + transform.x_offset == -1.0f);
	CHECK(0.0f * transform.y_scale + transform.y_offset == 1.0f);
	CHECK(64.0f * transform.x_scale + transform.x_offset == 1.0f);
	CHECK(32.0f * transform.y_scale + transform.y_offset == -1.0f);

	// A pane with no area scales nothing rather than dividing by zero.
	const PixelsToClip empty = pixels_to_clip(0.0f, -4.0f);
	CHECK(empty.x_scale == 0.0f);
	CHECK(empty.y_scale == 0.0f);
	CHECK(empty.x_offset == -1.0f);
	CHECK(empty.y_offset == 1.0f);
}

TEST_CASE("sprite_world_bounds normalizes negative unrotated extents")
{
	const RectangleF bounds = sprite_world_bounds(
		RectangleF(100.0f, 100.0f, -20.0f, -10.0f),
		RectangleI(0, 0, 20, 10), 0.0f, Vector2F::zero, 1.0f);
	CHECK(bounds.width > 0.0f);
	CHECK(bounds.height > 0.0f);
	CHECK(bounds.left() <= 80.0f);
	CHECK(bounds.right() >= 100.0f);
	CHECK(bounds.top() <= 90.0f);
	CHECK(bounds.bottom() >= 100.0f);
}
