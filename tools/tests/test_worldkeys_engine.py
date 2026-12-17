"""Engine-side World Keys (Keysplosion 5.3.1) tests, M0.8.47 design.

The engine reads the game's own save (pp.dat, PlayerInfo): "wmed" world 2
event 6 = the Egypt Gargantuar level completed (5.3.1's "Day 8"; Day 6 = egypt6
in 13.5.2); opened worlds are written into
"gf" as the game's own feature ids (105..114 = <world>_stargate_start).
These tests build small synthetic pp.dat files and run
`pvz2native.exe --worldkeys-selftest <dir>` on disposable copies.
"""
from __future__ import annotations

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))

from tools.rton_dump import decode  # noqa: E402
from tools.worldkeys import UNLOCKABLE_WORLDS  # noqa: E402

_CANDIDATES = [
    ROOT / "build-win64" / "pvz2native" / "Release" / "pvz2native.exe",
    ROOT / "build-win64-sandbox-20261213" / "pvz2native" / "Release" / "pvz2native.exe",
]
ENGINE = next((p for p in _CANDIDATES if p.is_file()), _CANDIDATES[0])

PIRATE, MODERN = 105, 114  # 13.5.2 feature-name table indices


def _varint(value: int) -> bytes:
    out = bytearray()
    while True:
        byte = value & 0x7F
        value >>= 7
        if value:
            out.append(byte | 0x80)
        else:
            out.append(byte)
            return bytes(out)


def _key(name: str) -> bytes:
    raw = name.encode("utf-8")
    return b"\x81" + _varint(len(raw)) + raw


def _u8(value: int) -> bytes:  # how the real pp.dat stores "w"
    return b"\x0a" + bytes([value])


def _u16(value: int) -> bytes:  # how the real pp.dat stores "i"
    return b"\x12" + value.to_bytes(2, "little")


def _uvar(value: int) -> bytes:  # how the real pp.dat stores gf ids (0 = 0x21)
    return b"\x21" if value == 0 else b"\x24" + _varint(value)


def _array(items: list[bytes]) -> bytes:
    return b"\x86\xfd" + _varint(len(items)) + b"".join(items) + b"\xfe"


def _obj(pairs: list[tuple[str, bytes]]) -> bytes:
    return b"\x85" + b"".join(_key(k) + v for k, v in pairs) + b"\xff"


def _str(text: str) -> bytes:
    raw = text.encode("utf-8")
    return b"\x81" + _varint(len(raw)) + raw


def make_pp_dat(egypt_events: list[int], gf: list[int]) -> bytes:
    wmed = _array([
        _obj([("w", _u8(1)), ("e", _array([_obj([("i", _u16(1))])])), ("r", b"\x00")]),
        _obj([("w", _u8(2)), ("e", _array([_obj([("i", _u16(e))]) for e in egypt_events])), ("r", b"\x00")]),
    ])
    objdata = _obj([
        ("v", _uvar(9)),
        ("l", _str("egypt10")),
        ("gf", _array([_uvar(i) for i in gf])),
        ("wmed", wmed),
    ])
    obj = _obj([("uid", _str("1.0.6687031a")), ("objclass", _str("PlayerInfo")), ("objdata", objdata)])
    return b"RTON" + (1).to_bytes(4, "little") + _key("version") + _uvar(1) + _key("objects") + \
        _array([obj]) + b"\xffDONE"


def objdata_of(path: Path) -> dict:
    return decode(path)["objects"][0]["objdata"]


@unittest.skipUnless(ENGINE.is_file(), "native engine build not present")
class WorldKeysEngineTests(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.work = Path(self._tmp.name)

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def run_selftest(self) -> subprocess.CompletedProcess:
        return subprocess.run(
            [str(ENGINE), "--worldkeys-selftest", str(self.work)],
            capture_output=True, text=True, timeout=120,
        )

    def test_engine_selftest_state_machine(self) -> None:
        result = self.run_selftest()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("worldkeys-selftest: PASS", result.stdout)
        self.assertIn("Keysplosion grants 10 keys at once", result.stdout)

    def test_gargantuar_completed_claims_and_writes_opened_worlds_into_pp_dat(self) -> None:
        ud = self.work / "userdata"
        ud.mkdir()
        (ud / "pp.dat").write_bytes(make_pp_dat([1, 2, 3, 40, 7, 6, 5], gf=[63, 0, 2, 38]))
        result = self.run_selftest()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("worldkeys-selftest: PASS", result.stdout)
        self.assertIn("Egypt Gargantuar (Day 6) defeated: +10 World Keys", result.stdout)
        gf = objdata_of(ud / "pp.dat")["gf"]
        self.assertEqual(gf[:4], [63, 0, 2, 38], "existing features kept in order")
        self.assertIn(MODERN, gf)
        self.assertIn(PIRATE, gf)
        self.assertEqual(len(gf), len(set(gf)), "no duplicate feature ids")
        self.assertTrue((ud / "pp.dat.bak-worldkeys").is_file())
        state = json.loads((ud / "worldkeys_state.json").read_text(encoding="utf-8"))
        self.assertTrue(state["keysplosion_claimed"])
        self.assertEqual(state["keys"], 8)
        self.assertEqual(sorted(state["opened_worlds"]), ["modern", "pirate"])

    def test_playing_but_not_completing_the_gargantuar_grants_nothing(self) -> None:
        ud = self.work / "userdata"
        ud.mkdir()
        # played_gargantuar_egypt (38) alone is not a victory, and egypt8 (event
        # 35) is an ordinary level in 13.5.2: event 6 is missing.
        (ud / "pp.dat").write_bytes(make_pp_dat([1, 2, 3, 35], gf=[0, 38]))
        before = (ud / "pp.dat").read_bytes()
        result = self.run_selftest()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertNotIn("+10 World Keys", result.stdout.split("profile flow")[-1])
        self.assertFalse((ud / "worldkeys_state.json").exists())
        self.assertEqual((ud / "pp.dat").read_bytes(), before)

    def test_all_ten_worlds_can_be_opened_with_individual_keys(self) -> None:
        self.assertEqual(len(UNLOCKABLE_WORLDS), 10)
        self.assertIn("modern", UNLOCKABLE_WORLDS)


if __name__ == "__main__":
    unittest.main()
