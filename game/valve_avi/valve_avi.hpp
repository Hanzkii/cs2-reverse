#pragma once

#include "../../sdk/include/valve_avi/ivalve_avi.hpp"

namespace game::valve_avi {

class CAviRecorder final : public cs2::valve_avi::IAviRecorder {
public:
    bool BeginCapture(const char* filename, const cs2::valve_avi::AviStreamParams& params) noexcept override;
    bool WriteFrame(const std::uint8_t* bgra_pixels, std::uint32_t byte_count) noexcept override;
    void EndCapture() noexcept override;

private:
    bool recording_{false};
    std::uint32_t frames_written_{0};
    cs2::valve_avi::AviStreamParams params_{};
};

} // namespace game::valve_avi
