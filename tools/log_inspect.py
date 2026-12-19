#!/usr/bin/env python3
"""Inspect, filter and export a PvZ2 PC Native ``log.log`` (M0.8.54+).

Usage:
  python tools/log_inspect.py log.log                      # summary
  python tools/log_inspect.py log.log --category SAVE,WORLDKEYS
  python tools/log_inspect.py log.log --events --category INPUT --since 20 --until 40
  python tools/log_inspect.py log.log --export-json out.json
  python tools/log_inspect.py log.log --export-csv out.csv

Read-only. Never modifies the log.
"""
from __future__ import annotations

import argparse
import csv
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import log_format as lf  # noqa: E402


def build_summary(log: lf.LogFile) -> dict:
    natives = lf.native_summary(log.events)
    native_out = {}
    for name, g in natives.items():
        native_out[name] = {
            "count": g["count"],
            "offsets": sorted(g["offsets"]),
            "avg_ms": g["avg_ms"],
            "max_ms": g["max_ms"],
            "total_ms": g["total_ms"],
            "imports_avg": (sum(g["imports"]) / len(g["imports"])) if g["imports"] else None,
            "ticks_avg": (sum(g["ticks"]) / len(g["ticks"])) if g["ticks"] else None,
        }
    end = log.end
    return {
        "file": str(log.path),
        "bytes": log.bytes,
        "unparsed_lines": log.unparsed,
        "session": log.session,
        "identity": log.identity,
        "end": end,
        "events": len(log.events),
        "duration_s": log.duration_s,
        "first_utc": log.events[0].ts if log.events else None,
        "last_utc": log.events[-1].ts if log.events else None,
        "max_frame": max((e.frame for e in log.events), default=0),
        "categories": log.category_counts(),
        "top_events": top_counts(log.events, limit=15),
        "native": native_out,
        "java": lf.java_summary(log.events),
        "resources": lf.resource_summary(log.events),
        "saves": lf.save_summary(log.events),
        "crashes": [
            {"elapsed_s": e.elapsed_s, "event": e.event, "details": e.payload}
            for e in log.events
            if e.category in ("CRASH", "ERROR")
        ],
        "verify": [
            {"elapsed_s": e.elapsed_s, "event": e.event, "details": e.payload}
            for e in log.events
            if e.category == "VERIFY"
        ],
    }


def top_counts(events: list[lf.Event], limit: int = 15) -> list[dict]:
    counts: dict[str, int] = {}
    for e in events:
        key = f"{e.category}/{e.logical_event}"
        counts[key] = counts.get(key, 0) + 1
    ordered = sorted(counts.items(), key=lambda kv: (-kv[1], kv[0]))[:limit]
    return [{"key": k, "count": c} for k, c in ordered]


def print_summary(summary: dict) -> None:
    s = summary
    print(f"file: {s['file']} ({s['bytes']} bytes, {s['events']} events, {s['unparsed_lines']} unparsed)")
    ses = s["session"]
    ident = s["identity"]
    if ses:
        print(f"session: id={ses.get('id', '?')} mode={ses.get('mode', '?')} format={ses.get('format', '1')} started={ses.get('started', '?')}")
    if ident:
        print(f"engine: {ident.get('engine', '?')} | game: {ident.get('version') or '?'} | exe: {ident.get('exe', '?')}")
    print(f"duration: {s['duration_s']:.3f} s | max frame: {s['max_frame']} | first: {s['first_utc']} | last: {s['last_utc']}")
    end = s["end"]
    if end:
        print(
            "end footer: reason={} events={} filtered={} bytes={} rotations={} write_errors={} cost_ms={} cost_pct={} sha256={}".format(
                end.get("reason", "?"), end.get("events", "?"), end.get("filtered", "?"),
                end.get("bytes", "?"), end.get("rotations", "?"), end.get("write_errors", "?"),
                end.get("cost_ms", "?"), end.get("cost_pct", "?"),
                (end.get("sha256", "")[:16] + "...") if end.get("sha256") else "(sin sello)",
            )
        )
    else:
        print("end footer: (none: the process did not close cleanly or the log was cut)")
    print("categories: " + ", ".join(f"{k}={v}" for k, v in s["categories"].items()))
    if s["top_events"]:
        print("top events: " + ", ".join(f"{e['key']}={e['count']}" for e in s["top_events"]))
    if s["native"]:
        print("native calls (logical name -> offsets, count, avg/max ms):")
        for name, g in s["native"].items():
            print(
                f"  {name}: offsets={','.join(g['offsets']) or '?'} count={g['count']} "
                f"avg={g['avg_ms']:.3f}ms max={g['max_ms']:.3f}ms" if g["avg_ms"] is not None
                else f"  {name}: offsets={','.join(g['offsets']) or '?'} count={g['count']}"
            )
    if s.get("verify"):
        print(f"verify events: {len(s['verify'])}")
        for v in s["verify"][:8]:
            print(f"  +{v['elapsed_s']:.3f}s {v['event']}: {v['details'][:160]}")
    if s["crashes"]:
        print("crashes/errors:")
        for c in s["crashes"][:10]:
            print(f"  +{c['elapsed_s']:.3f}s {c['event']}: {c['details'][:160]}")
    if s["saves"]:
        print("saves: " + ", ".join(f"{k}={v}" for k, v in list(s["saves"].items())[:12]))
    if s["resources"]:
        print("resources: " + ", ".join(f"{k}={v}" for k, v in list(s["resources"].items())[:12]))


def select_events(log: lf.LogFile, args: argparse.Namespace) -> list[lf.Event]:
    cats = {c.strip().upper() for c in args.category.split(",") if c.strip()} if args.category else None
    out = []
    for e in log.events:
        if cats and e.category not in cats:
            continue
        if args.event and e.logical_event != args.event:
            continue
        if args.frame is not None and e.frame != args.frame:
            continue
        if args.since is not None and e.elapsed_s < args.since:
            continue
        if args.until is not None and e.elapsed_s > args.until:
            continue
        if args.grep and args.grep.lower() not in e.raw.lower():
            continue
        out.append(e)
    if args.limit:
        out = out[: args.limit]
    return out


def export_json(path: Path, log: lf.LogFile, summary: dict) -> None:
    payload = {
        "summary": summary,
        "events": [
            {
                "seq": e.seq, "cid": e.cid, "utc": e.ts, "elapsed_s": e.elapsed_s,
                "frame": e.frame, "tid": e.tid, "category": e.category, "event": e.event,
                "logical_event": e.logical_event, "payload": e.payload,
            }
            for e in log.events
        ],
    }
    path.write_text(json.dumps(payload, ensure_ascii=False, indent=1), encoding="utf-8")
    print(f"wrote {path} ({len(log.events)} events)")


def export_csv(path: Path, events: list[lf.Event]) -> None:
    with path.open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["seq", "cid", "utc", "elapsed_s", "frame", "tid", "category", "event", "logical_event", "payload"])
        for e in events:
            w.writerow([e.seq, e.cid, e.ts, f"{e.elapsed_s:.9f}", e.frame, e.tid, e.category, e.event,
                        e.logical_event, e.payload])
    print(f"wrote {path} ({len(events)} events)")


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Inspect a PvZ2 PC Native log.log")
    ap.add_argument("log", help="path to log.log")
    ap.add_argument("--events", action="store_true", help="print matching event lines instead of the summary")
    ap.add_argument("--category", help="comma list of categories (SAVE,INPUT,WORLDKEYS,...)")
    ap.add_argument("--event", help="exact event or logical NATIVE name (Native_onDrawFrame)")
    ap.add_argument("--grep", help="case-insensitive substring in the raw line")
    ap.add_argument("--frame", type=int)
    ap.add_argument("--since", type=float, help="seconds since open (minimum)")
    ap.add_argument("--until", type=float, help="seconds since open (maximum)")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--export-json", metavar="FILE")
    ap.add_argument("--export-csv", metavar="FILE")
    args = ap.parse_args(argv)
    path = Path(args.log)
    if not path.is_file():
        print(f"error: no such log: {path}", file=sys.stderr)
        return 2
    log = lf.load(path)
    summary = build_summary(log)
    if args.export_json:
        export_json(Path(args.export_json), log, summary)
        return 0
    if args.export_csv:
        export_csv(Path(args.export_csv), select_events(log, args))
        return 0
    if args.events or args.category or args.grep or args.frame is not None or args.since is not None or args.until is not None:
        sel = select_events(log, args)
        for e in sel:
            print(e.raw)
        print(f"# {len(sel)} event(s) selected from {len(log.events)}", file=sys.stderr)
        return 0
    print_summary(summary)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
