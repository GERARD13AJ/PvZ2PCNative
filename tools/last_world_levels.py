"""The 32 days and the endless zone of LOS ORÍGENES.

A normal PvZ 2 world has 32 days, a Gargantuar on day 16, a boss on day 32 and an
endless zone on the way. The days walk through the first game: front yard, night,
pool, fog and roof, with its plants coming one by one. The endless zone is its
"Survival: Endless", at the pool, and opens half way, after day 16.

The "fog" days are only the first game's fifth area, the pool at night: PvZ 2 has no fog
of its own to use (just one plant's effect), so nothing hides the zombies yet.
"""
from __future__ import annotations

import random

WORLD = "twister"
# The game only opens a level whose name its own package has, so last_world_package renames
# in the private package copy these tests of the makers, which no world, quest or code names.
# (pirate26, cowboy26, modern35 and the like are not free: they are the expansion quests.)
FILE = [f"{WORLD}{n}" for n in range(1, 33)]
SPARE = ["dev\\dark_s3_spawnergiftmystery", "dev\\dark_s2_dark18", "dev\\dark_s2_dark8"] \
    + [f"archive\\epicquest_zombiescaling_easy_{n:02}" for n in range(2, 10)] + [f"archive\\epicquest_zombiescaling_hard_{n:02}" for n in range(2, 10)] \
    + ["dev\\jousttest2", "dev\\jousttest3"] + [f"dev\\plantinclusiontest_{n:02}" for n in range(2, 7)] \
    + [f"dev\\reprise_proto{n}" for n in range(2, 6)] + ["dev\\riftdifficultytest2", "dev\\riftdifficultytest3"]
# The map takes a level for an endless zone by "dangerroom" in its file's name; it comes from a spare one too.
ENDLESS, ENDLESS_SPARE = "modern_dangerroom2", "dark30"
RULES = WORLD.title() + "DangerRoomProps"   # the game puts this name together from the world's
LEVELS = len(FILE)
MINI, BOSS = 16, 32
AREAS = [(7, "day"), (14, "night"), (20, "pool"), (26, "fog"), (31, "roof"), (32, "boss")]
SUNLESS = ("night", "fog", "boss")
FOG = {21: 3, 22: 4, 23: 4, 24: 4, 25: 5, 26: 5}  # columns, as in 4-1 to 4-9 of the first game
# The first game's own order (1-1 to 5-9, two days in one where its 49 rewards do not fit in 32).
NEW = {1: "peashooter", 2: "sunflower", 3: "cherry_bomb", 4: "wallnut", 5: "potatomine", 6: "snowpea", 7: "chomper repeater",
       8: "puffshroom sunshroom", 9: "fumeshroom", 10: "gravebuster", 11: "hypnoshroom", 12: "scaredyshroom", 13: "iceshroom", 14: "doomshroom",
       15: "lilypad squash", 16: "threepeater", 17: "tanglekelp", 18: "jalapeno", 19: "spikeweed torchwood", 20: "tallnut",
       21: "seashroom", 22: "cactus", 23: "blover", 24: "splitpea", 25: "starfruit pumpkin", 26: "magnetshroom",
       27: "flowerpot cabbagepult", 28: "kernelpult", 29: "garlic", 31: "marigold melonpult"}
FROM = {"c": 3, "b": 5, "d": 9, "n": 11, "f": 13, "i": 17, "G": 23}      # first day of each zombie
COST = {"z": 1, "c": 2, "b": 4, "d": 4, "n": 3, "f": 7, "i": 1, "G": 16}
ZOMBIE = {"z": "classic", "c": "classic_cone", "b": "classic_bucket", "d": "classic_door", "n": "classic_newspaper", "f": "classic_football",
          "i": "classic_imp", "G": "classic_gargantuar", "F": "classic_flag"}
BELT = {  # days where plants come on a conveyor belt
    5: "wallnut*10 potatomine*5 cherry_bomb*3 peashooter*8",
    10: "puffshroom*12 fumeshroom*9 gravebuster*5 wallnut*5 cherry_bomb*3",
    14: "fumeshroom*9 scaredyshroom*7 puffshroom*7 gravebuster*4 hypnoshroom*4 iceshroom*4 doomshroom*3 wallnut*5",
    16: "lilypad*9 threepeater*9 repeater*8 snowpea*6 squash*8 cherry_bomb*7 wallnut*6",
    19: "lilypad*8 torchwood*5 repeater*9 threepeater*7 spikeweed*6 tanglekelp*4 jalapeno*4 squash*4",
    24: "lilypad*9 splitpea*10 cactus*8 seashroom*6 fumeshroom*6 tallnut*5 jalapeno*4 blover*2",
    30: "flowerpot*16 cabbagepult*10 kernelpult*9 squash*6 jalapeno*5 tallnut*5 pumpkin*4 garlic*4",
    32: "flowerpot*22 cabbagepult*12 kernelpult*9 melonpult*12 jalapeno*9 iceshroom*7",
}
GRAVES = {8: 2, 9: 3, 10: 5, 11: 4, 12: 5, 13: 5, 14: 6}      # the first game's night
SHOOT = "melonpult starfruit threepeater repeater snowpea splitpea cabbagepult kernelpult cactus peashooter".split()
SHOOT_DARK = "fumeshroom scaredyshroom puffshroom".split()      # mushrooms sleep by day in the first game
HELP = "tallnut torchwood squash jalapeno cherry_bomb pumpkin spikeweed chomper wallnut potatomine".split()
SHROOMS = "puffshroom sunshroom fumeshroom hypnoshroom scaredyshroom iceshroom doomshroom seashroom magnetshroom".split()
WATER = ("pool", "fog")
POTS = ("roof", "boss")                          # nothing grows on tiles
POTTED = {27: 5}                                 # columns that already have one: five in 5-1, three later
SWIM = "zcbF"


def area(day: int) -> str:
    return next(name for last, name in AREAS if day <= last)


def seeds(day: int) -> list[str]:
    """Up to eight packets among what the first game has given by that day; always the newest."""
    where, new = area(day), NEW.get(day, "").split()
    dark = where in SUNLESS
    known = [p for d in sorted(NEW) if d <= day for p in NEW[d].split() if dark or p not in SHROOMS or p in new]
    pick = ["sunshroom" if dark else "sunflower"] + (["lilypad"] if where in WATER else ["flowerpot"] if where in POTS else []) + new + (["gravebuster"] if where == "night" else [])
    if where == "roof":                            # what is lobbed goes over the slope
        pick += ["melonpult", "cabbagepult", "kernelpult"]
    if dark:
        pick += SHOOT_DARK[:1 if where == "fog" else 3]
    pick += [p for p in SHOOT if p in known][:2] + [p for p in HELP if p in known][:3]
    pick += list(reversed(known))
    useless = (("tanglekelp", "seashroom", "lilypad") if where not in WATER else ()) + (("spikeweed", "spikerock") if where in POTS else ("flowerpot",))
    return [p for p in dict.fromkeys(pick) if p in known and p not in useless and (p != "gravebuster" or where == "night")][:8]


def waves(day: int) -> list[str]:
    if day <= 2:                                   # one peashooter, and then one sunflower: the first game's first two
        return [["z", "z", "z", "zz", "Fz"], ["z", "z", "zz", "zz", "Fzzz"]][day - 1]
    rnd = random.Random(1000 + day)
    pool = ["z"] + [z for z in FROM if FROM[z] <= day]
    count, every = 5 + day // 3 if day < 16 else 10 + day // 5, 5 if day > 4 else 3
    count = max(every * 2, count // every * every)
    out = []
    for w in range(1, count + 1):
        points = 1 + (w - 1) * (0.55 + day * 0.075)
        flag = w % every == 0
        points = points * 1.7 + 2 if flag else points
        wave = "F" if flag else ""
        fresh = [z for z in pool if FROM.get(z) == day]
        if fresh and w == count // 2:
            wave, points = wave + fresh[0], points - COST[fresh[0]]
        while points >= 1 and len(wave) < 22:
            z = rnd.choices(pool, [1 + 3 * (COST[z] <= points / 2) for z in pool])[0]
            if COST[z] <= points and not (z == "G" and wave.count("G") >= 2):
                wave, points = wave + z, points - COST[z]
            elif points < 2:
                wave, points = wave + "z", points - 1
        out.append(wave)
    if day == MINI:
        out = ["z", "zc", "G", "cb", "Fzzcbf", "Gz", "bnn", "cbd", "Gf", "FzzccbG", "GG", "bbnf", "Gcci", "GGi", "FzccbbGGf"]
    return out


def obj(cls: str, data: dict, alias: str = "") -> dict:
    return ({"aliases": [alias]} if alias else {}) | {"objclass": cls, "objdata": data}


def tide() -> dict:
    """The game's own water, over the whole lawn: the engine leaves it in the pool (mods/first_pool.cpp)."""
    return obj("TideProperties", {"ShowTideMarker": False, "StartingWaveLocation": 9}, "Tide")


def stage(source: dict, kind: str, group: str, prefix: str) -> dict:
    data = dict(source)
    group = f"DelayLoad_Background_FrontLawn_{group}"
    data.update(ResourceGroupNames=[group, "Dirt_Spawn_Grass", "AudioTutorial", "AudioModern"], GroupsToUnloadForAds=[group], BackgroundResourceGroup=group,
                BackgroundImagePrefix=prefix, BasicZombieTypeName="classic", FlagZombieTypeName="classic_flag", Armor1ZombieTypeName="classic_cone",
                Armor2ZombieTypeName="classic_bucket")
    return obj("EgyptStageProperties", data, "Stage")


def comes(day: int, wave: int, place: int, z: str) -> dict:
    """One zombie of a wave. Only some know how to swim in the first game: the others keep to the grass."""
    kind = {"Type": f"RTID({ZOMBIE[z]}@ZombieTypes)"}
    if area(day) in WATER and z not in SWIM:
        kind["Row"] = "1245"[(day * 7 + wave * 3 + place * 5 + place // 4) % 4]
    return kind


def level(day: int, the_stage: dict, mowers: dict) -> dict:
    boss, sunless = day == BOSS, area(day) in SUNLESS
    head = {"Description": f"[PLAYERS_TRIP_TO_{WORLD.upper()}]", "LevelNumber": day, "Loot": "RTID(DefaultLoot@LevelModules)", "Name": f"[{WORLD.upper()}_LEVEL_NAME]",
            "NormalPresentTable": "egypt_normal_01", "ShinyPresentTable": "egypt_shiny_01", "StageModule": "RTID(Stage@CurrentLevel)"}
    modules = ["ZombossIntro@LevelModules" if boss else "StandardIntro@LevelModules", "Mowers@CurrentLevel"]
    objects = [obj("LevelDefinition", head), the_stage, mowers]
    if area(day) in WATER:
        modules.append("Tide@CurrentLevel")
        objects.append(tide())
    if area(day) in POTS:
        modules.append("Pots@CurrentLevel")
        objects.append(obj("InitialPlantProperties", {"InitialPlantPlacements": [
            {"GridX": c, "GridY": r, "TypeName": "classic_flowerpot"} for c in range(POTTED.get(day, 3)) for r in range(5)]}, "Pots"))
    if day in GRAVES:
        modules.append("Gravestones@CurrentLevel")
        objects.append(obj("GravestoneProperties", {"GravestoneCount": GRAVES[day], "SpawnColumnStart": 5, "SpawnColumnEnd": 9}, "Gravestones"))
    if day in BELT:
        head["MusicType"] = "MiniGame_A"
        modules.append("ConveyorBelt@CurrentLevel")
        plants = [{"PlantType": "classic_" + p.split("*")[0], "Weight": int(p.split("*")[1])} for p in BELT[day].split()]
        objects.append(obj("ConveyorSeedBankProperties", {
            "DropDelayConditions": [{"Delay": 1 if boss else 2, "MaxPackets": 0}, {"Delay": 2 if boss else 4, "MaxPackets": 4}, {"Delay": 4 if boss else 7, "MaxPackets": 8}],
            "InitialPlantList": plants, "SpeedConditions": [{"MaxPackets": 0, "Speed": 100}]}, "ConveyorBelt"))
    else:
        modules.append("SeedBank@CurrentLevel")
        head["StartingSun"] = 200 if sunless else 100
        if not sunless:
            modules.append("DefaultSunDropper@LevelModules")
        objects.append(obj("SeedBankProperties", {"PresetPlantList": [{"PlantType": "classic_" + p, "Level": -1} for p in seeds(day)], "SelectionMethod": "preset"}, "SeedBank"))
    if boss:
        head.update(VictoryModule="RTID(ZombossVictoryOutro@LevelModules)", SuppressSunSpawn=True, LoadDefaultMusic=False)
        modules.append("ZombossBattle@CurrentLevel")
        objects.append(obj("ZombossBattleModuleProperties", {"ReservedColumnCount": 1, "ZombossDeathColumn": 5, "ZombossDeathRow": 3,
                           "ZombossMechType": "classic_zomboss", "ZombossSpawnGridPosition": {"mX": 6, "mY": 3}}, "ZombossBattle"))
    else:
        modules.append("ZombiesDeadWinCon@LevelModules")
    head["Modules"] = [f"RTID({m})" for m in modules + ["DefaultZombieWinCondition@LevelModules", "NewWaves@CurrentLevel"]]
    objects.append(obj("WaveManagerModuleProperties", {"WaveManagerProps": "RTID(WaveManagerProps@CurrentLevel)"}, "NewWaves"))
    coming = [] if boss else waves(day)
    manager = {"Waves": [[f"RTID(Wave{i}@CurrentLevel)"] for i in range(1, len(coming) + 1)]}
    if coming:
        manager |= {"WaveCount": len(coming), "FlagWaveInterval": next(i for i, w in enumerate(coming, 1) if w[0] == "F")}
    objects.append(obj("WaveManagerProperties", manager, "WaveManagerProps"))
    for i, wave in enumerate(coming, 1):
        objects.append(obj("SpawnZombiesJitteredWaveActionProps", {"Zombies": [comes(day, i, k, z) for k, z in enumerate(wave)]}, f"Wave{i}"))
    return {"#comment": f"{WORLD}{day}", "objects": objects, "version": 1}


def endless(source: dict, the_stage: dict, mowers: dict) -> dict:
    """The game's own endless zone, played with the first game's cast at its pool."""
    root = {**source, "objects": [o for o in source["objects"] if o["objclass"] != "DangerRoomModernDesigner"]}
    for o in root["objects"]:
        d = o["objdata"]
        if o["objclass"] == "LevelDefinition":
            d.update(ForceNextLevel=ENDLESS, Name=f"[DANGER_ROOM_{WORLD.upper()}_LEVEL_NAME]", StageModule="RTID(Stage@CurrentLevel)", StartingSun=150)
            d["Modules"] = [m.replace("ModernMowers@LevelModules", "Mowers@CurrentLevel") for m in d["Modules"]] + ["RTID(Tide@CurrentLevel)"]
        elif o["objclass"] == "DangerRoomModuleProperties":
            d.update(WorldSpecificProperties=f"RTID({RULES}@PropertySheets)", LevelDesigners=["RTID(ModernDangerRoomWaveGenerator@CurrentLevel)"])
        elif o["objclass"] == "SeedBankProperties":
            # Cards only deal plants the save owns, and it owns none of these: they are all
            # there from the start and the cards bring sun, plant food, mowers and powers.
            o["objdata"] = {"SelectionMethod": "preset", "PresetPlantList": [
                {"PlantType": "classic_" + p, "Level": -1} for p in "twinsunflower sunflower lilypad wintermelon repeater torchwood tallnut cherry_bomb".split()]}
        elif o["objclass"] == "DangerRoomJitteredWaveGenerator":
            d["ZombiePool"] = [f"RTID({t}@ZombieTypes)" for z, t in ZOMBIE.items() if z != "F"]
    root["objects"] += [the_stage, mowers, tide()]
    root["#comment"] = f"{WORLD} endless"
    return root


def endless_rules(sheets: dict, plants: list[str]) -> dict:
    """The property sheets with the endless zone's own, that keep the second game's plants out
    of its cards. plants: every plant type the game has."""
    sheets["objects"].append(obj("WorldSpecificDangerRoomProperties", {"StartingPlants": [], "ExcludeList": [p for p in plants if not p.startswith("classic_")]}, RULES))
    next(o for o in sheets["objects"] if o.get("objclass") == "TreasureYetiExcludelistProps")["objdata"]["LevelExcludelist"].append(ENDLESS)
    return sheets
