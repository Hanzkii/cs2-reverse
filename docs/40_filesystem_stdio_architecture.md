# Virtual File System & VPK Mounts (`filesystem_stdio.dll`)

> **Binary Target**: `filesystem_stdio.dll` (CS2 Build `27045800`, 5,660 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/filesystem_stdio/ifilesystem.hpp`](../sdk/include/filesystem_stdio/ifilesystem.hpp), [`game/filesystem_stdio/filesystem_stdio.hpp`](../game/filesystem_stdio/filesystem_stdio.hpp), [`game/filesystem_stdio/filesystem_stdio.cpp`](../game/filesystem_stdio/filesystem_stdio.cpp)

---

## 1. Overview & Exported ABI Surface

`filesystem_stdio.dll` implements Source 2's virtual file system (`VFileSystem017`), managing `pak01_dir.vpk` archive mounts, search path priority (`GAME`, `MOD`, `PLATFORM`), asynchronous chunk caching, and `sv_pure` loose-file verification.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x0006c560` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x0006c9d0` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x0011c2e0` | Factory for `VFileSystem017` (`IFileSystem`) |
| `GetResourceManifestCount` | `0x00123190` | Returns registered resource manifest count |
| `GetResourceManifests` | `0x001231a0` | Enumerates filesystem resource manifests |
| `InstallSchemaBindings` | `0x001233f0` | Registers reflected SchemaSystem types |

---

## 2. Search Path & VPK Resolution Flow

```mermaid
flowchart TD
    A["IFileSystem::Open(filename, path_id)"] --> B["Normalize Slashes & Lowercase Key"]
    B --> C["Iterate Search Paths (HEAD -> TAIL)"]
    C --> D{"Mounted .vpk Archive?"}
    D -->|"Yes"| E["Lookup Directory Tree & Decompress Chunk"]
    D -->|"No"| F{"sv_pure Loose File Allowed?"}
    F -->|"Yes"| G["Open Win32 File Handle"]
    F -->|"No"| H["Reject Loose File & Return Null"]
    E --> I["Return FileHandle_t"]
    G --> I
```

---

## 3. `.pdata` Function Coverage

All **5,660** `.pdata` entries in `filesystem_stdio.dll` are registered in `data/function_signatures.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
