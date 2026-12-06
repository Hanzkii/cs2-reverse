#pragma once

#include "../../sdk/include/video64/ivideo64.hpp"

namespace game::video64 {

class CVideoPlayer final : public cs2::video64::IVideoPlayer {
public:
    bool LoadMedia(const char* uri) noexcept override;
    bool AdvancePlayback(double delta_seconds) noexcept override;
    bool ConvertYuvToRgb(const cs2::video64::YuvFramePlane& plane, std::uint8_t* rgb_out) noexcept override;
    void Stop() noexcept override;

private:
    bool playing_{false};
    double media_time_sec_{0.0};
};

} // namespace game::video64
