#include "vscript.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace cs2::vscript {

void ScriptVariantCS2_t::Free() noexcept {
    if ((m_flags & SV_FREE) != 0) {
        std::free(m_pData);
        m_flags &= static_cast<uint16_t>(~SV_FREE);
    }
    m_uint64 = 0;
    m_type = ScriptDataTypeEx_t::FIELD_VOID;
}

void ScriptVariantCS2_t::AssignHandle(uint64_t hScript) noexcept {
    Free();
    m_type = ScriptDataTypeEx_t::FIELD_HSCRIPT;
    m_hScript = hScript;
}

void ScriptVariantCS2_t::AssignQAngle(ScriptVec3_t* pAngle) noexcept {
    Free();
    m_type = ScriptDataTypeEx_t::FIELD_QANGLE;
    m_pVector = pAngle;
}

bool ScriptVariantCS2_t::DuplicateFrom(const ScriptVariantCS2_t& src) noexcept {
    Free();
    if (src.m_type == ScriptDataTypeEx_t::FIELD_VECTOR ||
        src.m_type == ScriptDataTypeEx_t::FIELD_VECTORWS ||
        src.m_type == ScriptDataTypeEx_t::FIELD_QANGLE) {
        if (!src.m_pVector) {
            return true;
        }
        auto* copy = static_cast<ScriptVec3_t*>(std::malloc(sizeof(ScriptVec3_t)));
        if (!copy) {
            return false;
        }
        *copy = *src.m_pVector;
        m_pVector = copy;
        m_type = (src.m_type == ScriptDataTypeEx_t::FIELD_QANGLE)
                     ? ScriptDataTypeEx_t::FIELD_QANGLE
                     : ScriptDataTypeEx_t::FIELD_VECTOR;
        m_flags |= SV_FREE;
        return true;
    }

    if (src.m_type == ScriptDataTypeEx_t::FIELD_CSTRING && src.m_pszString) {
        const size_t len = std::strlen(src.m_pszString) + 1;
        char* copy = static_cast<char*>(std::malloc(len));
        if (!copy) {
            return false;
        }
        std::memcpy(copy, src.m_pszString, len);
        m_pszString = copy;
        m_type = ScriptDataTypeEx_t::FIELD_CSTRING;
        m_flags |= SV_FREE;
        return true;
    }

    m_type = src.m_type;
    m_uint64 = src.m_uint64;
    return true;
}

std::string ScriptVariantCS2_t::FormatToString() const {
    char buf[128]{};
    switch (m_type) {
    case ScriptDataTypeEx_t::FIELD_FLOAT:
        std::snprintf(buf, sizeof(buf), "%f", static_cast<double>(m_float));
        return buf;
    case ScriptDataTypeEx_t::FIELD_FLOAT64:
        std::snprintf(buf, sizeof(buf), "%f", m_float64);
        return buf;
    case ScriptDataTypeEx_t::FIELD_INTEGER:
        std::snprintf(buf, sizeof(buf), "%d", m_int);
        return buf;
    case ScriptDataTypeEx_t::FIELD_UNSIGNED:
    case ScriptDataTypeEx_t::FIELD_EHANDLE:
    case ScriptDataTypeEx_t::FIELD_UTLSTRINGTOKEN:
        std::snprintf(buf, sizeof(buf), "%u", m_uint);
        return buf;
    case ScriptDataTypeEx_t::FIELD_UINT8:
        std::snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(static_cast<uint8_t>(m_uint)));
        return buf;
    case ScriptDataTypeEx_t::FIELD_INT64:
        std::snprintf(buf, sizeof(buf), "%lld", static_cast<long long>(m_int64));
        return buf;
    case ScriptDataTypeEx_t::FIELD_UINT64:
        std::snprintf(buf, sizeof(buf), "%llu", static_cast<unsigned long long>(m_uint64));
        return buf;
    case ScriptDataTypeEx_t::FIELD_BOOLEAN:
        return m_bool ? "true" : "false";
    case ScriptDataTypeEx_t::FIELD_CHARACTER:
        std::snprintf(buf, sizeof(buf), "%c", m_char);
        return buf;
    case ScriptDataTypeEx_t::FIELD_STRING:
    case ScriptDataTypeEx_t::FIELD_CSTRING:
    case ScriptDataTypeEx_t::FIELD_GLOBALSYMBOL:
        return m_pszString ? m_pszString : "";
    case ScriptDataTypeEx_t::FIELD_VECTOR:
    case ScriptDataTypeEx_t::FIELD_VECTORWS:
    case ScriptDataTypeEx_t::FIELD_QANGLE:
        if (m_pVector) {
            std::snprintf(buf, sizeof(buf), "(%f, %f, %f)",
                          static_cast<double>(m_pVector->x),
                          static_cast<double>(m_pVector->y),
                          static_cast<double>(m_pVector->z));
        }
        return buf;
    default:
        return "";
    }
}

const char* ScriptVariantCS2_t::TypeToString(ScriptDataTypeEx_t type) noexcept {
    switch (type) {
    case ScriptDataTypeEx_t::FIELD_VOID:                 return "void";
    case ScriptDataTypeEx_t::FIELD_FLOAT:                return "float";
    case ScriptDataTypeEx_t::FIELD_STRING:               return "string_t";
    case ScriptDataTypeEx_t::FIELD_VECTOR:               return "vector";
    case ScriptDataTypeEx_t::FIELD_QUATERNION:           return "quaternion";
    case ScriptDataTypeEx_t::FIELD_INTEGER:              return "integer";
    case ScriptDataTypeEx_t::FIELD_BOOLEAN:              return "boolean";
    case ScriptDataTypeEx_t::FIELD_CHARACTER:            return "character";
    case ScriptDataTypeEx_t::FIELD_COLOR:                return "color";
    case ScriptDataTypeEx_t::FIELD_EHANDLE:              return "ehandle";
    case ScriptDataTypeEx_t::FIELD_VECTORWS:             return "vectorws";
    case ScriptDataTypeEx_t::FIELD_VECTOR2D:             return "vector2d";
    case ScriptDataTypeEx_t::FIELD_INT64:                return "int64";
    case ScriptDataTypeEx_t::FIELD_VECTOR4D:             return "vector4d";
    case ScriptDataTypeEx_t::FIELD_RESOURCEHANDLE:       return "resourcehandle";
    case ScriptDataTypeEx_t::FIELD_CSTRING:              return "cstring";
    case ScriptDataTypeEx_t::FIELD_HSCRIPT:              return "hscript";
    case ScriptDataTypeEx_t::FIELD_VARIANT:              return "variant";
    case ScriptDataTypeEx_t::FIELD_UINT64:               return "uint64";
    case ScriptDataTypeEx_t::FIELD_FLOAT64:              return "float64";
    case ScriptDataTypeEx_t::FIELD_UNSIGNED:             return "unsigned";
    case ScriptDataTypeEx_t::FIELD_UTLSTRINGTOKEN:       return "utlstringtoken";
    case ScriptDataTypeEx_t::FIELD_QANGLE:               return "qangle";
    case ScriptDataTypeEx_t::FIELD_HSCRIPT_LIGHTBINDING: return "hscript_lightbinding";
    case ScriptDataTypeEx_t::FIELD_JS_VALUE:             return "js_value";
    case ScriptDataTypeEx_t::FIELD_JS_OBJECT:            return "js_object";
    case ScriptDataTypeEx_t::FIELD_JS_ARRAY:             return "js_array";
    case ScriptDataTypeEx_t::FIELD_JS_RAW_ARGS:          return "js_raw_args";
    case ScriptDataTypeEx_t::FIELD_UINT8:                return "uint8";
    case ScriptDataTypeEx_t::FIELD_GLOBALSYMBOL:         return "globalsymbol";
    default:                                             return "unknown_variant_type";
    }
}

bool CLuaVM::Init() {
    if (m_bInitialized) {
        return true;
    }
    // In vscript.dll @ 0x18000ddb0: initializes LuaJIT 2.x state (lua_State / global_State),
    // registers Vector & QAngle metatables (0x1800099c0..0x18000b5d0),
    // and binds engine logging ("VScript", "VScriptDbg").
    m_nMemoryBytes = 64 * 1024;
    m_bInitialized = true;
    return true;
}

void CLuaVM::Shutdown() {
    m_BoundFunctions.clear();
    m_BoundClasses.clear();
    m_Scopes.clear();
    m_nMemoryBytes = 0;
    m_bIsExecuting = false;
    m_bInitialized = false;
}

bool CLuaVM::Run(const char* pszScript, bool bWait) {
    (void)bWait;
    if (!m_bInitialized || !pszScript || pszScript[0] == '\0') {
        return false;
    }
    m_bIsExecuting = true;
    // Dispatches into luaV_execute (0x180001000) / LuaJIT trace recorder (0x18009c970)
    m_bIsExecuting = false;
    return true;
}

void* CLuaVM::CreateScope(const char* pszScope, void* hParent) {
    (void)hParent;
    if (!pszScope) {
        return nullptr;
    }
    const uint64_t id = m_nNextScopeId++;
    m_Scopes[pszScope] = id;
    return reinterpret_cast<void*>(static_cast<uintptr_t>(id));
}

void CLuaVM::ReleaseScope(void* hScope) {
    const uint64_t id = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(hScope));
    for (auto it = m_Scopes.begin(); it != m_Scopes.end(); ++it) {
        if (it->second == id) {
            m_Scopes.erase(it);
            return;
        }
    }
}

void CLuaVM::RegisterFunction(const ScriptFunctionBinding_t* pBinding) {
    if (!pBinding || !pBinding->m_pszScriptName) {
        return;
    }
    m_BoundFunctions.push_back(pBinding);
}

bool CLuaVM::RegisterClass(const ScriptClassDesc_t* pClassDesc) {
    if (!pClassDesc) {
        return false;
    }
    if (pClassDesc->m_pBaseDesc && !RegisterClass(pClassDesc->m_pBaseDesc)) {
        return false;
    }
    m_BoundClasses.push_back(pClassDesc);
    return true;
}

bool CLuaVM::CallBoundFunction(
    const ScriptFunctionBinding_t* pBinding,
    void* pContext,
    ScriptVariantCS2_t* pArguments,
    int32_t nArguments,
    ScriptVariantCS2_t* pReturn) {
    if (!pBinding || !pBinding->m_pfnBinding) {
        return false;
    }
    if (pBinding->m_nParamCount > 16) {
        return false;
    }
    const int32_t optParams = (pBinding->m_nOptionalParams >= 0) ? pBinding->m_nOptionalParams : 0;
    const int32_t minArgs = static_cast<int32_t>(pBinding->m_nParamCount) - optParams;
    if (nArguments < minArgs || nArguments > pBinding->m_nParamCount) {
        return false;
    }

    ScriptVariantCS2_t* retPtr =
        (pBinding->m_ReturnType != ScriptDataTypeEx_t::FIELD_VOID) ? pReturn : nullptr;
    pBinding->m_pfnBinding(pBinding->m_pFunction, pContext, pArguments, nArguments, retPtr);
    return true;
}

ScriptVec3_t CLuaVM::VectorAdd(const ScriptVec3_t& a, const ScriptVec3_t& b) noexcept {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

ScriptVec3_t CLuaVM::VectorSub(const ScriptVec3_t& a, const ScriptVec3_t& b) noexcept {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

ScriptVec3_t CLuaVM::VectorScale(const ScriptVec3_t& v, float s) noexcept {
    return {v.x * s, v.y * s, v.z * s};
}

float CLuaVM::VectorDot(const ScriptVec3_t& a, const ScriptVec3_t& b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

ScriptVec3_t CLuaVM::VectorCross(const ScriptVec3_t& a, const ScriptVec3_t& b) noexcept {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    };
}

ScriptVec3_t CLuaVM::VectorLerp(const ScriptVec3_t& a, const ScriptVec3_t& b, float t) noexcept {
    return {
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t
    };
}

bool CScriptManager::Connect(void* (*factory)(const char*, int*)) {
    m_pFactory = factory;
    return m_pFactory != nullptr;
}

void CScriptManager::Disconnect() {
    m_pFactory = nullptr;
}

int CScriptManager::Init() {
    m_bInitialized = true;
    return 1;
}

void CScriptManager::Shutdown() {
    for (auto& vm : m_ActiveVMs) {
        if (vm) vm->Shutdown();
    }
    m_ActiveVMs.clear();
    m_bInitialized = false;
}

IScriptVM* CScriptManager::CreateVM(ScriptLanguage_t language) {
    const int32_t langId = static_cast<int32_t>(language);
    std::unique_ptr<IScriptVM> vm;
    if (langId == 1) {
        vm = std::make_unique<CLuaVM>();
    } else if (langId == 2) {
        vm = std::make_unique<CNullScriptVM>();
    } else {
        return nullptr;
    }

    if (!vm->Init()) {
        return nullptr;
    }
    IScriptVM* raw = vm.get();
    m_ActiveVMs.push_back(std::move(vm));
    return raw;
}

void CScriptManager::DestroyVM(IScriptVM* pVM) {
    if (!pVM) return;
    pVM->Shutdown();
    m_ActiveVMs.erase(
        std::remove_if(m_ActiveVMs.begin(), m_ActiveVMs.end(),
            [pVM](const std::unique_ptr<IScriptVM>& ptr) { return ptr.get() == pVM; }),
        m_ActiveVMs.end());
}

} // namespace cs2::vscript
