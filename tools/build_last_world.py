"""Build the last world (LA GRIETA) as hot-package files for PvZ2 13.5.2.

usage: build_last_world.py GAME.obb PVZ1_main.pak OUTPUT_DIR

The world is data only. The game draws its map from worldmaplist.rton (order,
difficulty, who unlocks it) and worldmapdata.rton (what is inside each world),
finds a world's picture by name (IMAGE_UI_UNIVERSE_WORLDS_<NAME>) and reads the
hot-package copy of each file before the one in the OBB. So a 13th entry named
after a picture 13.5.2 ships but never uses (TWISTER) is a complete world.

Difficulty 6 means one scorched chile; the engine draws it (mods/extra_world).
Pictures are made here from the user's own two games and never leave the PC.
"""
from __future__ import annotations

import copy
import json
import sys
import zlib
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE / "diagnostics")]
import last_world_art as art  # noqa: E402
import rton_dump  # noqa: E402
import rton_write  # noqa: E402
from rsb_extract import u32, walk_trie  # noqa: E402
import struct  # noqa: E402

WORLD = "twister"
SCORCHED = 6
LEVELS = 5
# The game only opens a level whose name its own package has. These ship with 13.5.2
# and no world uses them, so the hot-package copies replace nothing playable.
FILE = ["modern35", "modern36", "modern37", "modern38", "modern39"]
SPARE = "IMAGE_UI_UNITYDEFAULTS_BORDER"  # UI editor leftover; must match extra_world.cpp
CHILE = "IMAGE_UI_GENERIC_JALAPENO_DIFFICULTY_ICON"
ISLAND = "IMAGE_UI_UNIVERSE_WORLDS_TWISTER"
TEXT = {
    "WORLD_NAME_{}": "La grieta",
    "WORLD_PREVIEW_{}_TITLE": "La grieta",
    "WORLD_PREVIEW_DESCRIPTION_{}": "Algo se ha roto en el tiempo. Al otro lado está tu casa... la primera. Los zombis de siempre, el jardín de siempre, y nada es como lo recuerdas.",
    "WORLD_PREVIEW_{}_UNLOCK_DESCRIPTION": "Completa todos los mundos para abrir la grieta",
    "WORLD_PREVIEW_{}_HIGHLIGHT_COUNT": str(LEVELS),
    "WORLD_PREVIEW_TEASER_{}": "¡El jardín del primer día!\n¡Los zombis del primer día!\n¡1 combate con jefe!",
    "{}_LEVEL_NAME": "La grieta - Día {LEVEL_NUMBER}",
    "PLAYERS_TRIP_TO_{}": "¡Tu viaje al primer jardín!",
    "AWARD_SCREEN_WORLDKEY_{}_TITLE": "Llave de la grieta",
    "AWARD_SCREEN_WORLDKEY_{}": "Obtuviste acceso a la grieta.",
    "AWARD_SCREEN_WORLDTROPHY_{}_TITLE": "Trofeo de la grieta",
    "AWARD_SCREEN_WORLDTROPHY_{}": "¡Has cerrado la grieta!",
}


class Obb:
    def __init__(self, path: Path) -> None:
        self.f = path.open("rb")
        head = self.f.read(0x70)
        self.count, begin, self.stride = u32(head, 0x28), u32(head, 0x2C), u32(head, 0x30)
        ptx_count, ptx_begin, self.ptx_stride = u32(head, 0x54), u32(head, 0x58), u32(head, 0x5C)
        self.f.seek(begin)
        self.info = self.f.read(self.count * self.stride)
        self.f.seek(ptx_begin)
        self.ptx = self.f.read(ptx_count * self.ptx_stride)

    def group(self, name: str):
        """(entries, first atlas number, group offset, header) of one resource group."""
        for i in range(self.count):
            rec = self.info[i * self.stride:(i + 1) * self.stride]
            if rec[:0x80].split(b"\0")[0].decode("latin-1").lower() == name.lower():
                offset = u32(rec, 0x80)
                self.f.seek(offset)
                header = self.f.read(0x60)
                self.f.seek(offset + u32(header, 0x4C))
                return list(walk_trie(self.f.read(u32(header, 0x48)))), u32(rec, self.stride - 4), offset, header
        raise KeyError(name)

    def _part(self, offset: int, at: int, size: int) -> bytes:
        self.f.seek(offset + at)
        raw = self.f.read(size)
        return zlib.decompress(raw) if raw[:1] == b"\x78" else raw

    def rton(self, suffix: str) -> dict:
        """The first file whose name ends with `suffix`, decoded."""
        suffix = suffix.upper()
        for i in range(self.count):
            name = self.info[i * self.stride:i * self.stride + 0x80].split(b"\0")[0].decode("latin-1")
            try:
                entries, _, offset, header = self.group(name)
            except KeyError:
                continue
            if header[:4] != b"pgsr":
                continue
            for entry, kind, at, size in entries:
                if kind == 0 and entry.replace("/", "\\").upper().endswith(suffix):
                    data = self._part(offset, u32(header, 0x18), u32(header, 0x1C) or u32(header, 0x20))
                    reader = rton_dump.Reader(data[at:at + size])
                    if reader.take(4) != b"RTON" or u32(reader.take(4), 0) != 1:
                        raise ValueError(f"{entry} is not RTON 1")
                    return rton_dump.obj(reader)
        raise KeyError(suffix)

    def atlas(self, name: str) -> tuple[int, int, int, bytes]:
        """(PTX format, width, height, bytes as the game uploads them)."""
        entries, first, offset, header = self.group(name)
        at = next(e[2] for e in entries if e[1] == 1)
        w, h, pitch, fmt = struct.unpack_from("<4I", self.ptx, first * self.ptx_stride)
        size = pitch * h if fmt == 0 else w * h // 2 + w * h
        data = self._part(offset, u32(header, 0x28), u32(header, 0x2C) or u32(header, 0x30))
        return fmt, w, h, data[at:at + size]


def spot(resources: dict, group: str, image: str) -> tuple[int, int, int, int]:
    for g in resources["groups"]:
        if g.get("id") == group:
            for r in g.get("resources", []):
                if r.get("id") == image:
                    return r["ax"], r["ay"], r["aw"], r["ah"]
    raise KeyError(f"{image} in {group}")


def pictures(obb: Obb, pak: art.Pak, out: Path) -> None:
    resources = obb.rton("\\RESOURCES.RTON")
    folder = out / "textures"
    folder.mkdir(parents=True, exist_ok=True)
    lines = ["# kind  crc32 of the original atlas  w h  x y  picture"]
    spots = [spot(resources, f"UI_Universe_{q}", ISLAND) for q in (768, 1536)]
    for q, (x, y, w, h), picture in zip((768, 1536), spots, art.island(pak, [s[2:] for s in spots])):
        fmt, aw, ah, data = obb.atlas(f"UI_Universe_{q}")
        if fmt != 147:
            raise ValueError(f"UI_Universe_{q}: unexpected format {fmt}")
        picture.save(folder / f"island_{q}.png")
        for kind, part in (("rgb", data[:aw * ah // 2]), ("alpha", data[aw * ah // 2:])):
            lines.append(f"{kind} {zlib.crc32(part):08x} {aw} {ah} {x} {y} island_{q}.png")
    for q in (768, 1536):
        fmt, aw, ah, data = obb.atlas(f"UI_AlwaysLoaded_{q}")
        if fmt != 0:
            raise ValueError(f"UI_AlwaysLoaded_{q}: unexpected format {fmt}")
        x, y, w, h = spot(resources, f"UI_AlwaysLoaded_{q}", CHILE)
        texels = np.frombuffer(data, np.uint8).reshape(ah, -1, 4)
        black = art.scorched(Image.fromarray(texels[y:y + h, x:x + w].copy(), "RGBA"))
        x, y, sw, sh = spot(resources, f"UI_AlwaysLoaded_{q}", SPARE)
        black = black.resize((round(w * sh / h), sh), Image.LANCZOS)  # the spare place is a little lower
        cell = Image.new("RGBA", (sw, sh), (0, 0, 0, 0))
        cell.paste(black, (0, 0))
        cell.save(folder / f"chile_{q}.png")
        lines.append(f"rgba {zlib.crc32(data):08x} {aw} {ah} {x} {y} chile_{q}.png")
    (folder / "patches.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")


def world_map(obb: Obb) -> tuple[dict, dict]:
    worlds, data = obb.rton("\\WORLDMAPLIST.RTON"), obb.rton("\\WORLDMAPDATA.RTON")
    listed = worlds["objects"][0]["objdata"]["MapList"]
    row = copy.deepcopy(next(m for m in listed if m["MapName"] == "modern"))
    row.update(MapName=WORLD, UnlockedFrom="", EntryPoint=f"{WORLD}_level_1", Difficulty=SCORCHED, LastLevel=[FILE[LEVELS - 1]])
    row["WorldResources"]["ID"] = 12
    listed.append(row)
    inside = copy.deepcopy([o for o in data["objects"] if o["objdata"].get("m_worldName") == "modern"][-1])
    inside["uid"] = "2.0.0e13e13a"
    d = inside["objdata"]
    d.update(m_worldName=WORLD, m_worldId=13, m_resGroupID=12, m_eventList=[],
             m_mapPieces=[p for p in d["m_mapPieces"] if p["m_position"]["x"] < 1900],
             m_boundingRect={"mX": -272, "mY": -98, "mWidth": 1900, "mHeight": 810})
    for i, (x, y) in enumerate(((74, 375), (343, 294), (517, 239), (732, 317), (929, 389)), 1):
        node = {"m_position": {"x": float(x), "y": float(y)}, "m_eventType": "level", "m_eventSubType": "none",
                "m_name": f"{WORLD}_level_{i}", "m_dataString": FILE[i - 1]}
        if i > 1:
            node["m_unlockedFrom"] = node["m_parentEvent"] = f"{WORLD}_level_{i - 1}"
        node.update(m_displayText=str(i), m_worldMapTutorialVisibleWhen="unlocked", m_levelNodeType="normal", m_eventId=str(i))
        d["m_eventList"].append(node)
    data["objects"].append(inside)
    return worlds, data


Z = {"z": "tutorial", "c": "tutorial_armor1", "b": "tutorial_armor2", "f": "tutorial_flag", "n": "modern_newspaper", "a": "modern_allstar",
     "o": "tutorial_balloon", "B": "zombie_bobsled_team", "Z": "zomboni", "C": "catapult", "G": "tutorial_gargantuar"}
LAWN = {
    1: ("peashooter*14 wallnut*6 cherry_bomb*3", ["z", "z", "zz", "zc", "fzzzc"]),
    2: ("peashooter*8 snowpea*8 repeater*6 wallnut*6 cherry_bomb*4 chomper*5", ["z", "zz", "zc", "zcn", "fzzcb", "zcn", "cbn", "fzzccbn"]),
    3: ("repeater*8 snowpea*8 threepeater*6 tallnut*6 jalapeno*4 cactus*7", ["zz", "zcn", "zo", "coo", "fzzcba", "nno", "aboc", "fzzbbaoo"]),
    4: ("repeater*8 starfruit*7 threepeater*8 wintermelon*6 tallnut*6 jalapeno*5 doomshroom*3", ["zc", "ccb", "Zz", "Bn", "fzcbaZ", "Cbn", "ZaB", "fzccbbGZ"]),
}
BOSS = "snowpea*10 repeater*10 wintermelon*10 cabbagepult*10 kernelpult*10 jalapeno*8 tallnut*5"


def level(n: int) -> dict:
    def obj(cls: str, data: dict, alias: str = "") -> dict:
        return ({"aliases": [alias]} if alias else {}) | {"objclass": cls, "objdata": data}

    boss = n not in LAWN
    belt, waves = (BOSS, []) if boss else LAWN[n]
    head = {"Description": f"[PLAYERS_TRIP_TO_{WORLD.upper()}]", "LevelNumber": n, "Loot": "RTID(DefaultLoot@LevelModules)",
            "Name": f"[{WORLD.upper()}_LEVEL_NAME]", "NormalPresentTable": "egypt_normal_01", "ShinyPresentTable": "egypt_shiny_01",
            "StageModule": "RTID(ModernStage@LevelModules)", "MusicType": "MiniGame_A"}
    if boss:
        head.update(VictoryModule="RTID(ZombossVictoryOutro@LevelModules)", SuppressSunSpawn=True, LoadDefaultMusic=False)
        modules = ["ZombossIntro@LevelModules", "ModernMowers@LevelModules", "ConveyorBelt@CurrentLevel", "ZombossBattle@CurrentLevel"]
    else:
        modules = ["StandardIntro@LevelModules", "ConveyorBelt@CurrentLevel", "ModernMowers@LevelModules", "ZombiesDeadWinCon@LevelModules"]
    head["Modules"] = [f"RTID({m})" for m in modules + ["DefaultZombieWinCondition@LevelModules", "NewWaves@CurrentLevel"]]
    plants = [{"PlantType": p.split("*")[0], "Weight": int(p.split("*")[1])} for p in belt.split()]
    objects = [obj("LevelDefinition", head), obj("ConveyorSeedBankProperties", {
        "DropDelayConditions": [{"Delay": 1, "MaxPackets": 0}, {"Delay": 2, "MaxPackets": 4}, {"Delay": 4, "MaxPackets": 8}],
        "InitialPlantList": plants, "SpeedConditions": [{"MaxPackets": 0, "Speed": 100}]}, "ConveyorBelt")]
    if boss:
        objects.append(obj("ZombossBattleModuleProperties", {"ReservedColumnCount": 2, "ZombossDeathColumn": 5, "ZombossDeathRow": 3,
                           "ZombossMechType": "zombossmech_modern_future", "ZombossSpawnGridPosition": {"mX": 6, "mY": 3}}, "ZombossBattle"))
    objects.append(obj("WaveManagerModuleProperties", {"WaveManagerProps": "RTID(WaveManagerProps@CurrentLevel)"}, "NewWaves"))
    manager = {"Waves": [[f"RTID(Wave{i}@CurrentLevel)"] for i in range(1, len(waves) + 1)]}
    if waves:
        manager |= {"WaveCount": len(waves), "FlagWaveInterval": next(i for i, w in enumerate(waves, 1) if w[0] == "f")}
    objects.append(obj("WaveManagerProperties", manager, "WaveManagerProps"))
    for i, wave in enumerate(waves, 1):
        objects.append(obj("SpawnZombiesJitteredWaveActionProps", {"Zombies": [{"Type": f"RTID({Z[z]}@ZombieTypes)"} for z in wave]}, f"Wave{i}"))
    return {"#comment": f"{WORLD}{n}", "objects": objects, "version": 1}


def main() -> int:
    if len(sys.argv) != 4:
        print(__doc__)
        return 2
    obb, pak, out = Obb(Path(sys.argv[1])), art.Pak(Path(sys.argv[2])), Path(sys.argv[3])
    (out / "levels").mkdir(parents=True, exist_ok=True)
    files = dict(zip(("worldmaplist", "worldmapdata"), world_map(obb)))
    rift = obb.rton("\\WORLDMAPLIST_UTILITY.RTON")
    rift["objects"][0]["objdata"]["MapList"] = []  # the closed rift gives its place to the open one
    files["worldmaplist_utility"] = rift
    strings = obb.rton("\\LAWNSTRINGS-ES-ES.RTON")
    values = strings["objects"][0]["objdata"]["LocStringValues"]
    present = set(values[::2])
    for name, text in TEXT.items():
        name = name.replace("{}", WORLD.upper())
        if name in present:
            raise ValueError(f"{name} already exists in the game")
        values += [name, text]
    files["lawnstrings-es-es"] = strings
    for n in range(1, LEVELS + 1):
        files[f"levels/{FILE[n - 1]}"] = level(n)
    for name, root in files.items():
        (out / f"{name}.rton").write_bytes(rton_write.encode(root))
    pictures(obb, pak, out)
    print(f"{len(files)} data files and {len(list((out / 'textures').glob('*.png')))} pictures in {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
