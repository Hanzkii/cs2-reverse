#include "client.hpp"

namespace cs2::client {

bool CSource2Client::Init() {
    initialized_ = true;
    last_stage_ = 0;
    client_time_ = 0.0;
    last_cmd_ = {};
    return true;
}

void CSource2Client::Shutdown() {
    initialized_ = false;
}

void CSource2Client::FrameStageNotify(std::int32_t stage, float delta_seconds) {
    if (!initialized_) {
        return;
    }
    last_stage_ = stage;
    if (delta_seconds > 0.0f) {
        client_time_ += static_cast<double>(delta_seconds);
    }
}

void CSource2Client::PredictCommand(const ClientPredictionFrame& cmd) {
    if (!initialized_) {
        return;
    }
    last_cmd_ = cmd;
}

std::int32_t CSource2Client::GetLastCommandNumber() const {
    return last_cmd_.command_number;
}

} // namespace cs2::client
