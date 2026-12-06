# Schema & KV3 Property Editor (`propertyeditor.dll`)

> **Binary**: `game/bin/win64/propertyeditor.dll` (1.45 MB, **4,453** `.pdata` functions, 100% coverage)  
> **Primary Exports**: `CreateInterface` (`0x1800c6850`), `InstallSchemaBindings` (`0x1800ccdf0`)  
> **Reconstructed SDK**: [`ipropertyeditor.hpp`](../sdk/include/propertyeditor/ipropertyeditor.hpp), [`propertyeditor.cpp`](../game/propertyeditor/propertyeditor.cpp)

`propertyeditor.dll` provides a live Qt5/SchemaSystem reflection inspector widget used by Source 2 tools and VConsole subtools to browse and edit object properties.

```mermaid
flowchart LR
    Schema["SchemaSystem_001 Reflection"] -->|"BindSchemaObject"| Editor["CPropertyEditor (propertyeditor.dll)"]
    Editor -->|"RefreshValues"| UI["Inspector Tree View"]
```
