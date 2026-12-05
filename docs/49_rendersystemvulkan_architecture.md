# Vulkan Render System (`rendersystemvulkan.dll`)

> **Binary Target**: `rendersystemvulkan.dll` (CS2 Build `27045800`, 10,455 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/rendersystemvulkan/irendersystemvulkan.hpp`](../sdk/include/rendersystemvulkan/irendersystemvulkan.hpp), [`game/rendersystemvulkan/rendersystemvulkan.hpp`](../game/rendersystemvulkan/rendersystemvulkan.hpp), [`game/rendersystemvulkan/rendersystemvulkan.cpp`](../game/rendersystemvulkan/rendersystemvulkan.cpp)

---

## 1. Overview & Exported ABI Surface

`rendersystemvulkan.dll` implements Source 2's Vulkan rendering backend (`RenderDeviceMgr001`), SPIR-V pipeline state objects, VkCommandBuffer submission, AMD FSR2 Vulkan (`ffxFsr2*VK`), and NVIDIA NGX/DLSS Vulkan (`NVSDK_NGX_VULKAN_*`).

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x0012e490` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x0012ea10` | Extracts thread-safe module descriptor metadata |
| `ffxFsr2ContextDispatch` | `0x00138280` | Dispatches AMD FSR2 Vulkan temporal upscaling |
| `NVSDK_NGX_VULKAN_EvaluateFeature` | `0x00139de0` | Evaluates NVIDIA NGX Vulkan upscaling feature |

---

## 2. Vulkan Command & Upscaling Pipeline

```mermaid
flowchart TD
    A["SceneSystem Render Pass"] --> B["RenderDeviceMgr001 VkQueue Submission"]
    B --> C{"Upscaler Backend?"}
    C -->|"FSR2 VK"| D["ffxFsr2ContextDispatch (0x180138280)"]
    C -->|"DLSS / NGX VK"| E["NVSDK_NGX_VULKAN_EvaluateFeature (0x180139de0)"]
    C -->|"Native"| F["Direct VkImage Resolve"]
    D --> G["vkQueuePresentKHR SwapChain"]
    E --> G
    F --> G
```

---

## 3. `.pdata` Function Coverage

All **10,455** `.pdata` entries in `rendersystemvulkan.dll` are registered in `data/function_signatures.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
