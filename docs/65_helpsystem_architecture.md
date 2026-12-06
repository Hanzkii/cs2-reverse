# In-Game Help & Tutorial System (`helpsystem.dll`)

> **Binary**: `game/bin/win64/helpsystem.dll` (0.72 MB, **2,031** `.pdata` functions, 100% coverage)  
> **Primary Exports**: `CreateInterface` (`0x180042540`), `InstallSchemaBindings` (`0x1800573f0`)  
> **Reconstructed SDK**: [`ihelpsystem.hpp`](../sdk/include/helpsystem/ihelpsystem.hpp), [`helpsystem.cpp`](../game/helpsystem/helpsystem.cpp)

`helpsystem.dll` manages contextual onboarding hints, instructor prompts, and tutorial topic scheduling (`CHelpSystem`) synchronized with game events and player state.

```mermaid
flowchart LR
    Events["GameEvents / State Triggers"] -->|"TriggerTopic"| Help["CHelpSystem (helpsystem.dll)"]
    Help -->|"Active Prompt"| HUD["Panorama Instructor HUD"]
```
