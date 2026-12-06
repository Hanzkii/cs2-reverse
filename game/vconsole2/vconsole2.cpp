#include "vconsole2.hpp"

namespace game::vconsole2 {

bool CVConsoleHost::ConnectTarget(const char* host_addr, std::uint16_t port) noexcept {
    if (!host_addr || host_addr[0] == '\0') {
        return false;
    }
    config_.tcp_port = port;
    connected_ = true;
    return true;
}

bool CVConsoleHost::DispatchCommand(const char* command_line) noexcept {
    if (!connected_ || !command_line || command_line[0] == '\0') {
        return false;
    }
    return true;
}

void CVConsoleHost::Disconnect() noexcept {
    connected_ = false;
}

} // namespace game::vconsole2
