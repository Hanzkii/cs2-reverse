# KeyValues3 Binary `z3` Integration (`tier0.dll`, Build `27459479`)

Static analysis of `/2026-12-16_27459479/tier0.dll` via `ghidra-mcp`. Zero guesses; all VAs, GUIDs, header offsets, flags, and thresholds are directly observed from disassembly and decompilation.

---

## 1. Binary Magic, Version & Header Requirement

`tier0.dll` writes **KV3 binary v5** (`0x4b563305`) in `FUN_1800c7cf0`:

- **Magic / version dword**: `0x4b563305` (LE bytes `05 33 56 4b`, `"KV3\x05"`), followed by 16-byte format GUID and 100-byte (`0x64`) header (`0x78` = 120 bytes minimum total size in `LooksLikeKV3BinaryData` @ `0x1800be730` and `IsKV3Data` @ `0x180125370`).
- **v5 gate for `z3` on read** (`0x1800c2b94`–`0x1800c2ba8`):
  - If compression flag bit `0x4` is set and format version `< 5`, the reader aborts with the string at `0x180427620`:
    `"z3 compression on a KV3 binary older than v5"`.

---

## 2. KV3 Binary Compression Method Flag & Header Fields

The first `uint32` of the 100-byte KV3 binary header holds compression method flags (low byte tested in the reader at `0x1800c2aa0`–`0x1800c2c45`):

| Flag bit (`header[0x00]`) | Algorithm | Writer Function | Reader Function | `header[0x04]` (`uint16`) | `header[0x06]` (`uint16`) | Min KV3 Version |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `0x00` (none) | Uncompressed | *(default)* | `FUN_1800c2910` | `0` | `0` | Any |
| `0x01` | LZ4 | `FUN_1800c92d0` | `FUN_1800c23a0` | `0` (`dict_id`) | `0x4000` (16384 B) | Any |
| `0x02` | ZSTD | `FUN_1800c98c0` | `FUN_1800c2510` | `0` (`dict_id`) | `0` | Any |
| `0x04` | **z3** | `FUN_1800ca200` | `FUN_1800c26f0` | `0` (`dict_id`) | `0` | **v5 (`>= 5`)** |

**Shared writer header offsets written on success** (verified identically across `FUN_1800c92d0`, `FUN_1800c98c0`, and `FUN_1800ca200`):

- `+0x00` (`uint32`): `|= 0x4` for `z3` (`0x1` LZ4, `0x2` ZSTD)
- `+0x04` (`uint16`): `0` (dictionary ID)
- `+0x06` (`uint16`): `0` for `z3`/ZSTD (`0x4000` for LZ4)
- `+0x1c` (`uint32`): compressed buffer size (`param_3->TellMaxPut()`)
- `+0x30` (`uint32`): `header[+0x1c] - uncompressed_block1_size` (size delta)
- `+0x34` (`uint32`): uncompressed block 1 size (input to frame 1)
- `+0x38` (`uint32`): compressed block 1 size (`z3` frame 1 output)
- `+0x3c` (`uint32`): adjusted total offset (`+= header[+0x30]`)
- `+0x40` (`uint32`): compressed block 2 size (`z3` frame 2 output)

**Reader dispatch** (`0x1800c2b94`–`0x1800c2bf5`):
1. Decompresses frame 1 using `header[+0x38]` compressed bytes and `header[+0x34]` uncompressed bytes via `FUN_1800c26f0`.
2. Decompresses frame 2 using `header[+0x40]` compressed bytes and `header[+0x3c]` uncompressed bytes via `FUN_1800c26f0`.
3. Note: `FUN_1800c26f0` uses a thread-local `z3` decompression context (`TLS + 0x1f0`) initialized via `FUN_18022c600` (`z3_create_dctx`) or reset via `FUN_18022c6f0` + `FUN_18022c730(..., 1000/0x3e9/0x3ea, 0)` + `FUN_18022c720`, and calls `FUN_18022c8c0` (`z3_decompress_dctx`). No external dictionary is referenced (`dict_id == 0`).

---

## 3. Encoding GUIDs & Selection Logic (`FUN_1800c7cf0`)

`FUN_1800c7cf0` dispatches the compression encoder by comparing the 16-byte encoding GUID:

| Name | Raw Bytes (16 B) | LE UUID | Notes |
| :--- | :--- | :--- | :--- |
| Auto / Default | `e609b16e856b8345a312703a6e04068c` | `6eb109e6-6b85-4583-a312-703a6e04068c` | `< 0x80001` (512 KiB) -> LZ4; else -> ZSTD |
| LZ4 | `8a344768a1635c4fa19753806fd9b119` | `6847348a-63a1-4f5c-a197-53806fd9b119` | Calls `FUN_1800c92d0` |
| ZSTD | `000a626ff0fe0543a35f042346b1db29` | `6f620a00-fef0-4305-a35f-042346b1db29` | Calls `FUN_1800c98c0` |
| **z3** | `83b24e326bc6be478f88b0d13caad190` | `324eb283-c66b-47be-8f88-b0d13caad190` | Calls `FUN_1800ca200` (with fallback below) |

**`z3` fallback to ZSTD in writer** (`FUN_1800c7cf0`):
- Calls `FUN_18022c560()` (tail-jumps to `FUN_18022b7e0`, CPU ISA capability check).
- Returns `2` when required x86-64 ISA features (including AVX2/BMI/OSXSAVE/XCR0 checks via `cpuid` and `xinuse`) are present; otherwise `1` or `-1`.
- If `cpu_level != 2 || total_uncompressed_size < 0x1800` (**6,144 bytes / 6 KiB**), `FUN_1800c7cf0` overrides the encoding GUID to **ZSTD**.

---

## 4. `CCompressZ3::CompressFrame` & `FUN_1800ca200` Thresholds

String anchor: `0x180427b40` — `"CCompressZ3::CompressFrame(), C:\\buildworker\\csgo_rel_win64\\build\\src\\tier0\\keyvalues3_binarywriter.cpp:1203"`.

- **Standalone method**: `FUN_1800c7a60` (body `0x1800c7a60`–`0x1800c7ce5`).
- **Writer entry**: `FUN_1800ca200` (body `0x1800ca200`–`0x1800ca7d2`; inlines frame 1 compression and calls `FUN_1800c7a60` for frame 2 at `0x1800ca60e` and optional frame 3 auxiliary blocks at `0x1800ca68f`).
- **Thread-pool job callback**: `FUN_1800ca840` (vtable/functor `PTR_FUN_180427c70`).

### Exact Observed Thresholds & Parameters

| Condition | Parameter / Action | Value |
| :--- | :--- | :--- |
| `total_uncompressed_size < 0x1800` (6 KiB) | Writer selector (`FUN_1800c7cf0`) | Falls back from `z3` GUID to **ZSTD** |
| `buf1_size + buf2_size < 0x100` (256 B) | `FUN_1800ca200` early exit | Returns `false` (uncompressed) |
| CCtx initialization | `FUN_18022c320(cctx, 0xcb, 1)` | Param `203` = `1` |
| `src_size <= 0x800000` (8 MiB) | `FUN_18022c320(cctx, 100, 6)` / `(0x65, 0)` | Param `100` (level) = `6`, param `101` = `0` |
| `src_size > 0x800000` (8 MiB) | `FUN_18022c320(cctx, 100, 8)` / `(0x65, 400)` / `(0xc9, 0)` | Param `100` = `8`, param `101` = `400`, param `201` = `0` |
| `0x100000 < src_size <= 0x800000` | `FUN_18022c320(cctx, 0xc9, 0x400)` | Param `201` = `1024` |
| `src_size <= 0x100000` (1 MiB) | Single-threaded compress | `FUN_18022c400(cctx, dst, bound, src, src_size)` |
| `src_size > 0x100000` (1 MiB) | Multi-threaded compress (4 workers) | `FUN_18022c5f0(cctx, src, src_size, 4)` + `g_pThreadPool->vtable[0x98/8]` (priority `2`), wait/free via `FUN_18022cd00` |
| Minimum savings check | `(total_in - total_out) >= (total_in / 20)` | **>= 5% savings** required; else returns `false` |

---

## 5. Key Function Map (`/2026-12-16_27459479/tier0.dll`)

| Address (VA) | Role |
| :--- | :--- |
| `0x1800be730` | `LooksLikeKV3BinaryData` (checks `0x4b563301`–`0x4b563305`, `0x03564b56`) |
| `0x1800c23a0` | KV3 binary LZ4 frame decompressor |
| `0x1800c2510` | KV3 binary ZSTD frame decompressor |
| `0x1800c26f0` | KV3 binary `z3` frame decompressor (uses TLS dctx at `+0x1f0`) |
| `0x1800c2b94` | KV3 binary reader `header[0x00] & 0x4` (`z3`) dispatch + v5 version check |
| `0x1800c7a60` | `CCompressZ3::CompressFrame` |
| `0x1800c7cf0` | KV3 binary v5 writer + encoding GUID dispatch |
| `0x1800c92d0` | KV3 binary LZ4 compressor |
| `0x1800c98c0` | KV3 binary ZSTD compressor |
| `0x1800ca200` | KV3 binary `z3` compressor |
| `0x1800ca840` | `CCompressZ3::CompressFrame` thread-pool job callback (`PTR_FUN_180427c70`) |
| `0x180125370` | `IsKV3Data` |
| `0x18018df10` | Export `V_z3_decompress` |
| `0x18018dfb0` | Export `V_z3_get_frame_content_size` |
| `0x18018e190` | Export `V_z3_get_dict_id_from_frame` |
| `0x18022b7e0` | `z3` CPU ISA level detector (returns `2` for AVX2-class target, else `1`/`-1`) |
| `0x18022c320` | Internal `z3_cctx_set_parameter` |
| `0x18022c370` | Internal `z3_cjob_finish` (invoked by worker 0 in `FUN_1800ca840`) |
| `0x18022c400` | Internal `z3_compress2` / single-thread frame compress |
| `0x18022c420` | Internal `z3_compress_bound` |
| `0x18022c560` | Thunk to `FUN_18022b7e0` (`z3_cpu_level`) |
| `0x18022c570` | Internal `z3_create_cctx` (returns `0` if `cpu_level < 2`) |
| `0x18022c5f0` | Internal `z3_create_cjob` (multi-threaded compression job) |
| `0x18022cd00` | Internal `z3_free_cjob` |
| `0x18022cce0` | Internal `z3_free_cctx` |
| `0x18022d020` | Internal `z3_is_error` |
