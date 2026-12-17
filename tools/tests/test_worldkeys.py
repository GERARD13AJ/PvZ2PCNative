from __future__ import annotations

import json
import tempfile
import unittest
from pathlib import Path

from tools.worldkeys import (
    DEFAULT_GAME_VERSION,
    EGYPT_GARGANTUAR_AFTER_REORG,
    EGYPT_GARGANTUAR_BEFORE_REORG,
    FIRST_WORLD,
    KEYSPLOSION_KEYS,
    UNLOCKABLE_WORLDS,
    WORLD_IDS,
    WorldKeys,
    WorldKeysError,
    keysplosion_level_for_version,
    map_feature_for_world,
    parse_game_version,
)


class KeysplosionTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.profile = Path(self.temp.name) / "perfil_desechable"
        # Default version is the project's 13.5.2: Egypt Gargantuar = Day 6.
        self.wk = WorldKeys(self.profile)
        self.milestone = self.wk.milestone_level

    def tearDown(self) -> None:
        self.temp.cleanup()

    # Version mapping: the Egypt milestone is not always egypt8.
    def test_version_mapping_egypt_milestone(self) -> None:
        self.assertEqual(DEFAULT_GAME_VERSION, "13.5.2")
        self.assertEqual(self.milestone, "egypt6")
        self.assertEqual(EGYPT_GARGANTUAR_BEFORE_REORG, "egypt8")
        self.assertEqual(EGYPT_GARGANTUAR_AFTER_REORG, "egypt6")
        # Pre-7.1.1 (Day 8 layout), including the Keysplosion 5.3.1 target.
        for old in ("5.2.1", "5.3.1", "6.9.1", "7.0.0"):
            self.assertEqual(keysplosion_level_for_version(old), "egypt8", old)
        # From 7.1.1 the reorganized Egypt has the Gargantuar on Day 6.
        for new in ("7.1.1", "8.8.1", "8.9.1", "13.5.2", "13.5.2-row-arm32"):
            self.assertEqual(keysplosion_level_for_version(new), "egypt6", new)
        self.assertEqual(parse_game_version("13.5.2-row-arm32"), (13, 5, 2))
        with self.assertRaises(WorldKeysError):
            keysplosion_level_for_version("unknown")

    # 1. A new game starts in Egypt.
    def test_new_game_starts_in_egypt(self) -> None:
        self.assertEqual(FIRST_WORLD, "egypt")
        self.assertTrue(self.wk.is_unlocked("egypt"))
        self.assertEqual(self.wk.available_worlds(), ["egypt"])
        self.assertEqual(self.wk.keys, 0)
        self.assertFalse(self.wk.keysplosion_claimed)

    # 2. Completing the Gargantuar milestone grants ten keys at once.
    def test_milestone_first_victory_grants_ten_keys(self) -> None:
        self.assertTrue(self.wk.record_level_victory(self.milestone))
        self.assertEqual(self.wk.keys, 10)
        self.assertEqual(self.wk.keys, KEYSPLOSION_KEYS)
        self.assertTrue(self.wk.keysplosion_claimed)

    # 13.5.2: egypt8 is an ordinary level now; it must not trigger.
    def test_13_5_2_egypt8_does_not_grant(self) -> None:
        self.assertFalse(self.wk.record_level_victory("egypt8"))
        self.assertEqual(self.wk.keys, 0)
        self.assertFalse(self.wk.keysplosion_claimed)

    # 5.3.1: egypt8 is the milestone; egypt6 must not trigger.
    def test_5_3_1_uses_egypt8(self) -> None:
        old = WorldKeys(Path(self.temp.name) / "perfil_531", version="5.3.1")
        self.assertEqual(old.milestone_level, "egypt8")
        self.assertFalse(old.record_level_victory("egypt6"))
        self.assertEqual(old.keys, 0)
        self.assertTrue(old.record_level_victory("egypt8"))
        self.assertEqual(old.keys, 10)
        self.assertTrue(old.keysplosion_claimed)

    # 8.8.1 (>= 7.1.1): Day 6 layout (user screenshot shows statue on level 6).
    def test_8_8_1_uses_egypt6(self) -> None:
        wk881 = WorldKeys(Path(self.temp.name) / "perfil_881", version="8.8.1")
        self.assertEqual(wk881.milestone_level, "egypt6")
        self.assertFalse(wk881.record_level_victory("egypt8"))
        self.assertTrue(wk881.record_level_victory("egypt6"))
        self.assertEqual(wk881.keys, 10)

    # Other levels do not grant any key.
    def test_other_levels_grant_nothing(self) -> None:
        levels = [lvl for lvl in ("egypt7", "egypt9", "egypt25", "pirate1", "intro1") if lvl != self.milestone]
        levels += ["egypt6", "egypt8"]
        for level in levels:
            if level == self.milestone:
                continue
            self.assertFalse(self.wk.record_level_victory(level), level)
        self.assertEqual(self.wk.keys, 0)
        self.assertFalse(self.wk.keysplosion_claimed)

    # 3. Completing the level again does not grant ten more keys.
    def test_replay_milestone_does_not_grant_more_keys(self) -> None:
        self.assertTrue(self.wk.record_level_victory(self.milestone))
        self.assertFalse(self.wk.record_level_victory(self.milestone))
        self.assertFalse(self.wk.record_level_victory(self.milestone))
        self.assertEqual(self.wk.keys, 10)

    # 4. The ten keys can be spent individually.
    def test_ten_keys_spent_individually(self) -> None:
        self.assertTrue(self.wk.record_level_victory(self.milestone))
        for index, world in enumerate(UNLOCKABLE_WORLDS):
            self.assertTrue(self.wk.open_world(world))
            self.assertEqual(self.wk.keys, 9 - index)
            self.assertTrue(self.wk.is_unlocked(world))
        self.assertEqual(self.wk.keys, 0)
        # No eleventh world can be opened without a key.
        self.assertEqual(len(UNLOCKABLE_WORLDS), 10)

    # 5. Any of the ten remaining worlds can be chosen.
    def test_can_choose_any_remaining_world(self) -> None:
        self.assertEqual(len(UNLOCKABLE_WORLDS), 10)
        for world in UNLOCKABLE_WORLDS:
            with tempfile.TemporaryDirectory() as tmp:
                wk = WorldKeys(Path(tmp))
                self.assertTrue(wk.record_level_victory(wk.milestone_level))
                self.assertTrue(wk.open_world(world))
                self.assertTrue(wk.is_unlocked(world))
                self.assertEqual(wk.keys, 9)

    # 6. There is no linear-chain obligation.
    def test_no_linear_obligation(self) -> None:
        self.assertTrue(self.wk.record_level_victory(self.milestone))
        # Open the last world first; no earlier world is needed.
        self.assertTrue(self.wk.open_world("modern"))
        self.assertTrue(self.wk.is_unlocked("modern"))
        self.assertFalse(self.wk.is_unlocked("pirate"))
        # Then the first unlockable world; order is free.
        self.assertTrue(self.wk.open_world("pirate"))
        self.assertEqual(self.wk.keys, 8)

    # 7. Unlocked worlds and keys persist after a restart.
    def test_state_persists_across_instances(self) -> None:
        self.assertTrue(self.wk.record_level_victory(self.milestone))
        self.assertTrue(self.wk.open_world("dino"))
        self.assertTrue(self.wk.open_world("future"))
        wk2 = WorldKeys(self.profile)
        self.assertTrue(wk2.keysplosion_claimed)
        self.assertEqual(wk2.keys, 8)
        self.assertTrue(wk2.is_unlocked("dino"))
        self.assertTrue(wk2.is_unlocked("future"))
        self.assertFalse(wk2.is_unlocked("pirate"))

    # 8. Keys and unlocks do not mix between playthroughs (partidas).
    def test_profiles_are_isolated(self) -> None:
        other = Path(self.temp.name) / "otra_partida"
        wk_other = WorldKeys(other)
        self.assertTrue(self.wk.record_level_victory(self.milestone))
        self.assertTrue(self.wk.open_world("modern"))
        self.assertEqual(wk_other.keys, 0)
        self.assertFalse(wk_other.keysplosion_claimed)
        self.assertFalse(wk_other.is_unlocked("modern"))
        self.assertEqual(wk_other.available_worlds(), ["egypt"])
        self.assertFalse(wk_other.open_world("modern"))
        # The other playthrough has its own Keysplosion.
        self.assertTrue(wk_other.record_level_victory(wk_other.milestone_level))
        self.assertEqual(wk_other.keys, 10)
        self.assertFalse(wk_other.is_unlocked("modern"))

    # 9. The system does not duplicate rewards.
    def test_no_duplicate_rewards(self) -> None:
        self.assertTrue(self.wk.record_level_victory(self.milestone))
        self.assertTrue(self.wk.open_world("cowboy"))
        keys_after_open = self.wk.keys
        # Re-opening an already opened world spends nothing.
        self.assertTrue(self.wk.open_world("cowboy"))
        self.assertEqual(self.wk.keys, keys_after_open)
        # Replaying the level grants nothing.
        self.assertFalse(self.wk.record_level_victory(self.milestone))
        self.assertEqual(self.wk.keys, keys_after_open)

    # 10. The map features for the unlocked worlds are correct.
    def test_unlocked_features_for_map(self) -> None:
        self.assertTrue(self.wk.record_level_victory(self.milestone))
        self.assertTrue(self.wk.open_world("pirate"))
        self.assertTrue(self.wk.open_world("modern"))
        features = self.wk.unlocked_features()
        self.assertIn(map_feature_for_world("egypt"), features)
        self.assertIn("pirate_stargate_start", features)
        self.assertIn("modern_stargate_start", features)
        self.assertNotIn("cowboy_stargate_start", features)

    def test_open_world_without_key_fails(self) -> None:
        self.assertFalse(self.wk.open_world("modern"))
        self.assertFalse(self.wk.is_unlocked("modern"))
        self.assertEqual(self.wk.available_worlds(), ["egypt"])

    def test_unknown_world_raises(self) -> None:
        for bad in ("atlantis", "egypt2", ""):
            with self.assertRaises(WorldKeysError):
                self.wk.is_unlocked(bad)
            with self.assertRaises(WorldKeysError):
                self.wk.open_world(bad)
            with self.assertRaises(WorldKeysError):
                map_feature_for_world(bad)

    def test_store_file_is_version_two_keysplosion(self) -> None:
        self.assertTrue(self.wk.record_level_victory(self.milestone))
        self.assertTrue(self.wk.open_world("lostcity"))
        data = json.loads((self.profile / "worldkeys.json").read_text(encoding="utf-8"))
        self.assertEqual(data["version"], 2)
        self.assertTrue(data["keysplosion_claimed"])
        self.assertEqual(data["keys"], 9)
        self.assertEqual(data["opened_worlds"], ["lostcity"])

    def test_all_world_ids_known(self) -> None:
        self.assertEqual(WORLD_IDS[0], FIRST_WORLD)
        self.assertEqual(len(WORLD_IDS), 11)
        self.assertEqual(len(UNLOCKABLE_WORLDS), 10)
        self.assertNotIn("egypt", UNLOCKABLE_WORLDS)


if __name__ == "__main__":
    unittest.main()
