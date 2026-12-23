"""Read and write PvZ 2's binary resource manifest (RESOURCES.NEWTON)."""
from __future__ import annotations

import struct

KEYS = ("slot", "width", "height", "x", "y", "ax", "ay", "aw", "ah", "cols", "rows")
NONE = 0x7FFFFFFF


def parse(d: bytes) -> dict:
    p = 0

    def text() -> str:
        nonlocal p
        n = struct.unpack_from("<I", d, p)[0]
        p += 4 + n
        return d[p - n:p].decode("latin-1")

    slots, count = struct.unpack_from("<2I", d, p)
    p += 8
    groups = []
    for _ in range(count):
        kind, res, subs, resources, version, parented = struct.unpack_from("<B3I2B", d, p)
        p += 15
        g = {"type": kind, "res": res, "version": version, "id": text()}
        if parented:
            g["parent"] = text()
        g["subgroups"] = []
        for _ in range(subs):
            r = struct.unpack_from("<I", d, p)[0]
            p += 4
            g["subgroups"].append((r, text()))
        g["resources"] = []
        for _ in range(resources):
            v = struct.unpack_from("<B11i4B", d, p)
            p += 49
            r = {"type": v[0], **dict(zip(KEYS, v[1:12])), "flags": v[12:15]}
            r["id"], r["path"] = text(), text()
            if v[15]:
                r["parent"] = text()
            g["resources"].append(r)
        groups.append(g)
    if p != len(d):
        raise ValueError(f"manifest: {len(d) - p} bytes left over")
    return {"slots": slots, "groups": groups}


def build(m: dict) -> bytes:
    def text(s: str) -> bytes:
        b = s.encode("latin-1")
        return struct.pack("<I", len(b)) + b

    o = [struct.pack("<2I", m["slots"], len(m["groups"]))]
    for g in m["groups"]:
        o.append(struct.pack("<B3I2B", g["type"], g["res"], len(g["subgroups"]), len(g["resources"]), g["version"], "parent" in g) + text(g["id"]))
        if "parent" in g:
            o.append(text(g["parent"]))
        o += [struct.pack("<I", r) + text(s) for r, s in g["subgroups"]]
        for r in g["resources"]:
            o.append(struct.pack("<B11i4B", r["type"], *(r[k] for k in KEYS), *r["flags"], "parent" in r) + text(r["id"]) + text(r["path"]))
            if "parent" in r:
                o.append(text(r["parent"]))
    return b"".join(o)
