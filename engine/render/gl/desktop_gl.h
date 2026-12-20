#pragma once

#include <string>

namespace labrador
{
	// Function-pointer lookup supplied by each desktop OpenGL context backend.
	using GlProcLoader = void* (*)(const char* name);

	// The desktop OpenGL shader version line shared by SDL3 and WGL contexts.
	extern const char* const desktop_shader_prelude;

	// Throws RenderDeviceUnavailable during startup, or std::runtime_error later.
	[[noreturn]] void throw_context_requirement(const std::string& message,
		bool startup);

	// Loads every entry point in gl_functions.h through `loader`.
	void load_desktop_gl_functions(GlProcLoader loader, bool startup);
}
