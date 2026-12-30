#!/usr/bin/env python3
"""
Clean-room real-asset validation harness for Counter-Strike 2 VPK archives
(stdlib Python only, zero third-party dependencies, zero absolute local paths).

Reuses the read-only VPK v1/v2 reader, Source 2 v12 resource block parser,
LZ4 decompressor, and KV3 v5 decoder from `tools/dump_weapons_vdata.py` to
validate our reconstructed decoders (`VPK v1/v2`, `KV3 v5`, `LZ4`, `VCS3`,
and `z3 v0.9.0` frame header / dict ID checks) against shipping CS2 assets.
"""

from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import struct
import sys
from typing import Any

# Reuse clean-room readers/decoders from dump_weapons_vdata.py.
_TOOLS_DIR = Path(__file__).resolve().parent
if str(_TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(_TOOLS_DIR))

from dump_weapons_vdata import (  # noqa: E402
    KV3_COMP_LZ4,
    KV3_COMP_NONE,
    KV3_COMP_Z3,
    KV3_COMP_ZSTD,
    KV3_V5_HEADER_SIZE,
    KV3_V5_MAGIC,
    VpkArchive,
    find_cs2_game_dir,
    parse_kv3_v5,
    parse_steam_inf,
)

# Verified Source 2 / z3 / VCS3 constants (game/tier0/z3_codec.hpp &
# game/materialsystem2/vcs3_loader.hpp).
KV3_LEGACY_MAGIC = 0x03564B56  # "VKV\x03"
KV3_V1_MAGIC = 0x4B563301
KV3_V2_MAGIC = 0x4B563302
KV3_V3_MAGIC = 0x4B563303
KV3_V4_MAGIC = 0x4B563304
KV3_KNOWN_MAGICS = {
    KV3_LEGACY_MAGIC: "KV3_LEGACY",
    KV3_V1_MAGIC: "KV3_V1",
    KV3_V2_MAGIC: "KV3_V2",
    KV3_V3_MAGIC: "KV3_V3",
    KV3_V4_MAGIC: "KV3_V4",
    KV3_V5_MAGIC: "KV3_V5",
}

COMP_METHOD_NAMES = {
    KV3_COMP_NONE: "raw(0)",
    KV3_COMP_LZ4: "lz4(1)",
    KV3_COMP_ZSTD: "zstd(2)",
    3: "method3(3)",
    KV3_COMP_Z3: "z3(4)",
}

VCS3_HDR_FORMAT_VER = 0x000C  # 12
VCS3_CONTAINER_VER = 0x0048   # 72
VCS3_FOURCC_DATA = b"DATA"
VCS3_MODE_NAMES = {
    1: "Uncompressed(1)",
    2: "Zstd(2)",
    3: "ZstdDict0(3)",
    4: "Lz4(4)",
    5: "ZstdDict1(5)",
    6: "Z3Dict6(6)",
    7: "Z3Dict7(7)",
}
VCS3_Z3_DICT6_ID = 0xE60C546C
VCS3_Z3_DICT7_ID = 0xC832B0CC

Z3_FRAME_MAGIC_NIBBLE = 0x07
Z3_FRAME_FLAG_HAS_DICT_ID = 0x10
Z3_FRAME_FLAG_HAS_CHECKSUM = 0x20
Z3_FRAME_DICT_MAX_B0 = 0x40
Z3_SECOND_VARINT_THRESHOLD = 0x100000
Z3_DICT_MAGIC_Z3D1 = b"Z3D1"
Z3_DICT_MAGIC_Z3D2 = b"Z3D2"


def read_uleb128(data: bytes, offset: int) -> tuple[int, int] | None:
    """Decode unsigned LEB128 matching tier0.dll @ 0x18022cfb0 overflow rule."""
    result = 0
    shift = 0
    n = len(data)
    while offset < n:
        byte = data[offset]
        offset += 1
        if shift > 62 and byte > 1:
            return None
        result |= (byte & 0x7F) << shift
        if (byte & 0x80) == 0:
            return result, offset
        shift += 7
        if shift >= 64:
            return None
    return None


def parse_z3_frame_header(data: bytes) -> dict[str, Any] | None:
    """Parse a z3 v0.9.0 frame header matching game/tier0/z3_codec.hpp."""
    if not data:
        return None
    b0 = data[0]
    if (b0 & 0x0F) != Z3_FRAME_MAGIC_NIBBLE:
        return None
    has_dict_id = bool(b0 & Z3_FRAME_FLAG_HAS_DICT_ID)
    has_checksum = bool(b0 & Z3_FRAME_FLAG_HAS_CHECKSUM)
    if has_dict_id and b0 >= Z3_FRAME_DICT_MAX_B0:
        return None
    r = read_uleb128(data, 1)
    if r is None:
        return None
    content_size, offset = r
    extra_window_varint = 0
    dict_id = 0
    if has_dict_id:
        if content_size > Z3_SECOND_VARINT_THRESHOLD:
            r2 = read_uleb128(data, offset)
            if r2 is None:
                return None
            extra_window_varint, offset = r2
        if len(data) - offset < 4:
            return None
        dict_id = struct.unpack_from("<I", data, offset)[0]
        offset += 4
    return {
        "flags": f"0x{b0:02x}",
        "has_dict_id": has_dict_id,
        "has_checksum": has_checksum,
        "preset_dict_idx": 0 if has_dict_id else (b0 >> 6),
        "content_size": content_size,
        "extra_window_varint": extra_window_varint,
        "dict_id": f"0x{dict_id:08x}" if has_dict_id else None,
        "dict_id_int": dict_id if has_dict_id else 0,
        "header_size": offset,
    }


class FastVpkReader:
    """Thin cached-handle wrapper around dump_weapons_vdata.VpkArchive."""

    def __init__(self, dir_vpk: Path) -> None:
        self.dir_vpk = dir_vpk
        self.archive = VpkArchive(dir_vpk)
        raw_hdr = dir_vpk.read_bytes()
        self.sig, self.ver, self.tree_size = struct.unpack_from("<III", raw_hdr, 0)
        self.hdr_size = 28 if self.ver == 2 else 12
        self._dir_raw = raw_hdr
        self._handles: dict[int, Any] = {}

    def close(self) -> None:
        for fh in self._handles.values():
            fh.close()
        self._handles.clear()

    def __enter__(self) -> "FastVpkReader":
        return self

    def __exit__(self, *_: Any) -> None:
        self.close()

    def read_file(self, rel_path: str) -> bytes | None:
        entry = self.archive.entries.get(rel_path.lower())
        if entry is None:
            return None
        arch_idx, offset, length, preload = entry
        if length == 0:
            return preload
        if arch_idx == 0x7FFF:
            start = self.hdr_size + self.tree_size + offset
            return preload + self._dir_raw[start:start + length]
        fh = self._handles.get(arch_idx)
        if fh is None:
            chunk = self.archive.base_dir / f"{self.archive.prefix}_{arch_idx:03d}.vpk"
            fh = chunk.open("rb")
            self._handles[arch_idx] = fh
        fh.seek(offset)
        return preload + fh.read(length)

    def summarize(self) -> dict[str, Any]:
        ext_counts: Counter[str] = Counter()
        arch_indices: set[int] = set()
        inline_count = 0
        preload_count = 0
        for path, (arch_idx, _off, _length, preload) in self.archive.entries.items():
            ext = path.rsplit(".", 1)[-1] if "." in path else "<none>"
            ext_counts[ext] += 1
            if arch_idx == 0x7FFF:
                inline_count += 1
            else:
                arch_indices.add(arch_idx)
            if preload:
                preload_count += 1
        return {
            "archive": self.dir_vpk.name,
            "signature": f"0x{self.sig:08x}",
            "vpk_version": self.ver,
            "tree_size_bytes": self.tree_size,
            "total_entries": len(self.archive.entries),
            "inline_entries": inline_count,
            "preload_entries": preload_count,
            "chunk_count": len(arch_indices),
            "min_chunk": min(arch_indices) if arch_indices else None,
            "max_chunk": max(arch_indices) if arch_indices else None,
            "top_extensions": ext_counts.most_common(15),
            "extension_counts": dict(ext_counts),
        }


def parse_resource_blocks(res_bytes: bytes) -> tuple[dict[str, Any], dict[str, bytes]]:
    """Parse Source 2 v12 compiled resource header and return all blocks."""
    if len(res_bytes) < 16:
        raise ValueError("Resource truncated (< 16 bytes)")
    file_size, hdr_ver, res_ver, blk_off, blk_cnt = struct.unpack_from("<IHHII", res_bytes, 0)
    if hdr_ver != 12:
        raise ValueError(f"Unsupported resource hdr_ver={hdr_ver}")
    pos = 8 + blk_off
    blocks: dict[str, bytes] = {}
    block_list: list[str] = []
    if blk_cnt > 0 and (pos < 0 or pos + blk_cnt * 12 > len(res_bytes)):
        raise ValueError(f"Block table out of bounds (pos={pos}, count={blk_cnt}, len={len(res_bytes)})")
    for _ in range(blk_cnt):
        bid = res_bytes[pos:pos + 4].decode("ascii", errors="replace")
        rel_off, size = struct.unpack_from("<II", res_bytes, pos + 4)
        abs_off = pos + 4 + rel_off
        if size > 0 and (abs_off < 0 or abs_off + size > len(res_bytes)):
            raise ValueError(f"Block {bid} out of bounds (off={abs_off}, size={size}, len={len(res_bytes)})")
        blocks[bid] = res_bytes[abs_off:abs_off + size]
        block_list.append(bid)
        pos += 12
    info = {
        "file_size_field": file_size,
        "actual_size": len(res_bytes),
        "hdr_ver": hdr_ver,
        "res_ver": res_ver,
        "block_count": blk_cnt,
        "blocks": block_list,
    }
    return info, blocks


def _parse_kv3_v5_b2_align_probe(data: bytes) -> bool:
    """Return True if a KV3 v5 trailer check only failed due to unconditional align-8 when c2_b8 == 0."""
    if len(data) < KV3_V5_HEADER_SIZE:
        return False
    comp_method = struct.unpack_from("<I", data, 0x14)[0]
    if comp_method not in (KV3_COMP_NONE, KV3_COMP_LZ4):
        return False
    c_types = struct.unpack_from("<I", data, 0x28)[0]
    c_obj = struct.unpack_from("<H", data, 0x2C)[0]
    u1, sz_c1, u2, sz_c2 = struct.unpack_from("<IIII", data, 0x48)
    c2_b1, c2_b2, c2_b4, c2_b8 = struct.unpack_from("<IIII", data, 0x58)
    if c2_b8 != 0:
        return False
    p2 = c_obj * 4 + c2_b1
    if c2_b2 > 0:
        p2 = ((p2 + 1) & ~1) + c2_b2 * 2
    if c2_b4 > 0:
        p2 = ((p2 + 3) & ~3) + c2_b4 * 4
    p2 += c_types
    return p2 + 4 == u2


def validate_resource_group(
    reader: FastVpkReader,
    ext: str,
    max_samples: int | None,
) -> dict[str, Any]:
    """Validate compiled resources of a given extension inside a VPK."""
    paths = sorted(p for p in reader.archive.entries if p.endswith(f".{ext}"))
    total_available = len(paths)
    if max_samples is not None and len(paths) > max_samples:
        # Evenly spread across the sorted list for broader coverage.
        step = len(paths) / max_samples
        paths = [paths[int(i * step)] for i in range(max_samples)]

    stats: dict[str, Any] = {
        "extension": ext,
        "available": total_available,
        "sampled": len(paths),
        "hdr_ok": 0,
        "hdr_fail": 0,
        "hdr_size_mismatch": 0,
        "block_freq": Counter(),
        "block_formats": defaultdict(Counter),  # block -> magic name
        "kv3_v5_comp_methods": Counter(),
        "kv3_v5_decode_pass": 0,
        "kv3_v5_decode_fail": 0,
        "kv3_v5_decode_skip_comp": 0,
        "kv3_v5_dict_ids": Counter(),
        "kv3_v5_frame_sizes": Counter(),
        "kv3_v5_z3_samples": [],
        "kv3_v5_fail_reasons": Counter(),
        "kv3_v5_align8_bug_hits": 0,
        "kv3_v5_fail_examples": [],
        "hdr_fail_examples": [],
        "res_versions": Counter(),
    }

    for rel_path in paths:
        raw = reader.read_file(rel_path)
        if raw is None:
            stats["hdr_fail"] += 1
            if len(stats["hdr_fail_examples"]) < 5:
                stats["hdr_fail_examples"].append((rel_path, "missing entry payload"))
            continue
        try:
            info, blocks = parse_resource_blocks(raw)
        except Exception as exc:
            stats["hdr_fail"] += 1
            if len(stats["hdr_fail_examples"]) < 5:
                stats["hdr_fail_examples"].append((rel_path, str(exc)))
            continue

        stats["hdr_ok"] += 1
        stats["res_versions"][info["res_ver"]] += 1
        if info["file_size_field"] != info["actual_size"]:
            stats["hdr_size_mismatch"] += 1
        for bid in info["blocks"]:
            stats["block_freq"][bid] += 1

        for bid in ("DATA", "RED2"):
            payload = blocks.get(bid)
            if not payload or len(payload) < 4:
                continue
            magic = struct.unpack_from("<I", payload, 0)[0]
            magic_name = KV3_KNOWN_MAGICS.get(magic, f"other(0x{magic:08x})")
            stats["block_formats"][bid][magic_name] += 1

            if magic == KV3_V5_MAGIC and len(payload) >= KV3_V5_HEADER_SIZE:
                comp_method, dict_id, frame_size = struct.unpack_from("<IHH", payload, 0x14)
                comp_label = COMP_METHOD_NAMES.get(comp_method, f"unknown({comp_method})")
                stats["kv3_v5_comp_methods"][comp_label] += 1
                stats["kv3_v5_dict_ids"][dict_id] += 1
                stats["kv3_v5_frame_sizes"][frame_size] += 1

                if comp_method == KV3_COMP_Z3 and len(stats["kv3_v5_z3_samples"]) < 5:
                    u1, sz_c1, u2, sz_c2 = struct.unpack_from("<IIII", payload, 0x48)
                    c1_slice = payload[KV3_V5_HEADER_SIZE:KV3_V5_HEADER_SIZE + sz_c1]
                    c2_slice = payload[KV3_V5_HEADER_SIZE + sz_c1:KV3_V5_HEADER_SIZE + sz_c1 + sz_c2]
                    stats["kv3_v5_z3_samples"].append({
                        "path": rel_path,
                        "block": bid,
                        "dict_id": dict_id,
                        "frame_size": frame_size,
                        "u1": u1,
                        "sz_c1": sz_c1,
                        "u2": u2,
                        "sz_c2": sz_c2,
                        "c1_head_hex": c1_slice[:16].hex(),
                        "c1_z3_hdr": parse_z3_frame_header(c1_slice),
                        "c2_head_hex": c2_slice[:16].hex(),
                        "c2_z3_hdr": parse_z3_frame_header(c2_slice),
                    })

                if comp_method in (KV3_COMP_NONE, KV3_COMP_LZ4):
                    try:
                        parse_kv3_v5(payload)
                        stats["kv3_v5_decode_pass"] += 1
                    except Exception as exc:
                        stats["kv3_v5_decode_fail"] += 1
                        msg = str(exc)
                        # Normalize offset numbers for grouping.
                        bucket = msg.split(" at ")[0]
                        stats["kv3_v5_fail_reasons"][bucket] += 1
                        if bucket.startswith("unpack_from requires a buffer of") and _parse_kv3_v5_b2_align_probe(payload):
                            stats["kv3_v5_align8_bug_hits"] += 1
                        if len(stats["kv3_v5_fail_examples"]) < 8:
                            stats["kv3_v5_fail_examples"].append({
                                "path": rel_path,
                                "block": bid,
                                "comp": comp_label,
                                "error": msg,
                            })
                else:
                    stats["kv3_v5_decode_skip_comp"] += 1

    # Convert Counters to plain dicts for clean JSON output.
    stats["block_freq"] = dict(stats["block_freq"].most_common())
    stats["block_formats"] = {k: dict(v.most_common(8)) for k, v in stats["block_formats"].items()}
    stats["kv3_v5_comp_methods"] = dict(stats["kv3_v5_comp_methods"].most_common())
    stats["kv3_v5_dict_ids"] = dict(stats["kv3_v5_dict_ids"].most_common())
    stats["kv3_v5_frame_sizes"] = dict(stats["kv3_v5_frame_sizes"].most_common())
    stats["kv3_v5_fail_reasons"] = dict(stats["kv3_v5_fail_reasons"].most_common())
    stats["res_versions"] = dict(stats["res_versions"].most_common())
    return stats


def _find_z3_mode_patterns_in_vcs(data: bytes, is_vcs3: bool) -> dict[str, Any]:
    """
    Scan a compiled shader (.vcs) payload for VCS3 header, KV3 magic, and
    materialsystem2.dll @ 0x1800aaaf0 static combo headers with mode -6 / -7
    (dict_id 0xe60c546c / 0xc832b0cc) or Z3D1/Z3D2 magic.
    """
    vcs_format = "vcs3(v12/0x48)" if is_vcs3 else data[:4].decode("ascii", errors="replace")
    info: dict[str, Any] = {
        "vcs_magic": vcs_format,
        "vcs_magic_hex": data[:8].hex(),
        "vcs_version": 0x48 if is_vcs3 else None,
        "has_kv3_v5": b"KV3\x05" in data,
        "has_z3d1": Z3_DICT_MAGIC_Z3D1 in data,
        "has_z3d2": Z3_DICT_MAGIC_Z3D2 in data,
        "z3_combo_hits": [],
        "neg_mode_counts": Counter(),
    }
    if not is_vcs3 and len(data) >= 8 and data[:4] == b"vcs2":
        info["vcs_version"] = struct.unpack_from("<I", data, 4)[0]

    # Search for negated static combo headers (-6 / -7) followed by a valid z3 frame
    # header whose dict_id matches the embedded VCS3 dictionaries in materialsystem2.dll.
    for mode, expected_dict in ((6, VCS3_Z3_DICT6_ID), (7, VCS3_Z3_DICT7_ID)):
        needle = struct.pack("<i", -mode)
        pos = 0
        while True:
            idx = data.find(needle, pos)
            if idx < 0:
                break
            pos = idx + 1
            if idx + 12 > len(data):
                continue
            uncomp, comp = struct.unpack_from("<ii", data, idx + 4)
            if uncomp <= 0 or comp <= 0 or idx + 12 + comp > len(data):
                continue
            frame = data[idx + 12:idx + 12 + min(comp, 32)]
            fh = parse_z3_frame_header(frame)
            if fh and fh["has_dict_id"] and fh["dict_id_int"] == expected_dict:
                info["neg_mode_counts"][VCS3_MODE_NAMES[mode]] += 1
                if len(info["z3_combo_hits"]) < 3:
                    info["z3_combo_hits"].append({
                        "offset": f"0x{idx:x}",
                        "mode": VCS3_MODE_NAMES[mode],
                        "uncompressed_size": uncomp,
                        "compressed_size": comp,
                        "frame_header": fh,
                        "frame_head_hex": frame[:16].hex(),
                        "content_size_match": fh["content_size"] == uncomp,
                        "dict_id_match": True,
                    })

    # Also check for non-z3 modes (-1..-5) when followed by plausible sizes
    # and well-known magics (ZSTD 0xFD2FB528 or LZ4/raw).
    zstd_magic = b"\x28\xb5\x2f\xfd"
    for mode in (2, 3, 5):
        needle = struct.pack("<i", -mode)
        pos = 0
        while True:
            idx = data.find(needle, pos)
            if idx < 0:
                break
            pos = idx + 1
            if idx + 16 > len(data):
                continue
            uncomp, comp = struct.unpack_from("<ii", data, idx + 4)
            if uncomp <= 0 or comp <= 0 or idx + 12 + comp > len(data):
                continue
            if data[idx + 12:idx + 16] == zstd_magic:
                info["neg_mode_counts"][VCS3_MODE_NAMES[mode]] += 1
    info["neg_mode_counts"] = dict(info["neg_mode_counts"])
    return info


def _find_vcs3_combo_header_anywhere(data: bytes) -> dict[str, Any]:
    """Check whether a VCS resource wraps a v12/0x48 VCS3 header."""
    if len(data) < 16:
        return {"is_vcs3_res": False}
    file_size, hdr_ver, vcs_ver, blk_off, blk_cnt = struct.unpack_from("<IHHII", data, 0)
    is_vcs3 = (hdr_ver == VCS3_HDR_FORMAT_VER and vcs_ver == VCS3_CONTAINER_VER)
    return {
        "is_vcs3_res": is_vcs3,
        "hdr_ver": hdr_ver,
        "vcs_ver": vcs_ver,
        "file_size_field": file_size,
        "block_table_offset": blk_off,
        "block_count": blk_cnt,
    }


def validate_shader_vpk(dir_vpk: Path, max_files: int | None) -> dict[str, Any]:
    """Validate shader VPK integrity and inspect VCS / VCS3 / z3 static combos."""
    with FastVpkReader(dir_vpk) as reader:
        summary = reader.summarize()
        vcs_paths = sorted(p for p in reader.archive.entries if p.endswith(".vcs"))
        vfx_paths = sorted(p for p in reader.archive.entries if p.endswith(".vfx_c"))
        sample_vcs = vcs_paths
        if max_files is not None and len(sample_vcs) > max_files:
            step = len(sample_vcs) / max_files
            sample_vcs = [sample_vcs[int(i * step)] for i in range(max_files)]

        vcs_magics: Counter[str] = Counter()
        vcs_versions: Counter[int] = Counter()
        vcs3_res_count = 0
        vcs3_combo_modes: Counter[str] = Counter()
        z3_files: list[dict[str, Any]] = []
        z3_dict_ids: Counter[str] = Counter()
        z3_header_flags: Counter[str] = Counter()
        z3_content_match_ok = 0
        z3_content_match_fail = 0
        z3d_hits: Counter[str] = Counter()
        kv3_hits = 0

        for rel_path in sample_vcs:
            raw = reader.read_file(rel_path)
            if not raw:
                continue
            vcs3_info = _find_vcs3_combo_header_anywhere(raw)
            if vcs3_info["is_vcs3_res"]:
                vcs3_res_count += 1
            scan = _find_z3_mode_patterns_in_vcs(raw, vcs3_info["is_vcs3_res"])
            vcs_magics[scan["vcs_magic"]] += 1
            if scan["vcs_version"] is not None:
                vcs_versions[scan["vcs_version"]] += 1
            if scan["has_kv3_v5"]:
                kv3_hits += 1
            if scan["has_z3d1"]:
                z3d_hits["Z3D1"] += 1
            if scan["has_z3d2"]:
                z3d_hits["Z3D2"] += 1
            for mode_name, cnt in scan["neg_mode_counts"].items():
                vcs3_combo_modes[mode_name] += cnt
            if scan["z3_combo_hits"]:
                for hit in scan["z3_combo_hits"]:
                    z3_dict_ids[hit["frame_header"]["dict_id"]] += 1
                    z3_header_flags[hit["frame_header"]["flags"]] += 1
                    if hit["content_size_match"]:
                        z3_content_match_ok += 1
                    else:
                        z3_content_match_fail += 1
                if len(z3_files) < 10:
                    z3_files.append({
                        "path": rel_path,
                        "size": len(raw),
                        "hits": scan["z3_combo_hits"],
                    })

        return {
            "summary": summary,
            "vcs_available": len(vcs_paths),
            "vcs_sampled": len(sample_vcs),
            "vfx_c_available": len(vfx_paths),
            "vcs_magics": dict(vcs_magics.most_common()),
            "vcs_versions": dict(vcs_versions.most_common()),
            "vcs3_v12_0x48_count": vcs3_res_count,
            "vcs3_combo_modes_verified": dict(vcs3_combo_modes.most_common()),
            "z3_files_with_verified_dict_hits": len(z3_files),
            "z3_dict_ids": dict(z3_dict_ids.most_common()),
            "z3_header_flags": dict(z3_header_flags.most_common()),
            "z3_content_size_match_ok": z3_content_match_ok,
            "z3_content_size_match_fail": z3_content_match_fail,
            "z3_sample_files": z3_files,
            "z3d_magic_hits": dict(z3d_hits),
            "kv3_v5_magic_hits": kv3_hits,
        }


def run_validation(
    game_dir: Path,
    sample_size: int = 200,
    shader_sample: int | None = None,
) -> dict[str, Any]:
    """Run full real-asset validation across shipping CS2 VPK archives."""
    build_info = parse_steam_inf(game_dir)
    pak_path = game_dir / "pak01_dir.vpk"
    if not pak_path.is_file():
        raise FileNotFoundError("pak01_dir.vpk not found under <STEAM_CS2_GAME_DIR>")

    report: dict[str, Any] = {
        "schema": "cs2.asset_validation.v1",
        "source_root": "<STEAM_CS2_GAME_DIR>",
        "build_info": build_info,
        "sample_size_per_ext": sample_size,
        "pak01": {},
        "resource_groups": {},
        "shader_vpks": {},
    }

    with FastVpkReader(pak_path) as reader:
        report["pak01"] = reader.summarize()
        # Validate ALL .vdata_c, ALL .vfx_c (if any), and broad samples of others.
        group_specs = [
            ("vdata_c", None),
            ("vfx_c", None),
            ("vmat_c", sample_size),
            ("vmdl_c", sample_size),
            ("vpcf_c", sample_size),
        ]
        for ext, limit in group_specs:
            report["resource_groups"][ext] = validate_resource_group(reader, ext, limit)

        # Also check pak01 for any .vcs files directly.
        pak_vcs = sorted(p for p in reader.archive.entries if p.endswith(".vcs"))
        report["pak01_vcs_count"] = len(pak_vcs)

    for shader_name in ("shaders_pc_dir.vpk", "shaders_vulkan_dir.vpk"):
        shader_vpk = game_dir / shader_name
        if shader_vpk.is_file():
            report["shader_vpks"][shader_name] = validate_shader_vpk(shader_vpk, shader_sample)

    return report


def print_summary(report: dict[str, Any]) -> None:
    bi = report["build_info"]
    pak = report["pak01"]
    print(
        f"CS2 Build {bi.get('PatchVersion', '?')} "
        f"(ClientVersion={bi.get('ClientVersion', '?')}, SourceRevision={bi.get('SourceRevision', '?')}, "
        f"VersionDate={bi.get('VersionDate', '?')})"
    )
    print(
        f"pak01_dir.vpk: VPK v{pak['vpk_version']} sig={pak['signature']} "
        f"entries={pak['total_entries']} chunks={pak['chunk_count']} "
        f"inline={pak['inline_entries']} preload={pak['preload_entries']}"
    )
    print("Top extensions:", ", ".join(f"{e}={c}" for e, c in pak["top_extensions"][:12]))
    print()

    for ext, st in report["resource_groups"].items():
        if st["available"] == 0:
            print(f"[{ext}] available=0")
            continue
        print(
            f"[{ext}] avail={st['available']} sampled={st['sampled']} "
            f"hdr_ok={st['hdr_ok']} hdr_fail={st['hdr_fail']} size_mismatch={st['hdr_size_mismatch']} | "
            f"kv3_v5: pass={st['kv3_v5_decode_pass']} fail={st['kv3_v5_decode_fail']} "
            f"skip_comp={st['kv3_v5_decode_skip_comp']} | "
            f"comp={st['kv3_v5_comp_methods']}"
        )
        if st["block_formats"]:
            print(f"  block_formats={st['block_formats']}")
        if st["kv3_v5_fail_reasons"]:
            print(
                f"  fail_reasons={st['kv3_v5_fail_reasons']} "
                f"(c2_b8==0 align-8 hits: {st['kv3_v5_align8_bug_hits']})"
            )
        if st["kv3_v5_z3_samples"]:
            print(f"  z3_samples={len(st['kv3_v5_z3_samples'])}")
    print()

    for sname, srep in report["shader_vpks"].items():
        ss = srep["summary"]
        print(
            f"[{sname}] VPK v{ss['vpk_version']} entries={ss['total_entries']} chunks={ss['chunk_count']} "
            f"vcs={srep['vcs_sampled']}/{srep['vcs_available']} vfx_c={srep['vfx_c_available']} "
            f"vcs3_v12_0x48={srep['vcs3_v12_0x48_count']} magics={srep['vcs_magics']} versions={srep['vcs_versions']}"
        )
        print(
            f"  verified_combo_modes={srep['vcs3_combo_modes_verified']} "
            f"z3_dict_ids={srep['z3_dict_ids']} z3_flags={srep['z3_header_flags']} "
            f"content_size_ok={srep['z3_content_size_match_ok']} fail={srep['z3_content_size_match_fail']}"
        )
        if srep["z3_sample_files"]:
            first = srep["z3_sample_files"][0]
            print(f"  first_z3_file={first['path']} ({first['size']} B) hit0={first['hits'][0]}")


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Validate VPK v1/v2, KV3 v5, LZ4, VCS3, and z3 v0.9.0 headers against shipping CS2 assets."
    )
    parser.add_argument(
        "--game-dir",
        default=None,
        help="Path to CS2 game/csgo directory (or set STEAM_CS2_GAME_DIR).",
    )
    parser.add_argument(
        "--sample-size",
        type=int,
        default=200,
        help="Max sampled resources for large extensions (vmat_c, vmdl_c, vpcf_c). Default: 200.",
    )
    parser.add_argument(
        "--shader-sample",
        type=int,
        default=None,
        help="Optional cap on sampled .vcs files per shader VPK (default: all).",
    )
    parser.add_argument(
        "--json-out",
        default=None,
        help="Optional output path for structured JSON validation report.",
    )
    args = parser.parse_args()

    game_dir = find_cs2_game_dir(args.game_dir)
    if game_dir is None:
        print(
            "ERROR: CS2 pak01_dir.vpk not found. Pass --game-dir <STEAM_CS2_GAME_DIR> "
            "or set STEAM_CS2_GAME_DIR.",
            file=sys.stderr,
        )
        return 2

    report = run_validation(game_dir, sample_size=args.sample_size, shader_sample=args.shader_sample)
    print_summary(report)

    if args.json_out:
        out_path = Path(args.json_out)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_text(json.dumps(report, indent=2, ensure_ascii=True), encoding="utf-8")
        print(f"\nWrote JSON report to {args.json_out}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
