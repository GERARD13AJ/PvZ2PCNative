"""THE INFINITE WORLD: one endless zone whose every round is in another world of PvZ 2.

Nothing of the first game is needed, nor a copy of the package: it is data in the hot-package folder and the
engine (infinite_world.cpp), which reads textures/infinite.txt. The user (2026-12-24): a mix of all the worlds,
drawn by lot, that also chooses how many zombies and how hard; two black chiles at most; opened with the keys the
eleven worlds of PvZ 2 give when they are finished. LOS ORÍGENES doesn't count: nobody has to own the first game.

add(obb, files, words_of) -> puts the island, its map, its rounds, rules and texts in `files`
pictures(obb, folder, places) -> lines for textures/patches.txt
"""
from __future__ import annotations

import copy
import math
import random
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter

import last_world_map as M

WORLD, NUMBER, DIFFICULTY = "infinite", 14, 7       # 7: two black chiles (extra_world.cpp)
# The game only knows the levels its package lists. A test level nothing uses lends its place: the engine changes
# its name for ours while the list is made. Its name has to be longer than ours.
LEVEL, LENT = "modern_dangerroom3", "tutorial_plantlevels2"
RULES = "InfiniteDangerRoomProps"
PLACES = "egypt pirate cowboy iceage lostcity future dark eighties dino beach modern".split()
# The world of the first game: one more place in the data that world makes (its endless pool, its own zombies).
# It has no key of its own, so it only comes when its data is here (infinite_world.cpp, can_come).
ORIGENES = "origenes"
# The level whose rules the place plays by: the endless zone of Los orígenes (last_world_levels.ENDLESS). The engine
# reads the level name to pick its pool, its music (the first game's pool song) and its plants (first_rules).
ORIGENES_RULES = "modern_dangerroom2"
# What a round starts with and what each wave adds, from three chiles to two black ones.
# With every plant the player has, very hard (the user). The game adds the third one again every round: there is no end.
STRENGTH = [(150, 35, 8), (200, 50, 12), (280, 70, 16), (380, 95, 22), (500, 125, 30)]
MIXES = 4                                          # as many ways of choosing who comes: see pool()
# Who may visit each world: the game itself sends them there in some level of its own.
GUESTS = {
    "egypt": "barrelroller pirate_captain seagull swashbuckler chicken_farmer piano poncho prospector mech_cone future_protector disco_mech future_jetpack dark_wizard dark_juggler "
             "beach_octopus iceage_hunter iceage_weaselhoarder lostcity_excavator lostcity_jane lostcity_bug lostcity_relichunter lostcity_crystalskull dino_bully modern_allstar",
    "pirate": "explorer piano poncho prospector west_bull future_protector disco_mech dark_wizard dark_juggler beach_octopus iceage_hunter lostcity_jane lostcity_bug "
              "lostcity_relichunter lostcity_crystalskull modern_balloon",
    "cowboy": "explorer pharaoh barrelroller seagull swashbuckler mech_cone future_protector football_mech future_jetpack dark_wizard dark_juggler dark_imp_dragon beach_octopus "
              "iceage_hunter iceage_dodo iceage_weaselhoarder lostcity_excavator lostcity_bug lostcity_crystalskull dino_bully modern_balloon modern_allstar",
    "future": "pharaoh seagull chicken_farmer piano west_bull dark_juggler iceage_hunter iceage_dodo iceage_weaselhoarder lostcity_excavator modern_newspaper",
    "dark": "explorer pharaoh tomb_raiser barrelroller pirate_captain seagull swashbuckler chicken_farmer piano poncho prospector west_bull mech_cone future_protector football_mech "
            "future_jetpack beach_octopus iceage_dodo iceage_weaselhoarder lostcity_excavator lostcity_jane lostcity_bug lostcity_crystalskull modern_allstar",
    "beach": "explorer pharaoh pirate_captain seagull swashbuckler piano poncho prospector mech_cone future_protector football_mech future_jetpack dark_juggler iceage_hunter "
             "lostcity_excavator lostcity_jane lostcity_bug lostcity_crystalskull modern_balloon modern_allstar",
    "iceage": "explorer pirate_captain seagull swashbuckler chicken_farmer piano poncho prospector mech_cone future_protector football_mech disco_mech future_jetpack dark_wizard "
              "dark_juggler dark_imp_dragon beach_octopus lostcity_excavator lostcity_bug lostcity_relichunter modern_newspaper modern_balloon modern_allstar",
    "lostcity": "explorer pharaoh barrelroller pirate_captain swashbuckler chicken_farmer piano poncho prospector mech_cone football_mech disco_mech future_jetpack dark_wizard "
                "dark_juggler dark_imp_dragon modern_balloon",
    "eighties": "pharaoh pirate_captain chicken_farmer piano poncho west_bull disco_mech dark_wizard dark_imp_dragon beach_octopus iceage_dodo iceage_weaselhoarder "
                "lostcity_excavator lostcity_jane modern_newspaper modern_balloon modern_allstar",
    "dino": "pharaoh barrelroller pirate_captain chicken_farmer prospector mech_cone future_protector football_mech disco_mech future_jetpack dark_wizard beach_octopus iceage_hunter "
            "iceage_dodo iceage_weaselhoarder lostcity_jane lostcity_relichunter modern_newspaper modern_balloon modern_allstar",
    "modern": "explorer pharaoh pirate_captain seagull swashbuckler chicken_farmer piano prospector west_bull mech_cone future_protector football_mech disco_mech future_jetpack "
              "dark_wizard dark_juggler dark_imp_dragon beach_octopus iceage_hunter iceage_dodo iceage_weaselhoarder lostcity_excavator lostcity_jane lostcity_relichunter "
              "lostcity_crystalskull dino_bully",
}
# One deck for every place, so with what each of them can't do without: night, water, ice, graves and dinosaurs.
STARTING = ["sunflower", "sunshroom", "peashooter", "puffshroom", "cabbagepult", "wallnut", "lilypad", "hotpotato", "gravebuster", "perfumeshroom"]
EXCLUDED = ["empea", "goldleaf", "thymewarp"]

# In the order of last_world_text.NAMES. Nothing here says what is inside (the user, 2026-12-24).
WORDS = {
    "es-es": ("El mundo infinito", "El mundo infinito", "???", "???", "???", "El mundo infinito - Ronda {LEVEL_NUMBER}", "¡Tu viaje al mundo infinito!",
              "Llave del mundo infinito", "Obtuviste acceso al mundo infinito.", "Trofeo del mundo infinito", "¡Has llegado más lejos que nadie!",
              "El mundo infinito", "El mundo infinito - Ronda {LEVEL_NUMBER}", "¡Te damos la bienvenida al mundo infinito!", "¡Ya disponible el mundo infinito!",
              "¡Hola, vecino! ¡Bienvenido al mundo infinito!", "¡Cada ronda es en un sitio distinto! ¡Ni yo sé cuál toca ahora!"),
    "en-us": ("The Infinite World", "The Infinite World", "???", "???", "???", "The Infinite World - Round {LEVEL_NUMBER}", "Your Trip to the Infinite World!",
              "Key to the Infinite World", "You have secured access to the infinite world.", "Trophy of the Infinite World", "You went further than anybody!",
              "The Infinite World", "The Infinite World - Round {LEVEL_NUMBER}", "Welcome to the Infinite World!", "The Infinite World is now available!",
              "Howdy, neighbor! Welcome to the Infinite World!", "Every round is somewhere else! Even I don't know what's next!"),
    "fr-fr": ("Le monde infini", "Le monde infini", "???", "???", "???", "Le monde infini - Manche {LEVEL_NUMBER}", "Votre voyage vers le monde infini !",
              "Clé du monde infini", "Vous avez sécurisé l'accès au monde infini.", "Trophée du monde infini", "Vous êtes allé plus loin que tout le monde !",
              "Le monde infini", "Le monde infini - Manche {LEVEL_NUMBER}", "Bienvenue dans le monde infini !", "Le monde infini est maintenant disponible !",
              "Salut, l'ami ! Bienvenue dans le monde infini !", "Chaque manche est ailleurs ! Même moi, je ne sais pas où !"),
    "de-de": ("Die unendliche Welt", "Die unendliche Welt", "???", "???", "???", "Die unendliche Welt – Runde {LEVEL_NUMBER}", "Deine Reise in die unendliche Welt!",
              "Schlüssel zur unendlichen Welt", "Du hast Zugang zur unendlichen Welt erhalten.", "Trophäe der unendlichen Welt", "Du bist weiter gekommen als alle anderen!",
              "Die unendliche Welt", "Die unendliche Welt – Runde {LEVEL_NUMBER}", "Willkommen in der unendlichen Welt!", "Die unendliche Welt ist jetzt verfügbar!",
              "Hey Nachbar! Willkommen in der unendlichen Welt!", "Jede Runde ist woanders! Nicht mal ich weiß, wo!"),
    "it-it": ("Il mondo infinito", "Il mondo infinito", "???", "???", "???", "Il mondo infinito - Round {LEVEL_NUMBER}", "Il tuo viaggio nel mondo infinito!",
              "Chiave del mondo infinito", "Hai ottenuto l'accesso al mondo infinito.", "Trofeo del mondo infinito", "Sei arrivato più lontano di tutti!",
              "Il mondo infinito", "Il mondo infinito - Round {LEVEL_NUMBER}", "Ti diamo il benvenuto nel mondo infinito!", "Il mondo infinito è ora disponibile!",
              "Come butta, vicino?! Benvenuto nel mondo infinito!", "Ogni round è in un posto diverso! Nemmeno io so quale!"),
    "pt-br": ("O Mundo Infinito", "O Mundo Infinito", "???", "???", "???", "O Mundo Infinito - Rodada {LEVEL_NUMBER}", "Sua viagem ao mundo infinito!",
              "Chave do Mundo Infinito", "Você garantiu o acesso ao mundo infinito.", "Troféu do Mundo Infinito", "Você foi mais longe do que todo mundo!",
              "O Mundo Infinito", "O Mundo Infinito - Rodada {LEVEL_NUMBER}", "Estas são as boas-vindas ao Mundo Infinito!", "O Mundo Infinito está disponível!",
              "Olá, vizinho! Este é o Mundo Infinito!", "Cada rodada é em outro lugar! Nem eu sei qual é a próxima!"),
}
ROUND = {"es-es": ("Ronda", "Difícil", "Muy difícil", "Extrema", "Un chile negro", "Dos chiles negros"),
         "en-us": ("Round", "Hard", "Very hard", "Extreme", "One black chile", "Two black chiles"),
         "fr-fr": ("Manche", "Difficile", "Très difficile", "Extrême", "Un piment noir", "Deux piments noirs"),
         "de-de": ("Runde", "Schwer", "Sehr schwer", "Extrem", "Eine schwarze Chili", "Zwei schwarze Chilis"),
         "it-it": ("Round", "Difficile", "Molto difficile", "Estrema", "Un peperoncino nero", "Due peperoncini neri"),
         "pt-br": ("Rodada", "Difícil", "Muito difícil", "Extrema", "Uma pimenta preta", "Duas pimentas pretas")}

# The buttons of the game's own screen between rounds, in this world (the user, 2026-12-24). The names fit where the
# game writes its own: 31 letters with the brackets.
GO, STOP = "DANGER_ROOM_INFINITE_GO", "DANGER_ROOM_INFINITE_STOP"
BUTTONS = {"es-es": ("ACEPTAR EL RETO", "DEJARLO AQUÍ"),
           "en-us": ("TAKE THE CHALLENGE", "LEAVE IT HERE"),
           "fr-fr": ("RELEVER LE DÉFI", "S'ARRÊTER LÀ"),
           "de-de": ("ANNEHMEN", "HIER AUFHÖREN"),
           "it-it": ("ACCETTA LA SFIDA", "FERMATI QUI"),
           "pt-br": ("ACEITAR O DESAFIO", "PARAR POR AQUI")}


def name_of(place: str, strength: int) -> str:
    return f"DANGER_ROOM_INFINITE_{place.upper()}_{strength + 1}_LEVEL_NAME"


def words(language: str, present: dict[str, str], origins: str | None = None) -> dict[str, str]:
    """`present`: the texts of the game, for the names it gives its worlds. `origins`: what Los orígenes is
    called in this language, when its place is in the mix (its data is made by that world)."""
    from last_world_text import DAVE, NAMES
    lines = list(WORDS[language])
    if len(lines) != len(NAMES):
        raise ValueError(f"{language}: {len(lines)} texts of {len(NAMES)}")
    lines[-2:] = [d + line for d, line in zip(DAVE, lines[-2:])]
    texts = {n.replace("{}", WORLD.upper()): t for n, t in zip(NAMES, lines)} | {f"WORLD_PREVIEW_{WORLD.upper()}_HIGHLIGHT_COUNT": "1"}
    texts |= dict(zip((GO, STOP), BUTTONS[language]))
    turn, *hard = ROUND[language]
    for place in PLACES:
        for s, how in enumerate(hard):
            texts[name_of(place, s)] = f"{present[f'WORLD_NAME_{place.upper()}']} - {turn} {{LEVEL_NUMBER}} - {how}"
    if origins is not None:
        for s, how in enumerate(hard):
            texts[name_of(ORIGENES, s)] = f"{origins} - {turn} {{LEVEL_NUMBER}} - {how}"
    return texts


def pool(own: list[tuple[int, str]], guests: list[tuple[int, str]], mix: int, rnd: random.Random) -> tuple[list[str], float]:
    """(who comes, how many points more or less) out of [(cost, type)]: the world's own people always, and visitors.
    0: everybody and two visitors. 1: a crowd of cheap ones. 2: few and tough. 3: the usual ones and four visitors."""
    own, giants = sorted(o for o in own if o[0] < 1500), [o for o in own if o[0] >= 1500]
    cheap, dear = [g for g in guests if g[0] <= 350], [g for g in guests if g[0] > 350]
    visit = lambda some, n: rnd.sample(some, min(n, len(some)))  # noqa: E731
    if mix == 1:
        who, more = own[:max(3, len(own) * 2 // 3)] + visit(cheap, 2), 1.2
    elif mix == 2:
        who, more = own[:1] + own[len(own) // 2:] + giants + visit(dear, 2), 1.0
    elif mix == 3:
        who, more = [o for o in own if o[0] <= 400] + giants + visit(cheap, 2) + visit(dear, 2), 1.05
    else:
        who, more = own + giants + visit(guests, 2), 1.0
    return [z for _, z in who], more


def rounds(obb) -> dict[str, dict]:
    """levels/infinite/<place>_<strength>_<mix>: each world's own endless zone, with its dangers and mowers, that goes on in ours."""
    alias = lambda n: {o["aliases"][0]: o["objdata"] for o in obb.data(n)["objects"] if o.get("aliases")}  # noqa: E731
    kinds, sheets = alias("zombietypes"), alias("zombieproperties")
    cost = lambda z: int(sheets[kinds[z]["Properties"][5:].split("@")[0]]["WavePointCost"])  # noqa: E731
    out = {}
    for place in PLACES:
        source = obb.data(f"levels\\{place}_dangerroom")
        for s, (first, wave, more) in enumerate(STRENGTH):
            for mix in range(MIXES):
                root = copy.deepcopy(source)
                root["#comment"] = f"{WORLD} {place} {s} {mix}"
                found = set()
                for o in root["objects"]:
                    d = o["objdata"]
                    if o["objclass"] == "LevelDefinition":
                        d.update(ForceNextLevel=LEVEL, Name=f"[{name_of(place, s)}]")
                    elif o["objclass"] == "DangerRoomModuleProperties":
                        d["WorldSpecificProperties"] = f"RTID({RULES}@PropertySheets)"
                    elif o["objclass"] == "DangerRoomJitteredWaveGenerator":
                        own = [z[5:].split("@")[0] for z in d["ZombiePool"]]
                        who, k = pool([(cost(z), z) for z in own], [(cost(z), z) for z in GUESTS[place].split()], mix, random.Random(f"{place} {s} {mix}"))
                        d.update(StartingPoints=round(first * k), BasePointIncrementPerWave=round(wave * k), BasePointIncrementPerLevel=more,
                                 ZombiePool=[f"RTID({z}@ZombieTypes)" for z in who])
                    else:
                        continue
                    found.add(o["objclass"])
                if len(found) != 3:
                    raise ValueError(f"{place}_dangerroom is not as expected: {found}")
                out[f"levels/{WORLD}/{place}_{s}_{mix}"] = root
    return out


def origins(base: dict, kinds: dict, sheets: dict) -> dict[str, dict]:
    """Los orígenes as one more place of the infinite world: the pool garden of its endless zone, with its own
    zombies and its own way of drawing them. `base` is that zone (last_world_levels.endless); kinds and sheets are
    the zombie files of the world, for what each of its zombies is worth. Only that world's data calls this."""
    zprops = {o["aliases"][0]: o["objdata"] for o in sheets["objects"] if o.get("aliases")}
    prop = {o["aliases"][0]: o["objdata"]["Properties"][5:].split("@")[0] for o in kinds["objects"] if o.get("aliases")}

    def cost(z: str) -> int:
        return int(zprops[prop[z]]["WavePointCost"])

    out = {}
    for s, (first, wave, more) in enumerate(STRENGTH):
        for mix in range(MIXES):
            root = copy.deepcopy(base)
            root["#comment"] = f"{WORLD} {ORIGENES} {s} {mix}"
            found = set()
            for o in root["objects"]:
                d = o["objdata"]
                if o["objclass"] == "LevelDefinition":
                    d.update(ForceNextLevel=LEVEL, Name=f"[{name_of(ORIGENES, s)}]")
                elif o["objclass"] == "DangerRoomModuleProperties":
                    d["WorldSpecificProperties"] = f"RTID({RULES}@PropertySheets)"
                elif o["objclass"] == "DangerRoomJitteredWaveGenerator":
                    own = [z[5:].split("@")[0] for z in d["ZombiePool"]]
                    who, k = pool([(cost(z), z) for z in own], [], mix, random.Random(f"{ORIGENES} {s} {mix}"))
                    d.update(StartingPoints=round(first * k), BasePointIncrementPerWave=round(wave * k), BasePointIncrementPerLevel=more,
                             ZombiePool=[f"RTID({z}@ZombieTypes)" for z in own if z in who])
                else:
                    continue
                found.add(o["objclass"])
            if found != {"LevelDefinition", "DangerRoomModuleProperties", "DangerRoomJitteredWaveGenerator"}:
                raise ValueError(f"the endless zone of Los orígenes is not as expected: {found}")
            out[f"levels/{WORLD}/{ORIGENES}_{s}_{mix}"] = root
    return out


def finished(worlds: dict, data: dict) -> list[tuple[int, int, str]]:
    """(number of the world, number of its last day in the save, name) of the eleven whose bosses give a key."""
    inside = {o["objdata"].get("m_worldName"): o["objdata"] for o in data["objects"]}
    out = []
    for row in worlds["objects"][0]["objdata"]["MapList"]:
        if row["MapName"] in PLACES:
            w = inside[row["MapName"]]
            out.append((w["m_worldId"], int(next(e["m_eventId"] for e in w["m_eventList"] if e.get("m_dataString") == row["LastLevel"][0])), row["MapName"]))
    if len(out) != len(PLACES):
        raise ValueError(f"only {len(out)} worlds of {len(PLACES)}")
    return out


def world_map(worlds: dict, data: dict) -> None:
    listed = worlds["objects"][0]["objdata"]["MapList"]
    row = copy.deepcopy(next(m for m in listed if m["MapName"] == "modern"))
    row.update(MapName=WORLD, UnlockedFrom="", EntryPoint=f"{WORLD}_level_danger_room", Difficulty=DIFFICULTY, LastLevel=[LEVEL],
               PreviewEventPanel="IMAGE_BACKGROUNDS_BACKGROUND_LOD_BIRTHDAY_TEXTURE", PreviewResGroup="DelayLoad_Background_FrontLawn_Birthday")
    row["WorldResources"]["ID"] = NUMBER - 1
    listed.append(row)
    inside = copy.deepcopy([o for o in data["objects"] if o["objdata"].get("m_worldName") == "modern"][-1])
    inside["uid"] = "2.0.0e14e14a"
    d = inside["objdata"]
    far = [p for p in d["m_mapPieces"] if p.get("m_parallaxLayer") or p.get("m_imageID", 0) >= 100]
    here = {"x": 760.0, "y": 300.0}                  # the zone's own place, in the middle of what the screen shows first
    pieces = M.island(M.GRASS, (here["x"], here["y"]), 1, (M.TOMB, 178, -58, 1.0, 0))
    for top, x, y, n, thing in ((M.STONE, 330, 190, 2, (M.LAMP, 225, -205, 1.0, 0)), (M.MEADOW, 1190, 170, 3, (M.LANTERN, 205, -290, 0.9, 0)),
                                (M.RUBBLE, 1230, 480, 4, (M.DEAD_END, 230, -110, 1.0, 0)), (M.MEADOW, 300, 480, 5, (M.TREE, 120, -420, 0.9, -1))):
        pieces += M.island(top, (float(x), float(y)), n, thing)
    d["m_mapPieces"] = pieces + far
    d.update(m_worldName=WORLD, m_worldId=NUMBER, m_resGroupID=NUMBER - 1, m_eventList=[
        {"m_position": here, "m_eventType": "level", "m_eventSubType": "none", "m_name": f"{WORLD}_level_danger_room", "m_dataString": LEVEL, "m_displayText": "10013",
         "m_worldMapTutorialVisibleWhen": "unlocked", "m_levelNodeType": "normal", "m_eventId": "1"}])
    data["objects"].append(inside)


def add(obb, files: dict[str, dict]) -> list[tuple[int, int, str]]:
    """Everything but the texts and the pictures, on top of what `files` already has. -> finished()"""
    worlds, data = files["worldmaplist"], files["worldmapdata"]
    won = finished(worlds, data)
    files["worldmaplist_without"] = copy.deepcopy(worlds)  # served instead when the player switches the world off
    world_map(worlds, data)
    files |= (levels := rounds(obb))
    files[f"levels/{LEVEL}"] = levels[f"levels/{WORLD}/{PLACES[0]}_0_0"]
    sheets = files["propertysheets"]
    sheets["objects"].append({"aliases": [RULES], "objclass": "WorldSpecificDangerRoomProperties", "objdata": {"StartingPlants": STARTING, "ExcludeList": EXCLUDED}})
    next(o for o in sheets["objects"] if o.get("objclass") == "TreasureYetiExcludelistProps")["objdata"]["LevelExcludelist"].append(LEVEL)
    return won


def prizes(obb, kinds: dict | None = None) -> list[str]:
    """Lines for infinite.txt: what the shop sells and the worlds do not give, the most common first, with its name in each language."""
    plants = [o["objdata"] for o in (kinds or obb.data("planttypes"))["objects"] if o.get("objdata", {}).get("Premium") and "IntegerID" in o["objdata"]]
    order = {"common": 0, "uncommon": 1, "rare": 2, "epic": 3, "legendary": 4}
    plants.sort(key=lambda p: (order.get(p.get("Rarity"), 5), p["IntegerID"]))
    out, called = [], {}
    for language in WORDS:
        values = obb.data(f"lawnstrings-{language}")["objects"][0]["objdata"]["LocStringValues"]
        called[language[:2]] = dict(zip(values[::2], values[1::2]))
    for p in plants:
        kind = p["TypeName"]
        if all(kind.upper() in texts for texts in called.values()):
            out.append(f"prize {p['IntegerID']} {kind} " + "|".join(f"{language}={texts[kind.upper()].strip()}" for language, texts in called.items()))
    return out


def guests(kinds: dict) -> list[str]:
    """Lines for infinite.txt: the plants of the first game, that come too for whoever has that world and has met them there."""
    return [f"guest {o['objdata']['IntegerID']} {o['objdata']['TypeName']}" for o in kinds["objects"]
            if (name := o.get("objdata", {}).get("TypeName", "")).startswith("classic_") and not name.endswith("_fed") and name not in ("classic_flowerpot", "classic_gravebuster")]


def notes(won: list[tuple[int, int, str]], place: str, prize: list[str], origins: bool = False) -> str:
    """textures/infinite.txt, for infinite_world.cpp. place: the picture its island is painted over, or - if it has one of its own.
    origins: Los orígenes is one more place (only its own world's data has its levels)."""
    return "\n".join(["# the infinite world: its level, and the unused one that lends it its place in the game's list", f"level {LEVEL} {LENT}",
                      "# whose pictures it uses: the island's, and those of its map", f"island {place}", "maps MODERN",
                      "# its two buttons between rounds: go on, and leave it there", f"buttons [{GO}] [{STOP}]",
                      "# what a round won gives while the player has not got it: number, plant, and its name in each language", *prize,
                      "# a key for each: number of the world and of its last day in the save", *(f"key {w} {e} {n}" for w, e, n in won),
                      "# a place, how many strengths, how many mixes, and a level whose rules it has", *(f"place {p} {len(STRENGTH)} {MIXES} {ORIGENES_RULES if p == ORIGENES else '-'}" for p in (*PLACES, ORIGENES) if origins or p != ORIGENES)]) + "\n"


# ---- the island ----------------------------------------------------------------------------------------------

SIZE = (689, 1223)


def island(atlas: Image.Image, spots: dict[str, tuple[int, int, int, int]]) -> Image.Image:
    """A piece of every world on one rock made of all of them, before an open portal. All of it is the game's own art."""
    W, H = SIZE
    out = Image.new("RGBA", SIZE, (0, 0, 0, 0))
    crop = lambda n: atlas.crop((spots[n][0], spots[n][1], spots[n][0] + spots[n][2], spots[n][1] + spots[n][3]))  # noqa: E731
    glow, ring = crop("UNIVERSE_PORTAL_UNIVERSE_PORTAL_755X755"), crop("UNIVERSE_PORTAL_UNIVERSE_PORTAL_763X763")
    for picture, size, y in ((glow, 688, -6), (ring, 560, 58)):
        p = picture.resize((size, size), Image.LANCZOS)
        out.alpha_composite(p, ((W - size) // 2, max(0, y)), (0, max(0, -y)))
    own = {p: crop(f"WORLDS_{p.upper()}") for p in PLACES}

    # The rock: a slice of each world's own, side by side.
    rock, rnd = Image.new("RGBA", SIZE, (0, 0, 0, 0)), random.Random(14)
    top, tip, order = 560, 1190, ["iceage", "pirate", "eighties", "egypt", "dark", "lostcity", "modern", "cowboy", "dino", "beach", "future"]
    # Where the ground of each ends and its rock begins, as a part of its height.
    begins = {"iceage": 0.62, "pirate": 0.60, "eighties": 0.57, "egypt": 0.54, "dark": 0.76, "lostcity": 0.80, "modern": 0.53, "cowboy": 0.50, "dino": 0.66, "beach": 0.60, "future": 0.52}
    x0, wide = 18, W - 36
    for i, p in enumerate(order):
        pic = own[p]
        body = pic.crop((int(pic.width * 0.33), int(pic.height * begins[p]), int(pic.width * 0.63), int(pic.height * min(0.92, begins[p] + 0.24))))
        body = body.resize((wide // 3, tip - top), Image.LANCZOS)
        solid = Image.new("RGBA", body.size, tuple(int(v) for v in np.asarray(body)[np.asarray(body)[..., 3] > 200][:, :3].mean(0)) + (255,))
        solid.alpha_composite(body)
        a, b = x0 + wide * i / len(order), x0 + wide * (i + 1) / len(order)
        cut = Image.new("L", SIZE, 0)
        lean = lambda x, t: x + (W / 2 + 10 - x) * t ** 1.5  # noqa: E731 - all of them meet at the tip
        ImageDraw.Draw(cut).polygon([(lean(a, t / 20), top + (tip - top) * t / 20) for t in range(21)] + [(lean(b, t / 20), top + (tip - top) * t / 20) for t in range(20, -1, -1)], fill=255)
        layer = Image.new("RGBA", SIZE, (0, 0, 0, 0))
        layer.paste(solid, (int(max(0, min(W - solid.width, (a + b) / 2 - solid.width / 2 + (W / 2 - (a + b) / 2) * 0.35))), top))
        layer.putalpha(ImageChops.multiply(layer.getchannel("A"), cut))
        side = 1.12 - 0.62 * abs(i / (len(order) - 1) - 0.36)
        shaded = ImageEnhance.Brightness(layer.convert("RGB")).enhance(side).convert("RGBA")
        shaded.putalpha(layer.getchannel("A"))
        rock.alpha_composite(shaded)
    # A jagged edge at both sides, an outline as the game's islands have, and light in the joints.
    edge = Image.new("L", SIZE, 0)
    left = [(x0 + (W / 2 + 10 - x0) * (t / 16) ** 1.5 + rnd.uniform(-9, 9), top + (tip - top) * t / 16) for t in range(17)]
    right = [(x0 + wide + (W / 2 + 10 - x0 - wide) * (t / 16) ** 1.5 + rnd.uniform(-9, 9), top + (tip - top) * t / 16) for t in range(17)]
    ImageDraw.Draw(edge).polygon(left + right[::-1], fill=255)
    rock.putalpha(ImageChops.multiply(rock.getchannel("A"), edge))
    joints = Image.new("RGBA", SIZE, (0, 0, 0, 0))
    for width, colour in ((8, (40, 215, 235, 110)), (3, (205, 250, 255, 215))):
        layer = Image.new("RGBA", SIZE, colour[:3] + (0,))
        d = ImageDraw.Draw(layer)
        for i in range(1, len(order)):
            x = x0 + wide * i / len(order)
            n = random.Random(i)
            d.line([(x + (W / 2 + 10 - x) * (t / 24) ** 1.5 + n.uniform(-4, 4), top + (tip - 30 - top) * t / 24) for t in range(25)], fill=colour, width=width, joint="curve")
        joints.alpha_composite(layer.filter(ImageFilter.GaussianBlur(4 if width == 8 else 0.8)))
    joints.putalpha(ImageChops.multiply(joints.getchannel("A"), rock.getchannel("A")))
    rock.alpha_composite(joints)
    shell = rock.getchannel("A").filter(ImageFilter.MaxFilter(7))
    line = Image.new("RGBA", SIZE, (26, 18, 34, 255))
    line.putalpha(shell)

    # What each world is known for, in two rows; the ground of the first covers where those behind end.
    def stand(p: str, x: float, ground: float, height: float, upto: float) -> None:
        pic = own[p].crop((0, 0, own[p].width, int(own[p].height * upto)))
        k = height / pic.height
        pic = pic.resize((int(pic.width * k), int(height)), Image.LANCZOS)
        place = Image.new("RGBA", SIZE, (0, 0, 0, 0))
        px, py = int(x - pic.width / 2), int(ground - pic.height)
        place.alpha_composite(pic, (max(0, px), max(0, py)), (max(0, -px), max(0, -py)))
        under = Image.new("RGBA", SIZE, (18, 12, 30, 0))
        under.putalpha(ImageChops.multiply(ImageChops.offset(place.getchannel("A"), 0, 5).filter(ImageFilter.GaussianBlur(7)), out.getchannel("A")).point(lambda v: v * 150 // 255))
        out.alpha_composite(under)
        out.alpha_composite(place)

    for p, x, ground, height, upto in (("dark", 344, 420, 372, 0.56), ("lostcity", 176, 446, 330, 0.60), ("iceage", 520, 446, 326, 0.56),
                                       ("future", 612, 520, 262, 0.44), ("beach", 84, 520, 268, 0.46), ("dino", 262, 520, 250, 0.52), ("cowboy", 446, 520, 246, 0.46)):
        stand(p, x, ground, height, upto)
    out.alpha_composite(line)
    out.alpha_composite(rock)
    behind = out.copy()
    for p, x, ground, height, upto in (("eighties", 118, 640, 268, 0.53), ("modern", 572, 640, 250, 0.52), ("pirate", 252, 650, 292, 0.57), ("egypt", 424, 650, 276, 0.54)):
        stand(p, x, ground, height, upto)
    # The ground ends in a curve, with its shadow on the rock.
    n = random.Random(3)
    rim = [(8 + (W - 16) * t / 40, 578 + 54 * math.sin(math.pi * t / 40) ** 0.8 + n.uniform(-4, 4)) for t in range(41)]
    keep = Image.new("L", SIZE, 0)
    ImageDraw.Draw(keep).polygon([(8, 0), (W - 8, 0)] + rim[::-1], fill=255)
    shade = Image.new("L", SIZE, 0)
    ImageDraw.Draw(shade).line([(x, y + 12) for x, y in rim], fill=210, width=34)
    ink = Image.new("RGBA", SIZE, (14, 8, 24, 0))
    ink.putalpha(ImageChops.multiply(shade.filter(ImageFilter.GaussianBlur(11)), behind.getchannel("A")))
    behind.alpha_composite(ink)
    whole = Image.composite(out, behind, keep)
    mark = Image.new("RGBA", SIZE, (26, 18, 34, 0))
    ImageDraw.Draw(mark).line(rim, fill=(26, 18, 34, 255), width=6, joint="curve")
    mark.putalpha(ImageChops.multiply(mark.getchannel("A"), whole.getchannel("A").filter(ImageFilter.MaxFilter(5)).point(lambda v: 255 if v > 60 else 0)))
    whole.alpha_composite(mark)
    return whole


# Where each key goes, in units of the small island (345x612), in the order of PLACES.
KEY_SPOTS = [(32, 150), (76, 142), (32, 200), (80, 194), (34, 248), (82, 246), (268, 142), (312, 150), (264, 194), (312, 200), (288, 246)]


def world_keys(obb, lock) -> list[Image.Image]:
    """The key each world gives when it is finished, as the game draws it."""
    group = next(g for g in obb.rton("\\RESOURCES.RTON")["groups"] if g["id"] == "CollectableKeys_1536")
    spots = {r["id"].removeprefix("IMAGE_WORLDKEY_ICON_KEY_").lower(): (r["ax"], r["ay"], r["ax"] + r["aw"], r["ay"] + r["ah"]) for r in group["resources"] if "ax" in r}
    sheet = lock.atlas(obb, "CollectableKeys_1536")
    return [sheet.crop(spots[p]) for p in PLACES]


def shadow(key: Image.Image) -> Image.Image:
    """A key still to be won: its shape, dark."""
    grey = ImageEnhance.Brightness(ImageEnhance.Color(key.convert("RGB")).enhance(0.15)).enhance(0.36).convert("RGBA")
    grey.putalpha(key.getchannel("A"))
    return grey


def pictures(obb, resources: dict, folder: Path, places: dict[int, tuple[int, int]]) -> list[str]:
    """Lines for patches.txt: the island in chains, each key lit when its world is finished, and open with all of them."""
    import zlib

    import last_world_lock as lock
    from last_world_art import bleed
    group = next(g for g in resources["groups"] if g["id"] == "UI_Universe_1536")
    spots = {r["id"].removeprefix("IMAGE_UI_UNIVERSE_").removeprefix("UNIVERSE_") if "PORTAL" not in r["id"] else r["id"].removeprefix("IMAGE_UI_UNIVERSE_"): (r["ax"], r["ay"], r["aw"], r["ah"])
             for r in group["resources"] if "ax" in r}
    great = bleed(island(lock.atlas(obb, "UI_Universe_1536"), spots))
    small = (345, 612)
    free = {1536: great, 768: great.resize(small, Image.LANCZOS)}
    keys = world_keys(obb, lock)
    shut, live = lock.closed(obb, free, keys[0])
    # The eleven of them, at both sides of the padlock (the user, 2026-12-24: they are what opens it): dark until won.
    lit = {q: [] for q in shut}
    for q, k in ((1536, 2), (768, 1)):
        for key, (cx, cy) in zip(keys, KEY_SPOTS):
            high = 50 * k
            part = key.resize((round(key.width * high / key.height), high), Image.LANCZOS)
            size, at = (part.width + 12 * k, high + 12 * k), (max(0, round(cx * k - part.width / 2) - 6 * k), round(cy * k - high / 2) - 6 * k)
            alpha = Image.new("L", size, 0)
            alpha.paste(part.getchannel("A"), (6 * k, 6 * k))
            for won in (True, False):
                ring = Image.new("RGBA", size, (255, 236, 150, 0) if won else (10, 6, 20, 0))
                ring.putalpha(alpha.filter(ImageFilter.MaxFilter(2 * k + 1)).filter(ImageFilter.GaussianBlur(2 * k)))
                ring.alpha_composite(part if won else shadow(part), (6 * k, 6 * k))
                spot = shut[q].crop((*at, at[0] + size[0], at[1] + size[1]))
                spot.alpha_composite(ring)
                if won:
                    lit[q].append((spot, at))
                else:
                    shut[q].paste(spot, at)
    lines, last = [], len(PLACES)
    for q, (x, y) in places.items():
        fmt, aw, ah, data = obb.atlas(f"UI_Universe_{q}")
        if fmt != 147:
            raise ValueError(f"UI_Universe_{q}: unexpected format {fmt}")
        free[q].save(folder / f"infinite_{q}.png")
        shut[q].save(folder / f"infinite_shut_{q}.png")
        rgb, alpha = (zlib.crc32(part) for part in (data[:aw * ah // 2], data[aw * ah // 2:]))
        for name, when in ((f"infinite_shut_{q}.png", f"won=0-{last - 1}"), (f"infinite_{q}.png", f"won={last}")):
            lines += [f"rgb {rgb:08x} {aw} {ah} {x} {y} {name} {when}", f"alpha {alpha:08x} {aw} {ah} {x} {y} {name} {when}"]
        for condition, name, part, dx, dy in live[q]:
            part.convert("RGB").save(folder / f"infinite_{name}_{q}.png")
            condition = condition.replace("keys=", "won=") if condition.startswith("keys=") else f"{condition} won=0-{last - 1}"
            lines.append(f"rgb {rgb:08x} {aw} {ah} {x + dx} {y + dy} infinite_{name}_{q}.png {condition}")
        for i, (part, (dx, dy)) in enumerate(lit[q]):
            part.convert("RGB").save(folder / f"infinite_key_{i}_{q}.png")
            lines.append(f"rgb {rgb:08x} {aw} {ah} {x + dx} {y + dy} infinite_key_{i}_{q}.png won=0-{last - 1} key={i}")
    return lines
