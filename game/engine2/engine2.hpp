#pragma once

// ============================================================================
// Source 2 Engine2 Executive Implementation Header (engine2.dll)
// Provenance:
//   Source2Main:               engine2.dll @ 0x18020e0b0
//   BinaryProperties_GetValue: engine2.dll @ 0x180246740
//   ExtractModuleMetadata:     engine2.dll @ 0x180246be0
//   net_SetConVar Gatekeeper:  engine2.dll @ 0x1800825e0
//   CSVCMsgList_GameEvents:    engine2.dll @ 0x1802951d0
// ============================================================================

#include "../../sdk/include/engine2/iengine2.hpp"
#include <string>
#include <vector>

namespace cs2::engine2 {

class CEngine2Executive final : public IEngine2Executive {
public:
    CEngine2Executive() noexcept = default;
    ~CEngine2Executive() override = default;

    bool Init() override;
    void Shutdown() override;
    void ExecuteClientCmd(const char* cmd) override;
    void RunFrame(double delta_seconds) override;
    bool IsInGame() const override;
    EngineFrameMetrics GetFrameMetrics() const override;

    void SetInGame(bool in_game) noexcept { in_game_ = in_game; }
    [[nodiscard]] const std::vector<std::string>& GetCommandHistory() const noexcept { return cmd_history_; }

private:
    bool initialized_{false};
    bool in_game_{false};
    EngineFrameMetrics metrics_{};
    std::vector<std::string> cmd_history_;
};

} // namespace cs2::engine2
