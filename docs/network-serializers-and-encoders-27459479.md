# CS2 Build `27459479` — Network Serializers & Encoders

Clean-room static reverse-engineering specification for the network serialization, field-descriptor quantization, and `INetworkEncoder` dispatch routines referenced by `docs/api/v1/schemas/network_meta.json` (Build `27459479`).

## 1. Metadata Summary (`network_meta.json`)

| Metric | Count |
| --- | ---: |
| Classes | 107 |
| Networked fields | 779 |
| Serializer bindings | 39 (13 unique names) |
| Encoder bindings | 24 (4 unique names in schema: `fixed64`, `qangle_precise`, `coord`, `qangle`) |
| Callbacks | 531 (105 unique names) |
| User groups | 169 (10 unique names) |
| Quantized fields | 110 |
| Observed `encode_flags` | `0`, `1`, `2`, `4`, `5`, `8` |

## 2. `NetworkFieldDescriptor::SetQuantize`

Both `client.dll` and `server.dll` use an identical setter layout for field quantization parameters:

- `client.dll @ 0x180305d40`
- `server.dll @ 0x1802190b0`

```cpp
// rcx = NetworkFieldDescriptor*, dl = bEnable, r8d = bitCount,
// r9d = encodeFlags, [rsp+0x28] = lowValue (f32), [rsp+0x30] = highValue (f32)
```

| Offset | Type | Field |
| --- | --- | --- |
| `+0x0f0` | `int32_t` | `bitCount` |
| `+0x0f4` | `uint32_t` | `encodeFlags` |
| `+0x0fc` | `float` | `lowValue` |
| `+0x100` | `float` | `highValue` |
| `+0x108` | `uint8_t` | `bQuantized` |

Helper VAs recorded in `network_meta.json`:
- `client.dll`: `get_field_desc_va = 0x1801c8460`, `add_vec_str_va = 0x180180ec0`, `set_quantize_va = 0x180305d40`
- `server.dll`: `get_field_desc_va = 0x180186da0`, `add_vec_str_va = 0x18017f670`, `set_quantize_va = 0x1802190b0`

## 3. `networksystem.dll` Encoder Descriptor Table

Static encoder descriptors reside in `networksystem.dll` `.data` at stride `0x80` bytes (offsets below are relative to the `pszName` pointer slot):

- `+0x00`: `const char* pszName`
- `+0x08`: `GetName()`
- `+0x10`: `GetFieldSize()` / alignment helper (`0x1800da460` returns `4` for angle encoders)
- `+0x30`: `Encode(...)`
- `+0x38`: `Decode(...)`

| Encoder | `pszName` Slot | `GetName` VA | `Encode` VA | `Decode` VA | Notes |
| --- | --- | --- | --- | --- | --- |
| `fixed8` | `0x18026ef00` | `0x1800d7e40` | `0x1800d7d90` | `0x1800d7e00` | Raw 8-bit integer (`0x8` bits); writes/reads via `0x1801c61b0` / `0x1801c51d0` |
| `fixed32` | `0x18026ef80` | `0x1800d8250` | `0x1800d81a0` | `0x1800d8210` | Raw 32-bit integer (`0x20` bits) |
| `fixed64` | `0x18026f000` | `0x1800d8f80` | `0x1800d8720` | `0x1800d8880` | Raw 64-bit integer (e.g. `m_steamID`) |
| `normal` | `0x18026f300` | `0x1800da450` | `0x1800d9c20` | `0x1800d9fd0` | 2 presence bits (`hasX`, `hasY`), signed quantized `x`/`y`, `signZ` bit, `z = sqrt(max(0, 1 - x^2 - y^2))` |
| `coord` | `0x18026f380` | `0x1800e04c0` | `0x1800dc930` | `0x1800de3a0` | Dispatches on field component count (`1`, `3`, `6`, `8`) |
| `coord_integral` | `0x18026f400` | `0x1800e3530` | `0x1800e04d0` | `0x1800e1a10` | Integral coordinate variant |
| `qangle_pitch_yaw` | `0x18026f480` | `0x1800dc920` | `0x1800dc6c0` | `0x1800dc8a0` | Pitch & yaw only; normalized to `[0, 360)` via `0x1800d7500` |
| `qangle_precise` | `0x18026f500` | `0x1800dc6b0` | `0x1800dbd10` | `0x1800dc1d0` | 3-axis presence-masked double-precision quantized angle |

### 3.1 Angle Normalization Helper (`networksystem.dll @ 0x1800d7500`)

1. If `a < -180.0f || a > 180.0f`:
   - `a = a - floorf(a * (1.0f / 360.0f) + 0.5f) * 360.0f` (literal reciprocal `0.0027777778450399637f` at `0x18023a058`, `0.5f` at `0x18023a070`, `360.0f` at `0x18023a11c`)
   - `a = clamp(a, -180.0f, 180.0f)`
2. If `a < 0.0f`: `a += 360.0f` (maps to `[0, 360)`).

### 3.2 `qangle_precise` (`networksystem.dll @ 0x1800dbd10` / `0x1800dc1d0`)

- Object fields read during encode:
  - `+0x2c`: `int32_t m_nBits`
  - `+0x34`: `float m_flZeroThreshold`
  - `+0x38`: `double m_flEncodeScale`
- Writes 3 presence bits (`bHasPitch`, `bHasYaw`, `bHasRoll`), where each axis is present iff `value >= m_flZeroThreshold || value <= -m_flZeroThreshold`.
- For each present axis:
  - Wraps outside `[-180.0f, 180.0f]` using the same `floorf(a * (1.0f/360.0f) + 0.5f) * 360.0f` and clamp to `[-180.0f, 180.0f]`.
  - Shifts into `[0, 360]`: `shifted = a + 180.0f`.
  - Quantizes in double precision: `q = static_cast<uint64_t>(static_cast<double>(shifted) * m_flEncodeScale + 0.5)`.
  - Writes `m_nBits` bits to the bitstream.

### 3.3 `qangle_pitch_yaw` (`networksystem.dll @ 0x1800dc6c0`)

- Normalizes `pitch` and `yaw` via `0x1800d7500`.
- If `(*pFlags & 0xffffffdf) != 0`, encodes both via `0x1801c55a0`.
- Otherwise writes raw IEEE-754 32-bit float bits (`32` bits each) for `pitch` and `yaw`.

### 3.4 `normal` Decode (`networksystem.dll @ 0x1800d9fd0`)

- Reads `hasX` (1 bit) and `hasY` (1 bit).
- If `hasX`: reads `signX` (1 bit) and `nBits` (`*(int32_t*)(this + 0x20)`) magnitude.
- If `hasY`: reads `signY` (1 bit) and `nBits` magnitude.
- Reads `signZ` (1 bit).
- Reconstructs `z` from unit-sphere constraint:
  - `sum = x * x + y * y`
  - `z = (sum < 1.0f) ? sqrtf(1.0f - sum) : 0.0f`
  - If `signZ`: `z = -z`

### 3.5 `CQuantizedFloatEncoder::AssignRangeMultiplier` (`networksystem.dll @ 0x1800d7bc0`)

- Asserts `nBits != 32` (`0x180233850`).
- Starts from `mul = 1.0f` (`0x3f800000`) and iteratively decrements its IEEE-754 bit pattern (`dec ecx`) while the range check `0x1800d7b50` indicates overflow, then multiplies the double-precision range scale by `mul`.

## 4. `client.dll` & `server.dll` Field Serializers

Each serializer registration stub populates a callback descriptor struct and invokes virtual `[r10 + 0x30]`. Verified decode callbacks (both `client.dll` and `server.dll` match structurally):

| Serializer | `client.dll` Decode VA | `server.dll` Decode VA | Verified Behavior |
| --- | --- | --- | --- |
| `animTimeSerializer` | `0x180230150` | `0x1803ed170` | `float(uint64_tick) * 0.015625f` (`1.0f / 64.0f` s) |
| `simulationTimeSerializer` | `0x180230210` | `0x1803ed230` | `float(uint64_tick) * 0.015625f` (`1.0f / 64.0f` s) |
| `minusone` | `0x1802301e0` | `0x1803ed200` | `*dst = *src - 1` (maps wire unsigned `0..N` to `-1..N-1` for `m_hSequence`, `m_iClip1`, `m_iClip2`) |
| `ClampHealth` | `0x180230190` | `0x1803ed1b0` | Pass-through 32-bit copy on decode |
| `angle_normalize_positive` | `0x180230200` | `0x1803ed220` | Pass-through 32-bit copy on decode |
| `gameSceneNodeStepSimulationAnglesSerializer` | `0x180a1dc50` | (registered @ `0x180c01d64`) | Direct 12-byte `QAngle` copy (`movsd` + `mov dword`) |

### `RecvProxy_PatchEconIndices`

- Registered on `C_CSPlayerPawn.m_vecPlayerPatchEconIndices` in `client.dll @ 0x180c52089` (string VA `0x181c8cf58`, registration call `qword ptr [rax + 0xa8]`).
