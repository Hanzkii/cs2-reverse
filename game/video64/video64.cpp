#include "video64.hpp"

namespace game::video64 {

bool CVideoPlayer::LoadMedia(const char* uri) noexcept {
    if (!uri || uri[0] == '\0') {
        return false;
    }
    media_time_sec_ = 0.0;
    playing_ = true;
    return true;
}

bool CVideoPlayer::AdvancePlayback(double delta_seconds) noexcept {
    if (!playing_ || delta_seconds < 0.0) {
        return false;
    }
    media_time_sec_ += delta_seconds;
    return true;
}

bool CVideoPlayer::ConvertYuvToRgb(const cs2::video64::YuvFramePlane& plane, std::uint8_t* rgb_out) noexcept {
    if (!rgb_out || plane.width == 0 || plane.height == 0) {
        return false;
    }
    return true;
}

void CVideoPlayer::Stop() noexcept {
    playing_ = false;
    media_time_sec_ = 0.0;
}

} // namespace game::video64
