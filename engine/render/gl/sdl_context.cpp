// The SDL3 OpenGL context: an OpenGL 3.3 core context on an SDL_Window,
// portable across Windows, Linux, and macOS.

#include "engine/render/gl/backend.h"

#include "engine/math/vector2i.h"
#include "engine/render/device_unavailable.h"
#include "engine/render/gl/desktop_gl.h"
#include "engine/render/gl/gl_functions.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_video.h>

#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace labrador
{
	namespace
	{
		void* sdl_proc_address(const char* name)
		{
			return reinterpret_cast<void*>(SDL_GL_GetProcAddress(name));
		}

		std::optional<int> configure_sdl_swap_interval(int interval)
		{
			if (!SDL_GL_SetSwapInterval(interval))
			{
				return std::nullopt;
			}
			int reported = interval;
			if (!SDL_GL_GetSwapInterval(&reported))
			{
				return std::nullopt;
			}
			return reported;
		}

		struct SdlContextToken final : GlContextToken
		{
			explicit SdlContextToken(SDL_GLContext context) : gl_context(context) {}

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
		if (this->context == nullptr)
		{
			return;
		}
		if (this->swap_interval_stale)
		{
			const int requested = this->vsync ? 1 : 0;
			const std::optional<int> reported =
				configure_sdl_swap_interval(requested);
			this->device_info.requested_swap_interval = requested;
			this->device_info.reported_swap_interval = reported;
			this->swap_interval_stale = false;
		}
		static_cast<void>(SDL_GL_SwapWindow(this->context->window));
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
		load_desktop_gl_functions(&sdl_proc_address, true);
		made->token = std::make_shared<SdlContextToken>(made->gl_context);

		const int requested_interval = this->vsync ? 1 : 0;
		const std::optional<int> reported_interval =
			configure_sdl_swap_interval(requested_interval);
		const bool s3tc = has_gl_extension("GL_EXT_texture_compression_s3tc");
		std::string present_mode("sdl_gl_swap_interval");

		this->software_context = false;
		this->device_info.present_mode = std::move(present_mode);
		this->device_info.requested_swap_interval = requested_interval;
		this->device_info.reported_swap_interval = reported_interval;
		this->swap_interval_stale = false;
		this->block_compression = s3tc;
		this->shader_prelude = desktop_shader_prelude;

		this->context = std::move(made);
	}
}
