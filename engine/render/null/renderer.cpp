#include "engine/render/null/backend.h"

#include "engine/math/rectanglef.h"
#include "engine/math/rectanglei.h"
#include "engine/math/vector2f.h"
#include "engine/render/font.h"
#include "engine/render/renderer_checks.h"
#include "engine/render/sprite_geometry.h"
#include "engine/render/sprite_vertex.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace labrador
{
	// --- Renderer::Impl ------------------------------------------------------

	void Renderer::Impl::reset_views()
	{
		for (std::unique_ptr<DrawList::View>& view : this->views)
		{
			view->reset();
			view->viewport = Viewport(0.0f, 0.0f,
				static_cast<float>(this->width),
				static_cast<float>(this->height));
		}
	}

	// --- DrawList::View ------------------------------------------------------

	void DrawList::View::draw(TextureHandle texture,
		const SpriteVertex* corners)
	{
		RecordedSprite sprite;
		sprite.order = this->next_draw_order++;
		sprite.texture = texture;
		sprite.target = this->target_handle;
		sprite.filter = this->filter;
		sprite.viewport = this->viewport;
		sprite.clip_rect = this->clip_rect;
		for (std::size_t i = 0; i < std::size(sprite.corners); i++)
		{
			sprite.corners[i] = corners[i];
		}

		// NO BATCHING, AND NOTHING TO BATCH FOR. The rasterising backends group
		// a run of sprites sharing a texture into one draw call because a draw
		// call costs something - one texture per call and a change is a flush.
		// Nothing here costs anything, and a test asking "what was drawn" wants
		// the sprites it asked for rather than the runs a driver would have
		// preferred.
		this->sprites.push_back(sprite);
		this->touched = true;
	}

	void DrawList::View::draw_triangle(TextureHandle texture,
		const SpriteVertex* triangle)
	{
		std::ignore = texture;
		RecordedTriangle recorded;
		recorded.order = this->next_draw_order++;
		recorded.target = this->target_handle;
		recorded.viewport = this->viewport;
		recorded.clip_rect = this->clip_rect;
		for (std::size_t i = 0; i < 3; ++i)
		{
			recorded.vertices[i] = triangle[i];
		}
		this->triangles.push_back(recorded);
		this->touched = true;
	}

	void DrawList::View::reset()
	{
		this->camera = Camera::default_camera;
		this->filter = TextureFilter::point;
		this->clip_rect.reset();
		this->target_handle = TextureHandle();
		this->next_draw_order = 0;
		this->sprites.clear();
		this->triangles.clear();
		this->touched = false;
		this->stats = {};
	}

	// --- DrawList ------------------------------------------------------------

	void DrawList::set_viewport(const Viewport& viewport)
	{
		this->view_->viewport = viewport;
	}

	void DrawList::set_clip_rect(const RectangleI& rect)
	{
		if (this->view_->clip_rect != rect)
		{
			++this->view_->stats.clip_changes;
		}
		this->view_->clip_rect = rect;
	}

	void DrawList::clear_clip_rect()
	{
		if (this->view_->clip_rect.has_value())
		{
			++this->view_->stats.clip_changes;
		}
		this->view_->clip_rect.reset();
	}

	std::optional<RectangleI> DrawList::clip_rect() const
	{
		return this->view_->clip_rect;
	}

	void DrawList::set_camera(const Camera& camera)
	{
		this->view_->camera = camera;
	}

	const Camera& DrawList::camera() const
	{
		return this->view_->camera;
	}

	const Viewport& DrawList::viewport() const
	{
		return this->view_->viewport;
	}

	void DrawList::set_filter(TextureFilter filter)
	{
		if (this->view_->filter != filter)
		{
			++this->view_->stats.filter_changes;
		}
		this->view_->filter = filter;
	}

	TextureFilter DrawList::filter() const
	{
		return this->view_->filter;
	}

	void DrawList::draw_sprite(TextureHandle texture,
		const RectangleI& source,
		const RectangleF& destination,
		const Colour& tint,
		float rotation,
		const Vector2F& origin,
		SpriteFlip flip,
		float layer_depth)
	{
		std::ignore = layer_depth;

		// THE SAME GEOMETRY THE REAL BACKENDS RUN, which is what makes a
		// recording worth asserting on. The recording keeps the handle, and
		// the size comes from the texture it names.
		if (this->view_->owner == nullptr || this->view_->owner->resources == nullptr)
		{
			throw std::logic_error(
				"DrawList requires Renderer::set_resources to be set before drawing.");
		}
		if (this->view_->target_handle.valid() &&
			texture == this->view_->target_handle)
		{
			throw std::logic_error(
				"DrawList::draw_sprite - a view cannot sample the render target it is drawing into.");
		}
		const Vector2F size =
			this->view_->owner->resources->impl()->texture(texture)->size();

		const ResolvedTexture<TextureHandle> resolved{ texture, size };
		record_sprite(*this->view_, resolved, source, destination, tint,
			rotation, origin, flip);
	}

	void DrawList::draw_sprite(TextureHandle texture,
		const RectangleF& destination,
		const Colour& tint,
		float rotation,
		const Vector2F& origin,
		SpriteFlip flip)
	{
		if (this->view_->owner == nullptr || this->view_->owner->resources == nullptr)
		{
			throw std::logic_error(
				"DrawList requires Renderer::set_resources to be set before drawing.");
		}
		const Vector2I size =
			this->view_->owner->resources->impl()->texture(texture)->texel_size();
		this->draw_sprite(texture, RectangleI(0, 0, size.x, size.y),
			destination, tint, rotation, origin, flip, 0.0f);
	}

	void DrawList::draw_sprite(TextureHandle texture,
		const Vector2F& position,
		const Colour& tint,
		float rotation,
		const Vector2F& origin,
		SpriteFlip flip)
	{
		if (this->view_->owner == nullptr || this->view_->owner->resources == nullptr)
		{
			throw std::logic_error(
				"DrawList requires Renderer::set_resources to be set before drawing.");
		}
		const Vector2I size =
			this->view_->owner->resources->impl()->texture(texture)->texel_size();
		this->draw_sprite(texture, RectangleI(0, 0, size.x, size.y),
			RectangleF(position.x, position.y,
				static_cast<float>(size.x), static_cast<float>(size.y)),
			tint, rotation, origin, flip, 0.0f);
	}

	void DrawList::draw_rect(const RectangleF& destination,
		const Colour& colour, float rotation, const Vector2F& origin)
	{
		if (this->view_->owner == nullptr || this->view_->owner->resources == nullptr)
		{
			throw std::logic_error(
				"DrawList requires Renderer::set_resources to be set before drawing.");
		}
		this->draw_sprite(this->view_->owner->resources->white_texture(),
			RectangleI(0, 0, 1, 1), destination, colour, rotation, origin,
			SpriteFlip::none, 0.0f);
	}

	void DrawList::draw_triangles(std::span<const PrimitiveVertex> vertices)
	{
		if (vertices.empty())
		{
			return;
		}
		if (this->view_->owner == nullptr || this->view_->owner->resources == nullptr)
		{
			throw std::logic_error(
				"DrawList requires Renderer::set_resources to be set before drawing.");
		}
		const TextureHandle white =
			this->view_->owner->resources->white_texture();
		if (this->view_->target_handle.valid() && white == this->view_->target_handle)
		{
			throw std::logic_error(
				"DrawList::draw_triangles - a view cannot sample the render target it is drawing into.");
		}
		static_cast<void>(
			this->view_->owner->resources->impl()->texture(white));
		record_triangles(*this->view_, white, vertices);
	}

	void DrawList::draw_polygon(std::span<const Vector2F> points,
		const Colour& colour)
	{
		if (points.size() < 3)
		{
			return;
		}
		if (this->view_->owner == nullptr || this->view_->owner->resources == nullptr)
		{
			throw std::logic_error(
				"DrawList requires Renderer::set_resources to be set before drawing.");
		}
		const TextureHandle white =
			this->view_->owner->resources->white_texture();
		if (this->view_->target_handle.valid() && white == this->view_->target_handle)
		{
			throw std::logic_error(
				"DrawList::draw_polygon - a view cannot sample the render target it is drawing into.");
		}
		static_cast<void>(
			this->view_->owner->resources->impl()->texture(white));
		record_polygon(*this->view_, white, points, colour);
	}

	namespace
	{
		template <typename View, typename TextView>
		void draw_text_impl(View& view, FontHandle font,
			const TextView& text, const Vector2F& position, const Colour& tint,
			float scale, float rotation, const Vector2F& origin)
		{
			// The font is the seam's table and its atlas this folder's
			// (engine/render/render_resources.h).
			if (view.owner == nullptr || view.owner->resources == nullptr)
			{
				throw std::logic_error(
					"DrawList requires Renderer::set_resources to be set before drawing.");
			}
			const RenderResources& resources = *view.owner->resources;
			const Font& the_font = *resources.font(font);
			const TextureHandle atlas = the_font.atlas();
			if (view.target_handle.valid() && atlas == view.target_handle)
			{
				throw std::logic_error(
					"DrawList::draw_text - a view cannot sample the render target it is drawing into.");
			}
			const Vector2F atlas_size =
				resources.impl()->texture(atlas)->size();
			const ResolvedTexture<TextureHandle> resolved{ atlas, atlas_size };
			record_text(view, the_font, resolved, text, position, tint, scale,
				rotation, origin);
		}
	}

	void DrawList::draw_text(FontHandle font,
		const std::wstring& text,
		const Vector2F& position,
		const Colour& tint,
		float scale,
		float rotation,
		const Vector2F& origin,
		float layer_depth)
	{
		std::ignore = layer_depth;
		draw_text_impl(*this->view_, font, text, position, tint, scale,
			rotation, origin);
	}

	void DrawList::draw_text(FontHandle font,
		std::string_view text,
		const Vector2F& position,
		const Colour& tint,
		float scale,
		float rotation,
		const Vector2F& origin,
		float layer_depth)
	{
		std::ignore = layer_depth;
		draw_text_impl(*this->view_, font, text, position, tint, scale,
			rotation, origin);
	}

	// --- Renderer ------------------------------------------------------------

	Renderer::Renderer() : impl_(std::make_unique<Impl>())
	{

	}

	Renderer::~Renderer() = default;
	Renderer::Renderer(Renderer&&) noexcept = default;
	Renderer& Renderer::operator=(Renderer&&) noexcept = default;

	void Renderer::create_device(void* native_window, int width, int height,
		int view_capacity)
	{
		// The window is ignored rather than rejected when it is null. A test
		// hands nullptr and a shell hands a native window handle, and neither
		// is wrong:
		// this backend has nothing to present to either way, and refusing the
		// second would mean a client could not run against it at all.
		std::ignore = native_window;

		check_view_capacity(view_capacity);

		std::vector<std::unique_ptr<DrawList::View>> new_views;
		new_views.reserve(static_cast<size_t>(view_capacity));
		for (int i = 0; i < view_capacity; i++)
		{
			new_views.push_back(std::make_unique<DrawList::View>());
			new_views.back()->owner = this->impl_.get();
			new_views.back()->reset();
		}

		RenderDeviceInfo info;
		info.backend = "null";
		info.present_mode = "none";
		info.api = "none";
		info.device_name = "No render device";
		info.kind = RenderDeviceKind::null_device;

		this->impl_->width = std::max(width, 1);
		this->impl_->height = std::max(height, 1);
		this->impl_->views = std::move(new_views);
		this->impl_->device_info = std::move(info);
		this->impl_->view_count = 0;
		this->impl_->frame_begun = false;
		this->impl_->frame_submitted = false;
		this->impl_->overlay_start = -1;
		this->impl_->recorded.clear();
		this->impl_->recorded_triangles.clear();
		this->impl_->passes.clear();
		this->impl_->frame_stats = {};
		this->impl_->reset_views();
		this->impl_->device_created = true;
	}

	const RenderDeviceInfo& Renderer::device_info() const
	{
		check_device_created(this->impl_->device_created);
		return this->impl_->device_info;
	}

	std::optional<std::uint32_t> Renderer::texture_dimension_limit() const
	{
		return std::nullopt;
	}

	void Renderer::set_vsync(bool vsync)
	{
		this->impl_->vsync = vsync;
	}

	bool Renderer::vsync() const
	{
		return this->impl_->vsync;
	}

	void Renderer::set_clear_colour(const Colour& colour)
	{
		this->impl_->clear_colour = colour;
	}

	const Colour& Renderer::clear_colour() const
	{
		return this->impl_->clear_colour;
	}

	RenderFrameStats Renderer::frame_stats() const
	{
		return this->impl_->frame_stats;
	}

	bool Renderer::window_size_changed(int width, int height)
	{
		// BEFORE THERE IS A DEVICE THERE IS NOTHING TO REBUILD, and the seam
		// says the answer is false (renderer.h). Reached by a shell that gets a
		// WM_SIZE between creating its window and creating its device, which is
		// an ordering Win32 allows and nothing here forbids -
		// tests/render/renderer_seam_tests.cpp holds all backends to it.
		if (!this->impl_->device_created)
		{
			return false;
		}

		const int clamped_width = std::max(width, 1);
		const int clamped_height = std::max(height, 1);
		if (clamped_width == this->impl_->width && clamped_height == this->impl_->height)
		{
			return false;
		}
		this->impl_->width = clamped_width;
		this->impl_->height = clamped_height;

		// AND THE FRAME IN PROGRESS IS RESTARTED, WHICH THIS BACKEND NEEDS
		// EVEN LESS THAN THE OPENGL ONE AND DOES ANYWAY.
		//
		// renderer.h makes it a term of the seam that a resize arriving
		// mid-frame drops what every view has recorded and reopens them at the
		// new size. On Direct3D 11 that is a correctness fix:
		// its recordings name a render target the resize destroys. Here
		// there is no target and no buffer - a recording is a vector of
		// structs - so this backend could keep every sprite it has been given
		// and hand them all back.
		//
		// It does not, for the reason gl/renderer.cpp already argues at
		// length: the difference would be observable. A caller that draws, is
		// resized under it and submits would see its drawing survive here and
		// vanish on the rasterising backends, from one call, with nothing in
		// the seam
		// to say which to expect - and this is the configuration a client is
		// most likely to be tested in, because it is the one that needs no
		// driver. The most permissive backend teaching a rule that does not
		// hold anywhere else is worse than a divergence a device would catch.
		//
		// view->reset() is also what clears `touched`, so a shell doing
		// exactly what the return value tells it to - re-running its layout
		// mid-frame, from two views to one - may lower the view count here as
		// it may under the rasterising backends.
		//
		// WHAT IS NOT TOUCHED: view_count, because renderer.h says the layout
		// is the shell's to decide and this call is what tells it to decide
		// again; and impl_->recorded, because submit() rebuilds it wholesale
		// and end_frame promises the last recording stays readable until the
		// next begin_frame.
		if (this->impl_->frame_begun)
		{
			this->impl_->frame_submitted = false;
		}
		this->impl_->reset_views();

		return true;
	}

	void Renderer::set_device_notify(DeviceNotify* device_notify)
	{
		// Stored and never called. Nothing here can be lost.
		this->impl_->notify = device_notify;
	}

	void Renderer::set_resources(const RenderResources* resources)
	{
		this->impl_->resources = resources;
	}

	void Renderer::begin_frame()
	{
		this->impl_->frame_submitted = false;
		this->impl_->frame_begun = true;
		this->impl_->overlay_start = -1;

		this->impl_->recorded.clear();
		this->impl_->recorded_triangles.clear();
		this->impl_->passes.clear();
		this->impl_->frame_stats = {};

		this->impl_->reset_views();

		this->impl_->view_count = 0;
	}

	void Renderer::end_frame()
	{
		// Nothing to present. The recording stays until the next begin_frame,
		// so a caller that reads it after this rather than before gets the same
		// answer - which the rasterising backends cannot offer, because
		// presenting discards what they drew.
		this->impl_->frame_begun = false;
	}

	void Renderer::set_view_count(int count)
	{
		check_view_count(count, this->impl_->view_count,
			this->impl_->views);

		this->impl_->view_count = count;
	}

	int Renderer::view_count() const
	{
		return this->impl_->view_count;
	}

	DrawList Renderer::view(int index) const
	{
		check_view_index(index, this->impl_->view_count);
		return DrawList(this->impl_->views[static_cast<size_t>(index)].get());
	}

	void Renderer::set_view_target(int index, TextureHandle target)
	{
		check_view_target_call(this->impl_->frame_begun,
			this->impl_->frame_submitted, index, this->impl_->view_count,
			index >= 0 && index < this->impl_->view_count &&
				this->impl_->views[static_cast<size_t>(index)]->touched);

		DrawList::View& view = *this->impl_->views[static_cast<size_t>(index)];
		if (!target.valid())
		{
			view.target_handle = TextureHandle();
			view.viewport = Viewport(0.0f, 0.0f,
				static_cast<float>(this->impl_->width),
				static_cast<float>(this->impl_->height));
			view.clip_rect.reset();
			return;
		}
		if (this->impl_->resources == nullptr)
		{
			throw std::logic_error(
				"Renderer::set_view_target - no RenderResources attached.");
		}
		const NullTexture* resolved =
			this->impl_->resources->impl()->texture(target);
		if (!resolved->is_render_target())
		{
			throw std::invalid_argument(
				"Renderer::set_view_target - handle does not name a render target.");
		}
		view.target_handle = target;
		const Vector2I size = resolved->texel_size();
		view.viewport = Viewport(0.0f, 0.0f,
			static_cast<float>(size.x), static_cast<float>(size.y));
		view.clip_rect.reset();
	}

	TextureHandle Renderer::view_target(int index) const
	{
		check_view_index(index, this->impl_->view_count,
			"Renderer::view_target");
		return this->impl_->views[static_cast<size_t>(index)]->target_handle;
	}

	void Renderer::submit()
	{
		// ONCE PER FRAME, AND A SECOND CALL ADDS NOTHING (renderer.h). Cleared
		// by begin_frame, which is the only thing that starts a frame.
		if (this->impl_->frame_submitted)
		{
			return;
		}
		this->impl_->frame_submitted = true;

		// In view order, which is the only ordering guarantee the seam makes.
		// Gathering here rather than in draw() is what makes the recording that
		// order rather than the order several workers happened to finish in.
		this->impl_->recorded.clear();
		this->impl_->recorded_triangles.clear();
		this->impl_->frame_stats = {};
		this->impl_->frame_stats.views_submitted =
			static_cast<std::uint32_t>(this->impl_->view_count);
		TextureHandle current_target;
		std::size_t order_base = 0;
		for (int i = 0; i < this->impl_->view_count; i++)
		{
			DrawList::View& view = *this->impl_->views[static_cast<size_t>(i)];
			this->impl_->frame_stats.clip_changes += view.stats.clip_changes;
			this->impl_->frame_stats.filter_changes += view.stats.filter_changes;
			if (view.target_handle != current_target)
			{
				++this->impl_->frame_stats.target_switches;
				current_target = view.target_handle;
			}
			this->impl_->frame_stats.sprite_quads +=
				static_cast<std::uint32_t>(view.sprites.size());
			this->impl_->frame_stats.primitive_triangles +=
				static_cast<std::uint32_t>(view.triangles.size());
			this->impl_->frame_stats.draw_calls +=
				static_cast<std::uint32_t>(
					(view.sprites.empty() ? 0u : 1u) +
					(view.triangles.empty() ? 0u : 1u));
			for (RecordedSprite& sprite : view.sprites)
			{
				sprite.view = i;
				sprite.order += order_base;
				this->impl_->recorded.push_back(sprite);
			}
			for (RecordedTriangle& triangle : view.triangles)
			{
				triangle.view = i;
				triangle.order += order_base;
				this->impl_->recorded_triangles.push_back(triangle);
			}
			order_base += view.next_draw_order;
		}

		// One pass per material per frame, whatever the view count, between
		// the processed views and the overlay ones.
		this->impl_->passes.clear();
		// A count lowered below the overlay after begin_overlay leaves fewer
		// processed views than the boundary says, as a device backend draws.
		const int processed = this->impl_->overlay_start >= 0
			? std::min(this->impl_->overlay_start, this->impl_->view_count)
			: this->impl_->view_count;
		for (const PostEffect effect : this->impl_->post_effects)
		{
			if (this->impl_->materials.has_selection())
			{
				this->impl_->passes.push_back(RecordedPass{ PostEffect::identity,
					this->impl_->materials.values(), processed, this->impl_->width,
					this->impl_->height, this->impl_->materials.selected() });
				continue;
			}
			const PostValues& values =
				this->impl_->post_values[static_cast<size_t>(effect)];
			// The material a device backend draws: identity for a CRT with
			// every term off.
			const PostEffect drawn =
				effective_post_effect(effect, values);
			this->impl_->passes.push_back(RecordedPass{ drawn, values,
				processed, this->impl_->width, this->impl_->height });
		}
		if (!this->impl_->passes.empty())
		{
			const std::uint32_t pass_count =
				static_cast<std::uint32_t>(this->impl_->passes.size());
			this->impl_->frame_stats.target_switches += pass_count;
			this->impl_->frame_stats.draw_calls += pass_count;
		}
	}

	void Renderer::set_post_effects(std::span<const PostEffect> effects)
	{
		check_post_chain(effects, this->impl_->frame_begun);
		this->impl_->post_effects.assign(effects.begin(), effects.end());
		this->impl_->materials.clear_selection();
	}

	void Renderer::set_post_values(PostEffect effect, const PostValues& values)
	{
		check_post_values_for_builtin(this->impl_->materials.has_selection());
		check_post_values(this->impl_->post_effects, effect, values);
		this->impl_->post_values[static_cast<size_t>(effect)] = values;
	}

	MaterialHandle Renderer::add_material(const MaterialSource& source)
	{
		return this->impl_->materials.add(source, MaterialKind::null,
			this->impl_->device_created, this->impl_->frame_begun);
	}

	void Renderer::set_post_material(MaterialHandle material)
	{
		std::vector<PostEffect> chain{ PostEffect::identity };
		this->impl_->materials.select(material, this->impl_->frame_begun);
		this->impl_->post_effects.swap(chain);
	}

	void Renderer::set_post_values(MaterialHandle material, const PostValues& values)
	{
		this->impl_->materials.set_values(material, values);
	}

	void Renderer::begin_overlay()
	{
		Impl& impl = *this->impl_;
		check_begin_overlay(impl.frame_begun, impl.frame_submitted,
			impl.overlay_start, impl.view_count,
			static_cast<int>(impl.views.size()));
		const int overlay = impl.view_count;

		for (std::size_t i = static_cast<std::size_t>(overlay);
			i < impl.views.size(); i++)
		{
			impl.views[i]->reset();
			impl.views[i]->viewport = Viewport(0.0f, 0.0f,
				static_cast<float>(impl.width),
				static_cast<float>(impl.height));
		}
		impl.overlay_start = overlay;
		this->set_view_count(overlay + 1);
	}

	Vector2F Renderer::back_buffer_size() const
	{
		return { static_cast<float>(this->impl_->width),
			static_cast<float>(this->impl_->height) };
	}

	void Renderer::read_back_buffer(std::vector<unsigned char>& pixels)
	{
		std::ignore = pixels;

		// THE ONE THING THIS BACKEND CANNOT DO, and it says so rather than
		// answering with a black rectangle. Rasterising would mean an extra
		// implementation of the pixel contract plus a BC decoder plus a fill
		// rule that agreed with every rasterising backend exactly - and those
		// already agree with each other byte for byte across the golden set
		// of images, which is the standard a software one would have to meet. A
		// large thing to build and a larger one to be quietly wrong about.
		// recording.h says what to read instead.
		throw std::logic_error("The null backend records what it was asked to "
			"draw and never draws it, so there is no back buffer to read. Use "
			"recorded_sprites() from engine/render/null/recording.h, or build "
			"a configuration with a real backend for RenderPixelTests.");
	}

	// Nothing to mark, and nothing listening.
	void Renderer::begin_marker(const wchar_t* name) { std::ignore = name; }
	void Renderer::end_marker() { }
	void Renderer::set_marker(const wchar_t* name) { std::ignore = name; }

	// --- recording.h ---------------------------------------------------------

	const std::vector<RecordedSprite>& recorded_sprites(
		const Renderer& renderer)
	{
		return renderer.impl()->recorded;
	}

	const std::vector<RecordedTriangle>& recorded_triangles(
		const Renderer& renderer)
	{
		return renderer.impl()->recorded_triangles;
	}

	const std::vector<RecordedPass>& recorded_passes(const Renderer& renderer)
	{
		return renderer.impl()->passes;
	}

	const Colour& recorded_clear_colour(const Renderer& renderer)
	{
		return renderer.impl()->clear_colour;
	}
}
