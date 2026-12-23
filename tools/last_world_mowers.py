# SPDX-License-Identifier: MIT
"""The first game's three machines: lawn mower on grass, pool cleaner on water, roof cleaner on the roof.

PvZ 2 gives a level one kind of machine for all its lanes. The lanes of water get
the other one from the engine (mods/first_mowers.cpp), told by textures/mowers.txt:
both have names of the same length, for the animation and for the sound, and it
writes the ones of each lane.
They take the place of three machines that only old online events used.
"""
from __future__ import annotations

import last_world_anim as L
import last_world_levels as V

SCALE = 1.52
FLOOR, MIDDLE = 247, 205            # where a machine of PvZ 2 stands in its 390x390 space
# kind: (reanim, idle frames, starting, running, group it borrows, its animation, event of its sound, which only last_world_music has)
MOWERS = {
    "grass": ("lawnmower", (0, 0), (0, 4), (0, 16), "RomanMowerGroup", "POPANIM_MOWERS_MOWER_ROMAN", "Classic_Mower_Lawn"),
    "water": ("poolcleaner", (11, 22), (11, 22), (23, 46), "ZCorpMowerGroup", "POPANIM_MOWERS_MOWER_ZCORP", "Classic_Mower_Pool"),
    "roof": ("roofcleaner", (0, 0), (0, 4), (0, 11), "CarnivalMowerGroup", "POPANIM_MOWERS_MOWER_CARNIVAL", "Classic_Mower_Lawn"),
}
WATER_LANES = {"pool": [2], "fog": [2]}   # the first game's two rows of water are one here


def kind_of(area: str) -> str:
    return "roof" if area in ("roof", "boss") else "grass"


def machine(pak, kind: str) -> L.Anim:
    file, still, start, run, _, _, _ = MOWERS[kind]
    r, a = L.Reanim(pak, file), L.Anim(pak, f"mower_{kind}", SCALE)
    sprites: dict[tuple[int, str], int] = {}

    def frame(t: float) -> list[tuple]:
        out = []
        for depth, (track, _) in enumerate(r.tracks, 1):
            f = r.at_index(depth - 1, t)
            if f is None or not f["i"] or "tricked" in f["i"].lower():
                continue
            key = (depth, f["i"])
            if key not in sprites:
                sprites[key] = a.sprite(f"{track.lower()}_{depth}_{len(sprites)}", [("picture", a.picture(f["i"]), (1, 0, 0, 1, 0, 0))])
            out.append((depth, sprites[key], L.mul(place, L.matrix(f)), f["a"]))
        return out

    place = (1.0, 0.0, 0.0, 1.0, 0.0, 0.0)
    xs, ys = [], []
    for _, s, m, _ in frame(still[0]):
        p = a.pictures[a.sprites[s]["frames"][0]["add"][0]["resource"]][1]
        l, t, w, h = p.getbbox() or (0, 0, p.width, p.height)
        for u, v in ((l, t), (w, t), (l, h), (w, h)):
            xs.append(m[0] * u + m[1] * v + m[4])
            ys.append(m[2] * u + m[3] * v + m[5])
    place = (1.0, 0.0, 0.0, 1.0, MIDDLE / SCALE - (min(xs) + max(xs)) / 2, FLOOR / SCALE - max(ys))
    for label, (lo, hi), count in (("idle", still, 30), ("transition", start, 10), ("attack", run, None)):
        a.label(label, [frame(t) for t in L.steps(lo, hi, r.fps, 2.0 if label == "attack" else 1.0, count)])
    return a


def install(pkg, pak) -> int:
    from last_world_package import install as put
    for kind, (_, _, _, _, group, pop, _) in MOWERS.items():
        put(pkg, group, {pop: machine(pak, kind)})
    return len(MOWERS)


def module(area: str) -> dict:
    """The level's own machines, in place of TutorialMowers."""
    kinds = [kind_of(area)] + (["water"] if area in WATER_LANES else [])
    return V.obj("LawnMowerProperties", {"ResourceGroupNames": [MOWERS[k][4] for k in kinds], "MowerEntryAnimDuration": 2.5,
                                         "MowerActivatedAudioEvent": MOWERS[kinds[0]][6], "MowerPopAnim": MOWERS[kinds[0]][5]}, "Mowers")


def lanes(levels: dict[str, str]) -> str:
    """textures/mowers.txt; levels: level name -> area."""
    lines = ["# level, lane from the top, animation of its machine, its sound"]
    for level, area in levels.items():
        for lane in range(5):
            kind = "water" if lane in WATER_LANES.get(area, []) else kind_of(area)
            lines.append(f"{level} {lane} {MOWERS[kind][5]} {MOWERS[kind][6]}")
    return "\n".join(lines) + "\n"
