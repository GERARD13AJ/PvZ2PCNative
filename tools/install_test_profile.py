"""Adds (or refreshes) the launcher's test profile, "PRUEBAS".

    python tools/install_test_profile.py <folder with the test version> <base save> [launcher data folder]

The folder has pvz2native.exe, z.dll, origenes.obb and mod_hotpackage/. The launcher
runs them where they are; only its index (state.json) gets one engine, one game
version and one profile more, with fixed ids, so running this again after an update
only refreshes their hashes. The base save (Preferences/, userdata/) is copied only
when the test profile has none yet. Every other profile, engine, version and save is
left as it is, and that is checked at the end. --active also leaves the test profile
chosen, so that pressing JUGAR never opens the main save by mistake.

The data folder is D:\\PVZ2PC\\PVZ2PCNative on the user's PC: name it, because
%LOCALAPPDATA%\\PVZ2PCNative is that folder for some programs and another one for others.
"""
import copy
import datetime
import hashlib
import json
import os
import shutil
import subprocess
import sys

PROFILE = "7e57000000004000a000000000000001"
ENGINE = "pruebas-origenes"
BUILD = hashlib.sha256(b"PvZ2 PC Native: test build, Los origenes").hexdigest()
SO_BUILD = "eb19db6ce6799abad34851f3e55507f96b7d8a1170c2ef611dcae5f407d05b6e"
GAME = "D:\\PVZ2PC\\PVZ2PCNative\\GameVersions\\" + SO_BUILD + "\\native\\"
VERSION = "M0.8.91 (build m0891)"


def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while block := f.read(1 << 20):
            h.update(block)
    return h.hexdigest().upper()


def ticks(path):
    return os.stat(path).st_mtime_ns // 100 + 621355968000000000


def prints(profiles):
    out = {}
    for base, _, names in os.walk(profiles):
        if PROFILE in base:
            continue
        for n in names:
            p = os.path.join(base, n)
            out[p] = (os.path.getsize(p), sha(p))
    return out


def put(items, new):
    """Replaces the entry with the same Id, or adds it."""
    for i, old in enumerate(items):
        if old["Id"] == new["Id"]:
            items[i] = new
            return "refreshed"
    items.append(new)
    return "added"


def main():
    active = "--active" in sys.argv
    if active:
        sys.argv.remove("--active")
    folder, save = (os.path.abspath(p) for p in sys.argv[1:3])
    root = sys.argv[3] if len(sys.argv) > 3 else os.path.join(os.environ["LOCALAPPDATA"], "PVZ2PCNative")
    index = os.path.join(root, "Launcher", "state.json")
    running = subprocess.run(["tasklist", "/FO", "CSV"], capture_output=True, text=True, errors="replace").stdout
    if "PVZ2 PC Native Launcher" in running:
        sys.exit("The launcher is open: close it first (it would write its old index over this one).")
    raw = open(index, encoding="utf-8-sig").read()
    state = json.loads(raw)
    before = copy.deepcopy(state)
    saves = prints(os.path.join(root, "Profiles"))
    now = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%S.0000000Z")

    exe, dll, obb = (os.path.join(folder, n) for n in ("pvz2native.exe", "z.dll", "origenes.obb"))
    if not os.path.isdir(os.path.join(folder, "mod_hotpackage")):
        sys.exit("mod_hotpackage is missing in " + folder)
    so = GAME + "libPVZ2.so"
    libs = [{"Name": n, "Sha256": sha(GAME + n), "Length": os.path.getsize(GAME + n)}
            for n in ("libNimble.so", "libc++_shared.so")]
    print("version", put(state["Builds"], {
        "Id": BUILD, "DisplayName": "13.5.2 + Los orígenes (PRUEBAS)", "SoPath": so, "ObbPath": obb,
        "Architecture": "ARM32", "PackageName": "com.ea.game.pvz2_row", "VersionName": "13.5.2",
        "VersionCode": 1064, "VersionCodeMajor": None, "PackageSha256": "",
        "SourceLabel": "Versión de pruebas hecha en este PC con tus dos juegos. No compartir.",
        "SoSha256": sha(so), "ObbSha256": sha(obb), "NativeLibraries": libs,
        "SoLength": os.path.getsize(so), "ObbLength": os.path.getsize(obb),
        "SoLastWriteUtcTicks": ticks(so), "ObbLastWriteUtcTicks": ticks(obb), "RegisteredUtc": now,
        "Provenance": "tools/install_test_profile.py"}))
    print("engine", put(state["EngineRuntimes"], {
        "Id": ENGINE, "DisplayName": "PRUEBAS " + VERSION.split()[0], "Version": VERSION, "ExecutablePath": exe,
        "ExecutableSha256": sha(exe), "Status": "Experimental", "SupportsResourceOverlay": False,
        "DeclaredCapabilities": [], "IsolatedProfileId": "",
        "SourceLabel": "Motor de pruebas de " + folder,
        "RequiredFiles": [{"Name": "z.dll", "Sha256": sha(dll), "Length": os.path.getsize(dll)}],
        "SupportedBuildIds": [BUILD], "RegisteredUtc": now}))
    if not any(p["Id"] == PROFILE for p in state["Profiles"]):
        state["Profiles"].append({
            "Id": PROFILE, "Name": "PRUEBAS", "Archived": False, "PreferredBuildId": BUILD,
            "PreferredEngineRuntimeId": ENGINE, "Exchange": None, "SandboxToolkitEnabled": True,
            "EnabledModIds": ["mod-menu"], "WorldKeysEnabled": True, "MummyMemoryEnabled": False,
            "ResourceOverlayIdsByBuild": {}, "EnabledResourceOverlayBuildIds": [], "CreatedUtc": now})
        print("profile added")

    if active:
        state["ActiveProfileId"] = PROFILE

    for part, name in (("Preferences", "Preferences"), ("GameData", "userdata")):
        to = os.path.join(root, "Profiles", PROFILE, part, BUILD)
        if part == "GameData":
            to = os.path.join(to, "userdata")
        if os.path.isdir(to) and os.listdir(to):
            print("save kept:", to)
        else:
            shutil.copytree(os.path.join(save, name), to, dirs_exist_ok=True)
            print("new save:", to)

    for key in ("Profiles", "Builds", "EngineRuntimes"):
        ours = (PROFILE, ENGINE, BUILD)
        assert [x for x in state[key] if x["Id"] not in ours] == [x for x in before[key] if x["Id"] not in ours]
    assert {k: v for k, v in state.items() if not isinstance(v, list) and k != "ActiveProfileId"} == \
        {k: v for k, v in before.items() if not isinstance(v, list) and k != "ActiveProfileId"}
    backup = index + ".antes-pruebas-" + datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    with open(backup, "x", encoding="utf-8") as f:
        f.write(raw)
    with open(index + ".new", "w", encoding="utf-8") as f:
        json.dump(state, f, ensure_ascii=False, indent=2)
    os.replace(index + ".new", index)
    assert prints(os.path.join(root, "Profiles")) == saves, "another profile's files changed"
    print("index saved; copy of the old one:", backup)
    print("other profiles' files unchanged:", len(saves))
    print("DONE")


if __name__ == "__main__":
    main()
