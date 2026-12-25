#include "engine/app/motion_preference.h"

#if defined(_WIN32)
#include <Windows.h>
#else
#include <cctype>
#include <cstdlib>
#include <string_view>
#endif

namespace labrador
{
	bool prefers_reduced_motion()
	{
#if defined(_WIN32)
		BOOL enabled = TRUE;
		const BOOL succeeded = SystemParametersInfoW(
			SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0);
		return succeeded != FALSE && enabled == FALSE;
#else
		const char* env = std::getenv("GTK_ENABLE_ANIMATIONS");
		if (env == nullptr)
		{
			return false;
		}
		const std::string_view value(env);
		if (value == "0")
		{
			return true;
		}
		if (value.size() == 5)
		{
			const char lower[5] = {
				static_cast<char>(std::tolower(static_cast<unsigned char>(value[0]))),
				static_cast<char>(std::tolower(static_cast<unsigned char>(value[1]))),
				static_cast<char>(std::tolower(static_cast<unsigned char>(value[2]))),
				static_cast<char>(std::tolower(static_cast<unsigned char>(value[3]))),
				static_cast<char>(std::tolower(static_cast<unsigned char>(value[4]))),
			};
			return std::string_view(lower, 5) == "false";
		}
		return false;
#endif
	}
}
