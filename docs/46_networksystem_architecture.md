# Network System & Wire Codec Architecture (`networksystem.dll`)

> **Binary Target**: `networksystem.dll` (CS2 Build `27045800`, 8,462 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/networksystem/inetworksystem.hpp`](../sdk/include/networksystem/inetworksystem.hpp), [`game/networksystem/networksystem.hpp`](../game/networksystem/networksystem.hpp), [`game/networksystem/networksystem.cpp`](../game/networksystem/networksystem.cpp)

---

## 1. Overview & Exported ABI Surface

`networksystem.dll` implements Source 2's low-level wire transport layer (`NetworkSystemVersion001`), variable-bit NetMessage framing, LEB128 VarInt32 codecs, 40-op Huffman FieldPath delta compression, and quantized entity property serializers.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x00117d00` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x001181e0` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x001c8140` | Factory for `NetworkSystemVersion001` (`INetworkSystem`) |
| `InstallSchemaBindings` | `0x001d4a50` | Registers `CFieldPath` and network schemas |
| `GetResourceManifestCount` | `0x001d4e60` | Returns registered resource manifest count |
| `GetResourceManifests` | `0x001d4e70` | Enumerates network resource manifests |

---

## 2. Packet Framing & FieldPath Decoding

```mermaid
flowchart TD
    A["Incoming NetChannel Bitstream"] --> B["ReadVariableBitMessageId (6/10/14/34-bit)"]
    B --> C["ReadVarInt32 Payload Length (LEB128)"]
    C --> D{"Entity Delta Packet?"}
    D -->|"Yes"| E["40-Op Huffman FieldPath Tree Decoder"]
    D -->|"No"| F["Protobuf / Typed Message Dispatch"]
    E --> G["TypeSerializer Quantized Float & Vector Unpack"]
```

---

## 3. `.pdata` Function Coverage

All **8,462** `.pdata` entries in `networksystem.dll` are registered in `data/function_signatures.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
