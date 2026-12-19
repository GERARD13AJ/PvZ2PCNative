# PvZ 2: RE

> **Current public release: PvZ2 PC Native 0.3.6-alfa** (engine M0.8.66, launcher 0.3.6). Download the installer or the zip from the [Releases](https://github.com/GERARD13AJ/PvZ-2-RE/releases) page.

📖 [Español](readme_spanish.md) · **English**

**PvZ 2: RE (`PvZ-2-RE` v0.0.1)** runs the real native libraries of *Plants vs. Zombies 2* and **PvZ 2 Reflourished** for Android (`libPVZ2.so`, `libRFLib.so`, both **ARM32 & ARM64 / AArch64**) natively on PC.

Only the **ARM / AArch64 CPU** is emulated via Dynarmic JIT translation to x86_64. Everything else — Android OS interfaces, JNI, POSIX libc, OpenGL ES, VFS, and audio — **is not emulated; it is reimplemented natively**, following the same architectural philosophy as **Wine** (*Wine Is Not an Emulator*).

> [!WARNING]
> Experimental project (v0.0.1) under active development. Supports dual 32-bit (ARMv7) and 64-bit (AArch64) native game libraries, including Reflourished extra dependencies (`libRFLib.so` / `libRFLib64.so`). **Game assets and binaries are not included**: you must supply your own legally obtained `.so` and `.obb` files.

---

## 🆕 What's new in 0.3.6-alfa

- **Launcher 0.3.6 / engine M0.8.66.** Self-contained single-file launcher; no .NET 10 install required.
- **Mods tab with image cards.** Each mod shows a card with its image (`image` in `mod.json`, or `icon.png`/`image.png`/`cover.png`/`preview.png`).
- **Built-in Mod Menu** (folder `Mods\mod-menu`, created automatically). Toggle it per profile from its card; open it in-game with **F8**.
- **Mod Menu RESOURCES:** request coins/gems in a huge amount (99,999,999). Applied on next game start with a backup of `pp.dat`. It is a large spendable amount, not automatic infinity.
- **Gameplay cheats** (infinite sun, instant plants, zero cost, skip level, one-hit) are listed as PENDING: no verified hooks yet, no fake success.
- **External resource mods** can be imported with "Importar overlay local" and mounted per profile and game version; the OBB and save files are not modified.
- **Store (Plants tab):** buy plants (including premium) for 100 gems each, using the game's original confirmation and delivery; gems are deducted from the profile.
- **Logging v3:** SHA-256 seal in the footer and in each rotated part, VERIFY events, and `tools/log_verify.py`.
- **Launcher update dialog redesigned:** removed the web/GitHub search option; remaining options renumbered; fastest search runs automatically; background search asks via notification; if all fail, asks to use a third-party file with a virus warning subtitle.
- **Installer:** single-file installer, everything stays in the chosen folder under `Datos`; reinstall keeps data; no Windows registry entry.

### Known limits
- Arena, Battlez, events, real-money purchases and cloud save do not work (no EA servers).
- Tested games: 8.8.1 and 13.5.2.
- Not yet tested on other PCs.

---

## 🙏 Credits and collaborators

- **SrDicov** — upstream project PvZ-2-RE.
- **Claude** (Anthropic) — coding assistant.
- **Freebuff** — coding assistant.
- **OpenAI / ChatGPT** — coding assistant (credited; OpenAI is an organization, not added as a GitHub collaborator).
- **Anthropic** — credited.

GitHub collaborators invited: `claude`, `freebuff`, `anthropic`. `openai` could not be invited (organization account); credited here instead.

---

## 📖 What it is (and what it is NOT)

It is not a port of the game's C++ source code. It is a **compatibility layer and dynamic binary translator**:

- **Only CPU execution is emulated.** The game binaries are ARM32 or AArch64 machine code. Dynarmic JIT translates guest ARM instructions into host x86_64 instructions on the fly.
- **Android is NOT emulated: it is reimplemented.** When the game calls an Android or POSIX function (file opening, memory allocation, OpenGL ES rendering, OpenSL ES audio, JNI invocations), the call is caught by our native host C++ layer and executed using desktop APIs (SDL2, OpenGL 2.0 / GLAD, host POSIX/Win32 threads and files).

```text
┌─────────────────────────────────────────────────────────────┐
│   libPVZ2.so / libRFLib64.so  (ELF ARM32 / ARM64, untouched)│   ← Real Android game & mod binaries
└─────────────────────────────┬───────────────────────────────┘
                              │  ARM / AArch64 instructions
                              ▼
┌─────────────────────────────────────────────────────────────┐
│   Dynarmic  —  JIT ARM32 / AArch64 → x86_64                │   ← ONLY emulated component (CPU)
└─────────────────────────────┬───────────────────────────────┘
                              │  Android / POSIX symbol calls
                              ▼
┌─────────────────────────────────────────────────────────────┐
│   PvZ 2: RE Compatibility Layer (v0.0.1)                    │   ← NATIVE host reimplementation
│                                                             │      (Wine-style, no OS emulation)
│   • Fake JNIEnv & JavaVM      • libc / libm / libz / POSIX  │
│   • OpenGL ES → Desktop GL    • OpenSL ES → SDL2 Audio      │
│   • 32/64-bit GuestHeap       • VFS (host paths + OBB/RSB)  │
└─────────────────────────────┬───────────────────────────────┘
                              │  Host Desktop APIs
                              ▼
┌─────────────────────────────────────────────────────────────┐
│   Linux / Windows x86_64  ·  SDL2  ·  OpenGL (glad)         │
└─────────────────────────────────────────────────────────────┘
```

---

## 🧩 Architecture & Project Directory Structure

The repository is structured around clear separation of responsibilities:

```text
PvZ-2-RE/
├── CMakeLists.txt           ← Root CMake build configuration (PvZ-2-RE v0.0.1)
├── compile.sh               ← Automated Linux build and asset helper script
├── compile.bat              ← Automated Windows (MinGW) build script
├── .gitignore               ← Excludes temporary files, reverse-engineering dumps, and game assets
└── pvz2native/              ← Main C++ source tree
    ├── include/pvz2native/  ← Public header declarations for all subsystem modules
    └── src/
        ├── elf32/           ← ARM32 ELF loader (relocations, DT_NEEDED, .init_array for 32-bit)
        ├── elf64/           ← AArch64 ELF loader (64-bit relocations, R_AARCH64_RELATIVE, .init_array)
        ├── runtime/         ← Guest runtime infrastructure:
        │   ├── dynarmic_config.cpp     ← ARM32 JIT configuration, memory maps & callbacks
        │   ├── dynarmic_config64.cpp   ← AArch64 JIT configuration & 64-bit runtime setup
        │   ├── guest_heap.cpp          ← Dedicated page-aligned guest memory allocator
        │   └── guest_runtime.cpp       ← CPU slice scheduling, thread management & signals
        ├── dependencies/    ← Native Android/POSIX library reimplementations:
        │   ├── libc_stdio.cpp          ← c_fopen, c_fclose, file token table & VFS translation
        │   ├── libc_unistd.cpp         ← c_open, c_read, c_lseek, error errno mapping
        │   ├── libc_time.cpp           ← strftime, strftime_l, gettimeofday, clock shims
        │   ├── libc_wchar.cpp          ← Multibyte & wide-char conversion (mbsrtowcs, mbstowcs)
        │   ├── libc_misc.cpp           ← Signal handling (SIGRTMIN+6 / Signal 34 interception)
        │   ├── libopensles.cpp         ← OpenSL ES audio mock & fallback handling
        │   ├── libgles.cpp             ← OpenGL ES 2.0 translation to desktop OpenGL
        │   └── vfs.cpp                 ← Virtual Filesystem (path translation & OBB/RSB reading)
        ├── dex/             ← Java Virtual Machine & JNI compatibility layer:
        │   ├── jni_env.cpp             ← Fake JNIEnv, local/global reference tables, JavaVM
        │   └── hooks/                  ← Per-class Java method hooks:
        │       ├── framework_activity.cpp  ← PvZ2GameActivity & SexyAppFrameworkActivity OBB hooks
        │       ├── android_game_app.cpp    ← Device model ("PvZ 2: RE PC"), OS version & UUID shims
        │       └── purchase_driver.cpp     ← Billing and store verification mocks
        ├── engine/          ← Game engine lifecycle management (boot, pause, resume, loop)
        ├── game/            ← Version-specific symbol addresses & patch tables (symbols.cpp)
        ├── config.cpp       ← Parser & default writer for config.ini (v0.0.1)
        └── main.c           ← SDL2 window creation, event pump & frame presentation
```

---

## 🎮 Supported Game Versions & Architectures

The engine automatically detects the game binary fingerprint and supports dual architectures:

| Version / Mod | Architecture | Key Libraries | Status |
| --- | --- | --- | --- |
| **PvZ 2 Reflourished (1.4.2+)** | **ARM64 (AArch64)** | `libPVZ2.so`, `libRFLib64.so` / `libRFLib.so`, `libNimble.so` | 🟢 Constructors & Lifecycle Ready |
| **PvZ 2 Android (1.6.10 / 4.5.2)** | **ARM32 (ARMv7)** | `libPVZ2.so` | 🟢 Boots to menu |

---

## ⚙️ Requirements

- **OS:** Linux x86_64 or Windows 10/11 x64
- **Compiler:** GCC 11+, Clang 13+, or MSVC 2022 (C++20 required)
- **Build System:** CMake 3.1+
- **Graphics:** GPU supporting OpenGL 2.0+
- **Assets:** Your own legally dumped `libPVZ2.so` (and optional mod `.so` files) and `.obb` asset file.

---

## 🔨 Building

### Linux (Recommended)
```bash
# Quick build with automatic job count
./compile.sh --release

# Or manually using CMake
mkdir -p build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
cmake --build . -j$(nproc)
```

The compiled binary will be located at `build/pvz2native/pvz2native`.

### Windows (MinGW-w64)
```bat
compile.bat
```

---

## ▶️ Running & Configuration

1. Create a `lib/` directory next to the executable and copy your `.so` and `.obb` files into it:
   ```text
   build/pvz2native/
   ├── pvz2native
   ├── config.ini            (created automatically on first launch)
   └── lib/
       ├── libPVZ2.so
       ├── libRFLib64.so     (optional, for Reflourished 64-bit)
       └── main.obb          (renamed or specified in config.ini)
   ```
2. Launch `./pvz2native`.
3. Configure custom paths or logging flags in `config.ini`:
   ```ini
   ; PvZ 2: RE (v0.0.1) configuration.
   [paths]
   so  = lib/libPVZ2.so
   obb = lib/main.obb

   [log]
   verbose = true
   trace   = false
   ```

---

## 📜 License & Legal Disclaimer

Code in this repository is licensed under the **MIT License**.

**Plants vs. Zombies 2** is a trademark and copyright of **Electronic Arts / PopCap Games**. **PvZ 2 Reflourished** is a community modification. This project **does not distribute, include, or promote piracy of any copyrighted game assets or binaries**. Its sole purpose is technical research into ARM/AArch64 dynamic recompilation, POSIX/Android ABI translation, and compatibility layers.
