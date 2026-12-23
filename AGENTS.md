# Working rules — PVZ2 PC Native

## Non-negotiable
- The target is the ORIGINAL Plants vs. Zombies 2 Android game binary, not a remake or gameplay clone.
- Do not claim compatibility, boot, rendering, audio, input, or playable status without a reproducible test.
- Do not commit, redistribute, or bundle EA/PopCap APK, OBB, .so, audio, textures, or other proprietary assets.
- Game package downloads (user decision, 2026-12-09): the LAUNCHER is allowed and expected to download the free public game package by itself, so end users do not have to fetch files manually. It must use a pinned source with expected size and SHA-256 verified, store files only under %LOCALAPPDATA%\PVZ2PCNative, and never place them in Git-tracked paths. Agents must not download extra copies outside the launcher flow unless the user asks.
- Game files come from the user or from the launcher download flow; keep them outside Git-tracked paths.
- New gameplay features must first reuse the ORIGINAL game's own systems (in-game profiles, world keys, saves). Only implement something ourselves when the chosen version no longer has it, copying the original behaviour. See REGISTROS DE PROJECTO/FUNCIONES_DESEADAS.md.
- Preserve third-party notices and licences. Never remove attribution from reused code.
- Do not patch purchase verification, fake payments, or bypass EA services. Local offline test modifications only.

## Who tests (user decision, 2026-12-23)
- The USER plays and tests; the agent builds. Do not open the game to try things out by script: it takes many attempts and the user gets it right the first time.
- After a change: build, run the automatic checks that do not open the game (self-tests, launcher tests, data checks), deliver to D:/PVZ2PC/PROBAR_GRIETA + the launcher's PRUEBAS profile, and tell the user in a few plain lines what to try.
- The user tells what happened and leaves photos in D:/PVZ2PC/FOTOS_PRUEBAS. The game's own log of that session is D:/PVZ2PC/PROBAR_GRIETA/registros/ultima_partida.log: read it together with the photos.
- Until the user has tried a change, record it as "built, waiting for the user's test", never as working.

## Safety on this PC
- Never delete user files, clean disks automatically, format drives, change Windows security policy, disable Defender, or run destructive Git commands.
- Never use `git reset --hard`, `git clean -xfd`, or overwrite another project.
- Check free space and filesystem before downloads/builds. C: is NTFS but space-limited (it reached 0 bytes on 2026-12-05 and 2026-12-09); D: is exFAT, USB, flagged "Full Repair Needed" and slow (~1.5-5 MB/s on 2026-12-09).
- Since 2026-12-09 the project data lives in D:\PVZ2PC (user decision). %LOCALAPPDATA%\PVZ2PCNative and the desktop project folder are meant to be directory junctions to D:\PVZ2PC\...; verify with `dir /AL` before assuming which drive a path is on.
- Prefer non-admin operations.
- Keep source changes within this project root.
- Make a backup before changing any existing upstream build script.

## Engineering
- Windows target is x86-64 only. Do not generate Win32 host builds.
- Validate ARM32 and ARM64 separately. Dynarmic guest ISA support does not by itself prove the Android ABI layer works.
- Keep version-specific game addresses/fingerprints isolated from generic ELF/runtime/Android code.
- Validate ELF sizes, offsets, tables, and relocations before mapping guest memory.
- Any unsupported symbol or feature must fail loudly and be documented; never return a pretend success.
- Record each change and the exact build/test command and result in IMPLEMENTATION_LOG.md and TEST_REPORT.md.
- Keep proprietary files out of Git using .gitignore and verify the exclusion.
