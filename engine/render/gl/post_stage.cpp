#include "engine/render/gl/post_stage.h"

#include "engine/render/gl/post_shader.h"
#include "engine/render/renderer_checks.h"

#include <cstddef>
#include <exception>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace labrador
{
	namespace
	{
		const GLsizei post_frame_vectors = 11;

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
			GLsizei written = 0;
			get_log(object, length, &written, log.data());
			if (written <= 0)
			{
				return "(the driver offered no message)";
			}
			log.resize(static_cast<std::size_t>(written));
			while (!log.empty() && log.back() == '\0')
			{
				log.pop_back();
			}
			if (log.empty())
			{
				return "(the driver offered no message)";
			}
			return log;
		}

		GLuint link_post_program(GLuint vertex, GLuint pixel, const char* what)
		{
			GLuint program = glCreateProgram();
			glAttachShader(program, vertex);
			glAttachShader(program, pixel);
			link_gl_program(program, what);

			glUseProgram(program);
			glUniform1i(glGetUniformLocation(program, "input_0_point"), 0);
			glUniform1i(glGetUniformLocation(program, "input_0_linear"), 1);
			return program;
		}

		Renderer::Impl::MaterialProgram create_gl_material_program(
			const char* prelude, const MaterialSource& source)
		{
			const std::string name(source.name);
			const GlShaderOwner vertex(compile_gl_shader(GL_VERTEX_SHADER_,
				{ prelude, post_vertex_shader }, "post vertex"));
			const GlShaderOwner pixel(compile_gl_shader(GL_FRAGMENT_SHADER_,
				{ prelude, reinterpret_cast<const char*>(source.bytes.data()) },
				name.c_str()));
			Renderer::Impl::MaterialProgram result;
			result.program = link_post_program(vertex.name, pixel.name,
				name.c_str());
			// A driver may shorten an active array or remove it entirely. Each
			// element is queried separately so uploading a small material's frame
			// never overruns the linked uniform's active size.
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

	GLuint compile_gl_shader(GLenum stage,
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

	void link_gl_program(GLuint& program, const char* what)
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

	void Renderer::Impl::create_post_programs()
	{
		// The post stage's programs, one a material, made whether or not a
		// chain is set, so set_post_effects is never the first thing to
		// compile a shader.
		const GlShaderOwner post_vertex(compile_gl_shader(GL_VERTEX_SHADER_,
			{ this->shader_prelude, post_vertex_shader }, "post vertex"));
		const GlShaderOwner post_identity_pixel(compile_gl_shader(
			GL_FRAGMENT_SHADER_, { this->shader_prelude,
				post_frame_pixel_shader, post_identity_material },
			"identity post fragment"));
		const GlShaderOwner post_crt_pixel(compile_gl_shader(
			GL_FRAGMENT_SHADER_, { this->shader_prelude,
				post_frame_pixel_shader, post_crt_material },
			"CRT post fragment"));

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
				made_materials.push_back(create_gl_material_program(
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
		// gl_VertexID alone, and a core profile draws nothing with none bound.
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

		const float clear_rgba[4] = {
			this->clear_colour.r,
			this->clear_colour.g,
			this->clear_colour.b,
			this->clear_colour.a
		};
		try
		{
			const GlOffscreenTarget target = create_gl_offscreen_target(
				size.x, size.y, clear_rgba,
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
		const std::shared_ptr<GlContextToken> token =
			this->current_context_token();
		const bool can_delete = this->context_ready() && token && token->alive &&
			token->is_current();
		if (can_delete)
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

	void Renderer::Impl::release_post_resources(bool context_ready)
	{
		if (context_ready)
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
			if (this->post_vertex_array != 0)
			{
				glDeleteVertexArrays(1, &this->post_vertex_array);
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
		this->post_vertex_array = 0;
	}

	void Renderer::Impl::draw_post(Vector2I output)
	{
		const float output_width = static_cast<float>(output.x);
		const float output_height = static_cast<float>(output.y);
		const float scene_width = static_cast<float>(this->scene_size.x);
		const float scene_height = static_cast<float>(this->scene_size.y);

		const PostEffect effect = this->post_effects.front();
		const PostValues& values =
			this->materials.has_selection() ? this->materials.values() :
			this->post_values[static_cast<std::size_t>(effect)];
		// The scene is bottom row first, so input_uv turns v over.
		const PostFrameConstants constants = pack_post_frame_constants(
			output_width, output_height, scene_width, scene_height,
			true, values);

		glDisable(GL_SCISSOR_TEST);
		glBindFramebuffer(GL_FRAMEBUFFER_, 0);
		glViewport(0, 0, static_cast<GLsizei>(output.x),
			static_cast<GLsizei>(output.y));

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

		glDisable(GL_BLEND);
		glBindVertexArray(this->post_vertex_array);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		glEnable(GL_BLEND);

		// Unbound before the scene's framebuffer is bound again.
		glActiveTexture(GL_TEXTURE0_ + 1);
		glBindTexture(GL_TEXTURE_2D, 0);
		glBindSampler(1, 0);
		glActiveTexture(GL_TEXTURE0_);
		glBindTexture(GL_TEXTURE_2D, 0);

		glUseProgram(this->program);
		glBindVertexArray(this->vertex_array);
		glBindBuffer(GL_ARRAY_BUFFER_, this->vertex_buffer);
	}

	// --- the post stage (docs/effects.md#5) ------------------------------------

	void Renderer::set_post_effects(std::span<const PostEffect> effects)
	{
		check_post_chain(effects, this->impl_->frame_begun);

		const std::vector<PostEffect> previous = this->impl_->post_effects;
		this->impl_->post_effects.assign(effects.begin(), effects.end());
		try
		{
			this->impl_->update_scene_target();
		}
		catch (...)
		{
			this->impl_->post_effects = previous;
			throw;
		}
		this->impl_->materials.clear_selection();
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
			made = create_gl_material_program(impl.shader_prelude,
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
		this->impl_->materials.check_select(material,
			this->impl_->frame_begun);
		std::vector<PostEffect> chain{ PostEffect::identity };
		const std::vector<PostEffect> previous = this->impl_->post_effects;
		if (previous.empty())
		{
			this->impl_->post_effects = chain;
			try
			{
				this->impl_->update_scene_target();
			}
			catch (...)
			{
				this->impl_->post_effects = previous;
				throw;
			}
		}
		this->impl_->materials.select(material, this->impl_->frame_begun);
		this->impl_->post_effects = std::move(chain);
	}

	void Renderer::set_post_values(MaterialHandle material,
		const PostValues& values)
	{
		this->impl_->materials.set_values(material, values);
	}
}
