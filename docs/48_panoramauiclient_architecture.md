# Panorama UI Client Bridge (`panoramauiclient.dll`)

> **Binary Target**: `panoramauiclient.dll` (CS2 Build `27045800`, 10,233 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/panoramauiclient/ipanoramauiclient.hpp`](../sdk/include/panoramauiclient/ipanoramauiclient.hpp), [`game/panoramauiclient/panoramauiclient.hpp`](../game/panoramauiclient/panoramauiclient.hpp), [`game/panoramauiclient/panoramauiclient.cpp`](../game/panoramauiclient/panoramauiclient.cpp)

---

## 1. Overview & Exported ABI Surface

`panoramauiclient.dll` bridges CS2's Panorama UI engine (`panorama.dll`) with the game client (`client.dll`), hosting HUD root panels, GameStateAPI / DemoAPI bindings, and input routing (`PanoramaUIEngine001`).

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x00016df0` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x000172d0` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x001ab2a0` | Factory for `PanoramaUIEngine001` (`IPanoramaUIClient`) |
| `GetResourceManifestCount` | `0x001b5600` | Returns registered UI resource manifest count |
| `GetResourceManifests` | `0x001b5610` | Enumerates `.vxml_c` / `.vcss_c` / `.vjs_c` manifests |
| `InstallSchemaBindings` | `0x001b5860` | Registers reflected SchemaSystem types |

---

## 2. Client HUD Event & Frame Flow

```mermaid
flowchart TD
    A["client.dll Frame & Input"] --> B["PanoramaUIEngine001::DispatchCursorEvent"]
    B --> C{"HUD Overlay Active?"}
    C -->|"Yes"| D["Route to Active CUIPanel Tree"]
    C -->|"No"| E["Return PanoramaInputResult::Ignored"]
    A --> F["PanoramaUIEngine001::RunFrame(dt)"]
    F --> G["Step CSS Transitions & V8 HUD Callbacks"]
```

---

## 3. `.pdata` Function Coverage

All **10,233** `.pdata` entries in `panoramauiclient.dll` are registered in `data/function_signatures.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
