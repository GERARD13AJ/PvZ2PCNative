"""Put the cast and lawns of the first game into a private copy of the PvZ 2 package.

The pictures go into groups 13.5.2 ships and only old events used (piñatas,
birthday zombies, event lawns), so every other world keeps its own art.
"""
from __future__ import annotations

import re
from pathlib import Path

from PIL import Image

import infinite_world
import last_world_anim as L
import last_world_boss
import last_world_cards
import last_world_cast as C
import last_world_lawns
import last_world_mowers
import minigames
import rton_write
import last_world_levels as V
import popanim
from last_world_art import bleed
from rsb_patch import Package

BIRTHDAY = "ZombieTutorialBirthdayGroup"
SPARE = ["Free", "Sun", "Ice", "Nuts", "Greens", "Fruit", "Electricity", "Mushrooms", "Fire", "Explosives", "Zomboss", "Premiummint", "LawnLegends", "Sportzball",
         "FoodFight", "Bigbeach", "Feastivus", "LawnOfDoom", "Mgp", "Tombtangler", "Harvest", "Carnival", "Birthdayz", "LunarNewYear", "Roman", "Springening",
         "Summernights", "Valenbrainz", "Zcorp"]
ZOMBIE_GROUP = {"classic": BIRTHDAY, "classic_flag": BIRTHDAY, "classic_cone": BIRTHDAY, "classic_bucket": BIRTHDAY, "classic_gargantuar": "PrizePinataExplosives",
                "classic_door": "PrizePinataFire", "classic_football": "PrizePinataZomboss", "classic_newspaper": "PrizePinataPremiummint",
                "classic_imp": "PrizePinataMushrooms", "classic_zomboss": "PrizePinataZcorp", "classic_dancer": "PrizePinataEnchantmint",
                "classic_backupdancer": "PrizePinataArmamint"}
# Zombies of old online events: no level, arena or Penny's quest of 13.5.2 has them.
OLD = {f"Zombie{group}Group": f"POPANIM_ZOMBIE_{pop}" for group, pop in {
    "HolidayImp": "ZOMBIE_HOLIDAY_IMP", "Halloween": "HALLOWEEN_ZOMBIE_BASIC", "HalloweenFlag": "HALLOWEEN_ZOMBIE_BASIC_FLAG", "HalloweenGargantuar": "HALLOWEEN_GARGANTUAR",
    "HalloweenImp": "HALLOWEEN_IMP", "FoodFightChefster": "ZOMBIE_CHEFSTER", "FeastivusGargantuar": "FEASTIVUS_GARGANTUAR", "EgyptCamelHoliday": "ZOMBIE_EGYPT_CAMEL_HOLIDAY",
    "PirateSwashbucklerHoliday": "ZOMBIE_SWASHBUCKLER_HOLIDAY", "Nutcracker": "ZOMBIE_NUTCRACKER", "ValentinesGargantuar": "VALENTINES_GARGANTUAR",
    "ValentinesImp": "ZOMBIE_VALENTINES_IMP", "EgyptPharaohBirthday": "ZOMBIE_EGYPT_SARCOPHAGUS_BIRTHDAY", "BirthdayJester": "ZOMBIE_JESTER_BIRTHDAY",
    "FutureJetpackBirthday": "ZOMBIE_FUTURE_JETPACK_BASIC_HOLIDAY", "BigHeadAllStar": "ZOMBIE_BIGHEAD_ALLSTAR", "BigHeadBalloon": "ZOMBIE_BIGHEAD_BALLOON",
    "BigHeadNewspaper": "ZOMBIE_BIGHEAD_NEWSPAPER", "BigHeadSuperfan": "ZOMBIE_BIGHEAD_SUPERFAN", "BigHeadFlag": "ZOMBIE_BIGHEAD_FLAG",
    "BigHeadGargantuar": "ZOMBIE_BIGHEAD_GARGANTUAR", "BigHeadImp": "ZOMBIE_BIGHEAD_IMP", "BigHeadBasic": "ZOMBIE_BIGHEAD", "LNYSuperfanImp": "LNY_SUPERFAN_ZOMBIE",
    "LNYDragonWall": "LNY_WALL_ZOMBIE", "SportzballBasic": "ZOMBIE_SPORTZBALL_BUCKETHEAD", "SportzballBalloon": "ZOMBIE_SPORTZBALL_BALLOON"}.items()}
# Old piñata groups of the power mints that no level, arena or quest of 13.5.2 has: the dancing zombie and its backups.
EXTRA = ["PrizePinataEnchantmint", "PrizePinataArmamint"]
_left = [f"PrizePinata{n}" for n in SPARE if f"PrizePinata{n}" not in ZOMBIE_GROUP.values()] + list(OLD) + EXTRA
if len(_left) < len(C.PLANT):
    raise ValueError(f"{len(C.PLANT)} plants and only {len(_left)} free groups")
PLANT_GROUP = dict(zip(C.PLANT, _left))
FED_GROUP = dict(zip(C.BETTER, (g for g in _left[len(C.PLANT):] if g != C.COB[0])))
if len(FED_GROUP) < len(C.BETTER):
    raise ValueError("the fed plants do not have a group each")
if C.COB[0] not in _left[len(C.PLANT):]:
    raise ValueError("the cob has no group of its own")
MAKE = {"classic_door": lambda pak: C.basic(pak, "door"), "classic_football": C.football, "classic_newspaper": C.newspaper, "classic_imp": C.imp,
        "classic_gargantuar": C.gargantuar, "classic_dancer": C.dancer, "classic_backupdancer": C.backup}
PACKET = "IMAGE_UI_PACKETS_"


def pop_of(name: str) -> str:
    """The animation id a new type uses: the one its borrowed group already has."""
    if name in ("classic", "classic_cone", "classic_bucket"):
        return "POPANIM_ZOMBIE_ZOMBIE_TUTORIAL_BIRTHDAY"
    if name == "classic_flag":
        return "POPANIM_ZOMBIE_ZOMBIE_TUTORIAL_FLAG_BIRTHDAY"
    return POPS[ZOMBIE_GROUP.get(name) or FED_GROUP.get(name[len("classic_"):].removesuffix("_fed") if name.endswith("_fed") else "") or PLANT_GROUP[name[len("classic_"):]]]


ODD = {"LawnOfDoom": "LAWN_OF_DOOM", "LunarNewYear": "LUNAR_NEW_YEAR", "Roman": "ROMAN_WORLD"}
POPS = {f"PrizePinata{n}": f"POPANIM_EFFECTS_PRIZE_PINATA_{ODD.get(n, n.upper())}" for n in SPARE} | OLD | {n: f"POPANIM_EFFECTS_PRIZE_PINATA_{n.removeprefix('PrizePinata').upper()}" for n in EXTRA}


def install(pkg: Package, group: str, anims: dict[str, L.Anim]) -> None:
    """anims: {POPANIM id of that group: animation}."""
    ids = [r["id"] for r in pkg.resources(f"{group}_768") if r["id"].startswith("IMAGE_") and "parent" in r]
    files, taken = {}, 0
    for n in range(len(ids), sum(len(a.pictures) for a in anims.values())):     # more pictures than the group had
        ids.append(f"IMAGE_CLASSIC_{group.upper()}_{n}")
        for q in (768, 1536):
            like = next(r for r in pkg.resources(f"{group}_{q}") if r["id"] == ids[0])
            pkg.add(f"{group}_{q}", {**like, "id": ids[-1], "path": f"{like['path']}_{n}"})
    names = {r["id"]: r["path"].lower() for r in pkg.resources(f"{group}_Common")}
    entries = {e[0].lower(): e[0] for e in pkg.original.group(f"{group}_Common")[0]}
    for pop, a in anims.items():
        mine = ids[taken:taken + len(a.pictures)]
        taken += len(a.pictures)
        files[entries[names[pop]]] = popanim.build(a.pam(mine))
    pkg.replace(f"{group}_Common", files)
    for q in (768, 1536):
        width = 256
        while True:
            try:
                sheet, cells = L.atlas(list(anims.values()), q, width, bleed)
            except ValueError:
                sheet = None
            if sheet is not None and sheet.height <= width:
                break
            width *= 2
        records = {r["id"]: r for r in pkg.resources(f"{group}_{q}")}
        sheet_record = next(r for r in records.values() if r["id"].startswith("ATLASIMAGE_"))
        sheet_record["width"], sheet_record["height"] = sheet.size
        for rid, (x, y, w, h) in zip(ids, [c for some in cells for c in some]):
            records[rid].update(x=0, y=0, ax=x, ay=y, aw=w, ah=h)
        pkg.replace(f"{group}_{q}", texture=(*sheet.size, sheet.tobytes()))


def timing(pkg: Package, kinds: dict[str, dict], kind: str) -> list[tuple[str, int, dict]]:
    """(label, frames, commands) of the PvZ 2 plant, read from the original package."""
    group = f"{kinds[kind]['PlantResourceGroups'][0]}_Common"
    path = next(r["path"] for r in pkg.resources(group) if r["id"] == kinds[kind]["PopAnim"])
    frames = popanim.parse(pkg.file(group, path))["main"]["frames"]
    starts = [i for i, f in enumerate(frames) if "label" in f] + [len(frames)]
    return [(frames[a]["label"], b - a, {i - a: frames[i]["commands"] for i in range(a, b) if "commands" in frames[i]}) for a, b in zip(starts, starts[1:])]


def packets(pkg: Package, plants: dict[str, L.Anim]) -> None:
    """Seed packet pictures, in new rows under the game's own packets."""
    for q in (768, 1536):
        group, s = f"UI_SeedPackets_{q}", q / 1200
        fmt, w, h, data = pkg.original.atlas(group)
        if fmt != 0:
            raise ValueError(f"{group}: unexpected format {fmt}")
        record = next(r for r in pkg.resources(group) if r["id"].startswith("ATLASIMAGE_"))
        sheet = Image.new("RGBA", (w, h + h // 4), (0, 0, 0, 0))
        sheet.paste(Image.frombytes("RGBA", (w, h), data), (0, 0))
        record["width"], record["height"] = sheet.size
        x, y, tall = 1, h + 1, round(106 * s)
        for kind, a in plants.items():
            icon = L.still(a, 2.0)
            k = min(tall / icon.height, 140 * s / icon.width)
            icon = bleed(icon.resize((round(icon.width * k), round(icon.height * k)), Image.LANCZOS))
            if x + icon.width + 1 > w:
                x, y = 1, y + tall + 2
            if y + tall > sheet.height:
                raise ValueError(f"{group}: no room for the packet of {kind}")
            sheet.paste(icon, (x, y))
            name = f"{PACKET}CLASSIC_{kind.upper()}"
            pkg.add(group, {"type": 1, "width": 0, "height": 0, "x": round(100 - icon.width / s / 2), "y": round(135 - icon.height / s), "ax": x, "ay": y,
                            "aw": icon.width, "ah": icon.height, "cols": 1, "rows": 1, "flags": (0, 1, 1), "id": name,
                            "path": f"images\\{q}\\initial\\UI\\packets\\classic_{kind}", "parent": record["id"]})
            x += icon.width + 2
        pkg.replace(group, texture=(*sheet.size, sheet.tobytes()))


def build(source: Path, copy: Path, pak) -> None:
    pkg = Package(source, copy)
    install(pkg, BIRTHDAY, {pop_of("classic"): C.basic(pak), pop_of("classic_flag"): C.basic(pak, "flag")})
    for name, make in MAKE.items():
        install(pkg, ZOMBIE_GROUP[name], {pop_of(name): make(pak)})
    like = pkg.original.group("ZombieFutureZombossGroup_Common")[0]
    like = popanim.parse(pkg.file("ZombieFutureZombossGroup_Common", next(e[0] for e in like if e[0].upper().endswith(".PAM"))))
    install(pkg, ZOMBIE_GROUP["classic_zomboss"], {pop_of("classic_zomboss"): last_world_boss.boss(pak, last_world_boss.model(like))})
    kinds = {o["objdata"]["TypeName"]: o["objdata"] for o in pkg.original.data("planttypes")["objects"] if "TypeName" in o.get("objdata", {})}
    plants = {}
    for kind, group in PLANT_GROUP.items():
        plants[kind] = C.plant(pak, kind, timing(pkg, kinds, C.LIKE.get(kind, kind)))
        install(pkg, group, {pop_of("classic_" + kind): plants[kind]})
        if kind in FED_GROUP:
            install(pkg, FED_GROUP[kind], {pop_of(f"classic_{kind}_fed"): C.plant(pak, kind, timing(pkg, kinds, C.LIKE.get(kind, kind)), fed=True)})
    install(pkg, C.COB[0], {C.COB[1]: C.cob(pak)})
    packets(pkg, plants)
    last_world_cards.places(pkg)
    last_world_mowers.install(pkg, pak)
    for kind in last_world_lawns.LAWNS:
        last_world_lawns.install(pkg, pak, kind)
    # The places of the endless zone and of the boss on the map, and the plate with the endless
    # level, are pictures with the world's name, and the map waits for the first one to open.
    # Ours are the ones of the map the island was taken from.
    for group, kind in (("NonPVR_Common", "POPANIM_WORLDMAP_DANGER_NODE_"), ("NonPVR_768", "IMAGE_WORLDMAP_DANGER_LEVEL_"),
                        ("NonPVR_1536", "IMAGE_WORLDMAP_DANGER_LEVEL_"), ("Common", "POPANIM_WORLDMAP_ZOMBOSS_NODE_")):
        group = "WorldMap_Modern_" + group
        same = next(r for r in pkg.resources(group) if r["id"] == kind + "MODERN")
        pkg.add(group, {**same, "id": kind + V.WORLD.upper()})
    # The infinite world's island, in free room of the same atlases; the engine paints it (patches.txt).
    from build_last_world import INFINITE_AT, ISLAND
    for q, (x, y) in INFINITE_AT.items():
        same = next(r for r in pkg.resources(f"UI_Universe_{q}") if r["id"] == ISLAND)
        name = infinite_world.WORLD
        if "twister" not in same["path"].lower():
            raise ValueError(f"{ISLAND}: unexpected path {same['path']}")
        pkg.add(f"UI_Universe_{q}", {**same, "id": ISLAND.replace("TWISTER", name.upper()), "ax": x, "ay": y, "path": re.sub("twister", name, same["path"], flags=re.I)})
    # The levels of the new world get names of their own; the minigames, the menu the game no longer opens.
    more = {f"PACKAGES\\{name}.RTON": rton_write.encode(root) for name, root in minigames.files(pkg.original.data).items()}
    entries = {e[0].upper(): e[0] for e in pkg.original.group("Packages")[0]}
    pkg.replace("Packages", {entries[name.upper()]: data for name, data in more.items()}, names={f"PACKAGES\\LEVELS\\{old}.RTON".upper(): f"PACKAGES\\LEVELS\\{new}.RTON".upper() for old, new in zip([*V.SPARE, V.ENDLESS_SPARE], [*V.FILE, V.ENDLESS])})
    pkg.close()
    print(f"{len(MAKE) + 5} zombies, {len(plants)} plants and {len(last_world_lawns.LAWNS)} lawns in {copy}")
