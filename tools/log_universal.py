"""Universal log schema helpers (part 1)."""
from __future__ import annotations

import json
from dataclasses import dataclass, field, asdict
from pathlib import Path
from typing import Any

SCHEMA_VERSION = 1


@dataclass
class UniversalEvent:
    schema_version: int = SCHEMA_VERSION
    event_id: str = ""
    ts_utc: str = ""
    mono_s: float = 0.0
    seq: int | None = None
    session_id: str | None = None
    thread_id: int | None = None
    frame: int | None = None
    category: str = ""
    event: str = ""
    severity: str = "info"
    game_version: str | None = None
    adapter_id: str | None = None
    compatibility: str | None = None
    parent_event_id: str | None = None
    origin_event_id: str | None = None
    scene: str | None = None
    level: str | None = None
    entity_id: str | None = None
    emitter_id: str | None = None
    particle_id: str | None = None
    particle_type: str | None = None
    details: str = ""
    fields: dict[str, Any] = field(default_factory=dict)
    unknown: dict[str, Any] = field(default_factory=dict)

    def to_dict(self) -> dict[str, Any]:
        return asdict(self)

    @classmethod
    def from_dict(cls, data: dict[str, Any]) -> "UniversalEvent":
        known = {f.name for f in cls.__dataclass_fields__.values()}
        kwargs = {k: v for k, v in data.items() if k in known}
        unknown = {k: v for k, v in data.items() if k not in known}
        obj = cls(**kwargs)
        obj.unknown.update(unknown)
        return obj


# ---------------------------------------------------------------------------
# Severity inference
# ---------------------------------------------------------------------------

_SEVERITY_BY_CATEGORY = {
    "CRASH": "fatal",
    "ERROR": "error",
    "VERIFY": "info",
}


def infer_severity(category: str, event: str, fields: dict[str, Any]) -> str:
    c = (category or "").upper()
    e = (event or "").lower()
    if c in _SEVERITY_BY_CATEGORY:
        return _SEVERITY_BY_CATEGORY[c]
    if "error" in e or "fail" in e:
        return "error"
    if "warn" in e:
        return "warning"
    if c in {"SESSION", "GAME", "INPUT", "SAVE", "WORLDKEYS", "PROGRESS", "SCREEN", "STORE", "MOD", "PERF"}:
        return "info"
    return "debug"


# ---------------------------------------------------------------------------
# Parsing existing text format
# ---------------------------------------------------------------------------

import sys as _sys
_sys.path.insert(0, str(Path(__file__).resolve().parent))
import log_format as _lf  # noqa: E402

_COMPAT_STATES = (
    "compatible_verified",
    "compatible_partial",
    "unknown_version",
    "generic_only",
    "adapter_pending",
    "incompatible_format",
)


def _fields_to_dict(ev: _lf.Event) -> dict[str, Any]:
    out = ev.fields()
    # normalise numeric-ish
    return out


def from_text_log(path: str | Path) -> tuple[list[UniversalEvent], dict[str, Any]]:
    log = _lf.load(path)
    events: list[UniversalEvent] = []
    for e in log.events:
        fields = _fields_to_dict(e)
        ent = UniversalEvent(
            ts_utc=e.ts,
            mono_s=e.elapsed_s,
            seq=e.seq,
            thread_id=e.tid,
            frame=e.frame,
            category=e.category,
            event=e.event,
            details=e.details,
            game_version=log.identity.get("version"),
            fields=fields,
        )
        ent.event_id = f"seq:{e.seq}" if e.seq is not None else f"idx:{e.index}"
        ent.severity = infer_severity(e.category, e.event, fields)
        # particle-ish extraction
        ent.emitter_id = fields.get("emitter") or fields.get("emitter_id")
        ent.particle_id = fields.get("particle") or fields.get("particle_id")
        ent.particle_type = fields.get("ptype") or fields.get("particle_type") or fields.get("type")
        ent.entity_id = fields.get("entity") or fields.get("entity_id")
        ent.scene = fields.get("scene")
        ent.level = fields.get("level")
        events.append(ent)
    meta = {
        "session": dict(log.session),
        "identity": dict(log.identity),
        "end": dict(log.end),
        "unparsed": log.unparsed,
        "bytes": log.bytes,
        "event_count": len(log.events),
    }
    return events, meta


# ---------------------------------------------------------------------------
# JSON Lines
# ---------------------------------------------------------------------------

def to_jsonl(events: list[UniversalEvent], path: str | Path) -> None:
    p = Path(path)
    with p.open("w", encoding="utf-8") as f:
        for ev in events:
            f.write(json.dumps(ev.to_dict(), ensure_ascii=False) + "\n")


def from_jsonl(path: str | Path) -> list[UniversalEvent]:
    out: list[UniversalEvent] = []
    p = Path(path)
    with p.open("r", encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            try:
                obj = json.loads(line)
            except json.JSONDecodeError:
                continue
            out.append(UniversalEvent.from_dict(obj))
    return out


# ---------------------------------------------------------------------------
# Version detection and adapters
# ---------------------------------------------------------------------------

KNOWN_VERSIONS: dict[str, dict[str, Any]] = {
    "13.5.2-row-arm32": {
        "state": "compatible_verified",
        "family": "13.5.x",
        "capabilities": ["session", "native", "java", "save", "resource", "store", "input", "perf", "verify"],
    },
    "8.8.1-row-arm32": {
        "state": "compatible_verified",
        "family": "8.8.x",
        "capabilities": ["session", "native", "java", "save", "resource", "store", "input", "perf", "verify"],
    },
}


def fingerprint_log(meta: dict[str, Any]) -> str:
    ident = meta.get("identity", {}) or {}
    parts = [
        ident.get("engine", ""),
        ident.get("exe", ""),
        ident.get("version", ""),
        ident.get("so", ""),
        str(meta.get("session", {}).get("format", "")),
    ]
    return "|".join(parts)


def detect_version(meta: dict[str, Any]) -> dict[str, Any]:
    ident = meta.get("identity", {}) or {}
    declared = ident.get("version")
    info = KNOWN_VERSIONS.get(declared) if declared else None
    if info is not None:
        state = info["state"]
        adapter = declared
    elif declared:
        state = "unknown_version"
        adapter = None
    else:
        state = "generic_only"
        adapter = None
    return {
        "declared_version": declared,
        "engine": ident.get("engine"),
        "exe": ident.get("exe"),
        "so": ident.get("so"),
        "format": meta.get("session", {}).get("format"),
        "fingerprint": fingerprint_log(meta),
        "state": state,
        "adapter": adapter,
        "capabilities": (info or {}).get("capabilities", ["session", "input", "save", "resource"]),
        "unverified_categories": [] if info else ["native", "java", "particles", "physics"],
    }


class Adapter:
    def __init__(self, adapter_id: str, version_match: str, capabilities: list[str] | None = None):
        self.adapter_id = adapter_id
        self.version_match = version_match
        self.capabilities = capabilities or []

    def matches(self, declared_version: str | None) -> bool:
        return declared_version is not None and declared_version == self.version_match

    def describe(self) -> dict[str, Any]:
        return {"adapter_id": self.adapter_id, "version_match": self.version_match, "capabilities": self.capabilities}


class GenericAdapter(Adapter):
    def __init__(self):
        super().__init__("generic", "*", ["session", "input", "save", "resource", "perf"])

    def matches(self, declared_version: str | None) -> bool:
        return True


_ADAPTERS: list[Adapter] = [GenericAdapter()]
for v, info in KNOWN_VERSIONS.items():
    _ADAPTERS.insert(0, Adapter(v, v, info.get("capabilities", [])))


def select_adapter(declared_version: str | None) -> Adapter:
    for a in _ADAPTERS:
        if not isinstance(a, GenericAdapter) and a.matches(declared_version):
            return a
    return _ADAPTERS[-1]  # generic


def compatibility_state(meta: dict[str, Any]) -> str:
    return detect_version(meta)["state"]


# ---------------------------------------------------------------------------
# Particle forensics
# ---------------------------------------------------------------------------

def particle_chains(events: list[UniversalEvent]) -> dict[str, list[UniversalEvent]]:
    groups: dict[str, list[UniversalEvent]] = {}
    for ev in events:
        key = ev.particle_id or ev.emitter_id or ev.entity_id
        if key is None:
            continue
        # only events that look particle-related
        if "particle" not in (ev.category.lower() + ev.event.lower() + ev.details.lower()):
            if ev.particle_id is None and ev.emitter_id is None:
                continue
        groups.setdefault(str(key), []).append(ev)
    return groups


def particle_stats(events: list[UniversalEvent]) -> dict[str, Any]:
    by_emitter: dict[str, int] = {}
    by_type: dict[str, int] = {}
    created = 0
    destroyed = 0
    for ev in events:
        if ev.particle_id is None and ev.emitter_id is None:
            continue
        if "create" in ev.event.lower() or "spawn" in ev.event.lower():
            created += 1
        if "destroy" in ev.event.lower() or "end" in ev.event.lower():
            destroyed += 1
        if ev.emitter_id is not None:
            by_emitter[str(ev.emitter_id)] = by_emitter.get(str(ev.emitter_id), 0) + 1
        if ev.particle_type is not None:
            by_type[str(ev.particle_type)] = by_type.get(str(ev.particle_type), 0) + 1
    return {
        "created": created,
        "destroyed": destroyed,
        "by_emitter": dict(sorted(by_emitter.items())),
        "by_type": dict(sorted(by_type.items())),
    }


# ---------------------------------------------------------------------------
# Anomaly detection
# ---------------------------------------------------------------------------

def detect_anomalies(events: list[UniversalEvent], meta: dict[str, Any]) -> list[dict[str, Any]]:
    out: list[dict[str, Any]] = []
    # repeated identical events
    sig_counts: dict[str, int] = {}
    for ev in events:
        sig = f"{ev.category}|{ev.event}|{ev.details}"
        sig_counts[sig] = sig_counts.get(sig, 0) + 1
    for sig, n in sig_counts.items():
        if n >= 50:
            out.append({"kind": "repeated_event", "severity": "warning", "detail": sig, "count": n})
    # slow operations
    for ev in events:
        ms = ev.fields.get("guest_ms")
        try:
            if ms is not None and float(ms) > 50.0:
                out.append({"kind": "slow_operation", "severity": "warning", "detail": ev.event, "value_ms": float(ms), "seq": ev.seq})
        except (TypeError, ValueError):
            pass
    # crash/error events
    for ev in events:
        if ev.severity in {"fatal", "error"}:
            out.append({"kind": "error_event", "severity": ev.severity, "detail": ev.event, "seq": ev.seq})
    # resources missing
    for ev in events:
        if "miss" in ev.event.lower() or "not found" in ev.details.lower():
            out.append({"kind": "missing_resource", "severity": "warning", "detail": ev.details, "seq": ev.seq})
    return out


# ---------------------------------------------------------------------------
# Validation
# ---------------------------------------------------------------------------

MAX_ENTRY_BYTES = 8192
MAX_FILE_BYTES = 256 * 1024 * 1024


def validate_log_file(path: str | Path) -> dict[str, Any]:
    p = Path(path)
    if not p.exists():
        return {"ok": False, "reason": "missing"}
    size = p.stat().st_size
    if size > MAX_FILE_BYTES:
        return {"ok": False, "reason": "too_large", "size": size}
    try:
        data = p.read_bytes()
    except OSError as exc:
        return {"ok": False, "reason": str(exc)}
    # check for NUL bytes / binary
    if b"\x00" in data:
        return {"ok": False, "reason": "binary_content"}
    long_lines = [i for i, line in enumerate(data.splitlines()) if len(line) > MAX_ENTRY_BYTES]
    return {"ok": True, "size": size, "lines": data.count(b"\n"), "long_lines": long_lines}


# ---------------------------------------------------------------------------
# High-level helpers
# ---------------------------------------------------------------------------

def load_universal(path: str | Path) -> dict[str, Any]:
    p = Path(path)
    # JSONL?
    events: list[UniversalEvent]
    meta: dict[str, Any]
    # try jsonl first
    try:
        with p.open("r", encoding="utf-8") as f:
            first = f.readline().strip()
        if first.startswith("{"):
            events = from_jsonl(p)
            meta = {"session": {}, "identity": {}, "end": {}, "unparsed": 0, "bytes": p.stat().st_size, "event_count": len(events)}
            # derive identity/session metadata from JSONL events when present
            ident = meta["identity"]
            for ev in events:
                flds = ev.fields or {}
                if ev.event == "session_open" and isinstance(flds, dict):
                    for k in ("engine", "exe", "version", "so", "format", "mode"):
                        if k in flds and flds.get(k) not in (None, ""):
                            if k == "format":
                                meta.setdefault("session", {})["format"] = flds.get(k)
                            else:
                                ident.setdefault(k, flds.get(k))
                if ev.event == "identity" and isinstance(flds, dict):
                    for k in ("engine", "exe", "version", "so"):
                        if flds.get(k) not in (None, ""):
                            ident.setdefault(k, flds.get(k))
            if ident.get("version"):
                meta["identity"] = ident
        else:
            events, meta = from_text_log(p)
    except Exception:  # noqa: BLE001
        events, meta = from_text_log(p)
    ver = detect_version(meta)
    adapter = select_adapter(ver.get("declared_version"))
    for ev in events:
        ev.game_version = ver.get("declared_version")
        ev.adapter_id = adapter.adapter_id
        ev.compatibility = ver["state"]
    return {
        "events": events,
        "meta": meta,
        "version": ver,
        "adapter": adapter.describe(),
        "anomalies": detect_anomalies(events, meta),
        "particle_stats": particle_stats(events),
        "particle_chains": {k: [e.event_id for e in v] for k, v in particle_chains(events).items()},
    }
