# Scene File Cache Architecture (`scenefilecache.dll`)

> **Binary Target**: `scenefilecache.dll` (CS2 Build `27045800`, 3,692 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/scenefilecache/iscenefilecache.hpp`](../sdk/include/scenefilecache/iscenefilecache.hpp), [`game/scenefilecache/scenefilecache.hpp`](../game/scenefilecache/scenefilecache.hpp), [`game/scenefilecache/scenefilecache.cpp`](../game/scenefilecache/scenefilecache.cpp)

---

## 1. Overview & Exported ABI Surface

`scenefilecache.dll` caches compiled Valve Choreography Data (`.vcd_c`), synchronized facial gesture tracks, and audio cue timing tables for both `server.dll` and `client.dll`.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x0000c9f0` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x0000ce40` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x0009ca40` | Factory for `SceneFileCache002` (`ISceneFileCache`) |
| `InstallSchemaBindings` | `0x000a0610` | Registers `scenefilecache.dll` SchemaSystem types |
| `GetResourceManifestCount` | `0x000a0af0` | Returns registered resource manifest count |
| `GetResourceManifests` | `0x000a0b00` | Enumerates `.vcd_c` resource manifests |

---

## 2. Choreography Cache Lookup Pipeline

```mermaid
flowchart TD
    A["Server / Client Choreography Request"] --> B["SceneFileCache002::GetSceneCachedData"]
    B --> C["Normalize Path & Compute CRC32"]
    C --> D{"Entry in Scene Cache?"}
    D -->|"Hit"| E["GetSceneBufferSize & GetSceneData"]
    D -->|"Miss"| F["Stream .vcd_c via ResourceSystem013"]
    F --> E
    E --> G["Decode Audio Cue & Facial Flex Timelines"]
```

---

## 3. `.pdata` Function Coverage

All **3,692** `.pdata` entries in `scenefilecache.dll` are registered in `data/function_signatures.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
