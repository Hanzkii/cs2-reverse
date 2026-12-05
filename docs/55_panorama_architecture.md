# Panorama UI Core Runtime (`panorama.dll`)

> **Binary Target**: `panorama.dll` (CS2 Build `27045800`, 17,350 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/panorama/ipanorama.hpp`](../sdk/include/panorama/ipanorama.hpp), [`game/panorama/panorama.hpp`](../game/panorama/panorama.hpp), [`game/panorama/panorama.cpp`](../game/panorama/panorama.cpp)

---

## 1. Overview & Exported ABI Surface

`panorama.dll` is Source 2's core GUI runtime (`PanoramaUIEngine001`), hosting the 354-slot `CUIPanel` vtable hierarchy, `.vxml_c` DOM tree construction, `.vcss_c` layout & scissor-rect clipping, queued event bubbling, and V8 JavaScript bindings.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x0009f040` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x0009f540` | Extracts thread-safe module descriptor metadata |
| `CreatePanoramaUIEngineInternal` | `0x000a21f0` | Internal constructor for PanoramaUIEngine |
| `CreateInterface` | `0x003dbf90` | Factory for `PanoramaUIEngine001` |
| `InstallSchemaBindings` | `0x003f1490` | Registers reflected SchemaSystem types |
| `GetResourceManifests` | `0x003f18b0` | Enumerates `.vxml_c` / `.vcss_c` manifests |

---

## 2. Panorama DOM & Layout Pipeline

```mermaid
flowchart TD
    A["Load .vxml_c & .vcss_c"] --> B["PanoramaUIEngine001::CreatePanel"]
    B --> C["CUIPanel 354-Slot VTable Tree"]
    C --> D["CSS Cascade & Scissor Rect Clipping"]
    D --> E["Queued Event Dispatcher & Bubbling"]
    E --> F["Submit UI Quads & Text to RenderSystem"]
```

---

## 3. `.pdata` Function Coverage

All **17,350** `.pdata` entries in `panorama.dll` are registered in `data/signatures/panorama.dll.json` (and `data/function_signatures.json`) and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
