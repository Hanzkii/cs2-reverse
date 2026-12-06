# IME Input Method Manager (`imemanager.dll`)

> **Binary**: `game/bin/win64/imemanager.dll` (0.24 MB, **783** `.pdata` functions, 100% coverage)  
> **Primary Exports**: `CreateInterface` (`0x18000df60`), `InstallSchemaBindings` (`0x180015b10`)  
> **Reconstructed SDK**: [`iimemanager.hpp`](../sdk/include/imemanager/iimemanager.hpp), [`imemanager.cpp`](../game/imemanager/imemanager.cpp)

`imemanager.dll` bridges Win32 IMM32 / Text Services Framework (TSF) IME composition windows with Panorama UI text entry controls for CJK and dead-key input.

```mermaid
flowchart LR
    Win32["Win32 WM_IME_* / TSF"] -->|"SetWindowFocus"| IME["CIMEManager (imemanager.dll)"]
    IME -->|"SetCompositionAnchor"| UI["Panorama TextEntry Panel"]
```
