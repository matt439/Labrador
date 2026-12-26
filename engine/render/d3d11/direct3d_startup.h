#pragma once

#include "engine/render/device_unavailable.h"
#include "engine/render/d3d11/throw_if_failed.h"

#include <string>

namespace labrador
{
	// Used only for Direct3D device creation (or an explicit WARP request).
	// UNSUPPORTED states a capability refusal. Allocation, invalid arguments,
	// lost devices and other native failures retain their COM error category.
	// Recovery passes false even when the same creation API is used again.
	inline void check_direct3d_creation(HRESULT result, bool startup, const char* reason)
	{
		if (startup && result == DXGI_ERROR_UNSUPPORTED)
		{
			throw RenderDeviceUnavailable(std::string(reason) + " (" +
				hresult_name(result) + ").");
		}
		ThrowIfFailed(result, reason);
	}
}
