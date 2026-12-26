#include "engine/render/vulkan/backend.h"

#include "engine/math/rectanglei.h"
#include "engine/math/vector2f.h"
#include "engine/render/renderer_checks.h"
#include "engine/render/sprite_geometry.h"
#include "engine/render/sprite_vertex.h"
#include "engine/render/text_encoding.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace labrador
{
	namespace
	{
		bool names_software(std::string name)
		{
			std::transform(name.begin(), name.end(), name.begin(),
				[](unsigned char character)
				{
					return static_cast<char>(std::tolower(character));
				});

			return name.find("llvmpipe") != std::string::npos ||
				name.find("lavapipe") != std::string::npos ||
				name.find("swiftshader") != std::string::npos ||
				name.find("software rasterizer") != std::string::npos;
		}

		// The device DeviceResources selected, and the present mode it
		// configured on its swapchain.
		RenderDeviceInfo selected_device(const DeviceResources& resources)
		{
			VkPhysicalDeviceProperties properties = {};
			vkGetPhysicalDeviceProperties(resources.owner().physical_device,
				&properties);

			RenderDeviceInfo info;
			info.backend = "vulkan";
			info.present_mode = resources.present_mode_name();
			info.api = "Vulkan " +
				std::to_string(VK_VERSION_MAJOR(properties.apiVersion)) + "." +
				std::to_string(VK_VERSION_MINOR(properties.apiVersion)) + "." +
				std::to_string(VK_VERSION_PATCH(properties.apiVersion));
			info.device_name = properties.deviceName;
			info.vendor_id = properties.vendorID;
			info.device_id = properties.deviceID;
			info.kind = properties.deviceType ==
				VK_PHYSICAL_DEVICE_TYPE_CPU || names_software(info.device_name)
				? RenderDeviceKind::software : RenderDeviceKind::hardware;
			return info;
		}

		std::optional<std::uint32_t> selected_texture_limit(
			const DeviceResources& resources)
		{
			VkPhysicalDeviceProperties properties = {};
			vkGetPhysicalDeviceProperties(resources.owner().physical_device,
				&properties);
			return properties.limits.maxImageDimension2D > 0
				? std::optional<std::uint32_t>(properties.limits.maxImageDimension2D)
				: std::nullopt;
		}

		// Pixels to clip space.
		//
		// THE SAME FOUR NUMBERS THE DIRECT3D 11 BACKEND WRITES, AND THAT IS A
		// CLAIM ABOUT THE VIEWPORT RATHER THAN ABOUT THE SHADER. Vulkan's clip
		// space has y increasing DOWN where D3D's and GL's increase up, so this
		// shader - which is theirs, unchanged - would draw every frame upside
		// down here. What puts it right is a negative viewport height in
		// submit() below, which is core since 1.1 and is exactly the term
		// renderer.h says every backend decides for itself: where a pane sits
		// in the buffer. GL subtracts the pane's bottom edge from the
		// framebuffer height; this one negates the height. Neither reaches
		// engine/render/sprite.hlsl, which is the test that they belong to a
		// backend.
		void fill_transform(float* transform, const RectangleI& pixels)
		{
			const PixelsToClip values = pixels_to_clip(
				static_cast<float>(pixels.width),
				static_cast<float>(pixels.height));
			transform[0] = values.x_scale;
			transform[1] = values.y_scale;
			transform[2] = values.x_offset;
			transform[3] = values.y_offset;
		}

		// The shader modules and pipelines live in pipelines.cpp.
	}

	// --- DrawList::View, DrawList live in draw_list.cpp ----------------------

	// --- Renderer::Impl ------------------------------------------------------

	Renderer::Impl::Impl()
	{
		this->device_resources.register_device_notify(this);
	}

	Renderer::Impl::~Impl()
	{
		// BEFORE device_resources GOES, which is why this destructor exists at
		// all. Members are destroyed in reverse declaration order, so
		// device_resources - declared first - is destroyed last, and everything
		// below it here is a handle whose owner it is. Nothing may be freed
		// while the GPU is reading it, and this API tracks none of that for
		// you.
		//
		// THE WAIT IS THE LINE BELOW AND NOT INSIDE
		// destroy_device_dependent_resources, which contains none. It matters
		// because the OTHER caller is handle_device_lost, by way of
		// on_device_lost, and that path does its own wait first - a second one
		// inside would be on a device that has just gone.
		//
		// AND IT ANSWERS RATHER THAN THROWS, for the reason ~DeviceResources
		// gives: this destructor is implicitly noexcept, so a throw out of the
		// wait would be std::terminate on an ordinary exit and the wait would
		// not have happened either way. T6: teardown stays silent.
		std::ignore = this->device_resources.try_wait_for_gpu();
		this->destroy_device_dependent_resources();
	}

	void Renderer::Impl::create_device_dependent_resources()
	{
		this->pipelines.create(this->device_resources, this->materials,
			DrawList::View::max_run_sprites);
	}

	void Renderer::Impl::destroy_device_dependent_resources()
	{
		this->pipelines.destroy(this->device_resources.device());
	}

	void Renderer::Impl::reset_views()
	{
		const VkExtent2D extent = this->device_resources.colour_extent();

		for (std::unique_ptr<DrawList::View>& view : this->views)
		{
			view->reset();
			view->viewport = Viewport(0.0f, 0.0f,
				static_cast<float>(extent.width),
				static_cast<float>(extent.height));
		}
	}

	void Renderer::Impl::abandon_recording()
	{
		// Drop the old CPU recording even if open_frame later fails before
		// reaching its reset against the new colour target's extent.
		this->reset_views();
		this->device_resources.abandon_commands();
	}

	void Renderer::Impl::open_frame()
	{
		// THE CLEAR IS A TRANSFER RATHER THAN A RENDER PASS' loadOp, and
		// device_resources.cpp's create_render_pass says why: a pass that
		// cleared would have to be begun here and stay open across every call
		// the caller makes before submit(), including the ones the seam allows
		// to throw. This costs two image barriers a frame and buys a render
		// pass whose whole life is inside submit().
		//
		// WITH A CHAIN, BOTH ARE CLEARED: the scene because the processed
		// views draw into it, and the colour target so that a frame begun and
		// never submitted presents black rather than the last frame's post
		// output (docs/effects.md#4.1).
		const bool scene = this->device_resources.has_scene_target();

		this->device_resources.transition_colour(
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
		if (scene)
		{
			this->device_resources.transition_scene(
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
		}

		VkClearColorValue clear_value = {};
		clear_value.float32[0] = this->clear_colour.r;
		clear_value.float32[1] = this->clear_colour.g;
		clear_value.float32[2] = this->clear_colour.b;
		clear_value.float32[3] = this->clear_colour.a;

		VkImageSubresourceRange range = {};
		range.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		range.levelCount = 1;
		range.layerCount = 1;

		vkCmdClearColorImage(this->device_resources.commands(),
			this->device_resources.colour_target(),
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &clear_value, 1, &range);
		if (scene)
		{
			vkCmdClearColorImage(this->device_resources.commands(),
				this->device_resources.scene_target(),
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &clear_value, 1, &range);
		}

		this->device_resources.transition_colour(
			VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		if (scene)
		{
			this->device_resources.transition_scene(
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		}

		// The views the frame will draw into, against the buffer that now
		// exists. view_count is deliberately not touched: begin_frame sets it
		// to zero before calling this and a resize must not, because the layout
		// is the shell's to decide and the resize is what tells it to decide
		// again (renderer.h, window_size_changed).
		this->reset_views();
	}

	void Renderer::Impl::on_device_lost()
	{
		this->texture_limit.reset();
		this->device_info = {};
		this->frame_begun = false;
		this->frame_submitted = false;
		this->cleared_targets.clear();
		for (std::unique_ptr<DrawList::View>& view : this->views)
		{
			view->reset();
		}
		this->destroy_device_dependent_resources();

		if (this->notify != nullptr)
		{
			this->notify->on_device_lost();
		}
	}

	void Renderer::Impl::on_device_restored()
	{
		try
		{
			this->texture_limit.reset();
			this->create_device_dependent_resources();
			this->device_info = selected_device(this->device_resources);
			this->texture_limit = selected_texture_limit(this->device_resources);

			if (this->notify != nullptr)
			{
				this->notify->on_device_restored();
			}
		}
		catch (...)
		{
			this->destroy_device_dependent_resources();
			this->device_info = {};
			this->texture_limit.reset();
			this->frame_begun = false;
			this->frame_submitted = false;
			this->cleared_targets.clear();
			throw;
		}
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
		check_view_capacity(view_capacity);
		if (native_window == nullptr)
		{
			throw std::invalid_argument(
				"Renderer::create_device requires a valid window handle.");
		}
#if defined(_WIN32) && !defined(LABRADOR_WINDOW_SDL3)
		if (IsWindow(static_cast<HWND>(native_window)) == FALSE)
		{
			throw std::invalid_argument(
				"Renderer::create_device requires a valid Win32 window handle.");
		}
#endif
		this->impl_->texture_limit.reset();

		Impl& impl = *this->impl_;

		if (impl.device_resources.device() != VK_NULL_HANDLE)
		{
			std::ignore = impl.device_resources.try_wait_for_gpu();
			std::ignore = vkDeviceWaitIdle(impl.device_resources.device());
			impl.destroy_device_dependent_resources();
			impl.device_resources.teardown_device();
			impl.views.clear();
			impl.frame_begun = false;
			impl.frame_submitted = false;
			impl.frame_stats = {};
			impl.view_count = 0;
			impl.overlay_start = -1;
			impl.cleared_targets.clear();
			impl.device_info = {};
			impl.texture_limit.reset();
		}

		struct CreatingGuard
		{
			DeviceResources& resources;
			explicit CreatingGuard(DeviceResources& target) : resources(target)
			{
				this->resources.set_creating_device(true);
			}
			~CreatingGuard()
			{
				this->resources.set_creating_device(false);
			}
		};
		const CreatingGuard creating_guard(impl.device_resources);

		try
		{
			impl.device_resources.set_window(native_window, width, height);
			impl.device_resources.create_device_resources(true);

			impl.views.clear();
			impl.views.reserve(static_cast<size_t>(view_capacity));
			for (int i = 0; i < view_capacity; i++)
			{
				impl.views.push_back(std::make_unique<DrawList::View>());
				impl.views.back()->owner = &impl;
				impl.views.back()->reset();
			}

			// The pipeline before the colour target, because a pipeline names a
			// render pass and a framebuffer names one too - and the render pass is
			// the device's rather than the window's, being a description of formats
			// and not of sizes.
			impl.create_device_dependent_resources();
			impl.device_resources.create_window_size_dependent_resources();

			impl.reset_views();
			impl.device_info = selected_device(impl.device_resources);
			impl.texture_limit = selected_texture_limit(impl.device_resources);
		}
		catch (...)
		{
			impl.destroy_device_dependent_resources();
			impl.device_resources.teardown_device();
			impl.views.clear();
			impl.device_info = {};
			impl.texture_limit.reset();
			throw;
		}
	}

	const RenderDeviceInfo& Renderer::device_info() const
	{
		check_device_created(!this->impl_->device_info.backend.empty());
		return this->impl_->device_info;
	}

	std::optional<std::uint32_t> Renderer::texture_dimension_limit() const
	{
		return this->impl_->texture_limit;
	}

	bool Renderer::window_size_changed(int width, int height)
	{
		Impl& impl = *this->impl_;

		// BEFORE THERE IS A DEVICE THERE IS NOTHING TO REBUILD, and the seam
		// says the answer is false (renderer.h). Reached by a shell that gets a
		// WM_SIZE between creating its window and creating its device, which is
		// an ordering Win32 allows and nothing here forbids -
		// tests/render/renderer_seam_tests.cpp holds all backends to it.
		if (impl.device_resources.device() == VK_NULL_HANDLE)
		{
			return false;
		}

		// ASKED BEFORE ANYTHING IS THROWN AWAY, because most calls to this
		// change nothing and a frame is not worth losing to one of them.
		// Application::on_window_moved calls this with the size it already has
		// on every move of the window outside a drag, and the shell calls it
		// again on WM_EXITSIZEMOVE with a size the drag may well have returned
		// to.
		const Vector2I size = impl.device_resources.output_size();
		if (width == size.x && height == size.y)
		{
			return false;
		}

		// A FRAME IN PROGRESS IS RESTARTED, NOT REFUSED, and renderer.h states
		// that as a term of the seam rather than leaving it to a backend.
		//
		// THE VIEWS GO NOW AND THE COMMAND BUFFER GOES LATER, WHICH IS THE ONE
		// PLACE THIS BACKEND CANNOT USE Impl::abandon_recording. A view's
		// recording is memory and dropping it is free at any moment; the frame's
		// command buffer belongs to a pool that may not be reset while anything
		// from it is still executing, and this frame may already have submitted
		// once - a read_back_buffer does exactly that. The wait that makes the
		// reset safe is a full device wait inside
		// DeviceResources::create_window_size_dependent_resources, which then
		// abandons the commands itself, in that order.
		const bool restart = impl.frame_begun;
		impl.reset_views();
		impl.frame_begun = false;
		impl.frame_submitted = false;

		const bool rebuilt =
			impl.device_resources.window_size_changed(width, height);

		if (rebuilt && !impl.device_info.backend.empty())
		{
			impl.device_info.present_mode =
				impl.device_resources.present_mode_name();
		}

		if (rebuilt && restart)
		{
			impl.frame_begun = true;
			impl.frame_submitted = false;
			// Cleared and reopened against the buffer that now exists, so a
			// DrawList the caller is still holding draws into this frame
			// instead of into a resource that has gone. With no views declared
			// yet it is the clear alone, which is exactly what the frame is
			// owed at that point.
			impl.open_frame();
		}

		return rebuilt;
	}

	void Renderer::set_device_notify(DeviceNotify* device_notify)
	{
		this->impl_->notify = device_notify;
	}

	void Renderer::set_resources(const RenderResources* resources)
	{
		this->impl_->resources = resources;
	}

	void Renderer::begin_frame()
	{
		Impl& impl = *this->impl_;

		// BEFORE ANYTHING RESETS A COMMAND POOL OR OVERWRITES A VERTEX BUFFER,
		// which is the whole of what this backend adds to the seam's frame:
		// wait until the frame slot being reused has finished on the GPU.
		// Nothing above the seam knows or needs to.
		std::ignore = impl.device_resources.wait_for_frame();

		// A FRAME BEGUN AND NEVER SUBMITTED CONTRIBUTES NOTHING TO THE NEXT ONE
		// (renderer.h). Here that is a vector per view and a command pool, both
		// of which are safe to reset because of the wait above.
		impl.abandon_recording();

		// Before the clear, so that open_frame opens no views: this frame has
		// not said how many it has. The resize path calls the same function
		// with a count already set, which is the whole difference between
		// starting a frame and restarting one.
		impl.view_count = 0;
		impl.overlay_start = -1;

		// SET BEFORE THE CLEAR AND NOT AFTER IT, so that the frame owns
		// everything open_frame is about to do to the colour target. From here
		// until end_frame, window_size_changed has a frame to restart.
		impl.frame_begun = true;
		impl.frame_submitted = false;
		impl.frame_stats = {};

		impl.open_frame();
	}

	void Renderer::end_frame()
	{
		Impl& impl = *this->impl_;

		// Cleared before the present rather than after it, because present() is
		// where a device loss surfaces and what it does about one is rebuild
		// every resource this frame was drawn with. There is nothing left to
		// restart by then.
		impl.frame_begun = false;

		impl.device_resources.present();

		// The mode the swapchain now has, which a set_vsync since the last
		// present has just changed. Empty while a lost device is between its
		// two halves, and filled again by on_device_restored.
		if (!impl.device_info.backend.empty())
		{
			impl.device_info.present_mode =
				impl.device_resources.present_mode_name();
		}
	}

	void Renderer::set_vsync(bool vsync)
	{
		this->impl_->device_resources.set_vsync(vsync);
	}

	bool Renderer::vsync() const
	{
		return this->impl_->device_resources.vsync();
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
		Impl& impl = *this->impl_;
		check_view_target_call(impl.frame_begun, impl.frame_submitted, index,
			impl.view_count,
			index >= 0 && index < impl.view_count &&
				impl.views[static_cast<size_t>(index)]->touched);

		DrawList::View& view = *impl.views[static_cast<size_t>(index)];
		if (!target.valid())
		{
			view.clip_rect.reset();
			view.target_handle = TextureHandle();
			view.target_texture = nullptr;
			const VkExtent2D extent = impl.device_resources.colour_extent();
			view.viewport = Viewport(0.0f, 0.0f,
				static_cast<float>(extent.width),
				static_cast<float>(extent.height));
			return;
		}
		if (impl.resources == nullptr)
		{
			throw std::logic_error(
				"Renderer::set_view_target - no RenderResources attached.");
		}
		const VulkanTexture* resolved =
			impl.resources->impl()->texture(target);
		if (!resolved->is_render_target())
		{
			throw std::invalid_argument(
				"Renderer::set_view_target - handle does not name a render target.");
		}
		view.clip_rect.reset();
		view.target_handle = target;
		view.target_texture = resolved;
		const Vector2I size = resolved->texel_size();
		view.viewport = Viewport(0.0f, 0.0f,
			static_cast<float>(size.x), static_cast<float>(size.y));
	}

	TextureHandle Renderer::view_target(int index) const
	{
		check_view_index(index, this->impl_->view_count,
			"Renderer::view_target");
		return this->impl_->views[static_cast<size_t>(index)]->target_handle;
	}

	void Renderer::Impl::record_game_target_view(VkCommandBuffer commands,
		int view_index, size_t& transform_slot, size_t& vertex_base)
	{
		const DrawList::View& view =
			*this->views[static_cast<size_t>(view_index)];
		const VulkanTexture* target = view.target_texture;
		const Vector2I size = target->texel_size();

		VkImageSubresourceRange range = {};
		range.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		range.levelCount = 1;
		range.layerCount = 1;

		const bool already_cleared = std::find(this->cleared_targets.begin(),
			this->cleared_targets.end(), target) != this->cleared_targets.end();
		if (!already_cleared)
		{
			transition_image(commands, target->image(),
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

			const VkClearColorValue transparent = { { 0.0f, 0.0f, 0.0f, 0.0f } };
			vkCmdClearColorImage(commands, target->image(),
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &transparent, 1,
				&range);

			transition_image(commands, target->image(),
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

			this->cleared_targets.push_back(target);
		}
		else
		{
			transition_image(commands, target->image(),
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		}

		VkRenderPassBeginInfo target_pass = {};
		target_pass.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
		target_pass.renderPass = this->device_resources.render_pass();
		target_pass.framebuffer = target->framebuffer();
		target_pass.renderArea.offset = { 0, 0 };
		target_pass.renderArea.extent = {
			static_cast<uint32_t>(size.x),
			static_cast<uint32_t>(size.y)
		};
		vkCmdBeginRenderPass(commands, &target_pass,
			VK_SUBPASS_CONTENTS_INLINE);
		struct TargetPassGuard
		{
			VkCommandBuffer commands;
			VkImage image;
			~TargetPassGuard()
			{
				vkCmdEndRenderPass(this->commands);
				transition_image(this->commands, this->image,
					VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
					VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
			}
		};
		const TargetPassGuard guard{ commands, target->image() };
		this->record_views(commands, view_index, view_index + 1,
			transform_slot, vertex_base);
	}

	void Renderer::Impl::record_default_views(VkCommandBuffer commands,
		const VkExtent2D& extent, int first, int last, bool to_scene,
		size_t& transform_slot, size_t& vertex_base)
	{
		if (first >= last)
		{
			return;
		}
		if (to_scene)
		{
			this->device_resources.transition_scene(
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		}
		else
		{
			this->device_resources.transition_colour(
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		}

		VkRenderPassBeginInfo pass = {};
		pass.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
		pass.renderPass = this->device_resources.render_pass();
		pass.framebuffer = to_scene
			? this->device_resources.scene_framebuffer()
			: this->device_resources.framebuffer();
		pass.renderArea.offset = { 0, 0 };
		pass.renderArea.extent = extent;
		vkCmdBeginRenderPass(commands, &pass, VK_SUBPASS_CONTENTS_INLINE);
		try
		{
			this->record_views(commands, first, last, transform_slot,
				vertex_base);
		}
		catch (...)
		{
			vkCmdEndRenderPass(commands);
			throw;
		}
		vkCmdEndRenderPass(commands);
		if (to_scene)
		{
			this->device_resources.set_scene_layout(
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		}
		else
		{
			this->device_resources.set_colour_layout(
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		}
	}

	void Renderer::Impl::record_range(VkCommandBuffer commands,
		const VkExtent2D& extent, int first, int last, bool to_scene,
		size_t& transform_slot, size_t& vertex_base)
	{
		int i = first;
		while (i < last)
		{
			if (this->views[static_cast<size_t>(i)]->target_texture != nullptr)
			{
				this->record_game_target_view(commands, i, transform_slot,
					vertex_base);
				++i;
			}
			else
			{
				const int span_start = i;
				while (i < last &&
					this->views[static_cast<size_t>(i)]->target_texture == nullptr)
				{
					++i;
				}
				this->record_default_views(commands, extent, span_start, i,
					to_scene, transform_slot, vertex_base);
			}
		}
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

		Impl& impl = *this->impl_;
		DeviceResources& device_resources = impl.device_resources;

		size_t total_vertices = 0;
		size_t total_runs = 0;
		bool has_target_view = false;

		impl.frame_stats = {};
		impl.frame_stats.views_submitted =
			static_cast<std::uint32_t>(impl.view_count);
		TextureHandle current_target;
		for (int i = 0; i < impl.view_count; i++)
		{
			DrawList::View& view = *impl.views[static_cast<size_t>(i)];
			view.close_run();
			total_vertices += view.vertices.size();
			total_runs += view.runs.size();
			impl.frame_stats.clip_changes += view.stats.clip_changes;
			impl.frame_stats.filter_changes += view.stats.filter_changes;
			if (view.target_handle != current_target)
			{
				++impl.frame_stats.target_switches;
				current_target = view.target_handle;
			}
			if (view.target_texture != nullptr)
			{
				has_target_view = true;
			}
		}

		// WITHOUT A CHAIN OR GAME TARGETS, A FRAME WITH NOTHING TO DRAW RECORDS
		// NOTHING. A view targeting a game render target still clears it even
		// when it records zero runs.
		const bool chain = device_resources.has_scene_target();
		if (total_runs == 0 && !chain && !has_target_view)
		{
			return;
		}
		if (has_target_view)
		{
			impl.cleared_targets.reserve(static_cast<size_t>(impl.view_count));
		}

		const VkDeviceSize transform_stride =
			device_resources.owner().uniform_alignment;

		const VkDeviceSize post_frame_offset =
			static_cast<VkDeviceSize>(total_runs) * transform_stride;
		VkDeviceSize post_frame_bytes = 0;
		if (chain)
		{
			const VkDeviceSize constants = sizeof(PostFrameConstants);
			post_frame_bytes = (constants + transform_stride - 1) /
				transform_stride * transform_stride;
		}

		device_resources.reserve_vertices(
			static_cast<VkDeviceSize>(total_vertices) * sizeof(SpriteVertex));
		device_resources.reserve_transforms(
			post_frame_offset + post_frame_bytes);

		DeviceResources::Frame& frame = device_resources.frame();
		unsigned char* vertex_bytes =
			static_cast<unsigned char*>(frame.vertices.mapped);

		size_t vertex_base = 0;
		for (int i = 0; i < impl.view_count; i++)
		{
			const DrawList::View& view = *impl.views[static_cast<size_t>(i)];
			if (!view.vertices.empty())
			{
				std::memcpy(
					vertex_bytes + vertex_base * sizeof(SpriteVertex),
					view.vertices.data(),
					view.vertices.size() * sizeof(SpriteVertex));
			}
			vertex_base += view.vertices.size();
		}

		VkCommandBuffer commands = device_resources.commands();
		const VkExtent2D extent = device_resources.colour_extent();
		size_t transform_slot = 0;
		vertex_base = 0;

		impl.cleared_targets.clear();

		if (!chain)
		{
			impl.record_range(commands, extent, 0, impl.view_count, false,
				transform_slot, vertex_base);
			return;
		}

		const int post_at = impl.overlay_start >= 0
			? std::min(impl.overlay_start, impl.view_count)
			: impl.view_count;

		impl.record_range(commands, extent, 0, post_at, true, transform_slot,
			vertex_base);

		device_resources.transition_scene(
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
		device_resources.transition_colour(
			VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

		int overlay_inline_end = post_at;
		while (overlay_inline_end < impl.view_count &&
			impl.views[static_cast<size_t>(overlay_inline_end)]->target_texture == nullptr)
		{
			++overlay_inline_end;
		}

		VkRenderPassBeginInfo post_pass = {};
		post_pass.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
		post_pass.renderPass = device_resources.output_render_pass();
		post_pass.framebuffer = device_resources.framebuffer();
		post_pass.renderArea.offset = { 0, 0 };
		post_pass.renderArea.extent = extent;
		vkCmdBeginRenderPass(commands, &post_pass, VK_SUBPASS_CONTENTS_INLINE);
		try
		{
			impl.draw_post(commands, post_frame_offset);
			++impl.frame_stats.target_switches;
			++impl.frame_stats.draw_calls;
			impl.record_views(commands, post_at, overlay_inline_end,
				transform_slot, vertex_base);
		}
		catch (...)
		{
			vkCmdEndRenderPass(commands);
			throw;
		}
		vkCmdEndRenderPass(commands);
		device_resources.set_colour_layout(
			VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

		impl.record_range(commands, extent, overlay_inline_end,
			impl.view_count, false, transform_slot, vertex_base);
	}

	void Renderer::Impl::record_views(VkCommandBuffer commands, int first,
		int last, size_t& transform_slot, size_t& vertex_base)
	{
		DeviceResources::Frame& frame = this->device_resources.frame();
		const VkDeviceSize transform_stride =
			this->device_resources.owner().uniform_alignment;
		unsigned char* transform_bytes =
			static_cast<unsigned char*>(frame.transforms.mapped);

		// Bound at the first run rather than up front: a range with no run
		// may come before any vertex buffer exists, and the post pass binds a
		// pipeline of its own in the same command buffer.
		bool bound = false;

		// In view order, which is the only ordering guarantee the seam makes -
		// and here it is the only ordering there is, because a view's recording
		// is a vector rather than a command list.
		for (int i = first; i < last; i++)
		{
			const DrawList::View& view = *this->views[static_cast<size_t>(i)];
			const size_t view_vertex_base = vertex_base;
			vertex_base += view.vertices.size();

			for (const DrawList::View::Run& run : view.runs)
			{
				// ONE RECTANGLE, AND EVERYTHING BELOW READS IT. Vulkan takes a
				// float viewport, so this backend could skip pixel_rect - and
				// must not: viewport.h says it is the only conversion to whole
				// pixels any backend may make, and the point of that rule is
				// that all of them make the same one.
				const RectangleI pixels = run.viewport.pixel_rect();

				if (pixels.width <= 0 || pixels.height <= 0)
				{
					// An empty pane draws nothing on every backend. Here it
					// would also be a zero-height viewport, which this API does
					// not define, so it is skipped rather than submitted.
					continue;
				}

				const RectangleI clipped =
					intersect_clip_rect(pixels, run.clip_rect);
				const std::int64_t clip_left = clipped.x;
				const std::int64_t clip_top = clipped.y;
				const std::int64_t clip_right = clip_left + clipped.width;
				const std::int64_t clip_bottom = clip_top + clipped.height;
				const std::int64_t max_i32 =
					static_cast<std::int64_t>((std::numeric_limits<std::int32_t>::max)());
				const std::int64_t sx = std::clamp<std::int64_t>(clip_left, 0, max_i32);
				const std::int64_t sy = std::clamp<std::int64_t>(clip_top, 0, max_i32);
				const std::int64_t sright = std::clamp<std::int64_t>(clip_right, sx, max_i32);
				const std::int64_t sbottom = std::clamp<std::int64_t>(clip_bottom, sy, max_i32);
				const int scissor_x = static_cast<int>(sx);
				const int scissor_y = static_cast<int>(sy);
				const int scissor_width = static_cast<int>(sright - sx);
				const int scissor_height = static_cast<int>(sbottom - sy);
				if (scissor_width <= 0 || scissor_height <= 0)
				{
					continue;
				}

				if (!bound)
				{
					vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS,
						this->pipelines.pipeline);

					const VkDeviceSize vertex_offset = 0;
					vkCmdBindVertexBuffers(commands, 0, 1,
						&frame.vertices.buffer, &vertex_offset);
					vkCmdBindIndexBuffer(commands, this->pipelines.indices.buffer, 0,
						VK_INDEX_TYPE_UINT16);
					bound = true;
				}

				// THE NEGATIVE HEIGHT IS THE Y FLIP, AND IT IS THIS BACKEND'S
				// WHOLE SHARE OF THE ONE TERM renderer.h SAYS A BACKEND STILL
				// DECIDES. Vulkan's clip space runs y down where Direct3D's and
				// GL's run up, so the shader those two share - which is this
				// one, unchanged - would put the top of every pane at the
				// bottom. Handing the rasteriser a viewport whose origin is the
				// pane's BOTTOM edge and whose height is negative inverts y
				// once, in the one place a backend is allowed to. The GL
				// backend answers the mirror image of this question by
				// subtracting from the framebuffer height, and says so there.
				VkViewport pane = {};
				pane.x = static_cast<float>(pixels.x);
				pane.y = static_cast<float>(
					static_cast<std::int64_t>(pixels.y) + pixels.height);
				pane.width = static_cast<float>(pixels.width);
				pane.height = -static_cast<float>(pixels.height);
				pane.minDepth = run.viewport.min_depth;
				pane.maxDepth = run.viewport.max_depth;
				vkCmdSetViewport(commands, 0, 1, &pane);

				// The scissor is not optional and is not the viewport: this API
				// clips to both, and a scissor offset may not be negative.
				VkRect2D scissor = {};
				scissor.offset = { scissor_x, scissor_y };
				scissor.extent.width = static_cast<uint32_t>(scissor_width);
				scissor.extent.height = static_cast<uint32_t>(scissor_height);
				vkCmdSetScissor(commands, 0, 1, &scissor);

				const VkDeviceSize transform_offset =
					static_cast<VkDeviceSize>(transform_slot) *
					transform_stride;

				float transform[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
				fill_transform(transform, pixels);
				std::memcpy(transform_bytes + transform_offset, transform,
					sizeof(transform));
				transform_slot++;

				// A DESCRIPTOR SET PER RUN, THROWN AWAY WITH THE FRAME. The
				// pool is the frame's, resetting it frees every set at once,
				// and a texture holds no descriptor state at all. What it costs
				// is one allocate and one update per run per frame, on a path
				// that already touches the driver once per run.
				VkDescriptorSet set =
					this->device_resources.allocate_descriptor_set(
						this->pipelines.set_layout);

				VkDescriptorBufferInfo transform_binding = {};
				transform_binding.buffer = frame.transforms.buffer;
				transform_binding.offset = transform_offset;
				transform_binding.range = sizeof(transform);

				VkDescriptorImageInfo texture_binding = {};
				texture_binding.imageView = run.texture->view();
				texture_binding.imageLayout =
					VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

				VkDescriptorImageInfo sampler_binding = {};
				sampler_binding.sampler = this->pipelines.sampler(run.filter);

				VkWriteDescriptorSet writes[3] = {};
				writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
				writes[0].dstSet = set;
				writes[0].dstBinding = 0;
				writes[0].descriptorCount = 1;
				writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
				writes[0].pBufferInfo = &transform_binding;

				writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
				writes[1].dstSet = set;
				writes[1].dstBinding = 1;
				writes[1].descriptorCount = 1;
				writes[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
				writes[1].pImageInfo = &texture_binding;

				writes[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
				writes[2].dstSet = set;
				writes[2].dstBinding = 2;
				writes[2].descriptorCount = 1;
				writes[2].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
				writes[2].pImageInfo = &sampler_binding;

				vkUpdateDescriptorSets(this->device_resources.device(), 3,
					writes, 0, nullptr);

				vkCmdBindDescriptorSets(commands,
					VK_PIPELINE_BIND_POINT_GRAPHICS,
					this->pipelines.pipeline_layout, 0,
					1, &set, 0, nullptr);

				const int32_t base_vertex = static_cast<int32_t>(
					view_vertex_base +
					static_cast<size_t>(run.first_vertex));

				if (run.topology == RunTopology::quads)
				{
					const int sprites = run.vertex_count / vertices_per_sprite;
					vkCmdDrawIndexed(commands,
						static_cast<uint32_t>(sprites * indices_per_sprite), 1,
						0, base_vertex, 0);
					this->frame_stats.sprite_quads +=
						static_cast<std::uint32_t>(sprites);
				}
				else
				{
					vkCmdDraw(commands,
						static_cast<uint32_t>(run.vertex_count), 1,
						static_cast<uint32_t>(base_vertex), 0);
					this->frame_stats.primitive_triangles +=
						static_cast<std::uint32_t>(run.vertex_count / 3);
				}
				++this->frame_stats.draw_calls;
			}
		}
	}

	// Renderer::Impl::draw_post lives in post_stage.cpp.

	Vector2F Renderer::back_buffer_size() const
	{
		// THE COLOUR TARGET'S, WHICH IS THE SIZE THE SHELL SAID. renderer.h
		// makes this the size of the buffer rather than of the last thing
		// anyone said, and on this backend those two are the same number for a
		// reason no other backend has: the frame is not drawn into a swapchain
		// image, so the presentation engine's opinion of how big the window is
		// does not reach it. device_resources.h carries that whole argument.
		const VkExtent2D extent = this->impl_->device_resources.colour_extent();
		return { static_cast<float>(extent.width),
			static_cast<float>(extent.height) };
	}

	void Renderer::read_back_buffer(std::vector<unsigned char>& pixels)
	{
		Impl& impl = *this->impl_;
		DeviceResources& device_resources = impl.device_resources;

		const VkExtent2D extent = device_resources.colour_extent();
		if (device_resources.device() == VK_NULL_HANDLE ||
			device_resources.colour_target() == VK_NULL_HANDLE ||
			extent.width == 0 || extent.height == 0)
		{
			throw std::logic_error(
				"Renderer::read_back_buffer requires an initialized device and back buffer.");
		}
		const size_t width = static_cast<size_t>(extent.width);
		const size_t height = static_cast<size_t>(extent.height);
		pixels.resize(width * height * 4);

		// Made per call and thrown away: this is not a frame-path function and
		// a cached read-back buffer would be one more thing to remake on a
		// device loss.
		// Recovery can replace the coordinating device before returning or
		// throwing. ScopedVulkanBuffer keeps this buffer's creating generation
		// alive and releases it through that device on every way out.
		const std::shared_ptr<VulkanDevice> original_device =
			device_resources.shared_device();
		const ScopedVulkanBuffer readback(original_device,
			static_cast<VkDeviceSize>(pixels.size()),
			VK_BUFFER_USAGE_TRANSFER_DST_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
			VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			"The read-back buffer");

		// A lost frame must not be read, even though the retained device still
		// permits this buffer's cleanup.
		bool lost = false;

		const VkImageLayout previous = device_resources.colour_layout();

		VkCommandBuffer commands = VK_NULL_HANDLE;
		if (!device_resources.try_commands(commands) ||
			device_resources.shared_device() != original_device)
		{
			throw std::runtime_error(
				"Renderer::read_back_buffer lost the Vulkan device during the frame.");
		}

		device_resources.transition_colour(
			VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
		if (device_resources.shared_device() != original_device)
		{
			throw std::runtime_error(
				"Renderer::read_back_buffer lost the Vulkan device during the frame.");
		}

		// TIGHTLY PACKED, SO THERE IS NO ROW PITCH. A zero bufferRowLength
		// means "as wide as the image", so the copy lands exactly
		// width * height * 4 bytes with nothing between the rows.
		VkBufferImageCopy copy = {};
		copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		copy.imageSubresource.layerCount = 1;
		copy.imageExtent = { extent.width, extent.height, 1 };

		vkCmdCopyImageToBuffer(commands,
			device_resources.colour_target(),
			VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buffer().buffer,
			1, &copy);

		// AND THE HOST IS A DOMAIN THE WAIT BELOW DOES NOT REACH. A
		// timeline wait is an EXECUTION dependency: it says the copy has
		// finished, not that what it wrote is available to a CPU load.
		// HOST_COHERENT makes the write visible without making it
		// available, and there is no other barrier into the host domain
		// anywhere in this folder. This is the one hazard on this path that
		// synchronization validation cannot report, because it cannot
		// observe a CPU read - and it is the path every golden image goes
		// through.
		VkBufferMemoryBarrier to_host = {};
		to_host.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
		to_host.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		to_host.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
		to_host.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		to_host.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		to_host.buffer = readback.buffer().buffer;
		to_host.offset = 0;
		to_host.size = VK_WHOLE_SIZE;

		vkCmdPipelineBarrier(commands,
			VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0,
			0, nullptr, 1, &to_host, 0, nullptr);

		// PUT BACK WHERE IT WAS, not into a layout this function decided.
		// The seam says this is called between submit() and end_frame(), so
		// the frame is not over; a caller that reads twice, or that reads
		// and then presents, gets what it would have got without the read.
		// UNDEFINED is not a layout anything can be transitioned INTO, so a
		// colour target nothing has drawn into yet is simply left where the
		// copy put it.
		if (previous != VK_IMAGE_LAYOUT_UNDEFINED)
		{
			device_resources.transition_colour(previous);
		}

		// False means recovery rebuilt the renderer. Its old frame cannot
		// supply pixels, and a recovery exception must keep its own error.
		try
		{
			lost = !device_resources.execute();
			if (!lost)
			{
				// It stalls on the GPU by construction, and the seam says so;
				// wait_for_frame() also triggers recovery on VK_ERROR_DEVICE_LOST.
				lost = !device_resources.wait_for_frame();
			}
		}
		catch (...)
		{
			if (original_device && original_device->device != VK_NULL_HANDLE)
			{
				std::ignore = vkDeviceWaitIdle(original_device->device);
			}
			throw;
		}

		if (!lost)
		{
			// B AND R SWAP ON THE WAY OUT: the colour target is B8G8R8A8
			// and the seam promises RGBA. No flip, though - Vulkan's
			// framebuffer origin is the top left like Direct3D's, so the
			// row order is already the one the seam asks for and only the
			// GL backend has to turn its rows over.
			const unsigned char* bytes =
				static_cast<const unsigned char*>(readback.buffer().mapped);
			for (size_t i = 0; i < width * height; i++)
			{
				pixels[i * 4 + 0] = bytes[i * 4 + 2];
				pixels[i * 4 + 1] = bytes[i * 4 + 1];
				pixels[i * 4 + 2] = bytes[i * 4 + 0];
				pixels[i * 4 + 3] = bytes[i * 4 + 3];
			}
		}

		if (lost)
		{
			// Report the loss instead of returning a black frame (T6).
			throw std::runtime_error("The device was lost while reading the "
				"back buffer, so there is nothing to read: everything the "
				"renderer holds has been rebuilt and the frame that was being "
				"read no longer exists.");
		}
	}

	// Forwards debug markers to VK_EXT_debug_utils when available and a frame
	// command buffer is currently recording. Unclosed labels are popped before
	// vkEndCommandBuffer in DeviceResources::execute().
	void Renderer::begin_marker(const wchar_t* name)
	{
		if (!this->impl_->device_resources.is_recording())
		{
			return;
		}
		const std::string utf8 = narrow(name != nullptr ? name : L"");
		this->impl_->device_resources.begin_debug_marker(utf8.c_str());
	}

	void Renderer::end_marker()
	{
		this->impl_->device_resources.end_debug_marker();
	}

	void Renderer::set_marker(const wchar_t* name)
	{
		if (!this->impl_->device_resources.is_recording())
		{
			return;
		}
		const std::string utf8 = narrow(name != nullptr ? name : L"");
		this->impl_->device_resources.set_debug_marker(utf8.c_str());
	}

	// The post stage API (set_post_*, add_material, begin_overlay) lives in
	// post_stage.cpp.
}
