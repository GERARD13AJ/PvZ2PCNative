#!/usr/bin/env python3
"""Keysplosion 5.3.1 World Keys reconstruction model (per game version).

Target system (user decision, 2026-12-16): the Keysplosion introduced in Plants
vs. Zombies 2 version 5.3.1, NOT the 1.7-5.2.1 "one key per Gargantuar
victory" system.

Documented behavior of the historical systems:

- World Keys 1.7-5.2.1: one World Key after beating the Gargantuar level of
  any world; the key opened a world of the player's choice.
- Keysplosion 5.3.1: finishing Ancient Egypt - Day 8 (the Egypt Gargantuar)
  for the first time granted a keychain with TEN World Keys. The player could
  then open the ten remaining worlds in any order.
- Modern system (8.9.1+): World Keys were retired; linear progression uses
  world-specific keys (for example egypt25 rewards `worldkey_pirate`).

Milestone per game version (the Egypt Gargantuar level is NOT always egypt8):

- Before the Egypt reorganisation (pre-7.1.1, e.g. 5.3.1, 5.2.1): the
  Gargantuar battle was Ancient Egypt - Day 8 -> level id `egypt8`.
- From the reorganisation (7.1.1+, e.g. 8.8.1, 13.5.2): the battle is
  Ancient Egypt - Day 6 -> level id `egypt6`. The user's own 8.8.1 screenshot
  shows the Gargantuar statue on level 6. In 13.5.2 the map data
  (WORLDMAPDATA) gives level 6 = `egypt6`, node type `miniboss`, zombie
  `egypt_gargantuar`; the save `pp.dat -> wmed` stores completed events per
  world (Egypt = world 2, event 6), while `local_profiles` PlayCount counts
  attempts, not wins.

Evidence used by this reconstruction:

- World ids in the 13.5.2 binary: egypt, pirate, cowboy, iceage, lostcity,
  future, dark, beach, eighties, dino, modern
  (`played_gargantuar_*`, `*_stargate_start`, `world_trophy_*`).
- 13.5.2 GAMEFEATURES data maps each unlockable world to a map feature
  `<world>_stargate_start` (for example `pirate_stargate_start`).

Reconstruction assumptions (not verified against a 5.3.1 / 7.1.1 / 8.8.1
package, which is not available on this PC):

- The first valid victory of the version's Egypt Gargantuar milestone grants
  exactly 10 keys in a single reward (Keysplosion). Replaying it grants
  nothing.
- Keys are generic: each key opens any one of the ten worlds that are not
  Ancient Egypt. The order is free. Ancient Egypt is always unlocked.
- Keys and opened worlds are stored per profile (partida) in
  `worldkeys.json` (version 2).

The model is pure data + logic over a disposable profile directory. It never
touches the real game profile or save.
"""
from __future__ import annotations

import json
import re
from pathlib import Path

# All 11 adventure worlds, in release order (Ancient Egypt first).
WORLD_IDS: tuple[str, ...] = (
    "egypt",
    "pirate",
    "cowboy",
    "iceage",
    "lostcity",
    "future",
    "dark",
    "beach",
    "eighties",
    "dino",
    "modern",
)
FIRST_WORLD = "egypt"
# The ten worlds a key can open (everything except Ancient Egypt).
UNLOCKABLE_WORLDS: tuple[str, ...] = tuple(w for w in WORLD_IDS if w != FIRST_WORLD)

# Keysplosion reward.
KEYSPLOSION_KEYS = 10

# Egypt milestone level per game version.
DEFAULT_GAME_VERSION = "13.5.2"
EGYPT_GARGANTUAR_BEFORE_REORG = "egypt8"  # pre-7.1.1: Ancient Egypt - Day 8
EGYPT_GARGANTUAR_AFTER_REORG = "egypt6"  # 7.1.1+: Ancient Egypt - Day 6 (13.5.2 verified)
EGYPT_REORG_VERSION = (7, 1, 1)

STORE_FILE_NAME = "worldkeys.json"
STORE_VERSION = 2


class WorldKeysError(ValueError):
    """Raised when a world id is unknown, a version invalid, or the store bad."""


def _check_world(world: str) -> None:
    if world not in WORLD_IDS:
        raise WorldKeysError(f"unknown world id: {world!r}")


def parse_game_version(version: str) -> tuple[int, int, int]:
    """Parse a version string like '13.5.2' or '13.5.2-row-arm32' -> (13, 5, 2)."""
    if not isinstance(version, str):
        raise WorldKeysError(f"invalid game version: {version!r}")
    match = re.match(r"^\s*(\d+)\.(\d+)(?:\.(\d+))?", version)
    if match is None:
        raise WorldKeysError(f"invalid game version: {version!r}")
    return int(match.group(1)), int(match.group(2)), int(match.group(3) or 0)


def keysplosion_level_for_version(version: str) -> str:
    """Egypt Gargantuar level id that grants Keysplosion in ``version``.

    Pre-7.1.1 uses the original Egypt layout (Day 8 = egypt8); from 7.1.1 the
    reorganised layout puts the Gargantuar on Day 6 (egypt6).
    """
    if parse_game_version(version) < EGYPT_REORG_VERSION:
        return EGYPT_GARGANTUAR_BEFORE_REORG
    return EGYPT_GARGANTUAR_AFTER_REORG


def map_feature_for_world(world: str) -> str:
    """Map feature name used by 13.5.2 GAMEFEATURES to unlock ``world``."""
    _check_world(world)
    return f"{world}_stargate_start"


class WorldKeys:
    """Keysplosion 5.3.1 state for one profile (partida).

    The state (whether Keysplosion was claimed, how many keys are held and
    which worlds were opened) is persisted in ``worldkeys.json`` inside the
    profile directory, so a new instance on the same directory reloads the
    same progress. ``version`` selects the Egypt milestone level.
    """

    def __init__(self, profile_dir: Path | str, version: str = DEFAULT_GAME_VERSION):
        self._profile_dir = Path(profile_dir)
        self._version = version
        self._milestone = keysplosion_level_for_version(version)
        self._path = self._profile_dir / STORE_FILE_NAME
        self._claimed: bool = False
        self._keys: int = 0
        self._opened: set[str] = set()
        self._load()

    # -- persistence ---------------------------------------------------
    def _load(self) -> None:
        if not self._path.is_file():
            return
        try:
            data = json.loads(self._path.read_text(encoding="utf-8"))
        except (OSError, ValueError) as exc:
            raise WorldKeysError(f"cannot read {self._path}: {exc}") from exc
        if not isinstance(data, dict) or data.get("version") != STORE_VERSION:
            raise WorldKeysError(f"unsupported store file: {self._path}")
        claimed = data.get("keysplosion_claimed", False)
        opened = data.get("opened_worlds", [])
        keys = data.get("keys", 0)
        if not isinstance(claimed, bool) or not isinstance(opened, list) or not isinstance(keys, int):
            raise WorldKeysError(f"malformed store file: {self._path}")
        for world in opened:
            _check_world(world)
        self._claimed = claimed
        self._opened = set(opened)
        self._keys = keys

    def save(self) -> None:
        self._path.parent.mkdir(parents=True, exist_ok=True)
        data = {
            "version": STORE_VERSION,
            "keysplosion_claimed": self._claimed,
            "keys": self._keys,
            "opened_worlds": sorted(self._opened),
        }
        self._path.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")

    # -- queries --------------------------------------------------------
    @property
    def version(self) -> str:
        """Game version this model follows for the Egypt milestone."""
        return self._version

    @property
    def milestone_level(self) -> str:
        """Egypt Gargantuar level id for ``version`` ('egypt8' or 'egypt6')."""
        return self._milestone

    @property
    def keys(self) -> int:
        """Number of unspent World Keys."""
        return self._keys

    @property
    def keysplosion_claimed(self) -> bool:
        """True once the first valid Gargantuar victory granted the ten keys."""
        return self._claimed

    def keys_available(self) -> bool:
        """True if at least one key is held."""
        return self._keys > 0

    def is_unlocked(self, world: str) -> bool:
        """Ancient Egypt is always open; other worlds need a spent key."""
        _check_world(world)
        return world == FIRST_WORLD or world in self._opened

    def available_worlds(self) -> list[str]:
        """All currently unlocked worlds, in game order."""
        return [world for world in WORLD_IDS if self.is_unlocked(world)]

    def unlocked_features(self) -> list[str]:
        """Map feature names (13.5.2 GAMEFEATURES) for the unlocked worlds."""
        return [map_feature_for_world(w) for w in WORLD_IDS if self.is_unlocked(w)]

    # -- actions ---------------------------------------------------------
    def record_level_victory(self, level_id: str) -> bool:
        """Record a real victory of a level.

        Only the first valid victory of the version's Egypt Gargantuar
        milestone (``egypt8`` before 7.1.1, ``egypt6`` from 7.1.1) does
        something: it grants the Keysplosion reward (10 World Keys) once.
        Returns True when the reward was granted, False otherwise.
        """
        if not isinstance(level_id, str):
            raise WorldKeysError(f"invalid level id: {level_id!r}")
        if level_id.strip().lower() != self._milestone:
            return False
        if self._claimed:
            return False
        self._claimed = True
        self._keys += KEYSPLOSION_KEYS
        self.save()
        return True

    def open_world(self, world: str) -> bool:
        """Spend one key to unlock ``world`` (free choice of world and order).

        Ancient Egypt is unlocked by default. Already unlocked worlds do not
        spend a key. Any other world needs one available key.
        """
        _check_world(world)
        if world == FIRST_WORLD or world in self._opened:
            return True
        if self._keys > 0:
            self._keys -= 1
            self._opened.add(world)
            self.save()
            return True
        return False
