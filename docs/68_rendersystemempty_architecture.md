# Headless Null Render System (`rendersystemempty.dll`)

> **Binary**: `game/bin/win64/rendersystemempty.dll` (1.69 MB, **4,465** `.pdata` functions, 100% coverage)  
> **Primary Interface**: `RenderDeviceMgr001` (`CreateInterface` @ `0x1800f91d0`)  
> **Reconstructed SDK**: [`irendersystemempty.hpp`](../sdk/include/rendersystemempty/irendersystemempty.hpp), [`rendersystemempty.cpp`](../game/rendersystemempty/rendersystemempty.cpp)

`rendersystemempty.dll` implements the `RenderDeviceMgr001` ABI as a zero-GPU headless stub for dedicated servers, automated tests, and CLI asset compilers.

```mermaid
flowchart LR
    Engine["engine2.dll / scenesystem.dll"] -->|"RenderDeviceMgr001"| Null["CRenderDeviceMgrEmpty (rendersystemempty.dll)"]
    Null -->|"PresentNullSwapChain"| NoOp["Headless Frame Counter"]
```
