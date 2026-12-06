#pragma once

// ============================================================================
// Source 2 Reconstructed SDK - Headless Render System (rendersystemempty.dll)
// Target Build: 2026-12-03_27045800 | x86-64 MSVC ABI | C++20 (/W4)
// ============================================================================

#include <cstdint>
#include <string_view>

namespace cs2::rendersystemempty {

inline constexpr std::string_view kInterfaceToken = "RenderDeviceMgr001";

class IRenderDeviceMgrEmpty {
public:
    virtual ~IRenderDeviceMgrEmpty() = default;
    virtual bool IsHeadless() const noexcept = 0;
    virtual std::uint32_t GetAdapterCount() const noexcept = 0;
    virtual void PresentNullSwapChain() noexcept = 0;
};

} // namespace cs2::rendersystemempty
