# VConsole2 Communications & Remote Telemetry (`vconcomm.dll`)

> **Binary**: `game/bin/win64/vconcomm.dll` (Build `27045800` · `259,736` bytes · `896 / 896` `.pdata` functions reversed)  
> **SDK Header**: [`sdk/include/vconcomm/ivconcomm.hpp`](../sdk/include/vconcomm/ivconcomm.hpp)  
> **C++20 Reconstruction**: [`game/vconcomm/vconcomm.hpp`](../game/vconcomm/vconcomm.hpp) · [`game/vconcomm/vconcomm.cpp`](../game/vconcomm/vconcomm.cpp)

---

## 1. Architectural Overview

`vconcomm.dll` implements Source 2's **VConsole2 TCP telemetry & remote command server** (`VConComm001`), streaming real-time console logs (`PRNT`), logging channels (`CHAN`), ConVar metadata (`CVRB` via KeyValues3), module mappings (`MODM`), and remote console commands (`CMND`) over TCP port `29000` (`0x7148`).

```mermaid
flowchart LR
    VCON["vconsole2.exe (Client)"] <-->|"TCP :29000 (12B Big-Endian Header)"| SOCK["CVConCommSocketThread (+0x488)"]
    SOCK -->|"Lock-free CTSQueue (+0x70)"| PUMP["CVConCommMessagePumpThread (+0x4a0)"]
    PUMP -->|"FourCC RBTree (+0x4b0)"| DISP["Registered Packet Handlers"]
    LOG["LoggingSystem ('VConComm')"] -->|"PRNT (0xc80000 ring cap)"| BUF["Buffered Print Queue (+0x4e8)"]
    BUF --> SOCK
```

---

## 2. Wire Protocol (12-Byte Big-Endian Header)

Every packet transmitted between `vconcomm.dll` and `vconsole2.exe` begins with a **12-byte big-endian header**:

| Offset | Size | Field | Description |
| :--- | :--- | :--- | :--- |
| `+0x00` | 4 B | `m_nFourCC` | Packet FourCC identifier (`AINF`, `PRNT`, `CMND`, `CVRB`, etc.) |
| `+0x04` | 2 B | `m_nVersion` | Protocol version (`0x00d4` standard, `1` ping/pong, `2` KV3 ConVar browser) |
| `+0x06` | 4 B | `m_nTotalLength` | Total packet length in bytes (header + payload; max `0x800000` = 8 MB unless loopback `flags == 1`) |
| `+0x0A` | 2 B | `m_nFlags` | Flags (`0` standard, `1` loopback `127.0.0.1` large-packet bypass) |

### Packet FourCCs

| FourCC | Version | Direction / Role |
| :--- | :--- | :--- |
| `AINF` | `0x00d4` | Application metadata, PID, and module CRC32 (`+0x52c`). |
| `ADON` | `0x00d4` | Active addon list (`CVConComm` `+0x550`). |
| `CHAN` | `0x00d4` | Logging channel table (`VConComm`, `VScript`, `VScriptDbg`, etc.). |
| `MODM` | `0x00d4` | Loaded module mapping descriptors. |
| `SVMI` / `SVME` | `0x00d4` | Server/module info and event notifications. |
| `PRNT` | `0x00d4` | Console log output, buffered up to `0xc80000` bytes (`+0x524`). |
| `CMND` | `0x00d4` | Remote console command (`clear`, `clearall`, `vc_exit %s`). |
| `CVRB` | `2` | KeyValues3 ConVar browser (`m_vecDetails`). |
| `VFCS` / `ACTV` / `ANOF` | `0x00d4` | VConsole2 window focus and activation state. |
| `USRN` | `0x00d4` | User notification payload. |
| `PING` / `PONG` | `1` | Connection keepalive heartbeat. |

---

## 3. `CVConComm` & Threading Layout (`0x18003c750`)

- **Connection Pool (`+0x488`)**: `CUtlVector<CVConCommSocketThread*>`, capped by `+0x520` (default `1`, clamped `[1, 20]`). Each `CVConCommSocketThread` (`0x130` bytes) owns two lock-free `CTSQueue`s (`+0x70` recv, `+0xb0` send), a `CThreadEvent` (`+0x100`), peer IPv4 (`+0x114`), and a `0x50`-byte connection context (`+0x120`) with a 1 MB–8 MB dynamic receive buffer.
- **Message Pump (`+0x4a0`)**: `CVConCommMessagePumpThread` (`0x80` bytes) wakes on `CThreadEvent` (`+0x68`) and dispatches packets against the `CUtlRBTree` (`+0x4b0`) protected by `CAtomicMutex` (`+0x4d8`).
- **ConCommands**: `vcon_clients` (`+0x38`, *"List connections"*) and `vcon_clear_buffer` (`+0x68`, *"Clear buffered logging"*).
