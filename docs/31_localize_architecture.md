# Localization System, UTF-16LE/BOM & ICU MessageFormat (`localize.dll`)

> **Binary**: `game/bin/win64/localize.dll` (Build `27045800` · `382,104` bytes · `1,167 / 1,167` `.pdata` functions reversed)  
> **SDK Header**: [`sdk/include/localize/ilocalize.hpp`](../sdk/include/localize/ilocalize.hpp)  
> **C++20 Reconstruction**: [`game/localize/localize.hpp`](../game/localize/localize.hpp) · [`game/localize/localize.cpp`](../game/localize/localize.cpp)

---

## 1. Architectural Overview

`localize.dll` implements Source 2's **`Localize_001`** (`CLocalize`) localization database, handling KeyValues/KV3 token ingestion, UTF-8 / UTF-16LE BOM transcoding, case-insensitive FNV-1a token lookup, Korean Hangul jongseong particle resolution, and a compiled **ICU MessageFormat** bytecode VM (`plural`, `selectordinal`, `gender`, `select`).

```mermaid
flowchart LR
    FS["IFileSystem (+0x30)"] -->|"AddFile (0x180002d20)"| BOM["Detect BOM (EF BB BF / FF FE)"]
    BOM -->|"UTF-16LE to UTF-8"| KV["LoadTokensFromKeyValues / KV3"]
    KV -->|FNV-1a Lowercase| MAP["m_TokenMap (+0x238)"]
    MAP -->|Index| VAL["32B LocalizedValueEntry_t (+0x288)"]
    VAL -->|Offset| POOL["CUtlStringPool (+0x2a0)"]
    VAL -->|Bytecode Idx| ICU["ICU MessageFormat VM (0x18001a0b0)"]
```

---

## 2. `CLocalize` Memory Layout

| Offset | Type | Field |
| :--- | :--- | :--- |
| `+0x30` | `IFileSystem*` | Filesystem interface for `FindFirstEx` / `Open` / `Read`. |
| `+0x44` | `int32_t` | Active language ID (e.g. `0x15` = Korean). |
| `+0x68` | `uint32_t` | Behavior flags (`0x02` skip English fallback, `0x1c` log conflicts, `0x40` abs paths, `0x80` strict language). |
| `+0x220..+0x225` | `bool` | `m_bInitialized`, `m_bKoreanParticles`, `m_bTrackAccess`, `m_bShutdown`. |
| `+0x230` | `ILocalize*` | Fallback/parent localization provider. |
| `+0x238` | `CUtlStringHashMap` | Case-insensitive FNV-1a map from token key to 32-byte key nodes. |
| `+0x288` | `CUtlVector<LocalizedValueEntry_t>` | 32-byte value entries (`+0x0` pool offset, `+0x4` next variant, `+0x8` ICU bytecode index). |
| `+0x2a0` | `CUtlStringPool` | Chunked UTF-8 string arena. |
| `+0x2c0` | `CUtlVector<uint32_t>` | Compiled ICU MessageFormat bytecode instructions. |
| `+0x3d0` | `CUtlHashMap<uint32_t, CustomFormatter_t>` | Custom `{e:...}` formatters keyed by lowercase MurmurHash2 (`0x5bd1e995`). |

---

## 3. Token Modifiers, Korean Hangul & ICU VM

- **Token Modifiers (`0x180001330`)**: Strips trailing `:f`, `:g`, `:l`, `:n`, `:p` format modifiers and `{...}` inline argument blocks before hash lookup.
- **Korean Particle Post-Processing (`0x18000e9d0`)**: Checks the preceding Hangul syllable (`U+AC00..U+D7A3`) for a final consonant (`(codepoint - 0xAC00) % 28 != 0`) to pick the matching `|`-delimited particle.
- **ConCommands**: `dump_localization_files` (`0x180026170`) and `dump_loc_token` (`0x180026730`).
