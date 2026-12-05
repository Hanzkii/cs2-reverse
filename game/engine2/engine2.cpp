#include "engine2.hpp"

#include <algorithm>

namespace cs2::engine2 {

bool CEngine2Executive::Init() {
    initialized_ = true;
    metrics_ = {};
    return true;
}

void CEngine2Executive::Shutdown() {
    cmd_history_.clear();
    in_game_ = false;
    initialized_ = false;
}

void CEngine2Executive::ExecuteClientCmd(const char* cmd) {
    if (!initialized_ || cmd == nullptr || cmd[0] == '\0') {
        return;
    }
    cmd_history_.emplace_back(cmd);
}

void CEngine2Executive::RunFrame(double delta_seconds) {
    if (!initialized_) {
        return;
    }
    const double dt = std::max(0.0, delta_seconds);
    metrics_.delta_time = dt;
    metrics_.host_time += dt;
    ++metrics_.frame_index;
}

bool CEngine2Executive::IsInGame() const {
    return in_game_;
}

EngineFrameMetrics CEngine2Executive::GetFrameMetrics() const {
    return metrics_;
}

} // namespace cs2::engine2
