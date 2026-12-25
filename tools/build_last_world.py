"""Build the last world (LOS ORÍGENES) for PvZ2 13.5.2 from the user's two games.

usage: build_last_world.py GAME.obb PVZ1_main.pak OUTPUT_DIR [PRIVATE_COPY.obb]
       build_last_world.py --infinite GAME.obb OUTPUT_DIR

The second one makes only the infinite world (infinite_world.py), which needs no first game nor copy of the
package. The first one makes both.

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
import io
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
import last_world_boss_anim  # noqa: E402
import last_world_almanac as almanac  # noqa: E402
import infinite_world  # noqa: E402
import last_world_cards as cards  # noqa: E402
import last_world_lawns  # noqa: E402
import last_world_lock  # noqa: E402
import last_world_map  # noqa: E402
import last_world_mowers as mowers  # noqa: E402
import last_world_text as words  # noqa: E402
import minigames  # noqa: E402
from last_world_cast import COB, PLANT  # noqa: E402
from rsb_extract import u32, walk_trie  # noqa: E402
import struct  # noqa: E402

SCORCHED = 6
SPARE = "IMAGE_UI_UNITYDEFAULTS_BORDER"  # UI editor leftover; must match extra_world.cpp
CHILE = "IMAGE_UI_GENERIC_JALAPENO_DIFFICULTY_ICON"
ISLAND = "IMAGE_UI_UNIVERSE_WORLDS_TWISTER"
CAST = {  # new zombie: (PvZ 2 type it behaves like, changes to its properties, name of its own if any)
    "classic": ("tutorial", {}, None),
    "classic_flag": ("tutorial_flag", {}, None),
    "classic_cone": ("tutorial_armor1", {}, None),
    "classic_bucket": ("tutorial_armor2", {}, None),
    "classic_door": ("tutorial_armor2", {"ZombieArmorProps": ["RTID(ClassicDoor@ArmorTypes)"]}, words.DOOR),
    "classic_football": ("tutorial_armor2", {"ZombieArmorProps": ["RTID(ClassicHelmet@ArmorTypes)"], "Speed": 0.37, "WavePointCost": 700, "Weight": 3500}, words.FOOTBALL),
    "classic_newspaper": ("modern_newspaper", {"ZombieArmorProps": ["RTID(ClassicPaper@ArmorTypes)"], "Hitpoints": 190, "Speed": 0.185, "EatDPS": 100,
                                               "EnragedDamageScale": 1, "EnragedSpeedScale": 3}, None),
    "classic_imp": ("tutorial_imp", {}, None),
    "classic_gargantuar": ("tutorial_gargantuar", {"ImpType": "classic_imp", "Hitpoints": 3000}, None),
    "classic_dancer": ("tutorial", {"Hitpoints": 500, "Speed": 0.3}, words.DANCER),
    "classic_backupdancer": ("tutorial", {"Hitpoints": 270, "Speed": 0.3}, words.BACKUPDANCER),
    "classic_zomboss": ("zombossmech_modern_future", {}, words.ZOMBOT),
}
# What the last boss does, in its three stages: the PvZ 2 robot's own actions, but it calls the first game's zombies.
BOSS = [("ZombossFutureSpawn1", "ClassicBossSpawn1", ["classic", "classic_cone", "classic_newspaper", "classic_flag"]),
        ("ZombossFutureSpawn2", "ClassicBossSpawn2", ["classic_cone", "classic_bucket", "classic_newspaper", "classic_door"]),
        ("ZombossFutureSpawn4", "ClassicBossSpawn3", ["classic_cone", "classic_bucket", "classic_door", "classic_football"]),
        ("ZombossFutureSpawn5", "ClassicBossSpawn4", ["classic_bucket", "classic_door", "classic_football", "classic_gargantuar"])]
# Plants of PvZ 2 that change their rules here, where they are the first game's.
TIMES = lambda k: lambda values: [round(v * k, 2) for v in values]  # noqa: E731


def throws(old: str, new: str):
    """The same actions with another projectile."""
    return lambda actions: [{**a, "Projectile": a["Projectile"].replace(f"({old}@", f"({new}@")} if "Projectile" in a else a for a in actions]


def sees(width: int):
    """How far a mushroom sees a zombie is also how far its spores go; a square is 64."""
    return lambda actions: [{**a, "RectTriggerRange": {**a["RectTriggerRange"], "mWidth": width}} for a in actions]


def shield(*better: str):
    """The armour of its Plant Food, which is another blow of the game's: Shield<health>."""
    return lambda names: [f"Shield{dict(zip((8000, 12000, 16000, 20000, 24000), better))[int(n[6:])]}" for n in names]


# Projectiles of our own: (the one it starts from, what changes). The splash of the doom-shroom.
PROJECTILES = {"ClassicMegaMelon": ("MegaMelonDefault", {"BaseDamage": 260, "SplashDamage": 26, "SplashRadius": 3.6}),
               "ClassicWinterMegaMelon": ("WinterMegaMelonDefault", {"BaseDamage": 260, "SplashDamage": 26, "SplashRadius": 3.6}),
               # The cattail's spikes are the cactus's. Those of its Plant Food go straight on: they don't turn after anybody.
               "ClassicTailSpike": ("HomingThistleDefault", {"AttachedPAM": "POPANIM_EFFECTS_T_CACTUS_PROJECTILE", "AttachedPAMOffset": {"x": -100, "y": -100},
                                    "ImpactPAM": "POPANIM_EFFECTS_CACTUS_PROJECTILE_HIT", "ImpactPAMAnimationToPlay": ["animation"]}),
               "ClassicTailSpikeFood": ("HomingThistlePlantfood", {"AttachedPAM": "POPANIM_EFFECTS_CACTUS_PROJECTILE_PLANTFOOD", "AttachedPAMOffset": {"x": -116.5, "y": -100},
                                        "ImpactPAM": "POPANIM_EFFECTS_CACTUS_PROJECTILE_HIT", "ImpactPAMAnimationToPlay": ["animation"], "MaxRotationsPerSecond": 0.0}),
               # The first game's cob: 1800 of damage in three by three (PvZ 2's banana stands 1200).
               "ClassicCob": ("BananaDefault", {"AttachedPAM": COB[1], "ImpactPAM": "POPANIM_EFFECTS_CHERRYBOMB_EXPLOSION_TOP", "ImpactPAMAnimationToPlay": ["explosion"],
                                               "SplashDamage": 1800, "SplashRadius": 1.0}),
               # The cob cannon's once it has been fed: its 150 more come from its sheet of levels.
               "ClassicCobFed": ("BananaDefault", {"AttachedPAM": COB[1], "ImpactPAM": "POPANIM_EFFECTS_CHERRYBOMB_EXPLOSION_TOP", "ImpactPAMAnimationToPlay": ["explosion"],
                                                   "SplashDamage": 1950, "SplashRadius": 1.7})}
# Blows of our own, one for each strength of the one they start from: (its name, how many, what changes).
# The gloom-shroom's Plant Food: half the lawn, five blows in five seconds, and the ground shakes.
POWERS = {"ClassicGloomFoodLvl": ("GloomVinePFDamageLvl", 6, {"RadiusInGridSquareWidths": 4.5, "PopAnimScaleX": 2.8, "PopAnimScaleY": 2.8, "ShakeBoard": {"mX": 3, "mY": 4}}),
          # What it stays with: a square further and a third more of damage.
          "ClassicGloomFedLvl": ("GloomVineNormalDamageLvl", 6, {"RadiusInGridSquareWidths": 2.6, "PopAnimScaleX": 1.6, "PopAnimScaleY": 1.6,
                                 "DamageProps": lambda d: {**d, "BaseDamage": round(d["BaseDamage"] * 1.35)}})}
# Groups with what a plant throws, when it isn't in the ones of the plant it behaves like.
THROWN = {"cattail": ["PlantCactus"], "cobcannon": ["PlantCherryBomb", COB[0]]}
RULES = {
    "lilypad": {"PlantGridType": "water", "PlantsWhichCannotBePlantedOnLilypads": {"List": [f"classic_{p}" for p in (
        "potatomine", "spikeweed", "spikerock", "tanglekelp", "seashroom", "cattail", "lilypad", "gravebuster")], "ListType": "includelist"},
        "LilypadCannotBePlantedOn": {"List": ["classic_tanglekelp", "classic_seashroom", "classic_cattail"], "ListType": "includelist"}},
    # The roof's flower pot: on the ground, under any plant but those that need the soil or water.
    "flowerpot": {"PlantGridType": "ground", "CanLiveOnWaves": False, "PlantsWhichCannotBePlantedOnLilypads": {"List": [f"classic_{p}" for p in (
        "spikeweed", "spikerock", "tanglekelp", "seashroom", "cattail", "lilypad", "gravebuster", "flowerpot")], "ListType": "includelist"},
        "LilypadCannotBePlantedOn": {"List": [f"classic_{p}" for p in PLANT], "ListType": "includelist"}},
    # Every zombie of the lawn frozen as soon as it is planted, and a crater's worth of damage around.
    "iceshroom": {"Cost": 75, "PacketCooldown": 50.0, "Actions": [
        {"Type": "explode", "ExplodeType": "enemy", "CooldownTimeMin": 0, "CooldownTimeMax": 0, "Damage": 20, "ChillDuration": 20.0, "FreezeDuration": 5.0,
         "DieAfterExplode": True, **near} for near in ({}, {"TriggerType": "rect", "RectTriggerRange": {"mX": -96, "mY": -114, "mWidth": 187, "mHeight": 223}})]},
    "doomshroom": {"Cost": 125, "PacketCooldown": 50.0, "Actions": [{"Type": "explode", "ExplodeType": "radius", "ExplodeRadius": 3.6, "Burns": True,
                   "Damage": 1800.0, "TriggerType": "instant", "CooldownTimeMin": 1.0, "CooldownTimeMax": 1.0}]},
    # For coins and nothing else; a dozen of them at once with Plant Food.
    "marigold": {"Cost": 50, "PacketCooldown": 30.0, "PlantFoodCoinsToSpawn": 12},
    # Plant Food as the user wants it (REGISTROS DE PROJECTO/NUTRIENTES_ORIGENES_2026-12-24.md): what the game's own numbers can do.
    # Suns come in fifties (the shroom's, in seventy-fives): 300, 350 and 450; PvZ 2 stops at 250.
    "sunflower": {"PlantFoodSunCount": 6}, "twinsunflower": {"PlantFoodSunCount": 7}, "sunshroom": {"PlantFoodSunCount": 18},
    "repeater": {"PlantFoodDurationSeconds": 20.0, "PlantFoodProjectileCount": 320},           # 16 a second
    "splitpea": {"PlantFoodDurationSeconds": 3.0, "PlantFoodForwardProjectileCount": 100, "PlantFoodBackwardProjectileCount": 200},
    "threepeater": {"PlantFoodDurationSeconds": 4.0}, "scaredyshroom": {"PlantFoodDurationSeconds": 5.0, "PlantFoodProjectileCount": 90},
    "cactus": {"PlantFoodDurationSeconds": 5.0}, "magnetshroom": {"MaxPlantFoodObjects": 25}, "cabbagepult": {"PlantFoodPlayCount": 3},
    "spikeweed": {"PlantFoodDurationSeconds": 6.0, "PlantFoodDPS": 200}, "spikerock": {"PlantFoodDurationSeconds": 6.0, "PlantFoodDPS": 250},
    # The upgrades PvZ 2 never had. The vine it comes from grows over other plants; the shroom needs its own square.
    "gloomshroom": {"MultiPlantLayer": None,
                    "Powers": lambda p: {**p, "List": [{**x, "Props": x["Props"].replace("GloomVinePFDamageLvl", "ClassicGloomFoodLvl")} for x in p["List"]]}},
    "cattail": {"PlantGridType": "water", "CanLiveOnWaves": True, "PlantFoodDurationSeconds": 4.0, "ThistlePlantfoodMinTargets": 24, "ThistleUnaimedOffsetStart": -12,
                "Actions": lambda a: throws("HomingThistlePlantfood", "ClassicTailSpikeFood")(throws("HomingThistleDefault", "ClassicTailSpike")(a))},
    "cobcannon": {"NumPlantfoodRockets": 8, "Actions": throws("BananaDefault", "ClassicCob")},
    "melonpult": {"Actions": throws("MegaMelonDefault", "ClassicMegaMelon")}, "wintermelon": {"Actions": throws("WinterMegaMelonDefault", "ClassicWinterMegaMelon")},
}
# The sheet of levels of the plants whose own would not do. Without one, or with the marigold's, that says it
# has no levels, the game leaves the plant out of the choice before a level and says nothing: no pot, no roof.
# plant: (sheet it starts from, its numbers for the ten levels)
STEPS = lambda first, last: [round(first + (last - first) * i / 9, 1) for i in range(10)]  # noqa: E731
SHEETS = {
    "flowerpot": ("lilypad", {}),
    "iceshroom": ("icebloom", {"Cost": [75] * 10, "PacketCooldown": STEPS(50, 32), "ActionFreezeDuration": STEPS(5, 8), "ActionChillDuration": STEPS(20, 26), "ActionDamage": [20] * 10}),
    "doomshroom": ("cherry_bomb", {"Cost": [125] * 10, "PacketCooldown": STEPS(50, 32)}),
    "marigold": ("cherry_bomb", {"Cost": [50] * 10, "PacketCooldown": STEPS(30, 20), "ActionDamage": None}),
    "repeater": ("repeater", {"PlantFoodDurationSeconds": [20.0] * 10}),
    "splitpea": ("splitpea", {"PlantFoodDurationSeconds": [3.0] * 10}),
    "threepeater": ("threepeater", {"PlantFoodDurationSeconds": TIMES(2)}),
    "scaredyshroom": ("scaredyshroom", {"PlantFoodDurationSeconds": STEPS(5, 7)}),
    "fumeshroom": ("fumeshroom", {"ActionDamagePF": TIMES(1.5)}),                             # three quarters of a gargantuar
    "cactus": ("cactus", {"Cactus_PFSpikeDamage": TIMES(2)}),
    "cabbagepult": ("cabbagepult", {"PlantFoodPlayCount": [3] * 10}),
    "melonpult": ("melonpult", {"ActionDamagePF": TIMES(1.3), "ActionSplashDamagePF": TIMES(1.3)}),
    "wintermelon": ("wintermelon", {"ActionDamagePF": TIMES(1.3)}),
    "squash": ("squash", {"Squash_PlantfoodZombiesToTarget": lambda v: [max(5, n) for n in v]}),
    "tanglekelp": ("tanglekelp", {"TangleKelp_MinPlantfoodWaterKills": lambda v: [n + 2 for n in v], "TangleKelp_MaxPlantfoodWaterKills": lambda v: [n + 3 for n in v]}),
    "seashroom": ("seashroom", {"SeaShroom_PFProjectileRange": lambda v: [9] * len(v), "SeaShroom_PFProjectileCount": TIMES(2)}),
    "wallnut": ("wallnut", {"WallnutShield": shield("12000", "16000", "20000")}), "tallnut": ("tallnut", {"TallnutShield": shield("", "16000", "20000", "24000", "28000")}),
    "pumpkin": ("pumpkin", {"PumpkinShield": shield("16000", "24000", "28000")}),
    "gatlingpea": ("megagatling", {}), "cattail": ("homingthistle", {}), "cobcannon": ("banana", {"ActionSplashDamage": [1800] * 10}),
    "gloomshroom": ("gloomvine", {"GloomVinePFDamage": lambda names: [n.replace("GloomVinePFDamageLvl", "ClassicGloomFoodLvl") for n in names]}),
}
# What a plant stays like once its Plant Food is over, as the user wants it: "permanent". Another plant of ours,
# or its own better one, "classic_<plant>_fed", which no list shows: (its rules, its numbers for the ten levels).
# The engine changes one for the other (first_food.cpp).
BECOMES = {"repeater": "gatlingpea"}
PEAS = {"gatlingpea": 8}
# The zombie its Plant Food calls, on the plants' side; the kelp's is the strongest that can swim.
# The hypno-shroom's Zombistein is one of its own: it bites zombies with 1500 of damage, the smash of its pole.
BRINGS = {"hypnoshroom": "classic_gargantuar_friend", "tanglekelp": "classic_bucket"}
HEALTH = {"tallnut": 2}                                                                      # as many times its own, for good
# The sea-shroom's tide, when it is fed: how far back it pushes the zombies in the water, in the game's units (first_food.cpp).
TIDE = {"seashroom": 100}
# Their food is an armour of PvZ 2's that never ends as the others do: they change as soon as they are fed.
ATONCE = ("wallnut", "tallnut", "pumpkin")
FOREVER = 36000.0                                                                           # ten hours: no level lasts that
FED = {
    "gloomshroom": ({"Powers": lambda p: {**p, "List": [{**x, "Props": x["Props"].replace("GloomVineNormalDamageLvl", "ClassicGloomFedLvl")} for x in p["List"]]}},
                    {"GloomVineDamageNormal": lambda names: [n.replace("GloomVineNormalDamageLvl", "ClassicGloomFedLvl") for n in names]}),
    "cobcannon": ({"Actions": throws("ClassicCob", "ClassicCobFed")}, {"ActionSplashDamage": lambda v: [n + 150 for n in v]}),
    # One pea in three freezes; before, one in twenty.
    "snowpea": ({}, {"SnowPea_PercentChanceOfFreezingPea": lambda v: [max(35, n) for n in v]}),
    "spikeweed": ({}, {"Hitpoints": TIMES(4), "ActionDamage": TIMES(1.5)}),
    "spikerock": ({}, {"Hitpoints": TIMES(10), "ActionDamage": TIMES(1.5)}),
    # The cactus stretches and shrinks very fast: its shots and air shots five times quicker, its close spikes
    # twice as fast and hard, and its normal shots faster and stronger. All with its own sheet and numbers.
    "cactus": ({"Actions": lambda a: [{**x, **{k: round(x[k] / 5, 2) for k in ("CooldownTimeMin", "CooldownTimeMax") if k in x}} for x in a],
                "SpikeCooldown": 0.2, "PFSpikeCooldown": 0.2},
               {"ActionDamageNormal": TIMES(1.5), "ActionXVelocity": TIMES(1.5), "Cactus_SpikeDamage": TIMES(2),
                "Cactus_BonusDamage": TIMES(2), "Cactus_PFSpikeDamage": TIMES(2)}),
    # The two that fade away don't any more. A fume-shroom's reach, and twice the damage.
    "puffshroom": ({"Actions": sees(270)}, {"Puffshroom_ExpirationDurationSeconds": lambda v: [FOREVER] * len(v), "ActionDamage": TIMES(2), "Hitpoints": TIMES(2)}),
    "seashroom": ({"Actions": sees(398), "FadeStartTime": FOREVER - 60}, {"SeaShroom_Lifespan": lambda v: [FOREVER] * len(v), "SeaShroom_NormalAttackRange": lambda v: [6] * len(v),
                   "ActionDamage": TIMES(1.5), "ActionSplashDamage": TIMES(1.5)}),
    "magnetshroom": ({}, {"MagnetShroom_GridSquareRangeWidth": lambda v: [n + 2 for n in v], "MagnetShroom_DestroyPulledObjectsTime": TIMES(0.8)}),
    # Twice as fast and half of them butter: a corn and a butter where there was one of them. Butter sticks for less.
    "kernelpult": ({"ButterChance": 0.5, "Actions": lambda a: [{**x, **{k: x[k] / 2 for k in ("CooldownTimeMin", "CooldownTimeMax") if k in x}} for x in a]},
                   {"Kernelpult_ButterDuration": TIMES(0.6)}),
}
# The three that only stand there have the armour of their food in their own health, for good.
FED |= {
    "wallnut": ({}, {"Hitpoints": lambda v: [n * 2 + 12000 for n in v]}), "pumpkin": ({}, {"Hitpoints": lambda v: [n * 3 + 16000 for n in v]}),
    "torchwood": ({}, {"Hitpoints": TIMES(6)}),
}
# The two that burst, fed in the breath they hold (last_world_cast.HOLD): the whole lawn, a gargantuar too; and
# everything frozen for three times as long, after a blow that breaks the weak ones.
FED |= {
    "doomshroom": ({"Actions": lambda a: [{**a[0], "ExplodeRadius": 12.0}]}, {"ActionDamage": TIMES(2)}),
    "iceshroom": ({"Actions": lambda a: [{**x, "Damage": 300, "FreezeDuration": x["FreezeDuration"] * 3, "ChillDuration": x["ChillDuration"] * 2} for x in a]},
                  {f"Action{what}{where}": change for where in ("Normal", "Local") for what, change in (
                      ("FreezeDuration", TIMES(3)), ("ChillDuration", TIMES(2)), ("Damage", TIMES(15)))}),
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


OPEN = True
INFINITE_AT = {768: (1245, 1281), 1536: (2479, 2556)}      # free room in the atlases of the islands, for a record of its own


def pictures(obb: Obb, pak: art.Pak, out: Path) -> None:
    resources = obb.rton("\\RESOURCES.RTON")
    folder = out / "textures"
    folder.mkdir(parents=True, exist_ok=True)
    lines = ["# kind  crc32 of the original atlas  w h  x y  picture"]
    spots = [spot(resources, f"UI_Universe_{q}", ISLAND) for q in (768, 1536)]
    islands, live = dict(zip((768, 1536), art.island(pak, [s[2:] for s in spots]))), {}
    if not OPEN:                                   # in chains, with the count of keys (the user, 2026-12-24)
        islands, live = last_world_lock.closed(obb, islands)
    for q, (x, y, w, h) in zip((768, 1536), spots):
        picture = islands[q]
        fmt, aw, ah, data = obb.atlas(f"UI_Universe_{q}")
        if fmt != 147:
            raise ValueError(f"UI_Universe_{q}: unexpected format {fmt}")
        picture.save(folder / f"island_{q}.png")
        for kind, part in (("rgb", data[:aw * ah // 2]), ("alpha", data[aw * ah // 2:])):
            lines.append(f"{kind} {zlib.crc32(part):08x} {aw} {ah} {x} {y} island_{q}.png")
        for condition, name, part, dx, dy in live.get(q, []):
            part.convert("RGB").save(folder / f"{name}_{q}.png")
            lines.append(f"rgb {zlib.crc32(data[:aw * ah // 2]):08x} {aw} {ah} {x + dx} {y + dy} {name}_{q}.png {condition}")
    lines += black_chile(obb, resources, folder)
    lines += infinite_world.pictures(obb, resources, folder, INFINITE_AT)
    lines += cards.pictures(obb, pak, folder)
    (folder / "patches.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    # Levels with a lawn of the first game: the engine brings the camera closer in them.
    fog = pak.image("images/fog.jpg")
    fog.putalpha(Image.open(io.BytesIO(pak.data("images/fog_.jpg"))).convert("L"))
    fog.save(folder / "fog.png")
    (folder / "fog.txt").write_text("# level, columns under fog from the right\n" + "".join(f"{V.FILE[d - 1]} {n}\n" for d, n in V.FOG.items()), encoding="utf-8")
    (folder / "mowers.txt").write_text(mowers.lanes({f: V.area(d) for d, f in enumerate(V.FILE, 1)} | {V.ENDLESS: "pool"}), encoding="utf-8")
    (folder / "pool.txt").write_text("# level, first lane of water, lanes\n" + "".join(
        f"{f} {w[0]} {len(w)}\n" for f, w in [(f, mowers.WATER_LANES.get(V.area(d))) for d, f in enumerate(V.FILE, 1)] + [(V.ENDLESS, mowers.WATER_LANES["pool"])] if w), encoding="utf-8")
    (folder / "roof.txt").write_text("# level, pixels down per column, pixels per row, pixels up\n" + "".join(
        f"{f} 20 85 {last_world_lawns.ROOF_UP}\n" for d, f in enumerate(V.FILE, 1) if V.area(d) in ("roof", "boss")), encoding="utf-8")
    from last_world_cast import HOLD, waits
    from last_world_package import PLANT_GROUP
    asks = lambda d, f: "pots" if f != V.ENDLESS and V.area(d) in V.POTS else "-"
    # Put away until it is finished (the user, 2026-12-23): the engine keeps its padlock shut, whatever
    # keys the player has, unless this file says "open".
    (folder / "rules.txt").write_text(("open\n" if OPEN else "") + "# level, what the first game asks there, and its day\n" + "".join(
        f"{f} {asks(d, f)} {d}\n" for d, f in [*enumerate(V.FILE, 1), (V.LEVELS + 1, V.ENDLESS)])
        + "# plant of the first game, and the day it comes\n" + "".join(f"plant classic_{kind} {V.met(kind)}\n" for kind in PLANT_GROUP), encoding="utf-8")
    (folder / "food.txt").write_text("# what a plant stays like when its Plant Food is over\n" + "".join(
        [f"classic_{kind} become classic_{other}\n" for kind, other in BECOMES.items()] + [f"classic_{kind} become classic_{kind}_fed\n" for kind in FED]
        + [f"classic_{kind} {what} {n}\n" for what, some in (("peas", PEAS), ("health", HEALTH), ("brings", BRINGS), ("tide", TIDE), ("now", dict.fromkeys(ATONCE, 1))) for kind, n in some.items()]
        + [f"classic_{kind} waits {a} {b}\nclassic_{kind}_fed rushes {c}\n" for kind in HOLD for a, b, c in [waits(kind)]]), encoding="utf-8")
    (folder / "boss.txt").write_text(V.FILE[V.BOSS - 1] + "\n", encoding="utf-8")
    last_world_boss_anim.export(pak, folder / "boss.bin")
    (folder / "camera.txt").write_text("\n".join([*V.FILE, V.ENDLESS]) + "\n", encoding="utf-8")


def black_chile(obb: Obb, resources: dict, folder: Path) -> list[str]:
    lines = []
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
    return lines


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
    boss = where[f"modern_level_{V.BOSS}"]
    pieces, stops, zone = last_world_map.route(d["m_mapPieces"], {"x": boss["x"] + 200.0, "y": boss["y"]})  # his castle is wide, to the left of the place
    d["m_mapPieces"] = pieces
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
        node(f"{V.WORLD}_level_{day}", file, stops[day], f"{V.WORLD}_level_{day - 1}" if day > 1 else None, str(day), kind)
    node(f"{V.WORLD}_level_danger_room", V.ENDLESS, zone, f"{V.WORLD}_level_{V.MINI}", "10013", "endless")
    data["objects"].append(inside)
    return worlds, data


def by_alias(root: dict) -> dict[str, dict]:
    return {o["aliases"][0]: o for o in root["objects"] if o.get("aliases")}


def cast(obb: Obb) -> dict[str, dict]:
    """The game's type lists with the first game's plants and zombies added at the end."""
    from last_world_cast import LIKE
    from last_world_package import FED_GROUP, PLANT_GROUP, ZOMBIE_GROUP, pop_of
    out = {n: obb.data(n) for n in ("zombietypes", "zombieproperties", "zombieactions", "armortypes", "planttypes", "plantproperties", "plantlevels", "projectiletypes", "powers",
                                    "plantalmanacdata", "propertysheets")}
    at = {n: by_alias(root) for n, root in out.items()}

    def add(where: str, like: str, alias: str, **changes) -> None:
        new = copy.deepcopy({k: v for k, v in at[where][like].items() if not k.startswith("#")})
        new["aliases"] = [alias]
        new["objdata"].update(changes)
        new["objdata"] = {k: v for k, v in new["objdata"].items() if v is not None}
        out[where]["objects"].append(new)

    for alias, (like, changes) in PROJECTILES.items():
        add("projectiletypes", like, alias, **changes)
    for name, (like, count, changes) in POWERS.items():
        for n in range(1, count + 1):
            new = copy.deepcopy(next(o for o in out["powers"]["objects"] if o["objdata"].get("TypeName") == f"{like}{n}"))
            new["objdata"]["TypeName"] = f"{name}{n}"
            blow = new["objdata"]["DamageRadius"]
            blow.update({k: v(blow[k]) if callable(v) else v for k, v in changes.items()})
            out["powers"]["objects"].append(new)
    for alias, (layer, health) in ARMOUR.items():
        add("armortypes", "BucketDefault", alias, BaseHealth=health, ArmorLayers=[f"zombie_armor_{layer}_{s}" for s in ("norm", "damage_01", "damage_02")])
    add("armortypes", "NewspaperDefault", "ClassicPaper", BaseHealth=150.0)  # PvZ 2's newspaper stands 800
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
    # The Zombistein of the fed hypno-shroom (first_food.cpp). It neither eats nor smashes plants while on the plants'
    # side: the game only smashes on the zombies' side, and the one the plant food brings bites zombies instead.
    # EatDPS 1500 is the SmashDamage of its pole, so a zombie dies where a smash of the first game would kill it.
    sheet = "ClassicGargantuarFriendDefault"
    add("zombieproperties", "ZombieTutorialGargantuar", sheet, ImpType="classic_imp", Hitpoints=3000, EatDPS=1500)
    number += 1
    friend = copy.deepcopy(next(o for o in out["zombietypes"]["objects"] if o.get("aliases") == ["classic_gargantuar"]))
    friend["aliases"] = ["classic_gargantuar_friend"]
    friend["objdata"].update(TypeName="classic_gargantuar_friend", IntegerID=number, Properties=f"RTID({sheet}@ZombieProperties)")
    out["zombietypes"]["objects"].append(friend)
    for like, name, zombies in BOSS:
        add("zombieactions", like, name, SpawnZombieTypes=zombies)
    # The engine plays the first game's boss (first_boss.cpp): the robot is unseen, does nothing by itself and
    # only counts the health, all of it in one stretch. Its actions stay for the zombies they load.
    sheet = next(o for o in out["zombieproperties"]["objects"] if o.get("aliases") == ["ClassicZombossDefault"])["objdata"]
    sheet["Stages"] = [{**sheet["Stages"][0], "HitPoints": 40000, "IdleTime": {"Min": 1000000, "Max": 1000000},
                        "Actions": [f"RTID({name}@ZombieActions)" for _, name, _ in BOSS]}]
    sheet["SquashZombies"] = False
    # Any lane reaches its head: its lanes are counted upwards from the one it stands on, the last.
    sheet["GridExtents"] = {"mX": 3, "mY": 5}
    sheet["HitRect"] = {"mX": 30, "mY": 20, "mWidth": 115, "mHeight": 400}
    next(o for o in out["zombietypes"]["objects"] if o.get("aliases") == ["classic_zomboss"])["objdata"].pop("DisplayTypeName", None)
    number = max(o["objdata"].get("IntegerID", 0) for o in out["planttypes"]["objects"] if "objdata" in o)
    # A level only loads the plants chosen: one that ends up as another brings that one's drawing and sounds.
    becomes = lambda k: [PLANT_GROUP[BECOMES[k]], *at["planttypes"][LIKE.get(BECOMES[k], BECOMES[k])]["objdata"]["PlantResourceGroups"]] if k in BECOMES else []  # noqa: E731
    zombie = lambda k: next([*o["objdata"]["ResourceGroups"], *o["objdata"]["AudioGroups"]] for o in out["zombietypes"]["objects"] if o.get("aliases") == [BRINGS[k]]) if k in BRINGS else []  # noqa: E731
    for kind, group in PLANT_GROUP.items():
        number += 1
        name = "classic_" + kind
        like = LIKE.get(kind, kind)
        old = at["planttypes"][like]["objdata"]
        # Its own group and all of the PvZ 2 plant's: what it throws and its explosions are there.
        add("planttypes", like, name, TypeName=name, IntegerID=number, PlantResourceGroups=[group, *old["PlantResourceGroups"], *THROWN.get(kind, []), *becomes(kind), *zombie(kind), *([FED_GROUP[kind]] if kind in FED_GROUP else [])],
            PlantPreviewResourceGroups=[group], PopAnim=pop_of(name), HomeWorld="tutorial", AlmanacBackdropName=cards.backdrop(kind))
        out["planttypes"]["objects"][-1]["objdata"].pop("HideInPlantViewers", None)     # its marigold is one more plant to choose
        if kind in RULES:
            sheet = f"Classic{kind.title()}Default"
            source = old["Properties"][5:].split("@")[0]
            before = at["plantproperties"][source]["objdata"]
            changes = {k: v(before[k]) if callable(v) else v for k, v in RULES[kind].items()}
            if changes.get("Actions") == before.get("Actions") and "Actions" in changes or any("Food" in k and k not in before for k in changes):
                raise ValueError(f"{name}: its sheet is not the one these rules were written for")
            add("plantproperties", source, sheet, **changes)
            out["planttypes"]["objects"][-1]["objdata"]["Properties"] = f"RTID({sheet}@PlantProperties)"
        source, numbers = SHEETS.get(kind, (kind, {}))
        add("plantlevels", source, name, TypeName=name)
        sheet = out["plantlevels"]["objects"][-1]["objdata"]
        if numbers:
            ours = lambda s: numbers.get(s["Name"], numbers.get(s.get("Type"), s["Values"]))  # noqa: E731
            if missing := set(numbers) - {v for s in sheet["FloatStats"] + sheet.get("StringStats", []) for v in (s["Name"], s.get("Type"))}:
                raise ValueError(f"{name}: no {missing} in its sheet of levels")
            sheet["FloatStats"] = [{**s, "Values": ours(s)(s["Values"]) if callable(ours(s)) else ours(s)} for s in sheet["FloatStats"] if ours(s) is not None]
            for s in sheet.get("StringStats", []):
                s["Values"] = numbers[s["Name"]](s["Values"]) if s["Name"] in numbers else s["Values"]
        if sheet.get("UsesLeveling") is False or not sheet["FloatStats"]:
            raise ValueError(f"{name}: without levels the game never offers it")
    for kind, (rules, numbers) in FED.items():
        number += 1
        now = {n: by_alias(out[n]) for n in ("planttypes", "plantproperties")}
        kept = now["planttypes"][f"classic_{kind}"]["objdata"]
        before = now["plantproperties"][kept["Properties"][5:].split("@")[0]]["objdata"]
        name, sheet = f"classic_{kind}_fed", f"Classic{kind.title()}FedDefault"
        for where, like, alias, changes in (("plantproperties", kept["Properties"][5:].split("@")[0], sheet, {k: v(before[k]) if callable(v) else v for k, v in rules.items()}),
                                            ("planttypes", f"classic_{kind}", name, {"TypeName": name, "IntegerID": number, "Properties": f"RTID({sheet}@PlantProperties)", "HideInPlantViewers": True}
                                             | ({"PopAnim": pop_of(name)} if kind in FED_GROUP else {}))):
            new = copy.deepcopy(now[where][like])
            new["aliases"] = [alias]
            new["objdata"].update(changes)
            if where == "plantproperties" and rules and new["objdata"] == before:
                raise ValueError(f"{name}: its rules change nothing")
            out[where]["objects"].append(new)
        levels = copy.deepcopy(next(o for o in out["plantlevels"]["objects"] if o["objdata"].get("TypeName") == f"classic_{kind}"))
        levels["aliases"] = [name]
        levels["objdata"]["TypeName"] = name
        stats = levels["objdata"]["FloatStats"] + levels["objdata"].get("StringStats", [])
        for stat, change in numbers.items():
            found = [s for s in stats if s["Name"] == stat]
            if len(found) != 1 or change(found[0]["Values"]) == found[0]["Values"]:
                raise ValueError(f"{name}: {stat} is not one of its numbers, or stays the same")
            found[0]["Values"] = change(found[0]["Values"])
        out["plantlevels"]["objects"].append(levels)
    # The almanac shows the zombies of DefaultGameProps.ZombieAlmanacOrder, in that order. The fed hypno-shroom's
    # Zombistein (first_food.cpp) is not one of them: it is a hidden type.
    order = next(o for o in out["propertysheets"]["objects"] if o.get("aliases") == ["DefaultGameProps"])["objdata"]["ZombieAlmanacOrder"]
    order[:] = zombie_almanac_order(order)
    # Its plants are the cards of PlantAlmanacData: ours take the card of the PvZ 2 plant they behave like.
    # The marigold has no card in the game: it takes the shortest one, without a family of its own.
    plant_cards = out["plantalmanacdata"]
    listed = by_alias(plant_cards)
    for kind in PLANT_GROUP:
        name, like = "classic_" + kind, LIKE.get(kind, kind)
        card = copy.deepcopy(listed.get(like) or listed["lilypad"])
        card["aliases"] = [name]
        card["objdata"]["TypeName"] = name
        if like not in listed:
            card["objdata"]["AlmanacDataEntries"] = [e for e in card["objdata"]["AlmanacDataEntries"] if e.get("StatName") != "Family"]
        plant_cards["objects"].append(card)
    return out


def zombie_almanac_order(order: list[str]) -> list[str]:
    """The game's zombie almanac order with the twelve of Los orígenes at the end, once each."""
    return list(order) + [name for name in CAST if name not in order]


def zombie_text_sources() -> dict[str, str]:
    """The PvZ 2 zombie whose almanac texts each of ours takes. The boss reads like the game's own
    Future Zombot (zombossmech_future, in the almanac); the robot it behaves like
    (zombossmech_modern_future) has no strings in the game."""
    return {name: "zombossmech_future" if name == "classic_zomboss" else like for name, (like, _, _) in CAST.items()}


def quiet_origins(files: dict[str, dict]) -> int:
    """The rounds of Los orígenes inside the infinite world go without PvZ 2's music only when the endless level does."""
    level = lambda root: next(o for o in root["objects"] if o["objclass"] == "LevelDefinition")["objdata"]  # noqa: E731
    if level(files[f"levels/{V.ENDLESS}"]).get("LoadDefaultMusic") is not False:
        return 0
    names = [n for n in files if n.startswith(f"levels/{infinite_world.WORLD}/{infinite_world.ORIGENES}_")]
    for name in names:
        level(files[name])["LoadDefaultMusic"] = False
    return len(names)


def music(pak: art.Pak, game: Path, out: Path, files: dict[str, dict]) -> None:
    """The first game's songs in every level of the world; the game's own stays quiet there."""
    import last_world_music as songs
    which = {file: songs.song_of(day) for day, file in enumerate(V.FILE, 1)} | {V.ENDLESS: "pool"}
    try:
        count = songs.render(pak, game, out / "music", which)
    except (OSError, RuntimeError) as why:
        print(f"WARNING: without the first game's music, PvZ 2's sounds instead: {why}")
        return
    for level in which:
        next(o for o in files[f"levels/{level}"]["objects"] if o["objclass"] == "LevelDefinition")["objdata"]["LoadDefaultMusic"] = False
    print(f"{count} songs of the first game for {len(which)} levels")


def no_rift(obb: Obb) -> dict:
    rift = obb.data("worldmaplist_utility")
    rift["objects"][0]["objdata"]["MapList"] = []  # the closed rift gives its place to the open one
    return rift


def save(out: Path, files: dict[str, dict]) -> None:
    for name, root in files.items():
        path = out / f"{name}.rton"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(rton_write.encode(root))


def only_infinite(obb: Obb, out: Path) -> int:
    """The infinite world by itself: data for the player's own package, which stays as it is."""
    files = {n: obb.data(n) for n in ("worldmaplist", "worldmapdata", "propertysheets")} | {"worldmaplist_utility": no_rift(obb)}
    won = infinite_world.add(obb, files)
    for language in infinite_world.WORDS:
        strings = files[f"lawnstrings-{language}"] = obb.data(f"lawnstrings-{language}")
        values = strings["objects"][0]["objdata"]["LocStringValues"]
        present = dict(zip(values[::2], values[1::2]))
        for name, text in infinite_world.words(language, present).items():
            if name in present:
                raise ValueError(f"{name} already exists in the game")
            values += [name, text]
    folder = out / "textures"
    folder.mkdir(parents=True, exist_ok=True)
    save(out, files)
    resources = obb.rton("\\RESOURCES.RTON")
    # The picture 13.5.2 ships and never uses is its place.
    places = {q: spot(resources, f"UI_Universe_{q}", ISLAND)[:2] for q in (768, 1536)}
    lines = ["# kind  crc32 of the original atlas  w h  x y  picture", *black_chile(obb, resources, folder), *infinite_world.pictures(obb, resources, folder, places)]
    (folder / "patches.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    (folder / "infinite.txt").write_text(infinite_world.notes(won, "TWISTER", infinite_world.prizes(obb)), encoding="utf-8")
    print(f"{len(files)} data files and {len(list(folder.glob('*.png')))} pictures in {out}")
    return 0


def main() -> int:
    if len(sys.argv) == 4 and sys.argv[1] == "--infinite":
        return only_infinite(Obb(Path(sys.argv[2])), Path(sys.argv[3]))
    if len(sys.argv) not in (4, 5):
        print(__doc__)
        return 2
    obb, pak, out = Obb(Path(sys.argv[1])), art.Pak(Path(sys.argv[2])), Path(sys.argv[3])
    (out / "levels").mkdir(parents=True, exist_ok=True)
    from last_world_lawns import LAWNS
    files = dict(zip(("worldmaplist", "worldmapdata"), world_map(obb)))
    files["worldmaplist_utility"] = no_rift(obb)
    files["propertysheets"] = obb.data("propertysheets")
    from last_world_cast import LIKE
    from last_world_package import PLANT_GROUP
    won = infinite_world.add(obb, files)
    for language in words.WORDS:
        strings = obb.data(f"lawnstrings-{language}")
        values = strings["objects"][0]["objdata"]["LocStringValues"]
        present = dict(zip(values[::2], values[1::2]))
        texts = words.words(language, V.WORLD, V.LEVELS)
        texts |= {f"ZOMBIE_{name.upper()}": own[language] if own else present[f"ZOMBIE_{like.upper()}"] for name, (like, _, own) in CAST.items()}
        texts |= {f"CLASSIC_{kind.upper()}": words.PLANTS.get(kind, {}).get(language) or present.get(kind.upper(), kind) for kind in PLANT_GROUP}
        texts |= almanac.words(language, present, LIKE, zombie_text_sources())
        texts["ADVICE_CLASSIC_NEEDS_POT"] = words.NEEDS_POT[language]
        texts |= minigames.words(language) | infinite_world.words(language, present, texts["WORLD_NAME_TWISTER"])
        for name, text in texts.items():
            if name in present:
                raise ValueError(f"{name} already exists in the game")
            values += [name, text]
        files[f"lawnstrings-{language}"] = strings
    files |= cast(obb)
    kinds = [o["objdata"]["TypeName"] for o in files["planttypes"]["objects"] if "TypeName" in o.get("objdata", {})]
    files["propertysheets"] = V.endless_rules(files["propertysheets"], kinds)
    model = by_alias(obb.data("levelmodules"))["BirthdayStage"]["objdata"]
    stages = {kind: V.stage(model, kind, spec[4], spec[5]) for kind, spec in LAWNS.items()}
    for day, file in enumerate(V.FILE, 1):
        files[f"levels/{file}"] = V.level(day, stages[V.area(day)], mowers.module(V.area(day)))
    endless = V.endless(obb.data("levels\\modern_dangerroom"), stages["pool"], mowers.module("pool"))
    files[f"levels/{V.ENDLESS}"] = endless
    # The pool garden and the zombies of Los orígenes, one more place of the infinite world (only this world's data has them).
    files |= infinite_world.origins(endless, files["zombietypes"], files["zombieproperties"])
    music(pak, Path(sys.argv[2]).parent, out, files)
    # The first game's pool song plays in the rounds of Los orígenes inside the infinite world too: their files go
    # without the game's own music only when the songs were made (the same path as the world's endless zone).
    quiet_origins(files)
    save(out, files)
    pictures(obb, pak, out)
    (out / "textures" / "infinite.txt").write_text(infinite_world.notes(won, "-", infinite_world.prizes(obb) + infinite_world.guests(files["planttypes"]), origins=True), encoding="utf-8")
    print(f"{len(files)} data files and {len(list((out / 'textures').glob('*.png')))} pictures in {out}")
    if len(sys.argv) == 5:
        from last_world_package import build
        build(Path(sys.argv[1]), Path(sys.argv[4]), pak)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
