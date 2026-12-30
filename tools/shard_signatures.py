#!/usr/bin/env python3
"""Shard docs/api/v1/signatures.json into compact per-module JSON files.

Stdlib-only. Emits:
  - docs/api/v1/sigs/index.json
  - docs/api/v1/sigs/<slug>.json

Each shard stores every signature entry as a compact 6-tuple:
  [name, rva, va, pattern, delta, status]
"""

from __future__ import annotations

import argparse
import json
import re
from collections import defaultdict
from pathlib import Path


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


def shard_signatures(src_path: Path, out_dir: Path) -> int:
    if not src_path.is_file():
        raise FileNotFoundError(f"Input file not found: {src_path}")

    src_size = src_path.stat().st_size
    with src_path.open("r", encoding="utf-8") as f:
        data = json.load(f)

    if isinstance(data, dict):
        build_id = str(data.get("build_id", ""))
        tag = str(data.get("tag", ""))
        sigs = data.get("signatures", [])
    elif isinstance(data, list):
        build_id = ""
        tag = ""
        sigs = data
    else:
        raise ValueError(f"Unexpected JSON root type: {type(data).__name__}")

    grouped: dict[str, list[list[str]]] = defaultdict(list)
    for s in sigs:
        mod = str(s.get("binary") or "unknown")
        name = str(s.get("name") or s.get("symbol") or "")
        rva = str(s.get("current_rva") or s.get("baseline_rva") or "")
        va = str(s.get("current_va") or s.get("baseline_va") or "")
        pattern = str(s.get("pattern") or "")
        delta = str(s.get("delta_str") or "")
        status = str(s.get("status") or "")
        grouped[mod].append([name, rva, va, pattern, delta, status])

    out_dir.mkdir(parents=True, exist_ok=True)
    used_slugs: set[str] = set()
    # Deterministic slug assignment sorted by module name
    slug_map = {mod: make_slug(mod, used_slugs) for mod in sorted(grouped.keys())}

    # Clean stale shard files
    for old_file in out_dir.glob("*.json"):
        old_file.unlink()

    modules_meta: list[dict[str, object]] = []
    total_written_sigs = 0
    total_shard_bytes = 0

    for mod in sorted(grouped.keys(), key=lambda m: (-len(grouped[m]), m.lower())):
        slug = slug_map[mod]
        rows = grouped[mod]
        payload = {
            "module": mod,
            "slug": slug,
            "sigs": rows,
        }
        shard_path = out_dir / f"{slug}.json"
        encoded = json.dumps(payload, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
        shard_path.write_bytes(encoded)
        size_bytes = len(encoded)
        total_shard_bytes += size_bytes
        total_written_sigs += len(rows)
        modules_meta.append({
            "name": mod,
            "slug": slug,
            "count": len(rows),
            "size_kb": round(size_bytes / 1024.0, 1),
        })

    index_payload = {
        "build_id": build_id,
        "tag": tag,
        "total": total_written_sigs,
        "modules": modules_meta,
    }
    index_path = out_dir / "index.json"
    index_encoded = json.dumps(index_payload, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
    index_path.write_bytes(index_encoded)
    total_out_bytes = total_shard_bytes + len(index_encoded)

    if total_written_sigs != len(sigs):
        raise RuntimeError(f"Count mismatch: wrote {total_written_sigs}, expected {len(sigs)}")

    reduction_pct = (1.0 - (total_out_bytes / src_size)) * 100.0 if src_size else 0.0
    print(f"Build ID:       {build_id} ({tag})")
    print(f"Source size:    {src_size:,} bytes ({src_size / 1048576:.2f} MB)")
    print(f"Output size:    {total_out_bytes:,} bytes ({total_out_bytes / 1048576:.2f} MB) across {len(modules_meta)} modules + index.json")
    print(f"Reduction:      {reduction_pct:.1f}%")
    print(f"Verified count: {total_written_sigs:,} / {len(sigs):,} signatures (0 loss)")
    print("Top 5 shards:")
    for m in modules_meta[:5]:
        print(f"  {m['slug']}.json ({m['name']}): {m['count']:,} sigs, {m['size_kb']} KB")
    return 0


def main() -> int:
    repo_root = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description="Shard signatures.json into compact per-module JSON files.")
    parser.add_argument(
        "--input",
        type=Path,
        default=repo_root / "docs" / "api" / "v1" / "signatures.json",
        help="Path to source signatures.json",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=repo_root / "docs" / "api" / "v1" / "sigs",
        help="Output directory for sharded JSON files",
    )
    args = parser.parse_args()
    return shard_signatures(args.input, args.output)


if __name__ == "__main__":
    raise SystemExit(main())
