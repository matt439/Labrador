#include <doctest/doctest.h>

#include "engine/render/null/recording.h"
#include "engine/core/name_table.h"
#include "engine/math/rectanglef.h"
#include "engine/math/rectanglei.h"
#include "engine/math/scalar.h"
#include "engine/math/vector2f.h"
#include "engine/render/animation_strip.h"
#include "engine/render/camera.h"
#include "engine/render/colour.h"
#include "engine/render/font.h"
#include "engine/render/label.h"
#include "engine/render/render_resources.h"
#include "engine/render/renderer.h"
#include "engine/render/resource_factory.h"
#include "engine/render/sprite_frame.h"
#include "engine/render/sprite_sheet.h"
#include "engine/render/texture_data.h"
#include "engine/render/texture_format.h"
#include "engine/render/viewport.h"
#include "engine/render/visual.h"
#include "engine/scene/scene.h"
#include "engine/ui/widget.h"
#include "tests/render/null/null_synthetic_harness.h"

#include <cmath>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

// The cull, asked through its consumer.
//
// "Objects expose bounds; the scene culls" (PHILOSOPHY, Rendering) is two
// halves, and every test of the first half checked what bounds() returned
// against what the test expected bounds() to return. What a cull needs is for
// bounds() to enclose what draw() draws, and only Scene::draw can say whether
// it does: a sprite whose box and whose quad disagree is submitted or dropped
// by the scene, and nothing else in the tree can see which
// (docs/review/INDEX.md, G6-04; frozen review on tag archive/reviews-2026). So these cases put an object at the
// edge of a view, draw the scene, and count what the recording holds.
//
// COMPILED ONLY IN THE null CONFIGURATION, for fanout_tests.cpp's reason:
// Scene::draw takes a Renderer, and only the null backend has one that needs
// no window and no adapter.

namespace
{
	using namespace labrador;

	// A renderer with no graphics API, an eight-texel-square texture, a
	// two-glyph font over it, and a sheet with one frame whose authored origin
	// is its own far corner - the shape a sheet author uses to pin a sprite by
	// its bottom right, which bounds() has to account for.
	class Harness
	{
	public:
		Harness() :
			null_(1280, 720, 1)
		{
			const TextureHandle quad = this->null_.add_white_square("quad", 8);

			NameTable<SpriteFrame> frames("sprite frame");
			frames.add("plain", SpriteFrame(RectangleI(0, 0, 8, 8)));
			frames.add("pinned", SpriteFrame(RectangleI(0, 0, 8, 8),
				Vector2F(8.0f, 8.0f)));
			this->null_.resources().add_sprite_sheet("sheet",
				std::make_unique<SpriteSheet>(quad, std::move(frames),
					NameTable<AnimationStrip>("strip")));

			this->null_.add_two_glyph_font("font", "quad");
		}

		// One view, ninety pixels square at the world's origin: an object is
		// inside it when any of its drawn pixels has x < 90.
		std::unique_ptr<Scene> scene_seeing_ninety()
		{
			std::unique_ptr<Scene> scene =
				std::make_unique<Scene>(nullptr, nullptr);
			const Viewport viewport(0.0f, 0.0f, 90.0f, 90.0f);
			scene->add_view(viewport,
				Camera::frame(RectangleF(0.0f, 0.0f, 90.0f, 90.0f), viewport));
			return scene;
		}

		size_t sprites_drawn(const Scene& scene)
		{
			Renderer& renderer = this->null_.renderer();
			renderer.begin_frame();
			scene.draw(renderer);
			renderer.submit();
			return this->null_.recording().size();
		}

		RenderResources* resources() { return &this->null_.resources(); }

		const std::vector<RecordedSprite>& recording() const
		{
			return this->null_.recording();
		}

	private:
		NullSyntheticHarness null_;
	};
}

TEST_CASE("CONTRACT: a sprite whose origin puts it in view is drawn")
{
	// The rectangle is x=100..120, wholly outside a view that ends at x=90;
	// the frame's origin draws the sprite across x=80..100, ten pixels of it
	// inside. Culled against the rectangle it would never be submitted, on
	// every backend at once.
	Harness harness;
	std::unique_ptr<Scene> scene = harness.scene_seeing_ninety();
	scene->add(std::make_unique<Visual>("sheet", "pinned",
		RectangleF(100.0f, 20.0f, 20.0f, 20.0f), harness.resources()));
	scene->end_tick();

	CHECK(harness.sprites_drawn(*scene) == 1);
}

TEST_CASE("CONTRACT: a sprite turned into view is drawn")
{
	// No origin, and a half turn about the top left.
	Harness harness;
	const float half_turn = pi;
	std::unique_ptr<Scene> scene = harness.scene_seeing_ninety();
	scene->add(std::make_unique<Visual>("sheet", "plain",
		RectangleF(100.0f, 20.0f, 20.0f, 20.0f), harness.resources(),
		Colour::white, half_turn));
	scene->end_tick();

	CHECK(harness.sprites_drawn(*scene) == 1);
}

TEST_CASE("CONTRACT: a label turned into view is drawn")
{
	// Two glyphs, so two sprites, both of them on the far side of the
	// position once turned.
	Harness harness;
	const float half_turn = pi;
	std::unique_ptr<Scene> scene = harness.scene_seeing_ninety();
	scene->add(std::make_unique<Label>(L"AB", "font",
		Vector2F(100.0f, 20.0f), harness.resources(), Colour::white, 1.0f,
		half_turn));
	scene->end_tick();

	CHECK(harness.sprites_drawn(*scene) == 2);
}

TEST_CASE("CONTRACT: text ink above its layout survives an edge-view cull")
{
	Harness harness;
	std::vector<Glyph> glyphs;
	Glyph a;
	a.character = U'A';
	a.subrect = RectangleI(0, 0, 10, 10);
	a.y_offset = -4.0f;
	glyphs.push_back(a);
	Glyph b = a;
	b.character = U'B';
	b.y_offset = 0.0f;
	glyphs.push_back(b);
	harness.resources()->add_font("raised",
		std::make_unique<Font>(harness.resources()->resolve_texture("quad"),
			std::move(glyphs), 20.0f));
	std::unique_ptr<Scene> scene = harness.scene_seeing_ninety();
	Label* label = scene->add(std::make_unique<Label>(L"A", "raised",
		Vector2F(10.0f, 92.0f), harness.resources()));
	scene->end_tick();

	// Layout begins below the view, but the glyph's top two pixels are in it.
	REQUIRE(harness.sprites_drawn(*scene) == 1);
	CHECK(harness.recording().front().corners[0].position == Vector2F(10.0f, 88.0f));
	CHECK(harness.recording().front().corners[3].position == Vector2F(20.0f, 98.0f));

	// The replacement has no overhang and is still culled: this is not a
	// disabled cull or the previous string's envelope surviving set_text().
	label->set_text(L"B");
	CHECK(harness.sprites_drawn(*scene) == 0);
}

TEST_CASE("CONTRACT: drawable whitespace below its layout survives an edge-view cull")
{
	Harness harness;
	Glyph space;
	space.character = U' ';
	space.subrect = RectangleI(0, 0, 4, 8);
	space.y_offset = 3.0f;
	std::vector<Glyph> glyphs;
	glyphs.push_back(space);
	harness.resources()->add_font("spaces",
		std::make_unique<Font>(harness.resources()->resolve_texture("quad"),
			std::move(glyphs), 4.0f));
	std::unique_ptr<Scene> scene = harness.scene_seeing_ninety();
	scene->add(std::make_unique<Label>(L" ", "spaces",
		Vector2F(10.0f, -6.0f), harness.resources()));
	scene->end_tick();

	// The four-high layout ends above the view; the eight-high cell does not.
	REQUIRE(harness.sprites_drawn(*scene) == 1);
	CHECK(harness.recording().front().corners[0].position == Vector2F(10.0f, -3.0f));
	CHECK(harness.recording().front().corners[3].position == Vector2F(14.0f, 5.0f));
}

TEST_CASE("CONTRACT: a sprite whose drawn pixels are all outside is not")
{
	// The cull still culls. Same rectangle, no origin and no turn: every
	// pixel is at x >= 100, and the scene submits nothing for it. Without
	// this case the three above would pass against a scene that stopped
	// culling altogether.
	Harness harness;
	std::unique_ptr<Scene> scene = harness.scene_seeing_ninety();
	scene->add(std::make_unique<Visual>("sheet", "plain",
		RectangleF(100.0f, 20.0f, 20.0f, 20.0f), harness.resources()));
	scene->end_tick();

	CHECK(harness.sprites_drawn(*scene) == 0);
}

TEST_CASE("fractional world sprites survive translated zoomed camera culling")
{
	Harness harness;
	Scene scene(nullptr, nullptr);
	scene.add_view(Viewport(0, 0, 10, 10), Camera(0.2f, 0.2f, 10.0f));
	scene.add(std::make_unique<Visual>("sheet", "plain",
		RectangleF(0.1f, 0.1f, 0.8f, 0.8f), harness.resources()));
	scene.end_tick();
	CHECK(harness.sprites_drawn(scene) == 1);
}

TEST_CASE("scene culling refuses a directly mutated invalid camera scale")
{
	Harness harness;
	std::unique_ptr<Scene> scene = harness.scene_seeing_ninety();
	scene->add(std::make_unique<Visual>("sheet", "plain",
		RectangleF(10.0f, 20.0f, 20.0f, 20.0f), harness.resources()));
	scene->end_tick();
	for (const float scale : { 0.0f, -1.0f,
		std::numeric_limits<float>::quiet_NaN(),
		std::numeric_limits<float>::infinity() })
	{
		Camera camera;
		camera.scale = scale;
		scene->clear_views();
		scene->add_view(Viewport(0, 0, 90, 90), camera);
		CHECK_THROWS_WITH_AS(harness.sprites_drawn(*scene),
			"Camera::visible_rectangle: the camera's scale must be finite and positive",
			std::invalid_argument);
	}
	scene->clear_views();
	scene->add_view(Viewport(0, 0, 90, 90));
	CHECK(harness.sprites_drawn(*scene) == 1);
}

TEST_CASE("rotated UI textures and container unions follow current geometry")
{
	Harness harness;
	Scene scene(nullptr, nullptr);
	scene.add_view(Viewport(0, 0, 9, 8), Camera(0, 12, 1));
	std::unique_ptr<UiTexture> texture = std::make_unique<UiTexture>("image", "sheet", "plain",
		RectangleF(10, 10, 20, 10), harness.resources(), Colour::white,
		false, pi_over_2);
	UiTexture* image = texture.get();
	UiContainer group("group");
	group.add_child(image);
	CHECK(group.bounds().left() == doctest::Approx(0.0f).epsilon(0.001));
	CHECK(group.bounds().bottom() == doctest::Approx(30.0f));
	scene.add(std::move(texture));
	scene.end_tick();
	CHECK(harness.sprites_drawn(scene) == 1);
	image->set_sprite_frame("pinned");
	CHECK(group.bounds().left() == doctest::Approx(10.0f));
	image->set_position(Vector2F(20, 20));
	image->set_size(Vector2F(40, 20));
	CHECK(group.bounds().left() == doctest::Approx(20.0f));
	CHECK(group.bounds().width == doctest::Approx(20.0f));
	CHECK(group.bounds().height == doctest::Approx(40.0f));
	CHECK(group.cull_bounds(10).width > group.bounds().width);
}

TEST_CASE("rotated shape visuals emit their centered geometry with local origins")
{
	Harness harness;
	for (float angle : { 0.0f, pi_over_2, 0.7f, -0.7f })
	for (float extra : { 0.0f, 0.3f })
	for (bool authored : { false, true })
	{
		const Vector2F center(100, 100);
		const Vector2F half(20, 10);
		const Vector2F caller_origin(2, -1);
		const Vector2F frame_origin = authored ? Vector2F(8, 8) : Vector2F::zero;
		const RectangleRotated shape(center,
			Vector2F(std::cos(angle), std::sin(angle)),
			Vector2F(-std::sin(angle), std::cos(angle)), half);
		Scene scene(nullptr, nullptr);
		scene.add_view(Viewport(0, 0, 200, 200));
		scene.add(std::make_unique<Visual>("sheet", authored ? "pinned" : "plain",
			shape, harness.resources(), Colour::white, extra, caller_origin));
		scene.end_tick();
		REQUIRE(harness.sprites_drawn(scene) == 1);
		const RecordedSprite& sprite = harness.recording().front();
		const float cosine = std::cos(angle + extra);
		const float sine = std::sin(angle + extra);
		for (int corner = 0; corner < 4; ++corner)
		{
			// Independent shape-space geometry: the half extents center the
			// quad and each extra source texel shifts 40/8 or 20/8 world units.
			const float x = ((corner & 1) ? half.x : -half.x) -
				(frame_origin.x + caller_origin.x) * 5.0f;
			const float y = ((corner & 2) ? half.y : -half.y) -
				(frame_origin.y + caller_origin.y) * 2.5f;
			CHECK(sprite.corners[corner].position.x ==
				doctest::Approx(center.x + x * cosine - y * sine));
			CHECK(sprite.corners[corner].position.y ==
				doctest::Approx(center.y + x * sine + y * cosine));
		}
	}
}
