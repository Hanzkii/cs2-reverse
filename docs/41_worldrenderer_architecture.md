# World Renderer Architecture (`worldrenderer.dll`)

> **Binary Target**: `worldrenderer.dll` (CS2 Build `27045800`, 6,033 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/worldrenderer/iworldrenderer.hpp`](../sdk/include/worldrenderer/iworldrenderer.hpp), [`game/worldrenderer/worldrenderer.hpp`](../game/worldrenderer/worldrenderer.hpp), [`game/worldrenderer/worldrenderer.cpp`](../game/worldrenderer/worldrenderer.cpp)

---

## 1. Overview & Exported ABI Surface

`worldrenderer.dll` handles Source 2's static map geometry (`.vwrld_c`), spatial cluster octree traversal, Potentially Visible Set (PVS) occlusion culling, and GPU draw-batch aggregation.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x0002ec60` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x0002f0b0` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x000fd680` | Factory for `WorldRendererBuilder001` (`IWorldRendererMgr`) |
| `GetResourceManifestCount` | `0x000ff260` | Returns `.vwrld_c` resource manifest count |
| `GetResourceManifests` | `0x000ff270` | Enumerates world resource manifests |
| `InstallSchemaBindings` | `0x000ff5a0` | Registers reflected world renderer schemas |

---

## 2. Static World Batching & PVS Culling

```mermaid
flowchart TD
    A["Load .vwrld_c Map Resource"] --> B["Build WorldClusterNode Spatial Tree"]
    B --> C["Camera Frustum & PVS Bitset"]
    C --> D["CollectVisibleBatches(camera_pos, max_view_dist)"]
    D --> E{"Node AABB Within View & PVS?"}
    E -->|"Yes"| F["Emit WorldDrawBatch to SceneSystem"]
    E -->|"No"| G["Cull Static Geometry Cluster"]
```

---

## 3. `.pdata` Function Coverage

All **6,033** `.pdata` entries in `worldrenderer.dll` are registered in `data/function_signatures.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
