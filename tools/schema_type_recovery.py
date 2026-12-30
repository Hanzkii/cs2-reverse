#!/usr/bin/env python3
"""
Source 2 Static Schema Field Type Recovery (stdlib-only, offline PE x86-64)

Recovers real C++ types for SchemaClassFieldData_t entries whose m_pType is 0
in the static PE image by symbolically executing `case 0` of each class's
SchemaClassInfoData_t::m_pfnHelper (+0x68) function.

Provenance (CS2 Build 27459479):
  - SchemaClassInfoData_t +0x30: SchemaClassFieldData_t* m_pFields (stride 0x20)
  - SchemaClassInfoData_t +0x50: CSchemaSystemTypeScope* (filled at runtime)
  - SchemaClassInfoData_t +0x68: void (*m_pfnHelper)(int action, SchemaClassInfoData_t*)
      Verified on client.dll C_BaseEntity @ 0x1821eff80 -> helper @ 0x1803f88f0
      (case 0 @ 0x1803f891f writes resolved CSchemaType* to [m_pFields + i*0x20 + 0x08]).
  - CSchemaSystemTypeScope vtable (schemasystem.dll @ 0x1800586f0):
      +0x28: Type_Builtin            (schemasystem.dll @ 0x180012310)
      +0x30: Type_Ptr                (schemasystem.dll @ 0x1800126a0, "%s*")
      +0x38: Type_Atomic             (schemasystem.dll @ 0x1800132d0)
      +0x40: Type_AtomicT            (schemasystem.dll @ 0x1800138f0, "%s< %s >")
      +0x48: Type_AtomicCollectionOfT(schemasystem.dll @ 0x180013ca0, "%s< %s >")
      +0x50: Type_AtomicTT           (schemasystem.dll @ 0x1800140c0, "%s< %s, %s >")
      +0x58: Type_AtomicI            (schemasystem.dll @ 0x180014460, "%s< %d >")
      +0x60: Type_DeclaredClass      (schemasystem.dll @ 0x180014930)
      +0x68: Type_DeclaredEnum       (schemasystem.dll @ 0x1800161a0)
      +0x70: Type_FixedArray         (schemasystem.dll @ 0x1800129f0, "%s[%d]")

Zero third-party dependencies. Zero Hungarian prefix guessing.
"""

from __future__ import annotations

import argparse
import os
import re
import struct
import time
from collections import Counter
from typing import Any, Dict, List, Optional, Tuple

# Verified builtin type enum (schemasystem.dll @ 0x180012310, indices 0..13)
BUILTIN_TYPES: Dict[int, str] = {
    0: "Invalid",
    1: "void",
    2: "char",
    3: "int8",
    4: "uint8",
    5: "int16",
    6: "uint16",
    7: "int32",
    8: "uint32",
    9: "int64",
    10: "uint64",
    11: "float32",
    12: "float64",
    13: "bool",
}

IDENT_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_:<> ,*\[\]]*$")
SIMPLE_IDENT_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")

# Register indices matching x86-64 ModRM/REX encoding
# 0=rax, 1=rcx, 2=rdx, 3=rbx, 4=rsp, 5=rbp, 6=rsi, 7=rdi, 8..15=r8..r15
REG_RSP = 4
REG_RBP = 5

# Symbolic value kinds
K_UNK = 0
K_INT = 1
K_STR = 2
K_TYPE = 3
K_CLS = 4
K_FIELDS = 5
K_SCOPE = 6
K_VTABLE = 7
K_STACK_PTR = 8
K_VTFN = 9

UNK = (K_UNK, None)


class MiniPE:
    """Minimal offline PE32+ image reader."""

    def __init__(self, path: str) -> None:
        with open(path, "rb") as f:
            self.data = f.read()
        self.size = len(self.data)
        self.path = path
        self.name = os.path.basename(path)
        self.ok = False
        self.image_base = 0
        self.sections: List[Tuple[str, int, int, int, int]] = []
        self._sec_map: Dict[str, Tuple[int, int, int, int]] = {}
        self._str_cache: Dict[int, str] = {}
        self._pdata_ranges: List[Tuple[int, int]] = []
        self._parse_headers()

    def _parse_headers(self) -> None:
        d = self.data
        if self.size < 0x100 or d[:2] != b"MZ":
            return
        pe_off = struct.unpack_from("<I", d, 0x3C)[0]
        if pe_off + 24 > self.size or d[pe_off : pe_off + 4] != b"PE\x00\x00":
            return
        num_sec = struct.unpack_from("<H", d, pe_off + 6)[0]
        opt_sz = struct.unpack_from("<H", d, pe_off + 20)[0]
        opt_off = pe_off + 24
        if opt_off + opt_sz > self.size:
            return
        magic = struct.unpack_from("<H", d, opt_off)[0]
        if magic != 0x20B:
            return
        self.image_base = struct.unpack_from("<Q", d, opt_off + 24)[0]
        sec_off = opt_off + opt_sz
        for i in range(num_sec):
            so = sec_off + i * 40
            if so + 40 > self.size:
                break
            sname = d[so : so + 8].rstrip(b"\x00").decode("ascii", "ignore")
            vsize, rva, rsize, roff = struct.unpack_from("<IIII", d, so + 8)
            tup = (sname, rva, vsize, roff, rsize)
            self.sections.append(tup)
            self._sec_map[sname] = (rva, vsize, roff, rsize)
        self.ok = ".text" in self._sec_map and ".data" in self._sec_map

    def sec_bounds_va(self, name: str) -> Optional[Tuple[int, int]]:
        s = self._sec_map.get(name)
        if not s:
            return None
        rva, vsize, _roff, rsize = s
        return (self.image_base + rva, self.image_base + rva + max(vsize, rsize))

    def in_sec(self, va: int, name: str) -> bool:
        b = self.sec_bounds_va(name)
        return b is not None and b[0] <= va < b[1]

    def va_to_off(self, va: int) -> Optional[int]:
        rva = va - self.image_base
        if rva < 0:
            return None
        for _nm, srva, vsize, roff, rsize in self.sections:
            if srva <= rva < srva + max(vsize, rsize):
                o = roff + (rva - srva)
                if o < roff + rsize and o < self.size:
                    return o
        return None

    def read_cstr(self, va: int, max_len: int = 192) -> str:
        cached = self._str_cache.get(va)
        if cached is not None:
            return cached
        o = self.va_to_off(va)
        if o is None:
            return ""
        end = self.data.find(b"\x00", o, min(self.size, o + max_len))
        if end == -1 or end == o:
            return ""
        raw = self.data[o:end]
        for b in raw:
            if b < 0x20 or b >= 0x7F:
                return ""
        s = raw.decode("ascii")
        if len(self._str_cache) < 200000:
            self._str_cache[va] = s
        return s

    def _detect_class_reg(self, fn_va: int) -> int:
        """Detect which register the prologue copies `rdx` (pClass) into."""
        o = self.va_to_off(fn_va)
        if o is None:
            return 14
        head = self.data[o : min(self.size, o + 0x24)]
        # Common MSVC `mov rXX, rdx` encodings:
        # 48 8b ea -> rbp, 48 8b f2 -> rsi, 48 8b fa -> rdi,
        # 49 8b d2 / 4c 8b e2 -> r12, 4c 8b ea -> r13, 4c 8b f2 -> r14, 4c 8b fa -> r15
        for pat, reg in (
            (b"\x4c\x8b\xfa", 15),
            (b"\x4c\x8b\xf2", 14),
            (b"\x4c\x8b\xea", 13),
            (b"\x4c\x8b\xe2", 12),
            (b"\x48\x8b\xea", 5),
            (b"\x48\x8b\xf2", 6),
            (b"\x48\x8b\xfa", 7),
        ):
            if pat in head:
                return reg
        return 14

    def find_case0_va(self, fn_va: int) -> Optional[Tuple[int, int]]:
        """Locate (case0_va, class_reg) inside a SchemaClassInfoData_t::m_pfnHelper function."""
        cls_reg = self._detect_class_reg(fn_va)
        o = self.va_to_off(fn_va)
        if o is None or o + 0x40 > self.size:
            return None
        d = self.data
        head = d[o : min(self.size, o + 0x60)]

        # Pattern A: MSVC jump table `cmp ecx, N` (83 f9 XX) followed by `ja` + `movsxd rax, ecx` +
        # `lea rbase, [rip+disp]` (48 8d 15/05/... disp32) + `mov ecx, [rbase+rax*4+jt_rva]`
        # + `add rcx, rbase; jmp rcx`
        idx = head.find(b"\x83\xf9")
        if idx != -1 and idx + 20 < len(head):
            # Look for `48 63 c1` (movsxd rax, ecx) within next 16 bytes
            m = head.find(b"\x48\x63\xc1", idx + 3, idx + 16)
            if m != -1 and m + 19 <= len(head):
                # lea rXX, [rip+disp32]
                lpos = m + 3
                if head[lpos] in (0x48, 0x4C) and head[lpos + 1] == 0x8D and (head[lpos + 2] & 0xC7) == 0x05:
                    disp = struct.unpack_from("<i", head, lpos + 3)[0]
                    base_va = fn_va + lpos + 7 + disp
                    # mov reg32, [base + rax*4 + disp32]
                    p = lpos + 7
                    if p + 7 <= len(head) and head[p] == 0x8B and (head[p + 1] & 0xC7) == 0x84:
                        jt_disp = struct.unpack_from("<i", head, p + 3)[0]
                        jt_va = base_va + jt_disp
                        jt_off = self.va_to_off(jt_va)
                        if jt_off is not None and jt_off + 4 <= self.size:
                            case0_rel = struct.unpack_from("<i", d, jt_off)[0]
                            case0_va = base_va + case0_rel
                            if self.in_sec(case0_va, ".text"):
                                return (case0_va, cls_reg)

        # Pattern B: Inline `test ecx, ecx; jz rel8/rel32` (85 c9 74 XX / 85 c9 0f 84 XXXXXXXX)
        tpos = head.find(b"\x85\xc9")
        if tpos != -1 and tpos + 6 < len(head):
            if head[tpos + 2] == 0x74:
                rel = struct.unpack_from("<b", head, tpos + 3)[0]
                tgt = fn_va + tpos + 4 + rel
                if self.in_sec(tgt, ".text"):
                    return (tgt, cls_reg)
            elif head[tpos + 2] == 0x0F and head[tpos + 3] == 0x84 and tpos + 8 <= len(head):
                rel = struct.unpack_from("<i", head, tpos + 4)[0]
                tgt = fn_va + tpos + 8 + rel
                if self.in_sec(tgt, ".text"):
                    return (tgt, cls_reg)

        # Pattern C: Inline `cmp ecx, 0` handled or no case 0 (e.g. `cmp ecx, 6` without jump table)
        return None


def _read_modrm_disp(data: bytes, pos: int, mod: int, rm: int, rex_b: int) -> Tuple[int, int, Optional[int], bool]:
    """Decode ModRM addressing mode (without RIP-rel special handling).
    Returns (new_pos, base_reg, disp, is_rip_rel)."""
    full_rm = rm | (rex_b << 3)
    if mod == 3:
        return pos, full_rm, None, False
    if mod == 0 and rm == 5:
        disp = struct.unpack_from("<i", data, pos)[0]
        return pos + 4, -1, disp, True
    if rm == 4:
        # SIB byte
        sib = data[pos]
        pos += 1
        sib_base = (sib & 7) | (rex_b << 3)
        if mod == 0 and (sib & 7) == 5:
            disp = struct.unpack_from("<i", data, pos)[0]
            return pos + 4, -1, disp, False
        if mod == 1:
            disp = struct.unpack_from("<b", data, pos)[0]
            return pos + 1, sib_base, disp, False
        if mod == 2:
            disp = struct.unpack_from("<i", data, pos)[0]
            return pos + 4, sib_base, disp, False
        return pos, sib_base, 0, False
    if mod == 1:
        disp = struct.unpack_from("<b", data, pos)[0]
        return pos + 1, full_rm, disp, False
    if mod == 2:
        disp = struct.unpack_from("<i", data, pos)[0]
        return pos + 4, full_rm, disp, False
    return pos, full_rm, 0, False


def _format_type(v: Tuple[int, Any]) -> Optional[str]:
    if v[0] == K_TYPE and isinstance(v[1], str) and v[1]:
        return v[1]
    return None


def _format_name(v: Tuple[int, Any]) -> Optional[str]:
    if v[0] == K_STR and isinstance(v[1], str) and v[1]:
        return v[1]
    return None


def _format_int(v: Tuple[int, Any]) -> Optional[int]:
    if v[0] == K_INT and isinstance(v[1], int):
        return v[1]
    return None


def emulate_case0(
    pe: MiniPE,
    start_va: int,
    cls_reg: int = 14,
    max_steps: int = 2500,
    unhandled_vt: Optional[Counter] = None,
) -> Dict[int, str]:
    """
    Symbolically execute `case 0` of SchemaClassInfoData_t::m_pfnHelper.
    Returns {field_index: recovered_type_name}.
    """
    data = pe.data
    text_bounds = pe.sec_bounds_va(".text")
    if text_bounds is None:
        return {}
    text_lo, text_hi = text_bounds

    regs: List[Tuple[int, Any]] = [UNK] * 16
    regs[1] = (K_INT, 0)     # rcx = action = 0
    regs[2] = (K_CLS, 0)     # rdx = pClass
    regs[REG_RSP] = (K_STACK_PTR, 0)
    if cls_reg != REG_RBP:
        regs[REG_RBP] = (K_STACK_PTR, 0)
    regs[cls_reg] = (K_CLS, 0)

    stack: Dict[int, Tuple[int, Any]] = {}
    recovered: Dict[int, str] = {}

    def read_mem(base_val: Tuple[int, Any], disp: int) -> Tuple[int, Any]:
        bk = base_val[0]
        if bk == K_STACK_PTR:
            return stack.get(base_val[1] + disp, UNK)
        if bk == K_CLS:
            if disp == 0x30:
                return (K_FIELDS, 0)
            if disp == 0x50:
                return (K_SCOPE, 0)
            return UNK
        if bk == K_SCOPE:
            if disp == 0:
                return (K_VTABLE, 0)
            return UNK
        if bk == K_VTABLE:
            return (K_VTFN, disp)
        if bk == K_FIELDS:
            return UNK
        return UNK

    def write_mem(base_val: Tuple[int, Any], disp: int, val: Tuple[int, Any]) -> None:
        bk = base_val[0]
        if bk == K_STACK_PTR:
            stack[base_val[1] + disp] = val
            return
        if bk == K_FIELDS:
            # m_pFields[i].m_pType is at offset i * 0x20 + 0x08
            if disp >= 8 and (disp - 8) % 0x20 == 0:
                idx = (disp - 8) // 0x20
                tname = _format_type(val)
                if tname:
                    recovered[idx] = tname

    def handle_vtable_call(vt_off: int, regs: List[Tuple[int, Any]]) -> None:
        # Windows x64 ABI:
        #   rcx (1) = this (CSchemaSystemTypeScope*)
        #   rdx (2) = out (CSchemaType**)
        #   r8  (8) = arg3
        #   r9  (9) = arg4
        #   [rsp+0x20] = arg5
        #   [rsp+0x28] = arg6
        #   [rsp+0x30] = arg7
        #   [rsp+0x38] = arg8
        out_ptr = regs[2]
        rsp = regs[REG_RSP][1] if regs[REG_RSP][0] == K_STACK_PTR else 0
        result_type: Optional[str] = None

        if vt_off == 0x28:
            # Type_Builtin(out, int builtin_id)
            bid = _format_int(regs[8])
            if bid is not None:
                result_type = BUILTIN_TYPES.get(bid)
        elif vt_off == 0x30:
            # Type_Ptr(out, CSchemaType* inner)
            inner = _format_type(regs[8])
            if inner:
                result_type = f"{inner}*"
        elif vt_off == 0x38:
            # Type_Atomic(out, const char* name, int size, uint8 align)
            nm = _format_name(regs[8])
            if nm:
                result_type = nm
        elif vt_off == 0x40:
            # Type_AtomicT(out, const char* name, int size, uint8 align, CSchemaType* inner)
            nm = _format_name(regs[8])
            inner = _format_type(stack.get(rsp + 0x28, UNK))
            if nm and inner:
                result_type = f"{nm}< {inner} >"
            elif nm:
                result_type = nm
        elif vt_off == 0x48:
            # Type_AtomicCollectionOfT(out, const char* name, int size, uint8 align,
            #                          uint16 elem_size, CSchemaType* elem_type, ...)
            nm = _format_name(regs[8])
            inner = _format_type(stack.get(rsp + 0x30, UNK))
            if nm and inner:
                result_type = f"{nm}< {inner} >"
            elif nm:
                result_type = nm
        elif vt_off == 0x50:
            # Type_AtomicTT(out, const char* name, int size, uint8 align,
            #               CSchemaType* inner1, CSchemaType* inner2)
            nm = _format_name(regs[8])
            t1 = _format_type(stack.get(rsp + 0x28, UNK))
            t2 = _format_type(stack.get(rsp + 0x30, UNK))
            if nm and t1 and t2:
                result_type = f"{nm}< {t1}, {t2} >"
            elif nm and t1:
                result_type = f"{nm}< {t1}, ? >"
        elif vt_off == 0x58:
            # Type_AtomicI(out, const char* name, int size, uint8 align, int arg_i)
            nm = _format_name(regs[8])
            ival = _format_int(stack.get(rsp + 0x28, UNK))
            if nm and ival is not None:
                result_type = f"{nm}< {ival} >"
            elif nm:
                result_type = nm
        elif vt_off == 0x60:
            # Type_DeclaredClass(out, const char* name)
            nm = _format_name(regs[8])
            if nm:
                result_type = nm
        elif vt_off == 0x68:
            # Type_DeclaredEnum(out, const char* name)
            nm = _format_name(regs[8])
            if nm:
                result_type = nm
        elif vt_off == 0x70:
            # Type_FixedArray(out, CSchemaType* elem_type, int count, uint8 elem_align, ...)
            elem = _format_type(regs[8])
            cnt = _format_int(regs[9])
            if elem and cnt is not None and cnt >= 0:
                result_type = f"{elem}[{cnt}]"
        elif vt_off == 0x80:
            # Type_Bitfield(out, int bit_count) — schemasystem.dll @ 0x180012f90 ("bitfield:%d")
            bits = _format_int(regs[8])
            if bits is not None and bits > 0:
                result_type = f"bitfield:{bits}"
        else:
            if unhandled_vt is not None:
                unhandled_vt[vt_off] += 1

        if result_type and out_ptr[0] == K_STACK_PTR:
            stack[out_ptr[1]] = (K_TYPE, result_type)
            regs[0] = out_ptr  # returns out pointer in rax
        elif out_ptr[0] == K_STACK_PTR:
            stack[out_ptr[1]] = UNK
            regs[0] = out_ptr
        else:
            regs[0] = UNK

    def _exec(
        start_addr: int,
        regs: List[Tuple[int, Any]],
        depth: int,
        steps_left: List[int],
    ) -> None:
        va = start_addr
        while steps_left[0] > 0:
            steps_left[0] -= 1
            if not (text_lo <= va < text_hi):
                break
            off = pe.va_to_off(va)
            if off is None or off + 16 > pe.size:
                break

            p = off
            has_66 = False
            if data[p] == 0x66:
                has_66 = True
                p += 1

            rex = 0
            if 0x40 <= data[p] <= 0x4F:
                rex = data[p]
                p += 1
            rex_w = (rex >> 3) & 1
            rex_r = (rex >> 2) & 1
            rex_b = rex & 1

            op = data[p]
            p += 1

            # RET
            if op == 0xC3:
                break
            # INT3 / NOP
            if op in (0xCC, 0x90):
                break
            # PUSH reg
            if 0x50 <= op <= 0x57:
                va += (p - off)
                continue
            # POP reg
            if 0x58 <= op <= 0x5F:
                va += (p - off)
                continue

            # Short JMP
            if op == 0xEB:
                rel = struct.unpack_from("<b", data, p)[0]
                va = va + (p + 1 - off) + rel
                continue
            # Near JMP
            if op == 0xE9:
                rel = struct.unpack_from("<i", data, p)[0]
                va = va + (p + 4 - off) + rel
                continue
            # Conditional short/near jumps — stop (case 0 is straight-line code)
            if 0x70 <= op <= 0x7F:
                break
            # Direct CALL rel32 — follow bounded compiler-outlined schema type helpers
            if op == 0xE8:
                rel = struct.unpack_from("<i", data, p)[0]
                next_va = va + (p + 4 - off)
                tgt_va = next_va + rel
                if (
                    depth < 2
                    and text_lo <= tgt_va < text_hi
                    and (regs[1][0] == K_SCOPE or regs[2][0] == K_SCOPE)
                    and regs[REG_RSP][0] == K_STACK_PTR
                ):
                    callee_regs = list(regs)
                    callee_regs[REG_RSP] = (K_STACK_PTR, regs[REG_RSP][1] - 0x200)
                    _exec(tgt_va, callee_regs, depth + 1, steps_left)
                    regs[0] = callee_regs[0]
                else:
                    regs[0] = UNK
                va = next_va
                continue

            # Two-byte opcode 0x0F ...
            if op == 0x0F:
                op2 = data[p]
                p += 1
                if 0x80 <= op2 <= 0x8F:
                    break
                # movzx r32, r/m8 (0F B6) or r/m16 (0F B7)
                if op2 in (0xB6, 0xB7):
                    modrm = data[p]
                    p += 1
                    mod = (modrm >> 6) & 3
                    reg = ((modrm >> 3) & 7) | (rex_r << 3)
                    rm = modrm & 7
                    p, base, disp, is_rip = _read_modrm_disp(data, p, mod, rm, rex_b)
                    regs[reg] = UNK
                    va += (p - off)
                    continue
                # nop multi-byte (0F 1F ...)
                if op2 == 0x1F:
                    modrm = data[p]
                    p += 1
                    mod = (modrm >> 6) & 3
                    rm = modrm & 7
                    p, _, _, _ = _read_modrm_disp(data, p, mod, rm, rex_b)
                    va += (p - off)
                    continue
                break

            # MOV reg32/64, imm (0xB8..0xBF)
            if 0xB8 <= op <= 0xBF:
                reg = (op - 0xB8) | (rex_b << 3)
                if rex_w:
                    imm = struct.unpack_from("<q", data, p)[0]
                    p += 8
                elif has_66:
                    imm = struct.unpack_from("<H", data, p)[0]
                    p += 2
                else:
                    imm = struct.unpack_from("<I", data, p)[0]
                    p += 4
                regs[reg] = (K_INT, imm)
                va += (p - off)
                continue

            # MOV r/m8, r8 (0x88)
            if op == 0x88:
                modrm = data[p]
                p += 1
                mod = (modrm >> 6) & 3
                reg = ((modrm >> 3) & 7) | (rex_r << 3)
                rm = modrm & 7
                p, base, disp, is_rip = _read_modrm_disp(data, p, mod, rm, rex_b)
                if mod != 3 and not is_rip and base != -1:
                    write_mem(regs[base], disp or 0, regs[reg])
                va += (p - off)
                continue

            # MOV r/m64|32|16, reg (0x89)
            if op == 0x89:
                modrm = data[p]
                p += 1
                mod = (modrm >> 6) & 3
                reg = ((modrm >> 3) & 7) | (rex_r << 3)
                rm = modrm & 7
                p, base, disp, is_rip = _read_modrm_disp(data, p, mod, rm, rex_b)
                if mod == 3:
                    regs[base] = regs[reg]
                elif not is_rip and base != -1:
                    write_mem(regs[base], disp or 0, regs[reg])
                va += (p - off)
                continue

            # MOV reg, r/m64|32 (0x8B)
            if op == 0x8B:
                modrm = data[p]
                p += 1
                mod = (modrm >> 6) & 3
                reg = ((modrm >> 3) & 7) | (rex_r << 3)
                rm = modrm & 7
                p, base, disp, is_rip = _read_modrm_disp(data, p, mod, rm, rex_b)
                if mod == 3:
                    regs[reg] = regs[base]
                elif is_rip:
                    regs[reg] = UNK
                elif base != -1:
                    regs[reg] = read_mem(regs[base], disp or 0)
                else:
                    regs[reg] = UNK
                va += (p - off)
                continue

            # LEA reg, [mem] (0x8D)
            if op == 0x8D:
                modrm = data[p]
                p += 1
                mod = (modrm >> 6) & 3
                reg = ((modrm >> 3) & 7) | (rex_r << 3)
                rm = modrm & 7
                p, base, disp, is_rip = _read_modrm_disp(data, p, mod, rm, rex_b)
                insn_len = p - off
                if is_rip:
                    target_va = va + insn_len + (disp or 0)
                    s = pe.read_cstr(target_va)
                    if s:
                        regs[reg] = (K_STR, s)
                    else:
                        regs[reg] = (K_INT, target_va)
                elif base != -1 and regs[base][0] == K_STACK_PTR:
                    regs[reg] = (K_STACK_PTR, regs[base][1] + (disp or 0))
                else:
                    regs[reg] = UNK
                va += insn_len
                continue

            # XOR r/m32|64, reg (0x31 / 0x33)
            if op in (0x31, 0x33):
                modrm = data[p]
                p += 1
                mod = (modrm >> 6) & 3
                reg = ((modrm >> 3) & 7) | (rex_r << 3)
                rm = modrm & 7
                p, base, disp, is_rip = _read_modrm_disp(data, p, mod, rm, rex_b)
                if mod == 3 and base == reg:
                    regs[reg] = (K_INT, 0)
                elif mod == 3:
                    dst = base if op == 0x31 else reg
                    regs[dst] = UNK
                va += (p - off)
                continue

            # MOV r/m8, imm8 (0xC6)
            if op == 0xC6:
                modrm = data[p]
                p += 1
                mod = (modrm >> 6) & 3
                rm = modrm & 7
                p, base, disp, is_rip = _read_modrm_disp(data, p, mod, rm, rex_b)
                imm = data[p]
                p += 1
                if mod != 3 and not is_rip and base != -1:
                    write_mem(regs[base], disp or 0, (K_INT, imm))
                va += (p - off)
                continue

            # MOV r/m16|32|64, imm16|32 (0xC7)
            if op == 0xC7:
                modrm = data[p]
                p += 1
                mod = (modrm >> 6) & 3
                rm = modrm & 7
                p, base, disp, is_rip = _read_modrm_disp(data, p, mod, rm, rex_b)
                if has_66:
                    imm = struct.unpack_from("<H", data, p)[0]
                    p += 2
                else:
                    imm = struct.unpack_from("<i", data, p)[0]
                    p += 4
                if mod == 3:
                    regs[base] = (K_INT, imm)
                elif not is_rip and base != -1:
                    write_mem(regs[base], disp or 0, (K_INT, imm))
                va += (p - off)
                continue

            # Arithmetic immediate (0x83 / 0x81) — mainly rsp/rbp adjustments or nop
            if op in (0x81, 0x83):
                modrm = data[p]
                p += 1
                mod = (modrm >> 6) & 3
                ext = (modrm >> 3) & 7
                rm = modrm & 7
                p, base, disp, is_rip = _read_modrm_disp(data, p, mod, rm, rex_b)
                if op == 0x83:
                    imm = struct.unpack_from("<b", data, p)[0]
                    p += 1
                else:
                    imm = struct.unpack_from("<i", data, p)[0]
                    p += 4
                if mod == 3 and base == REG_RSP and regs[REG_RSP][0] == K_STACK_PTR:
                    if ext == 0:
                        regs[REG_RSP] = (K_STACK_PTR, regs[REG_RSP][1] + imm)
                    elif ext == 5:
                        regs[REG_RSP] = (K_STACK_PTR, regs[REG_RSP][1] - imm)
                va += (p - off)
                continue

            # MOVABS / test / call [reg+disp] (0xFF)
            if op == 0xFF:
                modrm = data[p]
                p += 1
                mod = (modrm >> 6) & 3
                ext = (modrm >> 3) & 7
                rm = modrm & 7
                p, base, disp, is_rip = _read_modrm_disp(data, p, mod, rm, rex_b)
                if ext == 2:  # CALL r/m64
                    if mod != 3 and not is_rip and base != -1 and regs[base][0] == K_VTABLE:
                        handle_vtable_call(disp or 0, regs)
                        va += (p - off)
                        continue
                    if mod == 3 and regs[base][0] == K_VTFN:
                        handle_vtable_call(regs[base][1], regs)
                        va += (p - off)
                        continue
                    if mod != 3 and is_rip:
                        # Indirect IAT/global call — stop or skip
                        regs[0] = UNK
                        va += (p - off)
                        continue
                    break
                elif ext == 4:  # JMP r/m64
                    break
                va += (p - off)
                continue

            # Unknown opcode — stop cleanly
            break

    _exec(start_va, regs, 0, [max_steps])
    return recovered


def recover_module_types(pe_path: str, verbose: bool = False) -> Dict[str, Any]:
    """
    Scan a single PE32+ binary for SchemaClassInfoData_t descriptors and recover
    types for all untyped (m_pType == 0) fields via `case 0` of +0x68 m_pfnHelper.
    """
    t0 = time.perf_counter()
    pe = MiniPE(pe_path)
    if not pe.ok:
        return {"module": os.path.basename(pe_path), "ok": False, "classes": {}}

    data = pe.data
    unpack_from = struct.unpack_from
    data_len = pe.size
    classes_out: Dict[str, Dict[int, str]] = {}
    stats = {
        "module": pe.name,
        "ok": True,
        "classes_scanned": 0,
        "classes_with_helper": 0,
        "classes_with_case0": 0,
        "untyped_fields": 0,
        "recovered_fields": 0,
        "unhandled_vtable": Counter(),
    }

    text_bounds = pe.sec_bounds_va(".text")
    data_bounds = pe.sec_bounds_va(".data")
    rdata_bounds = pe.sec_bounds_va(".rdata")
    if not (text_bounds and data_bounds and rdata_bounds):
        return {"module": pe.name, "ok": False, "classes": {}}
    r_lo, r_hi = rdata_bounds
    d_lo, d_hi = data_bounds

    def is_data_or_rdata(v: int) -> bool:
        return (d_lo <= v < d_hi) or (r_lo <= v < r_hi)

    for sname, srva, _vsize, roff, rsize in pe.sections:
        if sname not in (".data", ".rdata"):
            continue
        end_off = min(data_len, roff + rsize) - 0x70
        if end_off <= roff:
            continue
        for off in range(roff, end_off, 8):
            if unpack_from("<Q", data, off)[0] != 0:
                continue
            # Exclude SchemaEnumInfoData_t (min/max = -1 at +0x38/+0x40)
            if unpack_from("<Q", data, off + 0x38)[0] == 0xFFFFFFFFFFFFFFFF:
                continue
            name_va = unpack_from("<Q", data, off + 8)[0]
            if not (r_lo <= name_va < r_hi):
                continue
            if unpack_from("<Q", data, off + 0x10)[0] != 0:
                continue
            nfields = unpack_from("<H", data, off + 0x24)[0]
            nmeta = unpack_from("<H", data, off + 0x26)[0]
            if nfields == 0 or nfields > 2048 or nmeta > 64:
                continue
            fields_va = unpack_from("<Q", data, off + 0x30)[0]
            if not is_data_or_rdata(fields_va):
                continue
            cname = pe.read_cstr(name_va, 128)
            if not cname or not IDENT_RE.match(cname):
                continue
            foff = pe.va_to_off(fields_va)
            if foff is None or foff + nfields * 0x20 > data_len:
                continue
            # Quick verify first field name
            f0_name = pe.read_cstr(unpack_from("<Q", data, foff)[0], 128)
            if not f0_name or not SIMPLE_IDENT_RE.match(f0_name):
                continue

            # Collect untyped field indices (ft_va == 0)
            untyped_indices: List[int] = []
            for fi in range(nfields):
                ft_va = unpack_from("<Q", data, foff + fi * 0x20 + 8)[0]
                if ft_va == 0:
                    untyped_indices.append(fi)

            stats["classes_scanned"] += 1
            stats["untyped_fields"] += len(untyped_indices)
            if not untyped_indices:
                continue

            helper_va = unpack_from("<Q", data, off + 0x68)[0]
            if not (text_bounds[0] <= helper_va < text_bounds[1]):
                continue
            stats["classes_with_helper"] += 1

            c0 = pe.find_case0_va(helper_va)
            if c0 is None:
                continue
            case0_va, cls_reg = c0
            stats["classes_with_case0"] += 1

            rec = emulate_case0(pe, case0_va, cls_reg=cls_reg, unhandled_vt=stats["unhandled_vtable"])
            filtered = {idx: t for idx, t in rec.items() if idx in untyped_indices}
            if filtered:
                classes_out[cname] = filtered
                stats["recovered_fields"] += len(filtered)

    stats["elapsed_s"] = round(time.perf_counter() - t0, 3)
    stats["classes"] = classes_out
    if verbose:
        ut = stats["untyped_fields"]
        rc = stats["recovered_fields"]
        pct = (100.0 * rc / ut) if ut else 100.0
        print(
            f"  {pe.name:30s} cls={stats['classes_scanned']:4d} "
            f"untyped={ut:5d} recovered={rc:5d} ({pct:5.1f}%) "
            f"[{stats['elapsed_s']:.2f}s]"
        )
    return stats


def main() -> None:
    parser = argparse.ArgumentParser(description="Recover untyped CS2 schema field types from +0x68 m_pfnHelper")
    parser.add_argument(
        "--archive",
        default=os.path.join("versions", "archive", "2026-12-16_27459479"),
        help="Path to version archive directory",
    )
    parser.add_argument("--module", default="client.dll", help="Single DLL to analyze (default: client.dll)")
    parser.add_argument("--all", action="store_true", help="Analyze all DLLs in archive")
    parser.add_argument("--show-class", default="C_BaseEntity", help="Print recovered fields for this class")
    args = parser.parse_args()

    if args.all:
        dlls = sorted(f for f in os.listdir(args.archive) if f.lower().endswith(".dll"))
    else:
        dlls = [args.module]

    tot_cls = 0
    tot_ut = 0
    tot_rc = 0
    tot_vt: Counter = Counter()
    t0 = time.perf_counter()

    for dll in dlls:
        path = os.path.join(args.archive, dll)
        if not os.path.isfile(path):
            continue
        res = recover_module_types(path, verbose=True)
        if not res.get("ok"):
            continue
        tot_cls += res["classes_scanned"]
        tot_ut += res["untyped_fields"]
        tot_rc += res["recovered_fields"]
        tot_vt.update(res["unhandled_vtable"])

        if args.show_class and args.show_class in res["classes"] and dll.lower() == args.module.lower():
            print(f"\nSample: {dll} :: {args.show_class}")
            for idx, tname in sorted(res["classes"][args.show_class].items()):
                print(f"  [{idx:3d}] {tname}")
            print()

    pct = (100.0 * tot_rc / tot_ut) if tot_ut else 100.0
    print(f"\nTOTAL: {tot_cls} classes, {tot_ut} untyped fields, {tot_rc} recovered ({pct:.2f}%) in {time.perf_counter()-t0:.2f}s")
    if tot_vt:
        print("Unhandled CSchemaSystemTypeScope vtable offsets:", dict(tot_vt.most_common()))


if __name__ == "__main__":
    main()
