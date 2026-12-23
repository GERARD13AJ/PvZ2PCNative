"""Build the last world (LOS ORÍGENES) for PvZ2 13.5.2 from the user's two games.

usage: build_last_world.py GAME.obb PVZ1_main.pak OUTPUT_DIR [PRIVATE_COPY.obb]

OUTPUT_DIR gets the hot-package files. PRIVATE_COPY.obb, about 1 GB, is the game
package with the first game's lawns, plants and zombies in groups that only old
events used; without it the days still exist but their cast does not. The
original package is only read.

The world is data only. The game draws its map from worldmaplist.rton (order,
difficulty, who unlocks it) and worldmapdata.rton (what is inside each world),
finds a world's picture by name (IMAGE_UI_UNIVERSE_WORLDS_<NAME>) and reads the
hot-package copy of each file before the one in the OBB. So a 13th entry named
after a picture 13.5.2 ships but never uses (TWISTER) is a complete world.

Difficulty 6 means one scorched chile; the engine draws it (mods/extra_world).
The cast is data too: new plant and zombie types (classic_*) that behave like the
ones of PvZ 2 and look like the first game's. No other world uses them.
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
import last_world_levels as V  # noqa: E402
from rsb_extract import u32, walk_trie  # noqa: E402
import struct  # noqa: E402

SCORCHED = 6
SPARE = "IMAGE_UI_UNITYDEFAULTS_BORDER"  # UI editor leftover; must match extra_world.cpp
CHILE = "IMAGE_UI_GENERIC_JALAPENO_DIFFICULTY_ICON"
ISLAND = "IMAGE_UI_UNIVERSE_WORLDS_TWISTER"
TEXT = {
    "WORLD_NAME_{}": "Los orígenes",
    "WORLD_PREVIEW_{}_TITLE": "Los orígenes",
    "WORLD_PREVIEW_DESCRIPTION_{}": "Algo se ha roto en el tiempo. Al otro lado está tu casa... la primera. Las plantas de siempre, los zombis de siempre y el jardín donde empezó todo.",
    "WORLD_PREVIEW_{}_UNLOCK_DESCRIPTION": "Completa todos los mundos para volver a los orígenes",
    "WORLD_PREVIEW_{}_HIGHLIGHT_COUNT": str(V.LEVELS),
    "WORLD_PREVIEW_TEASER_{}": "¡32 días en el primer jardín!\n¡Las plantas y los zombis del primer juego!\n¡Supervivencia: Infinita!",
    "{}_LEVEL_NAME": "Los orígenes - Día {LEVEL_NUMBER}",
    "PLAYERS_TRIP_TO_{}": "¡Tu viaje a los orígenes!",
    "AWARD_SCREEN_WORLDKEY_{}_TITLE": "Llave de los orígenes",
    "AWARD_SCREEN_WORLDKEY_{}": "Obtuviste acceso a los orígenes.",
    "AWARD_SCREEN_WORLDTROPHY_{}_TITLE": "Trofeo de los orígenes",
    "AWARD_SCREEN_WORLDTROPHY_{}": "¡Has vuelto a donde empezó todo!",
    "{}_DANGER_ROOM_NAME": "Supervivencia: Infinita",
    "DANGER_ROOM_{}_LEVEL_NAME": "Supervivencia: Infinita - Nivel {LEVEL_NUMBER}",
    "DANGER_ROOM_{}_TITLE_WELCOME": "¡Te damos la bienvenida a Supervivencia: Infinita!",
    "ADVICE_DANGER_ROOM_{}_UNLOCKED": "¡Ya disponible Supervivencia: Infinita!",
    # The first visit waits for these lines: without them the card table never deals.
    "NARRATIVE_DANGER_ROOM_INTRO_{}_1": "{NPC_ENTER:crazydave}{SAY}¡Hola, vecino! ¡Bienvenido a Supervivencia: Infinita!",
    "NARRATIVE_DANGER_ROOM_INTRO_{}_2": "{PLAYFUL}¡Es la piscina de siempre, con los zombis de siempre... pero no se acaban NUNCA!",
}
CAST = {  # new zombie: (PvZ 2 type it behaves like, changes to its properties, name)
    "classic": ("tutorial", {}, "Zombi"),
    "classic_flag": ("tutorial_flag", {}, "Zombi abanderado"),
    "classic_cone": ("tutorial_armor1", {}, "Zombi caracono"),
    "classic_bucket": ("tutorial_armor2", {}, "Zombi caracubo"),
    "classic_door": ("tutorial_armor2", {"ZombieArmorProps": ["RTID(ClassicDoor@ArmorTypes)"]}, "Zombi con puerta mosquitera"),
    "classic_football": ("tutorial_armor2", {"ZombieArmorProps": ["RTID(ClassicHelmet@ArmorTypes)"], "Speed": 0.37, "WavePointCost": 700, "Weight": 3500}, "Zombi de fútbol"),
    "classic_newspaper": ("modern_newspaper", {}, "Zombi del periódico"),
    "classic_imp": ("tutorial_imp", {}, "Zombidito"),
    "classic_gargantuar": ("tutorial_gargantuar", {"ImpType": "classic_imp"}, "Gargantuar"),
}
ARMOUR = {"ClassicDoor": ("door", 1100.0), "ClassicHelmet": ("football", 1400.0)}


class Obb:
    def __init__(self, path: Path) -> None:
        self.f = path.open("rb")
        self.packages: dict[str, bytes] = {}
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

    def data(self, name: str) -> dict:
        """One of the game's data files, PACKAGES\\<name>.RTON, decoded."""
        if not self.packages:
            entries, _, offset, header = self.group("Packages")
            whole = self._part(offset, u32(header, 0x18), u32(header, 0x1C) or u32(header, 0x20))
            self.packages = {e.upper(): whole[at:at + size] for e, kind, at, size in entries if kind == 0}
        reader = rton_dump.Reader(self.packages[f"PACKAGES\\{name}.RTON".upper()])
        if reader.take(4) != b"RTON" or u32(reader.take(4), 0) != 1:
            raise ValueError(f"{name} is not RTON 1")
        return rton_dump.obj(reader)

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
    # Levels with a lawn of the first game: the engine brings the camera closer in them.
    (folder / "camera.txt").write_text("\n".join([*V.FILE, V.ENDLESS]) + "\n", encoding="utf-8")


def world_map(obb: Obb) -> tuple[dict, dict]:
    worlds, data = obb.data("worldmaplist"), obb.data("worldmapdata")
    listed = worlds["objects"][0]["objdata"]["MapList"]
    row = copy.deepcopy(next(m for m in listed if m["MapName"] == "modern"))
    row.update(MapName=V.WORLD, UnlockedFrom="", EntryPoint=f"{V.WORLD}_level_1", Difficulty=SCORCHED, LastLevel=[V.FILE[-1]],
               PreviewEventPanel="IMAGE_BACKGROUNDS_BACKGROUND_LOD_BIRTHDAY_TEXTURE", PreviewResGroup="DelayLoad_Background_FrontLawn_Birthday")
    row["WorldResources"]["ID"] = 12
    listed.append(row)
    inside = copy.deepcopy([o for o in data["objects"] if o["objdata"].get("m_worldName") == "modern"][-1])
    inside["uid"] = "2.0.0e13e13a"
    d = inside["objdata"]
    where = {e["m_name"]: e["m_position"] for e in d["m_eventList"]}
    d.update(m_worldName=V.WORLD, m_worldId=13, m_resGroupID=12, m_eventList=[])

    def node(name: str, file: str, at: dict, after: str | None, text: str, kind: str) -> None:
        n = {"m_position": at, "m_eventType": "level", "m_eventSubType": "none", "m_name": name, "m_dataString": file}
        if after:
            n["m_unlockedFrom"] = after
            if kind != "endless":
                n["m_parentEvent"] = after
        n.update(m_displayText=text, m_worldMapTutorialVisibleWhen="unlocked", m_levelNodeType="normal" if kind == "endless" else kind,
                 m_eventId=str(len(d["m_eventList"]) + 1))
        d["m_eventList"].append(n)

    for day, file in enumerate(V.FILE, 1):
        kind = "boss" if day == V.BOSS else "miniboss" if day == V.MINI else "minigame" if day in V.BELT else "normal"
        at = dict(where[f"modern_level_{day}"])
        if kind == "boss":
            at["x"] += 200.0                       # his castle is wide, to the left of the place
        node(f"{V.WORLD}_level_{day}", file, at, f"{V.WORLD}_level_{day - 1}" if day > 1 else None, str(day), kind)
    at = where[f"modern_level_{V.MINI}"]
    node(f"{V.WORLD}_level_danger_room", V.ENDLESS, {"x": at["x"] + 174.0, "y": at["y"] - 195.0}, f"{V.WORLD}_level_{V.MINI}", "10013", "endless")
    data["objects"].append(inside)
    return worlds, data


def by_alias(root: dict) -> dict[str, dict]:
    return {o["aliases"][0]: o for o in root["objects"] if o.get("aliases")}


def cast(obb: Obb) -> dict[str, dict]:
    """The game's type lists with the first game's plants and zombies added at the end."""
    from last_world_package import PLANT_GROUP, ZOMBIE_GROUP, pop_of
    out = {n: obb.data(n) for n in ("zombietypes", "zombieproperties", "armortypes", "planttypes", "plantlevels")}
    at = {n: by_alias(root) for n, root in out.items()}

    def add(where: str, like: str, alias: str, **changes) -> None:
        new = copy.deepcopy({k: v for k, v in at[where][like].items() if not k.startswith("#")})
        new["aliases"] = [alias]
        new["objdata"].update(changes)
        out[where]["objects"].append(new)

    for alias, (layer, health) in ARMOUR.items():
        add("armortypes", "BucketDefault", alias, BaseHealth=health, ArmorLayers=[f"zombie_armor_{layer}_{s}" for s in ("norm", "damage_01", "damage_02")])
    number = max(o["objdata"].get("IntegerID", 0) for o in out["zombietypes"]["objects"] if "objdata" in o)
    for name, (like, changes, _) in CAST.items():
        number += 1
        old = at["zombietypes"][like]["objdata"]
        source = old["Properties"][5:].split("@")[0]
        sheet = "Classic" + name.replace("classic", "").replace("_", " ").title().replace(" ", "") + "Default"
        add("zombieproperties", source, sheet, **changes)
        group = ZOMBIE_GROUP[name]
        rest = [g for g in old["ResourceGroups"][1:] if g != "ZombieTutorialImpGroup"] + ([ZOMBIE_GROUP["classic_imp"]] if name == "classic_gargantuar" else [])
        add("zombietypes", like, name, TypeName=name, IntegerID=number, Properties=f"RTID({sheet}@ZombieProperties)", ResourceGroups=[group, *rest],
            PopAnim=pop_of(name), HomeWorld="tutorial")
    number = max(o["objdata"].get("IntegerID", 0) for o in out["planttypes"]["objects"] if "objdata" in o)
    for kind, group in PLANT_GROUP.items():
        number += 1
        name = "classic_" + kind
        old = at["planttypes"][kind]["objdata"]
        add("planttypes", kind, name, TypeName=name, IntegerID=number, PlantResourceGroups=[group, *old["PlantResourceGroups"][1:]],
            PlantPreviewResourceGroups=[group], PopAnim=pop_of(name), HomeWorld="tutorial")
        if kind in at["plantlevels"]:
            add("plantlevels", kind, name)
    return out


def main() -> int:
    if len(sys.argv) not in (4, 5):
        print(__doc__)
        return 2
    obb, pak, out = Obb(Path(sys.argv[1])), art.Pak(Path(sys.argv[2])), Path(sys.argv[3])
    (out / "levels").mkdir(parents=True, exist_ok=True)
    from last_world_lawns import LAWNS
    files = dict(zip(("worldmaplist", "worldmapdata"), world_map(obb)))
    rift = obb.data("worldmaplist_utility")
    rift["objects"][0]["objdata"]["MapList"] = []  # the closed rift gives its place to the open one
    files["worldmaplist_utility"] = rift
    strings = obb.data("lawnstrings-es-es")
    values = strings["objects"][0]["objdata"]["LocStringValues"]
    present = dict(zip(values[::2], values[1::2]))
    texts = {name.replace("{}", V.WORLD.upper()): text for name, text in TEXT.items()}
    texts |= {f"ZOMBIE_{name.upper()}": spec[2] for name, spec in CAST.items()}
    from last_world_package import PLANT_GROUP
    texts |= {f"CLASSIC_{kind.upper()}": present.get(kind.upper(), kind) for kind in PLANT_GROUP}
    for name, text in texts.items():
        if name in present:
            raise ValueError(f"{name} already exists in the game")
        values += [name, text]
    files["lawnstrings-es-es"] = strings
    files |= cast(obb)
    kinds = [o["objdata"]["TypeName"] for o in files["planttypes"]["objects"] if "TypeName" in o.get("objdata", {})]
    files["propertysheets"] = V.endless_rules(obb.data("propertysheets"), kinds)
    model = by_alias(obb.data("levelmodules"))["BirthdayStage"]["objdata"]
    stages = {kind: V.stage(model, kind, spec[4], spec[5]) for kind, spec in LAWNS.items()}
    for day, file in enumerate(V.FILE, 1):
        files[f"levels/{file}"] = V.level(day, stages[V.area(day)])
    files[f"levels/{V.ENDLESS}"] = V.endless(obb.data("levels\\modern_dangerroom"), stages["pool"])
    for name, root in files.items():
        (out / f"{name}.rton").write_bytes(rton_write.encode(root))
    pictures(obb, pak, out)
    print(f"{len(files)} data files and {len(list((out / 'textures').glob('*.png')))} pictures in {out}")
    if len(sys.argv) == 5:
        from last_world_package import build
        build(Path(sys.argv[1]), Path(sys.argv[4]), pak)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
