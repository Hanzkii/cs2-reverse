# Host Scheduling & Engine Bridge Architecture (`host.dll`)

> **Binary Target**: `host.dll` (CS2 Build `27045800`, 4,077 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/host/ihost.hpp`](../sdk/include/host/ihost.hpp), [`game/host/host.hpp`](../game/host/host.hpp), [`game/host/host.cpp`](../game/host/host.cpp)

---

## 1. Overview & Exported ABI Surface

`host.dll` coordinates CS2's top-level frame scheduling, `fps_max` frame-time clamping, player-slot diffchecking diagnostics, and the game-to-engine handoff bridge between `engine2.dll`, `client.dll`, and `server.dll`.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x0001f6b0` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x0001fb90` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x000c44c0` | Factory for `Host001` (`IHost`) |
| `InstallSchemaBindings` | `0x000cd480` | Registers `host.dll` SchemaSystem types |
| `GetResourceManifestCount` | `0x000cd890` | Returns registered resource manifest count |
| `GetResourceManifests` | `0x000cd8a0` | Enumerates resource manifests |

---

## 2. Host Frame & Map Load Handoff

```mermaid
flowchart TD
    A["engine2.dll Main Loop"] --> B["Host001::RunFrame(delta)"]
    B --> C{"fps_max > 0?"}
    C -->|"Yes"| D["Clamp Frame Time >= 1 / fps_max"]
    C -->|"No"| E["Use Raw Frame Delta"]
    D --> F["Advance 64-Tick Sub-Tick Bridge"]
    E --> F
    F --> G{"Map Transition?"}
    G -->|"Yes"| H["BeginMapLoad -> EndMapLoad"]
    G -->|"No"| I["Continue Active Match Tick"]
```

---

## 3. `.pdata` Function Coverage

All **4,077** `.pdata` entries in `host.dll` are registered in `data/function_signatures.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
