# Valve Windows Media Foundation (`valve_wmf.dll`)

> **Binary**: `game/bin/win64/valve_wmf.dll` (0.17 MB, **552** `.pdata` functions, 100% coverage)  
> **Primary Exports**: `CreateInterface` (`0x180003110`), `InstallSchemaBindings` (`0x18000adb0`)  
> **Reconstructed SDK**: [`ivalve_wmf.hpp`](../sdk/include/valve_wmf/ivalve_wmf.hpp), [`valve_wmf.cpp`](../game/valve_wmf/valve_wmf.cpp)

`valve_wmf.dll` wraps Microsoft Windows Media Foundation (`IMFSourceReader`) to decode H.264/MP4/WMV video streams into RGBA frames for Panorama UI backgrounds and in-game media surfaces.

```mermaid
flowchart LR
    URI["Media URI / VPK Stream"] -->|"OpenStream"| WMF["IMFSourceReader (valve_wmf.dll)"]
    WMF -->|"DecodeNextFrame"| RGBA["RGBA8 Texture Buffer"]
    RGBA -->|"Upload"| Panorama["Panorama UI / MaterialSystem2"]
```
