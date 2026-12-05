# Mesh System Architecture (`meshsystem.dll`)

> **Binary Target**: `meshsystem.dll` (CS2 Build `27045800`, 5,583 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/meshsystem/imeshsystem.hpp`](../sdk/include/meshsystem/imeshsystem.hpp), [`game/meshsystem/meshsystem.hpp`](../game/meshsystem/meshsystem.hpp), [`game/meshsystem/meshsystem.cpp`](../game/meshsystem/meshsystem.cpp)

---

## 1. Overview & Exported ABI Surface

`meshsystem.dll` manages 3D geometry streaming (`.vmesh_c`), vertex skinning buffers, LOD selection, morph texture atlases (`CMorphSetData`), and facial flex controller rule evaluation (`CFlexRule`).

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x000300d0` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x00030520` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x00101e80` | Factory for `MeshSystem001` (`IMeshSystem`) |
| `GetResourceManifestCount` | `0x00103a70` | Returns `.vmesh_c` manifest count |
| `GetResourceManifests` | `0x00103a80` | Enumerates mesh resource manifests |
| `InstallSchemaBindings` | `0x00103cd0` | Registers `CMorphSetData` and mesh schemas |

---

## 2. Geometry & Morph Deformation Pipeline

```mermaid
flowchart TD
    A["Model Load (.vmdl_c / .vmesh_c)"] --> B["MeshSystem001::FindOrCreateMesh"]
    B --> C["Allocate Vertex & Index Streaming Buffers"]
    C --> D["Bind CMorphSetData Texture Atlas (m_nWidth x m_nHeight)"]
    D --> E["EvaluateFlexRules -> Clamp Morph Weights"]
    E --> F["Submit Skinned & Morphed Geometry to RenderSystem"]
```

---

## 3. `.pdata` Function Coverage

All **5,583** `.pdata` entries in `meshsystem.dll` are registered in `data/function_signatures.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
