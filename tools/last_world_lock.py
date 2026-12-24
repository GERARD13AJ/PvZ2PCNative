"""LOS ORÍGENES put away: the island in chains, the game's own golden padlock and how many World Keys there are.

closed(obb, spots, islands, folder) -> lines for textures/patches.txt

The user (2026-12-24): chained as "forbidden", in PvZ 2's drawing style, no words about what is inside, and a
counter with the World Key's picture. The padlock, the key and the letters are read from the user's own .obb; the
chains and the sign are drawn here. The engine paints the sign's line for the language and the number of keys
held (extra_world.cpp), so each has a picture of its own.
"""
from __future__ import annotations

import io
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter, ImageFont

NEEDED, IN_THE_GAME = 11, 10
REQUIRES = {"es": "REQUIERE", "en": "REQUIRES", "de": "BENÖTIGT", "fr": "REQUIERT", "it": "RICHIEDE", "pt": "REQUER"}
# The game's atlases for 1536 lines: rectangles of the padlock's pieces and of the World Key.
LOCK = ("UI_Universe_Lock_1536", {"body": (560, 276, 263, 241), "shackle": (1, 560, 211, 155), "hole": (440, 560, 99, 138)})
KEY = ("UI_World_Preview_Common_1536", (1, 1, 120, 150))
FONT = ("LoadingFonts", 204800, 69032)
# In an island picture of 689 x 1223. The game writes the world's name from 684 down.
SIGN = (34, 536, 655, 668)
FIELD = (SIGN[0] + 20, SIGN[1] + 20, SIGN[2] - 20, SIGN[3] - 20)    # what changes with the language and the keys
CHAINS = [((180, 1120), (520, 1060), 14), ((40, 1010), (560, 930), 26), ((90, 880), (640, 985), 30), ((-30, 790), (720, 770), 60),
          ((-30, 640), (720, 860), 40), ((-30, 860), (720, 640), 40), ((-30, 660), (720, 665), 44), ((-30, 505), (720, 470), 70),
          ((-30, 300), (720, 610), 34), ((-30, 590), (720, 300), 34), ((-30, 385), (720, 400), 46)]
HELD = [((4, 452), (338, 262), 24), ((685, 440), (352, 262), 24)]      # these two hang from the padlock, over the sky too
TABLE = np.array([[2, 8], [5, 17], [9, 29], [13, 42], [18, 60], [24, 80], [33, 106], [47, 183]])


def etc1a8(data: bytes, w: int, h: int) -> Image.Image:
    """The game's compressed pictures: ETC1 blocks, then a byte of alpha for each pixel."""
    b = np.frombuffer(data[:w * h // 2], np.uint8).reshape(-1, 8).astype(np.int64)
    alpha = np.frombuffer(data[w * h // 2:], np.uint8).reshape(h, w)
    five = lambda v: (v << 3) | (v >> 2)
    each = np.arange(len(b))
    step = b[:, :3] & 7
    second = ((b[:, :3] >> 3) + np.where(step > 3, step - 8, step)) & 31
    differs, flipped = (b[:, 3] & 2) != 0, (b[:, 3] & 1) != 0
    bases = np.stack([np.where(differs[:, None], five(b[:, :3] >> 3), (b[:, :3] >> 4) * 17),
                      np.where(differs[:, None], five(second), (b[:, :3] & 15) * 17)])
    tables = np.stack([b[:, 3] >> 5, (b[:, 3] >> 2) & 7])
    bits = (b[:, 4] << 24) | (b[:, 5] << 16) | (b[:, 6] << 8) | b[:, 7]
    out = np.zeros((len(b), 4, 4, 3), np.int64)
    for x in range(4):
        for y in range(4):
            half = np.where(flipped, y > 1, x > 1).astype(int)
            by = TABLE[tables[half, each], (bits >> (x * 4 + y)) & 1]
            out[:, y, x] = bases[half, each] + np.where((bits >> (x * 4 + y + 16)) & 1, -by, by)[:, None]
    rgb = out.clip(0, 255).astype(np.uint8).reshape(h // 4, w // 4, 4, 4, 3).transpose(0, 2, 1, 3, 4).reshape(h, w, 3)
    return Image.fromarray(np.dstack([rgb, alpha]), "RGBA")


def atlas(obb, group: str) -> Image.Image:
    fmt, w, h, data = obb.atlas(group)
    if fmt != 147:
        raise ValueError(f"{group}: unexpected format {fmt}")
    return etc1a8(data, w, h)


def link(front: bool, k: int) -> Image.Image:
    """One link lying along x, k times bigger: seen from the front, a ring; from the side, a bar."""
    length, high, thick = (92, 58, 17) if front else (64, 21, 0)
    W, H = (length + 8) * k, (high + 8) * k
    box = lambda inset: (4 * k + inset * k, 4 * k + inset * k, W - 4 * k - inset * k - 1, H - 4 * k - inset * k - 1)

    def shape(inset: float, hole: float | None) -> Image.Image:
        m = Image.new("L", (W, H), 0)
        d = ImageDraw.Draw(m)
        d.rounded_rectangle(box(inset), radius=(high / 2 - inset) * k, fill=255)
        if hole is not None:
            d.rounded_rectangle(box(hole), radius=max(1, (high / 2 - hole) * k), fill=0)
        return m

    edge = shape(0, thick if front else None)
    metal = shape(4, thick - 4 if front else None)
    # Flat tones with hard limits, as PvZ 2 paints metal: light above, dark below.
    tone = Image.new("RGB", (W, H), (138, 150, 172))
    d = ImageDraw.Draw(tone)
    d.rectangle((0, H * 0.60, W, H), fill=(92, 102, 126))
    d.rectangle((0, 0, W, H * (0.24 if front else 0.38)), fill=(196, 207, 222))
    out = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    out.paste((30, 27, 40, 255), mask=edge)
    out.paste(tone, mask=metal)
    d = ImageDraw.Draw(out)
    y = (4 + (8.5 if front else 7.5)) * k
    d.line((W * 0.30, y, W * 0.56, y), fill=(247, 251, 255, 255), width=int(3.2 * k))
    d.line((W * 0.62, y, W * 0.67, y), fill=(247, 251, 255, 255), width=int(3.2 * k))
    return out


def chain(size: tuple[int, int], a, b, sag: float, k: int) -> Image.Image:
    layer = Image.new("RGBA", size, (0, 0, 0, 0))
    at = lambda t: ((a[0] + (b[0] - a[0]) * t) * k, (a[1] + (b[1] - a[1]) * t + 4 * sag * t * (1 - t)) * k)
    points = [at(i / 400) for i in range(401)]
    run = np.cumsum([0] + [math.dist(p, q) for p, q in zip(points, points[1:])])
    stamps = {f: link(f, k) for f in (True, False)}
    step = 57 * k
    places = []
    for n in range(int(run[-1] / step) + 1):
        i = min(int(np.searchsorted(run, n * step)), 399)
        (x0, y0), (x1, y1) = points[max(0, i - 3)], points[min(400, i + 3)]
        places.append((n % 2 == 0, points[i], -math.degrees(math.atan2(y1 - y0, x1 - x0))))
    for front in (True, False):                       # the bars go through the rings
        for f, (x, y), angle in places:
            if f == front:
                s = stamps[f].rotate(angle, Image.BICUBIC, expand=True)
                layer.alpha_composite(s, (max(0, int(x - s.width / 2)), max(0, int(y - s.height / 2)))) if x > s.width / 2 and y > s.height / 2 \
                    else layer.alpha_composite(s, (0, max(0, int(y - s.height / 2))), (min(s.width - 1, int(s.width / 2 - x)), 0))
    return layer


def over(under: Image.Image, top: Image.Image, reach: float, dark: int) -> None:
    """`top` on `under`, with its shadow on what is there."""
    shadow = ImageChops.offset(top.getchannel("A"), int(reach * 0.4), int(reach)).filter(ImageFilter.GaussianBlur(reach * 0.7))
    shadow = ImageChops.multiply(shadow, under.getchannel("A")).point(lambda v: v * dark // 255)
    ink = Image.new("RGBA", under.size, (8, 4, 18, 0))
    ink.putalpha(shadow)
    under.alpha_composite(ink)
    under.alpha_composite(top)


def padlock(obb) -> Image.Image:
    whole = atlas(obb, LOCK[0])
    piece = {n: whole.crop((x, y, x + w, y + h)) for n, (x, y, w, h) in LOCK[1].items()}
    out = Image.new("RGBA", (263, 346), (0, 0, 0, 0))
    out.alpha_composite(piece["shackle"], (26, 0))
    out.alpha_composite(piece["body"], (0, 105))
    out.alpha_composite(piece["hole"], (82, 172))
    return out


def sign(k: int) -> Image.Image:
    """A dark plank between two steel plates. Nothing on it: the line is painted apart."""
    w, h = (SIGN[2] - SIGN[0]) * k, (SIGN[3] - SIGN[1]) * k
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(out)
    d.rounded_rectangle((0, 0, w - 1, h - 1), 26 * k, fill=(30, 20, 16, 255))
    d.rounded_rectangle((6 * k, 6 * k, w - 6 * k, h - 6 * k), 21 * k, fill=(205, 138, 34, 255))
    d.rounded_rectangle((6 * k, 6 * k, w - 6 * k, h * 0.45), 21 * k, fill=(247, 200, 74, 255))
    d.rounded_rectangle((15 * k, 15 * k, w - 15 * k, h - 15 * k), 14 * k, fill=(30, 20, 16, 255))
    d.rectangle(((FIELD[0] - SIGN[0]) * k, (FIELD[1] - SIGN[1]) * k, (FIELD[2] - SIGN[0]) * k - 1, (FIELD[3] - SIGN[1]) * k - 1), fill=(74, 45, 30, 255))
    return out


def field(k: int) -> Image.Image:
    w, h = (FIELD[2] - FIELD[0]) * k, (FIELD[3] - FIELD[1]) * k
    out = Image.new("RGB", (w, h), (74, 45, 30))
    d = ImageDraw.Draw(out)
    d.rectangle((0, 0, w, h * 0.12), fill=(96, 60, 39))
    for i, y in enumerate((0.36, 0.67)):
        d.line((0, h * y, w, h * (y + (0.03, -0.03)[i])), fill=(58, 34, 23), width=2 * k)
    return out.convert("RGBA")


def letters(d: ImageDraw.ImageDraw, at, text: str, font, fill, k: int, anchor: str) -> None:
    d.text((at[0], at[1] + 4 * k), text, font=font, fill=(18, 10, 12), stroke_width=5 * k, stroke_fill=(18, 10, 12), anchor=anchor)
    d.text(at, text, font=font, fill=fill, stroke_width=5 * k, stroke_fill=(18, 10, 12), anchor=anchor)


def lines(obb, own_key: Image.Image | None = None) -> dict[tuple[str, str], tuple[Image.Image, tuple[int, int]]]:
    """(condition for patches.txt, name) -> picture at 1536 and its corner in the island: the word, and the count."""
    k = 3
    x, y, w, h = KEY[1]
    key = own_key or atlas(obb, KEY[0]).crop((x, y, x + w, y + h))
    entries, _, offset, header = obb.group(FONT[0])
    from build_last_world import u32
    files = obb._part(offset, u32(header, 0x18), u32(header, 0x1C) or u32(header, 0x20))
    ttf = files[FONT[1]:FONT[1] + FONT[2]]
    if ttf[:4] != b"\0\1\0\0":
        raise ValueError("the game's font is not where expected")
    face = lambda size: ImageFont.truetype(io.BytesIO(ttf), size)
    board, split = field(k), 296                       # the word on the left, key and count on the right
    W, H = board.size
    out = {}
    for language, word in REQUIRES.items():
        part = board.crop((0, 0, split * k, H))
        size = 66 * k
        while face(size).getlength(word) > (split - 34) * k:
            size -= k
        letters(ImageDraw.Draw(part), (split * k // 2 + 4 * k, H // 2), word, face(size), (255, 255, 255), k, "mm")
        out[f"lang={language}", f"word_{language}"] = part.resize((split, H // k), Image.LANCZOS), (FIELD[0], FIELD[1])
    small = key.resize((round(84 * k * key.width / key.height), 84 * k), Image.LANCZOS)
    for held in range(NEEDED):
        part = board.crop((split * k, 0, W, H))
        d = ImageDraw.Draw(part)
        part.alpha_composite(small, (2 * k, (H - small.height) // 2))
        big, slash = face(84 * k), f"/{NEEDED}"
        whole = big.getlength(f"{held}{slash}")
        left = 2 * k + small.width + (part.width - 2 * k - small.width - whole) / 2
        letters(d, (left, H // 2), str(held), big, (255, 214, 64), k, "lm")
        letters(d, (left + big.getlength(str(held)), H // 2), slash, big, (255, 255, 255), k, "lm")
        out[f"keys={held}", f"keys_{held}"] = part.resize((part.width // k, H // k), Image.LANCZOS), (FIELD[0] + split, FIELD[1])
    return out


def island(open_island: Image.Image, lock: Image.Image) -> Image.Image:
    """The island at 1536, dark and in chains."""
    k = 2
    W, H = open_island.width * k, open_island.height * k
    base = open_island.resize((W, H), Image.LANCZOS)
    alpha = base.getchannel("A")
    dark = ImageEnhance.Color(base.convert("RGB")).enhance(0.35)
    dark = ImageChops.multiply(dark, Image.new("RGB", base.size, (104, 98, 138))).convert("RGBA")
    dark.putalpha(alpha)
    # They go round the island: seen a little beyond its edge, and no further.
    seen = alpha.point(lambda v: 255 if v > 40 else 0).resize((W // 4, H // 4)).filter(ImageFilter.MaxFilter(9)).resize((W, H), Image.LANCZOS)
    for a, b, sag in CHAINS + HELD:
        c = chain((W, H), a, b, sag, k)
        if (a, b, sag) not in HELD:
            c.putalpha(ImageChops.multiply(c.getchannel("A"), seen))
        over(dark, c, 9 * k, 190)
    top = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    big = lock.resize((lock.width * k, lock.height * k), Image.LANCZOS)
    top.alpha_composite(big, ((W - big.width) // 2, 186 * k))
    over(dark, top, 12 * k, 215)
    top = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    top.alpha_composite(sign(k), (SIGN[0] * k, SIGN[1] * k))
    over(dark, top, 9 * k, 200)
    # Behind the world's name and its difficulty the chains are in the shade, so that both are easy to read.
    shade = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(shade)
    d.rounded_rectangle((90 * k, 676 * k, 600 * k, 782 * k), 50 * k, fill=175)
    d.rounded_rectangle((150 * k, 878 * k, 540 * k, 946 * k), 34 * k, fill=130)
    shade = ImageChops.multiply(shade.filter(ImageFilter.GaussianBlur(16 * k)), dark.getchannel("A"))
    d = ImageDraw.Draw(shade)
    d.rounded_rectangle([v * k for v in SIGN], 26 * k, fill=0)
    ink = Image.new("RGBA", (W, H), (8, 4, 18, 0))
    ink.putalpha(shade)
    dark.alpha_composite(ink)
    return dark.resize(open_island.size, Image.LANCZOS)


def closed(obb, islands: dict[int, Image.Image], own_key: Image.Image | None = None) -> tuple[dict[int, Image.Image], dict[int, list[tuple[str, str, Image.Image, int, int]]]]:
    """({768, 1536: island in chains}, {quality: (condition, name, picture, x, y) in the island})."""
    from last_world_art import bleed
    great = bleed(island(islands[1536], padlock(obb)))
    out, live = {1536: great}, {1536: [], 768: []}
    w, h = islands[768].size
    out[768] = great.resize((w, h), Image.LANCZOS)
    for (condition, name), (picture, (x, y)) in lines(obb, own_key).items():
        live[1536].append((condition, name, picture, x, y))
        # Whole pixels at half size too: both parts of the line start and end on even ones.
        live[768].append((condition, name, picture.resize((picture.width // 2, picture.height // 2), Image.LANCZOS), x // 2, y // 2))
    return out, live
