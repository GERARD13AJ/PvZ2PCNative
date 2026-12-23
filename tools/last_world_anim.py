"""Animations of the first game (.reanim) rebuilt as PvZ 2 animations (PAM 6).

A reanim is a list of tracks; every frame of a track places one picture. A PAM is
a timeline of named sprites. So each track becomes a sprite and each range of
frames a label. Both games name the same body parts, and PvZ 2 hides or drops
them by name, so a track only needs the name PvZ 2 uses.
"""
from __future__ import annotations

import math
import re
import struct

from PIL import Image

K = 1.22          # first game pixels -> PAM units: a lawn square is 80x100 there, 100x119 here
UNIT = 65536


class Reanim:
    def __init__(self, pak, name: str) -> None:
        text = pak.data(f"reanim/{name}.reanim").decode("latin-1")
        self.name, self.pak = name, pak
        self.fps = float(re.search(r"<fps>(.*?)</fps>", text)[1])
        self.tracks: list[tuple[str, list[dict]]] = []
        for block in re.findall(r"<track>(.*?)</track>", text, re.S):
            now = {"x": 0.0, "y": 0.0, "kx": 0.0, "ky": 0.0, "sx": 1.0, "sy": 1.0, "f": 0.0, "a": 1.0, "i": ""}
            frames = []
            for part in re.findall(r"<t>(.*?)</t>", block, re.S):
                for key, value in re.findall(r"<(\w+)>(.*?)</\1>", part, re.S):
                    now[key] = value if key in ("i", "text", "font") else float(value)
                frames.append(dict(now))
            self.tracks.append((re.search(r"<name>(.*?)</name>", block)[1], frames))
        self.by_name = dict(self.tracks)

    def span(self, track: str) -> tuple[int, int]:
        on = [i for i, f in enumerate(self.by_name[track]) if f["f"] >= 0]
        return on[0], on[-1]

    def at(self, track: str, t: float) -> dict | None:
        """The track at a fractional frame, or None while it is hidden."""
        return self._at(self.by_name[track], t)

    def at_index(self, n: int, t: float) -> dict | None:
        """The same by the track's number: the pool cleaner has two with one name."""
        return self._at(self.tracks[n][1], t)

    @staticmethod
    def _at(frames: list[dict], t: float) -> dict | None:
        i = min(int(t), len(frames) - 1)
        a = frames[i]
        if a["f"] < 0:
            return None
        b, q = frames[min(i + 1, len(frames) - 1)], t - i
        if q <= 0 or b["f"] < 0 or b["i"] != a["i"]:
            return a
        out = dict(a)
        for key in ("x", "y", "kx", "ky", "sx", "sy", "a"):
            d = b[key] - a[key]
            if key in ("kx", "ky"):
                d = (d + 180) % 360 - 180
            out[key] = a[key] + d * q
        return out


def matrix(f: dict) -> tuple[float, float, float, float, float, float]:
    """(m00, m01, m10, m11, x, y) of a reanim frame."""
    kx, ky = math.radians(f["kx"]), math.radians(f["ky"])
    return math.cos(kx) * f["sx"], -math.sin(ky) * f["sy"], math.sin(kx) * f["sx"], math.cos(ky) * f["sy"], f["x"], f["y"]


def mul(p, q):
    """p after q."""
    a, b, c, d, x, y = p
    e, f, g, h, u, v = q
    return a * e + b * g, a * f + b * h, c * e + d * g, c * f + d * h, a * u + b * v + x, c * u + d * v + y


def inverse(p):
    a, b, c, d, x, y = p
    det = a * d - b * c or 1e-6
    i, j, k, l = d / det, -b / det, -c / det, a / det
    return i, j, k, l, -(i * x + j * y), -(k * x + l * y)


def picture_file(pak, image: str) -> str:
    """IMAGE_REANIM_ZOMBIE_HEAD -> reanim/zombie_head.png"""
    base = image.lower().replace("image_reanim_", "reanim/")
    for name in (base + ".png", base + ".jpg", base.replace("reanim/", "images/") + ".png"):
        if name in pak.index:
            return name
    raise KeyError(image)


class Anim:
    """A PAM under construction. Pictures are first game files, sprites are PvZ 2 names."""

    def __init__(self, pak, prefix: str, scale: float = K) -> None:
        self.pak, self.prefix, self.scale = pak, prefix, scale
        self.pictures: list[tuple[str, Image.Image]] = []   # (key, picture)
        self.sprites: list[dict] = []
        self.frames: list[dict] = []
        self.live: dict[int, tuple] = {}

    def picture(self, key: str, made: Image.Image | None = None) -> int:
        for i, (k, _) in enumerate(self.pictures):
            if k == key:
                return i
        self.pictures.append((key, made if made is not None else self.pak.image(picture_file(self.pak, key))))
        return len(self.pictures) - 1

    def sprite(self, name: str, parts: list[tuple[str, int, tuple]]) -> int:
        """parts: ('picture' | 'sprite', index, matrix in first game pixels)."""
        for i, s in enumerate(self.sprites):
            if s["name"] == name:
                return i
        add = [{"id": n, "sprite": kind == "sprite", "additive": False, "resource": index} for n, (kind, index, _) in enumerate(parts)]
        move = [self._move(n, m) for n, (_, _, m) in enumerate(parts)]
        self.sprites.append({"name": name, "description": "", "rate": 30 * UNIT, "work": (0, 0), "frames": [{"add": add, "move": move}]})
        return len(self.sprites) - 1

    def _move(self, i: int, m: tuple, alpha: float = 1.0) -> dict:
        out = {"id": i, "matrix": tuple(round(v * UNIT) for v in m[:4]),
               "pos": (round(m[4] * self.scale * 20), round(m[5] * self.scale * 20)), "long": True}
        if alpha < 0.999:
            out["color"] = (255, 255, 255, max(0, round(alpha * 255)))
        return out

    def label(self, name: str, frames: list[list[tuple]], commands: dict[int, list[tuple[str, str]]] | None = None) -> None:
        """frames: for each frame [(depth, sprite, matrix, alpha)]; depth orders and identifies the layer."""
        for n, layers in enumerate(frames):
            out: dict = {"label": name} if n == 0 else {}
            now = {depth: (sprite, m, alpha) for depth, sprite, m, alpha in layers}
            gone = [d for d, (sprite, _) in self.live.items() if n == 0 or d not in now or now[d][0] != sprite]
            if gone:
                out["remove"] = sorted(gone)
                for d in gone:
                    del self.live[d]
            fresh = sorted(d for d in now if d not in self.live)
            if fresh:
                out["add"] = [{"id": d, "sprite": True, "additive": False, "resource": now[d][0]} for d in fresh]
            move = []
            for d in sorted(now):
                step = self._move(d, now[d][1], now[d][2])
                old = self.live.get(d)
                if old is None or old[1] != step:
                    if old is not None and "color" in old[1] and "color" not in step:
                        step["color"] = (255, 255, 255, 255)
                    move.append(step)
                self.live[d] = (now[d][0], step)
            if move:
                out["move"] = move
            if commands and n in commands:
                out["commands"] = commands[n]
            if n == len(frames) - 1 and n:
                out["stop"] = True      # without it the game plays on into the next label
            self.frames.append(out)

    def pam(self, ids: list[str]) -> dict:
        """The animation; `ids` are the picture resources of the group it goes into."""
        if len(self.pictures) > len(ids):
            raise ValueError(f"{self.prefix}: {len(self.pictures)} pictures for {len(ids)} places")
        images = []
        for (key, p), rid in zip(self.pictures, ids):
            w, h = max(1, round(p.width * self.scale)), max(1, round(p.height * self.scale))
            images.append({"name": f"{rid.lower()}|{rid}", "size": (w, h), "pos": (0, 0),
                           "matrix": (round(p.width * self.scale / w * 20 * UNIT), 0, 0, round(p.height * self.scale / h * 20 * UNIT))})
        n = len(self.frames)
        return {"rate": 30, "rect": (0, 0, 7800, 7800), "images": images, "sprites": self.sprites, "tail": b"",
                "main": {"name": "", "description": "", "rate": 30 * UNIT, "work": (0, n - 1), "frames": self.frames}}


def steps(first: float, last: float, fps: float, speed: float = 1.0, count: int | None = None) -> list[float]:
    """Frame numbers of a reanim range as 30 frames a second see them."""
    if count is None:
        count = max(1, round((last - first) * 30 / fps / speed))
    return [first + (last - first) * i / max(1, count - (0 if count == 1 else 1)) for i in range(count)]


def pack(sizes: list[tuple[int, int]], width: int) -> tuple[list[tuple[int, int]], int]:
    """Shelf packing with a one pixel gap; returns places and the height used."""
    order = sorted(range(len(sizes)), key=lambda i: -sizes[i][1])
    places: list[tuple[int, int]] = [(0, 0)] * len(sizes)
    x, y, shelf = 1, 1, 0
    for i in order:
        w, h = sizes[i]
        if x + w + 1 > width:
            x, y, shelf = 1, y + shelf + 1, 0
        if w + 2 > width:
            raise ValueError("picture wider than the atlas")
        places[i] = (x, y)
        x, shelf = x + w + 1, max(shelf, h)
    return places, y + shelf + 1


def atlas(anims: list["Anim"], q: int, width: int, bleed) -> tuple[Image.Image, list[list[tuple[int, int, int, int]]]]:
    """One atlas for all `anims` at 768 or 1536; cells as (x, y, w, h) per animation."""
    s = q / 1200
    cells, pictures = [], []
    for a in anims:
        for _, p in a.pictures:
            size = max(1, round(p.width * a.scale * s)), max(1, round(p.height * a.scale * s))
            cells.append(size)
            pictures.append(bleed(p).resize(size, Image.LANCZOS if size[0] < p.width else Image.BICUBIC))
    places, used = pack(cells, width)
    height = 64
    while height < used:
        height *= 2
    sheet = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    for p, at in zip(pictures, places):
        sheet.paste(p, at)
    out, n = [], 0
    for a in anims:
        out.append([(*places[n + i], *cells[n + i]) for i in range(len(a.pictures))])
        n += len(a.pictures)
    return sheet, out


def still(a: Anim, zoom: float = 1.0, label: str = "idle") -> Image.Image:
    """The first frame of a label (every layer starts anew there) as a picture, cut to its content."""
    size = round(390 * zoom)
    out = Image.new("RGBA", (size, size), (0, 0, 0, 0))

    def place(m: dict, outer: tuple) -> tuple:
        return mul(outer, (*[v / UNIT for v in m["matrix"]], m["pos"][0] / 20, m["pos"][1] / 20))

    def paint(frame: dict, outer: tuple) -> None:
        move = {m["id"]: m for m in frame["move"]}
        for x in sorted(frame["add"], key=lambda x: x["id"]):
            m = place(move[x["id"]], outer)
            if x["sprite"]:
                paint(a.sprites[x["resource"]]["frames"][0], m)
                continue
            p = a.pictures[x["resource"]][1].convert("RGBA")
            i = inverse(mul(m, (a.scale, 0, 0, a.scale, 0, 0)))
            layer = p.transform(out.size, Image.AFFINE, (i[0], i[1], i[4], i[2], i[3], i[5]), Image.BICUBIC)
            alpha = move[x["id"]].get("color", (0, 0, 0, 255))[3]
            if alpha < 255:
                layer.putalpha(layer.getchannel("A").point(lambda v: v * alpha // 255))
            out.alpha_composite(layer)

    paint(next((f for f in a.frames if f.get("label", "").startswith(label)), a.frames[0]), (zoom, 0, 0, zoom, 0, 0))
    return out.crop(out.getbbox())
