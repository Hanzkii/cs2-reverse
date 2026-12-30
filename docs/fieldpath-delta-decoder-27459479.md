# CS2 Build `27459479` — `FieldPath` Huffman Codec & `PacketEntities` Delta Unpacker

Static reverse-engineering specification verified directly against CS2 Build `27459479` (`networksystem.dll` and `engine2.dll`, ImageBase `0x180000000`). No inferred or unverified offsets.

---

## 1. Key Virtual Addresses (Build `27459479`)

### `networksystem.dll`
| Symbol / Role | VA | Bounds / Size | Notes |
| --- | --- | --- | --- |
| `s_FieldPathHuffman` (singleton) | `0x1802a0798` | — | Global `CFieldPathHuffman` instance; `+0x00` root node, `+0x08`/`+0x10` weight `CUtlVector<int>`, `+0x20` code table (`40 * 0x30` bytes) |
| Init thunk (dynamic initializer) | `0x180002410` | `[0x180002410, 0x18000245c)` | Clears singleton fields and calls `CFieldPathHuffman::Init` at `0x180002447` |
| `CFieldPathHuffman::Init` | `0x1801d0150` | `[0x1801d0150, 0x1801d03ef]` | Populates all 40 weights at `[rdi+0x10]`, builds tree & code table |
| `CFieldPathHuffman::BuildTree` | `0x1801d03f0` | — | Min-heap builder (`0x1801d28d0` sift); clamps zero weights to `1` |
| `CFieldPathHuffman::BuildCodeTable` | `0x1801d2470` | `[0x1801d2470, 0x1801d25ca)` | Recursive prefix-code emitter writing `0`/`1` bit paths into `[this+0x28 + sym*0x30]` |
| `CFieldPathHuffman::PostBuild` | `0x1801cfd90` | `[0x1801cfd90, 0x1801cfda1)` | Post-tree helper invoked at `0x1801d03b5` |
| `g_FieldPathOpNames[40]` | `0x18026d420` | `40 * 0x10` (`0x280` B) | `{ const char* name; uint32_t opIndex; uint32_t pad; }` (`FieldPathEncodeFinish` at `0x18026d690`) |
| `g_FieldPathOpHandlers[40]` | `0x18026d6b0` | `40 * 0x10` (`0x280` B) | `{ PFN_Encode enc; PFN_Decode dec; }` pair table |
| `GetFieldPathOpName(int op)` | `0x1801d2820` | — | Linear scan over `0x18026d420` matching `entry.opIndex == op` |
| `ReadUBitVarFP` | `0x1801d05e0` | `[0x1801d05e0, 0x1801d1254)` | Variable-length `FieldPath` integer reader (38 call sites in decode handlers) |
| `EncodeFieldPaths` | `0x180083503` | `[0x180083503, 0x18008442e)` | Dispatches `g_FieldPathOpHandlers[op].enc` (`0x1800841df`) & emits Huffman code (`0x1801c5680`) |
| `DebugLogFieldPathOp` | `0x180087e40` | `[0x180087e40, 0x180087f5c)` | Logs op name + Huffman bits when debug flag `[0x18029cde8]` is set |
| `DecodeFieldPaths` (path iteration) | `0x18007cb20` | `[0x18007cb20, 0x18007d1dd)` | Unpacks inline/extended `FieldPath` handles into `FieldPath_t` & dispatches field decode |
| `ExpandExtendedFieldPath` | `0x1801d3a00` | — | Resolves negative extended `FieldPath` handles via global table `[0x1802a0660]` |
| `CFlattenedSerializer::DecodeSerializedEntity` | `0x180070230` | `[0x180070230, 0x1800703ef)` | Initializes bitstream reader, unpacks initial `FieldPath`, calls `0x180071980` or `0x180071cf0` |
| `DecodeSerializedEntityImpl_Flagged` | `0x180071980` | `[0x180071980, 0x180071ce8)` | Called when `(flags & 1) != 0`; delegates to `0x1800723d0` (`size=0xcdc`) |
| `DecodeSerializedEntityImpl_Default` | `0x180071cf0` | `[0x180071cf0, 0x180072058)` | Called when `(flags & 1) == 0` |
| `g_PackedFieldPathMasks` | `0x18022b750` | `[0x7fc00000, 0x3ff800, 0x7ff]` | Inline 3-level `FieldPath` bitmasks (bits `[30:22]`, `[21:11]`, `[10:0]`) |
| `g_PackedFieldPathShifts` | `0x18022b7c0` | `[22, 11, 0]` | Corresponding right-shifts; stored value is `index + 1` |

### `engine2.dll`
| Symbol / Role | VA | Bounds / Size | Notes |
| --- | --- | --- | --- |
| `CPacketEntitiesProcessor::ProcessEntityDeltaStream` | `0x1800441a0` | `[0x1800441a0, 0x180044200)` (`0x60` B) | Pre-decode entity delta dispatch; checks `[rbp+0x33]` before reading packet payload |
| `CPacketEntitiesProcessor::ProcessEntityPacket` | `0x1800445f0` | `[0x1800445f0, 0x180044790)` (`0x1a0` B) | Ingress `CSVCMsg_PacketEntities` unpacker; invokes virtual decode callback `[rcx->vtable + 0x40]` |
| `CParallelPacketEntitiesJob::Run` | `0x1800475a0` | `[0x1800475a0, 0x1800475cf)` (`0x2f` B) | Lock-free work-stealing loop: `lock xadd qword ptr [rsi+0x10], 0xb0` (`0xb0`-byte work-item stride) |

---

## 2. Huffman Tree Construction & Node Layout

In `CFieldPathHuffman::BuildTree` (`networksystem.dll @ 0x1801d03f0`):
- **Effective weight**: Every raw weight `w` is clamped via `cmovg`:
  ```cpp
  int32_t effectiveWeight = (rawWeight > 1) ? rawWeight : 1; // 0x1801d0444..0x1801d0453
  ```
  All 16 zero-weight operations therefore still receive valid Huffman leaf nodes with weight `1`.
- **Leaf node** (`0x18` bytes, vtable `0x18020f540`):
  - `+0x08`: `int32_t m_nWeight` (`max(rawWeight, 1)`)
  - `+0x0c`: `int32_t m_nTieBreaker` (monotonic sequence starting at `1`)
  - `+0x10`: `int32_t m_nSymbol` (`0..39`)
- **Internal node** (vtable `0x18020f528`): Repeatedly pops the two minimum nodes from the heap (`0x1801d28d0`) and pushes a parent with `weight = left.weight + right.weight` and next monotonic `m_nTieBreaker`.
- **Code table**: `BuildCodeTable` (`0x1801d2470`) assigns bit `0` to the left child (`btr` at `0x1801d251e`) and bit `1` to the right child, storing 40 bit-vector records of stride `0x30` starting at `[this + 0x28]` (`0x1802a07c0`).

---

## 3. Inline Packed `FieldPath` Handle Format

Both `CFlattenedSerializer::DecodeSerializedEntity` (`0x1800702dd..0x18007037a`) and `DecodeFieldPaths` (`0x18007cbf1..0x18007cc77`) decode a 32-bit `int32_t handle` into `FieldPath_t` (`int16_t m_Path[]` at `+0x00`, `int16_t m_Last` at `+0x18`, `uint8_t m_bDone` at `+0x1a`):

- `handle == -1` (`0xFFFFFFFF`): Sentinel `[0x7FFF]` with `m_Last = 1`.
- `handle == 0`: Empty path (`m_Last = 0`).
- `handle > 0`: Up to 3 inline components extracted using `masks = [0x7fc00000, 0x003ff800, 0x000007ff]` (`0x18022b750`) and `shifts = [22, 11, 0]` (`0x18022b7c0`): `elem[i] = ((handle & mask[i]) >> shift[i]) - 1`, stopping when `(handle & mask[i]) == 0`.
- `handle < 0` (and `!= -1`): Extended heap-stored path expanded by `0x1801d3a00` using `[0x1802a0660]`.

---

## 4. Complete 40-Op `FieldPath` Dispatch Table

Provenance: names from `networksystem.dll @ 0x18026d420`, weights from `CFieldPathHuffman::Init` (`0x1801d01a4..0x1801d0342`), handlers from `0x18026d6b0`.

| Idx | Operation Name | Weight | Encode VA | Decode VA | Bit Arguments / Decoder Helper |
| ---: | --- | ---: | --- | --- | --- |
| 0 | `PlusOne` | 36271 | `0x1801cadb0` | `0x1801cadb0` | 0 bits (`path[last-1] += 1`) |
| 1 | `PlusTwo` | 10334 | `0x1801cadc0` | `0x1801cadc0` | 0 bits (`path[last-1] += 2`) |
| 2 | `PlusThree` | 1375 | `0x1801cadd0` | `0x1801cadd0` | 0 bits (`path[last-1] += 3`) |
| 3 | `PlusFour` | 646 | `0x1801cade0` | `0x1801cade0` | 0 bits (`path[last-1] += 4`) |
| 4 | `PlusN` | 4128 | `0x1801cadf0` | `0x1801cdac0` | `ReadUBitVarFP` (`+ 5`) |
| 5 | `PushOneLeftDeltaZeroRightZero` | 35 | `0x1801cae30` | `0x1801cdaf0` | 0 bits (depth check `<= 9`) |
| 6 | `PushOneLeftDeltaZeroRightNonZero` | 3 | `0x1801cae50` | `0x1801cdb10` | `ReadUBitVarFP` |
| 7 | `PushOneLeftDeltaOneRightZero` | 521 | `0x1801cae80` | `0x1801cdb50` | 0 bits |
| 8 | `PushOneLeftDeltaOneRightNonZero` | 2942 | `0x1801caea0` | `0x1801cdb80` | `ReadUBitVarFP` |
| 9 | `PushOneLeftDeltaNRightZero` | 560 | `0x1801caee0` | `0x1801cdbc0` | `ReadUBitVarFP` |
| 10 | `PushOneLeftDeltaNRightNonZero` | 471 | `0x1801caf50` | `0x1801cdc10` | 2x `ReadUBitVarFP` |
| 11 | `PushOneLeftDeltaNRightNonZeroPack6Bits` | 10530 | `0x1801cb000` | `0x1801cdc80` | 3-bit left delta + 3-bit right index |
| 12 | `PushOneLeftDeltaNRightNonZeroPack8Bits` | 251 | `0x1801cb1d0` | `0x1801cdf10` | 4-bit left delta + 4-bit right index |
| 13 | `PushTwoLeftDeltaZero` | 0 | `0x1801cb3a0` | `0x1801ce1f0` | 2x `ReadUBitVarFP` |
| 14 | `PushTwoPack5LeftDeltaZero` | 0 | `0x1801cb410` | `0x1801ce3a0` | 5-bit + 5-bit (depth check `<= 8`) |
| 15 | `PushThreeLeftDeltaZero` | 0 | `0x1801cbe00` | `0x1801ce8f0` | 3x `ReadUBitVarFP` |
| 16 | `PushThreePack5LeftDeltaZero` | 0 | `0x1801cc260` | `0x1801ceaf0` | 5-bit + 5-bit + 5-bit (depth check `<= 7`) |
| 17 | `PushTwoLeftDeltaOne` | 0 | `0x1801cb520` | `0x1801ce260` | 2x `ReadUBitVarFP` |
| 18 | `PushTwoPack5LeftDeltaOne` | 0 | `0x1801cb5b0` | `0x1801ce540` | 5-bit + 5-bit |
| 19 | `PushThreeLeftDeltaOne` | 0 | `0x1801cbe70` | `0x1801ce970` | 3x `ReadUBitVarFP` |
| 20 | `PushThreePack5LeftDeltaOne` | 0 | `0x1801cc370` | `0x1801cec90` | 5-bit + 5-bit + 5-bit |
| 21 | `PushTwoLeftDeltaN` | 0 | `0x1801cb6d0` | `0x1801ce2d0` | `0x1801c52f0` + 2x `ReadUBitVarFP` |
| 22 | `PushTwoPack5LeftDeltaN` | 0 | `0x1801cba30` | `0x1801ce6e0` | `delta` + 5-bit + 5-bit |
| 23 | `PushThreeLeftDeltaN` | 0 | `0x1801cbf00` | `0x1801cea00` | `0x1801c52f0` + 3x `ReadUBitVarFP` |
| 24 | `PushThreePack5LeftDeltaN` | 0 | `0x1801cc490` | `0x1801cee30` | `delta` + 5-bit + 5-bit + 5-bit |
| 25 | `PushN` | 0 | `0x1801cc860` | `0x1801cf040` | 2x `0x1801c52f0` + `ReadUBitVarFP` loop |
| 26 | `PushNAndNonTopographical` | 310 | `0x1801cce20` | `0x1801cf170` | Per-level 1-bit flag + varint delta |
| 27 | `PopOnePlusOne` | 2 | `0x1801cd220` | `0x1801cf2d0` | 0 bits |
| 28 | `PopOnePlusN` | 0 | `0x1801cd240` | `0x1801cf2f0` | `ReadUBitVarFP` |
| 29 | `PopAllButOnePlusOne` | 1837 | `0x1801cd2b0` | `0x1801cf330` | 0 bits (pops to depth `1`, `path[0] += 1`) |
| 30 | `PopAllButOnePlusN` | 149 | `0x1801cd300` | `0x1801cf360` | `ReadUBitVarFP` |
| 31 | `PopAllButOnePlusNPack3Bits` | 300 | `0x1801cd370` | `0x1801cf3a0` | 3-bit increment (pops to depth `1`) |
| 32 | `PopAllButOnePlusNPack6Bits` | 634 | `0x1801cd470` | `0x1801cf4e0` | 6-bit increment (pops to depth `1`) |
| 33 | `PopNPlusOne` | 0 | `0x1801cd570` | `0x1801cf690` | `ReadUBitVarFP` |
| 34 | `PopNPlusN` | 0 | `0x1801cd5e0` | `0x1801cf700` | `ReadUBitVarFP` + `0x1801c5420` |
| 35 | `PopNAndNonTopographical` | 1 | `0x1801cd670` | `0x1801cf780` | `ReadUBitVarFP` + per-level deltas |
| 36 | `NonTopoComplex` | 76 | `0x1801cd7c0` | `0x1801cf870` | Per-level 1-bit flag + varint delta |
| 37 | `NonTopoPenultimatePluseOne` | 271 | `0x1801cd8e0` | `0x1801cf930` | 0 bits (`path[last-2] += 1`) |
| 38 | `NonTopoComplexPack4Bits` | 99 | `0x1801cd910` | `0x1801cf960` | Per-level 1-bit flag + 4-bit offset |
| 39 | `FieldPathEncodeFinish` | 25474 | `0x18000a700` | `0x1801cfb30` | 0 bits (sets `m_Last = 1`, `m_Path[0] = 0x7fff`) |

> Ops `0..3` share identical `enc`/`dec` pointers because they consume zero extra bits and mutate `path[last-1]` in place.

---

## 5. Delta Merge & Serializer Decode Pipeline

Quantization and angle/normal/time field decoders invoked inside `DecodeSerializedEntityImpl` tie directly into [`../game/networksystem/net_serializers.hpp`](../game/networksystem/net_serializers.hpp) (`DecodeTickTime`, `DecodeMinusOne`, `WrapAngleSigned180`, `NormalizeAnglePositive360`, `ReconstructNormalZ`).

```mermaid
flowchart TD
    A["CSVCMsg_PacketEntities (engine2.dll)"] --> B["CParallelPacketEntitiesJob::Run @ 0x1800475a0 (0xb0 stride)"]
    B --> C["ProcessEntityPacket @ 0x1800445f0"]
    C --> D["ProcessEntityDeltaStream @ 0x1800441a0"]
    D --> E["CFlattenedSerializer::DecodeSerializedEntity @ 0x180070230"]
    E --> F{"(flags & 1) != 0?"}
    F -- Yes --> G["0x180071980 -> 0x1800723d0"]
    F -- No --> H["0x180071cf0"]
    G --> I["DecodeFieldPaths @ 0x18007cb20"]
    H --> I
    I --> J["Unpack inline/extended FieldPath handle (0x18022b750 / 0x1801d3a00)"]
    J --> K["Huffman op dispatch (g_FieldPathOpHandlers @ 0x18026d6b0)"]
    K --> L["Field decoder (net_serializers.hpp: tick, minusone, qangle, normal, coord)"]
```
