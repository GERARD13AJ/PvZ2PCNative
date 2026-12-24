"""Build Mummy Memory I/II/III as hot-package level overrides for PvZ2 13.5.2.

Mummy Memory was played on Egypt Day 7, 16 and 23 until 6.7.1. 13.5.2 still
ships its code (CamelMinigameModule, ZombieCamelTouch) and data (camel_*_touch
zombie types, ZombieCamelTouchDefault, strings), but no level uses them. The
game itself loads ./No_Backup/hotpackagestorage/levels/<name>.rton before the
OBB copy, so writing egypt7/16/23.rton there restores the minigame through the
game's own update mechanism.

Each level keeps the 13.5.2 LevelDefinition header of the day it replaces
(LevelNumber, rewards, GameFeaturesToUnlock) and swaps only the gameplay:
no plants, no sun, no lawn mowers, no flags, small waves and a big last wave.
CamelMinigameProperties defaults were read from the 13.5.2 constructor
(0x951100): CardTypesUsed 4, CardMatchingTime 0.5, CardMatchTime 0,
CardNoMatchTime 1.5, InitialTutorialZombieRiseDelay 2, CamelSegmentRiseStagger
0.33, MinSpawnXStart 500, MinSpawnXEnd 200, MaxSpawnX 600,
AdditionalXBufferBetweenChains 50.

Usage: build_mummy_memory.py LEVELS_JSON_DIR OUTPUT_DIR
  LEVELS_JSON_DIR holds LEVELS_EGYPT7/16/23.json dumped from the user's OBB
  (tools/rton_dump.py). OUTPUT_DIR receives levels/egypt*.rton + .json.
"""
from __future__ import annotations

import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import rton_write  # noqa: E402

ONE, TWO, MANY = "camel_onehump_touch", "camel_twohump_touch", "camel_manyhump_touch"

LEVELS = {
    "egypt7": {
        "title": "[EGYPT_CHALLENGE_MINIGAME_A_NAME]",
        "tutorial": True,
        "card_types": 3,
        # The game's tutorial adds 9 cards of its own (3 + 6), so these waves must hold an
        # odd number of cards or the last one has no partner and the level cannot be won.
        "waves": [[ONE], [ONE, ONE], [TWO], [ONE, ONE, TWO], [TWO, TWO], [ONE, TWO, TWO, ONE]],
    },
    "egypt16": {
        "title": "[EGYPT_CHALLENGE_MINIGAME_B_NAME]",
        "tutorial": False,
        "card_types": 4,
        "waves": [[TWO], [ONE, ONE, TWO], [MANY], [TWO, TWO], [ONE, MANY, ONE], [TWO, MANY, TWO], [MANY, MANY, TWO, TWO]],
    },
    "egypt23": {
        "title": "[EGYPT_CHALLENGE_MINIGAME_C_NAME]",
        "tutorial": False,
        "card_types": 5,
        "waves": [[TWO, TWO], [MANY], [ONE, MANY, ONE], [TWO, TWO, TWO], [MANY, MANY], [TWO, MANY, TWO], [MANY, ONE, MANY, ONE], [MANY, MANY, MANY, TWO, TWO]],
    },
}

# Cards of each camel, read from the 13.5.2 minigame module (0x955a28, 0x955a4c). Day 7 was won
# with these and the nine of the tutorial (3 + 6).
CARDS = {ONE: 3, TWO: 4, MANY: 6}
TUTORIAL_CARDS = 9
ENGINE = {3: 45, 4: 74, 5: 108}  # cards of the waves by symbols: pvz2_mummy_cards_total in mummy_cards.cpp


def cards(spec: dict) -> int:
    return sum(CARDS[z] for wave in spec["waves"] for z in wave) + (TUTORIAL_CARDS if spec["tutorial"] else 0)


for _name, _spec in LEVELS.items():
    if cards(_spec) % 2:
        raise ValueError(f"{_name}: {cards(_spec)} cards; the last one has no partner and the level cannot be won")
    if cards(_spec) - (TUTORIAL_CARDS if _spec["tutorial"] else 0) != ENGINE[_spec["card_types"]]:
        raise ValueError(f"{_name}: the engine counts on other cards")

KEEP_HEADER = ("Description", "FirstRewardParam", "FirstRewardType", "FirstOutroNarrative",
               "LevelNumber", "Loot", "GameFeaturesToUnlock", "NormalPresentTable",
               "ShinyPresentTable", "StageModule", "Name", "ForceToWorldMap")


def build(name: str, spec: dict, original: dict) -> dict:
    header = original["objects"][0]["objdata"]
    level = {k: header[k] for k in KEEP_HEADER if k in header}
    level["MusicType"] = "MiniGame_A"
    level["Modules"] = [
        "RTID(CamelMinigame@CurrentLevel)",
        "RTID(ZombiesDeadWinCon@LevelModules)",
        "RTID(DefaultZombieWinCondition@LevelModules)",
        "RTID(NewWaves@CurrentLevel)",
    ]
    objects = [{"objclass": "LevelDefinition", "objdata": level}]
    objects.append({
        "aliases": ["CamelMinigame"],
        "objclass": "CamelMinigameProperties",
        "objdata": {
            "ShowTutorial": spec["tutorial"],
            "CardTypesUsed": spec["card_types"],
            "CardMatchingTime": 0.5,
            "CardMatchTime": 0.0,
            "CardNoMatchTime": 1.5,
            "InitialTutorialZombieRiseDelay": 2.0,
            "CamelSegmentRiseStagger": 0.33,
            "MinSpawnXStart": 500.0,
            "MinSpawnXEnd": 200.0,
            "MaxSpawnX": 600.0,
            "AdditionalXBufferBetweenChains": 50.0,
        },
    })
    waves = spec["waves"]
    objects.append({
        "aliases": ["NewWaves"],
        "objclass": "WaveManagerModuleProperties",
        "objdata": {"WaveManagerProps": "RTID(WaveManagerProps@CurrentLevel)"},
    })
    objects.append({
        "aliases": ["WaveManagerProps"],
        "objclass": "WaveManagerProperties",
        "objdata": {
            "FlagWaveInterval": len(waves) + 1,
            "SuppressFlagZombie": True,
            "WaveCount": len(waves),
            "Waves": [[f"RTID(Wave{i + 1}@CurrentLevel)"] for i in range(len(waves))],
        },
    })
    for i, wave in enumerate(waves):
        objects.append({
            "aliases": [f"Wave{i + 1}"],
            "objclass": "SpawnZombiesJitteredWaveActionProps",
            "objdata": {"Zombies": [{"Type": f"RTID({z}@ZombieTypes)"} for z in wave]},
        })
    return {"#comment": f"Mummy Memory ({name}) for PvZ2 PC Native", "objects": objects, "version": 1}


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    src, out = Path(sys.argv[1]), Path(sys.argv[2]) / "levels"
    out.mkdir(parents=True, exist_ok=True)
    for name, spec in LEVELS.items():
        original = json.loads((src / f"LEVELS_{name.upper()}.json").read_text(encoding="utf-8"))
        level = build(name, spec, original)
        (out / f"{name}.json").write_text(json.dumps(level, indent=2, ensure_ascii=False), encoding="utf-8")
        (out / f"{name}.rton").write_bytes(rton_write.encode(level))
        print(f"{name}: {len(spec['waves'])} waves, {spec['card_types']} symbols -> {out / (name + '.rton')}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
