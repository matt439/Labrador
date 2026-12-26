#pragma once

#include "engine/core/registry.h"
#include "engine/math/vector2i.h"
#include "engine/render/gl/gl_functions.h"
#include "engine/render/material_table.h"
#include "engine/render/renderer.h"
#include "engine/render/render_resources.h"
#include "engine/render/sprite_geometry.h"
#include "engine/render/sprite_vertex.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// The OpenGL backend - 3.3 core on Windows, WebGL2 in a browser - for the files
// that have to name a context.
//
// renderer.h promises that reaching for the device is "a deliberate include of
// engine/render/<backend>/ and not something a game file can do by accident".
// This is that include. Every client of it is in this folder - every .cpp
// beside it, the context files included, and nothing else. sprite_shader.h and
// post_shader.h are not: they include nothing, being raw-string GLSL constants
// under a #pragma once, included by renderer.cpp and post_stage.cpp. And
// cmake/check_engine_includes.cmake fails the build for any engine file outside
// the folder that names any header in it.
//
// ONE BACKEND, THREE CONTEXTS (docs/port/web.md, D1). WebGL2 is GLES 3.0, and
// this backend was authored to the intersection of that and 3.3 core, so
// neither the browser nor SDL3 desktop GL is a separate backend.
// wgl_context.cpp, sdl_context.cpp and web_context.cpp are the three, and
// engine/CMakeLists.txt
// compiles exactly one of them. Each defines Renderer::Impl::Context and the
// members below that touch it. Apart from gl_functions.h, which includes a
// different GL header for each, nothing else in the folder knows which context
// it is in. The backend splits drawing, post-processing, resources, textures
// and context setup across its .cpp files, with one context file selected
// per build (amending the old single-extra-TU rule under D1). What the contexts
// disagree about is what they report - whether S3TC is there, which GLSL
// dialect to compile, how a frame reaches the screen - and those are fields
// the context fills in, not branches in the drawing code.
//
// WHAT THIS BACKEND DOES DIFFERENTLY FROM D3D11, AND IT IS NOT ONE THING.
// The largest is the recording shape: D3D11 has deferred
// contexts, so each view records GPU commands on its own worker thread and
// submit() executes the command lists in order. OpenGL has no such thing - a
// context belongs to one thread and every call is immediate - so a view here
// records into plain memory, vertices and a list of what to draw them with, and
// submit() walks the views in order on the thread that owns the context. That
// is not a workaround: the seam's parallelism axis is views, and the engine
// already produces a view's vertices on the CPU
// (engine/render/sprite_geometry.h), so a view's recording is a std::vector and
// touches no driver at all. It is thread-safe by construction rather than by
// the driver's promise. IT ALSO DOES NOT DISTINGUISH THIS BACKEND, because the
// null one took the same shape one step further and records without replaying.
//
// The rest, each written down where it happens: the shader is compiled at
// device creation rather than at build time (engine/CMakeLists.txt); a resize
// rebuilds nothing, because a default framebuffer follows its window or its
// canvas (Renderer::window_size_changed, and Impl::drawable_size is what that
// costs), and the post stage's scene target is resized when a frame starts
// rather than by a resize hook (Impl::update_scene_target); a lost context is reported only once it is back, as the lost and
// the restored call together (Renderer::Impl below); block
// compression is an extension that has to be asked for and a format this
// backend will not take is refused by name (texture_factory.cpp); the vertex
// store grows without a cap where D3D11 wraps a fixed buffer; the depth range
// a Viewport carries is dropped, there being no depth buffer to apply it to;
// and the seam's three debug markers forward to GL_KHR_debug on desktop GL
// when advertised and do nothing on WebGL2.

namespace labrador
{
	// Liveness and identity token shared between a GL context and the textures
	// created against it, so ~GlTexture() never calls driver entry points on a
	// destroyed, non-current, or restored-generation context.
	struct GlContextToken
	{
		virtual ~GlContextToken() = default;
		virtual bool is_current() const noexcept = 0;

		std::uint64_t generation = 1u;
		bool alive = true;
	};

	struct GlOffscreenTarget
	{
		GLuint texture = 0;
		GLuint framebuffer = 0;
	};

	// Creates a single-level RGBA8 texture attached to a framebuffer, clears
	// it to `clear_rgba`, drains prior GL errors, deletes partial handles on
	// failure, and throws std::runtime_error naming `label` on incomplete
	// framebuffer or GL error.
	GlOffscreenTarget create_gl_offscreen_target(int width, int height,
		const float clear_rgba[4], const char* label);

	// A texture, owned.
	//
	// A GL texture is a name rather than a pointer, so it needs a small owner
	// for the registry to hold - which Direct3D 11 gets free from
	// ComPtr and which the Vulkan one writes by hand for a harder reason than
	// this: a VkImage carries no reference to its device, so its owner holds
	// one (vulkan/backend.h says what that costs). A hand-written owner is the
	// majority case behind this seam, not this backend's peculiarity.
	// The size rides along because the geometry needs it every draw and GL will
	// only answer by binding the texture and asking, where D3D11's runtime
	// keeps a description to hand.
	class GlTexture
	{
	public:
		GlTexture(GLuint name, int width, int height, GLuint framebuffer = 0,
			std::weak_ptr<GlContextToken> context_token = {},
			std::uint64_t context_generation = 0u)
			: name_(name),
			framebuffer_(framebuffer),
			width_(width),
			height_(height),
			context_token_(std::move(context_token)),
			context_generation_(context_generation) {}
		~GlTexture();

		GlTexture(const GlTexture&) = delete;
		GlTexture& operator=(const GlTexture&) = delete;

		GLuint name() const { return this->name_; }
		GLuint framebuffer() const { return this->framebuffer_; }
		bool is_render_target() const { return this->framebuffer_ != 0; }
		Vector2I texel_size() const
		{
			return Vector2I(this->width_, this->height_);
		}

		Vector2F size() const;

	private:
		GLuint name_ = 0;
		GLuint framebuffer_ = 0;
		int width_ = 0;
		int height_ = 0;
		std::weak_ptr<GlContextToken> context_token_;
		std::uint64_t context_generation_ = 0u;
	};

	// Where a named texture lives, and only a texture. The font and sheet
	// tables are RenderResources' own members; engine/render/render_resources.h
	// says why, and what it saved.
	class RenderResources::Impl
	{
	public:
		// One table, and it is the only one whose resource type this folder
		// owns.
		void add_texture(const std::string& name,
			std::unique_ptr<GlTexture> texture);

		void release_all_textures();

		const GlTexture* texture(TextureHandle texture) const;

		Registry<GlTexture> textures{ "Texture" };
	};

	// One view's recording, which is memory and nothing else
	// (engine/render/sprite_geometry.h).
	class DrawList::View : public RunRecorder<GLuint>
	{
	public:
		Renderer::Impl* owner = nullptr;
		TextureHandle target_handle;
		GLuint target_texture = 0;
		GLuint target_framebuffer = 0;
		RenderFrameStats stats;

		void draw(const GlTexture& texture, const SpriteVertex* corners);
		void draw_triangle(const GlTexture& texture,
			const SpriteVertex* triangle);
		void reset()
		{
			RunRecorder<GLuint>::reset();
			this->target_handle = TextureHandle();
			this->target_texture = 0;
			this->target_framebuffer = 0;
			this->stats = {};
		}
	};

	// The context, the window or canvas it draws into, and every GL object
	// with a lifetime longer than one frame.
	//
	// A LOST CONTEXT IS REPORTED WHEN IT COMES BACK, AND NOT BEFORE. A WGL
	// context survives everything a Direct3D device does not, so on Windows
	// DeviceNotify is stored and never called. A WebGL2 context does not: a
	// browser can take it away - a GPU reset, too many contexts on one page -
	// and hand it back later, and web_context.cpp says how that is heard.
	//
	// THE TWO CALLS ARRIVE TOGETHER, in one begin_frame, on_device_lost then
	// on_device_restored, which is the shape every other backend that reports a
	// loss already has: d3d11 and vulkan each lose, rebuild and restore
	// inside the one call that found the loss, so no caller of any of them has
	// ever been asked to get through a frame between the two. A browser puts
	// frames between them, sometimes many, and a shell that had released its
	// textures on the first would throw from the next draw that named one. So
	// the gap is this backend's to carry: every frame drawn into a lost context
	// is recorded as usual and replayed into nothing (submit, and the canvas
	// stays blank), read_back_buffer throws rather than hand back an empty
	// frame, and when the browser restores the context begin_frame forgets
	// every name the old one held, rebuilds the programs, the buffers, the
	// samplers and any scene target, reads the device's strings from the
	// restored context, and only
	// then tells the shell both halves at once. restore_device is that
	// sequence, and says what happens when the context goes again mid-way.
	//
	// THE HOST PAGE IS TOLD AT BOTH ENDS, because what it owes a visitor is
	// different. A blank canvas with no word is all a visitor sees of a
	// context that never comes back, and the page holds nothing a frame names,
	// so it can be told of the loss as soon as a frame sees it and of the
	// restore once the shell has its textures again: Module.onContextLost and
	// Module.onContextRestored, each optional, each once per loss, in that
	// order. tell_host_lost and tell_host_restored are where.
	class Renderer::Impl
	{
	public:
		// Both defined by the context translation unit, the only file where
		// Context is complete.
		Impl();
		~Impl();

		// The platform's half: the window or canvas, and the context made on
		// it. Null until create_context; readiness and loss are queried through
		// the platform helpers below without exposing the context's contents.
		struct Context;
		std::unique_ptr<Context> context;

		RenderDeviceInfo device_info;
		std::optional<std::uint32_t> texture_limit;

		// Whether set_vsync last asked, and whether the context has yet to hear
		// it. A swap interval is the context's, so a change made after
		// create_context is applied by the next present, where the context
		// is current. A browser has no interval and never reads either.
		bool vsync = true;
		bool swap_interval_stale = false;
		Colour clear_colour = Colour::black;
		RenderFrameStats frame_stats;
#if !defined(__EMSCRIPTEN__)
		int debug_marker_depth = 0;
#endif

		// WHAT THE CONTEXT ANSWERED, filled in by create_context and read by
		// the files that do not know which context they are in.
		//
		// The start of both shaders: a #version, and on GLES the precision
		// qualifiers it has no defaults for. sprite_shader.h is the rest, and
		// is the same text under both.
		const char* shader_prelude = nullptr;
		// Whether the BC1-BC3 formats can be uploaded. An extension on both
		// contexts, under two names; without it texture_factory.cpp uploads
		// the pixels the engine decodes from the blocks (block_decode.h).
		bool block_compression = false;
		// Whether the context is known to rasterise on the CPU before its
		// strings are read - WGL's generic pixel format. The strings are read
		// either way (renderer.cpp).
		bool software_context = false;
		// Which glGetString names describe the device: GL_VENDOR and
		// GL_RENDERER on a desktop and in a browser that names its adapter
		// there; the unmasked pair under WEBGL_debug_renderer_info in a
		// browser that masks them.
		GLenum vendor_name = GL_VENDOR;
		GLenum renderer_name = GL_RENDERER;

		// One of those strings, or GL_VERSION, as the context answers it now;
		// empty if it does not. Defined by the context: glGetString on WGL,
		// and in a browser a question put to the context itself, because
		// Emscripten's glGetString answers every name from a cache kept for
		// the life of the page, and after a restore that is what the lost
		// context said.
		std::string device_string(GLenum name) const;

		// Whether submit() has already run for this frame. renderer.h makes a
		// second submit a no-op, and this backend is the one it was written
		// for: replaying the runs a second time drew every sprite twice, which
		// on a premultiplied blend is visible.
		bool frame_submitted = false;

		// Between begin_frame and end_frame, for set_post_effects' and
		// begin_overlay's refusals; and the first overlay view's index this
		// frame, or -1 before begin_overlay.
		bool frame_begun = false;
		int overlay_start = -1;

		// The size the shell last reported, and the only thing
		// window_size_changed answers against. NOT the size of anything this
		// backend draws into - see drawable_size below.
		int reported_width = 0;
		int reported_height = 0;

		std::vector<std::unique_ptr<DrawList::View>> views;
		std::vector<GLuint> cleared_targets;
		int view_count = 0;

		GLuint program = 0;
		GLint transform_uniform = -1;
		GLuint vertex_array = 0;
		GLuint vertex_buffer = 0;
		GLuint index_buffer = 0;
		GLuint point_sampler = 0;
		GLuint linear_sampler = 0;

		// THE POST STAGE (docs/effects.md#4). With a chain set, the processed
		// views draw into scene_framebuffer instead of framebuffer 0, and
		// submit() draws the scene through the chain into framebuffer 0
		// before any overlay view replays. With none, no scene target exists
		// and every view draws into framebuffer 0 as it always has.
		std::vector<PostEffect> post_effects;

		// Each effect's values, by PostEffect, as set_post_values last gave.
		std::array<PostValues, post_effect_count> post_values{};

		// Sources and values survive a context loss; the program names do not.
		MaterialTable materials;
		struct MaterialProgram
		{
			GLuint program = 0;
			std::array<GLint, 11> frame_uniforms{};
		};
		std::vector<MaterialProgram> material_programs;

		// The full-screen pass: the identity material's program and the
		// CRT material's, per-element uniform locations for each eleven-vec4
		// frame, and the attribute-less vertex array a core profile needs to
		// draw at all. Made whether or not a chain is set, with the sprite
		// program.
		MaterialProgram post_program;
		MaterialProgram post_crt_program;
		GLuint post_vertex_array = 0;

		// The scene: a GL_RGBA8 texture at the drawable's size, the colour
		// attachment of scene_framebuffer. Drawn exactly as framebuffer 0 is
		// drawn - the same viewport flip and the same transform - so it holds
		// the frame bottom row first, and the post pass reads it with a v
		// sign of -1. Zero while no chain is set, or while the drawable has
		// no area.
		GLuint scene_texture = 0;
		GLuint scene_framebuffer = 0;
		Vector2I scene_size;

		// Makes, remakes or releases the scene target to match the chain and
		// the drawable's size now, and clears a new one to clear_colour
		// (opaque black by default). GL has no resize hook, so every frame
		// start asks, and submit() asks again in case the drawable changed in
		// between. Does nothing while the context is lost.
		void update_scene_target();
		void update_scene_target(Vector2I size);

		// Deletes the scene target's names, unless the context is not ready,
		// when they died with it and are only forgotten.
		void release_scene_target();

		// Deletes renderer-owned GL objects while the context is ready and
		// zeroes every handle. Called by ~Impl() before destroying context and
		// by create_device() on partial startup failure.
		void release_gl_resources();

		// Post-stage setup and teardown helpers implemented in post_stage.cpp.
		void create_post_programs();
		void release_post_resources(bool context_ready);

		// Token for textures created on the currently active context.
		std::shared_ptr<GlContextToken> current_context_token() const;

		// The chain, from the scene into framebuffer 0, `output` pixels in
		// size. Leaves framebuffer 0 bound and the sprite program's state as
		// submit() set it, so overlay views replay as any view does.
		void draw_post(Vector2I output);

		const RenderResources* resources = nullptr;
		labrador::DeviceNotify* notify = nullptr;

		GLuint sampler(TextureFilter filter) const;

		// How big the thing being drawn into is, right now, in pixels. Defined
		// by the context.
		//
		// THE DEFAULT FRAMEBUFFER OF A WGL CONTEXT IS ITS WINDOW'S CLIENT AREA,
		// so the window is the only authority on this and the backend must not
		// keep a second copy of it. A WebGL2 context's is its canvas's drawing
		// buffer, which the web window resizes before a frame, and the same
		// rule holds for the same reason. A cached size is wrong exactly when
		// someone is looking: engine/app/win32/window.cpp renders a full frame
		// from WM_PAINT for every step of a drag-resize and discards every
		// WM_SIZE until the drag ends, so a stale copy slides the whole picture
		// down the window under a black band for the duration. No other backend can
		// have that bug, and for two different reasons. The two that draw into
		// a swap chain they created at a size they were told need no height at
		// all to place a pane - that is Direct3D 11, and it is why this
		// is the file the number has to come out of. Vulkan needs a height and
		// cannot go stale on it anyway: its flip is pane-local, so the origin
		// it measures from is the pane's own bottom edge rather than the
		// buffer's (vulkan/backend.h).
		Vector2I drawable_size() const;

		// Makes a context on `native_window` - an HWND, or the canvas's html5
		// target - makes it current, and fills in the answers above. Defined
		// by the context.
		void create_context(void* native_window);
		void destroy_context();

		// Hands the finished frame to whatever shows it: SwapBuffers on
		// Windows, and nothing in a browser, which composites when the
		// animation frame callback returns. Defined by the context.
		void present();

		// Whether the context is lost right now, so that every GL call would
		// do nothing. Never, on WGL. Defined by the context.
		bool context_lost() const;

		// False also after a browser restore event and before begin_frame has
		// rebuilt the context's engine resources, or after a non-loss restore
		// rebuild failed. Defined by the context.
		bool context_ready() const;
		void mark_context_unready();

		// Whether the context was lost and is back, asked once a frame by
		// begin_frame. True once per restore; the context has already
		// enabled its extensions again by then, and everything else on it is
		// gone. Never, on WGL. Defined by the context.
		bool take_restored_context();

		// The host page's half of a loss, which is not the shell's: the page
		// is told the context went in the first begin_frame that can see it
		// went, and told it is back once restore_device's rebuild holds and
		// the shell has heard both halves. Each is said once per loss, and
		// never from the browser's event. Nothing, on WGL. Defined by the
		// context.
		void tell_host_lost();
		void tell_host_restored();

		// Everything a restored context needs, and the shell told of it: the
		// sequence the class comment describes.
		void restore_device();

		// The start of a frame, for begin_frame and for a resize that
		// restarts one: unless the context is lost, brings the scene target
		// to the drawable's size and clears it and the drawable to
		// clear_colour (opaque black by default) - both, with a chain, so a
		// frame begun and never submitted presents clear_colour rather than
		// the last frame's post output - and resets every view to hold
		// nothing, with the default camera and the whole drawable as its
		// viewport.
		void clear_and_reset_views();

		// The programs, the buffers, the samplers and the scene target.
		void create_gl_resources();

		// Issues one view's runs. Called from submit(), on the thread that owns
		// the context and never from a worker.
		//
		// The flip height is a parameter rather than a member because every
		// pane of one frame must be placed against the same one - submit()
		// reads it once and hands the same number to every view.
		void replay(const DrawList::View& view, int target_height,
			bool top_row_first = false);
	};
}
