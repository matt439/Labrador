#include <doctest/doctest.h>

#include "engine/render/render_resources.h"
#include "engine/render/renderer.h"
#include "engine/render/resource_factory.h"
#include "engine/render/texture_data.h"
#include "engine/render/texture_format.h"
#include "tests/render/test_textures.h"

#include <stdexcept>
#include <string>
#include <vector>

// The seam's rules that need no device, asserted in every configuration.
//
// COMPILED UNCONDITIONALLY, unlike tests/render/null/null_tests.cpp, and that is the
// point of a separate file. It names no backend type and creates no device, so
// the same assertions run against every backend there is - which
// is the only way this repository can say every backend answers this the same way
// at all. RenderPixelTests needs an adapter and is not built against null;
// tests/render/null/null_tests.cpp compiles only against null. Between them they never hold two
// backends to one statement. tests/render/golden/ does, as one set of images
// that all rasterising backends are held to, byte for byte - a comparison
// across processes where this is a comparison across configurations. The two
// answer different halves. This file says the backends agree about a refusal; the
// golden set says the rasterising backends agree about a pixel.
//
// WHAT BELONGS HERE is anything a Renderer answers before create_device, and
// anything that is a throw rather than a pixel. What does not is anything that
// needs a frame - the moment a device is required, this file cannot run in the
// configuration whose whole purpose is having no graphics API.

namespace
{
	using namespace labrador;

	// Four opaque pixels, built by hand.
	//
	// NO FILE AND NO DEVICE. The seam's texture handover is a plain aggregate
	// (engine/render/texture_data.h), so a test can produce one directly and a
	// backend cannot tell it from one the .dds reader made. It is never
	// uploaded here - every case below is refused before anything looks at the
	// bytes - but it has to be valid, or a passing test would only prove that
	// something rejected it for the wrong reason.
	TextureData two_by_two()
	{
		return render_tests::flat_texture(255, 255, 255);
	}
}

TEST_CASE("CONTRACT: a texture loaded before there is a device is refused, by name")
{
	// A renderer that has never been given one. Every real backend holds a null
	// pointer here - a device, a WGL context, a VkDevice - and the null backend
	// holds a flag, because it has nothing to be null.
	// The table before the renderer, so it dies after one - render_resources.h
	// states the ordering as a term of the seam. Nothing here has a device for
	// it to matter to; it is written this way so that the one file a reader
	// consults for what the seam answers does not model the order backwards.
	RenderResources resources;
	Renderer renderer;
	renderer.set_resources(&resources);

	const TextureData texture = two_by_two();

	// THE ORDERING IS A RULE OF THE SEAM, AND EVERY BACKEND REFUSES. The null
	// backend matters most here: it is the configuration CI runs end to end,
	// and if it accepted the load and handed back a handle that resolves and
	// draws, a client could keep the rule wrong through every test it has and
	// find out on the machine it ships to.
	CHECK_THROWS_AS(
		add_texture_asset(renderer, resources, "quad", texture),
		std::runtime_error);

	// And the name is in the message, because that is what the throw is for
	// (T6). A load ordering mistake is a client bug, and "which texture" is the
	// whole of what makes it findable.
	try
	{
		add_texture_asset(renderer, resources, "quad", texture);
		FAIL("add_texture_asset did not throw");
	}
	catch (const std::runtime_error& error)
	{
		const std::string message = error.what();
		CHECK(message.find("quad") != std::string::npos);
		CHECK(message.find("create_device") != std::string::npos);
	}

	// Nothing was added under that name either. A backend that threw after
	// putting a half-built resource in the table would leave the loader's next
	// resolve answering with it.
	CHECK_THROWS_AS(std::ignore = resources.resolve_texture("quad"),
		std::out_of_range);
}

TEST_CASE("CONTRACT: a view capacity below one is refused, and it is invalid_argument")
{
	// Backend-equivalence TEST-GAP (docs/review/INDEX.md, archive/reviews-2026) A1, and what it is for is the ratchet rather than the
	// behaviour: every backend's create_device has to make the shared check
	// (engine/render/renderer_checks.h) before anything else. A backend written
	// next year that skips it does so silently - a capacity of zero
	// then means a renderer with no views at all, and every view() call after
	// it is an out_of_range a client reads as its own mistake.
	//
	// THE WINDOW IS NULL AND THAT IS THE POINT. The refusal happens before
	// anything touches it, on every backend, so this case needs no device and
	// runs in all four configurations - which is the only place a statement
	// about all four can be made.
	Renderer renderer;

	CHECK_THROWS_AS(renderer.create_device(nullptr, 64, 64, 0),
		std::invalid_argument);
	CHECK_THROWS_AS(renderer.create_device(nullptr, 64, 64, -1),
		std::invalid_argument);

	// And it left nothing half-made behind it.
	CHECK(renderer.view_count() == 0);
}

TEST_CASE("CONTRACT: a renderer with no device has no views")
{
	// Backend-equivalence TEST-GAP (docs/review/INDEX.md, archive/reviews-2026) A5, and the smallest claim in this file: the answer falls
	// out of a default-initialised member rather than out of a hand-written
	// guard per backend, so there is no copy to drift. What it pins is that
	// view() refuses rather than answering with a fullscreen pane, which is
	// what the seam says and is not what a permissive backend would do.
	Renderer renderer;

	CHECK(renderer.view_count() == 0);
	CHECK_THROWS_AS(std::ignore = renderer.view(0), std::out_of_range);
}

TEST_CASE("CONTRACT: a refused view index names the index and the frame's view count")
{
	// The message says what was asked for and what there is, in every
	// configuration, because every backend makes the same shared check.
	Renderer renderer;

	CHECK_THROWS_WITH_AS(std::ignore = renderer.view(2),
		"Renderer::view(2) - this frame has 0 views.", std::out_of_range);
	CHECK_THROWS_WITH_AS(std::ignore = renderer.view(-1),
		"Renderer::view(-1) - this frame has 0 views.", std::out_of_range);
}

TEST_CASE("CONTRACT: device information names a device that was actually created")
{
	// Enumerating the machine is not the same answer: a machine may have
	// several adapters and D3D11 has a software fallback. Until
	// create_device has selected one, there is no truthful device to report.
	// This case is device-free so all four hand-written implementations are
	// held to the same refusal.
	Renderer renderer;

	CHECK_THROWS_AS(std::ignore = renderer.device_info(), std::logic_error);
}

TEST_CASE("CONTRACT: a renderer without a selected device has no texture dimension bound")
{
	Renderer renderer;
	CHECK_FALSE(renderer.texture_dimension_limit().has_value());
	CHECK_FALSE(renderer.window_size_changed(640, 480));
	CHECK_FALSE(renderer.texture_dimension_limit().has_value());

	CHECK_THROWS_AS(renderer.create_device(nullptr, 640, 480, 0),
		std::invalid_argument);
	CHECK_FALSE(renderer.texture_dimension_limit().has_value());
}

TEST_CASE("CONTRACT: vsync is on until asked otherwise, and is legal before there is a device")
{
	// A client reads its setting before Application makes the device, so the
	// request has to be something a renderer with no device can hold. All four
	// answer it the same way: what was last asked, with nothing presented.
	Renderer renderer;

	CHECK(renderer.vsync());

	renderer.set_vsync(false);
	CHECK_FALSE(renderer.vsync());

	renderer.set_vsync(true);
	CHECK(renderer.vsync());
}

TEST_CASE("CONTRACT: window_size_changed before there is a device rebuilds nothing")
{
	// Backend-equivalence TEST-GAP (docs/review/INDEX.md, archive/reviews-2026) A4. A shell can be sent a WM_SIZE between making its window
	// and making its device - Win32 allows it and nothing in engine/app/
	// forbids it - and a backend must not walk a path with a null device in
	// it. The seam says the answer is false, and this is where the five are
	// held to it.
	Renderer renderer;

	CHECK_FALSE(renderer.window_size_changed(640, 480));

	// Twice, with a different size, because the early-out that makes the first
	// one false must not be the "nothing changed" comparison - that one would
	// answer true here on any backend that had already recorded a size.
	CHECK_FALSE(renderer.window_size_changed(1280, 720));
	CHECK(renderer.view_count() == 0);
}

TEST_CASE("CONTRACT: a marker is legal before there is a device")
{
	// Backend-equivalence TEST-GAP (docs/review/INDEX.md, archive/reviews-2026) A2, and it is the executable half of the decision
	// docs/review/backend-equivalence-2/ asked for: markers stay on the seam
	// and renderer.h calls them advisory. An advisory call that
	// access-violates on one backend is not advisory. On d3d11 the
	// ID3DUserDefinedAnnotation is made with the device, so before one exists
	// the forward has nothing to call and must discard the marker, as every
	// other backend does.
	//
	// THERE IS NOTHING TO OBSERVE AND THAT IS THE ASSERTION. A marker leaves
	// no trace a test can read on any of the five - the one backend that
	// forwards them forwards them to a tool that is not running - so what this
	// case can say is that the calls are reachable, in any order, before a
	// device exists and outside a frame, and that nothing throws. Without it
	// the seam's one advisory-capability claim would be unexecutable in every
	// configuration.
	Renderer renderer;

	CHECK_NOTHROW(renderer.begin_marker(L"before any device"));
	CHECK_NOTHROW(renderer.set_marker(L"still no device"));
	CHECK_NOTHROW(renderer.end_marker());

	// Unpaired, because the seam does not say a backend tracks nesting and the
	// four that discard cannot. A caller that ends a marker it never began gets
	// the same nothing.
	CHECK_NOTHROW(renderer.end_marker());
}

TEST_CASE("CONTRACT: the post stage's refusals are the same on every backend")
{
	// Headless, so every backend answers before there is a device; the
	// frame-dependent half is in post_pixel_tests.cpp and null_tests.cpp.
	labrador::Renderer renderer;

	CHECK_THROWS_AS(renderer.begin_overlay(), std::logic_error);

	// An effect not in the chain, and the chain is empty.
	CHECK_THROWS_AS(renderer.set_post_values(labrador::PostEffect::identity,
		labrador::PostValues{}), std::invalid_argument);

	// A chain is one material until multi-pass chains exist.
	const labrador::PostEffect two[] = { labrador::PostEffect::identity,
		labrador::PostEffect::identity };
	CHECK_THROWS_AS(renderer.set_post_effects(two), std::invalid_argument);

	// An empty chain is always legal outside a frame.
	CHECK_NOTHROW(renderer.set_post_effects({}));

	// Pre-device add_render_target fails loudly on every backend.
	RenderResources resources;
	renderer.set_resources(&resources);
	CHECK_THROWS_AS(add_render_target(renderer, resources, "early_rt", 16, 16),
		std::logic_error);
}

TEST_CASE("CONTRACT: read_back_buffer before create_device throws std::logic_error")
{
	Renderer renderer;
	std::vector<unsigned char> pixels;
	CHECK_THROWS_AS(renderer.read_back_buffer(pixels), std::logic_error);
}
