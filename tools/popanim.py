"""Read and write PopCap PAM animations (version 6, as PvZ 2 uses them).

parse(data) -> dict, build(dict) -> bytes. build(parse(x)) == x for the files of
13.5.2 it was tried on; compare the two before trusting it with another one.
"""
from __future__ import annotations

import struct

MAGIC = 0xBAF01954


class _In:
    def __init__(self, data: bytes) -> None:
        self.d, self.p = data, 0

    def get(self, fmt: str):
        v = struct.unpack_from("<" + fmt, self.d, self.p)
        self.p += struct.calcsize("<" + fmt)
        return v if len(v) > 1 else v[0]

    def text(self) -> str:
        n = self.get("H")
        self.p += n
        return self.d[self.p - n:self.p].decode("latin-1")

    def count(self) -> int:
        n = self.get("B")
        return self.get("H") if n == 255 else n


def _sprite(r: _In, main: bool = False) -> dict:
    s = {"name": r.text(), "description": r.text(), "rate": r.get("i")}
    n = r.get("H")
    s["work"] = r.get("HH")
    s["frames"] = []
    for _ in range(n):
        flags = r.get("B")
        f: dict = {}
        if flags & 1:
            f["remove"] = []
            for _ in range(r.count()):
                i = r.get("H")
                f["remove"].append(r.get("i") if i == 0x7FF else i)
        if flags & 2:
            f["add"] = []
            for _ in range(r.count()):
                v = r.get("H")
                a = {"id": v & 0x7FF, "sprite": bool(v & 0x8000), "additive": bool(v & 0x4000)}
                if a["id"] == 0x7FF:
                    a["id"] = r.get("i")
                a["resource"] = r.count()
                if v & 0x2000:
                    a["preload"] = r.get("H")
                if v & 0x1000:
                    a["name"] = r.text()
                if v & 0x800:
                    a["scale"] = r.get("i")
                f["add"].append(a)
        if flags & 4:
            f["move"] = []
            for _ in range(r.count()):
                v = r.get("H")
                m: dict = {"id": v & 0x3FF}
                if m["id"] == 0x3FF:
                    m["id"] = r.get("i")
                if v & 0x1000:
                    m["matrix"] = r.get("4i")
                elif v & 0x4000:
                    m["rotate"] = r.get("h")
                m["pos"] = r.get("ii") if v & 0x800 else r.get("hh")
                m["long"] = bool(v & 0x800)
                if v & 0x8000:
                    m["source"] = r.get("4h")
                if v & 0x2000:
                    m["color"] = r.get("4B")
                if v & 0x400:
                    m["frame"] = r.get("H")
                f["move"].append(m)
        if flags & 8:
            f["label"] = r.text()
        if flags & 16:
            f["stop"] = True
        if flags & 32:
            f["commands"] = [(r.text(), r.text()) for _ in range(r.get("B"))]
        s["frames"].append(f)
    return s


def parse(data: bytes) -> dict:
    r = _In(data)
    if r.get("I") != MAGIC or r.get("I") != 6:
        raise ValueError("not a PAM version 6 file")
    a = {"rate": r.get("B"), "rect": r.get("4h"), "images": [], "sprites": []}
    for _ in range(r.get("H")):
        a["images"].append({"name": r.text(), "size": r.get("hh"), "matrix": r.get("4i"), "pos": r.get("hh")})
    for _ in range(r.get("H")):
        a["sprites"].append(_sprite(r))
    a["main"] = _sprite(r) if r.get("B") else None
    a["tail"] = r.d[r.p:]
    return a


def _count(n: int) -> bytes:
    return struct.pack("<B", n) if n < 255 else struct.pack("<BH", 255, n)


def _text(s: str) -> bytes:
    b = s.encode("latin-1")
    return struct.pack("<H", len(b)) + b


def _write(s: dict) -> bytes:
    o = [_text(s["name"]), _text(s["description"]), struct.pack("<iHHH", s["rate"], len(s["frames"]), *s["work"])]
    for f in s["frames"]:
        flags = sum(bit for key, bit in (("remove", 1), ("add", 2), ("move", 4), ("label", 8), ("stop", 16), ("commands", 32)) if f.get(key))
        o.append(struct.pack("<B", flags))
        if f.get("remove"):
            o.append(_count(len(f["remove"])))
            o += [struct.pack("<H", i) if i < 0x7FF else struct.pack("<Hi", 0x7FF, i) for i in f["remove"]]
        if f.get("add"):
            o.append(_count(len(f["add"])))
            for a in f["add"]:
                v = min(a["id"], 0x7FF) | 0x8000 * a["sprite"] | 0x4000 * a["additive"]
                v |= 0x2000 * ("preload" in a) | 0x1000 * ("name" in a) | 0x800 * ("scale" in a)
                o.append(struct.pack("<H", v))
                if a["id"] >= 0x7FF:
                    o.append(struct.pack("<i", a["id"]))
                o.append(_count(a["resource"]))
                if "preload" in a:
                    o.append(struct.pack("<H", a["preload"]))
                if "name" in a:
                    o.append(_text(a["name"]))
                if "scale" in a:
                    o.append(struct.pack("<i", a["scale"]))
        if f.get("move"):
            o.append(_count(len(f["move"])))
            for m in f["move"]:
                far = m.get("long") or not all(-32768 <= c <= 32767 for c in m["pos"])
                v = min(m["id"], 0x3FF) | 0x1000 * ("matrix" in m) | 0x4000 * ("rotate" in m) | 0x800 * bool(far)
                v |= 0x8000 * ("source" in m) | 0x2000 * ("color" in m) | 0x400 * ("frame" in m)
                o.append(struct.pack("<H", v))
                if m["id"] >= 0x3FF:
                    o.append(struct.pack("<i", m["id"]))
                if "matrix" in m:
                    o.append(struct.pack("<4i", *m["matrix"]))
                elif "rotate" in m:
                    o.append(struct.pack("<h", m["rotate"]))
                o.append(struct.pack("<ii" if far else "<hh", *m["pos"]))
                if "source" in m:
                    o.append(struct.pack("<4h", *m["source"]))
                if "color" in m:
                    o.append(struct.pack("<4B", *m["color"]))
                if "frame" in m:
                    o.append(struct.pack("<H", m["frame"]))
        if f.get("label"):
            o.append(_text(f["label"]))
        if f.get("commands"):
            o.append(struct.pack("<B", len(f["commands"])))
            o += [_text(a) + _text(b) for a, b in f["commands"]]
    return b"".join(o)


def build(a: dict) -> bytes:
    o = [struct.pack("<IIB4hH", MAGIC, 6, a["rate"], *a["rect"], len(a["images"]))]
    for i in a["images"]:
        o.append(_text(i["name"]) + struct.pack("<hh4ihh", *i["size"], *i["matrix"], *i["pos"]))
    o.append(struct.pack("<H", len(a["sprites"])))
    o += [_write(s) for s in a["sprites"]]
    o.append(b"\1" + _write(a["main"]) if a["main"] else b"\0")
    return b"".join(o) + a.get("tail", b"")
