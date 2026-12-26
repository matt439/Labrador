//
// DeviceResources.cpp - A wrapper for the Direct3D 11 device and swapchain
//                       (requires DirectX 11.1 Runtime)
//

#include "engine/render/d3d11/device_resources.h"
#include "engine/core/diagnostic.h"
#include "engine/render/device_unavailable.h"
#include "engine/render/d3d11/direct3d_startup.h"
#include "engine/render/dxgi_device_kind.h"
#include "engine/render/text_encoding.h"
#include "engine/render/d3d11/throw_if_failed.h"

#include <algorithm>
#include <iterator>
#include <stdexcept>

#ifdef _DEBUG
#include <dxgidebug.h>
#endif

using Microsoft::WRL::ComPtr;

namespace labrador
{
    namespace
    {
#if defined(_DEBUG)
        // Check for SDK Layer support.
        inline bool SdkLayersAvailable() noexcept
        {
            HRESULT hr = D3D11CreateDevice(
                nullptr,
                D3D_DRIVER_TYPE_NULL,       // There is no need to create a real hardware device.
                nullptr,
                D3D11_CREATE_DEVICE_DEBUG,  // Check for the SDK layers.
                nullptr,                    // Any feature level will do.
                0,
                D3D11_SDK_VERSION,
                nullptr,                    // No need to keep the D3D device reference.
                nullptr,                    // No need to know the feature level.
                nullptr                     // No need to keep the D3D device context reference.
                );

            return SUCCEEDED(hr);
        }
#endif

        // Flip-model swap chains reject an sRGB back buffer format: the buffer is
        // created without it and the render target view puts it back.
        //
        // IF-ELSE AND NOT A SWITCH, which is the whole of why this file needs no
        // warning suppressions. A switch over DXGI_FORMAT with a default is
        // C4061 under /W4 (an enumerator not explicitly handled), and there are
        // several hundred enumerators, so no amount of case labels answers it.
        // A pragma at the top of this file would be the tree's only /W4
        // suppression, disabling a warning about three comparisons.
        inline DXGI_FORMAT NoSRGB(DXGI_FORMAT fmt) noexcept
        {
            if (fmt == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) return DXGI_FORMAT_R8G8B8A8_UNORM;
            if (fmt == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB) return DXGI_FORMAT_B8G8R8A8_UNORM;
            if (fmt == DXGI_FORMAT_B8G8R8X8_UNORM_SRGB) return DXGI_FORMAT_B8G8R8X8_UNORM;
            return fmt;
        }

        // Two buffers, flipped between.
        constexpr UINT c_backBufferCount = 2;

        // The feature levels this backend asks for, best first. 10_0 is the
        // floor: nothing below it is requested.
        constexpr D3D_FEATURE_LEVEL c_featureLevels[] =
        {
            D3D_FEATURE_LEVEL_11_1,
            D3D_FEATURE_LEVEL_11_0,
            D3D_FEATURE_LEVEL_10_1,
            D3D_FEATURE_LEVEL_10_0,
        };

        // Hardware selection and device_info use the same known-software
        // evidence, including an unflagged Basic Render Driver. Debug can
        // still fall back to WARP when this hardware walk finds no device.
        bool IsUsableAdapter(IDXGIAdapter1* adapter, [[maybe_unused]] UINT adapterIndex)
        {
            DXGI_ADAPTER_DESC1 desc;
            ThrowIfFailed(adapter->GetDesc1(&desc));

            if (!dxgi_hardware_adapter_allowed(desc.Flags, desc.VendorId,
                desc.DeviceId, narrow(desc.Description)))
            {
                return false;
            }

#ifdef _DEBUG
            wchar_t buff[256] = {};
            swprintf_s(buff, L"Direct3D Adapter (%u): VID:%04X, PID:%04X - %ls\n", adapterIndex, desc.VendorId, desc.DeviceId, desc.Description);
            report_diagnostic(narrow(buff));
#endif

            return true;
        }
    }

    // Constructor for DeviceResources.
    DeviceResources::DeviceResources(DXGI_FORMAT backBufferFormat) noexcept :
            m_screenViewport{},
            m_backBufferFormat(backBufferFormat),
            m_window(nullptr),
            m_outputSize{0, 0, 1, 1},
            m_flipPresent(true),
            m_deviceNotify(nullptr)
    {
    }

    // Configures the Direct3D device, and stores handles to it and the device context.
    void DeviceResources::CreateDeviceResources(bool startup)
    {
        UINT creationFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;

#if defined(_DEBUG)
        if (SdkLayersAvailable())
        {
            // If the project is in a debug build, enable debugging via SDK Layers with this flag.
            creationFlags |= D3D11_CREATE_DEVICE_DEBUG;
        }
        else
        {
            report_diagnostic("WARNING: Direct3D Debug Device is not available\n");
        }
#endif

        CreateFactory();

        // Disable FLIP if not on a supporting OS
        if (m_flipPresent)
        {
            ComPtr<IDXGIFactory4> factory4;
            if (FAILED(m_dxgiFactory.As(&factory4)))
            {
                m_flipPresent = false;
#ifdef _DEBUG
                report_diagnostic("INFO: Flip swap effects not supported");
#endif
            }
        }

        const UINT featLevelCount = static_cast<UINT>(std::size(c_featureLevels));

#if !defined(LABRADOR_D3D_SOFTWARE_TEST)
        ComPtr<IDXGIAdapter1> adapter;
        GetHardwareAdapter(adapter.GetAddressOf());
#endif

        // Create the Direct3D 11 API device object and a corresponding context.
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context;

        HRESULT hr = E_FAIL;
#if defined(LABRADOR_D3D_SOFTWARE_TEST)
        const bool missing_capability = true;
        hr = D3D11CreateDevice(
            nullptr,
            D3D_DRIVER_TYPE_WARP,
            nullptr,
            creationFlags,
            c_featureLevels,
            featLevelCount,
            D3D11_SDK_VERSION,
            device.GetAddressOf(),
            nullptr,
            context.GetAddressOf());
#if defined(_DEBUG)
        if (SUCCEEDED(hr))
        {
            report_diagnostic("Direct3D Adapter - WARP (explicit software test)");
        }
#endif
#else
        bool missing_capability = !adapter;
        if (adapter)
        {
            hr = D3D11CreateDevice(
                adapter.Get(),
                D3D_DRIVER_TYPE_UNKNOWN,
                nullptr,
                creationFlags,
                c_featureLevels,
                featLevelCount,
                D3D11_SDK_VERSION,
                device.GetAddressOf(),  // Returns the Direct3D device created.
                nullptr,                // The level chosen is not kept.
                context.GetAddressOf()  // Returns the device immediate context.
                );
            missing_capability = hr == DXGI_ERROR_UNSUPPORTED;
        }
#if defined(NDEBUG)
        else
        {
            if (startup)
            {
                throw RenderDeviceUnavailable("No Direct3D hardware device found. Known software adapters are excluded by default.");
            }
            throw std::runtime_error("No Direct3D hardware device found. Known software adapters are excluded by default.");
        }
#else
        if (FAILED(hr))
        {
            // If the initialization fails, fall back to the WARP device.
            // For more information on WARP, see:
            // http://go.microsoft.com/fwlink/?LinkId=286690
            hr = D3D11CreateDevice(
                nullptr,
                D3D_DRIVER_TYPE_WARP, // Create a WARP device instead of a hardware device.
                nullptr,
                creationFlags,
                c_featureLevels,
                featLevelCount,
                D3D11_SDK_VERSION,
                device.GetAddressOf(),
                nullptr,
                context.GetAddressOf()
                );

            if (SUCCEEDED(hr))
            {
                report_diagnostic("Direct3D Adapter - WARP\n");
            }
        }
#endif
#endif

        check_direct3d_creation(hr, startup && missing_capability,
            "The Direct3D 11 device (minimum feature level 10.0) could not be created");

#ifndef NDEBUG
        ComPtr<ID3D11Debug> d3dDebug;
        if (SUCCEEDED(device.As(&d3dDebug)))
        {
            ComPtr<ID3D11InfoQueue> d3dInfoQueue;
            if (SUCCEEDED(d3dDebug.As(&d3dInfoQueue)))
            {
#ifdef _DEBUG
                d3dInfoQueue->SetBreakOnSeverity(D3D11_MESSAGE_SEVERITY_CORRUPTION, true);
                d3dInfoQueue->SetBreakOnSeverity(D3D11_MESSAGE_SEVERITY_ERROR, true);
#endif
                D3D11_MESSAGE_ID hide [] =
                {
                    D3D11_MESSAGE_ID_SETPRIVATEDATA_CHANGINGPARAMS,
                };
                D3D11_INFO_QUEUE_FILTER filter = {};
                filter.DenyList.NumIDs = static_cast<UINT>(std::size(hide));
                filter.DenyList.pIDList = hide;
                d3dInfoQueue->AddStorageFilterEntries(&filter);
            }
        }
#endif

        ComPtr<ID3D11Device1> d3dDevice;
        ComPtr<ID3D11DeviceContext1> d3dContext;
        ComPtr<ID3DUserDefinedAnnotation> d3dAnnotation;
        ThrowIfFailed(device.As(&d3dDevice));
        ThrowIfFailed(context.As(&d3dContext));
        ThrowIfFailed(context.As(&d3dAnnotation));
        m_d3dDevice = std::move(d3dDevice);
        m_d3dContext = std::move(d3dContext);
        m_d3dAnnotation = std::move(d3dAnnotation);
    }

    // These resources need to be recreated every time the window size is changed.
    void DeviceResources::CreateWindowSizeDependentResources()
    {
        if (!m_window)
        {
            throw std::logic_error("Call SetWindow with a valid Win32 window handle");
        }

        // Clear the previous window size specific context.
        m_d3dContext->OMSetRenderTargets(0, nullptr, nullptr);
        m_d3dRenderTargetView.Reset();
        m_renderTarget.Reset();
        m_d3dContext->Flush();

        // Determine the render target size in pixels.
        const LONG rawWidth = m_outputSize.right - m_outputSize.left;
        const LONG rawHeight = m_outputSize.bottom - m_outputSize.top;
        const UINT backBufferWidth = static_cast<UINT>(std::max<LONG>(rawWidth, 1L));
        const UINT backBufferHeight = static_cast<UINT>(std::max<LONG>(rawHeight, 1L));
        const DXGI_FORMAT backBufferFormat = m_flipPresent ? NoSRGB(m_backBufferFormat) : m_backBufferFormat;

        if (m_swapChain)
        {
            // If the swap chain already exists, resize it.
            HRESULT hr = m_swapChain->ResizeBuffers(
                c_backBufferCount,
                backBufferWidth,
                backBufferHeight,
                backBufferFormat,
                0u
                );

            if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
            {
#ifdef _DEBUG
                char buff[64] = {};
                sprintf_s(buff, "Device Lost on ResizeBuffers: Reason code 0x%08X\n",
                    static_cast<unsigned int>((hr == DXGI_ERROR_DEVICE_REMOVED) ? m_d3dDevice->GetDeviceRemovedReason() : hr));
                report_diagnostic(buff);
#endif
                // If the device was removed for any reason, a new device and swap chain will need to be created.
                HandleDeviceLost();

                // Everything is set up now. Do not continue execution of this method. HandleDeviceLost will reenter this method
                // and correctly set up the new device.
                return;
            }
            else
            {
                ThrowIfFailed(hr);
            }
        }
        else
        {
            // Create a descriptor for the swap chain.
            DXGI_SWAP_CHAIN_DESC1 swapChainDesc = {};
            swapChainDesc.Width = backBufferWidth;
            swapChainDesc.Height = backBufferHeight;
            swapChainDesc.Format = backBufferFormat;
            swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            swapChainDesc.BufferCount = c_backBufferCount;
            swapChainDesc.SampleDesc.Count = 1;
            swapChainDesc.SampleDesc.Quality = 0;
            swapChainDesc.Scaling = DXGI_SCALING_STRETCH;
            swapChainDesc.SwapEffect = m_flipPresent ? DXGI_SWAP_EFFECT_FLIP_DISCARD : DXGI_SWAP_EFFECT_DISCARD;
            swapChainDesc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
            swapChainDesc.Flags = 0u;

            DXGI_SWAP_CHAIN_FULLSCREEN_DESC fsSwapChainDesc = {};
            fsSwapChainDesc.Windowed = TRUE;

            // Create a SwapChain from a Win32 window.
            ThrowIfFailed(m_dxgiFactory->CreateSwapChainForHwnd(
                m_d3dDevice.Get(),
                m_window,
                &swapChainDesc,
                &fsSwapChainDesc,
                nullptr, m_swapChain.ReleaseAndGetAddressOf()
                ));

            // This class does not support exclusive full-screen mode and prevents DXGI from responding to the ALT+ENTER shortcut
            ThrowIfFailed(m_dxgiFactory->MakeWindowAssociation(m_window, DXGI_MWA_NO_ALT_ENTER));
        }

        UpdateColorSpace();

        // Create a render target view of the swap chain back buffer.
        ThrowIfFailed(m_swapChain->GetBuffer(0, IID_PPV_ARGS(m_renderTarget.ReleaseAndGetAddressOf())));

        CD3D11_RENDER_TARGET_VIEW_DESC renderTargetViewDesc(D3D11_RTV_DIMENSION_TEXTURE2D, m_backBufferFormat);
        ThrowIfFailed(m_d3dDevice->CreateRenderTargetView(
            m_renderTarget.Get(),
            &renderTargetViewDesc,
            m_d3dRenderTargetView.ReleaseAndGetAddressOf()
            ));

        // Set the rendering viewport to target the entire window.
        m_screenViewport = { 0.0f, 0.0f, static_cast<float>(backBufferWidth), static_cast<float>(backBufferHeight), 0.f, 1.f };
    }

    // This method is called when the Win32 window is created (or re-created).
    void DeviceResources::SetWindow(HWND window, int width, int height) noexcept
    {
        m_window = window;

        m_outputSize.left = m_outputSize.top = 0;
        m_outputSize.right = static_cast<long>(width);
        m_outputSize.bottom = static_cast<long>(height);
    }

    // This method is called when the Win32 window changes size
    bool DeviceResources::WindowSizeChanged(int width, int height)
    {
        if (!m_window)
            return false;

        RECT newRc;
        newRc.left = newRc.top = 0;
        newRc.right = static_cast<long>(width);
        newRc.bottom = static_cast<long>(height);
        if (newRc.right == m_outputSize.right && newRc.bottom == m_outputSize.bottom)
        {
            UpdateColorSpace();

            return false;
        }

        const RECT previousOutputSize = m_outputSize;
        m_outputSize = newRc;
        try
        {
            CreateWindowSizeDependentResources();
        }
        catch (...)
        {
            if (!m_d3dRenderTargetView)
            {
                m_outputSize = previousOutputSize;
            }
            throw;
        }
        return true;
    }

    // Recreate all device resources and set them back to the current state.
    void DeviceResources::HandleDeviceLost()
    {
        if (m_deviceNotify)
        {
            m_deviceNotify->OnDeviceLost();
        }

        m_d3dRenderTargetView.Reset();
        m_renderTarget.Reset();
        m_swapChain.Reset();
        m_d3dContext.Reset();
        m_d3dAnnotation.Reset();

#ifdef _DEBUG
        {
            ComPtr<ID3D11Debug> d3dDebug;
            if (SUCCEEDED(m_d3dDevice.As(&d3dDebug)))
            {
                d3dDebug->ReportLiveDeviceObjects(D3D11_RLDO_SUMMARY);
            }
        }
#endif

        m_d3dDevice.Reset();
        m_dxgiFactory.Reset();

        try
        {
            CreateDeviceResources();
            CreateWindowSizeDependentResources();
            if (m_deviceNotify)
            {
                m_deviceNotify->OnDeviceRestored();
            }
        }
        catch (...)
        {
            m_d3dRenderTargetView.Reset();
            m_renderTarget.Reset();
            m_swapChain.Reset();
            m_d3dContext.Reset();
            m_d3dAnnotation.Reset();
            m_d3dDevice.Reset();
            m_dxgiFactory.Reset();
            throw;
        }
    }

    // Present the contents of the swap chain to the screen.
    void DeviceResources::Present(UINT syncInterval)
    {
        // Request a display interval of one, or of none when vsync is off.
        // Present may return before the next VSync or block on presentation
        // backpressure; its CPU duration is not the display interval and does
        // not measure when this frame scans out.
        HRESULT hr = m_swapChain->Present(syncInterval, 0);

        // Discard the contents of the render target.
        // This is a valid operation only when the existing contents will be entirely
        // overwritten. If dirty or scroll rects are used, this call should be removed.
        m_d3dContext->DiscardView(m_d3dRenderTargetView.Get());

        // If the device was removed either by a disconnection or a driver upgrade, we
        // must recreate all device resources.
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
        {
#ifdef _DEBUG
            char buff[64] = {};
            sprintf_s(buff, "Device Lost on Present: Reason code 0x%08X\n",
                static_cast<unsigned int>((hr == DXGI_ERROR_DEVICE_REMOVED) ? m_d3dDevice->GetDeviceRemovedReason() : hr));
            report_diagnostic(buff);
#endif
            HandleDeviceLost();
        }
        else
        {
            ThrowIfFailed(hr);

            if (!m_dxgiFactory->IsCurrent())
            {
                UpdateColorSpace();
            }
        }
    }

    void DeviceResources::CreateFactory()
    {
#if defined(_DEBUG) && (_WIN32_WINNT >= 0x0603 /*_WIN32_WINNT_WINBLUE*/) && !defined(__MINGW32__)
        bool debugDXGI = false;
        {
            ComPtr<IDXGIInfoQueue> dxgiInfoQueue;
            if (SUCCEEDED(DXGIGetDebugInterface1(0, IID_PPV_ARGS(dxgiInfoQueue.GetAddressOf()))))
            {
                debugDXGI = true;

                ThrowIfFailed(CreateDXGIFactory2(DXGI_CREATE_FACTORY_DEBUG, IID_PPV_ARGS(m_dxgiFactory.ReleaseAndGetAddressOf())));

                dxgiInfoQueue->SetBreakOnSeverity(DXGI_DEBUG_ALL, DXGI_INFO_QUEUE_MESSAGE_SEVERITY_ERROR, true);
                dxgiInfoQueue->SetBreakOnSeverity(DXGI_DEBUG_ALL, DXGI_INFO_QUEUE_MESSAGE_SEVERITY_CORRUPTION, true);

                DXGI_INFO_QUEUE_MESSAGE_ID hide[] =
                {
                    80 /* IDXGISwapChain::GetContainingOutput: The swapchain's adapter does not control the output on which the swapchain's window resides. */,
                };
                DXGI_INFO_QUEUE_FILTER filter = {};
                filter.DenyList.NumIDs = static_cast<UINT>(std::size(hide));
                filter.DenyList.pIDList = hide;
                dxgiInfoQueue->AddStorageFilterEntries(DXGI_DEBUG_DXGI, &filter);
            }
        }

        if (!debugDXGI)
#endif

        ThrowIfFailed(CreateDXGIFactory1(IID_PPV_ARGS(m_dxgiFactory.ReleaseAndGetAddressOf())));
    }

    // This method acquires the first available hardware adapter.
    // If no such adapter can be found, *ppAdapter will be set to nullptr.
    void DeviceResources::GetHardwareAdapter(IDXGIAdapter1** ppAdapter)
    {
        *ppAdapter = nullptr;

        ComPtr<IDXGIAdapter1> adapter;

        ComPtr<IDXGIFactory6> factory6;
        HRESULT hr = m_dxgiFactory.As(&factory6);
        if (FAILED(hr) && hr != E_NOINTERFACE)
        {
            ThrowIfFailed(hr, "The DXGI adapter enumeration interface could not be queried");
        }
        if (SUCCEEDED(hr))
        {
            for (UINT adapterIndex = 0; ; adapterIndex++)
            {
                hr = factory6->EnumAdapterByGpuPreference(
                    adapterIndex,
                    DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                    IID_PPV_ARGS(adapter.ReleaseAndGetAddressOf()));
                if (hr == DXGI_ERROR_NOT_FOUND)
                {
                    break;
                }
                ThrowIfFailed(hr, "A Direct3D adapter could not be enumerated");
                if (IsUsableAdapter(adapter.Get(), adapterIndex))
                {
                    break;
                }
            }
        }

        if (!adapter)
        {
            for (UINT adapterIndex = 0; ; adapterIndex++)
            {
                hr = m_dxgiFactory->EnumAdapters1(adapterIndex,
                    adapter.ReleaseAndGetAddressOf());
                if (hr == DXGI_ERROR_NOT_FOUND)
                {
                    break;
                }
                ThrowIfFailed(hr, "A Direct3D adapter could not be enumerated");
                if (IsUsableAdapter(adapter.Get(), adapterIndex))
                {
                    break;
                }
            }
        }

        *ppAdapter = adapter.Detach();
    }

    // Tells the swap chain what its contents mean.
    //
    // sRGB, unconditionally, because this backend renders no HDR. The work is
    // refreshing a stale factory - output information is cached on it, so a
    // display change invalidates it - and telling a swap chain that supports
    // being told.
    //
    // Called after swap-chain creation or resize, and by Present when the
    // factory is stale. WindowSizeChanged also has a same-size refresh, but
    // Renderer's size guard returns before that path reaches this method.
    void DeviceResources::UpdateColorSpace()
    {
        if (!m_dxgiFactory)
            return;

        if (!m_dxgiFactory->IsCurrent())
        {
            // Output information is cached on the DXGI Factory. If it is stale we need to create a new factory.
            CreateFactory();
        }

        constexpr DXGI_COLOR_SPACE_TYPE colorSpace = DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709;

        ComPtr<IDXGISwapChain3> swapChain3;
        if (m_swapChain && SUCCEEDED(m_swapChain.As(&swapChain3)))
        {
            UINT colorSpaceSupport = 0;
            if (SUCCEEDED(swapChain3->CheckColorSpaceSupport(colorSpace, &colorSpaceSupport))
                && (colorSpaceSupport & DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT))
            {
                ThrowIfFailed(swapChain3->SetColorSpace1(colorSpace));
            }
        }
    }

}
