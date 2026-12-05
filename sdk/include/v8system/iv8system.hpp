#pragma once

#include <cstdint>
#include <cstddef>

namespace cs2::v8system {

// Exported AppSystem interface identifier in v8system.dll
inline constexpr const char* V8SYSTEM_INTERFACE_VERSION = "V8System001";

// Source 2 compiled resource FourCC tags (little-endian)
inline constexpr uint32_t FOURCC_DATA = 0x41544144u; // "DATA"
inline constexpr uint32_t FOURCC_STAT = 0x54415453u; // "STAT"
inline constexpr uint32_t FOURCC_VTS  = 0x00737476u; // "vts" (Panorama/V8 script text+stats)
inline constexpr uint32_t FOURCC_VJS  = 0x00736a76u; // "vjs" (Compiled V8 JavaScript)

// ConVar defaults observed in v8system.dll (build 27045800)
struct V8SystemConfig_t {
    bool     m_bJitless{false};              // v8_jitless
    int32_t  m_nStackSizeKB{384};            // v8_stack_size (default: 384 kB)
    int32_t  m_nMaximumHeapSizeMB{512};      // v8_maximum_heap_size_mb (default: 512 MB)
};

// Descriptor delivered by CV8ResourceLoader::LoadResourceDataAndStats (0x20 bytes)
struct V8ResourceDataStats_t {
    char*    m_pData{nullptr};               // +0x00: null-terminated script payload
    uint32_t m_nDataSize{0};                 // +0x08: payload byte count
    uint32_t m_nPad{0};                      // +0x0C
    void*    m_pKV3Stats{nullptr};           // +0x10: parsed KeyValues3 STAT metadata
    uint64_t m_nReserved{0};                 // +0x18
};
static_assert(sizeof(V8ResourceDataStats_t) == 0x20);

// Descriptor delivered by CV8ResourceLoader::LoadCompiledScriptData (0x10 bytes)
struct V8CompiledScriptData_t {
    char*    m_pData{nullptr};               // +0x00: decoded script payload
    uint32_t m_nDataSize{0};                 // +0x08: payload byte count
    uint32_t m_nPad{0};                      // +0x0C
};
static_assert(sizeof(V8CompiledScriptData_t) == 0x10);

struct V8HeapStatistics_t {
    size_t m_nTotalHeapSize{0};
    size_t m_nTotalHeapSizeExecutable{0};
    size_t m_nTotalPhysicalSize{0};
    size_t m_nTotalAvailableSize{0};
    size_t m_nUsedHeapSize{0};
    size_t m_nHeapSizeLimit{0};
    size_t m_nMallocedMemory{0};
    size_t m_nPeakMallocedMemory{0};
    size_t m_nExternalMemory{0};
};

using V8PromiseRejectCallback_t = void(*)(const void* pPromiseRejectMessage);

class IV8System {
public:
    virtual ~IV8System() = default;
    virtual bool Connect(void* (*factory)(const char*, int*)) = 0;
    virtual void Disconnect() = 0;
    virtual int  Init() = 0;
    virtual void Shutdown() = 0;

    virtual void* GetIsolate() const = 0;
    virtual void  DumpHeapStatistics() = 0;
    virtual void  AddPromiseRejectCallback(V8PromiseRejectCallback_t pfnCallback) = 0;
};

} // namespace cs2::v8system
