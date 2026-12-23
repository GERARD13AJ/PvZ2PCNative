"""Lawns of the first game, redrawn on the 9x5 grid of PvZ 2.

A PvZ 2 lawn is three pictures side by side, 1975x768, with 82x97 cells from
(534, 205). The first game's are 1400x600 with 80x100 cells (85 on the roof and
around the pool), so the grid is fitted cell by cell. The house and everything
above and below keep the grid's own scale: the engine brings the camera closer
(extra_world.cpp) until the picture fills the screen. Only the street, seen
while the level opens, is widened, more the further it is.
"""
from __future__ import annotations

import numpy as np
from PIL import Image


W, H, X0, Y0, CELL_W, CELL_H = 1975, 768, 534, 205, 81.92, 97.28
PARTS = {"_LEFT": (0, 278), "": (278, 1302), "_RIGHT": (1302, 1975)}
# lawn: (picture, first row, row height, slope of the first five columns, PvZ 2 group, its image prefix)
ROOF_UP = 52                                      # of the first game's pixels: room for the lowest corner of the slope
LAWNS = {
    "day": ("background1", 80, 100, 0, "Birthday", "IMAGE_BACKGROUNDS_BACKGROUND_LOD_BIRTHDAY"),
    "night": ("background2", 80, 100, 0, "halloween", "IMAGE_BACKGROUNDS_FRONTLAWN_LOD_HALLOWEEN"),
    "pool": ("background3", 80, 85, 0, "SummerNights", "IMAGE_BACKGROUNDS_BACKGROUND_LOD_SUMMERNIGHTS"),
    "fog": ("background4", 80, 85, 0, "Spring", "IMAGE_BACKGROUNDS_FRONTLAWN_SPRING"),
    "roof": ("background5", 87, 85, 0.25, "fall", "IMAGE_BACKGROUNDS_BACKGROUND_LOD_FALL"),
    "boss": ("background6boss", 87, 85, 0.25, "Xmas", "IMAGE_BACKGROUNDS_FRONTLAWN_XMAS"),
}


def pool(pak, name: str) -> Image.Image:
    """Six rows into five: the two rows of water become one."""
    src = pak.image(f"images/{name}.jpg").convert("RGB")
    night = name == "background4"
    water = pak.image("images/pool_night.jpg" if night and "images/pool_night.jpg" in pak.index else "images/pool.jpg").convert("RGB")
    src.paste(water.resize((712, 142)), (252, 294))
    out = Image.new("RGB", (1400, 515))
    out.paste(src.crop((0, 0, 1400, 250)), (0, 0))
    out.paste(src.crop((0, 250, 1400, 440)).resize((1400, 105), Image.LANCZOS), (0, 250))
    out.paste(src.crop((0, 440, 1400, 600)), (0, 355))
    return out


def curve(t: np.ndarray, near: float, depth: float, source: float) -> np.ndarray:
    """Distance from the grid: `near` source pixels per pixel beside it, all of `source` at `depth`."""
    p = max(1.0, near * depth / source)
    return source * (1 - (1 - np.clip(t / depth, 0, 1)) ** p)


def pavement(pak, night: bool, width: int) -> Image.Image:
    """More of the first game's own pavement, for the strip the wider screen shows below its picture:
    the path beside the street, turned a quarter."""
    path = pak.image("images/background2.jpg" if night else "images/background1.jpg").convert("RGB").crop((1002, 330, 1064, 590))
    slabs = path.transpose(Image.ROTATE_90)
    out = Image.new("RGB", (width, slabs.height))
    for x in range(0, width, slabs.width):
        out.paste(slabs, (x, 0))
    line = tuple(int(v * 0.55) for v in slabs.resize((1, 1), Image.BOX).getpixel((0, 0)))
    out.paste(line, (0, 0, width, 2))
    return out


def lawn(pak, kind: str, scale: int) -> Image.Image:
    name, top, row, slope, _, _ = LAWNS[kind]
    src = pool(pak, name) if kind in ("pool", "fog") else pak.image(f"images/{name}.jpg").convert("RGB")
    if not slope:
        below = pavement(pak, kind in ("night", "fog"), src.width)
        longer = Image.new("RGB", (src.width, src.height + below.height))
        longer.paste(src, (0, 0))
        longer.paste(below, (0, src.height))
        src = longer
    a = np.asarray(src).astype(np.float32)
    h, w = a.shape[:2]
    x, y = (np.arange(W * scale) + 0.5) / scale, (np.arange(H * scale) + 0.5) / scale
    right, across, down = X0 + 9 * CELL_W, 80 / CELL_W, row / CELL_H
    sx = np.where(x > right, 980 + curve(x - right, across, W - right, w - 981), 260 + (x - X0) * across)
    shade = np.clip(1 + np.where(slope, 0, sx) / 40, 0, 1)[None, :, None]  # past the picture, dark: only screens wider than 16:9
    sy = top + (y - Y0) * down + (ROOF_UP if slope else 0)
    gx, gy = np.meshgrid(sx, sy)
    if slope:                                      # the roof goes down to the house: the engine moves
        gy = h - 1.001 - np.abs(h - 1.001 - gy)    # what is on it (first_roof.cpp); under it, its own mirror
        # Its camera is further away and sees past the left side: a mirror too, but only of what is before the chimney.
        free = np.interp(y, (0, 60, 130, 260, 560), (120, 120, 6, 6, 130))[:, None]
        gx = np.where(gx < 0, free - np.abs(np.mod(gx, 2 * free) - free), gx)
    gx, gy = np.clip(gx, 0, w - 1.001), np.clip(gy, 0, h - 1.001)
    ix, iy = gx.astype(int), gy.astype(int)
    fx, fy = (gx - ix)[..., None], (gy - iy)[..., None]
    out = (a[iy, ix] * (1 - fx) + a[iy, ix + 1] * fx) * (1 - fy) + (a[iy + 1, ix] * (1 - fx) + a[iy + 1, ix + 1] * fx) * fy
    return Image.fromarray((out * shade).clip(0, 255).astype(np.uint8), "RGB")


def install(pkg, pak, kind: str) -> None:
    _, _, _, _, group, prefix = LAWNS[kind]
    for q in (768, 1536):
        name, s = f"DelayLoad_Background_FrontLawn_{group}_{q}", q // 768
        records = {r["id"]: r for r in pkg.resources(name)}
        sheet_record = next(r for r in records.values() if r["id"].startswith("ATLASIMAGE_"))
        sheet = Image.new("RGBA", (sheet_record["width"], sheet_record["height"]), (0, 0, 0, 255))
        picture = lawn(pak, kind, s)
        for part, (x0, x1) in PARTS.items():
            r = records[f"{prefix}_TEXTURE{part}"]
            piece = picture.crop((x0 * s, 0, x1 * s, 768 * s)).resize((r["aw"], r["ah"]))
            sheet.paste(piece, (r["ax"], r["ay"]))
            if r["ay"]:
                sheet.paste(piece.crop((0, 0, piece.width, 1)), (r["ax"], r["ay"] - 1))
        pkg.replace(name, texture=(*sheet.size, sheet.tobytes()))
