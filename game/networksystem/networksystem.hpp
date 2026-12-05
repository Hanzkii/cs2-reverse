#pragma once

// ============================================================================
// Source 2 Network System Implementation Header (networksystem.dll)
// Provenance:
//   CreateInterface:           networksystem.dll @ 0x1801c8140
//   BinaryProperties_GetValue: networksystem.dll @ 0x180117d00
//   ExtractModuleMetadata:     networksystem.dll @ 0x1801181e0
//   InstallSchemaBindings:     networksystem.dll @ 0x1801d4a50
//   GetResourceManifests:      networksystem.dll @ 0x1801d4e70
//   ReadVarInt32:              networksystem.dll @ 0x1801bf770
//   WriteVarInt32:             networksystem.dll @ 0x1801c0760
// ============================================================================

#include "../../sdk/include/networksystem/inetworksystem.hpp"

namespace cs2::networksystem {

class CNetworkSystem final : public INetworkSystem {
public:
    CNetworkSystem() noexcept = default;
    ~CNetworkSystem() override = default;

    bool Init() override;
    void Shutdown() override;
    std::size_t EncodeNetMessageHeader(
        std::uint32_t message_id,
        std::uint32_t payload_size,
        std::uint8_t* out_buf,
        std::size_t out_capacity) const override;
    bool DecodeVarInt32(
        const std::uint8_t* data,
        std::size_t size,
        std::uint32_t* out_value,
        std::size_t* out_bytes_read) const override;

private:
    bool initialized_{false};
};

} // namespace cs2::networksystem
