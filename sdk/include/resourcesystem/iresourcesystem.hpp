#pragma once

#include <cstdint>
#include <cstddef>

namespace cs2::resourcesystem {

// Exported AppSystem interface identifier in resourcesystem.dll
inline constexpr const char* RESOURCESYSTEM_INTERFACE_VERSION = "ResourceSystem013";

inline constexpr size_t   RESOURCE_MAX_TYPE_SLOTS   = 64;
inline constexpr size_t   RESOURCE_TYPE_SLOT_STRIDE = 0xA8;
inline constexpr size_t   RESOURCE_SHARD_COUNT      = 4;
inline constexpr uint32_t RESOURCE_COMPILED_VERSION = 12;
inline constexpr uint32_t RESOURCE_MIN_HEADER_BYTES = 0x10;
inline constexpr uint32_t RESOURCE_ENTRY_MAGIC      = 0x00d0b015u;
inline constexpr uint64_t RESOURCE_FIB_HASH_MULT    = 0xde5fb9d2630458e9ull;

enum class ResourceRecordState_t : uint32_t {
    Idle        = 0,
    Streaming   = 1,
    Loaded      = 2,
    Initialized = 3,
};

// Compiled Source 2 resource header validated in CResourceStream (0x180007a90)
struct CompiledResourceHeaderV12_t {
    uint32_t m_nDeclaredFileSize{0}; // +0x00
    uint16_t m_nHeaderVersion{0};    // +0x04: must be 12
    uint16_t m_nResourceVersion{0};  // +0x06
    uint32_t m_nBlockOffset{0};      // +0x08
    uint32_t m_nBlockCount{0};       // +0x0C
};
static_assert(sizeof(CompiledResourceHeaderV12_t) == RESOURCE_MIN_HEADER_BYTES);

// HResource handle descriptor layout (g_ResourceHandleTable @ 0x180088f60)
struct ResourceHandleEntry_t {
    uint32_t m_nFlags{0};            // +0x00 (in HResource: +0x18)
    uint8_t  m_nTypeIndex{0};        // +0x04 (in HResource: +0x1C)
    uint8_t  m_nPad{0};
    uint16_t m_nHandleIndex{0};      // +0x06 (in HResource: +0x1E)
    uint32_t m_nRefCount{0};         // +0x08 (in HResource: +0x20)
    uint32_t m_hDependencies{0};     // +0x0C (in HResource: +0x24)
};

class IResourceSystem {
public:
    virtual ~IResourceSystem() = default;
    virtual bool Connect(void* (*factory)(const char*, int*)) = 0;
    virtual void Disconnect() = 0;
    virtual int  Init() = 0;
    virtual void Shutdown() = 0;

    virtual void* RegisterResourceType(uint64_t nTypeId, const char* pszExt, void* pTypeManager) = 0;
    virtual uint64_t FindOrCreateResource(const char* pszResourceName) = 0;
    virtual void  RunFrameUpdate() = 0;
};

} // namespace cs2::resourcesystem
