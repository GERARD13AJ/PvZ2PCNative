# PVZ2 PC Native — local project notes (legacy)

The current authoritative project instructions and verified status are in `README.md`. This file is retained as a historical setup note.

This workspace targets a Windows x64 compatibility runtime for the ORIGINAL Plants vs. Zombies 2 Android binaries. It is not a remake.

## Current baseline
The workspace is being populated from SrDicov/PvZ-2-RE, an MIT-licensed fork of OptiJuegos/PvZ2Native. Preserve both projects' history/attribution and the included third-party licences. See ARCHITECTURE_DECISIONS.md.

## First build target
Visual Studio 2022 x64 / MSVC, Windows SDK 10.0.26100.0, CMake 3.31.6. The inherited compile-msvc.bat currently selects Win32 and must not be used until corrected.

## Game files
Supply only your own legally obtained game files. Keep the APK, matching OBB and extracted native libraries outside Git-tracked source. Do not include them in releases.

## Project status
This is an experimental compatibility implementation. The local workspace has not yet passed an MSVC x64 build or a real-game boot test. See TEST_REPORT.md and ROADMAP.md.
