#pragma once

// ============================================================================
// Source 2 Vulkan Render System SDK Interface (rendersystemvulkan.dll)
// Target Binary: rendersystemvulkan.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::rendersystemvulkan {

inline constexpr const char* VULKAN_RENDERDEVICE_INTERFACE_VERSION = "RenderDeviceMgr001";

enum class VulkanUpscalerBackend : std::uint32_t {
    None = 0,
    FSR2_VK = 1,
    NGX_DLSS_VK = 2
};

struct VulkanSwapChainDesc {
    std::uint32_t width{1920};
    std::uint32_t height{1080};
    std::uint32_t image_count{3};
    bool vsync{false};
};

/// Pure virtual interface for Source 2 Vulkan `RenderDeviceMgr001` (`rendersystemvulkan.dll`).
class IRenderDeviceMgrVulkan {
public:
    virtual ~IRenderDeviceMgrVulkan() = default;

    /// Initializes VkInstance, VkDevice, VMA heaps, and swapchain.
    virtual bool Init(const VulkanSwapChainDesc& desc) = 0;

    /// Destroys Vulkan pipelines, command pools, and device context.
    virtual void Shutdown() = 0;

    /// Submits recorded VkCommandBuffer and presents swapchain image.
    virtual void Present(bool vsync) = 0;

    /// Configures active temporal upscaler (FSR2 VK or NVIDIA NGX VK).
    virtual void SetUpscalerBackend(VulkanUpscalerBackend backend) = 0;

    /// Returns active temporal upscaler backend.
    virtual VulkanUpscalerBackend GetUpscalerBackend() const = 0;
};

} // namespace cs2::rendersystemvulkan
