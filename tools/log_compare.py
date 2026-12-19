#!/usr/bin/env python3
"""Compare two PvZ2 PC Native ``log.log`` files (same or different game versions).

Usage:
  python tools/log_compare.py A.log B.log --label-a 13.5.2 --label-b 8.8.1
  python tools/log_compare.py A.log B.log --md compare.md --json compare.json

Read-only. Native calls are aligned by their logical label (for example
``Native_onDrawFrame`` from ``Native_onDrawFrame[1404]``), Java calls by
class.method and resources by file basename. This gives a common logical name
for version-specific offsets when the same label appears in both logs; anything
only present in one log is listed separately, never assumed equal.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import log_format as lf  # noqa: E402


def analyze(log: lf.LogFile) -> dict:
    natives = lf.native_summary(log.events)
    native_out = {}
    for name, g in natives.items():
        native_out[name] = {
            "count": g["count"],
            "offsets": sorted(g["offsets"]),
            "avg_ms": g["avg_ms"],
            "max_ms": g["max_ms"],
            "total_ms": g["total_ms"],
        }
    java = lf.java_summary(log.events)
    resources = lf.resource_summary(log.events)
    saves = lf.save_summary(log.events)
    store: dict[str, int] = {}
    worldkeys: dict[str, int] = {}
    guest: set[str] = set()
    for e in log.events:
        if e.category == "STORE":
            store[e.logical_event] = store.get(e.logical_event, 0) + 1
        elif e.category == "WORLDKEYS":
            worldkeys[e.logical_event] = worldkeys.get(e.logical_event, 0) + 1
        elif e.category == "GUEST":
            guest.add(lf.normalize_guest(e.payload)[:180])
    return {
        "identity": log.identity,
        "session": log.session,
        "end": log.end,
        "events": len(log.events),
        "duration_s": log.duration_s,
        "max_frame": max((e.frame for e in log.events), default=0),
        "categories": log.category_counts(),
        "native": native_out,
        "java": java,
        "resources": resources,
        "saves": saves,
        "store": dict(sorted(store.items())),
        "worldkeys": dict(sorted(worldkeys.items())),
        "guest_templates": sorted(guest),
    }


def _only_common(a: dict, b: dict) -> tuple[list[str], list[str], list[str]]:
    ka, kb = set(a), set(b)
    return sorted(ka & kb), sorted(ka - kb), sorted(kb - ka)


def compare(la: dict, lb: dict, label_a: str, label_b: str) -> dict:
    import re

    native_common, native_only_a, native_only_b = _only_common(la["native"], lb["native"])
    java_common, java_only_a, java_only_b = _only_common(la["java"], lb["java"])
    res_common, res_only_a, res_only_b = _only_common(la["resources"], lb["resources"])
    save_common, save_only_a, save_only_b = _only_common(la["saves"], lb["saves"])
    cats = sorted(set(la["categories"]) | set(lb["categories"]))
    native_rows = []
    for name in native_common:
        ga, gb = la["native"][name], lb["native"][name]
        native_rows.append({
            "logical_name": name,
            "a_offsets": ga["offsets"], "b_offsets": gb["offsets"],
            "a_count": ga["count"], "b_count": gb["count"],
            "a_avg_ms": ga["avg_ms"], "b_avg_ms": gb["avg_ms"],
            "a_max_ms": ga["max_ms"], "b_max_ms": gb["max_ms"],
            "offset_changed": ga["offsets"] != gb["offsets"],
        })
    # Map version-specific offsets to logical names (evidence = shared label).
    offset_map_a = {}
    offset_map_b = {}
    for name, g in la["native"].items():
        for off in g["offsets"]:
            offset_map_a.setdefault(off, []).append(name)
    for name, g in lb["native"].items():
        for off in g["offsets"]:
            offset_map_b.setdefault(off, []).append(name)
    guest_only_a = sorted(set(la["guest_templates"]) - set(lb["guest_templates"]))[:60]
    guest_only_b = sorted(set(lb["guest_templates"]) - set(la["guest_templates"]))[:60]
    return {
        "labels": {"a": label_a, "b": label_b},
        "a": {k: la[k] for k in ("identity", "session", "events", "duration_s", "max_frame", "categories", "end")},
        "b": {k: lb[k] for k in ("identity", "session", "events", "duration_s", "max_frame", "categories", "end")},
        "categories": [
            {"category": c, "a": la["categories"].get(c, 0), "b": lb["categories"].get(c, 0)} for c in cats
        ],
        "native_common": native_rows,
        "native_only_a": native_only_a,
        "native_only_b": native_only_b,
        "java_common": [{"name": n, "a": la["java"][n], "b": lb["java"][n]} for n in java_common],
        "java_only_a": java_only_a,
        "java_only_b": java_only_b,
        "resources_common": [{"name": n, "a": la["resources"][n], "b": lb["resources"][n]} for n in res_common],
        "resources_only_a": res_only_a,
        "resources_only_b": res_only_b,
        "saves_common": [{"name": n, "a": la["saves"][n], "b": lb["saves"][n]} for n in save_common],
        "saves_only_a": save_only_a,
        "saves_only_b": save_only_b,
        "store": {"a": la["store"], "b": lb["store"]},
        "worldkeys": {"a": la["worldkeys"], "b": lb["worldkeys"]},
        "guest_only_a": guest_only_a,
        "guest_only_b": guest_only_b,
        "logical_offset_map": {"a": offset_map_a, "b": offset_map_b},
    }


def _fmt_ms(value) -> str:
    return "—" if value is None else f"{value:.3f}"


def render_markdown(r: dict) -> str:
    a_label, b_label = r["labels"]["a"], r["labels"]["b"]
    lines = [f"# Comparación de registros: {a_label} vs {b_label}", ""]
    lines += ["## Sesiones", "", f"| Campo | {a_label} | {b_label} |", "|---|---|---|"]
    for key, label in (("version", "Versión del juego"), ("engine", "Motor")):
        va = r["a"]["identity"].get(key) or "—"
        vb = r["b"]["identity"].get(key) or "—"
        lines.append(f"| {label} | `{va}` | `{vb}` |")
    lines.append(f"| Sesión | `{r['a']['session'].get('id', '—')}` | `{r['b']['session'].get('id', '—')}` |")
    for key, label in (("events", "Eventos"), ("duration_s", "Duración (s)"), ("max_frame", "Fotograma máximo")):
        lines.append(f"| {label} | {r['a'][key]} | {r['b'][key]} |")
    for key, label in (("cost_ms", "Coste del log (ms)"), ("write_errors", "Errores de escritura")):
        lines.append(f"| {label} | {r['a']['end'].get(key, '—')} | {r['b']['end'].get(key, '—')} |")
    if not r["a"]["end"] or not r["b"]["end"]:
        lines += ["", "Nota: al menos un registro es una parte rotada sin pie `# end`; su recuento y coste total están en el `log.log` final de esa sesión."]
    lines += ["", "## Categorías", "", f"| Categoría | {a_label} | {b_label} |", "|---|---:|---:|"]
    for row in r["categories"]:
        lines.append(f"| {row['category']} | {row['a']} | {row['b']} |")

    lines += ["", "## Funciones nativas (nombre lógico común)", "",
              f"| Nombre lógico | Offset {a_label} | Offset {b_label} | Llamadas {a_label} | Llamadas {b_label} | ms medio {a_label} | ms medio {b_label} |",
              "|---|---|---|---:|---:|---:|---:|"]
    for row in r["native_common"]:
        lines.append(
            f"| `{row['logical_name']}` | `{','.join(row['a_offsets'])}` | `{','.join(row['b_offsets'])}` | "
            f"{row['a_count']} | {row['b_count']} | {_fmt_ms(row['a_avg_ms'])} | {_fmt_ms(row['b_avg_ms'])} |"
        )
    if not r["native_common"]:
        lines.append("| (ninguna etiqueta común) | | | | | | |")
    lines += ["", f"- Solo en {a_label}: " + (", ".join(f"`{n}`" for n in r["native_only_a"]) or "ninguna")]
    lines += [f"- Solo en {b_label}: " + (", ".join(f"`{n}`" for n in r["native_only_b"]) or "ninguna")]

    lines += ["", "## Métodos Java", "",
              f"- Comunes: {len(r['java_common'])} · solo {a_label}: {len(r['java_only_a'])} · solo {b_label}: {len(r['java_only_b'])}"]
    if r["java_only_a"]:
        lines.append(f"- Solo {a_label} (primeros 30): " + ", ".join(f"`{x}`" for x in r["java_only_a"][:30]))
    if r["java_only_b"]:
        lines.append(f"- Solo {b_label} (primeros 30): " + ", ".join(f"`{x}`" for x in r["java_only_b"][:30]))
    if r["java_common"]:
        lines += ["", "| Método | " + a_label + " | " + b_label + " |", "|---|---:|---:|"]
        for row in sorted(r["java_common"], key=lambda x: -(x["a"] + x["b"]))[:25]:
            lines.append(f"| `{row['name']}` | {row['a']} | {row['b']} |")

    lines += ["", "## Recursos", "",
              f"- Comunes: {len(r['resources_common'])} · solo {a_label}: {len(r['resources_only_a'])} · solo {b_label}: {len(r['resources_only_b'])}"]
    if r["resources_only_a"]:
        lines.append(f"- Solo {a_label}: " + ", ".join(f"`{x}`" for x in r["resources_only_a"][:30]))
    if r["resources_only_b"]:
        lines.append(f"- Solo {b_label}: " + ", ".join(f"`{x}`" for x in r["resources_only_b"][:30]))

    lines += ["", "## Guardados", "",
              f"- Comunes: {len(r['saves_common'])} · solo {a_label}: {len(r['saves_only_a'])} · solo {b_label}: {len(r['saves_only_b'])}"]
    if r["saves_only_a"]:
        lines.append(f"- Solo {a_label}: " + ", ".join(f"`{x}`" for x in r["saves_only_a"]))
    if r["saves_only_b"]:
        lines.append(f"- Solo {b_label}: " + ", ".join(f"`{x}`" for x in r["saves_only_b"]))

    lines += ["", "## Tienda y World Keys", "",
              f"- STORE {a_label}: " + (", ".join(f"`{k}`={v}" for k, v in r["store"]["a"].items()) or "—"),
              f"- STORE {b_label}: " + (", ".join(f"`{k}`={v}" for k, v in r["store"]["b"].items()) or "—"),
              f"- WORLDKEYS {a_label}: " + (", ".join(f"`{k}`={v}" for k, v in r["worldkeys"]["a"].items()) or "—"),
              f"- WORLDKEYS {b_label}: " + (", ".join(f"`{k}`={v}" for k, v in r["worldkeys"]["b"].items()) or "—")]

    lines += ["", "## Plantillas de log del juego (GUEST normalizadas)", "",
              f"- Solo {a_label}: {len(r['guest_only_a'])} · solo {b_label}: {len(r['guest_only_b'])}"]
    for text in r["guest_only_a"][:15]:
        lines.append(f"  - {a_label}: `{text}`")
    for text in r["guest_only_b"][:15]:
        lines.append(f"  - {b_label}: `{text}`")

    lines += ["", "## Mapa de offsets → nombre lógico", "",
              "Se asigna un nombre lógico a un offset solo cuando la etiqueta NATIVE aparece en el registro.", ""]
    for label, key in ((a_label, "a"), (b_label, "b")):
        for off, names in sorted(r["logical_offset_map"][key].items()):
            lines.append(f"- {label} `{off}` → " + ", ".join(f"`{n}`" for n in names))
    lines.append("")
    return "\n".join(lines)


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Compare two PvZ2 PC Native log.log files")
    ap.add_argument("log_a")
    ap.add_argument("log_b")
    ap.add_argument("--label-a", default="A")
    ap.add_argument("--label-b", default="B")
    ap.add_argument("--md", metavar="FILE", help="write the Markdown report here")
    ap.add_argument("--json", metavar="FILE", help="write the JSON report here")
    args = ap.parse_args(argv)
    for p in (args.log_a, args.log_b):
        if not Path(p).is_file():
            print(f"error: no such log: {p}", file=sys.stderr)
            return 2
    la = analyze(lf.load(args.log_a))
    lb = analyze(lf.load(args.log_b))
    report = compare(la, lb, args.label_a, args.label_b)
    md = render_markdown(report)
    if args.md:
        Path(args.md).write_text(md, encoding="utf-8")
        print(f"wrote {args.md}")
    if args.json:
        Path(args.json).write_text(json.dumps(report, ensure_ascii=False, indent=1), encoding="utf-8")
        print(f"wrote {args.json}")
    if not args.md and not args.json:
        print(md)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
