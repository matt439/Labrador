// The SDL3 OpenGL context: an OpenGL 3.3 core context on an SDL_Window,
// portable across Windows, Linux, and macOS.

#include "engine/render/gl/backend.h"

#include "engine/math/vector2i.h"
#include "engine/render/device_unavailable.h"
#include "engine/render/gl/gl_functions.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_video.h>

#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace labrador
{
#define LABRADOR_GL_DEFINE(result, name, parameters)                          \
	result (LABRADOR_GL_APIENTRY* name) parameters = nullptr;
	LABRADOR_GL_FUNCTIONS(LABRADOR_GL_DEFINE)
#undef LABRADOR_GL_DEFINE

	namespace
	{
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

		void load_context_functions(bool startup)
		{
#define LABRADOR_GL_LOAD(result, name, parameters)                            \
			name = reinterpret_cast<result (LABRADOR_GL_APIENTRY*) parameters>( \
				SDL_GL_GetProcAddress(#name));                                 \
			if (name == nullptr)                                               \
			{                                                                  \
				throw_context_requirement(std::string("This driver has no ") + \
					#name + ". The renderer needs an OpenGL 3.3 core context, " \
					"and the context it was given does not provide one of the " + \
					std::to_string(gl_function_count()) +                      \
					" entry points in gl_functions.h.", startup);              \
			}
			LABRADOR_GL_FUNCTIONS(LABRADOR_GL_LOAD)
#undef LABRADOR_GL_LOAD
		}

		std::optional<int> configure_sdl_swap_interval(int interval)
		{
			static_cast<void>(SDL_GL_SetSwapInterval(interval));
			int reported = interval;
			if (!SDL_GL_GetSwapInterval(&reported))
			{
				return std::nullopt;
			}
			return reported;
		}

		struct SdlContextToken final : GlContextToken
		{
			explicit SdlContextToken(SDL_GLContext ctx) : gl_context(ctx) {}

			bool is_current() const noexcept override
			{
				return this->gl_context != nullptr &&
					SDL_GL_GetCurrentContext() == this->gl_context;
			}

			SDL_GLContext gl_context = nullptr;
		};

		void verify_sdl_gl_attributes()
		{
			int red = 0;
			int green = 0;
			int blue = 0;
			int alpha = 0;
			int double_buffer = 0;
			int major = 0;
			int minor = 0;
			int profile = 0;
			const bool ok =
				SDL_GL_GetAttribute(SDL_GL_RED_SIZE, &red) &&
				SDL_GL_GetAttribute(SDL_GL_GREEN_SIZE, &green) &&
				SDL_GL_GetAttribute(SDL_GL_BLUE_SIZE, &blue) &&
				SDL_GL_GetAttribute(SDL_GL_ALPHA_SIZE, &alpha) &&
				SDL_GL_GetAttribute(SDL_GL_DOUBLEBUFFER, &double_buffer) &&
				SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &major) &&
				SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &minor) &&
				SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &profile);
			const bool version_ok = major > 3 || (major == 3 && minor >= 3);
			const bool profile_ok =
				(profile & SDL_GL_CONTEXT_PROFILE_CORE) != 0;
			if (!ok || red < 8 || green < 8 || blue < 8 || alpha < 8 ||
				double_buffer < 1 || !version_ok || !profile_ok)
			{
				throw RenderDeviceUnavailable(
					"The SDL OpenGL context does not meet RGBA8 double-buffered "
					"3.3 core requirements (got RGBA " +
					std::to_string(red) + "/" + std::to_string(green) + "/" +
					std::to_string(blue) + "/" + std::to_string(alpha) +
					", double_buffer=" + std::to_string(double_buffer) +
					", version=" + std::to_string(major) + "." +
					std::to_string(minor) +
					", profile=" + std::to_string(profile) + ").");
			}
		}
	}

	void load_gl_functions()
	{
		load_context_functions(false);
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

	struct Renderer::Impl::Context
	{
		Context() = default;
		~Context()
		{
			if (this->token)
			{
				this->token->alive = false;
			}
			if (this->gl_context != nullptr)
			{
				static_cast<void>(SDL_GL_DestroyContext(this->gl_context));
				this->gl_context = nullptr;
			}
		}

		Context(const Context&) = delete;
		Context& operator=(const Context&) = delete;

		SDL_Window* window = nullptr;
		SDL_GLContext gl_context = nullptr;
		std::shared_ptr<SdlContextToken> token;
	};

	Renderer::Impl::Impl() = default;
	Renderer::Impl::~Impl()
	{
		this->release_gl_resources();
	}

	std::shared_ptr<GlContextToken> Renderer::Impl::current_context_token() const
	{
		return this->context ? this->context->token : nullptr;
	}

	void Renderer::Impl::destroy_context()
	{
		this->context.reset();
	}

	Vector2I Renderer::Impl::drawable_size() const
	{
		if (this->context == nullptr || this->context->window == nullptr)
		{
			return { 0, 0 };
		}
		int width = 0;
		int height = 0;
		if (!SDL_GetWindowSizeInPixels(this->context->window, &width, &height))
		{
			return { 0, 0 };
		}
		return { width, height };
	}

	void Renderer::Impl::present()
	{
		if (this->swap_interval_stale)
		{
			this->swap_interval_stale = false;
			this->device_info.requested_swap_interval = this->vsync ? 1 : 0;
			this->device_info.reported_swap_interval =
				configure_sdl_swap_interval(
					*this->device_info.requested_swap_interval);
		}
		static_cast<void>(SDL_GL_SwapWindow(this->context->window));
	}

	bool Renderer::Impl::context_lost() const
	{
		return false;
	}

	bool Renderer::Impl::context_ready() const
	{
		return this->context != nullptr;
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

	void Renderer::Impl::create_context(void* native_window)
	{
		std::unique_ptr<Context> made = std::make_unique<Context>();
		made->window = static_cast<SDL_Window*>(native_window);
		if (made->window == nullptr)
		{
			throw std::invalid_argument(
				"Renderer::create_device requires a valid SDL window for its OpenGL context.");
		}
		if ((SDL_GetWindowFlags(made->window) & SDL_WINDOW_OPENGL) == 0u)
		{
			throw std::invalid_argument(
				"Renderer::create_device requires an SDL window created with SDL_WINDOW_OPENGL.");
		}

		made->gl_context = SDL_GL_CreateContext(made->window);
		if (made->gl_context == nullptr)
		{
			throw RenderDeviceUnavailable(
				std::string("This driver refused an OpenGL 3.3 core context: ") +
				SDL_GetError());
		}

		if (!SDL_GL_MakeCurrent(made->window, made->gl_context))
		{
			throw std::runtime_error(
				std::string("The OpenGL 3.3 core context could not be made current: ") +
				SDL_GetError());
		}

		verify_sdl_gl_attributes();
		load_context_functions(true);
		made->token = std::make_shared<SdlContextToken>(made->gl_context);

		this->software_context = false;
		this->device_info.present_mode = "sdl_gl_swap_interval";
		this->device_info.requested_swap_interval = this->vsync ? 1 : 0;
		this->swap_interval_stale = false;
		this->device_info.reported_swap_interval =
			configure_sdl_swap_interval(
				*this->device_info.requested_swap_interval);
		this->block_compression =
			has_gl_extension("GL_EXT_texture_compression_s3tc");
		this->shader_prelude = desktop_shader_prelude;

		this->context = std::move(made);
	}
}
