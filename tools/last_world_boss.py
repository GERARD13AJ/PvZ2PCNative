"""Dr. Zomboss's robot of the first game on the bones of a PvZ 2 one (see last_world_anim).

In the first game the robot is taller than the screen: its legs, an arm or its head
come into view in turns, and it is only whole while it falls apart. So it is put
together here from the frames where each part is seen: the body and the arms at the
start of its death, the legs from its standing and stomping, the head from its attacks.
How the whole thing comes in, jumps and lands is copied, frame by frame, from the
PvZ 2 robot it takes the place of, and so are all lengths, events and sounds.
"""
from __future__ import annotations

import math

import last_world_anim as L

B = "IMAGE_REANIM_ZOMBIE_BOSS_"
SCALE, FEET, MIDDLE = 0.42, 158, 180      # size, and where the PvZ 2 robot stands
WHOLE, HEADED = 650, 385                 # frames: body with both arms; head at rest
LEGS = [f"Boss_{side}leg_{part}" for side in ("inner", "outer") for part in ("foot", "bits", "upper", "lower")] + ["Boss_body2"]
HEAD = ("Boss_neck", "Boss_innerjaw", "Boss_mouthglow", "Boss_jaw", "Boss_eyeglow", "Boss_head2", "boss_antenna2", "Boss_head", "boss_antenna")
COPIED = ("Pre_Intro", "intro", "jump_")   # labels that move as the PvZ 2 robot does
ONLY_THERE = ("Boss_RV",)                # the camper van it throws
DAMAGE = {  # track: (name of its six states in PvZ 2, pictures whole, hurt, broken)
    "Boss_head": ("Head", ("HEAD", "HEAD_DAMAGE1", "HEAD_DAMAGE2")), "Boss_jaw": ("Jaw", ("JAW", "JAW_DAMAGE1", "JAW_DAMAGE2")),
    "Boss_outerleg_foot": ("foot", ("FOOT", "FOOT_DAMAGE1", "FOOT_DAMAGE2")), "Boss_innerleg_foot": ("Foot_Back", ("FOOT", "FOOT_DAMAGE1", "FOOT_DAMAGE2"))}
DRIVER = (1.0, 0.0, 0.0, 1.0, 62.0, -80.0)   # Dr. Zomboss in the open top of the head


def turn(angle: float, x: float, y: float) -> tuple:
    c, s = math.cos(math.radians(angle)), math.sin(math.radians(angle))
    return c, -s, s, c, x - c * x + s * y, y - s * x - c * y


def model(pam: dict) -> dict[str, dict]:
    """label -> {n: frames, commands, body: how the torso moved from its rest, ground: places of the ground mark}."""
    names, live, at, out, rest = [s["name"] for s in pam["sprites"]], {}, {}, {}, None
    label = None
    for f in pam["main"]["frames"]:
        for d in f.get("remove", []):
            live.pop(d, None)
        for x in f.get("add", []):
            live[x["id"]] = names[x["resource"]] if x["sprite"] else ""
        for m in f.get("move", []):
            k = [v / L.UNIT for v in m["matrix"]] if "matrix" in m else [1.0, 0.0, 0.0, 1.0]
            at[m["id"]] = (*k, m["pos"][0] / 20, m["pos"][1] / 20)
        if "label" in f:
            label = f["label"]
            out[label] = {"n": 0, "commands": {}, "body": [], "ground": []}
        now = out[label]
        where = {name: at[d] for d, name in live.items()}
        torso = where.get("zombie_zomboss_torso")
        if label == "idle" and rest is None:
            rest = torso
        now["body"].append(torso)
        now["ground"].append({k: where[k] for k in ("ground_swatch", "ground_swatch_plane") if k in where})
        if "commands" in f:
            now["commands"][now["n"]] = f["commands"]
        now["n"] += 1
    for v in out.values():
        v["body"] = [L.mul(b, L.inverse(rest)) if b is not None else L.mul((1, 0, 0, 1, 0, 0), (1, 0, 0, 1, 0, 0)) for b in v["body"]]
    return out


def boss(pak, like: dict) -> L.Anim:
    r, d, a = L.Reanim(pak, "zombie_boss"), L.Reanim(pak, "zombie_boss_driver"), L.Anim(pak, "zombie_boss", SCALE)
    one = (1.0, 0.0, 0.0, 1.0, 0.0, 0.0)
    layers: list[tuple[str, int, int, str | None]] = []      # track, depth, sprite, picture
    depth = 0
    for track, frames in r.tracks:
        images = list(dict.fromkeys(f["i"] for f in frames if f["i"]))
        if track.startswith("anim_") or not images or track.startswith(ONLY_THERE):
            continue
        if track == "Boss_head":
            for part, (_, fr) in enumerate([t for t in d.tracks if t[0].startswith("Driver_")]):
                f = fr[9]
                name = d.tracks[[t[0] for t in d.tracks].index("Driver_innerarm_upper") + part][0]
                layers.append(("driver", depth, a.sprite(name.lower(), [("picture", a.picture(f["i"]), L.matrix(f))]), None))
                depth += 1
        if track in DAMAGE:
            part, looks = DAMAGE[track]
            shown = [(track.lower(), looks[0])] + [(f"Zomboss_Damage_State_{n}_{part}", looks[1 if n <= 3 else 2]) for n in range(1, 7)]
            for name, look in shown:        # the game shows none, the third or the sixth state over the whole part
                layers.append((track, depth, a.sprite(name, [("picture", a.picture(B + look), one)]), None))
                depth += 1
            continue
        for image in images:
            layers.append((track, depth, a.sprite(track.lower() + (f"_{images.index(image)}" if image != images[0] else ""), [("picture", a.picture(image), one)]), image))
            depth += 1
    marks = {name: (depth + n, a.sprite(name, [("picture", 0, (0.01, 0, 0, 0.01, 0, 0))])) for n, name in enumerate(("ground_swatch", "ground_swatch_plane"))}

    def find(track: str, t: float) -> dict:
        f = r.at(track, t)
        if f is None:
            raise ValueError(f"{track} is hidden at {t}")
        return f

    hips, chest = L.matrix(find("Boss_body2", WHOLE)), L.matrix(find("boss_body1", WHOLE))
    chest_up = L.matrix(find("boss_body1", HEADED))
    foot = find("Boss_outerleg_foot", 45)
    picture = a.pictures[a.picture(B + "FOOT")][1]
    place = (1, 0, 0, 1, MIDDLE / SCALE - (hips[4] + 90), FEET / SCALE - foot["y"] - picture.height * foot["sy"])
    outer, inner = find("Boss_outerarm_upper", WHOLE), find("Boss_innerarm_upper", WHOLE)

    def pose(legs: float = 40, head: float = HEADED, reach: float = 0, swing: float = 0, lean: float = 0, eyes: str = "", drop: float | None = None,
             driver: tuple | None = one) -> list[tuple]:
        """legs, head: reanim frames; reach, swing: degrees the near and the far arm are raised; drop: a frame of its death instead."""
        out = []
        whole = L.mul(L.matrix(find("Boss_body2", legs)), L.inverse(hips)) if drop is None else one
        whole = L.mul(whole, turn(lean, hips[4] + 90, hips[5] + 60))
        body = L.mul(whole, chest)
        skull = L.mul(body, L.mul(L.inverse(L.matrix(find("boss_body1", head))), L.matrix(find("Boss_head", head))))
        if drop is not None:
            f = r.at("Boss_head", drop)
            skull = L.matrix(f) if f is not None and f["i"] else L.mul(L.matrix(find("boss_body1", drop)), L.mul(L.inverse(chest_up), L.matrix(find("Boss_head", HEADED))))
        for track, n, sprite, image in layers:
            if track == "driver":
                if driver is not None:
                    out.append((n, sprite, L.mul(place, L.mul(driver, L.mul(skull, DRIVER))), 1.0))
                continue
            loose = drop is not None and r.at("Boss_head", drop) is None and track in HEAD
            if loose:
                there = L.matrix(find("boss_body1", drop))
                f, m = r.at(track, HEADED), L.mul(there, L.inverse(L.matrix(find("boss_body1", HEADED))))
            elif drop is not None:
                f, m = r.at(track, drop), one
            elif track in LEGS:
                f, m = r.at(track, legs), one
            elif track.startswith(("Boss_outerarm", "Boss-outerarm")):
                f, m = r.at(track, WHOLE), L.mul(whole, turn(reach, outer["x"] + 95, outer["y"] + 95))
            elif track.startswith("Boss_innerarm"):
                f, m = r.at(track, WHOLE), L.mul(whole, turn(swing, inner["x"] + 80, inner["y"] + 40))
            elif track == "boss_body1":
                f, m = r.at(track, WHOLE), whole
            else:
                f, m = r.at(track, head), L.mul(body, L.inverse(L.matrix(find("boss_body1", head))))
            if track == "Boss_eyeglow_black" and eyes == "black" and (drop is None or r.at("Boss_head", drop) is None):
                f = {**find("Boss_eyeglow", head), "i": image}
                m = m if drop is None else L.mul(L.matrix(find("boss_body1", drop)), L.inverse(chest_up))
            if f is None or not f["i"] or image is not None and f["i"] != image:
                continue
            out.append((n, sprite, L.mul(place, L.mul(m, L.matrix(f))), f["a"]))
        return out

    ease = lambda q: (1 - math.cos(math.pi * min(1.0, max(0.0, q)))) / 2
    rest = lambda n: {"legs": 40 + 14 * ((n * 0.4 / 14) % 1), "head": 382 + 16 * ((n * 0.4 / 16) % 1)}
    seen: dict[str, float] = {}

    def draw(label: str, n: int, count: int) -> list[tuple]:
        q = n / max(1, count - 1)
        if label == "Pre_Intro":
            return pose()
        if label == "stomp":
            return pose(legs=236 + 30 * q, reach=12 * ease(q * 3) * ease((1 - q) * 3))
        if label.startswith("zombie_portal"):
            up = ease(q * 1.6) if label.endswith("start") else ease((1 - q) * 1.6) if label.endswith("end") else 1.0
            return pose(legs=40, reach=62 * up, swing=14 * up, lean=-4 * up)
        if label == "missile_start" or label.startswith("linktile"):
            return pose(legs=40, head=399 + 14 * ease(q * 1.3), lean=-8 * ease(q * 1.3))
        if label == "rocket_launch":
            return pose(legs=40, head=413 + 25 * q, lean=-8 * ease((1 - q) * 3))
        if label.startswith("stun"):
            down = ease(q * 1.3) if label.endswith("start") else ease((1 - q) * 1.3) if label.endswith("end") else 1.0
            return pose(legs=40, lean=-14 * down + (1.5 * math.sin(2 * math.pi * q) if label.endswith("idle") else 0), reach=-10 * down, eyes="black" if down > 0.5 else "")
        if label == "die":
            return pose(eyes="black")
        if label == "die_idle":
            if n < 45:
                return pose(eyes="black", lean=2.5 * math.sin(n * 1.7))
            return pose(drop=WHOLE + (752 - WHOLE) * (n - 45) / (count - 46), eyes="black")
        if label == "die_exit":
            away = max(0, n - 57)
            return pose(drop=752, driver=(1, 0, 0, 1, 1.2 * away, -0.12 * away * away))
        if label == "die_talk":
            return pose(drop=752, driver=(1, 0, 0, 1, 0, -10 * abs(math.sin(n * 0.3))))
        if label.startswith("walk"):
            return pose(legs=236 + 30 * q, head=rest(n)["head"])
        return pose(**rest(n))

    for label, v in like.items():
        frames = []
        for n in range(v["n"]):
            move = v["body"][n] if label.startswith(COPIED) else one
            now = [(k, s, L.mul(L.mul((1 / SCALE, 0, 0, 1 / SCALE, 0, 0), L.mul(move, (SCALE, 0, 0, SCALE, 0, 0))), m), alpha) for k, s, m, alpha in draw(label, n, v["n"])]
            for name, m in v["ground"][n].items():
                now.append((*marks[name], (1, 0, 0, 1, m[4] / SCALE, m[5] / SCALE), 1.0))
            frames.append(now)
        a.label(label, frames, v["commands"])
    return a
