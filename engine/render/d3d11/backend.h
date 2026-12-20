#pragma once

#include "engine/core/registry.h"
#include "engine/math/vector2f.h"
#include "engine/math/vector2i.h"
#include "engine/render/camera.h"
#include "engine/render/d3d11/device_resources.h"
#include "engine/render/material_table.h"
#include "engine/render/renderer.h"
#include "engine/render/render_resources.h"
#include "engine/render/sprite_geometry.h"
#include "engine/render/sprite_vertex.h"

#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// The D3D11 backend, for the files that have to name a device.
//
// renderer.h promises that reaching for the device is "a deliberate include of
// engine/render/<backend>/ and not something a game file can do by accident".
// This is that include.
//
// EVERY CLIENT OF IT IS IN THIS FOLDER, and that is the rule rather than a
// count. cmake/check_engine_includes.cmake fails the build for any engine file
// outside engine/render/<backend>/ that includes any header inside it - the
// folder, not one filename in it, so device_resources.h is behind the same
// wall as this header. Only the .cpp beside this file include it; the
// generated shader headers are fxc /Fh output, which is a comment and a byte
// array with no #include in it.
//
// Everything that draws goes through DrawList, and the whole point of the seam
// is that draw code never learns which backend it is talking to.

namespace labrador
{
	// The 2D texture limit guaranteed by a selected feature level, or unknown
	// for levels this backend does not describe. No device or API call.
	std::optional<std::uint32_t> texture_limit_for_feature_level(
		D3D_FEATURE_LEVEL feature_level);

	// The swap chain's format. read_back_buffer swaps B and R to answer RGBA,
	// so it static_asserts this rather than trusting it.
	constexpr DXGI_FORMAT back_buffer_format = DXGI_FORMAT_B8G8R8A8_UNORM;

	// A texture's shader-resource view and its size in texels. The size is
	// read once, from the description the texture was made with, so a draw
	// does not ask the runtime for it. Device loss releases the whole entry,
	// so the size cannot outlive the view it describes.
	class D3D11Texture
	{
	public:
		D3D11Texture(Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view,
			int width, int height,
			Microsoft::WRL::ComPtr<ID3D11RenderTargetView> render_target = nullptr)
			: view_(std::move(view)),
			render_target_(std::move(render_target)),
			width_(width),
			height_(height) {}

		D3D11Texture(const D3D11Texture&) = delete;
		D3D11Texture& operator=(const D3D11Texture&) = delete;

		ID3D11ShaderResourceView* view() const { return this->view_.Get(); }
		ID3D11RenderTargetView* render_target() const
		{
			return this->render_target_.Get();
		}
		bool is_render_target() const
		{
			return this->render_target_ != nullptr;
		}

		Vector2I texel_size() const
		{
			return Vector2I(this->width_, this->height_);
		}

		Vector2F size() const
		{
			return Vector2F(static_cast<float>(this->width_),
				static_cast<float>(this->height_));
		}

	private:
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view_;
		Microsoft::WRL::ComPtr<ID3D11RenderTargetView> render_target_;
		int width_ = 0;
		int height_ = 0;
	};

	// What a Texture is, once this backend has decided. The phantom type in
	// renderer.h never gains a definition; the handles that name it index the
	// table below, and this is where the index becomes a resource.
	//
	// It holds one table, the textures, holding D3D11 shader-resource views:
	// the one resource type this folder owns, and the sole reason this class
	// cannot be written once for everybody. The font and sheet tables are
	// RenderResources' own members; engine/render/render_resources.h says why.
	class RenderResources::Impl
	{
	public:
		// Load-time, and the reason this header exists: this is spelt in a D3D11
		// type, which is exactly what the public RenderResources may not say.
		void add_texture(const std::string& name,
			std::unique_ptr<D3D11Texture> texture);

		// Device loss. The textures go; the names, and therefore every handle
		// resolved from them, stay. Nothing else in here is the device's, and
		// there is nothing else in here.
		void release_all_textures();

		// Per-draw, from DrawList. Throws std::out_of_range if the handle is
		// unresolved or its slot has been released. The font lookup is
		// RenderResources::font, not here: a Font is engine data, so its table
		// hides nothing from anybody.
		const D3D11Texture* texture(TextureHandle texture) const;

		Registry<D3D11Texture> textures{ "Texture" };
	};

	// One view's recording state: a deferred context, the buffers that feed it,
	// and the three things set_viewport / set_camera / set_filter remember
	// between draws.
	//
	// DrawList holds a pointer to one of these and nothing else, which is what
	// makes a DrawList trivially copyable and free to pass.
	//
	// THE BUFFERS ARE PER VIEW BECAUSE THE CONTEXT IS. Several workers record
	// at once, into their own deferred contexts, and a dynamic buffer being
	// mapped by two of them at the same time is not a race that shows up as
	// anything readable. One vertex buffer and one constant buffer each; the
	// index buffer, the shaders and the states are shared, because nothing ever
	// writes to those.
	class DrawList::View
	{
	public:
		// How many sprites one vertex buffer holds. DirectXTK's number, and
		// arrived at the same way: 16-bit indices cap it at 16384 sprites, and
		// a buffer of 2048 is 256KB of vertices per view - which is affordable
		// on the low tier and large enough that the fill-and-flush path is not
		// what a frame is spending its time on. PHILOSOPHY.md, Performance,
		// names the low tier this is affordable on, and this is the half of
		// that term a written spec settles: 256KB is a memory budget.
		static const int max_batch_sprites = 2048;

		Renderer::Impl* owner = nullptr;
		Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;

		// Dynamic, max_batch_sprites * 4 vertices. Written by Map, never by
		// UpdateSubresource: a deferred context records the copy either way,
		// but DISCARD is what lets the driver hand back fresh memory instead of
		// waiting for the last frame's draw to finish reading this one.
		Microsoft::WRL::ComPtr<ID3D11Buffer> vertices;

		// The pixels-to-clip transform the vertex shader multiplies by. Per
		// view because a view has its own viewport, and set_viewport is allowed
		// to change it mid-list.
		Microsoft::WRL::ComPtr<ID3D11Buffer> transform;

		// Where the next batch is written in `vertices`, in vertices. Wraps to
		// zero when a batch will not fit, which is the moment DISCARD is asked
		// for; anything else is a NO_OVERWRITE append.
		int buffer_position = 0;

		// The vertices recorded since the last flush. Built on the CPU and
		// copied in one go, because a Map per draw is a round trip per draw.
		std::vector<SpriteVertex> batch;

		// What `batch` is drawn with. A change to texture or topology is what
		// a flush is for.
		ID3D11ShaderResourceView* batch_texture = nullptr;
		RunTopology batch_topology = RunTopology::quads;

		// Reset at the top of every frame, not carried across one.
		Camera camera = Camera::default_camera;
		TextureFilter filter = TextureFilter::point;

		// The pane DrawList::viewport() answers with: the Viewport last given
		// to set_viewport, as given, else the screen viewport the view was
		// bound with. Only read back - what the rasteriser uses is the D3D
		// viewport recorded into the list beside it.
		Viewport viewport;
		std::optional<RectangleI> clip_rect;
		TextureHandle target_handle;
		ID3D11ShaderResourceView* target_srv = nullptr;

		// Whether anything has been recorded into this view this frame. It is
		// what makes a dropped view detectable: a caller that declares four
		// views, fills them, and then declares two has stranded two command
		// lists in their contexts, and they would surface in the *next*
		// frame's list. See Renderer::set_view_count.
		bool touched = false;

		// Whether this frame's render target and viewport have been bound into
		// this view's deferred context.
		//
		// A deferred context holds every command recorded into it until
		// FinishCommandList takes them away, and binding is itself two recorded
		// commands. So a context that is bound and never finished accumulates
		// them for the life of the process.
		//
		// Binding is therefore deferred to set_view_count, which is the first
		// moment anyone knows which views this frame has, and submit() finishes
		// every view that says yes here rather than every view the frame
		// declared. The two sets differ when a caller lowers the count.
		bool bound = false;

		// Appends one sprite's four corners, flushing first if it cannot join
		// what is already there - a different texture, topology, or full buffer.
		void draw(ID3D11ShaderResourceView* texture,
			const SpriteVertex* corners);

		// Appends one triangle's three vertices, flushing first if it cannot
		// join what is already there.
		void draw_triangle(ID3D11ShaderResourceView* texture,
			const SpriteVertex* triangle);

		// Records one draw call for everything appended since the last flush,
		// and nothing at all when nothing has been. Called on a texture change,
		// on a filter or viewport change, and at the end of the view.
		void flush();

		// Records this frame's render target and viewport into the context, and
		// writes the transform they imply. Idempotent within a frame: the second
		// call on a bound view does nothing, so a caller that declares its view
		// count twice does not re-bind a viewport over the one set_viewport just
		// chose.
		void bind(ID3D11RenderTargetView* render_target,
			const D3D11_VIEWPORT& pane);

		// Pixels to clip space for this viewport, into the constant buffer.
		void set_transform(const D3D11_VIEWPORT& pane);
		void apply_scissor();

		void reset();

		// Flushes what is batched, takes the command list off the context and
		// clears `bound`, because FinishCommandList(FALSE) leaves the context
		// with none of the state bind() recorded into it.
		Microsoft::WRL::ComPtr<ID3D11CommandList> finish();

		// Takes the command list off the context and throws it away.
		//
		// FOR A FRAME THAT WAS BEGUN AND NEVER SUBMITTED, which is the one
		// state where this backend could differ from the other four about what a
		// frame is. On three of those four - gl, null and vulkan - a view's
		// recording is a std::vector that reset() empties; on the fourth it is
		// a command list that d3d12 closes without executing; here it is a
		// deferred context, which holds what has been recorded into it until
		// something takes it away. Clearing `bound` without draining first
		// would leave an abandoned frame's already-flushed geometry to arrive
		// prepended to the next frame's command list, over the top of the next
		// frame's clear. Does nothing on a view that is not bound, so the
		// normal path - where submit() has just drained everything - costs one
		// branch per view per frame.
		void discard();
	};

	// The device, the swap chain, the views, and everything a draw call needs
	// that is the same for every draw call - which is to say every D3D11 object
	// with a lifetime longer than one frame.
	//
	// It implements D3DDeviceNotify itself and forwards to the seam's
	// DeviceNotify, so the game hears about a device loss without ever hearing
	// what a device is.
	class Renderer::Impl final : public D3DDeviceNotify
	{
	public:
		Impl();

		// Renders only 2D, so there is no depth buffer to ask for - see the
		// class comment on DeviceResources, which has none to offer.
		DeviceResources device_resources{ back_buffer_format };
		RenderDeviceInfo device_info;
		std::optional<std::uint32_t> texture_limit;

		// What set_vsync last asked, which outlives the device: it is the
		// sync interval end_frame hands to Present, 1 or 0.
		bool vsync = true;

		std::vector<std::unique_ptr<DrawList::View>> views;
		int view_count = 0;

		// BETWEEN begin_frame AND end_frame, WHICH IS A WIDER INTERVAL THAN
		// "SOME VIEW IS BOUND" - and it is the wider one renderer.h
		// legislates. No view is bound between begin_frame and the first
		// set_view_count, because binding is set_view_count's job and it has
		// not been called yet. A resize arriving in that window still has a
		// frame to restart, and asking the views whether there is one answers
		// no - which would cost that frame its clear. See
		// Renderer::window_size_changed; the D3D12 backend tracks the same
		// term for the same reason and a worse consequence.
		bool frame_begun = false;

		// Whether submit() has already run for this frame. renderer.h makes a
		// second submit a no-op; this is the whole of what that costs.
		bool frame_submitted = false;

		// SHARED BY EVERY VIEW, because nothing writes to any of them. The
		// index buffer is the one that would surprise somebody: it is the same
		// two triangles per sprite for every sprite there will ever be, so it
		// is filled once at device creation and never touched again.
		Microsoft::WRL::ComPtr<ID3D11Buffer> indices;
		Microsoft::WRL::ComPtr<ID3D11VertexShader> vertex_shader;
		Microsoft::WRL::ComPtr<ID3D11PixelShader> pixel_shader;
		Microsoft::WRL::ComPtr<ID3D11InputLayout> input_layout;

		// The five state objects a sprite pass needs, and there are only five
		// because it needs no more: premultiplied alpha, no depth at all, no
		// culling, and one sampler for each filter the seam names.
		Microsoft::WRL::ComPtr<ID3D11BlendState> blend;
		Microsoft::WRL::ComPtr<ID3D11DepthStencilState> depth;
		Microsoft::WRL::ComPtr<ID3D11RasterizerState> rasterizer;
		Microsoft::WRL::ComPtr<ID3D11SamplerState> point_sampler;
		Microsoft::WRL::ComPtr<ID3D11SamplerState> linear_sampler;

		const RenderResources* resources = nullptr;
		labrador::DeviceNotify* notify = nullptr;

		// THE POST STAGE (docs/effects.md). With a chain set, the processed
		// views draw into scene_target instead of the back buffer, and submit()
		// draws the scene through the chain into the back buffer before any
		// overlay view executes. With none, nothing below is made and every
		// view binds the back buffer as it always has.
		std::vector<PostEffect> post_effects;
		MaterialTable materials;
		std::vector<Microsoft::WRL::ComPtr<ID3D11PixelShader>> material_shaders;

		// Each effect's values, by PostEffect, as set_post_values last gave.
		std::array<PostValues, post_effect_count> post_values{};

		// The first overlay view's index this frame, or -1 before
		// begin_overlay. Views from it on bind the back buffer.
		int overlay_start = -1;

		Microsoft::WRL::ComPtr<ID3D11Texture2D> scene_texture;
		Microsoft::WRL::ComPtr<ID3D11RenderTargetView> scene_target;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> scene_view;

		Microsoft::WRL::ComPtr<ID3D11VertexShader> post_vertex_shader;
		Microsoft::WRL::ComPtr<ID3D11PixelShader> post_identity_shader;
		Microsoft::WRL::ComPtr<ID3D11PixelShader> post_crt_shader;
		Microsoft::WRL::ComPtr<ID3D11Buffer> post_constants;

		// Made, remade or released to match the chain and the back buffer's
		// size. Re-entrant: a resize, a restore and set_post_effects all call
		// it, and a call with nothing to change remakes the same thing.
		void create_scene_target();

		// What view `index` draws into this frame.
		ID3D11RenderTargetView* view_target(int index);

		// Clears the back buffer (and scene target when post effects are active).
		void clear_frame_targets();

		// The chain, into the back buffer, on the immediate context.
		void draw_post(ID3D11DeviceContext1* immediate);

		ID3D11SamplerState* sampler(TextureFilter filter) const;

		// Whether create_device has made a device and no device loss has
		// left this without one. Every "is there a device" question in this
		// backend asks it; device_info() asks whether the device is described.
		bool has_device() const
		{
			return this->device_resources.GetD3DDevice() != nullptr;
		}

		// Everything above that belongs to the device, remade with it.
		void create_device_dependent_resources();
		void release_device_dependent_resources();

		void OnDeviceLost() override;
		void OnDeviceRestored() override;
	};
}
