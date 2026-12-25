#pragma once

#include "engine/core/registry.h"
#include "engine/math/vector2f.h"
#include "engine/math/vector2i.h"
#include "engine/render/camera.h"
#include "engine/render/material_table.h"
#include "engine/render/null/recording.h"
#include "engine/render/renderer.h"
#include "engine/render/render_resources.h"
#include "engine/render/sprite_vertex.h"

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// The null backend: everything the seam requires, and no graphics API at all.
//
// EVERY CLIENT OF IT IS IN THIS FOLDER: the three .cpp beside it. What a test
// includes is recording.h, which this header includes, and not this, because
// that file names no backend type - it explains the difference itself.
//
// THERE IS NO DEVICE, WHICH IS THE ENTIRE POINT. create_device takes a window
// handle and ignores it; nothing here calls an API that could fail, so this
// backend runs on a build machine, in a container, and on a runner with no
// display. That is what makes it the configuration CI can run completely.

namespace labrador
{
	// A texture that stores dimensions and whether it is a game-owned render
	// target.
	//
	// The size is not decoration: engine/render/sprite_geometry.h needs it
	// every draw, to turn a source rectangle in texels into texture
	// coordinates. So a null texture has to remember what a real one would have
	// been, and a test asserting where a sprite sampled from is asserting
	// against a number that came out of the file.
	class NullTexture
	{
	public:
		NullTexture(int width, int height, bool render_target = false) :
			width_(width), height_(height), render_target_(render_target) {}

		Vector2I texel_size() const
		{
			return Vector2I(this->width_, this->height_);
		}

		Vector2F size() const
		{
			return Vector2F(static_cast<float>(this->width_),
				static_cast<float>(this->height_));
		}

		bool is_render_target() const { return this->render_target_; }

	private:
		int width_ = 0;
		int height_ = 0;
		bool render_target_ = false;
	};

	class RenderResources::Impl
	{
	public:
		// One table, and it is the only one whose resource type this folder
		// owns. The font and sheet tables are RenderResources' own members;
		// engine/render/render_resources.h says why, and what it saved.
		void add_texture(const std::string& name,
			std::unique_ptr<NullTexture> texture);

		void release_all_textures();

		const NullTexture* texture(TextureHandle texture) const;

		Registry<NullTexture> textures{ "Texture" };
	};

	// One view's recording, which is a vector of what it was asked to draw.
	//
	// The same shape the OpenGL backend uses, for the same reason and one step
	// further: there, a view records into memory because a GL context belongs
	// to one thread; here there is nothing for it to record into afterwards.
	// Several workers filling their own views at once is safe by construction
	// in both.
	class DrawList::View
	{
	public:
		Renderer::Impl* owner = nullptr;

		std::vector<RecordedSprite> sprites;
		std::vector<RecordedTriangle> triangles;

		Camera camera = Camera::default_camera;
		TextureFilter filter = TextureFilter::point;
		Viewport viewport;
		std::optional<RectangleI> clip_rect;
		TextureHandle target_handle;
		std::size_t next_draw_order = 0;

		// Whether anything has been recorded this frame - what makes a dropped
		// view detectable. See Renderer::set_view_count.
		bool touched = false;
		RenderFrameStats stats;

		void draw(TextureHandle texture, const SpriteVertex* corners);
		void draw_triangle(TextureHandle texture, const SpriteVertex* triangle);
		void reset();
	};

	class Renderer::Impl
	{
	public:
		// Whether create_device has run.
		//
		// THE ONE THING THIS BACKEND HAS TO REMEMBER ABOUT A DEVICE IT DOES NOT
		// HAVE. Every ordering rule the seam states is enforced by the
		// rasterising backends as a side effect of a pointer being null, and a
		// backend that cannot fail is a backend that lets a client through a
		// rule the configuration it ships on will stop it at - which is the
		// opposite of what this one is for. It is what CI runs completely, so
		// it has to be the strictest backend and not the most permissive.
		bool device_created = false;
		RenderDeviceInfo device_info;

		// What set_vsync last asked. Recorded and never acted on: there is no
		// present for it to change (engine/render/SEAM.md#6).
		bool vsync = true;
		Colour clear_colour = Colour::black;
		RenderFrameStats frame_stats;

		// Whether submit() has already run for this frame. renderer.h makes a
		// second submit a no-op. This backend's submit re-gathers rather than
		// appends, so it would hold without the flag; the flag is kept because
		// the one configuration that can assert the rule should be running the
		// same mechanism as the rasterising backends.
		bool frame_submitted = false;

		int width = 0;
		int height = 0;

		std::vector<std::unique_ptr<DrawList::View>> views;
		int view_count = 0;

		// What submit() gathers out of the views, in view order. Held here
		// rather than handed back by value so that recorded_sprites() can
		// return a reference and a test can hold it across assertions.
		std::vector<RecordedSprite> recorded;
		std::vector<RecordedTriangle> recorded_triangles;

		// The post chain set_post_effects last gave, the overlay boundary this
		// frame (-1 before begin_overlay), and what submit() recorded of it.
		std::vector<PostEffect> post_effects;
		MaterialTable materials;
		std::array<PostValues, post_effect_count> post_values{};
		int overlay_start = -1;
		std::vector<RecordedPass> passes;

		// Between begin_frame and end_frame, matching the rasterising
		// backends, so frame-boundary refusals (set_post_effects,
		// add_material, set_post_material, begin_overlay, add_render_target,
		// set_view_target) behave consistently.
		bool frame_begun = false;

		const RenderResources* resources = nullptr;
		labrador::DeviceNotify* notify = nullptr;

		// What begin_frame and a resize that restarts a frame both leave
		// every view as: holding nothing, with the default camera and the
		// whole width by height as its viewport.
		void reset_views();
	};
}
