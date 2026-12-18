# Architecture decisions

## ADR-001 — Use an existing real-binary compatibility implementation as the starting point
**Decision:** use SrDicov/PvZ-2-RE as the working baseline, preserving its MIT licence and upstream attribution. It is explicitly a fork of OptiJuegos/PvZ2Native, not an independently written engine. Our own work audits, corrects, tests and extends it rather than claiming the existing code as ours.

**Evidence inspected (2026-11-07):**
- OptiJuegos/PvZ2Native root CMake selects Dynarmic A32 only. Its README documents ARM32 and reports rendering, audio and input as in progress.
- SrDicov/PvZ-2-RE root CMake enables A32 and A64; its tree includes an ELF64 loader and separate Dynarmic A64 runtime. This is build-time support, not proof of full runtime/gameplay compatibility.
- SrDicov/PvZ-2-RE is MIT licensed. Keep its LICENSE and SPDX notices.
- Its checked-in MSVC script selects generator platform Win32/build-win32, incompatible with this required x64 host.
- Dynarmic documents A32/A64 guest support and x86-64/AArch64 host support.

## ADR-002 — Windows x64 is the only host target
Use Visual Studio 2022 x64 / MSVC and CMake. All build directories and scripts must state x64 explicitly. No Win32 host build is acceptable.

## ADR-003 — Preserve the hybrid runtime model
The ARM CPU is translated by Dynarmic JIT. Android/JNI/POSIX, GLES, audio, filesystem and lifecycle calls are serviced by native host compatibility code. Do not emulate a whole Android device or replace the original game engine.

## ADR-004 — Version-specific addresses are data, not generic runtime logic
Keep fingerprints, JNI registrations, offsets and patch sites isolated by binary/version profile. Unknown fingerprints must stop boot rather than use guessed addresses.

## ADR-005 — Resource toolkits are adapters, not copied code
TwinStar ToolKit documents support for RTON, PTX/textures, RSG/RSB, resource manifests and other resource formats. Evaluate it as an external authoring/validation tool or narrow adapter after licence/API review.
PyVZ2 declares GPL-3.0. Do not copy its implementation into this MIT codebase without a deliberate licence decision.
The level editor exports JSON and RTON level data; treat its output as fixture/reference data, subject to game version compatibility.

## ADR-006 — Game assets stay external
APK, OBB, ELF shared libraries, RSB/RSG and all proprietary assets remain user-supplied and outside tracked source. Tooling may inspect metadata and hashes without extracting or redistributing content.

## ADR-007 — Windows ELF definitions are isolated
Windows MSVC does not provide the POSIX system elf.h. The Windows build uses a local minimal ELF64 ABI header for the AArch64 loader. Linux builds continue to use the system header. Compile-time structure-size checks guard the ELF64 data layouts.

## ADR-008 — Runtime DLLs must be staged beside the executable
The host executable imports Zlib as z.dll. Windows resolves this at application startup, so the Windows CMake target copies the Zlib runtime into the executable directory after a build. The build batch script also stages and checks the DLL.

## ADR-009 — Unknown imports must fail closed
A missing A32/A64 import previously logged and returned 0, allowing the guest game to continue with fabricated state. Both dispatchers now halt guest execution when an import has no handler. A future compatibility implementation must add a tested handler rather than relax this rule.

## ADR-010 — Purchase handling stays disabled
The inherited baseline included a fake Google Play billing driver and executable patches that altered purchase connectivity and receipt validation. These behaviours conflict with this project's requirements. They have been removed: purchase hooks say unavailable; no receipts, signatures, tokens or validation callbacks are fabricated; executable purchase/receipt patches are absent. Offline game mods must not affect purchase verification.

## ADR-011 — ARM64 thread support is partial
The baseline's A64 guest thread creation/join functions were stubs. They now log the limitation and refuse thread creation instead of silently claiming success. A64 remains incomplete until guest threading, TLS, synchronization and lifecycle behaviour are implemented and tested.

## Open questions
- Confirm the selected game binary's ABI(s), ELF machine/class, package/version, dependent libraries and required OBB.
- Verify which A64 code paths have real tests and which have only compile/constructor/lifecycle claims.
- Audit MSVC warnings and any truncation/format mismatches before claiming runtime correctness.
- Verify actual Windows compatibility for the user's chosen game version; host build alone is insufficient.


## ADR-012 — Runtime config is injectable per launcher session
Decision: preserve the native executable's default config behaviour but add --config <path> for a caller-controlled config file. Reject malformed/unknown command-line arguments. Keep relative config paths resolved against the executable directory, not the process working directory.

Reason: the launcher needs to select a distinct game build, preference store and game-data directory for every profile/build without rewriting a shared config.ini beside the native runtime.

Status: implemented and host-build verified. Real profile save isolation is not yet proven.

## ADR-013 — Separate engine preferences and No_Backup user data
Decision: add userdata_dir to pvz2_config_t and the [paths] userdata INI setting. Keep save_dir for the engine's local preferences store (prefs.dat). Route the guest's No_Backup paths to the configured userdata_dir.

Reason: preferences and the game's own data files are distinct storage paths and both must be profile/build scoped.

Status: implemented and host-build verified. Actual PvZ2 file path coverage remains unverified without game data and a runtime trace.

## ADR-014 — WPF .NET 10 for the Windows-only launcher alpha
Decision: use a separate WPF project targeting net10.0-windows and x64 for the first Windows launcher. Do not embed UI logic in the C++ compatibility engine.

Reason: the immediate product target is Windows 11, the PC has .NET 10 and WindowsDesktop runtime installed, and WPF provides a mature Windows desktop UI with no additional Windows App SDK bootstrap step. The final distribution mode (framework-dependent vs self-contained and single-file) remains open until installation size and runtime behaviour are tested on a clean PC.

Status: initial alpha builds successfully. This decision may be revisited after a WinUI 3 prototype or a proven distribution test.
