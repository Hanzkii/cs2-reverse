# AnimGraph2 Binary Formats & Compressed Pose Decoding (Build `27459479`)

> **Provenance**: Verified statically against CS2 Build `27459479` (`versions/archive/2026-12-16_27459479/animationsystem.dll`, `image_base = 0x180000000`, size `9,328,792` bytes), `docs/api/v1/schemas/animationsystem.json` (`714` classes, `158` enums), and shipping assets in `pak01_dir.vpk` (`70` `.vnmskel_c`, `2,841` `.vnmclip_c`, `232` `.vnmgraph_c`).

---

## 1. Asset-to-Pose Pipeline

```mermaid
flowchart LR
    VPK["pak01_dir.vpk (v12/r0)"] --> RERL["RERL (External Resource Refs)"]
    VPK --> RED2["RED2 (KV3 v5 LZ4, metadata)"]
    VPK --> DATA["DATA (KV3 v5 LZ4, payload)"]
    DATA --> SKEL["CNmSkeleton (.vnmskel_c)"]
    DATA --> CLIP["CNmClip (.vnmclip_c) + KV3 Binary Blobs"]
    DATA --> GRAPH["CNmGraphDefinition (.vnmgraph_c)"]
    SKEL --> DECODE["CNmClip::DecodeTrackPose (0x180398ca0)"]
    CLIP --> DECODE
    GRAPH --> DECODE
    DECODE --> POSE["CTransform[] (pos+scale, quat)"]
```

All three AnimGraph2 compiled resource types use the **Source 2 v12 container** (`header_version = 12`, `resource_version = 0`) with **KV3 v5 (`0x4B563305`)** payloads compressed with **LZ4 (`comp_method = 1`)** in both `RED2` and `DATA`.

- `.vnmskel_c`: `RED2` + `DATA` (no `RERL`; `n_blk = 0`).
- `.vnmclip_c`: `RERL` + `RED2` + `DATA`, with **KV3 v5 external binary blobs** (`n_blk = 1..2`) appended after the LZ4-compressed `b1`/`b2` buffers; blob 0 holds `m_compressedPoseData`.
- `.vnmgraph_c`: `RERL` + `RED2` + `DATA` (`n_blk = 0`); references clips/skeletons via `m_resources` and `RERL`.

> **KV3 v5 Binary Blob Table Note**: When `n_blk` (`uint32` at KV3 offset `+0x38`, total uncompressed bytes at `+0x3C`) is non-zero, buffer `b2` stores `n_blk` little-endian `uint32` blob lengths immediately after `types_buf` and immediately before the `0xFFEEDD00` trailer.

---

## 2. Schema Layouts (`animationsystem.json`, Build `27459479`)

### 2.1 `CNmSkeleton` (`size = 256` bytes)

| Offset | Type | Field |
| --- | --- | --- |
| `+0x0000` | `CGlobalSymbol` | `m_ID` |
| `+0x0008` | `CUtlLeanVector<CGlobalSymbol>` | `m_boneIDs` |
| `+0x0018` | `CUtlVector<int32>` | `m_parentIndices` |
| `+0x0030` | `CUtlVector<CTransform>` | `m_parentSpaceReferencePose` |
| `+0x0048` | `CUtlVector<CTransform>` | `m_modelSpaceReferencePose` |
| `+0x0060` | `int32` | `m_numBonesToSampleAtLowLOD` |
| `+0x0064` | `bool` | `m_bIsPropSkeleton` |
| `+0x0088` | `CUtlLeanVector<NmBoneMaskSetDefinition_t>` | `m_maskDefinitions` |
| `+0x00a8` | `CUtlLeanVector<CNmSkeleton::SecondarySkeleton_t>` | `m_secondarySkeletons` |
| `+0x00b8` | `CUtlLeanVector<CNmFloatChannelSet_t>` | `m_floatChannelSets` |
| `+0x00c8` | `CUtlVector<CNmSkeleton::ContactConfig_t>` | `m_contactConfigs` |
| `+0x00e0` | `CUtlVector<int32>` | `m_gameplayRelevantBoneIndices` |
| `+0x00f8` | `int64` | `m_nSpecialDependencyHash` |

Sub-structs: `CNmSkeleton::SecondarySkeleton_t` (`16` bytes: `m_attachToBoneID`, `m_skeleton`) and `CNmSkeleton::ContactConfig_t` (`56` bytes: `m_ID`, `m_nBoneIdx`, `m_vBoneLocalProbeDir`, `m_flProbeMaxDist`, `m_audioInfo`).

### 2.2 `CNmClip` (`size = 512` bytes)

| Offset | Type | Field |
| --- | --- | --- |
| `+0x0000` | `CStrongHandle<InfoForResourceTypeCNmSkeleton>` | `m_skeleton` |
| `+0x0008` | `uint32` | `m_nNumFrames` |
| `+0x000c` | `float32` | `m_flDuration` |
| `+0x0010` | `CUtlBinaryBlock` | `m_compressedPoseData` |
| `+0x0020` | `CUtlVector<NmCompressionSettings_t>` | `m_trackCompressionSettings` |
| `+0x0038` | `CUtlVector<uint32>` | `m_compressedPoseOffsets` |
| `+0x0078` | `CUtlVectorFixedGrowable<CNmClip*>` | `m_secondaryAnimations` |
| `+0x0098` | `CUtlVectorFixedGrowable<CNmFloatChannelData*>` | `m_floatChannelData` |
| `+0x00c0` | `CNmSyncTrack` | `m_syncTrack` (`176` bytes) |
| `+0x0170` | `CNmRootMotionData` | `m_rootMotion` |
| `+0x01c0` | `bool` | `m_bIsAdditive` |
| `+0x01c8` | `CUtlVector<CNmClip::ModelSpaceSamplingChainLink_t>` | `m_modelSpaceSamplingChain` |
| `+0x01e0` | `CUtlVector<int32>` | `m_modelSpaceBoneSamplingIndices` |

> **Runtime vs Schema Offsets**: Inside `CNmClip::DecodeTrackPose`, the runtime wrapper (`r10 = *rcx`) accesses `m_compressedPoseData` count/ptr at `+0x14`/`+0x18`, `m_trackCompressionSettings` data ptr at `+0x28`, and `m_compressedPoseOffsets` data ptr at `+0x40` (reflecting an `8`-byte shift relative to the serialized schema layout after the strong handle).

### 2.3 `NmCompressionSettings_t` (`size = 80` bytes = `0x50`)

| Offset | Type | Field |
| --- | --- | --- |
| `+0x0000` | `QuantizationRange_t` (`{ float m_flRangeStart, m_flRangeLength }`) | `m_translationRangeX` |
| `+0x0008` | `QuantizationRange_t` | `m_translationRangeY` |
| `+0x0010` | `QuantizationRange_t` | `m_translationRangeZ` |
| `+0x0018` | `QuantizationRange_t` | `m_scaleRange` |
| `+0x0020` | `int32` | `m_nTrackReadOffset` (`uint16` word units) |
| `+0x0030` | `Quaternion` (`16` bytes) | `m_constantRotation` |
| `+0x0040` | `bool` | `m_bIsRotationStatic` |
| `+0x0041` | `bool` | `m_bIsTranslationStatic` |
| `+0x0042` | `bool` | `m_bIsScaleStatic` |

### 2.4 `CNmGraphDefinition` (`size = 440` bytes)

| Offset | Type | Field |
| --- | --- | --- |
| `+0x0000` | `CGlobalSymbol` | `m_variationID` |
| `+0x0008` | `CStrongHandle<InfoForResourceTypeCNmSkeleton>` | `m_skeleton` |
| `+0x0010` | `CUtlVector<CStrongHandle<InfoForResourceTypeCNmSkeleton>>` | `m_supportedSecondarySkeletons` |
| `+0x0028` | `CNmGraphVariationUserData*` | `m_pUserData` |
| `+0x0030` | `CUtlVector<int16>` | `m_persistentNodeIndices` |
| `+0x0048` | `int16` | `m_nRootNodeIdx` |
| `+0x0050` | `CUtlVector<CGlobalSymbol>` | `m_controlParameterIDs` |
| `+0x0068` | `CUtlVector<CGlobalSymbol>` | `m_virtualParameterIDs` |
| `+0x0080` | `CUtlVector<int16>` | `m_virtualParameterNodeIndices` |
| `+0x0098` | `CUtlVector<ReferencedGraphSlot_t>` (`4` B each) | `m_referencedGraphSlots` |
| `+0x00b0` | `CUtlVector<ExternalGraphSlot_t>` (`16` B each) | `m_externalGraphSlots` |
| `+0x00c8` | `CUtlVector<ExternalPoseSlot_t>` (`16` B each) | `m_externalPoseSlots` |
| `+0x0150` | `CUtlVector<CUtlString>` | `m_nodePaths` |
| `+0x0168` | `CUtlVector<CStrongHandleVoid>` | `m_resources` |

### 2.5 `CNmSyncTrack` (`size = 176` bytes) & Related Enums

- `CNmSyncTrack`: `m_syncEvents` (`+0x00`, `CUtlLeanVectorFixedGrowable<CNmSyncTrack::Event_t>`), `m_nStartEventOffset` (`+0xa8`, `int32`).
- `CNmSyncTrack::Event_t` (`16` bytes): `m_ID`, `m_startTime` (`NmPercent_t`), `m_duration` (`NmPercent_t`).
- `CNmSyncTrack::EventMarker_t` (`16` bytes): `m_startTime`, `m_ID`.
- Key `Nm*` enums: `NmPoseBlendMode_t` (`Overlay=0`, `Additive=1`, `ModelSpace=2`), `NmGraphValueType_t` (`Unknown=0`, `Bool=1`, `ID=2`, `Float=3`, `Vector=4`, `Target=5`, `BoneMask=6`, `Pose=7`, `Special=8`), `NmGraphEventTypeCondition_t` (`Entry=0`, `FullyInState=1`, `Exit=2`, `Timed=3`, `Generic=4`, `Any=5`).

---

## 3. Shipping Asset Samples (`pak01_dir.vpk`)

### 3.1 `.vnmskel_c` (`70` total)

| Sample Path | File | `RED2` | `DATA` | KV3 `u1/c1` | KV3 `u2/c2` | Bones | LowLOD | Prop |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| `animation/skeletons/camera/camera.vnmskel_c` | `1,362` B | `782` B | `530` B | `448 / 309` | `120 / 101` | `1` | `1` | `true` |
| `animation/skeletons/weapons/famas.vnmskel_c` | `1,664` B | `787` B | `816` B | `1,288 / 564` | `172 / 132` | `7` | `7` | `true` |
| `animation/skeletons/weapons/knife_cord.vnmskel_c` | `1,491` B | `811` B | `627` B | `736 / 392` | `148 / 115` | `3` | `3` | `true` |
| `animation/skeletons/weapons/knife_stiletto.vnmskel_c` | `1,540` B | `812` B | `676` B | `880 / 435` | `150 / 121` | `4` | `4` | `true` |
| `animation/skeletons/weapons/nova.vnmskel_c` | `1,759` B | `788` B | `911` B | `1,560 / 649` | `192 / 142` | `9` | `9` | `true` |

Decoded reference pose transforms in `famas.vnmskel_c` are 8-float arrays `[tx, ty, tz, s, qx, qy, qz, qw]`. Bone hierarchy: `weapon` (`-1`) → `weapon_offset` (`0`) → `bolt`, `econ`, `magazine`, `muzzle`, `trigger` (`1`).

### 3.2 `.vnmclip_c` (`2,841` total)

| Sample Path | File | `RERL` | `RED2` | `DATA` | `blk_lens` (B) | Frames | Dur (s) |
| --- | ---: | ---: | ---: | ---: | --- | ---: | ---: |
| `animation/anims/chicken/snapshot/chick_snapshots_01.vnmclip_c` | `4,576` B | `83` B | `1,054` B | `3,376` B | `[0]` | `1` | `0.0000` |
| `animation/anims/ui_anims/main_menu/t/t_main_menu_pushknife_lookat01.vnmclip_c` | `34,672` B | `141` B | `1,164` B | `33,296` B | `[29748, 4020]` | `134` | `4.4333` |
| `animation/anims/viewmodel/pistol/pistol_elite/shoot_left1_elite.vnmclip_c` | `8,331` B | `289` B | `1,154` B | `6,811` B | `[2340, 1092]` | `26` | `0.8333` |
| `animation/anims/world/knife/knife_canis/idle_canis.vnmclip_c` | `4,139` B | `174` B | `1,128` B | `2,763` B | `[0]` | `2` | `0.0333` |
| `animation/anims/world/rifle/_default_rifle/ladder_facing_fast_rifle.vnmclip_c` | `9,250` B | `78` B | `1,112` B | `7,986` B | `[9408]` | `49` | `1.6000` |

> **Static Track Optimization**: Single-frame (`chick_snapshots_01`) and constant (`idle_canis`) clips have `blob_lens = [0]` — all pose data lives directly inside `m_trackCompressionSettings` (`m_constantRotation`, `m_translationRange*.m_flRangeStart`, `m_scaleRange.m_flRangeStart`).

### 3.3 `.vnmgraph_c` (`232` total)

| Sample Path | File | `RERL` | `RED2` | `DATA` | `objs` | `strs` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `animation/graphs/chicken/chicken.vnmgraph_c` | `28,441` B | `6,291` B | `866` B | `21,209` B | `1,558` | `1,004` |
| `animation/graphs/viewmodel/viewmodel_gun.vnmgraph+hkp2000.vnmgraph_c` | `13,001` B | `943` B | `880` B | `11,113` B | `620` | `449` |
| `animation/graphs/viewmodel/viewmodel_inspects.vnmgraph+knife_bowie.vnmgraph_c` | `4,912` B | `160` B | `881` B | `3,792` B | `134` | `178` |
| `animation/graphs/viewmodel/viewmodel_knife.vnmgraph+bayonet.vnmgraph_c` | `8,027` B | `1,239` B | `717` B | `6,011` B | `326` | `269` |
| `animation/graphs/worldmodel/worldmodel_gun.vnmgraph+mac10.vnmgraph_c` | `6,611` B | `573` B | `880` B | `5,091` B | `241` | `215` |

Decoded graph headers:
- `chicken.vnmgraph_c`: `m_variationID = "Default"`, `m_nRootNodeIdx = 11`, `11` persistent/control nodes, `87` resources, `836` node paths.
- `viewmodel_knife.vnmgraph+bayonet.vnmgraph_c`: `m_variationID = "bayonet"`, `m_nRootNodeIdx = 10`, `10` persistent/control nodes, `1` referenced graph slot, `13` resources, `161` node paths.

---

## 4. Verified `animationsystem.dll` Functions (Build `27459479`)

All 10 registered `animationsystem.dll` signatures matched **uniquely (1 hit each)** in `versions/archive/2026-12-16_27459479/animationsystem.dll`:

| Symbol | VA | RVA | Role |
| --- | --- | --- | --- |
| `CNmClip::DecodeTrackPose` | `0x180398ca0` | `0x00398ca0` | AnimGraph2 per-track pose decoder (smallest-three Q48 + U16 range lerp) |
| `Quaternion48_DecodeBatch` | `0x180496140` | `0x00496140` | Legacy SIMD 48-bit quaternion decoder (centered at `16384`, scale `1/23168`) |
| `Float16_DecodeVector3Batch` | `0x180495e80` | `0x00495e80` | Legacy IEEE-754 float16 Vector3 batch decoder |
| `CCompressedAnimQuaternion::Decode` | `0x18047d160` | `0x0047d160` | Legacy compressed quaternion frame wrapper |
| `CCompressedAnimVector3::Decode` | `0x18047ba10` | `0x0047ba10` | Legacy compressed Vector3 frame wrapper |
| `CTwoBoneIK_LawOfCosines` | `0x1802f96f0` | `0x002f96f0` | Analytical 2-bone IK solver |
| `CBlendUpdateNode_ComputeWeights` | `0x1802d7a20` | `0x002d7a20` | Blend node weight computation |
| `CStateMachineUpdateNode_EvaluateTransitions` | `0x1802c8260` | `0x002c8260` | State machine transition evaluator |
| `Quaternion_FromAngleAxis` | `0x18038dc60` | `0x0038dc60` | Angle-axis to quaternion constructor |
| `CAnimationSystem::Init` | `0x180069a00` | `0x00069a00` | Subsystem initialization |

---

## 5. `CNmClip::DecodeTrackPose` (`animationsystem.dll @ 0x180398ca0`)

### 5.1 Read Address Calculation

Given `frameIdx` (`edx`) and `trackIdx` (`*rcx->m_pTrackIdx`):

```cpp
const NmCompressionSettings_t& s = clip.m_trackCompressionSettings[trackIdx]; // stride 0x50
const uint16_t* p = reinterpret_cast<const uint16_t*>(clip.m_compressedPoseData.data())
                  + s.m_nTrackReadOffset
                  + clip.m_compressedPoseOffsets[frameIdx];
```

`m_nTrackReadOffset` and `m_compressedPoseOffsets[frameIdx]` are both in **`uint16_t` (2-byte) word units** (`lea rdx, [rdx + rcx*2]`).

### 5.2 Exact Constants (`.rdata` / `.data`, Build `27459479`)

| VA | Hex | IEEE-754 Value | Meaning |
| --- | --- | --- | --- |
| `0x180695FE4` | `0x477FFF00` | `65535.0f` | `UINT16_MAX` divisor for translation/scale |
| `0x180695FF0` | `0x00007FFF` (×4) | mask | 15-bit quantized quaternion component mask |
| `0x180696000` | `0x3835065D` (×4) | `4.3159689e-05f` | `sqrt(2) / 32767` scale |
| `0x180696010` | `0xBF3504F3` (×4) | `-0.70710677f` | `-1 / sqrt(2)` bias |
| `0x180817060` | `0x3F800000` (×4) | `1.0f` | Unit-quaternion norm reconstruction constant |

### 5.3 Dequantization Math

1. **Rotation (`s.m_bIsRotationStatic` @ `+0x40`)**:
   - **Static (`!= 0`)**: output `s.m_constantRotation` (`+0x30`, 16 bytes); `p` unchanged.
   - **Dynamic (`== 0`)**: read 3 `uint16_t` words `w0, w1, w2` (6 bytes, `p += 3`):
     - Mask to 15 bits: `c_k = float(w_k & 0x7FFF) * 4.3159689e-05f - 0.70710677f` for `k ∈ {0, 1, 2}`.
     - Reconstruct omitted largest component: `m = sqrt(1.0f - (c0*c0 + c1*c1 + c2*c2))`.
     - Omitted component index is encoded in the MSBs of `w0` (`bit 15`) and `w1` (`bit 15`):
       - `(w0>>15, w1>>15) = (0, 0)` → `shufps 0x93` → `(m, c0, c1, c2)` (omitted = `x`)
       - `(w0>>15, w1>>15) = (0, 1)` → `shufps 0x9C` → `(c0, m, c1, c2)` (omitted = `y`)
       - `(w0>>15, w1>>15) = (1, 0)` → `shufps 0xB4` → `(c0, c1, m, c2)` (omitted = `z`)
       - `(w0>>15, w1>>15) = (1, 1)` → unchanged → `(c0, c1, c2, m)` (omitted = `w`)
     - Note: this **smallest-three** encoding is distinct from legacy `Quaternion48_DecodeBatch @ 0x180496140` (15-bit signed-offset around `16384`, scale `1/23168`, with sign bits in word MSBs).

2. **Translation (`s.m_bIsTranslationStatic` @ `+0x41`)**:
   - **Static (`!= 0`)**: `(rangeX.m_flRangeStart, rangeY.m_flRangeStart, rangeZ.m_flRangeStart)`; `p` unchanged.
   - **Dynamic (`== 0`)**: read 3 `uint16_t` words `tx, ty, tz` (6 bytes, `p += 3`):
     $$t_i = \frac{u_i}{65535.0} \cdot \text{rangeLength}_i + \text{rangeStart}_i \quad (i \in \{X, Y, Z\})$$

3. **Scale (`s.m_bIsScaleStatic` @ `+0x42`)**:
   - **Static (`!= 0`)**: `s.m_scaleRange.m_flRangeStart`; `p` unchanged.
   - **Dynamic (`== 0`)**: read 1 `uint16_t` word `us` (2 bytes):
     $$s = \frac{u_s}{65535.0} \cdot \text{scaleRange.m_flRangeLength} + \text{scaleRange.m_flRangeStart}$$

4. **Output (`r8`)**: `CTransform` (`32` bytes) — `[r8 + 0x00] = { tx, ty, tz, scale }`, `[r8 + 0x10] = { qx, qy, qz, qw }`.

**Per-track dynamic stride**: `0` B (all static), `6` B (rot or trans only), `12` B (rot+trans), or `14` B (rot+trans+scale).
