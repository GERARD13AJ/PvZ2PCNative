"""Zombies and plants of the first game as PvZ 2 animations (see last_world_anim)."""
from __future__ import annotations

import re

import last_world_anim as L
from last_world_better import BETTER, FLAME, HALO, halo

I = (1.0, 0.0, 0.0, 1.0, 0.0, 0.0)
ONE = "IMAGE_REANIM_ZOMBIE_"

BODY = {  # track of the first game -> body part of PvZ 2
    "anim_innerarm3": "zombie_hand_inner_01", "anim_innerarm2": "zombie_arm_inner_lower", "anim_innerarm1": "zombie_arm_inner_upper",
    "Zombie_neck": "zombie_neck", "anim_head1": "zombie_skull", "Zombie_innerleg_upper": "zombie_leg_inner_upper",
    "Zombie_innerleg_lower": "zombie_leg_inner_lower", "Zombie_innerleg_foot": "zombie_foot_inner_heel",
    "Zombie_outerleg_upper": "zombie_leg_upper_outer", "Zombie_outerleg_foot": "zombie_foot_outer_heel",
    "Zombie_outerleg_lower": "zombie_leg_outer_lower", "Zombie_body": "zombie_torso", "Zombie_tie": "zombie_tie",
    "anim_head2": "zombie_jaw", "Zombie_outerarm_hand": "zombie_hand_outer_01", "Zombie_outerarm_upper": "zombie_arms_outer_upper",
    "Zombie_outerarm_lower": "zombie_arm_outer_lower",
}


SCALE = 1.52      # first game pixels -> PAM units for zombies and plants: its lanes are 100 high and here 152
FLOOR, MIDDLE = 260, 197   # where a PvZ 2 zombie stands in its 390x390 space
Clip = tuple      # (label, reanim range as (first, last), is it the walk, {fraction: [commands]})


def zombie_from(pak, file: str, names: dict[str, str], clips, *, layers=None, skip=(), glue=None, held=None, parts=(), hide=None, scale=SCALE,
                still: str = "anim_idle", middle: float = MIDDLE) -> L.Anim:
    """One zombie. names: track -> PvZ 2 body part. layers: track -> [(name, picture)] for armour states, bottom first.
    glue: track -> (other track, picture, frame) drawn inside its sprite. held: track -> [(name, picture, matrix)] behind it. parts: sprites that fly off, as (name, picture).
    hide: label -> tracks not drawn in it."""
    r, a = L.Reanim(pak, file), L.Anim(pak, file, scale)
    layers, glue, inside = layers or {}, glue or {}, {}
    order: dict[str, list[tuple[int, int, tuple, str | None]]] = {}
    depth = 0
    for track, frames in r.tracks:
        images = list(dict.fromkeys(f["i"] for f in frames if f["i"]))
        if not images or track in skip or track.startswith("anim_") and track not in names and track not in layers:
            continue
        found = order.setdefault(track, [])
        for name, picture, m in (held or {}).get(track, []):
            found.append((depth, a.sprite(name, [("picture", a.picture(picture), m)]), I, None))
            depth += 1
        if track in layers:
            for name, picture in layers[track]:
                found.append((depth, a.sprite(name, [("picture", a.picture(picture), I)]), I, None))
                depth += 1
            continue
        for n, image in enumerate(images):
            name = names.get(track, track.lower()) + (f"_{n + 1}" if n else "")
            inner = [("picture", a.picture(image), I)]
            if track in glue:
                other, picture, frame = glue[track]
                m = L.mul(L.inverse(L.matrix(r.by_name[track][frame])), L.matrix(r.by_name[other][frame]))
                inner.append(("picture", a.picture(picture), m))
            if name == "zombie_arms_outer_upper":
                inner = [("sprite", a.sprite("zombie_arm_outer_upper", inner), I)]
            found.append((depth, a.sprite(name, inner), I, image if len(images) > 1 else None))
            depth += 1
    butter = a.sprite("butter", [("picture", a.picture("IMAGE_REANIM_CORNPULT_BUTTER_SPLAT"), I)])
    order.setdefault("anim_head1", []).append((depth, butter, (1, 0, 0, 1, -8, -14), None))
    ground, swatch = depth + 1, a.sprite("ground_swatch", [("picture", 0, (0.01, 0, 0, 0.01, 0, 0))])
    box = [1e9, 1e9, -1e9, -1e9]
    first = r.span(still)[0] if isinstance(still, str) else still
    for track, items in order.items():
        f = r.at(track, first)
        if f is None or not f["i"] or track in layers or not track.lower().startswith(("zombie", "anim_head")) or "pole" in track.lower():
            continue
        p, m = a.pictures[a.picture(f["i"])][1], L.matrix(f)
        for u, v in ((0, 0), (p.width, 0), (0, p.height), (p.width, p.height)):
            x, y = m[0] * u + m[1] * v + m[4], m[2] * u + m[3] * v + m[5]
            box = [min(box[0], x), min(box[1], y), max(box[2], x), max(box[3], y)]
    place = (1, 0, 0, 1, middle / scale - (box[0] + box[2]) / 2, FLOOR / scale - box[3])
    for label, (lo, hi), walk, commands in clips:
        frames = []
        for t in L.steps(lo, hi, r.fps):
            now = []
            for track, items in order.items():
                f = r.at(track, t)
                if f is not None and f["i"] and track not in (hide or {}).get(label, ()):
                    m = L.mul(place, L.matrix(f))
                    now += [(d, s, L.mul(m, inner), f["a"]) for d, s, inner, only in items if only is None or only == f["i"]]
            if walk:
                now.append((ground, swatch, (1, 0, 0, 1, r.at("_ground", t)["x"] + 60, 150), 1.0))
            frames.append(now)
        a.label(label, frames, {min(len(frames) - 1, int(q * len(frames))): c for q, c in (commands or {}).items()})
    flying = []
    for n, (name, picture) in enumerate(parts):
        inner = [("sprite" if isinstance(p, int) else "picture", p if isinstance(p, int) else a.picture(p), m) for p, m in picture]
        flying.append(("sprite", a.sprite(name, inner), (1, 0, 0, 1, 40 * n, 0)))
    flying += [("sprite", a.sprite(name, []), (1, 0, 0, 1, 90, 10)) for states in layers.values() for name, _ in states]
    a.label("particles", [[(ground + 1, a.sprite("_particles", flying), (1, 0, 0, 1, 80, 65), 1.0)]])
    return a


def states(kind: str, pictures: list[str]) -> list[tuple[str, str]]:
    """Armour in its three states, the whole one on top; PvZ 2 shows the one that fits its damage."""
    return list(zip([f"zombie_armor_{kind}_{s}" for s in ("damage_02", "damage_01", "norm")], pictures[::-1]))


HEAD_JAW = [(ONE + "JAW", (1, 0, 0, 1, 7, 36)), (ONE + "HEAD", I)]
ARM = [(ONE + "OUTERARM_LOWER", I), (ONE + "OUTERARM_HAND", (1, 0, 0, 1, -4, 26))]


def spans(pak, file: str, *wanted) -> list[Clip]:
    r = L.Reanim(pak, file)
    return [(label, r.span(track) if isinstance(track, str) else track, label.startswith("walk"), commands[0] if commands else None)
            for label, track, *commands in wanted]


def basic(pak, kind: str = "") -> L.Anim:
    """The common zombie; kind: '' (with cone and bucket), 'flag' or 'door'."""
    names = dict(BODY)
    keep = {"cone": "anim_cone", "bucket": "anim_bucket"}
    hide = {}
    layers = {} if kind else {keep[k]: states(k, [ONE + f"{k.upper()}{n}" for n in (1, 2, 3)]) for k in keep}
    skip = [t for t, _ in L.Reanim(pak, "zombie").tracks if t not in names]
    if kind == "door":
        layers["anim_screendoor"] = states("door", [ONE + f"SCREENDOOR{n}" for n in (1, 2, 3)])
        for t, n in (("Zombie_innerarm_screendoor", "zombie_door_arm"), ("Zombie_innerarm_screendoor_hand", "zombie_door_hand"),
                     ("Zombie_outerarm_screendoor", "zombie_arm_outer_lower")):
            names[t] = n
        # Its own arms only while it eats: walking, the ones that hold the door take their place.
        own = [t for t in names if t.startswith(("anim_innerarm", "Zombie_outerarm")) and "screendoor" not in t]
        hide = {"idle": own, "walk": own}
    held = {}
    if kind == "flag":
        skip += ["anim_innerarm1", "anim_innerarm2", "anim_innerarm3"]
        names["Zombie_flaghand"] = "zombie_hand_inner_05"
        pole = L.Reanim(pak, "zombie_flagpole").by_name
        up = (1, 0, 0, 1, 1, -42)                # the hand holds the lower part of the pole
        # The first game hides this arm and leaves the hand on its own; a forearm joins it to the coat.
        held["Zombie_flaghand"] = [("_flag_sleeve", ONE + "INNERARM_LOWER", (-0.75, -1.55, 1.1, -0.9, 55, 21)),
                                   ("flag_stick", ONE + "FLAGPOLE", L.mul(up, L.matrix(pole["Zombie_flagpole"][0]))),
                                   ("flag_01", ONE + "FLAG1", L.mul(up, L.matrix(pole["Zombie_flag"][0])))]
    skip = [t for t in skip if (t not in names or t.startswith("anim_innerarm")) and t not in layers]
    return zombie_from(pak, "zombie", names, spans(pak, "zombie", ("idle", "anim_idle"), ("walk", "anim_walk"), ("eat", "anim_eat"), ("die", "anim_death")),
                       layers=layers, skip=skip, glue={"anim_head1": ("anim_hair", ONE + "HAIR", 44)}, held=held, hide=hide,
                       parts=[("particle_head", HEAD_JAW), ("particle_arm", ARM)])


def football(pak) -> L.Anim:
    names = {"anim_head1": "zombie_skull", "anim_head2": "zombie_jaw", "zombie_football_leftarm_hand": "zombie_hand_outer_01",
             "zombie_football_leftarm_lower": "zombie_arm_outer_lower", "zombie_football_leftarm_upper": "zombie_arms_outer_upper"}
    f = ONE + "FOOTBALL_"
    return zombie_from(pak, "zombie_football", names,
                       spans(pak, "zombie_football", ("idle", "anim_idle"), ("walk", "anim_walk"), ("eat", "anim_eat"), ("die", "anim_death")),
                       layers={"zombie_football_helmet": states("football", [f + "HELMET", f + "HELMET2", f + "HELMET3"])},
                       glue={"anim_head1": ("anim_hair", ONE + "HAIR", 21)},
                       parts=[("particle_head", [(f + "HEAD", I)]), ("particle_arm", [(f + "LEFTARM_LOWER", I), (f + "LEFTARM_HAND", (1, 0, 0, 1, -4, 24))])])


def newspaper(pak) -> L.Anim:
    f = ONE + "PAPER_"
    names = {"anim_head1": "zombie_skull", "anim_head_jaw": "zombie_jaw", "anim_hairpiece": "_zombie_hair", "anim_head_glasses": "_zombie_glasses",
             "anim_head_look": "zombie_skull_look", "anim_head_pupils": "zombie_pupils", "anim_hair": "zombie_hair",
             "Zombie_paper_leftarm_lower": "zombie_arm_outer_lower", "Zombie_paper_leftarm_upper": "zombie_arms_outer_upper", "Zombie_paper_hands": "_zombie_newspaper_hand"}
    sound = lambda s: [("PlaySample", f"Play_Zomb_Modern_Newspaper_{s}")]
    return zombie_from(pak, "zombie_paper", names, spans(
        pak, "zombie_paper", ("idle_newspaper", "anim_idle"), ("walk_newspaper", "anim_walk", {0.27: sound("Walk")}), ("walk", "anim_walk_nopaper", {0.3: sound("Walk")}),
        ("eat_newspaper", "anim_eat"), ("newspaper_defeat", "anim_gasp", {0.03: sound("DeathPaper")}), ("eat", "anim_eat_nopaper"),
        ("die", "anim_death", {0.02: sound("Death")})),
        layers={"Zombie_paper_paper": [("_zombie_newspaper_dmg2", f + "PAPER3"), ("_zombie_newspaper_dmg1", f + "PAPER2"), ("_zombie_newspaper", f + "PAPER1")]},
        parts=[("particle_head", HEAD_JAW), ("particle_arm", [(f + "LEFTARM_LOWER", I)])])


def imp(pak) -> L.Anim:
    f = ONE + "IMP_"
    names = {"anim_head1": "zombie_skull", "anim_head2": "zombie_jaw", "Zombie_outerarm_lower": "zombie_arm_outer_lower", "Zombie_imp_outerarm_upper": "zombie_arms_outer_upper"}
    return zombie_from(pak, "zombie_imp", names, spans(pak, "zombie_imp", ("idle", (0, 0.5)), ("walk", "anim_walk"), ("eat", "anim_eat"), ("die", "anim_death"),
                       ("land", "anim_land"), ("fly", (90, 90.2))), still=0,
                       parts=[("particle_head", [(f + "JAW", (1, 0, 0, 1, 4, 26)), (f + "HEAD", I)]), ("particle_arm", [(f + "ARM2", I)])])


class _OneText:
    """The first game's package, with the text of one of its reanims changed."""

    def __init__(self, pak, file: str, text: str) -> None:
        self.pak, self.name, self.text = pak, f"reanim/{file}.reanim", text

    @property
    def index(self):
        return self.pak.index

    def data(self, name: str) -> bytes:
        return self.text.encode("latin-1") if name.lower() == self.name else self.pak.data(name)

    def image(self, name: str):
        return self.pak.image(name)


def dancer(pak) -> L.Anim:
    """The dancing zombie of the first game: it never walks in a line."""
    names = {"anim_head1": "zombie_skull", "anim_head2": "zombie_jaw", "anim_hair": "zombie_hair", "anim_earing": "zombie_earing"}
    return zombie_from(pak, "zombie_dancer", names, spans(pak, "zombie_dancer", ("idle", (0, 0.5)), ("walk", "anim_walk"), ("eat", "anim_eat"), ("die", "anim_death")),
                       still="anim_walk", parts=[("particle_head", HEAD_JAW), ("particle_arm", ARM)])


def backup(pak) -> L.Anim:
    """The backup dancers of the first game. Its reanim names one arm twice: the one it dances with and the bone it
    leaves on dying. The second one gets a name of its own."""
    text = pak.data("reanim/zombie_backup.reanim").decode("latin-1")
    seen, out, last = {}, [], 0
    for m in re.finditer(r"<track>.*?</track>", text, re.S):
        block = m.group(0)
        track = re.search(r"<name>(.*?)</name>", block, re.S)[1]
        k = seen.get(track, 0)
        seen[track] = k + 1
        if k:
            block = block.replace(f"<name>{track}</name>", f"<name>{track}_{k + 1}</name>", 1)
        out += [text[last:m.start()], block]
        last = m.end()
    fixed = _OneText(pak, "zombie_backup", "".join(out) + text[last:])
    return zombie_from(fixed, "zombie_backup", {"anim_head1": "zombie_skull", "anim_head2": "zombie_jaw"},
                       spans(fixed, "zombie_backup", ("idle", (0, 0.5)), ("walk", "anim_walk"), ("eat", "anim_eat"), ("die", "anim_death")),
                       still="anim_walk", parts=[("particle_head", HEAD_JAW)])


def gargantuar(pak) -> L.Anim:
    names = {"anim_head1": "Zombie_gargantuar_head", "Zombie_gargantua_jaw": "Zombie_gargantuar_jaw", "Zombie_gargantuar_whiterope": "Zombie_gargantuar_whiterope"}
    names |= {"Zombie_imp_" + k: "zombie_imp_" + v for k, v in {
        "innerarm_upper": "arm_inner_upper", "innerarm_lower": "arm_inner_lower", "outerarm_upper": "arms_outer_upper", "outerarm_lower": "arm_outer_lower",
        "innerleg_foot": "toe_inner", "innerleg_lower": "leg_inner_lower", "innerleg_upper": "leg_inner_upper", "outerleg_foot": "toe_outer",
        "outerleg_lower": "leg_outer_lower", "outerleg_upper": "leg_outer_upper", "body2": "waist", "body1": "torso", "head": "skull", "jaw": "jaw"}.items()}
    sound = lambda s: ("PlaySample", f"Play_Zomb_Tutorial_Gargantuar_Mvmt_{s}")
    return zombie_from(pak, "zombie_gargantuar", names, spans(
        pak, "zombie_gargantuar", ("idle", "anim_idle"), ("walk", "anim_walk", {0.3: [sound("Walk")], 0.8: [sound("Walk")]}),
        ("eat", (71, 92), {0.5: [sound("Attack_Swing")]}), ("smash_left", (92, 103), {0: [("smash_left", ""), sound("Attack_Weapon_Impact")], 0.3: [sound("Attack_Voc")]}),
        ("fire", (104, 128)), ("cannon_fire", (128, 137), {0: [("cannon_fire", ""), sound("Attack_Throw")]}),
        ("die", "anim_death", {0.12: [sound("Walk")], 0.32: [sound("Death_Pole")], 0.66: [sound("Death_Fall")]})),
        parts=[("Gargantuar_Head_Particle", [(ONE + "GARGANTUAR_HEAD", I)])])


# --- plants -------------------------------------------------------------------------------------------------------
# type of PvZ 2: (reanim, idle track, action track, other labels -> track, heads)
# heads: (stem track, idle track, shooting track) for plants whose head is drawn apart from the body.
PEA = [("anim_stem", "anim_head_idle", "anim_shooting")]
PLANT = {
    "peashooter": ("peashootersingle", "anim_idle", None, {}, PEA),
    "snowpea": ("snowpea", "anim_idle", None, {}, PEA),
    "repeater": ("peashooter", "anim_idle", None, {}, PEA),
    "threepeater": ("threepeater", "anim_idle", None, {}, [(f"anim_head{n}", f"anim_head_idle{n}", f"anim_shooting{n}") for n in (1, 2, 3)]),
    "sunflower": ("sunflower", "anim_idle", None, {}, []),
    "twinsunflower": ("twinsunflower", "anim_idle", None, {}, []),
    "cherry_bomb": ("cherrybomb", "anim_idle", "anim_explode", {}, []),
    "wallnut": ("wallnut", "anim_idle", None, {}, []),
    "tallnut": ("tallnut", "anim_idle", None, {}, []),
    "potatomine": ("potatomine", "anim_armed", "anim_armed", {"plant": "anim_idle", "plant_idle": "anim_idle", "recover": "anim_rise"}, []),
    "chomper": ("chomper", "anim_idle", "anim_bite", {"bite": "anim_bite", "bite_end": "anim_idle", "special": "anim_chew", "special_idle": "anim_chew", "special_end": "anim_swallow"}, []),
    "puffshroom": ("puffshroom", "anim_idle", "anim_shooting", {}, []),
    "fumeshroom": ("fumeshroom", "anim_idle", "anim_shooting", {}, []),
    "squash": ("squash", "anim_idle", None, {"turn": "anim_lookright", "size_up": "anim_lookright", "jump_up_right": "anim_jumpup", "jump_up_left": "anim_jumpup",
               "jump_down_right": "anim_jumpdown", "jump_down_left": "anim_jumpdown", "plantfood_jump_down_right": "anim_jumpdown", "plantfood_jump_down_left": "anim_jumpdown"}, []),
    "jalapeno": ("jalapeno", "anim_idle", "anim_explode", {}, []),
    "spikeweed": ("caltrop", "anim_idle", "anim_attack", {}, []),
    "torchwood": ("torchwood", "anim_idle", None, {}, []),
    "starfruit": ("starfruit", "anim_idle", "anim_shoot", {}, []),
    "cabbagepult": ("cabbagepult", "anim_idle", "anim_shooting", {}, []),
    "kernelpult": ("cornpult", "anim_idle", "anim_shooting", {}, []),
    "melonpult": ("melonpult", "anim_idle", "anim_shooting", {}, []),
    "wintermelon": ("wintermelon", "anim_idle", "anim_shooting", {}, []),
    "sunshroom": ("sunshroom", "anim_idle", None, {"growth_stage1": "anim_grow"} | {f"{n}_stage{k}": "anim_bigidle" for k in (2, 3)
                  for n in ("idle", "idle2", "special", "plantfood", "growth")}, []),
    "gravebuster": ("gravebuster", "anim_idle", "anim_idle", {}, []),
    "hypnoshroom": ("hypnoshroom", "anim_idle", None, {}, []),
    "scaredyshroom": ("scaredyshroom", "anim_idle", "anim_shooting", {"hide": "anim_scared", "hide_idle": "anim_scaredidle", "hide_idle2": "anim_scaredidle",
                      "hide_end": "anim_grow"}, []),
    "iceshroom": ("iceshroom", "anim_idle", "anim_idle", {}, []),
    "doomshroom": ("doomshroom", "anim_idle", "anim_explode", {}, []),
    "lilypad": ("lilypad", "anim_idle", None, {}, []),
    "tanglekelp": ("tanglekelp", "anim_idle", "anim_grab", {"attack_submerge": "anim_grab"}, []),
    "seashroom": ("seashroom", "anim_idle", "anim_shooting", {}, []),
    "cactus": ("cactus", "anim_idle", "anim_shooting", {"up_stretch": "anim_rise", "attack_stretch": "anim_shootinghigh", "down_stretch": "anim_lower"}, []),
    "blover": ("blover", "anim_idle", "anim_blow", {}, []),
    "splitpea": ("splitpea", "anim_idle", None, {}, [("anim_idle", "anim_head_idle", "anim_shooting"), ("anim_idle", "anim_splitpea_idle", "anim_splitpea_shooting")]),
    "pumpkin": ("pumpkin", "anim_idle", None, {}, []),
    "magnetshroom": ("magnetshroom", "anim_idle", None, {"catch": "anim_shooting", "special": "anim_shooting", "busy": "anim_nonactive_idle"}, []),
    "garlic": ("garlic", "anim_idle", None, {}, []),
    "marigold": ("marigold", "anim_idle", None, {}, []),
    "spikerock": ("spikerock", "anim_idle", "anim_attack", {}, []),
    "flowerpot": ("pot", "anim_idle", None, {}, []),
    # The upgrades PvZ 2 never had: each behaves like the plant of PvZ 2 that does the same (LIKE).
    "gatlingpea": ("gatlingpea", "anim_idle", None, {}, [("anim_idle", "anim_head_idle", "anim_shooting")]),
    "gloomshroom": ("gloomshroom", "anim_idle", "anim_shooting", {"plantfood_start": "anim_shooting"}, []),
    "cattail": ("cattail", "anim_idle", "anim_shooting", {"plantfood_loop": "anim_shooting"}, []),
    "cobcannon": ("cobcannon", "anim_idle", "anim_shooting", {"reload": "anim_unarmed_idle", "reload_idle": "anim_unarmed_idle", "reload_end": "anim_charge"}, []),
}
# Plants of the first game that PvZ 2 changed: they behave like another one, that still does what they did.
LIKE = {"iceshroom": "icebloom", "doomshroom": "cherry_bomb", "flowerpot": "lilypad", "gatlingpea": "megagatling", "gloomshroom": "gloomvine", "cattail": "homingthistle",
        "cobcannon": "banana"}
COB = ("ZombieSportzballBalloonGroup", "POPANIM_ZOMBIE_ZOMBIE_SPORTZBALL_BALLOON")      # the old event's group where the cob it throws goes
SIZE = {"cobcannon": 0.66}      # two squares wide in the first game, one here
GROWN = {"puffshroom": 1.8}    # once fed
# Labels with a length of their own: (frames, turns of the animation, where its orders go).
LONGER = {("gloomshroom", "plantfood_start"): (160, 5, {0: 0, 27: 5})}      # five seconds, a puff for each blow
# The two that burst: where in its label each holds its breath, (label, the frame it would go off at, how many the
# label has). HELD more frames go in there, shaking more and more: the engine plays them only while the player has
# plant food in the hand (first_food.cpp, "waits"), and RUSH of them once it has been fed.
HOLD = {"doomshroom": ("attack", 20, 21), "iceshroom": ("attack1", 18, 58)}
HELD, RUSH = 45, 15             # a second and a half, and half a second
# Middle and floor of each plant of PvZ 2 in its 390x390 space, read from its first frame.
STAND = {"peashooter": (200, 244), "snowpea": (196, 244), "repeater": (198, 249), "threepeater": (191, 247), "sunflower": (197, 238), "twinsunflower": (196, 238),
         "cherry_bomb": (194, 249), "wallnut": (196, 240), "tallnut": (194, 239), "potatomine": (195, 238), "chomper": (201, 243), "puffshroom": (194, 234),
         "fumeshroom": (195, 232), "squash": (193, 253), "jalapeno": (198, 254), "spikeweed": (197, 254), "torchwood": (193, 235), "starfruit": (197, 243),
         "cabbagepult": (190, 248), "kernelpult": (190, 240), "melonpult": (190, 244), "wintermelon": (190, 244),
         "sunshroom": (195, 233), "gravebuster": (195, 245), "hypnoshroom": (198, 232), "scaredyshroom": (192, 236), "iceshroom": (194, 243),
         "doomshroom": (195, 243), "lilypad": (195, 250), "tanglekelp": (197, 250), "seashroom": (196, 243), "cactus": (193, 240), "blover": (196, 233),
         "splitpea": (198, 244), "pumpkin": (194, 247), "magnetshroom": (198, 233), "garlic": (198, 239), "marigold": (198, 236), "spikerock": (195, 253),
         "flowerpot": (196, 276),     # 26 pixels lower than a plant, as in the first game
         "gatlingpea": (198, 249), "gloomshroom": (195, 232), "cattail": (196, 243), "cobcannon": (194, 249)}
ACTION = ("attack", "attack1", "attack2", "attack3", "special", "plantfood", "plantfood2")
DAMAGE = {"wallnut": ("IMAGE_REANIM_WALLNUT_BODY", ["IMAGE_REANIM_WALLNUT_CRACKED1", "IMAGE_REANIM_WALLNUT_CRACKED2", "IMAGE_REANIM_WALLNUT_CRACKED2"]),
          "tallnut": ("IMAGE_REANIM_TALLNUT_BODY", ["IMAGE_REANIM_TALLNUT_CRACKED1", "IMAGE_REANIM_TALLNUT_CRACKED2"]),
          "garlic": ("IMAGE_REANIM_GARLIC_BODY1", ["IMAGE_REANIM_GARLIC_BODY2", "IMAGE_REANIM_GARLIC_BODY3"])}


def waits(kind: str) -> tuple[int, int, int]:
    """Frames before the end of the label: where the wait begins, where it goes off, and where a fed one starts."""
    _, at, n = HOLD[kind]
    return n - 1 + HELD - at, n - at, n - 1 - at + RUSH


def breathless(layers: list, foot: tuple[float, float], i: int) -> list:
    """The same drawing holding its breath, i frames into it: bigger, and shaking more and more."""
    t = i / HELD
    push, shake = 0.10 * t, 1.0 + 2.5 * t
    wide, tall = 1 + push + 0.02 * shake * (i % 2), 1 + push - 0.015 * shake * (i % 2)
    dx = shake * (-1, 0.4, 1, -0.4)[i % 4]
    return [(depth, sprite, (m[0] * wide, m[1] * wide, m[2] * tall, m[3] * tall, foot[0] + (m[4] - foot[0]) * wide + dx, foot[1] + (m[5] - foot[1]) * tall), alpha)
            for depth, sprite, m, alpha in layers]


def plant(pak, kind: str, labels: list[tuple[str, int, dict]], scale: float = SCALE, fed: bool = False) -> L.Anim:
    """labels: (name, frames, commands) of the PvZ 2 animation, whose timing stays. fed: as it stays after its food."""
    file, idle, action, special, heads = PLANT[kind]
    scale *= SIZE.get(kind, 1) * (GROWN.get(kind, 1) if fed else 1)
    r = L.Reanim(pak, file)
    a = L.Anim(pak, kind, scale)
    better, glows = {}, {}
    order = {t: i for i, (t, _) in enumerate(r.tracks)}
    head_tracks = set()
    for stem, still, _ in heads:
        lo, _ = r.span(still)
        head_tracks |= {t for t, fr in r.tracks if fr[lo]["f"] >= 0 and fr[lo]["i"]}
    place = [0.0, 0.0]
    crack: str | None = None

    def shown(image: str) -> int | None:
        """The sprite of a picture, or None if a fed one does without it."""
        if fed and image not in better:
            better[image] = BETTER[kind](image, pak.image(L.picture_file(pak, image)))
        if fed and better[image] is None:
            return None
        return a.sprite(f"{kind}_{image[len('IMAGE_REANIM_'):].lower()}", [("picture", a.picture(image, better.get(image)), I)])

    def layers(track: str, f: dict, i: int, dx: float = 0, dy: float = 0) -> list[tuple]:
        image = f["i"]
        if crack and image == DAMAGE[kind][0]:
            image = crack
        s, m = shown(image), L.matrix(f)
        low = 2 if fed and kind == "torchwood" else 1       # the light of its fire goes under it all
        out = [] if s is None else [(order[track] + low, s, (*m[:4], m[4] + dx + place[0], m[5] + dy + place[1]), f["a"])]
        if fed and kind == "torchwood" and "_FIRE" in image and out:
            if image not in glows:
                glows[image] = halo(pak.image(L.picture_file(pak, image)))
            light = a.sprite(f"{kind}_{image[len('IMAGE_REANIM_'):].lower()}_light", [("picture", a.picture(image + "_LIGHT", glows[image]), I)])
            out.insert(0, (1, light, L.mul(out[0][2], (1, 0, 0, 1, -HALO, -HALO)), f["a"]))
        if fed and kind in FLAME and FLAME[kind][:2] == (track, image):
            fires, at = FLAME[kind][2:]
            out.append((len(order) + 1, shown(fires[i // 3 % len(fires)]), L.mul(out[0][2], at), 1.0))
        return out

    def body_at(t: float, skip: bool, i: int) -> list:
        out = []
        for track, _ in r.tracks:
            f = r.at(track, t)
            if f is not None and f["i"] and not (skip and track in head_tracks):
                out += layers(track, f, i)
        return out

    def clip(track: str, n: int, loop: bool, shoot: bool = False, turns: int = 0) -> list:
        lo, hi = r.span(track)
        turns = turns or (max(1, round(n * r.fps / 30 / max(1, hi - lo))) if loop else 1)
        frames = []
        for i in range(n):
            q = (i / n * turns) % 1 if loop else i / max(1, n - 1)
            now = body_at(lo + (hi - lo) * q, bool(heads), i)
            for stem, still, fire in heads:
                a0, a1 = r.span(fire if shoot else still)
                t = lo + (hi - lo) * q
                rest, here = (r.at(stem, r.span(stem)[0]), r.at(stem, t)) if stem != idle else (r.by_name[stem][0],) * 2
                h = a0 + (a1 - a0) * (i / max(1, n - 1) if shoot else q)
                for name in sorted(head_tracks):
                    f = r.at(name, h)
                    if f is not None and f["i"]:
                        now += layers(name, f, i, here["x"] - rest["x"], here["y"] - rest["y"])
            frames.append(now)
        return frames

    # Stand where the plant of PvZ 2 stands: same middle, same floor.
    probe = clip(idle, 1, True)[0]
    xs, ys = [], []
    for _, s, m, _ in probe:
        p = a.pictures[a.sprites[s]["frames"][0]["add"][0]["resource"]][1]
        l, t, w, h = p.getbbox() or (0, 0, p.width, p.height)
        for u, v in ((l, t), (w, t), (l, h), (w, h)):
            xs.append(m[0] * u + m[1] * v + m[4])
            ys.append(m[2] * u + m[3] * v + m[5])
    place = [STAND[kind][0] / scale - (min(xs) + max(xs)) / 2, STAND[kind][1] / scale - max(ys)]
    for name, n, commands in labels:
        crack = None
        if kind in DAMAGE and "damage" in name:
            stage = DAMAGE[kind][1]
            crack = stage[min(len(stage) - 1, int(name.split("damage")[1] or 1) - 1)]
        base = name.split("_stage")[0].split("_t2")[0]
        if (kind, name) in LONGER:
            n, turns, moved = LONGER[kind, name]
            if set(commands) != set(moved):
                raise ValueError(f"{kind}: {name} has its orders in {sorted(commands)}")
            commands = {moved[at]: order for at, order in commands.items()}
            frames = clip(special[name], n, True, turns=turns)
        elif name in special:
            frames = clip(special[name], n, name in ("plant_idle", "special_idle", "hide_idle", "hide_idle2", "busy", "reload", "reload_idle") or name.startswith("idle"))
        elif base in ACTION and heads:
            frames = clip(idle, n, True, shoot=True)
        elif base in ACTION and action:
            frames = clip(action, n, False)
        else:
            frames = clip(idle, n, True)
        if kind in HOLD and HOLD[kind][0] == name:
            _, at, long = HOLD[kind]
            if n != long:
                raise ValueError(f"{kind}: {name} is not the label its wait was written for")
            foot = STAND[kind][0] / scale, STAND[kind][1] / scale
            frames = frames[:at] + [breathless(frames[at - 1], foot, i) for i in range(1, HELD + 1)] + frames[at:]
            commands = {i if i < at else i + HELD: order for i, order in commands.items()}
        a.label(name, frames, commands)
    return a


def cob(pak) -> L.Anim:
    """The cob that falls from the sky, point down, in the middle of its space."""
    a = L.Anim(pak, "cob", SCALE * SIZE["cobcannon"])
    p = pak.image(L.picture_file(pak, "IMAGE_REANIM_COBCANNON_COB")).rotate(-90, expand=True)
    middle = 195 / a.scale
    s = a.sprite("cob", [("picture", a.picture("cob", p), (1, 0, 0, 1, middle - p.width / 2, middle - p.height / 2))])
    a.label("animation", [[(1, s, I, 1.0)]] * 10)
    return a
