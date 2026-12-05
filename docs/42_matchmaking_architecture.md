# Matchmaking & Lobby Framework (`matchmaking.dll`)

> **Binary Target**: `matchmaking.dll` (CS2 Build `27045800`, 6,297 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/matchmaking/imatchmaking.hpp`](../sdk/include/matchmaking/imatchmaking.hpp), [`game/matchmaking/matchmaking.hpp`](../game/matchmaking/matchmaking.hpp), [`game/matchmaking/matchmaking.cpp`](../game/matchmaking/matchmaking.cpp)

---

## 1. Overview & Exported ABI Surface

`matchmaking.dll` implements Counter-Strike 2's client/server matchmaking state machine (`Matchmaking001`), lobby member coordination, Game Coordinator (GC) reservation handshakes, and SDR relay region ping selection.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x0003e880` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x0003ed60` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x00108af0` | Factory for `Matchmaking001` (`IMatchmaking`) |
| `GetResourceManifestCount` | `0x00110650` | Returns registered resource manifest count |
| `GetResourceManifests` | `0x00110660` | Enumerates matchmaking resource manifests |
| `InstallSchemaBindings` | `0x001108b0` | Registers reflected SchemaSystem types |

---

## 2. Match Session State Machine

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Searching: "StartSearch(region_id)"
    Searching --> ConfirmingMatch: "OnMatchFound(match_id)"
    ConfirmingMatch --> ReservingServer: "AcceptMatch(match_id)"
    ReservingServer --> Connected: "OnReservationConfirmed()"
    Searching --> Idle: "CancelSearch()"
    ConfirmingMatch --> Idle: "CancelSearch()"
    Connected --> Idle: "Shutdown()"
```

---

## 3. `.pdata` Function Coverage

All **6,297** `.pdata` entries in `matchmaking.dll` are registered in `data/function_signatures.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
