# SteamNetworkingSockets & SDR Transport (`steamnetworkingsockets.dll`)

> **Binary Target**: `steamnetworkingsockets.dll` (CS2 Build `27045800`, 11,564 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/steamnetworkingsockets/isteamnetworkingsockets.hpp`](../sdk/include/steamnetworkingsockets/isteamnetworkingsockets.hpp), [`game/steamnetworkingsockets/steamnetworkingsockets.hpp`](../game/steamnetworkingsockets/steamnetworkingsockets.hpp), [`game/steamnetworkingsockets/steamnetworkingsockets.cpp`](../game/steamnetworkingsockets/steamnetworkingsockets.cpp)

---

## 1. Overview & Exported ABI Surface

`steamnetworkingsockets.dll` implements Valve's encrypted UDP/SDR (Steam Datagram Relay) transport (`SteamNetworkingSockets_LibV12`), P2P ICE/STUN negotiation, reliable message framing, and Ed25519/AES-GCM packet cryptography.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `SteamNetworkingUtils_LibV4` | `0x0007f8d0` | Returns `ISteamNetworkingUtils` singleton |
| `SteamDatagramClient_Init` | `0x0007f920` | Initializes SDR client relay subsystem |
| `SteamDatagramServer_Init` | `0x0007f9d0` | Initializes SDR dedicated server relay subsystem |
| `SteamNetworkingSockets_LibV12` | `0x0007fc40` | Returns `ISteamNetworkingSockets` singleton |
| `SteamNetworkingSockets_Poll` | `0x000d12f0` | Pumps manual socket polling & state callbacks |

---

## 2. SDR Encrypted Transport Flow

```mermaid
flowchart TD
    A["NetworkSystem Channel"] --> B["SteamNetworkingSockets_LibV12"]
    B --> C["ConnectByIPAddress / SDR Relay Route"]
    C --> D["Ed25519 Ticket Auth & AES-GCM Framing"]
    D --> E["SteamNetworkingSockets_Poll (0x1800d12f0)"]
    E --> F["Deliver Reliable / Unreliable Frames"]
```

---

## 3. `.pdata` Function Coverage

All **11,564** `.pdata` entries in `steamnetworkingsockets.dll` are registered in `data/signatures/steamnetworkingsockets.dll.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
