#pragma once

#include <emscripten/emscripten.h>

#include <cstdio>
#include <string>
#include <string_view>

EM_JS_DEPS(sample_web_main, "$UTF8ToString");

EM_JS(void, labrador_sample_tell_page_error, (const char* message), {
	if (typeof Module.onError === "function") {
		Module.onError(UTF8ToString(message));
	}
});

namespace samples
{
	// Reports a sample startup/runtime failure to the browser console and to
	// Module.onError if the host page registered one.
	inline void report_web_error(const char* prefix, std::string_view message)
	{
		const std::string owned(message);
		std::fprintf(stderr, "%s: %s\n", prefix, owned.c_str());
		labrador_sample_tell_page_error(owned.c_str());
	}
}
