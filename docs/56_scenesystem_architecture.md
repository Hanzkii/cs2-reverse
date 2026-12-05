# Scene System & Render Pass Orchestration (`scenesystem.dll`)

> **Binary Target**: `scenesystem.dll` (CS2 Build `27045800`, 20,232 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/scenesystem/iscenesystem.hpp`](../sdk/include/scenesystem/iscenesystem.hpp), [`game/scenesystem/scenesystem.hpp`](../game/scenesystem/scenesystem.hpp), [`game/scenesystem/scenesystem.cpp`](../game/scenesystem/scenesystem.cpp)

---

## 1. Overview & Exported ABI Surface

`scenesystem.dll` orchestrates Source 2's high-level scene graph (`SceneSystem_002`), GPU-driven occlusion culling, clustered forward+ light binning, and shadow atlas allocation before submitting passes to `rendersystemdx11.dll` / `rendersystemvulkan.dll`.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x00161cd0` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x00162190` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x004c7960` | Factory for `SceneSystem_002` (`ISceneSystem`) |
| `GetResourceManifestCount` | `0x004c81d0` | Returns registered resource manifest count |
| `GetResourceManifests` | `0x004c81e0` | Enumerates scene resource manifests |
| `InstallSchemaBindings` | `0x004c86d0` | Registers reflected SchemaSystem types |

---

## 2. Scene Graph & Shadow Atlas Pipeline

```mermaid
flowchart TD
    A["SceneViewDesc (Origin, FOV, Viewport)"] --> B["SceneSystem_002::RenderView"]
    B --> C["GPU-Driven Frustum & Hi-Z Occlusion Culling"]
    C --> D["Clustered Light Binner & Shadow Atlas Packing"]
    D --> E["Sort Opaque / Translucent / Volumetric Draw Calls"]
    E --> F["Submit Command Lists to RenderDeviceMgr001"]
```

---

## 3. `.pdata` Function Coverage

All **20,232** `.pdata` entries in `scenesystem.dll` are registered in `data/signatures/scenesystem.dll.json` (and `data/function_signatures.json`) and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
