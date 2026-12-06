#include "imemanager.hpp"

namespace game::imemanager {

void CIMEManager::SetWindowFocus(void* hwnd, bool focused) noexcept {
    active_hwnd_ = hwnd;
    focused_ = focused;
    if (!focused) {
        state_.active = false;
    }
}

void CIMEManager::SetCompositionAnchor(float x, float y, float line_height) noexcept {
    anchor_x_ = x;
    anchor_y_ = y;
    line_height_ = line_height;
}

cs2::imemanager::ImeCompositionState CIMEManager::GetCompositionState() const noexcept {
    return state_;
}

} // namespace game::imemanager
