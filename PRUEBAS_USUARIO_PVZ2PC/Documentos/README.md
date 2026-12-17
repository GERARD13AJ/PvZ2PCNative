# PVZ2 PC Native — Windows x64

This workspace is an experimental Windows x64 compatibility port for the **original Plants vs. Zombies 2 Android native game libraries**. It is not a remake or a Unity/Godot clone. The runtime translates guest ARM instructions with Dynarmic and supplies Android/POSIX, graphics, input, audio and filesystem services from native Windows code.

## Current verified status (2026-11-08)

- [x] Source baseline checked out from `SrDicov/PvZ-2-RE`, an MIT-licensed fork of `OptiJuegos/PvZ2Native`.
- [x] Visual Studio 2022 / MSVC x64 build configuration generated.
- [x] Release Windows x64 executable compiled successfully after Windows portability changes.
- [x] PE headers confirm machine type `8664 (x64)`.
- [x] Full `compile-msvc.bat` wrapper completed successfully and staged `z.dll`.
- [x] Executable `--help` smoke test succeeds from its own output folder.
- [x] Seventeen APK/ELF/Android-manifest inspector tests and twelve mod-manager tests pass (29 total).
- [x] .NET 10 WPF launcher alpha builds with 0 warnings and 0 errors; Windows reports its main window as responsive.
- [x] Launcher version catalogue and APK/XAPK/APKM/ZIP package importer implemented.
- [x] Synthetic import tests pass for manifest/version validation, ARM32 ELF extraction, OBB matching, deduplication and pinned-hash rejection.
- [x] Global content-keyed game-version storage; per-profile preferred build IDs and separate save/userdata paths.
- [ ] Provider download is not fully unattended: the launcher opens the archive page and watches Downloads, but the user must press the provider's own download button.
- [ ] Android signer verification, antivirus scanning, in-game profile selection and actual save isolation are not yet complete.
- [x] Unknown guest imports now stop guest execution instead of returning a fabricated zero result.
- [x] Payment emulation and purchase/receipt patches removed. Purchase hooks report unavailable; they do not create receipts, signatures, product catalogues or validation callbacks.
- [x] Real Plants vs. Zombies 2 ROW 13.5.2 XAPK imported into the user's local GameVersions store; APK/OBB/ARM32 library inventoried and hashed. Proprietary files remain outside this repository. The published XAPK hash match is not EA signer verification or an antivirus result.
- [x] Diagnostic preflight now completes all 1,203 constructors across the three loaded modules; libPVZ2.so's 1,202 init_array entries (0–1201) return, and its JNI_OnLoad returns 0x00010004 with 15 native methods registered. The probe exits 0, but stops before version-specific game startup.
- [x] Fixed nested ARM callback stack aliasing with an independent 128 KiB guest stack per nesting level (up to 8 levels); added orderly diagnostic runtime/thread cleanup.
- [ ] No main menu or completed battle has been demonstrated. ROW 13.5.2 now reaches GameAppInitialize and lifecycle/surface in the normal runtime, but the first frame still fails through a null virtual call; final rendering, audio, touch/input and gameplay remain unverified.
- [ ] ARM64 worker-thread creation/join is not implemented and returns an explicit creation failure. ARM64 must not be treated as fully playable.

**Important:** a successful host build or constructor/JNI preflight alone does not prove the original game is playable. This workspace now includes a verified `13.5.2-row-arm32` entry in `kVersions`; M0816 identifies the exact ROW 13.5.2 binary, runs GameAppInitialize and the lifecycle/surface callbacks, and reaches `Native_onDrawFrame[1]`. The first frame still fails through a null virtual call (LR `0x02434271`, `r2=0`) and the stack does not return normally. No main menu or completed gameplay has been demonstrated. See `PROMPT_MAESTRO_CONTINUIDAD_PVZ2PC_2026-11-08.md`, `TEST_REPORT.md`, `ROADMAP.md` and `PRUEBAS_USUARIO_PVZ2PC/Informes/ESTADO_ACTUAL.md`.

## Build environment

Verified on this PC:
- Windows 11 Pro x64, build 26200
- Intel Core i5-10400F, 16 GB RAM, NVIDIA RTX 3050 4 GB
- Visual Studio Community 2022, MSVC 19.44.35219 x64
- Windows SDK 10.0.26100.0
- Visual Studio-bundled CMake 3.31.6 and Ninja 1.12.1
- Bundled Boost headers 1.84.0

C: is NTFS and is used for this workspace. D: is exFAT and is not used for the Visual Studio build tree.

## Build

Open a normal PowerShell or Command Prompt in this folder and run:

```bat
compile-msvc.bat
```

The script initializes the Visual Studio x64 environment, configures the `build-win64` directory, compiles Release x64, verifies the executable exists and stages the required `z.dll` beside it.

Expected executable:
`build-win64\pvz2native\Release\pvz2native.exe`

Run the harmless startup/help check with:

```bat
build-win64\pvz2native\Release\pvz2native.exe --help
```

The upstream script is preserved as `compile-msvc.upstream.bat`; do not use it for this Windows build because it selected Win32.

## Launcher and version catalogue

The WPF launcher lives in `Launcher\Pvz2Pc.Launcher`. See `Launcher\README.md` for build and storage details.

The catalogue opens selected archive pages (APKMirror/Uptodown). Once a package lands in the standard Downloads folder, the launcher attempts to import it automatically; a manual picker is available for custom download paths. It can inspect APK/XAPK/APKM/ZIP bundles, check package/versionCode/ELF architecture/OBB filename and deduplicate identical runtime assets under `%LOCALAPPDATA%\PVZ2PCNative\GameVersions`.

This is not a silent one-click downloader: APKMirror does not provide a supported public direct-download API for this workflow, so users still use the archive's own download control. The launcher pins the published whole-bundle SHA-256 for the exact 13.5.2 APKMirror bundle, but does not yet verify Android signer certificates or run an antivirus scan. A source review label is not a guarantee of zero malware.

Local profiles are currently launcher-side save slots, not EA online accounts and not yet a selector inside the game. Their save and userdata directories are per profile/version, while the game binary and OBB are shared globally. Real save isolation remains unverified until gameplay is tested.

## Supplying your own game files

Only use game files from your own lawful copy. Keep APK, OBB and extracted native libraries outside Git-tracked source. Do not commit, redistribute or bundle any EA/PopCap game files.

The local `game\` folder contains a README describing the proposed layout. It currently contains no APK, OBB or native game library.

Inspect an APK without extracting or modifying its contents:

```powershell
python tools\inspect_game_package.py --apk "C:\path\to\original.apk" --report "game-inspection.json"
```

Optionally include an OBB for a SHA-256 inventory:

```powershell
python tools\inspect_game_package.py --apk "C:\path\to\original.apk" --obb "C:\path\to\main.obb" --report "game-inspection.json"
```

The tool parses the APK's AndroidManifest.xml (binary Android XML or text XML), detects ARM32/ARM64 ELF libraries, and hashes the APK/library/OBB. It compares the OBB filename with the conventional `main.<versionCode>.<package>.obb` name when the manifest provides a simple versionCode. A filename match is only a naming check: it does **not** verify the OBB's contents or prove the expansion data belongs to that APK. No game files are extracted, altered or redistributed.

## Runtime and compatibility limitations

The baseline includes an A32/A64 Dynarmic build, ELF32/ELF64 loaders, JNI hooks, GLES wrappers, OpenSL ES/SDL audio code, a VFS layer, and an RSB indexer. Those source components have compiled, but their actual behaviour has not been tested against the user's game files on this PC.

Important known limitations:
- Missing A32/A64 imports now stop the guest session and log the symbol instead of pretending the call succeeded.
- A64 guest worker-thread creation/join is incomplete. The A64 path cannot yet be described as a fully working game runtime.
- The current RSB indexer reads archive metadata; the game engine itself decodes RSB/RTON through its resource loader. Full resource editing/packaging is not yet implemented.
- The built-in game symbol profiles are version-specific and must be checked against the user's exact libraries.
- Graphics, audio, input, menu boot and a completed battle remain unverified here.

## Store and network boundary

Billing is disabled. The PC runtime has no Google Play Billing provider. Purchase hooks return unavailable, and the project does not fabricate payment receipts, signatures, tokens or local validation callbacks. No purchase checks, EA service verification or payment state are patched. Network reporting stays offline by default because no game network stack is implemented.

## Offline mod profiles and resource overlays

Initial resource-mod tooling is available:

```powershell
python tools\mod_manager.py init
python tools\mod_manager.py list
python tools\mod_manager.py create-profile local-test --game-version 1.6.10
python tools\mod_manager.py enable local-test example.mod
python tools\mod_manager.py resolve local-test
python tools\mod_manager.py build-overlay local-test
```

Each mod has a `mod.json` manifest with an ID, version, supported game versions, dependencies, conflicts, priority and source-to-target resource mapping. The manager validates file paths and optional SHA-256 values, checks dependencies/cycles/conflicts, orders mods deterministically and resolves resource collisions. Higher numeric priority wins; equal-priority collisions are rejected. See `mods/README.txt` for the schema and folder layout.

`build-overlay` creates a separate folder under `mod-overlays/` and records the winning resources and overrides in `overlay-manifest.json`. It refuses to overwrite an existing output and never edits the original APK/OBB or game resources.

**Limitation:** these overlays are staged only. The native VFS does not yet mount them automatically, so these mods are not yet active in the game. Runtime mounting and real-game validation remain open work.

## Architecture and third-party projects

See:
- `ARCHITECTURE_DECISIONS.md` — baseline selection and licence/architecture decisions
- `PROJECT_SPEC.md` — target runtime layers and acceptance criteria
- `ROADMAP.md` — milestones and remaining work
- `IMPLEMENTATION_LOG.md` — changes made
- `TEST_REPORT.md` — commands and measured results
- `AGENTS.md` — safety and contributor rules
- `README.upstream.md` — original upstream project documentation, preserved unchanged
- `tools/android_manifest.py` — bounded Android binary/text manifest parser used by the APK inspector
- `tools/mod_manager.py` — offline manifest, profile, dependency and resource-overlay staging tool
- `tools/tests/` — synthetic tests for the package inspector and mod manager

The selected baseline is MIT licensed. Keep its LICENSE and all third-party notices. PyVZ2 declares GPL-3.0; no code from it has been copied into this project. TwinStar Toolkit is treated as an external resource-format reference/tool until a precise integration and licence decision is made.

## Safety and scope

- No purchases, payment checks, EA service verification or online systems are bypassed.
- No payment provider is impersonated and no purchase receipts are forged.
- Offline gameplay mods must be isolated, version-gated, reversible and tested.
- Never delete personal files, clean disks automatically, disable security software or change Windows security policies.
- Never run destructive Git commands such as `git reset --hard` or `git clean -xfd`.
- Build products are ignored by Git via `.gitignore`; proprietary game files are excluded.

## License

Compatibility code and project modifications remain under the upstream MIT license unless a file states otherwise. Preserve copyright and license notices.

Plants vs. Zombies 2 and its assets are owned by Electronic Arts / PopCap Games. This repository does not include or distribute those assets.


## Launcher alpha (2026-11-07)

A first Windows WPF launcher project now exists at Launcher\Pvz2Pc.Launcher.

Current alpha capabilities:
- Create, rename, archive and reactivate player profiles. Profile IDs are stable UUID-like identifiers; names are user-defined.
- Register a local extracted ARM32/ARM64 libPVZ2.so plus a user-selected OBB without copying either proprietary file.
- Inspect the ELF class, machine and ET_DYN type; calculate SHA-256 hashes for both selected files.
- Recalculate and compare hashes before launch; a changed file blocks the launch.
- Select a profile and local build, generate a per-profile/per-build config.ini, and start the existing native x64 executable with --config.
- Store the native preferences (save_dir) and engine No_Backup data (userdata_dir) in separate directories per profile/build.
- Automatically create %LOCALAPPDATA%\PVZ2PCNative\Mods and show folders detected there.

Build and run the launcher:

    dotnet build .\Launcher\Pvz2Pc.Launcher\Pvz2Pc.Launcher.csproj -c Release
    dotnet run --project .\Launcher\Pvz2Pc.Launcher\Pvz2Pc.Launcher.csproj

Local launcher state, profiles, sessions and Mods are stored under %LOCALAPPDATA%\PVZ2PCNative.

Not implemented yet: APK/split/XAPK/APKM/APKS/AAB import, package-signature verification, proof that a selected OBB belongs to the selected library, remote catalogue/downloads, VFS mounting of mods, mod activation, real save-isolation tests with PvZ2, and real gameplay. The Mods tab is detection-only. ARM64 is marked experimental because guest thread support remains incomplete.

A successful launcher build or process start does not mean PvZ2 has booted. Keep the runtime status in TEST_REPORT.md.


## Latest verification — 2026-11-08

The Windows x64 Release build and packaged Runtime \`--help\` both pass. The executable and \`z.dll\` in the test Runtime match the Release SHA-256 hashes. The Python tooling suite currently passes 29/29 tests.

A new diagnostic run confirms the final 13.5.2 constructors and JNI_OnLoad, but a background guest queue worker remains active during probe cleanup. Its creation and queue-wait routine are partially decoded; its owner and clean shutdown path remain unresolved. The run was stopped as a diagnostic process, not reported as a game crash.

**The game is still not playable.** M0816 verifies the ROW 13.5.2 fingerprint and runs the lifecycle/surface callbacks, but the first frame still fails through a null virtual call. No in-game menu or real level has been verified.


## Latest verification — 2026-11-08 (M0.8.4)

The pthread shim now respects pthread_attr_setdetachstate(1). This fixed the preflight hang caused by retaining the game's detached tid=2 as joinable. The new probe records detached guest thread tid=2, returns from constructors 1196–1201, registers 15 native methods and exits with code 0.

The probe's isolated path uses _Exit and intentionally does not free guest state under a detached worker. Its own [thread 2] finished marker is absent, so normal game-session worker shutdown remains an open validation item.

Build Release x64, Runtime sync, --help, git diff --check and 29 Python tooling tests pass.

**The game is still not playable.** The ROW 13.5.2 fingerprint and lifecycle entrypoints are now verified and execute, but the first frame still hits a null virtual call. No main menu or real level has been verified.


## Current technical status — M0815/M0816 (2026-11-08)

- The 13.5.2 fingerprint and version table are present and verified by the running M0816 runtime. Old notes saying the fingerprint is missing are superseded.
- GameAppInitialize, Application lifecycle and Surface initialization execute. The first Native_onDrawFrame call still reaches a null virtual function pointer at ELF VA 0x0233426e (LR 0x02434271, r2=0).
- A write watchpoint found .init_array[1178] writing -1 to context offsets +0x58 and +0x5C, but no write to candidate slot +0x1C (runtime 0x02b9a794) during the watched run. The exact owner and legitimate writer of that slot are still unknown.
- The M0816 JNI census recorded 85 methods in its initial report. Resources_GetUserDataFolder is invoked and hooked; several Glue/CSDK/Nimble calls remain unimplemented and need caller-level analysis before any hooks are added.
- Four NULL CALL sites remain; frame 1 does not return normally. Approximately 47,507 host frame calls are not evidence of a visible menu or playable game.
- Overall status remains NO JUGABLE. The master handoff is PROMPT_MAESTRO_CONTINUIDAD_PVZ2PC_2026-11-08.md.
