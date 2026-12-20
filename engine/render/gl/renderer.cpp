#include "engine/render/gl/backend.h"

#include "engine/math/rectanglef.h"
#include "engine/math/rectanglei.h"
#include "engine/math/vector2f.h"
#include "engine/math/vector2i.h"
#include "engine/render/gl/post_shader.h"
#include "engine/render/gl/sprite_shader.h"
#include "engine/render/renderer_checks.h"
#include "engine/render/sprite_geometry.h"
#include "engine/render/sprite_vertex.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace labrador
{
	namespace
	{
		// The shader's three inputs. create_gl_resources binds each name to
		// its index before linking, and the vertex array enables and points
		// the same three, so these are the one place the numbers are chosen.
		const GLuint position_attribute = 0;
		const GLuint colour_attribute = 1;
		const GLuint texcoord_attribute = 2;

		const GLsizei post_frame_vectors = 11;

		std::string driver_string(const Renderer::Impl& impl, GLenum name,
			const char* what)
		{
			const std::string value = impl.device_string(name);
			if (value.empty())
			{
				throw std::runtime_error(std::string(
					"The selected OpenGL implementation did not report its ") +
					what + ".");
			}
			return value;
		}

		bool names_software(const std::string& vendor,
			const std::string& renderer)
		{
			std::string description = vendor + " " + renderer;
			std::transform(description.begin(), description.end(),
				description.begin(), [](unsigned char character)
				{
					return static_cast<char>(std::tolower(character));
				});

			return description.find("gdi generic") != std::string::npos ||
				description.find("microsoft basic render") != std::string::npos ||
				description.find("llvmpipe") != std::string::npos ||
				description.find("lavapipe") != std::string::npos ||
				description.find("softpipe") != std::string::npos ||
				description.find("swiftshader") != std::string::npos ||
				description.find("apple software renderer") != std::string::npos ||
				description.find("swrast") != std::string::npos ||
				description.find("software rasterizer") != std::string::npos;
		}

		// The strings, completing what the context began: create_context has
		// already written how frames are presented, and which names to ask.
		// GL_VERSION names its own family in a browser - "WebGL 2.0 (OpenGL ES
		// 3.0 ...)" - and is a bare number on a desktop driver, so the family
		// is prefixed only where the string does not already say it.
		void describe_device(Renderer::Impl& impl)
		{
			const std::string vendor =
				driver_string(impl, impl.vendor_name, "vendor");
			const std::string renderer =
				driver_string(impl, impl.renderer_name, "renderer");
			const std::string version =
				driver_string(impl, GL_VERSION, "version");

			RenderDeviceInfo& info = impl.device_info;
			info.backend = "gl";
			info.api = version.rfind("OpenGL", 0) == 0 ||
				version.rfind("WebGL", 0) == 0
				? version : "OpenGL " + version;
			info.device_name = vendor + " / " + renderer;
			info.kind = impl.software_context ||
				names_software(vendor, renderer)
				? RenderDeviceKind::software : RenderDeviceKind::hardware;
		}

		std::optional<std::uint32_t> selected_texture_limit()
		{
			GLint limit = 0;
			glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
			return limit > 0
				? std::optional<std::uint32_t>(static_cast<std::uint32_t>(limit))
				: std::nullopt;
		}

		// Points the three attributes at the vertex `first_vertex` of the
		// bound vertex buffer.
		//
		// THIS IS THE BASE VERTEX, SPELT AS AN OFFSET, and both contexts do it
		// this way. One index buffer built for max_run_sprites serves every run
		// because its indices count from the run's first vertex; 3.3 core
		// would add that first vertex in the draw call itself
		// (glDrawElementsBaseVertex), and GLES 3.0 - which is what WebGL2 is -
		// has no such call. Re-pointing the attributes moves the same origin by
		// the same amount, at three calls per run rather than one argument,
		// and draws the same pixels. It is not a branch per context because a
		// path only the browser took would be a path RenderPixelTests never
		// saw.
		//
		// The three fields of SpriteVertex are located by offsetof rather than
		// by position, which is why sprite_vertex.h is free to declare them in
		// any order it likes. The attribute indexes are the shader's, bound by
		// name before linking, and are what has to agree with it.
		void point_attributes(std::size_t first_vertex)
		{
			const std::uintptr_t base = first_vertex * sizeof(SpriteVertex);
			glVertexAttribPointer(position_attribute, 2, GL_FLOAT, GL_FALSE,
				sizeof(SpriteVertex), reinterpret_cast<const void*>(
					base + offsetof(SpriteVertex, position)));
			glVertexAttribPointer(colour_attribute, 4, GL_FLOAT, GL_FALSE,
				sizeof(SpriteVertex), reinterpret_cast<const void*>(
					base + offsetof(SpriteVertex, colour)));
			glVertexAttribPointer(texcoord_attribute, 2, GL_FLOAT, GL_FALSE,
				sizeof(SpriteVertex), reinterpret_cast<const void*>(
					base + offsetof(SpriteVertex, texcoord)));
		}

		// A shader's or a program's info log: glGetShaderiv with
		// glGetShaderInfoLog, or glGetProgramiv with glGetProgramInfoLog. A
		// template because those are loaded pointers on Windows and plain
		// functions in a browser.
		template <typename GetParameter, typename GetLog>
		std::string info_log(GLuint object, GetParameter get_parameter,
			GetLog get_log)
		{
			GLint length = 0;
			get_parameter(object, GL_INFO_LOG_LENGTH_, &length);
			if (length <= 0)
			{
				return "(the driver offered no message)";
			}

			std::string log(static_cast<std::size_t>(length), '\0');
			get_log(object, length, nullptr, log.data());
			return log;
		}

		// THE COMPILER'S OWN MESSAGE, NAMED (T6). A shader that will not compile
		// is a build failure on the three backends that compile sprite.hlsl
		// ahead of time - d3d11 and d3d12 through fxc, vulkan through the SDK's
		// dxc (engine/CMakeLists.txt) - and cannot be one here, because neither
		// GL 3.3 nor WebGL2 has an offline shader format. So the least this can
		// do is say which stage failed and repeat what the driver said about
		// it, rather than drawing nothing and leaving somebody to guess.
		//
		// Several strings, which GL joins before compiling: the context's
		// prelude first, because the #version has to be the first line and is
		// the one line the two contexts disagree about, then the body - one
		// string for a sprite stage, the frame and its material for a post
		// one.
		GLuint compile_shader(GLenum stage,
			std::initializer_list<const char*> sources, const char* what)
		{
			const GLuint shader = glCreateShader(stage);
			glShaderSource(shader, static_cast<GLsizei>(sources.size()),
				sources.begin(), nullptr);
			glCompileShader(shader);

			GLint compiled = GL_FALSE;
			glGetShaderiv(shader, GL_COMPILE_STATUS_, &compiled);
			if (compiled == GL_FALSE)
			{
				const std::string log =
					info_log(shader, glGetShaderiv, glGetShaderInfoLog);
				glDeleteShader(shader);
				throw std::runtime_error(std::string("The ") + what +
					" shader did not compile on this driver:\n" + log);
			}
			return shader;
		}

		// One shader name, deleted on every way out of create_gl_resources.
		// A linked program keeps what it needs, and a failed compile or link
		// leaves no shader behind on a context that stays in use.
		struct ShaderOwner
		{
			explicit ShaderOwner(GLuint shader) : name(shader) {}
			~ShaderOwner() { glDeleteShader(this->name); }

			ShaderOwner(const ShaderOwner&) = delete;
			ShaderOwner& operator=(const ShaderOwner&) = delete;

			GLuint name = 0;
		};

		// Links `program`, whose shaders are attached, or deletes it, zeroes
		// it and throws with the driver's message, naming the pair by `what`.
		void link_program(GLuint& program, const char* what)
		{
			glLinkProgram(program);

			GLint linked = GL_FALSE;
			glGetProgramiv(program, GL_LINK_STATUS_, &linked);
			if (linked == GL_FALSE)
			{
				const std::string log = info_log(program, glGetProgramiv,
					glGetProgramInfoLog);
				glDeleteProgram(program);
				program = 0;
				throw std::runtime_error(std::string("The ") + what +
					" shaders did not link on this driver:\n" + log);
			}
		}

		// Links a post program from the shared vertex shader and one
		// material's fragment shader, and points its two samplers at their
		// units: unit 0 holds the scene under the point sampler and unit 1
		// the same scene under the linear one (post_shader.h says why two
		// units). Leaves the new program current.
		GLuint link_post_program(GLuint vertex, GLuint pixel, const char* what)
		{
			GLuint program = glCreateProgram();
			glAttachShader(program, vertex);
			glAttachShader(program, pixel);
			link_program(program, what);

			glUseProgram(program);
			glUniform1i(glGetUniformLocation(program, "input_0_point"), 0);
			glUniform1i(glGetUniformLocation(program, "input_0_linear"), 1);
			return program;
		}

		Renderer::Impl::MaterialProgram create_material_program(
			const char* prelude, const MaterialSource& source)
		{
			const std::string name(source.name);
			const ShaderOwner vertex(compile_shader(GL_VERTEX_SHADER_,
				{ prelude, post_vertex_shader }, "post vertex"));
			const ShaderOwner pixel(compile_shader(GL_FRAGMENT_SHADER_,
				{ prelude, reinterpret_cast<const char*>(source.bytes.data()) },
				name.c_str()));
			Renderer::Impl::MaterialProgram result;
			result.program = link_post_program(vertex.name, pixel.name,
				name.c_str());
			// A driver may shorten an active array or remove it entirely. Each
			// element is queried separately so uploading a small material's
			// frame never overruns the linked uniform's active size.
			const char* const uniforms[] = {
				"post_frame[0]", "post_frame[1]", "post_frame[2]",
				"post_frame[3]", "post_frame[4]", "post_frame[5]",
				"post_frame[6]", "post_frame[7]", "post_frame[8]",
				"post_frame[9]", "post_frame[10]",
			};
			for (std::size_t i = 0; i < result.frame_uniforms.size(); ++i)
			{
				result.frame_uniforms[i] = glGetUniformLocation(result.program,
					uniforms[i]);
			}
			return result;
		}
	}

	// --- DrawList::View ------------------------------------------------------

	void DrawList::View::draw(const GlTexture& texture,
		const SpriteVertex* corners)
	{
		this->record(texture.name(), corners);
	}

	void DrawList::View::draw_triangle(const GlTexture& texture,
		const SpriteVertex* triangle)
	{
		this->record_triangle(texture.name(), triangle);
	}

	// --- DrawList ------------------------------------------------------------

	void DrawList::set_viewport(const Viewport& viewport)
	{
		// Recorded rather than applied. glViewport is a call on a context this
		// thread may not own, and everything already recorded belongs to the
		// old viewport - so the run closes and the new one carries the new
		// pane, which submit() applies in order.
		this->view_->close_run();
		this->view_->viewport = viewport;
	}

	void DrawList::set_camera(const Camera& camera)
	{
		// No flush: the camera is applied to the geometry as each draw is
		// recorded, not by any state a run holds.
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

	void DrawList::set_clip_rect(const RectangleI& rect)
	{
		if (this->view_->clip_rect == rect)
		{
			return;
		}
		this->view_->close_run();
		this->view_->clip_rect = rect;
	}

	void DrawList::clear_clip_rect()
	{
		if (!this->view_->clip_rect.has_value())
		{
			return;
		}
		this->view_->close_run();
		this->view_->clip_rect.reset();
	}

	std::optional<RectangleI> DrawList::clip_rect() const
	{
		return this->view_->clip_rect;
	}

	void DrawList::set_filter(TextureFilter filter)
	{
		if (this->view_->filter == filter)
		{
			return;
		}
		this->view_->close_run();
		this->view_->filter = filter;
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
		// Orders nothing; engine/render/SEAM.md#6 says why it is a parameter.
		std::ignore = layer_depth;

		const GlTexture& device_texture =
			*this->view_->owner->resources->impl()->texture(texture);
		if (this->view_->target_framebuffer != 0 &&
			device_texture.name() == this->view_->target_texture)
		{
			throw std::logic_error(
				"DrawList::draw_sprite - a view cannot sample the render target it is drawing into.");
		}

		const ResolvedTexture<const GlTexture&> resolved{
			device_texture, device_texture.size() };
		record_sprite(*this->view_, resolved, source, destination, tint,
			rotation, origin, flip);
	}

	void DrawList::draw_rect(const RectangleF& destination,
		const Colour& colour, float rotation, const Vector2F& origin)
	{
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
		const GlTexture& white =
			*this->view_->owner->resources->impl()->texture(
				this->view_->owner->resources->white_texture());
		record_triangles(*this->view_, white, vertices);
	}

	void DrawList::draw_polygon(std::span<const Vector2F> points,
		const Colour& colour)
	{
		if (points.size() < 3)
		{
			return;
		}
		const GlTexture& white =
			*this->view_->owner->resources->impl()->texture(
				this->view_->owner->resources->white_texture());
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
			const RenderResources& resources = *view.owner->resources;
			const Font& the_font = *resources.font(font);
			const GlTexture& atlas = *resources.impl()->texture(the_font.atlas());
			const ResolvedTexture<const GlTexture&> resolved{
				atlas, atlas.size() };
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

	// --- Renderer::Impl ------------------------------------------------------
	//
	// The members a context has nothing to do with. The ones it does - the
	// constructor and destructor, every member backend.h marks "Defined by
	// the context", and the Context they share - are in wgl_context.cpp or
	// web_context.cpp.

	GLuint Renderer::Impl::sampler(TextureFilter filter) const
	{
		return filter == TextureFilter::linear
			? this->linear_sampler
			: this->point_sampler;
	}

	GlOffscreenTarget create_gl_offscreen_target(int width, int height,
		const float clear_rgba[4], const char* label)
	{
		GLuint texture = 0;
		GLuint framebuffer = 0;
		glGenTextures(1, &texture);
		glBindTexture(GL_TEXTURE_2D, texture);
		glTexParameteri(GL_TEXTURE_2D,
			static_cast<GLenum>(GL_TEXTURE_BASE_LEVEL_), 0);
		glTexParameteri(GL_TEXTURE_2D,
			static_cast<GLenum>(GL_TEXTURE_MAX_LEVEL_), 0);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8,
			static_cast<GLsizei>(width), static_cast<GLsizei>(height), 0,
			GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
		glBindTexture(GL_TEXTURE_2D, 0);

		glGenFramebuffers(1, &framebuffer);
		glBindFramebuffer(GL_FRAMEBUFFER_, framebuffer);
		glFramebufferTexture2D(GL_FRAMEBUFFER_, GL_COLOR_ATTACHMENT0_,
			GL_TEXTURE_2D, texture, 0);
		const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER_);
		if (status == GL_FRAMEBUFFER_COMPLETE_)
		{
			glDisable(GL_SCISSOR_TEST);
			glClearColor(clear_rgba[0], clear_rgba[1],
				clear_rgba[2], clear_rgba[3]);
			glClear(GL_COLOR_BUFFER_BIT);
		}
		glBindFramebuffer(GL_FRAMEBUFFER_, 0);

		if (status != GL_FRAMEBUFFER_COMPLETE_)
		{
			if (framebuffer != 0)
			{
				glDeleteFramebuffers(1, &framebuffer);
			}
			if (texture != 0)
			{
				glDeleteTextures(1, &texture);
			}
			throw std::runtime_error(std::string(label) +
				" is not a complete framebuffer on this driver.");
		}
		return GlOffscreenTarget{ texture, framebuffer };
	}

	void Renderer::Impl::clear_and_reset_views()
	{
		const Vector2I drawable = this->drawable_size();

		// A lost/unready context is cleared by nobody: every call would do
		// nothing, and a browser warns about each one. The views below are
		// still reset, because the frame is recorded exactly as any other.
		if (this->context_ready())
		{
			this->update_scene_target(drawable);

			glDisable(GL_SCISSOR_TEST);
			glViewport(0, 0, static_cast<GLsizei>(drawable.x),
				static_cast<GLsizei>(drawable.y));
			glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
			if (this->scene_framebuffer != 0)
			{
				glBindFramebuffer(GL_FRAMEBUFFER_, this->scene_framebuffer);
				glClear(GL_COLOR_BUFFER_BIT);
				glBindFramebuffer(GL_FRAMEBUFFER_, 0);
			}
			glClear(GL_COLOR_BUFFER_BIT);
		}

		for (std::unique_ptr<DrawList::View>& view : this->views)
		{
			view->reset();
			view->viewport = Viewport(0.0f, 0.0f,
				static_cast<float>(drawable.x),
				static_cast<float>(drawable.y));
		}
	}

	void Renderer::Impl::create_gl_resources()
	{
		const ShaderOwner vertex_shader(compile_shader(GL_VERTEX_SHADER_,
			{ this->shader_prelude, sprite_vertex_shader }, "sprite vertex"));
		const ShaderOwner pixel_shader(compile_shader(GL_FRAGMENT_SHADER_,
			{ this->shader_prelude, sprite_pixel_shader }, "sprite fragment"));

		this->program = glCreateProgram();
		glAttachShader(this->program, vertex_shader.name);
		glAttachShader(this->program, pixel_shader.name);

		// BOUND BEFORE LINKING, so the attribute indices are this file's choice
		// rather than the driver's. The alternative is to link, ask where each
		// attribute ended up, and build the vertex array from the answers -
		// which works and is three more round trips to say what these three
		// lines say.
		glBindAttribLocation(this->program, position_attribute, "position");
		glBindAttribLocation(this->program, colour_attribute, "colour");
		glBindAttribLocation(this->program, texcoord_attribute, "texcoord");

		link_program(this->program, "sprite");

		this->transform_uniform =
			glGetUniformLocation(this->program, "pixels_to_clip");

		glUseProgram(this->program);
		glUniform1i(glGetUniformLocation(this->program, "sprite_texture"), 0);

		// The index buffer, which is the same two triangles per sprite for
		// every sprite there will ever be, counted from a run's first vertex
		// (point_attributes says how that origin moves). A run is capped at
		// this many when it is recorded (RunRecorder::record, in
		// engine/render/sprite_geometry.h) rather than grown here; replay()
		// neither splits nor clamps, and would draw whatever it was handed.
		const std::vector<unsigned short> index_data =
			quad_indices(DrawList::View::max_run_sprites);

		// A VERTEX ARRAY OBJECT IS NOT OPTIONAL IN A CORE PROFILE. There is no
		// default one, so a core context with none bound draws nothing and
		// reports no error - which is the single commonest way a first core
		// profile port renders a black screen.
		glGenVertexArrays(1, &this->vertex_array);
		glBindVertexArray(this->vertex_array);

		glGenBuffers(1, &this->vertex_buffer);
		glBindBuffer(GL_ARRAY_BUFFER_, this->vertex_buffer);

		glGenBuffers(1, &this->index_buffer);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER_, this->index_buffer);
		glBufferData(GL_ELEMENT_ARRAY_BUFFER_,
			static_cast<GLsizeiptr>(index_data.size() *
				sizeof(unsigned short)),
			index_data.data(), GL_STATIC_DRAW_);

		glEnableVertexAttribArray(position_attribute);
		glEnableVertexAttribArray(colour_attribute);
		glEnableVertexAttribArray(texcoord_attribute);
		point_attributes(0);

		// Clamped, so a source rectangle at the edge of an atlas cannot bleed
		// the far side of it into a sprite.
		//
		// AND GL_NEAREST AND GL_LINEAR ARE THE NON-MIPMAP MIN FILTERS, which is
		// this backend's whole share of the seam's level-zero term and is worth
		// saying because it reads as an omission. The mipmap spellings are
		// GL_NEAREST_MIPMAP_NEAREST and friends; these are deliberately not
		// them. d3d11/renderer.cpp carries the argument for level zero.
		glGenSamplers(1, &this->point_sampler);
		glSamplerParameteri(this->point_sampler, GL_TEXTURE_MIN_FILTER,
			GL_NEAREST);
		glSamplerParameteri(this->point_sampler, GL_TEXTURE_MAG_FILTER,
			GL_NEAREST);
		glSamplerParameteri(this->point_sampler, GL_TEXTURE_WRAP_S,
			static_cast<GLint>(GL_CLAMP_TO_EDGE_));
		glSamplerParameteri(this->point_sampler, GL_TEXTURE_WRAP_T,
			static_cast<GLint>(GL_CLAMP_TO_EDGE_));

		glGenSamplers(1, &this->linear_sampler);
		glSamplerParameteri(this->linear_sampler, GL_TEXTURE_MIN_FILTER,
			GL_LINEAR);
		glSamplerParameteri(this->linear_sampler, GL_TEXTURE_MAG_FILTER,
			GL_LINEAR);
		glSamplerParameteri(this->linear_sampler, GL_TEXTURE_WRAP_S,
			static_cast<GLint>(GL_CLAMP_TO_EDGE_));
		glSamplerParameteri(this->linear_sampler, GL_TEXTURE_WRAP_T,
			static_cast<GLint>(GL_CLAMP_TO_EDGE_));

		// PREMULTIPLIED ALPHA: the source factor is ONE and not SRC_ALPHA.
		// RenderPixelTests calls this the term most likely to be got wrong, and
		// it is the same two words in every rasteriser's descriptor: one and
		// INV_SRC_ALPHA on both Direct3D backends, one and
		// ONE_MINUS_SRC_ALPHA on Vulkan, and the call below here.
		glEnable(GL_BLEND);
		glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA_, GL_ONE,
			GL_ONE_MINUS_SRC_ALPHA_);
		glBlendEquation(GL_FUNC_ADD_);

		// No depth buffer to test against, and no back face to find: a sprite's
		// winding never changes, because a flip mirrors texture coordinates and
		// leaves the corners where they were.
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_CULL_FACE);

		// NO glEnable(GL_TEXTURE_2D), which is what a port from an older GL
		// reaches for and is an error in a core profile - texturing there is
		// decided by the shader sampling something, not by a capability bit.
		// The call is not merely useless: it raises GL_INVALID_ENUM, and GL
		// keeps errors queued, so the next thing to check glGetError blames
		// itself for it.
		glActiveTexture(GL_TEXTURE0_);

		// The post stage's programs, one a material, made whether or not a
		// chain is set, so set_post_effects is never the first thing to
		// compile a shader. Each fragment stage is the frame with its
		// material after it, as the HLSL material includes the frame.
		const ShaderOwner post_vertex(compile_shader(GL_VERTEX_SHADER_,
			{ this->shader_prelude, post_vertex_shader }, "post vertex"));
		const ShaderOwner post_identity_pixel(compile_shader(
			GL_FRAGMENT_SHADER_, { this->shader_prelude,
				post_frame_pixel_shader, post_identity_material },
			"identity post fragment"));
		const ShaderOwner post_crt_pixel(compile_shader(GL_FRAGMENT_SHADER_,
			{ this->shader_prelude, post_frame_pixel_shader,
				post_crt_material }, "CRT post fragment"));

		this->post_program = link_post_program(post_vertex.name,
			post_identity_pixel.name, "identity post");
		this->post_frame_uniform =
			glGetUniformLocation(this->post_program, "post_frame");
		this->post_crt_program = link_post_program(post_vertex.name,
			post_crt_pixel.name, "CRT post");
		this->post_crt_frame_uniform =
			glGetUniformLocation(this->post_crt_program, "post_frame");
		std::vector<MaterialProgram> made_materials;
		made_materials.reserve(this->materials.size());
		try
		{
			for (std::size_t i = 0; i < this->materials.size(); ++i)
			{
				made_materials.push_back(create_material_program(
					this->shader_prelude, this->materials.source(i)));
			}
		}
		catch (...)
		{
			for (const MaterialProgram& material : made_materials)
			{
				glDeleteProgram(material.program);
			}
			throw;
		}
		this->material_programs = std::move(made_materials);
		glUseProgram(this->program);

		// NO ATTRIBUTES, AND STILL A VERTEX ARRAY: the triangle comes from
		// gl_VertexID alone, and a core profile draws nothing with none
		// bound. A second one, because the sprite one's element buffer and
		// attribute pointers are its own.
		glGenVertexArrays(1, &this->post_vertex_array);
		glBindVertexArray(this->vertex_array);

		this->update_scene_target();
	}

	void Renderer::Impl::update_scene_target()
	{
		if (!this->context_ready())
		{
			return;
		}
		this->update_scene_target(this->drawable_size());
	}

	void Renderer::Impl::update_scene_target(Vector2I size)
	{
		if (!this->context_ready())
		{
			return;
		}

		if (this->post_effects.empty())
		{
			this->release_scene_target();
			return;
		}

		if (this->scene_framebuffer != 0 && size == this->scene_size)
		{
			return;
		}
		this->release_scene_target();

		if (size.x <= 0 || size.y <= 0)
		{
			return;
		}

		const float opaque_black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
		try
		{
			const GlOffscreenTarget target = create_gl_offscreen_target(
				size.x, size.y, opaque_black,
				"The post stage's scene target");
			this->scene_texture = target.texture;
			this->scene_framebuffer = target.framebuffer;
			this->scene_size = size;
		}
		catch (const std::exception&)
		{
			this->release_scene_target();
			if (!this->context_ready())
			{
				return;
			}
			throw;
		}
	}

	void Renderer::Impl::release_scene_target()
	{
		if (this->context_ready())
		{
			if (this->scene_framebuffer != 0)
			{
				glDeleteFramebuffers(1, &this->scene_framebuffer);
			}
			if (this->scene_texture != 0)
			{
				glDeleteTextures(1, &this->scene_texture);
			}
		}
		this->scene_framebuffer = 0;
		this->scene_texture = 0;
		this->scene_size = Vector2I();
	}

	void Renderer::Impl::release_gl_resources()
	{
		const bool ready = this->context_ready();
		if (ready)
		{
			if (this->scene_framebuffer != 0)
			{
				glDeleteFramebuffers(1, &this->scene_framebuffer);
			}
			if (this->scene_texture != 0)
			{
				glDeleteTextures(1, &this->scene_texture);
			}
			for (const MaterialProgram& material : this->material_programs)
			{
				if (material.program != 0)
				{
					glDeleteProgram(material.program);
				}
			}
			if (this->post_crt_program != 0)
			{
				glDeleteProgram(this->post_crt_program);
			}
			if (this->post_program != 0)
			{
				glDeleteProgram(this->post_program);
			}
			if (this->program != 0)
			{
				glDeleteProgram(this->program);
			}
			if (this->post_vertex_array != 0)
			{
				glDeleteVertexArrays(1, &this->post_vertex_array);
			}
			if (this->vertex_array != 0)
			{
				glDeleteVertexArrays(1, &this->vertex_array);
			}
			if (this->index_buffer != 0)
			{
				glDeleteBuffers(1, &this->index_buffer);
			}
			if (this->vertex_buffer != 0)
			{
				glDeleteBuffers(1, &this->vertex_buffer);
			}
			if (this->linear_sampler != 0)
			{
				glDeleteSamplers(1, &this->linear_sampler);
			}
			if (this->point_sampler != 0)
			{
				glDeleteSamplers(1, &this->point_sampler);
			}
		}
		this->scene_framebuffer = 0;
		this->scene_texture = 0;
		this->scene_size = Vector2I();
		this->material_programs.clear();
		this->post_crt_program = 0;
		this->post_crt_frame_uniform = -1;
		this->post_program = 0;
		this->post_frame_uniform = -1;
		this->program = 0;
		this->transform_uniform = -1;
		this->post_vertex_array = 0;
		this->vertex_array = 0;
		this->index_buffer = 0;
		this->vertex_buffer = 0;
		this->linear_sampler = 0;
		this->point_sampler = 0;
	}

	void Renderer::Impl::draw_post(Vector2I output)
	{
		const float output_width = static_cast<float>(output.x);
		const float output_height = static_cast<float>(output.y);
		const float scene_width = static_cast<float>(this->scene_size.x);
		const float scene_height = static_cast<float>(this->scene_size.y);

		// One material a chain until multi-pass chains exist
		// (docs/effects.md#13), so the chain's one effect is the pass.
		const PostEffect effect = this->post_effects.front();
		const PostValues& values =
			this->materials.has_selection() ? this->materials.values() :
			this->post_values[static_cast<std::size_t>(effect)];
		// THE SCENE IS BOTTOM ROW FIRST, being drawn as framebuffer 0 is, so
		// the frame's input_uv turns v over.
		const PostFrameConstants constants = pack_post_frame_constants(
			output_width, output_height, scene_width, scene_height,
			true, values);

		glDisable(GL_SCISSOR_TEST);
		glBindFramebuffer(GL_FRAMEBUFFER_, 0);
		glViewport(0, 0, static_cast<GLsizei>(output.x),
			static_cast<GLsizei>(output.y));

		// A CRT WITH EVERY TERM OFF DRAWS IDENTITY IN ITS PLACE. The views
		// have already drawn into the scene, so the pass cannot be skipped,
		// and resampling through the CRT's arithmetic is not exact on every
		// device (docs/effects.md#7).
		GLuint material_program = this->post_program;
		GLint frame_uniform = this->post_frame_uniform;
		if (this->materials.has_selection())
		{
			material_program = this->material_programs[static_cast<std::size_t>(
				this->materials.selected().index())].program;
		}
		else if (effective_post_effect(effect, values) == PostEffect::crt)
		{
			material_program = this->post_crt_program;
			frame_uniform = this->post_crt_frame_uniform;
		}

		glUseProgram(material_program);
		if (this->materials.has_selection())
		{
			const MaterialProgram& material = this->material_programs[
				static_cast<std::size_t>(this->materials.selected().index())];
			const GLfloat* frame = reinterpret_cast<const GLfloat*>(&constants);
			for (std::size_t i = 0; i < material.frame_uniforms.size(); ++i)
			{
				if (material.frame_uniforms[i] >= 0)
				{
					glUniform4fv(material.frame_uniforms[i], 1, frame + i * 4);
				}
			}
		}
		else
		{
			glUniform4fv(frame_uniform, post_frame_vectors,
				reinterpret_cast<const GLfloat*>(&constants));
		}

		glActiveTexture(GL_TEXTURE0_ + 1);
		glBindTexture(GL_TEXTURE_2D, this->scene_texture);
		glBindSampler(1, this->linear_sampler);
		glActiveTexture(GL_TEXTURE0_);
		glBindTexture(GL_TEXTURE_2D, this->scene_texture);
		glBindSampler(0, this->point_sampler);

		// A FULL-SCREEN PASS REPLACES; only draw lists blend
		// (docs/effects.md#5).
		glDisable(GL_BLEND);
		glBindVertexArray(this->post_vertex_array);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		glEnable(GL_BLEND);

		// UNBOUND BEFORE THE SCENE'S FRAMEBUFFER IS BOUND AGAIN: a texture
		// sampled while it is the bound attachment is a feedback loop, which
		// WebGL2 refuses at the draw.
		glActiveTexture(GL_TEXTURE0_ + 1);
		glBindTexture(GL_TEXTURE_2D, 0);
		glBindSampler(1, 0);
		glActiveTexture(GL_TEXTURE0_);
		glBindTexture(GL_TEXTURE_2D, 0);

		glUseProgram(this->program);
		glBindVertexArray(this->vertex_array);
		glBindBuffer(GL_ARRAY_BUFFER_, this->vertex_buffer);
	}

	void Renderer::Impl::restore_device()
	{
		this->texture_limit.reset();
		// EVERY NAME THE OLD CONTEXT HELD IS FORGOTTEN, NOT DELETED. Its
		// objects went with it, and a delete of one on the restored context is
		// an error the browser reports - so the names are dropped, and
		// create_gl_resources makes new ones. The views are reset because a
		// run names a texture, and begin_frame, which is the only caller,
		// resets them again after.
		this->program = 0;
		this->transform_uniform = -1;
		this->vertex_array = 0;
		this->vertex_buffer = 0;
		this->index_buffer = 0;
		this->point_sampler = 0;
		this->linear_sampler = 0;
		this->post_program = 0;
		this->post_frame_uniform = -1;
		this->post_crt_program = 0;
		this->post_crt_frame_uniform = -1;
		this->material_programs.clear();
		this->post_vertex_array = 0;
		this->scene_texture = 0;
		this->scene_framebuffer = 0;
		this->scene_size = Vector2I();
		for (std::unique_ptr<DrawList::View>& view : this->views)
		{
			view->reset();
		}

		// THE RENDERER'S OWN HALF FIRST, AND THE SHELL TOLD ONLY ONCE IT
		// HOLDS. A browser can take the context away again while it is being
		// rebuilt, and then every call here quietly does nothing and the
		// shader checks fail. A rebuild that failed that way is not an error:
		// the lost callback has fired again, or is about to, and the next
		// restore starts this over - so the shell is told nothing yet and
		// keeps the textures it has, which draw nothing until then. One that
		// failed on a context that is still there is a real failure, and is
		// thrown.
		std::optional<std::uint32_t> restored_limit;
		try
		{
			this->create_gl_resources();
			describe_device(*this);
			restored_limit = selected_texture_limit();
		}
		catch (const std::exception&)
		{
			if (this->context_lost())
			{
				return;
			}
			throw;
		}
		if (this->context_lost())
		{
			return;
		}
		// Then the shell, both calls, in the order d3d11, d3d12 and vulkan
		// make them - release what the device held, then load it again - so
		// a client written against any of them hears the same two here.
		if (this->notify != nullptr)
		{
			this->notify->on_device_lost();
		}

		this->texture_limit = restored_limit;
		if (this->notify != nullptr)
		{
			this->notify->on_device_restored();
		}

		// And the host page last, once there is something to show it.
		this->tell_host_restored();
	}

	void Renderer::Impl::replay(const DrawList::View& view, int target_height,
		bool top_row_first)
	{
		if (view.runs.empty())
		{
			return;
		}

		glBufferData(GL_ARRAY_BUFFER_,
			static_cast<GLsizeiptr>(view.vertices.size() *
				sizeof(SpriteVertex)),
			view.vertices.data(), GL_STREAM_DRAW_);

		for (const DrawList::View::Run& run : view.runs)
		{
			// ONE RECTANGLE, AND BOTH OF THE NEXT TWO CALLS READ IT. GL 3.3
			// core has no float glViewport, so the pixels have to be whole
			// here whatever the seam holds - but which whole pixels is the
			// engine's answer (viewport.h), not this file's, and the
			// projection below must divide by the same numbers the rasteriser
			// was given. Truncating for glViewport and dividing by the
			// un-truncated float would scale every sprite in a fractional pane by
			// the ratio between the two.
			const RectangleI pixels = run.viewport.pixel_rect();
			if (pixels.width <= 0 || pixels.height <= 0)
			{
				continue;
			}
			if (run.clip_rect.has_value())
			{
				const RectangleI clipped =
					intersect_clip_rect(pixels, run.clip_rect);
				if (clipped.width <= 0 || clipped.height <= 0)
				{
					continue;
				}
				glEnable(GL_SCISSOR_TEST);
				const int scissor_y = top_row_first
					? clipped.y
					: target_height - (clipped.y + clipped.height);
				glScissor(static_cast<GLint>(clipped.x),
					static_cast<GLint>(scissor_y),
					static_cast<GLsizei>(clipped.width),
					static_cast<GLsizei>(clipped.height));
			}
			else
			{
				glDisable(GL_SCISSOR_TEST);
			}

			// Game-owned render targets render top-row-first (docs/effects.md#4.4)
			// so row 0 lands at texture v=0 and draw_sprite samples them right-side
			// up with the shared sprite geometry. Default framebuffer 0 and the
			// post scene target render bottom-row-first as GL expects.
			const int viewport_y = top_row_first
				? pixels.y
				: target_height - (pixels.y + pixels.height);
			glViewport(static_cast<GLint>(pixels.x),
				static_cast<GLint>(viewport_y),
				static_cast<GLsizei>(pixels.width),
				static_cast<GLsizei>(pixels.height));

			PixelsToClip transform = pixels_to_clip(
				static_cast<float>(pixels.width),
				static_cast<float>(pixels.height));
			if (top_row_first)
			{
				transform.y_scale = -transform.y_scale;
				transform.y_offset = -transform.y_offset;
			}
			glUniform4f(this->transform_uniform, transform.x_scale,
				transform.y_scale, transform.x_offset, transform.y_offset);

			glBindTexture(GL_TEXTURE_2D, run.texture);
			glBindSampler(0, this->sampler(run.filter));

			point_attributes(static_cast<std::size_t>(run.first_vertex));
			if (run.topology == RunTopology::quads)
			{
				const int sprites = run.vertex_count / vertices_per_sprite;
				glDrawElements(GL_TRIANGLES,
					static_cast<GLsizei>(sprites * indices_per_sprite),
					GL_UNSIGNED_SHORT, nullptr);
			}
			else
			{
				glDrawArrays(GL_TRIANGLES, 0,
					static_cast<GLsizei>(run.vertex_count));
			}
		}
		glDisable(GL_SCISSOR_TEST);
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
		this->impl_->texture_limit.reset();

		this->impl_->reported_width = width;
		this->impl_->reported_height = height;
		this->impl_->create_context(native_window);

		try
		{
			this->impl_->views.clear();
			this->impl_->views.reserve(static_cast<std::size_t>(view_capacity));
			for (int i = 0; i < view_capacity; i++)
			{
				this->impl_->views.push_back(std::make_unique<DrawList::View>());
				this->impl_->views.back()->owner = this->impl_.get();
				this->impl_->views.back()->reset();
			}

			this->impl_->create_gl_resources();
			describe_device(*this->impl_);
			this->impl_->texture_limit = selected_texture_limit();
		}
		catch (...)
		{
			this->impl_->release_gl_resources();
			this->impl_->views.clear();
			this->impl_->device_info = {};
			this->impl_->texture_limit.reset();
			this->impl_->destroy_context();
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
		return this->impl_->context_ready()
			? this->impl_->texture_limit : std::nullopt;
	}

	void Renderer::set_vsync(bool vsync)
	{
		this->impl_->swap_interval_stale = this->impl_->context != nullptr &&
			(this->impl_->swap_interval_stale || this->impl_->vsync != vsync);
		this->impl_->vsync = vsync;
	}

	bool Renderer::vsync() const
	{
		return this->impl_->vsync;
	}

	bool Renderer::window_size_changed(int width, int height)
	{
		// BEFORE THERE IS A DEVICE THERE IS NOTHING TO REBUILD, and the seam
		// says the answer is false (renderer.h). Reached by a shell that gets a
		// WM_SIZE between creating its window and creating its device, which is
		// an ordering Win32 allows and nothing here forbids -
		// tests/render/renderer_seam_tests.cpp holds all five backends to it.
		if (this->impl_->context == nullptr)
		{
			return false;
		}

		if (width == this->impl_->reported_width &&
			height == this->impl_->reported_height)
		{
			return false;
		}

		// NOTHING IS REBUILT, WHICH IS THE WHOLE DIFFERENCE. A swap chain has
		// buffers of a fixed size and a resize destroys and remakes them; a
		// default framebuffer follows its window or its canvas on its own.
		// The answer is still "yes, re-run the layout", because that is what
		// the shell asked.
		//
		// SO THE ONLY THING THIS WRITES IS THE ANSWER TO ITS OWN NEXT CALL.
		// Nothing that places a pixel reads these two, and they are compared
		// against the shell's number rather than the window's on purpose: the
		// shell suppresses every WM_SIZE for the duration of a drag and then
		// forwards GetClientRect on WM_EXITSIZEMOVE, so a backend that answered
		// this against the live client rect would answer "nothing changed" to
		// the one message that ends a resize, where the other three answer true
		// (the null backend has no client rect to disagree with). Two backends
		// disagreeing about the shell's signal is the same class of bug as two
		// disagreeing about a pixel.
		this->impl_->reported_width = width;
		this->impl_->reported_height = height;

		// AND THE FRAME IN PROGRESS IS RESTARTED, WHICH THIS BACKEND DOES NOT
		// NEED AND DOES ANYWAY.
		//
		// renderer.h makes it a term of the seam that a resize arriving
		// mid-frame drops what every view has recorded and reopens them on the
		// buffer that now exists. On the two Direct3D backends that is a
		// correctness fix: their recordings name a render target the resize
		// destroys, and executing one afterwards is a crash or a refusal. Here
		// nothing is destroyed - a default framebuffer follows its window or
		// its canvas - so this backend could keep every vertex it has recorded
		// and replay it happily at the new size.
		//
		// It does not, because the difference would be observable. A caller
		// that draws, is resized under it, and submits would see its drawing
		// survive on this backend and vanish on the other four, from one call,
		// with nothing in the seam to say which to expect - and all four say so
		// in their own files, d3d12 and vulkan in the same capitals. The
		// paragraph above says
		// what that class of disagreement is worth: two backends disagreeing
		// about the shell's signal is the same class of bug as two disagreeing
		// about a pixel. So the cheaper answer is thrown away deliberately, and
		// what a client can rely on is the same sentence everywhere.
		//
		// The clear is here for the same reason: the other four hand back a
		// cleared buffer, and the region a widened window just exposed would
		// otherwise hold whatever was in it.
		this->impl_->clear_and_reset_views();

		return true;
	}

	void Renderer::set_device_notify(DeviceNotify* device_notify)
	{
		// Called from begin_frame when a lost WebGL2 context is back, and
		// never on Windows - see the class comment on Renderer::Impl.
		this->impl_->notify = device_notify;
	}

	void Renderer::set_resources(const RenderResources* resources)
	{
		this->impl_->resources = resources;
	}

	void Renderer::begin_frame()
	{
		// Cleared before any context-loss notification so restore_render_targets
		// inside on_device_restored sees an inactive frame.
		this->impl_->frame_begun = false;
		// FIRST, SO THE FRAME THAT FOLLOWS A RESTORE DRAWS WITH IT. The shell
		// hears both halves of the loss here and has reloaded what it holds
		// before anything this frame names a texture. The page hears of the
		// loss first, so that a loss and a restore that both fell between two
		// frames still reach it as two calls, in order.
		this->impl_->tell_host_lost();
		if (this->impl_->take_restored_context())
		{
			this->impl_->restore_device();
		}

		this->impl_->frame_submitted = false;

		this->impl_->clear_and_reset_views();

		this->impl_->view_count = 0;
		this->impl_->overlay_start = -1;
		this->impl_->frame_begun = true;
	}

	void Renderer::end_frame()
	{
		this->impl_->frame_begun = false;
		this->impl_->present();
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
		return DrawList(this->impl_->views[static_cast<std::size_t>(index)].get());
	}

	void Renderer::set_view_target(int index, TextureHandle target)
	{
		Impl& impl = *this->impl_;
		check_view_target_call(impl.frame_begun, impl.frame_submitted, index,
			impl.view_count,
			index >= 0 && index < impl.view_count &&
				impl.views[static_cast<std::size_t>(index)]->touched);

		DrawList::View& view = *impl.views[static_cast<std::size_t>(index)];
		if (!target.valid())
		{
			view.clip_rect.reset();
			view.target_handle = TextureHandle();
			view.target_texture = 0;
			view.target_framebuffer = 0;
			view.target_height = 0;
			const Vector2I drawable = impl.drawable_size();
			view.viewport = Viewport(0.0f, 0.0f,
				static_cast<float>(drawable.x),
				static_cast<float>(drawable.y));
			return;
		}
		if (impl.resources == nullptr)
		{
			throw std::logic_error(
				"Renderer::set_view_target - no RenderResources attached.");
		}
		const GlTexture* resolved = impl.resources->impl()->texture(target);
		if (!resolved->is_render_target())
		{
			throw std::invalid_argument(
				"Renderer::set_view_target - handle does not name a render target.");
		}
		view.clip_rect.reset();
		const Vector2I size = resolved->texel_size();
		view.target_handle = target;
		view.target_texture = resolved->name();
		view.target_framebuffer = resolved->framebuffer();
		view.target_height = size.y;
		view.viewport = Viewport(0.0f, 0.0f,
			static_cast<float>(size.x), static_cast<float>(size.y));
	}

	TextureHandle Renderer::view_target(int index) const
	{
		check_view_index(index, this->impl_->view_count,
			"Renderer::view_target");
		return this->impl_->views[static_cast<std::size_t>(index)]->target_handle;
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

		// INTO NOTHING, WHILE THE CONTEXT IS LOST: the frame was recorded and
		// is dropped here, which is what the browser would do with it anyway,
		// without a warning per call.
		if (!this->impl_->context_ready())
		{
			return;
		}

		glUseProgram(this->impl_->program);
		glBindVertexArray(this->impl_->vertex_array);
		glBindBuffer(GL_ARRAY_BUFFER_, this->impl_->vertex_buffer);
		glActiveTexture(GL_TEXTURE0_);

		// Once, for the whole frame. Asking the window per view would let two
		// panes of one picture be placed against two different heights if the
		// window changed size between them.
		Impl& impl = *this->impl_;
		const Vector2I drawable = impl.drawable_size();
		const int drawable_height = drawable.y;

		// The scene follows the drawable, in case it changed since the frame
		// started; a target remade here is black, and nothing has drawn into
		// the old one yet, because views replay only below.
		impl.update_scene_target(drawable);

		// WITH A CHAIN, THE POST PASS RUNS BETWEEN THE LAST PROCESSED VIEW AND
		// THE FIRST OVERLAY ONE - or after every view, with no overlay - and
		// runs even when no view was declared, so the frame presents the chain
		// over a black scene rather than whatever framebuffer 0 held. The
		// processed views draw into the scene exactly as they would into
		// framebuffer 0, against the same flip height.
		const bool chain = impl.scene_framebuffer != 0;
		const int post_at = impl.overlay_start >= 0
			? impl.overlay_start
			: impl.view_count;
		bool post_drawn = false;
		if (chain)
		{
			glBindFramebuffer(GL_FRAMEBUFFER_, impl.scene_framebuffer);
		}

		// In view order, which is the only ordering guarantee the seam makes -
		// and here it is the only ordering there is, because a view's recording
		// is a vector rather than a command list.
		std::vector<GLuint> cleared_fbos;
		for (int i = 0; i < impl.view_count; i++)
		{
			if (chain && !post_drawn && i == post_at)
			{
				impl.draw_post(drawable);
				post_drawn = true;
			}

			DrawList::View& view = *impl.views[static_cast<std::size_t>(i)];
			view.close_run();

			if (view.target_framebuffer != 0)
			{
				glBindTexture(GL_TEXTURE_2D, 0);
				glBindFramebuffer(GL_FRAMEBUFFER_, view.target_framebuffer);
				if (std::find(cleared_fbos.begin(), cleared_fbos.end(),
					view.target_framebuffer) == cleared_fbos.end())
				{
					glDisable(GL_SCISSOR_TEST);
					glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
					glClear(GL_COLOR_BUFFER_BIT);
					cleared_fbos.push_back(view.target_framebuffer);
				}
				impl.replay(view, view.target_height, true);
				glBindFramebuffer(GL_FRAMEBUFFER_,
					(chain && !post_drawn) ? impl.scene_framebuffer : 0);
			}
			else
			{
				impl.replay(view, drawable_height, false);
			}
		}

		if (chain && !post_drawn)
		{
			impl.draw_post(drawable);
		}
	}

	Vector2F Renderer::back_buffer_size() const
	{
		// The context's, not the shell's. The seam promises the size of the
		// buffer read_back_buffer copies out, and here that buffer is the
		// window's client area, or the canvas's drawing buffer, whatever anyone
		// last said about it.
		const Vector2I drawable = this->impl_->drawable_size();
		return { static_cast<float>(drawable.x),
			static_cast<float>(drawable.y) };
	}

	void Renderer::read_back_buffer(std::vector<unsigned char>& pixels)
	{
		// A LOST CONTEXT HAS NO FRAME TO GIVE. Its drawing buffer reports 0x0
		// while it is lost, so what came back without this would be an empty
		// frame of an empty size - which matches back_buffer_size, and which a
		// caller could not tell from a window really shrunk to nothing.
		// Vulkan throws for the same reason (T6).
		if (!this->impl_->context_ready())
		{
			throw std::runtime_error("Renderer::read_back_buffer: the WebGL2 "
				"context is lost, so there is no frame to read back. It can be "
				"read again once the browser restores the context.");
		}

		// Same source as back_buffer_size, which is what makes the seam's
		// "exactly width * height * 4 bytes" true. Sized from anything else,
		// a window that had shrunk would have glReadPixels reading rows that
		// are not in the framebuffer, which GL leaves undefined.
		const Vector2I drawable = this->impl_->drawable_size();
		const std::size_t width = static_cast<std::size_t>(drawable.x);
		const std::size_t height = static_cast<std::size_t>(drawable.y);
		pixels.resize(width * height * 4);

		// Framebuffer 0, which holds the post output when a chain is set, and
		// which GL_BACK names only while it is the bound read framebuffer.
		glBindFramebuffer(GL_READ_FRAMEBUFFER_, 0);
		glReadBuffer(GL_BACK);
		glPixelStorei(GL_PACK_ALIGNMENT, 1);

		std::vector<unsigned char> upside_down(pixels.size());
		glReadPixels(0, 0, static_cast<GLsizei>(width),
			static_cast<GLsizei>(height), GL_RGBA, GL_UNSIGNED_BYTE,
			upside_down.data());

		// FLIPPED, BECAUSE GL READS FROM THE BOTTOM. The seam promises the top
		// row first, and glReadPixels starts at the window's origin - which in
		// GL is the bottom left. No swizzle, though: the seam promises RGBA and
		// that is what was asked for, where the other three rasterisers' buffers
		// are all B8G8R8A8 and all three swap on the way out. This backend is the
		// only one that turns its rows over and the only one that does not swap.
		for (std::size_t y = 0; y < height; y++)
		{
			const unsigned char* source =
				upside_down.data() + (height - 1 - y) * width * 4;
			std::memcpy(pixels.data() + y * width * 4, source, width * 4);
		}
	}

	// Debug markers, and this backend has none.
	//
	// KHR_debug's glPushDebugGroup is the equivalent and is not wired up: it is
	// an extension, it is a debugging convenience rather than anything a frame
	// depends on, and a marker that does nothing is honest where a marker that
	// silently needs an extension is not. The seam's three calls exist because
	// ONE backend has PIX to talk to (T1) - d3d11, and it is the only one of the
	// five that forwards them. d3d12, vulkan and null discard them exactly as
	// this does, so the no-op is the ordinary case and not this backend's
	// exception. renderer.h says what a marker is entitled to assume.
	void Renderer::begin_marker(const wchar_t* name)
	{
		std::ignore = name;
	}

	void Renderer::end_marker()
	{

	}

	void Renderer::set_marker(const wchar_t* name)
	{
		std::ignore = name;
	}

	// --- the post stage (docs/effects.md#5) ------------------------------------

	void Renderer::set_post_effects(std::span<const PostEffect> effects)
	{
		check_post_chain(effects, this->impl_->frame_begun);

		this->impl_->post_effects.assign(effects.begin(), effects.end());
		this->impl_->materials.clear_selection();
		this->impl_->update_scene_target();
	}

	void Renderer::set_post_values(PostEffect effect, const PostValues& values)
	{
		check_post_values_for_builtin(this->impl_->materials.has_selection());
		check_post_values(this->impl_->post_effects, effect, values);
		this->impl_->post_values[static_cast<std::size_t>(effect)] = values;
	}

	MaterialHandle Renderer::add_material(const MaterialSource& source)
	{
		Impl& impl = *this->impl_;
		const MaterialHandle handle = impl.materials.add(source,
			MaterialKind::glsl, impl.context != nullptr, impl.frame_begun);
		Impl::MaterialProgram made;
		try
		{
			if (!impl.context_ready())
			{
				throw std::runtime_error("Renderer::add_material cannot compile "
					"a material while the OpenGL context is lost.");
			}
			made = create_material_program(impl.shader_prelude,
				impl.materials.source(static_cast<std::size_t>(handle.index())));
			impl.material_programs.push_back(made);
		}
		catch (...)
		{
			if (made.program != 0 && impl.context_ready())
			{
				glDeleteProgram(made.program);
			}
			impl.materials.remove_last();
			if (impl.context_ready())
			{
				glUseProgram(impl.program);
			}
			throw;
		}
		glUseProgram(impl.program);
		return handle;
	}

	void Renderer::set_post_material(MaterialHandle material)
	{
		std::vector<PostEffect> chain{ PostEffect::identity };
		this->impl_->materials.select(material, this->impl_->frame_begun);
		this->impl_->post_effects = std::move(chain);
		this->impl_->update_scene_target();
	}

	void Renderer::set_post_values(MaterialHandle material,
		const PostValues& values)
	{
		this->impl_->materials.set_values(material, values);
	}

	void Renderer::begin_overlay()
	{
		Impl& impl = *this->impl_;
		check_begin_overlay(impl.frame_begun, impl.overlay_start,
			impl.view_count, static_cast<int>(impl.views.size()));
		const int overlay = impl.view_count;

		// EVERY VIEW FROM THE OVERLAY UP STARTS EMPTY, as begin_frame left it.
		// A view drawn into earlier this frame and then dropped by a lowered
		// count still holds that recording; a view's target is decided at
		// submit here, so nothing else needs undoing. The same reset the
		// other backends make, so a client sees one behaviour.
		const Vector2I drawable = impl.drawable_size();
		for (std::size_t i = static_cast<std::size_t>(overlay);
			i < impl.views.size(); i++)
		{
			DrawList::View& view = *impl.views[i];
			view.reset();
			view.viewport = Viewport(0.0f, 0.0f,
				static_cast<float>(drawable.x),
				static_cast<float>(drawable.y));
		}

		impl.overlay_start = overlay;
		this->set_view_count(overlay + 1);
	}
}
