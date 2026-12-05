#include "steamnetworkingsockets.hpp"

namespace cs2::steamnetworkingsockets {

bool CSteamNetworkingSockets::Init(std::uint32_t app_id) {
    app_id_ = (app_id != 0u) ? app_id : 730u;
    initialized_ = true;
    return true;
}

void CSteamNetworkingSockets::Shutdown() {
    connections_.clear();
    initialized_ = false;
}

HSteamNetConnection CSteamNetworkingSockets::ConnectByIPAddress(std::uint32_t /*ipv4*/, std::uint16_t /*port*/) {
    if (!initialized_) {
        return 0u;
    }
    const HSteamNetConnection handle = next_handle_++;
    SteamNetConnectionStatus st{};
    st.state = ConnectionState::Connecting;
    st.ping_ms = 0;
    connections_[handle] = st;
    return handle;
}

bool CSteamNetworkingSockets::CloseConnection(HSteamNetConnection conn) {
    return connections_.erase(conn) > 0;
}

void CSteamNetworkingSockets::RunCallbacks() {
    if (!initialized_) {
        return;
    }
    for (auto& [handle, status] : connections_) {
        if (status.state == ConnectionState::Connecting) {
            status.state = ConnectionState::Connected;
            status.ping_ms = 24;
        }
    }
}

bool CSteamNetworkingSockets::GetConnectionStatus(
    HSteamNetConnection conn,
    SteamNetConnectionStatus* out_status) const {
    if (out_status == nullptr) {
        return false;
    }
    const auto it = connections_.find(conn);
    if (it == connections_.end()) {
        return false;
    }
    *out_status = it->second;
    return true;
}

} // namespace cs2::steamnetworkingsockets
