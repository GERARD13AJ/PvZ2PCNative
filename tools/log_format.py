"""Parser and helpers for PvZ2 PC Native ``log.log`` files (M0.8.54 format and M0.8.55+).

Read-only: used by ``log_inspect.py`` and ``log_compare.py``. The outer columns
are the M0.8.54 ones::

    UTC ns | +seconds | f=frame | t=tid | CATEGORY | event : details

M0.8.55 adds ``seq=<n>`` and optional ``cid=<n>`` at the start of details and
comment lines (``# session:``, ``# identity:``, ``# end:``). Older logs without
those still parse.
"""
from __future__ import annotations

import re
from dataclasses import dataclass, field
from pathlib import Path

LINE_RE = re.compile(
    r"^(?P<ts>\d{4}-\d{2}-\d{2}T\S+)\s+\+(?P<elapsed>\d+\.\d+)s\s+f=(?P<frame>\d+)\s+"
    r"t=(?P<tid>\d+)\s+(?P<category>[A-Z][A-Z0-9_]*)\s+(?P<event>\S+)\s+:\s?(?P<details>.*)$"
)
PREFIX_RE = re.compile(r"^(?:seq=(?P<seq>\d+)\s+)?(?:cid=(?P<cid>\d+)\s+)?(?P<payload>.*)$")
KV_RE = re.compile(r'(\w+)=("(?:[^"\\]|\\.)*"|\S+)')
FRAME_SUFFIX_RE = re.compile(r"\[[^\]]*\]$")


@dataclass
class Event:
    index: int
    raw: str
    ts: str
    elapsed_s: float
    frame: int
    tid: int
    category: str
    event: str
    details: str
    seq: int | None = None
    cid: int | None = None
    payload: str = ""

    @property
    def logical_event(self) -> str:
        """NATIVE labels carry a frame suffix like ``Native_onDrawFrame[1404]``."""
        return FRAME_SUFFIX_RE.sub("", self.event)

    def fields(self) -> dict[str, str]:
        out: dict[str, str] = {}
        for key, value in KV_RE.findall(self.payload):
            if len(value) >= 2 and value[0] == '"' and value[-1] == '"':
                value = value[1:-1]
            out[key] = value
        return out


@dataclass
class LogFile:
    path: Path
    comments: list[str] = field(default_factory=list)
    session: dict[str, str] = field(default_factory=dict)
    identity: dict[str, str] = field(default_factory=dict)
    end: dict[str, str] = field(default_factory=dict)
    events: list[Event] = field(default_factory=list)
    bytes: int = 0
    unparsed: int = 0

    @property
    def duration_s(self) -> float:
        if self.events:
            return max(e.elapsed_s for e in self.events)
        return 0.0

    def category_counts(self) -> dict[str, int]:
        counts: dict[str, int] = {}
        for e in self.events:
            counts[e.category] = counts.get(e.category, 0) + 1
        return dict(sorted(counts.items(), key=lambda kv: (-kv[1], kv[0])))


def parse_comment_metadata(text: str) -> dict[str, str]:
    out: dict[str, str] = {}
    head, sep, rest = text.partition(":")
    if not sep:
        return out
    tag = head.strip().lstrip("#").strip()
    if tag == "identity":
        # First key=value pairs; skip "at=" timestamp.
        for key, value in KV_RE.findall(rest):
            if len(value) >= 2 and value[0] == '"' and value[-1] == '"':
                value = value[1:-1]
            out[key] = value
        out["tag"] = "identity"
        return out
    for key, value in KV_RE.findall(rest):
        if len(value) >= 2 and value[0] == '"' and value[-1] == '"':
            value = value[1:-1]
        out[key] = value
    out["tag"] = tag
    return out


def load(path: str | Path) -> LogFile:
    p = Path(path)
    data = p.read_bytes()
    log = LogFile(path=p, bytes=len(data))
    text = data.decode("utf-8", "replace")
    index = 0
    for raw in text.splitlines():
        if not raw:
            continue
        if raw.startswith("#"):
            log.comments.append(raw)
            meta = parse_comment_metadata(raw)
            tag = meta.pop("tag", "")
            if tag == "session":
                log.session.update(meta)
            elif tag == "identity":
                log.identity.update(meta)
            elif tag == "end":
                log.end.update(meta)
            continue
        m = LINE_RE.match(raw)
        if not m:
            log.unparsed += 1
            continue
        details = m.group("details")
        pm = PREFIX_RE.match(details)
        seq = int(pm.group("seq")) if pm and pm.group("seq") else None
        cid = int(pm.group("cid")) if pm and pm.group("cid") else None
        payload = pm.group("payload") if pm else details
        log.events.append(
            Event(
                index=index,
                raw=raw,
                ts=m.group("ts"),
                elapsed_s=float(m.group("elapsed")),
                frame=int(m.group("frame")),
                tid=int(m.group("tid")),
                category=m.group("category"),
                event=m.group("event"),
                details=details,
                seq=seq,
                cid=cid,
                payload=payload,
            )
        )
        index += 1
    return log


def _to_float(text: str | None) -> float | None:
    if text is None:
        return None
    try:
        return float(text)
    except ValueError:
        return None


def native_summary(events: list[Event]) -> dict[str, dict]:
    """Aggregate NATIVE calls by logical label (frame suffix removed)."""
    groups: dict[str, dict] = {}
    for e in events:
        if e.category != "NATIVE" or e.event == "args":
            continue
        name = e.logical_event
        f = e.fields()
        g = groups.setdefault(
            name,
            {"count": 0, "offsets": set(), "guest_ms": [], "imports": [], "ticks": [], "results": set()},
        )
        g["count"] += 1
        if "offset" in f:
            g["offsets"].add(f["offset"])
        ms = _to_float(f.get("guest_ms"))
        if ms is not None:
            g["guest_ms"].append(ms)
        for key in ("imports", "ticks"):
            value = f.get(key)
            if value is not None and value.lstrip("-").isdigit():
                g[key].append(int(value))
        if "result" in f:
            g["results"].add(f["result"])
    for g in groups.values():
        ms = g["guest_ms"]
        g["avg_ms"] = sum(ms) / len(ms) if ms else None
        g["max_ms"] = max(ms) if ms else None
        g["total_ms"] = sum(ms) if ms else None
    return dict(sorted(groups.items()))


def java_summary(events: list[Event]) -> dict[str, int]:
    counts: dict[str, int] = {}
    for e in events:
        if e.category != "JAVA":
            continue
        cls = e.fields().get("class", "?")
        key = f"{cls.rsplit('/', 1)[-1]}.{e.event}" if cls != "?" else e.event
        counts[key] = counts.get(key, 0) + 1
    return dict(sorted(counts.items(), key=lambda kv: (-kv[1], kv[0])))


def extract_name(payload: str) -> str:
    """Returns the 'name' or 'path' field from a RESOURCE/SAVE payload."""
    f: dict[str, str] = {}
    for key, value in KV_RE.findall(payload):
        if len(value) >= 2 and value[0] == '"' and value[-1] == '"':
            value = value[1:-1]
        f[key] = value
    value = f.get("name") or f.get("path") or ""
    return value.replace("\\", "/")


def basename_of(path: str) -> str:
    return path.replace("\\", "/").rstrip("/").rsplit("/", 1)[-1]


def resource_summary(events: list[Event]) -> dict[str, int]:
    counts: dict[str, int] = {}
    for e in events:
        if e.category != "RESOURCE":
            continue
        name = extract_name(e.payload)
        key = f"{e.event}:{basename_of(name) if name else '?'}"
        counts[key] = counts.get(key, 0) + 1
    return dict(sorted(counts.items(), key=lambda kv: (-kv[1], kv[0])))


def save_summary(events: list[Event]) -> dict[str, int]:
    counts: dict[str, int] = {}
    for e in events:
        if e.category != "SAVE":
            continue
        path = extract_name(e.payload)
        key = f"{e.event}:{basename_of(path) if path else '?'}"
        counts[key] = counts.get(key, 0) + 1
    return dict(sorted(counts.items(), key=lambda kv: (-kv[1], kv[0])))


def normalize_guest(text: str) -> str:
    text = re.sub(r"0x[0-9a-fA-F]+", "0x?", text)
    text = re.sub(r"\b\d{4,}\b", "N", text)
    return text.strip()
