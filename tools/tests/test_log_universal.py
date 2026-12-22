"""Tests for tools/log_universal.py."""
from __future__ import annotations

import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

import log_universal as lu


def _write(tmp_path, body):
    p = tmp_path / "t.log"
    p.write_text(body, encoding="utf-8")
    return p


KNOWN_ID = '# identity: at=2026-12-17T20:00:00.000000000Z engine="M0.8.55" exe="x" version="13.5.2-row-arm32" so="y"\n'


def test_text_parse_and_version_known(tmp_path):
    body = (
        "# PvZ2 PC Native event log (log.log)\n"
        "# session: id=11112222 format=3 mode=detailed max_bytes=1048576 started=2026-12-17T20:00:00.000000000Z pid=100\n"
        + KNOWN_ID +
        "2026-12-17T20:00:00.100000000Z +0.100000000s f=0 t=1 SESSION open : seq=1 mode=detailed\n"
    )
    p = _write(tmp_path, body)
    res = lu.load_universal(p)
    assert res["version"]["state"] == "compatible_verified"
    assert res["adapter"]["adapter_id"] == "13.5.2-row-arm32"
    assert len(res["events"]) == 1
    assert res["events"][0].seq == 1


def test_unknown_version_generic(tmp_path):
    body = (
        "# PvZ2 PC Native event log (log.log)\n"
        "# session: id=22223333 format=3 mode=detailed max_bytes=1048576 started=2026-12-17T20:00:00.000000000Z pid=100\n"
        '# identity: at=2026-12-17T20:00:00.000000000Z engine="X" exe="x" version="99.9.9-unknown" so="y"\n'
        "2026-12-17T20:00:00.100000000Z +0.100000000s f=0 t=1 SESSION open : seq=1 mode=detailed\n"
    )
    p = _write(tmp_path, body)
    res = lu.load_universal(p)
    assert res["version"]["state"] == "unknown_version"
    assert res["adapter"]["adapter_id"] == "generic"
    assert "native" in res["version"]["unverified_categories"]


def test_no_version_generic_only(tmp_path):
    body = "2026-12-17T20:00:00.100000000Z +0.100000000s f=0 t=1 SESSION open : seq=1 mode=detailed\n"
    p = _write(tmp_path, body)
    res = lu.load_universal(p)
    assert res["version"]["state"] == "generic_only"


def test_jsonl_roundtrip(tmp_path):
    body = (
        "# PvZ2 PC Native event log (log.log)\n"
        "# session: id=11112222 format=3 mode=detailed max_bytes=1048576 started=2026-12-17T20:00:00.000000000Z pid=100\n"
        + KNOWN_ID +
        "2026-12-17T20:00:00.100000000Z +0.100000000s f=0 t=1 SESSION open : seq=1 mode=detailed\n"
    )
    p = _write(tmp_path, body)
    res = lu.load_universal(p)
    out = tmp_path / "out.jsonl"
    lu.to_jsonl(res["events"], out)
    ev2 = lu.from_jsonl(out)
    assert len(ev2) == len(res["events"])
    assert ev2[0].category == "SESSION"


def test_jsonl_load_universal(tmp_path):
    ev = lu.UniversalEvent(category="GAME", event="particle", seq=1, fields={"emitter": "5"})
    out = tmp_path / "j.jsonl"
    lu.to_jsonl([ev], out)
    res = lu.load_universal(out)
    assert len(res["events"]) == 1
    assert res["events"][0].category == "GAME"


def test_particle_stats(tmp_path):
    body = (
        "# PvZ2 PC Native event log (log.log)\n"
        "# session: id=11112222 format=3 mode=detailed max_bytes=1048576 started=2026-12-17T20:00:00.000000000Z pid=100\n"
        + KNOWN_ID +
        "2026-12-17T20:00:00.100000000Z +0.100000000s f=1 t=1 GAME particle : seq=2 emitter=42 particle=7 ptype=spark\n"
        "2026-12-17T20:00:00.200000000Z +0.200000000s f=2 t=1 GAME particle : seq=3 emitter=42 particle=8 ptype=spark\n"
    )
    p = _write(tmp_path, body)
    res = lu.load_universal(p)
    ps = res["particle_stats"]
    assert ps["by_emitter"]["42"] == 2
    assert ps["by_type"]["spark"] == 2


def test_anomaly_repeated(tmp_path):
    identical = ["2026-12-17T20:00:00.100000000Z +0.100000000s f=0 t=1 GAME tick : seq=1 x=1" for _ in range(60)]
    body = (
        "# PvZ2 PC Native event log (log.log)\n"
        "# session: id=11112222 format=3 mode=detailed max_bytes=1048576 started=2026-12-17T20:00:00.000000000Z pid=100\n"
        + KNOWN_ID +
        "\n".join(identical) + "\n"
    )
    p = _write(tmp_path, body)
    res = lu.load_universal(p)
    kinds = [a["kind"] for a in res["anomalies"]]
    assert "repeated_event" in kinds


def test_validate_log_file(tmp_path):
    p = tmp_path / "b.log"
    p.write_bytes(b"\x00binary")
    assert lu.validate_log_file(p)["ok"] is False
    p2 = tmp_path / "c.log"
    p2.write_text("hello\n", encoding="utf-8")
    assert lu.validate_log_file(p2)["ok"] is True


def test_unknown_fields_preserved(tmp_path):
    obj = {"schema_version": 1, "category": "GAME", "event": "x", "foo_bar": 42}
    p = tmp_path / "u.jsonl"
    p.write_text(json.dumps(obj) + "\n", encoding="utf-8")
    ev = lu.from_jsonl(p)[0]
    assert ev.unknown.get("foo_bar") == 42
