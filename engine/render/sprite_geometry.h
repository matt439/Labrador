#pragma once

#include "engine/math/rectanglef.h"
#include "engine/math/rectanglei.h"
#include "engine/math/vector2f.h"
#include "engine/render/colour.h"
#include "engine/render/font.h"
#include "engine/render/renderer.h"
#include "engine/render/sprite_vertex.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

// Where a sprite's four corners go, and what they sample.
//
// THIS FILE IS THE PIXEL CONTRACT. Every term RenderPixelTests pins is decided
// here and nowhere else: that the destination is in pixels with y running down,
// that texel (0,0) lands at the destination's top left, that a flip mirrors the
// texture and not the rectangle, that the source rectangle is in texels, that
// the tint multiplies, that a fractional destination truncates with an
// exclusive right edge, and that the origin is measured in unscaled source
// texels.
//
// A BACKEND DOES NOT DO THIS ARITHMETIC, WHICH IS THE WHOLE POINT. What a
// backend receives is four SpriteVertex in view pixels; what it owes is a
// buffer, a shader that multiplies each vertex by one four-float constant and
// the sampled texel by the vertex's own colour, and the state that makes the
// blend premultiplied. No two backends can disagree about where a sprite went,
// because none of them decides - the null backend included, which runs this
// file too, and that is what makes its recording worth asserting on.
//
// THE ONE TERM A BACKEND STILL OWNS is where the pane itself sits in the thing
// being drawn into, because that is the one question whose answer is not the
// same shape on every API behind this seam. Direct3D measures a viewport down
// from the render target's top left and needs no height at all. GL measures up
// from the bottom and so has to subtract from one, which it reads from the
// window rather than from a cached copy, because a cached copy is wrong for the
// whole of every drag-resize (engine/render/gl/backend.h, Impl::drawable_size).
// Vulkan hands the rasteriser a viewport whose origin is the pane's BOTTOM edge
// and whose height is negative, which inverts y for the whole pipeline and
// makes the flip pane-local rather than buffer-relative - so the buffer's
// height never enters it (engine/render/vulkan/renderer.cpp). Each keeps the
// sentence above true rather than nearly true.
//
// THE CORNER ORDER IS PART OF THE CONTRACT: 0 is the destination's top left, 1
// its top right, 2 its bottom left, 3 its bottom right. A backend's index
// buffer is built from that and from nothing else, so the two triangles are
// (0,1,2) and (1,3,2).

namespace labrador
{
	// A sprite's corners, and the indices of the two triangles over them.
	constexpr int vertices_per_sprite = 4;
	constexpr int indices_per_sprite = 6;

	// The 16-bit index list for `sprites` consecutive quads: for each, the
	// triangles (0,1,2) and (1,3,2) counted from its first corner. A backend
	// builds its index buffer from this once, for the most sprites one draw
	// call takes. Throws std::invalid_argument for a negative count, or for
	// one whose last corner has no 16-bit index (more than 16384 sprites).
	std::vector<unsigned short> quad_indices(int sprites);

	// What a backend's vertex shader multiplies a vertex position by to take
	// it from view pixels to clip space: a scale, then an offset, per axis.
	// Sixteen bytes, in the order sprite.hlsl reads them.
	struct PixelsToClip
	{
		float x_scale = 0.0f;
		float y_scale = 0.0f;
		float x_offset = 0.0f;
		float y_offset = 0.0f;
	};

	// The transform for a pane `width` by `height` pixels:
	// (2 / width, -2 / height, -1, 1), and a zero scale for a size that is
	// not positive.
	//
	// THIS IS WHERE Y RUNNING DOWN IS DECIDED. The seam's y increases down
	// the screen and clip space's increases up, so the y scale is negative
	// and its offset is +1 rather than -1. Every backend writes these four
	// numbers. Where a pane sits in its buffer is the backend's own term:
	// GL measures a viewport from the bottom, and Vulkan, whose clip space
	// runs the other way, hands the rasteriser a negative viewport height.
	// The pane's position is not in the transform, because the rasteriser
	// maps clip space onto the viewport wherever it is.
	PixelsToClip pixels_to_clip(float width, float height);

	// Fills `corners[4]` for a sprite drawn into `destination`.
	//
	// `destination` is in view pixels and `source` in texels of a texture
	// `texture_size` texels across. `origin` is in UNSCALED SOURCE TEXELS - so
	// an 8x8 destination over a 2x2 source scales an origin of two texels into
	// a shift of eight pixels, which is the term the seam states and the one
	// most often assumed to be destination pixels instead.
	//
	// THE DESTINATION TRUNCATES. Each of its four edges is taken to a whole
	// pixel by dropping the fraction, and the size is the difference of the
	// truncated edges rather than the truncation of the size - which is not the
	// same number, and is why this takes a rectangle rather than a position and
	// a size. A right edge of 18.9 becomes 18 and is exclusive.
	void build_sprite_quad(const RectangleF& destination,
		const RectangleI& source,
		const Vector2F& texture_size,
		const Colour& tint,
		float rotation,
		const Vector2F& origin,
		SpriteFlip flip,
		SpriteVertex* corners);

	// The same, for a sprite placed by a position and a uniform scale over its
	// source rather than by a rectangle.
	//
	// NOTHING TRUNCATES HERE, and that is the difference that matters. Text is
	// laid out by this: a pen advance is fractional in most fonts, and rounding
	// each glyph to a whole pixel would make a line of text drift against its
	// own measurement. There is no flip because no caller flips text, and
	// flipped text is named in RenderPixelTests as something nothing pins.
	//
	// SO THIS IS WHERE THE CONTRACT STOPS DECIDING A PIXEL. A position half a
	// pixel off a whole one puts every pixel centre on a texel edge, and the
	// texel the point filter picks there is the rasteriser's rounding of an
	// interpolated coordinate rather than anything written here. The caller
	// avoids it, as renderer.h's draw_text says; a nudge applied here would
	// move every fractional position to fix one of them.
	void build_scaled_quad(const Vector2F& position,
		float scale,
		const RectangleI& source,
		const Vector2F& texture_size,
		const Colour& tint,
		float rotation,
		const Vector2F& origin,
		SpriteVertex* corners);

	// One glyph of a line of text, at the pen the walk (font.h) reported.
	//
	// `position`, `scale`, `tint` and `rotation` are the whole string's, and
	// `origin` is the caller's origin for the string - all four the same for
	// every glyph in it. What varies per glyph is `glyph` and `pen`.
	//
	// THIS IS THE TERM THE WALK DELIBERATELY DOES NOT CARRY. for_each_glyph
	// reports pen.y as the TOP OF THE LINE and leaves the glyph's own y_offset
	// out, because measurement wants the line and drawing wants the bearing;
	// this is where drawing adds it back.
	//
	// The pen subtracts because it moves the glyph and an origin moves the
	// string: shifting the origin left by the pen puts the glyph right of the
	// string's position by exactly the pen. Both are in unscaled source
	// texels, which is what build_scaled_quad already means by an origin, so
	// the two compose without a conversion.
	void build_glyph_quad(const Vector2F& position,
		float scale,
		const Glyph& glyph,
		const Vector2F& pen,
		const Vector2F& texture_size,
		const Colour& tint,
		float rotation,
		const Vector2F& origin,
		SpriteVertex* corners);

	// The axis-aligned box around the quad build_sprite_quad would build before
	// truncation from the same destination, source, rotation and origin,
	// measured in world units before the camera maps and truncates it.
	//
	// The destination rectangle is where a sprite lands only when its origin
	// is zero and its rotation is zero. An authored frame origin shifts the
	// sprite by that many texels' worth of destination, and a rotation turns
	// it about its top left, so a sprite at x=100 with an origin of its own
	// width draws across x=80..100 - and a cull against x=100..120 would drop
	// it from any view that ends at x=90 while it is plainly inside, on every
	// backend at once, because none of them decides this.
	//
	// `origin` is the WHOLE origin - the frame's authored one plus the
	// caller's, summed the way SpriteSheet::draw sums them - in unscaled
	// source texels, exactly as build_sprite_quad takes it.
	//
	// At zero units per pixel (layout) the box is tight around the untruncated
	// corners. A cull passes the view's nonnegative world units per pixel,
	// and the box grows by a bound on the quantization error: each truncated
	// edge moves by less than one pixel and a size by less than two.
	// Rotation mixes those errors and the source-relative pivot scales them,
	// including origins outside the source rectangle.
	RectangleF sprite_world_bounds(
		const RectangleF& destination,
		const RectangleI& source, float rotation,
		const Vector2F& origin, float units_per_pixel = 0.0f);

	// The same, for a string laid out by build_glyph_quad: `measured_size`
	// is the unscaled size of its enclosing local rectangle, and
	// the box is that size, scaled, sitting `origin` scaled texels up and
	// left of `position`, turned about `position`. Font::measure reports a
	// layout extent; callers enclosing drawn glyph cells as well must include
	// overhanging bearings and subtract the local rectangle's position from
	// the text's original origin. The transform then keeps that origin fixed.
	RectangleF text_quad_bounds(const Vector2F& position,
		float scale,
		const Vector2F& measured_size,
		float rotation,
		const Vector2F& origin);

	// A texture handle a backend has resolved: whatever its view's draw()
	// records, and the size in texels that the quad arithmetic needs.
	// `Texture` is a pointer, a reference or a handle, as the backend's
	// draw() takes it.
	template <typename Texture>
	struct ResolvedTexture
	{
		Texture texture;
		Vector2F size;
	};

	// DrawList::draw_sprite once the backend has resolved the handle. The
	// view's camera maps `destination`, build_sprite_quad builds the corners,
	// and the view records them. `View` is the backend's DrawList::View; it
	// has a `camera` and a `draw(texture, corners)`. A template rather than a
	// virtual call, because it runs once per sprite (T8).
	template <typename View, typename Texture>
	void record_sprite(View& view,
		const ResolvedTexture<Texture>& texture,
		const RectangleI& source,
		const RectangleF& destination,
		const Colour& tint,
		float rotation,
		const Vector2F& origin,
		SpriteFlip flip)
	{
		SpriteVertex corners[vertices_per_sprite];
		build_sprite_quad(view.camera.calculate_view_rectangle(destination),
			source, texture.size, tint, rotation, origin, flip, corners);
		view.draw(texture.texture, corners);
	}

	// DrawList::draw_text once the backend has resolved the font's atlas. A
	// glyph is a sprite: the font walks the text (wide or zero-allocation
	// UTF-8), build_glyph_quad places each glyph, and the view records it.
	template <typename View, typename Texture, typename TextView>
	void record_text(View& view,
		const Font& font,
		const ResolvedTexture<Texture>& atlas,
		const TextView& text,
		const Vector2F& position,
		const Colour& tint,
		float scale,
		float rotation,
		const Vector2F& origin)
	{
		const Vector2F screen_position =
			view.camera.calculate_view_position(position);
		const float screen_scale = view.camera.calculate_view_scale(scale);

		font.for_each_glyph(text,
			[&](const Glyph& glyph, const Vector2F& pen)
			{
				SpriteVertex corners[vertices_per_sprite];
				build_glyph_quad(screen_position, screen_scale, glyph, pen,
					atlas.size, tint, rotation, origin, corners);
				view.draw(atlas.texture, corners);
			});
	}

	// One view's recording for a backend that draws the frame from memory at
	// submit: the corners of every sprite, and the runs that say what to draw
	// them with. A draw touches no driver, which is what lets several workers
	// record at once into an API that is single-threaded, or whose command
	// pools are. The GL and Vulkan backends' DrawList::View is one of these;
	// the Direct3D backends record into a deferred context and a command
	// list instead. `TextureKey` is what a run compares to decide whether the
	// next sprite joins it: a GL texture name, or a pointer to a Vulkan
	// texture.
	// DrawList::draw_triangles once the backend has resolved the white texture.
	template <typename View, typename Texture>
	void record_triangles(View& view,
		const Texture& white_texture,
		std::span<const PrimitiveVertex> vertices)
	{
		if (vertices.empty())
		{
			return;
		}
		if ((vertices.size() % 3) != 0)
		{
			throw std::invalid_argument(
				"DrawList::draw_triangles - vertex count must be a multiple of 3.");
		}
		static_cast<void>(view.camera.calculate_view_scale(1.0f));
		for (std::size_t i = 0; i < vertices.size(); i += 3)
		{
			SpriteVertex triangle[3];
			for (std::size_t c = 0; c < 3; ++c)
			{
				triangle[c].position =
					view.camera.calculate_view_position(vertices[i + c].position);
				triangle[c].colour = vertices[i + c].colour;
				triangle[c].texcoord = Vector2F(0.5f, 0.5f);
			}
			view.draw_triangle(white_texture, triangle);
		}
	}

	// DrawList::draw_polygon once the backend has resolved the white texture.
	template <typename View, typename Texture>
	void record_polygon(View& view,
		const Texture& white_texture,
		std::span<const Vector2F> points,
		const Colour& colour)
	{
		if (points.size() < 3)
		{
			return;
		}
		static_cast<void>(view.camera.calculate_view_scale(1.0f));
		const SpriteVertex anchor{
			view.camera.calculate_view_position(points[0]),
			colour,
			Vector2F(0.5f, 0.5f)
		};
		SpriteVertex previous{
			view.camera.calculate_view_position(points[1]),
			colour,
			Vector2F(0.5f, 0.5f)
		};
		for (std::size_t i = 2; i < points.size(); ++i)
		{
			const SpriteVertex current{
				view.camera.calculate_view_position(points[i]),
				colour,
				Vector2F(0.5f, 0.5f)
			};
			const SpriteVertex triangle[3] = { anchor, previous, current };
			view.draw_triangle(white_texture, triangle);
			previous = current;
		}
	}

	// Whether a recorded run draws indexed quads (4 vertices -> 6 indices) or
	// non-indexed triangles (3 vertices per triangle).
	enum class RunTopology
	{
		quads,
		triangles,
	};

	// Intersects `viewport_pixels` with an optional clip rectangle, clamping
	// non-positive extents to zero.
	inline RectangleI intersect_clip_rect(const RectangleI& viewport_pixels,
		const std::optional<RectangleI>& clip_rect)
	{
		const std::int64_t vp_left = viewport_pixels.x;
		const std::int64_t vp_top = viewport_pixels.y;
		const std::int64_t vp_width =
			(std::max)(std::int64_t{ 0 },
				static_cast<std::int64_t>(viewport_pixels.width));
		const std::int64_t vp_height =
			(std::max)(std::int64_t{ 0 },
				static_cast<std::int64_t>(viewport_pixels.height));
		if (!clip_rect.has_value())
		{
			return RectangleI(viewport_pixels.x, viewport_pixels.y,
				static_cast<int>(vp_width), static_cast<int>(vp_height));
		}
		const std::int64_t cr_left = clip_rect->x;
		const std::int64_t cr_top = clip_rect->y;
		const std::int64_t cr_width =
			(std::max)(std::int64_t{ 0 },
				static_cast<std::int64_t>(clip_rect->width));
		const std::int64_t cr_height =
			(std::max)(std::int64_t{ 0 },
				static_cast<std::int64_t>(clip_rect->height));
		const std::int64_t left = (std::max)(vp_left, cr_left);
		const std::int64_t top = (std::max)(vp_top, cr_top);
		const std::int64_t right = (std::min)(vp_left + vp_width,
			cr_left + cr_width);
		const std::int64_t bottom = (std::min)(vp_top + vp_height,
			cr_top + cr_height);
		const std::int64_t max_int =
			static_cast<std::int64_t>((std::numeric_limits<int>::max)());
		const int width = static_cast<int>((std::clamp)(
			right - left, std::int64_t{ 0 }, max_int));
		const int height = static_cast<int>((std::clamp)(
			bottom - top, std::int64_t{ 0 }, max_int));
		return RectangleI(static_cast<int>(left), static_cast<int>(top),
			width, height);
	}

	template <typename TextureKey>
	struct RunRecorder
	{
		// A run of vertices that share everything a draw call fixes. Closed
		// and pushed when any of them changes, or at the end of the view.
		struct Run
		{
			Viewport viewport;
			std::optional<RectangleI> clip_rect;
			TextureKey texture{};
			TextureFilter filter = TextureFilter::point;
			RunTopology topology = RunTopology::quads;
			int first_vertex = 0;
			int vertex_count = 0;
		};

		// How many sprites one indexed quad run may hold. The backend builds
		// its index buffer once for this many and draws each run from its first
		// vertex, so a longer run is split rather than growing anything.
		// 16-bit indices would allow 16384; 2048 is 256KB of vertices.
		static constexpr int max_run_sprites = 2048;
		static constexpr int max_quad_vertices =
			max_run_sprites * vertices_per_sprite;
		static constexpr int max_triangle_vertices =
			(max_quad_vertices / 3) * 3;

		std::vector<SpriteVertex> vertices;
		std::vector<Run> runs;

		// The run being built. Not in `runs` until something closes it.
		Run open;
		bool open_valid = false;

		// Reset at the top of every frame, not carried across one.
		Camera camera = Camera::default_camera;
		TextureFilter filter = TextureFilter::point;
		Viewport viewport;
		std::optional<RectangleI> clip_rect;

		// Whether anything has been recorded into this view this frame. It
		// is what makes a dropped view detectable - see
		// Renderer::set_view_count.
		bool touched = false;

		// Appends one sprite's four corners, joining the open run when the
		// topology, texture, filter, viewport and clip rect all match and it
		// has room.
		void record(TextureKey texture, const SpriteVertex* corners)
		{
			const int first = static_cast<int>(this->vertices.size());

			const bool joins = this->open_valid &&
				this->open.topology == RunTopology::quads &&
				this->open.texture == texture &&
				this->open.filter == this->filter &&
				this->open.viewport == this->viewport &&
				this->open.clip_rect == this->clip_rect &&
				this->open.vertex_count + vertices_per_sprite <= max_quad_vertices;

			if (!joins)
			{
				this->close_run();
				this->open.viewport = this->viewport;
				this->open.clip_rect = this->clip_rect;
				this->open.texture = texture;
				this->open.filter = this->filter;
				this->open.topology = RunTopology::quads;
				this->open.first_vertex = first;
				this->open.vertex_count = 0;
				this->open_valid = true;
			}

			this->vertices.insert(this->vertices.end(), corners,
				corners + vertices_per_sprite);
			this->open.vertex_count += vertices_per_sprite;
			this->touched = true;
		}

		// Appends one triangle's three vertices, joining the open run when the
		// topology, texture, filter, viewport and clip rect all match and it
		// has room.
		void record_triangle(TextureKey texture, const SpriteVertex* triangle)
		{
			const int first = static_cast<int>(this->vertices.size());

			const bool joins = this->open_valid &&
				this->open.topology == RunTopology::triangles &&
				this->open.texture == texture &&
				this->open.filter == this->filter &&
				this->open.viewport == this->viewport &&
				this->open.clip_rect == this->clip_rect &&
				this->open.vertex_count + 3 <= max_triangle_vertices;

			if (!joins)
			{
				this->close_run();
				this->open.viewport = this->viewport;
				this->open.clip_rect = this->clip_rect;
				this->open.texture = texture;
				this->open.filter = this->filter;
				this->open.topology = RunTopology::triangles;
				this->open.first_vertex = first;
				this->open.vertex_count = 0;
				this->open_valid = true;
			}

			this->vertices.insert(this->vertices.end(), triangle, triangle + 3);
			this->open.vertex_count += 3;
			this->touched = true;
		}

		// Pushes the open run if it holds anything.
		void close_run()
		{
			if (this->open_valid && this->open.vertex_count != 0)
			{
				this->runs.push_back(this->open);
			}
			this->open_valid = false;
		}

		// Forgets the frame: every vertex and run, the camera, filter and clip.
		void reset()
		{
			this->camera = Camera::default_camera;
			this->filter = TextureFilter::point;
			this->clip_rect.reset();
			this->vertices.clear();
			this->runs.clear();
			this->open_valid = false;
			this->touched = false;
		}
	};
}
