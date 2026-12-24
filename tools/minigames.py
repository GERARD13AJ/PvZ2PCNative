"""The minigame screen the game still has inside but no longer opens.

PvZ 2 kept Vasebreaker's menu (state 23, "MiniGameDialog") after its button was taken out.
It shows the packs of one mode of ARCADE_CONFIG, three levels each. Here that file gets one
more mode, the last, with every pack; the engine shows that one (mods/minigames.cpp) and the
levels stay in a mode of their own too, before it, because a level takes its power-ups from
the first mode it is in. The levels are the game's own, copied over its unused test levels:
the adventure's ones cannot be listed, a level of that file always ends in the menu.
"""
from __future__ import annotations

import copy
import re

SCREEN, CONFIG = "HOTUI\\GAMEMODESELECTIONSCREEN", "ARCADE_CONFIG"
BUTTON, ALL = "MinigamesButton", "minigames"
PICTURE = ("UI_LawnLeapWorldRewards", "IMAGE_UI_LL_OFFERS_WORLD_VASEBREAKER_ICICLE")
BG = "IMAGE_UI_ARCADEMENU_BG_"
# pack: (mode, picture, [(level of the game, unused level that becomes its copy)])
PACKS = {
    "bowling": ("bowling", "BEACH", [("beach8", "dev/sandboxbeach"), ("beach24", "dev/beach_eventtest"), ("rifts/rift_001-050/rift_016", "dev/beach_raincoattest")]),
    "beghouled": ("beghouled", "TUTORIAL", [("modern8", "dev/sandboxmodern"), ("modern13", "dev/sandboxdark"), ("modern22", "dev/sandboxdino")]),
    "beghouled2": ("beghouled", "FUTURE", [("modern27", "dev/sandboxeighties"), ("lod_221", "dev/sandboxiceage"), ("lod_273", "dev/sandboxfuture")]),
    "laststand": ("laststand", "EGYPT", [("egypt18", "dev/sandboxegypt"), ("pirate14", "dev/sandboxpirate"), ("cowboy6", "dev/sandboxcowboy")]),
    "laststand2": ("laststand", "DARKAGES", [("dark6", "dev/dark_startingsun25"), ("iceage12", "dev/plantinclusiontest_01"), ("dino22", "dev/plantinclusiontest_02")]),
    "odd": ("odd", "WEST", [("dev/whacktest", "dev/whacktest"), ("dev/inivisighoul_test", "dev/inivisighoul_test"), ("dev/column_test", "dev/column_test")]),
}
# What a level gives or does because of its place in the adventure, the daily level or the rift.
FOREIGN = ("FirstRewardType", "FirstRewardParam", "FirstOutroNarrative", "ForceToWorldMap", "RepeatPlayForceToWorldMap", "IsLevelOfTheDay", "DraperPromo",
           "VictoryModule", "LevelMutator", "PerksDisabledInLevel", "PerksDisabledPerDifficulty")
FOREIGN_MODULES = ("LevelOfTheDayModule", "PerkActivator", "LevelDifficultyScaling", "WaveDuplicator", "LevelScoring")
TELLS = ("BEACH_INTRO_BOWLING", "BEGHOULED_INTRO", "EGYPT_CHALLENGE_LASTSTAND_A")   # explain the game; the rest is the adventure's story
CONVEYOR = {"rifts/rift_001-050/rift_016": "beach8"}    # the rift's one is for its own rules
LOCAL = re.compile(r"^RTID\(([^@()]*)@(?:CurrentLevel|\.)\)$")

NAMES = ("MINIGAMES_NAME", "MINIGAMES_TITLE", "MINIGAMES_PACK_BOWLING", "MINIGAMES_PACK_BEGHOULED", "MINIGAMES_PACK_BEGHOULED2", "MINIGAMES_PACK_LASTSTAND",
         "MINIGAMES_PACK_LASTSTAND2", "MINIGAMES_PACK_ODD", "MINIGAMES_ODD_1", "MINIGAMES_ODD_2", "MINIGAMES_ODD_3")
WORDS = {
    "es-es": ("Minijuegos", "Minijuegos y puzles", "Bolera", "Bezombied", "Bezombied 2", "Última defensa", "Última defensa 2", "Rarezas",
              "Aplasta al zombi", "Zombis invisibles", "Columnas"),
    "en-us": ("Minigames", "Minigames and Puzzles", "Bowling", "Beghouled", "Beghouled 2", "Last Stand", "Last Stand 2", "Oddities",
              "Whack a Zombie", "Invisi-ghoul", "Columns"),
    "fr-fr": ("Mini-jeux", "Mini-jeux et énigmes", "Bowling", "Beghouled", "Beghouled 2", "Ultime combat", "Ultime combat 2", "Curiosités",
              "Tape-zombie", "Zombies invisibles", "Colonnes"),
    "de-de": ("Minispiele", "Minispiele und Rätsel", "Bowling", "Beghouled", "Beghouled 2", "Letztes Gefecht", "Letztes Gefecht 2", "Kuriositäten",
              "Hau den Zombie", "Unsichtbare Zombies", "Spalten"),
    "it-it": ("Minigiochi", "Minigiochi e rompicapi", "Bowling", "Beghouled", "Beghouled 2", "Ultima difesa", "Ultima difesa 2", "Stranezze",
              "Acchiappa lo zombi", "Zombi invisibili", "Colonne"),
    "pt-br": ("Minijogos", "Minijogos e quebra-cabeças", "Boliche", "Beghouled", "Beghouled 2", "Última Defesa", "Última Defesa 2", "Esquisitices",
              "Acerte o Zumbi", "Zumbis invisíveis", "Colunas"),
}


def words(language: str) -> dict[str, str]:
    texts = dict(zip(NAMES, WORDS[language], strict=True))
    for pack in PACKS:
        name = f"MINIGAMES_PACK_{pack.upper()}"
        if pack != "odd":
            texts[f"{name}_LEVEL"] = texts[name] + " - {LEVEL_NUMBER}"
    return texts


def file_of(level: str) -> str:
    return "levels\\" + level.replace("/", "\\")


def used(objects: list[dict]) -> list[dict]:
    """The level and what it still asks for, straight or through others."""
    named = {a: o for o in objects for a in o.get("aliases", [])}
    keep, todo = [], [objects[0]]
    while todo:
        o = todo.pop()
        if any(o is k for k in keep):
            continue
        keep.append(o)

        def look(v) -> None:
            if isinstance(v, dict):
                any(look(x) for x in v.values())
            elif isinstance(v, list):
                any(look(x) for x in v)
            elif isinstance(v, str) and (m := LOCAL.match(v)):
                if m[1] not in named:
                    raise ValueError(f"{m[1]} is not in the level")
                todo.append(named[m[1]])
        look(o.get("objdata", {}))
    return [o for o in objects if any(o is k for k in keep)]


def level(root: dict, pack: str, number: int) -> dict:
    root = copy.deepcopy(root)
    d = root["objects"][0]["objdata"]
    if root["objects"][0]["objclass"] != "LevelDefinition":
        raise ValueError("the level does not begin with its definition")
    for key in FOREIGN:
        d.pop(key, None)
    if d.get("FirstIntroNarrative") not in TELLS:
        d.pop("FirstIntroNarrative", None)
    modules = []
    for m in d["Modules"]:
        name = m[5:].split("@")[0]
        if name not in FOREIGN_MODULES:
            modules.append("RTID(StandardIntro@LevelModules)" if name == "StandardRiftIntro" else m)
    if not any("BeghouledArcade@" in m for m in modules):
        modules.append("RTID(VaseBreakerArcade@LevelModules)")   # the one that writes down that it was won
    d["Modules"] = modules
    d["Loot"] = d.get("Loot") or "RTID(DefaultLoot@LevelModules)"
    d["LevelNumber"], d["Description"], d["FirstRewardParam"] = number, "", "big_moneybag"
    d["Name"] = f"[MINIGAMES_ODD_{number}]" if pack == "odd" else f"[MINIGAMES_PACK_{pack.upper()}_LEVEL]"
    root["objects"] = used(root["objects"])
    return root


def config(root: dict) -> dict:
    root = copy.deepcopy(root)
    modes = root["objects"][0]["objdata"]["ArcadeModes"]
    vases = modes[0]
    vases["LevelPacks"] = [p for p in vases["LevelPacks"] if p["ID"] != "vasebreaker_sandbox"]
    for p in vases["LevelPacks"]:
        p.pop("Toggles", None)                  # the last three worlds were behind switches of the server
        if p["ID"] == "vasebreaker_beach":
            p["BackdropImage"] = BG + "BEACH"
    packs = []
    for pack, (mode, picture, levels) in PACKS.items():
        packs.append({"ID": f"minigames_{pack}", "PackNameLocalizationKey": f"[MINIGAMES_PACK_{pack.upper()}]", "LayoutFile": "MiniGameLevelPack",
                      "BackdropImage": BG + picture, "Levels": [{"ID": spare} for _, spare in levels], "Reward": {"Type": "GiftBox"}})
        home = next((m for m in modes if m["ID"] == mode), None)
        if home is None:
            home = {"ID": mode, "ModeNameLocalizationKey": f"[MINIGAMES_PACK_{pack.upper()}]", "ArcadeMenuImage": vases["ArcadeMenuImage"], "DisplayInArcadeMenu": False,
                    # As in the game's other modes without an endless level: a name no level has.
                    "EndlessLevel": {"Level": {"ID": f"{mode}_endless"}, "RewardPowerUp": "powerupvasebreakermove", "RewardPowerUpAfterWave": 15},
                    "UnlockEndlessAfter": f"minigames_{pack}", "LevelPacks": []}
            modes.append(home)
        home["LevelPacks"].append(copy.deepcopy(packs[-1]))
    modes.append({**copy.deepcopy(vases), "ID": ALL, "ModeNameLocalizationKey": "[MINIGAMES_TITLE]", "LevelPacks": copy.deepcopy(vases["LevelPacks"]) + packs})
    return root


def screen(root: dict) -> dict:
    """Four places instead of three: adventure, Penny, arena and minigames."""
    root = copy.deepcopy(root)
    named = {a: o["objdata"] for o in root["objects"] for a in o.get("aliases", [])}
    for name, side, x in (("Adventure", "left", "2.5%"), ("Rift", "center", "-12.0%"), ("Joust", "center", "12.0%")):
        d = named[f"{name}ButtonContainer"]
        d["Width"], d["Height"] = {"Value": "23%"}, {"Value": "46%"}
        d["Anchor"] = {"AnchorPoint": side, "ParentAnchorPoint": side, "OffsetX": {"Value": x}, "OffsetY": {"Value": "0.0"}}
    box, button, text = (copy.deepcopy(named[f"Adventure{n}"]) for n in ("ButtonContainer", "Button", "Text"))
    box.update(Name="MinigamesButtonContainer", Children=[f"RTID({BUTTON}@.)", "RTID(MinigamesText@.)"],
               Anchor={"AnchorPoint": "right", "ParentAnchorPoint": "right", "OffsetX": {"Value": "-2.5%"}, "OffsetY": {"Value": "0.0"}})
    button.update(Name=BUTTON, Resources=[PICTURE[0]], UpImage=PICTURE[1], DownImage=PICTURE[1])
    text.update(Name="MinigamesText", Label="[MINIGAMES_NAME]")
    named["GameModeSelectionScreen"]["Children"].append("RTID(MinigamesButtonContainer@.)")
    waves = [o for o in root["objects"] if o["objclass"] == "HotUIPropertyAnimatorProperties"]
    mine = copy.deepcopy(next(o for o in waves if "RTID(AdventureButton@.)" in o["objdata"]["Targets"]))
    mine["objdata"]["Targets"] = [f"RTID({BUTTON}@.)"]
    mine["objdata"]["FirstTargetCurve"]["PhaseOffset"] = 0.3
    root["objects"] += [{"aliases": ["MinigamesButtonContainer"], "objclass": "HotUIWidgetProperties", "objdata": box},
                        {"aliases": [BUTTON], "objclass": "HotUIButtonProperties", "objdata": button},
                        {"aliases": ["MinigamesText"], "objclass": "HotUILabelProperties", "objdata": text}, mine]
    return root


def files(data) -> dict[str, dict]:
    """{name of the data file: its new contents}; data(name) reads one of the game's."""
    out = {SCREEN: screen(data(SCREEN)), CONFIG: config(data(CONFIG))}
    for pack, (_, _, levels) in PACKS.items():
        for number, (source, spare) in enumerate(levels, 1):
            data(file_of(spare))                # must exist: the game only opens names of its own index
            root = data(file_of(source))
            if source in CONVEYOR:
                belt = lambda r: next(o for o in r["objects"] if o.get("aliases") == ["ConveyorBelt"])
                belt(root)["objdata"] = belt(data(file_of(CONVEYOR[source])))["objdata"]
            out[file_of(spare)] = level(root, pack, number)
    return out
