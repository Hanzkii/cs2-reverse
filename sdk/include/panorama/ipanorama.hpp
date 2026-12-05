#pragma once

// ============================================================================
// Source 2 Panorama UI Engine SDK Interface (panorama.dll)
// Target Binary: panorama.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::panorama {

inline constexpr const char* PANORAMA_ENGINE_INTERFACE_VERSION = "PanoramaUIEngine001";

struct PanelLayoutRect {
    float x{0.0f};
    float y{0.0f};
    float width{0.0f};
    float height{0.0f};
};

class IUIPanelNode;

/// Pure virtual interface for Source 2 `PanoramaUIEngine001` (`panorama.dll`).
class IPanoramaUIEngine {
public:
    virtual ~IPanoramaUIEngine() = default;

    /// Initializes Panorama XML/CSS/JS DOM engine (`CreatePanoramaUIEngineInternal`).
    virtual bool Init() = 0;

    /// Shuts down all UI panels, style sheets, and queued event dispatchers.
    virtual void Shutdown() = 0;

    /// Creates a named UI panel node in the Panorama DOM tree.
    virtual IUIPanelNode* CreatePanel(const char* panel_type, const char* panel_id, IUIPanelNode* parent) = 0;

    /// Runs a single Panorama layout, style cascade, and queued event frame.
    virtual void RunFrame(float delta_seconds) = 0;

    /// Returns total active panel nodes.
    virtual std::uint32_t GetPanelCount() const = 0;
};

} // namespace cs2::panorama
