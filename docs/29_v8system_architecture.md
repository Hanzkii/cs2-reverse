# V8 JavaScript Runtime & Resource Loader (`v8system.dll`)

> **Binary**: `game/bin/win64/v8system.dll` (Build `27045800` · `233,624` bytes · `737 / 737` `.pdata` functions reversed)  
> **SDK Header**: [`sdk/include/v8system/iv8system.hpp`](../sdk/include/v8system/iv8system.hpp)  
> **C++20 Reconstruction**: [`game/v8system/v8system.hpp`](../game/v8system/v8system.hpp) · [`game/v8system/v8system.cpp`](../game/v8system/v8system.cpp)

---

## 1. Architectural Overview

`v8system.dll` hosts Source 2's embedded **V8 JavaScript engine**, bridging Panorama UI / VScript execution, compiled script resource loading (`.vjs` / `.vts`), heap limit enforcement, and KeyValues3 metadata serialization.

```mermaid
flowchart LR
    RS["ResourceSystem (g_pResourceSystem)"] -->|"FourCC 'vts' (0x737476)"| VTS["CV8ResourceLoader::LoadResourceDataAndStats"]
    RS -->|"FourCC 'vjs' (0x736a76)"| VJS["CV8ResourceLoader::LoadCompiledScriptData"]
    INIT["CV8System::Init (0x1800026a0)"] -->|"SetFlagsFromString"| V8["v8::V8::InitializePlatform / Initialize"]
    V8 --> ISO["v8::Isolate (+0x28)"]
    ISO -->|"NearHeapLimit"| OOM["CV8System::NearHeapLimitCallback (0x180002520)"]
    OOM -->|"limit == max_mb << 20"| DMP["InvokeMiniDumpHandler"]
    OOM -->|"else"| DBL["Double Limit <= max_mb"]
    ISO -->|"PromiseReject"| PRJ["CV8System::InspectV8ValueInCurrentContext (0x180002320)"]
```

---

## 2. ConVars & ConCommands

| Name | Default | Address | Purpose |
| :--- | :--- | :--- | :--- |
| `v8_jitless` | `false` | `0x180001090` | Appends `--jitless` to `v8::V8::SetFlagsFromString` during `CV8System::Init`. |
| `v8_stack_size` | `384` kB | `0x180001140` | Configures V8 isolate stack size flag (`--stack-size=<kB>`). |
| `v8_maximum_heap_size_mb` | `512` MB | `0x1800011f0` | Hard heap limit (`MB << 20`) enforced by `NearHeapLimitCallback`. |
| `v8_dump_heap_snapshot` | Command | `0x1800012a0` | Captures a V8 heap snapshot from the active isolate. |
| `v8_write_heap_stats` | Command | `0x180001310` | Invokes `CV8System::DumpHeapStatistics` to the `V8System` logging channel. |

---

## 3. Compiled Resource Loaders (`CV8ResourceLoader`)

### 3.1 `.vts` Text & Stats (`LoadResourceDataAndStats`, `0x180001980`)
- Registered under FourCC `0x737476` (`"vts"`).
- Extracts `DATA` (`0x41544144`) and `STAT` (`0x54415453`) blocks when `resourceVersion == 2`.
- Parses `STAT` as **KeyValues3** and returns a `0x20`-byte `V8ResourceDataStats_t` (`{ m_pData, m_nDataSize, m_pKV3Stats }`).

### 3.2 `.vjs` Compiled Script (`LoadCompiledScriptData`, `0x180001b30`)
- Registered under FourCC `0x736a76` (`"vjs"`).
- Extracts `DATA` (`0x41544144`) supporting two resource versions:
  - **Version 4**: Raw null-terminated script payload.
  - **Version 3**: Wraps `DATA` in `CUtlBuffer`, advances past the 6-byte (`uint32` + `uint16`) header, and copies the remaining script payload.
- Returns a `0x10`-byte `V8CompiledScriptData_t` (`{ m_pData, m_nDataSize }`).

---

## 4. Isolate Lifecycle & Heap Protection

1. **Initialization (`CV8System::Init`, `0x1800026a0`)**:
   - Flushes deferred ConVars, registers `"vts"` and `"vjs"` resource loaders, applies V8 flags (`v8_stack_size`, `v8_jitless`), initializes `v8::platform::NewDefaultPlatform(1)`, and creates `m_pIsolate` (`this + 0x28`).
   - Attaches `FatalErrorHandler` (`0x1800022c0`), `NearHeapLimitCallback` (`0x180002520`), and stack-trace capture (`10` frames, flags `0xf`), then enters the isolate.
2. **Near-Heap-Limit (`CV8System::NearHeapLimitCallback`, `0x180002520`)**:
   - Logs full `v8::HeapStatistics` and per-space `v8::HeapSpaceStatistics` via `DumpHeapStatistics` (`0x180001df0`).
   - Doubles the current heap limit up to `v8_maximum_heap_size_mb << 20`; if already at the hard limit, triggers `InvokeMiniDumpHandler` once.
3. **Teardown (`CV8System::Shutdown`, `0x180002900`)**:
   - Clears `m_PromiseRejectCallbacks` (`this + 0x38`), exits and disposes `m_pIsolate`, calls `v8::V8::Dispose()` / `DisposePlatform()`, and unregisters `"vjs"` / `"vts"` loaders.
