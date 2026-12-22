#!/usr/bin/env python3
"""Verify a PvZ2 PC Native ``log.log`` (M0.8.55+; seal from M0.8.62 format 3).

Usage:
  python tools/log_verify.py log.log
  python tools/log_verify.py log.log --prev log.prev.log
  python tools/log_verify.py log.log --json

The tool is read-only. It checks:
  - every non-comment line parses;
  - event seq numbers are consecutive (also across a rotated pair of the same
    session);
  - elapsed time never goes backwards;
  - the final part has a "# end:" footer, its reason is valid and
    write_errors=0;
  - footer events matches the last seq / event count;
  - footer sha256 matches SHA-256 of all bytes before the footer line;
  - a rotated previous part has its own reason=rotate footer (format 3).

Exit code: 0 = PASS, 1 = FAIL, 2 = usage/file error.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import log_format as lf  # noqa: E402

VALID_REASONS = {"exit", "close", "crash", "rotate", "size"}


def find_last_end_line(data: bytes) -> tuple[int, str] | None:
    """Returns (byte offset, text) of the last ``# end:`` line, or None."""
    offset = 0
    found: tuple[int, str] | None = None
    for raw in data.splitlines(keepends=True):
        text = raw.decode("utf-8", "replace").rstrip("\r\n")
        if text.startswith("# end:"):
            found = (offset, text)
        offset += len(raw)
    return found


def check_part(path: Path, *, is_prev: bool) -> dict:
    res: dict = {
        "file": str(path),
        "ok": True,
        "errors": [],
        "warnings": [],
        "events": 0,
        "first_seq": None,
        "last_seq": None,
        "session": {},
        "footer": {},
        "seal": "none",
    }

    def fail(msg: str) -> None:
        res["ok"] = False
        res["errors"].append(msg)

    def warn(msg: str) -> None:
        res["warnings"].append(msg)

    try:
        data = path.read_bytes()
    except OSError as exc:
        fail(f"no se puede leer: {exc}")
        return res
    log = lf.load(path)
    res["events"] = len(log.events)
    res["session"] = dict(log.session)
    if log.unparsed:
        fail(f"{log.unparsed} linea(s) no reconocida(s)")
    if not log.session:
        fail("falta la cabecera # session:")
    fmt_text = log.session.get("format", "")
    fmt = int(fmt_text) if fmt_text.isdigit() else 0
    if fmt_text and not fmt_text.isdigit():
        fail(f"format no valido: {fmt_text!r}")
    if not log.events:
        warn("log sin eventos")

    # seq continuity and elapsed time monotonicity inside this part
    seqs = [e.seq for e in log.events]
    if log.events and fmt >= 2:
        if any(s is None for s in seqs):
            fail("hay eventos sin seq= en un log de formato >= 2")
        else:
            res["first_seq"], res["last_seq"] = seqs[0], seqs[-1]
            for i in range(1, len(seqs)):
                if seqs[i] != seqs[i - 1] + 1:
                    fail(f"seq no consecutivo: {seqs[i - 1]} -> {seqs[i]} (indice {i})")
                    break
            if not is_prev and "rotated" not in log.session and seqs[0] != 1:
                fail(f"primer seq={seqs[0]} (se esperaba 1)")
    for i in range(1, len(log.events)):
        if log.events[i].elapsed_s + 1e-9 < log.events[i - 1].elapsed_s:
            fail(f"tiempo hacia atras en indice {i}: "
                 f"{log.events[i - 1].elapsed_s:.6f} -> {log.events[i].elapsed_s:.6f}")
            break

    # footer and seal
    end = find_last_end_line(data)
    if end is None:
        if is_prev and fmt < 3:
            warn("parte rotada sin pie (formato anterior a 3)")
        else:
            fail("falta el pie # end: (la sesion no cerro limpiamente)")
    else:
        offset, text = end
        meta = lf.parse_comment_metadata(text)
        meta.pop("tag", None)
        res["footer"] = meta
        reason = meta.get("reason")
        if reason not in VALID_REASONS:
            fail(f"reason no valido en el pie: {reason!r}")
        if is_prev and reason not in ("rotate", "size"):
            warn(f"pie de parte anterior con reason={reason!r}")
        if not is_prev and reason in ("rotate", "size"):
            fail(f"el log final termina con reason={reason}")
        if meta.get("write_errors") not in ("0", None):
            fail(f"write_errors={meta.get('write_errors')}")
        if meta.get("lost_events") not in ("0", None):
            fail(f"lost_events={meta.get('lost_events')}")
        if meta.get("snapshot_errors") not in ("0", None):
            fail(f"snapshot_errors={meta.get('snapshot_errors')}")
        seal = meta.get("sha256")
        if seal:
            calculated = hashlib.sha256(data[:offset]).hexdigest()
            if calculated == seal:
                res["seal"] = "OK"
            else:
                res["seal"] = "BAD"
                fail(f"sello sha256 no coincide (pie={seal[:16]}... calculado={calculated[:16]}...)")
        elif fmt >= 3:
            fail("pie sin sello sha256 en formato 3")
        else:
            warn("pie sin sello sha256 (formato anterior a 3)")
        # The footer counts every accepted event of the session. A rotated part
        # is closed just after the next event got its seq (which is then written
        # to the new part), so its footer events is last_seq + 1. The final part
        # ends with events == last_seq.
        rotated_part = reason in ("rotate", "size")
        if res["last_seq"] is not None:
            expected_num = res["last_seq"] + (1 if rotated_part else 0)
        else:
            expected_num = res["events"] + (1 if rotated_part else 0)
        expected_events = str(expected_num)
        if meta.get("events") is not None and meta.get("events") != expected_events:
            fail(f"footer events={meta.get('events')} no coincide con {expected_events}")
    return res


def verify_files(main_path: Path, prev_path: Path | None) -> dict:
    main_part = check_part(main_path, is_prev=False)
    parts: list[dict] = []
    linked_prev = False
    if prev_path is not None and prev_path.is_file():
        prev_part = check_part(prev_path, is_prev=True)
        same_session = (
            prev_part["session"].get("id") is not None
            and prev_part["session"].get("id") == main_part["session"].get("id")
        )
        if same_session:
            linked_prev = True
            if (prev_part["last_seq"] is not None and main_part["first_seq"] is not None
                    and main_part["first_seq"] != prev_part["last_seq"] + 1):
                main_part["ok"] = False
                main_part["errors"].append(
                    f"seq inicial {main_part['first_seq']} no continua tras "
                    f"{prev_part['last_seq']} de {prev_path.name}"
                )
            parts.append(prev_part)
        else:
            prev_part["warnings"].append(
                "es de otra sesion (no se enlaza con el log principal; solo se revisa aparte)"
            )
            parts.append(prev_part)
    elif prev_path is not None:
        main_part["errors"].append(f"no existe el log anterior indicado: {prev_path}")
        main_part["ok"] = False
    parts.append(main_part)
    ok = all(p["ok"] for p in parts)
    return {"ok": ok, "linked_prev": linked_prev, "parts": parts}


def session_part_paths(path: Path) -> list[Path]:
    match = re.fullmatch(r"(log_[0-9a-fA-F]{8})(?:\.part-\d+)?", path.stem)
    if not match:
        return []
    prefix = match.group(1)
    first = path.with_name(prefix + ".log")
    if not first.is_file():
        return []
    parts = [first]
    rotated = [
        candidate for candidate in path.parent.glob(prefix + ".part-*.log")
        if re.fullmatch(re.escape(prefix) + r"\.part-\d+\.log", candidate.name)
    ]
    parts.extend(sorted(rotated, key=lambda candidate: int(candidate.stem.rsplit("-", 1)[1])))
    return parts


def verify_session_parts(paths: list[Path]) -> dict:
    parts = [
        check_part(path, is_prev=index < len(paths) - 1)
        for index, path in enumerate(paths)
    ]
    if parts and parts[0]["first_seq"] not in (None, 1):
        parts[0]["ok"] = False
        parts[0]["errors"].append(
            f"primer seq={parts[0]['first_seq']} (se esperaba 1 en el inicio de la sesion)"
        )
    expected_id = re.fullmatch(r"log_([0-9a-fA-F]{8})", paths[0].stem)
    if expected_id and parts and parts[0]["session"].get("id", "").lower() != expected_id.group(1).lower():
        parts[0]["ok"] = False
        parts[0]["errors"].append("el identificador de sesion no coincide con el nombre del archivo")
    for index in range(1, len(parts)):
        previous, current = parts[index - 1], parts[index]
        previous_session = previous["session"].get("id")
        current_session = current["session"].get("id")
        if previous_session is None or previous_session != current_session:
            current["ok"] = False
            current["errors"].append("el identificador de sesion no coincide entre segmentos")
        if (previous["last_seq"] is not None and current["first_seq"] is not None
                and current["first_seq"] != previous["last_seq"] + 1):
            current["ok"] = False
            current["errors"].append(
                f"seq inicial {current['first_seq']} no continua tras "
                f"{previous['last_seq']} de {Path(previous['file']).name}"
            )
    return {"ok": all(part["ok"] for part in parts), "linked_prev": False,
            "linked_parts": len(parts) > 1, "parts": parts}


def print_report(report: dict) -> None:
    for part in report["parts"]:
        tag = "OK" if part["ok"] else "FAIL"
        seq_text = ""
        if part["first_seq"] is not None:
            seq_text = f", seq {part['first_seq']}..{part['last_seq']}"
        print(f"[{tag}] {part['file']}: events={part['events']}{seq_text}, "
              f"footer={part['footer'].get('reason', '-')}, seal={part['seal']}, "
              f"sha256={part['footer'].get('sha256', '-')[:16]}...")
        for err in part["errors"]:
            print(f"    ERROR: {err}")
        for w in part["warnings"]:
            print(f"    aviso: {w}")
    print("RESULTADO: " + ("PASS" if report["ok"] else "FAIL"))


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Verify a PvZ2 PC Native log.log")
    ap.add_argument("log", help="path to a log file or session log segment")
    ap.add_argument("--prev", help="previous rotated part (default: log.prev.log next to log.log "
                                   "when it belongs to the same session)")
    ap.add_argument("--no-prev", action="store_true", help="do not look for log.prev.log")
    ap.add_argument("--json", action="store_true", help="print the report as JSON")
    args = ap.parse_args(argv)
    main_path = Path(args.log)
    if not main_path.is_file():
        print(f"error: no existe el log: {main_path}", file=sys.stderr)
        return 2
    prev_path: Path | None = None
    if args.prev:
        prev_path = Path(args.prev)
    elif not args.no_prev:
        paths = session_part_paths(main_path)
        if len(paths) > 1:
            report = verify_session_parts(paths)
            if args.json:
                print(json.dumps(report, ensure_ascii=False, indent=1))
            else:
                print_report(report)
            return 0 if report["ok"] else 1
    if not args.prev and prev_path is None and not args.no_prev and main_path.name.lower() == "log.log":
        candidate = main_path.with_name("log.prev.log")
        if candidate.is_file():
            # Auto-link only a rotated part of the same session; a prev from an
            # earlier session is unrelated and must not affect this report.
            if lf.load(candidate).session.get("id") == lf.load(main_path).session.get("id"):
                prev_path = candidate
    report = verify_files(main_path, prev_path)
    if args.json:
        print(json.dumps(report, ensure_ascii=False, indent=1))
    else:
        print_report(report)
    return 0 if report["ok"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
