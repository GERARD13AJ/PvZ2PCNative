"""Deterministic checks for the world build helpers (M0.9.8):

* music: the songs gate (LoadDefaultMusic) for the 32 days, the endless zone and
  the rounds of Los orígenes inside the infinite world;
* almanac: the 12 zombies of Los orígenes, their texts in the 6 languages, and
  their place in the game's zombie almanac order;
* sea-shroom tide: the constants in first_food.cpp against the pool water lanes;
* first_rules: every place of the infinite world offers all 40 plants.
"""
import io
import re
import sys
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest import mock


PROJECT_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(PROJECT_ROOT / "tools"))
sys.path.insert(0, str(PROJECT_ROOT / "tools" / "diagnostics"))

import build_last_world as B  # noqa: E402
import infinite_world  # noqa: E402
import last_world_almanac as almanac  # noqa: E402
import last_world_music as music  # noqa: E402
from last_world_cast import LIKE  # noqa: E402
from last_world_package import PLANT_GROUP  # noqa: E402


def level_files(origins=2):
    """Fresh LevelDefinition roots: the 32 days, the endless zone and some rounds of origenes."""
    names = [f"levels/{name}" for name in [*B.V.FILE, B.V.ENDLESS]]
    names += [f"levels/{infinite_world.WORLD}/{infinite_world.ORIGENES}_{i}_1" for i in range(1, origins + 1)]
    return {name: {"objects": [{"objclass": "LevelDefinition", "objdata": {"LoadDefaultMusic": True}}]} for name in names}


def flag(files, name="levels/" + B.V.ENDLESS):
    return files[name]["objects"][0]["objdata"]["LoadDefaultMusic"]


class MusicGateTests(unittest.TestCase):
    def test_songs_silence_the_game_music_in_all_levels(self):
        files = level_files()
        with mock.patch.object(music, "render", return_value=33) as render:
            B.music(None, Path("."), Path("."), files)
        self.assertEqual(render.call_count, 1)
        which = render.call_args[0][3]
        self.assertEqual(set(which), {*B.V.FILE, B.V.ENDLESS})
        for name in [*B.V.FILE, B.V.ENDLESS]:
            self.assertIs(flag(files, "levels/" + name), False, name)

    def test_without_songs_the_game_music_stays(self):
        files = level_files()
        with mock.patch.object(music, "render", side_effect=RuntimeError("no first game")):
            with redirect_stdout(io.StringIO()) as out:
                B.music(None, Path("."), Path("."), files)
        self.assertIn("WARNING", out.getvalue())
        for name in [*B.V.FILE, B.V.ENDLESS]:
            self.assertIs(flag(files, "levels/" + name), True, name)
        # The origins rounds follow the endless level: without songs they stay as they are.
        self.assertEqual(B.quiet_origins(files), 0)
        for i in (1, 2):
            self.assertIs(flag(files, f"levels/{infinite_world.WORLD}/{infinite_world.ORIGENES}_{i}_1"), True)

    def test_origins_rounds_are_quiet_only_when_the_endless_level_is(self):
        files = level_files()
        self.assertEqual(B.quiet_origins(files), 0)
        self.assertIs(flag(files, f"levels/{infinite_world.WORLD}/{infinite_world.ORIGENES}_1_1"), True)
        flag_root = files["levels/" + B.V.ENDLESS]["objects"][0]["objdata"]
        flag_root["LoadDefaultMusic"] = False
        self.assertEqual(B.quiet_origins(files), 2)
        for i in (1, 2):
            self.assertIs(flag(files, f"levels/{infinite_world.WORLD}/{infinite_world.ORIGENES}_{i}_1"), False)
        self.assertIs(flag(files, "levels/" + B.V.FILE[0]), True)  # an ordinary day of the world is not touched


class ZombieAlmanacTests(unittest.TestCase):
    def test_order_adds_the_twelve_zombies_once_and_never_the_hypno_friend(self):
        base = ["classic", "tutorial"]
        got = B.zombie_almanac_order(base)
        self.assertEqual(base, ["classic", "tutorial"])  # the input list is not changed
        self.assertEqual(got[:2], base)
        added = got[len(base):]
        self.assertEqual(len(added), len(B.CAST) - 1)  # classic was already in the game's list
        self.assertEqual(set(got), set(base) | set(B.CAST))
        self.assertEqual(len(got), len(set(got)))
        self.assertNotIn("classic_gargantuar_friend", got)
        self.assertEqual(B.zombie_almanac_order(got), got)  # twice gives the same order

    def test_each_zombie_gets_its_name_and_description_in_the_six_languages(self):
        zombies = B.zombie_text_sources()
        self.assertEqual(zombies["classic_zomboss"], "zombossmech_future")  # the game's almanac boss, not the textless variant
        self.assertNotEqual(zombies["classic_zomboss"], B.CAST["classic_zomboss"][0])
        present = {"PEASHOOTER_DESCRIPTION_PLANTFOOD": "Give {STAT}!"}
        for name, like in zombies.items():
            present[f"ZOMBIE_{like.upper()}_DESCRIPTION"] = f"description of {name}"
            present[f"ZOMBIE_{like.upper()}_DESCRIPTION_HEADER"] = f"header of {name}"
            # The almanac name: the zombie it behaves like, or its own name when it has one (last part of CAST).
            present[f"ZOMBIE_{B.CAST[name][0].upper()}"] = f"name of {name}"
        for kind in almanac.FLAVOR:
            like = LIKE.get(kind, kind)
            for end in almanac.SAME:
                present.setdefault(f"{like.upper()}{end}", f"{like}{end}")
        self.assertEqual(len(B.CAST), 12)
        self.assertEqual(len(almanac.LANGUAGES), 6)
        for language in almanac.LANGUAGES:
            out = almanac.words(language, present, LIKE, zombies)
            for name, like in zombies.items():
                self.assertEqual(out[f"ZOMBIE_{name.upper()}_DESCRIPTION"], present[f"ZOMBIE_{like.upper()}_DESCRIPTION"], (language, name))
                self.assertEqual(out[f"ZOMBIE_{name.upper()}_DESCRIPTION_HEADER"], present[f"ZOMBIE_{like.upper()}_DESCRIPTION_HEADER"], (language, name))
                own = B.CAST[name][2]
                self.assertTrue(own or present.get(f"ZOMBIE_{B.CAST[name][0].upper()}"), f"{name}: no almanac name text")
            for kind, lines in almanac.CHANGED.items():
                header, tip, food = lines[almanac.LANGUAGES.index(language)]
                self.assertEqual(out[f"CLASSIC_{kind.upper()}_DESCRIPTION_HEADER"], header)
                self.assertEqual(out[f"CLASSIC_{kind.upper()}_TOOLTIP"], tip)
            for kind, lines in almanac.FOOD.items():
                self.assertEqual(out[f"CLASSIC_{kind.upper()}_PLANTFOOD"], lines[almanac.LANGUAGES.index(language)])


class SeaShroomTideTests(unittest.TestCase):
    def test_water_row_and_margin_match_the_pool_lanes(self):
        source = (PROJECT_ROOT / "pvz2native" / "src" / "mods" / "first_food.cpp").read_text(encoding="utf-8")
        match = re.search(r"constexpr float kWaterY = 222\.0f \+ 76\.0f \* (\d+)\.0f, kWaterGap = (\d+)\.0f, kFarX = (\d+)\.0f;", source)
        self.assertIsNotNone(match, "first_food.cpp: tide constants not found")
        lane, gap, far = (float(v) for v in match.groups())
        lanes = B.mowers.WATER_LANES["pool"]
        self.assertEqual(list(lanes), [int(lane)])
        self.assertEqual(gap, 24)
        self.assertLess(2 * gap, 76, "the tide could reach the zombie of a lane next to the water")
        self.assertGreaterEqual(far, 900)
        self.assertRegex(source, r"if \(dy < -kWaterGap \|\| dy > kWaterGap \|\| place\[0\] < 90\.f \|\| place\[0\] >= kFarX\) continue;")
        self.assertIn("place[0] += (float)how;", source)
        self.assertIn("if (place[0] > kFarX) place[0] = kFarX;", source)
        self.assertEqual(B.TIDE, {"seashroom": 100})
        self.assertEqual(len(almanac.FOOD["seashroom"]), 6)
        self.assertTrue(all(almanac.FOOD["seashroom"]))
        self.assertIn('f"classic_{kind} {what} {n}\\n"', (PROJECT_ROOT / "tools" / "build_last_world.py").read_text(encoding="utf-8"))


class InfiniteGuestCatalogTests(unittest.TestCase):
    def test_every_place_of_the_infinite_world_knows_all_the_plants_of_origenes(self):
        source = (PROJECT_ROOT / "pvz2native" / "src" / "mods" / "first_rules.cpp").read_text(encoding="utf-8")
        self.assertIn("if (g_visit) return kLastDay + 1;", source)
        # No pool of the infinite world can offer fewer guest plants than a round of origenes.
        self.assertNotIn("if (g_visit && pvz2_infinite_world_has_no_keys() != 0) return kLastDay + 1;", source)
        self.assertEqual(len(PLANT_GROUP), 44)  # 40 of the first game plus 4 fed forms
        self.assertIn("flowerpot", PLANT_GROUP)
        self.assertIn("gravebuster", PLANT_GROUP)
        self.assertEqual(infinite_world.ORIGENES_RULES, "modern_dangerroom2")


class CactusNutrientTests(unittest.TestCase):
    def test_fed_cactus_quickens_shots_and_uses_its_own_spike_numbers(self):
        rules, numbers = B.FED["cactus"]
        base = {"Actions": [{"CooldownTimeMin": 2.0, "CooldownTimeMax": 2.0}, {"CooldownTimeMin": 2.0, "CooldownTimeMax": 2.0},
                           {"CooldownTimeMin": 1.2, "CooldownTimeMax": 1.5}], "SpikeCooldown": 0.5, "PFSpikeCooldown": 0.5}
        got = {key: value(base[key]) if callable(value) else value for key, value in rules.items()}
        self.assertEqual(len(got["Actions"]), 3)
        for old, new in zip(base["Actions"], got["Actions"]):
            self.assertLess(new["CooldownTimeMin"], old["CooldownTimeMin"] / 4)
            self.assertLess(new["CooldownTimeMax"], old["CooldownTimeMax"] / 4)
        self.assertLess(got["SpikeCooldown"], base["SpikeCooldown"])
        self.assertLess(got["PFSpikeCooldown"], base["PFSpikeCooldown"])
        self.assertEqual(set(numbers), {"ActionDamageNormal", "ActionXVelocity", "Cactus_SpikeDamage", "Cactus_BonusDamage", "Cactus_PFSpikeDamage"})
        base_numbers = {"ActionDamageNormal": [30] * 10, "ActionXVelocity": [333] * 10, "Cactus_SpikeDamage": [10] * 10,
                        "Cactus_BonusDamage": [45] * 10, "Cactus_PFSpikeDamage": [20] * 10}
        for key, change in numbers.items():
            changed = change(base_numbers[key])
            self.assertTrue(all(a > b for a, b in zip(changed, base_numbers[key])), key)


class StarfruitDataTests(unittest.TestCase):
    """Starfruit keeps the PvZ 2 base framework (PlantStarFruit) and its own
    data: no override in LIKE/RULES, 5-way range, StarFruitShot, Plant Food."""

    HOT = PROJECT_ROOT / ".." / "PROBAR_GRIETA" / "mod_hotpackage"

    @classmethod
    def setUpClass(cls):
        if not cls.HOT.is_dir():
            raise unittest.SkipTest("PROBAR_GRIETA/mod_hotpackage not available")

    def _plant(self, name):
        import rton_dump
        root = rton_dump.decode(self.HOT / "planttypes.rton")
        for o in root["objects"]:
            if name in [a.lower() for a in o.get("aliases", [])]:
                return o["objdata"]
        self.fail(f"{name} not found in planttypes.rton")

    def _props(self, name):
        import rton_dump
        root = rton_dump.decode(self.HOT / "plantproperties.rton")
        for o in root["objects"]:
            if name in [a.lower() for a in o.get("aliases", [])]:
                return o["objdata"]
        self.fail(f"{name} not found in plantproperties.rton")

    def test_classic_starfruit_uses_the_base_framework(self):
        od = self._plant("classic_starfruit")
        self.assertEqual(od["PlantFramework"], "PlantStarFruit")
        self.assertEqual(od["Properties"], "RTID(StarFruitDefault@PlantProperties)")
        self.assertEqual(od["HomeWorld"], "tutorial")

    def test_starfruit_is_not_remapped_in_like(self):
        self.assertNotIn("starfruit", LIKE)
        self.assertNotIn("classic_starfruit", LIKE)

    def test_starfruit_default_has_five_way_range_and_its_projectile(self):
        od = self._props("starfruitdefault")
        ranges = [s for s in od["PlantStats"] if s.get("Type") == "range"]
        self.assertTrue(any(s.get("Value") == "5way" for s in ranges), od["PlantStats"])
        actions = od["Actions"]
        self.assertTrue(any(a.get("Projectile") == "RTID(StarFruitShot@ProjectileTypes)" for a in actions))
        self.assertEqual(od["PlantFoodProjectileCount"], 10)
        self.assertEqual(od["PlantFoodDurationSeconds"], 2.0)

    def test_starfruit_shot_exists(self):
        import rton_dump
        root = rton_dump.decode(self.HOT / "projectiletypes.rton")
        aliases = [a.lower() for o in root["objects"] for a in o.get("aliases", [])]
        self.assertIn("starfruitshot", aliases)
        self.assertIn("starfruitgiantshot", aliases)


class StunionDataTests(unittest.TestCase):
    """Stunion and Chili Bean keep distinct frameworks and properties."""

    HOT = PROJECT_ROOT / ".." / "PROBAR_GRIETA" / "mod_hotpackage"

    @classmethod
    def setUpClass(cls):
        if not cls.HOT.is_dir():
            raise unittest.SkipTest("PROBAR_GRIETA/mod_hotpackage not available")

    def _plant(self, name):
        import rton_dump
        root = rton_dump.decode(self.HOT / "planttypes.rton")
        for o in root["objects"]:
            if name in [a.lower() for a in o.get("aliases", [])]:
                return o["objdata"]
        self.fail(f"{name} not found in planttypes.rton")

    def _props(self, name):
        import rton_dump
        root = rton_dump.decode(self.HOT / "plantproperties.rton")
        for o in root["objects"]:
            if name in [a.lower() for a in o.get("aliases", [])]:
                return o["objdata"]
        self.fail(f"{name} not found in plantproperties.rton")

    def test_distinct_frameworks(self):
        self.assertEqual(self._plant("stunion")["PlantFramework"], "PlantStunion")
        self.assertEqual(self._plant("chilibean")["PlantFramework"], "PlantChilibean")

    def test_stunion_stuns_longer_and_has_plant_food_projectile(self):
        od = self._props("stuniondefault")
        stun = [a for a in od["Actions"] if "StunDuration" in a]
        self.assertTrue(any(a["StunDuration"] == 12.0 for a in stun))
        pf = [a for a in od["Actions"] if a.get("TriggerType") == "rect" and a.get("Projectile")]
        self.assertTrue(any("StunionPlantfood" in a.get("Projectile", "") for a in od["Actions"]))

    def test_chilibean_deals_damage_and_stuns_shorter(self):
        od = self._props("chilibeandefault")
        self.assertTrue(any(a.get("Damage") == 500 for a in od["Actions"]))
        self.assertTrue(any(a.get("StunDuration") == 7.0 for a in od["Actions"]))

    def test_neither_is_remapped_in_like(self):
        self.assertNotIn("stunion", LIKE)
        self.assertNotIn("chilibean", LIKE)


if __name__ == "__main__":
    unittest.main()
