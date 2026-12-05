#pragma once

// ============================================================================
// Source 2 Server Game DLL SDK Interface (server.dll)
// Target Binary: server.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::server {

inline constexpr const char* SERVER_GAME_DLL_INTERFACE_VERSION = "Source2Server001";
inline constexpr float CS2_TICK_INTERVAL = 1.0f / 64.0f;

struct ServerTickInfo {
    std::int32_t tick_count{0};
    float interval_per_tick{CS2_TICK_INTERVAL};
    double curtime{0.0};
    std::uint32_t active_players{0};
};

/// Pure virtual interface for Source 2 `Source2Server001` (`server.dll`).
class ISource2ServerDLL {
public:
    virtual ~ISource2ServerDLL() = default;

    /// Initializes authoritative server entity systems, lag compensation, and game rules.
    virtual bool DLLInit() = 0;

    /// Shuts down active entities, projectiles, and lag compensation history.
    virtual void DLLShutdown() = 0;

    /// Advances authoritative server simulation by one 64-tick step.
    virtual void GameFrame(bool simulating) = 0;

    /// Returns current authoritative server tick telemetry.
    virtual ServerTickInfo GetTickInfo() const = 0;
};

} // namespace cs2::server
