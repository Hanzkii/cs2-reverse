#include "v8system.hpp"
#include <algorithm>
#include <cctype>
#include <cstring>

namespace cs2::v8system {

V8MarshalledValue_t V8MarshalledValue_t::FromScriptVariant(const cs2::vscript::ScriptVariantCS2_t& var) noexcept {
    using cs2::vscript::ScriptDataTypeEx_t;
    V8MarshalledValue_t out{};
    switch (var.m_type) {
    case ScriptDataTypeEx_t::FIELD_BOOLEAN:
        out.m_Kind = V8ValueKind_t::Boolean;
        out.m_Bool = var.m_bool;
        break;
    case ScriptDataTypeEx_t::FIELD_FLOAT:
        out.m_Kind = V8ValueKind_t::Number;
        out.m_Number = static_cast<double>(var.m_float);
        break;
    case ScriptDataTypeEx_t::FIELD_FLOAT64:
        out.m_Kind = V8ValueKind_t::Number;
        out.m_Number = var.m_float64;
        break;
    case ScriptDataTypeEx_t::FIELD_INTEGER:
        out.m_Kind = V8ValueKind_t::Number;
        out.m_Number = static_cast<double>(var.m_int);
        break;
    case ScriptDataTypeEx_t::FIELD_UNSIGNED:
    case ScriptDataTypeEx_t::FIELD_EHANDLE:
    case ScriptDataTypeEx_t::FIELD_UTLSTRINGTOKEN:
        out.m_Kind = V8ValueKind_t::Number;
        out.m_Number = static_cast<double>(var.m_uint);
        break;
    case ScriptDataTypeEx_t::FIELD_UINT8:
        out.m_Kind = V8ValueKind_t::Number;
        out.m_Number = static_cast<double>(static_cast<uint8_t>(var.m_uint));
        break;
    case ScriptDataTypeEx_t::FIELD_STRING:
    case ScriptDataTypeEx_t::FIELD_CSTRING:
    case ScriptDataTypeEx_t::FIELD_GLOBALSYMBOL:
        out.m_Kind = V8ValueKind_t::String;
        out.m_pszString = var.m_pszString;
        break;
    case ScriptDataTypeEx_t::FIELD_JS_VALUE:
    case ScriptDataTypeEx_t::FIELD_JS_OBJECT:
        out.m_Kind = V8ValueKind_t::Object;
        out.m_pHandle = var.m_pData;
        break;
    case ScriptDataTypeEx_t::FIELD_JS_ARRAY:
        out.m_Kind = V8ValueKind_t::Array;
        out.m_pHandle = var.m_pData;
        break;
    case ScriptDataTypeEx_t::FIELD_JS_RAW_ARGS:
        out.m_Kind = V8ValueKind_t::RawArgs;
        out.m_pHandle = var.m_pData;
        break;
    case ScriptDataTypeEx_t::FIELD_HSCRIPT:
    case ScriptDataTypeEx_t::FIELD_HSCRIPT_LIGHTBINDING:
    case ScriptDataTypeEx_t::FIELD_VECTOR:
    case ScriptDataTypeEx_t::FIELD_VECTORWS:
    case ScriptDataTypeEx_t::FIELD_QANGLE:
        out.m_Kind = V8ValueKind_t::External;
        out.m_pHandle = var.m_pData;
        break;
    default:
        out.m_Kind = V8ValueKind_t::Undefined;
        out.m_pHandle = nullptr;
        break;
    }
    return out;
}

bool CV8System::Connect(void* (*factory)(const char*, int*)) {
    m_pFactory = factory;
    return m_pFactory != nullptr;
}

void CV8System::Disconnect() {
    m_pFactory = nullptr;
}

int CV8System::Init() {
    if (m_bInitialized) {
        return 1;
    }

    // Build V8 CLI flags string from ConVars:
    //   --stack-size=<v8_stack_size> <base_flags> [--jitless if v8_jitless != 0]
    std::string flags = "--stack-size=" + std::to_string(m_Config.m_nStackSizeKB);
    if (m_Config.m_bJitless) {
        flags += " --jitless";
    }
    (void)flags;

    // In v8system.dll (0x1800026a0):
    // 1. Registers FourCC 'vts' (0x737476) -> CV8ResourceLoader::LoadResourceDataAndStats
    //    and FourCC 'vjs' (0x736a76) -> CV8ResourceLoader::LoadCompiledScriptData
    // 2. v8::platform::NewDefaultPlatform(1) -> V8::InitializePlatform -> V8::Initialize(0)
    // 3. ConfigureDefaultsFromHeapSize(0, m_nMaximumHeapSizeMB << 17)
    // 4. m_pIsolate = v8::Isolate::New(createParams)
    // 5. Attaches FatalErrorHandler, OOMErrorHandler, NearHeapLimitCallback, StackTrace(true, 10, 0xf)
    // 6. Enters isolate and registers InspectV8ValueInCurrentContext as promise reject callback
    AddPromiseRejectCallback(&CV8System::InspectV8ValueInCurrentContext);

    m_bMinidumpTriggered = false;
    m_bInitialized = true;
    return 1;
}

void CV8System::Shutdown() {
    if (!m_bInitialized) {
        return;
    }

    m_PromiseRejectCallbacks.clear();

    // In v8system.dll (0x180002900):
    // m_pIsolate->Exit(); m_pIsolate->Dispose(); m_pIsolate = nullptr;
    // v8::V8::Dispose(); v8::V8::DisposePlatform();
    // Unregisters 'vjs' & 'vts' resource loaders and module ConVars.
    m_pIsolate = nullptr;
    m_bInitialized = false;
}

void CV8System::DumpHeapStatistics() {
    // 0x180001df0: Queries v8::Isolate::GetHeapStatistics and iterates
    // NumberOfHeapSpaces() calling GetHeapSpaceStatistics(), logging to "V8System".
}

void CV8System::AddPromiseRejectCallback(V8PromiseRejectCallback_t pfnCallback) {
    if (!pfnCallback) {
        return;
    }
    m_PromiseRejectCallbacks.push_back(pfnCallback);
}

void CV8System::RemovePromiseRejectCallback() {
    // 0x1800024f0: Decrements m_PromiseRejectCallbacks size; if m_pIsolate != nullptr and
    // remaining count > 0, re-attaches the new top callback to v8::Isolate.
    if (!m_PromiseRejectCallbacks.empty()) {
        m_PromiseRejectCallbacks.pop_back();
    }
}

void CV8System::LowMemoryNotification() {
    // 0x1800029b0: Invokes v8::Isolate::LowMemoryNotification() if m_pIsolate != nullptr.
}

size_t CV8System::NearHeapLimitCallback(size_t currentHeapLimit, size_t initialHeapLimit) {
    (void)initialHeapLimit;
    const size_t hardLimitBytes =
        static_cast<size_t>(std::max<int32_t>(1, m_Config.m_nMaximumHeapSizeMB)) << 20;

    DumpHeapStatistics();

    if (currentHeapLimit == hardLimitBytes) {
        if (!m_bMinidumpTriggered) {
            m_bMinidumpTriggered = true;
            // Invokes InvokeMiniDumpHandler() in binary when hard heap limit is reached
        }
        return currentHeapLimit;
    }

    const size_t doubled = currentHeapLimit * 2;
    return (doubled >= hardLimitBytes) ? hardLimitBytes : doubled;
}

void CV8System::FatalErrorHandler(const char* pszLocation, const char* pszMessage) {
    (void)pszLocation;
    (void)pszMessage;
    // Binary (0x1800022c0) invokes Assert_ConditionFailed_Fatal and triggers __debugbreak()
}

void CV8System::InspectV8ValueInCurrentContext(const void* pPromiseRejectMessage) {
    (void)pPromiseRejectMessage;
    // Binary (0x180002320) checks message->GetEvent() == 0 (kPromiseRejectWithNoHandler),
    // creates v8::HandleScope, enters current context, and materializes v8::String::Utf8Value.
}

std::string CV8System::NormalizeRelativePath(const std::string& inputPath) {
    std::string out = inputPath;
    std::replace(out.begin(), out.end(), '\\', '/');
    while (out.size() >= 2 && out[0] == '.' && out[1] == '/') {
        out.erase(0, 2);
    }
    return out;
}

V8ResourceDataStats_t* CV8ResourceLoader::LoadResourceDataAndStats(
    const CompiledResourceHeader_t* pResource,
    const void* pDataBlock,
    uint32_t nDataSize,
    const void* pStatBlock,
    uint32_t nStatSize) {
    (void)pStatBlock;
    (void)nStatSize;

    auto* result = new V8ResourceDataStats_t{};
    if (pResource && pResource->m_nResourceVersion == 2 && pDataBlock && nDataSize > 0) {
        result->m_pData = new char[nDataSize + 1];
        std::memcpy(result->m_pData, pDataBlock, nDataSize);
        result->m_pData[nDataSize] = '\0';
        result->m_nDataSize = nDataSize;
    } else {
        result->m_pData = new char[1]{'\0'};
        result->m_nDataSize = 0;
    }
    return result;
}

void CV8ResourceLoader::FreeResourceDataAndStats(V8ResourceDataStats_t* pResource) {
    if (!pResource) {
        return;
    }
    delete[] pResource->m_pData;
    delete pResource;
}

V8CompiledScriptData_t* CV8ResourceLoader::LoadCompiledScriptData(
    const CompiledResourceHeader_t* pResource,
    const void* pDataBlock,
    uint32_t nDataSize) {
    auto* result = new V8CompiledScriptData_t{};
    if (!pResource || !pDataBlock || nDataSize == 0) {
        result->m_pData = new char[1]{'\0'};
        result->m_nDataSize = 0;
        return result;
    }

    if (pResource->m_nResourceVersion == 4) {
        result->m_pData = new char[nDataSize + 1];
        std::memcpy(result->m_pData, pDataBlock, nDataSize);
        result->m_pData[nDataSize] = '\0';
        result->m_nDataSize = nDataSize;
    } else if (pResource->m_nResourceVersion == 3 && nDataSize > 6) {
        // Version 3 DATA block embeds a 6-byte header (uint32 + uint16) before raw script bytes
        constexpr uint32_t kV3HeaderBytes = 6;
        const uint32_t payloadSize = nDataSize - kV3HeaderBytes;
        const auto* src = static_cast<const char*>(pDataBlock) + kV3HeaderBytes;
        result->m_pData = new char[payloadSize + 1];
        std::memcpy(result->m_pData, src, payloadSize);
        result->m_pData[payloadSize] = '\0';
        result->m_nDataSize = nDataSize;
    } else {
        result->m_pData = new char[1]{'\0'};
        result->m_nDataSize = 0;
    }
    return result;
}

void CV8ResourceLoader::FreeCompiledScriptData(V8CompiledScriptData_t* pScript) {
    if (!pScript) {
        return;
    }
    delete[] pScript->m_pData;
    delete pScript;
}

} // namespace cs2::v8system
