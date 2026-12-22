"""Tests for tools/log_format.py, log_inspect.py, log_compare.py and worldkeys_save_diff.py."""
from __future__ import annotations

import hashlib
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
REPO_ROOT = Path(__file__).resolve().parents[2]

import log_compare  # noqa: E402
import log_format as lf  # noqa: E402
import log_inspect  # noqa: E402
import log_verify  # noqa: E402
import worldkeys_save_diff  # noqa: E402

HEADER_A = """# PvZ2 PC Native event log (log.log)
# columns: UTC wall clock (ns) | seconds since open | frame | thread id | CATEGORY | event : details
# categories: SESSION WINDOW INPUT NATIVE JAVA GUEST IMPORT FRAME WORLDKEYS HTTP SNAPSHOT MOD CRASH SAVE RESOURCE STORE
# session: id=11112222 format=2 mode=detailed max_bytes=1048576 started=2026-12-17T20:00:00.000000000Z pid=100
# identity: at=2026-12-17T20:00:00.000000000Z engine="M0.8.55 (build m0855)" exe="x/pvz2native.exe" version="13.5.2-row-arm32" so="x/libPVZ2.so"
"""

LOG_A = HEADER_A + """2026-12-17T20:00:00.100000000Z +0.100000000s f=0 t=1 SESSION open : seq=1 mode=detailed
2026-12-17T20:00:01.000000000Z +1.000000000s f=10 t=1 NATIVE Native_onDrawFrame[10] : seq=2 offset=0x111 result=0x1 guest_ms=1.000 imports=10 jni=1 ticks=100 returned=1
2026-12-17T20:00:01.016000000Z +1.016000000s f=11 t=1 NATIVE Native_onDrawFrame[11] : seq=3 offset=0x111 result=0x1 guest_ms=2.000 imports=12 jni=1 ticks=200 returned=1
2026-12-17T20:00:01.100000000Z +1.100000000s f=11 t=1 JAVA UI_ProcessEvents : seq=4 class=com/popcap/SexyAppFramework/SexyAppFrameworkActivity hooked=1 ret=b
2026-12-17T20:00:01.200000000Z +1.200000000s f=11 t=1 SAVE read_pp : seq=5 path="D:/save/userdata/pp.dat" bytes=5000 parsed=1
2026-12-17T20:00:01.300000000Z +1.300000000s f=11 t=1 RESOURCE asset_rsb : seq=6 name="levels/egypt6.rton" offset=0x10 size=100
2026-12-17T20:00:01.400000000Z +1.400000000s f=11 t=1 STORE catalog_read : seq=7 path="D:/save/userdata/store_catalog.ini" rules=5 result=OK
# end: reason=exit session=11112222 elapsed_s=1.400000 events=7 filtered=0 bytes=900 rotations=0 write_errors=0 cost_ms=0.500 cost_pct=0.0357
"""

HEADER_B = """# PvZ2 PC Native event log (log.log)
# columns: UTC wall clock (ns) | seconds since open | frame | thread id | CATEGORY | event : details
# categories: SESSION WINDOW INPUT NATIVE JAVA GUEST IMPORT FRAME WORLDKEYS HTTP SNAPSHOT MOD CRASH SAVE RESOURCE STORE
# session: id=33334444 format=2 mode=normal max_bytes=67108864 started=2026-12-17T21:00:00.000000000Z pid=200
# identity: at=2026-12-17T21:00:00.000000000Z engine="M0.8.55 (build m0855)" exe="y/pvz2native.exe" version="8.8.1-row-arm32" so="y/libPVZ2.so"
"""

LOG_B = HEADER_B + """2026-12-17T21:00:00.100000000Z +0.100000000s f=0 t=2 SESSION open : seq=1 mode=normal
2026-12-17T21:00:01.000000000Z +1.000000000s f=3 t=2 NATIVE Native_onDrawFrame[3] : seq=2 offset=0x999 result=0x1 guest_ms=3.000 imports=20 jni=2 ticks=300 returned=1
2026-12-17T21:00:01.016000000Z +1.016000000s f=4 t=2 NATIVE PumpMessageQueue[4] : seq=3 offset=0x222 result=0x0 guest_ms=0.100 imports=2 jni=0 ticks=10 returned=1
2026-12-17T21:00:01.100000000Z +1.100000000s f=4 t=2 JAVA UI_ProcessEvents : seq=4 class=com/popcap/SexyAppFramework/SexyAppFrameworkActivity hooked=1 ret=b
2026-12-17T21:00:01.150000000Z +1.150000000s f=4 t=2 JAVA Cloud_Connect : seq=5 class=com/popcap/SexyAppFramework/cloud/Cloud hooked=1 ret=v
2026-12-17T21:00:01.200000000Z +1.200000000s f=4 t=2 SAVE read_pp : seq=6 path="D:/save2/userdata/pp.dat" bytes=5000 parsed=1
2026-12-17T21:00:01.300000000Z +1.300000000s f=4 t=2 RESOURCE asset_rsb : seq=7 name="levels/egypt6.rton" offset=0x20 size=100
2026-12-17T21:00:01.400000000Z +1.400000000s f=4 t=2 RESOURCE asset_miss : seq=8 name="levels/old_only_881.rton"
# end: reason=exit session=33334444 elapsed_s=1.400000 events=8 filtered=0 bytes=1000 rotations=0 write_errors=0 cost_ms=0.600 cost_pct=0.0429
"""

OLD_FORMAT = """# PvZ2 PC Native event log (log.log)
2026-12-17T20:00:00.100000000Z +0.100000000s f=0 t=28816 SESSION open : so="x"
2026-12-17T20:00:01.000000000Z +1.000000000s f=1 t=28816 INPUT deliver : type=touch phase=down x=10 y=20 id=1
"""


def test_load_new_and_old_format(tmp_path: Path):
    a = tmp_path / "a.log"
    a.write_text(LOG_A, encoding="utf-8")
    log = lf.load(a)
    assert log.session["id"] == "11112222"
    assert log.identity["version"] == "13.5.2-row-arm32"
    assert log.end["reason"] == "exit"
    assert len(log.events) == 7 and log.unparsed == 0
    assert log.events[0].seq == 1 and log.events[0].cid is None
    assert log.events[1].logical_event == "Native_onDrawFrame"
    assert log.events[1].fields()["guest_ms"] == "1.000"

    old = tmp_path / "old.log"
    old.write_text(OLD_FORMAT, encoding="utf-8")
    log_old = lf.load(old)
    assert len(log_old.events) == 2 and log_old.events[0].seq is None
    assert log_old.events[1].category == "INPUT"


def test_native_and_java_summaries(tmp_path: Path):
    a = tmp_path / "a.log"
    a.write_text(LOG_A, encoding="utf-8")
    log = lf.load(a)
    natives = lf.native_summary(log.events)
    assert list(natives) == ["Native_onDrawFrame"]
    assert natives["Native_onDrawFrame"]["count"] == 2
    assert natives["Native_onDrawFrame"]["avg_ms"] == 1.5
    assert natives["Native_onDrawFrame"]["offsets"] == {"0x111"}
    java = lf.java_summary(log.events)
    assert java["SexyAppFrameworkActivity.UI_ProcessEvents"] == 1


def test_inspect_summary_and_export(tmp_path: Path):
    a = tmp_path / "a.log"
    a.write_text(LOG_A, encoding="utf-8")
    out = tmp_path / "summary.json"
    js = tmp_path / "events.json"
    assert log_inspect.main([str(a), "--export-json", str(js)]) == 0
    data = json.loads(js.read_text(encoding="utf-8"))
    assert data["summary"]["events"] == 7
    assert data["summary"]["session"]["id"] == "11112222"
    assert data["events"][1]["logical_event"] == "Native_onDrawFrame"
    sel = log_inspect.build_summary(lf.load(a))
    out.write_text(json.dumps(sel), encoding="utf-8")
    assert sel["saves"]["read_pp:pp.dat"] == 1
    assert sel["native"]["Native_onDrawFrame"]["avg_ms"] == 1.5
    assert sel["end"]["rotations"] == "0"


def test_compare_aligns_logical_names_and_reports_differences(tmp_path: Path):
    a, b = tmp_path / "a.log", tmp_path / "b.log"
    a.write_text(LOG_A, encoding="utf-8")
    b.write_text(LOG_B, encoding="utf-8")
    ra = log_compare.analyze(lf.load(a))
    rb = log_compare.analyze(lf.load(b))
    rep = log_compare.compare(ra, rb, "13.5.2", "8.8.1")
    common = {row["logical_name"]: row for row in rep["native_common"]}
    assert "Native_onDrawFrame" in common
    assert common["Native_onDrawFrame"]["offset_changed"] is True
    assert common["Native_onDrawFrame"]["a_offsets"] == ["0x111"]
    assert common["Native_onDrawFrame"]["b_offsets"] == ["0x999"]
    assert "PumpMessageQueue" in rep["native_only_b"]
    assert "Cloud_Connect" in [n.rsplit("/", 1)[-1] for n in rep["java_only_b"]] or any(
        "Cloud" in n for n in rep["java_only_b"]
    )
    assert "asset_miss:old_only_881.rton" in rep["resources_only_b"]
    md = log_compare.render_markdown(rep)
    assert "Native_onDrawFrame" in md and "0x999" in md and "8.8.1" in md
    out_md, out_json = tmp_path / "rep.md", tmp_path / "rep.json"
    assert log_compare.main([str(a), str(b), "--label-a", "13.5.2", "--label-b", "8.8.1", "--md", str(out_md), "--json", str(out_json)]) == 0
    assert out_md.exists() and out_json.exists()
    assert "Comparación de registros" in out_md.read_text(encoding="utf-8")


def test_worldkeys_save_diff_detects_changed_and_new_files(tmp_path: Path):
    before, after = tmp_path / "before", tmp_path / "after"
    before.mkdir(); after.mkdir()
    (before / "pp.dat").write_bytes(b"plain-not-rton-old")
    (after / "pp.dat").write_bytes(b"plain-not-rton-new")
    (after / "worldkeys_state.json").write_text("{}", encoding="utf-8")
    rep = worldkeys_save_diff.diff_dirs(before, after)
    assert rep["files"]["pp.dat"]["before"] != rep["files"]["pp.dat"]["after"]
    assert rep["files"]["worldkeys_state.json"]["before"] is None
    assert worldkeys_save_diff.main([str(before), str(after)]) == 0


def _seal_body(body: str, events_total: int, *, reason: str = "exit", rotations: int = 0) -> str:
    seal = hashlib.sha256(body.encode("utf-8")).hexdigest()
    return body + (
        f"# end: reason={reason} session=11112222 elapsed_s=1.400000 events={events_total} "
        f"filtered=0 bytes=900 rotations={rotations} write_errors=0 cost_ms=0.500 "
        f"cost_pct=0.0357 sha256={seal}\n"
    )


def test_log_verify_seal_detects_tamper_and_missing_footer(tmp_path: Path):
    body = LOG_A.split("# end:")[0]
    good = tmp_path / "good.log"
    good.write_bytes(_seal_body(body, 7).encode("utf-8"))
    assert log_verify.main([str(good)]) == 0
    tampered = tmp_path / "tampered.log"
    tampered.write_bytes(_seal_body(body, 7).replace("guest_ms=1.000", "guest_ms=1.001").encode("utf-8"))
    assert log_verify.main([str(tampered)]) == 1
    no_footer = tmp_path / "truncated.log"
    no_footer.write_bytes(body.encode("utf-8"))
    assert log_verify.main([str(no_footer)]) == 1
    wrong_count = tmp_path / "wrong_count.log"
    wrong_count.write_bytes(_seal_body(body, 6).encode("utf-8"))
    assert log_verify.main([str(wrong_count)]) == 1
    lost_events = tmp_path / "lost_events.log"
    lost_events.write_bytes(
        _seal_body(body, 7).replace("write_errors=0", "write_errors=0 lost_events=1").encode("utf-8")
    )
    assert log_verify.main([str(lost_events)]) == 1


def test_log_verify_rotation_pair_and_old_footer(tmp_path: Path):
    prev_body = HEADER_A.replace("format=2", "format=3") + (
        "2026-12-17T20:00:00.100000000Z +0.100000000s f=0 t=1 SESSION open : seq=1 mode=detailed\n"
        "2026-12-17T20:00:01.000000000Z +1.000000000s f=1 t=1 GAME sound : seq=2 name=\"Play_Plant\"\n"
        "2026-12-17T20:00:01.016000000Z +1.016000000s f=2 t=1 GAME sound : seq=3 name=\"Stop_Plant\"\n"
    )
    main_header = HEADER_A.replace("format=2", "format=3").replace("pid=100", "pid=100 rotated=size")
    main_body = main_header + (
        "2026-12-17T20:00:01.200000000Z +1.200000000s f=3 t=1 GAME sound : seq=4 name=\"Play_Seed\"\n"
        "2026-12-17T20:00:01.300000000Z +1.300000000s f=4 t=1 SAVE read_pp : seq=5 path=\"x/pp.dat\"\n"
    )
    (tmp_path / "log.prev.log").write_bytes(_seal_body(prev_body, 4, reason="rotate").encode("utf-8"))
    main_file = tmp_path / "log.log"
    main_file.write_bytes(_seal_body(main_body, 5, rotations=1).encode("utf-8"))
    assert log_verify.main([str(main_file)]) == 0
    broken_prev = tmp_path / "broken.prev.log"
    broken_prev.write_bytes(
        _seal_body(prev_body.replace("seq=3", "seq=4"), 4, reason="rotate").encode("utf-8")
    )
    assert log_verify.main([str(main_file), "--prev", str(broken_prev)]) == 1
    # An old footer without seal (format 2) still reports a warning, not a failure.
    old = tmp_path / "old.log"
    old.write_bytes(LOG_A.encode("utf-8"))
    assert log_verify.main([str(old)]) == 0
    # A log.prev.log left by a previous session (normal exit, different id) must
    # not be treated as a rotated part of the current log.
    other = tmp_path / "other"
    other.mkdir()
    foreign_prev = HEADER_A.replace("format=2", "format=3").replace("id=11112222", "id=33334444") + (
        "2026-12-17T20:00:00.100000000Z +0.100000000s f=0 t=1 SESSION open : seq=1 mode=detailed\n"
        "2026-12-17T20:00:01.000000000Z +1.000000000s f=1 t=1 GAME sound : seq=2 name=\"Play_Plant\"\n"
    )
    (other / "log.prev.log").write_bytes(_seal_body(foreign_prev, 2).encode("utf-8"))
    (other / "log.log").write_bytes(_seal_body(main_body, 5, rotations=1).encode("utf-8"))
    assert log_verify.main([str(other / "log.log")]) == 0
    assert log_verify.main([str(other / "log.log"), "--prev", str(other / "log.prev.log")]) == 0


def test_log_verify_discovers_and_links_session_named_parts(tmp_path: Path):
    base_header = HEADER_A.replace("format=2", "format=3")
    base_body = base_header + (
        "2026-12-17T20:00:00.100000000Z +0.100000000s f=0 t=1 SESSION open : seq=1 mode=detailed\n"
        "2026-12-17T20:00:01.000000000Z +1.000000000s f=1 t=1 GAME key_a : seq=2 value=a\n"
    )
    rotated_header = base_header.replace("pid=100", "pid=100 rotated=size")
    rotated_body = rotated_header + (
        "2026-12-17T20:00:02.000000000Z +2.000000000s f=2 t=1 GAME key_b : seq=3 value=b\n"
        "2026-12-17T20:00:03.000000000Z +3.000000000s f=3 t=1 SESSION close : seq=4 mode=normal\n"
    )
    first = tmp_path / "log_11112222.log"
    second = tmp_path / "log_11112222.part-001.log"
    first.write_bytes(_seal_body(base_body, 3, reason="size").encode("utf-8"))
    second.write_bytes(_seal_body(rotated_body, 4, reason="exit").encode("utf-8"))

    assert log_verify.main([str(first)]) == 0
    assert log_verify.main([str(second), "--json"]) == 0

    broken = rotated_body.replace("seq=3", "seq=5")
    second.write_bytes(_seal_body(broken, 6, reason="exit").encode("utf-8"))
    assert log_verify.main([str(first)]) == 1


def test_worldkeys_counters_are_independent_from_dedup_and_limit():
    source = (REPO_ROOT / "pvz2native" / "src" / "runtime" / "guest_trace.cpp").read_text(encoding="utf-8")
    assert "g_total_counts[index].fetch_add" in source
    assert "g_deduped_counts[index].fetch_add" in source
    assert "g_limit_dropped_counts[index].fetch_add" in source
    assert "g_traced_counts[index].fetch_add" in source
    assert 'hook_count' in source
    assert 'limit_dropped=%u' in source


def test_event_log_uses_exclusive_session_parts_and_tracks_io_failures():
    source = (REPO_ROOT / "pvz2native" / "src" / "diagnostics" / "event_log.cpp").read_text(encoding="utf-8")
    assert "pvz2_event_log_snapshot" in source
    assert "open_exclusive" in source
    assert "O_EXCL" in source
    assert "_O_EXCL" in source
    assert "session_path_for" in source
    assert ".part-%03llu%s" in source
    assert "std::remove(" not in source
    assert "std::rename(" not in source
    assert "g_lost_events" in source
    assert "lost_events=" in source


def test_crash_handler_avoids_event_logger_and_writes_session_user_stream():
    source = (REPO_ROOT / "pvz2native" / "src" / "diagnostics" / "crash_handler.cpp").read_text(encoding="utf-8")
    assert "pvz2_crash_write_test_dump" in source
    assert "pvz2_event_log_" not in source
    assert "pvz2_guest_trace_crash_snapshot" in source
    assert "pvz2_crash_dump_metadata" in source
    assert "CREATE_NEW" in source
    assert "MiniDumpWithThreadInfo" in source
