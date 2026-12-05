#pragma once

// ============================================================================
// Source 2 Host Scheduling & Engine Bridge SDK Interface (host.dll)
// Target Binary: host.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::host {

inline constexpr const char* HOST_INTERFACE_VERSION = "Host001";

enum class HostRunState : std::uint32_t {
    Idle = 0,
    Initializing = 1,
    Running = 2,
    MapLoading = 3,
    ShuttingDown = 4
};

struct HostFrameParams {
    double raw_delta_time{0.0};
    double clamped_delta_time{0.0};
    float fps_max{0.0f};
    std::uint64_t frame_count{0};
    std::uint32_t tick_rate{64};
};

/// Pure virtual interface for Source 2 `Host001` (`host.dll`).
class IHost {
public:
    virtual ~IHost() = default;

    /// Initializes the host scheduling subsystem and game-to-engine bridge.
    virtual bool Init() = 0;

    /// Shuts down the host subsystem and releases active state.
    virtual void Shutdown() = 0;

    /// Executes a single host frame, enforcing fps_max clamping and tick cadence.
    virtual void RunFrame(double delta_seconds) = 0;

    /// Sets the target fps_max frame-rate cap (0 = uncapped).
    virtual void SetFpsMax(float fps_max) = 0;

    /// Returns current host execution state.
    virtual HostRunState GetRunState() const = 0;

    /// Returns latest frame timing telemetry.
    virtual HostFrameParams GetFrameParams() const = 0;
};

} // namespace cs2::host
