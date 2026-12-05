#include "host.hpp"

#include <algorithm>

namespace cs2::host {

bool CHost::Init() {
    state_ = HostRunState::Running;
    params_.frame_count = 0;
    params_.tick_rate = 64;
    return true;
}

void CHost::Shutdown() {
    state_ = HostRunState::ShuttingDown;
    params_.raw_delta_time = 0.0;
    params_.clamped_delta_time = 0.0;
    state_ = HostRunState::Idle;
}

void CHost::RunFrame(double delta_seconds) {
    if (state_ == HostRunState::Idle || state_ == HostRunState::ShuttingDown) {
        return;
    }

    const double clamped_raw = std::max(0.0, delta_seconds);
    params_.raw_delta_time = clamped_raw;

    if (params_.fps_max > 0.0f) {
        const double min_frame_time = 1.0 / static_cast<double>(params_.fps_max);
        params_.clamped_delta_time = std::max(clamped_raw, min_frame_time);
    } else {
        params_.clamped_delta_time = clamped_raw;
    }

    ++params_.frame_count;
}

void CHost::SetFpsMax(float fps_max) {
    params_.fps_max = (fps_max > 0.0f) ? std::max(fps_max, 10.0f) : 0.0f;
}

HostRunState CHost::GetRunState() const {
    return state_;
}

HostFrameParams CHost::GetFrameParams() const {
    return params_;
}

void CHost::BeginMapLoad() {
    if (state_ == HostRunState::Running) {
        state_ = HostRunState::MapLoading;
    }
}

void CHost::EndMapLoad() {
    if (state_ == HostRunState::MapLoading) {
        state_ = HostRunState::Running;
    }
}

} // namespace cs2::host
