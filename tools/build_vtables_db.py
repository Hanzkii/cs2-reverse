#!/usr/bin/env python3
"""Build a compact sharded MSVC x64 RTTI VTable database across CS2 PE32+ binaries.

Stdlib-only. Reads PE32+ binaries from a local archive directory (default:
versions/archive/2026-12-16_27459479) and emits:
  - docs/api/v1/vtables/index.json
  - docs/api/v1/vtables/<slug>.json

Each shard stores every vtable as a compact 5-tuple:
  [className, vtableRvaHex, slotCount, basesArray, slotsRvaIntArray]

Zero absolute local paths are written into output files.
"""

from __future__ import annotations

import argparse
import array
import json
import re
import struct
import sys
import time
from dataclasses import dataclass
from pathlib import Path
from typing import Optional


@dataclass(frozen=True)
class PESection:
    name: str
    rva: int
    vsize: int
    raw_ptr: int
    raw_size: int
    characteristics: int

    @property
    def is_exec(self) -> bool:
        return bool(self.characteristics & 0x20000000) or self.name.startswith(".text")

    @property
    def is_readable_data(self) -> bool:
        # Initialized data, readable, non-executable
        return (
            not self.is_exec
            and self.raw_size > 0
            and bool(self.characteristics & 0x40000000)
            and bool(self.characteristics & 0x00000040)
        )


class PEImage:
    """Minimal PE32+ reader with fast RVA/offset translation."""

    def __init__(self, data: bytes) -> None:
        if len(data) < 0x100 or data[:2] != b"MZ":
            raise ValueError("Not a valid MZ executable")
        pe_off = struct.unpack_from("<I", data, 0x3C)[0]
        if pe_off + 24 > len(data) or data[pe_off : pe_off + 4] != b"PE\x00\x00":
            raise ValueError("Invalid PE signature")

        num_sec = struct.unpack_from("<H", data, pe_off + 6)[0]
        opt_size = struct.unpack_from("<H", data, pe_off + 20)[0]
        opt_off = pe_off + 24
        if opt_off + 64 > len(data):
            raise ValueError("Truncated optional header")

        magic = struct.unpack_from("<H", data, opt_off)[0]
        if magic != 0x020B:
            raise ValueError(f"Unsupported PE optional header magic: 0x{magic:04x} (expected PE32+ 0x020b)")

        self.data = data
        self.image_base = struct.unpack_from("<Q", data, opt_off + 24)[0]
        self.size_of_image = struct.unpack_from("<I", data, opt_off + 56)[0]

        sec_off = opt_off + opt_size
        self.sections: list[PESection] = []
        for i in range(num_sec):
            off = sec_off + i * 40
            if off + 40 > len(data):
                break
            raw_name = data[off : off + 8]
            name = raw_name.split(b"\x00", 1)[0].decode("latin-1", errors="replace")
            vsize, rva, raw_size, raw_ptr = struct.unpack_from("<IIII", data, off + 8)
            characteristics = struct.unpack_from("<I", data, off + 36)[0]
            self.sections.append(PESection(name, rva, vsize, raw_ptr, raw_size, characteristics))

        self.exec_ranges: list[tuple[int, int]] = [
            (s.rva, s.rva + max(s.vsize, s.raw_size))
            for s in self.sections
            if s.is_exec and max(s.vsize, s.raw_size) > 0
        ]
        self.exec_va_ranges: list[tuple[int, int]] = [
            (self.image_base + a, self.image_base + b) for a, b in self.exec_ranges
        ]
        self.data_sections: list[PESection] = [s for s in self.sections if s.is_readable_data]
        # Primary read-only ranges where COLs live (.rdata first, then other readable non-exec)
        self.col_va_ranges: list[tuple[int, int]] = [
            (self.image_base + s.rva, self.image_base + s.rva + s.raw_size)
            for s in self.data_sections
            if s.raw_size >= 24
        ]
        self._rva_sections = sorted(
            (s for s in self.sections if s.raw_size > 0), key=lambda s: s.rva
        )
        self.min_col_va = min((a for a, _ in self.col_va_ranges), default=0)
        self.max_col_va = max((b for _, b in self.col_va_ranges), default=0)
        self.min_exec_va = min((a for a, _ in self.exec_va_ranges), default=0)
        self.max_exec_va = max((b for _, b in self.exec_va_ranges), default=0)

    def rva_to_off(self, rva: int) -> Optional[int]:
        if rva < 0 or rva >= self.size_of_image:
            return None
        for s in self._rva_sections:
            if s.rva <= rva < s.rva + s.raw_size:
                return s.raw_ptr + (rva - s.rva)
        return None

    def is_exec_va(self, va: int) -> bool:
        if va < self.min_exec_va or va >= self.max_exec_va:
            return False
        for a, b in self.exec_va_ranges:
            if a <= va < b:
                return True
        return False

    def is_col_va(self, va: int) -> bool:
        if va < self.min_col_va or va >= self.max_col_va:
            return False
        for a, b in self.col_va_ranges:
            if a <= va < b:
                return True
        return False

    def read_cstr_rva(self, rva: int, max_len: int = 512) -> Optional[bytes]:
        off = self.rva_to_off(rva)
        if off is None or off >= len(self.data):
            return None
        end = self.data.find(b"\x00", off, min(len(self.data), off + max_len))
        if end == -1:
            return None
        return self.data[off:end]


# ---------------------------------------------------------------------------
# Lightweight MSVC x64 RTTI TypeDescriptor demangler (stdlib only)
# ---------------------------------------------------------------------------

_SIMPLE_TYPES = {
    "X": "void",
    "D": "char",
    "C": "signed char",
    "E": "uint8_t",
    "F": "short",
    "G": "uint16_t",
    "H": "int",
    "I": "uint32_t",
    "J": "long",
    "K": "uint32_t",
    "M": "float",
    "N": "double",
    "O": "long double",
    "_N": "bool",
    "_J": "int64_t",
    "_K": "uint64_t",
    "_W": "wchar_t",
    "_S": "char16_t",
    "_U": "char32_t",
}


class _MsvcDemangler:
    """Compact recursive-descent demangler for MSVC `.?AV...@@` RTTI names."""

    def __init__(self, s: str) -> None:
        self.s = s
        self.pos = 0
        self.n = len(s)
        self.names: list[str] = []

    def peek(self, k: int = 1) -> str:
        return self.s[self.pos : self.pos + k]

    def read_until_at(self) -> str:
        idx = self.s.find("@", self.pos)
        if idx == -1:
            res = self.s[self.pos :]
            self.pos = self.n
            return res
        res = self.s[self.pos : idx]
        self.pos = idx + 1
        return res

    def parse_top(self) -> str:
        if self.s.startswith(".?AV") or self.s.startswith(".?AU"):
            self.pos = 4
        elif self.s.startswith(".?AW4"):
            self.pos = 5
        else:
            return self.s
        parts = self.parse_scope()
        if not parts:
            return self.s
        return "::".join(reversed(parts))

    def parse_scope(self, depth: int = 0) -> list[str]:
        if depth > 12:
            return []
        parts: list[str] = []
        while self.pos < self.n:
            ch = self.s[self.pos]
            if ch == "@":
                self.pos += 1
                break
            if self.s.startswith("?$", self.pos):
                parts.append(self.parse_template(depth + 1))
            elif self.s.startswith("?A", self.pos):
                seg = self.read_until_at()
                if seg.startswith("?A0x"):
                    parts.append("(anon)")
                else:
                    parts.append(seg)
            elif ch == "?":
                seg = self.read_until_at()
                if seg.startswith("?$"):
                    parts.append(seg[2:])
                elif seg.startswith("?_C"):
                    parts.append("string")
                else:
                    parts.append(seg)
            else:
                seg = self.read_until_at()
                if seg:
                    parts.append(seg)
        return parts

    def parse_template(self, depth: int) -> str:
        if depth > 10:
            return "<...>"
        self.pos += 2  # skip ?$
        name = self.read_until_at()
        if not name:
            return "<...>"
        args: list[str] = []
        saved_names = self.names[:]
        while self.pos < self.n and self.s[self.pos] != "@":
            t = self.parse_template_arg(depth + 1)
            if t is None:
                break
            args.append(t)
            if len(args) >= 16:
                args.append("...")
                break
        if self.pos < self.n and self.s[self.pos] == "@":
            self.pos += 1
        self.names = saved_names
        if not args:
            return name
        return f"{name}<{', '.join(args)}>"

    def parse_template_arg(self, depth: int) -> Optional[str]:
        if depth > 10 or self.pos >= self.n:
            return None
        ch = self.s[self.pos]
        if ch == "@":
            return None
        # Numeric non-type template arg: $0...
        if self.s.startswith("$0", self.pos):
            self.pos += 2
            if self.pos < self.n and self.s[self.pos] == "?":
                self.pos += 1
                neg = "-"
            else:
                neg = ""
            if self.pos < self.n and self.s[self.pos].isdigit():
                d = self.s[self.pos]
                self.pos += 1
                return f"{neg}{int(d) + 1}"
            # Encoded hex nibbles A-P terminated by @
            val = 0
            while self.pos < self.n and "A" <= self.s[self.pos] <= "P":
                val = (val << 4) | (ord(self.s[self.pos]) - ord("A"))
                self.pos += 1
            if self.pos < self.n and self.s[self.pos] == "@":
                self.pos += 1
            return f"{neg}{val}"
        if self.s.startswith("$S", self.pos):
            self.pos += 2
            return ""
        # Back-reference digit
        if ch.isdigit():
            self.pos += 1
            idx = int(ch)
            if idx < len(self.names):
                return self.names[idx]
            return f"T{idx}"
        # Pointer / reference prefixes
        if ch == "P" or ch == "Q":
            if self.s.startswith("PEAV", self.pos) or self.s.startswith("PEAU", self.pos):
                self.pos += 4
                inner = "::".join(reversed(self.parse_scope(depth + 1)))
                return f"{inner}*"
            if self.s.startswith("PEBV", self.pos) or self.s.startswith("PEBU", self.pos):
                self.pos += 4
                inner = "::".join(reversed(self.parse_scope(depth + 1)))
                return f"const {inner}*"
            if self.s.startswith("PEAX", self.pos):
                self.pos += 4
                return "void*"
            if self.s.startswith("PEBX", self.pos):
                self.pos += 4
                return "const void*"
            if self.s.startswith("PEAD", self.pos):
                self.pos += 4
                return "char*"
            if self.s.startswith("PEBD", self.pos):
                self.pos += 4
                return "const char*"
            if self.s.startswith("PEA", self.pos):
                self.pos += 3
                inner = self.parse_template_arg(depth + 1) or "void"
                return f"{inner}*"
            if self.s.startswith("PEB", self.pos):
                self.pos += 3
                inner = self.parse_template_arg(depth + 1) or "void"
                return f"const {inner}*"
            self.pos += 1
            return "*"
        if ch == "A":
            if self.s.startswith("AEAV", self.pos) or self.s.startswith("AEAU", self.pos):
                self.pos += 4
                inner = "::".join(reversed(self.parse_scope(depth + 1)))
                return f"{inner}&"
            if self.s.startswith("AEBV", self.pos) or self.s.startswith("AEBU", self.pos):
                self.pos += 4
                inner = "::".join(reversed(self.parse_scope(depth + 1)))
                return f"const {inner}&"
            self.pos += 1
            return "&"
        # Class / struct / union / enum
        if ch in ("V", "U", "T"):
            self.pos += 1
            inner = "::".join(reversed(self.parse_scope(depth + 1)))
            if inner:
                self.names.append(inner)
            return inner or "class"
        if self.s.startswith("W4", self.pos):
            self.pos += 2
            inner = "::".join(reversed(self.parse_scope(depth + 1)))
            if inner:
                self.names.append(inner)
            return inner or "enum"
        # 2-char primitives
        two = self.peek(2)
        if two in _SIMPLE_TYPES:
            self.pos += 2
            return _SIMPLE_TYPES[two]
        # 1-char primitives
        if ch in _SIMPLE_TYPES:
            self.pos += 1
            return _SIMPLE_TYPES[ch]
        # Fallback: bail cleanly so outer loop doesn't get desynced
        return None


_DEMANGLE_CACHE: dict[bytes, str] = {}


def demangle_rtti_name(raw: bytes) -> str:
    cached = _DEMANGLE_CACHE.get(raw)
    if cached is not None:
        return cached
    try:
        s = raw.decode("ascii", errors="replace")
    except Exception:
        s = ""
    if s.startswith((".?AV", ".?AU", ".?AW4")) and "@@" in s:
        try:
            out = _MsvcDemangler(s).parse_top()
        except Exception:
            out = s
    else:
        out = s
    # Keep extremely long STL template names concise while preserving identity
    if len(out) > 160:
        out = out[:157] + "..."
    _DEMANGLE_CACHE[raw] = out
    return out


def make_slug(binary_name: str, used: set[str]) -> str:
    base = re.sub(r"\.(dll|exe|so|dylib)$", "", (binary_name or "unknown").strip(), flags=re.IGNORECASE)
    slug = re.sub(r"[^a-z0-9]+", "_", base.lower()).strip("_") or "unknown"
    candidate = slug
    i = 2
    while candidate in used:
        candidate = f"{slug}_{i}"
        i += 1
    used.add(candidate)
    return candidate


def extract_vtables(path: Path) -> list[tuple[str, str, int, list[str], list[int]]]:
    """Extract all primary (offset == 0) MSVC x64 RTTI vtables from a PE32+ binary."""
    data = path.read_bytes()
    pe = PEImage(data)
    if not pe.exec_va_ranges or not pe.col_va_ranges:
        return []

    image_base = pe.image_base
    min_col = pe.min_col_va
    max_col = pe.max_col_va
    min_exec = pe.min_exec_va
    max_exec = pe.max_exec_va

    td_name_cache: dict[int, Optional[str]] = {}
    col_cache: dict[int, Optional[tuple[str, list[str]]]] = {}

    def get_td_name(td_rva: int) -> Optional[str]:
        if td_rva in td_name_cache:
            return td_name_cache[td_rva]
        raw = pe.read_cstr_rva(td_rva + 16, 512)
        if not raw or not raw.startswith((b".?AV", b".?AU")):
            td_name_cache[td_rva] = None
            return None
        name = demangle_rtti_name(raw)
        td_name_cache[td_rva] = name
        return name

    def validate_col(col_rva: int) -> Optional[tuple[str, list[str]]]:
        if col_rva in col_cache:
            return col_cache[col_rva]
        off = pe.rva_to_off(col_rva)
        if off is None or off + 24 > len(data):
            col_cache[col_rva] = None
            return None
        sig, offset, cd_offset, td_rva, chd_rva, p_self = struct.unpack_from("<IIIIII", data, off)
        # sig == 1 is x64 RVA-based COL; pSelf must equal its own RVA; offset == 0 is primary vtable
        if sig != 1 or p_self != col_rva or offset != 0 or cd_offset != 0:
            col_cache[col_rva] = None
            return None
        cls_name = get_td_name(td_rva)
        if not cls_name:
            col_cache[col_rva] = None
            return None

        bases: list[str] = []
        chd_off = pe.rva_to_off(chd_rva)
        if chd_off is not None and chd_off + 16 <= len(data):
            chd_sig, _chd_attr, num_bases, base_arr_rva = struct.unpack_from("<IIII", data, chd_off)
            if chd_sig == 0 and 0 < num_bases <= 64:
                arr_off = pe.rva_to_off(base_arr_rva)
                if arr_off is not None and arr_off + num_bases * 4 <= len(data):
                    seen: set[str] = {cls_name}
                    for bi in range(num_bases):
                        bcd_rva = struct.unpack_from("<I", data, arr_off + bi * 4)[0]
                        bcd_off = pe.rva_to_off(bcd_rva)
                        if bcd_off is None or bcd_off + 28 > len(data):
                            continue
                        b_td_rva = struct.unpack_from("<I", data, bcd_off)[0]
                        b_name = get_td_name(b_td_rva)
                        if b_name and b_name not in seen:
                            seen.add(b_name)
                            bases.append(b_name)
                            if len(bases) >= 16:
                                break

        res = (cls_name, bases)
        col_cache[col_rva] = res
        return res

    # Scan readable non-executable sections (.rdata, etc.) for (col_va, slot0_va) pairs
    results: list[tuple[str, str, int, list[str], list[int]]] = []
    seen_vtable_rvas: set[int] = set()
    max_slots = 1024

    for sec in pe.data_sections:
        if sec.name == ".pdata" or sec.name == ".rsrc" or sec.name == ".reloc":
            continue
        raw_len = (sec.raw_size // 8) * 8
        if raw_len < 16 or sec.raw_ptr + raw_len > len(data):
            continue
        qwords = array.array("Q")
        qwords.frombytes(memoryview(data)[sec.raw_ptr : sec.raw_ptr + raw_len])
        if sys.byteorder != "little":
            qwords.byteswap()
        n_q = len(qwords)
        sec_rva = sec.rva

        for i in range(n_q - 1):
            col_va = qwords[i]
            if col_va < min_col or col_va >= max_col:
                continue
            slot0_va = qwords[i + 1]
            if slot0_va < min_exec or slot0_va >= max_exec:
                continue
            if not pe.is_col_va(col_va) or not pe.is_exec_va(slot0_va):
                continue

            col_rva = col_va - image_base
            info = validate_col(col_rva)
            if info is None:
                continue

            vtable_rva = sec_rva + (i + 1) * 8
            if vtable_rva in seen_vtable_rvas:
                continue
            seen_vtable_rvas.add(vtable_rva)

            slots: list[int] = []
            j = i + 1
            limit = min(n_q, i + 1 + max_slots)
            while j < limit:
                fn_va = qwords[j]
                if fn_va < min_exec or fn_va >= max_exec or not pe.is_exec_va(fn_va):
                    break
                slots.append(fn_va - image_base)
                j += 1

            if not slots:
                continue
            cls_name, bases = info
            results.append((cls_name, f"0x{vtable_rva:08X}", len(slots), bases, slots))

    # Deterministic sort by class name, then vtable RVA
    results.sort(key=lambda r: (r[0].lower(), r[1]))
    return results


def build_db(archive_dir: Path, out_dir: Path, build_id: str) -> int:
    if not archive_dir.is_dir():
        raise FileNotFoundError(f"Archive directory not found: {archive_dir}")

    dll_paths = sorted(
        (p for p in archive_dir.iterdir() if p.is_file() and p.suffix.lower() == ".dll"),
        key=lambda p: p.name.lower(),
    )
    if not dll_paths:
        raise FileNotFoundError(f"No .dll files found in {archive_dir}")

    out_dir.mkdir(parents=True, exist_ok=True)
    for old_file in out_dir.glob("*.json"):
        old_file.unlink()

    used_slugs: set[str] = set()
    slug_map = {p.name: make_slug(p.name, used_slugs) for p in dll_paths}

    modules_meta: list[dict[str, object]] = []
    total_vtables = 0
    total_slots = 0
    total_bytes = 0
    t0 = time.perf_counter()

    for p in dll_paths:
        t1 = time.perf_counter()
        try:
            vtables = extract_vtables(p)
        except Exception as exc:
            print(f"[WARN] {p.name}: skipped ({exc})", file=sys.stderr)
            continue

        if not vtables:
            print(f"[SKIP] {p.name}: 0 RTTI vtables ({(time.perf_counter() - t1)*1000:.0f} ms)")
            continue

        slug = slug_map[p.name]
        mod_slots = sum(v[2] for v in vtables)
        payload = {
            "module": p.name,
            "slug": slug,
            "vtables": [
                [cls_name, rva_hex, slot_cnt, bases, slots]
                for cls_name, rva_hex, slot_cnt, bases, slots in vtables
            ],
        }
        encoded = json.dumps(payload, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
        shard_path = out_dir / f"{slug}.json"
        shard_path.write_bytes(encoded)
        size_bytes = len(encoded)
        total_bytes += size_bytes
        total_vtables += len(vtables)
        total_slots += mod_slots

        modules_meta.append({
            "name": p.name,
            "slug": slug,
            "count": len(vtables),
            "slots": mod_slots,
            "size_kb": round(size_bytes / 1024.0, 1),
        })
        print(
            f"[OK]   {p.name:30s} {len(vtables):6,d} vtables  {mod_slots:8,d} slots  "
            f"{size_bytes/1024:7.1f} KB  ({(time.perf_counter() - t1)*1000:.0f} ms)"
        )

    modules_meta.sort(key=lambda m: (-int(m["count"]), str(m["name"]).lower()))

    index_payload = {
        "build_id": build_id,
        "total_vtables": total_vtables,
        "total_slots": total_slots,
        "modules": modules_meta,
    }
    index_encoded = json.dumps(index_payload, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
    (out_dir / "index.json").write_bytes(index_encoded)
    total_bytes += len(index_encoded)

    elapsed = time.perf_counter() - t0
    print()
    print(f"Build ID:      {build_id}")
    print(f"Modules:       {len(modules_meta)} with RTTI vtables (of {len(dll_paths)} DLLs scanned)")
    print(f"Total VTables: {total_vtables:,}")
    print(f"Total Slots:   {total_slots:,}")
    print(f"Total Size:    {total_bytes:,} bytes ({total_bytes / 1048576:.2f} MB)")
    print(f"Elapsed:       {elapsed:.2f} s")
    return 0


def main() -> int:
    repo_root = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description="Build sharded MSVC x64 RTTI VTable database.")
    parser.add_argument(
        "--archive",
        type=Path,
        default=repo_root / "versions" / "archive" / "2026-12-16_27459479",
        help="Directory containing CS2 PE32+ DLLs",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=repo_root / "docs" / "api" / "v1" / "vtables",
        help="Output directory for sharded JSON files",
    )
    parser.add_argument(
        "--build-id",
        type=str,
        default="27459479",
        help="Build ID recorded in index.json",
    )
    args = parser.parse_args()
    return build_db(args.archive, args.output, args.build_id)


if __name__ == "__main__":
    raise SystemExit(main())
