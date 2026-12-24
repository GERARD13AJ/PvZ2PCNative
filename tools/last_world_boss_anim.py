"""The first game's Zomboss for the engine: its animations and pictures, from the user's own main.pak, in one file.

textures/boss.bin (little endian):
  "PB01", atlas width, atlas height, number of pictures, number of animations
  each picture: name[32], x, y, w, h in the atlas
  each animation: name[24], frames a second (float), tracks, frames
    each track: name[32], then for each frame x y kx ky sx sy a (floats) and the picture's number (-1: hidden or none)
  the atlas: RGBA with the colour already multiplied by alpha
Nothing of this goes into Git: it is written to the mod folder of the user's own copy."""
from __future__ import annotations

import struct
from pathlib import Path

import numpy as np
from PIL import Image

import last_world_anim as L

REANIMS = ("zombie_boss", "zombie_boss_driver", "zombie_boss_fireball", "zombie_boss_iceball", "zombie_bungi")
MORE = ("reanim/zombie_boss_foot_damage1", "reanim/zombie_boss_foot_damage2", "reanim/zombie_boss_head_damage1", "reanim/zombie_boss_head_damage2",
        "reanim/zombie_boss_jaw_damage1", "reanim/zombie_boss_jaw_damage2", "reanim/zombie_boss_outerarm_hand_damage1",
        "reanim/zombie_boss_outerarm_hand_damage2", "reanim/zombie_boss_outerarm_thumb2_damage1", "reanim/zombie_boss_outerarm_thumb2_damage2",
        "reanim/zombie_boss_eyeglow_blue", "reanim/zombie_boss_mouthglow_blue", "images/bungeecord", "images/bungeetarget", "particles/bossexplosion1", "particles/bossexplosion2",
        "particles/bossexplosion3", "particles/zombie_boss_fireball_particles", "particles/zombie_boss_iceball_particles")
WIDTH = 2048


def picture(pak, name: str) -> Image.Image | None:
    for end in (".png", ".jpg"):
        if name + end in pak.index:
            return pak.image(name + end)
    return None


def pack(pictures: dict[str, Image.Image]) -> tuple[Image.Image, dict[str, tuple[int, int, int, int]]]:
    """Shelves, tallest first, two pixels apart."""
    x = y = tall = 0
    place = {}
    for name, p in sorted(pictures.items(), key=lambda i: -i[1].height):
        if x + p.width + 2 > WIDTH:
            x, y, tall = 0, y + tall + 2, 0
        place[name] = (x, y, p.width, p.height)
        x, tall = x + p.width + 2, max(tall, p.height)
    sheet = Image.new("RGBA", (WIDTH, (y + tall + 3) // 4 * 4))
    for name, p in pictures.items():
        sheet.paste(p, place[name][:2])
    return sheet, place


def export(pak, target: Path) -> tuple[int, int]:
    reanims = [L.Reanim(pak, n) for n in REANIMS]
    pictures: dict[str, Image.Image] = {}
    for r in reanims:
        for _, frames in r.tracks:
            for name in sorted({f["i"] for f in frames if f["i"]}):
                name = name.replace("IMAGE_REANIM_", "").lower()
                if name not in pictures:
                    p = picture(pak, "reanim/" + name)
                    if p is None:
                        raise FileNotFoundError(f"main.pak has no reanim/{name}")
                    pictures[name] = p
    for name in MORE:
        p = picture(pak, name)
        if p is None:
            print(f"WARNING: main.pak has no {name}; the boss goes without it")
        else:
            pictures[name.split("/")[1]] = p
    sheet, place = pack(pictures)
    number = {name: i for i, name in enumerate(place)}
    a = np.asarray(sheet).astype(np.uint16)
    a = np.concatenate([(a[..., :3] * a[..., 3:] + 127) // 255, a[..., 3:]], axis=2).astype(np.uint8)
    with target.open("wb") as f:
        f.write(b"PB01" + struct.pack("<4I", *sheet.size, len(place), len(reanims)))
        for name, box in place.items():
            f.write(struct.pack("<32s4I", name.encode(), *box))
        for r in reanims:
            frames = len(r.tracks[0][1])
            f.write(struct.pack("<24sf2I", r.name.encode(), r.fps, len(r.tracks), frames))
            for name, track in r.tracks:
                if len(track) != frames:
                    raise ValueError(f"{r.name}: {name} has {len(track)} frames, not {frames}")
                f.write(struct.pack("<32s", name.encode()))
                for t in track:
                    seen = t["f"] >= 0 and t["i"]
                    look = number[t["i"].replace("IMAGE_REANIM_", "").lower()] if seen else (-1 if t["f"] < 0 else -2)
                    f.write(struct.pack("<7fi", t["x"], t["y"], t["kx"], t["ky"], t["sx"], t["sy"], t["a"], look))
        f.write(a.tobytes())
    return sheet.size


if __name__ == "__main__":
    import sys

    from last_world_art import Pak
    print(export(Pak(Path(sys.argv[1])), Path(sys.argv[2])))
