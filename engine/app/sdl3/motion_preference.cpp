#include "engine/app/motion_preference.h"

#if defined(_WIN32)
#include <Windows.h>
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
		return false;
#endif
	}
}
