#include "rendersystemdx11.hpp"

namespace cs2::rendersystemdx11 {

bool CRenderDeviceMgrDX11::Init(const DX11SwapChainDesc& desc) {
    if (desc.width == 0 || desc.height == 0) {
        return false;
    }
    swap_desc_ = desc;
    present_count_ = 0;
    initialized_ = true;
    return true;
}

void CRenderDeviceMgrDX11::Shutdown() {
    upscaler_ = UpscalerBackend::None;
    initialized_ = false;
}

void CRenderDeviceMgrDX11::Present(bool vsync) {
    if (!initialized_) {
        return;
    }
    swap_desc_.vsync = vsync;
    ++present_count_;
}

void CRenderDeviceMgrDX11::SetUpscalerBackend(UpscalerBackend backend) {
    upscaler_ = backend;
}

UpscalerBackend CRenderDeviceMgrDX11::GetUpscalerBackend() const {
    return upscaler_;
}

} // namespace cs2::rendersystemdx11
