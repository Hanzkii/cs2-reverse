#pragma once

// ============================================================================
// Source 2 Matchmaking SDK Interface (matchmaking.dll)
// Target Binary: matchmaking.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::matchmaking {

inline constexpr const char* MATCHMAKING_INTERFACE_VERSION = "Matchmaking001";

enum class MatchSessionState : std::uint32_t {
    Idle = 0,
    Searching = 1,
    ConfirmingMatch = 2,
    ReservingServer = 3,
    Connected = 4,
    Failed = 5
};

struct MatchReservationInfo {
    std::uint64_t match_id{0};
    std::uint64_t server_steam_id{0};
    std::uint32_t region_id{0};
    std::uint32_t ping_ms{0};
    bool ready_confirmed{false};
};

/// Pure virtual interface for Source 2 `Matchmaking001` (`matchmaking.dll`).
class IMatchmaking {
public:
    virtual ~IMatchmaking() = default;

    /// Initializes matchmaking session state machine and GC message handlers.
    virtual bool Init() = 0;

    /// Shuts down active lobbies and server reservation state.
    virtual void Shutdown() = 0;

    /// Starts a matchmaking queue search for the specified region.
    virtual bool StartSearch(std::uint32_t region_id) = 0;

    /// Cancels an active matchmaking search.
    virtual void CancelSearch() = 0;

    /// Accepts a pending match reservation prompt.
    virtual bool AcceptMatch(std::uint64_t match_id) = 0;

    /// Returns current matchmaking state.
    virtual MatchSessionState GetSessionState() const = 0;

    /// Returns active reservation telemetry.
    virtual MatchReservationInfo GetReservationInfo() const = 0;
};

} // namespace cs2::matchmaking
