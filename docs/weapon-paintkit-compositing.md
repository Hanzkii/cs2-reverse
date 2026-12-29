# PaintKit & Composite Material Pipeline Architecture

> **Status**: Schema-verified layout + clean-room C++20 math reconstruction. Exact `client.dll` PRNG instruction sequence inside composite material generation is **not yet registered** in `data/function_signatures.json` and is explicitly flagged below.

## 1. Provenance Summary

| Artifact | Source | Notes |
| --- | --- | --- |
| `CEconItemAttribute`, `CAttributeList`, `C_EconItemView`, `C_AttributeContainer`, `C_EconEntity`, `CEconEntity` | `versions/profiles/2026-12-16_27459479/schemas.json` | Verified SchemaSystem offsets and struct sizes. |
| `CompositeMaterial_*`, `CompMatPropertyMutator_t`, `GeneratedTextureHandle_t` | `versions/profiles/2026-12-16_27459479/schemas.json`, `data/extracted_schemas/client.dll.json` | Composite material assembly & loose-variable inputs. |
| `SchemaMeta_InfoForResourceTypeCCompositeMaterialKit` | `data/function_signatures.json` (`resourcesystem.dll`, RVA `0x0002acb0`) | Resource type metadata entry. |
| `SchemaMeta_InfoForResourceTypeCCSGOEconItem` | `data/function_signatures.json` (`resourcesystem.dll`, RVA `0x0002ad40`) | Resource type metadata entry. |
| `PaintKitStyle_t`, `WearRating_t`, `RemapWear`, `EvaluateWearCondition` | `sdk/include/client/item_schema.hpp` | Clean-room SDK definitions. |
| `ProceduralTextureMapper`, `WearDegradationPipeline` | `game/client/inventory_schema.h`, `game/client/inventory_schema.cpp` | Existing clean-room UV & abrasion pipeline. |

---

## 2. Schema Layouts (Build `2026-12-16_27459479`)

### 2.1 `CEconItemAttribute` (`server.dll`, size `0x48` / 72 bytes)

| Offset | Field | SDK Type |
| --- | --- | --- |
| `+0x0030` | `m_iAttributeDefinitionIndex` | `std::uint16_t` |
| `+0x0034` | `m_flValue` | `float` |
| `+0x0038` | `m_flInitialValue` | `float` |
| `+0x003C` | `m_nRefundableCurrency` | `std::int32_t` |
| `+0x0040` | `m_bSetBonus` | `bool` |

### 2.2 `CAttributeList` (`server.dll`, size `0x78` / 120 bytes)

| Offset | Field | Notes |
| --- | --- | --- |
| `+0x0008` | `m_Attributes` | Dynamic attribute vector storage. |
| `+0x0070` | `m_pManager` | Owning `CAttributeManager*`. |

### 2.3 `C_EconItemView` (`client.dll`, size `0x5B0` / 1456 bytes, base `IEconItemInterface`)

| Offset | Field | SDK Type |
| --- | --- | --- |
| `+0x01B8` | `m_bRestoreCustomMaterialAfterPrecache` | `bool` |
| `+0x01BA` | `m_iItemDefinitionIndex` | `std::uint16_t` |
| `+0x01BC` | `m_iEntityQuality` | `std::int32_t` |
| `+0x01C0` | `m_iEntityLevel` | `std::uint32_t` |
| `+0x01C8` | `m_iItemID` | `std::uint64_t` |
| `+0x01D0` | `m_iItemIDHigh` | `std::uint32_t` |
| `+0x01D4` | `m_iItemIDLow` | `std::uint32_t` |
| `+0x01D8` | `m_iAccountID` | `std::uint32_t` |
| `+0x01DC` | `m_iInventoryPosition` | `std::uint32_t` |
| `+0x01E8` | `m_bInitialized` | `bool` |
| `+0x0208` | `m_AttributeList` | `CAttributeList` (size `0x78`) |
| `+0x0280` | `m_NetworkedDynamicAttributes` | `CAttributeList` (size `0x78`) |
| `+0x02F8` | `m_szCustomName` | `char[161]` |

On the server (`CEconItemView`, `server.dll`):
- `+0x0038`: `m_iItemDefinitionIndex`
- `+0x0070`: `m_AttributeList`

### 2.4 `C_AttributeContainer` (`client.dll`, size `0x610` / 1552 bytes, base `CAttributeManager`)

| Offset | Field | Notes |
| --- | --- | --- |
| `+0x0050` | `m_Item` | Embedded `C_EconItemView` (`0x5B0` bytes). |
| `+0x0600` | `m_iExternalItemProviderRegisteredToken` | `std::int32_t` / provider token. |
| `+0x0608` | `m_ullRegisteredAsItemID` | `std::uint64_t` |

On the server (`CAttributeContainer`, `server.dll`, size `0x438` / 1080 bytes):
- `+0x0050`: `m_Item`

### 2.5 `C_EconEntity` (`client.dll`, size `0x1918` / 6424 bytes, base `CBaseAnimGraph`)

| Offset | Field | SDK Type | Server Equivalent (`CEconEntity`) |
| --- | --- | --- | --- |
| `+0x1288` | `m_bAttributesInitialized` | `bool` | — |
| `+0x1290` | `m_AttributeManager` | `C_AttributeContainer` | — |
| `+0x18A0` | `m_OriginalOwnerXuidLow` | `std::uint32_t` | — |
| `+0x18A4` | `m_OriginalOwnerXuidHigh` | `std::uint32_t` | — |
| `+0x18A8` | `m_nFallbackPaintKit` | `std::int32_t` | `+0x0E98` |
| `+0x18AC` | `m_nFallbackSeed` | `std::int32_t` | `+0x0E9C` |
| `+0x18B0` | `m_flFallbackWear` | `float` | `+0x0EA0` |
| `+0x18B4` | `m_nFallbackStatTrak` | `std::int32_t` | `+0x0EA4` |

---

## 3. Attribute Definition Indices

In the economy item schema (`items_game.txt`, referenced by `m_iAttributeDefinitionIndex` on `CEconItemAttribute` — not reflected in C++ `schemas.json`):

| DefIndex | Purpose | Value Encoding |
| --- | --- | --- |
| `6` | PaintKit ID (`set item texture prefab`) | Integer ID stored in `m_flValue` bit-pattern (or fallback `m_nFallbackPaintKit`). |
| `7` | Pattern Seed (`set item texture seed`) | Integer seed (`0..1000`) stored in `m_flValue` bit-pattern (or fallback `m_nFallbackSeed`). |
| `8` | Wear (`set item texture wear`) | Normalized float in `[0.0, 1.0]` (or fallback `m_flFallbackWear`). |

---

## 4. PaintKit Styles (`0..10`)

Values `0..8` match `cs2::sdk::PaintKitStyle_t` in `sdk/include/client/item_schema.hpp`:

| Value | Identifier | Status |
| --- | --- | --- |
| `0` | `SolidColor` | Verified in `sdk/include/client/item_schema.hpp` |
| `1` | `Hydrographic` | Verified in `sdk/include/client/item_schema.hpp` |
| `2` | `SprayPaint` | Verified in `sdk/include/client/item_schema.hpp` |
| `3` | `Anodized` | Verified in `sdk/include/client/item_schema.hpp` |
| `4` | `AnodizedMulticolor` | Verified in `sdk/include/client/item_schema.hpp` |
| `5` | `AnodizedAirbrushed` | Verified in `sdk/include/client/item_schema.hpp` |
| `6` | `CustomPaintJob` | Verified in `sdk/include/client/item_schema.hpp` |
| `7` | `Patina` | Verified in `sdk/include/client/item_schema.hpp` |
| `8` | `Gunsmith` | Verified in `sdk/include/client/item_schema.hpp` |
| `9` | `ReservedStyle9` | **Unverified** — not yet extracted from `client.dll` or VPK `items_game.txt` |
| `10` | `ReservedStyle10` | **Unverified** — not yet extracted from `client.dll` or VPK `items_game.txt` |

---

## 5. Wear Remap Formula & Condition Bands

Matches `cs2::sdk::RemapWear` and `cs2::sdk::EvaluateWearCondition` in `sdk/include/client/item_schema.hpp`:

```text
clampedWear  = clamp(rawWear, 0.0, 1.0)
remappedWear = wearRemapMin + clampedWear * (wearRemapMax - wearRemapMin)
```

| Wear Range (`rawWear`) | Condition Enum | Display Name |
| --- | --- | --- |
| `[0.00, 0.07)` | `WEAR_FACTORY_NEW` (0) | Factory New |
| `[0.07, 0.15)` | `WEAR_MINIMAL_WEAR` (1) | Minimal Wear |
| `[0.15, 0.38)` | `WEAR_FIELD_TESTED` (2) | Field-Tested |
| `[0.38, 0.45)` | `WEAR_WELL_WORN` (3) | Well-Worn |
| `[0.45, 1.00]` | `WEAR_BATTLE_SCARRED` (4) | Battle-Scarred |

---

## 6. UV Seed Transform Math

Matches the clean-room `ProceduralTextureMapper` in `game/client/inventory_schema.cpp` (note: the exact `client.dll` PRNG instruction sequence inside composite material generation is pending Ghidra decompilation and signature registration):

1. Mix the integer `seed` deterministically into three normalized factors `r1, r2, r3` in `[0.0, 1.0]`.
2. Linearly interpolate per-kit transform bounds:
   - `offset_x = offsetXStart + r1 * (offsetXEnd - offsetXStart)`
   - `offset_y = offsetYStart + r2 * (offsetYEnd - offsetYStart)`
   - `rotation_deg = rotateStart + r3 * (rotateEnd - rotateStart)`
3. Sanitize `scale = (pattern_scale > 0.0001f) ? pattern_scale : 1.0f`.
4. Transform base UV `(u, v)`:
   - Scale and translate: `u_s = u * scale + offset_x`, `v_s = v * scale + offset_y`
   - Rotate by `theta = rotation_deg * (pi / 180)`:
     - `u_r = cos(theta) * u_s - sin(theta) * v_s`
     - `v_r = sin(theta) * u_s + cos(theta) * v_s`
   - Wrap to `[0, 1)`: `u_out = u_r - floor(u_r)`, `v_out = v_r - floor(v_r)`
5. Equivalent 2D affine matrix `M` and translation `t`:
   - `M = [cos(theta) * scale, -sin(theta) * scale; sin(theta) * scale, cos(theta) * scale]`
   - `t = [cos(theta) * offset_x - sin(theta) * offset_y, sin(theta) * offset_x + cos(theta) * offset_y]`

---

## 7. Composite Material Inputs (`client.dll`)

From `versions/profiles/2026-12-16_27459479/schemas.json` and `data/extracted_schemas/client.dll.json`:

- **`CompositeMaterial_t`** (`0xA0` bytes):
  - `+0x0008` `m_TargetKVs`
  - `+0x0018` `m_PreGenerationKVs`
  - `+0x0058` `m_FinalKVs`
  - `+0x0080` `m_vecGeneratedTextures` (`CUtlVector<GeneratedTextureHandle_t>`, each entry `0x60` bytes with `m_strBitmapName` at `+0x0000`)
- **`CompositeMaterialAssemblyProcedure_t`** (`0x60` bytes):
  - `+0x0000` `m_vecCompMatIncludes`
  - `+0x0018` `m_vecMatchFilters` (`CompositeMaterialMatchFilter_t`, `0x20` bytes)
  - `+0x0030` `m_vecCompositeInputContainers` (`CompositeMaterialInputContainer_t`, `0x138` bytes)
  - `+0x0048` `m_vecPropertyMutators` (`CompMatPropertyMutator_t`, `0x390` bytes)
- **`CompositeMaterialInputContainer_t`** (`0x138` bytes):
  - `+0x0000` `m_bEnabled` (`bool`)
  - `+0x0004` `m_nCompositeMaterialInputContainerSourceType` (`int32_t`)
  - `+0x0008` `m_strSpecificContainerMaterial` (`char[224]`)
  - `+0x00E8` `m_strAttrName` (`char*`)
  - `+0x00F0` `m_strAlias` (`char*`)
  - `+0x00F8` `m_vecLooseVariables` (`CUtlVector<CompositeMaterialInputLooseVariable_t>`)
  - `+0x0110` `m_strAttrNameForVar` (`char*`)
  - `+0x0118` `m_bExposeExternally` (`bool`)
- **`CompositeMaterialInputLooseVariable_t`** (`0x288` bytes):
  - Typed input slots covering booleans (`+0x0044`), int4 (`+0x0048..+0x0054`), bounded float4 (`+0x0058..+0x0088`), `Color4` (`+0x008C`), system variable ID (`+0x0090`), material resource (`+0x0098`), texture content/runtime paths (`+0x0178`, `+0x0180`), vtex template (`+0x0260`), texture type (`+0x0268`), string (`+0x0270`), and Panorama render target (`+0x0278`, `+0x0280`).
- **`CompMatPropertyMutator_t`** (`0x390` bytes):
  - Drives procedural seed rolling (`m_strRandomRollInputVars_SeedInputVar` `+0x0028`, `m_vecRandomRollInputVars_InputVarsToRoll` `+0x0030`) and texture baking (`m_strGenerateTexture_TargetParam` `+0x02F0`, `m_strGenerateTexture_InitialContainer` `+0x02F8`).

---

## 8. Companion Header

See `game/client/paintkit_compositor.hpp` for the standalone, zero-dependency C++20 implementation of `PaintKitStyle`, `PaintKitParams`, `PaintKitWearResult`, `PaintKitUvTransform`, `RemapPaintKitWear`, `ComputePatternUvTransform`, and `EvaluatePaintKitFinish`.
