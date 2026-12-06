#pragma once

#include "../../sdk/include/rendersystemempty/irendersystemempty.hpp"

namespace game::rendersystemempty {

class CRenderDeviceMgrEmpty final : public cs2::rendersystemempty::IRenderDeviceMgrEmpty {
public:
    bool IsHeadless() const noexcept override;
    std::uint32_t GetAdapterCount() const noexcept override;
    void PresentNullSwapChain() noexcept override;

private:
    std::uint64_t frame_counter_{0};
};

void* CreateRenderSystemEmptyInterface(const char* name, int* return_code) noexcept;

} // namespace game::rendersystemempty
