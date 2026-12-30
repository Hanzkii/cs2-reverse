#!/usr/bin/env python3
"""
build_network_meta.py — Extract CS2 Network Replication Metadata overrides
from client.dll and server.dll into docs/api/v1/schemas/network_meta.json.

Strict binary provenance (CS2 Build 27459479, x64 PE64 static analysis only):
  Retail CS2 strips literal "MNetwork*" attribute name strings from client.dll
  and server.dll SchemaClassFieldData_t metadata arrays. Instead, per-field
  network replication overrides are emitted inline via:
    - client.dll:
        GetOrCreateFieldDesc(g_ClassNetDesc*, const char* fieldName) @ 0x1801c8460
        AddStringToVector(CUtlVector<CUtlString>*, const char* str)  @ 0x180180ec0
    - server.dll:
        GetOrCreateFieldDesc(g_ClassNetDesc*, const char* fieldName) @ 0x180186da0
        AddStringToVector(CUtlVector<CUtlString>*, const char* str)  @ 0x18017f670

  Verified NetworkFieldDescriptor struct writes (returned in rax / saved in rbx):
    +0x68: const char*              serializer       (MNetworkSerializer)
    +0x70: const char*              encoder          (MNetworkEncoder)
    +0x98: uint8_t                  priority         (MNetworkPriority)
    +0xa8: CUtlVector<CUtlString>   user_groups      (MNetworkUserGroup)
    +0xc0: CUtlVector<CUtlString>   change_callbacks (MNetworkChangeCallback)

  Verified SetQuantize helper writes:
    - client.dll @ 0x180305d40
    - server.dll @ 0x1802190b0
    +0xf0: uint32_t                 bit_count        (MNetworkBitCount)
    +0xf4: uint32_t                 encode_flags     (MNetworkEncodeFlags)
    +0xfc: float                    min_value        (MNetworkMinValue)
    +0x100: float                   max_value        (MNetworkMaxValue)
    +0x108: uint8_t                 has_range        (bool dl arg)

  Class mapping is joined strictly against docs/api/v1/schemas/<mod>.json
  (declared fields first, then inheritance-chain fallback). Ambiguous globals
  with multiple equally valid candidates are NOT guessed.

Zero third-party dependencies (Python stdlib only). Zero absolute local paths.
"""

from __future__ import annotations

import argparse
import json
import re
import struct
import sys
from collections import defaultdict
from pathlib import Path
from typing import Any, Dict, List, Optional, Set, Tuple

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_ARCHIVE = ROOT / "versions" / "archive" / "2026-12-16_27459479"
SCHEMAS_DIR = ROOT / "docs" / "api" / "v1" / "schemas"
OUT_PATH = SCHEMAS_DIR / "network_meta.json"

TARGETS = [
    {
        "module": "client",
        "dll": "client.dll",
        "schema_json": "client.json",
        "get_field_desc_va": 0x1801C8460,
        "add_vec_str_va": 0x180180EC0,
        "set_quantize_va": 0x180305D40,
    },
    {
        "module": "server",
        "dll": "server.dll",
        "schema_json": "server.json",
        "get_field_desc_va": 0x180186DA0,
        "add_vec_str_va": 0x18017F670,
        "set_quantize_va": 0x1802190B0,
    },
]

# mov [rax+disp8], reg64  -> (modrm, lea_src_bytes)
MOV_RAX_REG64 = {
    0x48: b"\x48\x8d\x0d",  # rcx
    0x50: b"\x48\x8d\x15",  # rdx
    0x58: b"\x48\x8d\x1d",  # rbx
    0x40: b"\x48\x8d\x05",  # rax
}

# mov rdx, reg64 -> preceding lea reg64, [rip+disp32]
MOV_RDX_SRC_MAP = {
    b"\x49\x8b\xd4": b"\x4c\x8d\x25",  # r12
    b"\x49\x8b\xd5": b"\x4c\x8d\x2d",  # r13
    b"\x49\x8b\xd6": b"\x4c\x8d\x35",  # r14
    b"\x49\x8b\xd7": b"\x4c\x8d\x3d",  # r15
    b"\x48\x8b\xd6": b"\x48\x8d\x35",  # rsi
    b"\x48\x8b\xd7": b"\x48\x8d\x3d",  # rdi
    b"\x48\x8b\xd3": b"\x48\x8d\x1d",  # rbx
    b"\x48\x8b\xd5": b"\x48\x8d\x2d",  # rbp
}

IDENT_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_.:-]*$")


class PE64:
    """Minimal read-only PE32+ reader (stdlib only)."""

    def __init__(self, path: Path) -> None:
        self.path = path
        self.data = path.read_bytes()
        self.size = len(self.data)
        e_lfanew = struct.unpack_from("<I", self.data, 0x3C)[0]
        if self.data[e_lfanew : e_lfanew + 4] != b"PE\x00\x00":
            raise ValueError(f"Not a valid PE file: {path.name}")
        num_sec = struct.unpack_from("<H", self.data, e_lfanew + 6)[0]
        opt_size = struct.unpack_from("<H", self.data, e_lfanew + 20)[0]
        opt_off = e_lfanew + 24
        self.image_base = struct.unpack_from("<Q", self.data, opt_off + 24)[0]
        self.sections: List[Tuple[str, int, int, int, int]] = []
        sec_off = opt_off + opt_size
        for _ in range(num_sec):
            name = self.data[sec_off : sec_off + 8].rstrip(b"\x00").decode("ascii", "ignore")
            vsize, rva, rsize, roff = struct.unpack_from("<IIII", self.data, sec_off + 8)
            self.sections.append((name, rva, vsize, roff, rsize))
            sec_off += 40
        self._cstr_cache: Dict[int, str] = {}

    def get_section(self, name: str) -> Tuple[str, int, int, int, int]:
        for sec in self.sections:
            if sec[0] == name:
                return sec
        raise ValueError(f"Section {name} not found in {self.path.name}")

    def va_to_off(self, va: int) -> Optional[int]:
        if va < self.image_base:
            return None
        rva = va - self.image_base
        for _name, srva, vsize, roff, rsize in self.sections:
            span = max(vsize, rsize)
            if srva <= rva < srva + span:
                rel = rva - srva
                if rel < rsize:
                    off = roff + rel
                    if off < self.size:
                        return off
                return None
        return None

    def read_cstr(self, va: int, max_len: int = 160) -> str:
        if va == 0:
            return ""
        cached = self._cstr_cache.get(va)
        if cached is not None:
            return cached
        off = self.va_to_off(va)
        if off is None:
            return ""
        end = self.data.find(b"\x00", off, min(self.size, off + max_len))
        if end == -1 or end == off:
            return ""
        raw = self.data[off:end]
        for b in raw:
            if b < 0x20 or b >= 0x7F:
                return ""
        s = raw.decode("ascii")
        if len(self._cstr_cache) < 200000:
            self._cstr_cache[va] = s
        return s


def _last_lea_cstr(pe: PE64, buf: bytes, buf_base_va: int, pat: bytes) -> str:
    hits = list(re.finditer(re.escape(pat), buf))
    for m in reversed(hits):
        mp = m.start()
        if mp + 7 <= len(buf):
            disp = struct.unpack_from("<i", buf, mp + 3)[0]
            s = pe.read_cstr(buf_base_va + mp + 7 + disp, 128)
            if s:
                return s
    return ""


def _clean_float(val: Optional[float]) -> Optional[float]:
    if val is None:
        return None
    if not (-1e30 < val < 1e30):
        return None
    if val == 0.0:
        return 0.0
    r = round(val, 5)
    return int(r) if r == int(r) and abs(r) < 1e9 else r


def _decode_r8d(buf: bytes) -> Optional[int]:
    hits = list(re.finditer(rb"\x41\xb8(.{4})", buf, re.DOTALL))
    if hits:
        return struct.unpack_from("<I", hits[-1].group(1), 0)[0]
    if b"\x45\x33\xc0" in buf or b"\x45\x31\xc0" in buf:
        return 0
    return None


def _decode_r9d(buf: bytes) -> Optional[int]:
    best_pos = -1
    best_val: Optional[int] = None
    for m in re.finditer(rb"\x41\xb9(.{4})", buf, re.DOTALL):
        if m.start() > best_pos:
            best_pos = m.start()
            best_val = struct.unpack_from("<I", m.group(1), 0)[0]
    for m in re.finditer(rb"\x45\x33\xc9", buf):
        if m.start() > best_pos:
            best_pos = m.start()
            best_val = 0
    return best_val


def _decode_xmm_stack(pe: PE64, buf: bytes, base_va: int, stack_off: int) -> Optional[float]:
    pat = rb"\xf3\x0f\x11([\x44\x4c\x54\x5c\x64\x6c\x74\x7c])\x24" + re.escape(bytes([stack_off]))
    hits = list(re.finditer(pat, buf))
    if not hits:
        return None
    m = hits[-1]
    xmm_idx = (m.group(1)[0] - 0x44) >> 3
    prefix = buf[: m.start()]
    best_pos = -1
    best_val: Optional[float] = None
    modrm_movss = 0x05 + (xmm_idx << 3)
    for mm in re.finditer(rb"\xf3\x0f\x10" + re.escape(bytes([modrm_movss])) + rb"(.{4})", prefix, re.DOTALL):
        if mm.start() > best_pos:
            disp = struct.unpack_from("<i", mm.group(1), 0)[0]
            target_va = base_va + mm.start() + 8 + disp
            off = pe.va_to_off(target_va)
            if off is not None and off + 4 <= pe.size:
                best_val = struct.unpack_from("<f", pe.data, off)[0]
                best_pos = mm.start()
    modrm_xorps = 0xC0 + (xmm_idx * 9)
    for mm in re.finditer(rb"\x0f\x57" + re.escape(bytes([modrm_xorps])), prefix):
        if mm.start() > best_pos:
            best_val = 0.0
            best_pos = mm.start()
    return best_val


def _collect_global_class_hints(
    pe: PE64,
    t_bytes: bytes,
    t_rva: int,
    t_base_va: int,
    g_va: int,
    candidates: Set[str],
) -> Set[str]:
    g_rva = g_va - pe.image_base
    found: Set[str] = set()
    for m in re.finditer(rb"\x48\x8d[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]", t_bytes):
        mp = m.start()
        if mp + 7 <= len(t_bytes):
            disp = struct.unpack_from("<i", t_bytes, mp + 3)[0]
            if t_rva + mp + 7 + disp == g_rva:
                lo = max(0, mp - 0x80)
                hi = min(len(t_bytes), mp + 0x100)
                win = t_bytes[lo:hi]
                win_va = t_base_va + lo
                for lm in re.finditer(rb"(?:\x48|\x4c)\x8d[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]", win):
                    lp = lm.start()
                    if lp + 7 <= len(win):
                        ldisp = struct.unpack_from("<i", win, lp + 3)[0]
                        s = pe.read_cstr(win_va + lp + 7 + ldisp, 128)
                        if s in candidates:
                            found.add(s)
    return found


def _resolve_global_to_class(
    fnames: Set[str],
    declared_by_field: Dict[str, Set[str]],
    classes: Dict[str, Any],
    candidates_out: Optional[List[Set[str]]] = None,
) -> Optional[str]:
    if not fnames:
        return None

    # 1. Exact declared-field intersection
    cand_sets = [declared_by_field[fn] for fn in fnames if declared_by_field.get(fn)]
    if cand_sets:
        inter = set.intersection(*cand_sets)
        if len(inter) == 1:
            return next(iter(inter))
        if len(inter) > 1:
            if candidates_out is not None:
                candidates_out.append(inter)
            return None

    # 2. Fallback: allow base-class inherited fields (walk up to 8 ancestors)
    inherited_sets: List[Set[str]] = []
    for cname, cdata in classes.items():
        # only consider classes that declare at least one field in fnames
        cfields = {f["n"] for f in cdata.get("fields", [])}
        if not (cfields & fnames):
            continue
        all_fields = set(cfields)
        cur = cdata.get("base", "")
        depth = 0
        while cur and cur in classes and depth < 8:
            base_data = classes[cur]
            for f in base_data.get("fields", []):
                all_fields.add(f["n"])
            cur = base_data.get("base", "")
            depth += 1
        if fnames.issubset(all_fields):
            inherited_sets.append({cname})

    if len(inherited_sets) == 1:
        return next(iter(inherited_sets[0]))
    return None


def extract_module(archive_dir: Path, cfg: Dict[str, Any]) -> Tuple[Dict[str, Dict[str, Any]], Dict[str, int]]:
    dll_path = archive_dir / cfg["dll"]
    schema_path = SCHEMAS_DIR / cfg["schema_json"]
    if not dll_path.exists():
        raise FileNotFoundError(f"Missing binary: {dll_path}")
    if not schema_path.exists():
        raise FileNotFoundError(f"Missing schema shard: {schema_path}")

    pe = PE64(dll_path)
    schema = json.loads(schema_path.read_text(encoding="utf-8"))
    classes = schema.get("classes", {})
    declared_by_field: Dict[str, Set[str]] = defaultdict(set)
    for cname, cdata in classes.items():
        for f in cdata.get("fields", []):
            declared_by_field[f["n"]].add(cname)

    _sname, t_rva, _t_vsize, t_roff, t_rsize = pe.get_section(".text")
    t_bytes = pe.data[t_roff : t_roff + t_rsize]
    t_base_va = pe.image_base + t_rva

    get_rva = cfg["get_field_desc_va"] - pe.image_base
    add_rva = cfg["add_vec_str_va"] - pe.image_base
    setq_rva = cfg["set_quantize_va"] - pe.image_base

    # Locate all direct rel32 calls to GetOrCreateFieldDesc
    calls: List[Tuple[int, int]] = []
    for m in re.finditer(rb"\xe8", t_bytes):
        p = m.start()
        if p + 5 <= len(t_bytes):
            disp = struct.unpack_from("<i", t_bytes, p + 1)[0]
            if t_rva + p + 5 + disp == get_rva:
                calls.append((p, t_base_va + p))

    by_global: Dict[int, Dict[str, Dict[str, Any]]] = defaultdict(lambda: defaultdict(dict))
    unresolved_calls = 0

    for idx_c, (p, va) in enumerate(calls):
        wb = t_bytes[max(0, p - 0x40) : p]
        wb_base = va - len(wb)

        # g_ClassNetDesc pointer passed in rcx
        g_va: Optional[int] = None
        for m in re.finditer(rb"\x48\x8d\x0d", wb):
            mp = m.start()
            if mp + 7 <= len(wb):
                disp = struct.unpack_from("<i", wb, mp + 3)[0]
                g_va = wb_base + mp + 7 + disp

        # fieldName passed in rdx
        fname = _last_lea_cstr(pe, wb, wb_base, b"\x48\x8d\x15")
        if not fname:
            wb_long = t_bytes[max(0, p - 0x180) : p]
            wl_base = va - len(wb_long)
            tail = wb[-24:]
            for mov_seq, src_lea in MOV_RDX_SRC_MAP.items():
                if mov_seq in tail:
                    cand = _last_lea_cstr(pe, wb_long, wl_base, src_lea)
                    if cand:
                        fname = cand
                        break

        if g_va is None or not fname or not IDENT_RE.match(fname):
            unresolved_calls += 1
            continue

        # Parse inline descriptor writes up to next call site (max 0x70 bytes)
        next_end = p + 0x70
        if idx_c + 1 < len(calls):
            next_end = min(next_end, calls[idx_c + 1][0])
        wa = t_bytes[p + 5 : next_end]
        wa_base = va + 5
        entry = by_global[g_va][fname]

        # 1. serializer (+0x68) & encoder (+0x70)
        for m in re.finditer(rb"\x48\x89([\x40\x48\x50\x58])([\x68\x70])", wa):
            mp = m.start()
            modrm = m.group(1)[0]
            off_byte = m.group(2)[0]
            lea_pat = MOV_RAX_REG64.get(modrm)
            if not lea_pat:
                continue
            s = _last_lea_cstr(pe, wa[:mp], wa_base, lea_pat)
            if not s:
                s = _last_lea_cstr(pe, wb, wb_base, lea_pat)
            if s:
                entry["ser" if off_byte == 0x68 else "enc"] = s

        # 2. priority (+0x98)
        for m in re.finditer(rb"\xc6\x80\x98\x00\x00\x00(.)", wa, re.DOTALL):
            entry["p"] = m.group(1)[0]

        # 3. user_groups (+0xa8) & change_callbacks (+0xc0)
        for m in re.finditer(rb"\x48\x8d\x8b([\xa8\xc0])\x00\x00\x00", wa):
            mp = m.start()
            vec_off = m.group(1)[0]
            if mp + 12 <= len(wa) and wa[mp + 7] == 0xE8:
                cdisp = struct.unpack_from("<i", wa, mp + 8)[0]
                if t_rva + (p + 5) + mp + 12 + cdisp == add_rva:
                    s = _last_lea_cstr(pe, wa[:mp], wa_base, b"\x48\x8d\x15")
                    if s:
                        key = "ug" if vec_off == 0xA8 else "cb"
                        lst = entry.setdefault(key, [])
                        if s not in lst:
                            lst.append(s)

        # 4. SetQuantize: bit_count (+0xf0), encode_flags (+0xf4), min (+0xfc), max (+0x100)
        for m in re.finditer(rb"\xe8", wa):
            mp = m.start()
            if mp + 5 <= len(wa):
                cdisp = struct.unpack_from("<i", wa, mp + 1)[0]
                if t_rva + (p + 5) + mp + 5 + cdisp == setq_rva:
                    sub = wa[:mp]
                    bc = _decode_r8d(sub)
                    if bc is None:
                        bc = _decode_r8d(wb)
                    ef = _decode_r9d(sub)
                    if ef is None:
                        ef = _decode_r9d(wb)
                    ctx_start = max(0, p - 0x240)
                    ctx = t_bytes[ctx_start : p + 5 + mp]
                    ctx_base = pe.image_base + t_rva + ctx_start
                    mn = _clean_float(_decode_xmm_stack(pe, ctx, ctx_base, 0x20))
                    mx = _clean_float(_decode_xmm_stack(pe, ctx, ctx_base, 0x28))
                    if bc is not None and 0 < bc <= 64:
                        entry["bc"] = bc
                    if ef is not None:
                        entry["ef"] = ef
                    if mn is not None:
                        entry["min"] = mn
                    if mx is not None:
                        entry["max"] = mx

    # Map globals -> exact schema class names
    out_classes: Dict[str, Dict[str, Any]] = {}
    stats = {
        "calls": len(calls),
        "unresolved_calls": unresolved_calls,
        "globals_total": len(by_global),
        "globals_matched": 0,
        "globals_unmatched": 0,
        "globals_empty": 0,
        "classes": 0,
        "fields": 0,
        "ser": 0,
        "enc": 0,
        "p": 0,
        "ug": 0,
        "cb": 0,
        "q": 0,
    }

    pending_ambig: List[Tuple[int, Dict[str, Dict[str, Any]], Set[str]]] = []
    claimed_classes: Set[str] = set()

    def _merge_class(cls_name: str, clean_fields: Dict[str, Dict[str, Any]]) -> None:
        dst = out_classes.setdefault(cls_name, {})
        for fn, meta in sorted(clean_fields.items()):
            cur = dst.setdefault(fn, {})
            for skey in ("ser", "enc", "p", "bc", "ef", "min", "max"):
                if skey in meta and skey not in cur:
                    cur[skey] = meta[skey]
            for list_key in ("ug", "cb"):
                if list_key in meta:
                    lst = cur.setdefault(list_key, [])
                    for item in meta[list_key]:
                        if item not in lst:
                            lst.append(item)

    # Pass 1: exact unique matches
    for g_va, fdict in sorted(by_global.items()):
        clean_fields = {fn: meta for fn, meta in fdict.items() if meta}
        if not clean_fields:
            stats["globals_empty"] += 1
            continue
        cands_out: List[Set[str]] = []
        cls_name = _resolve_global_to_class(set(fdict.keys()), declared_by_field, classes, cands_out)
        if cls_name:
            stats["globals_matched"] += 1
            claimed_classes.add(cls_name)
            _merge_class(cls_name, clean_fields)
        elif cands_out:
            hints = _collect_global_class_hints(pe, t_bytes, t_rva, t_base_va, g_va, cands_out[0])
            pending_ambig.append((g_va, clean_fields, hints))
        else:
            stats["globals_unmatched"] += 1

    # Pass 2: resolve ambiguous globals via verified XREF class-name string hints
    # (peel strictly-unique hints first, then remaining unclaimed hint)
    unresolved_ambig = list(pending_ambig)
    while unresolved_ambig:
        progressed = False
        next_round: List[Tuple[int, Dict[str, Dict[str, Any]], Set[str]]] = []
        for g_va, clean_fields, hints in unresolved_ambig:
            avail = hints - claimed_classes
            if len(avail) == 1:
                cls_name = next(iter(avail))
                stats["globals_matched"] += 1
                claimed_classes.add(cls_name)
                _merge_class(cls_name, clean_fields)
                progressed = True
            else:
                next_round.append((g_va, clean_fields, hints))
        unresolved_ambig = next_round
        if not progressed:
            break
    stats["globals_unmatched"] += len(unresolved_ambig)

    stats["classes"] = len(out_classes)
    for _cname, fdict in out_classes.items():
        stats["fields"] += len(fdict)
        for _fn, meta in fdict.items():
            if "ser" in meta:
                stats["ser"] += 1
            if "enc" in meta:
                stats["enc"] += 1
            if "p" in meta:
                stats["p"] += 1
            if "ug" in meta:
                stats["ug"] += len(meta["ug"])
            if "cb" in meta:
                stats["cb"] += len(meta["cb"])
            if "bc" in meta or "ef" in meta or "min" in meta or "max" in meta:
                stats["q"] += 1

    # Sort classes alphabetically for deterministic output
    sorted_classes = {k: out_classes[k] for k in sorted(out_classes.keys())}
    return sorted_classes, stats


def main() -> int:
    parser = argparse.ArgumentParser(description="Extract CS2 Network Replication Metadata JSON.")
    parser.add_argument("--archive", type=Path, default=DEFAULT_ARCHIVE, help="Archive build directory")
    parser.add_argument("--out", type=Path, default=OUT_PATH, help="Output JSON path")
    args = parser.parse_args()

    build_id = args.archive.name.split("_")[-1] if "_" in args.archive.name else args.archive.name

    modules_out: Dict[str, Dict[str, Any]] = {}
    provenance_out: Dict[str, Dict[str, str]] = {}
    total_stats = defaultdict(int)

    for cfg in TARGETS:
        mod = cfg["module"]
        classes, st = extract_module(args.archive, cfg)
        modules_out[mod] = classes
        provenance_out[cfg["dll"]] = {
            "get_field_desc_va": hex(cfg["get_field_desc_va"]),
            "add_vec_str_va": hex(cfg["add_vec_str_va"]),
            "set_quantize_va": hex(cfg["set_quantize_va"]),
        }
        print(
            f"[{cfg['dll']}] calls={st['calls']} (unresolved={st['unresolved_calls']}) "
            f"globals={st['globals_matched']}/{st['globals_total']} (empty={st['globals_empty']} unm={st['globals_unmatched']}) "
            f"classes={st['classes']} fields={st['fields']} "
            f"ser={st['ser']} enc={st['enc']} p={st['p']} ug={st['ug']} cb={st['cb']} q={st['q']}"
        )
        for k in ("classes", "fields", "ser", "enc", "p", "ug", "cb", "q"):
            total_stats[k] += st[k]

    payload = {
        "build_id": build_id,
        "source": "client.dll & server.dll (inline NetworkFieldDescriptor & SetQuantize overrides)",
        "provenance": provenance_out,
        "stats": {
            "classes": total_stats["classes"],
            "fields": total_stats["fields"],
            "serializers": total_stats["ser"],
            "encoders": total_stats["enc"],
            "priorities": total_stats["p"],
            "user_groups": total_stats["ug"],
            "callbacks": total_stats["cb"],
            "quantized": total_stats["q"],
        },
        "modules": modules_out,
    }

    args.out.parent.mkdir(parents=True, exist_ok=True)
    text = json.dumps(payload, separators=(",", ":"), ensure_ascii=True)
    args.out.write_text(text, encoding="utf-8")
    kb = args.out.stat().st_size / 1024.0
    print(f"Wrote {args.out.relative_to(ROOT)} ({kb:.1f} KB)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
