#pragma once

// ============================================================================
// Source 2 DX11 Render System Implementation Header (rendersystemdx11.dll)
// Provenance:
//   CreateInterface:           rendersystemdx11.dll @ 0x18015f950
//   BinaryProperties_GetValue: rendersystemdx11.dll @ 0x180082740
//   ExtractModuleMetadata:     rendersystemdx11.dll @ 0x180082ca0
//   ffxFsr2ContextDispatch:    rendersystemdx11.dll @ 0x18008aa90
//   NVSDK_NGX_D3D11_EvaluateFeature: rendersystemdx11.dll @ 0x18008c190
//   InstallSchemaBindings:     rendersystemdx11.dll @ 0x180167230
//   GetResourceManifests:      rendersystemdx11.dll @ 0x180167650
// ============================================================================

#include "../../sdk/include/rendersystemdx11/irendersystemdx11.hpp"

namespace cs2::rendersystemdx11 {

class CRenderDeviceMgrDX11 final : public IRenderDeviceMgrDX11 {
public:
    CRenderDeviceMgrDX11() noexcept = default;
    ~CRenderDeviceMgrDX11() override = default;

    bool Init(const DX11SwapChainDesc& desc) override;
    void Shutdown() override;
    void Present(bool vsync) override;
    void SetUpscalerBackend(UpscalerBackend backend) override;
    UpscalerBackend GetUpscalerBackend() const override;

    [[nodiscard]] const DX11SwapChainDesc& GetSwapChainDesc() const noexcept { return swap_desc_; }
    [[nodiscard]] std::uint64_t GetPresentCount() const noexcept { return present_count_; }

private:
    bool initialized_{false};
    DX11SwapChainDesc swap_desc_{};
    UpscalerBackend upscaler_{UpscalerBackend::None};
    std::uint64_t present_count_{0};
};

} // namespace cs2::rendersystemdx11
