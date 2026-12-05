#pragma once

#include "../../sdk/include/v8system/iv8system.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace cs2::v8system {

struct CompiledResourceHeader_t {
    uint32_t m_nFileSize{0};
    uint16_t m_nHeaderVersion{0};
    uint16_t m_nResourceVersion{0}; // +0x06: version 2 (vts), 3 or 4 (vjs)
};

class CV8ResourceLoader {
public:
    // 0x180001980: Extracts DATA + STAT blocks from compiled .vts resource (version 2)
    static V8ResourceDataStats_t* LoadResourceDataAndStats(
        const CompiledResourceHeader_t* pResource,
        const void* pDataBlock,
        uint32_t nDataSize,
        const void* pStatBlock,
        uint32_t nStatSize);

    // 0x180001af0: Frees V8ResourceDataStats_t and its DATA buffer
    static void FreeResourceDataAndStats(V8ResourceDataStats_t* pResource);

    // 0x180001b30: Decodes DATA block from compiled .vjs resource (versions 3 & 4)
    static V8CompiledScriptData_t* LoadCompiledScriptData(
        const CompiledResourceHeader_t* pResource,
        const void* pDataBlock,
        uint32_t nDataSize);

    // 0x180001db0: Frees V8CompiledScriptData_t and its script buffer
    static void FreeCompiledScriptData(V8CompiledScriptData_t* pScript);
};

class CV8System final : public IV8System {
public:
    CV8System() = default;
    ~CV8System() override = default;

    // AppSystem lifecycle (0x180002ad0, 0x180002a40, 0x1800026a0, 0x180002900)
    bool Connect(void* (*factory)(const char*, int*)) override;
    void Disconnect() override;
    int  Init() override;
    void Shutdown() override;

    void* GetIsolate() const override { return m_pIsolate; }

    // 0x180001df0: Logs v8::Isolate::GetHeapStatistics & per-space stats
    void DumpHeapStatistics() override;

    // 0x1800023c0: Registers promise rejection callback on active v8::Isolate
    void AddPromiseRejectCallback(V8PromiseRejectCallback_t pfnCallback) override;

    // 0x180002520: Near-heap-limit callback (doubles limit up to v8_maximum_heap_size_mb, else minidump)
    size_t NearHeapLimitCallback(size_t currentHeapLimit, size_t initialHeapLimit);

    // 0x1800022c0: Fatal error handler (assert + debugbreak)
    static void FatalErrorHandler(const char* pszLocation, const char* pszMessage);

    // 0x180002320: Enters current isolate context within HandleScope to inspect value as UTF-8
    static void InspectV8ValueInCurrentContext(const void* pPromiseRejectMessage);

    // 0x180003130: Normalizes path slashes and strips absolute prefix
    static std::string NormalizeRelativePath(const std::string& inputPath);

    const V8SystemConfig_t& GetConfig() const { return m_Config; }
    void SetConfig(const V8SystemConfig_t& cfg) { m_Config = cfg; }

private:
    void* (*m_pFactory)(const char*, int*){nullptr};
    void* m_pIsolate{nullptr};                             // Binary offset +0x28
    std::vector<V8PromiseRejectCallback_t> m_PromiseRejectCallbacks; // Binary offset +0x38
    V8SystemConfig_t m_Config{};
    bool m_bMinidumpTriggered{false};
    bool m_bInitialized{false};
};

} // namespace cs2::v8system
