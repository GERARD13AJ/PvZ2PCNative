# PvZ 2: RE

📖 **Español** · [English](README.md)

**PvZ 2: RE (`PvZ-2-RE` v0.0.1)** ejecuta las librerías nativas reales de *Plants vs. Zombies 2* y **PvZ 2 Reflourished** para Android (`libPVZ2.so`, `libRFLib.so`, en arquitecturas **ARM32 y ARM64 / AArch64**) de forma nativa en PC.

Lo único que se emula es el procesador **ARM / AArch64** mediante traducción JIT en tiempo real a x86_64 usando Dynarmic. Todo lo demás —interfaces del sistema Android, JNI, POSIX libc, OpenGL ES, VFS y audio— **no se emula; se reimplementa de manera nativa**, siguiendo la misma filosofía arquitectónica de **Wine** (*Wine Is Not an Emulator*).

> [!WARNING]
> Proyecto experimental (v0.0.1) en desarrollo activo. Soporta librerías nativas del juego en 32 bits (ARMv7) y 64 bits (AArch64), incluyendo dependencias de Reflourished (`libRFLib.so` / `libRFLib64.so`). **No se incluyen los activos ni binarios del juego**: debes aportar tus propios archivos `.so` y `.obb` obtenidos legalmente.

---

## 📖 Qué es (y qué NO es)

No es un port del código fuente en C++ del juego. Es una **capa de compatibilidad y traductor binario dinámico**:

- **Solo la CPU se emula.** Los binarios del juego son código máquina ARM32 o AArch64. Dynarmic JIT traduce las instrucciones ARM del huésped a instrucciones x86_64 del anfitrión sobre la marcha.
- **Android NO se emula: se reimplementa.** Cuando el juego llama a una función de Android o POSIX (apertura de archivos, asignación de memoria, renderizado OpenGL ES, audio OpenSL ES, llamadas JNI), la llamada es capturada por nuestra capa nativa en C++ y resuelta con APIs de escritorio (SDL2, OpenGL 2.0 / GLAD, hilos y sistema de archivos POSIX/Win32).

```text
┌─────────────────────────────────────────────────────────────┐
│   libPVZ2.so / libRFLib64.so  (ELF ARM32 / ARM64, intactos) │   ← Binarios reales del juego y mod
└─────────────────────────────┬───────────────────────────────┘
                              │  Instrucciones ARM / AArch64
                              ▼
┌─────────────────────────────────────────────────────────────┐
│   Dynarmic  —  JIT ARM32 / AArch64 → x86_64                │   ← ÚNICO componente emulado (CPU)
└─────────────────────────────┬───────────────────────────────┘
                              │  Llamadas a símbolos Android/POSIX
                              ▼
┌─────────────────────────────────────────────────────────────┐
│   Capa de Compatibilidad PvZ 2: RE (v0.0.1)                 │   ← Reimplementación nativa
│                                                             │      (estilo Wine, sin emular SO)
│   • JNIEnv y JavaVM simulados • libc / libm / libz / POSIX  │
│   • OpenGL ES → OpenGL PC     • OpenSL ES → Audio SDL2      │
│   • GuestHeap de 32/64 bits   • VFS (rutas PC + OBB/RSB)    │
└─────────────────────────────┬───────────────────────────────┘
                              │  APIs de Escritorio
                              ▼
┌─────────────────────────────────────────────────────────────┐
│   Linux / Windows x86_64  ·  SDL2  ·  OpenGL (glad)         │
└─────────────────────────────────────────────────────────────┘
```

---

## 🧩 Arquitectura y Estructura del Proyecto

El repositorio está estructurado manteniendo una estricta separación de responsabilidades:

```text
PvZ-2-RE/
├── CMakeLists.txt           ← Configuración raíz de compilación CMake (PvZ-2-RE v0.0.1)
├── compile.sh               ← Script automatizado de compilación y recursos en Linux
├── compile.bat              ← Script de compilación en Windows (MinGW)
├── .gitignore               ← Excluye archivos temporales, volcados de ingeniería inversa y assets
└── pvz2native/              ← Árbol de código fuente principal en C++
    ├── include/pvz2native/  ← Cabeceras públicas de todos los subsistemas del motor
    └── src/
        ├── elf32/           ← Cargador ELF ARM32 (relocalizaciones, DT_NEEDED, .init_array)
        ├── elf64/           ← Cargador ELF AArch64 (relocalizaciones 64 bits, R_AARCH64_RELATIVE)
        ├── runtime/         ← Infraestructura del runtime virtual:
        │   ├── dynarmic_config.cpp     ← Configuración de JIT ARM32, mapas de memoria y callbacks
        │   ├── dynarmic_config64.cpp   ← Configuración de JIT AArch64 y setup de 64 bits
        │   ├── guest_heap.cpp          ← Asignador de memoria del huésped alineado a páginas
        │   └── guest_runtime.cpp       ← Planificación de slices de CPU, hilos y señales
        ├── dependencies/    ← Reimplementaciones de librerías nativas Android/POSIX:
        │   ├── libc_stdio.cpp          ← c_fopen, c_fclose, tabla de tokens y traducción VFS
        │   ├── libc_unistd.cpp         ← c_open, c_read, c_lseek, mapeo de códigos errno
        │   ├── libc_time.cpp           ← shims de strftime, strftime_l, gettimeofday y clock
        │   ├── libc_wchar.cpp          ← Conversión multibyte y caracteres anchos (mbsrtowcs)
        │   ├── libc_misc.cpp           ← Intercepción de señales (SIGRTMIN+6 / Señal 34)
        │   ├── libopensles.cpp         ← Mock de audio OpenSL ES y fallback controlado
        │   ├── libgles.cpp             ← Traducción de OpenGL ES 2.0 a OpenGL de escritorio
        │   └── vfs.cpp                 ← Sistema de archivos virtual (rutas y lectura de OBB/RSB)
        ├── dex/             ← Máquina virtual Java y capa de compatibilidad JNI:
        │   ├── jni_env.cpp             ← JNIEnv ficticio, tablas de referencias y JavaVM
        │   └── hooks/                  ← Hooks de métodos Java por clase:
        │       ├── framework_activity.cpp  ← Hooks de OBB en PvZ2GameActivity y base
        │       ├── android_game_app.cpp    ← Modelo ("PvZ 2: RE PC"), versión OS y UUID
        │       └── purchase_driver.cpp     ← Mocks de facturación y verificación de tienda
        ├── engine/          ← Gestión del ciclo de vida del juego (arranque, pausa, bucle)
        ├── game/            ← Direcciones de símbolos y tablas de parches (symbols.cpp)
        ├── config.cpp       ← Lector y generador de config.ini (v0.0.1)
        └── main.c           ← Creación de ventana SDL2, cola de eventos y bucle principal
```

---

## 🎮 Versiones y Arquitecturas Soportadas

El motor detecta automáticamente la huella binaria y soporta arquitecturas duales:

| Versión / Mod | Arquitectura | Librerías Clave | Estado |
| --- | --- | --- | --- |
| **PvZ 2 Reflourished (1.4.2+)** | **ARM64 (AArch64)** | `libPVZ2.so`, `libRFLib64.so` / `libRFLib.so`, `libNimble.so` | 🟢 Constructores y Ciclo de Vida Listos |
| **PvZ 2 Android (1.6.10 / 4.5.2)** | **ARM32 (ARMv7)** | `libPVZ2.so` | 🟢 Arranca al menú principal |

---

## ⚙️ Requisitos

- **Sistema Operativo:** Linux x86_64 o Windows 10/11 x64
- **Compilador:** GCC 11+, Clang 13+ o MSVC 2022 (con soporte C++20)
- **Sistema de Compilación:** CMake 3.1+
- **Gráficos:** GPU compatible con OpenGL 2.0 o superior
- **Archivos del juego:** Tu propia copia legal de `libPVZ2.so` (y `.so` de mods opcionales) junto con el archivo de activos `.obb`.

---

## 🔨 Compilación

### Linux (Recomendado)
```bash
# Compilación rápida usando todos los núcleos
./compile.sh --release

# O manualmente con CMake
mkdir -p build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
cmake --build . -j$(nproc)
```

El binario resultante se encontrará en `build/pvz2native/pvz2native`.

### Windows (MinGW-w64)
```bat
compile.bat
```

---

## ▶️ Ejecución y Configuración

1. Crea una carpeta `lib/` junto al ejecutable y coloca ahí tus archivos `.so` y `.obb`:
   ```text
   build/pvz2native/
   ├── pvz2native
   ├── config.ini            (generado automáticamente tras el primer inicio)
   └── lib/
       ├── libPVZ2.so
       ├── libRFLib64.so     (opcional, para Reflourished 64-bit)
       └── main.obb          (renombrado o especificado en config.ini)
   ```
2. Ejecuta `./pvz2native`.
3. Configura rutas personalizadas o flags de depuración en `config.ini`:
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

## 📜 Licencia y Aviso Legal

El código de este proyecto está distribuido bajo la **Licencia MIT**.

**Plants vs. Zombies 2** es una marca registrada y propiedad intelectual de **Electronic Arts / PopCap Games**. **PvZ 2 Reflourished** es una modificación comunitaria. Este proyecto **no distribuye, incluye ni fomenta la piratería de activos o binarios protegidos por derechos de autor**. Su finalidad es exclusivamente la investigación técnica en recompilación dinámica ARM/AArch64, traducción de ABIs POSIX/Android y capas de compatibilidad.
