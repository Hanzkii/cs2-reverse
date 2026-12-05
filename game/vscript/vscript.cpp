#include "vscript.hpp"
#include <algorithm>

namespace cs2::vscript {

bool CLuaVM::Init() {
    if (m_bInitialized) {
        return true;
    }
    // In vscript.dll: initializes LuaJIT 2.x state (lua_State / global_State),
    // registers Vector & QAngle metatables (0x1800099c0..0x18000b5d0),
    // and binds engine logging ("VScript", "VScriptDbg").
    m_nMemoryBytes = 64 * 1024;
    m_bInitialized = true;
    return true;
}

void CLuaVM::Shutdown() {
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
    if (language != ScriptLanguage_t::SL_LUA) {
        return nullptr;
    }
    auto vm = std::make_unique<CLuaVM>();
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
