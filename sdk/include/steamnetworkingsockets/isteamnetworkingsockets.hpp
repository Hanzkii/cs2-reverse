#pragma once

// ============================================================================
// Source 2 SteamNetworkingSockets SDK Interface (steamnetworkingsockets.dll)
// Target Binary: steamnetworkingsockets.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::steamnetworkingsockets {

inline constexpr std::uint32_t SNS_SEND_UNRELIABLE = 0u;
inline constexpr std::uint32_t SNS_SEND_RELIABLE = 8u;

enum class ConnectionState : std::uint32_t {
    None = 0,
    Connecting = 1,
    FindingRoute = 2,
    Connected = 3,
    ClosedByPeer = 4,
    ProblemDetectedLocally = 5
};

using HSteamNetConnection = std::uint32_t;
using HSteamListenSocket = std::uint32_t;

struct SteamNetConnectionStatus {
    ConnectionState state{ConnectionState::None};
    std::uint32_t ping_ms{0};
    float quality_local{1.0f};
    float quality_remote{1.0f};
};

/// Pure virtual interface for `SteamNetworkingSockets_LibV12` (`steamnetworkingsockets.dll`).
class ISteamNetworkingSockets {
public:
    virtual ~ISteamNetworkingSockets() = default;

    /// Initializes Steam Datagram Relay (SDR) client/server transport.
    virtual bool Init(std::uint32_t app_id) = 0;

    /// Shuts down SDR sockets and releases encrypted session keys.
    virtual void Shutdown() = 0;

    /// Opens an outbound connection handle.
    virtual HSteamNetConnection ConnectByIPAddress(std::uint32_t ipv4, std::uint16_t port) = 0;

    /// Closes an active connection handle.
    virtual bool CloseConnection(HSteamNetConnection conn) = 0;

    /// Pumps socket polling (`SteamNetworkingSockets_Poll`).
    virtual void RunCallbacks() = 0;

    /// Queries connection status and SDR ping telemetry.
    virtual bool GetConnectionStatus(HSteamNetConnection conn, SteamNetConnectionStatus* out_status) const = 0;
};

} // namespace cs2::steamnetworkingsockets
