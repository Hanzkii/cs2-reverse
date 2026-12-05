#pragma once

// ============================================================================
// Source 2 Panorama UI Engine Implementation Header (panorama.dll)
// Provenance:
//   CreateInterface:                panorama.dll @ 0x1803dbf90
//   CreatePanoramaUIEngineInternal: panorama.dll @ 0x1800a21f0
//   BinaryProperties_GetValue:      panorama.dll @ 0x18009f040
//   ExtractModuleMetadata:          panorama.dll @ 0x18009f540
//   InstallSchemaBindings:          panorama.dll @ 0x1803f1490
//   GetResourceManifests:           panorama.dll @ 0x1803f18b0
// ============================================================================

#include "../../sdk/include/panorama/ipanorama.hpp"
#include <memory>
#include <string>
#include <vector>

namespace cs2::panorama {

struct UIPanelRecord {
    std::string panel_type;
    std::string panel_id;
    IUIPanelNode* parent{nullptr};
    PanelLayoutRect rect{};
    bool visible{true};
};

class CPanoramaUIEngine final : public IPanoramaUIEngine {
public:
    CPanoramaUIEngine() noexcept = default;
    ~CPanoramaUIEngine() override = default;

    bool Init() override;
    void Shutdown() override;
    IUIPanelNode* CreatePanel(const char* panel_type, const char* panel_id, IUIPanelNode* parent) override;
    void RunFrame(float delta_seconds) override;
    std::uint32_t GetPanelCount() const override;

private:
    bool initialized_{false};
    double elapsed_time_{0.0};
    std::vector<std::unique_ptr<UIPanelRecord>> panels_;
};

} // namespace cs2::panorama
