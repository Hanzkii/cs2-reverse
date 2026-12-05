# Material System 2 Architecture (`materialsystem2.dll`)

> **Binary Target**: `materialsystem2.dll` (CS2 Build `27045800`, 4,122 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/materialsystem2/imaterialsystem2.hpp`](../sdk/include/materialsystem2/imaterialsystem2.hpp), [`game/materialsystem2/materialsystem2.hpp`](../game/materialsystem2/materialsystem2.hpp), [`game/materialsystem2/materialsystem2.cpp`](../game/materialsystem2/materialsystem2.cpp)

---

## 1. Overview & Exported ABI Surface

`materialsystem2.dll` manages Source 2's compiled `.vmat_c` material instances, `.vcs` shader package reloading, shader complexity / overdraw visualization ConVars, and HDR post-processing tonemap parameters.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x00046e20` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x00047270` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x00099200` | Factory for `VMaterialSystem2_001` |
| `GetResourceManifestCount` | `0x00099980` | Returns `.vmat_c` / `.vfx` manifest count |
| `GetResourceManifests` | `0x00099990` | Enumerates material resource manifests |
| `InstallSchemaBindings` | `0x00099cc0` | Registers reflected SchemaSystem types |

---

## 2. Material & Shader Pipeline

```mermaid
flowchart TD
    A["Render Pass Request"] --> B["VMaterialSystem2_001::FindOrCreateMaterialFromResource"]
    B --> C{"Material Cached?"}
    C -->|"Hit"| D["IncrementRefCount & Return CMaterial2"]
    C -->|"Miss"| E["Load .vmat_c via ResourceSystem013"]
    E --> F["Bind .vcs Shader & Uniform Buffers"]
    F --> D
    D --> G["Apply PostProcessingTonemapParameters_t"]
```

---

## 3. `.pdata` Function Coverage

All **4,122** `.pdata` entries in `materialsystem2.dll` are registered in `data/function_signatures.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
