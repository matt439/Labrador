#include "tests/render/test_window.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_video.h>

#include <stdexcept>
#include <string>

namespace render_tests
{
	struct TestWindow::Impl
	{
		bool video_initialized = false;
		SDL_Window* window = nullptr;

		~Impl()
		{
			if (this->window != nullptr)
			{
				SDL_DestroyWindow(this->window);
				this->window = nullptr;
			}
			if (this->video_initialized)
			{
				SDL_QuitSubSystem(SDL_INIT_VIDEO);
				this->video_initialized = false;
			}
		}
	};

	TestWindow::TestWindow(int width, int height)
		: impl_(std::make_unique<Impl>())
	{
		this->impl_->video_initialized = SDL_InitSubSystem(SDL_INIT_VIDEO);
		if (!this->impl_->video_initialized)
		{
			throw std::runtime_error(
				std::string("The render tests' SDL video subsystem failed: ") +
				SDL_GetError());
		}

		SDL_WindowFlags flags = SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE;
#if defined(LABRADOR_RENDER_GL)
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,
			SDL_GL_CONTEXT_PROFILE_CORE);
#if defined(__APPLE__)
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS,
			SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#endif
		SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
		flags |= SDL_WINDOW_OPENGL;
#elif defined(LABRADOR_RENDER_VULKAN)
		flags |= SDL_WINDOW_VULKAN;
#endif

		this->impl_->window = SDL_CreateWindow("render tests", width, height, flags);
		if (this->impl_->window == nullptr)
		{
			throw std::runtime_error(
				std::string("The render tests' hidden SDL window would not open: ") +
				SDL_GetError());
		}
	}

	TestWindow::~TestWindow() = default;

	void* TestWindow::handle() const
	{
		return this->impl_->window;
	}

	bool TestWindow::resize(int width, int height)
	{
		if (this->impl_->window == nullptr ||
			!SDL_SetWindowSize(this->impl_->window, width, height))
		{
			return false;
		}
		static_cast<void>(SDL_SyncWindow(this->impl_->window));
		SDL_PumpEvents();
#if defined(LABRADOR_RENDER_GL)
		if (SDL_GL_GetCurrentContext() != nullptr)
		{
			static_cast<void>(SDL_GL_SwapWindow(this->impl_->window));
		}
#endif
		return true;
	}
}
