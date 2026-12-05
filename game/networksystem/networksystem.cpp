#include "networksystem.hpp"

namespace cs2::networksystem {

bool CNetworkSystem::Init() {
    initialized_ = true;
    return true;
}

void CNetworkSystem::Shutdown() {
    initialized_ = false;
}

std::size_t CNetworkSystem::EncodeNetMessageHeader(
    std::uint32_t message_id,
    std::uint32_t payload_size,
    std::uint8_t* out_buf,
    std::size_t out_capacity) const {
    if (!initialized_ || out_buf == nullptr) {
        return 0;
    }

    auto write_varint = [&](std::uint32_t val, std::size_t& cursor) -> bool {
        do {
            if (cursor >= out_capacity) {
                return false;
            }
            std::uint8_t byte = static_cast<std::uint8_t>(val & 0x7Fu);
            val >>= 7;
            if (val != 0) {
                byte |= 0x80u;
            }
            out_buf[cursor++] = byte;
        } while (val != 0);
        return true;
    };

    std::size_t cursor = 0;
    if (!write_varint(message_id, cursor) || !write_varint(payload_size, cursor)) {
        return 0;
    }
    return cursor;
}

bool CNetworkSystem::DecodeVarInt32(
    const std::uint8_t* data,
    std::size_t size,
    std::uint32_t* out_value,
    std::size_t* out_bytes_read) const {
    if (data == nullptr || out_value == nullptr) {
        return false;
    }

    std::uint32_t result = 0;
    std::uint32_t shift = 0;
    std::size_t i = 0;
    while (i < size && i < 5) {
        const std::uint8_t byte = data[i++];
        result |= static_cast<std::uint32_t>(byte & 0x7Fu) << shift;
        if ((byte & 0x80u) == 0) {
            *out_value = result;
            if (out_bytes_read != nullptr) {
                *out_bytes_read = i;
            }
            return true;
        }
        shift += 7;
    }
    return false;
}

} // namespace cs2::networksystem
