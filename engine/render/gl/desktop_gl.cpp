#include "engine/render/gl/desktop_gl.h"

#include "engine/render/device_unavailable.h"
#include "engine/render/gl/backend.h"
#include "engine/render/gl/gl_functions.h"

#include <cstring>
#include <stdexcept>
#include <string>

namespace labrador
{
#define LABRADOR_GL_DEFINE(result, name, parameters)                          \
	result (LABRADOR_GL_APIENTRY* name) parameters = nullptr;
	LABRADOR_GL_FUNCTIONS(LABRADOR_GL_DEFINE)
#undef LABRADOR_GL_DEFINE

	void (LABRADOR_GL_APIENTRY* glPushDebugGroup_opt)(GLenum source,
		GLuint id, GLsizei length, const GLchar* message) = nullptr;
	void (LABRADOR_GL_APIENTRY* glPopDebugGroup_opt)(void) = nullptr;
	void (LABRADOR_GL_APIENTRY* glDebugMessageInsert_opt)(GLenum source,
		GLenum type, GLuint id, GLenum severity, GLsizei length,
		const GLchar* buf) = nullptr;

	const char* const desktop_shader_prelude = "#version 330 core\n";

	[[noreturn]] void throw_context_requirement(const std::string& message,
		bool startup)
	{
		if (startup)
		{
			throw RenderDeviceUnavailable(message);
		}
		throw std::runtime_error(message);
	}

	void load_desktop_gl_functions(GlProcLoader loader, bool startup)
	{
#define LABRADOR_GL_LOAD(result, name, parameters)                            \
		name = reinterpret_cast<result (LABRADOR_GL_APIENTRY*) parameters>(   \
			loader(#name));                                                   \
		if (name == nullptr)                                                  \
		{                                                                     \
			throw_context_requirement(std::string("This driver has no ") +    \
				#name + ". The renderer needs an OpenGL 3.3 core context, "   \
				"and the context it was given does not provide one of the " + \
				std::to_string(gl_function_count()) +                         \
				" entry points in gl_functions.h.", startup);                 \
		}
		LABRADOR_GL_FUNCTIONS(LABRADOR_GL_LOAD)
#undef LABRADOR_GL_LOAD

		glPushDebugGroup_opt = nullptr;
		glPopDebugGroup_opt = nullptr;
		glDebugMessageInsert_opt = nullptr;
		if (has_gl_extension("GL_KHR_debug"))
		{
			glPushDebugGroup_opt = reinterpret_cast<
				void (LABRADOR_GL_APIENTRY*)(GLenum, GLuint, GLsizei,
					const GLchar*)>(loader("glPushDebugGroup"));
			glPopDebugGroup_opt = reinterpret_cast<
				void (LABRADOR_GL_APIENTRY*)(void)>(
					loader("glPopDebugGroup"));
			glDebugMessageInsert_opt = reinterpret_cast<
				void (LABRADOR_GL_APIENTRY*)(GLenum, GLenum, GLuint, GLenum,
					GLsizei, const GLchar*)>(loader("glDebugMessageInsert"));
		}
	}

	bool has_gl_extension(const char* extension)
	{
		GLint count = 0;
		glGetIntegerv(GL_NUM_EXTENSIONS_, &count);

		for (GLint i = 0; i < count; ++i)
		{
			const GLubyte* name =
				glGetStringi(GL_EXTENSIONS, static_cast<GLuint>(i));
			if (name != nullptr &&
				std::strcmp(reinterpret_cast<const char*>(name),
					extension) == 0)
			{
				return true;
			}
		}
		return false;
	}

	// Desktop OpenGL contexts are not lost and restored the way WebGL2 ones are,
	// so these hooks share constant answers across SDL3 and WGL.
	bool Renderer::Impl::context_lost() const
	{
		return false;
	}

	bool Renderer::Impl::context_ready() const
	{
		return this->context != nullptr;
	}

	void Renderer::Impl::mark_context_unready()
	{
	}

	bool Renderer::Impl::take_restored_context()
	{
		return false;
	}

	void Renderer::Impl::tell_host_lost()
	{
	}

	void Renderer::Impl::tell_host_restored()
	{
	}

	std::string Renderer::Impl::device_string(GLenum name) const
	{
		const GLubyte* value = glGetString(name);
		return value == nullptr
			? std::string()
			: std::string(reinterpret_cast<const char*>(value));
	}
}
