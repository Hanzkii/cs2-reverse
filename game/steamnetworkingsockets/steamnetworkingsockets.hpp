#pragma once

// ============================================================================
// Source 2 SteamNetworkingSockets Implementation Header
// Provenance:
//   SteamNetworkingSockets_LibV12: steamnetworkingsockets.dll @ 0x18007fc40
//   SteamNetworkingUtils_LibV4:    steamnetworkingsockets.dll @ 0x18007f8d0
//   SteamDatagramClient_Init:      steamnetworkingsockets.dll @ 0x18007f920
//   SteamDatagramServer_Init:      steamnetworkingsockets.dll @ 0x18007f9d0
//   SteamNetworkingSockets_Poll:   steamnetworkingsockets.dll @ 0x1800d12f0
// ============================================================================

#include "../../sdk/include/steamnetworkingsockets/isteamnetworkingsockets.hpp"
#include <unordered_map>

namespace cs2::steamnetworkingsockets {

class CSteamNetworkingSockets final : public ISteamNetworkingSockets {
public:
    CSteamNetworkingSockets() noexcept = default;
    ~CSteamNetworkingSockets() override = default;

    bool Init(std::uint32_t app_id) override;
    void Shutdown() override;
    HSteamNetConnection ConnectByIPAddress(std::uint32_t ipv4, std::uint16_t port) override;
    bool CloseConnection(HSteamNetConnection conn) override;
    void RunCallbacks() override;
    bool GetConnectionStatus(HSteamNetConnection conn, SteamNetConnectionStatus* out_status) const override;

    [[nodiscard]] std::uint32_t GetAppId() const noexcept { return app_id_; }

private:
    bool initialized_{false};
    std::uint32_t app_id_{730};
    HSteamNetConnection next_handle_{1};
    std::unordered_map<HSteamNetConnection, SteamNetConnectionStatus> connections_;
};

} // namespace cs2::steamnetworkingsockets
