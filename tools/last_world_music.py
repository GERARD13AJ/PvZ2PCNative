# SPDX-License-Identifier: MIT
"""The first game's songs for the last world, played by its own library.

They come out of the user's copy of the first game (main.pak and bass.dll) and
stay in the user's mod folder: nothing of it is ever part of this project.
The orders and the drum channels are those of the first game's own module."""
from __future__ import annotations

import os
import subprocess
import tempfile
from pathlib import Path

import last_world_levels as levels

# song: first order, channels of the melody, of the drums, how the drums join
SONGS = {
    "choose": (0x7A, "0-63", "", ""),
    "day": (0x00, "0-23,28-63", "24-27", "with"),
    "night": (0x30, "0-63", "0-63@0x5c", "instead"),
    "pool": (0x5E, "0-17,30-63", "18-29", "with"),
    "fog": (0x7D, "0-15,24-63", "16-23", "with"),
    "roof": (0xB8, "0-17,22-63", "18-21", "with"),
    "boss": (0x9E, "0-63", "", ""),
    "conveyor": (0xD4, "0-63", "", ""),
    "minigame": (0xA6, "0-63", "", ""),
    "puzzle": (0xB1, "0-63", "", ""),
}
# event of PvZ 2: sounds of the first game, by turns; "" is silence (one of its sounds covers several here)
SOUNDS = {
    "Classic_Mower_Lawn": "lawnmower", "Classic_Mower_Pool": "pool_cleaner",
    "Play_UI_Game_Wave_Ready_x1": "readysetplant", "Play_UI_Game_Wave_Set": "", "Play_UI_Game_Wave_Plant": "",
    "Set_Switch_Music_HugeWave": "hugewave", "Set_Switch_Music_HugeWave_2": "hugewave", "Set_Switch_Music_FinalWave": "finalwave",
    "Set_Switch_Music_WinGame": "winmusic", "Set_Switch_Music_LoseGame": "losemusic", "Play_LoseMusic": "losemusic", "Play_WinMusic": "winmusic",
    "Play_Awooga": "awooga", "Play_Siren": "siren", "Play_Scream": "scream", "Play_Buzzer": "buzzer", "Play_Chime": "chime", "Play_Coin": "coin",
    "Play_Zomb_Switch_Vox_Groan": "groan groan2 groan3 groan4 groan5 groan6", "Play_Imp_Vox": "imp imp2",
    "Play_Splat": "splat splat2 splat3", "Play_limbs_pop": "limbs_pop", "Play_Throw": "throw throw2", "Play_Bonk": "bonk",
    "Play_impact_plastic": "plastichit plastichit2", "Play_impact_shieldhit": "shieldhit shieldhit2", "Play_impact_kernelpult": "kernelpult kernelpult2",
    "Play_Chomp": "chomp chomp2", "Play_Chomp_Soft": "chompsoft", "Play_Gulp": "gulp", "Play_Juicy": "juicy",
    "Play_Plant": "plant plant2", "Play_SeedLift": "seedlift", "Play_Shovel": "shovel", "Play_UI_Game_Shovel_Dig": "plant2",
    "Play_CherryBomb": "cherrybomb", "Play_Potato_Mine": "potato_mine", "Play_Plant_Jalepeno_Attack": "jalapeno",
    "Play_FirePea": "firepea", "Play_FirePeaShooter_Impact": "ignite ignite2", "Play_Ignite": "ignite ignite2",
    "Play_CabbagePult_Throw": "throw throw2", "Play_CabbagePult_Impact": "splat splat2 splat3", "Play_Plant_KernelPult_Attack": "throw throw2",
    "Play_Plant_MelonPult_Attack": "throw throw2", "Play_Plant_WinterMelon_Attack": "throw throw2",
    "Play_Plant_MelonPult_Impact": "melonimpact melonimpact2", "Play_Plant_WinterMelon_Impact": "melonimpact melonimpact2",
    "Play_Plant_StarFruit_Attack": "throw throw2", "Play_Plant_Squash_Attack": "squash_hmm squash_hmm2", "Play_Plant_Squash_Impact": "gargantuar_thump",
    "Play_Dirt_Rise": "dirt_rise", "Play_Gravestone_rumble": "gravestone_rumble", "Play_GraveBusterChomp": "gravebusterchomp",
    "Play_Zombie_Splash": "zombiesplash", "Play_Zomb_Modern_Newspaper_DeathPaper": "newspaper_rip",
    "Play_Zomb_Modern_Newspaper_Speedup_Start": "newspaper_rarrgh newspaper_rarrgh2", "Play_Zomb_Tutorial_Gargantuar_Mvmt_Attack_Weapon_Impact": "gargantuar_thump",
    "Play_Zomb_Tutorial_Gargantuar_Mvmt_Death_Pole": "gargantudeath", "Play_Plant_DarkAges_MagnetShroom_Attract": "magnetshroom",
    "Play_Plant_Blover_Attack": "blover",
    "Classic_Boss_Hydraulic": "hydraulic", "Classic_Boss_Hydraulic_Short": "hydraulic_short", "Classic_Boss_Stomp": "gargantuar_thump",
    "Classic_Boss_Spit": "bossboulderattack", "Classic_Boss_RV": "rvthrow", "Classic_Boss_Bungee": "bungee_scream bungee_scream2 bungee_scream3",
    "Classic_Boss_Floop": "floop", "Classic_Boss_Explosion": "bossexplosion",
    # PvZ 2's own song for its boss and its garden's background sounded under ours, and so did the unseen robot.
    "Play_Music_World": "", "Play_Zomboss_Music": "", "Play_Amb_Tutorial_Garden_BG_LP": "",
    "Play_Zomb_Future_Zomboss*": "", "Play_Zomb_Global_Zomboss*": "", "Play_Zomboss_Global*": "", "Play_Plant_LilyPad_Bubbles": "",
    # The cob cannon behaves like the banana, and its framework says the banana's sounds: the first game's own coblaunch instead.
    "Play_Plant_Banana_Attack_Activate": "", "Play_Plant_Banana_Attack_Disarm": "", "Play_Plant_Banana_Attack_Start": "coblaunch",
    "Play_Plant_Banana_PlantFood_Start": "", "Play_Plant_Banana_PlantFood_Fire": "coblaunch", "Play_Plant_Banana_PlantFood_Reload": "",
}
POWERSHELL = Path(os.environ.get("SystemRoot", "C:/Windows")) / "SysWOW64/WindowsPowerShell/v1.0/powershell.exe"


def song_of(day: int) -> str:
    if day == levels.BOSS:
        return "boss"
    if day in levels.BELT:
        return "conveyor"
    return {"day": "day", "night": "night", "pool": "pool", "fog": "fog", "roof": "roof"}[levels.area(day)]


def render(pak, game: Path, out: Path, which: dict[str, str]) -> int:
    """which: level name -> song. Returns the number of songs, or raises."""
    out.mkdir(parents=True, exist_ok=True)
    jobs, used = [], sorted(set(which.values()) | {"choose"})
    for name in used:
        order, melody, drums, _ = SONGS[name]
        jobs.append((f"{name}.wav", order, melody))
        if drums:
            channels, _, other = drums.partition("@")
            jobs.append((f"{name}_drums.wav", int(other, 16) if other else order, channels))
    with tempfile.TemporaryDirectory() as tmp:
        module, listed = Path(tmp) / "mainmusic.mo3", Path(tmp) / "jobs.txt"
        module.write_bytes(pak.data("sounds/mainmusic.mo3"))
        heard = sorted({s for names in SOUNDS.values() for s in names.split()})
        for s in heard:
            (Path(tmp) / f"{s}.ogg").write_bytes(pak.data(f"sounds/{s}.ogg"))
        samples = [f"{out / f'{s}.wav'}|sample|{Path(tmp) / f'{s}.ogg'}" for s in heard]
        listed.write_text("\n".join([f"{out / f}|{o}|{c}" for f, o, c in jobs] + samples), encoding="utf-8")
        done = subprocess.run([str(POWERSHELL), "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(Path(__file__).with_name("pvz1_music.ps1")),
                               "-Bass", str(game / "bass.dll"), "-Module", str(module), "-Jobs", str(listed)], capture_output=True, text=True, timeout=300)
    made = {p[0]: (int(p[1]), max(0, int(p[2]))) for p in (line.split() for line in done.stdout.splitlines()) if len(p) == 5}
    if done.returncode or len(made) != len(jobs) + len(heard):
        raise RuntimeError(f"the songs were not made: {done.stderr.strip() or done.stdout.strip()}")
    lines = ["# made by build_last_world.py from the user's own copy of the first game"]
    for name in used:
        frames, loop = made[f"{name}.wav"]
        extra = f" {name}_drums.wav {made[f'{name}_drums.wav'][0]} {SONGS[name][3]}" if SONGS[name][2] else ""
        lines.append(f"song {name} {name}.wav {frames} {loop}{extra}")
    lines += [f"level {level} {song} choose" for level, song in which.items()]
    lines += [f"sound {event} {' '.join(f'{s}.wav' for s in names.split()) or '-'}" for event, names in SOUNDS.items()]
    (out / "songs.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    return len(used)
