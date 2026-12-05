#include "server.hpp"

namespace cs2::server {

bool CSource2Server::DLLInit() {
    initialized_ = true;
    tick_info_ = {};
    return true;
}

void CSource2Server::DLLShutdown() {
    tick_info_ = {};
    initialized_ = false;
}

void CSource2Server::GameFrame(bool simulating) {
    if (!initialized_ || !simulating) {
        return;
    }
    ++tick_info_.tick_count;
    tick_info_.curtime += static_cast<double>(tick_info_.interval_per_tick);
}

ServerTickInfo CSource2Server::GetTickInfo() const {
    return tick_info_;
}

} // namespace cs2::server
