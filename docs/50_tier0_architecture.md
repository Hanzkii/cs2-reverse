# Tier0 Core Runtime & Memory Foundation (`tier0.dll`)

> **Binary Target**: `tier0.dll` (CS2 Build `27045800`, 10,808 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/tier0/itier0.hpp`](../sdk/include/tier0/itier0.hpp), [`game/tier0/tier0.hpp`](../game/tier0/tier0.hpp), [`game/tier0/tier0.cpp`](../game/tier0/tier0.cpp)

---

## 1. Overview & Exported ABI Surface

`tier0.dll` is Source 2's foundational C++ runtime library loaded by `cs2.exe` and every engine module. It exports `g_pMemAlloc` (`IMemAlloc`), `CThread` synchronization primitives, `CUtlStringToken` MurmurHash2/64A hashing, `LoggingSystem`, and `V_tier0_mem*` intrinsics.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `CThread::GetThreadID` | `0x00007110` | Returns OS thread identifier |
| `V_tier0_memcmp` | `0x00007270` | SIMD-accelerated memory comparison |
| `V_tier0_memcpy` | `0x00007280` | SIMD-accelerated memory copy |
| `V_tier0_memset` | `0x00007290` | SIMD-accelerated memory fill |
| `V_CopyMemory3D` | `0x000072a0` | 3D texture/pitch strided copy |

---

## 2. Tier0 Core Services Architecture

```mermaid
flowchart TD
    A["All CS2 Binaries"] --> B["tier0.dll Core ABI"]
    B --> C["g_pMemAlloc (IMemAlloc Heap)"]
    B --> D["MurmurHash2 / MurmurHash64A (CUtlStringToken)"]
    B --> E["CThread & Lock-Free CTSQueue"]
    B --> F["LoggingSystem Channels & Assert Handlers"]
```

---

## 3. `.pdata` Function Coverage

All **10,808** `.pdata` entries in `tier0.dll` are registered in `data/signatures/tier0.dll.json` (and `data/function_signatures.json`) and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
