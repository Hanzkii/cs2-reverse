#pragma once

#include "../../sdk/include/imemanager/iimemanager.hpp"

namespace game::imemanager {

class CIMEManager final : public cs2::imemanager::IIMEManager {
public:
    void SetWindowFocus(void* hwnd, bool focused) noexcept override;
    void SetCompositionAnchor(float x, float y, float line_height) noexcept override;
    cs2::imemanager::ImeCompositionState GetCompositionState() const noexcept override;

private:
    void* active_hwnd_{nullptr};
    bool focused_{false};
    float anchor_x_{0.0f};
    float anchor_y_{0.0f};
    float line_height_{16.0f};
    cs2::imemanager::ImeCompositionState state_{};
};

} // namespace game::imemanager
