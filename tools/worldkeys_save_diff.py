#!/usr/bin/env python3
"""Diff two copies of a PvZ2 profile's userdata (for example before/after spending a World Key).

Usage:
  python tools/worldkeys_save_diff.py BEFORE_DIR AFTER_DIR [--json report.json]

Read-only. Decodes RTON files with tools/rton_dump.py (pp.dat, global_save_data,
local_profiles, activequests, draper/loot) and reports every changed field with
old and new values. Other files are compared by size/SHA-256. Use copies, never
the live save directory.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import rton_dump  # noqa: E402


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def try_decode(path: Path):
    try:
        if path.read_bytes()[:4] != b"RTON":
            return None
        return rton_dump.decode(path)
    except Exception:
        return None


def flatten(value, prefix=""):
    """Flatten dict/list leaves so fields can be compared one by one."""
    out = {}
    if isinstance(value, dict):
        for k, v in value.items():
            out.update(flatten(v, f"{prefix}.{k}" if prefix else str(k)))
    elif isinstance(value, list):
        for i, v in enumerate(value):
            out.update(flatten(v, f"{prefix}[{i}]"))
    else:
        out[prefix] = value
    return out


def obj_fields(doc) -> dict:
    """RTON save docs hold {'version':1,'objects':[{uid,objclass,objdata}]}."""
    if not isinstance(doc, dict) or "objects" not in doc:
        return flatten(doc)
    out = {}
    for obj in doc.get("objects", []):
        cls = obj.get("objclass", "?")
        uid = obj.get("uid", "?")
        out.update(flatten(obj.get("objdata", obj), f"{cls}@{uid}"))
    return out


def diff_dirs(before: Path, after: Path) -> dict:
    files = sorted({p.name for p in before.glob("*") if p.is_file()} |
                   {p.name for p in after.glob("*") if p.is_file()})
    report = {"before": str(before), "after": str(after), "files": {}, "changes": {}}
    for name in files:
        pa, pb = before / name, after / name
        entry = {}
        for tag, p in (("before", pa), ("after", pb)):
            if p.is_file():
                entry[tag] = {"size": p.stat().st_size, "sha256": sha256(p)}
            else:
                entry[tag] = None
        report["files"][name] = entry
        if entry["before"] and entry["after"] and entry["before"]["sha256"] == entry["after"]["sha256"]:
            continue
        da, db = (try_decode(pa) if pa.is_file() else None), (try_decode(pb) if pb.is_file() else None)
        if da is not None or db is not None:
            fa = obj_fields(da) if da is not None else {}
            fb = obj_fields(db) if db is not None else {}
            changes = []
            for key in sorted(set(fa) | set(fb)):
                if fa.get(key) != fb.get(key):
                    changes.append({"field": key, "before": fa.get(key), "after": fb.get(key)})
            report["changes"][name] = changes
    return report


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Diff two PvZ2 userdata copies (RTON fields)")
    ap.add_argument("before")
    ap.add_argument("after")
    ap.add_argument("--json", metavar="FILE")
    args = ap.parse_args(argv)
    before, after = Path(args.before), Path(args.after)
    if not before.is_dir() or not after.is_dir():
        print("error: both arguments must be directories (copies of userdata)", file=sys.stderr)
        return 2
    report = diff_dirs(before, after)
    for name, entry in report["files"].items():
        a, b = entry["before"], entry["after"]
        if a is None:
            print(f"+ {name}: only in after ({b['size']} bytes)")
        elif b is None:
            print(f"- {name}: only in before ({a['size']} bytes)")
        elif a["sha256"] != b["sha256"]:
            changes = report["changes"].get(name, [])
            print(f"M {name}: {a['size']} -> {b['size']} bytes, {len(changes)} changed field(s)")
            for c in changes:
                print(f"    {c['field']}: {c['before']!r} -> {c['after']!r}")
    if args.json:
        Path(args.json).write_text(json.dumps(report, ensure_ascii=False, indent=1), encoding="utf-8")
        print(f"wrote {args.json}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
