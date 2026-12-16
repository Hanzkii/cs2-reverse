#pragma once

#include "../../sdk/include/vscript/ivscript.hpp"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace cs2::vscript {

struct ScriptVec3_t {
    float x{0.0f}, y{0.0f}, z{0.0f};
};

// Verified against vscript.dll @ 0x18000cae0 (TypeToString jump table, 0x00..0x4F)
enum class ScriptDataTypeEx_t : uint8_t {
    FIELD_VOID                 = 0x00,
    FIELD_FLOAT                = 0x01,
    FIELD_STRING               = 0x02, // string_t
    FIELD_VECTOR               = 0x03,
    FIELD_QUATERNION           = 0x04,
    FIELD_INTEGER              = 0x05,
    FIELD_BOOLEAN              = 0x06,
    FIELD_CHARACTER            = 0x08,
    FIELD_COLOR                = 0x09,
    FIELD_EHANDLE              = 0x0D,
    FIELD_VECTORWS             = 0x0E,
    FIELD_VECTOR2D             = 0x19,
    FIELD_INT64                = 0x1A,
    FIELD_VECTOR4D             = 0x1B,
    FIELD_RESOURCEHANDLE       = 0x1C,
    FIELD_CSTRING              = 0x1E,
    FIELD_HSCRIPT              = 0x1F,
    FIELD_VARIANT              = 0x20,
    FIELD_UINT64               = 0x21,
    FIELD_FLOAT64              = 0x22,
    FIELD_UNSIGNED             = 0x25,
    FIELD_UTLSTRINGTOKEN       = 0x26,
    FIELD_QANGLE               = 0x27,
    FIELD_HSCRIPT_LIGHTBINDING = 0x30,
    FIELD_JS_VALUE             = 0x31, // js_value
    FIELD_JS_OBJECT            = 0x32, // js_object
    FIELD_JS_ARRAY             = 0x33, // js_array
    FIELD_JS_RAW_ARGS          = 0x34, // js_raw_args
    FIELD_UINT8                = 0x39,
    FIELD_GLOBALSYMBOL         = 0x4F,
};

inline constexpr uint16_t SV_FREE = 0x0001u;
inline constexpr uint32_t SF_MEMBER_FUNC = 0x0001u;

// Verified 16-byte layout in vscript.dll @ 0x180014c90 (ScriptVariant::Free),
// 0x180015340 (ScriptVariant::Duplicate), 0x180012ee0 (PushVariant), 0x180013140 (PopVariant).
struct ScriptVariantCS2_t {
    union {
        int32_t       m_int;
        uint32_t      m_uint;
        float         m_float;
        double        m_float64;
        int64_t       m_int64;
        uint64_t      m_uint64;
        bool          m_bool;
        char          m_char;
        const char*   m_pszString;
        ScriptVec3_t* m_pVector;
        void*         m_pData;
        uint64_t      m_hScript;
    };                                          // +0x00
    ScriptDataTypeEx_t m_type{ScriptDataTypeEx_t::FIELD_VOID}; // +0x08
    uint8_t            m_pad09{0};              // +0x09
    uint16_t           m_flags{0};              // +0x0A (bit 0 = SV_FREE)
    uint32_t           m_pad0C{0};              // +0x0C

    ScriptVariantCS2_t() noexcept : m_uint64(0) {}

    void Free() noexcept;
    void AssignHandle(uint64_t hScript) noexcept;
    void AssignQAngle(ScriptVec3_t* pAngle) noexcept;
    bool DuplicateFrom(const ScriptVariantCS2_t& src) noexcept;
    std::string FormatToString() const;
    static const char* TypeToString(ScriptDataTypeEx_t type) noexcept;
};
static_assert(sizeof(ScriptVariantCS2_t) == 0x10);
static_assert(offsetof(ScriptVariantCS2_t, m_type) == 0x08);
static_assert(offsetof(ScriptVariantCS2_t, m_flags) == 0x0A);

struct ScriptClassDesc_t;

using ScriptBindingFunc_t = void(*)(
    void* pFunction,
    void* pContext,
    ScriptVariantCS2_t* pArguments,
    int32_t nArguments,
    ScriptVariantCS2_t* pReturn);

// Verified 0x50-byte layout in vscript.dll @ 0x180011770 (CLuaVM::CallBoundFunction)
// and 0x18003e800 (CScriptManager::CreateVM).
struct ScriptFunctionBinding_t {
    const char*        m_pszScriptName{nullptr};                               // +0x00
    const char*        m_pszFunction{nullptr};                                 // +0x08
    const char*        m_pszDescription{nullptr};                              // +0x10
    ScriptDataTypeEx_t m_ReturnType{ScriptDataTypeEx_t::FIELD_VOID};           // +0x18
    int8_t             m_nOptionalParams{0};                                   // +0x19
    int8_t             m_nParamCount{0};                                       // +0x1A (max 16)
    ScriptDataTypeEx_t m_ParamTypes[16]{};                                     // +0x1B..+0x2A
    uint8_t            m_pad2B[5]{};                                           // +0x2B..+0x2F
    ScriptClassDesc_t* m_pClassDesc{nullptr};                                  // +0x30
    ScriptBindingFunc_t m_pfnBinding{nullptr};                                 // +0x38
    void*              m_pFunction{nullptr};                                   // +0x40
    uint32_t           m_flags{0};                                             // +0x48 (bit 0 = SF_MEMBER_FUNC)
    uint32_t           m_pad4C{0};                                             // +0x4C
};
static_assert(sizeof(ScriptFunctionBinding_t) == 0x50);
static_assert(offsetof(ScriptFunctionBinding_t, m_ReturnType) == 0x18);
static_assert(offsetof(ScriptFunctionBinding_t, m_ParamTypes) == 0x1B);
static_assert(offsetof(ScriptFunctionBinding_t, m_pClassDesc) == 0x30);
static_assert(offsetof(ScriptFunctionBinding_t, m_pfnBinding) == 0x38);
static_assert(offsetof(ScriptFunctionBinding_t, m_flags) == 0x48);

// Verified 0x48-byte layout in vscript.dll @ 0x180012140 (CLuaVM::RegisterClass),
// 0x180011660 (Class_Constructor), and 0x180011710 (ValidateInstanceUserdata).
struct ScriptClassDesc_t {
    const char*              m_pszScriptName{nullptr};      // +0x00
    const char*              m_pszClassname{nullptr};       // +0x08
    const char*              m_pszDescription{nullptr};     // +0x10
    ScriptClassDesc_t*       m_pBaseDesc{nullptr};          // +0x18
    int32_t                  m_nFunctionCount{0};           // +0x20
    uint32_t                 m_pad24{0};                    // +0x24
    ScriptFunctionBinding_t* m_pFunctionBindings{nullptr};  // +0x28 (stride 0x50)
    void*                    m_pNextDesc{nullptr};          // +0x30
    void* (*m_pfnConstruct)(){nullptr};                     // +0x38
    void  (*m_pfnDestruct)(void*){nullptr};                 // +0x40
};
static_assert(sizeof(ScriptClassDesc_t) == 0x48);
static_assert(offsetof(ScriptClassDesc_t, m_pBaseDesc) == 0x18);
static_assert(offsetof(ScriptClassDesc_t, m_nFunctionCount) == 0x20);
static_assert(offsetof(ScriptClassDesc_t, m_pFunctionBindings) == 0x28);
static_assert(offsetof(ScriptClassDesc_t, m_pfnConstruct) == 0x38);
static_assert(offsetof(ScriptClassDesc_t, m_pfnDestruct) == 0x40);

// Documented 64-slot IScriptVM vtable layout observed in vscript.dll @ 0x180127cb0 (CLuaVM)
// Key slots:
//   [ 0] +0x000: ~IScriptVM / scalar_deleting_destructor (0x180014470)
//   [ 1] +0x008: Init (0x18000ddb0)
//   [ 2] +0x010: Shutdown (0x18000e780)
//   [ 3] +0x018: Disable (0x18000e7d0)
//   [ 4] +0x020: GetLanguage (0x18000dda0 -> 1 for CLuaVM, 2 for CNullScriptVM)
//   [ 5] +0x028: GetLanguageName (0x18000dd90 -> "Lua")
//   [ 6] +0x030: GetInternalState (0x180012b20)
//   [ 8] +0x040: Frame (0x180012bc0)
//   [ 9] +0x048: DumpState (0x180012b30)
//   [11] +0x058: ConnectDebugger (0x18000e800)
//   [13] +0x068: CompileScript (0x18000f100)
//   [14] +0x070: CompileAndRunScript (0x18000f070)
//   [15] +0x078: Run (0x18000ebf0)
//   [16] +0x080: ReleaseScript (0x18000eeb0)
//   [18] +0x090: CreateScope (0x18000ea20)
//   [20] +0x0A0: ReleaseScope (0x18000eba0)
//   [21] +0x0A8: LookupFunction (0x18000f3c0)
//   [23] +0x0B8: ExecuteFunction (0x18000f4b0)
//   [24] +0x0C0: RegisterFunction (0x180011fe0)
//   [25] +0x0C8: RegisterClass (0x180012130 -> 0x180012140)
//   [27] +0x0D8: RegisterInstance (0x1800127e0)
//   [28] +0x0E0: RemoveInstance (0x1800128e0)
//   [33] +0x108: SetValue (0x18000fed0)
//   [43] +0x158: GetValue (0x18000fa00)
//   [45] +0x168: CopyValue (0x18000fc80)
//   [46] +0x170: ReleaseValue (0x18000fcf0)
//   [56] +0x1C0: SetOutputCallback (0x18000e7e0)
//   [57] +0x1C8: SetErrorCallback (0x18000e7f0)
//   [58] +0x1D0: RaiseError (0x18000ebd0)
//   [59] +0x1D8: GetGlobalScope (0x18000e8c0)

// Reconstructed LuaJIT 2.x VM wrapper (CLuaVM in vscript.dll, 0x88 bytes)
class CLuaVM final : public IScriptVM {
public:
    CLuaVM() = default;
    ~CLuaVM() override = default;

    bool Init() override;
    void Shutdown() override;
    ScriptLanguage_t GetLanguage() const override { return static_cast<ScriptLanguage_t>(1); }
    const char* GetLanguageName() const override { return "Lua"; }

    bool Run(const char* pszScript, bool bWait = true) override;
    void* CreateScope(const char* pszScope, void* hParent = nullptr) override;
    void  ReleaseScope(void* hScope) override;
    size_t GetMemoryUsageBytes() const override { return m_nMemoryBytes; }

    // vscript.dll @ 0x180011fe0, 0x180012140, 0x180011770
    void RegisterFunction(const ScriptFunctionBinding_t* pBinding);
    bool RegisterClass(const ScriptClassDesc_t* pClassDesc);
    bool CallBoundFunction(
        const ScriptFunctionBinding_t* pBinding,
        void* pContext,
        ScriptVariantCS2_t* pArguments,
        int32_t nArguments,
        ScriptVariantCS2_t* pReturn);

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
    std::vector<const ScriptFunctionBinding_t*> m_BoundFunctions;
    std::vector<const ScriptClassDesc_t*> m_BoundClasses;
    uint64_t m_nNextScopeId{1};
};

// Reconstructed CNullScriptVM in vscript.dll (0x8 bytes, vtable @ 0x18012ad50, GetLanguage() == 2)
class CNullScriptVM final : public IScriptVM {
public:
    CNullScriptVM() = default;
    ~CNullScriptVM() override = default;

    bool Init() override { return true; }
    void Shutdown() override {}
    ScriptLanguage_t GetLanguage() const override { return static_cast<ScriptLanguage_t>(2); }
    const char* GetLanguageName() const override { return "Null"; }

    bool Run(const char* pszScript, bool bWait = true) override { (void)pszScript; (void)bWait; return true; }
    void* CreateScope(const char* pszScope, void* hParent = nullptr) override { (void)pszScope; (void)hParent; return nullptr; }
    void  ReleaseScope(void* hScope) override { (void)hScope; }
    size_t GetMemoryUsageBytes() const override { return 0; }
};

class CScriptManager final : public IScriptManager {
public:
    CScriptManager() = default;
    ~CScriptManager() override = default;

    bool Connect(void* (*factory)(const char*, int*)) override;
    void Disconnect() override;
    int  Init() override;
    void Shutdown() override;

    // vscript.dll @ 0x18003e800: language==1 -> CLuaVM (0x88), language==2 -> CNullScriptVM (0x8)
    IScriptVM* CreateVM(ScriptLanguage_t language = static_cast<ScriptLanguage_t>(1)) override;
    void       DestroyVM(IScriptVM* pVM) override;
    size_t     GetActiveVMCount() const { return m_ActiveVMs.size(); }

private:
    void* (*m_pFactory)(const char*, int*){nullptr};
    std::vector<std::unique_ptr<IScriptVM>> m_ActiveVMs;
    bool m_bInitialized{false};
};

} // namespace cs2::vscript
