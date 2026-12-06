# Valve AVI Recorder (`valve_avi.dll`)

> **Binary**: `game/bin/win64/valve_avi.dll` (0.19 MB, **641** `.pdata` functions, 100% coverage)  
> **Primary Exports**: `CreateInterface` (`0x180006010`), `InstallSchemaBindings` (`0x18000dce0`)  
> **Reconstructed SDK**: [`ivalve_avi.hpp`](../sdk/include/valve_avi/ivalve_avi.hpp), [`valve_avi.cpp`](../game/valve_avi/valve_avi.cpp)

`valve_avi.dll` provides Source 2's `startmovie` / demo-export AVI video muxing and frame capture pipeline on Windows (`avifil32` / VFW).

```mermaid
flowchart LR
    SwapChain["Backbuffer BGRA Readback"] -->|"WriteFrame"| AVI["CAviRecorder (valve_avi.dll)"]
    AVI -->|"RIFF / AVI Mux"| File["Output .avi Capture"]
```
