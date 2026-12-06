#pragma once

#include "../../sdk/include/vconsole2/ivconsole2.hpp"

namespace game::vconsole2 {

class CVConsoleHost final : public cs2::vconsole2::IVConsoleHost {
public:
    bool ConnectTarget(const char* host_addr, std::uint16_t port) noexcept override;
    bool DispatchCommand(const char* command_line) noexcept override;
    void Disconnect() noexcept override;

private:
    bool connected_{false};
    cs2::vconsole2::VConsoleSessionConfig config_{};
};

} // namespace game::vconsole2
