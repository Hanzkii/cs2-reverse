#!/usr/bin/env python3
"""Build a compact, sharded diff portal API under docs/api/v1/diffs/.

Stdlib-only Python. Reads verified build profiles from versions/profiles/*
and precomputed differential JSONs from versions/diffs/diff_*.json.
Emits:
  - docs/api/v1/diffs/index.json
  - docs/api/v1/diffs/<old_tag>__vs__<new_tag>.json

Zero absolute local paths are written to any output file.
"""

from __future__ import annotations

import json
import re
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parent.parent
PROFILES_DIR = ROOT / "versions" / "profiles"
DIFFS_DIR = ROOT / "versions" / "diffs"
DOCS_DIR = ROOT / "docs"
OUT_DIR = DOCS_DIR / "api" / "v1" / "diffs"

MAX_EXPORTS_ADDED_SAMPLE = 30
MAX_EXPORTS_REMOVED_SAMPLE = 20
MAX_SCHEMA_DIFFS = 150
MAX_INTERFACE_DIFFS = 100
MAX_CVAR_DIFFS = 100
MAX_SIG_SAMPLES = 150
MAX_FIELD_SHIFTS_PER_CLASS = 12


def load_json(path: Path) -> Any:
    return json.loads(path.read_text(encoding="utf-8"))


def write_minified_json(path: Path, data: Any) -> int:
    payload = json.dumps(data, separators=(",", ":"), ensure_ascii=False)
    path.write_text(payload, encoding="utf-8")
    return len(payload.encode("utf-8"))


def extract_build_meta_from_docs(build_id: str) -> dict[str, str]:
    """Extract verified patch/revision/cl metadata only when present in repo docs."""
    meta = {"patch": "", "revision": "", "cl": ""}
    report = DOCS_DIR / f"real-asset-validation-{build_id}.md"
    if not report.exists():
        return meta
    text = report.read_text(encoding="utf-8", errors="ignore")
    m_patch = re.search(r"PatchVersion=([0-9][0-9A-Za-z._-]*)", text)
    m_rev = re.search(r"SourceRevision=([0-9]+)", text)
    m_cl = re.search(r"ClientVersion=([0-9]+)", text)
    if m_patch:
        meta["patch"] = m_patch.group(1)
    if m_rev:
        meta["revision"] = m_rev.group(1)
    if m_cl:
        meta["cl"] = m_cl.group(1)
    return meta


def export_names_for_binary(exports_data: dict[str, Any], binary: str) -> set[str]:
    entries = exports_data.get(binary)
    if not entries:
        return set()
    if isinstance(entries, list):
        out: set[str] = set()
        for item in entries:
            if isinstance(item, dict):
                name = item.get("name")
                if name:
                    out.add(str(name))
            else:
                out.add(str(item))
        return out
    if isinstance(entries, dict):
        return {str(k) for k in entries.keys()}
    return set()


def sections_map(pe_data: dict[str, Any], binary: str) -> dict[str, tuple[Any, Any, Any]]:
    info = pe_data.get(binary)
    if not isinstance(info, dict):
        return {}
    sections = info.get("sections") or []
    result: dict[str, tuple[Any, Any, Any]] = {}
    for sec in sections:
        if isinstance(sec, dict) and sec.get("name"):
            result[str(sec["name"])] = (
                sec.get("sha256_short"),
                sec.get("vsize"),
                sec.get("rsize"),
            )
    return result


def compact_schema_diffs(schemas: dict[str, Any]) -> tuple[list[dict[str, Any]], int]:
    entries: list[dict[str, Any]] = []
    if not isinstance(schemas, dict):
        return entries, 0

    added = schemas.get("added_classes") or []
    removed = schemas.get("removed_classes") or []
    modified = schemas.get("modified_classes") or []
    total_count = len(added) + len(removed) + len(modified)

    for item in added:
        if len(entries) >= MAX_SCHEMA_DIFFS:
            break
        if isinstance(item, dict):
            entries.append(
                {
                    "action": "added",
                    "class": item.get("class") or item.get("name", ""),
                    "binary": item.get("binary", ""),
                    "size": item.get("size", item.get("new_size", 0)),
                }
            )
        else:
            entries.append({"action": "added", "class": str(item), "binary": ""})

    for item in removed:
        if len(entries) >= MAX_SCHEMA_DIFFS:
            break
        if isinstance(item, dict):
            entries.append(
                {
                    "action": "removed",
                    "class": item.get("class") or item.get("name", ""),
                    "binary": item.get("binary", ""),
                    "size": item.get("size", item.get("old_size", 0)),
                }
            )
        else:
            entries.append({"action": "removed", "class": str(item), "binary": ""})

    for item in modified:
        if len(entries) >= MAX_SCHEMA_DIFFS:
            break
        if isinstance(item, dict):
            shifted = item.get("shifted_fields") or []
            added_f = item.get("added_fields") or []
            removed_f = item.get("removed_fields") or []
            compact_shifts = []
            for sf in shifted[:MAX_FIELD_SHIFTS_PER_CLASS]:
                if isinstance(sf, dict):
                    compact_shifts.append(
                        [
                            sf.get("field", ""),
                            sf.get("old_hex", ""),
                            sf.get("new_hex", ""),
                            sf.get("shift", 0),
                        ]
                    )
            entry: dict[str, Any] = {
                "action": "modified",
                "class": item.get("class") or item.get("name", ""),
                "binary": item.get("binary", ""),
                "old_size": item.get("old_size", 0),
                "new_size": item.get("new_size", 0),
                "size_delta": item.get("size_delta", 0),
                "added_fields_count": len(added_f),
                "removed_fields_count": len(removed_f),
                "shifted_fields_count": len(shifted),
            }
            if compact_shifts:
                entry["shifted_sample"] = compact_shifts
            if added_f:
                entry["added_fields_sample"] = [
                    f.get("field", str(f)) if isinstance(f, dict) else str(f)
                    for f in added_f[:10]
                ]
            if removed_f:
                entry["removed_fields_sample"] = [
                    f.get("field", str(f)) if isinstance(f, dict) else str(f)
                    for f in removed_f[:10]
                ]
            entries.append(entry)

    return entries, total_count


def compact_interface_diffs(interfaces: dict[str, Any]) -> dict[str, Any]:
    if not isinstance(interfaces, dict):
        return {"added_count": 0, "removed_count": 0, "added": [], "removed": []}
    added = interfaces.get("added") or []
    removed = interfaces.get("removed") or []

    def norm(items: list[Any]) -> list[Any]:
        out = []
        for it in items[:MAX_INTERFACE_DIFFS]:
            if isinstance(it, dict):
                out.append(
                    {
                        "token": it.get("token", it.get("name", "")),
                        "binary": it.get("binary", ""),
                        "fn_va": it.get("fn_va", ""),
                    }
                )
            else:
                out.append(str(it))
        return out

    return {
        "added_count": len(added),
        "removed_count": len(removed),
        "added": norm(added),
        "removed": norm(removed),
    }


def compact_cvar_diffs(cvars: dict[str, Any]) -> dict[str, Any]:
    if not isinstance(cvars, dict):
        return {"added_count": 0, "removed_count": 0, "added": [], "removed": []}
    added_names = cvars.get("added") or []
    added_details = cvars.get("added_details") or []
    removed = cvars.get("removed") or []

    added_out: list[Any] = []
    if added_details:
        for it in added_details[:MAX_CVAR_DIFFS]:
            if isinstance(it, dict):
                entry: dict[str, Any] = {"name": it.get("name", "")}
                if it.get("binary"):
                    entry["binary"] = it["binary"]
                if it.get("category"):
                    entry["category"] = it["category"]
                if it.get("description"):
                    entry["description"] = it["description"]
                added_out.append(entry)
            else:
                added_out.append(str(it))
    else:
        added_out = [str(x) for x in added_names[:MAX_CVAR_DIFFS]]

    removed_out = [
        it.get("name", str(it)) if isinstance(it, dict) else str(it)
        for it in removed[:MAX_CVAR_DIFFS]
    ]

    return {
        "added_count": len(added_names) or len(added_details),
        "removed_count": len(removed),
        "added": added_out,
        "removed": removed_out,
    }


def compact_sig_diffs(signatures: list[Any], summary: dict[str, Any]) -> dict[str, Any]:
    counts = {
        "total": summary.get("signatures_total_count", len(signatures)),
        "shifted": summary.get("signatures_shifted_count", 0),
        "unchanged": summary.get("signatures_unchanged_count", 0),
        "broken": summary.get("signatures_broken_count", 0),
        "restored": summary.get("signatures_restored_count", 0),
    }
    interesting = []
    for s in signatures:
        if not isinstance(s, dict):
            continue
        status = s.get("status", "")
        if status in ("SHIFTED", "BROKEN", "RESTORED"):
            interesting.append(s)

    def sort_key(s: dict[str, Any]) -> tuple[int, int, str, str]:
        name = str(s.get("name") or "")
        is_auto = 1 if name.startswith("sub_") else 0
        status_rank = {"BROKEN": 0, "RESTORED": 1, "SHIFTED": 2}.get(s.get("status", ""), 3)
        return (is_auto, status_rank, str(s.get("binary") or ""), name)

    interesting.sort(key=sort_key)

    samples: list[list[Any]] = []
    for s in interesting[:MAX_SIG_SAMPLES]:
        samples.append(
            [
                s.get("binary", ""),
                s.get("name", ""),
                s.get("old_rva", ""),
                s.get("new_rva", ""),
                s.get("delta_bytes", 0),
                s.get("status", ""),
            ]
        )

    return {
        **counts,
        "samples_truncated": len(interesting) > len(samples),
        "samples": samples,
    }


def main() -> None:
    if OUT_DIR.exists():
        for old_file in OUT_DIR.glob("*.json"):
            old_file.unlink()
    OUT_DIR.mkdir(parents=True, exist_ok=True)

    # Load profile manifests
    profiles: dict[str, dict[str, Any]] = {}
    for pdir in sorted(PROFILES_DIR.iterdir()):
        manifest_path = pdir / "manifest.json"
        if not pdir.is_dir() or not manifest_path.exists():
            continue
        manifest = load_json(manifest_path)
        tag = manifest.get("tag", pdir.name)
        build_id = str(manifest.get("build_id", ""))
        date = str(manifest.get("date", ""))
        bins = manifest.get("binaries")
        bin_count = len(bins) if isinstance(bins, (list, dict)) else 0
        doc_meta = extract_build_meta_from_docs(build_id)
        profiles[tag] = {
            "tag": tag,
            "build_id": build_id,
            "date": date,
            "patch": doc_meta["patch"],
            "revision": doc_meta["revision"],
            "cl": doc_meta["cl"],
            "binaries": bin_count,
            "dir": pdir,
        }

    ordered_tags = sorted(
        profiles.keys(), key=lambda t: (profiles[t]["date"], profiles[t]["build_id"])
    )
    baseline_tag = ordered_tags[0]
    latest_tag = ordered_tags[-1]

    # Lazy caches for exports.json and pe_summary.json
    exports_cache: dict[str, dict[str, Any] | None] = {}
    pe_cache: dict[str, dict[str, Any] | None] = {}

    def get_exports(tag: str) -> dict[str, Any] | None:
        if tag not in exports_cache:
            prof = profiles.get(tag)
            ep = prof["dir"] / "exports.json" if prof else None
            exports_cache[tag] = load_json(ep) if ep and ep.exists() else None
        return exports_cache[tag]

    def get_pe(tag: str) -> dict[str, Any] | None:
        if tag not in pe_cache:
            prof = profiles.get(tag)
            pp = prof["dir"] / "pe_summary.json" if prof else None
            pe_cache[tag] = load_json(pp) if pp and pp.exists() else None
        return pe_cache[tag]

    pairs_index: list[dict[str, Any]] = []
    pair_meta_by_id: dict[str, dict[str, Any]] = {}
    total_bytes = 0

    diff_files = sorted(DIFFS_DIR.glob("diff_*.json"))
    for df in diff_files:
        raw = load_json(df)
        old_tag = str(raw.get("old_tag", ""))
        new_tag = str(raw.get("new_tag", ""))
        old_build = str(raw.get("old_build_id", ""))
        new_build = str(raw.get("new_build_id", ""))
        pair_id = f"{old_tag}__vs__{new_tag}"
        summary = raw.get("summary") or {}
        ai_overview = raw.get("ai_overview") or {}

        old_exports = get_exports(old_tag)
        new_exports = get_exports(new_tag)
        has_full_export_details = old_exports is not None and new_exports is not None

        old_pe = get_pe(old_tag)
        new_pe = get_pe(new_tag)
        has_section_details = old_pe is not None and new_pe is not None

        binary_diffs_out: list[dict[str, Any]] = []
        total_exports_added = 0
        total_exports_removed = 0

        for bd in raw.get("binary_diffs") or []:
            if not isinstance(bd, dict):
                continue
            status = str(bd.get("status", ""))
            if status == "UNCHANGED":
                continue
            name = str(bd.get("binary") or bd.get("name") or "")
            entry: dict[str, Any] = {
                "name": name,
                "status": status,
                "old_size": bd.get("old_size", 0),
                "new_size": bd.get("new_size", 0),
                "delta": bd.get("delta", 0),
            }

            if has_full_export_details:
                old_set = export_names_for_binary(old_exports, name)  # type: ignore[arg-type]
                new_set = export_names_for_binary(new_exports, name)  # type: ignore[arg-type]
                added = sorted(new_set - old_set)
                removed = sorted(old_set - new_set)
                entry["exports_added_count"] = len(added)
                entry["exports_removed_count"] = len(removed)
                if added:
                    entry["exports_added_sample"] = added[:MAX_EXPORTS_ADDED_SAMPLE]
                if removed:
                    entry["exports_removed_sample"] = removed[:MAX_EXPORTS_REMOVED_SAMPLE]
                total_exports_added += len(added)
                total_exports_removed += len(removed)
            else:
                entry["exports_added_count"] = 0
                entry["exports_removed_count"] = 0

            if has_section_details:
                old_secs = sections_map(old_pe, name)  # type: ignore[arg-type]
                new_secs = sections_map(new_pe, name)  # type: ignore[arg-type]
                changed = sorted(
                    sec
                    for sec in (set(old_secs.keys()) | set(new_secs.keys()))
                    if old_secs.get(sec) != new_secs.get(sec)
                )
                if changed:
                    entry["sections_changed"] = changed

            binary_diffs_out.append(entry)

        schema_diffs_out, schema_total_count = compact_schema_diffs(raw.get("schemas") or {})
        interface_diffs_out = compact_interface_diffs(raw.get("interfaces") or {})
        cvar_diffs_out = compact_cvar_diffs(raw.get("cvars") or {})
        sig_diffs_out = compact_sig_diffs(raw.get("signatures") or [], summary)

        shard = {
            "id": pair_id,
            "old_tag": old_tag,
            "new_tag": new_tag,
            "old_build": old_build,
            "new_build": new_build,
            "ai_overview": ai_overview,
            "summary": summary,
            "has_full_export_details": has_full_export_details,
            "has_section_details": has_section_details,
            "exports_added_total": total_exports_added,
            "exports_removed_total": total_exports_removed,
            "binary_diffs": binary_diffs_out,
            "schema_diffs": schema_diffs_out,
            "schema_diffs_truncated": schema_total_count > len(schema_diffs_out),
            "interface_diffs": interface_diffs_out,
            "cvar_diffs": cvar_diffs_out,
            "sig_diffs": sig_diffs_out,
        }

        shard_path = OUT_DIR / f"{pair_id}.json"
        size_bytes = write_minified_json(shard_path, shard)
        total_bytes += size_bytes
        size_kb = round(size_bytes / 1024.0, 1)

        pair_meta = {
            "id": pair_id,
            "old_tag": old_tag,
            "new_tag": new_tag,
            "old_build": old_build,
            "new_build": new_build,
            "modified": summary.get("binaries_modified_count", len(binary_diffs_out)),
            "schema_shifts": summary.get("fields_shifted_total", 0),
            "sig_shifted": summary.get("signatures_shifted_count", 0),
            "exports_added": total_exports_added,
            "size_kb": size_kb,
        }
        pairs_index.append(pair_meta)
        pair_meta_by_id[pair_id] = {
            "meta": pair_meta,
            "title": str(ai_overview.get("title", "")),
        }

    # Build builds list (newest first)
    builds_index: list[dict[str, Any]] = []
    tag_pos = {t: i for i, t in enumerate(ordered_tags)}

    for tag in reversed(ordered_tags):
        prof = profiles[tag]
        idx = tag_pos[tag]
        prev_diff_id = ""
        if idx > 0:
            candidate = f"{ordered_tags[idx - 1]}__vs__{tag}"
            if candidate in pair_meta_by_id:
                prev_diff_id = candidate

        base_diff_id = ""
        if tag != baseline_tag:
            candidate = f"{baseline_tag}__vs__{tag}"
            if candidate in pair_meta_by_id and candidate != prev_diff_id:
                base_diff_id = candidate

        primary_id = prev_diff_id or base_diff_id
        title = pair_meta_by_id[primary_id]["title"] if primary_id else f"CS2 Baseline Build {prof['build_id']}"
        modified = pair_meta_by_id[primary_id]["meta"]["modified"] if primary_id else 0

        builds_index.append(
            {
                "tag": tag,
                "build_id": prof["build_id"],
                "date": prof["date"],
                "patch": prof["patch"],
                "revision": prof["revision"],
                "cl": prof["cl"],
                "binaries": prof["binaries"],
                "prev_diff": prev_diff_id,
                "base_diff": base_diff_id,
                "title": title,
                "modified": modified,
            }
        )

    # Sort pairs newest-first by new_tag, then old_tag descending
    pairs_index.sort(key=lambda p: (p["new_tag"], p["old_tag"]), reverse=True)

    index_payload = {
        "latest_build": profiles[latest_tag]["build_id"],
        "baseline_build": profiles[baseline_tag]["build_id"],
        "builds": builds_index,
        "pairs": pairs_index,
    }
    index_bytes = write_minified_json(OUT_DIR / "index.json", index_payload)
    total_bytes += index_bytes

    print(f"Generated {len(pairs_index)} pair shards + index.json under docs/api/v1/diffs/")
    print(f"  index.json: {index_bytes / 1024:.1f} KB ({len(builds_index)} builds, {len(pairs_index)} pairs)")
    for p in pairs_index:
        print(
            f"  {p['id']}.json: {p['size_kb']:6.1f} KB | "
            f"mod={p['modified']} sch_shifts={p['schema_shifts']} "
            f"sig_shifted={p['sig_shifted']} exp_add={p['exports_added']}"
        )
    print(f"Total size: {total_bytes / 1024:.1f} KB ({total_bytes / (1024 * 1024):.2f} MB)")


if __name__ == "__main__":
    main()
