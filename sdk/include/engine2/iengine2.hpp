#pragma once

// ============================================================================
// Source 2 Engine2 Executive SDK Interface (engine2.dll)
// Target Binary: engine2.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::engine2 {

inline constexpr const char* ENGINE2_INTERFACE_VERSION = "Source2EngineToClient001";

struct EngineFrameMetrics {
    std::uint64_t frame_index{0};
    double host_time{0.0};
    double delta_time{0.0};
    float clock_drift_ms{0.0f};
};

/// Pure virtual interface for Source 2 `Source2EngineToClient001` (`engine2.dll`).
class IEngine2Executive {
public:
    virtual ~IEngine2Executive() = default;

    /// Initializes the Source 2 engine executive (`Source2Main`).
    virtual bool Init() = 0;

    /// Shuts down client/server loop scheduling and active map state.
    virtual void Shutdown() = 0;

    /// Executes a console command string through the engine command buffer.
    virtual void ExecuteClientCmd(const char* cmd) = 0;

    /// Advances the master engine frame loop and clock-drift controller.
    virtual void RunFrame(double delta_seconds) = 0;

    /// Returns true if the local client is currently in-game.
    virtual bool IsInGame() const = 0;

    /// Returns latest frame timing metrics.
    virtual EngineFrameMetrics GetFrameMetrics() const = 0;
};

} // namespace cs2::engine2
