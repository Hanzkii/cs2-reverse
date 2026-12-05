#include "panoramauiclient.hpp"

namespace cs2::panoramauiclient {

bool CPanoramaUIClient::Init() {
    initialized_ = true;
    frame_count_ = 0;
    ui_time_ = 0.0;
    return true;
}

void CPanoramaUIClient::Shutdown() {
    initialized_ = false;
}

void CPanoramaUIClient::RunFrame(float delta_seconds) {
    if (!initialized_) {
        return;
    }
    ui_time_ += static_cast<double>(delta_seconds);
    ++frame_count_;
}

PanoramaInputResult CPanoramaUIClient::DispatchCursorEvent(
    const PanoramaCursorPos& pos,
    std::uint32_t button_mask) {
    if (!initialized_ || !overlay_visible_) {
        return PanoramaInputResult::Ignored;
    }
    last_cursor_ = pos;
    return (button_mask != 0u) ? PanoramaInputResult::Consumed : PanoramaInputResult::Handled;
}

} // namespace cs2::panoramauiclient
