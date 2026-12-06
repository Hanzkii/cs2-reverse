#pragma once

// ============================================================================
// Source 2 Reconstructed SDK - VConsole2 Remote Debugger Host (vconsole2.exe)
// Target Build: 2026-12-03_27045800 | x86-64 MSVC ABI | C++20 (/W4)
// ============================================================================

#include <cstdint>

namespace cs2::vconsole2 {

inline constexpr std::uint16_t kDefaultVConsolePort = 29000;

struct VConsoleSessionConfig {
    std::uint16_t tcp_port{kDefaultVConsolePort};
    bool auto_reconnect{true};
    bool dark_theme{true};
};

class IVConsoleHost {
public:
    virtual ~IVConsoleHost() = default;
    virtual bool ConnectTarget(const char* host_addr, std::uint16_t port) noexcept = 0;
    virtual bool DispatchCommand(const char* command_line) noexcept = 0;
    virtual void Disconnect() noexcept = 0;
};

} // namespace cs2::vconsole2
