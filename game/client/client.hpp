#pragma once

// ============================================================================
// Source 2 Client Game DLL Implementation Header (client.dll)
// Provenance:
//   CreateInterface:           client.dll @ 0x1819ce200
//   BinaryProperties_GetValue: client.dll @ 0x180c2cd20
//   ExtractModuleMetadata:     client.dll @ 0x180c2d520
//   GetResourceManifests:      client.dll @ 0x1819d9b80
//   InstallSchemaBindings:     client.dll @ 0x1819db960
// ============================================================================

#include "../../sdk/include/client/iclient_game.hpp"

namespace cs2::client {

class CSource2Client final : public ISource2ClientDLL {
public:
    CSource2Client() noexcept = default;
    ~CSource2Client() override = default;

    bool Init() override;
    void Shutdown() override;
    void FrameStageNotify(std::int32_t stage, float delta_seconds) override;
    void PredictCommand(const ClientPredictionFrame& cmd) override;
    std::int32_t GetLastCommandNumber() const override;

    [[nodiscard]] std::int32_t GetLastStage() const noexcept { return last_stage_; }
    [[nodiscard]] double GetClientTime() const noexcept { return client_time_; }

private:
    bool initialized_{false};
    std::int32_t last_stage_{0};
    double client_time_{0.0};
    ClientPredictionFrame last_cmd_{};
};

} // namespace cs2::client
