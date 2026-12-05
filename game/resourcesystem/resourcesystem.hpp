#pragma once

#include "../../sdk/include/resourcesystem/iresourcesystem.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace cs2::resourcesystem {

struct ResourceTypeSlot_t {
    uint64_t m_nTypeId{0};           // Packed 8-byte extension ID (e.g. 'vrmanager', 'vtest', 'vdata')
    std::string m_Extension;
    void*    m_pTypeManager{nullptr}; // +0x08
    void*    m_pFallbackResource{nullptr}; // +0x20
    bool     m_bHasTypeManager{false}; // +0x5C
    bool     m_bHasPostLoad{false};    // +0x5E
    bool     m_bSyncInit{false};       // +0x5F
};

struct ResourceRecord_t {
    uint64_t m_nHandleId{0};
    std::string m_NormalizedName;
    uint8_t  m_nTypeIndex{0};
    uint8_t  m_nPriority{0};          // +0x30
    uint32_t m_nRefCount{0};
    ResourceRecordState_t m_eState{ResourceRecordState_t::Idle}; // +0x64
    std::vector<uint64_t> m_Dependencies; // +0x38
};

class CResourceSystem final : public IResourceSystem {
public:
    CResourceSystem() = default;
    ~CResourceSystem() override = default;

    // AppSystem lifecycle (0x180013b20, 0x1800144b0, 0x180014ba0, 0x1800159c0)
    bool Connect(void* (*factory)(const char*, int*)) override;
    void Disconnect() override;
    int  Init() override;
    void Shutdown() override;

    void* RegisterResourceType(uint64_t nTypeId, const char* pszExt, void* pTypeManager) override;
    uint64_t FindOrCreateResource(const char* pszResourceName) override;

    // 0x18001ba40: Drains zero-refcount unload queue & pumps completed async loads
    void RunFrameUpdate() override;

    // 0x18000d3c0: Lowercases extension, strips '_' suffix, packs up to 8 ASCII bytes
    static uint64_t ResourceTypeIdFromFilename(std::string_view filename);

    // 0x180007a90: Validates compiled Source 2 v12 resource header
    static bool ValidateCompiledResourceHeader(const uint8_t* pData, size_t nBytes);

    // 0x180017630: 64-bit Fibonacci shard hash
    static size_t ShardIndexForHash(uint64_t hash64) noexcept {
        return static_cast<size_t>((hash64 * RESOURCE_FIB_HASH_MULT) >> 62);
    }

    bool UnloadResource(uint64_t handleId);
    size_t GetTypeSlotCount() const { return m_TypeSlots.size(); }
    size_t GetLoadedResourceCount() const;

private:
    void* (*m_pFactory)(const char*, int*){nullptr};
    std::vector<ResourceTypeSlot_t> m_TypeSlots; // Up to 64 slots (+0x50)
    std::array<std::unordered_map<std::string, ResourceRecord_t>, RESOURCE_SHARD_COUNT> m_NamedShards; // +0x2be0
    std::vector<uint64_t> m_PendingUnloadQueue; // +0x2b40
    bool m_bInitialized{false};
};

} // namespace cs2::resourcesystem
