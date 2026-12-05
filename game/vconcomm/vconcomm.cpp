#include "vconcomm.hpp"
#include <algorithm>
#include <cstring>

namespace cs2::vconcomm {

namespace {

inline void WriteBE32(uint8_t* dst, uint32_t v) {
    dst[0] = static_cast<uint8_t>((v >> 24) & 0xFF);
    dst[1] = static_cast<uint8_t>((v >> 16) & 0xFF);
    dst[2] = static_cast<uint8_t>((v >> 8) & 0xFF);
    dst[3] = static_cast<uint8_t>(v & 0xFF);
}

inline void WriteBE16(uint8_t* dst, uint16_t v) {
    dst[0] = static_cast<uint8_t>((v >> 8) & 0xFF);
    dst[1] = static_cast<uint8_t>(v & 0xFF);
}

inline uint32_t ReadBE32(const uint8_t* src) {
    return (static_cast<uint32_t>(src[0]) << 24) |
           (static_cast<uint32_t>(src[1]) << 16) |
           (static_cast<uint32_t>(src[2]) << 8)  |
           static_cast<uint32_t>(src[3]);
}

inline uint16_t ReadBE16(const uint8_t* src) {
    return static_cast<uint16_t>((static_cast<uint16_t>(src[0]) << 8) | src[1]);
}

} // namespace

std::vector<uint8_t> VConPacket_t::Serialize() const {
    const uint32_t totalLen = static_cast<uint32_t>(sizeof(VConPacketHeader_t) + m_Payload.size());
    std::vector<uint8_t> out(totalLen);
    WriteBE32(out.data() + 0, m_nFourCC);
    WriteBE16(out.data() + 4, m_nVersion);
    WriteBE32(out.data() + 6, totalLen);
    WriteBE16(out.data() + 10, m_nFlags);
    if (!m_Payload.empty()) {
        std::memcpy(out.data() + sizeof(VConPacketHeader_t), m_Payload.data(), m_Payload.size());
    }
    return out;
}

bool VConPacket_t::DeserializeHeader(const uint8_t* pBytes, size_t nByteCount, VConPacketHeader_t& outHeader) {
    if (!pBytes || nByteCount < sizeof(VConPacketHeader_t)) {
        return false;
    }
    outHeader.m_nFourCC      = ReadBE32(pBytes + 0);
    outHeader.m_nVersion     = ReadBE16(pBytes + 4);
    outHeader.m_nTotalLength = ReadBE32(pBytes + 6);
    outHeader.m_nFlags       = ReadBE16(pBytes + 10);
    if (outHeader.m_nTotalLength < sizeof(VConPacketHeader_t)) {
        return false;
    }
    if (outHeader.m_nTotalLength > VCON_MAX_PACKET_BYTES && outHeader.m_nFlags != 1) {
        return false;
    }
    return true;
}

CVConSocketThread::CVConSocketThread(uint32_t nPeerIPv4, uint64_t nConnectTime)
    : m_nPeerIPv4(nPeerIPv4), m_nConnectTime(nConnectTime) {}

void CVConSocketThread::EnqueueSendPacket(VConPacket_t packet) {
    std::lock_guard<std::mutex> lock(m_QueueMutex);
    m_SendQueue.push_back(std::move(packet));
}

void CVConSocketThread::EnqueueRecvPacket(VConPacket_t packet) {
    std::lock_guard<std::mutex> lock(m_QueueMutex);
    m_RecvQueue.push_back(std::move(packet));
}

bool CVConSocketThread::TryPopSendPacket(VConPacket_t& outPacket) {
    std::lock_guard<std::mutex> lock(m_QueueMutex);
    if (m_SendQueue.empty()) {
        return false;
    }
    outPacket = std::move(m_SendQueue.front());
    m_SendQueue.pop_front();
    return true;
}

bool CVConSocketThread::TryPopRecvPacket(VConPacket_t& outPacket) {
    std::lock_guard<std::mutex> lock(m_QueueMutex);
    if (m_RecvQueue.empty()) {
        return false;
    }
    outPacket = std::move(m_RecvQueue.front());
    m_RecvQueue.pop_front();
    return true;
}

void CVConSocketThread::DrainQueues() {
    std::lock_guard<std::mutex> lock(m_QueueMutex);
    m_RecvQueue.clear();
    m_SendQueue.clear();
}

bool CVConComm::Connect(void* (*factory)(const char*, int*)) {
    m_pFactory = factory;
    return m_pFactory != nullptr;
}

void CVConComm::Disconnect() {
    StopListening();
    m_pFactory = nullptr;
}

int CVConComm::Init() {
    return 1;
}

void CVConComm::Shutdown() {
    StopListening();
    ClearBufferedLogs();
    std::lock_guard<std::mutex> lock(m_HandlerMutex);
    m_Handlers.clear();
}

bool CVConComm::StartListening(uint16_t nPort, int32_t nMaxClients) {
    m_nPort = nPort;
    m_nMaxConnections = std::clamp(nMaxClients, VCON_MIN_CONNECTIONS, VCON_MAX_CONNECTIONS);
    m_bListening = true;
    return true;
}

void CVConComm::StopListening() {
    m_bListening = false;
    for (CVConSocketThread* client : m_Clients) {
        if (client) {
            client->DrainQueues();
            delete client;
        }
    }
    m_Clients.clear();
}

void CVConComm::RegisterPacketHandler(uint32_t nFourCC, VConPacketHandlerFn_t pfnHandler, void* pUserData) {
    std::lock_guard<std::mutex> lock(m_HandlerMutex);
    m_Handlers[nFourCC] = VConPacketHandlerEntry_t{pfnHandler, pUserData};
}

void CVConComm::BroadcastPacket(uint32_t nFourCC, uint16_t nVersion, const uint8_t* pPayload, uint32_t nPayloadSize) {
    VConPacket_t pkt;
    pkt.m_nFourCC  = nFourCC;
    pkt.m_nVersion = nVersion;
    if (pPayload && nPayloadSize > 0) {
        pkt.m_Payload.assign(pPayload, pPayload + nPayloadSize);
    }
    for (CVConSocketThread* client : m_Clients) {
        if (client) {
            client->EnqueueSendPacket(pkt);
        }
    }
}

void CVConComm::ClearBufferedLogs() {
    std::lock_guard<std::mutex> lock(m_LogBufferMutex);
    m_BufferedPrintLogs.clear();
    m_nBufferedLogBytes = 0;
}

void CVConComm::BufferPrintLog(const std::string& channel, const std::string& message) {
    VConPacket_t pkt;
    pkt.m_nFourCC  = FOURCC_PRNT;
    pkt.m_nVersion = VCON_PROTO_V212;
    pkt.m_Payload.reserve(channel.size() + message.size() + 2);
    pkt.m_Payload.insert(pkt.m_Payload.end(), channel.begin(), channel.end());
    pkt.m_Payload.push_back('\0');
    pkt.m_Payload.insert(pkt.m_Payload.end(), message.begin(), message.end());
    pkt.m_Payload.push_back('\0');

    const size_t pktBytes = sizeof(VConPacketHeader_t) + pkt.m_Payload.size();
    std::lock_guard<std::mutex> lock(m_LogBufferMutex);
    while (!m_BufferedPrintLogs.empty() && (m_nBufferedLogBytes + pktBytes > m_nLogBufferLimit)) {
        const size_t frontBytes = sizeof(VConPacketHeader_t) + m_BufferedPrintLogs.front().m_Payload.size();
        m_nBufferedLogBytes = (m_nBufferedLogBytes >= frontBytes) ? (m_nBufferedLogBytes - frontBytes) : 0;
        m_BufferedPrintLogs.pop_front();
    }
    m_nBufferedLogBytes += pktBytes;
    m_BufferedPrintLogs.push_back(std::move(pkt));
}

void CVConComm::DispatchIncomingPacket(const VConPacket_t& packet) {
    VConPacketHandlerEntry_t entry{};
    {
        std::lock_guard<std::mutex> lock(m_HandlerMutex);
        auto it = m_Handlers.find(packet.m_nFourCC);
        if (it == m_Handlers.end() || !it->second.m_pfnHandler) {
            return;
        }
        entry = it->second;
    }
    entry.m_pfnHandler(
        packet.m_nFourCC,
        packet.m_Payload.empty() ? nullptr : packet.m_Payload.data(),
        static_cast<uint32_t>(packet.m_Payload.size()),
        entry.m_pUserData);
}

VConPacket_t CVConComm::BuildAppInfo(const std::string& appName, uint32_t nPid, uint32_t nModuleCRC32) {
    VConPacket_t pkt;
    pkt.m_nFourCC  = FOURCC_AINF;
    pkt.m_nVersion = VCON_PROTO_V212;
    pkt.m_Payload.resize(8 + appName.size() + 1);
    WriteBE32(pkt.m_Payload.data() + 0, nPid);
    WriteBE32(pkt.m_Payload.data() + 4, nModuleCRC32);
    std::memcpy(pkt.m_Payload.data() + 8, appName.data(), appName.size());
    pkt.m_Payload[8 + appName.size()] = '\0';
    return pkt;
}

VConPacket_t CVConComm::BuildAddonList(const std::vector<std::string>& addons) {
    VConPacket_t pkt;
    pkt.m_nFourCC  = FOURCC_ADON;
    pkt.m_nVersion = VCON_PROTO_V212;
    for (const auto& addon : addons) {
        pkt.m_Payload.insert(pkt.m_Payload.end(), addon.begin(), addon.end());
        pkt.m_Payload.push_back('\0');
    }
    return pkt;
}

VConPacket_t CVConComm::BuildCommand(const std::string& commandText) {
    VConPacket_t pkt;
    pkt.m_nFourCC  = FOURCC_CMND;
    pkt.m_nVersion = VCON_PROTO_V212;
    pkt.m_Payload.assign(commandText.begin(), commandText.end());
    pkt.m_Payload.push_back('\0');
    return pkt;
}

VConPacket_t CVConComm::BuildPing() {
    VConPacket_t pkt;
    pkt.m_nFourCC  = FOURCC_PING;
    pkt.m_nVersion = VCON_PROTO_PING;
    return pkt;
}

VConPacket_t CVConComm::BuildPong() {
    VConPacket_t pkt;
    pkt.m_nFourCC  = FOURCC_PONG;
    pkt.m_nVersion = VCON_PROTO_PING;
    return pkt;
}

} // namespace cs2::vconcomm
