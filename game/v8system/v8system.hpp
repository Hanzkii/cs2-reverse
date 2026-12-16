#pragma once

#include "../../sdk/include/v8system/iv8system.hpp"
#include "../vscript/vscript.hpp"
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

// Marshalling metadata between cs2::vscript::ScriptDataTypeEx_t and V8/JS values.
// Provenance: vscript.dll @ 0x18000cae0 (js_value=0x31, js_object=0x32, js_array=0x33, js_raw_args=0x34).
enum class V8ValueKind_t : uint8_t {
    Undefined = 0,
    Boolean   = 1,
    Number    = 2,
    String    = 3,
    Object    = 4,
    Array     = 5,
    RawArgs   = 6,
    External  = 7,
};

struct V8MarshalledValue_t {
    V8ValueKind_t m_Kind{V8ValueKind_t::Undefined};
    union {
        bool        m_Bool;
        double      m_Number;
        const char* m_pszString;
        void*       m_pHandle;
    };

    V8MarshalledValue_t() noexcept : m_pHandle(nullptr) {}
    static V8MarshalledValue_t FromScriptVariant(const cs2::vscript::ScriptVariantCS2_t& var) noexcept;
};

// CV8System vtable layout verified in v8system.dll (Build 27215354):
//   AppSystem[-3]: Connect (0x180002ad0)
//   AppSystem[-2]: Disconnect (0x180002a40)
//   AppSystem[-1]: QueryInterface (0x180001650)
//   Slot[0]:  Init (0x1800026a0)
//   Slot[1]:  Shutdown (0x180002900)
//   Slot[3]:  GetTier (0x180002690)
//   Slot[5]:  Reconnect (0x180002a90)
//   Slot[9]:  LowMemoryNotification (0x1800029b0)
//   Slot[16]: AddPromiseRejectCallback (0x1800023c0)
//   Slot[17]: RemovePromiseRejectCallback (0x1800024f0)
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

    // 0x1800024f0: Pops/removes last promise rejection callback and rebinds previous on isolate
    void RemovePromiseRejectCallback();

    // 0x1800029b0: Forwards v8::Isolate::LowMemoryNotification() when m_pIsolate != nullptr
    void LowMemoryNotification();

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
    size_t GetPromiseRejectCallbackCount() const { return m_PromiseRejectCallbacks.size(); }

private:
    void* (*m_pFactory)(const char*, int*){nullptr};
    void* m_pIsolate{nullptr};                             // Binary offset +0x28
    std::vector<V8PromiseRejectCallback_t> m_PromiseRejectCallbacks; // Binary offset +0x38
    V8SystemConfig_t m_Config{};
    bool m_bMinidumpTriggered{false};
    bool m_bInitialized{false};
};

} // namespace cs2::v8system
