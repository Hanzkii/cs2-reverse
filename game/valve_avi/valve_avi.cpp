#include "valve_avi.hpp"

namespace game::valve_avi {

bool CAviRecorder::BeginCapture(const char* filename, const cs2::valve_avi::AviStreamParams& params) noexcept {
    if (!filename || filename[0] == '\0' || params.width == 0 || params.height == 0) {
        return false;
    }
    params_ = params;
    frames_written_ = 0;
    recording_ = true;
    return true;
}

bool CAviRecorder::WriteFrame(const std::uint8_t* bgra_pixels, std::uint32_t byte_count) noexcept {
    if (!recording_ || !bgra_pixels || byte_count == 0) {
        return false;
    }
    ++frames_written_;
    return true;
}

void CAviRecorder::EndCapture() noexcept {
    recording_ = false;
}

} // namespace game::valve_avi
