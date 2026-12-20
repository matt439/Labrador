#pragma once

#include "engine/core/registry.h"
#include "engine/math/vector2f.h"
#include "engine/math/vector2i.h"
#include "engine/render/camera.h"
#include "engine/render/font.h"
#include "engine/render/material_table.h"
#include "engine/render/post_effect.h"
#include "engine/render/renderer.h"
#include "engine/render/render_resources.h"
#include "engine/render/sprite_geometry.h"
#include "engine/render/sprite_vertex.h"
#include "engine/render/viewport.h"
#include "engine/render/vulkan/device_resources.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

// The Vulkan backend, for the files that have to name a device.
//
// renderer.h promises that reaching for the device is "a deliberate include of
// engine/render/<backend>/ and not something a game file can do by accident".
// This is that include, and EVERY ENGINE CLIENT OF IT IS IN THIS FOLDER - which
// is the rule rather than a count; backend-specific tests include it
// deliberately to inspect resources. cmake/check_engine_includes.cmake scans
// engine sources and fails the build for any engine file outside
// engine/render/<backend>/ that names any header inside it: the folder, not one
// filename in it.
//
// WHY THIS BACKEND EXISTS. docs/port/android.md is the reason and it is not
// "Vulkan is modern": it is the one API which reaches Android, Linux and -
// through MoltenVK - the Apple platforms, so an engine that has it does not
// need a backend per platform. It costs two things: SPIR-V at build time, a
// toolchain of its own (cmake/compile_shaders.cmake), and no in-box software
// rasteriser the way Direct3D has WARP. CI runs RenderPixelTests on the
// SwiftShader ICD Chrome carries, which is a software device and not a real
// driver; tools/ci_gap_report.py covers the real-driver run.
//
// WHAT THIS BACKEND ANSWERS THAT NONE OF THE OTHER FOUR COULD. Every one of
// them learns about a resize from the window and from nowhere else;
// renderer.h's window_size_changed is written entirely in terms of a caller
// who already knows the size changed. Vulkan is the first API behind this seam where the
// PRESENTATION ENGINE says so instead - VK_ERROR_OUT_OF_DATE_KHR comes back
// from an acquire or a present, on a frame no window message touched. The seam's
// contract has the right shape for that (device_resources.h), because what goes
// stale is a swapchain and what the seam calls the back buffer is not one here.
//
// THE RECORDING SHAPE IS OPENGL'S AND THE NULL BACKEND'S, NOT D3D11'S. A view
// records into plain memory - vertices, and a list of what to draw them with -
// and submit() replays the views in order on the one thread that owns the
// queue. That is not a shortcut: a VkCommandPool may not be used from two
// threads at once, so concurrent command recording would need a pool per view
// per frame in flight. This backend instead gives each worker its own view's
// vectors: DrawList builds quads through the shared build_sprite_quad and
// records them there; submit alone turns those recordings into GPU commands.
// That meets the seam's independently writable recording-target requirement.
// The engine chooses views because several workers may read the same objects
// while drawing, and update writes them (PHILOSOPHY, Simulation and rendering).
//
// The rest, each written down where it happens: the frame is drawn into an
// image this engine owns and blitted into a swapchain image at present
// (device_resources.h, and it is the largest decision in the port); the
// transform reaches b0 as a uniform buffer rather than as push constants,
// because push constants would need an annotation in the shared
// engine/render/sprite.hlsl (renderer.cpp, create_device_dependent_resources);
// a descriptor set is allocated per run from a pool the frame resets, so a
// texture carries no descriptor state at all (renderer.cpp, submit); the
// viewport is flipped rather than the clip space, which is the one term every
// backend decides for itself (renderer.cpp, submit); block compression is a
// device feature that is asked for and named in the throw if it is absent
// (texture_factory.cpp); and the seam's three debug markers do nothing.

namespace labrador
{
	// A texture, owned: the image, its memory, its view, and how big it is.
	//
	// AND A REFERENCE TO THE DEVICE, WHICH IS THE ONE FIELD NO OTHER BACKEND'S
	// TEXTURE HAS. render_resources.h makes it a term of the seam that a
	// RenderResources outlives the Renderer it was filled against, and closes
	// by saying a texture needs nothing of the renderer because "an
	// ID3D12Resource holds its own reference on the device". A VkImage holds
	// none: it is a handle, and vkDestroyImage takes the device as an argument.
	// So the reference COM gives that backend for free is a shared_ptr here,
	// and device_resources.h carries the argument.
	//
	// The size rides along because engine/render/sprite_geometry.h needs it
	// every draw and this API will not answer for an image it has already made.
	class VulkanTexture
	{
	public:
		VulkanTexture(std::shared_ptr<VulkanDevice> owner, VkImage image,
			VkDeviceMemory memory, VkImageView view, int width, int height,
			VkFramebuffer framebuffer = VK_NULL_HANDLE)
			: owner_(std::move(owner)), image_(image), memory_(memory),
			  view_(view), framebuffer_(framebuffer), width_(width),
			  height_(height) {}
		~VulkanTexture();

		VulkanTexture(const VulkanTexture&) = delete;
		VulkanTexture& operator=(const VulkanTexture&) = delete;

		VkImage image() const { return this->image_; }
		VkImageView view() const { return this->view_; }
		VkFramebuffer framebuffer() const { return this->framebuffer_; }
		bool is_render_target() const
		{
			return this->framebuffer_ != VK_NULL_HANDLE;
		}
		const std::shared_ptr<VulkanDevice>& owner() const
		{
			return this->owner_;
		}
		Vector2I texel_size() const
		{
			return Vector2I(this->width_, this->height_);
		}

		Vector2F size() const;

	private:
		std::shared_ptr<VulkanDevice> owner_;
		VkImage image_ = VK_NULL_HANDLE;
		VkDeviceMemory memory_ = VK_NULL_HANDLE;
		VkImageView view_ = VK_NULL_HANDLE;
		VkFramebuffer framebuffer_ = VK_NULL_HANDLE;
		int width_ = 0;
		int height_ = 0;
	};

	// Where a named texture lives, and only a texture. The font and sheet
	// tables are RenderResources' own members; engine/render/render_resources.h
	// says why, and what it saved.
	class RenderResources::Impl
	{
	public:
		void add_texture(const std::string& name,
			std::unique_ptr<VulkanTexture> texture);

		void release_all_textures();

		const VulkanTexture* texture(TextureHandle texture) const;

		Registry<VulkanTexture> textures{ "Texture" };
	};

	// One view's recording, which is memory and nothing else
	// (engine/render/sprite_geometry.h).
	class DrawList::View : public RunRecorder<const VulkanTexture*>
	{
	public:
		Renderer::Impl* owner = nullptr;
		TextureHandle target_handle;
		const VulkanTexture* target_texture = nullptr;

		void draw(const VulkanTexture& texture, const SpriteVertex* corners);
		void draw_triangle(const VulkanTexture& texture,
			const SpriteVertex* triangle);
		void reset()
		{
			RunRecorder<const VulkanTexture*>::reset();
			this->target_handle = TextureHandle();
			this->target_texture = nullptr;
		}
	};

	// The device, the swapchain, the views, and everything a draw call needs
	// that is the same for every draw call.
	//
	// It implements VulkanDeviceNotify itself and forwards to the seam's
	// DeviceNotify, so the game hears about a device loss without ever hearing
	// what a device is.
	class Renderer::Impl final : public VulkanDeviceNotify
	{
	public:
		Impl();
		~Impl();

		DeviceResources device_resources;
		RenderDeviceInfo device_info;
		std::optional<std::uint32_t> texture_limit;

		std::vector<std::unique_ptr<DrawList::View>> views;
		std::vector<const VulkanTexture*> cleared_targets;
		int view_count = 0;

		// BETWEEN begin_frame AND end_frame, WHICH IS THE INTERVAL renderer.h
		// LEGISLATES AND NOT ONE THE COMMAND BUFFER CAN ANSWER FOR. A resize
		// arriving before the first set_view_count still has a frame to
		// restart, and command-buffer recording state is not the question:
		// engine/render/d3d12/backend.h can say its command lists answer no,
		// because its open_frame executes the frame list on the way out, but
		// here open_frame leaves the buffer recording from the frame's first
		// barrier onwards. It also stops recording mid-frame,
		// every time read_back_buffer submits, which is the half that would
		// actually get this wrong: a resize arriving in that window would find
		// no frame to restart when there is one. So the frame is tracked rather
		// than inferred, and this is the whole of the tracking - the same term
		// as D3D12's, reached for a different reason.
		bool frame_begun = false;

		// The first overlay view's index this frame, or -1 before
		// begin_overlay.
		int overlay_start = -1;

		// Whether submit() has already run for this frame. renderer.h makes a
		// second submit a no-op; this is the whole of what that costs.
		bool frame_submitted = false;

		// SHARED BY EVERY VIEW, because nothing writes to any of them once they
		// are made. The index buffer is the same two triangles per sprite for
		// every sprite there will ever be, uploaded once at device creation.
		VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
		VkPipelineLayout pipeline_layout = VK_NULL_HANDLE;
		VkPipeline pipeline = VK_NULL_HANDLE;
		VkSampler point_sampler = VK_NULL_HANDLE;
		VkSampler linear_sampler = VK_NULL_HANDLE;
		VulkanBuffer indices;

		const RenderResources* resources = nullptr;
		labrador::DeviceNotify* notify = nullptr;

		// THE POST STAGE (docs/effects.md). With a chain set, DeviceResources
		// holds a scene target, the processed views draw into it, and submit()
		// draws it through the chain into the colour target in a second pass
		// that the overlay views then draw in. With none, there is no scene
		// target and submit() is the one pass it always was.
		std::vector<PostEffect> post_effects;

		// Each effect's values, by PostEffect, as set_post_values last gave.
		std::array<PostValues, post_effect_count> post_values{};

		MaterialTable materials;
		std::vector<VkPipeline> material_pipelines;

		// The post frame's layout: b0, t0, s0 and s1 at bindings 0, 1, 5 and
		// 6 (docs/effects.md#6.3), and one pipeline per material, made with
		// the device whether or not a chain is set.
		VkDescriptorSetLayout post_set_layout = VK_NULL_HANDLE;
		VkPipelineLayout post_pipeline_layout = VK_NULL_HANDLE;
		VkPipeline post_identity_pipeline = VK_NULL_HANDLE;
		VkPipeline post_crt_pipeline = VK_NULL_HANDLE;

		VkSampler sampler(TextureFilter filter) const;

		// The post stage's layouts and pipelines; part of
		// create_device_dependent_resources.
		void create_post_resources();
		VkPipeline create_post_pipeline(const MaterialSource& source);

		// Views [first, last) into whichever pass is open, in order.
		// `transform_slot` and `vertex_base` carry on from the views before
		// `first`, so two calls over adjacent ranges address the frame's
		// buffers exactly as one call over both would.
		void record_views(VkCommandBuffer commands, int first, int last,
			size_t& transform_slot, size_t& vertex_base);

		// The chain's one pass, into the open output pass: the post frame
		// written at `frame_offset` in this frame's transform buffer, the
		// scene sampled, one triangle.
		void draw_post(VkCommandBuffer commands, VkDeviceSize frame_offset);

		// Everything above that belongs to the device, remade with it.
		void create_device_dependent_resources();
		void destroy_device_dependent_resources();

		// Clears the colour target and reopens every view against it. The
		// second half of begin_frame, and the whole of what putting a resized
		// frame back on its feet takes.
		void open_frame();

		// Drops what every view recorded, which on this backend is clearing a
		// vector per view and nothing more.
		void reset_views();

		// The same, plus the frame's command buffer - which is only safe once
		// something has waited for the GPU, so this has exactly one caller.
		// begin_frame, past wait_for_frame. The resize path wants the same two
		// things and cannot use this, because the wait it needs is stronger and
		// happens inside DeviceResources; Renderer::window_size_changed says so
		// where it takes them apart.
		void abandon_recording();

		void on_device_lost() override;
		void on_device_restored() override;
	};
}
