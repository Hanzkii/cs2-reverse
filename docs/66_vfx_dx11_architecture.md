# VFX DX11 Shader Compiler Bridge (`vfx_dx11.dll`)

> **Binary**: `game/bin/win64/vfx_dx11.dll` (1.27 MB, **1,917** `.pdata` functions, 100% coverage)  
> **Primary Interface**: `VFX_DLL_001` (`CreateInterface` @ `0x18003fea0`)  
> **Reconstructed SDK**: [`ivfx_dx11.hpp`](../sdk/include/vfx_dx11/ivfx_dx11.hpp), [`vfx_dx11.cpp`](../game/vfx_dx11/vfx_dx11.cpp)

`vfx_dx11.dll` exposes `VFX_DLL_001`, compiling Source 2 `.vfx` shader permutations into DirectX 11 Shader Model 5.0 DXBC bytecode and reflecting constant buffer bindings.

```mermaid
flowchart LR
    VFX["Source 2 .vfx Shader Source"] -->|"CompileShader"| Bridge["CVfxDx11Compiler (VFX_DLL_001)"]
    Bridge -->|"D3DCompile / Reflect"| DXBC["SM 5.0 DXBC Bytecode"]
```
