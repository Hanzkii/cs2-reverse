#include "rendersystemempty.hpp"
#include <string_view>

namespace game::rendersystemempty {

bool CRenderDeviceMgrEmpty::IsHeadless() const noexcept {
    return true;
}

std::uint32_t CRenderDeviceMgrEmpty::GetAdapterCount() const noexcept {
    return 0;
}

void CRenderDeviceMgrEmpty::PresentNullSwapChain() noexcept {
    ++frame_counter_;
}

void* CreateRenderSystemEmptyInterface(const char* name, int* return_code) noexcept {
    static CRenderDeviceMgrEmpty instance;
    if (name && std::string_view{name} == cs2::rendersystemempty::kInterfaceToken) {
        if (return_code) *return_code = 0;
        return &instance;
    }
    if (return_code) *return_code = 1;
    return nullptr;
}

} // namespace game::rendersystemempty
