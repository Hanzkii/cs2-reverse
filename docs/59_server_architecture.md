# Authoritative Server Simulation (`server.dll`)

> **Binary Target**: `server.dll` (CS2 Build `27045800`, 108,614 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/server/iserver_game.hpp`](../sdk/include/server/iserver_game.hpp), [`game/server/server.hpp`](../game/server/server.hpp), [`game/server/server.cpp`](../game/server/server.cpp)

---

## 1. Overview & Exported ABI Surface

`server.dll` executes Counter-Strike 2's authoritative 64-tick server simulation (`Source2Server001`): player controller/pawn possession, sub-tick lag compensation (`CLagCompensationManager`), bullet penetration & armor damage, volumetric smoke line-of-sight (`LineOfSightThroughSmoke`), and entity delta serialization.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x00fe9c10` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x00fea390` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x016968d0` | Factory for `Source2Server001` (`ISource2ServerDLL`) |
| `GetResourceManifestCount` | `0x016a3660` | Returns registered resource manifest count |
| `GetResourceManifests` | `0x016a3670` | Enumerates server entity/map manifests |
| `InstallSchemaBindings` | `0x016a5710` | Registers `CCSPlayerController`, `CCSPlayerPawn`, and server schemas |

---

## 2. Authoritative 64-Tick Simulation Loop

```mermaid
flowchart TD
    A["engine2.dll Tick Dispatch"] --> B["Source2Server001::GameFrame(simulating)"]
    B --> C["Process Client CUserCmd Sub-Tick Inputs"]
    C --> D["CLagCompensationManager::StartLagCompensation"]
    D --> E["Weapon Fire, Penetration & Kevlar Damage"]
    E --> F["Tick Smoke Voxels, Projectiles & Bot AI"]
    F --> G["Emit Snapshot Deltas to Engine2"]
```

---

## 3. `.pdata` Function Coverage

All **108,614** `.pdata` entries in `server.dll` are registered in `data/signatures/server.dll.json` (and `data/function_signatures.json`) and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
