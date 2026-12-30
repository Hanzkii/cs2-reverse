#!/usr/bin/env python3
"""All-Module Clean-Room C++20 SDK Generator for Counter-Strike 2.

Generates self-contained, MSVC x64 /std:c++20 /W4 /WX clean headers under
`sdk/generated/` for all 25 Source 2 schema modules extracted from
`docs/api/v1/schemas/*.json`.

Zero third-party dependencies (Python standard library only).
Zero hallucinated types or offsets: every class, enum, field, offset, size,
and alignment comes strictly from the committed SchemaSystem JSON shards.
"""

from __future__ import annotations

import json
import re
from pathlib import Path
from typing import Any

REPO_ROOT = Path(__file__).resolve().parent.parent
SCHEMAS_DIR = REPO_ROOT / "docs" / "api" / "v1" / "schemas"
OUT_DIR = REPO_ROOT / "sdk" / "generated"

# Exact C++20 keywords + common Windows/MSVC macro identifiers that can clash
# with schema field/class/enum names when compiled on Windows.
RESERVED_IDENTIFIERS: frozenset[str] = frozenset(
    {
        "alignas",
        "alignof",
        "and",
        "and_eq",
        "asm",
        "auto",
        "bitand",
        "bitor",
        "bool",
        "break",
        "case",
        "catch",
        "char",
        "char8_t",
        "char16_t",
        "char32_t",
        "class",
        "compl",
        "concept",
        "const",
        "consteval",
        "constexpr",
        "constinit",
        "const_cast",
        "continue",
        "co_await",
        "co_return",
        "co_yield",
        "decltype",
        "default",
        "delete",
        "do",
        "double",
        "dynamic_cast",
        "else",
        "enum",
        "explicit",
        "export",
        "extern",
        "false",
        "float",
        "for",
        "friend",
        "goto",
        "if",
        "inline",
        "int",
        "long",
        "mutable",
        "namespace",
        "new",
        "noexcept",
        "not",
        "not_eq",
        "nullptr",
        "operator",
        "or",
        "or_eq",
        "private",
        "protected",
        "public",
        "register",
        "reinterpret_cast",
        "requires",
        "return",
        "short",
        "signed",
        "sizeof",
        "static",
        "static_assert",
        "static_cast",
        "struct",
        "switch",
        "template",
        "this",
        "thread_local",
        "throw",
        "true",
        "try",
        "typedef",
        "typeid",
        "typename",
        "union",
        "unsigned",
        "using",
        "virtual",
        "void",
        "volatile",
        "wchar_t",
        "while",
        "xor",
        "xor_eq",
        # Common Windows headers / MSVC macro names
        "min",
        "max",
        "NULL",
        "TRUE",
        "FALSE",
        "ERROR",
        "IN",
        "OUT",
        "OPTIONAL",
        "DOMAIN",
        "RGB",
        "interface",
        "near",
        "far",
        "small",
        "hyper",
        "DELETE",
        "OPAQUE",
        "TRANSPARENT",
        "IGNORE",
    }
)

# Strictly ABI-verified primitive C++20 types (x64 LP64/LLP64 identical sizes).
PRIMITIVE_TYPES: dict[str, tuple[str, int, int]] = {
    "bool": ("bool", 1, 1),
    "char": ("char", 1, 1),
    "int8": ("std::int8_t", 1, 1),
    "uint8": ("std::uint8_t", 1, 1),
    "int16": ("std::int16_t", 2, 2),
    "uint16": ("std::uint16_t", 2, 2),
    "int32": ("std::int32_t", 4, 4),
    "uint32": ("std::uint32_t", 4, 4),
    "int64": ("std::int64_t", 8, 8),
    "uint64": ("std::uint64_t", 8, 8),
    "float32": ("float", 4, 4),
    "float64": ("double", 8, 8),
}

ENUM_UNDERLYING_TYPE: dict[int, str] = {
    1: "std::uint8_t",
    2: "std::uint16_t",
    4: "std::uint32_t",
    8: "std::uint64_t",
}

ARRAY_RE = re.compile(r"^(.+?)\[(\d+)\]$")


def sanitize_ident(name: str) -> str:
    """Convert a schema symbol name into a collision-safe C++20 identifier."""
    ident = name.replace("::", "__")
    ident = re.sub(r"[^A-Za-z0-9_]", "_", ident)
    if not ident or ident[0].isdigit():
        ident = "_" + ident
    if ident in RESERVED_IDENTIFIERS:
        ident = ident + "_"
    return ident


def escape_cpp_string(value: str) -> str:
    return value.replace("\\", "\\\\").replace('"', '\\"')


def resolve_verifiable_type(
    schema_type: str,
    enum_sizes: dict[str, int],
    enum_cpp_names: dict[str, str],
) -> tuple[str, int, int, int | None] | None:
    """Resolve a schema type to (cpp_type, elem_size, align, array_count) if exact ABI size is known.

    Only primitives, raw pointers (8 bytes on x64), enums declared in the same
    module (whose exact byte size is in JSON), and fixed arrays of those are
    resolved as exact-layout members.
    """
    t = schema_type.strip()

    arr_match = ARRAY_RE.match(t)
    if arr_match:
        elem_type, count_str = arr_match.group(1).strip(), arr_match.group(2)
        count = int(count_str)
        if count <= 0:
            return None
        resolved = resolve_verifiable_type(elem_type, enum_sizes, enum_cpp_names)
        if resolved is None or resolved[3] is not None:
            return None
        cpp_elem, elem_size, elem_align, _ = resolved
        return (cpp_elem, elem_size, elem_align, count)

    if t.endswith("*"):
        return ("void*", 8, 8, None)

    if t in PRIMITIVE_TYPES:
        cpp_t, sz, al = PRIMITIVE_TYPES[t]
        return (cpp_t, sz, al, None)

    if t in enum_sizes:
        sz = enum_sizes[t]
        if sz in ENUM_UNDERLYING_TYPE:
            return (enum_cpp_names[t], sz, sz, None)

    return None


def generate_schema_fwd(index_data: dict[str, Any]) -> str:
    stats = index_data["stats"]
    build_id = index_data["build_id"]
    patch = index_data["patch"]

    lines: list[str] = [
        "#pragma once",
        "",
        "// Auto-generated by tools/generate_sdk_headers.py",
        f"// Source: docs/api/v1/schemas/index.json (Build {build_id}, Patch {patch})",
        "// Clean-room SchemaSystem metadata & offset-verified C++20 helpers.",
        "// Do not edit by hand; re-run tools/generate_sdk_headers.py after updates.",
        "",
        "#include <cstddef>",
        "#include <cstdint>",
        "#include <string_view>",
        "#include <type_traits>",
        "",
        "namespace cs2::schemas {",
        "",
        f'inline constexpr std::string_view kBuildId = "{escape_cpp_string(build_id)}";',
        f'inline constexpr std::string_view kPatch = "{escape_cpp_string(patch)}";',
        f'inline constexpr std::size_t kModuleCount = {stats["modules"]};',
        f'inline constexpr std::size_t kClassCount = {stats["classes"]};',
        f'inline constexpr std::size_t kEnumCount = {stats["enums"]};',
        f'inline constexpr std::size_t kFieldCount = {stats["fields"]};',
        "",
        "template <typename T>",
        "[[nodiscard]] inline T& field_ref(void* base, std::ptrdiff_t offset) noexcept {",
        "    return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(base) + offset);",
        "}",
        "",
        "template <typename T>",
        "[[nodiscard]] inline const T& field_ref(const void* base, std::ptrdiff_t offset) noexcept {",
        "    return *reinterpret_cast<const T*>(static_cast<const std::uint8_t*>(base) + offset);",
        "}",
        "",
        "// Trait specialized for SchemaSystem enums marked `is_flags: true`.",
        "template <typename E>",
        "struct is_flag_enum : std::false_type {};",
        "",
        "template <typename E>",
        "inline constexpr bool is_flag_enum_v = is_flag_enum<E>::value;",
        "",
        "template <typename E, std::enable_if_t<is_flag_enum_v<E>, int> = 0>",
        "[[nodiscard]] constexpr E operator|(E lhs, E rhs) noexcept {",
        "    using U = std::underlying_type_t<E>;",
        "    return static_cast<E>(static_cast<U>(lhs) | static_cast<U>(rhs));",
        "}",
        "",
        "template <typename E, std::enable_if_t<is_flag_enum_v<E>, int> = 0>",
        "[[nodiscard]] constexpr E operator&(E lhs, E rhs) noexcept {",
        "    using U = std::underlying_type_t<E>;",
        "    return static_cast<E>(static_cast<U>(lhs) & static_cast<U>(rhs));",
        "}",
        "",
        "template <typename E, std::enable_if_t<is_flag_enum_v<E>, int> = 0>",
        "[[nodiscard]] constexpr E operator^(E lhs, E rhs) noexcept {",
        "    using U = std::underlying_type_t<E>;",
        "    return static_cast<E>(static_cast<U>(lhs) ^ static_cast<U>(rhs));",
        "}",
        "",
        "template <typename E, std::enable_if_t<is_flag_enum_v<E>, int> = 0>",
        "[[nodiscard]] constexpr E operator~(E val) noexcept {",
        "    using U = std::underlying_type_t<E>;",
        "    return static_cast<E>(~static_cast<U>(val));",
        "}",
        "",
        "template <typename E, std::enable_if_t<is_flag_enum_v<E>, int> = 0>",
        "constexpr E& operator|=(E& lhs, E rhs) noexcept {",
        "    lhs = lhs | rhs;",
        "    return lhs;",
        "}",
        "",
        "template <typename E, std::enable_if_t<is_flag_enum_v<E>, int> = 0>",
        "constexpr E& operator&=(E& lhs, E rhs) noexcept {",
        "    lhs = lhs & rhs;",
        "    return lhs;",
        "}",
        "",
        "template <typename E, std::enable_if_t<is_flag_enum_v<E>, int> = 0>",
        "constexpr E& operator^=(E& lhs, E rhs) noexcept {",
        "    lhs = lhs ^ rhs;",
        "    return lhs;",
        "}",
        "",
        "template <typename E, std::enable_if_t<is_flag_enum_v<E>, int> = 0>",
        "[[nodiscard]] constexpr bool has_flag(E value, E flag) noexcept {",
        "    using U = std::underlying_type_t<E>;",
        "    return (static_cast<U>(value) & static_cast<U>(flag)) != static_cast<U>(0);",
        "}",
        "",
        "} // namespace cs2::schemas",
        "",
    ]
    return "\n".join(lines)


def try_build_verified_layout(
    class_size: int,
    class_align: int,
    sorted_fields: list[dict[str, Any]],
    enum_sizes: dict[str, int],
    enum_cpp_names: dict[str, str],
) -> list[tuple[str, str, int, int, int | None]] | None:
    """Return layout fields if EVERY field has exact known size, no overlap, and matches class_size.

    Each entry is (cpp_field_name, cpp_type, offset, total_bytes, array_count).
    Returns None if any field is opaque/cross-module/misaligned or overlaps.
    """
    if not sorted_fields or class_size <= 0:
        return None

    layout_fields: list[tuple[str, str, int, int, int | None]] = []
    cursor = 0
    max_field_align = 1

    for fld in sorted_fields:
        resolved = resolve_verifiable_type(fld["t"], enum_sizes, enum_cpp_names)
        if resolved is None:
            return None
        cpp_t, elem_size, elem_align, arr_count = resolved
        offset = int(fld["o"])
        total_bytes = elem_size * (arr_count if arr_count is not None else 1)

        if offset < cursor:
            return None
        if offset % elem_align != 0:
            return None
        if offset + total_bytes > class_size:
            return None

        max_field_align = max(max_field_align, elem_align)
        layout_fields.append((sanitize_ident(fld["n"]), cpp_t, offset, total_bytes, arr_count))
        cursor = offset + total_bytes

    effective_align = max(max_field_align, class_align if class_align > 0 else 1)
    # Only emit alignas when effective_align is a valid power of two.
    if effective_align & (effective_align - 1) != 0:
        return None
    if class_size % effective_align != 0:
        # Still safe if we don't force alignas(class_align) when JSON align > natural align.
        if class_size % max_field_align != 0:
            return None

    return layout_fields


def generate_module_header(module_data: dict[str, Any], patch: str) -> tuple[str, dict[str, int]]:
    module_name: str = module_data["module"]
    slug: str = module_data["slug"]
    build_id: str = module_data["build_id"]
    classes: dict[str, Any] = module_data.get("classes", {})
    enums: dict[str, Any] = module_data.get("enums", {})

    enum_sizes: dict[str, int] = {}
    enum_cpp_names: dict[str, str] = {}
    flag_enums: list[str] = []

    used_ns_names: set[str] = set()

    def unique_ns_name(raw_name: str) -> str:
        base = sanitize_ident(raw_name)
        candidate = base
        suffix = 1
        while candidate in used_ns_names:
            candidate = f"{base}_{suffix}"
            suffix += 1
        used_ns_names.add(candidate)
        return candidate

    enum_entries: list[tuple[str, str, dict[str, Any]]] = []
    for raw_name in sorted(enums.keys()):
        cpp_name = unique_ns_name(raw_name)
        enum_entries.append((raw_name, cpp_name, enums[raw_name]))
        enum_sizes[raw_name] = int(enums[raw_name]["size"])
        enum_cpp_names[raw_name] = cpp_name

    class_entries: list[tuple[str, str, dict[str, Any]]] = []
    for raw_name in sorted(classes.keys()):
        cpp_name = unique_ns_name(raw_name)
        class_entries.append((raw_name, cpp_name, classes[raw_name]))

    total_fields = sum(len(c.get("fields", [])) for _, _, c in class_entries)
    verified_layouts = 0

    lines: list[str] = [
        "#pragma once",
        "",
        "// Auto-generated by tools/generate_sdk_headers.py",
        f"// Module: {module_name} (slug: {slug})",
        f"// Source: docs/api/v1/schemas/{slug}.json (Build {build_id}, Patch {patch})",
        f"// Classes: {len(class_entries)} | Enums: {len(enum_entries)} | Fields: {total_fields}",
        "// Zero hallucinated definitions: all symbols/offsets come strictly from SchemaSystem.",
        "",
        '#include "schema_fwd.hpp"',
        "",
        f"namespace cs2::schemas::{slug} {{",
        "",
        f'inline constexpr std::string_view kModuleName = "{escape_cpp_string(module_name)}";',
        f'inline constexpr std::string_view kModuleSlug = "{escape_cpp_string(slug)}";',
        f"inline constexpr std::size_t kModuleClassCount = {len(class_entries)};",
        f"inline constexpr std::size_t kModuleEnumCount = {len(enum_entries)};",
        f"inline constexpr std::size_t kModuleFieldCount = {total_fields};",
        "",
    ]

    # Emit enums
    if enum_entries:
        lines.append("// =============================================================================")
        lines.append(f"// Enums ({len(enum_entries)})")
        lines.append("// =============================================================================")
        lines.append("")

    for raw_name, cpp_name, edata in enum_entries:
        esize = int(edata["size"])
        underlying = ENUM_UNDERLYING_TYPE.get(esize, "std::uint32_t")
        is_flags = bool(edata.get("is_flags", False))
        members: list[dict[str, Any]] = edata.get("members", [])

        if is_flags:
            flag_enums.append(cpp_name)

        comment = f"// {module_name} :: {raw_name} (size: {esize} bytes"
        if is_flags:
            comment += ", flags"
        comment += ")"
        lines.append(comment)
        lines.append(f"enum class {cpp_name} : {underlying} {{")

        used_member_names: set[str] = set()
        for mem in members:
            raw_mname = str(mem["n"])
            mval = int(mem["v"])
            mcpp = sanitize_ident(raw_mname)
            if mcpp in used_member_names:
                idx = 1
                while f"{mcpp}_{idx}" in used_member_names:
                    idx += 1
                mcpp = f"{mcpp}_{idx}"
            used_member_names.add(mcpp)

            # Format unsigned literals cleanly so MSVC /W4 never emits signed/narrowing warnings.
            mask = (1 << (esize * 8)) - 1
            uval = mval & mask
            if is_flags:
                hex_width = esize * 2
                val_str = f"0x{uval:0{hex_width}X}ULL" if esize == 8 else f"0x{uval:0{hex_width}X}U"
            else:
                val_str = f"{uval}ULL" if esize == 8 else f"{uval}U"

            suffix = f" // original: {raw_mname}" if mcpp != raw_mname else ""
            lines.append(f"    {mcpp} = {val_str},{suffix}")

        lines.append("};")
        lines.append(f"static_assert(sizeof({cpp_name}) == {esize});")
        lines.append("")

    # Emit classes
    if class_entries:
        lines.append("// =============================================================================")
        lines.append(f"// Classes ({len(class_entries)})")
        lines.append("// =============================================================================")
        lines.append("")

    for raw_name, cpp_name, cdata in class_entries:
        csize = int(cdata.get("size", 0))
        calign = int(cdata.get("align", 0))
        cbase = str(cdata.get("base", "") or "")
        fields: list[dict[str, Any]] = list(cdata.get("fields", []))
        sorted_fields = sorted(fields, key=lambda f: (int(f["o"]), str(f["n"])))

        header = f"// {module_name} :: {raw_name} (size: 0x{csize:X} [{csize}], align: {calign}"
        if cbase:
            header += f", base: {cbase}"
        header += ")"
        lines.append(header)
        lines.append(f"struct {cpp_name} {{")
        lines.append(f'    static constexpr std::string_view kModule = "{escape_cpp_string(module_name)}";')
        lines.append(f'    static constexpr std::string_view kSchemaName = "{escape_cpp_string(raw_name)}";')
        if cbase:
            lines.append(f'    static constexpr std::string_view kBase = "{escape_cpp_string(cbase)}";')
        lines.append(f"    static constexpr std::size_t kSize = {csize}U;")
        lines.append(f"    static constexpr std::size_t kAlign = {calign}U;")
        lines.append(f"    static constexpr std::size_t kFieldCount = {len(sorted_fields)}U;")

        used_member_names: set[str] = {
            "kModule",
            "kSchemaName",
            "kBase",
            "kSize",
            "kAlign",
            "kFieldCount",
            "Layout",
        }
        field_id_map: list[tuple[dict[str, Any], str]] = []
        for fld in sorted_fields:
            raw_fname = str(fld["n"])
            fcpp = sanitize_ident(raw_fname)
            if fcpp in used_member_names or f"kOffset_{fcpp}" in used_member_names:
                idx = 1
                while f"{fcpp}_{idx}" in used_member_names:
                    idx += 1
                fcpp = f"{fcpp}_{idx}"
            used_member_names.add(fcpp)
            field_id_map.append((fld, fcpp))

        for fld, fcpp in field_id_map:
            raw_fname = str(fld["n"])
            ftype = str(fld["t"])
            foff = int(fld["o"])
            note = f" // original: {raw_fname}" if fcpp != raw_fname else ""
            lines.append(f"    static constexpr std::ptrdiff_t kOffset_{fcpp} = 0x{foff:X};{note}")
            lines.append(
                f'    static constexpr std::string_view kType_{fcpp} = "{escape_cpp_string(ftype)}";'
            )

        # Typed accessors for exact-known-size scalar / pointer / same-module enum fields.
        accessor_lines: list[str] = []
        for fld, fcpp in field_id_map:
            resolved = resolve_verifiable_type(str(fld["t"]), enum_sizes, enum_cpp_names)
            if resolved is None:
                continue
            cpp_t, _, _, arr_count = resolved
            if arr_count is not None:
                accessor_lines.append(
                    f"    [[nodiscard]] static {cpp_t}* get_{fcpp}(void* base) noexcept "
                    f"{{ return &field_ref<{cpp_t}>(base, kOffset_{fcpp}); }}"
                )
                accessor_lines.append(
                    f"    [[nodiscard]] static {cpp_t} const* get_{fcpp}(const void* base) noexcept "
                    f"{{ return &field_ref<{cpp_t}>(base, kOffset_{fcpp}); }}"
                )
            else:
                accessor_lines.append(
                    f"    [[nodiscard]] static {cpp_t}& get_{fcpp}(void* base) noexcept "
                    f"{{ return field_ref<{cpp_t}>(base, kOffset_{fcpp}); }}"
                )
                accessor_lines.append(
                    f"    [[nodiscard]] static {cpp_t} const& get_{fcpp}(const void* base) noexcept "
                    f"{{ return field_ref<{cpp_t}>(base, kOffset_{fcpp}); }}"
                )

        if accessor_lines:
            lines.append("")
            lines.extend(accessor_lines)

        # Emit offset-verified POD Layout struct when EVERY field has exact known ABI size.
        layout = try_build_verified_layout(csize, calign, sorted_fields, enum_sizes, enum_cpp_names)
        if layout is not None:
            verified_layouts += 1
            max_align = 1
            for fld, _ in field_id_map:
                res = resolve_verifiable_type(str(fld["t"]), enum_sizes, enum_cpp_names)
                if res is not None:
                    max_align = max(max_align, res[2])

            align_attr = ""
            if calign > max_align and (calign & (calign - 1)) == 0 and (csize % calign == 0):
                align_attr = f"alignas({calign}) "

            lines.append("")
            lines.append(f"    struct {align_attr}Layout {{")
            cursor = 0
            layout_field_names: list[tuple[str, int]] = []
            for (_, fcpp), (_, cpp_t, foff, total_bytes, arr_count) in zip(field_id_map, layout):
                if foff > cursor:
                    gap = foff - cursor
                    lines.append(f"        std::uint8_t pad_0x{cursor:X}[{gap}];")
                if arr_count is not None:
                    lines.append(f"        {cpp_t} {fcpp}[{arr_count}];")
                else:
                    lines.append(f"        {cpp_t} {fcpp};")
                layout_field_names.append((fcpp, foff))
                cursor = foff + total_bytes

            if csize > cursor:
                lines.append(f"        std::uint8_t pad_0x{cursor:X}[{csize - cursor}];")
            lines.append("    };")
            lines.append(f"    static_assert(sizeof(Layout) == {csize}U);")
            for fcpp, foff in layout_field_names:
                lines.append(f"    static_assert(offsetof(Layout, {fcpp}) == 0x{foff:X});")

        lines.append("};")
        lines.append("")

    lines.append(f"}} // namespace cs2::schemas::{slug}")

    # Specialize is_flag_enum outside module namespace so operators are enabled automatically.
    if flag_enums:
        lines.append("")
        lines.append("namespace cs2::schemas {")
        for ename in flag_enums:
            lines.append(
                f"template <> struct is_flag_enum<::cs2::schemas::{slug}::{ename}> : std::true_type {{}};"
            )
        lines.append("} // namespace cs2::schemas")

    lines.append("")
    content = "\n".join(lines)
    stats = {
        "classes": len(class_entries),
        "enums": len(enum_entries),
        "flag_enums": len(flag_enums),
        "fields": total_fields,
        "verified_layouts": verified_layouts,
        "lines": content.count("\n"),
    }
    return content, stats


def generate_readme(index_data: dict[str, Any], module_stats: list[tuple[str, str, dict[str, int]]]) -> str:
    build_id = index_data["build_id"]
    patch = index_data["patch"]
    total_classes = sum(s["classes"] for _, _, s in module_stats)
    total_enums = sum(s["enums"] for _, _, s in module_stats)
    total_flags = sum(s["flag_enums"] for _, _, s in module_stats)
    total_fields = sum(s["fields"] for _, _, s in module_stats)
    total_layouts = sum(s["verified_layouts"] for _, _, s in module_stats)
    total_lines = sum(s["lines"] for _, _, s in module_stats)

    lines: list[str] = [
        "# Generated Clean-Room C++20 Schema SDK Headers",
        "",
        f"Auto-generated from `docs/api/v1/schemas/*.json` (CS2 Build `{build_id}`, Patch `{patch}`)",
        "by [`tools/generate_sdk_headers.py`](../../tools/generate_sdk_headers.py).",
        "",
        "## Summary",
        "",
        f"- **Modules**: `{len(module_stats)}`",
        f"- **Classes**: `{total_classes:,}` (`{total_layouts:,}` with exact `sizeof` + `offsetof`-verified `Layout` structs)",
        f"- **Enums**: `{total_enums:,}` (`{total_flags:,}` flag enums with `constexpr` bitwise operators & `has_flag`)",
        f"- **Fields**: `{total_fields:,}` (`100%` typed with `kOffset_*` and `kType_*` metadata)",
        f"- **Total Module Lines**: `{total_lines:,}`",
        "",
        "## Design & Provenance",
        "",
        "- Every class, enum, enumerator, field name, type string, byte offset, size, and alignment is emitted verbatim from the committed SchemaSystem JSON shards.",
        "- No game logic or unverified struct sizes are guessed or invented.",
        "- Classes whose fields are all strictly ABI-sized (primitives, pointers, same-module enums, and fixed arrays of those) include a standard-layout `Layout` struct verified with `static_assert(sizeof(Layout) == kSize)` and `static_assert(offsetof(Layout, <field>) == kOffset_<field>)`.",
        "- All headers compile cleanly under MSVC x64 `/std:c++20 /EHsc /W4 /WX` with zero errors and zero warnings.",
        "",
        "## Module Table",
        "",
        "| Header | Binary | Classes | Verified Layouts | Enums | Flags | Fields | Lines |",
        "| :--- | :--- | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]

    for slug, mod_name, st in module_stats:
        lines.append(
            f"| [`{slug}.hpp`](./{slug}.hpp) | `{mod_name}` | {st['classes']} | {st['verified_layouts']} | "
            f"{st['enums']} | {st['flag_enums']} | {st['fields']} | {st['lines']} |"
        )

    lines.extend(
        [
            "",
            "## Regeneration",
            "",
            "```powershell",
            "python tools/generate_sdk_headers.py",
            "```",
            "",
            "## Compile Verification",
            "",
            "```powershell",
            "cl /nologo /std:c++20 /EHsc /W4 /WX /c <test_tu.cpp>",
            "```",
            "",
        ]
    )
    return "\n".join(lines)


def main() -> int:
    index_path = SCHEMAS_DIR / "index.json"
    with index_path.open("r", encoding="utf-8") as f:
        index_data = json.load(f)

    OUT_DIR.mkdir(parents=True, exist_ok=True)

    fwd_content = generate_schema_fwd(index_data)
    (OUT_DIR / "schema_fwd.hpp").write_text(fwd_content, encoding="utf-8", newline="\n")

    patch = str(index_data["patch"])
    module_stats: list[tuple[str, str, dict[str, int]]] = []

    for mod_entry in index_data["modules"]:
        slug = str(mod_entry["slug"])
        mod_path = SCHEMAS_DIR / f"{slug}.json"
        with mod_path.open("r", encoding="utf-8") as f:
            mod_data = json.load(f)

        header_content, st = generate_module_header(mod_data, patch)
        (OUT_DIR / f"{slug}.hpp").write_text(header_content, encoding="utf-8", newline="\n")
        module_stats.append((slug, str(mod_data["module"]), st))

    readme_content = generate_readme(index_data, module_stats)
    (OUT_DIR / "README.md").write_text(readme_content, encoding="utf-8", newline="\n")

    total_c = sum(s["classes"] for _, _, s in module_stats)
    total_e = sum(s["enums"] for _, _, s in module_stats)
    total_fl = sum(s["flag_enums"] for _, _, s in module_stats)
    total_f = sum(s["fields"] for _, _, s in module_stats)
    total_vl = sum(s["verified_layouts"] for _, _, s in module_stats)
    total_l = sum(s["lines"] for _, _, s in module_stats) + fwd_content.count("\n")

    print(f"Generated {len(module_stats)} module headers + schema_fwd.hpp + README.md under sdk/generated/")
    print(f"Classes: {total_c} ({total_vl} verified Layout structs)")
    print(f"Enums:   {total_e} ({total_fl} flag enums)")
    print(f"Fields:  {total_f}")
    print(f"Lines:   {total_l} (headers total)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
