# CS2 Launcher & Module Trust Verification (`cs2.exe`)

> **Binary**: `game/bin/win64/cs2.exe` (Build `27045800` · `2,968,216` bytes · `714 / 714` `.pdata` functions reversed)  
> **SDK Header**: [`sdk/include/cs2_exe/ics2_launcher.hpp`](../sdk/include/cs2_exe/ics2_launcher.hpp)  
> **C++20 Reconstruction**: [`game/cs2_exe/cs2_launcher.hpp`](../game/cs2_exe/cs2_launcher.hpp) · [`game/cs2_exe/cs2_launcher.cpp`](../game/cs2_exe/cs2_launcher.cpp)

---

## 1. Boot & Initialization Flow (`WinMain`, `0x1400046c0`)

```mermaid
flowchart LR
    ENTRY["entry (0x14000ead0)"] --> WINMAIN["WinMain (0x1400046c0)"]
    WINMAIN -->|"CPUID Check"| CPU["Platform::DetectCPUInfo (SSE4.2)"]
    CPU -->|"Trusted Mode"| TRUST["CModuleTrustManager::Initialize (0x140005050)"]
    TRUST -->|"RSA-SHA1 DER Key"| MAN["csgo/steam/system/foreign.signatures"]
    WINMAIN -->|"LoadLibraryExW"| TIER0["tier0.dll (0x140004290)"]
    TIER0 -->|"Plat_LoadModule"| ENG["engine2.dll -> Source2Main"]
```

1. **CPU Feature Gate (`0x140003c10`)**: Verifies `SSE4.2` via `CPUID` before loading any engine DLLs.
2. **Command-Line & Environment**: Parses `-steampath`, `-insecure`, `-trusted`, `-allow_third_party_software`, and `-tools`; resolves `SteamPath`, `SteamUserDataFolder`, `SteamAppId`, and `Steamid`.
3. **Engine Bootstrap (`0x140004290`)**: Loads `tier0.dll` with `LOAD_WITH_ALTERED_SEARCH_PATH`, resolves `Plat_LoadModule` / `Plat_FindModuleByName` / `LoggingSystem_LogDirect`, then loads `engine2.dll` and transfers control to `Source2Main`.

---

## 2. Signature Manifests & Exported Counters

`CModuleTrustManager` (`0x140005050`) verifies four RSA-SHA1 PKCS#1 v1.5 manifests (`csgo.signatures`, `steam.signatures`, `system.signatures`, `foreign.signatures`) against an embedded DER public key (`0x14002bc90`) and exposes five exported telemetry functions:

| Export | Address | Purpose |
| :--- | :--- | :--- |
| `GetTotalFilesLoaded` | `0x140004cb0` | Total files tracked by the module loader. |
| `CountFilesNeedTrustCheck` | `0x140004cc0` | Count of modules queued for certificate/signature verification. |
| `CountFilesCompletedTrustCheck` | `0x140004cd0` | Count of modules that completed trust verification. |
| `CountItemsToReport` | `0x140004ce0` | Count of unverified or blocked items flagged for reporting. |
| `BSecureAllowed` | `0x140004cf0` | Returns whether secure matchmaking mode is permitted. |
