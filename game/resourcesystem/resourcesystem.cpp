#include "resourcesystem.hpp"
#include <algorithm>
#include <cstring>

namespace cs2::resourcesystem {

bool CResourceSystem::Connect(void* (*factory)(const char*, int*)) {
    m_pFactory = factory;
    return m_pFactory != nullptr;
}

void CResourceSystem::Disconnect() {
    m_pFactory = nullptr;
}

int CResourceSystem::Init() {
    if (m_bInitialized) {
        return 1;
    }
    // In resourcesystem.dll (0x180014ba0): registers built-in type IDs
    // vrmanager (0x6e616d7276), vtest (0x7473657476), vdata (0x6174616476)
    RegisterResourceType(0x6e616d7276ull, "vrmanager", nullptr);
    RegisterResourceType(0x7473657476ull, "vtest", nullptr);
    RegisterResourceType(0x6174616476ull, "vdata", nullptr);
    m_bInitialized = true;
    return 1;
}

void CResourceSystem::Shutdown() {
    m_PendingUnloadQueue.clear();
    for (auto& shard : m_NamedShards) {
        shard.clear();
    }
    m_TypeSlots.clear();
    m_bInitialized = false;
}

void* CResourceSystem::RegisterResourceType(uint64_t nTypeId, const char* pszExt, void* pTypeManager) {
    for (auto& slot : m_TypeSlots) {
        if (slot.m_nTypeId == nTypeId) {
            slot.m_pTypeManager = pTypeManager;
            slot.m_bHasTypeManager = (pTypeManager != nullptr);
            return &slot;
        }
    }
    if (m_TypeSlots.size() >= RESOURCE_MAX_TYPE_SLOTS) {
        return nullptr;
    }
    ResourceTypeSlot_t slot{};
    slot.m_nTypeId = nTypeId;
    slot.m_Extension = pszExt ? pszExt : "";
    slot.m_pTypeManager = pTypeManager;
    slot.m_bHasTypeManager = (pTypeManager != nullptr);
    m_TypeSlots.push_back(std::move(slot));
    return &m_TypeSlots.back();
}

uint64_t CResourceSystem::FindOrCreateResource(const char* pszResourceName) {
    if (!pszResourceName || pszResourceName[0] == '\0') {
        return 0;
    }
    std::string normalized(pszResourceName);
    std::replace(normalized.begin(), normalized.end(), '\\', '/');

    const uint64_t fnv = [&]() {
        uint64_t h = 0xcbf29ce484222325ull;
        for (unsigned char c : normalized) {
            h ^= c;
            h *= 0x100000001b3ull;
        }
        return h;
    }();
    const size_t shardIdx = ShardIndexForHash(fnv);
    auto& shard = m_NamedShards[shardIdx];
    auto it = shard.find(normalized);
    if (it != shard.end()) {
        ++it->second.m_nRefCount;
        return it->second.m_nHandleId;
    }

    ResourceRecord_t rec{};
    rec.m_nHandleId = (fnv & 0xFFFFFFFFFFFFFFFCull) | shardIdx;
    rec.m_NormalizedName = normalized;
    rec.m_nRefCount = 1;
    rec.m_eState = ResourceRecordState_t::Streaming;
    shard.emplace(normalized, rec);
    return rec.m_nHandleId;
}

bool CResourceSystem::UnloadResource(uint64_t handleId) {
    const size_t shardIdx = static_cast<size_t>(handleId & 0x3ull);
    for (auto& [name, rec] : m_NamedShards[shardIdx]) {
        if (rec.m_nHandleId == handleId) {
            if (rec.m_nRefCount > 0) {
                --rec.m_nRefCount;
            }
            if (rec.m_nRefCount == 0) {
                m_PendingUnloadQueue.push_back(handleId);
            }
            return true;
        }
    }
    return false;
}

void CResourceSystem::RunFrameUpdate() {
    for (uint64_t handleId : m_PendingUnloadQueue) {
        const size_t shardIdx = static_cast<size_t>(handleId & 0x3ull);
        auto& shard = m_NamedShards[shardIdx];
        for (auto it = shard.begin(); it != shard.end(); ++it) {
            if (it->second.m_nHandleId == handleId && it->second.m_nRefCount == 0) {
                shard.erase(it);
                break;
            }
        }
    }
    m_PendingUnloadQueue.clear();
}

uint64_t CResourceSystem::ResourceTypeIdFromFilename(std::string_view filename) {
    const size_t dotPos = filename.rfind('.');
    if (dotPos == std::string_view::npos || dotPos + 1 >= filename.size()) {
        return 0;
    }
    std::string_view ext = filename.substr(dotPos + 1);
    if (ext.size() > 2 && ext[ext.size() - 2] == '_' && ext.back() == 'c') {
        ext.remove_suffix(2);
    }
    uint64_t packed = 0;
    const size_t count = std::min<size_t>(8, ext.size());
    for (size_t i = 0; i < count; ++i) {
        unsigned char c = static_cast<unsigned char>(ext[i]);
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<unsigned char>(c + ('a' - 'A'));
        }
        packed |= (static_cast<uint64_t>(c) << (i * 8));
    }
    return packed;
}

bool CResourceSystem::ValidateCompiledResourceHeader(const uint8_t* pData, size_t nBytes) {
    if (!pData || nBytes < RESOURCE_MIN_HEADER_BYTES) {
        return false;
    }
    CompiledResourceHeaderV12_t hdr{};
    std::memcpy(&hdr, pData, sizeof(hdr));
    return hdr.m_nHeaderVersion == RESOURCE_COMPILED_VERSION && hdr.m_nDeclaredFileSize <= nBytes;
}

size_t CResourceSystem::GetLoadedResourceCount() const {
    size_t total = 0;
    for (const auto& shard : m_NamedShards) {
        total += shard.size();
    }
    return total;
}

} // namespace cs2::resourcesystem
