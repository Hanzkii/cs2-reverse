#pragma once

// ============================================================================
// Source 2 Panorama UI Client Implementation Header (panoramauiclient.dll)
// Provenance:
//   CreateInterface:           panoramauiclient.dll @ 0x1801ab2a0
//   BinaryProperties_GetValue: panoramauiclient.dll @ 0x180016df0
//   ExtractModuleMetadata:     panoramauiclient.dll @ 0x1800172d0
//   GetResourceManifests:      panoramauiclient.dll @ 0x1801b5610
//   InstallSchemaBindings:     panoramauiclient.dll @ 0x1801b5860
// ============================================================================

#include "../../sdk/include/panoramauiclient/ipanoramauiclient.hpp"

namespace cs2::panoramauiclient {

class CPanoramaUIClient final : public IPanoramaUIClient {
public:
    CPanoramaUIClient() noexcept = default;
    ~CPanoramaUIClient() override = default;

    bool Init() override;
    void Shutdown() override;
    void RunFrame(float delta_seconds) override;
    PanoramaInputResult DispatchCursorEvent(const PanoramaCursorPos& pos, std::uint32_t button_mask) override;

    [[nodiscard]] std::uint64_t GetFrameCount() const noexcept { return frame_count_; }
    [[nodiscard]] PanoramaCursorPos GetLastCursorPos() const noexcept { return last_cursor_; }

private:
    bool initialized_{false};
    bool overlay_visible_{true};
    std::uint64_t frame_count_{0};
    double ui_time_{0.0};
    PanoramaCursorPos last_cursor_{};
};

} // namespace cs2::panoramauiclient
