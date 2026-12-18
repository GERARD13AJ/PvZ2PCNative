# PVZ2 PC Native — project specification

## Goal
Run the original Plants vs. Zombies 2 Android native library on Windows 11 x64. The game code, assets, gameplay, art, animations and sound remain the original PopCap game. The project supplies the PC runtime and compatibility services.

## Runtime layers
1. User-owned APK/OBB and native shared libraries, kept outside the repository.
2. ELF inspection/loading for ARM32 and ARM64, including safe program-header and relocation handling.
3. Dynarmic A32/A64 JIT translating guest ARM instructions to the x86-64 host.
4. Versioned game profiles: fingerprints, symbols, JNI registration and verified offsets.
5. Android/POSIX compatibility: JNI/JavaVM, libc/libm/libz/liblog/libdl, threads, TLS, files and VFS.
6. Graphics and media: GLES calls translated to desktop OpenGL; SDL2 window/input/audio; OpenSL ES adaptation.
7. PC shell: resolution, fullscreen/windowed mode, logs, profiles and offline mod management.

## Core rules
- No clone or replacement engine.
- Unknown binaries are rejected until fingerprinted and mapped.
- Do not report an unsupported import as successful; collect missing imports and fail clearly.
- ELF32 and ELF64 are separate validated paths.
- All code must build for Windows x64; Win32 is not a supported host.
- Keep all proprietary game content outside source control.
- Online services and purchases are not faked; local offline test features must be isolated.

## Mod and level scope
Resource tooling may support RTON, JSON, RSB/RSG, textures, audio, and level data when the file format and game version are verified. Behaviour patches require version-specific signatures and safe rollback. Levels should preserve the game's own format and be tested in the original game.

## Acceptance
A successful Windows build is not equivalent to a playable game. Final status requires separate evidence for binary loading, ABI calls, graphics, audio, input, menus, and a completed battle on a specified game version.


## Launcher alpha integration

The native runtime accepts --config <path> while preserving its default executable-local config.ini. The [paths] userdata setting controls where guest No_Backup file operations are redirected. The existing [paths] save remains the independent preferences store.

The WPF launcher alpha stores profile and build metadata under %LOCALAPPDATA%\PVZ2PCNative, creates a Mods folder, registers local extracted ARM ELF + OBB files and writes one runtime config per profile UUID × build ID. The generated paths are:

- Profiles/<profile UUID>/Preferences/<build ID> for runtime preferences.
- Profiles/<profile UUID>/GameData/<build ID>/userdata for game No_Backup files.
- Sessions/<profile UUID>/<build ID>/config.ini for the native runtime session.

This provides a per-profile path design, not yet a proven save-isolation guarantee. Every game read/write path must be traced with a real build before the guarantee can be marked complete.
