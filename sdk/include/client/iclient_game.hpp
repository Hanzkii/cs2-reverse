#pragma once

// ============================================================================
// Source 2 Client Game DLL SDK Interface (client.dll)
// Target Binary: client.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::client {

inline constexpr const char* CLIENT_GAME_DLL_INTERFACE_VERSION = "Source2Client002";

struct ClientPredictionFrame {
    std::int32_t command_number{0};
    float frame_time{0.015625f};
    float view_angles[3]{0.0f, 0.0f, 0.0f};
    float aim_punch[3]{0.0f, 0.0f, 0.0f};
};

/// Pure virtual interface for Source 2 `Source2Client002` (`client.dll`).
class ISource2ClientDLL {
public:
    virtual ~ISource2ClientDLL() = default;

    /// Initializes client prediction, CSkeletonInstance, HUD view, and CSGOInput.
    virtual bool Init() = 0;

    /// Shuts down client entity caches and prediction buffers.
    virtual void Shutdown() = 0;

    /// Advances client-side frame prediction, camera setup, and bone transforms.
    virtual void FrameStageNotify(std::int32_t stage, float delta_seconds) = 0;

    /// Submits a predicted UserCmd frame.
    virtual void PredictCommand(const ClientPredictionFrame& cmd) = 0;

    /// Returns latest predicted command number.
    virtual std::int32_t GetLastCommandNumber() const = 0;
};

} // namespace cs2::client
