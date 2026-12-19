from __future__ import annotations

import importlib.util
import struct
import sys
import tempfile
import unittest
from pathlib import Path

TOOL_PATH = Path(__file__).resolve().parents[1] / "repair_pp_balances.py"
SPEC = importlib.util.spec_from_file_location("repair_pp_balances", TOOL_PATH)
assert SPEC and SPEC.loader
repair_mod = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = repair_mod
SPEC.loader.exec_module(repair_mod)


def _text(value: str) -> bytes:
    raw = value.encode("utf-8")
    assert len(raw) < 128
    return bytes([len(raw)]) + raw


def _key(name: str) -> bytes:
    raw = name.encode("utf-8")
    return b"\x90" + bytes([len(raw)]) + raw


def _value_bytes(tag: str, value: int) -> bytes:
    if tag == "0x20":
        return b"\x20" + struct.pack("<i", value)
    if tag == "0x21":
        return b"\x21"
    if tag == "0x24":
        out = bytearray([0x24])
        n = value
        while True:
            b = n & 0x7F
            n >>= 7
            out.append(b | (0x80 if n else 0))
            if not n:
                return bytes(out)
    if tag == "0x25":
        raw = (-value << 1) - 1 if value < 0 else value << 1
        out = bytearray([0x25])
        n = raw
        while True:
            b = n & 0x7F
            n >>= 7
            out.append(b | (0x80 if n else 0))
            if not n:
                return bytes(out)
    if tag == "0x26":
        return b"\x26" + struct.pack("<I", value)
    if tag == "0x22":
        return b"\x22" + struct.pack("<f", float(value))
    raise ValueError(tag)


def make_pp(coins: int, gems: int, *, coin_tag: str = "0x20",
            gem_tag: str = "0x20", extra: bytes = b"",
            duplicate_coins: bool = False) -> bytes:
    """Build a realistic pp.dat: RTON v1 root with objects[0].objdata."""
    objdata = bytearray()
    if extra:
        objdata += extra
    objdata += _key("c") + _value_bytes(coin_tag, coins)
    if duplicate_coins:
        objdata += _key("c") + _value_bytes(coin_tag, coins)
    objdata += _key("n") + b"\x81" + _text("Usuario")
    objdata += _key("s") + b"\x21"
    objdata += _key("g") + _value_bytes(gem_tag, gems)
    objdata += _key("unk") + b"\x86\xfd\x00\xfe"  # unrelated empty list
    objdata += b"\xff"

    item = bytearray()
    item += _key("uid") + b"\x81" + _text("1.0.1")
    item += _key("objclass") + b"\x81" + _text("PlayerInfo")
    item += _key("objdata") + b"\x85" + bytes(objdata)
    item += b"\xff"

    objects_array = b"\x86\xfd\x01\x85" + bytes(item) + b"\xfe"
    root = bytearray()
    root += _key("version") + b"\x24\x01"
    root += _key("objects") + objects_array
    root += b"\xff"
    return b"RTON" + struct.pack("<I", 1) + bytes(root) + b"DONE"


class RepairPpBalancesTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.dir = Path(self.temp.name)
        self.pp = self.dir / "pp.dat"

    def tearDown(self) -> None:
        self.temp.cleanup()

    def backups(self) -> list[Path]:
        return sorted(self.dir.glob("pp.dat.bak-repair-*"))

    # --- reading / format detection -------------------------------------

    def test_check_reports_valid_balances_and_tags(self) -> None:
        self.pp.write_bytes(make_pp(1_345_477_139, 99_999_999))
        report = repair_mod.inspect_file(self.pp)
        self.assertTrue(report.valid)
        self.assertEqual((report.coins, report.gems), (1_345_477_139, 99_999_999))
        self.assertEqual((report.coin_tag, report.gem_tag), (0x20, 0x20))

    def test_reads_all_integer_tags(self) -> None:
        cases = [("0x24", 12345), ("0x25", 12345), ("0x26", 4_000_000_000),
                 ("0x21", 0), ("0x20", 777)]
        for tag, value in cases:
            with self.subTest(tag=tag):
                self.pp.write_bytes(make_pp(value, value, coin_tag=tag, gem_tag=tag))
                report = repair_mod.inspect_file(self.pp)
                self.assertEqual(report.coins, value)
                if value > repair_mod.MAX_BALANCE:
                    self.assertFalse(report.valid)
                    self.assertTrue(any("máximo" in issue for issue in report.issues))
                else:
                    self.assertTrue(report.valid)

    def test_detects_negative_and_overflow_values(self) -> None:
        self.pp.write_bytes(make_pp(1_345_477_139, -1_539_387_569))
        report = repair_mod.inspect_file(self.pp)
        self.assertFalse(report.valid)
        self.assertIn("gemas negativas: -1539387569", report.issues)
        self.pp.write_bytes(make_pp(4_000_000_000, 1, coin_tag="0x26", gem_tag="0x20"))
        report = repair_mod.inspect_file(self.pp)
        self.assertFalse(report.valid)
        self.assertTrue(any("máximo" in issue for issue in report.issues))

    def test_float_tag_is_rejected_as_not_integer(self) -> None:
        self.pp.write_bytes(make_pp(10, 20, gem_tag="0x22"))
        with self.assertRaises(repair_mod.PpFormatError):
            repair_mod.inspect_file(self.pp)

    def test_missing_keys_rejected(self) -> None:
        data = make_pp(10, 20)
        data = data.replace(_key("c"), _key("x"))
        self.pp.write_bytes(data)
        with self.assertRaises(repair_mod.PpFormatError):
            repair_mod.inspect_file(self.pp)

    def test_duplicate_key_rejected(self) -> None:
        self.pp.write_bytes(make_pp(10, 20, duplicate_coins=True))
        with self.assertRaises(repair_mod.PpFormatError):
            repair_mod.inspect_file(self.pp)

    def test_truncated_trailing_and_bad_magic_rejected(self) -> None:
        good = make_pp(10, 20)
        for bad in (b"XXXX" + good[4:], good[:-5], good + b"Z", good[:-4]):
            with self.subTest(size=len(bad)):
                self.pp.write_bytes(bad)
                with self.assertRaises(repair_mod.PpFormatError):
                    repair_mod.inspect_file(self.pp)

    def test_check_cli_does_not_write(self) -> None:
        self.pp.write_bytes(make_pp(1_000, -5))
        before = self.pp.read_bytes()
        import contextlib
        import io
        import sys
        old_argv = sys.argv
        sys.argv = ["repair_pp_balances.py", str(self.pp), "--check"]
        out, err = io.StringIO(), io.StringIO()
        try:
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                code = repair_mod.main()
        finally:
            sys.argv = old_argv
        self.assertEqual(code, 1)
        self.assertIn("CORRUPTO", err.getvalue())
        self.assertEqual(self.pp.read_bytes(), before)
        self.assertEqual(self.backups(), [])

    # --- repair behavior -------------------------------------------------

    def test_repair_negative_gems_keeps_everything_else(self) -> None:
        original = make_pp(1_345_477_139, -1_539_387_569,
                           extra=_key("marker") + b"\x81" + _text("conservar"))
        self.pp.write_bytes(original)
        coins, gems = repair_mod.repair(self.pp, None, 99_999_999)
        self.assertEqual((coins, gems), (1_345_477_139, 99_999_999))
        backups = self.backups()
        self.assertEqual(len(backups), 1)
        self.assertEqual(backups[0].read_bytes(), original)
        fixed = self.pp.read_bytes()
        report = repair_mod.inspect_file(self.pp)
        self.assertTrue(report.valid)
        self.assertEqual((report.coins, report.gems), (1_345_477_139, 99_999_999))
        # Only the two value spans changed: everything before and between stays.
        parsed_old = repair_mod.parse_pp(original)
        parsed_new = repair_mod.parse_pp(fixed)
        old_c = original[parsed_old.coins_entry.value_start:parsed_old.coins_entry.value_end]
        new_c = fixed[parsed_new.coins_entry.value_start:parsed_new.coins_entry.value_end]
        self.assertEqual(old_c, new_c)
        self.assertTrue(fixed.endswith(b"DONE"))
        self.assertIn(b"conservar", fixed)

    def test_repair_normalizes_varint_to_int32_and_zero(self) -> None:
        self.pp.write_bytes(make_pp(12_345, 0, coin_tag="0x24", gem_tag="0x21"))
        repair_mod.repair(self.pp, None, None)
        fixed = self.pp.read_bytes()
        parsed = repair_mod.parse_pp(fixed)
        self.assertEqual((parsed.coins, parsed.gems), (12_345, 0))
        self.assertEqual(parsed.coins_entry.tag, 0x20)
        self.assertEqual(parsed.gems_entry.tag, 0x21)
        self.assertEqual(parsed.coins_entry.value_end - parsed.coins_entry.value_start, 5)

    def test_repair_zero_and_max_values(self) -> None:
        self.pp.write_bytes(make_pp(-1, 0, coin_tag="0x20"))
        repair_mod.repair(self.pp, 0, repair_mod.MAX_BALANCE)
        parsed = repair_mod.parse_pp(self.pp.read_bytes())
        self.assertEqual(parsed.coins, 0)
        self.assertEqual(parsed.gems, repair_mod.MAX_BALANCE)
        self.assertEqual(parsed.coins_entry.tag, 0x21)
        self.assertEqual(parsed.gems_entry.tag, 0x20)

    def test_repair_rejects_out_of_range_input_without_changes(self) -> None:
        self.pp.write_bytes(make_pp(100, 200))
        before = self.pp.read_bytes()
        for coins, gems in [(-1, None), (None, -1), (2_147_483_648, None),
                            (None, 2_147_483_648), (10**20, None)]:
            with self.subTest(coins=coins, gems=gems):
                with self.assertRaises(repair_mod.RepairError):
                    repair_mod.repair(self.pp, coins, gems)
                self.assertEqual(self.pp.read_bytes(), before)
                self.assertEqual(self.backups(), [])

    def test_repair_refuses_corrupt_without_replacement(self) -> None:
        self.pp.write_bytes(make_pp(1_000, -50))
        before = self.pp.read_bytes()
        with self.assertRaises(repair_mod.RepairError):
            repair_mod.repair(self.pp, None, None)
        self.assertEqual(self.pp.read_bytes(), before)
        self.assertEqual(self.backups(), [])
        with self.assertRaises(repair_mod.RepairError):
            repair_mod.repair(self.pp, 100, None)
        self.assertEqual(self.pp.read_bytes(), before)

    def test_repair_rejects_corrupt_format_without_backup(self) -> None:
        self.pp.write_bytes(make_pp(100, 200, gem_tag="0x22"))
        before = self.pp.read_bytes()
        with self.assertRaises(repair_mod.PpFormatError):
            repair_mod.repair(self.pp, None, 300)
        self.assertEqual(self.pp.read_bytes(), before)
        self.assertEqual(self.backups(), [])

    def test_backup_names_unique_and_verified(self) -> None:
        self.pp.write_bytes(make_pp(100, 200))
        first = self.pp.read_bytes()
        repair_mod.repair(self.pp, 50, 60)
        second = self.pp.read_bytes()
        repair_mod.repair(self.pp, 70, 80)
        backups = self.backups()
        self.assertEqual(len(backups), 2)
        self.assertEqual(backups[0].read_bytes(), first)
        self.assertEqual(backups[1].read_bytes(), second)

    def test_failed_verification_restores_original(self) -> None:
        original = make_pp(1_000, 2_000)
        self.pp.write_bytes(original)
        real_verify = repair_mod._verify_result
        called = {"n": 0}

        def failing_verify(pp_path, expected, backup, new_coins, new_gems):
            called["n"] += 1
            raise repair_mod.RepairError("fallo simulado")

        repair_mod._verify_result = failing_verify
        try:
            with self.assertRaises(repair_mod.RepairError) as ctx:
                repair_mod.repair(self.pp, 10, 20)
        finally:
            repair_mod._verify_result = real_verify
        self.assertEqual(called["n"], 1)
        self.assertIn("restauró", str(ctx.exception))
        self.assertEqual(self.pp.read_bytes(), original)
        self.assertEqual(len(self.backups()), 1)
        self.assertEqual(self.backups()[0].read_bytes(), original)


if __name__ == "__main__":
    unittest.main()
