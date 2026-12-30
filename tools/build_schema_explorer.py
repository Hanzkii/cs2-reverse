#!/usr/bin/env python3
"""
Source 2 SchemaSystem Explorer Builder (stdlib-only, offline PE parser)

Scans all PE32+ binaries in a cs2-reverse version archive for compiled
SchemaClassInfoData_t and SchemaEnumInfoData_t descriptors, computes
cross-references (inheritance, type usage, module mirrors, docs links,
and previous-build offset diffs), and emits sharded compact JSON under
docs/api/v1/schemas/.

Verified struct layouts (probed directly on client.dll build 27459479):

  SchemaClassInfoData_t (.data):
    +0x00: uint64  m_pSelf                    (0 in static image)
    +0x08: char*   m_pszName
    +0x10: char*   m_pszModule                (0 in static image)
    +0x20: uint32  m_nSizeOf
    +0x24: uint16  m_nFieldCount
    +0x26: uint16  m_nStaticMetadataCount
    +0x28: uint8   m_nAlignOf                 (pow2 or 0xff = uncomputed)
    +0x29: uint8   m_nBaseClassCount
    +0x2a: uint16  m_nMultipleInheritanceDepth (0xffff = -1 in static image)
    +0x2c: uint16  m_nSingleInheritanceDepth   (0xffff = -1 in static image)
    +0x2e: uint16  m_pad                      (0)
    +0x30: ptr     m_pFields                  (SchemaClassFieldData_t[], stride 0x20)
    +0x38: ptr     m_pBaseClasses             (SchemaBaseClassInfoData_t[], stride 0x10)
    +0x40: ptr     m_pFieldMetadataOverrides  (optional)
    +0x48: ptr     m_pStaticMetadata          (SchemaMetadataEntryData_t[], stride 0x10)

  SchemaClassFieldData_t (stride 0x20):
    +0x00: char*   m_pszName
    +0x08: uint64  m_pType                    (0xf0...XX atomic tag, ptr, or 0 at static init)
    +0x10: int32   m_nSingleInheritanceOffset
    +0x14: uint32  m_nStaticMetadataCount
    +0x18: ptr     m_pStaticMetadata          (SchemaMetadataEntryData_t[], stride 0x10)

  SchemaMetadataEntryData_t (stride 0x10):
    +0x00: char*   m_pszName
    +0x08: void*   m_pData                    (optional printable ASCII string or opaque ptr)

  SchemaBaseClassInfoData_t (stride 0x10):
    +0x00: uint32  m_nOffset
    +0x04: uint32  m_pad
    +0x08: ptr     m_pClass                   (SchemaClassInfoData_t*)

  SchemaEnumInfoData_t (.data, stride 0x50):
    +0x00: uint64  m_pSelf                    (0 in static image)
    +0x08: char*   m_pszName
    +0x10: char*   m_pszModule                (0 in static image)
    +0x18: uint8   m_nSize                    (byte size: 1, 2, 4, 8)
    +0x19: uint8   m_nAlignOf
    +0x1a: uint16  m_nFlags                   (bit 0x10 = bitflags enum)
    +0x1c: int16   m_nEnumeratorCount
    +0x1e: int16   m_nStaticMetadataCount
    +0x20: ptr     m_pEnumerators             (SchemaEnumeratorInfoData_t[], stride 0x20)
    +0x28: ptr     m_pStaticMetadata          (SchemaMetadataEntryData_t[], optional)
    +0x38: int64   m_nMinEnumeratorValue      (-1 in static image)
    +0x40: int64   m_nMaxEnumeratorValue      (-1 in static image)

  SchemaEnumeratorInfoData_t (stride 0x20):
    +0x00: char*   m_pszName
    +0x08: int64   m_nValue
    +0x10: uint32  m_nStaticMetadataCount
    +0x14: uint32  m_pad
    +0x18: ptr     m_pStaticMetadata

Zero third-party dependencies. Never guesses unverified types via Hungarian prefixes.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import struct
import sys
import time
from collections import defaultdict
from typing import Any, Dict, List, Optional, Set, Tuple

_TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
if _TOOLS_DIR not in sys.path:
    sys.path.insert(0, _TOOLS_DIR)
try:
    from schema_type_recovery import recover_module_types
except Exception:
    recover_module_types = None

# Verified atomic type tags (high byte 0xf0) proven from InitSchemaTypes global slot tables
# across build 27459479 DLLs (client.dll, server.dll, engine2.dll, particles.dll,
# animationsystem.dll, pulse_system.dll, meshsystem.dll).
VERIFIED_ATOMIC_TYPES: Dict[int, str] = {
    0x01: "bool",
    0x02: "char*",
    0x03: "KeyValues*",
    0x04: "CUtlVector",
    0x06: "int8",
    0x07: "uint8",
    0x08: "int16",
    0x09: "uint16",
    0x0a: "int32",
    0x0b: "uint32",
    0x0c: "int64",
    0x0d: "uint64",
    0x0e: "float32",
    0x0f: "float64",
    0x10: "bool",
    0x12: "Vector",
    0x13: "VectorAligned",
    0x14: "Vector2D",
    0x15: "Vector4D",
    0x16: "QAngle",
    0x17: "Quaternion",
    0x18: "QuaternionStorage",
    0x19: "RadianEuler",
    0x1a: "DegreeEuler",
    0x1c: "matrix3x4_t",
    0x1d: "matrix3x4a_t",
    0x1e: "CTransform",
    0x1f: "CMotionTransform",                                          # animationsystem.dll @ 0x18086d868 (base 0x18086d770)
    0x20: "Color",
    0x21: "CUtlString",
    0x22: "CUtlBinaryBlock",
    0x23: "CUtlSymbolLarge",
    0x24: "CUtlSymbol",
    0x25: "CUtlSymbolLarge",                                           # particles.dll @ 0x18065a6f8 (base 0x18065a5d0)
    0x26: "CUtlStringToken",
    0x27: "fltx4",
    0x28: "CEntityIndex",
    0x2a: "CSplitScreenSlot",
    0x2b: "CPlayerSlot",
    0x2c: "HSCRIPT",
    0x2d: "CBufferString",                                             # pulse_system.dll @ 0x1801d8108 (base 0x1801d7fa0)
    0x30: "AttachmentHandle_t",
    0x31: "ParticleIndex_t",
    0x32: "CountdownTimer",
    0x34: "EngineLoopState_t",
    0x35: "CHandle<C_BaseEntity>",
    0x36: "CHandle<C_BaseEntity>",
    0x37: "CEntityOutputTemplate",
    0x39: "CEntityOutputTemplate<int32>",                              # server.dll @ 0x1822139d8 (base 0x182213810)
    0x3b: "CEntityOutputTemplate<float32>",                            # client.dll @ 0x1825f2798 (base 0x1825f25c0)
    0x3c: "CEntityOutputTemplate<CUtlSymbolLarge>",                    # server.dll @ 0x1822139f0 (base 0x182213810)
    0x3d: "CEntityOutputTemplate<Vector>",                             # server.dll @ 0x1822139f8 (base 0x182213810)
    0x3e: "CEntityOutputTemplate<Color>",                              # server.dll @ 0x182213a00 (base 0x182213810)
    0x43: "JointMotion_t",                                             # server.dll @ 0x182213a28 (base 0x182213810)
    0x45: "KeyValues3",
    0x47: "CVariantBase<CVariantDefaultAllocator>",                    # server.dll @ 0x182213a48 / engine2.dll @ 0x180712a38
    0x48: "CScriptComponent*",                                         # engine2.dll @ 0x180712a40 (vt+0x60 + vt+0x30)
    0x4a: "ChangeAccessorFieldPathIndex_t",                            # engine2.dll @ 0x180712a50 (base 0x180712800)
    0x4b: "CNetworkVarChainer",
    0x4c: "CNetworkedQuantizedFloat",
    0x4d: "HSequence",
    0x52: "CWeakHandle<InfoForResourceTypeIParticleSystemDefinition>", # client.dll @ 0x1825f2850 (base 0x1825f25c0)
    0x55: "CStrongHandle<InfoForResourceTypeIMaterial2>",
    0x56: "CStrongHandle<InfoForResourceTypeCModel>",
    0x57: "CStrongHandle<InfoForResourceTypeIParticleSnapshot>",
    0x58: "CStrongHandle<InfoForResourceTypeIParticleSystemDefinition>",
    0x59: "CStrongHandle<InfoForResourceTypeCTextureBase>",                # client.dll @ 0x181234d74 / particles.dll @ 0x1800de244
    0x5b: "CStrongHandleCopyable<InfoForResourceTypeIMaterial2>",      # client.dll @ 0x1825f2898 (base 0x1825f25c0)
    0x60: "int32",                                                     # animationsystem.dll @ 0x180b3ec60 (Type_Builtin 7)
    0x61: "ParticleAttributeIndex_t",                                  # particles.dll @ 0x18065a8d8 / animationsystem.dll @ 0x180acdb68
    0x63: "CPerParticleFloatInput",                                    # particles.dll @ 0x18065a8e8 (base 0x18065a5d0)
    0x64: "CParticleCollectionFloatInput",                             # particles.dll @ 0x18065a8f0 (base 0x18065a5d0)
    0x65: "CPerParticleVecInput",                                      # particles.dll @ 0x18065a8f8 (base 0x18065a5d0)
    0x66: "CParticleCollectionVecInput",                               # particles.dll @ 0x18065a900 (base 0x18065a5d0)
    0x67: "ParticleSetMethod_t",                                       # particles.dll @ 0x18065a908 (base 0x18065a5d0)
    0x68: "AnimParamID",                                               # animationsystem.dll @ 0x18086dab0 (base 0x18086d770)
    0x6a: "CAnimInputDamping",                                         # animationsystem.dll @ 0x18086dac0 (base 0x18086d770)
    0x6b: "CAnimParamHandle",                                          # animationsystem.dll @ 0x18086dac8 (base 0x18086d770)
    0x6c: "AnimValueSource",                                           # animationsystem.dll @ 0x18086dad0 (base 0x18086d770)
    0x6e: "CSkillFloat",                                               # client.dll @ 0x1825f2930 (base 0x1825f25c0)
    0x6f: "CSkillInt",                                                 # client.dll @ 0x1825f2938 (base 0x1825f25c0)
    0x71: "RotationVector",
    0x72: "WorldGroupId_t",
    0x73: "CBufferString",                                             # animationsystem.dll @ 0x180b3ecf8 (base 0x180b3e960)
    0x74: "CGlobalSymbol",
    0x75: "PulseValueType_t",
}

IDENT_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_:<>, *&]*$")
SIMPLE_IDENT_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_:]*$")
TYPE_IDENT_RE = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
VALID_ALIGNS = {1, 2, 4, 8, 16, 32, 64, 128}
VALID_ENUM_SIZES = {1, 2, 4, 8}

ENTITY_BASE_ROOTS = {
    "CEntityInstance",
    "C_BaseEntity",
    "CBaseEntity",
}
ENTITY_NAME_KEYWORDS = ("Entity", "Pawn", "Controller", "Weapon")

FLAG_ENTITY = 1
FLAG_VDATA = 2
FLAG_HAS_META = 4
FLAG_SHIFTED = 8
FLAG_NEW = 16


def module_slug(filename: str) -> str:
    base = filename.lower()
    if base.endswith(".dll") or base.endswith(".exe"):
        base = base[:-4]
    return re.sub(r"[^a-z0-9_]+", "_", base).strip("_")


class PEImage:
    """Minimal, fast PE32+ offline reader."""

    def __init__(self, filepath: str) -> None:
        self.filename = os.path.basename(filepath)
        with open(filepath, "rb") as f:
            self.data = f.read()
        self.size = len(self.data)
        self.image_base = 0x180000000
        self.sections: List[Tuple[str, int, int, int, int]] = []  # (name, rva, vsize, roff, rsize)
        self._is_pe64 = False
        self._str_cache: Dict[int, str] = {}
        self._parse_headers()

    def _parse_headers(self) -> None:
        data = self.data
        if len(data) < 0x40 or data[:2] != b"MZ":
            return
        pe_sig = struct.unpack_from("<I", data, 0x3C)[0]
        if pe_sig + 24 > len(data) or data[pe_sig : pe_sig + 4] != b"PE\x00\x00":
            return
        num_sec = struct.unpack_from("<H", data, pe_sig + 6)[0]
        opt_size = struct.unpack_from("<H", data, pe_sig + 20)[0]
        opt_off = pe_sig + 24
        if opt_off + opt_size > len(data) or opt_size < 32:
            return
        magic = struct.unpack_from("<H", data, opt_off)[0]
        if magic != 0x20B:  # PE32+ only
            return
        self._is_pe64 = True
        self.image_base = struct.unpack_from("<Q", data, opt_off + 24)[0]

        sec_off = opt_off + opt_size
        for i in range(num_sec):
            entry_off = sec_off + i * 40
            if entry_off + 40 > len(data):
                break
            raw_name = data[entry_off : entry_off + 8]
            name = raw_name.split(b"\x00", 1)[0].decode("latin-1", errors="ignore")
            vsize, rva, rsize, roff = struct.unpack_from("<IIII", data, entry_off + 8)
            self.sections.append((name, rva, vsize, roff, rsize))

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

    def read_cstr(self, va: int, max_len: int = 192) -> str:
        if va == 0:
            return ""
        cached = self._str_cache.get(va)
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
        if len(self._str_cache) < 200000:
            self._str_cache[va] = s
        return s

    def read_metadata(self, ptr_va: int, count: int) -> List[List[str]]:
        if ptr_va == 0 or count <= 0 or count > 64:
            return []
        off = self.va_to_off(ptr_va)
        if off is None or off + count * 0x10 > self.size:
            return []
        data = self.data
        out: List[List[str]] = []
        for i in range(count):
            eo = off + i * 0x10
            mname_va, mval_va = struct.unpack_from("<QQ", data, eo)
            mname = self.read_cstr(mname_va, 96)
            if not mname or not SIMPLE_IDENT_RE.match(mname):
                break
            mval = self.read_cstr(mval_va, 160) if mval_va else ""
            out.append([mname, mval])
        return out

    def _resolve_field_type(self, ft_va: int) -> str:
        if ft_va == 0:
            return ""
        if (ft_va >> 56) == 0xF0:
            return VERIFIED_ATOMIC_TYPES.get(ft_va & 0xFF, "")
        # Real CSchemaType* pointer in .data/.rdata
        t_off = self.va_to_off(ft_va)
        if t_off is None or t_off + 16 > self.size:
            return ""
        tname_va = struct.unpack_from("<Q", self.data, t_off + 8)[0]
        tname = self.read_cstr(tname_va, 160)
        if tname and IDENT_RE.match(tname):
            return tname
        return ""

    def extract(self) -> Tuple[Dict[str, Dict[str, Any]], Dict[str, Dict[str, Any]]]:
        """Returns (classes_dict, enums_dict) extracted from .data/.rdata."""
        if not self._is_pe64:
            return {}, {}

        classes: Dict[str, Dict[str, Any]] = {}
        enums: Dict[str, Dict[str, Any]] = {}
        data = self.data
        unpack_from = struct.unpack_from
        data_len = self.size

        for sname, _srva, _vsize, roff, rsize in self.sections:
            if sname not in (".data", ".rdata"):
                continue
            end_off = min(data_len, roff + rsize) - 0x50
            if end_off <= roff:
                continue

            for off in range(roff, end_off, 8):
                # Both SchemaClassInfoData_t and SchemaEnumInfoData_t have m_pSelf == 0
                if unpack_from("<Q", data, off)[0] != 0:
                    continue

                # --- Fast check for SchemaEnumInfoData_t ---
                if (
                    unpack_from("<Q", data, off + 0x38)[0] == 0xFFFFFFFFFFFFFFFF
                    and unpack_from("<Q", data, off + 0x40)[0] == 0xFFFFFFFFFFFFFFFF
                ):
                    esize = data[off + 0x18]
                    if esize not in VALID_ENUM_SIZES:
                        continue
                    ecount, emeta_count = unpack_from("<hh", data, off + 0x1C)
                    if ecount <= 0 or ecount > 4096 or emeta_count < 0 or emeta_count > 64:
                        continue
                    ename_va = unpack_from("<Q", data, off + 8)[0]
                    ename = self.read_cstr(ename_va, 128)
                    if not ename or len(ename) < 2 or not SIMPLE_IDENT_RE.match(ename):
                        continue
                    eptr_va = unpack_from("<Q", data, off + 0x20)[0]
                    eoff = self.va_to_off(eptr_va)
                    if eoff is None or eoff + ecount * 0x20 > data_len:
                        continue
                    first_mem = self.read_cstr(unpack_from("<Q", data, eoff)[0], 128)
                    if not first_mem or not SIMPLE_IDENT_RE.match(first_mem):
                        continue

                    ealign = data[off + 0x19]
                    if ealign not in VALID_ALIGNS:
                        ealign = 0
                    eflags = unpack_from("<H", data, off + 0x1A)[0]
                    is_flags = bool(eflags & 0x10)

                    members: List[Dict[str, Any]] = []
                    for ei in range(ecount):
                        eo = eoff + ei * 0x20
                        mname_va, mval, mmeta_cnt, _mpad, mmeta_ptr = unpack_from("<QqIIQ", data, eo)
                        mname = self.read_cstr(mname_va, 128)
                        if not mname or not SIMPLE_IDENT_RE.match(mname):
                            continue
                        entry: Dict[str, Any] = {"n": mname, "v": mval}
                        if mmeta_cnt > 0 and mmeta_ptr:
                            meta = self.read_metadata(mmeta_ptr, mmeta_cnt)
                            if meta:
                                entry["m"] = meta
                        members.append(entry)

                    if not members:
                        continue

                    enum_meta_ptr = unpack_from("<Q", data, off + 0x28)[0]
                    enum_meta: List[List[str]] = []
                    if emeta_count > 0 and enum_meta_ptr:
                        enum_meta = self.read_metadata(enum_meta_ptr, emeta_count)

                    enums[ename] = {
                        "name": ename,
                        "module": self.filename,
                        "size": esize,
                        "align": ealign,
                        "is_flags": is_flags,
                        "also_in": [],
                        "meta": enum_meta,
                        "members": members,
                    }
                    continue

                # --- Fast check for SchemaClassInfoData_t ---
                if (
                    unpack_from("<H", data, off + 0x2A)[0] != 0xFFFF
                    or unpack_from("<H", data, off + 0x2C)[0] != 0xFFFF
                    or unpack_from("<H", data, off + 0x2E)[0] != 0
                ):
                    continue

                csize = unpack_from("<I", data, off + 0x20)[0]
                if csize == 0 or csize >= 4000000:
                    continue
                nfields = unpack_from("<H", data, off + 0x24)[0]
                nmeta = unpack_from("<H", data, off + 0x26)[0]
                if nfields > 2500 or nmeta > 64:
                    continue
                calign = data[off + 0x28]
                nbases = data[off + 0x29]
                if nbases > 12:
                    continue
                if calign == 0xFF or calign not in VALID_ALIGNS:
                    calign = 0

                cname_va = unpack_from("<Q", data, off + 8)[0]
                cname = self.read_cstr(cname_va, 128)
                if not cname or len(cname) < 2 or not SIMPLE_IDENT_RE.match(cname):
                    continue

                fields: List[Dict[str, Any]] = []
                if nfields > 0:
                    fields_va = unpack_from("<Q", data, off + 0x30)[0]
                    foff = self.va_to_off(fields_va)
                    if foff is None or foff + nfields * 0x20 > data_len:
                        continue
                    f0_name = self.read_cstr(unpack_from("<Q", data, foff)[0], 128)
                    if not f0_name or not SIMPLE_IDENT_RE.match(f0_name):
                        continue

                    for fi in range(nfields):
                        fo = foff + fi * 0x20
                        fn_va, ft_va, f_offset, fmeta_cnt, fmeta_ptr = unpack_from("<QQIIQ", data, fo)
                        fname = self.read_cstr(fn_va, 128)
                        if not fname or not SIMPLE_IDENT_RE.match(fname):
                            continue
                        ftype = self._resolve_field_type(ft_va)
                        fentry: Dict[str, Any] = {"n": fname, "t": ftype, "o": f_offset}
                        if fmeta_cnt > 0 and fmeta_ptr:
                            meta = self.read_metadata(fmeta_ptr, fmeta_cnt)
                            if meta:
                                fentry["m"] = meta
                        fields.append(fentry)

                base_name = ""
                bases_list: List[Dict[str, Any]] = []
                if nbases > 0:
                    base_va = unpack_from("<Q", data, off + 0x38)[0]
                    if base_va:
                        boff = self.va_to_off(base_va)
                        if boff is not None and boff + nbases * 0x10 <= data_len:
                            for bi in range(nbases):
                                b_off, _bpad, binfo_va = unpack_from("<IIQ", data, boff + bi * 0x10)
                                if not binfo_va:
                                    continue
                                bioff = self.va_to_off(binfo_va)
                                if bioff is not None and bioff + 16 <= data_len:
                                    bname_va = unpack_from("<Q", data, bioff + 8)[0]
                                    bn = self.read_cstr(bname_va, 128)
                                    if bn and SIMPLE_IDENT_RE.match(bn):
                                        bases_list.append({"name": bn, "offset": b_off})
                            if bases_list:
                                base_name = bases_list[0]["name"]

                class_meta: List[List[str]] = []
                if nmeta > 0:
                    cmeta_va = unpack_from("<Q", data, off + 0x48)[0]
                    if cmeta_va:
                        class_meta = self.read_metadata(cmeta_va, nmeta)

                # Prefer the entry with more fields if duplicate symbol name appears
                prev = classes.get(cname)
                if prev is not None and len(prev["fields"]) >= len(fields):
                    continue

                cls_entry: Dict[str, Any] = {
                    "name": cname,
                    "module": self.filename,
                    "size": csize,
                    "align": calign,
                    "base": base_name,
                    "derived": [],
                    "used_by": [],
                    "also_in": [],
                    "docs": [],
                    "meta": class_meta,
                    "fields": fields,
                }
                if len(bases_list) > 1:
                    cls_entry["bases"] = bases_list
                classes[cname] = cls_entry

        return classes, enums


def scan_docs_mentions(docs_dir: str, known_names: Set[str]) -> Dict[str, List[str]]:
    """Scans docs/*.md for word-boundary mentions of schema class/enum names."""
    doc_refs: Dict[str, Set[str]] = defaultdict(set)
    if not os.path.isdir(docs_dir):
        return {}

    for fname in sorted(os.listdir(docs_dir)):
        if not fname.endswith(".md"):
            continue
        fpath = os.path.join(docs_dir, fname)
        try:
            with open(fpath, "r", encoding="utf-8", errors="ignore") as f:
                text = f.read()
        except OSError:
            continue
        tokens = set(TYPE_IDENT_RE.findall(text))
        for tok in tokens:
            if len(tok) >= 4 and tok in known_names:
                doc_refs[tok].add(fname)

    return {k: sorted(v) for k, v in doc_refs.items()}


def load_prev_schemas(profile_dir: str) -> Dict[str, Dict[str, int]]:
    """Loads previous build schemas.json into {class_name: {field_name: offset}}."""
    path = os.path.join(profile_dir, "schemas.json")
    if not os.path.isfile(path):
        return {}
    try:
        with open(path, "r", encoding="utf-8") as f:
            raw = json.load(f)
    except (OSError, json.JSONDecodeError):
        return {}
    out: Dict[str, Dict[str, int]] = {}
    if isinstance(raw, dict):
        for cname, cdata in raw.items():
            if isinstance(cdata, dict) and "fields" in cdata:
                out[cname] = {
                    fld["name"]: int(fld["offset"])
                    for fld in cdata.get("fields", [])
                    if isinstance(fld, dict) and "name" in fld and "offset" in fld
                }
    return out


def is_entity_class(
    cname: str,
    mod_classes: Dict[str, Dict[str, Any]],
    cache: Dict[str, bool],
) -> bool:
    if cname in cache:
        return cache[cname]
    visited: Set[str] = set()
    cur = cname
    result = False
    while cur and cur not in visited:
        visited.add(cur)
        if cur in ENTITY_BASE_ROOTS:
            result = True
            break
        if any(kw in cur for kw in ENTITY_NAME_KEYWORDS):
            result = True
            break
        cdata = mod_classes.get(cur)
        if not cdata:
            break
        cur = cdata.get("base", "")
    cache[cname] = result
    return result


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Build sharded Source 2 SchemaSystem Explorer JSON from offline PE archive."
    )
    parser.add_argument(
        "--archive",
        default="versions/archive/2026-12-16_27459479",
        help="Archive directory containing CS2 PE binaries",
    )
    parser.add_argument(
        "--build-id",
        default="27459479",
        help="Build ID string for output metadata",
    )
    parser.add_argument(
        "--patch",
        default="1.42.0.2",
        help="CS2 patch version string",
    )
    parser.add_argument(
        "--prev-profile",
        default="versions/profiles/2026-12-07_27215354",
        help="Previous build profile directory for field offset diffs",
    )
    parser.add_argument(
        "--prev-build-id",
        default="27215354",
        help="Previous build ID string",
    )
    parser.add_argument(
        "--docs-dir",
        default="docs",
        help="Directory containing docs/*.md for cross-references",
    )
    parser.add_argument(
        "--out-dir",
        default="docs/api/v1/schemas",
        help="Output directory for index.json and <slug>.json shards",
    )
    args = parser.parse_args()

    t0 = time.time()
    if not os.path.isdir(args.archive):
        raise SystemExit(f"Archive directory not found: {args.archive}")

    os.makedirs(args.out_dir, exist_ok=True)

    # Remove stale shard files if any
    for old_f in os.listdir(args.out_dir):
        if old_f.endswith(".json"):
            os.remove(os.path.join(args.out_dir, old_f))

    files = sorted(
        f for f in os.listdir(args.archive)
        if f.lower().endswith((".dll", ".exe"))
    )

    per_mod_classes: Dict[str, Dict[str, Dict[str, Any]]] = {}
    per_mod_enums: Dict[str, Dict[str, Dict[str, Any]]] = {}
    class_modules: Dict[str, List[str]] = defaultdict(list)
    enum_modules: Dict[str, List[str]] = defaultdict(list)
    all_names: Set[str] = set()

    print(f"[*] Scanning {len(files)} binaries in {args.archive}...")
    for fname in files:
        fpath = os.path.join(args.archive, fname)
        pe = PEImage(fpath)
        classes, enums = pe.extract()
        if not classes and not enums:
            continue
        recovered_count = 0
        if recover_module_types is not None and classes:
            try:
                rec = recover_module_types(fpath)
                rec_classes = rec.get("classes", {}) if isinstance(rec, dict) else {}
                for cname, fidx_map in rec_classes.items():
                    cdata = classes.get(cname)
                    if not cdata:
                        continue
                    flds = cdata["fields"]
                    for fi, tstr in fidx_map.items():
                        if 0 <= fi < len(flds) and not flds[fi]["t"] and tstr:
                            flds[fi]["t"] = tstr
                            recovered_count += 1
            except Exception as exc:
                print(f"    [!] type recovery warning for {fname}: {exc}")
        per_mod_classes[fname] = classes
        per_mod_enums[fname] = enums
        for cname in classes:
            class_modules[cname].append(fname)
            all_names.add(cname)
        for ename in enums:
            enum_modules[ename].append(fname)
            all_names.add(ename)
        fcount = sum(len(c["fields"]) for c in classes.values())
        print(f"    {fname:32s}: {len(classes):4d} classes, {len(enums):4d} enums, {fcount:5d} fields (+{recovered_count} recovered)")

    # Cross-references: docs mentions
    doc_refs = scan_docs_mentions(args.docs_dir, all_names)

    # Cross-references: previous build offset diffs
    prev_schemas = load_prev_schemas(args.prev_profile)
    diff_status: Dict[str, str] = {}
    if prev_schemas:
        for mod, classes in per_mod_classes.items():
            for cname, cdata in classes.items():
                if cname not in prev_schemas:
                    diff_status[cname] = "new"
                    continue
                prev_fields = prev_schemas[cname]
                shifted = False
                for fld in cdata["fields"]:
                    old_off = prev_fields.get(fld["n"])
                    if old_off is not None and old_off != fld["o"]:
                        shifted = True
                        break
                status = "shifted" if shifted else "unchanged"
                # Upgrade to shifted if any module copy shifted
                if diff_status.get(cname) != "shifted":
                    diff_status[cname] = status

    # Cross-references: inheritance (derived), also_in, used_by, docs
    for mod, classes in per_mod_classes.items():
        derived_map: Dict[str, List[str]] = defaultdict(list)
        used_by_map: Dict[str, Set[str]] = defaultdict(set)
        known_in_mod = set(classes.keys()) | set(per_mod_enums.get(mod, {}).keys())

        for cname, cdata in classes.items():
            base = cdata["base"]
            if base and base in classes:
                derived_map[base].append(cname)
            for fld in cdata["fields"]:
                ftype = fld["t"]
                if ftype:
                    for tok in TYPE_IDENT_RE.findall(ftype):
                        if tok in known_in_mod and tok != cname:
                            used_by_map[tok].add(cname)

        for cname, cdata in classes.items():
            cdata["derived"] = sorted(derived_map.get(cname, []))
            cdata["used_by"] = sorted(used_by_map.get(cname, set()))
            cdata["also_in"] = sorted(m for m in class_modules[cname] if m != mod)
            cdata["docs"] = doc_refs.get(cname, [])

        for ename, edata in per_mod_enums.get(mod, {}).items():
            edata["also_in"] = sorted(m for m in enum_modules[ename] if m != mod)
            edata["used_by"] = sorted(used_by_map.get(ename, set()))
            edata["docs"] = doc_refs.get(ename, [])

    # Emit shards and build index
    modules_index: List[Dict[str, Any]] = []
    items_index: List[List[Any]] = []
    total_classes = 0
    total_enums = 0
    total_fields = 0
    total_entities = 0
    total_vdata = 0
    total_typed_fields = 0
    total_meta = 0
    total_shard_bytes = 0

    for mod in sorted(per_mod_classes.keys()):
        slug = module_slug(mod)
        classes = per_mod_classes[mod]
        enums = per_mod_enums[mod]
        entity_cache: Dict[str, bool] = {}

        mod_fields = 0
        for cname in sorted(classes.keys()):
            cdata = classes[cname]
            fc = len(cdata["fields"])
            mod_fields += fc
            total_classes += 1
            total_fields += fc

            has_meta = bool(cdata["meta"])
            total_meta += len(cdata["meta"])
            for fld in cdata["fields"]:
                if fld["t"]:
                    total_typed_fields += 1
                if "m" in fld:
                    has_meta = True
                    total_meta += len(fld["m"])

            flags = 0
            if is_entity_class(cname, classes, entity_cache):
                flags |= FLAG_ENTITY
                total_entities += 1
            if cname.endswith("VData"):
                flags |= FLAG_VDATA
                total_vdata += 1
            if has_meta:
                flags |= FLAG_HAS_META
            dstat = diff_status.get(cname)
            if dstat == "shifted":
                flags |= FLAG_SHIFTED
            elif dstat == "new":
                flags |= FLAG_NEW

            items_index.append([
                "c",
                cname,
                mod,
                cdata["size"],
                cdata["align"],
                cdata["base"],
                fc,
                flags,
            ])

        for ename in sorted(enums.keys()):
            edata = enums[ename]
            mc = len(edata["members"])
            total_enums += 1
            has_meta = bool(edata["meta"])
            total_meta += len(edata["meta"])
            for mem in edata["members"]:
                if "m" in mem:
                    has_meta = True
                    total_meta += len(mem["m"])
            flags = FLAG_HAS_META if has_meta else 0
            items_index.append([
                "e",
                ename,
                mod,
                edata["size"],
                mc,
                flags,
            ])

        shard = {
            "module": mod,
            "slug": slug,
            "build_id": args.build_id,
            "classes": dict(sorted(classes.items())),
            "enums": dict(sorted(enums.items())),
        }
        shard_path = os.path.join(args.out_dir, f"{slug}.json")
        with open(shard_path, "w", encoding="utf-8") as f:
            json.dump(shard, f, separators=(",", ":"))
        shard_size = os.path.getsize(shard_path)
        total_shard_bytes += shard_size

        modules_index.append({
            "name": mod,
            "slug": slug,
            "classes": len(classes),
            "enums": len(enums),
            "fields": mod_fields,
            "size_kb": round(shard_size / 1024.0, 1),
        })

    # Mirrors dict: only symbols present in >1 module
    mirrors: Dict[str, List[str]] = {}
    for name, mods in sorted(class_modules.items()):
        if len(mods) > 1:
            mirrors[name] = sorted(mods)
    for name, mods in sorted(enum_modules.items()):
        if len(mods) > 1 and name not in mirrors:
            mirrors[name] = sorted(mods)

    # Compact diffs dict: only non-unchanged classes
    diffs_compact = {
        k: v for k, v in sorted(diff_status.items()) if v != "unchanged"
    }

    index = {
        "build_id": args.build_id,
        "patch": args.patch,
        "prev_build_id": args.prev_build_id,
        "stats": {
            "modules": len(modules_index),
            "classes": total_classes,
            "enums": total_enums,
            "fields": total_fields,
            "entities": total_entities,
            "vdata": total_vdata,
            "typed_fields": total_typed_fields,
            "metadata_entries": total_meta,
        },
        "modules": modules_index,
        "items": items_index,
        "cross_refs": {
            "mirrors": mirrors,
            "docs": dict(sorted(doc_refs.items())),
            "diffs": diffs_compact,
        },
    }

    index_path = os.path.join(args.out_dir, "index.json")
    with open(index_path, "w", encoding="utf-8") as f:
        json.dump(index, f, separators=(",", ":"))
    index_size = os.path.getsize(index_path)

    elapsed = time.time() - t0
    print(f"\n{'='*64}")
    print(f" Schema Explorer Build Complete ({elapsed:.2f}s)")
    print(f"{'='*64}")
    print(f"  Modules:          {len(modules_index)}")
    print(f"  Classes:          {total_classes:,}")
    print(f"  Enums:            {total_enums:,}")
    print(f"  Fields:           {total_fields:,}")
    print(f"  Typed fields:     {total_typed_fields:,}")
    print(f"  Metadata entries: {total_meta:,}")
    print(f"  Entities:         {total_entities:,}")
    print(f"  VData classes:    {total_vdata:,}")
    print(f"  Mirrors:          {len(mirrors):,}")
    print(f"  Doc-linked names: {len(doc_refs):,}")
    print(f"  Diff entries:     {len(diffs_compact):,} (shifted={sum(1 for v in diffs_compact.values() if v=='shifted')}, new={sum(1 for v in diffs_compact.values() if v=='new')})")
    print(f"  index.json size:  {index_size:,} bytes ({index_size/1024:.1f} KB)")
    print(f"  Total shards:     {total_shard_bytes:,} bytes ({total_shard_bytes/1024/1024:.2f} MB)")
    print(f"  Total output:     {(total_shard_bytes+index_size)/1024/1024:.2f} MB")
    print(f"{'='*64}")


if __name__ == "__main__":
    main()
