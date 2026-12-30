#!/usr/bin/env python3
"""
Clean-room CS2 equipment definition dumper (stdlib Python only).

Extracts verified compiled resource definitions from Counter-Strike 2's VPK
archives (`scripts/weapons.vdata_c` KV3 v5 binary container and optionally
`scripts/items/items_game.txt` KeyValues1 manifest) into compact JSON
(`docs/api/v1/weapons.json`) with strict source provenance and zero absolute
local paths in emitted output.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import struct
import sys
from pathlib import Path
from typing import Any

# Standard Steam library candidate suffixes (no personal paths hardcoded).
_DRIVE_LETTERS = ("C:", "D:", "E:", "F:", "G:", "H:")
_STEAM_SUBPATHS = (
    r"SteamLibrary\steamapps\common\Counter-Strike Global Offensive\game\csgo",
    r"Program Files (x86)\Steam\steamapps\common\Counter-Strike Global Offensive\game\csgo",
    r"Program Files\Steam\steamapps\common\Counter-Strike Global Offensive\game\csgo",
    r"Steam\steamapps\common\Counter-Strike Global Offensive\game\csgo",
)

# KV3 v5 binary constants (verified against scripts/weapons.vdata_c and tier0.dll).
KV3_V5_MAGIC = 0x4B563305
KV3_V5_HEADER_SIZE = 0x78
KV3_V5_TRAILER = 0xFFEEDD00

KV3_COMP_NONE = 0
KV3_COMP_LZ4 = 1
KV3_COMP_ZSTD = 2
KV3_COMP_Z3 = 4

# KV3BinaryNodeType identifiers (lower 7 bits; bit 0x80 indicates trailing flag byte).
NT_NULL = 1
NT_BOOLEAN = 2
NT_INT64 = 3
NT_UINT64 = 4
NT_DOUBLE = 5
NT_STRING = 6
NT_BINARY_BLOB = 7
NT_ARRAY = 8
NT_OBJECT = 9
NT_ARRAY_TYPED = 10
NT_INT32 = 11
NT_UINT32 = 12
NT_BOOLEAN_TRUE = 13
NT_BOOLEAN_FALSE = 14
NT_INT64_ZERO = 15
NT_INT64_ONE = 16
NT_DOUBLE_ZERO = 17
NT_DOUBLE_ONE = 18
NT_FLOAT = 19
NT_INT16 = 20
NT_UINT16 = 21
NT_INT32_AS_BYTE = 23
NT_ARRAY_TYPE_BYTE_LENGTH = 24
NT_ARRAY_TYPE_AUXILIARY_BUFFER = 25

# Curated numeric/string equipment attributes retained for compact summary output
# alongside the full inheritance-resolved VData attributes.
SUMMARY_KEYS = (
    "_class",
    "m_WeaponType",
    "m_GearSlot",
    "m_nPrice",
    "m_nKillAward",
    "m_iMaxClip1",
    "m_iDefaultClip1",
    "m_iMaxClip2",
    "m_nPrimaryReserveAmmoMax",
    "m_nSecondaryReserveAmmoMax",
    "m_flCycleTime",
    "m_flTimeBetweenBurstShots",
    "m_nNumBullets",
    "m_bIsFullAuto",
    "m_nDamage",
    "m_flHeadshotMultiplier",
    "m_flArmorRatio",
    "m_flPenetration",
    "m_flRange",
    "m_flRangeModifier",
    "m_flSpread",
    "m_flInaccuracyCrouch",
    "m_flInaccuracyStand",
    "m_flInaccuracyJump",
    "m_flInaccuracyJumpInitial",
    "m_flInaccuracyJumpApex",
    "m_flInaccuracyLand",
    "m_flInaccuracyLadder",
    "m_flInaccuracyFire",
    "m_flInaccuracyMove",
    "m_flInaccuracyReload",
    "m_flRecoveryTimeCrouch",
    "m_flRecoveryTimeStand",
    "m_flRecoveryTimeCrouchFinal",
    "m_flRecoveryTimeStandFinal",
    "m_flRecoilAngle",
    "m_flRecoilAngleVariance",
    "m_flRecoilMagnitude",
    "m_flRecoilMagnitudeVariance",
    "m_nRecoilSeed",
    "m_flMaxSpeed",
    "m_iWeight",
    "m_flThrowVelocity",
    "m_nZoomLevels",
    "m_nZoomFOV1",
    "m_nZoomFOV2",
    "m_bHasBurstMode",
    "m_bHasSilencer",
    "m_bIsRevolver",
    "m_bCanBeDropped",
    "m_bMeleeWeapon",
)


def find_cs2_game_dir(explicit: str | None = None) -> Path | None:
    """Locate the CS2 `game/csgo` directory containing `pak01_dir.vpk`."""
    if explicit:
        p = Path(explicit)
        if (p / "pak01_dir.vpk").is_file():
            return p
        sub = p / "game" / "csgo"
        if (sub / "pak01_dir.vpk").is_file():
            return sub
        return None

    env_dir = os.environ.get("STEAM_CS2_GAME_DIR")
    if env_dir:
        p = Path(env_dir)
        if (p / "pak01_dir.vpk").is_file():
            return p

    for drive in _DRIVE_LETTERS:
        for rel in _STEAM_SUBPATHS:
            cand = Path(f"{drive}\\{rel}")
            if (cand / "pak01_dir.vpk").is_file():
                return cand
    return None


def parse_steam_inf(game_dir: Path) -> dict[str, Any]:
    """Read build metadata from `steam.inf` inside the CS2 game directory."""
    info: dict[str, Any] = {}
    inf_path = game_dir / "steam.inf"
    if not inf_path.is_file():
        return info
    for raw_line in inf_path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw_line.strip()
        if not line or "=" not in line:
            continue
        key, val = line.split("=", 1)
        key, val = key.strip(), val.strip()
        if key in ("ClientVersion", "ServerVersion", "PatchVersion", "SourceRevision", "VersionDate", "VersionTime", "appID"):
            info[key] = int(val) if val.isdigit() else val
    return info


class VpkArchive:
    """Minimal read-only Valve Pack (VPK v1/v2) reader using stdlib only."""

    def __init__(self, dir_vpk: Path) -> None:
        self.dir_vpk = dir_vpk
        self.base_dir = dir_vpk.parent
        self.prefix = dir_vpk.name.removesuffix("_dir.vpk")
        self.entries: dict[str, tuple[int, int, int, bytes]] = {}
        self._load_directory()

    @staticmethod
    def _read_cstr(data: bytes, pos: int) -> tuple[str, int]:
        end = data.find(b"\x00", pos)
        if end < 0:
            raise ValueError("Unterminated string in VPK directory tree")
        return data[pos:end].decode("utf-8", errors="replace"), end + 1

    def _load_directory(self) -> None:
        raw = self.dir_vpk.read_bytes()
        if len(raw) < 12:
            raise ValueError("VPK directory file truncated")
        sig, ver, tree_size = struct.unpack_from("<III", raw, 0)
        if sig != 0x55AA1234:
            raise ValueError(f"Invalid VPK signature: {sig:#x}")
        pos = 12
        if ver == 2:
            pos = 28
        elif ver != 1:
            raise ValueError(f"Unsupported VPK version: {ver}")

        end = pos + tree_size
        while pos < end:
            ext, pos = self._read_cstr(raw, pos)
            if not ext:
                break
            while pos < end:
                folder, pos = self._read_cstr(raw, pos)
                if not folder:
                    break
                while pos < end:
                    name, pos = self._read_cstr(raw, pos)
                    if not name:
                        break
                    _crc, preload_len, arch_idx, offset, length, _term = struct.unpack_from("<IHHIIH", raw, pos)
                    pos += 18
                    preload = raw[pos:pos + preload_len] if preload_len else b""
                    pos += preload_len
                    if folder == " ":
                        full_path = f"{name}.{ext}"
                    else:
                        full_path = f"{folder}/{name}.{ext}"
                    self.entries[full_path.lower()] = (arch_idx, offset, length, preload)

    def read_file(self, rel_path: str) -> bytes | None:
        entry = self.entries.get(rel_path.lower())
        if entry is None:
            return None
        arch_idx, offset, length, preload = entry
        if length == 0:
            return preload
        if arch_idx == 0x7FFF:
            # Inline in _dir.vpk after header + tree_size.
            raw = self.dir_vpk.read_bytes()
            sig, ver, tree_size = struct.unpack_from("<III", raw, 0)
            hdr_size = 28 if ver == 2 else 12
            start = hdr_size + tree_size + offset
            return preload + raw[start:start + length]
        chunk_path = self.base_dir / f"{self.prefix}_{arch_idx:03d}.vpk"
        with chunk_path.open("rb") as f:
            f.seek(offset)
            return preload + f.read(length)


def read_resource_block(res_bytes: bytes, block_id: bytes) -> bytes:
    """Extract a named block (e.g. b'DATA') from a Source 2 v12 compiled resource."""
    if len(res_bytes) < 16:
        raise ValueError("Compiled resource truncated")
    _file_size, hdr_ver, _res_ver, blk_off, blk_cnt = struct.unpack_from("<IHHII", res_bytes, 0)
    if hdr_ver != 12:
        raise ValueError(f"Unsupported Source 2 resource header version: {hdr_ver}")
    pos = 8 + blk_off
    for _ in range(blk_cnt):
        bid = res_bytes[pos:pos + 4]
        rel_off, size = struct.unpack_from("<II", res_bytes, pos + 4)
        abs_off = pos + 4 + rel_off
        if bid == block_id:
            return res_bytes[abs_off:abs_off + size]
        pos += 12
    raise KeyError(f"Block {block_id!r} not found in compiled resource")


def lz4_decompress(src: bytes, expected_len: int) -> bytes:
    """Pure-Python LZ4 raw block decompressor (stdlib only)."""
    dst = bytearray()
    i = 0
    n = len(src)
    while i < n and len(dst) < expected_len:
        token = src[i]
        i += 1
        lit_len = token >> 4
        if lit_len == 15:
            while i < n:
                extra = src[i]
                i += 1
                lit_len += extra
                if extra != 255:
                    break
        dst.extend(src[i:i + lit_len])
        i += lit_len
        if len(dst) >= expected_len or i >= n:
            break
        if i + 2 > n:
            raise ValueError("Truncated LZ4 match offset")
        offset = src[i] | (src[i + 1] << 8)
        i += 2
        if offset == 0 or offset > len(dst):
            raise ValueError(f"Invalid LZ4 match offset: {offset}")
        match_len = (token & 0x0F) + 4
        if (token & 0x0F) == 15:
            while i < n:
                extra = src[i]
                i += 1
                match_len += extra
                if extra != 255:
                    break
        # Handle overlapping matches byte-by-byte when offset < match_len.
        if offset >= match_len:
            start = len(dst) - offset
            dst.extend(dst[start:start + match_len])
        else:
            for _ in range(match_len):
                dst.append(dst[-offset])
    if len(dst) != expected_len:
        raise ValueError(f"LZ4 output length mismatch: got {len(dst)}, expected {expected_len}")
    return bytes(dst)


class _KV3V5Cursor:
    """Stateful reader over decoded KV3 v5 binary buffers."""

    def __init__(
        self,
        strings: list[str],
        buf1_b1: bytes,
        buf1_i4: tuple[int, ...],
        buf1_b8: bytes,
        obj_lens: tuple[int, ...],
        buf2_b1: bytes,
        buf2_b4: bytes,
        buf2_b8: bytes,
        types_buf: bytes,
    ) -> None:
        self.strings = strings
        self.buf1_b1 = buf1_b1
        self.buf1_i4 = buf1_i4
        self.buf1_b8 = buf1_b8
        self.obj_lens = obj_lens
        self.buf2_b1 = buf2_b1
        self.buf2_b4 = buf2_b4
        self.buf2_b8 = buf2_b8
        self.types_buf = types_buf

        self.p_obj = 0
        self.p_b2_1 = 0
        self.p_b2_4 = 0
        self.p_b2_8 = 0
        self.p_b1_4 = 1  # buf1_i4[0] holds string count
        self.p_b1_8 = 0
        self.p_types = 0

    def next_type(self) -> int:
        raw = self.types_buf[self.p_types]
        self.p_types += 1
        if raw & 0x80:
            # Skip optional KV3 node flag byte (multivalue/resource/etc.).
            self.p_types += 1
            return raw & 0x7F
        return raw

    def read_u8(self) -> int:
        val = self.buf2_b1[self.p_b2_1]
        self.p_b2_1 += 1
        return val

    def read_i32(self) -> int:
        val = struct.unpack_from("<i", self.buf2_b4, self.p_b2_4)[0]
        self.p_b2_4 += 4
        return val

    def read_u32(self) -> int:
        val = struct.unpack_from("<I", self.buf2_b4, self.p_b2_4)[0]
        self.p_b2_4 += 4
        return val

    def read_f32(self) -> float:
        val = struct.unpack_from("<f", self.buf2_b4, self.p_b2_4)[0]
        self.p_b2_4 += 4
        return round(float(val), 6)

    def read_i64(self) -> int:
        val = struct.unpack_from("<q", self.buf2_b8, self.p_b2_8)[0]
        self.p_b2_8 += 8
        return val

    def read_u64(self) -> int:
        val = struct.unpack_from("<Q", self.buf2_b8, self.p_b2_8)[0]
        self.p_b2_8 += 8
        return val

    def read_f64(self) -> float:
        val = struct.unpack_from("<d", self.buf2_b8, self.p_b2_8)[0]
        self.p_b2_8 += 8
        return round(float(val), 6)

    def read_string(self) -> str:
        idx = self.read_i32()
        if idx < 0:
            return ""
        return self.strings[idx]

    def read_value(self, node_type: int | None = None) -> Any:
        t = self.next_type() if node_type is None else node_type

        if t == NT_NULL:
            return None
        if t == NT_BOOLEAN:
            return self.read_u8() != 0
        if t == NT_BOOLEAN_TRUE:
            return True
        if t == NT_BOOLEAN_FALSE:
            return False
        if t == NT_INT64_ZERO:
            return 0
        if t == NT_INT64_ONE:
            return 1
        if t == NT_DOUBLE_ZERO:
            return 0.0
        if t == NT_DOUBLE_ONE:
            return 1.0
        if t == NT_INT64:
            return self.read_i64()
        if t == NT_UINT64:
            return self.read_u64()
        if t == NT_DOUBLE:
            return self.read_f64()
        if t == NT_STRING:
            return self.read_string()
        if t == NT_INT32:
            return self.read_i32()
        if t == NT_UINT32:
            return self.read_u32()
        if t == NT_FLOAT:
            return self.read_f32()
        if t == NT_INT32_AS_BYTE:
            return self.read_u8()
        if t == NT_OBJECT:
            count = self.obj_lens[self.p_obj]
            self.p_obj += 1
            obj: dict[str, Any] = {}
            for _ in range(count):
                key = self.read_string()
                obj[key] = self.read_value()
            return obj
        if t == NT_ARRAY:
            count = self.read_u32()
            return [self.read_value() for _ in range(count)]
        if t == NT_ARRAY_TYPED:
            count = self.read_u32()
            elem_type = self.next_type()
            return [self.read_value(elem_type) for _ in range(count)]
        if t == NT_ARRAY_TYPE_BYTE_LENGTH:
            count = self.read_u8()
            elem_type = self.next_type()
            return [self.read_value(elem_type) for _ in range(count)]
        if t == NT_ARRAY_TYPE_AUXILIARY_BUFFER:
            count = self.read_u8()
            elem_type = self.next_type()
            out = []
            for _ in range(count):
                if elem_type == NT_DOUBLE:
                    val = round(struct.unpack_from("<d", self.buf1_b8, self.p_b1_8)[0], 6)
                    self.p_b1_8 += 8
                    out.append(val)
                elif elem_type == NT_INT64:
                    val = struct.unpack_from("<q", self.buf1_b8, self.p_b1_8)[0]
                    self.p_b1_8 += 8
                    out.append(val)
                elif elem_type == NT_UINT64:
                    val = struct.unpack_from("<Q", self.buf1_b8, self.p_b1_8)[0]
                    self.p_b1_8 += 8
                    out.append(val)
                elif elem_type == NT_INT32:
                    val = self.buf1_i4[self.p_b1_4]
                    self.p_b1_4 += 1
                    out.append(val)
                elif elem_type == NT_UINT32:
                    val = self.buf1_i4[self.p_b1_4] & 0xFFFFFFFF
                    self.p_b1_4 += 1
                    out.append(val)
                else:
                    raise ValueError(f"Unsupported aux array element type: {elem_type}")
            return out
        raise ValueError(f"Unsupported KV3 v5 node type: {t} at type offset {self.p_types - 1}")


def parse_kv3_v5(data: bytes) -> tuple[Any, dict[str, int]]:
    """Decode a Source 2 KV3 v5 binary payload (`0x4B563305`) into Python objects."""
    if len(data) < KV3_V5_HEADER_SIZE:
        raise ValueError("KV3 v5 payload shorter than header size")
    magic = struct.unpack_from("<I", data, 0)[0]
    if magic != KV3_V5_MAGIC:
        raise ValueError(f"Expected KV3 v5 magic 0x4b563305, got {magic:#x}")

    comp_method, _dict_id, _frame_size = struct.unpack_from("<IHH", data, 0x14)
    c1_b1, c1_b4, c1_b8, c_types = struct.unpack_from("<IIII", data, 0x1C)
    c_obj, _c_arr = struct.unpack_from("<HH", data, 0x2C)
    u1, sz_c1, u2, sz_c2 = struct.unpack_from("<IIII", data, 0x48)
    c2_b1, c2_b2, c2_b4, c2_b8, _c2_b4_2, _c2_obj = struct.unpack_from("<IIIIII", data, 0x58)

    if comp_method == KV3_COMP_NONE:
        b1 = data[KV3_V5_HEADER_SIZE:KV3_V5_HEADER_SIZE + u1]
        b2 = data[KV3_V5_HEADER_SIZE + u1:KV3_V5_HEADER_SIZE + u1 + u2]
    elif comp_method == KV3_COMP_LZ4:
        b1 = lz4_decompress(data[KV3_V5_HEADER_SIZE:KV3_V5_HEADER_SIZE + sz_c1], u1)
        b2 = lz4_decompress(data[KV3_V5_HEADER_SIZE + sz_c1:KV3_V5_HEADER_SIZE + sz_c1 + sz_c2], u2)
    else:
        raise ValueError(
            f"KV3 v5 compression method {comp_method} is not supported by pure-stdlib extractor "
            "(supported: uncompressed=0, LZ4=1)."
        )

    # Buffer 1: [bytes1 (UTF-8 string table)] [align 4] [bytes4] [align 8] [bytes8]
    p1 = 0
    strings_raw = b1[p1:p1 + c1_b1]
    p1 += c1_b1
    strings = strings_raw.decode("utf-8", errors="replace").split("\x00")
    if strings and strings[-1] == "":
        strings.pop()
    p1 = (p1 + 3) & ~3
    buf1_i4 = struct.unpack_from(f"<{c1_b4}i", b1, p1)
    p1 += c1_b4 * 4
    p1 = (p1 + 7) & ~7
    buf1_b8 = b1[p1:p1 + c1_b8 * 8]

    # Buffer 2: [obj_lens] [b2_bytes1] [align 2] [b2_bytes2] [align 4] [b2_bytes4] [align 8] [b2_bytes8] [types] [trailer]
    p2 = 0
    obj_lens = struct.unpack_from(f"<{c_obj}I", b2, p2)
    p2 += c_obj * 4
    buf2_b1 = b2[p2:p2 + c2_b1]
    p2 += c2_b1
    if c2_b2:
        p2 = (p2 + 1) & ~1
        p2 += c2_b2 * 2
    if c2_b4:
        p2 = (p2 + 3) & ~3
        buf2_b4 = b2[p2:p2 + c2_b4 * 4]
        p2 += c2_b4 * 4
    else:
        buf2_b4 = b""
    if c2_b8:
        p2 = (p2 + 7) & ~7
        buf2_b8 = b2[p2:p2 + c2_b8 * 8]
        p2 += c2_b8 * 8
    else:
        buf2_b8 = b""
    types_buf = b2[p2:p2 + c_types]
    p2 += c_types
    trailer = struct.unpack_from("<I", b2, p2)[0]
    if trailer != KV3_V5_TRAILER:
        raise ValueError(f"Invalid KV3 v5 trailer: {trailer:#x}")

    cur = _KV3V5Cursor(strings, strings_raw, buf1_i4, buf1_b8, obj_lens, buf2_b1, buf2_b4, buf2_b8, types_buf)
    root = cur.read_value()
    stats = {
        "objects_read": cur.p_obj,
        "objects_total": c_obj,
        "types_read": cur.p_types,
        "types_total": c_types,
        "b2_b1_read": cur.p_b2_1,
        "b2_b1_total": c2_b1,
        "b2_b4_read": cur.p_b2_4,
        "b2_b4_total": c2_b4 * 4,
        "b2_b8_read": cur.p_b2_8,
        "b2_b8_total": c2_b8 * 8,
        "b1_i4_read": cur.p_b1_4,
        "b1_i4_total": c1_b4,
        "b1_b8_read": cur.p_b1_8,
        "b1_b8_total": c1_b8 * 8,
        "strings_total": len(strings),
    }
    return root, stats


def parse_items_game_defindexes(text: str) -> dict[str, dict[str, Any]]:
    """
    Lightweight stdlib parser for `scripts/items/items_game.txt` extracting
    weapon `items` block entries (`item_definition_index`, `name`, `prefab`).
    """
    results: dict[str, dict[str, Any]] = {}
    items_match = re.search(r'"items"\s*\{', text)
    if not items_match:
        return results

    pos = items_match.end()
    depth = 1
    n = len(text)
    tok_re = re.compile(r'"([^"]*)"|([{}])|//[^\n]*')

    current_id: str | None = None
    current_obj: dict[str, Any] = {}
    pending_key: str | None = None

    while pos < n and depth > 0:
        m = tok_re.search(text, pos)
        if not m:
            break
        pos = m.end()
        s_val, brace = m.group(1), m.group(2)
        if brace == "{":
            depth += 1
            if depth == 2 and pending_key is not None:
                current_id = pending_key
                current_obj = {}
            pending_key = None
        elif brace == "}":
            if depth == 2 and current_id is not None:
                name = current_obj.get("name", "")
                if isinstance(name, str) and name.startswith("weapon_") and current_id.isdigit():
                    results[name] = {
                        "defindex": int(current_id),
                        "prefab": current_obj.get("prefab"),
                    }
                current_id = None
            depth -= 1
            pending_key = None
        elif s_val is not None:
            if depth == 1:
                pending_key = s_val
            elif depth == 2:
                if pending_key is None:
                    pending_key = s_val
                else:
                    if pending_key in ("name", "prefab"):
                        current_obj[pending_key] = s_val
                    pending_key = None
            else:
                pending_key = None
    return results


def resolve_inheritance(raw_root: dict[str, Any]) -> dict[str, dict[str, Any]]:
    """Resolve `_base` inheritance chains inside `weapons.vdata_c`."""
    cache: dict[str, dict[str, Any]] = {}

    def resolve(name: str, seen: set[str]) -> dict[str, Any]:
        if name in cache:
            return cache[name]
        entry = raw_root.get(name)
        if not isinstance(entry, dict) or name in seen:
            return {}
        seen.add(name)
        base_name = entry.get("_base")
        merged: dict[str, Any] = {}
        if isinstance(base_name, str) and base_name in raw_root:
            merged.update(resolve(base_name, seen))
        for k, v in entry.items():
            if k == "_base":
                continue
            merged[k] = v
        seen.remove(name)
        cache[name] = merged
        return merged

    for key, val in raw_root.items():
        if isinstance(val, dict) and key.startswith("weapon_"):
            resolve(key, set())
    return cache


def extract_weapons(game_dir: Path) -> dict[str, Any]:
    """Extract verified equipment definitions from CS2 VPK archives."""
    vpk_path = game_dir / "pak01_dir.vpk"
    archive = VpkArchive(vpk_path)

    vdata_raw = archive.read_file("scripts/weapons.vdata_c")
    if vdata_raw is None:
        raise FileNotFoundError("scripts/weapons.vdata_c not found in pak01_dir.vpk")

    data_block = read_resource_block(vdata_raw, b"DATA")
    root, parse_stats = parse_kv3_v5(data_block)
    if not isinstance(root, dict):
        raise ValueError("Unexpected non-object KV3 root in scripts/weapons.vdata_c")

    resolved = resolve_inheritance(root)

    sources = ["pak01_dir.vpk :: scripts/weapons.vdata_c"]
    item_meta: dict[str, dict[str, Any]] = {}
    items_bytes = archive.read_file("scripts/items/items_game.txt")
    if items_bytes is not None:
        item_meta = parse_items_game_defindexes(items_bytes.decode("utf-8", errors="replace"))
        sources.append("pak01_dir.vpk :: scripts/items/items_game.txt")

    weapons: dict[str, dict[str, Any]] = {}
    base_templates = {"weapon_base", "weapon_cs_base", "weapon_cs_base_gun"}
    for name in sorted(resolved.keys()):
        if name in base_templates:
            continue
        attrs = resolved[name]
        entry: dict[str, Any] = {}
        if name in item_meta:
            entry["item_defindex"] = item_meta[name]["defindex"]
            if item_meta[name].get("prefab"):
                entry["item_prefab"] = item_meta[name]["prefab"]
        for key in SUMMARY_KEYS:
            if key in attrs:
                entry[key] = attrs[key]
        weapons[name] = entry

    return {
        "schema": "cs2.weapons.v1",
        "build_info": parse_steam_inf(game_dir),
        "sources": sources,
        "generic_data_type": root.get("generic_data_type"),
        "kv3_v5_verification": parse_stats,
        "weapon_count": len(weapons),
        "weapons": weapons,
    }


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Extract verified CS2 weapon definitions from local VPK archives to JSON."
    )
    parser.add_argument(
        "--game-dir",
        default=None,
        help="Path to CS2 game/csgo directory (or set STEAM_CS2_GAME_DIR).",
    )
    parser.add_argument(
        "--out",
        default="docs/api/v1/weapons.json",
        help="Output JSON path (default: docs/api/v1/weapons.json).",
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

    payload = extract_weapons(game_dir)
    out_path = Path(args.out)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps(payload, separators=(",", ":"), ensure_ascii=True), encoding="utf-8")

    st = payload["kv3_v5_verification"]
    print(
        f"OK: wrote {payload['weapon_count']} entries to {args.out} "
        f"({out_path.stat().st_size} bytes) | "
        f"objects={st['objects_read']}/{st['objects_total']} "
        f"types={st['types_read']}/{st['types_total']} "
        f"b2_b4={st['b2_b4_read']}/{st['b2_b4_total']} "
        f"b2_b8={st['b2_b8_read']}/{st['b2_b8_total']} "
        f"b1_b8={st['b1_b8_read']}/{st['b1_b8_total']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
