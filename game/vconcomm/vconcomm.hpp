#pragma once

#include "../../sdk/include/vconcomm/ivconcomm.hpp"
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace cs2::vconcomm {

struct VConPacket_t {
    uint32_t m_nFourCC{0};
    uint16_t m_nVersion{VCON_PROTO_V212};
    uint16_t m_nFlags{0};
    std::vector<uint8_t> m_Payload;

    std::vector<uint8_t> Serialize() const;
    static bool DeserializeHeader(const uint8_t* pBytes, size_t nByteCount, VConPacketHeader_t& outHeader);
};

struct VConPacketHandlerEntry_t {
    VConPacketHandlerFn_t m_pfnHandler{nullptr};
    void* m_pUserData{nullptr};
};

class CVConSocketThread {
public:
    explicit CVConSocketThread(uint32_t nPeerIPv4 = 0x7F000001u, uint64_t nConnectTime = 0);
    virtual ~CVConSocketThread() = default;

    void EnqueueSendPacket(VConPacket_t packet);
    void EnqueueRecvPacket(VConPacket_t packet);
    bool TryPopSendPacket(VConPacket_t& outPacket);
    bool TryPopRecvPacket(VConPacket_t& outPacket);
    void DrainQueues();

    uint32_t GetPeerIPv4() const { return m_nPeerIPv4; }
    bool     IsLoopback() const { return m_nPeerIPv4 == 0x7F000001u; }
    uint64_t GetConnectTime() const { return m_nConnectTime; }

private:
    std::mutex m_QueueMutex;
    std::deque<VConPacket_t> m_RecvQueue; // Binary offset +0x70 (CTSQueue)
    std::deque<VConPacket_t> m_SendQueue; // Binary offset +0xb0 (CTSQueue)
    uint32_t m_nPeerIPv4{0};              // Binary offset +0x114
    uint64_t m_nConnectTime{0};           // Binary offset +0x118
};

class CVConComm final : public IVConComm {
public:
    CVConComm() = default;
    ~CVConComm() override = default;

    bool Connect(void* (*factory)(const char*, int*)) override;
    void Disconnect() override;
    int  Init() override;
    void Shutdown() override;

    bool StartListening(uint16_t nPort = VCON_DEFAULT_PORT, int32_t nMaxClients = 1) override;
    void StopListening() override;
    void RegisterPacketHandler(uint32_t nFourCC, VConPacketHandlerFn_t pfnHandler, void* pUserData = nullptr) override;
    void BroadcastPacket(uint32_t nFourCC, uint16_t nVersion, const uint8_t* pPayload, uint32_t nPayloadSize) override;
    void ClearBufferedLogs() override;

    // Packet builders matching CVConPacket::Build* in vconcomm.dll
    static VConPacket_t BuildAppInfo(const std::string& appName, uint32_t nPid, uint32_t nModuleCRC32);
    static VConPacket_t BuildAddonList(const std::vector<std::string>& addons);
    static VConPacket_t BuildCommand(const std::string& commandText);
    static VConPacket_t BuildPing();
    static VConPacket_t BuildPong();

    void BufferPrintLog(const std::string& channel, const std::string& message);
    void DispatchIncomingPacket(const VConPacket_t& packet);

    uint16_t GetPort() const { return m_nPort; }
    int32_t  GetMaxConnections() const { return m_nMaxConnections; }
    size_t   GetBufferedLogBytes() const { return m_nBufferedLogBytes; }
    size_t   GetClientCount() const { return m_Clients.size(); }

private:
    void* (*m_pFactory)(const char*, int*){nullptr};
    std::vector<CVConSocketThread*> m_Clients;                 // +0x488
    std::mutex m_HandlerMutex;                                 // +0x4d8
    std::map<uint32_t, VConPacketHandlerEntry_t> m_Handlers;   // +0x4b0 (CUtlRBTree)
    std::mutex m_LogBufferMutex;                               // +0x508
    std::deque<VConPacket_t> m_BufferedPrintLogs;              // +0x4e8
    size_t   m_nBufferedLogBytes{0};
    uint32_t m_nLogBufferLimit{VCON_DEFAULT_LOG_CAP};          // +0x524 (0xc80000)
    uint16_t m_nPort{VCON_DEFAULT_PORT};                       // +0x51c (29000)
    int32_t  m_nMaxConnections{1};                             // +0x520 (clamped [1, 20])
    uint32_t m_nModuleCRC32{0};                                // +0x52c
    bool     m_bListening{false};
    std::vector<std::string> m_ActiveAddons;                   // +0x550
};

} // namespace cs2::vconcomm
