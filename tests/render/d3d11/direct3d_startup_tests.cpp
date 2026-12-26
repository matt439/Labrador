#include <doctest/doctest.h>

#include "engine/render/d3d11/direct3d_startup.h"
#include "engine/render/device_unavailable.h"

#include <string>

using namespace labrador;

TEST_CASE("Direct3D startup classification retains all unrelated native failures")
{
	const char* reason = "The requested Direct3D device could not be created";
	CHECK_NOTHROW(check_direct3d_creation(S_OK, true, reason));
	try
	{
		check_direct3d_creation(DXGI_ERROR_UNSUPPORTED, true, reason);
		FAIL("unsupported startup must use the narrower category");
	}
	catch (const RenderDeviceUnavailable& error)
	{
		CHECK(std::string(error.what()) ==
			"The requested Direct3D device could not be created (HRESULT 887A0004).");
	}
	for (const HRESULT result : { E_OUTOFMEMORY, E_INVALIDARG, E_FAIL,
		DXGI_ERROR_DEVICE_REMOVED, DXGI_ERROR_SDK_COMPONENT_MISSING })
	{
		try
		{
			check_direct3d_creation(result, true, reason);
			FAIL("a failed native call was ignored");
		}
		catch (const RenderDeviceUnavailable&)
		{
			FAIL("an unrelated native failure is not startup capability absence");
		}
		catch (const com_exception& error)
		{
			CHECK(std::string(error.what()).find(hresult_name(result)) != std::string::npos);
		}
	}
	CHECK_THROWS_AS(check_direct3d_creation(DXGI_ERROR_UNSUPPORTED, false, reason), com_exception);
}
