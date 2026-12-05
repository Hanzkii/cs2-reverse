#pragma once

// ============================================================================
// Source 2 Network System SDK Interface (networksystem.dll)
// Target Binary: networksystem.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstddef>
#include <cstdint>

namespace cs2::networksystem {

inline constexpr const char* NETWORKSYSTEM_INTERFACE_VERSION = "NetworkSystemVersion001";

struct NetMessageFrame {
    std::uint32_t message_id{0};
    std::uint32_t payload_size{0};
    const std::uint8_t* payload{nullptr};
};

/// Pure virtual interface for Source 2 `NetworkSystemVersion001` (`networksystem.dll`).
class INetworkSystem {
public:
    virtual ~INetworkSystem() = default;

    /// Initializes network serializer registries, Huffman tables, and channel pools.
    virtual bool Init() = 0;

    /// Shuts down active network channels and serializer tables.
    virtual void Shutdown() = 0;

    /// Encodes a variable-bit NetMessage ID + LEB128 VarInt32 length into a wire buffer.
    virtual std::size_t EncodeNetMessageHeader(
        std::uint32_t message_id,
        std::uint32_t payload_size,
        std::uint8_t* out_buf,
        std::size_t out_capacity) const = 0;

    /// Decodes a LEB128 VarInt32 from a wire byte stream.
    virtual bool DecodeVarInt32(
        const std::uint8_t* data,
        std::size_t size,
        std::uint32_t* out_value,
        std::size_t* out_bytes_read) const = 0;
};

} // namespace cs2::networksystem
