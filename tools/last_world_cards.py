"""The background of a plant's card in LOS ORÍGENES: the ones of the first game's almanac.

PvZ 2 looks for a picture named after the plant's backdrop. Ours go in the room its atlas has
free: the package gets their places and the engine paints them (textures/patches.txt).
"""
from __future__ import annotations

import zlib

from PIL import Image

import last_world_levels as V

GROUP, NAME = "UI_AlwaysLoadedTiles", "IMAGE_UI_CARDS_BACKGROUNDS_CARD_PLANT_BG_"
GROUND = {"day": "groundday", "night": "groundnight", "roof": "groundroof", "pool": "groundpool", "fog": "groundnightpool"}
CELLS = {768: {"day": (1, 1652, 276, 273), "night": (280, 1652, 276, 273), "roof": (559, 1652, 276, 273), "pool": (837, 20, 186, 184), "fog": (837, 208, 186, 184)},
         1536: {"day": (1, 3284, 552, 545), "night": (556, 3284, 552, 545), "roof": (1111, 3284, 552, 545), "pool": (1666, 36, 372, 368), "fog": (1666, 408, 372, 368)}}


def backdrop(kind: str) -> str:
    """The place where the world gives the plant (the user, 2026-12-24); the upgrades come last, on the roof."""
    day = next((d for d, new in V.NEW.items() if kind in new.split()), V.BOSS)
    area = next(name for last, name in V.AREAS if day <= last)
    return "classic_" + ("roof" if area == "boss" else area)


def places(pkg) -> None:
    """The five pictures in the package's list."""
    for q, cells in CELLS.items():
        group = f"{GROUP}_{q}"
        records = pkg.resources(group)
        same = next(r for r in records if r["id"] == NAME + "MODERN")
        used = [(r["ax"], r["ay"], r["aw"], r["ah"]) for r in records if r["id"] != same.get("parent") and "aw" in r]
        for name, (x, y, w, h) in cells.items():
            if any(x - 1 < a + c and a < x + w + 1 and y - 1 < b + d and b < y + h + 1 for a, b, c, d in used):
                raise ValueError(f"{group}: the place of {name} is taken")
            pkg.add(group, {**same, "id": f"{NAME}CLASSIC_{name.upper()}", "path": same["path"][:-len("modern")] + f"classic_{name}", "ax": x, "ay": y, "aw": w, "ah": h})


def pictures(obb, pak, folder) -> list[str]:
    """Writes them and gives their lines for patches.txt."""
    lines = []
    for q, cells in CELLS.items():
        fmt, aw, ah, data = obb.atlas(f"{GROUP}_{q}")
        if fmt != 147:
            raise ValueError(f"{GROUP}_{q}: unexpected format {fmt}")
        for name, (x, y, w, h) in cells.items():
            art = pak.image(f"images/almanac_{GROUND[name]}.jpg").convert("RGB")
            m = round(art.width * 0.02)                          # its edge is darker
            art = art.crop((m, m, art.width - m, art.height - m)).resize((w, h), Image.LANCZOS)
            cell = Image.new("RGB", (w + 2, h + 2))              # one more pixel around, so that nothing of the atlas shows
            cell.paste(art.resize((w + 2, h + 2)), (0, 0))
            cell.paste(art, (1, 1))
            file = f"card_{name}_{q}.png"
            cell.save(folder / file)
            for kind, part in (("rgb", data[:aw * ah // 2]), ("alpha", data[aw * ah // 2:])):
                lines.append(f"{kind} {zlib.crc32(part):08x} {aw} {ah} {x - 1} {y - 1} {file}")
    return lines
