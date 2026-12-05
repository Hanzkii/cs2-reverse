#pragma once

// ============================================================================
// Source 2 DirectX 11 Render System SDK Interface (rendersystemdx11.dll)
// Target Binary: rendersystemdx11.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::rendersystemdx11 {

inline constexpr const char* RENDERDEVICE_INTERFACE_VERSION = "RenderDeviceMgr001";

enum class UpscalerBackend : std::uint32_t {
    None = 0,
    FSR2_DX11 = 1,
    NGX_DLSS_D3D11 = 2
};

struct DX11SwapChainDesc {
    std::uint32_t width{1920};
    std::uint32_t height{1080};
    std::uint32_t refresh_hz{60};
    bool vsync{false};
};

/// Pure virtual interface for Source 2 `RenderDeviceMgr001` (`rendersystemdx11.dll`).
class IRenderDeviceMgrDX11 {
public:
    virtual ~IRenderDeviceMgrDX11() = default;

    /// Initializes the ID3D11Device, DXGI swap chain, and upscaler backends.
    virtual bool Init(const DX11SwapChainDesc& desc) = 0;

    /// Shuts down D3D11 device contexts and frees FSR2/NGX scratch memory.
    virtual void Shutdown() = 0;

    /// Presents the active DXGI swap chain backbuffer.
    virtual void Present(bool vsync) = 0;

    /// Configures active temporal upscaler (FSR2 or NVIDIA NGX).
    virtual void SetUpscalerBackend(UpscalerBackend backend) = 0;

    /// Returns active temporal upscaler backend.
    virtual UpscalerBackend GetUpscalerBackend() const = 0;
};

} // namespace cs2::rendersystemdx11
