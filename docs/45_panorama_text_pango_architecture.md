# Panorama Text Layout & Pango Shaping (`panorama_text_pango.dll`)

> **Binary Target**: `panorama_text_pango.dll` (CS2 Build `27045800`, 7,755 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/panorama_text_pango/ipanorama_text_pango.hpp`](../sdk/include/panorama_text_pango/ipanorama_text_pango.hpp), [`game/panorama_text_pango/panorama_text_pango.hpp`](../game/panorama_text_pango/panorama_text_pango.hpp), [`game/panorama_text_pango/panorama_text_pango.cpp`](../game/panorama_text_pango/panorama_text_pango.cpp)

---

## 1. Overview & Exported ABI Surface

`panorama_text_pango.dll` provides Panorama's Unicode bidirectional text shaping, HarfBuzz/Pango layout metrics, and FreeType glyph rasterization (`PanoramaTextServices001`).

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x0004ae70` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x0004b370` | Extracts thread-safe module descriptor metadata |
| `UI_Font_New_Face_Override` | `0x00052a30` | Overrides FreeType font face loading for UI fonts |
| `CreateInterface` | `0x001af1a0` | Factory for `PanoramaTextServices001` |
| `GetResourceManifestCount` | `0x001af8b0` | Returns registered font/text manifest count |
| `GetResourceManifests` | `0x001af8c0` | Enumerates font resource manifests |
| `InstallSchemaBindings` | `0x001afb10` | Registers reflected SchemaSystem types |

---

## 2. Text Shaping & Layout Pipeline

```mermaid
flowchart TD
    A["Panorama UI Label (UTF-8)"] --> B["PanoramaTextServices001::MeasureText"]
    B --> C["Pango / HarfBuzz Script & BiDi Run Split"]
    C --> D["FreeType Glyph Rasterization (UI_Font_New_Face_Override)"]
    D --> E["Line Wrap & TextLayoutMetrics"]
    E --> F["Upload Glyphs to Panorama Texture Atlas"]
```

---

## 3. `.pdata` Function Coverage

All **7,755** `.pdata` entries in `panorama_text_pango.dll` are registered in `data/function_signatures.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
