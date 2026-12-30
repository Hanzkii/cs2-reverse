#!/usr/bin/env python3
"""Build a compact field-level SchemaSystem diff JSON between two CS2 builds.

Compares the previous build's profile `schemas.json` against the current
per-module shards in `docs/api/v1/schemas/*.json` using exact `(module, class)`
matching so shared `client.dll`/`server.dll` class names never produce
false-positive cross-module offset shifts.

Usage:
    python tools/build_schema_diffs.py
    python tools/build_schema_diffs.py --prev versions/profiles/2026-12-07_27215354/schemas.json
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_PREV = REPO_ROOT / "versions" / "profiles" / "2026-12-07_27215354" / "schemas.json"
DEFAULT_SHARDS_DIR = REPO_ROOT / "docs" / "api" / "v1" / "schemas"
DEFAULT_OUT = DEFAULT_SHARDS_DIR / "diffs.json"


def _infer_build_id(path: Path) -> str:
    """Infer build ID from a profile path like `2026-12-07_27215354/schemas.json`."""
    parent = path.parent.name
    if "_" in parent:
        return parent.rsplit("_", 1)[-1]
    return parent


def build_diff(prev_path: Path, shards_dir: Path, out_path: Path) -> dict:
    with prev_path.open("r", encoding="utf-8") as f:
        prev_data = json.load(f)

    index_path = shards_dir / "index.json"
    new_build = "unknown"
    if index_path.exists():
        with index_path.open("r", encoding="utf-8") as f:
            idx = json.load(f)
        new_build = str(idx.get("build_id") or new_build)

    prev_build = _infer_build_id(prev_path)

    # Load all per-module shards (skipping index.json and diffs.json)
    new_by_mod_cls: dict[tuple[str, str], dict] = {}
    new_unique_names: set[str] = set()
    for shard_path in sorted(shards_dir.glob("*.json")):
        if shard_path.name in ("index.json", "diffs.json"):
            continue
        with shard_path.open("r", encoding="utf-8") as f:
            shard = json.load(f)
        mod = str(shard.get("module") or "")
        for cname, cdata in shard.get("classes", {}).items():
            new_by_mod_cls[(mod, cname)] = cdata
            new_unique_names.add(cname)

    classes_diff: dict[str, dict] = {}
    classes_compared = 0
    fields_shifted = 0
    fields_added = 0
    fields_removed = 0

    for cname in sorted(prev_data.keys()):
        odata = prev_data[cname]
        if not isinstance(odata, dict):
            continue
        mod = str(odata.get("binary") or "")
        ndata = new_by_mod_cls.get((mod, cname))
        if ndata is None:
            # Strict (module, class) match avoids cross-module false positives.
            continue

        classes_compared += 1
        old_fields = {
            str(fld["name"]): int(fld["offset"])
            for fld in odata.get("fields", [])
            if isinstance(fld, dict) and "name" in fld and "offset" in fld
        }
        new_fields = {
            str(fld["n"]): int(fld["o"])
            for fld in ndata.get("fields", [])
            if isinstance(fld, dict) and "n" in fld and "o" in fld
        }

        shifted = [
            [fn, old_fields[fn], new_fields[fn], new_fields[fn] - old_fields[fn]]
            for fn in old_fields
            if fn in new_fields and old_fields[fn] != new_fields[fn]
        ]
        shifted.sort(key=lambda x: (x[2], x[0]))

        added = [
            [fn, new_fields[fn]]
            for fn in new_fields
            if fn not in old_fields
        ]
        added.sort(key=lambda x: (x[1], x[0]))

        removed = [
            [fn, old_fields[fn]]
            for fn in old_fields
            if fn not in new_fields
        ]
        removed.sort(key=lambda x: (x[1], x[0]))

        size_old = int(odata.get("size") or 0)
        size_new = int(ndata.get("size") or 0)

        if shifted or added or removed or size_old != size_new:
            classes_diff[cname] = {
                "module": mod,
                "size_old": size_old,
                "size_new": size_new,
                "shifted": shifted,
                "added": added,
                "removed": removed,
            }
            fields_shifted += len(shifted)
            fields_added += len(added)
            fields_removed += len(removed)

    # Distinguish true build-over-build new classes from shard extractor coverage
    # differences when a matching profile dump exists for `new_build`.
    extractor_extra = len(new_unique_names - set(prev_data.keys()))
    classes_new = extractor_extra
    for prof_dir in (REPO_ROOT / "versions" / "profiles").glob(f"*_{new_build}"):
        new_profile = prof_dir / "schemas.json"
        if new_profile.exists():
            with new_profile.open("r", encoding="utf-8") as f:
                new_prof_data = json.load(f)
            classes_new = len(set(new_prof_data.keys()) - set(prev_data.keys()))
            break

    result = {
        "prev_build": prev_build,
        "new_build": new_build,
        "summary": {
            "classes_compared": classes_compared,
            "classes_shifted": len(classes_diff),
            "fields_shifted": fields_shifted,
            "fields_added": fields_added,
            "fields_removed": fields_removed,
            "classes_new": classes_new,
            "classes_extractor_extra": extractor_extra,
        },
        "classes": classes_diff,
    }

    out_path.parent.mkdir(parents=True, exist_ok=True)
    with out_path.open("w", encoding="utf-8") as f:
        json.dump(result, f, separators=(",", ":"))
    return result


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Generate compact SchemaSystem diffs.json")
    parser.add_argument("--prev", type=Path, default=DEFAULT_PREV, help="Previous build schemas.json")
    parser.add_argument("--shards", type=Path, default=DEFAULT_SHARDS_DIR, help="Current schema shards dir")
    parser.add_argument("--out", type=Path, default=DEFAULT_OUT, help="Output diffs.json path")
    args = parser.parse_args(argv)

    if not args.prev.exists():
        print(f"ERROR: previous schema file not found: {args.prev.name}", file=sys.stderr)
        return 1

    res = build_diff(args.prev, args.shards, args.out)
    size_bytes = args.out.stat().st_size
    s = res["summary"]
    print(
        f"Wrote {args.out.relative_to(REPO_ROOT)} ({size_bytes} bytes) | "
        f"{res['prev_build']} -> {res['new_build']} | "
        f"compared={s['classes_compared']} shifted_cls={s['classes_shifted']} "
        f"shifted_f={s['fields_shifted']} added_f={s['fields_added']} "
        f"removed_f={s['fields_removed']} new_cls={s['classes_new']} "
        f"extractor_extra={s['classes_extractor_extra']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
