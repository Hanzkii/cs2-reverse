# Resource System, Sharded SwissTables & Async Streaming (`resourcesystem.dll`)

> **Binary**: `game/bin/win64/resourcesystem.dll` (Build `27045800` · `1,864 / 1,864` `.pdata` functions reversed)  
> **SDK Header**: [`sdk/include/resourcesystem/iresourcesystem.hpp`](../sdk/include/resourcesystem/iresourcesystem.hpp)  
> **C++20 Reconstruction**: [`game/resourcesystem/resourcesystem.hpp`](../game/resourcesystem/resourcesystem.hpp) · [`game/resourcesystem/resourcesystem.cpp`](../game/resourcesystem/resourcesystem.cpp)

---

## 1. Architectural Overview (`ResourceSystem013`)

`resourcesystem.dll` (`CResourceSystem` at `0x180089230`) manages all compiled Source 2 assets (`.vmdl_c`, `.vmat_c`, `.vpcf_c`, `.vtex_c`, `.vjs_c`, `.vrnmd_c`), handle reference counting, dependency graphs, and asynchronous `IAsyncFileSystem` streaming.

```mermaid
flowchart LR
    REQ["FindOrCreateResource"] -->|"Fibonacci Hash (0xde5fb9d2630458e9)"| SHARD["4-Shard SwissTable (+0x2be0 / +0x2ce0)"]
    SHARD -->|"Miss"| REC["CResourceRecord (0xa8B)"]
    REC -->|"CJob -> g_pThreadPool"| STRM["CResourceStream (v12 Header Check)"]
    STRM -->|"Main-Thread Queue (+0x560)"| FRAME["RunFrameUpdate (0x18001ba40)"]
    FRAME -->|"Zero Refcount (+0x2b40)"| UNLOAD["TypeManager Unload & Free"]
```

---

## 2. Core Data Structures & Offsets

- **64 Resource Type Slots (`+0x50`, stride `0xa8`)**: Protected by a reentrant `CAtomicMutex` (`+0x40`). Registers `vrmanager`, `vtest`, and `vdata` during `Init` (`0x180014ba0`), with per-slot `IResourceTypeManager*` (`+0x08`), fallback resource (`+0x20`), and `rdtsc` profiling accumulators (`+0x68..+0x78`).
- **4-Shard SwissTable Registry (`+0x2be0` named, `+0x2ce0` anonymous)**: Indexed by 64-bit Fibonacci hashing (`0xde5fb9d2630458e9`), backed by a global lock-free `CTSList` pool (`0x18008c260`) tagged with magic `0xd0b015`.
- **`g_ResourceHandleTable` (`0x180088f60`)**: `CUtlBlockMemory` + `CUtlFixedLinkedList` (`0x400`-entry blocks, max `0x7fff` nodes). `HResource` stores type index at `+0x1c`, 16-bit handle index at `+0x1e`, refcount at `+0x20`, and dependency array handle at `+0x24`.
- **`CResourceStream` Header Validation (`0x180007a90`)**: Verifies `size >= 0x10`, `headerVersion == 12`, and `declaredSize <= bufferSize` before invoking type-manager allocation and post-load initialization.
- **ConCommands**: `resource_repeated_reload`, `resource_manifest_validate_modules`, `resource_list`, `resource_log_allocate_timing`, `resource_reset_allocate_timing`, `resource_leaks`, and `rs_dump_stats` (`CRSProfilerTool`).
