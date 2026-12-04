# `inputsystem.dll` Complete Engine Architecture (257 / 257 Engine Functions Mapped)

`inputsystem.dll` (`~302 KB`, build `27045800`) is Source 2's platform input abstraction layer bridging **SDL3**, **Win32 RawInput / WndProc / IME**, and **Source 2 UI/gameplay consumers** (`PanoramaUIEngine001`, `IMEManager001`).

## 1. Binary Function Breakdown (`.pdata` vs Ghidra)

| Metric | Count | Notes |
| :--- | :---: | :--- |
| **PE `.pdata` Entries** | `849` | Total x64 `RUNTIME_FUNCTION` entries (`vsize = 10,188 B`) |
| **Ghidra Functions** | `581` | `257` Valve engine functions (`0x180001000`–`0x18001ffc0`) + `324` MSVC CRT / `__GSHandlerCheck` / C++ EH / atexit stubs (`0x180020000+`) |
| **Engine Functions Reversed** | `257 / 257` (`100%`) | Every non-CRT function in `inputsystem.dll` decompiled and named |
| **Canonical Signatures** | `29` | Registered in `data/function_signatures.json` with 100% unique pattern matches |
| **Reconstructed C++20** | `3 files` | [`sdk/include/inputsystem/iinputsystem.hpp`](../sdk/include/inputsystem/iinputsystem.hpp), [`game/input/inputsystem.hpp`](../game/input/inputsystem.hpp), [`game/input/inputsystem.cpp`](../game/input/inputsystem.cpp) |

---

## 2. Core Subsystems

### 2.1 `CInputSystem` (`InputSystemVersion001`, 106 VTable Slots)
- **Initialization & Lifecycle**: `CInputSystem::Connect` (`0x180003570`) binds `PanoramaUIEngine001` and `IMEManager001`; `CInputSystem::InitInternal` (`0x180003280`) loads SDL3, parses `GameInfo` / command-line flags, builds keyboard/scancode tables, opens up to 4 SDL joysticks, and installs `SDLWindowsMessageHook` (`0x1800031a0`).
- **Double-Buffered State & Event Queue**: `CInputSystem::PollInputState` (`0x180005940`) swaps two `0x1240`-byte `InputState_t` snapshots and calls `PollInputState_SDL` (`0x180005500`). Events are `0x38`-byte `InputEvent_t` packets queued into `CUtlVector<InputEvent_t>` (`+0x1280`) via `CInputSystem::PostEvent` (`0x180005f80`).
- **SDL3 Event Dispatch**: `CInputSystem::ProcessSDLEvent` (`0x180006c70`) translates SDL keyboard (`0x300`/`0x301`/`0x303`/`0x304`), mouse (`0x400`–`0x403`), joystick (`0x605`/`0x606`), touch (`0x700`–`0x702`), and window focus events into Source 2 `InputEventType_t` packets.
- **Win32 Windowing & IME**: `CInputSystem::AttachToWindow` (`0x1800039e0`) subclasses `GWLP_WNDPROC` to `WindowProcThunk` -> `CInputSystem::WindowProc` (`0x180008850`), handling `WM_ACTIVATE`, `WM_DROPFILES`, `WM_SYSCOMMAND`, `WM_POWERBROADCAST`, and IME composition via a hidden `"VALVEIME001"` window (`InitIMEWindow` at `0x18000bc50`).

### 2.2 `CInputStackSystem` (`InputStackSystemVersion001`, 30 VTable Slots)
Manages a priority stack of `0xF8`-byte `InputContext_t` entries (`PushInputContext` at `0x1800018a0`, `PopInputContext` at `0x180001a20`, `MoveContextAbove`/`Below`, `IsTopmostEnabledContext`), pushing cursor visibility, relative mouse mode, Win32 capture (`+0x2640`), SDL window grab (`+0x2648`), and IME state down to `CInputSystem` via `UpdateContextState` (`0x1800021a0`).

### 2.3 Cursor DPI Scaling & Asset Cache
- `CInputSystem::InitDefaultCursors` (`0x1800092c0`) allocates 26 default system cursors (`+0x4CA..+0x4E3`).
- `CInputSystem::LoadCursorFromFile` (`0x18000a530`) loads `.bmp` + `cursor.res` `KeyValues` hotspot metadata into `0x30`-byte `CursorEntry_t` records cached in `CUtlSymbolTable`.
- `CInputSystem::ScaleCursorEntry` (`0x18000a050`) selects the closest resolution surface for `m_flCursorScale` (`+0x2868`), scales via `SDL_BlitScaled`, and builds an `SDL_ColorCursor`.

### 2.4 Keycode / Scancode Translation & Localization
- `InitScanCodeToButtonCodeTables` (`0x18000cba0`) & `InitUSKeyboardLayoutMapping` (`0x18000d290`) map Win32 scancodes <-> `ButtonCode_t` <-> virtual keys (with US `"00000409"` layout fallback).
- `InitSDLKeyCodeRBTree` (`0x18000d4e0`) & `InitSDLScancodeTables` (`0x180014760`) populate the SDL3 keycode Red-Black tree and scancode lookup tables.
- `BuildLocalizedButtonNames` (`0x180014c30`) resolves `Valve_ButtonCodeName_*` strings via `ILocalize` into `CUtlBuffer`.

### 2.5 Embedded Utilities (`0x180015df0`–`0x18001ffc0`)
The upper half of `inputsystem.dll`'s engine section (`129` functions) consists of statically linked Tier0/Tier1 utilities:
- **AppSystem & ConVar/ConCommand** (`64` functions): `ConnectInterfaces`, `ReconnectInterface`, `ExtractModuleMetadata`, `ConVar_Register`, `ConVar` type parsers & string formatters, `CUtlRBTree` rotations, `CUtlMemoryPool` (`16`/`64`/`192` B), and `CUtlSymbolTable` lookups.
- **KeyValues3, ResourceManifests & SchemaBindings** (`65` functions): `CKeyValues3Context` cluster pools, `CKV3Table` introsort (`V_stricmp_fast`), `CUtlLeanHashMap` (8B/12B), `GetResourceManifests`, and 4-pass `InstallSchemaBindings`.

---

## 3. Registered ConVars & ConCommands
| Name | Default | Role |
| :--- | :---: | :--- |
| `cl_cursor_scale` | `1.0f` | Cursor bitmap scale multiplier (`OnCursorScaleChanged` at `0x180002950`) |
| `cl_auto_cursor_scale` | `true` | Automatically scales cursors for high-DPI displays |
| `cl_input_enable_raw_keyboard` | `false` | Enables `SDL_WINDOWS_RAW_KEYBOARD` hint |
| `cl_joystick_enabled` | `true` | Enables SDL joystick/gamepad polling |
| `joy_axisbutton_threshold` | `0.3f` | Analog axis deadzone/button threshold |
| `key_updatelayout` | `ConCommand` | Refreshes keyboard layout & localized button names |
