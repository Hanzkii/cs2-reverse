# Engine2 Master Executive & Tick Loop (`engine2.dll`)

> **Binary Target**: `engine2.dll` (CS2 Build `27045800`, 22,052 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/engine2/iengine2.hpp`](../sdk/include/engine2/iengine2.hpp), [`game/engine2/engine2.hpp`](../game/engine2/engine2.hpp), [`game/engine2/engine2.cpp`](../game/engine2/engine2.cpp)

---

## 1. Overview & Exported ABI Surface

`engine2.dll` is Source 2's master engine executive (`Source2Main`), coordinating frame loop scheduling, `CGameEventSystem` (`GAMEEVENTSMANAGER002`), `net_SetConVar` replication security gates, clock-drift compensation, and parallel `CSVCMsg_PacketEntities` decoding.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `Source2Main` | `0x0020e0b0` | Master Source 2 engine entry point invoked by `cs2.exe` |
| `BinaryProperties_GetValue` | `0x00246740` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x00246be0` | Extracts thread-safe module descriptor metadata |
| `opus_encode` / `opus_decode` | `0x00378650` | Voice-chat Opus audio codec exports |

---

## 2. Master Engine Frame & Tick Loop

```mermaid
flowchart TD
    A["cs2.exe -> Source2Main (0x18020e0b0)"] --> B["Initialize AppSystem & Host001"]
    B --> C["Engine2::RunFrame(delta_seconds)"]
    C --> D["Pump NetworkSystem & ClockDrift"]
    D --> E["Dispatch CSVCMsg_PacketEntities Parallel Merge"]
    E --> F["Tick Client Prediction & Server Simulation"]
    F --> G["Flush GAMEEVENTSMANAGER002 Batches"]
```

---

## 3. `.pdata` Function Coverage

All **22,052** `.pdata` entries in `engine2.dll` are registered in `data/signatures/engine2.dll.json` (and `data/function_signatures.json`) and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
