# Build 27459479 Discovery: `tier0.dll` `z3` Compression Codec & `materialsystem2.dll` `VCS3`

> **Update:** CS2 Build `27459479` (official release notes: **2026-12-16**, depot build `27459479`: **2026-12-17**)  
> **Baseline:** `2026-12-07_27215354` &rarr; **Target:** `2026-12-16_27459479`  
> **Verification:** Static PE section diff + Ghidra analysis (`/2026-12-16_27459479/tier0.dll`, `/2026-12-16_27459479/materialsystem2.dll`)

## Summary

Although Valve's public December 16, 2026 release notes only listed Singapore 2026 Major Champions stickers, Cache/Mirage/Inferno map fixes, 2027 Service Medals, and stability improvements, binary differential analysis revealed a major undocumented engine addition:

1. **`tier0.dll` (`+1,178,112 B` / `+1,150.50 KB`)** ships a new dictionary-capable, parallel compression codec named **`z3`** (`CCompressZ3`, magic string `Z3D2`), adding two new PE sections (`z3text`, `z3const`) and **46 `V_z3_*` C API exports**.
2. **`materialsystem2.dll` (`+131,072 B` / `+128.00 KB`)** adds support for a new compiled shader container format (**`VCS3`**) backed by `V_z3_*` dictionary decompression.

## PE Section Deltas

### `tier0.dll` (`3,979,416 B` &rarr; `5,157,528 B`, `+1,178,112 B`)
| Section | Old Virtual Size | New Virtual Size | Delta | Raw Size Delta |
| :--- | ---: | ---: | ---: | ---: |
| `.text` | `3,069,396` | `4,078,244` | `+1,008,848` | `+1,009,152` |
| `.rdata` | `677,872` | `790,094` | `+112,222` | `+112,640` |
| `.data` | `277,916` | `293,292` | `+15,376` | `+1,024` |
| `.pdata` | `129,696` | `147,636` | `+17,940` | `+17,920` |
| `.reloc` | `12,668` | `12,968` | `+300` | `+512` |
| **`z3text`** *(new)* | `0` | `23,363` | **`+23,363`** | `+23,552` |
| **`z3const`** *(new)* | `0` | `13,056` | **`+13,056`** | `+13,312` |

### `materialsystem2.dll` (`1,429,144 B` &rarr; `1,560,216 B`, `+131,072 B`)
| Section | Old Virtual Size | New Virtual Size | Delta | Raw Size Delta |
| :--- | ---: | ---: | ---: | ---: |
| `.rdata` | `329,346` | `460,236` | `+130,890` | `+130,560` |
| `.text` | `1,000,300` | `1,000,956` | `+656` | `+512` |
| `.data` | `192,668` | `192,716` | `+48` | `+0` |
| `.reloc` | `6,100` | `6,104` | `+4` | `+0` |

## Observed Architecture Strings (`tier0.dll`)

- `CCompressZ3::CompressFrame(), ...\src\tier0\keyvalues3_binarywriter.cpp:1203`
- AVX2 codec namespace: `z3::isa_avx2::codec` (`ChunkPrep`, `Dict`) and `z3::isa_avx2::parse` (`BinaryTree::State`, `FastFinder::State`, `SuffixTree`, `PrefixCache`)
- Entropy coding error strings referencing `FSE_*` and `HUF_*` (`FSE_normalizeCount`, `FSE_writeNCount`, `HUF_buildCTable`, `HUF_writeCTable`)
- Frame magic token: `Z3D2`
- Section markers: `@z3: section size`, `@z3const`
- Parallel job wrapper: `CParallelLambdaJob<CompressFrame@CCompressZ3>`

## New `V_z3_*` Exports in `tier0.dll` (46 total)

- **Context / Dictionary Lifecycle:** `V_z3_create_cctx`, `V_z3_free_cctx`, `V_z3_create_cdict`, `V_z3_free_cdict`, `V_z3_create_dctx`, `V_z3_free_dctx`, `V_z3_create_ddict`, `V_z3_free_ddict`, `V_z3_cctx_ref_cdict`, `V_z3_dctx_ref_ddict`, `V_z3_cctx_reset`, `V_z3_cctx_reset_session`, `V_z3_dctx_reset_session`, `V_z3_cctx_set_parameter`, `V_z3_cctx_set_pledged_src_size`, `V_z3_dctx_set_parameter`, `V_z3_get_thread_dctx`
- **Compression / Decompression:** `V_z3_compress`, `V_z3_compress2`, `V_z3_compress_bound`, `V_z3_compress_stream2`, `V_z3_compress_stream2_simple_args`, `V_z3_compress_using_cdict`, `V_z3_decompress`, `V_z3_decompress_dctx`, `V_z3_decompress_stream`, `V_z3_decompress_stream_simple_args`, `V_z3_decompress_using_ddict`
- **Parallel Jobs & Dictionary Training:** `V_z3_create_cjob`, `V_z3_free_cjob`, `V_z3_cjob_help`, `V_z3_cjob_wait`, `V_z3_train_dictionary`
- **Sizing / Metadata / Errors:** `V_z3_estimate_dctx_size`, `V_z3_estimate_ddict_size`, `V_z3_estimate_dstream_size`, `V_z3_estimate_dstream_size_from_frame`, `V_z3_get_dict_id`, `V_z3_get_dict_id_from_frame`, `V_z3_get_frame_content_size`, `V_z3_get_error_code`, `V_z3_get_error_name`, `V_z3_is_error`, `V_z3_cpu_level`, `V_z3_version_number`, `V_z3_version_string`

## `materialsystem2.dll` `VCS3` Integration

New imports from `tier0.dll`:
- `V_z3_get_frame_content_size`
- `V_z3_get_dict_id`
- `V_z3_get_dict_id_from_frame`
- `V_z3_create_ddict`
- `V_z3_decompress_using_ddict`
- `V_z3_get_thread_dctx`

New shader loader strings:
- `CVfx::CreateFromVcs(8308): VCS3 %s Load Failure: %s`
- `CVfx::CreateFromVcs(8321): VCS3 %s Load Failure: %s`
- `CVfx::CreateFromVcs(8350): VCS %s Unserialize hit EOF`

## Signature Scan Summary (`2026-12-16_27459479`)

Scanned 23,530 signatures in `0.388s` via `tools/scan_signatures.exe`:
- `UNCHANGED`: `19,539`
- `SHIFTED`: `1,582`
- `BROKEN`: `2,398` (top DLLs: `panoramauiclient.dll` 985, `steamaudio.dll` 566, `networksystem.dll` 342, `materialsystem2.dll` 147, `rendersystemvulkan.dll` 111, `resourcesystem.dll` 102, `worldrenderer.dll` 82, `rendersystemdx11.dll` 46)
- `AMBIGUOUS`: `11`
