# DirectX 11 Render System (`rendersystemdx11.dll`)

> **Binary Target**: `rendersystemdx11.dll` (CS2 Build `27045800`, 7,329 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/rendersystemdx11/irendersystemdx11.hpp`](../sdk/include/rendersystemdx11/irendersystemdx11.hpp), [`game/rendersystemdx11/rendersystemdx11.hpp`](../game/rendersystemdx11/rendersystemdx11.hpp), [`game/rendersystemdx11/rendersystemdx11.cpp`](../game/rendersystemdx11/rendersystemdx11.cpp)

---

## 1. Overview & Exported ABI Surface

`rendersystemdx11.dll` implements Source 2's Direct3D 11 graphics backend (`RenderDeviceMgr001`), DXGI swap chain presentation, command list submission, AMD FidelityFX Super Resolution 2 (`ffxFsr2*`), and NVIDIA NGX/DLSS (`NVSDK_NGX_D3D11_*`).

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x00082740` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x00082ca0` | Extracts thread-safe module descriptor metadata |
| `ffxFsr2ContextDispatch` | `0x0008aa90` | Dispatches AMD FSR2 DX11 temporal upscaling |
| `NVSDK_NGX_D3D11_EvaluateFeature` | `0x0008c190` | Evaluates NVIDIA NGX D3D11 upscaling feature |
| `CreateInterface` | `0x0015f950` | Factory for `RenderDeviceMgr001` |
| `InstallSchemaBindings` | `0x00167230` | Registers reflected SchemaSystem types |
| `GetResourceManifests` | `0x00167650` | Enumerates DX11 shader/resource manifests |

---

## 2. DX11 Command & Upscaling Pipeline

```mermaid
flowchart TD
    A["SceneSystem Render Pass"] --> B["RenderDeviceMgr001 Command Queue"]
    B --> C{"Upscaler Backend?"}
    C -->|"FSR2"| D["ffxFsr2ContextDispatch (0x18008aa90)"]
    C -->|"DLSS / NGX"| E["NVSDK_NGX_D3D11_EvaluateFeature (0x18008c190)"]
    C -->|"Native"| F["Direct Backbuffer Resolve"]
    D --> G["DXGI SwapChain Present"]
    E --> G
    F --> G
```

---

## 3. `.pdata` Function Coverage

All **7,329** `.pdata` entries in `rendersystemdx11.dll` are registered in `data/function_signatures.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
