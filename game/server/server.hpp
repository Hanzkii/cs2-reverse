#pragma once

// ============================================================================
// Source 2 Server Game DLL Implementation Header (server.dll)
// Provenance:
//   CreateInterface:           server.dll @ 0x1816968d0
//   BinaryProperties_GetValue: server.dll @ 0x180fe9c10
//   ExtractModuleMetadata:     server.dll @ 0x180fea390
//   GetResourceManifests:      server.dll @ 0x1816a3670
//   InstallSchemaBindings:     server.dll @ 0x1816a5710
// ============================================================================

#include "../../sdk/include/server/iserver_game.hpp"

namespace cs2::server {

class CSource2Server final : public ISource2ServerDLL {
public:
    CSource2Server() noexcept = default;
    ~CSource2Server() override = default;

    bool DLLInit() override;
    void DLLShutdown() override;
    void GameFrame(bool simulating) override;
    ServerTickInfo GetTickInfo() const override;

    void SetActivePlayerCount(std::uint32_t count) noexcept { tick_info_.active_players = count; }

private:
    bool initialized_{false};
    ServerTickInfo tick_info_{};
};

} // namespace cs2::server
