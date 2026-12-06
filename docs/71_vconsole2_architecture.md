# VConsole2 Remote Developer Console (`vconsole2.exe`)

> **Binary**: `game/bin/win64/vconsole2.exe` (4.87 MB, **13,920** `.pdata` functions, 100% coverage)  
> **Primary Exports**: `BinaryProperties_GetValue` (`0x14006f820`), `ExtractModuleMetadata` (`0x14006fd80`), `InstallSchemaBindings` (`0x1401c51d0`)  
> **Reconstructed SDK**: [`ivconsole2.hpp`](../sdk/include/vconsole2/ivconsole2.hpp), [`vconsole2.cpp`](../game/vconsole2/vconsole2.cpp)

`vconsole2.exe` is Source 2's standalone Qt5 remote developer console host that connects over TCP (default port `29000`) to `vconcomm.dll` inside `cs2.exe` for live ConVar inspection, command dispatch, and channel-filtered logging.

```mermaid
flowchart LR
    User["Developer Input / UI"] -->|"DispatchCommand"| Host["CVConsoleHost (vconsole2.exe)"]
    Host <-->|"TCP Port 29000 (vconcomm)"| CS2["vconcomm.dll in cs2.exe"]
```
