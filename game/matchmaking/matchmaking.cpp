#include "matchmaking.hpp"

namespace cs2::matchmaking {

bool CMatchFramework::Init() {
    initialized_ = true;
    state_ = MatchSessionState::Idle;
    reservation_ = {};
    return true;
}

void CMatchFramework::Shutdown() {
    state_ = MatchSessionState::Idle;
    reservation_ = {};
    initialized_ = false;
}

bool CMatchFramework::StartSearch(std::uint32_t region_id) {
    if (!initialized_) {
        return false;
    }
    reservation_ = {};
    reservation_.region_id = region_id;
    state_ = MatchSessionState::Searching;
    return true;
}

void CMatchFramework::CancelSearch() {
    if (state_ == MatchSessionState::Searching || state_ == MatchSessionState::ConfirmingMatch) {
        state_ = MatchSessionState::Idle;
        reservation_ = {};
    }
}

void CMatchFramework::OnMatchFound(
    std::uint64_t match_id,
    std::uint64_t server_steam_id,
    std::uint32_t ping_ms) {
    if (state_ != MatchSessionState::Searching) {
        return;
    }
    reservation_.match_id = match_id;
    reservation_.server_steam_id = server_steam_id;
    reservation_.ping_ms = ping_ms;
    reservation_.ready_confirmed = false;
    state_ = MatchSessionState::ConfirmingMatch;
}

bool CMatchFramework::AcceptMatch(std::uint64_t match_id) {
    if (state_ != MatchSessionState::ConfirmingMatch || reservation_.match_id != match_id) {
        return false;
    }
    reservation_.ready_confirmed = true;
    state_ = MatchSessionState::ReservingServer;
    return true;
}

void CMatchFramework::OnReservationConfirmed() {
    if (state_ == MatchSessionState::ReservingServer) {
        state_ = MatchSessionState::Connected;
    }
}

MatchSessionState CMatchFramework::GetSessionState() const {
    return state_;
}

MatchReservationInfo CMatchFramework::GetReservationInfo() const {
    return reservation_;
}

} // namespace cs2::matchmaking
