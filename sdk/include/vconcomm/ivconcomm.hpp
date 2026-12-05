#pragma once

#include <cstdint>
#include <cstddef>

namespace cs2::vconcomm {

// Exported AppSystem interface identifier in vconcomm.dll
inline constexpr const char* VCONCOMM_INTERFACE_VERSION = "VConComm001";

// Default TCP listening port and limits observed in CVConComm (0x18003c750)
inline constexpr uint16_t VCON_DEFAULT_PORT         = 29000;      // 0x7148
inline constexpr int32_t  VCON_MIN_CONNECTIONS      = 1;
inline constexpr int32_t  VCON_MAX_CONNECTIONS      = 20;
inline constexpr uint32_t VCON_MAX_PACKET_BYTES     = 0x00800000; // 8 MB (bypassed on 127.0.0.1 with flag=1)
inline constexpr uint32_t VCON_DEFAULT_LOG_CAP      = 0x00c80000; // ~12.5 MB circular PRNT buffer

// Protocol versions
inline constexpr uint16_t VCON_PROTO_V212           = 0x00d4;     // Standard v0xd4 telemetry packets
inline constexpr uint16_t VCON_PROTO_PING           = 0x0001;     // PING / PONG keepalive
inline constexpr uint16_t VCON_PROTO_KV3            = 0x0002;     // CVRB KeyValues3 ConVar browser

// 4-byte FourCC packet identifiers (big-endian on wire)
inline constexpr uint32_t FOURCC_AINF = 0x41494E46u; // "AINF" - App info
inline constexpr uint32_t FOURCC_ADON = 0x41444F4Eu; // "ADON" - Active addon list
inline constexpr uint32_t FOURCC_CHAN = 0x4348414Eu; // "CHAN" - Logging channels
inline constexpr uint32_t FOURCC_MODM = 0x4D4F444Du; // "MODM" - Module mapping
inline constexpr uint32_t FOURCC_SVMI = 0x53564D49u; // "SVMI" - Server/module info
inline constexpr uint32_t FOURCC_SVME = 0x53564D45u; // "SVME" - Server/module event
inline constexpr uint32_t FOURCC_PRNT = 0x50524E54u; // "PRNT" - Console log print
inline constexpr uint32_t FOURCC_CMND = 0x434D4E44u; // "CMND" - Console command ("clear", "clearall", "vc_exit")
inline constexpr uint32_t FOURCC_CVRB = 0x43565242u; // "CVRB" - KV3 ConVar browser (m_vecDetails)
inline constexpr uint32_t FOURCC_VFCS = 0x56464353u; // "VFCS" - VConsole focus
inline constexpr uint32_t FOURCC_USRN = 0x5553524Eu; // "USRN" - User notification
inline constexpr uint32_t FOURCC_PING = 0x50494E47u; // "PING" - Keepalive request
inline constexpr uint32_t FOURCC_PONG = 0x504F4E47u; // "PONG" - Keepalive response
inline constexpr uint32_t FOURCC_ACTV = 0x41435456u; // "ACTV" - Window active
inline constexpr uint32_t FOURCC_ANOF = 0x414E4F46u; // "ANOF" - Window inactive

// 12-byte Big-Endian VConsole2 Wire Header
#pragma pack(push, 1)
struct VConPacketHeader_t {
    uint32_t m_nFourCC{0};        // +0x00: 4B FourCC
    uint16_t m_nVersion{0};       // +0x04: 2B big-endian protocol version
    uint32_t m_nTotalLength{0};   // +0x06: 4B big-endian total packet size (including 12B header)
    uint16_t m_nFlags{0};         // +0x0A: 2B big-endian flags (0 or 1 for loopback large-packet bypass)
};
#pragma pack(pop)
static_assert(sizeof(VConPacketHeader_t) == 12);

using VConPacketHandlerFn_t = void(*)(uint32_t nFourCC, const uint8_t* pPayload, uint32_t nPayloadSize, void* pUserData);

class IVConComm {
public:
    virtual ~IVConComm() = default;
    virtual bool Connect(void* (*factory)(const char*, int*)) = 0;
    virtual void Disconnect() = 0;
    virtual int  Init() = 0;
    virtual void Shutdown() = 0;

    virtual bool StartListening(uint16_t nPort = VCON_DEFAULT_PORT, int32_t nMaxClients = 1) = 0;
    virtual void StopListening() = 0;
    virtual void RegisterPacketHandler(uint32_t nFourCC, VConPacketHandlerFn_t pfnHandler, void* pUserData = nullptr) = 0;
    virtual void BroadcastPacket(uint32_t nFourCC, uint16_t nVersion, const uint8_t* pPayload, uint32_t nPayloadSize) = 0;
    virtual void ClearBufferedLogs() = 0;
};

} // namespace cs2::vconcomm
