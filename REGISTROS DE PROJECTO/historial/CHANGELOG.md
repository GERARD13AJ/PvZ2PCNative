# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/).

## [0.0.1] - 2026-07-29

### Added
- Initial public release of **PvZ 2: RE** as a fork of PvZ2Native.
- Dual-architecture support: ARM32 (ARMv7) and ARM64 (AArch64) in a single codebase.
- New `elf64/` loader and `dynarmic_config64.cpp` for 64-bit runtime.
- `libc_wchar.cpp` and `libc_string.cpp` deduplicated with `libc_internal.h` templates.
- `config.cpp` modernized with `std::string_view` and simplified parameter handling.
- `compile.sh` rewritten with CLI flags, dependency checks, and structured logging.
- `compile.bat` for MinGW and `compile-msvc.bat` for Visual Studio.
- Bilingual README (English + Spanish) with detailed architecture description.
- Microsoft-specific `/utf-8` compatibility in `CMakeLists.txt`.

### Changed
- Readme rewritten from PvZ2Native format to PvZ-2-RE format with v0.0.1 branding.

### Removed
- Hardcoded author-specific toolchain paths from `compile-hardcoded.bat`.
- Local shortcuts and temporary scripts from release artifacts.
