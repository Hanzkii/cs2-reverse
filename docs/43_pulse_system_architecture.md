# Pulse Visual Scripting & Bytecode VM (`pulse_system.dll`)

> **Binary Target**: `pulse_system.dll` (CS2 Build `27045800`, 6,354 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/pulse_system/ipulse_system.hpp`](../sdk/include/pulse_system/ipulse_system.hpp), [`game/pulse_system/pulse_system.hpp`](../game/pulse_system/pulse_system.hpp), [`game/pulse_system/pulse_system.cpp`](../game/pulse_system/pulse_system.cpp)

---

## 1. Overview & Exported ABI Surface

`pulse_system.dll` hosts Source 2's Pulse visual node-graph execution engine (`IPulseSystem_001`). It executes compiled `.vpulse_c` graph definitions (`CPulseGraphDef`) via a 56-byte fixed-stride bytecode VM (`PGDInstruction_t`) and fiber-based coroutine cursors.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x00021610` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x00021a60` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x000fdef0` | Factory for `IPulseSystem_001` (`IPulseSystem`) |
| `InstallSchemaBindings` | `0x001010a0` | Registers `CPulse_OutflowConnection` & Pulse schemas |
| `GetResourceManifestCount` | `0x001014b0` | Returns `.vpulse_c` resource manifest count |
| `GetResourceManifests` | `0x001014c0` | Enumerates Pulse resource manifests |

---

## 2. 56-Byte Bytecode VM Execution Loop

```mermaid
flowchart TD
    A["IPulseSystem_001::CreateGraphInstance"] --> B["Load .vpulse_c Chunks & Outflow Table"]
    B --> C["Spawn Fiber Cursor"]
    C --> D["Dispatch 56-Byte PGDInstruction_t (0x18008f810)"]
    D -->|"Outflow Jump"| E["Resolve CPulse_OutflowConnection (m_nDestChunk, m_nInstruction)"]
    D -->|"Async Yield"| F["Suspend Fiber Until Next UpdateGraphs(dt)"]
    E --> D
    F --> D
```

---

## 3. `.pdata` Function Coverage

All **6,354** `.pdata` entries in `pulse_system.dll` are registered in `data/function_signatures.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
