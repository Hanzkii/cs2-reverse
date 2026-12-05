# VScript & Embedded LuaJIT 2.x Runtime (`vscript.dll`)

> **Binary**: `game/bin/win64/vscript.dll` (Build `27045800` · `3,283 / 3,283` `.pdata` functions reversed)  
> **SDK Header**: [`sdk/include/vscript/ivscript.hpp`](../sdk/include/vscript/ivscript.hpp)  
> **C++20 Reconstruction**: [`game/vscript/vscript.hpp`](../game/vscript/vscript.hpp) · [`game/vscript/vscript.cpp`](../game/vscript/vscript.cpp)

---

## 1. Architectural Overview (`VScriptManager010`)

`vscript.dll` embeds **LuaJIT 2.x** behind Source 2's `CScriptManager` / `IScriptVM` abstraction, exposing `Vector` and `QAngle` userdata metatables, hierarchical script scopes, and a full trace-compiling JIT pipeline.

```mermaid
flowchart LR
    MGR["CScriptManager (VScriptManager010)"] -->|"CreateVM (SL_LUA)"| VM["CLuaVM / lua_State"]
    VM -->|"luaV_execute (0x180001000)"| INTERP["Bytecode Interpreter"]
    INTERP -->|"Hot Loop"| REC["lj_record / lj_ffrecord"]
    REC -->|"SSA IR + Fold"| OPT["lj_ir / lj_opt_fold / lj_opt_mem"]
    OPT -->|"x64 Machine Code"| ASM["lj_asm_x86 & Snapshots"]
```

---

## 2. Subsystems & ConVars

- **Engine Bindings (`0x1800099c0`–`0x18000b5d0`)**: `CLuaVM` registers 12-byte userdata metatables for `Vector` (`__index`, `__newindex`, `__add`, `__sub`, `__mul`, `__div`, `__unm`, `Length`, `Length2D`, `LengthSqr`, `Dot`, `Cross`, `Normalized`, `Lerp`) and `QAngle`.
- **LuaJIT 2.x JIT Compiler (`0x180078680`–`0x1800badf0`)**: Includes `lj_snap` snapshot replay/unsinking, `lj_record` trace recording, `lj_ir` & `lj_opt_fold` / `lj_opt_mem` alias/forwarding passes, `lj_ffrecord` fast-function recorders, and `lj_asm_x86` x64 code emission.
- **ConVars & ConCommands**: `lua_assert_on_error` (`0x180004f00`), `lua_shipping_assert_on_error` (`0x180004fb0`), `lua_is_currently_executing` (`0x180005060`), and `lua_report_memory` (`0x180005110`).
