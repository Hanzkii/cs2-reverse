#pragma once

// ============================================================================
// Source 2 Matchmaking Implementation Header (matchmaking.dll)
// Provenance:
//   CreateInterface:           matchmaking.dll @ 0x180108af0
//   BinaryProperties_GetValue: matchmaking.dll @ 0x18003e880
//   ExtractModuleMetadata:     matchmaking.dll @ 0x18003ed60
//   GetResourceManifests:      matchmaking.dll @ 0x180110660
//   InstallSchemaBindings:     matchmaking.dll @ 0x1801108b0
// ============================================================================

#include "../../sdk/include/matchmaking/imatchmaking.hpp"

namespace cs2::matchmaking {

class CMatchFramework final : public IMatchmaking {
public:
    CMatchFramework() noexcept = default;
    ~CMatchFramework() override = default;

    bool Init() override;
    void Shutdown() override;
    bool StartSearch(std::uint32_t region_id) override;
    void CancelSearch() override;
    bool AcceptMatch(std::uint64_t match_id) override;
    MatchSessionState GetSessionState() const override;
    MatchReservationInfo GetReservationInfo() const override;

    void OnMatchFound(std::uint64_t match_id, std::uint64_t server_steam_id, std::uint32_t ping_ms);
    void OnReservationConfirmed();

private:
    bool initialized_{false};
    MatchSessionState state_{MatchSessionState::Idle};
    MatchReservationInfo reservation_{};
};

} // namespace cs2::matchmaking
