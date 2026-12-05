#pragma once

// ============================================================================
// Source 2 Vulkan Render System Implementation Header (rendersystemvulkan.dll)
// Provenance:
//   BinaryProperties_GetValue:       rendersystemvulkan.dll @ 0x18012e490
//   ExtractModuleMetadata:           rendersystemvulkan.dll @ 0x18012ea10
//   ffxFsr2ContextDispatch:          rendersystemvulkan.dll @ 0x180138280
//   NVSDK_NGX_VULKAN_EvaluateFeature: rendersystemvulkan.dll @ 0x180139de0
// ============================================================================

#include "../../sdk/include/rendersystemvulkan/irendersystemvulkan.hpp"

namespace cs2::rendersystemvulkan {

class CRenderDeviceMgrVulkan final : public IRenderDeviceMgrVulkan {
public:
    CRenderDeviceMgrVulkan() noexcept = default;
    ~CRenderDeviceMgrVulkan() override = default;

    bool Init(const VulkanSwapChainDesc& desc) override;
    void Shutdown() override;
    void Present(bool vsync) override;
    void SetUpscalerBackend(VulkanUpscalerBackend backend) override;
    VulkanUpscalerBackend GetUpscalerBackend() const override;

    [[nodiscard]] const VulkanSwapChainDesc& GetSwapChainDesc() const noexcept { return swap_desc_; }
    [[nodiscard]] std::uint64_t GetPresentCount() const noexcept { return present_count_; }

private:
    bool initialized_{false};
    VulkanSwapChainDesc swap_desc_{};
    VulkanUpscalerBackend upscaler_{VulkanUpscalerBackend::None};
    std::uint64_t present_count_{0};
};

} // namespace cs2::rendersystemvulkan
