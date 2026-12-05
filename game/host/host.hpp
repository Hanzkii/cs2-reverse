#pragma once

// ============================================================================
// Source 2 Host Implementation Header (host.dll)
// Provenance:
//   CreateInterface:           host.dll @ 0x1800c44c0
//   BinaryProperties_GetValue: host.dll @ 0x18001f6b0
//   ExtractModuleMetadata:     host.dll @ 0x18001fb90
//   InstallSchemaBindings:     host.dll @ 0x1800cd480
//   GetResourceManifests:      host.dll @ 0x1800cd8a0
// ============================================================================

#include "../../sdk/include/host/ihost.hpp"

namespace cs2::host {

class CHost final : public IHost {
public:
    CHost() noexcept = default;
    ~CHost() override = default;

    bool Init() override;
    void Shutdown() override;
    void RunFrame(double delta_seconds) override;
    void SetFpsMax(float fps_max) override;
    HostRunState GetRunState() const override;
    HostFrameParams GetFrameParams() const override;

    void BeginMapLoad();
    void EndMapLoad();

private:
    HostRunState state_{HostRunState::Idle};
    HostFrameParams params_{};
};

} // namespace cs2::host
