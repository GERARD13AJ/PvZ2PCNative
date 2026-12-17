# Working rules — PVZ2 PC Native

## Non-negotiable
- The target is the ORIGINAL Plants vs. Zombies 2 Android game binary, not a remake or gameplay clone.
- Do not claim compatibility, boot, rendering, audio, input, or playable status without a reproducible test.
- Do not download, commit, redistribute, or bundle EA/PopCap APK, OBB, .so, audio, textures, or other proprietary assets.
- Use only game files supplied by the user from a lawful copy; keep them outside Git-tracked paths.
- Preserve third-party notices and licences. Never remove attribution from reused code.
- Do not patch purchase verification, fake payments, or bypass EA services. Local offline test modifications only.

## Safety on this PC
- Never delete user files, clean disks automatically, format drives, change Windows security policy, disable Defender, or run destructive Git commands.
- Never use `git reset --hard`, `git clean -xfd`, or overwrite another project.
- Check free space and filesystem before downloads/builds. C: is NTFS but space-limited; D: is exFAT and must not be assumed suitable for CMake/Visual Studio build trees.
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
