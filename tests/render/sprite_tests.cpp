#include <doctest/doctest.h>

#include "engine/core/game_object.h"
#include "engine/core/name_table.h"
#include "engine/math/rectanglef.h"
#include "engine/math/rectanglei.h"
#include "engine/math/scalar.h"
#include "engine/math/vector2f.h"
#include "engine/render/animation_strip.h"
#include "engine/render/colour.h"
#include "engine/render/render_resources.h"
#include "engine/render/sprite.h"
#include "engine/render/sprite_frame.h"
#include "engine/render/sprite_sheet.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
	using labrador::AnimationStrip;
	using labrador::Colour;
	using labrador::GameObject;
	using labrador::NameTable;
	using labrador::RectangleF;
	using labrador::RectangleI;
	using labrador::RenderResources;
	using labrador::Sprite;
	using labrador::SpriteFlip;
	using labrador::SpriteFrame;
	using labrador::SpriteSheet;
	using labrador::TextureHandle;
	using labrador::Vector2F;

	struct SheetFixture
	{
		RenderResources resources;
		RenderResources::SheetFrame idle;
		RenderResources::SheetFrame run;

		SheetFixture()
		{
			NameTable<SpriteFrame> frames("SpriteFrame");
			frames.add("idle",
				SpriteFrame(RectangleI(0, 0, 16, 24), Vector2F(4.0f, 6.0f)));
			frames.add("run",
				SpriteFrame(RectangleI(16, 0, 32, 16), Vector2F::zero));
			NameTable<AnimationStrip> strips("AnimationStrip");
			this->resources.add_sprite_sheet("hero",
				std::make_unique<SpriteSheet>(TextureHandle(0),
					std::move(frames), std::move(strips)));
			this->idle = this->resources.resolve_sheet_frame("hero", "idle");
			this->run = this->resources.resolve_sheet_frame("hero", "run");
		}
	};
}

TEST_CASE("default Sprite is empty and null RenderResources throws")
{
	const Sprite empty;
	CHECK_FALSE(empty.texture().valid());
	CHECK(empty.bounds() == RectangleF::zero);

	CHECK_THROWS_AS(
		Sprite("missing", Vector2F::zero, nullptr), std::invalid_argument);
	CHECK_THROWS_AS(
		Sprite(TextureHandle(0), Vector2F::zero, nullptr), std::invalid_argument);
	CHECK_THROWS_AS(
		Sprite(RenderResources::SheetFrame(), Vector2F::zero, nullptr),
		std::invalid_argument);
}

TEST_CASE("Sprite built from a SheetFrame moves, scales, resizes and swaps frames")
{
	SheetFixture fixture;
	Sprite sprite(fixture.idle, Vector2F(100.0f, 50.0f), &fixture.resources,
		Colour::gold, 2.0f);

	CHECK(sprite.texture() == TextureHandle(0));
	CHECK(sprite.source() == RectangleI(0, 0, 16, 24));
	CHECK(sprite.size() == Vector2F(32.0f, 48.0f));
	CHECK(sprite.colour() == Colour::gold);
	CHECK(sprite.scale() == doctest::Approx(2.0f));

	// Authored origin (4, 6) scales with destination/source (2x) -> (-8, -12).
	const GameObject& object = sprite;
	CHECK(object.bounds() == RectangleF(92.0f, 38.0f, 32.0f, 48.0f));

	sprite.set_position(Vector2F(20.0f, 30.0f));
	CHECK(object.bounds() == RectangleF(12.0f, 18.0f, 32.0f, 48.0f));

	sprite.set_size(Vector2F(16.0f, 24.0f));
	CHECK(object.bounds() == RectangleF(16.0f, 24.0f, 16.0f, 24.0f));

	sprite.set_frame(fixture.run);
	CHECK(sprite.source() == RectangleI(16, 0, 32, 16));
	CHECK(sprite.size() == Vector2F(64.0f, 32.0f));
	CHECK(object.bounds() == RectangleF(20.0f, 30.0f, 64.0f, 32.0f));

	sprite.set_scale(1.0f);
	CHECK(sprite.size() == Vector2F(32.0f, 16.0f));

	sprite.set_colour(Colour::red);
	sprite.set_flip(SpriteFlip::horizontal);
	sprite.set_rotation(labrador::pi * 0.5f);
	sprite.set_origin(Vector2F(4.0f, 2.0f));
	CHECK(sprite.colour() == Colour::red);
	CHECK(sprite.flip() == SpriteFlip::horizontal);
	CHECK(sprite.origin() == Vector2F(4.0f, 2.0f));

	const RectangleF culled = object.cull_bounds(2.0f);
	CHECK(culled.width >= object.bounds().width);
	CHECK(culled.height >= object.bounds().height);
}
