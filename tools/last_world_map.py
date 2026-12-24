"""The way through LOS ORÍGENES: its own islands and stops, not those of another world.

The pieces are the ones of the map the world borrows its pictures from, put together again
in the order of the first game: front garden, night, pool, fog and roof.
route(days) -> (pieces, {day: place}, place of the endless zone)
"""
from __future__ import annotations

import math

GRASS, SOIL, MEADOW, CLAY, GNOME, LONG_FENCE, FENCE, SLAB, HOSE, TREE, MAILBOX, LANTERN, TOMB, HOUSE = range(14)
ROOTS, ROOTS2, GHOST_SIGN, GHOST_POST, GHOST_LAMP, MIST, MIST2, SMALL_TOMB = range(14, 22)
ROAD, STONE, RUBBLE, LAMP, STOP, DEAD_END, PIPES, PIPES2, PIPES3, DRAIN = range(26, 36)
STEP = 250.0
# Where a stop goes on its island, from the corner of the picture of its top; measured on the maps of the game.
STOP_AT = {GRASS: (28.0, 46.0), MEADOW: (2.0, 48.0), STONE: (4.0, 27.0), RUBBLE: (0.0, 32.0), ROAD: (0.0, 29.0)}
# (days, way of the path, tops, what stands on them: (picture, x, y, size, in front))
AREAS = [
    (7, lambda t: 395 - 265 * math.sin(t * math.pi * 0.5) ** 2, (MEADOW, GRASS),
     [(MAILBOX, 190, -118, 0.9, 0), (LONG_FENCE, 40, -78, 0.9, 0), None, (TREE, 120, -420, 0.9, -1), (FENCE, 120, -96, 0.9, 0), (MAILBOX, 200, -110, 0.8, 0), None]),
    (7, lambda t: 265 + 165 * math.cos(t * math.pi * 3), (GRASS, MEADOW),
     [(TOMB, 178, -58, 1.0, 0), (LANTERN, 205, -290, 0.9, 0), (SMALL_TOMB, 185, -30, 1.0, 0), (TOMB, 30, -66, 0.9, 0), (LANTERN, 200, -290, 0.9, 0), (SMALL_TOMB, 180, -28, 1.1, 0),
      (TOMB, 180, -60, 1.1, 0)]),
    (6, lambda t: 170 + 260 * math.sin(t * math.pi), (GRASS, MEADOW),
     [(HOSE, 130, -92, 0.75, 0), (FENCE, 30, -96, 0.9, 0), (SLAB, 95, 18, 0.9, 0), (LONG_FENCE, 40, -84, 0.9, 0), (HOSE, 125, -92, 0.75, 0), (FENCE, 160, -92, 0.9, 0)]),
    (6, lambda t: 290 - 150 * math.cos(t * math.pi * 2.5), (MEADOW, GRASS),
     [(LANTERN, 200, -290, 0.9, 0), (TREE, 110, -420, 0.9, -1), (SMALL_TOMB, 180, -28, 1.0, 0), (LANTERN, 10, -285, 0.9, 0), (TOMB, 180, -60, 1.0, 0), (TREE, 120, -430, 0.9, -1)]),
    (5, lambda t: 430 - 280 * t, (STONE, ROAD, RUBBLE),
     [(DEAD_END, 230, -110, 1.0, 0), (LAMP, 225, -205, 1.0, 0), None, (STOP, 230, -150, 1.0, 0), (DRAIN, 170, -30, 1.0, 0)]),
]


def piece(image: int, x: float, y: float, size: float = 1.0, layer: int = 0, flipped: bool = False) -> dict:
    p = {"m_position": {"x": round(x, 2), "y": round(y, 2)}, "m_eventType": "island", "m_eventSubType": "none", "m_worldMapTutorialVisibleWhen": "unlocked",
         "m_levelNodeType": "normal", "m_eventId": "34"}
    if image:
        p["m_imageID"] = image
    if size != 1.0:
        p["m_scaleX"] = p["m_scaleY"] = size
    if layer:
        p["m_drawLayer"] = layer
    if flipped:
        p["m_isArtFlipped"] = True
    return p


def island(top: int, stop: tuple[float, float], n: int, thing: tuple | None) -> list[dict]:
    """The ground under a stop, and what stands on it."""
    x, y = stop[0] - STOP_AT[top][0], stop[1] - STOP_AT[top][1]
    if top in (GRASS, MEADOW):
        out = [piece((ROOTS, ROOTS2)[n % 2], x + 40, y + 78, 1.0, -2), piece((SOIL, CLAY)[n % 2], x + (28 if n % 2 == 0 else 40), y + 48, 1.0, -1), piece(top, x, y)]
    else:
        below = (PIPES, PIPES2, PIPES3)[n % 3]     # the first one has empty room at the top of its picture
        out = [piece(below, x + 24, y + (-46 if below == PIPES else 48), 1.0, -2), piece(top, x, y)]
    if thing:
        image, dx, dy, size, layer = thing
        out.append(piece(image, x + dx, y + dy, size, layer or 1))
    return out


def route(source: list[dict], boss: dict) -> tuple[list[dict], dict[int, dict], dict]:
    """source: the pieces of the borrowed map, for what floats far away. boss: the place of the last day."""
    out, stops, day, x = [], {}, 0, 74.0
    for days, way, tops, things in AREAS:
        for i in range(days):
            day += 1
            y = way(i / (days - 1))
            stops[day] = {"x": round(x, 1), "y": round(y, 1)}
            if day > 1:                             # the game puts the first one by the player's own house
                out += island(tops[i % len(tops)], (x, y), day, things[i])
            x += STEP * (0.86 if i % 2 else 1.06)
    for day in (21, 23, 25):                        # the fog, behind its islands
        out.append(piece((MIST, MIST2)[day % 4 // 2], stops[day]["x"] - 230, stops[day]["y"] - 330, 0.95, 3))
    last = {"x": boss["x"], "y": boss["y"]}
    stops[32] = last
    endless = {"x": stops[17]["x"] + 90.0, "y": stops[17]["y"] - 235.0}      # over the lowest part of the way, by day 16
    # What floats far away or passes in front: the same things, the other way round in each depth.
    far = [p for p in source if p.get("m_parallaxLayer")]
    for depth in sorted({p["m_parallaxLayer"] for p in far}):
        some = [p for p in far if p["m_parallaxLayer"] == depth and p.get("m_imageID") != HOUSE]
        for p, x in zip(sorted(some, key=lambda p: -p["m_position"]["x"]), sorted(p["m_position"]["x"] for p in some)):
            out.append({**p, "m_position": {"x": x, "y": p["m_position"]["y"]}})
    out += [p for p in far if p.get("m_imageID") == HOUSE] + [p for p in source if p.get("m_imageID", 0) >= 100]
    return out, stops, endless
