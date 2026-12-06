# Visibility Cluster & PVS Builder (`visbuilder.dll`)

> **Binary**: `game/bin/win64/visbuilder.dll` (1.77 MB, **5,676** `.pdata` functions, 100% coverage)  
> **Primary Exports**: `CreateInterface` (`0x18012bad0`), `InstallSchemaBindings` (`0x18012d4f0`)  
> **Reconstructed SDK**: [`ivisbuilder.hpp`](../sdk/include/visbuilder/ivisbuilder.hpp), [`visbuilder.cpp`](../game/visbuilder/visbuilder.cpp)

`visbuilder.dll` computes Potentially Visible Sets (PVS) and voxelized visibility clusters consumed at runtime by `worldrenderer.dll` for CPU/GPU frustum and occlusion culling.

```mermaid
flowchart LR
    World["Static Map Geometry"] -->|"BuildVisibilityGrid"| Vis["CVisBuilder (visbuilder.dll)"]
    Vis -->|"Cluster PVS Matrix"| WR["worldrenderer.dll"]
```
