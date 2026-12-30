# Real-Asset Validation Report — CS2 Build 27459479 (`1.42.0.2`)

Validated via [`tools/validate_vpk_assets.py`](../tools/validate_vpk_assets.py) (stdlib Python only, zero third-party dependencies, zero absolute local paths) against shipping archives under `<STEAM_CS2_GAME_DIR>`:

- `ClientVersion=2000955` | `PatchVersion=1.42.0.2` | `SourceRevision=11349698` | `VersionDate=Dec 16 2026`

## 1. VPK v2 Directory Integrity

| Archive | Signature | Version | Entries | Chunks | Inline | Preload |
| :--- | :--- | :---: | ---: | ---: | ---: | ---: |
| `pak01_dir.vpk` | `0x55aa1234` | `2` | 145,331 | 547 | 0 | 0 |
| `shaders_pc_dir.vpk` | `0x55aa1234` | `2` | 444 (`341 .vcs`, `103 .ini`) | 4 | 0 | 0 |
| `shaders_vulkan_dir.vpk` | `0x55aa1234` | `2` | 485 (`382 .vcs`, `103 .ini`) | 7 | 0 | 0 |

Top extensions in `pak01_dir.vpk`: `vtex_c` (76,798), `vmat_c` (23,431), `vsnd_c` (20,728), `vmdl_c` (14,007), `vnmclip_c` (2,841), `vpcf_c` (2,622), `vcompmat_c` (1,536), `vsvg_c` (1,186), `vsmart_c` (370), `vxml_c` (282), `vcss_c` (241), `vnmgraph_c` (232).

## 2. Compiled Resource Headers & KV3 v5 Decoding (`pak01_dir.vpk`)

All `.vdata_c` resources were scanned exhaustively; large extensions were evenly sampled at `--sample-size 200`. Every sampled resource passed Source 2 v12 header validation (`hdr_ver == 12`, `file_size == actual_size`).

| Extension | Available | Sampled | Header OK / Fail | `DATA` Formats | `RED2` Formats | KV3 v5 Pass | KV3 v5 Fail | Skipped Comp | Compression Methods |
| :--- | ---: | ---: | :---: | :--- | :--- | ---: | ---: | ---: | :--- |
| `vdata_c` | 16 | 16 | 16 / 0 | `KV3_V5`: 16 | `KV3_V5`: 16 | 11 | 21 | 0 | `lz4(1)`: 28, `raw(0)`: 4 |
| `vfx_c` | 0 | 0 | — | — | — | — | — | — | — |
| `vmat_c` | 23,431 | 200 | 200 / 0 | `KV3_V5`: 115, `KV3_V4`: 85 | `KV3_V5`: 115, `KV3_V4`: 85 | 166 | 64 | 0 | `lz4(1)`: 230 |
| `vmdl_c` | 14,007 | 200 | 200 / 0 | `KV3_V4`: 151, `KV3_V5`: 49 | `KV3_V4`: 151, `KV3_V5`: 49 | 63 | 35 | 0 | `lz4(1)`: 98 |
| `vpcf_c` | 2,622 | 200 | 200 / 0 | `KV3_V3`: 108, `KV3_V4`: 63, `KV3_V5`: 29 | `KV3_V3`: 108, `KV3_V4`: 63, `KV3_V5`: 29 | 57 | 1 | 0 | `lz4(1)`: 58 |

**Totals**: `616 / 616` resource headers valid (`0` size mismatches), `418` KV3 v5 blocks examined (`lz4(1)`: 414, `raw(0)`: 4, `zstd(2)`: 0, `z3(4)`: 0), `297` passed baseline `dump_weapons_vdata.parse_kv3_v5`, `121` failed.

### Real-World Edge Cases Discovered

1. **Buffer 2 `align-8` bug when `c2_b8 == 0` (105 / 121 failures = 100% of `unpack_from` errors)**:
   - `vdata_c`: **19 / 19**, `vmat_c`: **55 / 55**, `vmdl_c`: **30 / 30**, `vpcf_c`: **1 / 1**.
   - In `tools/dump_weapons_vdata.py`, `parse_kv3_v5` aligns `p2` to 8 bytes unconditionally (`p2 = (p2 + 7) & ~7`) before `buf2_b8`, even when `c2_b8 == 0`. On files where `(c_obj * 4 + c2_b4 * 4) % 8 == 4` and `c2_b8 == 0` (e.g., `scripts/navlinks.vdata_c`, `scripts/light_style_event_types.vdata_c`), this overshoots `types_buf` by 4 bytes and hits EOF instead of the `0xFFEEDD00` trailer.
   - Fix: only align `p2` before `buf2_b2`/`buf2_b4`/`buf2_b8` when the corresponding element count is non-zero.
2. **Unsupported KV3 v5 node type `26` (15 / 121 failures)**:
   - `vdata_c`: **2** (both in `RED2`, e.g., `scripts/weapons.vdata_c`, `scripts/precipitation.vdata_c`), `vmat_c`: **8**, `vmdl_c`: **5**.
   - Adding node type `26` support to the KV3 v5 cursor will resolve these remaining `RED2` / asset decodes.
3. **One `vmat_c` trailer mismatch (`Invalid KV3 v5 trailer: 0x62`)**:
   - Observed in 1 of 230 sampled `vmat_c` KV3 v5 blocks (likely a trailing layout/node flag nuance).

## 3. Exhaustive Shader VPK / VCS3 / `z3` Check

Every `.vcs` file in both shipping shader archives was validated against the header contract in [`game/materialsystem2/vcs3_loader.hpp`](../game/materialsystem2/vcs3_loader.hpp) (`header_version == 0x0c` / 12, `vcs_version == 0x48` / 72):

| Shader Archive | `.vcs` Scanned | VCS3 `v12/0x48` | Verified Static Combo Mode | `Z3Dict6` (`0xe60c546c`) | `Z3Dict7` (`0xc832b0cc`) | `Z3D1`/`Z3D2` |
| :--- | ---: | ---: | :--- | ---: | ---: | ---: |
| `shaders_pc_dir.vpk` | 341 / 341 | 341 (100%) | `ZstdDict0(3)`: **15,393** | 0 | 0 | 0 |
| `shaders_vulkan_dir.vpk` | 382 / 382 | 382 (100%) | `ZstdDict1(5)`: **22,349** | 0 | 0 | 0 |

### Key Finding on `z3 v0.9.0` Presence

- **VCS3 container contract confirmed 100%**: all **723 / 723** shipping `.vcs` shader files match `header_version = 12`, `vcs_version = 72 (0x48)`.
- **No shipping `z3` payloads found in CS2 Build `27459479` (`1.42.0.2`)**:
  - **0** KV3 v5 blocks across the scanned `pak01_dir.vpk` resources use `comp_method == 4` (`z3`).
  - **0** static combo headers across all `723` `.vcs` files match `Z3Dict6` (`-6`, `0xe60c546c`) or `Z3Dict7` (`-7`, `0xc832b0cc`). Shipping PC shaders use `ZstdDict0(3)` and Vulkan shaders use `ZstdDict1(5)`.
  - The `z3 v0.9.0` decoder and embedded `Z3D2` dictionaries in `tier0.dll` / `materialsystem2.dll` are compiled in and ready, so [`game/tier0/z3_codec.hpp`](../game/tier0/z3_codec.hpp) and [`game/materialsystem2/vcs3_loader.hpp`](../game/materialsystem2/vcs3_loader.hpp) remain verified via binary provenance and synthetic round-trip tests until Valve ships `z3`-compressed assets.

## 4. Reproducing

```powershell
python tools/validate_vpk_assets.py --sample-size 200
```

Optionally pass `--game-dir <STEAM_CS2_GAME_DIR>` (or set `STEAM_CS2_GAME_DIR`), `--shader-sample <N>`, or `--json-out temp/vpk_validation.json`.
