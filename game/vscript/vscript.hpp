#pragma once

#include "../../sdk/include/vscript/ivscript.hpp"
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace cs2::vscript {

struct ScriptVec3_t {
    float x{0.0f}, y{0.0f}, z{0.0f};
};

// Reconstructed LuaJIT 2.x VM wrapper (CLuaVM in vscript.dll)
class CLuaVM final : public IScriptVM {
public:
    CLuaVM() = default;
    ~CLuaVM() override = default;

    bool Init() override;
    void Shutdown() override;
    ScriptLanguage_t GetLanguage() const override { return ScriptLanguage_t::SL_LUA; }
    const char* GetLanguageName() const override { return "LuaJIT"; }

    bool Run(const char* pszScript, bool bWait = true) override;
    void* CreateScope(const char* pszScope, void* hParent = nullptr) override;
    void  ReleaseScope(void* hScope) override;
    size_t GetMemoryUsageBytes() const override { return m_nMemoryBytes; }

    // 0x1800099c0..0x18000b5d0: Vector/QAngle userdata metamethods
    static ScriptVec3_t VectorAdd(const ScriptVec3_t& a, const ScriptVec3_t& b) noexcept;
    static ScriptVec3_t VectorSub(const ScriptVec3_t& a, const ScriptVec3_t& b) noexcept;
    static ScriptVec3_t VectorScale(const ScriptVec3_t& v, float s) noexcept;
    static float        VectorDot(const ScriptVec3_t& a, const ScriptVec3_t& b) noexcept;
    static ScriptVec3_t VectorCross(const ScriptVec3_t& a, const ScriptVec3_t& b) noexcept;
    static ScriptVec3_t VectorLerp(const ScriptVec3_t& a, const ScriptVec3_t& b, float t) noexcept;

    bool IsExecuting() const { return m_bIsExecuting; }
    size_t GetScopeCount() const { return m_Scopes.size(); }

private:
    bool   m_bInitialized{false};
    bool   m_bIsExecuting{false};     // lua_is_currently_executing
    bool   m_bAssertOnError{false};   // lua_assert_on_error
    size_t m_nMemoryBytes{0};
    std::unordered_map<std::string, uint64_t> m_Scopes;
    uint64_t m_nNextScopeId{1};
};

class CScriptManager final : public IScriptManager {
public:
    CScriptManager() = default;
    ~CScriptManager() override = default;

    bool Connect(void* (*factory)(const char*, int*)) override;
    void Disconnect() override;
    int  Init() override;
    void Shutdown() override;

    IScriptVM* CreateVM(ScriptLanguage_t language = ScriptLanguage_t::SL_LUA) override;
    void       DestroyVM(IScriptVM* pVM) override;
    size_t     GetActiveVMCount() const { return m_ActiveVMs.size(); }

private:
    void* (*m_pFactory)(const char*, int*){nullptr};
    std::vector<std::unique_ptr<IScriptVM>> m_ActiveVMs;
    bool m_bInitialized{false};
};

} // namespace cs2::vscript
