#pragma once

// ============================================================================
// Source 2 Panorama UI Client SDK Interface (panoramauiclient.dll)
// Target Binary: panoramauiclient.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::panoramauiclient {

inline constexpr const char* PANORAMA_UICLIENT_INTERFACE_VERSION = "PanoramaUIEngine001";

enum class PanoramaInputResult : std::uint32_t {
    Ignored = 0,
    Handled = 1,
    Consumed = 2
};

struct PanoramaCursorPos {
    float x{0.0f};
    float y{0.0f};
};

/// Pure virtual interface for Source 2 `PanoramaUIEngine001` (`panoramauiclient.dll`).
class IPanoramaUIClient {
public:
    virtual ~IPanoramaUIClient() = default;

    /// Initializes client HUD root panels, V8 UI bindings, and input routing.
    virtual bool Init() = 0;

    /// Shuts down client HUD panels and unregisters event listeners.
    virtual void Shutdown() = 0;

    /// Runs per-frame Panorama UI layout, style animations, and JS tick callbacks.
    virtual void RunFrame(float delta_seconds) = 0;

    /// Dispatches a client mouse/cursor event into the active HUD panel tree.
    virtual PanoramaInputResult DispatchCursorEvent(const PanoramaCursorPos& pos, std::uint32_t button_mask) = 0;
};

} // namespace cs2::panoramauiclient
