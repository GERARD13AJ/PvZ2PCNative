"""Regression test for tools/elf/scan_auto.py.

The scanner exists because a Thumb-only pass over libPVZ2.so mis-reads 87% of
`.text` and produced two wrong conclusions about the frame-1 slot. This test
pins the known-good counterexample: the store at 0x02332cb2 into 0x02a9a794
must be found, in function 0x023328bc, decoded as Thumb.

The user's libPVZ2.so is proprietary and is never committed, so the test skips
when the file is absent instead of failing on a clean checkout.
"""

import os
import subprocess
import sys

import pytest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GAME_KEY = "cac41c9be6a788c85e2790034fcdc2ebcfe77ed938fd491a5e082adaed176a5b"
ELF = os.path.join(
    os.environ.get("LOCALAPPDATA", ""),
    "PVZ2PCNative", "GameVersions", GAME_KEY, "libPVZ2.so",
)


@pytest.mark.skipif(not ELF or not os.path.exists(ELF),
                    reason="libPVZ2.so is proprietary and not present")
def test_known_store_is_found_in_thumb():
    tool = os.path.join(ROOT, "tools", "elf", "scan_auto.py")
    proc = subprocess.run([sys.executable, tool, ELF, "self"],
                          capture_output=True, text=True, timeout=1800)
    output = (proc.stdout or "") + (proc.stderr or "")
    assert proc.returncode == 0, output
    assert "FOUND" in output, output
    assert "0x023328bc" in output, output
