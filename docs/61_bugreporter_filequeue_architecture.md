# BugReporter File Queue (`bugreporter_filequeue.dll`)

> **Binary**: `game/bin/win64/bugreporter_filequeue.dll` (0.16 MB, **490** `.pdata` functions, 100% coverage)  
> **Primary Interface**: `BugReporter005` (`CreateInterface` @ `0x180006d60`)  
> **Reconstructed SDK**: [`ibugreporter.hpp`](../sdk/include/bugreporter_filequeue/ibugreporter.hpp), [`bugreporter_filequeue.cpp`](../game/bugreporter_filequeue/bugreporter_filequeue.cpp)

`bugreporter_filequeue.dll` implements Valve's asynchronous crash-dump and diagnostic telemetry submission queue (`BugReporter005`).

```mermaid
flowchart LR
    Crash["Engine Exception / Minidump"] -->|"QueueSubmission"| Queue["CBugReporterQueue (BugReporter005)"]
    Queue -->|"Attach Logs & Config"| Stage["Local Staging Queue"]
    Stage -->|"HTTP / File Dispatch"| Upload["Valve Crash Collector"]
```

## Exported Symbols
| Symbol | Address | Role |
| :--- | :--- | :--- |
| `CreateInterface` | `0x180006d60` | Exposes `BugReporter005` (`IBugReporter`). |
| `BinaryProperties_GetValue` | `0x180006750` | Module property metadata accessor. |
| `ExtractModuleMetadata` | `0x180006b90` | Build and schema reflection metadata extractor. |
