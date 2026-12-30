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

## Decompilation Findings

All addresses below are exact virtual addresses observed directly in Ghidra for `/2026-12-16_27459479/tier0.dll` and `/2026-12-16_27459479/materialsystem2.dll` (image base `0x180000000`).

### 1. `tier0.dll` — Exported `z3` API Thunks & Core Functions

| Export | Thunk VA | Target VA | Observed Behavior |
| :--- | :--- | :--- | :--- |
| `V_z3_version_number` | `0x18018de90` | `0x18022d0a0` | Returns `900` (`0x384`). |
| `V_z3_version_string` | `0x18018dea0` | `0x18022d0b0` | Returns `"0.9.0"`. |
| `V_z3_get_frame_content_size` | `0x18018dfb0` | `0x18022cfb0` | Validates frame header byte 0 and decodes LEB128 uncompressed content size (`uint64_t`). Returns `0xfffffffffffffffe` (`-2`) on invalid header, EOF, or overflow. |
| `V_z3_get_dict_id` | `0x18018e180` | `0x18022cd30` | Invokes dictionary parser `FUN_18022b980` and returns the parsed 32-bit `dict_id` (or `0` on parse failure). |
| `V_z3_get_dict_id_from_frame` | `0x18018e190` | `0x18022ce00` | Validates frame header byte 0 (`has_dict_id` flag), skips LEB128 content size (and a second LEB128 varint if `content_size > 0x100000`), and reads a 4-byte LE `uint32_t` dict ID. Returns `0` on mismatch, EOF, or overflow. |

### 2. `tier0.dll` — `z3` Frame Header Layout

Observed directly in `V_z3_get_frame_content_size` (`0x18022cfb0`) and `V_z3_get_dict_id_from_frame` (`0x18022ce00`):

- **Byte 0 (header/flags byte):**
  - Low nibble `(b0 & 0x0f) == 7` (required frame magic/version nibble).
  - Flag bit `0x10` (`has_dict_id`): when set, `V_z3_get_frame_content_size` also enforces `b0 < 0x40` (bits 6–7 must be `0`), and `V_z3_get_dict_id_from_frame` proceeds to parse the dict ID field.
- **Uncompressed Content Size:** Unsigned LEB128 varint starting at offset `1` (up to 64 bits; overflow rejected if `shift > 0x3e && byte > 1`).
- **Optional Second Varint (when `has_dict_id` is set):** If decoded `content_size > 0x100000` (1 MiB), a second unsigned LEB128 varint is skipped before the dict ID.
- **Optional Dictionary ID (when `has_dict_id` is set):** 4-byte little-endian `uint32_t`.

### 3. `tier0.dll` — `Z3D1` / `Z3D2` Dictionary Container Format

Observed in writer `FUN_1802dc140` (`0x1802dc140`) and parser `FUN_18022b980` (`0x18022b980`):

- **Magic (4 bytes LE):**
  - `0x3144335a` (`"Z3D1"`): `dict_id == 0`, 4-byte header (no ID field).
  - `0x3244335a` (`"Z3D2"`): `dict_id != 0`, 8-byte header (`magic` + non-zero 4-byte LE `uint32_t dict_id`).
- **Codebook / Table Section:** `0x11` (17) sequential entries of `0x101` (257) bytes each (`4,369` bytes total):
  - `uint8_t enabled` (normalized to `0` or `1` via `byte != 0`).
  - `uint8_t data[0x100]` (256 bytes).
- **Content / History Buffer:**
  - `uint32_t content_len` (at offset `hdr_len + 0x1111`; parser enforces `(size - hdr_len) - 0x1115 == content_len` and `(content_len & 3) == 0`).
  - `uint8_t content[content_len]`.

### 4. `tier0.dll` — `CCompressZ3::CompressFrame` Dispatch

In two call sites referencing the `CCompressZ3::CompressFrame(), ...\src\tier0\keyvalues3_binarywriter.cpp:1203` string (`0x180427b40`):

- **Single-threaded / fallback path (`0x1800c7b58`–`0x1800c7b77`):** Calls `V_z3_compress2` (`0x18022c400`).
- **Parallel job paths (`0x1800c7b7c`–`0x1800c7c1f`, `0x1800ca3f7`–`0x1800ca499`):**
  - Calls `V_z3_cctx_set_parameter` (`0x18022c320`) prior to job creation at `0x1800ca3f7`.
  - Calls `V_z3_create_cjob` (`0x18022c5f0`) with worker count argument `R9D = 4`.
  - Submits the job lambda through the thread pool (`[0x1804b1410]` vtable `+0x98`) tagged with the `keyvalues3_binarywriter.cpp:1203` string.
  - Frees the job handle via `V_z3_free_cjob` (`0x18022cd00`) and validates the return value with `V_z3_is_error` (`0x18022d020`).

### 5. `materialsystem2.dll` — `VCS3` Shader Loader & `CVfxStaticComboData::Decompress`

- **`CVfx::ParseResourceFileHeader` (`0x1800b7510`, assert string @ `0x1800fd890`):**
  - Checks `*(int16_t *)(hdr + 4) == 0x0c` (12; else logs `"\nVCS file format is invalid for %s\n"` @ `0x1800fd838`) and `*(uint16_t *)(hdr + 6) == 0x48` (72; else logs `"\nVCS file version is %d instead of %d for %s\n"` @ `0x1800fd860`).
  - Locates the `0x41544144` (`"DATA"`) block via `FUN_180084fe0` (`0x180084fe0`), which walks `block_count` (`hdr + 0x0c`) 12-byte entries (`fourcc`, `rel_offset` relative to the `rel_offset` field itself, `block_size`) starting at `(hdr + 8) + *(int32_t *)(hdr + 8)`.
  - Optionally writes `*(uint32_t *)hdr` (`file_size`) to `param_6`, seeks the input `CUtlBuffer` to `(block_ptr - hdr)`, and reads `block_size` bytes into the output `CUtlBuffer`.
  - On missing `DATA` block, logs `"VCS3 %s Load Failure: Could not find DATA block\n"` (`0x1800fd8b0`).
- **`CVfx::CreateFromVcs` (`0x1800a7880`–`0x1800a9114`):**
  - Calls `CVfx::ParseResourceFileHeader` (`0x1800b7510`) at `0x1800a8441` (`TEST AL, AL` at `0x1800a8446`) to extract the `VCS3` `DATA` block.
  - Logs `"CVfx::CreateFromVcs(8308): VCS3 %s Load Failure: %s\n"` (`0x1800fd9a8`, call site `0x1800a8c7f`), `"CVfx::CreateFromVcs(8321): VCS3 %s Load Failure: %s\n"` (`0x1800fd9e0`, call site `0x1800a8e7f`), and `"CVfx::CreateFromVcs(8350): VCS %s Unserialize hit EOF\n"` (`0x1800fda18`, call site `0x1800a8d8d`).
- **`CVfxStaticComboData::Decompress` (`0x1800aaaf0`, assert string @ `0x1800fbf20`):**
  - Reads three 32-bit integers via `FUN_18009e820` (`0x18009e820`, `CUtlBuffer::GetInt32` supporting LE/byte-swapped binary and text modes): `negated_mode`, `uncompressed_size`, `compressed_size`.
  - Dispatches on negated 32-bit compression mode (`mode = -header_int32`):
    - `1`: Uncompressed raw copy
    - `2`: `V_ZSTD_decompress`
    - `3`, `5`: `V_ZSTD_decompress_usingDDict` (two embedded `0x10000`-byte ZSTD dicts at `0x1800ff030` and `0x18010f040`)
    - `4`: `V_LZ4_decompress_safe`
    - **`6`, `7` (new `z3` modes):** Uses two lazily initialized embedded `Z3D2` dictionaries via `V_z3_create_ddict` and `V_z3_get_dict_id`:
      - Mode `6`: `.rdata` @ `0x18011f050`, size `0xff61` (`65,377` B), magic `"Z3D2"`, `dict_id = 0xe60c546c` (`3859567724`).
      - Mode `7`: `.rdata` @ `0x18012efc0`, size `0xff55` (`65,365` B), magic `"Z3D2"`, `dict_id = 0xc832b0cc` (`3358765260`).
  - Before decompressing, verifies **both** `V_z3_get_frame_content_size(src, src_size) == expected_size` and `V_z3_get_dict_id_from_frame(src, src_size) == expected_dict_id` (logs `"Error decompressing static combo data (meta)\n"` @ `0x1800fbf40` on mismatch).
  - Reserves output buffer capacity, fetches the thread-local decompression context via `V_z3_get_thread_dctx()`, and invokes `V_z3_decompress_using_ddict(dctx, dst, expected_size, src, src_size, ddict)`.
  - Verifies the returned byte count equals `expected_size` (logs `"Error decompressing static combo data (%i)\n"` @ `0x1800fbf70` on failure).

## Frame/Block Decoder & `z3text`/`z3const` Specification (`tier0.dll`)

### CPU-Level Dispatch
- `V_z3_decompress_dctx` (`0x18018e000` &rarr; `0x18022c8c0`): tail-calls `(*(vtable + 0x18))(dctx, dst, dst_cap, src, src_size, ddict)`.
- `V_z3_decompress_using_ddict` (`0x18018e210` &rarr; `0x18022ca30`): validates `*(ddict) == *(dctx)` (matching CPU level), then tail-calls `(*(vtable + 0x18))`.
- `FUN_18022b7e0` caches CPU level at `0x1804b0304`:
  - **Level 1 (SSE/SSSE3/SSE4.2)** vtable `0x1803f9300`: `FUN_18022d230` &rarr; frame parser `FUN_18027d0d0`, frame decoder `FUN_18027b0b0`, block decoder `FUN_180276f70`, checksum `FUN_180276f30`.
  - **Level 2 (AVX2/BMI1/BMI2/FMA/LZCNT)** vtable `0x180402540`: `FUN_1802813d0` &rarr; frame parser `FUN_1802cd750`, frame decoder `FUN_1802caf50`, block decoder `FUN_1802c6b20`.

### Frame Header (`FUN_18027d0d0`) & Initialization (`FUN_1802763b0`)
- `b0` descriptor:
  - `b0 & 0x0F == 7` (magic/version nibble)
  - `b0 & 0x10`: `has_dict_id` (requires `b0 < 0x40`)
  - `b0 & 0x20`: `has_checksum` (**XXH3-64**, trailing 4-byte LE low 32-bit digest; mismatch &rarr; `-12`)
  - `b0 >> 6`: preset dictionary index (`0..3`) when `has_dict_id == 0` (4 lazy slots at `0x1804c1590`)
- `content_size`: unsigned LEB128 varint (max 10 bytes)
- Optional varint when `content_size > 0x100000` (1 MiB), must be `>= 0x10`
- Optional 4-byte LE `dict_id` when `(b0 & 0x10) != 0`
- Initial repeat-offset array (`0x1803f92f0`): **`[1, 4, 8, 16]`** (`uint32_t[4]`)

### Block Header & Modes (`FUN_180276f70`)
- `b & 0x80`: `is_last_block` (`0` = reads LEB128 `block_uncompressed_size`; `1` = uses remaining content size). Max block size: `0x40000` (256 KiB).
- `b & 0x40`:
  - `0` (**Raw**): `b & 0x3F` must be `0`; copies verbatim.
  - `1` (**Compressed**): bit 5 = flag, bits `2..4` = 3-bit index into 8-entry config table (`0x1803f86e0`), followed by LEB128 `compressed_size` and LEB128 `num_sequences`.
- Command byte unpacking (`FUN_18027b410`):
  - `ll_code = (c / 12) & 3` (`0..2` inline literal length, `3` = pop extra litlen)
  - `ml_code = c % 12` (`0..10` &rarr; `matchlen = ml_code + 3`, `11` = pop extra matchlen)

### Entropy Decoding Pipeline (`FUN_180275240` & Helpers, `tier0.dll`)

Directly verified from Ghidra decompilation/disassembly in `/2026-12-16_27459479/tier0.dll`:

- **2-bit Per-Table Entropy Mode (`FUN_180275240` @ `0x180275240`):**
  - `0` (**Encoded**): reads a 1-bit selector to choose between:
    - `selector == 0` &rarr; `FUN_18027d7d0` (`0x18027d7d0`): canonical meta-Huffman run-length code-length decoder. Reads 8-bit `max_symbol` (`< alphabet_size`), 18 (`0x12`) 3-bit meta code lengths, builds a 7-bit (128-entry) lookup table via the 11-bit bit-reversal table (`0x1803f9400`) where symbols `0..15` are literal lengths, `16` is a zero-run of `3..10` (`base=3, extra=3`), and `17` is a zero-run of `11..138` (`base=11, extra=7`).
    - `selector == 1` &rarr; `FUN_18027d310` (`0x18027d310`): compact bitmap code-length decoder. For `alphabet_size == 256`, reads 4-bit `min_len`, 3-bit `delta_bits` (`< 5`), 32-bit `group_mask`, per-group 8-bit sub-masks, and `nnz * delta_bits` deltas (scattered via `PSHUFB` masks at `0x1803fa400`). For `alphabet_size != 256`, reads 8-bit `max_symbol`, 4-bit `min_len`, 3-bit `delta_bits` (`< 5`), `(max_symbol + 1)`-bit present mask, and `nnz * delta_bits` deltas.
    - Both paths validate the length vector via `FUN_18027ad60` (`0x18027ad60`): at least 2 non-zero symbols, max code length `<= 11`, and exact Kraft sum `sum(1 << (11 - len)) == 0x800` (`2048`).
    - Dispatches table construction by alphabet size: `<= 64` &rarr; `0x18022daf0`, `<= 128` &rarr; `0x18022dd60`, `> 128` &rarr; `0x18022e180`.
  - `1` (**RLE**): reads `ceil(log2(alphabet_size))` bits for a single symbol stored in `[RBX + 0x400b + table_idx]`.
  - `2` (**Repeat**): reuses previous/dictionary table when bit is set in `[RBX + 0x4009]` and valid bit is set in `[RBX + 0x4008]`.
  - `3` (**Flat**): requires `alphabet_size == 256`; builds an 11-bit (2048-entry) uniform 8-bit Huffman lookup table from `0x1803f9400` (`(bitrev11[i] & 0xfff8) << 5 | 8`, repeated 8x across `[0..2048)`).
- **11-bit Lookup Table Entry Layout (`uint16_t[2048]`, `0x1000` B per table):** low byte `entry & 0xff` = `codelen` (`1..11`), high byte `entry >> 8` = `symbol` (`0..255`).
- **`0x1803f9400` Identification:** Verified to be a standard **11-bit bit-reversal table** (`uint16_t kBitRev11[2048]`, first 8 entries: `0x0000, 0x0400, 0x0200, 0x0600, 0x0100, 0x0500, 0x0300, 0x0700`).

### Compressed Block Reconstruction Glue (`FUN_180276f70`, `tier0.dll`)

- **Runtime Lookup Table Initializer (`FUN_18027b770` @ `0x18027b770`):** populates the `.bss` tables verified in our clean-room `BuildZ3CodecTables()`:
  - Command table (`0x1804c15d0`, 256 entries / `0x1804c1dd0`, 256 bytes): `off_code = min(c / 48, 4)`, `ll_code = (c / 12) & 3` (`3` = extra), `ml_code = c % 12` (`11` = extra, else `ml_code + 3`).
  - Offset base/extra (`0x1804c1ed0` / `0x1804c2330`, 64 entries, `max_off_sym` @ `0x1804c2f00`).
  - Shifted sub-offset tables for `offset_mode` `0..4` (`0x1804c23c0` / `0x1804c28c0`, stride `0x100` / `0x40`).
  - Wide offset mode `5` tables (`0x1804c2a00` / `0x1804c2e00`, 256 entries).
  - Length base/extra (`0x1804c1fd0`, `ll_base = base + 3` @ `0x1804c20f0`, `ml_base = base + 14` @ `0x1804c2210`, extra bits @ `0x1804c2370`, 72 entries, `max_len_sym` @ `0x1804c2f04`).
- **Block Header Flags (`FUN_180276f70`):** bit 7 `is_last`, bit 6 `is_compressed`, bit 5 `has_substream_length_prefixes`, bits 2..4 `config_index` into `0x1803f86e0` (8 entries: `{0,0}, {2,1}, {2,0}, {3,0}, {4,0}, {5,0}, {3,1}, {4,1}`), bit 1 `mod4_literals`, bit 0 `delta_literals` (literals added mod 256 to `dst[dst_pos - rep0]`).
- **Sub-Stream Cursor Advance (`FUN_180274fe0` @ `0x180274fe0`):** advances `src_ptr` by `last_consumed`, resets `last_consumed = 0`, computes `remaining = src_end - src_ptr`, and when block header flag `0x20` (`extra_flag`) is set, reads an unsigned LEB128 sub-stream byte length bounded by `remaining`.
- **Reverse Table Lookup Expander (`FUN_18027b6f0` @ `0x18027b6f0`):** expands decoded byte symbols in-place into `uint32_t` (`param_3 == 2`) or `uint16_t` (`param_3 != 2`) entries using lookup table `0x1803f86f0` (stride `0x400` per mode above `2`; unpacks 2-bit symbols `{s0, s1, s2, s3}`).
- **Multi-Stream Extra-Bits Decoders (`FUN_180242740` @ `0x180242740`, `FUN_1802476f0` @ `0x1802476f0`, `FUN_180248d50` @ `0x180248d50`):** `K` streams (`1..8`) split via `FUN_18027cd80`, striped round-robin (`i % K`), computing `base[sym] + read_lsb_bits(stream[i % K], extra[sym])` with zero-padded byte-aligned termination checks.
- **C Sequence Execution Fallbacks (`FUN_18022ec10` @ `0x18022ec10`, `FUN_18022e7e0` @ `0x18022e7e0`):** non-delta and delta-literal loops implementing the 4-entry repeat-offset LRU cache (`off_code` `0..3` promotes `rep[off_code]` to `rep[0]`; `4` pops an extra offset and shifts `[rep0..rep2]` into `[rep1..rep3]`).
- **Execution Sequence:** `FUN_180276f70` decodes the command stream (`FUN_180275240`, alphabet `0x100`), offset symbols (`0x40` or `0x100` for mode `5`), extra literal-length (`0x48`) and match-length (`0x48`) symbols, extra offset/LL/ML bit streams (`FUN_18027cd80` + `FUN_180242740` / `FUN_180244df0`..`FUN_180243ff0`), expands commands via `FUN_18027b410`, decodes literals (`FUN_180275240`), and dispatches LZ sequence reconstruction to the 4 baseline `z3text` kernels (`0x1803e9d8e`, `0x1803e9fe9`, `0x1803ea380`, `0x1803ea669`) or C helpers (`0x18022fce0`, `0x18022f4d0`, `0x18022f8b0`, `0x18022ef40`, `0x18022ec10`, `0x18022e7e0`).

### New PE Sections
- **`z3text`** (`0x1803e5000 - 0x1803eabff`, `0x5c00` B): 16 hand-written SIMD/BMI2 assembly kernels (8 multi-stream bitstream decoders + 4 AVX2 block decoders + 4 baseline SSE/SSSE3 block decoders) plus trailing stub at `0x1803eab50`.
- **`z3const`** (`0x180519000 - 0x18051c3ff`, `0x3400` B): `PSHUFB` permutation/compaction masks, 5-slot repeat-offset LRU rotation tables, and 4-byte lane right-shift insertion masks.

### Clean-Room Verification
- Implemented in [`../game/tier0/z3_codec.hpp`](../game/tier0/z3_codec.hpp): `Z3BitRev11`, `BuildZ3FlatHuffmanTable`, `ValidateZ3CodeLengths`, `BuildZ3HuffmanTable`, `DecodeZ3CodeLengthsBitmap`, `DecodeZ3CodeLengthsHuffman`, `AdvanceZ3SubStream`, `DecodeZ3HuffmanSymbol`, `DecodeZ3EntropyStream`, `ReconstructZ3Block`, `BuildZ3CodecTables` (`kZ3CodecTables`), `Z3DecoderState`, `DecodeZ3SubStreamEntropy`, `DecodeZ3ExtraBitsMultiStream`, `DecompressZ3CompressedBlock`, `DecompressZ3Frame`.
- Implemented in [`../game/materialsystem2/vcs3_loader.hpp`](../game/materialsystem2/vcs3_loader.hpp): `ParseVcs3ResourceHeader`, `FindVcs3BlockByFourCC`, `ParseVcs3DataBlock`, `ParseVcs3StaticComboHeader`, `ValidateVcs3Z3ComboMetadata`, `DecompressVcs3Z3StaticCombo`, `DecompressVcs3UncompressedCombo`, `DecompressVcs3Z3ComboCleanRoom`.
- Unit tests in [`../tests/test_z3_codec.cpp`](../tests/test_z3_codec.cpp) pass under MSVC x64 (`/nologo /O2 /std:c++20 /EHsc /W4 /WX`), including:
  - Full compressed block & frame round-trip (`DecompressZ3Frame` with `has_checksum=1`, `has_len_prefix=1`, `offset_mode=0`, extra LL/ML/offset, `Z3EntropyMode::Flat` literals, and checksum corruption rejection).
  - Delta-literal + repeat-offset RLE compressed block round-trip (`block_b0 = 0xE1`).
  - `VCS3` `Z3Dict6` clean-room wrapper (`DecompressVcs3Z3ComboCleanRoom`).
  - Both real embedded `Z3D2` dictionaries in `materialsystem2.dll` (`0x18011f050`, `65,377` B, `dict_id = 0xe60c546c`; `0x18012efc0`, `65,365` B, `dict_id = 0xc832b0cc`).
  - Note: No `.vcs` / `VCS3` shader files or CS2 VPK archives are present locally in this workspace or at the default Steam path, so end-to-end decompression of real compressed shader payloads could not be executed locally.

> See also: [`z3-kv3-integration-27459479.md`](./z3-kv3-integration-27459479.md) for KV3 v5 encoding GUID & threshold details.
