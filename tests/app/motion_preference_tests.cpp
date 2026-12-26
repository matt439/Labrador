#include <doctest/doctest.h>

#include "engine/app/motion_preference.h"
#if defined(_WIN32) && !defined(LABRADOR_WINDOW_SDL3)
#include "engine/app/win32/motion_preference.h"

namespace
{
	BOOL animation_enabled = TRUE;
	BOOL query_succeeded = TRUE;
	int queries = 0;

	BOOL WINAPI system_parameters(UINT action, UINT parameter, PVOID output, UINT flags)
	{
		CHECK(action == SPI_GETCLIENTAREAANIMATION);
		CHECK(parameter == 0);
		CHECK(flags == 0);
		REQUIRE(output != nullptr);
		*static_cast<BOOL*>(output) = animation_enabled;
		++queries;
		return query_succeeded;
	}
}

TEST_CASE("reduced motion samples the client-area animation setting afresh")
{
	query_succeeded = TRUE;
	queries = 0;
	animation_enabled = TRUE;
	CHECK_FALSE(labrador::query_reduced_motion(system_parameters));
	animation_enabled = FALSE;
	CHECK(labrador::query_reduced_motion(system_parameters));
	animation_enabled = 2;
	CHECK_FALSE(labrador::query_reduced_motion(system_parameters));
	CHECK(queries == 3);
}

TEST_CASE("an unavailable animation setting does not ask for reduced motion")
{
	query_succeeded = FALSE;
	animation_enabled = FALSE;
	CHECK_FALSE(labrador::query_reduced_motion(system_parameters));
	animation_enabled = TRUE;
	CHECK_FALSE(labrador::query_reduced_motion(system_parameters));
	CHECK_FALSE(labrador::query_reduced_motion(nullptr));
}
#elif defined(_WIN32)
#include <Windows.h>
#endif

#if defined(_WIN32)
TEST_CASE("the public reduced-motion query reads the native setting without a window")
{
	BOOL enabled = TRUE;
	const BOOL succeeded = SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0);
	CHECK(labrador::prefers_reduced_motion() == (succeeded != FALSE && enabled == FALSE));
}
#elif defined(__EMSCRIPTEN__)
TEST_CASE("a host without matchMedia has no reduced-motion request")
{
	CHECK_FALSE(labrador::prefers_reduced_motion());
}
#else
#include <cstdlib>
#include <string>

TEST_CASE("non-Windows SDL3 reduced-motion query parses GTK_ENABLE_ANIMATIONS")
{
	const char* previous = std::getenv("GTK_ENABLE_ANIMATIONS");
	const bool had_previous = previous != nullptr;
	const std::string saved = had_previous ? previous : "";
	struct RestoreEnv
	{
		bool had;
		std::string value;
		~RestoreEnv()
		{
			if (this->had) { setenv("GTK_ENABLE_ANIMATIONS", this->value.c_str(), 1); }
			else { unsetenv("GTK_ENABLE_ANIMATIONS"); }
		}
	} restore{ had_previous, saved };

	unsetenv("GTK_ENABLE_ANIMATIONS");
	CHECK_FALSE(labrador::prefers_reduced_motion());
	setenv("GTK_ENABLE_ANIMATIONS", "1", 1);
	CHECK_FALSE(labrador::prefers_reduced_motion());
	setenv("GTK_ENABLE_ANIMATIONS", "0", 1);
	CHECK(labrador::prefers_reduced_motion());
	setenv("GTK_ENABLE_ANIMATIONS", "false", 1);
	CHECK(labrador::prefers_reduced_motion());
	setenv("GTK_ENABLE_ANIMATIONS", "FALSE", 1);
	CHECK(labrador::prefers_reduced_motion());
}
#endif
