#pragma once

// ============================================================================
// Source 2 Reconstructed SDK - IME Input Method Manager (imemanager.dll)
// Target Build: 2026-12-03_27045800 | x86-64 MSVC ABI | C++20 (/W4)
// ============================================================================

#include <cstdint>

namespace cs2::imemanager {

struct ImeCompositionState {
    bool active{false};
    std::uint32_t cursor_pos{0};
    std::uint32_t candidate_count{0};
};

class IIMEManager {
public:
    virtual ~IIMEManager() = default;
    virtual void SetWindowFocus(void* hwnd, bool focused) noexcept = 0;
    virtual void SetCompositionAnchor(float x, float y, float line_height) noexcept = 0;
    virtual ImeCompositionState GetCompositionState() const noexcept = 0;
};

} // namespace cs2::imemanager
