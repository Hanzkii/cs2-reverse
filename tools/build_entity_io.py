#!/usr/bin/env python3
"""
build_entity_io.py — Extract CS2 Entity KeyValues, Inputs, and Outputs
from server.dll and client.dll into docs/api/v1/schemas/entity_io.json.

Strict binary provenance (CS2 Build 27459479, x64 PE64 static analysis only):
  1. Inputs & Outputs — parsed from `BaseDomain` *_API descriptor structs in `.data`:
       +0x08: const char* domain   ("BaseDomain")
       +0x10: uint32      flag     (1)
       +0x14: uint32      count    (number of 0x50-byte Input/Method entries)
       +0x18: InputDesc*  entries  (stride 0x50):
                +0x00: const char* fullName    (e.g. "CBaseEntity_API::Kill")
                +0x08: const char* displayName (e.g. "Kill")
                +0x10: const char* description
                +0x18: void*       handler1
                +0x20: void*       handler2
       +0x30: const char* apiName  (e.g. "CBaseEntity_API")
       +0x38: void*       regFn    (registers outputs via CALL [reg+0x30]:
                                    rdx = fieldName "m_On*",
                                    r8d = fieldOffset,
                                    r9  = outputName "On*")
  2. KeyValues — parsed from `InitDataMap` builder functions in `.text`
     (identifiable by the `datamap_t` epilogue & `0x38`-byte typedescription_t
     stack initializers writing fieldType, fieldName, fieldOffset, externalName).
  3. Type enrichment — joined strictly against existing SchemaSystem JSON shards
     (`docs/api/v1/schemas/server.json` & `client.json`) for exact field/output types.

Zero third-party dependencies (Python stdlib only). Zero absolute local paths.
"""

from __future__ import annotations

import json
import os
import re
import struct
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_ARCHIVE = ROOT / "versions" / "archive" / "2026-12-16_27459479"
SCHEMAS_DIR = ROOT / "docs" / "api" / "v1" / "schemas"
OUT_PATH = SCHEMAS_DIR / "entity_io.json"

# FieldType_t mapping (Source 2 CDataMap / typedescription_t)
FIELD_TYPE_NAMES = {
    0: "void",
    1: "float32",
    2: "string_t",
    3: "Vector",
    4: "Quaternion",
    5: "int32",
    6: "bool",
    7: "int16",
    8: "char",
    9: "Color",
    10: "embedded",
    11: "custom",
    12: "classptr",
    13: "EHANDLE",
    14: "Vector",
    15: "float32",
    16: "int32",
    17: "int32",
    18: "float32",
    19: "soundname",
    20: "inputfunc",
    21: "function",
    22: "VMatrix",
    23: "VMatrix",
    24: "matrix3x4_t",
    25: "interval_t",
    26: "modelindex",
    27: "materialindex",
    28: "Vector2D",
    29: "Vector4D",
    30: "uint32",
    31: "uint64",
    32: "int64",
    33: "bool",
    34: "uint8",
}

REGS_64 = [
    "rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi",
    "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15",
]

IDENT_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_.:-]*$")


class PE64:
    """Minimal read-only x64 PE parser (stdlib only)."""

    def __init__(self, path: Path) -> None:
        self.path = path
        self.data = path.read_bytes()
        e_lfanew = struct.unpack_from("<I", self.data, 0x3C)[0]
        if self.data[e_lfanew : e_lfanew + 4] != b"PE\x00\x00":
            raise ValueError(f"Not a valid PE file: {path.name}")
        num_sec = struct.unpack_from("<H", self.data, e_lfanew + 6)[0]
        opt_size = struct.unpack_from("<H", self.data, e_lfanew + 20)[0]
        opt_off = e_lfanew + 24
        self.image_base = struct.unpack_from("<Q", self.data, opt_off + 24)[0]
        sec_off = opt_off + opt_size
        self.sections: list[tuple[str, int, int, int, int]] = []
        self.sec_by_name: dict[str, tuple[str, int, int, int, int]] = {}
        for _ in range(num_sec):
            name = self.data[sec_off : sec_off + 8].rstrip(b"\x00").decode("ascii", "ignore")
            vsize, vaddr, rsize, roff = struct.unpack_from("<IIII", self.data, sec_off + 8)
            sec = (name, vaddr, vsize, roff, rsize)
            self.sections.append(sec)
            self.sec_by_name[name] = sec
            sec_off += 40
        self.max_va = self.image_base + max(vaddr + max(vsize, rsize) for _, vaddr, vsize, _, rsize in self.sections)
        self._cstr_cache: dict[int, str | None] = {}

    def rva_to_off(self, rva: int) -> int | None:
        for _, vaddr, vsize, roff, rsize in self.sections:
            if vaddr <= rva < vaddr + max(vsize, rsize):
                off = roff + (rva - vaddr)
                if 0 <= off < len(self.data):
                    return off
        return None

    def off_to_rva(self, off: int) -> int | None:
        for _, vaddr, _, roff, rsize in self.sections:
            if roff <= off < roff + rsize:
                return vaddr + (off - roff)
        return None

    def va_to_off(self, va: int) -> int | None:
        if va < self.image_base or va >= self.max_va:
            return None
        return self.rva_to_off(va - self.image_base)

    def is_in_section(self, va: int, sec_name: str) -> bool:
        sec = self.sec_by_name.get(sec_name)
        if not sec:
            return False
        _, vaddr, vsize, _, rsize = sec
        rva = va - self.image_base
        return vaddr <= rva < vaddr + max(vsize, rsize)

    def read_cstr(self, va: int, max_len: int = 128) -> str | None:
        if va in self._cstr_cache:
            return self._cstr_cache[va]
        off = self.va_to_off(va)
        if off is None:
            self._cstr_cache[va] = None
            return None
        end = self.data.find(b"\x00", off, min(len(self.data), off + max_len))
        if end == -1 or end == off:
            self._cstr_cache[va] = None
            return None
        raw = self.data[off:end]
        if any(b < 0x20 or b > 0x7E for b in raw):
            self._cstr_cache[va] = None
            return None
        s = raw.decode("ascii")
        self._cstr_cache[va] = s
        return s

    def find_str_vas(self, s: str) -> list[int]:
        needle = s.encode("ascii") + b"\x00"
        vas = []
        pos = 0
        while True:
            idx = self.data.find(needle, pos)
            if idx == -1:
                break
            if idx == 0 or self.data[idx - 1] == 0:
                rva = self.off_to_rva(idx)
                if rva is not None:
                    vas.append(self.image_base + rva)
            pos = idx + 1
        return vas

    def find_qword_refs(self, target_va: int, sec_name: str = ".data") -> list[int]:
        sec = self.sec_by_name.get(sec_name)
        if not sec:
            return []
        _, vaddr, _, roff, rsize = sec
        needle = struct.pack("<Q", target_va)
        chunk = self.data[roff : roff + rsize]
        refs = []
        pos = 0
        while True:
            idx = chunk.find(needle, pos)
            if idx == -1:
                break
            if idx % 8 == 0:
                refs.append(self.image_base + vaddr + idx)
            pos = idx + 8
        return refs


def load_schema_field_types(mod_slug: str) -> dict[str, dict[str, tuple[str, int]]]:
    """Load {className: {fieldName: (typeStr, offset)}} from SchemaSystem shard."""
    path = SCHEMAS_DIR / f"{mod_slug}.json"
    if not path.exists():
        return {}
    data = json.loads(path.read_text(encoding="utf-8"))
    out: dict[str, dict[str, tuple[str, int]]] = {}
    for cls_name, cls in data.get("classes", {}).items():
        fmap: dict[str, tuple[str, int]] = {}
        for f in cls.get("fields", []):
            fn = f.get("n", "")
            ft = f.get("t", "")
            fo = int(f.get("o", 0))
            if fn:
                fmap[fn] = (ft, fo)
        out[cls_name] = fmap
    return out


def parse_outputs_from_reg_fn(pe: PE64, reg_fn_va: int, max_len: int = 0x1000) -> list[tuple[str, str, int]]:
    """
    Parse entity Output registrations from a BaseDomain `regFn`.
    Pattern observed in CS2 Build 27459479 (server.dll / client.dll):
      LEA rdx, "m_On*"
      MOV r8d, <offset>
      LEA r9,  "On*"
      CALL [reg+0x30]
    Stops at the next CALL [reg+0x20] (which begins the next class) or RET.
    """
    off = pe.va_to_off(reg_fn_va)
    if off is None:
        return []
    chunk = pe.data[off : min(len(pe.data), off + max_len)]
    outputs: list[tuple[str, str, int]] = []
    seen_out: set[str] = set()

    cur_rdx: str | None = None
    cur_r9: str | None = None
    cur_r8: int = 0
    seen_first_c20 = False

    i = 0
    n = len(chunk)
    while i < n - 6:
        b = chunk[i]
        # LEA r64, [rip+disp32]
        if b in (0x48, 0x4C) and chunk[i + 1] == 0x8D and (chunk[i + 2] & 0xC7) == 0x05:
            reg_idx = ((chunk[i + 2] >> 3) & 7) + (8 if b == 0x4C else 0)
            disp = struct.unpack_from("<i", chunk, i + 3)[0]
            t_va = reg_fn_va + i + 7 + disp
            if reg_idx == 2:  # rdx
                cur_rdx = pe.read_cstr(t_va)
            elif reg_idx == 9:  # r9
                cur_r9 = pe.read_cstr(t_va)
            i += 7
            continue
        # MOV r8d, imm32
        if b == 0x41 and chunk[i + 1] == 0xB8:
            cur_r8 = struct.unpack_from("<I", chunk, i + 2)[0]
            i += 6
            continue
        # CALL [reg+disp8]
        if b == 0xFF and chunk[i + 1] in (0x50, 0x51, 0x52, 0x53, 0x56, 0x57):
            disp = chunk[i + 2]
            if disp == 0x20:
                if seen_first_c20:
                    break
                seen_first_c20 = True
                cur_rdx = None
                cur_r9 = None
                cur_r8 = 0
            elif disp == 0x30:
                if cur_r9 and cur_rdx and IDENT_RE.match(cur_r9):
                    if cur_r9 not in seen_out:
                        seen_out.add(cur_r9)
                        outputs.append((cur_r9, cur_rdx, cur_r8))
                cur_rdx = None
                cur_r9 = None
                cur_r8 = 0
            i += 3
            continue
        # RET
        if b == 0xC3 and i > 4:
            break
        i += 1
    return outputs


def extract_api_io(pe: PE64, schema_types: dict[str, dict[str, tuple[str, int]]]) -> dict[str, dict]:
    """Extract Inputs and Outputs from all valid `BaseDomain` *_API structs in `.data`."""
    results: dict[str, dict] = {}
    bd_vas = pe.find_str_vas("BaseDomain")
    if not bd_vas:
        return results

    seen_struct: set[int] = set()
    for bd_va in bd_vas:
        for ref_va in pe.find_qword_refs(bd_va, ".data"):
            base_va = ref_va - 8
            if base_va in seen_struct:
                continue
            seen_struct.add(base_va)
            off = pe.va_to_off(base_va)
            if off is None or off + 0x40 > len(pe.data):
                continue
            _, _, flag, count, entries_ptr, _, _, name_ptr, reg_fn = struct.unpack_from(
                "<QQIIQQQQQ", pe.data, off
            )
            if flag not in (0, 1) or count > 512:
                continue
            api_name = pe.read_cstr(name_ptr)
            if not api_name or not api_name.endswith("_API"):
                continue
            cls_name = api_name[:-4]
            if not IDENT_RE.match(cls_name):
                continue

            # Inputs
            inputs: list[list[str]] = []
            seen_inp: set[str] = set()
            if count > 0 and pe.va_to_off(entries_ptr) is not None:
                eoff = pe.va_to_off(entries_ptr)
                if eoff is not None and eoff + count * 0x50 <= len(pe.data):
                    for idx in range(count):
                        full_p, disp_p, desc_p, h1, h2 = struct.unpack_from(
                            "<QQQQQ", pe.data, eoff + idx * 0x50
                        )
                        full_s = pe.read_cstr(full_p) or ""
                        disp_s = pe.read_cstr(disp_p) or ""
                        # Canonical input name is the method after "::"
                        inp_name = full_s.split("::", 1)[1] if "::" in full_s else disp_s
                        if not inp_name or inp_name in seen_inp:
                            continue
                        seen_inp.add(inp_name)
                        handler_rva = f"0x{h1 - pe.image_base:x}" if pe.is_in_section(h1, ".text") else ""
                        # Preserve clean display name as 2nd slot only if informative?
                        # Spec: [name, param_type_or_empty, handler_or_empty]
                        inputs.append([inp_name, "", handler_rva])

            # Outputs
            outputs: list[list[str]] = []
            cls_fields = schema_types.get(cls_name, {})
            if pe.is_in_section(reg_fn, ".text"):
                for out_name, field_name, _field_off in parse_outputs_from_reg_fn(pe, reg_fn):
                    val_type = ""
                    if field_name in cls_fields:
                        val_type = cls_fields[field_name][0]
                    # Strip verbose template wrapper if empty void output
                    if val_type == "CEntityIOOutput":
                        val_type = "void"
                    outputs.append([out_name, val_type])

            if inputs or outputs:
                ent = results.setdefault(cls_name, {"inputs": [], "outputs": [], "keyvalues": []})
                ent["inputs"].extend(inputs)
                ent["outputs"].extend(outputs)
    return results


def extract_keyvalues_from_datamap_builders(
    pe: PE64, schema_types: dict[str, dict[str, tuple[str, int]]]
) -> dict[str, list[list]]:
    """
    Scan `.data` for `datamap_t` structs whose `+0x18` field is a valid class name
    (present in SchemaSystem or starting with `C`), and scan `.text` functions
    that register `typedescription_t` KeyValues (`externalName` != `fieldName`)
    and write into that `datamap_t`.
    """
    data_sec = pe.sec_by_name.get(".data")
    text_sec = pe.sec_by_name.get(".text")
    if not data_sec or not text_sec:
        return {}

    # 1. Build reverse map: datamap_va -> class_name
    # Observed in CS2 Build 27459479 (e.g. CBaseToggle @ 0x181E13980):
    #   +0x00: dataDesc pointer (into .data/.bss)
    #   +0x08: int32 dataNumFields (0 pre-init)
    #   +0x18: const char* dataClassName ("CBaseToggle")
    #   +0x20: datamap_t* baseMap (0 pre-init)
    datamap_names: dict[int, str] = {}
    _, d_vaddr, _, d_roff, d_rsize = data_sec
    d_chunk = pe.data[d_roff : d_roff + d_rsize]
    for off in range(0, len(d_chunk) - 0x28, 8):
        p_name = struct.unpack_from("<Q", d_chunk, off + 0x18)[0]
        if not (pe.image_base <= p_name < pe.max_va):
            continue
        p_desc = struct.unpack_from("<Q", d_chunk, off)[0]
        if p_desc == 0 or not (pe.image_base <= p_desc < pe.max_va):
            continue
        name = pe.read_cstr(p_name)
        if not name or not name.startswith("C") or not IDENT_RE.match(name):
            continue
        if name in schema_types or len(name) >= 4:
            if name in schema_types:
                datamap_names[pe.image_base + d_vaddr + off] = name

    # 2. Scan `.text` for `datamap_t` epilogue writes:
    #    C7 05 <disp32> <imm32>   ; mov dword [datamap+0x10], dataNumFields
    #    Verified on CBaseToggle @ 0x181E13980 in server.dll (Build 27459479):
    #      +0x08: typedescription_t* dataDesc
    #      +0x10: int32              dataNumFields (e.g. 5)
    #      +0x18: const char*        dataClassName ("CBaseToggle")
    #      +0x20: datamap_t*         baseMap
    _, t_vaddr, _, t_roff, t_rsize = text_sec
    t_chunk = pe.data[t_roff : t_roff + t_rsize]
    kv_by_class: dict[str, list[list]] = defaultdict(list)

    datamap_count_rvas = {
        (va + 0x10) - pe.image_base: (va, cname) for va, cname in datamap_names.items()
    }

    pos = 0
    found_builders: list[tuple[int, int, str]] = []
    while True:
        idx = t_chunk.find(b"\xc7\x05", pos)
        if idx == -1 or idx + 10 > len(t_chunk):
            break
        disp = struct.unpack_from("<i", t_chunk, idx + 2)[0]
        target_rva = t_vaddr + idx + 10 + disp
        info = datamap_count_rvas.get(target_rva)
        if info:
            dm_va, cname = info
            count = struct.unpack_from("<I", t_chunk, idx + 6)[0]
            if 1 <= count <= 300:
                found_builders.append((idx, count, cname))
        pos = idx + 2

    # 3. For each builder epilogue, walk backward to find its prologue (`int3` padding
    #    `CC CC` or previous function's `49 8B E3 5D C3` / `C3` epilogue), then extract
    #    (fieldName, externalName, fieldType, offset).
    for epi_idx, count, cname in found_builders:
        search_lo = max(0, epi_idx - 0x4000)
        start_idx = search_lo
        for marker, mlen in ((b"\xcc\xcc", 2), (b"\x49\x8b\xe3\x5d\xc3", 5)):
            pos_m = t_chunk.rfind(marker, search_lo, epi_idx)
            if pos_m != -1 and pos_m + mlen > start_idx:
                start_idx = pos_m + mlen
        if start_idx == search_lo:
            start_idx = max(0, epi_idx - 0x1000)

        fn_chunk = t_chunk[start_idx:epi_idx]
        fn_va = pe.image_base + t_vaddr + start_idx
        cls_fields = schema_types.get(cname, {})

        # Extract ordered LEA string refs and detect (m_*, externalName) pairs
        # In `InitDataMap`, each field writes:
        #   fieldType (byte/dword)
        #   LEA rax, "m_fieldName"
        #   MOV [stack+off], fieldOffset (dword)
        #   LEA rax, "externalName"   (if KeyValue!)
        seen_kv: set[tuple[str, str]] = set()
        leas: list[tuple[int, str]] = []
        i = 0
        m = len(fn_chunk)
        while i < m - 7:
            b = fn_chunk[i]
            if b in (0x48, 0x4C) and fn_chunk[i + 1] == 0x8D and (fn_chunk[i + 2] & 0xC7) == 0x05:
                disp = struct.unpack_from("<i", fn_chunk, i + 3)[0]
                t_va = fn_va + i + 7 + disp
                s = pe.read_cstr(t_va)
                if s:
                    leas.append((i, s))
                i += 7
                continue
            i += 1

        # Match pairs where an m_* field name is immediately followed (within 0x38 bytes)
        # by an external KeyValue name (non-m_*, valid identifier, lowercase/snake_case).
        j = 0
        while j < len(leas) - 1:
            off1, s1 = leas[j]
            off2, s2 = leas[j + 1]
            if (
                s1.startswith("m_")
                and not s2.startswith("m_")
                and not s2.startswith("C")
                and 0 < (off2 - off1) <= 0x38
                and IDENT_RE.match(s2)
                and s2.lower() == s2
                and len(s2) <= 48
            ):
                key = (s2, s1)
                if key not in seen_kv:
                    seen_kv.add(key)
                    tname, foff = cls_fields.get(s1, ("", 0))
                    # Deduplicate against already recorded keyvalues for this class
                    if not any(kv[0] == s2 and kv[1] == s1 for kv in kv_by_class[cname]):
                        kv_by_class[cname].append([s2, s1, tname, foff])
                j += 2
                continue
            j += 1

    return dict(kv_by_class)


def process_module(dll_path: Path, mod_slug: str, combined: dict[str, dict]) -> dict:
    """Process one DLL (server.dll or client.dll) and merge into combined map."""
    pe = PE64(dll_path)
    schema_types = load_schema_field_types(mod_slug)
    api_io = extract_api_io(pe, schema_types)
    kv_map = extract_keyvalues_from_datamap_builders(pe, schema_types)

    mod_classes = set(api_io.keys()) | set(kv_map.keys())
    in_cnt = out_cnt = kv_cnt = 0

    for cls_name in mod_classes:
        src = api_io.get(cls_name, {"inputs": [], "outputs": []})
        kvs = kv_map.get(cls_name, [])
        if not (src["inputs"] or src["outputs"] or kvs):
            continue
        dst = combined.setdefault(cls_name, {"inputs": [], "outputs": [], "keyvalues": []})

        seen_i = {x[0] for x in dst["inputs"]}
        for item in src["inputs"]:
            if item[0] not in seen_i:
                seen_i.add(item[0])
                dst["inputs"].append(item)
                in_cnt += 1

        seen_o = {x[0] for x in dst["outputs"]}
        for item in src["outputs"]:
            if item[0] not in seen_o:
                seen_o.add(item[0])
                dst["outputs"].append(item)
                out_cnt += 1

        seen_k = {(x[0], x[1]) for x in dst["keyvalues"]}
        for item in kvs:
            k = (item[0], item[1])
            if k not in seen_k:
                seen_k.add(k)
                dst["keyvalues"].append(item)
                kv_cnt += 1

    return {
        "module": dll_path.name,
        "classes": len(mod_classes),
        "inputs": in_cnt,
        "outputs": out_cnt,
        "keyvalues": kv_cnt,
    }


def main() -> int:
    archive_dir = Path(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_ARCHIVE
    if not archive_dir.exists():
        print(f"ERROR: archive directory not found: {archive_dir}", file=sys.stderr)
        return 1

    combined: dict[str, dict] = {}
    mod_stats = []
    for dll_name, slug in (("server.dll", "server"), ("client.dll", "client")):
        dll_path = archive_dir / dll_name
        if not dll_path.exists():
            print(f"WARNING: skipping missing {dll_name}")
            continue
        st = process_module(dll_path, slug, combined)
        mod_stats.append(st)
        print(
            f"[{dll_name}] classes={st['classes']} inputs={st['inputs']} "
            f"outputs={st['outputs']} keyvalues={st['keyvalues']}"
        )

    # Sort & prune empty sections per class for compact JSON
    final_classes: dict[str, dict] = {}
    tot_in = tot_out = tot_kv = 0
    for cls_name in sorted(combined.keys()):
        entry = combined[cls_name]
        obj: dict[str, list] = {}
        if entry["inputs"]:
            entry["inputs"].sort(key=lambda x: x[0])
            obj["i"] = entry["inputs"]
            tot_in += len(entry["inputs"])
        if entry["outputs"]:
            entry["outputs"].sort(key=lambda x: x[0])
            obj["o"] = entry["outputs"]
            tot_out += len(entry["outputs"])
        if entry["keyvalues"]:
            entry["keyvalues"].sort(key=lambda x: x[0])
            obj["k"] = entry["keyvalues"]
            tot_kv += len(entry["keyvalues"])
        if obj:
            final_classes[cls_name] = obj

    payload = {
        "build": "27459479",
        "stats": {
            "classes": len(final_classes),
            "inputs": tot_in,
            "outputs": tot_out,
            "keyvalues": tot_kv,
        },
        "classes": final_classes,
    }

    OUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    raw = json.dumps(payload, separators=(",", ":"), ensure_ascii=True)
    OUT_PATH.write_text(raw, encoding="utf-8")
    size_kb = len(raw.encode("utf-8")) / 1024.0
    print(
        f"\nWrote docs/api/v1/schemas/entity_io.json — "
        f"{len(final_classes)} classes, {tot_in} inputs, {tot_out} outputs, "
        f"{tot_kv} keyvalues ({size_kb:.1f} KB)"
    )

    # Spot-check key CS2 classes
    for check in ("CBaseEntity", "CBaseToggle", "CTriggerMultiple", "CBaseTrigger", "CBaseDoor", "CLogicRelay", "C_BaseEntity"):
        c = final_classes.get(check)
        if not c:
            print(f"  spot-check {check}: (not present)")
            continue
        print(
            f"  spot-check {check}: "
            f"{len(c.get('i', []))} inputs, {len(c.get('o', []))} outputs, {len(c.get('k', []))} keyvalues"
        )
        if c.get("i"):
            print(f"    inputs[:5]   = {[x[0] for x in c['i'][:5]]}")
        if c.get("o"):
            print(f"    outputs[:5]  = {c['o'][:5]}")
        if c.get("k"):
            print(f"    keyvalues[:5]= {c['k'][:5]}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
