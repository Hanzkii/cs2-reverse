#include "rendersystemvulkan.hpp"

namespace cs2::rendersystemvulkan {

bool CRenderDeviceMgrVulkan::Init(const VulkanSwapChainDesc& desc) {
    if (desc.width == 0 || desc.height == 0 || desc.image_count < 2) {
        return false;
    }
    swap_desc_ = desc;
    present_count_ = 0;
    initialized_ = true;
    return true;
}

void CRenderDeviceMgrVulkan::Shutdown() {
    upscaler_ = VulkanUpscalerBackend::None;
    initialized_ = false;
}

void CRenderDeviceMgrVulkan::Present(bool vsync) {
    if (!initialized_) {
        return;
    }
    swap_desc_.vsync = vsync;
    ++present_count_;
}

void CRenderDeviceMgrVulkan::SetUpscalerBackend(VulkanUpscalerBackend backend) {
    upscaler_ = backend;
}

VulkanUpscalerBackend CRenderDeviceMgrVulkan::GetUpscalerBackend() const {
    return upscaler_;
}

} // namespace cs2::rendersystemvulkan
