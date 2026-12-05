#pragma once

#include <cstdint>
#include <cstddef>
#include <string_view>

namespace cs2::vscript {

// Exported AppSystem interface identifier in vscript.dll
inline constexpr const char* VSCRIPT_INTERFACE_VERSION = "VScriptManager010";

enum class ScriptLanguage_t : int32_t {
    SL_NONE     = 0,
    SL_GAMEMONKEY = 1,
    SL_SQUIRREL = 2,
    SL_LUA      = 3, // LuaJIT 2.x in CS2 vscript.dll
    SL_PYTHON   = 4,
};

enum class ScriptDataType_t : int16_t {
    FIELD_VOID    = 0,
    FIELD_FLOAT   = 1,
    FIELD_CSTRING = 2,
    FIELD_VECTOR  = 3,
    FIELD_INTEGER = 5,
    FIELD_BOOLEAN = 6,
    FIELD_QANGLE  = 7,
    FIELD_HSCRIPT = 8,
};

struct ScriptVariant_t {
    ScriptDataType_t m_Type{ScriptDataType_t::FIELD_VOID};
    uint16_t         m_Flags{0};
    union {
        int32_t  m_Int;
        float    m_Float;
        bool     m_Bool;
        const char* m_pszString;
        void*    m_hScript;
    };
};

class IScriptVM {
public:
    virtual ~IScriptVM() = default;
    virtual bool Init() = 0;
    virtual void Shutdown() = 0;
    virtual ScriptLanguage_t GetLanguage() const = 0;
    virtual const char* GetLanguageName() const = 0;

    virtual bool Run(const char* pszScript, bool bWait = true) = 0;
    virtual void* CreateScope(const char* pszScope, void* hParent = nullptr) = 0;
    virtual void  ReleaseScope(void* hScope) = 0;
    virtual size_t GetMemoryUsageBytes() const = 0;
};

class IScriptManager {
public:
    virtual ~IScriptManager() = default;
    virtual bool Connect(void* (*factory)(const char*, int*)) = 0;
    virtual void Disconnect() = 0;
    virtual int  Init() = 0;
    virtual void Shutdown() = 0;

    virtual IScriptVM* CreateVM(ScriptLanguage_t language = ScriptLanguage_t::SL_LUA) = 0;
    virtual void       DestroyVM(IScriptVM* pVM) = 0;
};

} // namespace cs2::vscript
