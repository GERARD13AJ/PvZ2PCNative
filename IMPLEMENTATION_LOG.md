# Implementation log

## 2026-11-07 — Initial PC audit
- Connected to DESKTOP-DCB2B5V through the user's authorized Desktop Commander connection.
- OS: Windows 11 Pro build 26200, 64-bit.
- Motherboard: Gigabyte H510M H V2.
- CPU: Intel Core i5-10400F, 6 cores / 12 threads.
- GPU: NVIDIA GeForce RTX 3050, reported 4 GB VRAM.
- RAM: 15.9 GB detected.
- C: NTFS; approximately 21.9 GB free after the build.
- D: exFAT, approximately 298.9 GB free. Not selected for Visual Studio build output.
- Visual Studio Community 2022 installed (17.14.36616.10); MSVC 19.44.35219 x64.
- Windows SDK 10.0.26100.0; VS-bundled CMake 3.31.6 and Ninja 1.12.1.
- Git, Node.js 24.18.0 and Python 3.14.6 found.
- The compiler was not on the normal PowerShell PATH; the VS x64 compiler environment and direct compiler binary were verified.
- Found an unrelated, nearly empty Documents\GitHub\pvz-mod repository. It was not modified.

## 2026-11-07 — Source research and baseline
- Inspected OptiJuegos/PvZ2Native README, root CMake and game symbol table. Its CMake selects A32 only; README documents ARM32 and notes graphics/audio/input work as incomplete.
- Inspected SrDicov/PvZ-2-RE README, changelog, root CMake, MSVC batch file, A64 runtime source and ELF64 loader source.
- Confirmed PvZ-2-RE is a fork of PvZ2Native and its root CMake selects A32 and A64.
- Found the upstream compile-msvc.bat selects Win32/build-win32. That is incompatible with the required x64 host.
- Confirmed Dynarmic documentation lists A32/A64 guest support and x86-64/AArch64 host support.
- Reviewed TwinStar ToolKit docs for RTON, PTX, textures, RSG/RSB, manifests and other resource formats.
- PyVZ2 README declares GPL-3.0; no code from it has been incorporated.
- The level editor page exports JSON/RTON level data; it remains an external research reference.

## 2026-11-07 — Project setup
- User identified C:\Users\mark1\Desktop\pvz 2 = pc as the intended project directory.
- Verified it existed and contained zero child items before checkout.
- Checked out a shallow source baseline from SrDicov/PvZ-2-RE into that empty directory; preserved LICENSE and upstream documentation in README.upstream.md.
- Added AGENTS.md, PROJECT_SPEC.md, ROADMAP.md, ARCHITECTURE_DECISIONS.md, IMPLEMENTATION_LOG.md, TEST_REPORT.md and the project-level README.md.
- Added a local compile-msvc.bat targeting Visual Studio 2022 x64 and preserved the original as compile-msvc.upstream.bat.
- Added build-win64/ to .gitignore; generated build products do not appear in Git status.

## 2026-11-07 — Windows x64 portability and build
- Added Windows-only cursor dynamic-loading wrappers using LoadLibraryA/GetProcAddress/FreeLibrary while retaining the POSIX path on non-Windows platforms.
- Fixed the MSVC chrono conversion in libc_pthread.cpp with an explicit duration_cast.
- Added a minimal Windows ELF64 compatibility header defining only the ELF64 structures/constants used by the loader. Compile-time size checks protect ABI layout; Linux continues to include system elf.h.
- Added direct.h for the Windows _mkdir declaration in main.c.
- Configured CMake with Visual Studio 17 2022, generator platform x64, bundled Boost 1.84.0 and the Windows SDK.
- First builds exposed portability errors (chrono, POSIX dynamic loader headers, elf.h); these were corrected and rebuilt.
- Release x64 target pvz2native compiled successfully (MSBuild exit code 0).
- DUMPBIN verified PE machine 8664 (x64); initial executable size 7,316,480 bytes.
- Initial --help launch exposed missing z.dll. Added a Windows CMake post-build copy rule and explicit z.dll staging to compile-msvc.bat; staged the DLL in the current app output folder and verified --help returns exit code 0.
- Fixed batch quoting for the spaced project path by using pushd and relative CMake source/build paths. Full compile-msvc.bat completed successfully with CMake configure, Release build and z.dll staging.
- Added the APK/ELF package inspector. It now parses AndroidManifest.xml in binary or text XML form, reports package name/versionCode, hashes APK/native library/OBB data, and compares the OBB basename with the conventional main.<versionCode>.<package>.obb pattern without claiming the content pairing is verified.
- Added tools/android_manifest.py to parse binary Android XML and text manifests, including package name, versionCode and optional versionCodeMajor. The APK inspector now checks the expected conventional OBB filename without claiming content-level pairing.
- Expanded package inspector tests to 17; latest run passed 17/17.
- Added tools/mod_manager.py: manifest validation, profiles, dependency/conflict resolution, version gating, optional hash validation, deterministic load order, priority-based collision resolution, separate overlay generation and no-overwrite protection.
- Added mods/README.txt with the schema and CLI examples. The runtime does not yet mount staged overlays.
- Added 12 synthetic mod-manager tests, including a guard against overwriting the reserved overlay-manifest.json integrity record. The initial combined run exposed a fixture collision caused by the test helper assigning the same destination to all default mods; fixed the fixtures so only the dedicated collision test uses a shared target. Latest combined suite: 29/29 tests pass.
- No original APK/OBB or game binary has been supplied; real game boot and gameplay remain untested.

## 2026-11-07 — Safety and integrity audit
- Audited runtime import dispatch, JNI purchase hooks, version symbol tables and A64 thread support.
- Removed the fake Google Play purchase provider implementation. The replacement hook reports purchases unavailable and never manufactures SKU catalogues, payment receipts, signatures, tokens or FirePaymentComplete/FireDidRefresh callbacks.
- Removed emulate_iap from config and removed purchase/receipt patch offsets from GameSymbols.
- Replaced executable purchase patching with an explicit no-patch entry point; purchase verification remains untouched.
- Changed unknown A32 and A64 imports to halt guest execution with a symbol-specific log instead of returning zero and allowing invalid state to continue.
- Changed A64 pthread_create/join stubs to log unsupported operations. Thread creation returns 0 so the guest pthread shim reports EAGAIN rather than believing a thread started.
- Created pre-safety backups for all touched files; these backup suffixes are ignored by Git.
- Rebuilt Release x64 target after the integrity changes: MSBuild exit code 0, CMake post-build copied z.dll.
- Real APK/OBB still not supplied; no game runtime boot or play test performed.
- The inspector's OBB filename comparison is only a naming check. The actual expansion archive contents and release compatibility remain unverified until the user provides their files.


## 2026-11-07 — Profile-aware native configuration and launcher alpha
- Added native CLI parsing for --config <path>. The native runtime retains the executable-local config.ini default, but a launcher can now pass a per-session file. Unknown options, repeated --config, missing values and overlong config paths are rejected.
- Added [paths] userdata to the native configuration model and self-seeded INI. Its default is <exe folder>/userdata.
- Changed the VFS No_Backup redirection to use pvz2_config()->userdata_dir instead of a hard-coded userdata folder. The existing save path remains the independent store for prefs.dat.
- Rebuilt using compile-msvc.bat. CMake configure/generate and the Windows x64 Release build completed successfully; z.dll was staged beside the executable. The C4305 warning in the new argument parser was corrected before this successful build. Inherited CRT warnings remain.
- Verified native --help returns exit code 0 and prints --config; an unknown option prints an error and returns code 2.
- Created Launcher/Pvz2Pc.Launcher, a .NET 10 WPF application. The first alpha provides a local library, free-named profiles, archive/reactivate, local .so + OBB registration, ELF architecture/type check, SHA-256 hashes, hash revalidation on launch, profile/build-specific config generation, runtime selection and integrated Mods-folder detection.
- The launcher created %LOCALAPPDATA%\PVZ2PCNative\{Launcher,Mods,Profiles,Sessions} and persisted an initial profile in Launcher\state.json.
- dotnet build Launcher\Pvz2Pc.Launcher\Pvz2Pc.Launcher.csproj -c Release completed with 0 warnings and 0 errors.
- Started the WPF app using the generated .NET assembly; Windows reported its main window title as PVZ 2 PC Native Launcher and Responding=True.
- Important limitation: this is a launcher alpha, not a full game installer. It currently registers extracted local ELF + OBB files only; it does not inspect an APK signature or prove the OBB pairing. Mods are discovered in the folder but are not mounted by the native VFS. No real game files are present, so game boot and gameplay remain blocked.

## 2026-11-07 — Version catalogue, package import and shared builds
- Added a launcher catalogue with selected recent international (ROW) releases and engine-table reference builds 1.6.10 NA and 4.5.2 ROW. The catalogue distinguishes known native fingerprints from unknown/unverified releases; an entry does not mean local real-game boot has passed.
- Researched APKMirror and Uptodown as archive sources. The launcher opens the selected source page and watches the standard Downloads folder; it does not bypass provider download controls or scrape undocumented endpoints. If the browser saves elsewhere, a manual import picker remains available.
- Added APK/XAPK/APKM/ZIP import. It inspects nested APKs without extracting the whole archive, parses AndroidManifest.xml, checks package name and versionCode, extracts ARM32/ARM64 libPVZ2.so, prefers ARM32 when both are available, and requires a matching OBB filename.
- Added bounded archive, manifest and entry sizes, staging directories, SHA-256 calculation and content-keyed shared storage. Identical runtime .so + OBB content reuses the existing global folder rather than duplicating game files for each profile.
- Added a per-profile PreferredBuildId. Each profile can select a different version; preferences and No_Backup data still use separate profile/version paths.
- Pinned the published APKMirror SHA-256 of the exact 13.5.2 bundle. The importer rejects a package whose complete-file hash differs from that published value.
- Added synthetic import smoke tests covering XAPK inspection, manifest parsing, ARM32 ELF extraction, matching OBB, standalone APK + external OBB, deduplication and rejection of a bad published SHA-256. Test fixtures are synthetic and do not prove real PvZ2 compatibility.
- Fixed a temporary staging-directory leak discovered by the deduplication smoke test.
- WPF launcher compiled successfully with .NET SDK 10.0.402: 0 warnings and 0 errors. The launcher process opened and Windows reported its main window Responding=True.
- Current profiles are launcher-local save slots, not EA accounts; no in-game profile menu or online login has been added. Runtime config remains network=none.
- Android signing-certificate verification and antivirus scanning are not implemented. A source-page click does not prove the actual origin of a file detected in Downloads. Real game files and real gameplay remain absent/unverified.


## 2026-11-07 — APKPure direct package, real 13.5.2 import and native diagnosis
- Confirmed APKPure's ROW XAPK endpoint from the user's Windows PC. A HEAD request returned HTTPS 302 to data.winudf.com and an application/octet-stream with Content-Length 1,001,915,936 bytes; no browser process or browser permission was needed.
- Downloaded the actual Plants vs Zombies 2 13.5.2 ROW XAPK to %LOCALAPPDATA%\PVZ2PCNative\Downloads. The completed file size was 1,001,915,936 bytes and its SHA-256 matched APKPure's published digest baf8956da089acd4eb658aff146360c8e2e2e496ca3bcb905c11eff8c5ce56c1.
- The archive contains com.ea.game.pvz2_row.apk and main.1064.com.ea.game.pvz2_row.obb. The APK advertises ARM32 native library. The actual importer extracted 43,997,528-byte libPVZ2.so and 935,854,080-byte OBB; their SHA-256 values were recorded. This was a real package import using PackageArchiveImporter, not a synthetic fixture.
- Added DirectPackageDownloader.cs and a catalogue-pinned direct-download entry for 13.5.2 only. It uses HTTPS HttpClient redirects, allows the observed APKPure CDN host, validates expected size and published whole-package SHA-256, deletes partial files on failure, and does not open a browser. The WPF project compiled with 0 warnings and 0 errors. The UI click-path has not yet been exercised end-to-end.
- Registered the 13.5.2 build in the local launcher state for profile Jugador 1. The shared GameVersions content key is cac41c9be6a788c85e2790034fcdc2ebcfe77ed938fd491a5e082adaed176a5b. Per-profile save paths remain separate. This is only a launcher library registration.
- Rebuilt the native Windows x64 executable successfully after removing invalid GUI-subsystem CRT stream redirection. The launcher now captures both native stdout and stderr to each session's runtime.log.
- Real runtime probe with the 13.5.2 files: SDL window/GL context initialisation passed; NVIDIA RTX 3050 OpenGL 4.6 and GPU check passed; ELF32 ARM shared object loaded into guest address space (42 MB image, 184 imports); version detection then correctly rejected it because no matching kVersions fingerprint exists.
- Additional diagnostic: the 13.5.2 library uses GNU hash and has no DT_HASH. Current ELF32 loader logs that its exports are invisible to symbol lookup. GNU hash support is required before JNI/native export lookup can be trusted.
- Confirmed no playable menu, level, audio, controls or save I/O was reached. Native process exited after unknown-version rejection. 13.5.2 must not be labelled compatible yet.
- Final existing Python suite: 29/29 tests passed (0.230s); native --help exit code 0. These are inspector/mod-manager tests, not game-play tests.
- Version distinctions retained: 1.6.10 table entry is NA; 4.5.2 is ROW; 9.6.1 is Reflourished, not original ROW. The first ROW archive candidate 1.4.244592 has no engine symbol entry. Only 13.5.2 has a currently pinned direct-download URL/hash/size; historic downloads remain disabled until individually verified.
- Security limitation: whole-file SHA-256 proves equality to APKPure's published digest, not EA's cryptographic signing certificate or malware-free status. No independent EA signer verification or antivirus scan exists yet.


## 2026-11-07 — Carpeta de pruebas del usuario y registro global segmentado
- Creada PRUEBAS_USUARIO_PVZ2PC en la raíz del repositorio para reunir el material que el usuario necesita probar: Launcher, Runtime, Compiladores, Pruebas e Informes.
- Publicado el launcher WPF como aplicación autónoma Windows x64 mediante .NET 10 (dotnet publish -c Release -r win-x64 --self-contained true). Publicación terminada con código 0.
- Ejecutado el launcher publicado desde la carpeta de pruebas: ventana PVZ 2 PC Native Launcher, Responding=True. El proceso de comprobación se cerró al terminar el smoke test.
- Copiados pvz2native.exe y z.dll a Runtime. SHA-256 de ambos ficheros coincide exactamente con el ejecutable y DLL de la carpeta Release del proyecto.
- Verificado el launcher también desde Abrir_Launcher.bat; el proceso mostró su ventana y se cerró al finalizar la comprobación.
- Verificado Registrar_Actividad.bat: registra un mensaje de prueba en el log global.
- Creado tools/project-log.ps1 y REGISTRAR_LOG.bat. El registro común usa JSONL, fecha UTC/local, nivel, componente, evento y sesión; bloquea escrituras concurrentes mediante mutex; divide mensajes largos en bloques de 7.000 caracteres; rota antes de superar 5 MiB por segmento; conserva todos los segmentos sin borrado automático.
- Probada la rotación con límite temporal de 256 KiB para comprobar el mecanismo; se archivó PROYECTO_000001.log y continuó PROYECTO_ACTUAL.log. El límite operativo predeterminado sigue siendo 5 MiB.
- Añadidos scripts de apertura, compilación y verificación en Compiladores, además de instrucciones y lista de pruebas manuales.
- Comprobación de herramientas: MSVC C/C++ x64, Linker, MSBuild, Visual Studio DevCmd, CMake 3.31.6, Ninja 1.12.1, Windows SDK 10.0.26100, .NET SDK 10.0.402, Python 3.14.6 y Git localizados.
- Suite Python: 29/29 tests correctos. Runtime incluido: --help devuelve 0 y una opción desconocida devuelve 2.
- Validación de integridad: libPVZ2.so, OBB 13.5.2, libNimble.so y libc++_shared.so mantienen sus tamaños y SHA-256 registrados.
- Se detectó un proceso nativo previo todavía abierto con una ruta de configuración de sesión; no se terminó ni se modificó para no cerrar una sesión existente.
- La ejecución completa de Plants vs. Zombies 2 13.5.2 continúa bloqueada en towupper_l; no se ha alcanzado el menú ni se ha probado gameplay.
- No se creó una carpeta Compartir. La política de versiones reserva 1.0.0 para el primer estado jugable demostrado.


## 2026-11-07 — Integración del registro global con sesiones nativas
- Se revisó el punto del launcher WPF que captura stdout/stderr del runtime en runtime.log por sesión.
- Se añadió búsqueda del registrador global desde el directorio de la aplicación publicada, recorriendo ancestros hasta encontrar tools/project-log.ps1.
- El launcher registra SESSION_START con PID, perfil, build, ejecutable y config al iniciar el runtime.
- Al terminar el proceso, cierra runtime.log, importa la salida completa al registro global y guarda SESSION_END con el código de salida. La importación se hace fuera del hilo UI, tras terminar la sesión; no es en directo.
- Se optimizó Action IMPORT del logger para agrupar las líneas en bloques de hasta aproximadamente 7.000 caracteres y reducir aperturas del archivo por línea.
- Se probó la nueva importación agrupada con un archivo de 1.000 líneas; terminó con IMPORT_SELF_TEST_PASS.
- El launcher WPF se publicó otra vez en Release autónomo Windows x64 mediante Compilar_Launcher.bat; código 0 tras el cambio del código C#.
- Probar_Todo.bat volvió a finalizar con código 0: herramientas PASS, launcher PASS, runtime CLI PASS, 29 tests Python PASS, hashes de 13.5.2 y dependencias PASS. El juego sigue BLOCKED en towupper_l.
- La importación global de una sesión real del juego aún no puede validarse porque el juego no llega al menú ni a una sesión jugable.


## 2026-11-07 — 13.5.2 native compatibility investigation (runtime rebuild)

- Rebuilt the x64 native runtime after adding Android Bionic locale-suffixed wide-character imports, `__vsnprintf_chk`, per-library constructor/JNI_OnLoad sequencing, and a local fake Nimble Log object for offline startup. Incremental CMake/MSBuild build completed with `BUILD_EXIT=0`.
- Verified `libNimble.so` now runs its `JNI_OnLoad` after its own constructors and returns `JNI_VERSION_1_6` before dependent `libPVZ2.so` initialisation.
- Re-ran the internal constructor/JNI probe. It advanced beyond earlier missing Unicode/stdio imports and the previous null JavaVM call. The latest trace still stopped producing progress during the final `libPVZ2.so` constructor sequence; the process became non-responsive and was stopped. The probe does not start the game lifecycle.
- The normal launch path was separately tested with the real 13.5.2 config. SDL/OpenGL and NVIDIA RTX 3050 detection succeed; ELF32 loads 11,767 GNU-hash symbols, maps three modules and reports 482 imports. The strict version detector then rejects the library because it matches none of the known entries in `kVersions`, and the process exits with code 1. No unsupported offsets were substituted.
- Copied the newly built `pvz2native.exe` and `z.dll` to `PRUEBAS_USUARIO_PVZ2PC\\Runtime`; source/package SHA-256 values match exactly: EXE `198AFC4E67B2FCA866B9AA7E5CCB93A113DD4A1F371D4953E9859C7AEBE51B77`, z.dll `4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE`.
- Updated the user-facing status, manual test list and verification script so the current blocker is the missing verified 13.5.2 fingerprint/JNI table and incomplete constructors, not the previously fixed `towupper_l` import.
- Re-ran the user folder verification: compiler tools PASS; WPF launcher window PASS; packaged runtime help PASS; invalid argument handling PASS; local file integrity PASS; Python suite PASS (29/29). The report correctly marks real game boot/menu/gameplay as BLOCKED and the build as NOT 1.0.0.
- Overall: still NOT PLAYABLE. Remaining work is to derive and independently validate the exact 13.5.2 native lifecycle/JNI/surface/render entries, complete constructors and JNI, then verify a real menu, resource reads, controls, graphics, audio, saves and a playable session.


## 2026-11-07 — Continuidad y diagnóstico JNI/constructores: actualización nocturna
- Se leyó el archivo de continuidad del usuario 1- LEER INPORTANTE.md. Se respetó su propósito: guía para orientar los siguientes chats, no un archivo ejecutable ni un recurso que haya que implementar.
- Se inspeccionó REGISTROS DE PROJECTO. Los cinco archivos originales estaban vacíos (0 bytes). Se corrigieron tres nombres mal escritos y se crearon documentos de entrada, progreso, errores, prioridades, recordatorios e historial.
- Revisión Java de EA Nimble 13.5.2: Log.getComponent() devuelve com/ea/nimble/ILog, no una instancia de Log. Se corrigió el hook para devolver un objeto ILog estable compartido por GuestRuntime.
- Se añadió a GuestRuntime el almacenamiento del singleton ILog y el método get_or_create_nimble_log(). Se añadieron hooks locales para los métodos ILog utilizados durante el arranque.
- En dynarmic_config.cpp se amplió el diagnóstico de constructores: muestreo del PC principal y de hilos, corte de JIT reducido al habilitar pc_sample, registro de ticks del trabajador y salida inmediata de líneas críticas. La instrumentación permanece condicionada al modo de diagnóstico; el lanzamiento normal no la activa.
- La sonda jni_probe_main_tick.stdout.log registra el retorno de libPVZ2.so .init_array[1195]. No demuestra el retorno de los índices 1196–1202 ni la finalización del JNI_OnLoad principal.
- El trabajador tid=2 repite una rutina periódica de espera temporizada. El muestreo no demuestra que este trabajador sea la causa del bloqueo del hilo principal.
- El último registro del hilo principal fue tid=1 sample=467968, PC=0x00001004. Después se registraron ticks del trabajador pero no una finalización global. Se detuvo manualmente la sonda para no dejar un proceso consumiendo recursos.
- Se corrigieron los tipos pasados a printf para imprimir registros ARM32 de 32 bits con formatos %x de forma coherente. La compilación final sigue generando avisos C4244 en otras conversiones de anchura que deben revisarse individualmente.
- Compilación final: CMake/MSBuild Release x64, BUILD_EXIT=0.
- Runtime sincronizado en PRUEBAS_USUARIO_PVZ2PC/Runtime: SHA-256 pvz2native.exe = 8CA1C901F893FA991C7F02BF0E5A3C56B64FC1C8C15633E26DB98C2215C5E50F; SHA-256 z.dll = 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE. Ambos hashes de origen y copia coinciden.
- Prueba del runtime empaquetado: --help devuelve código 0.
- Se comprobó que no había ningún proceso pvz2native.exe activo al cerrar la actualización.
- No se modificó kVersions, no se añadieron offsets inventados y no se declaró 13.5.2 jugable.


## 2026-11-08 — Reentrant callback stacks and completed 13.5.2 JNI preflight

- Inspected the exact 13.5.2 ARM32 libPVZ2.so and disassembled the callback chain around init_array[1196].
- Identified a nested guest-stack alias: nested callbacks received the same SP while their parent callback was suspended, allowing a child callback to overwrite the parent's saved FP/LR/locals.
- Updated Pvz2Env::hook_call_guest to reserve 8 independent 128 KiB guest-stack slices per host thread; depth selects a separate SP and over-depth calls fail loudly with a diagnostic.
- Bound the thread-local reusable nested callback JIT to its owning GuestRuntime; reset it when a different runtime/session is encountered.
- Kept the depth-0 reusable JIT optimization; deeper/reentrant callbacks use an independent GuestThreadCtx.
- Earlier change in the same diagnostic effort: pthread_once uses std::call_once and CRYPTO_THREAD_run_once is registered with the OpenSSL once semantics.
- Updated the JNI probe cleanup to call audio::shutdown() and join_leftover_guest_threads() before releasing the main JIT, detaching the session image, freeing the ELF and destroying GuestRuntime.
- Release x64 build via compile-msvc.bat: BUILD SUCCESSFUL, exit code 0.
- Runtime staged in PRUEBAS_USUARIO_PVZ2PC/Runtime. SHA-256 exe Release/runtime: 09358FE6353D9685B347DAE1F5C661C6CB695FD80C1DB44962462E5E8D89F6A4. SHA-256 z.dll Release/runtime: 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE. Both pairs match.
- Runtime --help returned exit 0.
- Probe jni_probe_final_cleanup.stdout.log: libPVZ2.so .init_array[1196]..[1201] returned; JNI_OnLoad [libPVZ2.so] returned 0x00010004; 15 native methods registered; safe-before-version-specific-startup marker; PROBE_EXIT=0.
- The log also observes guest tid=2 starting at 0x0221a20c and cycling through 0x022a2274–0x022a2358. Its exact subsystem/routine and individual completion remain unverified; no [thread 2] finished marker appears.
- No pvz2native.exe process remains after the probe. C4244 integer-conversion warnings remain; they were not suppressed.
- This is a successful constructors/JNI preflight, not a normal game boot or gameplay test. Version 13.5.2 still lacks a validated kVersions fingerprint/lifecycle table.


## 2026-11-08 — tid=2 identity instrumentation

- Extended the guest \`pthread_create\` import handler to log the caller LR, attributes, start routine, argument pointer and the first eight 32-bit words of the argument block. The create semantics and return value were not changed.
- Added an explicit \`fflush(stdout)\` after the guest-thread completion record so the final marker is not lost to buffering.
- Rebuilt Release x64 successfully and synchronized \`pvz2native.exe\` and \`z.dll\` into the user test Runtime.
- SHA-256 EXE (Release and Runtime): \`812EDF7FE623E74100EFC1E9438F53D6ABC8B671E7BA7CC1A67EFEB3BC702118\`. SHA-256 z.dll (Release and Runtime): \`4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE\`.
- Runtime \`--help\`: exit 0. \`git diff --check\`: passed.
- The new probe captured tid=2 creation in constructor 1161 and the callable/context pair. PLT relocation mapping identifies its mutex, condition-variable, clock and pthread-exit helpers; details are in \`ANALISIS_TID2_2026-11-08.md\`.
- The run reached constructor returns 1196–1201, JNI_OnLoad 0x00010004 and 15 registered natives, then remained in cleanup with the worker still waiting. The exact probe process was verified and manually stopped; the appended \`PROBE_EXIT=-1\` is not a guest crash result.
- Python tools unit tests were rerun after these diagnostic source edits: 29/29 passed.


## 2026-11-08 — pthread detached semantics and clean JNI preflight

- Confirmed the exact guest sequence in constructor 1161: pthread_attr_init, pthread_attr_setstacksize(0x10000), pthread_attr_setdetachstate(1), pthread_create, pthread_attr_destroy. PLT slot 260 is pthread_attr_setdetachstate.
- Root cause of previous probe shutdown wait: libc_pthread.cpp registered pthread_attr_setdetachstate as c_ok and c_create ignored the attr pointer, so a guest detached worker was incorrectly retained as joinable in GuestRuntime.
- Added per-runtime guest pthread attr detachstate tracking; attr_init defaults joinable, setdetachstate validates/stores 0 or 1, attr_destroy clears the state, and pthread_create detaches the host std::thread when requested. pthread_detach uses the same helper. Worker completion removes transient detached bookkeeping without leaving stale join results.
- Probe-only session branch now shuts down host audio, flushes diagnostics and uses std::_Exit; it does not free the ELF/runtime under a process-lifetime detached worker. This does not alter the normal game session path.
- Release x64 build: BUILD SUCCESSFUL, exit 0. Release and Runtime EXE SHA-256 match: F4F877AFF422EE7DB24616AA0FC148BAF30A... (full value can be recovered with Get-FileHash; copies match). z.dll hashes match at 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE.
- Packaged Runtime --help: exit 0. Python tooling tests: 29/29. git diff --check: exit 0.
- jni_probe_detach_fixed.stdout.log: detach=1, detached guest tid=2, constructors 1196–1201 returned, JNI_OnLoad 0x00010004, 15 native methods, safe-preflight marker, process exit 0 after 38.30 s. No lingering pvz2native.exe.
- The guest worker's own [thread 2] finished marker is absent. Process-level clean exit is proven; individual worker shutdown and normal game-session lifetime remain to validate.


## 2026-11-08 — M0.8.5 dependency coverage and normal boot test

- Backed up `libc_stdio.cpp`, `libc_stdlib.cpp` and `libm.cpp` under `PRUEBAS_USUARIO_PVZ2PC/Informes/SourceBackups/M0.8.5` before edits.
- Registered Bionic `strtoll_l` and `strtoull_l` through the existing 64-bit conversion handlers; ignored only the `locale_t` argument because the current guest locale layer exposes C locale only.
- Added `sincosf` using the ARM32 softfp core-register ABI and bounds-checked output pointers.
- Added Bionic fortified `__vsprintf_chk`, including object-size and guest-memory-range checks; overflow halts explicitly.
- Compiled with `compile-msvc.bat`. Release EXE SHA-256 `EF31FE6682F5E5628615C2213A0427B07B8E5FBA136F583C9F3044D2FCA0EAEC`; z.dll SHA-256 `4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE`.
- CLI smoke tests: `--help` exit 0; unknown option exit 2. Python tooling suite: 29/29.
- Staged a copy into `Runtime/M085` and used a separate `M085Preflight` profile with persistence disabled.
- Normal 13.5.2 startup: 1,202 libPVZ2 constructors returned; JNI_OnLoad 0x00010004; GameAppInitialize and application lifecycle callbacks ran; OBB indexer found 9,425 files across 2,666 RSGs (25 skipped); SDL window reached title `PvZ 2: RE - 59 FPS` and frame callback count exceeded 1,500.
- Captured PrintWindow image: client area black. GL logs show 0/9 non-black final composite samples and non-finite screenMatrix uploads. Native_onDrawFrame[1] reported an SP imbalance of 162 words; four null guest function-pointer call sites were logged.
- The same run logged an unresolved ASSET:main.pak lookup, snapshot2.dat.tmp open failure and Player profiles SavePackage failure. libc_misc.cpp still refuses mmap with MAP_FAILED/ENOMEM by design; its relevance to this version remains unproven.
- No game assets were modified and no online purchase/network verification was bypassed. The test process was stopped after evidence capture; no pvz2native process remains.

**Current interpretation:** the M0.8.5 dependency changes compile and permit the real game to advance into its frame loop. Graphics/scene initialization is not yet correct; no menu or playable level has been demonstrated.
## 2026-11-08 — M0.8.6, M0.8.7 y M0.8.8

### M0.8.6 — userdata y muestras RGBA
- Se guardaron backups de vfs.cpp, libc_unistd.cpp y libgles.cpp en SourceBackups/M0.8.6.
- vfs::translate sustituye el componente No_Backup completo (incluido ./) por userdata_dir y conserva el sufijo relativo; se evita generar rutas inválidas ./C:/....
- libc_unistd.cpp:c_mkdir propaga errores y verifica que el destino sea realmente un directorio.
- Las sondas GL imprimen nueve muestras RGBA de la superficie FBO y del framebuffer de ventana, además de GL_READ_BUFFER.
- Build Release correcto y binarios Release/Runtime sincronizados. No conservo aquí el SHA-256 completo del EXE M0.8.6; no se debe interpretar el prefijo abreviado como hash íntegro. z.dll SHA-256 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE. --help 0; argumento inválido 2; Python 29/29; diff-check 0.
- normal_boot_1352_m086.stdout.log confirma snapshot2.dat.tmp -> OK en perfil M086 aislado. No demuestra serialización y relectura completa tras reiniciar.
- La ventana sigue negra; screenMatrix no finita, SP de frame 1 desviado y cuatro call sites nulos siguen presentes.

### M0.8.7 — callback HTTP offline para ROW 13.5.2
- La tabla AndroidHttpTransaction del ELF 13.5.2 contiene HttpTransactionError(J)V en offset 0x021B0640. Se comprobó mediante R_ARM_RELATIVE y desensamblado ARM32.
- Se añadió jni_native.http_transaction_error = 0x021B0640 solo a 13.5.2-row-arm32. La función encola el error en la cola del motor; no simula HTTP 200 ni facturación.
- Backup de symbols.cpp en SourceBackups/M0.8.6/symbols.cpp.pre-http1352.bak.
- Build Release correcto. EXE D300B992F262E86AC49D9DE80B62E31316EEF51C4AE238CE8EA9A0CE2207856A; z.dll 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE. CLI 0/2; Python 29/29.
- M087 registra dos llamadas a HttpTransactionError. snapshot2.dat.tmp y global_save_data.hash abren OK en perfiles de prueba. No demuestra una descarga online ni persistencia completa.
- M087GLProbe compila un fragment shader magenta constante, pero el framebuffer final queda 0/9 no negro (RGBA 0,0,0,0). El fallo no se explica únicamente por muestreo de textura; la causa de rasterización/destino sigue abierta.

### M0.8.8 — instrumentación del framebuffer
- main.c mide el píxel central tras el clear del host y tras el frame invitado; registra FBO, draw/read buffer, viewport, clear color, máscara y RGBA. Solo se activa con los switches GL de diagnóstico y durante los dos primeros frames.
- libgles.cpp consulta sin alterar alpha test/ref, logic op, polygon mode, multisampling, sample coverage/invert, framebuffer sRGB, depth clamp, clip planes, buffers y clear color.
- Build Release x64 correcto. EXE Release/Runtime F8FB3B38742563B95B010690A487EA78CF41FAB2FE426960F2FD748A9E28D235; z.dll Release/Runtime 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE.
- --help 0; argumento inválido 2; Python 29/29; git diff --check 0.
- Runtime/M088 creado con config.m088gl.ini, perfil M088GLProbe, persist_saves=0, debug_clear=1 y flat_fragment=1.
- La validación visual de M088 no se ejecutó: se detectó otra instancia M086 activa desde timeout.exe, PID 44708, config.m086.ini. No se cerró porque no se confirmó su propiedad y no se ejecutaron dos runtimes a la vez.
- Estado global: NO JUGABLE.
## 2026-11-08 — M0.8.8 A/B de shader y M0.8.9 fragment_probe

M088GLProbe, con el mismo EXE M088 y perfil aislado: flat_fragment=1 escribe 9/9 muestras magenta (255,0,255,255) en GL_BACK. M088OriginalProbe, mismos buffers, viewport y estados GL pero flat_fragment=0: 0/9 muestras no negras (0,0,0,255). El clear host es correcto. Alpha test, logic op, wireframe, sample coverage, framebuffer sRGB, depth clamp y clip planes están desactivados. Esto demuestra que el destino/backbuffer y el rasterizado pueden escribir; el fallo está en el shader original o sus entradas (textura, UV, color varying, alpha/premultiplicación). No se ha identificado cuál es exactamente.

El frame 1 sigue con Null Call LR 0x2334271, SP 162 palabras por debajo del esperado; tras el halt se observa FBO 1 enlazado y el ciclo normal no ha vuelto a FBO 0. Permanecen los otros tres Null Calls. Los procesos M088 iniciados aquí (3012 y 20904) fueron detenidos después de guardar sus logs, con salida confirmada.

M0.8.9 añade [gl] fragment_probe (0 original, 1 textura cruda, 2 color varying, 3 texture*color sin premultiplicar, 4 gradiente UV). Se mantiene flat_fragment como prueba magenta, con prioridad. La sonda solo afecta al shader compuesto identificado por texVarying0, colorVarying y sampler2D tex; otros fragment shaders quedan intactos.

Backups M0.8.9: libgles.cpp.pre-m089.bak SHA E0F276668374A0961A255AB44BB29088FB0BFC8B8E3046312D395499556B7AA1; config.cpp.pre-m089.bak SHA 258D8E2D5EC6F043BC447796F9FC4F7EC130A068F0C4E9EA9C4AA6F57940FAA5; config.h.pre-m089.bak SHA 5CE2E0D6877016D6620D22FA6D62E4780CE2672B29F0F274A54ADF3B01E478AF.

Build Release x64 BUILD SUCCESSFUL. EXE Release/Runtime M089 SHA D8BBD8EBED7FC5D3BCAADAB5E200D40B0E37701CC1AA74BDB5B0FDEC5AA66AE5; z.dll Release/Runtime SHA 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE. CLI --help 0, inválido 2; Python 29/29; git diff --check 0.

Runtime/M089 preparado con config.texture.ini (1), config.colour.ini (2), config.no_premultiply.ini (3) y config.uv.ini (4), cada una con perfil separado y persist_saves=0. La primera ejecución no pudo iniciar: otra instancia externa Runtime/M086 seguía activa bajo timeout.exe, PID 38860. No se detuvo ni se abrieron dos juegos simultáneamente. Estado global NO JUGABLE.
## 2026-11-08 — M0.8.9: primeras mediciones de fragment_probe

- config.texture.ini (probe 1) se ejecutó en Runtime/M089 con perfil M089TextureProbe. El fragment shader informó mode=raw-texture en shaders 7, 9, 16 y 18.
- Composite #0: 6/9 muestras RGB no negras. Entre los valores: 56,240,142,255; 32,242,142,255; 0,244,142,255; 121,108,111,255; 69,83,72,255; 116,114,105,255; y tres muestras 0,0,0,255.
- Esto prueba que la ruta texture2D y las UV asociadas sí obtienen color en parte de la cuadrícula del composite. La textura no está globalmente vacía ni toda negra. No demuestra que cada recurso/texel sea correcto.
- config.colour.ini (probe 2) se ejecutó en perfil M089ColourProbe. Los shaders diagnosticados 7, 9, 16 y 18 usaron vertex-colour. Composite #0: 9/9 muestras 255,255,255,255. El varying de color llega como blanco.
- Estos dos resultados descartan que el negro se deba únicamente a una textura completamente vacía o a un color varying negro. El siguiente punto es modo 3 (texture*color sin premultiplicar) frente al shader original, para aislar la operación color.rgb *= color.a.
- Los procesos M089Texture PID 45200 y M089Colour PID 33292 fueron detenidos tras guardar logs; salida confirmada.
- Al preparar el modo 3 se detectó otra instancia externa M086, PID 45980, config.m086.ini, iniciada 2026-11-08 04:25:02. No se detuvo ni se lanzó otro runtime simultáneo. La prueba no-premultiply sigue pendiente.
- Logs: normal_boot_1352_m089_texture.stdout.log y normal_boot_1352_m089_colour.stdout.log.
## 2026-11-08 — M0.8.9: resultado del producto textura×color y M0.8.10

Probe 3 (texture-times-colour sin premultiplicar) en Runtime/M089, perfil M089NoPremultiplyProbe:
- 6/9 muestras no negras.
- RGBA idéntico al probe 1 raw-texture: 56,240,142,255 | 32,242,142,255 | 0,244,142,255 | 121,108,111,255 | 69,83,72,255 | 116,114,105,255 | tres muestras 0,0,0,255.
- Probe 2 vertex-colour permanece 9/9 blanco.
Conclusión provisional: textura, UV y color varying individuales funcionan, y el producto directo también. El shader original sigue negro, por lo que la diferencia pendiente está en la forma de la variable local o en el bloque color.rgb *= color.a / salida de la variable local. No afirmar aún que el alfa sea la causa.

El proceso propio M089NoPremultiply PID 42616 se detuvo y salió correctamente tras guardar log. Logs: normal_boot_1352_m089_texture.stdout.log, normal_boot_1352_m089_colour.stdout.log y normal_boot_1352_m089_no_premultiply.stdout.log.

### M0.8.10 — probes que reproducen el bloque original
- Se ampliaron fragment_probe con modo 5: declara lowp vec4 color = texture2D(...) * colorVarying y escribe gl_FragColor=color, sin alpha multiply.
- Modo 6 reproduce la misma variable local, añade color.rgb *= color.a y escribe gl_FragColor=color. Esto compara el bloque original con el modo 5 manteniendo las mismas declaraciones.
- La primera build tuvo error C2248 ajeno al shader: android_game_app.cpp consultaba el miembro privado RsbIndex::entries_. Se respaldó el archivo y se corrigió a RsbIndex::size(), API pública con el mismo conteo.
- Backup android_game_app.cpp.pre-rsb-accessor-fix.bak SHA 1F419B441F1F05B674F8519FC01415789EF970E7BB908213375A1E7F218F84C1.
- Build Release x64 BUILD SUCCESSFUL. EXE Release/Runtime M0810 SHA-256 20F5D5A98E165C395E688632B22E9C92E4E2BE1C79A116254C675C35C81B7A40; z.dll Release/Runtime 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE.
- CLI --help 0, inválido 2; Python 29/29; git diff --check 0.
- Runtime/M0810 preparado con config.local_no_alpha.ini (probe 5) y config.local_with_alpha.ini (probe 6), perfiles independientes y persist_saves=0.
- Los modos 5/6 aún no se ejecutaron: se detectó una instancia M086 externa PID 22736 con config.m086.ini, iniciada 04:32:52, bajo un proceso padre externo. No se detuvo ni se abrió una segunda instancia.
### M0.8.10 — resultado probe5 (variable local sin alpha multiply)

- Se ejecutó config.local_no_alpha.ini con perfil M0810LocalNoAlphaProbe.
- Los shaders 7, 9, 16 y 18 fueron sustituidos por el modo local-colour-no-alpha-multiply.
- Composite #0: 6/9 muestras no negras, RGBA idénticos a los modos 1 y 3: 56,240,142,255; 32,242,142,255; 0,244,142,255; 121,108,111,255; 69,83,72,255; 116,114,105,255; tres 0,0,0,255.
- Por tanto, declarar una variable local lowp vec4 color y asignarla a gl_FragColor funciona. El problema no es la variable local.
- La única diferencia pendiente frente al shader original es color.rgb *= color.a; probe6 debe confirmarlo con el mismo bloque.
- Proceso propio PID31208 fue detenido tras el log y salida confirmada. Log: normal_boot_1352_m0810_local_no_alpha.stdout.log.
- M086 externo PID43776, start 04:36:31, bajo timeout.exe, sigue activo 60 FPS. Probe6 queda pendiente sin cerrar ese proceso ni solapar runtimes.
### M0.8.10 — resultado probe6 y control original pendiente

- Probe6 reproduce la variable local color y la operación original color.rgb *= color.a.
- Los shaders 7, 9, 16 y 18 fueron sustituidos por local-colour-with-alpha-multiply.
- Composite #0: 6/9 muestras RGB no negras, pero con mucho menos brillo: 0,2,1,255 | 0,2,1,255 | 0,2,1,255 | 46,41,42,255 | 26,31,27,255 | 50,49,45,255 | tres 0,0,0,255. Máximo sum RGB=144.
- Por tanto, incluso con la multiplicación el bloque de prueba no queda negro absoluto; produce una imagen muy oscura. Esto no coincide exactamente con el shader original de M0.8.8, que dio 0/9 no negros.
- No es correcto declarar que color.rgb *= color.a sea por sí sola la causa del negro. La operación sí reduce mucho la salida en el bloque diagnóstico, pero existe una diferencia pendiente entre ese shader inyectado y la compilación normal original.
- Proceso propio M0810 mode6 PID46444 terminó por sí solo; se verificó su salida. Log normal_boot_1352_m0810_local_with_alpha.stdout.log.
- Se creó config.original.ini con fragment_probe=0 y perfil M0810OriginalControl para comparar el shader original en la misma build y configuración; no se pudo lanzar porque una instancia externa M086 (PID46180, timeout.exe parent PID32472) ya estaba activa desde 04:40:11. No se cerró ni se abrió otro juego a la vez.
- Próximo test: ejecutar Runtime/M0810/config.original.ini cuando la instancia M086 externa termine y comparar 0/9 vs 6/9 oscuras. Después decidir si hace falta probe7 con fuente original multiline exacta o comparar textura/uniformes/fingerprint entre M088 y M0810.
### M0.8.10 — control del shader original en la misma build

- Se ejecutó config.original.ini con fragment_probe=0 y perfil M0810OriginalControl sobre el mismo EXE M0.8.10 que los modos 5/6.
- El shader original compilado produjo exactamente las mismas nueve muestras que el modo6: seis RGB no negros (0,2,1; 0,2,1; 0,2,1; 46,41,42; 26,31,27; 50,49,45) y tres negras. Máximo sum RGB=144.
- Esto confirma que M0.8.10 modo0 y modo6 son equivalentes a nivel de salida medida. El shader original actual no da 0/9 completamente negro; produce una salida muy oscura. El resultado M0.8.8 de 0/9 no se reproduce en M0.8.10.
- snapshot2.dat.tmp se abre OK en M0810OriginalControl.
- Tras el primer frame, el backbuffer GL_BACK contiene esos píxeles oscuros; el segundo frame sigue fallando por Null Call LR 0x2334271/SP 162 palabras abajo y deja FBO1 activo. Los otros tres Null Calls persisten.
- El proceso propio PID34828 se detuvo tras guardar el log; se confirmó salida. Log normal_boot_1352_m0810_original.stdout.log.
- Estado: no se ha probado una corrección jugable; el shader genera color demasiado oscuro y frame1 sigue roto.
### M0.8.11 — probes adicionales de alfa (fuente añadida; build pendiente de confirmación)

- Se guardaron backups previos de libgles.cpp, config.cpp y config.h en SourceBackups/M0.8.11.
- Se amplió fragment_probe con modo 7: salida en escala de grises del componente color.a de la variable local, alpha final constante 1.
- Se añadió modo 8: expresión explícita gl_FragColor = vec4(color.rgb * vec3(color.a), color.a), que compara una multiplicación vectorial con la asignación compuesta color.rgb *= color.a.
- Los modos solo sustituyen el cuerpo del fragment shader compuesto identificado por texVarying0/colorVarying/sampler2D tex; flat_fragment sigue teniendo prioridad.
- Se inició una nueva compilación Release. El resultado de esa compilación y las pruebas de M0.8.11 todavía no están confirmados en este registro; no considerar estos probes listos para usar hasta verificar BUILD SUCCESSFUL, sincronización de Runtime y tests.
- Estado global sigue NO JUGABLE.

## M0.8.13 — paridad Java de Resources_GetAssetFileInfo (2026-11-08)

- Se contrastó SexyAppFrameworkActivity de ROW 13.5.2: Resources_GetAssetFileInfo consulta primero new File(path); si existe, devuelve la ruta con offset 0 y File.length(); solo en caso contrario consulta AssetManager.openFd().
- Se actualizó pvz2native/src/dex/hooks/android_game_app.cpp para seguir ese orden. La rama de disco usa vfs::translate(), escribe offset/tamaño de 64 bits y devuelve la ruta de invitado original. El fallback RSB conserva las restricciones para recursos comprimidos.
- Release x64 BUILD SUCCESSFUL mediante PRUEBAS_USUARIO_PVZ2PC/Compiladores/Compilar_Runtime.bat. EXE SHA-256 580D31B33885AD5236A4A2D9B99E1DADF2B2137D27A13656981AA05AB24AA8C7; z.dll 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE.
- Runtime M0813 preparado en PRUEBAS_USUARIO_PVZ2PC/Runtime/M0813. --help exit 0; argumento inválido exit 2.
- Prueba M0813 con perfil aislado M0813AssetInfo: log confirma disk-file branch para global_save_data.hash (24 bytes) y global_save_data (941 bytes), y apertura libc correcta. También reconoce el OBB como archivo de disco.
- No se alteró el perfil real del jugador; se copiaron solo tres ficheros de prueba desde M0812NullMem al perfil aislado M0813AssetInfo.
- La prueba no resolvió los cuatro Null Call sites ni screenMatrix no finita. Estado global NO JUGABLE. Informe: PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0813_20261108.md.

## M0.8.14 — sonda del objeto nulo del primer frame (2026-11-08)

- Se añadió una sonda de solo lectura en guest_probe.cpp para inspeccionar el slot candidato de runtime 0x02b9a794 (offset ELF 0x2a9a794), derivado de los registros del primer NULL CALL en 0x0233426e. No modifica memoria del invitado.
- La build Release x64 terminó con BUILD SUCCESSFUL. Runtime M0814Probe aislado, network=none y persist_saves=0; se reutilizaron solo tres ficheros de datos de prueba.
- El slot dio NULL en los ocho checkpoints desde antes de WillFinishLaunching hasta después de los primeros frames. Native_onSurfaceCreated, surfaceChanged y DidBecomeActive retornaron; Native_onDrawFrame[1] volvió a intentar BLX r2 con r2=0.
- Identidad global exacta todavía no confirmada. Hipótesis: servicio nativo de archivos/recursos, posiblemente Sexy::AndroidAsyncIOFileDriver. No se aplicó una reparación especulativa.
- Informe: PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0814_CAUSA_RAIZ_20261108.md. Estado NO JUGABLE.


## 08/11/2026 — M0815/M0816: watchpoint y censo JNI ampliado
- Se instrumentó de forma diagnóstica el rango global cargado 0x02b9a778–0x02b9a7d8 antes de los constructores; no se modifica la memoria del juego.
- M0815 registró dos escrituras de .init_array[1178] en +0x58 y +0x5C, ambas con 0xFFFFFFFF. No se registró escritura en el campo candidato +0x1C (0x02b9a794).
- El constructor es real, pero estas escrituras no inicializan el campo que causa la llamada nula. La clase propietaria y el escritor esperado siguen sin identificar.
- M0816 amplió el censo JNI a 128 entradas; registró 85 métodos durante el arranque. Resources_GetUserDataFolder se invocó una vez y aparece conectado al hook, por lo que la hipótesis concreta de que nunca se registre o nunca se llame pierde fuerza.
- Se observan varias llamadas Glue/CSDK/Nimble sin implementar, aún sin relación causal probada con el bloqueo.
- El primer Native_onDrawFrame vuelve a registrar cuatro sitios de llamada nula. El proceso siguió en el bucle del host hasta aproximadamente el frame 47507, pero eso no prueba renderizado correcto ni jugabilidad.
- No se ha creado un arreglo artificial ni una primera versión jugable. Informe completo: PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0815_M0816_WATCHPOINT_JNI_20261108.md.


## M0815/M0816 — 2026-11-08 — instrumentación de slot y censo JNI

- M0815: se activó watchpoint de escritura antes de boot_native_library para el rango runtime 0x02b9a778–0x02b9a7d8. Constructor .init_array[1178] escribió +0x58 y +0x5C = 0xFFFFFFFF. No se observó escritura +0x1C (0x02b9a794).
- Se corrigió una referencia de namespace en session.cpp a pvz2native::sym(); Release x64 compiló.
- M0816: jni_env.cpp amplió kMaxLines del censo a 128; Release x64 compiló.
- kVersions ya contiene 13.5.2-row-arm32 y M0816 confirmó la huella en runtime. Los resúmenes antiguos que afirmaban que faltaba fingerprint quedan supersedidos.
- M0816 ejecutó GameAppInitialize y lifecycle/surface; el primer frame se detuvo por llamada virtual a null. No se parcheó el objeto y no se alteró el OBB.
- Backups de session.cpp, guest_probe.cpp y dynarmic_config.cpp guardados en PRUEBAS_USUARIO_PVZ2PC/SourceBackups/M0815.

## M0.8.18 - Propiedad y publicacion del slot 0x02a9a794 (2026-11-08)

Informe completo: `PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0818_OWNERSHIP_SLOT_20261108.md`.

Cambios de codigo:
- `pvz2native/src/engine/lifecycle.cpp` (`run_surface_lifecycle`): eliminada la llamada
  experimental al constructor `0x021a0828` con lista de argumentos vacia. Un ctor C++
  recibe `this` en r0, y `run_at_offset` coloca ahi el bloque falso de JNI: no construia
  ni publicaba nada, y sustituia un fallo ruidoso por un uso silencioso. El propio fichero
  documenta por que no se fabrica el objeto.
- `pvz2native/src/game/symbols.cpp` (entrada `13.5.2-row-arm32`): `.global.app`
  `0x02a9a764` -> `0`. `.init_array[1176]` (Thumb `0x02334d08`) demuestra que es un byte
  de guarda de inicializacion estatica de un objeto de 12 bytes en `0x02a9a758`; el valor
  anterior hacia que el diagnostico leyera memoria baja como campos de LawnApp.
- `tools/elf/xref.py`: herramienta nueva de solo lectura (capstone) con modos `info`,
  `fn`, `strs`, `scan`, `stores`, `callers`, `sym`, `name`, `dwords`; corrige el calculo
  del literal Thumb (`Align(PC,4)+imm` en `ldr`, `PC+4` en `ADD Rd,PC`).
- `.gitignore`: excluye `tools/elf/backups/`.

Hallazgos estructurales (desensamblado y comandos en el informe):
- `[0x02a9a778+0x1c]` no es miembro de estructura: el GOT `0x029e160c...0x029e16a4` tiene
  una `R_ARM_RELATIVE` por cada global del bloque, asi que `0x02a9a794` es un global
  independiente y `0x02a9a778` solo el ancla elegida por el compilador.
- Unico sitio que escribe el slot: `0x02332cb2` `str r0,[r5,#0x1c]` (seguido de `beq`,
  lectura de vptr y `blx [vptr+8]`) y `0x02332d02` `str r4,[r5,#0x1c]` (ruta de fallo,
  publica 0), ambos en la funcion `0x023328bc`.
- Esa funcion no tiene ninguna rama (`b/b.w/bl/blx`), ni referencia PC-relativa, ni
  relocacion que la nombre: no puede haberse ejecutado. Coincide con el watchpoint, que
  nunca vio una escritura en `+0x1c`.
- Los natives del ciclo de vida son ARM (`0x0216096c` = `push {fp,lr}; mov fp,sp;
  pop {fp,lr}; b 0x01c82470`); los datos "derivados del patron" en esa direccion se
  leyeron con decodificador Thumb. `probe.publish_thunk = 0x02161234` queda descartado
  como thunk de publicacion (no contiene store a `0x02a9a798`); no se sustituye por otro
  valor sin evidencia.

Compilacion: `MSBuild.exe build-win64/PvZ-2-RE.sln -p:Configuration=Release
-p:Platform=x64` -> BUILD_EXIT=0. EXE
`ab2cc61f0ddf291e6ce4417fbbe3fb84bbde9c9b2ee1de43757701da4aed5204`, `z.dll` sin cambios.
Los .bat de compilacion no se pudieron invocar desde este shell.

## M0.8.19 - Correccion de metodo en xref.py y de las conclusiones de M0.8.18 (2026-11-08)

Ver `PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0818_OWNERSHIP_SLOT_20261108.md`, seccion "M0.8.19".

- `stores` sobre el bloque `0x02a9a740:0x02a9a7e0` devuelve **282** impactos, no 2; la
  cifra anterior se tomo de una salida truncada. La afirmacion "unico escritor" de M0.8.18
  queda retirada.
- `tools/elf/xref.py` decodifica todo como Thumb en `stores`/`callers`/`scan`/`dwords`
  (lineas 344, 435, 540, 585); solo `fn` admite `--arm`. Mientras no clasifique el modo por
  funcion, sus resultados no prueban alcanzabilidad. Es el siguiente arreglo de herramienta.
- El cuerpo `0x023328bc..0x02332ea8` es Thumb al 100 % (ARM: 1 %). El store `0x02332cb2`
  escribe un cero conocido (`movs r0,#0`) y el `beq` siguiente es constante: no publica ni
  llama a virtual. La descripcion de M0.8.18 era incorrecta.
- Los NULL CALL se deduplican con un `static std::set` en `dynarmic_config.cpp:578`: son
  registros de arranque, no sintomas por frame.
- No se modifica codigo en este ciclo; `lifecycle.cpp` esta siendo editado por otra sesion
  (mtime 22:38) y hay `MSBuild` en curso.

## M0.8.20 - Launcher 0.2.1 y paquete consolidado (2026-11-08)

Launcher:
- `Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj`: `Version` 0.1.0 -> 0.2.1.
- `MainWindow.xaml.cs` (`ResolveRuntimePath`): ahora acumula tres candidatos por nivel de
  directorio (`build-win64/pvz2native/Release`, `Runtime`, `PRUEBAS_USUARIO_PVZ2PC/Runtime`) y
  elige el mas reciente por `LastWriteTimeUtc`; antes un launcher fuera del arbol no encontraba
  runtime.
- `MainWindow.xaml`: `BuildStatusText` en la cabecera con "Build de pruebas M0.8.19 - Estado:
  NO JUGABLE - sin menu ni partida verificada".
- `PRUEBAS_USUARIO_PVZ2PC/Abrir_Launcher.bat`: prefiere `Launcher_0.2.1` y cae a `Launcher`.
  Motivo: el publish sobre `Launcher` fallo con MSB3027/MSB3021 por el `.dll` bloqueado por el
  proceso PID 19876; no se cerro el proceso del usuario.

Paquete:
- Publicado `dotnet publish -c Release -r win-x64 --self-contained true` en
  `PRUEBAS_USUARIO_PVZ2PC/Launcher_0.2.1` (exit 0, PE FileVersion 0.2.1.0, SHA-256
  `32bfb095ccbd94b9bb6ce5f01ec6f7212785bb5b3930a9d5aee5b0766d3a1c70`).
- Copiados `pvz2native.exe` (SHA-256 `96737055148394b78b33f8f6324ed701c26a5c8d01013b497dcb7bb70d6e1172`)
  y `z.dll` a `PRUEBAS_USUARIO_PVZ2PC/Runtime`.
- Nuevas carpetas `Herramientas` y `Documentos`; `MANIFIESTO_SHA256.txt`.
- Informe: `PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_GENERAL_PAQUETE_0.2.1_20261108.md`.

## M0.8.26 — Traza de ejecución del inicializador (2026-11-08 23:35)

Objetivo: responder con evidencia si el invitado ejecuta el inicializador del objeto global
`0x02a9a778` (`ELF VA 0x023328bc`) y su invocador `0x0218d828`, en lugar de inferirlo.

Cambio (solo lectura, no escribe estado del invitado):
- `pvz2native/src/diagnostics/guest_probe.cpp`: el bloque `[gate-candidate]` ahora vuelca los
  18 dwords de `0x2a9a778..0x2a9a7bf` y clasifica `+0x20`. Justificación del discriminador:
  `+0x20` (`0x2a9a798`) se escribe `0x10` UNA sola vez en toda la función (`0x023329fc`) y
  ningún store de la función —en ninguna de sus dos ramas— escribe 0 ahí; en cambio `+0x1c`
  vale 0 tanto si la función no corre como si toma la rama cero (`0x02332cb2`), así que no
  servía para decidir. `+0x44` es el mismo tipo de huella con un puntero de código
  (`0x0233410b`).

Incidente de build: `LNK1104` porque una instancia previa retenía
`build-win64/pvz2native/Release/pvz2native.exe`. Se comprobó con `Get-Process pvz2native` y se
cerró SOLO el PID 41320, cuya ruta estaba dentro de `build-win64` (artefacto propio). No se
tocó ninguna otra instancia.

Comandos y resultados:
- `MSBuild.exe build-win64/PvZ-2-RE.sln -p:Configuration=Release -p:Platform=x64 -m -v:m -nologo`
  → `BUILD_EXIT=0`, 0 errores, 0 avisos C4244.
- Binario: `build-win64/pvz2native/Release/pvz2native.exe`, 7.350.784 bytes,
  SHA-256 (prefijo) `edac5c478485b8594d65244ed4a8bfb7`; copiado a
  `PRUEBAS_USUARIO_PVZ2PC/Runtime/M0818/pvz2native.exe`.
- `timeout 150 ./pvz2native.exe --config config.normal.ini` en ese sandbox → `RUN_EXIT=124`
  (corte por tiempo, esperado), 25.554 líneas de stdout en `normal_m0826.stdout.log`.

Resultado (evidencia literal en el log):
- `[gate-candidate] ... +0x20=00000000 (0x023328bc NEVER reached 0x023329fc)  +0x44=00000000`
  en los SEIS puntos de control (antes/después de WillFinishLaunching, LifecycleObserver,
  WillBecomeForeground, Notify*, DidBecomeActive y tras los primeros frames).
- `0x02a9a778` permanece a cero salvo `+0x1c = 0x032b20b0`, que es exactamente el valor que
  escribe a mano `run_async_io_driver_init`. Es decir: el único escritor de ese campo es
  nuestro código de host; la cadena del motor sigue sin ejecutarse.
- El global del driver `0x02b9a798` sigue NULL en todos los puntos.
- `createNativeApplicationLifecycleObserver`: excepción 0 en `pc=0x02a9c8c0`, `lr=0x02bb0117`
  (pc dentro de `.data.rel.ro` ⇒ datos ejecutados como código), y `onSurfaceCreated`:
  excepción 0 en `pc=0x007e8b64`, `lr=0x02267948`. Ambos halts son consecuencia de un objeto
  que no existe, no la causa.
- Bucle de frames: 7.245 llamadas (`[0]..[7244]`), todas `ticks_used=5`,
  `import_calls=0`, `jni_calls=0` ⇒ `onDrawFrame` no drena ningún mensaje.
- Comparado con la corrida anterior (`normal.stdout.log`): `NULL CALL` 4 → 1; máximo de ticks
  por llamada 1.916.915.057 → 7.210. La publicación manual del driver elimina los saltos al
  vacío de 645 M de ticks, pero NO crea ni el `app` ni el driver global.

Conclusión registrada: la hipótesis «el motor inicializa el objeto y nosotros no lo vemos»
queda REFUTADA por huella de escritura única. El inicializador no se ejecuta nunca en todo el
arranque. Publicar más slots a mano no puede sustituirlo (evidencia: el frame sigue siendo un
no-op de 5 ticks).

Nuevo análisis: `python tools/elf/scan_auto.py <elf> stores 0x216096c:0x216156c` → 0 stores,
`Native_applicationWillFinishLaunching` es un envoltorio de cola sin escrituras globales
propias; el global del `app` no se puede localizar por ahí (y `symbols.cpp` lo tiene a 0).

## M0.8.27 — Punto exacto del NULL CALL de WillFinishLaunching (2026-11-08 23:52)

Cambio: en `dynarmic_config.cpp`, el volcado de registros del NULL CALL pasa de 0x40 a 0x100
bytes por registro (seguía cortando el nombre de clase en "com/popcap/S"). Solo lectura.

Comando: `MSBuild ... -p:Configuration=Release -p:Platform=x64` → `BUILD_EXIT=0`;
`timeout 60 ./pvz2native.exe --config config.normal.ini` → `RUN_EXIT=124`,
log `normal_m0827.stdout.log`.

Evidencia nueva (literal):
- `[NULL CALL] guest branched to 0x00000000, lr=0x022a560c (libPVZ2 offset 0x21a560c)`
  con `r5=0x00007000` (que es exactamente `kJniEnvPtrAddr`, el JNIEnv falso) y `r8=0x0319126c`.
- El objeto apuntado por r8/r9 contiene, completo:
  `com/popcap/SexyAppFramework/AndroidNotification.<init>()V`,
  `com/popcap/SexyAppFramework/AndroidNotification.deleteNotificationChannel(Ljava/lang/String;)V`
  y el marcador `Uninitialized Java Method`.
- Desensamblado ARM del punto de llamada (ELF 0x021a55fc..0x021a5608):
  `ldr r0,[r7]` / `ldr r1,[r0,#0x34]` / `mov r0,r7` / `blx r1` → el destino es un slot +0x34
  de una vtable, y `r1` llega 0.
- `Native_applicationWillFinishLaunching`: `sp=0x15fffe50` (esperado 0x16000000), 108 palabras,
  29 imports, 1 JNI, 1129 ticks. Es el halt que impide construir `LawnApp`.
- La tabla del JNIEnv falso está completa: 236 slots con stub (`[dex] JNIEnv at 0x00007000
  (236 slots)`), así que el salto a 0 NO es un hueco de nuestra tabla JNI.

Nota de honestidad: el volcado muestra `r7=0` y `r2=0x032b3240`, que no pueden ser ciertos a la
vez con `ldr r0,[r7]` sin abortar antes; por eso NO se afirma qué slot concreto es. Se necesita
una captura en el punto exacto (breakpoint real), no una inferencia.

## M0.8.28 — Puente AndroidNotification: probado y REFUTADO como causa (2026-11-09 00:00)

Motivo: la clase `com/popcap/SexyAppFramework/AndroidNotification` no tenía hooks, y el motor
construye un `JavaMethod` para su `<init>()V` justo antes del salto a NULL.

Cambio (mínimo, sin ficheros nuevos ni tocar el build): en `src/dex/hooks/framework_activity.cpp`
se añaden `t.add(kNotification, "<init>", noop)` y
`t.add(kNotification, "deleteNotificationChannel", noop)` dentro de `register_framework_activity`.
Ambos son `void`, así que el no-op es el valor por defecto correcto de Java para un puerto de
escritorio (no hay bandeja de notificaciones). No se fabrica ningún objeto ni puntero.

Comandos: `MSBuild ...` → `BUILD_EXIT=0`; `timeout 45 ./pvz2native.exe --config config.normal.ini`
→ `RUN_EXIT=124`, log `normal_m0828.stdout.log`.

Resultado: **idéntico** al anterior.
- Mismo `[NULL CALL] ... lr=0x022a560c`, mismos registros.
- `WillFinishLaunching` sigue halvando en `sp=0x15fffe50` (108 palabras).
- El driver global `0x02b9a798` sigue NULL; el histograma de ticks no cambia.

Conclusión: la ausencia de hooks de `AndroidNotification` NO es la causa del salto a NULL. El
hook se conserva por paridad con la capa Java real (la clase existe:
`SexyAppFrameworkActivity.CreateGameApp` hace `new AndroidNotification()` antes de
`Native_GameAppInitialize`), pero el defecto está aguas arriba: el objeto sobre el que se hace
la llamada virtual llega nulo, no el método Java.

## M0.8.29 — El constructor 0x021a55d4 sólo se invoca por vtable (2026-11-09 00:10)

Comando: script de escaneo ARM/Thumb + literales sobre el ELF 13.5.2 (salida completa en
`tools/elf/logs/m0829_callers_21a55d4.md`).

### Referencias a `0x021a55d4` (constructor del JavaMethod)

Ramas ARM directas: 0. Llamadas Thumb BL/BLX: 0. Referencias literales: 3.

**slot 0x?** (None, fichero 0x299867c)

**slot 0x?** (None, fichero 0x2998760)

**slot 0x?** (None, fichero 0x29989f8)

Conclusi�n: el constructor no tiene ni un solo llamador directo; se invoca s�lo a trav�s
de slots de vtable/funci�n instalados en `.data.rel.ro`. Es despacho virtual, coherente con
el `blx r1` de 0x021a5608: el objeto receptor (r7) debe venir de una vtable construida en
tiempo de ejecuci�n, y llega nulo.

### Addendum M0.8.29 — direcciones resueltas y corrección del log

El script anterior no pudo mapear fichero->VA (los dicts de sección no traen la clave que
esperaba) y además guardó los acentos mal codificados. Los datos válidos son estos:

- Los tres literales caen en `.data.rel.ro` (VA 0x028b3d00..0x029de51c).
- En este ELF las secciones cargables tienen p_vaddr == p_offset (la misma propiedad que
  permitió citar la tabla JNINativeMethod como "ELF file offset 0x2996a94"), así que las
  direcciones son **0x0299867c**, **0x02998760** y **0x029989f8**.
- Son slots de vtable: el constructor se instala en tres tablas virtuales y **no recibe
  ninguna llamada directa** en los 33 MB de `.text` (0 ramas ARM, 0 BL/BLX Thumb).

Conclusión: el receptor de `blx r1` es un objeto cuyo vptr se construye en ejecución. Si ese
objeto no se construye —lo ya probado para 0x02a9a778 y para LawnApp— el slot +0x34 lee 0.
El log `tools/elf/logs/m0829_callers_21a55d4.md` queda como salida cruda (acentos rotos);
este addendum es la versión válida.

## M0.8.30 — Parada real en el invitado con PVZ2_BKPT (2026-11-09 00:40)

Cambio: instrumento de diagnóstico apagado por defecto, en dos ficheros.
- `elf32/elf32_loader.c`: si la variable de entorno `PVZ2_BKPT` contiene una VA ELF, escribe
  `BKPT #0` (0xe1200070) sobre esa única instrucción **antes** de crear el JIT (no hay bloque
  traducido que invalidar) e imprime la palabra original.
- `runtime/dynarmic_config.cpp`: `ExceptionRaised` trata `Exception::Breakpoint` volcando el
  estado real en esa instrucción y deteniendo la ejecución. No simula, no escribe registros,
  no salta instrucciones.

Comandos: `MSBuild ... Release x64` → `BUILD_EXIT=0`;
`PVZ2_BKPT=21a5608 timeout 60 ./pvz2native.exe` y `PVZ2_BKPT=21a55d4 ...`.

Evidencia en la instrucción del fallo (ELF 0x021a5608, el `blx r1`):
```
elf32_loader: [BKPT] ELF 0x021a5608 -> runtime 0x022a5608, was 0xe12fff31, now BKPT #0
pvz2: [BKPT] stopped at pc=0x022a5608 r15=0x022a560c lr=0x02ca3c0b sp=0x15fffe50
pvz2: [BKPT] r0=0x00000000 r1=0x00000000 r2=0x032b3240 r3=0x032b36c0 r4=0x032b3240 r5=0x00007000 r6=0x0000a080 r7=0x00000000
pvz2: [BKPT] [r7] unreadable (r7=0x00000000)
pvz2: [BKPT] [r2]=0x00000000
```
La palabra original `0xe12fff31` confirma que la instrucción es `blx r1`, y en ese instante
`r1` ya es 0. Con r7=0, los `ldr` anteriores leen de la página 0, que las callbacks de memoria
del JIT devuelven como 0 en vez de abortar: de ahí que `r0` y `r1` lleguen a 0 sin excepción
en 0x021a55fc. Eso reconcilia el dump que antes no cuadraba.

Evidencia en la ENTRADA de la función (ELF 0x021a55d4, `PVZ2_BKPT=21a55d4`):
```
elf32_loader: [BKPT] ELF 0x021a55d4 -> runtime 0x022a55d4, was 0xe92d48f0, now BKPT #0
pvz2: [BKPT] stopped at pc=0x022a55d4 r15=0x022a55d8 lr=0x02261a74 sp=0x15fffe68
pvz2: [BKPT] r0=0x00007000 r1=0x0000a080 r2=0x00000000 r3=0x022a55d4 r4=0x032a1f00 r5=0x03191260 r6=0x032b2804 r7=0x00007000
```
**El tercer argumento (r2) llega NULL desde el llamador**, cuyo retorno es `lr=0x02261a74`
(ELF 0x02161a74), dentro de `Native_applicationWillFinishLaunching`. El constructor hace
`ldr r0,[r7]` con r7=r2=0 y acaba en `blx` a 0. La causa no es JNI ni un hook ausente: el
propio motor pasa un objeto nulo.

## M0.8.31 — Llamador identificado y desensamblado

Salida completa: `tools/elf/logs/m0831_caller_21a55d4_entry.md`.

### Llamador del constructor: ELF 0x02161a70 -> 0x021a55d4 (lr 0x02161a74)

```
0x02161a20: ldr      r2, [r0]
0x02161a24: ldr      r4, [pc, #0x20]
            ; literal @0x02161a4c = 0x00917ccc
0x02161a28: ldr      r4, [pc, r4]
            ; literal no resuelto: list index out of range
0x02161a2c: ldr      r3, [r2, #0x60]
0x02161a30: mov      r2, #0
0x02161a34: ldr      r1, [r4, #8]
0x02161a38: blx      r3
0x02161a3c: ldr      r1, [r4, #8]
0x02161a40: subs     r0, r0, #1
0x02161a44: movne    r0, r1
0x02161a48: pop      {r4, sl, fp, pc}
0x02161a4c: addseq   r7, r1, ip, asr #25
0x02161a50: push     {r4, sl, fp, lr}
0x02161a54: add      fp, sp, #8
0x02161a58: ldr      r2, [r0]
0x02161a5c: ldr      r4, [pc, #0x20]
            ; literal @0x02161a84 = 0x00917c94
0x02161a60: ldr      r4, [pc, r4]
            ; literal no resuelto: list index out of range
0x02161a64: ldr      r3, [r2, #0x60]
0x02161a68: mov      r2, #0
0x02161a6c: ldr      r1, [r4, #0x10]
0x02161a70: blx      r3   <== call (r2 = 3er argumento)
0x02161a74: ldr      r1, [r4, #0x10]
0x02161a78: subs     r0, r0, #1
```

Nota: el `bl` de 0x02161a70 fija lr=0x02161a74, que es exactamente el valor observado en la
parada de entrada; por tanto este es el llamador y su r2 es el argumento que llega NULL.

## M0.8.32 — El receptor del despacho virtual en ELF 0x02161a58 (2026-11-09 00:55)

`PVZ2_BKPT=2161a58 timeout 60 ./pvz2native.exe --config config.normal.ini` — parada inmediatamente
antes de `ldr r2,[r0]` / `ldr r3,[r2,#0x60]`, que es donde el llamador elige el método y fija
`r2=0` como tercer argumento. Lectura literal:

```
elf32_loader: [BKPT] ELF 0x02161a58 -> runtime 0x02261a58, was 0xe5902000, now BKPT #0
pvz2: [BKPT] stopped at pc=0x02261a58 r15=0x02261a5c lr=0x022aeea4 sp=0x15fffe68
pvz2: [BKPT] r0=0x00007000 r1=0xdeadbeef r2=0xdeadbeef r3=0x00008130 r4=0x03191270 r5=0x03191260 r6=0x032b2804 r7=0x00007000
pvz2: [BKPT] r8=0x0319126c r9=0x03191264 r10=0x00000000 r11=0x15fffe70 ip=0x02cab2fc
pvz2: [BKPT] [r7]=0x02a9c61c (vptr)
pvz2: [BKPT] [[r7]+0x34]=0x022a328c (call target)
```

Interpretación acotada: si `r0` fuese el JNIEnv falso (0x00007000), el motor estaría tratando
nuestra tabla de stubs como un objeto C++ y el slot +0x60 sería código leído como puntero; si
`r0` es una dirección de imagen, el objeto es del propio motor y el NULL es un campo suyo sin
inicializar. La línea de arriba decide entre las dos, sin suposiciones.

### Resolución de M0.8.32

La parada responde la pregunta sin ambigüedad: `r0=0x00007000`, que es exactamente
`kJniEnvPtrAddr` (el JNIEnv falso que exponemos). El motor hace `ldr r2,[r0]` sobre ese
puntero, es decir **lo desreferencia como si fuese un objeto C++**:
`[0x7000]=0x02a9c61c` (vptr dentro de la imagen) y `[[0x7000]+0x34]=0x022a328c`
(ELF 0x021a328c). Además `r1=0xdeadbeef` y `r2=0xdeadbeef` en ese punto: el centinela
clásico de memoria rellenada, no argumentos reales.

Secuencia completa ya probada, sin inferencias:
1. ELF 0x02161a58 (dentro de `WillFinishLaunching`): `ldr r2,[r0]` con r0=0x7000.
2. ELF 0x02161a64: `ldr r3,[r2,#0x60]` elige el método virtual.
3. ELF 0x02161a68: `mov r2,#0` fija el tercer argumento a NULL **a propósito**.
4. ELF 0x02161a70: `blx r3` entra en 0x021a55d4 (confirmado por lr=0x02261a74).
5. 0x021a55d4 hace `r7=r2=0` y `ldr r0,[r7]`; la página 0 devuelve 0, `ldr r1,[r0,#0x34]`
   devuelve 0 y `blx r1` salta a 0: el NULL CALL que mata el arranque.

Conclusión: no falta un método Java ni un hook; el motor ejecuta una llamada virtual con
argumentos centinela (0xdeadbeef) y un objeto nulo, sobre estado de framework que nunca se
construyó. Es la misma causa raíz que `.app=0` y el driver global NULL, ahora localizada en
una instrucción concreta y reproducible.

## 2026-12-09 — Revisión general (solo lectura, sin cambios de código)
- No source edits, no build, no runtime execution. Reviewed git state, M0.8.41 diffs against their `.bak` copies, the M0.8.40 runtime log and disk usage.
- C: has 19 MB free; builds are blocked until space is freed. `build-win64` exe SHA-256 `c845a4f5…` equals `PRUEBAS_USUARIO_PVZ2PC/Runtime/M0840/pvz2native.exe` (M0.8.40); M0.8.41 edits remain uncompiled.
- Main finding: `engine::run_async_io_driver_init()` constructs `Sexy::AndroidFileSearch` from the host and publishes it to the game global, leaving member `+0x84` unset; this is the most likely cause of the M0.8.40 NULL CALL at `lr=0x022a3b5c`. Not yet tested.
- Report and recommended order of work: `REGISTROS DE PROJECTO/REVISION_GENERAL_2026-12-09.md`.

## 2026-12-09 — M0.8.42: interruptor de la inyección del host + traslado a D:
- `pvz2native/src/engine/lifecycle.cpp` (backup `.pre-m0842-noinject.bak`): `PVZ2_HOST_FILE_DRIVER=0` desactiva `run_async_io_driver_init()`; el log marca la publicación como `HOST-INJECTED`. Por defecto el comportamiento no cambia.
- `pvz2native/src/diagnostics/guest_probe.cpp` (backup `.pre-m0842-gatetext.bak`): el texto `[gate]` ya no dice que el ctor del juego llegó a esa línea cuando el valor puede venir del host.
- Las ediciones M0.8.41 (vigilancia de +0x84) quedan compiladas por primera vez.
- Datos movidos a `D:\PVZ2PC` por petición del usuario (robocopy + SHA-256 de cada archivo). Ver `REGISTROS DE PROJECTO/REVISION_GENERAL_2026-12-09.md` §7.
- `AGENTS.md` (backup `.pre-20261209-launcher-download.bak`): el launcher puede descargar el juego (decisión del usuario); usar primero los sistemas originales del juego.
- Resultados: TEST_REPORT `T-M0.8.42`.

## 2026-12-09 — M0.8.43: el motor de sonido arranca y aparece la pantalla de título
Cada archivo tocado tiene una copia `.pre-m0842-*`/`.pre-m0843-*.bak`. Todo lo nuevo de diagnóstico está apagado por defecto.
- `dependencies/libc_misc.cpp`: `mmap` anónimo servido desde el heap del invitado (memoria a cero y alineada a página); `munmap` solo libera mapeos enteros; nuevo `madvise` (DONTNEED pone a cero); `mremap` rechazado y anotado en el log; `__mmap2`, `__register_atfork`, `android_set_abort_message` (escribe el motivo en el log) e `isatty`. El comentario antiguo ("los llamadores recurren a malloc") era falso para Wwise.
- `dex/jni_env.cpp`: `Get(Static)FieldID` recuerda qué campo es; `GetStatic*Field` responde `android.os.Build.MANUFACTURER/BRAND`="PvZ2PC" y `MODEL/DEVICE/PRODUCT`="PvZ 2: RE PC", y anota en el log como `UNKNOWN` todo lo demás (antes devolvía 0 en silencio).
- `runtime` (guest_runtime.h, dynarmic_config.h/.cpp): 24 huecos de pila (antes 8) que se reciclan al terminar cada hilo; `processor_id` = 2 + hueco; espacio de direcciones de 1,5 GB (heap de 1.451 MB; pilas en 0x5D800000..0x5F800000).
- `libc_string/unistd/stdio/locale.cpp`, `libm.cpp`: alias `__*_chk` de fortify, `fseeko`/`ftello`, `strcoll_l`/`strxfrm_l`, `exp2f`, `expf`, `round` y `sincos`.
- `game/symbols.h/.cpp` + `dex/hooks/android_game_app.cpp`: `app_version_code=1064` y `app_version_name="13.5.2"` por versión. `Info_SysGetProductVersion` devuelve un int (antes devolvía la cadena "1").
- Diagnóstico: `PVZ2_BKPT` acepta direcciones Thumb (impares); `PVZ2_BKPT_DUMP=va:len`; `PVZ2_SNAPSHOT_FRAMES=n,m` (PNG del backbuffer, en `main.c`, usando stb_image_write).
- Herramientas nuevas fuera del repo: `D:\PVZ2PC\analisis\{pcrel_scan,find_refs,disasm_range,missing_imports}.py`, `capture_window.ps1`.
- Resultados: TEST_REPORT `T-M0.8.43`.

## 2026-12-10 — M0.8.44: respuestas reales a Java y aviso de red
Copias `.pre-m0844-*.bak` junto a cada archivo.
- `dependencies/dependency.cpp`: `PVZ2_TRACE_STEADY_ONLY=1` → con `[log] trace=1` solo se trazan los frames de muestra, no el arranque.
- `dex/hooks/android_surface_view.cpp`: `Graphics_Get/SetGLViewScaleFactor` como el Java 13.5.2 (campo inicial 0,5f; Set lo guarda). Antes Get devolvía 0 y Set se perdía.
- `dex/jni_env.cpp`: campos estáticos `Build$VERSION.SDK_INT`=34 (coherente con Diag_GetOSVersion "14"), `Build$VERSION.RELEASE`="14", `Context.AUDIO_SERVICE`="audio", `nimble/Error.ERROR_DOMAIN`="NimbleError" (valor del APK).
- `dex/hooks/android_game_app.cpp`: se reactiva el registro `[input] touch` (solo con `[log] input=1`).
- `game/symbols.h/.cpp` + `engine/frame.cpp`: `native.set_network_status` (13.5.2: ELF 0x021aec5c, sacado de la tabla JNINativeMethod en 0x0299cc78). Se llama en el frame 0 y cada 60 frames con `[game] network`, como el BroadcastReceiver de AndroidHttpProxy. Las demás versiones no cambian (valor 0).
- Herramienta fuera del repo: `D:\PVZ2PC\analisis\click_window.ps1` (clics por PostMessage).
- Resultados: TEST_REPORT `T-M0.8.44`.

## 2026-12-10 (tarde) — M0.8.44: del túnel turquesa al tutorial
Copias `.pre-m0844-*.bak` junto a cada archivo. Todo lo de diagnóstico está apagado por defecto.
- `dex/hooks/android_platform.cpp` (csdk.glucentralservices.util.AndroidPlatform, Java de classes5.dex descompilado con jadx):
  - cola de respuestas diferidas a funciones nativas (`pump_glu_timers`, llamada entre frames desde `engine/frame.cpp`);
  - `scheduleEvent` → `onTimerEvent`;
  - `requestCMPConsentInfo` → `onRequestCMPConsentInfoComplete(false)` (respuesta de UMP sin conexión);
  - `showCMPConsentForm` → `onShowCMPConsentFormComplete(error)`;
  - `showConsent` → `onShowConsentComplete("WebView not available in this port")` + `deleteConsentCallbacks`. Interruptor solo de prueba: `PVZ2_TEST_CONSENT_RESULT`;
  - `read/writeProperties` con `String[]` de verdad y `readSharedProperty`;
  - `getRamAmount` (double), `getCpuCoreCount`=4, `getDeviceTier`=257, `getCpuName`="armeabi-v7a", `getLanguage`="es-ES".
- `dex/hooks/java_util.cpp` (NUEVO): HashMap/Map, Set/Collection/ArrayList, Iterator, Map.Entry, Boolean/Long/Integer/Double/Float, y `GluAnalytics.get/setCustomProperties`.
- `dex/jni_env.cpp`: los `New*Array` se ponen a cero y apuntan su tamaño (`get_array_length`); `CallDoubleMethod` en ARM32 devuelve r0:r1; `GetFieldID` reutiliza los ids; `Boolean.TRUE/FALSE`.
- `runtime/guest_runtime.cpp`: los objetos JNI salen del heap del invitado (antes, de un rango de 512 handles compartido con clases y métodos); aviso cuando el rango se agota.
- `dex/hooks/android_surface_view.cpp`: `Graphics_Get/SetGLViewScaleFactor` (0,5 por defecto, como el Java).
- `game/symbols.*` + `engine/frame.cpp`: `Native_SetCurrentNetworkStatus` cada 60 frames (como el BroadcastReceiver de AndroidHttpProxy).
- `input/input_queue.cpp`: registros de toque y de tecla como en `AndroidUIEventManager` de la 13.5.2 (id = 1, posición anterior, tapCount = 1, timestamp en segundos; tecla: unicode +8, acción +12).
- `main.c`: el juego mantiene la superficie fija del arranque; la ventana se escala con bandas negras y las coordenadas de entrada se convierten igual. `PVZ2_TEST_DRAG` (arrastres de prueba).
- Diagnóstico: `PVZ2_TRACE_SEEKS`, `PVZ2_TRACE_UNWIND`, `PVZ2_TRACE_STEADY_ONLY`, `PVZ2_TRACE_FRAME`/`COUNT`; `syslog`/`openlog`/`closelog`.
- Herramientas fuera del repo (D:\PVZ2PC\analisis): `arm_fn_strings.py`, `fn_strings.py`, `click_window.ps1`, `drag_window.ps1`, `maximize_window.ps1`.

## 2026-12-11 — M0.8.44 (final de la sesión nocturna): presentación del frame y texturas nulas
- `src/main.c`:
  - `present_game_texture()`: copia en la ventana la textura del último dibujo a la ventana, escalada y girada. Si no se puede, se usa `present_scaled()`. `PVZ2_PRESENT_GUEST=1` vuelve al quad del juego.
  - Un `onSurfaceChanged` extra con el mismo tamaño tras el arranque.
  - `PVZ2_IGNORE_HOST_INPUT` (pruebas) y `PVZ2_SNAPSHOT_FBO` (captura de un FBO del juego).
- `src/dependencies/libgles.cpp` (copias `.pre-m0844-presenttex.bak` y `.pre-m0844-texnull.bak`): contador de dibujos a la ventana y textura usada; `glTexImage2D` con NULL a ceros.
- `src/dex/hooks/android_surface_view.cpp`: `PVZ2_GLVIEW_SCALE_GET` (diagnóstico; 0 = no se ve nada, 1,0 = sigue ampliado).
- `src/runtime/dynarmic_config.cpp`: `PVZ2_BKPT_DUMP_REG=rN+off:len,sp+off:len`.
- `src/session.cpp`: `PVZ2_TRACE_FRAME`/`PVZ2_TRACE_COUNT` (COUNT debe ser ≥ 2: con 1 no traza nada).

## 2026-12-11 — M0.8.45: arranque 47 s más rápido y ratón real
- `src/runtime/dynarmic_config.cpp` (copia `.pre-m0845-ctortime.bak`):
  - `[ctor-time]`: tiempo, ticks e imports por constructor; `report_slow_ctors()` imprime el total y los 12 más lentos por módulo.
  - `hook_call_guest`: un Jit reutilizable POR NIVEL de anidamiento (`nested_ctxs[kNestedStackDepth]`, por hilo). Antes, los niveles ≥1
    creaban y destruían un Jit en cada llamada (OpenSSL en el constructor [1196]: 17,4 s). Se quita el camino `deep` de un solo uso.
- `src/input/input_queue.cpp` (copia `.pre-m0845-coalesce.bak`): los MOVE seguidos del mismo dedo que el juego aún no ha leído se juntan
  en el último (Android agrupa igual); aviso único `[input] queue full` si la cola llega a 256.
- `src/main.c` (copia `.pre-m0845-title.bak`): `test_title_suffix()` → `[PRUEBA: ratón desactivado]` en el título cuando
  `PVZ2_IGNORE_HOST_INPUT` está puesto.
- Herramienta fuera del repo: `D:\PVZ2PC\analisis\drag_real.ps1` (arrastre con el cursor de verdad, en coordenadas del área cliente).
- `src/runtime/dynarmic_config.cpp` (copia `.pre-m0845-importprof.bak`): `PVZ2_IMPORT_PROFILE=1` cuenta llamadas y tiempo del host por import
  (incluye callbacks al invitado; suma todos los hilos) y `[import-profile]` imprime los 25 más caros y los 10 más llamados tras
  cada fase/frame de ≥1 s (y cada 600 frames rápidos). Build `D:\PVZ2PC\pvz2_build_m0845d.log` → BUILD SUCCESSFUL. Pendiente de probar
  (no se abre mientras el usuario juega en la ventana `raton`).
- `src/main.c` (copia `.pre-m0845-noreinit.bak`): la superficie del juego ya no cambia tras el arranque (antes se mandaba
  `onSurfaceChanged` en cada redimensionado y los toques dejaban de acertar); `PVZ2_LIVE_RESIZE=1` para experimentos.
  `keep_game_aspect()`: al restaurar, la ventana toma la proporción del juego. La ventana nace con `SDL_WINDOW_MAXIMIZED`
  si `[video] maximized=1` y no es pantalla completa. `[present]` se anuncia de nuevo si cambia la textura o su tamaño.
- `include/pvz2native/config.h` + `src/config.cpp` (copias `.pre-m0845-maximized.bak`): opción `[video] maximized` (1 por defecto).

## 2026-12-11/12 — M0.8.45 (segunda parte): cierre seguro, Esc = atrás, cursor propio, imports y Java en bloque
- **Causa de los "cierres con fallo"** (Egipto 20:27, juego2 20:46): al pulsar Esc, `exit(0)` ejecutaba los destructores
  estáticos; el de `SpinLockImpl` de dynarmic (código generado con Xbyak) devolvía su página a RW mientras hilos del
  juego seguían haciendo LDREX/STREX → violación de acceso EXECUTE (capturada por la caja negra: página de 1 MiB RW,
  retorno en el `.exe` junto a `InitOnceBeginInitialize`, código `0xC3` = `ret` generado).
  - `dynarmic/src/dynarmic/common/spin_lock_x64.cpp` (copia `.pre-m0845-leak.bak`): `SpinLockImpl& impl = *new SpinLockImpl;` (nunca se destruye).
  - `src/main.c` (copia `.pre-m0845-quit.bak`): Esc → BACK de Android (`pvz2_input_push_back_button`, registro tipo 5 +
    3×0xDEADBEEF, de `UIBackButtonEvent.Serialize`); la X → `pvz2_session_suspend_for_exit` (Native_applicationWillResignActive
    + Native_applicationDidEnterBackground, que solo encolan eventos, + 2 frames) y `fflush(NULL)` + `_Exit(0)`; durante el
    arranque, salida inmediata. Nunca más `exit()`.
  - `src/session.cpp`, `include/pvz2native/pvz2_session.h`, `src/dex/jni_env.cpp` (`find_native_method_by_name`),
    `src/input/input_queue.cpp` (+ `.h`), `src/dex/hooks/android_game_app.cpp` (registro tipo 5 en el log).
- `src/diagnostics/crash_handler.cpp` (NUEVO): caja negra (manejador vectorizado + filtro): código, dirección, tipo de
  acceso, estado de la memoria (libre/reservada/comprometida, tamaño de la reserva), registros y minivolcado `crash_*.dmp`.
- `src/gfx/cursor.cpp`: cursor propio dibujado en código (flecha blanca 48 px con borde negro y sombra, 4x4 muestras),
  si no hay `cursor.svg`+`resvg.dll`; `[paths] cursor = system` deja el de Windows.
- Rendimiento: `[perf]` cada 10 s (session.cpp); la vigilancia de memoria del contexto de recursos ya no se arma por
  defecto (`PVZ2_WATCH_RESOURCE_CONTEXT=1`) y una vigilancia agotada devuelve sus páginas a la tabla directa
  (`remap_watched_pages`): antes, una página de variables globales calientes iba por el camino lento TODA la partida.
- Cargador (`elf32_loader.c`, `elf_loader.h`, copia `.pre-m0845-weak.bak`): símbolos WEAK de función sin definición ni
  manejador → 0, como el enlazador de Android (los 21 `Anzu_*`, anuncios dentro del juego).
- Imports nuevos (censo estático, `analisis/missing_imports.py`, copias `.pre-m0845-imports.bak`): `__FD_SET_chk`,
  `__FD_ISSET_chk`, `__cmsg_nxthdr`, `__get_h_errno`, `getservbyname`, `recvmmsg`/`sendmmsg` (EBADF), `openat`, `unlinkat`,
  `fdopendir` (ENOTSUP), `ftruncate64`, `fchown`, `mkfifo` (EPERM), `utimes`, `statvfs` (ENOSYS), `fileno`, `swprintf`,
  `strtold(_l)`, `wcstod/f/ld/ll/ull/ul`, `mbsnrtowcs`, `wcsnrtombs`, `wcscoll_l`, `wcsxfrm_l`, `__ctype_get_mb_cur_max`.
  `vswprintf` leía el formato ancho como estrecho (solo veía "%"): ahora decodifica UTF-32→UTF-8→UTF-32.
- Respuestas Java (censo `[jni-census]` en GetMethodID; copias `.pre-m0845-java.bak`): Glu `sendHTTPRequest`/`downloadFile`
  (→ código -1 como un móvil sin red), `getAgeRange` (→ puerta de edad), `showWebView` (→ error), `md5` (RFC 1321,
  verificado contra hashlib), `getLocale` (""), `isNewInstall`, `privateFilePath()` SIN argumento (de ahí venía la
  carpeta `userdata/&N`, E-R05), `getScreenSize` real; `Graphics_GetPointSizeInPixels` 1.0 (antes 0.0), `GetSafeRect`,
  `Diag_GetMemory*` (heap del juego), `Device_ExitToHome/KillApplication`, `getTimezone` ("UTC+01:00");
  `NewDirectByteBuffer` guarda la capacidad y `GetDirectBufferCapacity` devuelve un jlong correcto.
- Censo Java: 110 métodos sin respuesta → 77 tras el lote.
- `src/runtime/guest_heap.cpp` + `include/pvz2native/runtime/guest_heap.h` (copias `.pre-m0845-smallbins.bak`): listas de
  bloques libres por clase de 16 bytes hasta 1 KB (tope 8 192 por clase); se vacían al árbol antes de declarar memoria
  agotada (también en `alloc_aligned`, segundo intento); desactivadas con la cuarentena de diagnóstico.
- `src/runtime/dynarmic_config.cpp` (copia `.pre-m0845-rdtsc.bak`): el perfilador de imports usa el TSC (`__rdtsc`,
  calibrado contra steady_clock) y separa el tiempo del hilo de la ventana (`window thread only`).
- `D:\PVZ2PC` organizado: `JUGAR\Jugar.bat` (usa `.\pvz2native.exe`: en algunos entornos cmd no busca en la carpeta actual),
  `PARTIDA_GUARDADA`, `logs_compilacion`, `pruebas\_antiguas`, `LEEME_MAPA_CARPETAS.txt`.
- `include/pvz2native/config.h`, `src/config.cpp`, `src/runtime/dynarmic_config.cpp` (copias `.pre-m0845-cpuacc.bak`):
  `[cpu] accuracy = safe|auto` (auto = las 3 optimizaciones de coma flotante de yuzu) y `[cpu] ignore_global_monitor`
  (apagado). Medido: sin ganancia (T-M0.8.45e). Por defecto `safe`.

## 2026-12-12 — M0.8.46: 60 FPS en la pantalla pesada (fastmem + estado GL propio) y herramientas para ver sin monitor
Builds (todas BUILD SUCCESSFUL, registros en `D:\PVZ2PC\logs_compilacion\`): `pvz2_build_m0845p.log` (muestreador con
exports), `m0846a` (fastmem), `m0846b` (muestreador: quién hace cada llamada al sistema), `m0846c` (muestreador: primer
marco de pvz2native.exe en la pila), `m0846d` (estado GL propio), `m0846e` (captura bajo demanda). Comando de siempre:
`cmd /c "call compile-msvc.bat" > D:\PVZ2PC\logs_compilacion\pvz2_build_<id>.log 2>&1`.
- **Fastmem de dynarmic** (copias `.pre-m0846-fastmem.bak` de `config.h`, `config.cpp`, `elf_image.h`, `elf32_loader.c`,
  `dynarmic_config.cpp`, `crash_handler.cpp`):
  - `elf32_loader.c`: en Windows la memoria del juego ya no es un `calloc`: se RESERVAN 4 GiB + 64 KiB de direcciones
    (`VirtualAlloc MEM_RESERVE`, no gasta RAM) y se CONFIRMAN solo `mem_size + PVZ2_MEM_GUARD_SLACK` (lo mismo que daba
    calloc). Nuevo campo `mem_fastmem_window` en `pvz2_elf_image_t`; se libera con `VirtualFree`. Si la reserva falla,
    vuelve a `calloc` y el fastmem queda apagado (lo dice el registro).
  - `dynarmic_config.cpp`: `build_page_table()` decide el fastmem una vez, antes del primer Jit: `UserConfig.fastmem_pointer
    = img->mem` y `recompile_on_fastmem_failure = true`. La tabla de páginas sigue como camino de respaldo: un acceso fuera
    de la memoria del juego falla una vez y dynarmic retraduce ese bloque por el camino lento (mismo comportamiento que
    antes). Se apaga solo con `[cpu] fastmem = 0`, sin la ventana de 4 GiB o con cualquier vigilancia de memoria
    (`PVZ2_WATCH_RESOURCE_CONTEXT/JNI_ENV/FILE_DRIVER`, que funcionan quitando páginas de la tabla). Registro:
    `[cpu] fastmem on/off: <motivo>`.
  - `config.h/.cpp`: `[cpu] fastmem` (por defecto 1).
  - `crash_handler.cpp`: la caja negra ignora los fallos de acceso ESPERADOS del fastmem (destino dentro de la ventana y
    instrucción en memoria privada = código traducido); los demás se siguen registrando igual.
- **Estado GL propio** (`libgles.cpp`, copia `.pre-m0846-glshadow.bak`): el programa activo, la unidad de textura activa,
  la textura 2D de cada unidad (32) y el framebuffer se copian de las llamadas GL del juego en vez de preguntarlos al
  driver en CADA dibujo (`glGetIntegerv` x2-4 y `glGetError` x2 por `glDrawArrays`, `GL_CURRENT_PROGRAM` por
  `glUniformMatrix4fv`, `GL_FRAMEBUFFER_BINDING` por `glBindFramebuffer`). `glDeleteTextures/glDeleteFramebuffers` ponen a
  0 lo que estaba enlazado, como hace GL. Nuestros `glGetError` de diagnóstico solo corren en los primeros 4 000 controles
  (arranque y primeras pantallas) o siempre con `[gl] strict = 1`; los `glGetError` del propio juego siguen llegando al
  driver (no se oculta ningún error al juego). Motivo: con la "optimización multihilo" del driver de NVIDIA cada consulta
  obliga al hilo del juego a esperar al hilo del driver (`SetEvent` + `GetExitCodeThread`, dos llamadas al sistema).
- **Muestreador** (`sample_profiler.cpp`, copias `.v1.bak` y `.v2.bak`): además del reparto por módulo, agrupa por la
  función exportada más cercana, dice qué función llamó a cada llamada al sistema (`[rsp]` en el stub) y cuál es el primer
  marco de `pvz2native.exe` en la pila (copia 96 palabras de pila con el hilo suspendido). Solo con `PVZ2_SAMPLE_PROFILE=1`.
- **Captura bajo demanda** (`main.c`, copia `.pre-m0846-snapreq.bak`): con `PVZ2_SNAPSHOT_ON_REQUEST=1`, si aparece un
  archivo `snapshot.request` en la carpeta de trabajo, el juego guarda `snapshot_frame_<n>.png` leyendo el back buffer de
  GL y borra el archivo (se mira cada 30 frames). Funciona con el monitor apagado, cuando las capturas de ventana solo dan
  imágenes viejas o negras (E-R08).

## 2026-12-12 — M0.8.46 launcher: Ajustes reales, tema oscuro completo y captura sin pantalla
Copias: `App.xaml.cs.pre-m0846-capture.bak`, `MainWindow.xaml.cs.pre-m0846-capture.bak`, `*.pre-m0846-ui.bak` (`App.xaml`,
`MainWindow.xaml`, `MainWindow.xaml.cs`, `Models.cs`, `VersionCatalog.cs`). Build: `dotnet build .\Launcher\Pvz2Pc.Launcher\Pvz2Pc.Launcher.csproj -c Release` → 0 errores, 0 advertencias.
- `--captura <archivo.png> [--pestana <nombre>]` (`App.RunCapture`): dibuja la ventana en un PNG con WPF y se cierra, sin
  el aviso de "ya está abierto" ni el diálogo de importar partida (`MainWindow.SuppressStartupDialogs`). Funciona con el
  monitor apagado. Así se han revisado las 6 pestañas.
- **Ajustes** (`GameSettings` en `state.json`, valores validados contra listas fijas): ventana maximizada, pantalla completa,
  cursor propio (apagado → `[paths] cursor = system`), límite de FPS (30/60/120/144), idioma (es_ES/en_US), modo rápido
  (`[cpu] fastmem`) y registro detallado (`[log] verbose` + `input`). Se escriben en el `config.ini` de la sesión al pulsar
  JUGAR. Las claves que un motor antiguo no conoce se ignoran (config.cpp), así que no rompe versiones viejas.
- Tema: desplegable oscuro (antes una caja blanca casi ilegible), interruptores, barras de desplazamiento oscuras, brillo
  del sol con degradado radial (antes un desenfoque recortado en cuadrado) y franjas de césped en el panel de inicio.
- Mods: si no hay ninguno, explica qué hacer. Catálogo: dos líneas por versión (sin texto cortado).
- Textos corregidos: la 13.5.2 ya no dice "compatibilidad pendiente" ni "el motor no tiene huella 13.5.2" (es la que se
  juega); la versión del motor se lee de `VERSION.txt` junto al ejecutable en vez de ir escrita a mano; novedades de M0.8.46.
- Hallazgo: el acceso directo del escritorio "PVZ 2 PC Native Launcher" abre
  `%LOCALAPPDATA%\PVZ2PCNative\Launcher\RepairBuild\` (publicación del 8-11-2026): ninguna mejora del launcher posterior
  llegaba al usuario. Pendiente: publicar la versión nueva ahí (guardando la vieja).

## 2026-12-12 — M0.8.46 (cierre): revisión independiente, arreglos, JUGAR actualizado y launcher publicado
- **Revisión** (workflow `wf_f1662abe-b79`: 4 revisores por dimensión + 1 verificador que intenta refutar cada hallazgo; 17
  agentes): 13 hallazgos → **5 confirmados** (1 medio, 4 bajos), 8 refutados. Todos corregidos (build `pvz2_build_m0846g.log`):
  1. (medio) `libgles.cpp`: los errores de subida de texturas (`glCompressedTexImage2D`, ETC1→RGB8) se comprueban SIEMPRE
     (`report_gl_error(..., always=true)`); el tope de 4000 queda solo para los dibujos (se agota hacia la pantalla de título).
  2. `crash_handler.cpp` + `elf32_loader.c`: la ventana del fastmem se anula (`pvz2_crash_set_fastmem_window(NULL,0)`) antes
     del `VirtualFree`; límites atómicos (alto antes que bajo al registrar, bajo primero al anular). Antes, si el arranque
     fallaba con un hilo del juego aún vivo, sus fallos sobre memoria liberada no dejaban rastro en la caja negra.
  3. `sample_profiler.cpp` (copia `.v3.bak`): solo copia la pila si la región está confirmada y sin `PAGE_GUARD`/`NOACCESS`.
  4. `sample_profiler.cpp`: `nearest_export` fija la DLL (`GetModuleHandleEx` + `FreeLibrary`) mientras lee sus cabeceras.
  5. `main.c`: la captura bajo demanda solo se hace si `snapshot.request` se pudo borrar; si no, lo avisa y se desactiva.
- **Heap** (`guest_heap.h/.cpp`, copias `.pre-m0846-oplog.bak`): el registro forense de operaciones pasa de `std::deque` a un
  búfer circular fijo de 16 384 entradas (`OpLog`). La `deque` de MSVC guarda un solo elemento de 24 bytes por bloque, así
  que cada `malloc`/`free` del juego hacía otras dos operaciones del heap de Windows.
- **strcmp/wcscmp & cía** (`libc_string.cpp`, copia `.pre-m0846-cmpfast.bak`): `compare_bytes`/`compare_wide` leen directamente
  la memoria mientras ambos textos están dentro de ella; fuera, el camino de siempre (mismo resultado exacto).
- **JUGAR**: `D:\PVZ2PC\JUGAR\pvz2native.exe` = m0846g (SHA-256 `2b05ed4388fc3213cc22f526dfd9987b6bd835fea7f592674e9db8a3922b4981`,
  verificado tras copiar); la anterior en `JUGAR\anteriores\pvz2native_M0.8.45_m0845k.exe` (+ su VERSION.txt); `VERSION.txt`
  actualizado; mapa de símbolos en `D:\PVZ2PC\logs_compilacion\pvz2native_m0846g.map` (para resolver direcciones de un fallo).
- **Launcher publicado** donde apunta el acceso directo del escritorio: `dotnet publish -c Release -r win-x64 --self-contained true`
  a `%LOCALAPPDATA%\PVZ2PCNative\Launcher\RepairBuild\`. ERROR MÍO: el renombrado previo de la carpeta vieja (copia de
  seguridad) falló con "acceso denegado" y, al ir encadenado con `;`, la publicación sobrescribió el launcher del 8-11-2026
  sin copia. Era una versión obsoleta y no contenía datos (perfiles/partidas están en `state.json` y en otras carpetas,
  comprobado intacto), pero se perdió. Ver ERRORES.md E-R09.

## 2026-12-12 — M0.8.46 detector de tirones ([hitch]) (build `pvz2_build_m0846h.log`, NO pasado a JUGAR)
- `sample_profiler.cpp` (copia `.v4.bak`) + `main.c`: `pvz2_sample_frame_boundary()` marca el final de cada frame (y uno
  antes de arrancar la sesión, así el arranque cuenta como un "frame" largo). Con `PVZ2_SAMPLE_PROFILE=1`, cada frame de
  200 ms o más imprime `[hitch] frame N took X ms`: reparto por módulo, RVAs de pvz2native.exe y funciones del sistema de
  ESE frame. Sin la variable no hace nada (dos comprobaciones de puntero nulo por frame).

## 2026-12-12 — M0.8.46 perfil de funciones del JUEGO y menos coste por import (build `pvz2_build_m0846i.log`, NO en JUGAR)
Copia: `dynarmic_config.cpp.pre-m0846-guestprof.bak`.
- `dynarmic_config.cpp`: `g_window_guest_regs` (registro del Jit que ejecuta AHORA el hilo de la ventana; se guarda en cada
  `Run()` de `run_jit_sliced`/`run_nested` con `WindowRegsScope`, no por instrucción) y `pvz2_guest_symbolize(pc)` (símbolos
  FUNC de las tablas dinámicas de todos los módulos, ordenados una vez: "libPVZ2.so!Nombre+0x1c" o "libPVZ2.so+0x... (after X)").
- `sample_profiler.cpp`: cada muestra en código traducido guarda el PC del juego; `[hitch]` y el informe de 10 s añaden
  "guest functions" y "guest hot PCs".
- Imports: `pc_sample`, `gl_strict` y el perfil de imports se leen UNA vez (`g_hot_flags` en `build_import_handler_cache`) en
  vez de en cada llamada (hasta 130 000 por frame en las cargas).

## 2026-12-13 — Sandbox Toolkit: panel local de diagnóstico (primera rebanada compilable)

- Se guardó una copia verificable previa de los ocho archivos que esta tarea podía modificar en
  `_task_backups/SandboxToolkit-20261213/`; cada SHA-256 coincide con el manifiesto.
- Launcher: se añadió el interruptor opcional por perfil y se guarda en la configuración del próximo lanzamiento.
  La salida del Toolkit se limita al directorio único de la sesión/perfil.
- Motor: se añadió el panel anfitrión F8, con navegación de teclado, diagnóstico de frames/FPS/estado del runtime y captura
  de pantalla bajo demanda. La captura se guarda en la carpeta de la sesión de ese perfil.
- El panel no escribe `pp.dat`, `local_profiles` ni `userdata`; tampoco cambia monedas, gemas, soles o gameplay. Las
  categorías no implementadas se identifican como no disponibles. El interruptor está apagado por defecto.
- Se aisló el estado OpenGL del panel, incluidos FBO, matrices, arrays y el VBO enlazado, para que el texto generado desde
  memoria anfitriona no se interprete como un desplazamiento de un VBO del juego.
- Esto es una herramienta integrada de diagnóstico, no un cargador dinámico de mods ni una API pública de mods.
  `tools/mod_manager.py` sigue preparando overlays de recursos que el runtime no monta.
- World Keys clásicas: no implementadas en este cambio. El progreso actual solo contiene `PlayCount`, que confirma que
  se jugó un nivel, no que se completó; todavía no hay un paquete histórico 5.2.1 comprobado para validar los eventos y
  recompensas originales. No se concedieron llaves ni se editaron perfiles.
- Build nativo de desarrollo en `build-win64-sandbox-20261213/`; no sustituye el binario histórico M0.8.46g. La interfaz
  compilada del Launcher está en `build-launcher-sandbox-20261213/`.


### Addendum forense — rastros de World Keys en el paquete 13.5.2

- Búsqueda acotada de solo lectura: no hay un APK/XAPK/OBB 5.2.1 en GameVersions, Backups, Downloads ni en la carpeta del proyecto.
  El paquete instalado contiene un OBB RSB de 13.5.2 y su `libPVZ2.so`.
- El ELF conserva cadenas `feature_worldkeys`, `feature_grant_worldkeys`, `WorldKeysCollected`, `CollectableWorldKey`,
  `world_trophy_<mundo>` y `played_gargantuar_<mundo>`.
- El índice RSB del OBB actual conserva recursos nombrados `WORLDKEY_ICON_KEY_<mundo>`, `WORLDKEY_HUD`,
  `WORLDKEY_GRANT_IMAGE` y `WorldKeyGiftDialog.rton`.
- Estas son piezas originales reutilizables y una pista concreta para la siguiente ingeniería inversa. No prueban por sí solas
  que la lógica 1.7–5.2.1 siga ejecutándose ni que `played_gargantuar_*` signifique victoria. El guardado legible examinado
  no incluye esos marcadores; `PlayCount` sigue sin demostrar finalización. No se modificó ningún guardado.


### Addendum — contraste de reglas con datos 13.5.2

- Se inspeccionó el índice RSB del OBB instalado y se decodificaron de forma puntual, en una carpeta temporal ajena al proyecto,
  `WORLDMAPLIST.RTON`, `WORLDMAPDATA.RTON`, `GAMEFEATURES.RTON`, `COLLECTABLETYPES.RTON` y niveles Egypt/Pirate.
- `COLLECTABLETYPES.RTON` conserva los tipos originales `CollectableWorldKey`, con icono, sonido de caída/recogida y diálogo
  por mundo. `WORLDKEYGIFTDIALOG.RTON` también existe.
- El mapa actual contiene `key_gate` como nodos de retos y `WORLDMAPLIST.RTON` encadena los mundos mediante
  `*_stargate_start`. Son datos del sistema 13.5.2; no equivalen automáticamente al sistema clásico de llaves.
- En `egypt25.rton`, la recompensa actual es `worldtrophy: worldkey_pirate` y desbloquea `pirate_stargate_start` más
  `world_trophy_egypt`. `egypt8.rton` es un nivel actual distinto y no contiene recompensa de World Key. Por tanto, no
  se deben reutilizar las reglas actuales como si fueran las del Gargantuar clásico.
- Resultado: ya se conocen recursos originales reutilizables y la diferencia entre el flujo lineal actual y los rastros
  heredados. Falta confirmar cómo se reactiva la lógica antigua y qué registro de guardado acredita una victoria. El modo
  clásico y la migración retroactiva siguen sin habilitarse.


## 2026-12-13 — Continuación World Keys: referencias ELF y verificación

- Confirmado de nuevo el SHA-256 del libPVZ2.so 13.5.2: D76027827C303063A7A704C3BDFD97A2C9169DC2E4AD003EF43861B6F6A280AF.
- LIEF ubica feature_worldkeys (.rodata VA 0x005B6EF8), feature_grant_worldkeys (0x005C6B88) y played_gargantuar_egypt (0x00646875) en el ELF. Los nombres aparecen referenciados por una tabla de cadenas en .data.rel.ro; un barrido de materializaciones directas no encontró referencias directas desde código para las dos banderas. Eso no demuestra que estén muertas: el motor puede acceder a ellas mediante su registro genérico.
- En los datos 13.5.2, feature_unlock_world_<mundo> abre el correspondiente *_stargate_start; los niveles actuales asignan trofeos/llaves temáticas. Esta estructura no acredita el inventario clásico ni permite inferir el nivel histórico que entregaba cada llave.
- Por seguridad, todavía no se activó ninguna bandera, no se concedieron llaves y no se tocó ningún guardado. La migración retroactiva requiere identificar una marca de victoria fiable y las IDs históricas exactas de los niveles.

Historial contrastado: [World Key](https://plantsvszombies.wiki.gg/wiki/World_Key), [versión 1.7](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Version_1.7) y [historial de actualizaciones](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history). La fuente describe el sistema clásico 1.7–5.2.1 como una llave obtenida al vencer el nivel Gargantuar de cualquier mundo y utilizable para escoger mundo; 5.3.1 dio una cadena de 10 llaves tras Egipto - Día 8 y 8.9.1 introdujo la progresión lineal posterior.

## 2026-12-13 — Sandbox Toolkit: exportación de métricas CSV

- Se añadió una acción funcional en la pestaña Diagnóstico del panel F8: exporta las hasta 120 muestras recientes de intervalos entre inicios de frame a `sandbox_frame_intervals_<epoch>_<suffix>.csv` bajo `sandbox_data` del perfil activo.
- El archivo se crea con modo exclusivo para no sobrescribir exportaciones anteriores. Incluye `sample_index`, `interval_ms` y `over_33_3_ms`; el panel presenta el nombre o el error. ENTER y clic ejecutan la exportación.
- El intervalo incluye esperas/presentación y no identifica por sí mismo CPU o GPU. No se modifican `save`, `userdata`, saldos ni memoria del juego.
- Se trabajó sobre la copia aislada de C: (sin recopiar el árbol completo). Antes de integrar se guardó `pvz2native/src/mods/sandbox_toolkit.cpp` en `_task_backups/SandboxMetricsCsv-20261213/`; SHA-256 original y backup: `E44D839931738253FEBD19BCB3C589C464615F041F4B83BDA60005A4CCE77EDA`.
- Fuente integrada en D: y verificada contra el candidato compilado: SHA-256 `CEB98FC451525100E4FC254B5D25FD844B737E8297B8693274FA35E6E1269334`.
- Compilación Release x64 en C: con Visual Studio 2022: exit 0. No hubo warning en el archivo modificado; MSBuild mantiene el warning `MSB8029` por la ruta de build bajo Temp.
- El ejecutable de prueba queda solo en C: (`pvz2native.exe`, 7,607,296 bytes, SHA-256 `F8D8956ADB9C85ACDD033EB1ED6C824C9365AFC16C34553CD2F151C387C35267`); no sustituye ningún binario de D: ni el histórico M0.8.46g.

## 2026-12-13 - Downloader: unique partial files per attempt

- Source review: the final XAPK is already preserved when present; its size/SHA-256 are checked and `File.Move(..., overwrite: false)` prevents replacement. The actual risk was a shared `finalPath + ".partial"` opened with `FileMode.Create`, allowing parallel attempts to truncate or interfere with an earlier partial.
- `Launcher/Pvz2Pc.Launcher/DirectPackageDownloader.cs`: each attempt now reserves a random file under the downloads directory with `FileMode.CreateNew` and `FileShare.None`. Failure cleanup only targets the partial created by that attempt; old partials and final XAPKs are not reused or overwritten.
- Source backup: `_task_backups/DirectDownloader-20261213/DirectPackageDownloader.cs`, SHA-256 `409BA3FB1942A27D12ACBF6FA1EE3C1359D3217E65A7FDE8157ACE6686359D8E`. Current source SHA-256: `04C5B8D9EE9E575BF8FAF428C4C16286ED16DABEAF3A3E6146C3C73BB931E70D`.
- `AUTONOMOUS_PROGRESS.md`, `IMPLEMENTATION_LOG.md`, and `TEST_REPORT.md` were also backed up before updating; each backup was hash-verified.
- The change was built from D: with artifacts directed to C:. No published Launcher, downloaded package, Launcher state, profile, or save was modified.

## 2026-12-13 - Sandbox Toolkit: 60 FPS frame-budget metric

- `pvz2native/src/mods/sandbox_toolkit.cpp` retains the existing `over_33_3_ms` CSV column in place and appends `over_16_7_ms`. The Diagnostics page shows both thresholds and their counts; the export button hitbox was moved to match the compact layout.
- The 16.7 ms value is a frame-start interval including presentation/waits. It is an alert against the 60 FPS budget, not CPU/GPU attribution.
- Work used the existing isolated C: mirror. Before integration, D: source was backed up at `_task_backups/Sandbox60FpsThreshold-20261213/pvz2native/src/mods/sandbox_toolkit.cpp`, SHA-256 `CEB98FC451525100E4FC254B5D25FD844B737E8297B8693274FA35E6E1269334`. Integrated source SHA-256 `24257141F92895552EE389A42BE4356645BD6006D33076446E83376CE830D4AC` matches the built candidate.
- CMake Release build in `C:\Users\mark1\AppData\Local\Temp\PVZ2PC_SandboxToolkit_Build_20261213` succeeded (exit 0). MSB8029 warnings remain because that build directory is in Temp. The development executable is 7,607,296 bytes, SHA-256 `B2652D7E248D9D98F571E4CBFF609806BCD20D7E7225D300B25D842F98D0B3B2`; it was not copied into D: build outputs or installed over M0.8.46g.

## 2026-12-13 - Mummy Memory evidence checkpoint

- The wiki describes international Mummy Memory levels on Ancient Egypt Days 7, 16, and 23; players flip Camel Zombie signs and match symbols. It says the levels were removed in 6.7.1 and replaced with normal levels. The Chinese version lists Days 6 and 12.
- Local 13.5.2 index scan found no resource names containing `mummy`, `memory`, or `brainbuster`; it did find Camel Zombie board-flip artwork. This does not establish that the minigame logic or original level data remain.
- Repo tools contain RSB name/index readers but no identified RTON decoder. The decoded current Egypt levels in the earlier research folder are not proof of the old minigame levels.
- Status: BLOCKED for faithful recovery until historical level/script data can be verified. No substitute minigame was added and the OBB was not modified.
- References: https://plantsvszombies.wiki.gg/wiki/Mummy_Memory and https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history

## 2026-12-13 - Launcher Mods: manifest inventory only

- Added `Launcher/Pvz2Pc.Launcher/ModManifestInventory.cs` and updated `MainWindow.xaml.cs` / `MainWindow.xaml` so the Mods tab parses each first-level `mod.json`, reports folders without manifests and malformed manifests, checks essential schema/id/files fields, and skips reparse-point directories/manifests. It caps manifest size at 1 MiB.
- The UI labels results as parsed manifests, not loadable mods. It does NOT validate referenced files/paths or their hashes, resolve installed dependencies, evaluate a selected game version, or mount content. No activation controls were added.
- Backups: `_task_backups/ModManifestInventory-20261213/Launcher/Pvz2Pc.Launcher/MainWindow.xaml.cs` SHA-256 `F195B5BFC8DB63C265BF6E0338657A68C39575D72E685AFA18DADD3253B79B1E`; `MainWindow.xaml` SHA-256 `534316265E98EA5D0A1329979842298EAD7115F3ED4D794FB9645EC21E8FA009`. `ModManifestInventory.cs` was a new file.
- Launcher Release build artifacts were directed to `C:\Users\mark1\AppData\Local\Temp\PVZ2PC_LauncherModInventoryFinal_20261213_e8c0813e44a642758de625a0b7ac2dd3`; exit 0, 0 warnings, 0 errors. DLL: 261,632 bytes, SHA-256 `CDD612884714C1A6937607BB49B0A19EB381ADA9F85D9D1E7DD2AEF6C40C5AAC`.
- Temporary C# smoke harness in `C:\Users\mark1\AppData\Local\Temp\PVZ2PC_ModInventorySmoke_20261213_51804bfbc7b84826bbdb2c010633a7e5` passed valid, missing, malformed, mismatched-id, and optional-null-hash cases; it verified the manifest source bytes were unchanged. It did not open the WPF window or mount a mod.

## 2026-12-13 - Store policy and native asset path review

- EA's official PvZ Mod Policy: https://help.ea.com/en/articles/plants-vs-zombies/mod-policy/. It supports mods for most PvZ games, with restrictions: no commercial profit/fees or in-mod monetary transactions; do not bypass official monetization/access gates or unlock premium content/currency in the live official vanilla game; no game-file redistribution for premium titles; restrictions on publishing platforms and promotion with EA/PopCap marks/art. The policy says it does not apply to Chinese versions.
- Current `purchase_driver.cpp` returns `CanMakePayments=false`, rejects `RequestPayment`, and has no product catalogue. No store UI, catalogue of project-authored goods, or runtime mod mount was added. A local store should wait for original project content and a real isolated mount path; no EA currency/premium goods should be used.
- Read-only native path review: `Resources_GetAssetFileInfo` first checks the translated host path, then returns an offset/size from `RsbIndex`; `Resources_GetAssetFileSize` currently reads the RSB index only. A future overlay therefore needs a profile-scoped root, safe path mapping and matching overrides in both hooks, plus a test proving the original OBB is untouched. No engine source was modified in this review.


## 2026-12-13 - Optional native resource overlay

- Added pvz2native/src/runtime/resource_overlay.cpp and its header. The resolver maps guest asset names under an explicitly configured root, checks canonical containment, reports the real size, and rejects traversal, unsafe Windows names, No_Backup, overlay metadata, main.rsb, and OBB files.
- Added optional [mods] resource_overlay configuration. Empty is the default. Resources_GetAssetFileInfo and Resources_GetAssetFileSize share this resolver and fall back to the existing RSB index on a miss.
- Updated mods/README.txt to distinguish staging from Launcher install/activation. Launcher config/state and all game data remain unchanged.
- Verified pre-edit backups under _task_backups/NativeResourceOverlay-20261213/ by SHA-256.
- Build: CMake Release pvz2native clean-first build in C:/Users/mark1/AppData/Local/Temp/PVZ2PC_SandboxToolkit_Build_20261213 -> exit 0. Existing MSB8029 and MSVC warnings remain. New artifact: 7,620,608 bytes, SHA-256 0BACF389463E1C384A07D9A20749E0A6D2009995C740ED5C310C675A55F9A553. Previous temporary EXE preserved with SHA-256 B2652D7E248D9D98F571E4CBFF609806BCD20D7E7225D300B25D842F98D0B3B2.
- Isolated MSVC harness passed 11 resolver cases plus config default/relative/absolute handling; symlink escape test passed. py -3.14 -m unittest discover tools/tests -v -> 29/29 PASS.
- Game asset override and gameplay were not tested; no game was started.

- Build diagnostic: the first incremental attempt failed with LNK2019 for resource_overlay::resolve; CMake had the new source in the generated project, and the clean-first rebuild compiled it and linked successfully.

## 2026-12-13 — Launcher resource overlay por perfil

- Archivos: `Launcher/Pvz2Pc.Launcher/ResourceOverlayPackage.cs` (nuevo), `MainWindow.xaml`, `MainWindow.xaml.cs`, `Models.cs`, `LauncherStore.cs`, `mods/README.txt`.
- La pestaña Mods permite importar una carpeta de overlay staging. Solo copia recursos enumerados y validados por el manifiesto a un almacén separado por perfil y GameBuild. La selección/activación queda en el `state.json` del Launcher; los perfiles antiguos reciben valores vacíos por defecto y no se cambia su partida.
- El overlay queda desactivado después de importar. Al iniciar, si el perfil lo activó, el Launcher revalida esquema, versión del juego, rutas, duplicados y hashes, registra el manifiesto en el log/sesión y agrega `resource_overlay` a la configuración temporal. Si está desactivado no se emite esa clave.
- Se preservan los archivos de usuario existentes. La importación no edita OBB, saves, ELF ni M0.8.46g.
- Backup previo verificado por SHA-256: `_task_backups/LauncherOverlayActivation-20261213/` (incluye `mods/README.txt`).
- Build x64 Release en copia C: aislada: `dotnet build ... --configuration Release --output ... --verbosity minimal` -> exit 0, 0 warnings, 0 errors. El primer intento contra el árbol D: mezcló `obj` histórico y el temporal; no se limpiaron ni borraron esos artefactos. El build final usó una copia de fuentes sin `obj/bin`, cuyos cinco archivos modificados se verificaron iguales por SHA-256.
- Tests: harness de validación/importación -> 8 PASS; `py -3.14 -m unittest discover tools/tests -v` -> 29/29 PASS.
- Launcher UI y juego con asset overlay: no ejecutados. El binario compilado es un artefacto C: temporal de desarrollo, no un release ni una prueba de juego.
## 2026-12-13 — Sandbox Toolkit: historial de intervalos de frame

- `pvz2native/src/mods/sandbox_toolkit.cpp`: historial circular de intervalos ampliado de 120 a 3.600 muestras (hasta ~60 segundos a 60 FPS). La vista muestra muestras actuales/capacidad; el CSV existente conserva el orden cronológico.
- Backup anterior al cambio: `_task_backups/SandboxFrameHistory-20261213/`, SHA-256 del CPP original `24257141F92895552EE389A42BE4356645BD6006D33076446E83376CE830D4AC`.
- Build: comando `cmake --build C:\Users\mark1\AppData\Local\Temp\PVZ2PC_SandboxToolkit_Build_20261213 --config Release --target pvz2native --parallel 2` (usando CMake de Visual Studio 2022) -> exit 0. MSB8029 existente advierte que el build está bajo Temp; no aparecieron errores de compilación. El build regeneró headers SDL y recompiló dependencias antes de enlazar el runtime.
- Nuevo binario temporal: 7,620,608 bytes, SHA-256 `CB6ACBEFE940DB549FC575CEC2C3E7AD1525104576673985D65729AD49801BC2`. El EXE anterior y su map/z.dll se preservaron en `C:/Users/mark1/AppData/Local/Temp/PVZ2PC_SandboxToolkit_Preserved_20261213_0BACF389/`; hashes comprobados.
- No se inició PvZ2; el buffer más largo y la exportación no se probaron en una sesión real. Este cambio aumenta observabilidad, no FPS.
Exact commands for this cycle:
- `dotnet build C:\Users\mark1\AppData\Local\Temp\PVZ2PC_LauncherOverlayActivation_20261213\source\Pvz2Pc.Launcher.csproj --configuration Release --output C:\Users\mark1\AppData\Local\Temp\PVZ2PC_LauncherOverlayActivation_20261213\out-isolated --verbosity minimal` -> PASS.
- `dotnet run --project C:\Users\mark1\AppData\Local\Temp\PVZ2PC_LauncherOverlayActivation_20261213\overlay-tests\OverlayTests.csproj --configuration Release` -> 8 PASS.
- `py -3.14 -m unittest discover tools/tests -v` (from the project root) -> 29/29 PASS.
- `& 'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build C:\Users\mark1\AppData\Local\Temp\PVZ2PC_SandboxToolkit_Build_20261213 --config Release --target pvz2native --parallel 2` -> PASS.
## Corrección de capacidad de motor para overlays

- Revisión final detectó que M0.8.46g no contiene el resolver nativo añadido en el build de desarrollo. Se añadió `EngineRuntime.SupportsResourceOverlay` (false por defecto); la pestaña bloquea la activación cuando el runtime no lo declara y JUGAR aborta en vez de enviar una clave que el motor antiguo podría ignorar. Un overlay activo se puede desactivar incluso al seleccionar ese motor.
- Ningún motor está actualmente registrado con la capacidad en el `state.json` del usuario; ese estado no se modificó. M0.8.46g continúa utilizable sin overlay. La integración Launcher->runtime queda preparada, pero no se puede ejecutar overlay desde el runtime histórico.
- Rebuild Launcher C: aislado final tras este cambio -> exit 0, 0 warnings, 0 errors. DLL final 291,840 bytes SHA-256 `8B824995F8D8395BECC07485A561B2A62E199E8AC9DF43BBFDCEDC08BAD19138`; apphost EXE 162,816 bytes SHA-256 `B2C380ED42F7D3D9A50C17BFDE0AAD138B31ADD532BB062D0E72234CE9E63DDD`.
- El harness de overlay pasó 9 pruebas, incluyendo `SupportsResourceOverlay` apagado por defecto; la suite Python siguió en 29/29.
- No se ejecutó el Launcher ni PvZ2. Sin runtime registrado con soporte, el overlay sigue NOT TESTED en el juego.
## 2026-12-13 — Diagnóstico y reparación de F8 en Sandbox Toolkit

- `pvz2native/src/main.c`: conserva un único handler SDL para los pumps de arranque y juego. Añadió logs de foco, F8 recibido (repeat/window/focus), resultado del handler y llamada a Toolkit. La inicialización consulta `cfg->sandbox_toolkit`; el render del panel ocurre antes del swap.
- `pvz2native/src/mods/sandbox_toolkit.cpp`: añadió logs de init, F8 desactivado, apertura/cierre, foco de primer frame y cierres por X o Escape. La prueba observó `GL_CURRENT_PROGRAM=11` al presentar el panel; el Toolkit ahora dibuja con `glUseProgram(0)` y restaura el programa anterior después, para no usar el shader huésped en su renderer OpenGL fijo.
- `tools/tests/test_sandbox_f8_wiring.py` (nuevo): cuatro tests de source wiring para la inicialización, los dos loops SDL, toggle F8 y preservación del shader.
- Backups: `_task_backups/F8RenderBeforeFix-20261213/` guarda los dos fuentes antes del arreglo GLSL, SHA verificados contra manifiesto. La copia previa a las trazas se conserva en la carpeta F8 anterior bajo `_task_backups/`.
- Build CMake Release aislada: exit 0; warnings MSB8029 de los directorios Temp. EXE `CC792A9E8043E4914303FD814294A804E69C047EA193846F99AA7B1DF0D512AD`.
- Prueba real aislada de PvZ2 13.5.2: F8 abrió el Toolkit, captura PNG demostró panel/textos sobre `intro1`, X cerró por ratón y F8/Escape cerró por teclado. Suite Python: 33/33 PASS.
- El launcher instalado sigue apuntando a M0.8.46g histórico y no activa el Toolkit en su configuración; esta build no se integró en el Launcher para proteger `state.json` y los perfiles originales. Próximo paso: integración por un runtime/prueba aislados; no sustituir el ejecutable histórico.

## 2026-12-14 — Registro de cualquier motor local en el Launcher

- Nuevo `Launcher/Pvz2Pc.Launcher/LocalEngineRuntime.cs`: registra un EXE Windows x64 sin `runtime-manifest.json`. Valida cabecera MZ/PE y máquina 0x8664, calcula SHA-256, copia el EXE y las DLL de su carpeta (más `VERSION.txt` si existe) a `%LOCALAPPDATA%\PVZ2PCNative\Runtimes\local-<hash16>` sin sobrescribir, y guarda los hashes en `RequiredFiles`. El estado queda `Experimental` y `SupportedBuildIds` cubre las instalaciones ya registradas. Un archivo no PE x64 se rechaza con `InvalidDataException`; el mismo EXE no se registra dos veces.
- `MainWindow.xaml`/`MainWindow.xaml.cs`: campo «Nombre del motor (opcional)» y botón «Registrar motor (EXE)». Tras importar, el perfil activo selecciona el motor nuevo. El botón antiguo de paquete de desarrollo sigue disponible y separado.
- `LauncherStore.cs`: constructor opcional `rootDirectory` para pruebas aisladas; el valor por defecto no cambia.
- Nuevo `GlobalUsings.cs`: el SDK 10.0.402 no incluye `System.IO` ni `System.Net.Http` en los usings implícitos del proyecto WPF; sin esto la compilación falla (134 errores). No se cambió lógica.
- Build desde copia aislada en `C:\Users\mark1\AppData\Local\Temp\PVZ2PC_LauncherLocalEngine_20261214\source`: `dotnet build Pvz2Pc.Launcher.csproj -c Release -o ..\out --verbosity minimal` -> exit 0, 0 advertencias, 0 errores. DLL 326.144 bytes SHA-256 `67D293F60C1498B3B79A0D8184EE11566AA62BBF2DEBD7B37A70753E281615BA`; apphost EXE 162.816 bytes.
- Instalación: nueva carpeta `%LOCALAPPDATA%\PVZ2PCNative\Launcher\LocalEngineRegistration-20261214\publish`; el acceso directo de escritorio se actualizó a esa ruta y el .lnk anterior se conservó como `PVZ 2 PC Native Launcher.lnk.bak`. No se cerró la instancia abierta por el usuario.
- Motor pedido «Sandbox Toolkit – F8 Test» (EXE `...\Temp\PVZ2PC_F8_Test_20261213\engine\pvz2native.exe`, SHA-256 `2A0A763E55E05980C606ACFA92ABEEAD1DCB58B346700CAA3BCB5DBCF03C0648`) registrado con el importador de producción; copia verificada en `Runtimes\local-2a0a763e55e05980` con `z.dll` (SHA-256 `58802A37AB6864A68EB089DE61DC13C0B6B76C18966DA59BCB6F490846E9E345`). Backup previo de `state.json`: `Launcher\Backups\state-before-localengine-20261214-083822.json`.
- Captura real de la pestaña Ajustes con `--captura`: exit 0; el combo «Motor registrado» muestra «Sandbox Toolkit – F8 Test · Experimental» con el hash y la ruta del almacén.
- No se inició PvZ2 ni se pulsó JUGAR: compatibilidad, arranque y estabilidad de este motor no están probados. El estado mostrará «Experimental» hasta una prueba reproducible.

## 2026-12-14 — Sandbox Toolkit completo, F8 corregido, motor registrado y JUGAR verificado

### Causa real del rectángulo rojo de F8

- El Launcher tenía seleccionado `local-2a0a763e55e05980` (`Sandbox Toolkit – F8 Test`, SHA-256 `2A0A763E55E05980C606ACFA92ABEEAD1DCB58B346700CAA3BCB5DBCF03C0648`). Ese EXE se construyó antes del arreglo del shader: su log no imprime `guest_program` y su código no contenía `glUseProgram(0)` en el render del panel.
- La build de diagnóstico `CC792A9E8043E4914303FD814294A804E69C047EA193846F99AA7B1DF0D512AD` registró `guest_program=11` al abrir F8 y sí dibujó texto. El programa GLSL 11 del juego quedaba enlazado y el panel fijo heredaba ese pipeline; de ahí el bloque opaco.
- La implementación nueva guarda/restaura `GL_CURRENT_PROGRAM`, `GL_VERTEX_ARRAY_BINDING`, `GL_ARRAY_BUFFER_BINDING`, viewport, FBO de lectura/escritura, matrices y atributos; dibuja con `glUseProgram(0)` y `glBindVertexArray(0)`. El rectángulo desapareció en la prueba real.

### Interfaz nueva (`pvz2native/src/mods/sandbox_toolkit.cpp`)

- Cinco páginas con contenido real: RECURSOS, GAMEPLAY, HERRAMIENTAS, DIAGNOSTICO y CONFIGURACION.
- RECURSOS/GAMEPLAY: estado honesto; soles/monedas/gemas y herramientas de nivel marcados NO DISPONIBLE/PENDIENTE. No se añadieron botones decorativos ni se modifica la partida.
- HERRAMIENTAS: captura PNG del frame presentado, exportación CSV de intervalos y borrado del historial, todos conectados a funciones reales.
- DIAGNOSTICO: FPS, frame, intervalo actual, media, máximo, umbrales 16,7/33,3 ms, últimos frames lentos, registro de eventos con timestamps, GL/GPU, programa huésped, FBO, tamaño de ventana/drawable, capturas y última captura.
- CONFIGURACION: cinco interruptores persistentes por perfil (`sandbox_settings.ini`): historial de frames, registro de eventos, capturas, Escape cierra y bloquear entrada. Incluye restaurar valores; desactivar no borra datos.
- Ratón: pestañas, X, botones, hover y clics diferidos al render para usar los rectángulos reales. Teclado: F8, Escape, flechas y Enter. Escape consume también su key-up para que el BACK del juego no reciba una segunda pulsación.
- Responsive: escala y panel calculados desde el drawable; probado a 1920x1009 y 1349x729 con textos y controles completos.
- Hooks de QA sin efecto normal: `PVZ2_SANDBOX_TEST_OPEN` y `PVZ2_SANDBOX_TEST_TAB` abren una página concreta para capturas; el panel real sigue oculto por defecto.

### Build y pruebas

- Copia aislada de C: `C:\Users\mark1\AppData\Local\Temp\PVZ2PC_SandboxToolkit_Work_20261213`; build `...\PVZ2PC_SandboxToolkit_Build_20261213`.
- Comando: `cmake --build C:\Users\mark1\AppData\Local\Temp\PVZ2PC_SandboxToolkit_Build_20261213 --config Release --target pvz2native --parallel 2`.
- Resultado: exit 0; warnings existentes MSB8029 y C4996 (`fopen`, `localtime`, `sscanf`, `getenv`) del código heredado. Sin errores.
- Artefacto: `pvz2native.exe` 7.646.208 bytes, SHA-256 `F8453C8FF7673DE3779123F21D3214697C1C2E13B5908C061872B0FFD8FF857A`; `z.dll` SHA-256 `58802A37AB6864A68EB089DE61DC13C0B6B76C18966DA59BCB6F490846E9E345`.
- Fuente: `sandbox_toolkit.cpp` SHA-256 `5E437BBB6B5423A294BCB24409958F0F554FF10C5FE98724199B529126E1DDCE`; `main.c` sin cambios `F562E9F5469B7DC9D871049202909F32E9D33DDDBE6B45FDDD6EA8296E014186`.
- `python -m unittest discover -s tools/tests -p 'test_*.py'` -> 40/40 PASS. El test de wiring cubre F8, ambos pumps SDL, shader/VAO/viewport/FBO, cinco páginas, estados pendientes, clic diferido, persistencia, herramientas y registro de eventos.
- Backup previo del fuente: `_task_backups/SandboxToolkitFullUI-20261214/pvz2native/src/mods/sandbox_toolkit.cpp` (SHA-256 `114B77A24295A438CEAB114DB3D9E0D10D011F14D94A877CF2E65315E67EF201`).

### Prueba in-game real

- Sesión aislada `%TEMP%\PVZ2PC_F8_FullUI_20261214`; `persist_saves=0`; SO/OBB de `D:\PVZ2PC\RECUPERACION_M0846_TEST\GameVersion` en solo lectura.
- Capturas: `snapshot_frame_3000.png` (RECURSOS), `3400` (HERRAMIENTAS con CAPTURA OK y CSV GUARDADO), `4200` (redimensionado 1349x729), `5000` (F8 reabierto) y `5400` (Escape cerrado). El diagnóstico se verificó en `snapshot_frame_3400.png` de la sesión previa (1920x1009).
- Log: `Logs/runtime-20261214T183449-tab2.log`; clics reales `tab selected by mouse` para GAMEPLAY/HERRAMIENTAS/CONFIGURACION, `overlay closed by X`, `overlay opened` por F8 y `overlay closed by Escape`. El proceso siguió vivo y a 60 FPS después de Escape.
- Captura del Toolkit: `Profile/sandbox/sandbox_capture_20261214_193609_78800_3029.png` (778.090 bytes). CSV: `sandbox_frame_intervals_1797273371_0.csv` (55.098 bytes, 3.119 muestras, columnas `sample_index,interval_ms,over_33_3_ms,over_16_7_ms`).
- Persistencia: `sandbox_settings.ini` con `frame_history=0` tras el clic; `sandbox_events.log` contiene CAPTURA, CSV, cierre por X, apertura por F8 y cierre por Escape.
- La primera prueba con rutas `/tmp` en `config.ini` falló al crear `sandbox_settings.ini`; era un error de la prueba, no del Toolkit. Se repitió con rutas `C:/...` y guardó correctamente.

### Launcher: registro y JUGAR

- Registro con `LocalEngineRuntime.Import` (código de producción): ID `local-f8453c8ff7673de3`, nombre «Sandbox Toolkit – F8 Test (UI completa)», estado Experimental, EXE y `z.dll` copiados a `%LOCALAPPDATA%\PVZ2PCNative\Runtimes\local-f8453c8ff7673de3`.
- Backup de estado: `%LOCALAPPDATA%\PVZ2PCNative\Launcher\Backups\state-before-fullui-engine-20261214-193749.json`. «Jugador 1» quedó con `PreferredEngineRuntimeId=local-f8453c8ff7673de3`.
- Captura real del Launcher (`--captura ... --pestana Ajustes` e `Inicio`) muestra el motor y el hash nuevos.
- JUGAR se probó con un perfil temporal aislado (build `eb19...`): el Launcher validó y arrancó `Runtimes\local-f8453c8ff7673de3\pvz2native.exe` (PID 21080, «booting: static constructors»). Luego se paró el juego, se restauró `state-before-jugartest-20261214-193909.json` y se borraron el perfil y las sesiones temporales.
- Hallazgo: el build `cac41...` se rechaza por falta de `libNimble.so`; el build `eb19...` pasa. No se modificó ningún build ni la partida.
- Integridad: M0.8.46g `2B05ED4388FC3213CC22F526DFD9987B6BD835FEA7F592674E9DB8A3922B4981`; OBB `7EF2889B9A56BC208405304DB2AAF238EE532F858A7BCBE73F98AD8966AA589B`.

### D: — diagnóstico no destructivo

- WD Elements SE SSD, serie 240890400003, 1 TB USB, disco `Healthy/OK`; volumen exFAT `Warning/Full Repair Needed` y dirty bit activo («contiene errores»).
- Sin eventos de disco/NTFS/volmgr/usbstor Error/Warning en 7 días. SMART no disponible sin elevación.
- Prueba propia eliminada: 64 MiB escritos en 212 ms; lectura + SHA-256 en 357 ms; 100 archivos pequeños en 571 ms; rename 9 ms; sin errores. Hashes de archivos críticos intactos.
- `chkdsk D:` solo lectura: «Acceso denegado» (volumen en uso), llegó al 38 % en 120 s y se cortó por timeout. No se ejecutó `/f`, no se formateó y no se escribió ninguna reparación.
- Recomendación: backup de datos críticos y `chkdsk D: /f` en mantenimiento con autorización; el aviso no prueba por sí solo un fallo del disco.

### Pendiente / límites

- No se probó el Toolkit con el perfil real «Jugador 1» desde el acceso directo; sí con perfil temporal, misma ruta de motor y misma build.
- RECURSOS/GAMEPLAY no tienen hooks verificados: siguen pendientes y así se muestran. No hay función real de soles, monedas, gemas, niveles, World Keys ni Mummy Memory.
- World Keys clásicas y Mummy Memory siguen BLOCKED por falta de datos 5.2.1 verificables. No se tocaron partidas.
- Mods in-game, tienda local, partidas internas múltiples y benchmark de rendimiento no se implementaron en este ciclo.
- El bundle `cac41...` incompleto debe etiquetarse o bloquearse para JUGAR; el `eb19...` es el que funciona.

## M0.8.47 — rendimiento medido, perfiles y benchmark (2026-12-14)

### Qué se cambió
- `pvz2native/include/pvz2native/config.h` y `src/config.cpp`:
  - nuevo `[video] vsync` (bool, por defecto 1);
  - nuevo `[video] maximize_after_boot` (bool, por defecto 0);
  - se descartaron `render_scale` y `high_dpi` tras medir que no cambiaban la textura interna; no quedan como opciones expuestas.
- `pvz2native/src/gfx/frame_limiter.c`: respeta `vsync=0` con un límite finito; `fps_limit=0` sigue desactivando vsync. El mensaje de arranque indica el estado real.
- `pvz2native/src/main.c`: si `maximize_after_boot=1` y la ventana no se maximizó al crearla, llama a `SDL_MaximizeWindow` **después** del boot y mantiene `g_game_w/h` en el tamaño de lanzamiento. Así el juego dibuja a 1280x720 y el host escala el frame a la ventana.
- `pvz2native/src/session.cpp`: la línea `[perf]` de cada 10 s añade P50/P95/P99 del intervalo real entre frames y cuentas de frames >16,7/33,3/100 ms. El cálculo es local, una vez por ventana; no altera el juego.
- `Launcher/Pvz2Pc.Launcher/Models.cs`, `MainWindow.xaml`, `MainWindow.xaml.cs`:
  - perfiles Ultra/Alto/Medio/Bajo/Muy bajo; escriben `width`, `height`, `maximize_after_boot`, `vsync`, `fps_limit` y `maximized` reales;
  - controles separados de VSync y FPS; el perfil se guarda y se recalcula como «Personalizado» si el usuario cambia un valor;
  - corregido un fallo de carga: seleccionar el ComboBox durante `LoadSettingsIntoControls` disparaba `ProfileCombo_Changed` y aplicaba Ultra al cambiar de perfil. Ahora se suprime con `_applyingPreset`.
- No se tocó la lógica del juego, la precisión `safe`, el OBB ni las partidas originales.

### Por qué
- El motor pedía una textura interna de 2922x1536 para una ventana de 1920x1009 (escala DPI). Eran 4,49 Mpx por frame; con 1280x720 la textura es 1365x768 (1,05 Mpx), un 76,7% menos. La GPU del Día 14 bajó de 24% a 8% sin cambiar los 60 FPS.
- El hilo de ventana sigue dominado por el JIT (~62%) y las transiciones siguen teniendo picos de 620–1.132 ms; no se enmascararon.

### Build y artefactos
- CMake (Visual Studio 17 2022, x64), target `pvz2native`: `build-win64-sandbox-20261213/pvz2native/Release/pvz2native.exe`.
- EXE vigente: 7.650.816 bytes, SHA-256 `2EC70CAF6340771D946DCAFD87532B2D7A50136227B9272835618D80E2FBFE7C` (corrige el contador de frames >16,7 ms; el build anterior `8035EBCC…` queda preservado).
- `z.dll` nuevo: SHA-256 `BAC850D8D94CEB3966A5E759C380C7ABD42A4E83FD8FEF9320A0E84999A77C29`.
- Launcher Release: `Launcher/Pvz2Pc.Launcher/bin/Release/net10.0-windows/PVZ2 PC Native Launcher.dll`, 330.752 bytes, SHA-256 `95DCB32FDFED8314141C6978759182E913D5A5DFC8492B540FF109F70BC3B468`; `dotnet build -c Release` con 0 errores.
- Runtime instalado: `%LOCALAPPDATA%\PVZ2PCNative\Runtimes\local-2ec70caf6340771d` (EXE + `z.dll`). Registro en `state.json` como Experimental; backups `state.backup-before-m0847.json` y `state.backup-before-perfcount-20261214.json`. El runtime `local-8035ebcce1094e7e` ya no está asignado.
- Corrección del benchmark: `session.cpp` contaba `onDrawFrame >16,7 ms` como «frames over 16.7». Ahora cuenta el intervalo real entre frames (`over_16`). P50/P95/P99 no se vieron afectados. Verificado a 30 FPS en menú: 30,0 FPS, P50 33,37, P99 34,71 ms, 301/301 >16,7, 0 >100.
- F8 verificado en el build `2EC70CAF` a 30 FPS: `SDL F8 keydown` y `overlay opened`; el panel se abrió sin cerrar el juego. No se modificó el Toolkit.
- F845 intacto: `F8453C8FF7673DE3779123F21D3214697C1C2E13B5908C061872B0FFD8FF857A`; M0.8.46g intacto; OBB `7EF2889B9A56BC208405304DB2AAF238EE532F858A7BCBE73F98AD8966AA589B`.

### Logs de referencia
- Baseline F845: `%TEMP%\PVZ2PC_StoreTest_20261214\Logs\bench_base_final.log`, `bench_level1920_f845_final.log`.
- M0.8.47 1280: `bench_720auto_final.log` (mapa, selector y Día 14), `bench_720auto.log`.
- Perfil Bajo: `%TEMP%\PVZ2PC_StoreTest_20261214\perf30.log` (menú, 30 FPS, benchmark corregido).
- Launcher: sesión `20261214T202336953Z-a1c9b010`, `config.ini` con 1280x720 y `maximize_after_boot=1`; `runtime.log` con `frame texture 3 (1365x768)` y F8.

### Límites
- Perfil Bajo/Muy bajo y 30 FPS no se probaron en un nivel; no hay hardware modesto disponible.
- El pico de carga de recursos y la compilación inicial de shaders no se optimizaron. La carga asíncrona de recursos queda pendiente y requiere verificar orden, hilos y estabilidad.

## Perfiles del Launcher coherentes + harness (2026-12-14, 22:00)

### Qué se cambió
- `Launcher/Pvz2Pc.Launcher/Models.cs`:
  - nueva constante `GameSettings.CustomProfile = "Personalizado"`;
  - `Normalize()` ya no reescribe «Personalizado» como «Alto» (el estado personalizado se perdía en cada carga);
  - `ApplyPerformanceProfile("Ultra")` pasa a `FpsLimit = 120` con VSync y resolución completa. Antes Ultra y Alto tenían valores idénticos: `MatchingProfile()` devolvía siempre Ultra y elegir Alto no cambiaba nada.
- `Launcher/Pvz2Pc.Launcher/MainWindow.xaml.cs`: al cargar los ajustes, `PerformanceProfile = MatchingProfile()` deriva el nombre de los valores guardados, de modo que el ComboBox nunca muestra un perfil que los valores no cumplen. Texto de ayuda de Ultra actualizado.
- `Launcher/Pvz2Pc.Launcher/MainWindow.xaml`: etiqueta de Ultra «resolución completa, hasta 120 FPS».
- Nuevo `Launcher/Pvz2Pc.Launcher.Tests` (consola net10.0 que compila `Models.cs` y `ElfDependencyInspector.cs`): comprobación repetible de presets sin abrir ventanas ni leer archivos del juego.

### Por qué
- Estado real encontrado: `FpsLimit=120` con `PerformanceProfile="Alto"`. La UI mostraba «Alto» y volver a 60 FPS desde ese ComboBox era imposible (no hay `SelectionChanged` si el elemento ya está seleccionado).
- Dos presets con los mismos valores son una etiqueta decorativa; el usuario pidió no tener controles sin función.

### Build, prueba y despliegue
- `cd Launcher/Pvz2Pc.Launcher && dotnet build -c Release` -> 0 advertencias, 0 errores. DLL 330.752 bytes, SHA-256 `7F44860B15FC3782DDA43265F8F37AA3F4D9758D2D7BEC618BEDAA5EECB025CB`.
- `cd Launcher/Pvz2Pc.Launcher.Tests && dotnet run -c Release` -> 12/12 PASS, `ALL PASS`, exit 0 (12 comprobaciones: Personalizado persiste, Alto restaura 60, Ultra ≠ Alto, los cinco presets, fps inválido, tamaño de ventana a medias, estado real del Launcher).
- Copia desplegada en `%LOCALAPPDATA%\PVZ2PCNative\Launcher\RepairBuild\PVZ2 PC Native Launcher.dll`; hash de destino verificado. La instancia abierta mantiene la DLL anterior en memoria.
- No se recompiló ni se tocó el motor; el runtime vigente sigue siendo `2EC70CAF…FE7C` y F845 sigue intacto.

### Evidencia de la sesión real (no modificada)
- `%LOCALAPPDATA%\PVZ2PCNative\Sessions\71764f02…\eb19…\runs\20261214T205525906Z-72628533\session.json` y `runtime.log`: 32 ventanas `[perf]`, 33.211 frames, FPS mediana 118,9, P95 mediana 9,7 ms, 31 frames >100 ms; arranque con pico de 3.618,8 ms.
- Captura de la ventana en juego: `%TEMP%\live_game_now.png`.

### Límites
- El fallo de etiqueta se corrigió y se probó a nivel de lógica y compilación; **no se vio** la UI nueva funcionando porque el Launcher estaba abierto con la DLL anterior y la partida en curso.
- Las pausas >100 ms no se explican todavía; el siguiente paso es un A/B con el registro detallado apagado.

## Medición del perfil Bajo y límites del arnés de prueba (2026-12-14, 22:50)

### Qué se hizo
- Se ejecutó el runtime `2EC70CAF…FE7C` con una configuración desechable (`%TEMP%\PVZ2PC_Bajo30_20261214\config30.ini`): 1280x720, `maximize_after_boot=1`, `fps_limit=30`, `vsync=1`, `verbose=0`, `persist_saves=0`, perfil copiado.
- Se navegó con clics posteados (`WM_LBUTTONDOWN/UP`) y se verificó cada pantalla con capturas internas del motor (`PVZ2_SNAPSHOT_ON_REQUEST=1` + `snapshot.request`), porque la pantalla estaba apagada y `PrintWindow`/`BitBlt` devolvían negro.
- No se modificó código del motor ni del Launcher en este ciclo.

### Resultado
- 38 ventanas, 10.763 frames, mediana 30,0 FPS; P50 33,26–33,39 ms; P95 34,7–35,7; P99 35–39; 0–1 pausas >100 ms por ventana en estado estable.
- Arranque: 12,0 FPS en la primera ventana, pico 3.617,8 ms; 30 frames >100 ms en total (0,28 %).
- El botón «¡A POR ELLOS!» del selector de semillas no responde a toques sintéticos; el nivel no se pudo iniciar. Semillas, pausa, navegación y alquiler sí responden.

### Límites
- Gameplay a 30 FPS sin medir. La velocidad de simulación en un nivel sigue sin verificarse.
- El bloqueo observado una vez tras abrir el diálogo de alquiler sin red no se reprodujo en la corrida siguiente; no se trata como bug confirmado.

## Gameplay a 30 FPS verificado (2026-12-14, 23:10)

### Qué se hizo
- Se descubrió por qué el selector de semillas no arrancaba: **hacen falta los 6 huecos de semillas llenos**. Con 5, el botón «¡A POR ELLOS!» está deshabilitado y no responde a ningún toque. Se llenaron los 6 y el nivel arrancó.
- Nivel Antiguo Egipto Día 14 con `1280x720`, `fps_limit=30`, `vsync=1`, perfil desechable y `persist_saves=0`. Se jugó hasta la derrota (los zombis llegan a la casa).
- No se modificó código del motor ni del Launcher.

### Resultado
- 12 ventanas del nivel (3.603 frames, ~2 min): mediana 30,0 FPS (mín. 29,6); P50 33,25–33,38 ms; P95 34,47–34,87; P99 34,85–40,65; 2 pausas >100 ms; `onDrawFrame` 3,1–4,2 ms.
- Velocidad: `dependencies/libc_time.cpp` responde `clock_gettime`, `time` y `gettimeofday` con el reloj real del sistema; el limitador de frames solo espera antes del swap. El tope de FPS no altera la simulación.

### Límites
- No se hizo una comparación cronometrada 30 vs 60 FPS del mismo nivel; la igualdad de velocidad se apoya en el reloj real del invitado y en que el nivel se completó con normalidad.
- Los toques sintéticos no colocaron plantas (el contador de soles no bajó); el nivel se jugó sin plantas.

## Sandbox Toolkit: PROCESO en DIAGNOSTICO (2026-12-15)

### Archivos modificados
- `pvz2native/src/mods/sandbox_toolkit.cpp`: bloque `PROCESO (HOST)` en la pestana DIAGNOSTICO. Mide RAM (working set y privada), CPU del proceso, hilo mas activo, hilos y tiempo activo. Muestreo cada 1 s como maximo. Solo Windows (`#define NOMINMAX` antes de `windows.h`, enlace con `psapi.lib`); en otros sistemas muestra «no disponible».
- `tools/brace_check.py`: helper temporal, eliminado.

### Compilacion y prueba
- `cmake --build build-win64-sandbox-20261213 --config Release --target pvz2native` → OK. SHA-256 del exe: `222337142A51E2B37DE0A7B4C35F237148A6C0785CD10E00D858DB5E0D411694`.
- Ejecucion con `PVZ2_SANDBOX_TEST_OPEN=1 PVZ2_SANDBOX_TEST_TAB=3`, `config_toolkit.ini` (perfil descartable, 30 FPS), captura interna a los ~80 s. La pestana muestra los valores y el pie queda libre.

### Fallos corregidos
- `windows.h` sin `NOMINMAX` rompia `std::min({...})`.
- La primera distribucion (5 lineas en la columna derecha) desbordaba la pagina; ahora son 2 lineas compactas.

### Pendiente
- Otros sistemas (no Windows): sin probar.
- El tiempo de carga y la GPU siguen sin medida formal en el panel.

## Tienda original con catálogo local — 2026-12-15

### Arquitectura
- Se mantiene la tienda original de PvZ 2 (interfaz, navegación, diseño y estructura); no se creó tienda independiente ni se añadió tienda a Sandbox Toolkit F8.
- La economía es interna del motor: las compras soft usan `SoftCurrency`/`SoftCost` del `MARKET_SCHEDULE.RTON` original y el saldo local (`c`, `g`) del perfil; no hay Google Play, Android Billing, pagos externos ni pagos reales.
- `pvz2native/src/runtime/store_catalog.cpp` y `.h`: parser del catálogo INI (`<sku> = coins|gems <precio>`), generación del catálogo por defecto con los 2100 productos soft originales, aplicación de cambios y parcheo RTON en memoria. Cada producto usa una sola moneda; las líneas con dos monedas se ignoran como inválidas. Los productos premium/real-money se rechazan (`premium_refused`).
- `pvz2native/src/runtime/guest_zlib.cpp`: hook tras el inflado por bloques del grupo RSG 414; escaneo de memoria del invitado para localizar y parchear las 3 copias del RTON.
- `pvz2native/include/pvz2native/config.h`, `pvz2native/src/config.cpp`: clave `[store] catalog` (vacía = `<userdata>/store_catalog.ini` si existe).
- `pvz2native/src/dependencies/libz.cpp`: hook de `z_uncompress` para la ruta de descompresión directa; sin probes temporales.

### Correcciones de esta fase
- El motor lee el RTON con la longitud original de su entrada de directorio; un crecimiento de 1 byte dejaba la tienda vacía. `patch_schedule_bytes` ahora exige `output.size() <= original_len`.
- Si un cambio de precio/moneda crece, se acorta solo lo necesario el campo desarrollador `Comment` (no visible), conservando su etiqueta y el número de entradas de la tabla de cadenas; si el espacio no alcanza, la línea se omite con `growth_skipped`. En las pruebas `growth_skipped=0`.
- Resumen de catálogo emitido una sola vez (antes se repetía por cada copia RTON) y eliminado el aviso de grupo no relacionado.
- Límite conocido: el icono del botón del diálogo de confirmación usa el sufijo original del SKU (`.coins`/`.gems`) mientras que tarjeta, texto y débito usan la moneda configurada. No se modificó el SKU para no afectar el otorgamiento. Los 3 productos con `SoftCurrency` en token de tabla `0x90` omiten cambio de moneda por `table_guard`.

### Verificación
- Compilación Release: exit 0; EXE `build-win64-sandbox-20261213/pvz2native/Release/pvz2native.exe`, SHA-256 `45B3F062E51DFF0E1EFDC5F742C613432F14054CA41734C25E2E6F93259E9AD0`.
- Perfil desechable `%TEMP%/PVZ2PC_StoreCatalog_20261215`: catálogo de prueba con `.10.coins = gems 7`, `.25.coins = coins 1111/111`, `.50.gems = coins 7000`; línea premium `POTW_shadowpeashooter_T10 = coins 1` rechazada; línea inválida de dos monedas ignorada. Log: `changed=3 premium_refused=14 growth_skipped=0`, 3 copias RTON parcheadas (`2178186→2178183`, `2178993→2178990`, `2179750→2179747`).
- Compras: 7 gemas (493→486, +10 semillas), 1111 monedas (9110→7999, +25 semillas), 7000 monedas con precio crecido (7900→900, +50 semillas); persistencia tras reinicio (493 gemas, 900 monedas, 135/250 semillas); `pp.dat` tras compra en gemas: `c=900`, `g=486`, 145/250 semillas y `mme` de los SKU.
- Errores: 99999 monedas con saldo 7900 abrió «Obtener monedas» sin débito; 500 gemas con saldo 493 abrió «Obtener gemas» sin débito. Reparto en pestañas principales: 124 monedas / 137 gemas (47,5 % / 52,5 %).
- Integridad: OBB `7EF2889B9A56BC208405304DB2AAF238EE532F858A7BCBE73F98AD8966AA589B`, F845 `F8453C8FF7673DE3779123F21D3214697C1C2E13B5908C061872B0FFD8FF857A`, M0.8.46g `2B05ED4388FC3213CC22F526DFD9987B6BD835FEA7F592674E9DB8A3922B4981`; perfiles originales sin cambios.

## Tienda original: integración Launcher y catálogo automático — 2026-12-15

### Causa
- La sesión real del usuario `20261215T160158771Z-afb84b1f` arrancó `Runtimes\local-2ec70caf6340771d\pvz2native.exe` (`2EC70CAF…FE7C`), motor previo al módulo de tienda; su log no contiene líneas `[store]`.
- El Launcher genera el `config.ini` sin `[store] catalog` y el perfil no tenía `store_catalog.ini`. El código anterior devolvía sin generar el catálogo por defecto cuando la clave estaba vacía y el archivo no existía.
- La pestaña «Promociones» de la captura son ofertas premium/real-money (`SoftCurrency none/0`); no son productos comprables con monedas/gemas y permanecen sin precio local.

### Archivos modificados
- `pvz2native/src/runtime/store_catalog.cpp`: si `[store] catalog` está vacío se usa `<userdata>/store_catalog.ini`; si falta, se genera el catálogo por defecto (2100 productos soft originales) y se aplica. Sin cambios en la lógica de parcheo RTON, compras ni rechazo premium.
- `pvz2native/include/pvz2native/runtime/store_catalog.h`, `pvz2native/include/pvz2native/config.h`, `pvz2native/src/config.cpp`: documentación de la clave actualizada.
- `_task_backups/StoreLauncherIntegration-20261215/register_runtime.py`: script de registro del runtime en el Launcher.

### Compilación y registro
- `cmake --build build-win64-sandbox-20261213 --config Release --target pvz2native` → exit 0. EXE `6C6691598928178841CEA367819B5B36122B5FFF0087704F44134FC191A3F50A` (7.733.760 bytes).
- Runtime instalado: `%LOCALAPPDATA%\PVZ2PCNative\Runtimes\local-6c66915989281788` (EXE + `z.dll` `BAC850D8…7C29`, hashes verificados).
- Backup de `state.json`: `%LOCALAPPDATA%\PVZ2PCNative\Launcher\Backups\state-before-store-catalog-20261215-171851.json`. Se añadió la entrada `local-6c66915989281788` y el perfil activo «Jugador 1» quedó con `PreferredEngineRuntimeId=local-6c66915989281788`.

### Pruebas (perfil desechable `%TEMP%/PVZ2PC_StoreAuto_20261215`)
- Config sin `[store] catalog` y sin `store_catalog.ini`: al cargar la tienda se generó `Profile/userdata/store_catalog.ini`; log `generated default catalog` (2100 productos: 862 coins / 1238 gems; pestañas principales 124/137), `rules=2100 applied=3512 changed=0 premium_refused=13`, RTON original intacto. Captura `store_autogen.jpg` con pestaña Especial y precios originales.
- Tras editar la línea generada `seeds.shadowpeashooter.10.coins = gems 7`, segunda corrida: `changed=1`, `balance active coins=123 gems=138`, 3 copias RTON parcheadas `2178186→2178184`, `2178993→2178991`, `2179750→2179748`.
- El Launcher y el juego del usuario no se cerraron durante el registro; falta que el usuario cierre y reabra el Launcher para que cargue el estado nuevo. El perfil real creará su `store_catalog.ini` en el siguiente arranque.

## Intercambio local monedas → gemas — 2026-12-15

### Archivos
- `Launcher/Pvz2Pc.Launcher/SaveExchange.cs` (nuevo): intercambio 1000 monedas → 10 gemas sobre `pp.dat`; localiza los valores RTON `c` y `g`, soporta `0x21` (cero) y `0x24` (varint), crea `pp.dat.bak-exchange-<fecha>` y escribe de forma atómica.
- `Launcher/Pvz2Pc.Launcher/MainWindow.xaml`: botón «CAMBIAR MONEDAS → GEMAS» en Inicio y texto de ayuda.
- `Launcher/Pvz2Pc.Launcher/MainWindow.xaml.cs`: `HomeExchange_Click`; usa el `userdata` del perfil activo, bloquea si `pvz2native.exe` está en ejecución y muestra el saldo resultante.
- `pvz2native/src/runtime/store_catalog.cpp`: se mantiene el código de intercambio de paquetes de gemas para el catálogo, pero no se instaló un motor nuevo; el camino verificado es el botón del Launcher.

### Compilación e instalación
- `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release` → 0 errores; DLL `cdcf2935c0ce9687c9b108f8ef46552bc23b0d89`.
- DLL copiada a `%LOCALAPPDATA%\PVZ2PCNative\Launcher\RepairBuild` y `...\LocalEngineRegistration-20261214\publish`; backups `.bak-exchange-20261215`.
- `cmake --build build-win64-sandbox-20261213 --config Release --target pvz2native` → exit 0 (solo comprobación; el runtime instalado no se cambió).

### Pruebas
- Copia del `pp.dat` real: 13710 monedas / 0 gemas → 1000→10 → `c=12710`, `g=10`.
- Perfil `%TEMP%/PVZ2PC_ExchangeBuy_20261215`: 1000 monedas → 10 gemas; Papapum 3 gemas → `c=0`, `g=7`; log `PlantLevelInfo::AddXP: PlantName = potatomine, XP = 3`.
- Captura `launcher_home.png`: botón visible. Las capturas del juego en esa corrida salieron negras; el `pp.dat` y el log confirman la compra.

### Limitación
- Los paquetes de gemas de la tienda original siguen siendo real-money (`SoftCurrency none/0`); el intercambio es local desde el Launcher.

## Verificación de la tienda local, intercambio y table_guard — 2026-12-15

### Intercambio (botón del Launcher)
- Botón «CAMBIAR MONEDAS → GEMAS» presente en el Launcher instalado (texto en la DLL; hash de la DLL copiada a `RepairBuild` y `LocalEngineRegistration-20261214\publish` igual al del build fuente).
- Selección de perfil: `CurrentGameDataDirectory()` usa `ActiveProfile` + build seleccionado → `Profiles/<id>/GameData/<id>/userdata`; el `pp.dat` del perfil «Jugador 1» (id `71764f025da34a098664bc7ad40086a4`, build `eb19db6ce6799abad34851f3e55507f96b7d8a1170c2ef611dcae5f407d05b6e`) es el editado.
- Pruebas sobre copia desechable del `pp.dat` real (13710 monedas / 0 gemas), proyecto `/tmp/exchtest2`: 1000→10 → `c=12710`, `g=10`; segunda pulsación = otra vez -1000/+10 (11710/20); copias `pp.dat.bak-exchange-*` creadas; valores persistidos en el archivo (byte check: c=11710, g=20).
- Saldo insuficiente (`cost=999999`): lanza «No hay monedas suficientes», no crea backup y deja `pp.dat` intacto.
- Sin saldo negativo: `cost=13711` lanza; `cost=13710` deja `c=0`.
- Bug corregido: el backup usaba solo `yyyyMMdd-HHmmss`; dos intercambios en el mismo segundo fallaban (`IOException: file already exists`). Ahora se añade sufijo `-1`, `-2`, ... mientras exista.
- Launcher recompilado (`dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release` → 0 errores) e instalado (DLL `75b73118af48379c3d6c3b24aac99c5791f2866babe5de64790bfd9491a89382`).
- El perfil real no se tocó (sigue `c=13710`, `g=0`).

### table_guard: los 3 productos identificados
- `pvz2native/src/runtime/store_catalog.cpp` ahora registra al parsear el schedule: `pvz2: [store] product with table-token SoftCurrency: <sku>` y al omitir un cambio de moneda: `pvz2: [store] catalog: currency change skipped for '<sku>'`.
- SKUs encontrados: `com.popcap.pvz2.das.seeds.bloomerang.5.3g`, `com.popcap.pvz2.das.seeds.bloomerang.5.c1k`, `ecs_bonus_plant_seed_packets_200_ltecurrency_low` (su `SoftCurrency` se guarda como token de la tabla de cadenas RTON `0x90`; un cambio de moneda para ellos se omite para no crecer la tabla; el precio sí se puede cambiar).
- Motor recompilado: `cmake --build build-win64-sandbox-20261213 --config Release --target pvz2native` → exit 0 (solo warnings preexistentes de `std::filesystem::u8path`).
- Limitación conocida sin cambio: el icono del botón del diálogo de confirmación sigue la moneda del sufijo original del SKU aunque la tarjeta, el texto de precio y el débito usan la moneda configurada; no se tocó el SKU para no arriesgar el otorgamiento de la compra.

### Verificación del intercambio (ítems)
- 1. Botón en el Launcher instalado: PASS (texto en la DLL; hash igual al build).
- 2. Selección del perfil activo: PASS (ruta `Profiles/71764f025da34a098664bc7ad40086a4/GameData/eb19db6ce6799abad34851f3e55507f96b7d8a1170c2ef611dcae5f407d05b6e/userdata`).
- 3. Comprobación de saldo: PASS (`cost=999999` lanza «No hay monedas suficientes»).
- 4. Sin saldo negativo: PASS (`cost=13711` lanza; `cost=13710` deja `c=0`).
- 5. Descuento e incremento guardados: PASS (`c=12710`, `g=10`; el archivo con dos intercambios tiene c=11710, g=20).
- 6. Sin duplicados por pulsación: PASS (una pulsación = una vez -1000/+10; la segunda es otro intercambio independiente).
- 7. Copia de seguridad: PASS (backups con el estado previo; restaurables).
- 8. Persistencia: PASS (los valores persisten en `pp.dat`; el perfil real intacto).

### Registro del motor actualizado
- Runtime registrado en el Launcher: `local-4f69ab5b94dd0033` (sha del EXE `4F69AB5B94DD00333E2BA832AF72F3CB8724C3CCF7494FE93F41FFB77D41C62F`), asignado al perfil «Jugador 1».
- EXE y `z.dll` copiados a `%LOCALAPPDATA%\PVZ2PCNative\Runtimes\local-4f69ab5b94dd0033\`; el runtime anterior `local-6c66915989281788` se mantiene.

## 2026-12-15 — World Keys: variante clásica confirmada
- Decisión registrada en `REGISTROS de PROJECTO/FUNCIONES_DESEADas.md` §6: la variante clásica (1.7–5.2.1) con apertura libre del mundo de la llave.
- Evidencia fresca de la wiki ([World Key](https://plantsvszombies.wiki.gg/wiki/World_Key), [Update history](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history)): desde 1.7 a 5.2.1, una World Key por vencer el nivel Gargantuar de cualquier mundo; en 5.3.1 el «Keysplosion» de 10 llaves y en 8.9.1 la progresión lineal reemplazaron el sistema.
- **Sigue BLOCKED para la reconstrucción**: falta el paquete original 5.2.1 verificado (victorias de los niveles Gargantuar, IDs históricos, marcas de guardado). No se activó ninguna bandera, no se concedieron llaves y no se tocó ningún guardado.

## 2026-12-15 — World Keys: modelo host-side (reconstrucción) y pruebas

### Históricas verificadas (evidencia existente)
- IDs de mundos en el binario original (libPVZ2.so): egypt, pirate, cowboy, iceage, lostcity, future, dark, beach, eighties, dino, modern (marcadores `played_gargantuar_<mundo>`, `<mundo>_stargate_start`, `world_trophy_<mundo>`).
- Regla wiki de la variante clásica (1.7-5.2.1): una World Key por vencer el nivel Gargantuar de cualquier mundo; la llave permite abrir el mundo de la elección (sin cadena lineal).

### Reconstrucción propia (model host-side)
- Nuevo `tools/worldkeys.py`: modelo de datos y lógica sobre un perfil desechable. Estado persistido en `<perfil>/worldkeys.json` (version 1: victorias, keys, opened_worlds).
- Reglas de reconstrucción: una llave genérica por primera victoria contra el Gargantuar de un mundo; victoria repetida en el mismo mundo no da otra llave; cualquier llave abre el mundo de la elección; el mundo `egypt` está desbloqueado por defecto y los demás requieren una llave.
- `python3 -m pytest tools/tests/test_worldkeys.py -q` → 10 passed; `python3 -m pytest tools/tests -q` → 51 passed.
- Limitación: sin paquete 5.2.1 verificado no se puede confirmar que cada mundo tenga un nivel Gargantuar concreto ni integrar el gancho en el runtime; la integración real en el juego sigue BLOCKED. Siguiente prioridad: Mummy Memory.


## 2026-12-16 — World Keys: Keysplosion 5.3.1 (corrección del modelo e integración nativa host-side)

### Históricas verificadas (fuentes + recursos del proyecto)
- Wiki ([World Key](https://plantsvszombies.wiki.gg/wiki/World_Key), [Update history](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history), [Ancient Egypt - Day 8](https://pvz-rp.fandom.com/wiki/Ancient_Egypt_-_Day_8), [Dialogue](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Dialogue)): en 5.3.1 la primera victoria de Egipto - Día 8 concede una cadena de 10 World Keys (Keysplosion); cada llave abre uno de los otros diez mundos, en el orden que elija el jugador. El sistema clásico 1.7–5.2.1 era una llave por Gargantuar; 8.9.1 sustituyó las llaves por progresión lineal.
- Recursos 13.5.2: `WORLDS_EGYPT_WORLDMAP` → `worldId=2`, evento `egypt8` = `m_eventId=35`; `GAMEFEATURES` → 10 `feature_unlock_world_<world>` que mapean a `<world>_stargate_start`; cadenas `feature_worldkeys`, `feature_grant_worldkeys`, `WorldKeysCollected`, `CollectableWorldKey`, `WorldKeyGiftDialog.rton`.

### Corrección del modelo anterior (Python)
- `tools/worldkeys.py` reescrito al modelo Keysplosion: el estado v2 guarda `keysplosion_claimed`, `keys` y `opened_worlds`. La primera victoria de `egypt8` concede 10 llaves de golpe; las victorias repetidas y los demás niveles no conceden nada; cada mundo elegido gasta 1 llave; `egypt` está abierto por defecto; 11 IDs de mundo.
- `tools/tests/test_worldkeys.py` sustituido por 15 pruebas equivalentes del nuevo comportamiento (las 10 comprobaciones obligatorias). `python3 -m pytest tools/tests/test_worldkeys.py -q` → 15 passed.

### Integración nativa (host-side, configuración `[mods] keysplosion = 1`, por defecto off)
- Nuevo `pvz2native/include/pvz2native/runtime/worldkeys.h` y `pvz2native/src/runtime/worldkeys.cpp`: lector RTON propio, detección de victoria de egypt8 en `<userdata>/local_profiles` (`WorldID=2`, `EventID=35`, `PlayCount>=1`), estado persistente por perfil en `<userdata>/worldkeys_state.json` (v2, protección contra recompensa duplicada y por partida), y parcheo byte a byte de `global_save_data` para añadir cadenas `<world>_stargate_start` al array `m_unlockedGameFeatures` (respaldo `global_save_data.bak-worldkeys`). `global_save_data.hash` no se toca (algoritmo desconocido).
- Ganchos en `pvz2native/src/session.cpp`: `pvz2_worldkeys_session_begin` (antes de arrancar la biblioteca invitada, aplica el estado al guardado), tick cada 60 fotogramas y `pvz2_worldkeys_session_end` al cerrar. `config.h`/`config.cpp`: `worldkeys_keysplosion` / `[mods] keysplosion`.
- `pvz2native/src/main.c`: `--worldkeys-selftest <dir>` ejecuta la autocomprobación del módulo (máquina de estados y, si `<dir>/userdata` existe, flujo de perfil sobre copia desechable).
- API de host: `pvz2_worldkeys_level_victory`, `pvz2_worldkeys_open_world`, `pvz2_worldkeys_keys_held`, `pvz2_worldkeys_is_unlocked`.

### Pruebas ejecutadas
- Motor recompilado: `cmake --build build-win64-sandbox-20261213 --config Release --target pvz2native` → exit 0.
- `pvz2native.exe --worldkeys-selftest <dir temporal>` → PASS (20 comprobaciones): 0 llaves antes de egypt8; +10 en la primera victoria; repeticiones y otros niveles sin llaves; elección libre (modern primero, pirate segundo; 1 llave por mundo); persistencia tras recargar; estado de otra partida aislado; 10 llaves abren los 10 mundos; sin saldo negativo.
- Con copia desechable de `local_profiles` + `global_save_data` del perfil activo (el perfil real no se tocó): PASS (28 comprobaciones). egypt8 detectado → 10 llaves; tras abrir `modern` y `pirate`: keys=8, features aplicadas y respaldo creado. `tools/rton_dump.py` decodifica el `global_save_data` parcheado: `m_unlockedGameFeatures = ["pirate_stargate_start", "modern_stargate_start"]`, `m_unlockedMapGates = []` (resto del guardado intacto). Segunda pasada: no duplica recompensa ni features.
- Nuevo `tools/tests/test_worldkeys_engine.py` (4 pruebas, usa `--worldkeys-selftest` con RTON sintéticos desechables): passed. `python3 -m pytest tools/tests -q` → 60 passed.

### Limitaciones y estado real (no declarado terminado)
- NO verificado dentro del juego: no se lanzó una partida para jugar/forzar egypt8 ni se vio el mapa con mundos desbloqueados; las pruebas son de host/módulo y decodificación RTON.
- La elección de mundo no tiene interfaz en el mapa todavía: se hace por API de host/estado (`pvz2_worldkeys_open_world`), no por clic en el mapa.
- `global_save_data.hash` queda intacto; el efecto de la validación del juego sobre ese hash es desconocido.
- Reconstrucción basada en recursos 13.5.2 y fuentes comunitarias; no hay paquete 5.3.1 verificado. **World Keys no se declara completo**; Mummy Memory no se inicia hasta la verificación en juego.

## 2026-12-16 — M0.8.47: World Keys (Keysplosion 5.3.1) sobre el sistema del propio juego, probado jugando
Builds: `D:\PVZ2PC\DESARROLLO\logs_compilacion\pvz2_build_m0847a/b/c.log` (BUILD SUCCESSFUL). Copias: `worldkeys.cpp/.h.pre-m0847-ppdat.bak`,
`test_worldkeys_engine.py.pre-m0847-ppdat.bak`, launcher `*.pre-m0847-wk.bak`, `RecoveryInstaller.cs.pre-m0847-desarrollo.bak`.
- **Investigación con datos reales** (nuevas herramientas de solo lectura en `tools/diagnostics/`):
  - `rsb_extract.py`: extrae archivos con nombre de un RSB/OBB (descomprime el paquete zlib); sacados `GAMEFEATURES`,
    `WORLDMAPLIST`, `WORLDMAPDATA`, `COLLECTABLETYPES`, `WORLDKEYGIFTDIALOG`, `egypt8`, `egypt25` (a `DESARROLLO\pruebas\WK_20261216\data`).
  - `feature_table.py`: encuentra tablas de punteros a cadenas en libPVZ2.so → la **tabla de 135 nombres de funciones del juego**
    (`.data.rel.ro` VA 0x0296443C). `pp.dat → gf` guarda las funciones desbloqueadas como ÍNDICES de esa tabla:
    105..114 = `pirate…modern_stargate_start`, 38 = `played_gargantuar_egypt`, 26 = `feature_worldkeys`, 79 = `feature_grant_worldkeys`.
  - `find_pcrel_refs.py`: busca código ARM que carga una dirección con el idioma PIC (7 referencias a la tabla, todas en
    registro de tipos por reflexión).
  - `WORLDMAPLIST`: cada mundo tras Egipto es `UnlockedFrom: "<mundo>_stargate_start"`. `egypt25` (Zomboss) da
    `FirstRewardType worldtrophy / FirstRewardParam worldkey_pirate / GameFeaturesToUnlock [pirate_stargate_start, …]`.
    Existen los 10 `CollectableWorldKey` (`worldkey_<mundo>`, con icono, sonidos y diálogo). `egypt8` hoy no da nada.
  - `pp.dat → wmed`: eventos COMPLETADOS por mundo; Egipto = mundo 2, `egypt8` = evento 35 (`WORLDMAPDATA`).
    `local_profiles → PlayCount` cuenta intentos (no victorias).
- **`pvz2native/src/runtime/worldkeys.cpp` reescrito** (el diseño anterior escribía cadenas en `global_save_data`, archivo con
  `.hash` y que el juego no usa para los mundos): antes de que el juego lea su partida, si `wmed[w=2]` contiene 35 y no se había
  concedido → +10 llaves (estado en `<userdata>/worldkeys_state.json`, formato v2); cada mundo abierto con llave se añade a
  `pp.dat → gf` con el id de su `<mundo>_stargate_start` (lo mismo que hace el juego al dar una llave), copia previa
  `pp.dat.bak-worldkeys[-N]`, relectura de verificación antes de escribir, escritura atómica, sin duplicados; mundos que el
  propio juego ya abrió cuentan como abiertos sin gastar llave. Solo 13.5.2 (`sym().version`); en otra versión lo dice y no
  hace nada. Detección también en mitad de la sesión (cada ~10 s, solo estado; el guardado del juego no se toca mientras
  corre). Arreglado además el lector RTON heredado: no guardaba el valor de los enteros 0x08/0x10/0x12/0x26/0x40 (leía
  `"w": 2` como 0). Lector del estado tolerante a cualquier espaciado JSON (el launcher también lo escribe).
- **Launcher**: pestaña **World Keys** (llaves, estado de la Keysplosion, 10 mundos con «Abrir (1 llave)», confirmación),
  interruptor por perfil `WorldKeysEnabled` (de serie activado) → `[mods] keysplosion`. `WorldKeysState.cs` (mismo formato que
  el motor). `JugarRuntimeRegistrar.cs`: al arrancar registra el motor de `D:\PVZ2PC\JUGAR` por la vía normal
  `LocalEngineRuntime.Import` (copia + SHA-256, no ejecuta nada) y lo elige en los perfiles sin motor o con un motor «JUGAR ·»
  anterior. `RecoveryInstaller` busca también en `DESARROLLO` (la reorganización de hoy había movido `RECUPERACION_M0846_TEST`).
  `--captura` espera a que termine el arranque (`MainWindow.StartupCompleted`).
- **Acceso directo del escritorio**: apuntaba a `…\Launcher\LocalEngineRegistration-20261214\publish\`, carpeta que NO existe en
  este PC (launcher inutilizable). Copia del acceso anterior en `DESARROLLO\Backups\accesos_directos\`; ahora apunta a la
  publicación nueva `%LOCALAPPDATA%\PVZ2PCNative\Launcher\App\` (`dotnet publish -c Release -r win-x64 --self-contained true`).
- **JUGAR** = m0847c (SHA-256 `09a8cff5…b3b666`), anteriores en `JUGAR\anteriores\` (M0.8.46g, M0.8.45k); mapa de símbolos en
  `DESARROLLO\logs_compilacion\pvz2native_m0847c.map`. Este motor incluye el trabajo del otro agente (Sandbox Toolkit F8, catálogo
  local de la tienda que solo cambia artículos de monedas/gemas: «premium / dinero real / anuncios nunca se cambian»).

## 2026-12-16 — M0.8.48: modelo Python de World Keys con hito por versión
- `tools/worldkeys.py`: mapeo por versión del hito de Egipto (`< 7.1.1` → `egypt8`; `>= 7.1.1` → `egypt6`; por defecto 13.5.2), `parse_game_version`, `keysplosion_level_for_version`, `WorldKeys(..., version=...)`.
- `tools/tests/test_worldkeys.py`: adaptado a 13.5.2 (`egypt6`) + pruebas de 5.3.1 (`egypt8`) y 8.8.1 (`egypt6`), y de que `egypt8` no dispara en 13.5.2.
- `pvz2native/include/pvz2native/config.h`: comentario de `worldkeys_keysplosion` actualizado al diseño real (`pp.dat` `wmed` evento 6 / `gf`); sin cambio de código.
- Comando/prueba: `python3 -m pytest tools/tests/test_worldkeys.py tools/tests/test_worldkeys_engine.py -q` → 23 passed. No se recompiló el motor (solo cambió un comentario).

## 2026-12-16 — M0.8.48b: intercambio gemas → monedas + tasas configurables (Launcher)
- `Launcher/Pvz2Pc.Launcher/SaveExchange.cs`: `ExchangeCore`, `Exchange` (monedas → gemas) y `ExchangeGemsForCoins` (gemas → monedas); comprobación de saldo, aritmética `checked`, copia `.bak-exchange-*` única, escritura atómica.
- `Models.cs`: `ExchangeCoinCost`, `ExchangeGemGain`, `ExchangeGemCost`, `ExchangeCoinGain` (1000→10 / 10→800 por defecto) y validación en `Normalize()` (positivas, sin ida y vuelta rentable).
- `MainWindow.xaml/.cs`: botón «CAMBIAR GEMAS → MONEDAS», textos con tasas guardadas y tasas editables en Ajustes.
- Pruebas: `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release` → 0 errores; `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` → ALL PASS (24 checks). Copia desechable del pp.dat real: 13710/0 → 12710/10 → 13510/0, rechazo con 0 gemas, único campo cambiado `c` (rton_dump.py). pp.dat real intacto.
- No se lanzó la GUI ni se publicó el Launcher (no existe `%LOCALAPPDATA%\PVZ2PCNative\Launcher\App`).

## 2026-12-16 — M0.8.48c: pagina WORLD KEYS del overlay F8 conectada al modulo nativo
- `pvz2native/src/mods/sandbox_toolkit.cpp`: categoria «WORLD KEYS» (kCategoryCount=6, kWorldKeys=5), `draw_worldkeys_page` (llaves, Keysplosion recibida/pendiente, 10 mundos, boton ABRIR que llama a `pvz2_worldkeys_open_world`, estados ABIERTO/SIN LLAVES, aviso de reinicio) y estado `g_worldkeys_status`.
- `pvz2native/src/runtime/worldkeys.cpp` + `include/pvz2native/runtime/worldkeys.h`: `pvz2_worldkeys_available()`, `pvz2_worldkeys_claimed()`; guardas de sesion en `pvz2_worldkeys_level_victory` (0), `pvz2_worldkeys_open_world` (-1) y `pvz2_worldkeys_keys_held` (0).
- `tools/tests/test_sandbox_f8_wiring.py`: 6 paginas y comprobacion de que el panel usa la API real de World Keys (`pvz2_worldkeys_available/claimed/open_world/is_unlocked`).
- Compilacion: `cmake --build build-win64 --config Release --target pvz2native` -> OK, 7760896 bytes. Pruebas: `python3 -m pytest tools/tests/test_sandbox_f8_wiring.py tools/tests/test_worldkeys.py tools/tests/test_worldkeys_engine.py -q` -> 35 passed.
- Prueba in-game en copia desechable `DESARROLLO\pruebas\MODMENU_20261216`: captura `snapshot_frame_900.png` con la pestana WORLD KEYS (8 llaves, 2 mundos abiertos, 8 botones ABRIR). El fallo previo `__cxa_guard_acquire` era de la configuracion de la copia (faltaban `libNimble.so` y `libc++_shared.so` junto al `.so`), no del motor.

## 2026-12-16 — M0.8.48d: catalogo del Launcher con las cuatro versiones historicas prioritarias
- `Launcher/Pvz2Pc.Launcher/VersionCatalog.cs`: entradas 8.8.1, 7.1.1, 5.3.1 y 5.2.1 con `PriorityVersion = true`, `WorldKeysStage` (etapa A/B/C; Dia 8 antes de 7.1.1, Dia 6 desde 7.1.1), `VersionCode = 0`, sin hash ni descarga directa y compatibilidad «Sin motor adaptado · importacion local».
- `Launcher/Pvz2Pc.Launcher/MainWindow.xaml.cs`: linea «World Keys: ...» en la ficha y «VersionCode: no verificado» si es 0.
- `Launcher/Pvz2Pc.Launcher.Tests/Program.cs` + `.csproj`: compila `VersionCatalog.cs` y anade comprobaciones de honestidad y etapas.
- Verificado: `dotnet build ... -c Release` (0 errores) y `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/... -c Release` -> ALL PASS.

## 2026-12-17 — M0.8.49: el motor reconoce y arranca PvZ2 8.8.1 (APK/OBB del usuario)
- Paquete del usuario (fuera de Git): `D:\PVZ2PC\apk 8.8.1\` — APK APKPure 8.8.1 (sha256 a9ec620c…9ea1), manifiesto `com.ea.game.pvz2_row` versionCode **563**; OBB `main.563.com.ea.game.pvz2_row.obb` (663695360 bytes, cabecera `1bsr`). Librerías ARM32 extraídas del APK a `libs_extraidas_armeabi-v7a\` (libPVZ2.so sha256 390997e3…16d1, 29215476 bytes).
- `pvz2native/src/game/symbols.cpp` (copia `.pre-m0849-v881.bak`): entrada `8.8.1-row-arm32`. Direcciones leídas de las tablas JNINativeMethod del propio binario (0x1b69fe8, 0x1b6a010, 0x1b6a108, 0x1b6babc), global del AndroidAppDriver 0x1bfc76c (mismo en onDrawFrame y los tres Notify*), compuertas +0x13c/+0x144/+0x145/+0x146 (desensamblado), firma de GameAppInitialize = la de 9.6.1, pad 1. Herramientas: `DESARROLLO\analisis\v881\jni_tables.py`, `armdis.py`.
- Compilación: `cmake --build build-win64 --config Release --target pvz2native` → exit 0 (exe sha256 b78da14d…9d3a). Log `DESARROLLO\logs_compilacion\pvz2_build_m0849_v881.log`.
- Carpeta para jugar: `D:\PVZ2PC\JUGAR_8.8.1\Jugar 8.8.1.bat`, partida propia `D:\PVZ2PC\PARTIDA_8.8.1`.

## 2026-12-17 — M0.8.50: commit de seguridad, diagnóstico 8.8.1, overlay de hot-packages y Mummy Memory (en curso)
- Git: `.gitignore` ampliado (carpetas `build-*/`, `*.exe/*.dll/*.pdb`, capturas `*.png/*.jpg` fuera de SDL/third_party, binarios de `PRUEBAS_USUARIO_PVZ2PC`, `_task_backups/`, `dsh-plugins/`, `*.jsonl`, `*.bak`, código PopCap descompilado `tools/diagnostics/SexyAppFrameworkActivity.java` y volcados de desensamblado). Commit local `15eb342d` (271 archivos, sin APK/OBB/.so/arte). No se subió nada.
- `android_http.cpp`: registra método y URL de cada `AndroidHttpTransaction` (`[http] new transaction ...`). 8.8.1 solo pide cdn_config, menu_carousel, forceupdateconfig y los TAR de niveles; todas fallan (sin red). La causa del bloqueo tras la edad sigue sin identificar (ver T-M0.8.49b/T-M0.8.50).
- `libc_unistd.cpp`: con `PVZ2_TRACE_FS_PROBES=1` registra `stat/access` y `unlink` (con cadena de retorno por fp) de rutas `No_Backup`. Descubrimiento: 13.5.2 consulta `No_Backup/CDN.13.5/*` y `No_Backup/hotpackagestorage/*` (incluidos los 4736 `levels/<nombre>.rton`, `zombietypes.rton`, `levelmodules.rton`…) antes del OBB = el sistema de actualizaciones en caliente del propio juego. La carpeta se vacía al arrancar (función 0x13d455c llamada desde 0xc3bb84).
- Nuevo `[mods] hotpackage_overlay` (config.h/config.cpp, `vfs::translate_read`): carpeta de solo lectura servida como `hotpackagestorage`. Solo lecturas (`open` O_RDONLY, `fopen "r"`, `stat`, `access`) la ven; escrituras/borrados siguen yendo a la carpeta real, así el borrado del juego no toca el mod y nada finge éxito. Copias `.pre-m0850-hotpkg.bak`.
- `dynarmic_config.cpp`: al agotar el presupuesto de ticks imprime `[halt] pc/lr/sp` y direcciones de retorno de la pila.
- `tools/rton_write.py` (nuevo, MIT): codificador JSON→RTON; ida y vuelta idéntica en 17 RTON reales (`--selftest`).
- `tools/build_mummy_memory.py` (nuevo): genera Mummy Memory I/II/III para `levels/egypt7/16/23.rton` (días originales hasta 6.7.1), conservando la cabecera 13.5.2 de cada día. Campos/tipos/valores por defecto de `CamelMinigameProperties` leídos del binario (constructor 0x951100).
- Compilación: `cmake --build build-win64 --config Release --target pvz2native` → OK tras cada cambio.

## 2026-12-17 — M0.8.51: PvZ2 8.8.1 pasa de la pantalla de edad (avisos de Nimble)
- Causa encontrada: tras «Dinos tu edad», `AgeGate` (0xe0ab14) pasa la edad a `PlayerIdentityService::SetAge` (0xce5ef0) → `NimbleAgeVerificationService::setAge` (0x11c7f54), que no hace nada hasta que `NimbleLifecycleDriverImpl` (+9) está «listo». Ese indicador lo pone el aviso Nimble `nimble.notification.componentIndependentSetupFinished` (0x11c6c94), que en Android envía la parte Java de Nimble al terminar su configuración local (sin red). El motor no tenía Java Nimble → espera infinita en el fondo turquesa.
- `dex/hooks/nimble.cpp` (copia `.pre-m0851-notify.bak`): `BaseNativeCallback.<init>(int)` guarda objeto→id; `Utility.registerReceiver(nombre, receptor)` registra en el log cada aviso y, para `componentIndependentSetupFinished`, lo entrega con el nativo exportado `Java_com_ea_nimble_bridge_BaseNativeCallback_nativeCallback(env, receptor, id, Object[]{nombre, null})` (formato leído de `BridgeNotificationCallback` 0x1422746). Ningún otro aviso se inventa.
- `dex/hooks/google_play.cpp` (copia `.pre-m0851-cloud.bak`): la clase `com/popcap/SexyAppFramework/cloud/Cloud` con su ruta real; `Cloud_Connect`/`Cloud_attemptSilentSync` responden la verdad (sin Google Play Games) con el nativo del juego `Native_AuthStatusChanged(false)` si existe. `PVZ2_TEST_CLOUD_LOADED=1` (solo prueba) llama además `Native_CloudStateLoaded`.
- Diagnóstico nuevo: `PVZ2_TRACE_UNHOOKED=1` (primera llamada a cada método Java sin gancho), `PVZ2_PC_SAMPLE_FRAME/COUNT` (ventana del muestreo de PC), cadena de llamadas en `fopen` de escritura con `PVZ2_TRACE_FS_PROBES`.
- Compilación `cmake --build build-win64 --config Release --target pvz2native` → OK. `JUGAR_8.8.1\pvz2native.exe` actualizado (copia `.pre-m0851.bak`), sha256 854ebda3…

## 2026-12-17 — M0.8.52: 8.8.1 en el launcher con descarga directa verificada
- Partida del usuario: copia de seguridad `D:\PVZ2PC\COPIAS_PARTIDA\PARTIDA_8.8.1_20261217_190306` (pp.dat ya se guardaba, escrito 19:00).
- `VersionCatalog.cs`: 8.8.1 con versionCode 563, «Jugable con motor M0.8.51+ · World Keys originales (etapa C)», enlace `https://d.apkpure.net/b/XAPK/com.ea.game.pvz2_row?versionCode=563` (comprobado con HEAD: XAPK de 698643944 bytes; no se descargó). Nuevos `ExpectedSoSha256` / `ExpectedObbSha256` / `PinsContent`: libPVZ2.so 390997e3…16d1 y OBB 52cb39e5…c69f (copia probada del usuario; APK 34728790 + OBB 663695360 encaja con el tamaño del XAPK).
- `DirectPackageDownloader.cs`: si no hay SHA-256 del contenedor pero sí del contenido, verifica host, tamaño exacto y deja el hash al importador. `PackageArchiveImporter.cs`: rechaza el paquete si libPVZ2.so u OBB no coinciden. `MainWindow.xaml.cs`: textos del panel y de progreso. Copias `.pre-m0852-v881.bak`.
- `Pvz2Pc.Launcher.Tests`: comprobaciones nuevas de 8.8.1 (versionCode, URL, tamaño, hashes); 5.2.1/5.3.1/7.1.1 siguen solo importación.
- `D:\PVZ2PC\JUGAR\pvz2native.exe` → M0.8.51 (copia `.pre-m0851.bak`, VERSION.txt actualizado) para que el launcher registre un motor que soporta 13.5.2 y 8.8.1.
- Launcher publicado en `PRUEBAS_USUARIO_PVZ2PC\Launcher_0.2.2` e instalado en `D:\PVZ2PC\PVZ2PCNative\Launcher\App` (la anterior renombrada a `App.pre-m0852`, mismos archivos).
- Comandos: `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release` → 0 errores; `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/... -c Release` → ALL PASS; `dotnet publish ... -r win-x64 --self-contained true -o PRUEBAS_USUARIO_PVZ2PC/Launcher_0.2.2` → OK.
- No probado: abrir la GUI, la descarga real de 698 MB ni arrancar 8.8.1 desde el launcher (el usuario estaba jugando).

## 2026-12-17 — M0.8.53: 8.8.1 recuerda la edad (persistencia y componentes de Nimble)
- Causa: Nimble guarda la fecha de nacimiento con Java `PersistenceService.getPersistenceForNimbleComponent(...)` / `Persistence.setValue("birthdate", …)` y la recarga en `NimbleCppComponent_restore`, que en Android dispara la parte Java tras `NimbleCppComponentRegistrar.register(id)`. Sin Java, ni se guardaba ni se recargaba → «Dinos tu edad» en cada arranque.
- `dex/hooks/nimble.cpp` (copia `.pre-m0853-persist.bak`): persistencia local `<userdata>/nimble_persistence.json` ({componente: {clave: valor}}) con `setValue/getStringValue/getBoolValue/hasKey/clean/getIdentifier`; `NimbleCppComponentRegistrar.register/getComponentId`; antes de entregar `componentIndependentSetupFinished` se ejecutan `setup`, `restore` y `resume` de los 23 componentes registrados (orden de Nimble Java).
- `dex/jni_env.cpp`: `Persistence$Storage.DOCUMENT/CACHE/TEMP` devuelven objetos no nulos estables.
- Pruebas (copias `V881_CARGA_20261217` y `MM_20261217`): 1.º arranque edad 17 → `birthdate = 1261004400` (17-12-2009) guardado; 2.º arranque sin tocar nada → menú principal directo (captura FBO). 13.5.2 llega al menú (frame 3000).
- Instalado en `JUGAR` y `JUGAR_8.8.1` (copias `.pre-m0853.bak`), VERSION.txt M0.8.53 con «Soporta versionCode: 1064, 563».

## 2026-12-17 (noche) — M0.8.54: `log.log` en tiempo real (ns) + World Keys originales de 8.8.1 en el Launcher
- **Log de eventos (`log.log`)**: modulo nuevo `pvz2native/include/pvz2native/diagnostics/event_log.h` + `src/diagnostics/event_log.cpp` (API C `pvz2_event_log_open/close/flush/enabled/set_frame/write/printf`). Escribe `log.log` junto al ejecutable; al abrir rota el anterior a `log.prev.log`. Reloj de pared UTC con 9 digitos de fraccion (ns, `GetSystemTimePreciseAsFileTime` en Windows) + segundos desde la apertura (QPC, ns) + frame + tid + CATEGORIA + evento + detalles. Buffer de 256 KiB, volcado cada 200 ms / 256 lineas, al salir y desde el manejador de fallos. Se activa con `[log] event_log = 1` (por defecto 1; `0` lo apaga).
- **Que se registra** (una linea por evento): `SESSION` (open, boot, version, started, suspend_for_exit, exit), `WINDOW` (todos los eventos SDL), `INPUT` (teclado/raton/rueda/texto/ventana en crudo, `test_drag_down/up`, y cada evento entregado al juego: touch_down/up/move, key, back, text), `NATIVE` (cada llamada del host al juego en `run_guest_call`: etiqueta, offset, resultado, ms, imports, jni, ticks, retorno), `JAVA` (cada metodo Java enganchado o no: clase, hooked, retorno), `GUEST` (lineas `[libc++]`/avisos del juego), `IMPORT` (solo con `[log] trace = 1`, como la traza de stdout; + `trace_limit`), `WORLDKEYS` (sesion, estado, keysplosion, open_world), `HTTP` (peticiones y fallos), `SNAPSHOT`, `MOD` (overlay/hot-package), `CRASH` (excepcion del host + volcado).
- Instrumentados: `main.c`, `session.cpp`, `input_queue.cpp`, `liblog.cpp`, `jni_env.cpp`, `dynarmic_config.cpp`, `worldkeys.cpp`, `android_http.cpp`, `crash_handler.cpp`, `config.h/.cpp`.
- **World Keys de 8.8.1 — hallazgos verificados en el binario** (VA de archivo = VA ELF, `libPVZ2.so` 29.215.476 bytes): `CollectableWorldKey` typeinfo 0x1b44ed4, vtable 0x1b44db0 (ctor 0xc55fa4; 0xc56000 pasa los ids de feature 0x1a=26 y 0x4f=79 a 0xdb2ca8); `WorldMap_WorldKeyBank` typeinfo 0x1aca9bc, vtable 0x1aca8d0 (métodos 0x31da10, 0x31db70, 0x31dcbc, 0x31dd24; texto 0x1972ba0, refs 0x31d9e4/0x31dad8); `UIWorldMapWorldKeyBank` texto 0x19c0770 refs 0xf6a650/0xf6a8f8; imagen `IMAGE_UI_HUD_WORLDMAP_WORLDKEY_HUD` 0x19c8d7d ref 0x20926c; `UseKeyButton` texto 0x199a2e0 refs 0x9165c0/0x916640; `NumWorldKeys` 0x19d4898 (junto a stats `MinibossEgypt`…); `ReceivedWorldKey` 0x197c068 (junto a `CoinSpend`/`Transactions`), ref real 0x4c9cac (stats de fin de nivel, llama 0x106a958). Presentes `GrantWorldKeysSubsystem`, `WorldKeyGiftDialog`, `AdaptorGrantWorldKeysDialog`, `[GRANT_WORLDKEYS_*]`. En la partida 8.8.1 (`pp.dat`): `gf` contiene 26 y 79; `wmed` mundo `w:1` evento 6; sin campo de contador de llaves visible (`wsk: []` en la copia); el premio «Llaves de mundo» seguía pendiente en las capturas, **PENDIENTE** localizar el campo exacto del contador. Script `tools/diagnostics/rtti_vtable.py` (extrae vtables por RTTI); `tools/diagnostics/wk881_probe.py` es heuristico y no se usa como prueba.
- **Launcher**: `MainWindow.xaml`/`.xaml.cs` — `UsesOriginalWorldKeys()` (versionCode 563 / 8.8.1) oculta el interruptor, el contador y las tarjetas de la reconstrucción de 13.5.2 y muestra un panel con el sistema original de 8.8.1 (CollectableWorldKey con features 26/79, WorldMap_WorldKeyBank, UseKeyButton, NumWorldKeys/ReceivedWorldKey, premio del Día 6 y que el contador exacto no está confirmado). En 13.5.2 la pestaña sigue igual.
- Compilado: `cmake -S . -B build-win64` + `cmake --build build-win64 --config Release --target pvz2native` → exit 0; exe 7.812.608 bytes, sha256 1c213bb9a29ed8e0bfbc52656a575aeb41514c931647d65f3342fd940c77456b. `dotnet build` Launcher Release → 0 errores/0 avisos; `dotnet run` pruebas Launcher → ALL PASS.
- Pruebas in-game documentadas en `TEST_REPORT.md` T-M0.8.54: copia desechable 13.5.2 `LOG_20261217` (55 s, frame 1405, 60,1 FPS, `log.log` 1.086.407 bytes) y copia 8.8.1 `LOG_881_20261217` (32 s, frame 584, `log.log` 791.847 bytes, version=8.8.1-row-arm32).
- Instalado: `pvz2native.exe` copiado a `JUGAR` y `JUGAR_8.8.1` (copias `.pre-m0854.bak`), `VERSION.txt` M0.8.54. Launcher publicado en `PRUEBAS_USUARIO_PVZ2PC/Launcher_0.2.5`; la carpeta instalada `D:\PVZ2PC\PVZ2PCNative\Launcher\App` no se sustituyó porque el Launcher estaba abierto (PID 22180) durante la sesión.
- Límites: no se lanzó la GUI del Launcher ni se vio el panel nuevo; el volcado en salida limpia y el volcado en fallo no se provocaron en esta prueba (los tests terminaron por `timeout`); el campo exacto del contador de llaves de 8.8.1 sigue PENDIENTE; no se cambió el comportamiento World Keys de 13.5.2.

## 2026-12-17 (noche, continuación) — M0.8.55: `log.log` como herramienta de investigación + herramientas y comparación 13.5.2/8.8.1

- **Motor de log v2** (`diagnostics/event_log.h/.cpp`, `config.h/.cpp`, `main.c`, `session.cpp`, `crash_handler.cpp`, `dynarmic_config.cpp`, `libc_stdio.cpp`, `libc_unistd.cpp`, `android_game_app.cpp`, `worldkeys.cpp`, `nimble.cpp`, `store_catalog.cpp`): conserva las columnas M0.8.54 (`UTC(ns) | +segundos | f= | t= | CATEGORÍA | evento : detalles`) y añade:
  - `seq=N` en todos los eventos y `cid=N` dentro de ámbitos de correlación por hilo (`pvz2_event_log_begin/end`; World Keys victoria/apertura de mundo).
  - Comentarios `# session: id=... format=2 mode=... max_bytes=... started=... pid=...`, `# options: only/exclude`, `# identity: at=... engine=... exe=... version=... so=...` (se completa con la versión detectada) y `# details:`. Corregido un fallo detectado en prueba: el `sanitize()` del encabezado se comía el salto de línea tras `# identity` (en la cabecera de una rotación se pegaba `# details`); ahora el salto se añade después de sanear.
  - Opciones `[log]`: `event_log_mode` (`normal|detailed|deep|specialized`, por defecto `detailed`), `event_log_categories` (lista blanca), `event_log_exclude` (lista negra; `CRASH` nunca se filtra), `event_log_max_mb` (64 MiB por defecto; `0` = solo rota al arrancar).
  - Modos: `normal` = nivel 1 (`SESSION WINDOW WORLDKEYS SAVE STORE PROGRESS SCREEN HTTP SNAPSHOT MOD CRASH ERROR`); `detailed` = nivel 1 + nivel 2 (`INPUT JAVA GUEST NATIVE FRAME RESOURCE` y desconocidas); `specialized` = nivel 1 + nivel 2 solo de dominios (`WORLDKEYS SAVE RESOURCE STORE PROGRESS SCREEN MUMMY PLANTS ZOMBIES ANIM ANIMATION`), sin ruido de motor/Java; `deep` = todo + `NATIVE args` (offset, entry, r0-r3, stack_args, lr) y aviso por stdout del posible coste. `IMPORT`/`TRACE` son nivel 3 y solo aparecen si además se activa `[log] trace = 1`.
  - Rotación por tamaño a `log.prev.log` (cabecera nueva con `rotated=size` e identidad completa); pie `# end:` con `reason` (`exit`, `crash`, `close`), `session`, `elapsed_s`, `events`, `filtered`, `bytes`, `rotations`, `write_errors`, `cost_ms` y `cost_pct`. El pie se escribe al salir por ventana (`quick_exit_now`) y desde el manejador de fallos antes del volcado. Hook de prueba `PVZ2_TEST_CRASH=1` (solo Windows) que lanza una violación de acceso tras abrir el log para verificar el camino de fallo.
  - Instrumentación nueva de dominio: `SAVE` (aperturas/lecturas/escrituras/cierre de `pp.dat`, `global_save_data`, `local_profiles`, `nimble_persistence.json`, `worldkeys_state.json`, `draper_*`, `loot*`, `activequests`; `read_pp`, `write_pp`, `read_state`, `write_state`, `write_nimble`), `RESOURCE` (assets por disco, overlay, RSB, fallos y tamaños; aperturas `No_Backup` no-save), `STORE` (`catalog_read`, `market_patched`, `market_schedule`, `market_schedule_memory`).
- **Herramientas nuevas** (Python, sin dependencias externas; aceptan formato M0.8.54 sin `seq` y M0.8.55+):
  - `tools/log_format.py` (parser y agregados), `tools/log_inspect.py` (resumen, filtros `--category/--event/--grep/--since/--until/--frame`, `--events`, `--export-json`, `--export-csv`).
  - `tools/log_compare.py` (compara dos logs por categoría/evento, alinea `NATIVE` por nombre lógico sin `[frame]`, Java por clase.método, recursos por nombre de archivo, guardados, tienda, World Keys, plantillas GUEST normalizadas y mapa offset→nombre lógico; salida Markdown/JSON).
  - `tools/worldkeys_save_diff.py` (compara dos copias de `userdata`: RTON decodificado campo a campo con `rton_dump.py` y otros ficheros por tamaño/SHA-256).
  - `tools/tests/test_log_tools.py` (5 pruebas con logs sintéticos; suite total 40 passed).
- **Pruebas reales** (detalle en `TEST_REPORT.md` T-M0.8.55; todo en copias desechables):
  - 13.5.2 `LOG5_ROT_20261217`: 57,9 s, 7776 eventos, 1.345.988 bytes, 1 rotación, 0 errores de escritura, `cost_ms=48,451` (`cost_pct=0,0837`), 60,0 FPS sostenidos (P50 16,66 ms), pie `reason=exit`.
  - 8.8.1 `LOG5_881_20261217`: 38,9 s, 9272 eventos, 1.488.259 bytes, 1 rotación, `cost_pct=0,1117`, 60,0 FPS; `SAVE` muestra lectura de `global_save_data`, `pp.dat`, `local_profiles`, `activequests`; escritura de `activequests`, `global_save_data` y `nimble_persistence.json`.
  - Modos: `normal`/`specialized` filtraron JAVA/NATIVE/GUEST/INPUT; `specialized` (30 s) sí registró SAVE/STORE/RESOURCE/SESSION/WINDOW/WORLDKEYS/HTTP; `deep` avisó por stdout y registró 554 líneas `NATIVE args` (sin `IMPORT` porque no se activó `trace`).
  - Fallo inducido `LOG4_CRASH_20261217`: `CRASH test_trigger`, `CRASH host_exception`, pie `reason=crash` y minidump; sin pérdida de las líneas previas.
- **World Keys 8.8.1 con el log nuevo**: copia desechable del perfil real de 10 llaves (`WK10_881_20261217`), arranque de 37,4 s con cierre limpio: `worldkeys_save_diff.py` solo ve `nimble_persistence.json` nuevo (114 bytes); `global_save_data` se reescribe idéntico; `pp.dat` solo se abre en lectura (`SAVE open_fd_read`), nunca en escritura durante el arranque. Es decir, el arranque no persiste ningún contador de llaves nuevo: si el contador vive en memoria o se deriva de otros campos, sigue **sin demostrarse**. No hay aún instrumentación de ejecución nativa dentro de 8.8.1, así que `NumWorldKeys`, `ReceivedWorldKey`, `GrantWorldKeysSubsystem`, `WorldKeyGiftDialog`, `WorldMap_WorldKeyBank`, `UIWorldMapWorldKeyBank`, `UseKeyButton` y `CollectableWorldKey` siguen localizados por cadenas/RTTI/vtable pero no observados en ejecución; el log solo cubre la frontera host→juego, Java, GUEST, recursos y guardados.
- **Comparación de arranque 13.5.2 vs 8.8.1** (`REGISTROS DE PROJECTO/COMPARATIVA_LOGS_ARRANQUE_13.5.2_VS_8.8.1_M0.8.55.md`): nombres lógicos comunes con offsets distintos (`Native_onDrawFrame` 0x2167bbc vs 0x11b09dc, `Native_GameAppInitialize` 0x21612dc vs 0x11aabc8, etc.); solo en 8.8.1 `PumpMessageQueue`/`Native_Notify*`; solo en 13.5.2 `SetCurrentNetworkStatus` y los métodos de consentimiento; en 8.8.1 no aparecen eventos `WORLDKEYS` (el módulo es de 13.5.2) y no se observó ninguna diferencia de contador de llaves por el log.
- **Pendiente / no afirmado**: integración visual de World Keys en el mapa original de 13.5.2 (contador, botón de gastar, diálogo) sigue pendiente de hooks/estructuras; MUMMY/PLANTS/ZOMBIES/ANIM son categorías definidas pero sin instrumentación todavía; el log no traza instrucciones ni memoria; el Launcher no se tocó en esta sesión.
- Instalado M0.8.55 (sha256 `313d646c…`) en `JUGAR` y `JUGAR_8.8.1` con copias `.pre-m0855.bak`; `JUGAR/VERSION.txt` actualizado y `JUGAR_8.8.1/VERSION.txt` creado.

## 2026-12-18 — M0.8.56 (launcher): diario automático de cada partida
- `Launcher/Pvz2Pc.Launcher/PlaySessionRecorder.cs` (nuevo) y enganche en `MainWindow.xaml.cs` (copia `.pre-m0856-recorder.bak`):
  - Mientras el juego corre, cada archivo de `userdata` del perfil cuyo contenido cambia (SHA-256; sondeo cada 0,5 s) se copia a `<sesión>\guardados\<UTC µs>_<inicio|cambio>_<archivo>` y se apunta en `guardados\indice.tsv`. Se copia el estado inicial y se hace un último barrido al cerrar. Máx. 2000 copias.
  - Al cerrar el juego, `log.log` (y `log.prev.log` si rotó en la sesión) se copia de la carpeta del motor a la carpeta de sesión.
  - FileSystemWatcher y la fecha de modificación NO detectaban cambios en D: (exFAT USB): de ahí el sondeo por contenido.
- Prueba: `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests -c Release` → ALL PASS (2 pruebas nuevas).
- Publicado `PRUEBAS_USUARIO_PVZ2PC/Launcher_0.2.5` e instalado en `PVZ2PCNative\Launcher\App` (anterior en `App.pre-m0856-recorder`). Sin probar aún con una partida real desde la GUI.
- El enganche en `MainWindow.xaml.cs` queda sin commit porque ese archivo tiene cambios sin guardar de otra sesión (M0.8.54/55).

## 2026-12-18 — M0.8.57: log de juego con las acciones reales (eventos de sonido originales)
- `runtime/guest_trace.{h,cpp}` (continúa M0.8.56 de otra sesión; copias `.pre-m0857-game.bak`): tres tablas — World Keys 8.8.1 (specialized/deep), **GAME** por versión (todos los modos) y **PROBE** desde `PVZ2_TRACE_PROBE`. `configure(version, log_enabled, log_mode)`.
- `runtime/dynarmic_config.cpp`: el host lee texto en r0..r3 (C string, std::string de libc++, par begin/end) y la clase RTTI del objeto en r0; todo con lecturas acotadas.
- Tablas GAME: 8.8.1 `0x68a600` (sound) y `0xc416f8` (object_sound); 13.5.2 `0xd83960` y `0x186abf0`. Plegado de repeticiones.
- `diagnostics/event_log.cpp`: categorías `GAME` y `PROBE` en nivel 1 (visibles en modo normal); `GAME` también en specialized.
- Launcher 0.2.6: `PlaySessionRecorder.WriteGameDiary` → `<sesión>\diario_partida.log` al cerrar el juego.
- Instalado en `JUGAR` y `JUGAR_8.8.1` (copias `.pre-m0857.bak`), launcher en `PVZ2PCNative\Launcher\App` (anterior `App.pre-m0857`).
- Rutas de pruebas en `DESARROLLO\pruebas\*\config.ini` actualizadas tras mover `apk 8.8.1` y las partidas (18-12-2026).
- Pendiente: el comentario `# identity` de `main.c` sigue diciendo M0.8.55.

## 2026-12-18 (tarde) — M0.8.58: estado del PC en log.log + launcher elige el motor más nuevo
- Primera sesión real del usuario (8.8.1, 16:16-16:28 UTC): el launcher usó `local-854ebda…` (M0.8.51, sin log.log) porque el perfil tenía fijado M0.8.46g (solo 13.5.2) y la alternativa se elegía por orden alfabético. `guardados\` sí funcionó: 54 copias; de `egypt8` a `egypt10`, monedas 10750→10280, planta 10, zombis 20/21, feature 38, misión nueva.
- `diagnostics/pc_stats.{h,cpp}` (nuevo): CPU del PC y del proceso, núcleos, hilos, RAM del PC y del proceso, GPU NVIDIA vía `nvml.dll` cargada en tiempo de ejecución (uso, controlador de memoria, temperatura, VRAM, relojes, consumo, ventilador); lo no medible sale como `unavailable(...)`.
- `session.cpp` (copia `.pre-m0858-perf.bak`): evento `PERF window` cada 10 s con fps, P50/P95/P99, fotogramas lentos, ms del juego, MIPS + estado del PC. `PERF` en nivel 1. `main.c`: identidad M0.8.58.
- Launcher 0.2.7: alternativa de motor = el registrado más recientemente (`OrderByDescending(RegisteredUtc)`); el diario incluye PERF. `state.json` (copia `.pre-m0858.bak`): «Jugador 1» pasa a `local-b52bbfada365dcd7` (JUGAR), que el registrador actualiza al motor nuevo en cada arranque.
- Prueba: copia `GAMELOG_881_20261218`, 70 s: 5 líneas PERF reales (60,1 FPS, CPU PC 13 %, juego 1,2 %, RTX 3050 26-36 %, 36 °C, 17 W). Tests launcher ALL PASS. Instalado en JUGAR/JUGAR_8.8.1 (`.pre-m0858.bak`) y `Launcher\App` (anterior `App.pre-m0858`).

## 2026-12-18 — 0.3.0 Alfa: paquete para compartir (D:\PVZ2PC\PUBLICAR)
- `AppInfo.cs` (nuevo): versión pública 0.3.0, canal Alfa; título y etiqueta en la cabecera. csproj `Version 0.3.0`, `InformationalVersion 0.3.0-alfa`.
- `PublicPackage.cs` (nuevo): `paquete.json` junto a `Launcher\` y `JUGAR\` → modo público: no se usa la copia de recuperación M0.8.46g ni se crea el perfil «Prueba». Campo `updateManifestUrl` preparado para el botón de actualizar (vacío).
- `LauncherStore`: `PVZ2PC_DATA_ROOT` elige otra carpeta de datos (uso portátil y pruebas limpias).
- `MainWindow.xaml.cs` (copia `.pre-m0859.bak`): `RegisterJugarForNewBuild()` tras importar/descargar un juego → el motor del paquete se registra sin reiniciar.
- Paquete `PUBLICAR\PvZ2PCNative_0.3.0-alfa` (+ .zip 56,0 MB, SHA-256 0F9AF9C3…3A00): launcher de un solo .exe comprimido (solo español, 62 MB), motor M0.8.58 + z.dll, LEEME, AVISO_LEGAL, LICENCIAS (MIT propia, SDL2, dynarmic y externos, zlib, glad, stb). Sin archivos de EA.
- Prueba «PC de un amigo» (`PVZ2PC_DATA_ROOT=DESARROLLO\pruebas\AMIGO_0.3.0b`): arranca, título «PvZ 2 · PC Native 0.3.0 Alfa», sin motores ni perfiles de prueba; el motor se registra cuando hay un juego (precondición de `LocalEngineRuntime`). Primera prueba sin `paquete.json` mostró que la recuperación de desarrollo se colaba → motivo del modo público.
- Launcher del usuario actualizado a 0.3.0 (`Launcher\App`, anterior `App.pre-0.3.0`).
- No probado: otro PC real, descarga completa desde cero con el paquete.

## 2026-12-18 — M0.8.59 / 0.3.1 Alfa: log ligero por defecto para PCs modestos
- `event_log.cpp`: INPUT y GUEST pasan a nivel 1 → el modo `normal` guarda acciones GAME, toques, mensajes del juego, guardados, PERF.
- Launcher: escribe `[log] event_log = 1` y `event_log_mode = normal` (o `detailed` si «registro detallado» está activo).
- Medido (copia GAMELOG_881, Egipto Día 7, 240 s): normal 4,2-5,0 ms de juego por fotograma, log 126 KB; detailed 5,7-6,9 ms, 11,9 MB. 60,1 FPS en ambos.
- `cpu accuracy = auto` medido: 3,9-4,6 ms (≈5 %, dentro del ruido) → no se cambia (sigue `safe`).
- Petición del usuario: no bajar texturas ni calidad; solo acelerar la traducción ARM→PC. Pendiente: perfilar el motor (≈4 ms/fotograma de juego, ~2400 llamadas importadas por fotograma).
- Paquete `PUBLICAR\PvZ2PCNative_0.3.1-alfa(.zip)` 56,0 MB, SHA-256 611907F0…DFCC. Instalado en este PC (`App.pre-0.3.1`, `.pre-m0859.bak`).

## 2026-12-18 — Instalador 0.3.1 Alfa y datos dentro de la carpeta instalada
- `Launcher/Pvz2Pc.Installer` (nuevo, WPF, sin herramientas externas): un .exe con `payload.zip` (el paquete) incrustado; 6 pantallas (bienvenida, aviso EA, carpeta con espacio libre y confirmación, opciones, progreso, listo); rechaza Archivos de programa/Windows y carpetas ocupadas que no sean una instalación; reinstalar conserva `Datos\`; accesos directos opcionales (Escritorio, menú Inicio) vía WScript.Shell; modo `--instalar-en <carpeta>` para pruebas. Nada en el registro.
- `PublicPackage.DataFolder` + `LauncherStore`: con `"dataFolder": "Datos"` en paquete.json los datos van a `<paquete>\Datos`, nunca a AppData (también al descomprimir el zip).
- Publicado: `PUBLICAR\Instalar_PvZ2PCNative_0.3.1-alfa.exe` (SHA-256 CC29B2DD…A69F), zip rehecho (7BB97A78…91C5).
- Pruebas: instalación desatendida → carpetas Launcher/JUGAR/LICENCIAS/Datos; launcher instalado arranca «0.3.1 Alfa» y crea `Datos\Launcher\state.json`; `PVZ2PCNative\Launcher\state.json` real sin cambios; reinstalación conserva Datos; ventana del instalador abre. No probado en otro PC.

## 2026-12-18 — 0.3.2 Alfa: el motor ya no depende del Visual C++ instalado
- Fallo real en el portátil del usuario (Acer E1-571, Win10 22H2 x64): «no se encontró MSVCP140.dll» al pulsar JUGAR. `dumpbin /dependents`: pvz2native.exe necesita MSVCP140, VCRUNTIME140, VCRUNTIME140_1 (+ api-ms-win-crt de Windows); z.dll VCRUNTIME140.
- Paquete 0.3.2: esas tres DLL (VC143 CRT 14.44.35112) en `JUGAR\` + `LICENCIAS\Microsoft_VC_Redist.txt`.
- `JugarRuntimeRegistrar`: si el motor ya estaba registrado, copia y fija por SHA-256 las DLL nuevas del paquete.
- Antes: el instalador 0.3.1 llegó corrupto al portátil (SHA B45D… frente a CC29…) → 0xc0000005 en ntdll al abrir; recopiado bien, abre.
- Prueba: instalación desatendida 0.3.2 → JUGAR con las 3 DLL; launcher «0.3.2 Alfa». No probado en un PC sin VC++ (este PC lo tiene instalado).

## M0.8.60 (2026-12-18) — enganches de juego ampliables
- `pvz2native/src/runtime/guest_trace.cpp` (backup `.pre-m0860.bak`): tabla GAME pasa a lista combinada (tabla interna + `trace_hooks.txt` junto al exe, o `PVZ2_TRACE_HOOKS`). Formato: `<versión> <va hex> <evento> <reg 0-3|any|sound> <fold|unique> [object]`. Modo `unique`: cada texto/clase distinto se apunta una vez por sesión (`first=1`, tope 60000). Líneas malas → `SESSION trace_hooks_bad_line`. Eventos solo con clase RTTI (sin texto) ahora se registran.
- Búsqueda de funciones (sprites, niveles, pantallas, RTID, plantas/zombis, economía, textos) con agentes: PARADA a petición del usuario por coste; sin resultados. Pendiente hacerla a mano con `PVZ2_TRACE_PROBE` y meter las buenas en `trace_hooks.txt`.

## 2026-12-18 — 0.3.3 Alfa (M0.8.61): Ajustes del Launcher visibles y tasas de cambio libres
- `Launcher/Pvz2Pc.Launcher/MainWindow.xaml` (copia `.pre-ajustes-fix.bak`): la tarjeta «Juego» (perfil de rendimiento, maximizada, pantalla completa, cursor propio, límite de FPS, VSync, idioma) y la de intercambio eran hijas directas de la misma celda del Grid; la de intercambio tapaba a la otra y se estiraba a toda la columna. Ahora ambas van en un `StackPanel` en la columna 0: «Juego» arriba e «Intercambio local» debajo (margen superior 12). No se añade ningún ajuste de calidad/4K. Campos de tasas más anchos (110) y con texto de ayuda.
- `Models.cs` (copia `.pre-ajustes-fix.bak`): `Normalize()` ya no rechaza tasas mayores de 100 000 000 ni una ida y vuelta rentable; cada campo admite cualquier entero positivo y, si es ≤ 0, solo ese campo vuelve a su valor por defecto.
- `MainWindow.xaml.cs` (copia `.pre-ajustes-fix.bak`): `ExchangeSettings_Changed` lee los cuatro campos con `long.TryParse`, acepta cualquier entero > 0, conserva el valor anterior en un campo no válido (0, negativo, vacío o fuera de rango) y guarda los demás; lo avisa en la barra de estado.
- `AppInfo.cs` / `Pvz2Pc.Launcher.csproj`: versión 0.3.3 Alfa.
- Instalado en `D:\PVZ2PC\PVZ2PCNative\Launcher\App` (carpeta anterior en `App.pre-0.3.3-ajustes`) con publicación autónoma `dotnet publish ... -c Release -r win-x64 --self-contained true`. No se rehízo el paquete de PUBLICAR ni el instalador.


## 2026-12-18 — M0.8.62 / 0.3.3 Alfa: la edad se recuerda por cuenta y log v3 con verificación

- **Edad**: ya se guardaba por cuenta en `userdata/nimble_persistence.json` (`com.ea.nimble.cpp.agecomplianceservice.birthdate`) desde M0.8.59; la causa de volver a preguntar era el motor antiguo M0.8.51. La persistencia es por carpeta `userdata` (perfil): una cuenta nueva (sin ese archivo) la pregunta una vez y la guarda; la misma cuenta ya no la vuelve a preguntar.
- **Log v3** (`pvz2native/src/diagnostics/event_log.cpp/.h`, formato 3): sello SHA-256 en el pie `# end:` y en cada parte rotada (antes de rotar se escribe el pie con `reason=rotate|size`); SHA-256 propio en `sha256.cpp/.h`; categoría `VERIFY` en nivel 1 (todos los modos); `SAVE write_nimble` añade `age_birthdate=0/1`; nuevos `verify.cpp/.h`: `VERIFY startup` (so/obb/save_dir/userdata_dir), `VERIFY saves` + `VERIFY save_file` con tamaño y SHA-256 (≤16 MiB) al inicio y al cierre (`when=start|end`; `pp.dat`, `global_save_data`, `global_save_data.hash`, `local_profiles`, `nimble_persistence.json`, `worldkeys_state.json`), `VERIFY age_persist` (`has_birthdate`, `result=REMEMBERED|ASK_ONCE`) y `VERIFY age_saved`. Nunca se registra el valor de la fecha.
- **`main.c`**: identidad `M0.8.62 (build m0862)`; `pvz2_verify_startup()` tras `SESSION open`; `pvz2_verify_shutdown()` antes del pie en `quick_exit_now()`.
- **Herramientas**: nuevo `tools/log_verify.py` (cabecera, líneas no reconocidas, `seq` consecutivos dentro y entre `log.prev.log`+`log.log` de la misma sesión, tiempo no decreciente, pie final, `reason` válido, `write_errors=0`, `events` del pie —en parte rotada `last_seq+1` porque el evento que rota ya tiene seq—, sello SHA-256; `--prev`, `--no-prev`, `--json`; salida 0/1/2). `log_inspect.py` muestra el resumen `verify` y el `sha256` del pie. `PlaySessionRecorder.cs`: `VERIFY` añadido a `DiaryCategories`.
- **Tests**: `tools/tests/test_log_tools.py` 7 tests (sello válido, manipulado, sin pie, contador incorrecto, par rotado, `prev` roto, pie antiguo sin sello); suite Python 72 passed. Launcher 0.3.3: build 0 errores; Launcher.Tests 45 PASS.
- **Paquete 0.3.3 Alfa** en `D:\PVZ2PC\PUBLICAR`: Launcher single-file 0.3.3 (64.990.805 B, SHA-256 `77200884…5AEF6`), `JUGAR` M0.8.62 (`64cf2ae1…41236C`, 7.867.392 B) + 3 DLL VC, zip 24 entradas (62.460.312 B, SHA-256 `4D9B8160…696DA3`), `Instalar_PvZ2PCNative_0.3.3-alfa.exe` (127.339.140 B, SHA-256 `4694FA3D…E1FE50`); `Pvz2Pc.Installer.csproj`/`Program.cs` a 0.3.3; `LEEME_PUBLICAR.txt` actualizado.
- **Instalación local**: motor M0.8.62 en `JUGAR` y `JUGAR_8.8.1` (backups `.pre-m0862.bak` de exe y VERSION). `Launcher\App` (publicación de carpeta 0.3.3 de M0.8.61) no se sustituyó porque el Launcher PID 33500 seguía abierto; el paquete 0.3.3 sí lleva el Launcher nuevo.
- Pruebas y límites en `TEST_REPORT.md` T-M0.8.62.


## 2026-12-18 — M0.8.63 / 0.3.4 Alfa: tienda: plantas de la pestaña Plantas comprables con 100 gemas mediante el flujo original

- **Causa real en 8.8.1**: la pestaña Plantas no usa `SoftCurrency`/`SoftCost` de `MARKET_SCHEDULE.RTON` para decidir el precio. Con el catálogo vacío (schedule original sin tocar), las cartas `.g100` ya muestran «100» gemas y las `.t5`/sin sufijo muestran COMPRAR y abren Google Play. Parchear solo `SoftCurrency=gems`, `SoftCost=100` y `MaxPurchase=0` no cambiaba las `.t5`: siguen yendo a facturación. El tipo de precio de la planta lo decide el sufijo del SKU (`.g100` = 100 gemas, `.m100` = mentas, `.t5` = dinero real).
- **Solución (solo sistemas originales)**: en memoria, para cada producto de `Category="Plants"` con SKU `*.nonconsume*`, tras fijar `SoftCurrency="gems"` (referencia `0x91` a una entrada existente válida en ese punto del flujo), `SoftCost=100` (`0x24 0x64`) y `MaxPurchase=0` (`0x24 0x00`), se reescribe el sufijo del SKU a `.g100`: `.t5`/`.tN` → `.g100`, `.m100` → `.g100`, `.nonconsume` sin sufijo → `.nonconsume.g100`, y el SKU erróneo de 8.8.1 `...toadstool.nonconsumet5` → `...nonconsume.g100`. No se toca facturación, verificación de compras, servicios de EA ni archivos del OBB; la compra la resuelve el propio juego con las gemas del perfil y su entrega original de plantas.
- **`pvz2native/src/runtime/store_catalog.cpp` + `store_catalog.h`**: el parser guarda ahora los rangos de tokens `Sku` (`SkuToken`) y `MaxPurchase`; `plant_sku_for_gems()` y la reescritura de SKUs en `apply_catalog()`; `make_currency_bytes()` usa solo referencias a la tabla de cadenas válidas antes de ese token (se eliminó el respaldo `0x81`). El crecimiento de bytes se compensa acortando el `Comment` desarrollador del propio producto (no visible) o, si es corto (Cactus, Hongo), tomando los bytes que faltan del `Comment` sin usar de otro producto no-planta/no-reglado; el número de entradas de las tablas RTON no cambia y el RTON sigue midiendo exactamente 160.948 B (slot 163.840). Resultado 8.8.1: `rules=67 applied=99 changed=47 premium_refused=2 conflicts=0 table_guard=0 growth_skipped=0 unknown=0`, 38 claves de planta con precio, `patched MARKET_SCHEDULE.RTON in memory: 160948 -> 160948 bytes (slot 163840)`.
- **`pvz2native/src/runtime/guest_zlib.cpp`**: en `Z_STREAM_END`, si el grupo RSG grande se infló por trozos (no contiguo) y el stream llevaba el marcador `MarketScheduleEntries`, se llama a `maybe_patch_market_schedule_in_memory()` en ese momento; si la copia aún no está lista, `pending_memory_scan` lo reintenta en la siguiente llamada zlib. Se quitó el código temporal de depuración (`PVZ2_STORE_DEBUG`, `PVZ2_STORE_DEBUG_MARK`, `PVZ2_STORE_DUMP`, `make_plain_text_value`, includes añadidos solo para depurar).
- **Pruebas 8.8.1 (copias desechables, perfil real intacto)**: pestaña Plantas muestra 100 gemas en las cartas premium antes con COMPRAR (Lanzaguisantes de fuego, Jalapeño, Cacahuete, Huracol, Violeta reductora, Apisonaflor, Hipnoseta, Guayalava, Cardo teledirigido, Grosella eléctrica…); el resto de la lista también queda con precio (`growth_skipped=0`). Diálogo original «Confirmación de compra» → «¿Quieres comprar Lanzaguisantes de fuego?» con botón de 100 gemas; al confirmar: 219.992 → 219.892 gemas, diálogo original «Gracias por comprar Lanzaguisantes de fuego / Las plantas compradas con joyas no se comparten con todos los perfiles.», animación de la planta y `CONTINUAR`. `pp.dat` pasó de 0xD65 a 0xD67 bytes y al reiniciar la misma copia seguían 219.892 gemas y Lanzaguisantes de fuego ya no aparecía en la tienda (desbloqueada). Con el binario limpio final se repitió con Jalapeño: mismo diálogo original y 219.992 → 219.892.
- **13.5.2**: arranque con el binario limpio final (`V1352_clean`): `generated default catalog` (2136 productos, 46 plantas a 100 gemas), `changed=101 premium_refused=43 conflicts=0 table_guard=0 growth_skipped=0`, 36 claves de planta con precio, RTON parcheado en memoria (2178186→2178186 y 2178993→2178993) y escena renderizada al frame 1400 sin cierres. No se navegó a la tienda de 13.5.2 en esta prueba.
- **Versión y paquete**: `main.c` identidad `M0.8.63 (build m0863)`; Launcher 0.3.4 (`AppInfo.cs`, `Pvz2Pc.Launcher.csproj`), Instalador 0.3.4 (`Pvz2Pc.Installer.csproj`, `Program.cs`). Build limpio del motor: 7.886.336 B, SHA-256 `3b48b8b08d54429dc7fe0f5144ce852a0863b66a2a6736d8c1aeae970922ba11`. `PUBLICAR`: Launcher single-file 64.990.966 B (`80e5d6cf…b4aa`), `PvZ2PCNative_0.3.4-alfa.zip` 24 entradas 62.472.954 B (`2a051fed…183d`, `testzip=None`), `Instalar_PvZ2PCNative_0.3.4-alfa.exe` 127.351.940 B (`36890221…8092`); `LEEME.txt`, `AVISO_LEGAL.txt`, `paquete.json` (0.3.4/M0.8.63) y `VERSION.txt` actualizados. Instalación desatendida 0.3.4 exit 0, hashes del motor/Launcher instalados coinciden, reinstalación conserva `Datos\prueba_reinstalacion.txt`, captura del Launcher instalado muestra «v0.3.4 Alfa» / «Paquete 0.3.4 Alfa.».
- **Instalación local**: motor M0.8.63 en `JUGAR` y `JUGAR_8.8.1` (backups `.pre-m0863.bak` de exe y `VERSION.txt`); `Launcher\App` sustituido por la publicación 0.3.4 (anterior en `App.pre-0.3.4`). No había Launcher ni juego abiertos en ese momento.
- **Límites**: solo se compraron Lanzaguisantes de fuego y Jalapeño (el resto se comprobó por precio en pantalla y log); no se probó la compra de mentas `.m100` en la tienda; no se probó la tienda de 13.5.2; no se probó en otro PC; el perfil real del usuario no se tocó.


## 2026-12-18 (noche) — M0.8.64 / 0.3.5 Alfa: mods con imagen y Mod Menu como mod integrado

- **Inventario de mods con imagen** (`Launcher/Pvz2Pc.Launcher/ModManifestInventory.cs`, copia `.pre-m0864-modmenu.bak`): `ModCard` con `ImagePath`, `PreviewImage`, `HasImage`, `ImageError`, `Builtin`, `IsEnabled`, `CanToggle`; `ModInventorySnapshot` con tarjetas e incidencias separadas. `mod.json` admite `image` (PNG/JPG/JPEG/BMP/GIF, ≤4 MiB, ruta relativa segura sin `..`, sin enlaces) y `builtin` (`mod_menu` solo con id `mod-menu`); `files` puede ir vacío solo en el mod integrado. Si falta `image` se autodetecta `icon.png`, `image.png`, `cover.png` o `preview.png`; una imagen declarada inválida invalida el manifiesto y un fallback inválido se muestra como `ImageError`.
- **Mod Menu como mod integrado**: `mods/mod-menu/{mod.json,icon.png,LEEME.txt}` (icono 256×256 propio, `builtin: "mod_menu"`, `files: []`), `BuiltInMods.cs` (extrae los recursos embebidos a `Mods\mod-menu` si faltan, sin sobrescribir), `InverseBooleanToVisibilityConverter.cs`, `mods/README.txt` actualizado. `Models.cs`: `PlayerProfile.EnabledModIds`; `LauncherStore.cs` migra `SandboxToolkitEnabled=true` → `mod-menu`. `MainWindow.xaml` (copia `.pre-m0864-modmenu.bak`): pestaña Mods con tarjetas (imagen 84×84, placeholder «SIN IMAGEN», nombre, versión, descripción, badge, casilla «Activar» solo en el Mod Menu) y sin interruptor Sandbox Toolkit en Ajustes. `MainWindow.xaml.cs`: `RefreshMods` con tarjetas, `LoadModImage` (`BitmapImage` `OnLoad`, `DecodePixelWidth=192`, `Freeze`), `ModToggle_Click`, `EnsureModsFolder` con `BuiltInMods.Ensure` y LEEME nuevo, lanzamiento con `mod_menu = 1/0` y `Directory.CreateDirectory(sandboxData)` solo si el mod está activo; log `[launcher] modMenu=...` y `enabledMods=...`.
- **Motor M0.8.64**: `config.h`/`config.cpp` renombran `sandbox_toolkit` → `mod_menu` con alias legacy `sandbox_toolkit`; `main.c` identidad `M0.8.64 (build m0864)`, llama `pvz2_mod_menu_apply_pending(cfg->mod_menu, cfg->userdata_dir)` antes de `pvz2_session_start`, y `pvz2_sandbox_toolkit_set_userdata(cfg->userdata_dir)`. Nuevo `pvz2native/include/pvz2native/mods/mod_menu_resources.h` + `src/mods/mod_menu_resources.cpp`: petición en `<userdata>/mod_menu_requests.ini` (`[resources] set_coins=... set_gems=...`), aplicación al inicio solo si el mod está activo, parcheo de los dos saldos RTON de `pp.dat` (`0x90 0x01 'c'/'g'`, tags 0x21/0x22/0x23/0x24 varint, exigiendo una sola aparición), copia `pp.dat.bak-modmenu-<fecha>`, escritura temporal + reemplazo atómico, verificación en memoria y en disco (restaura la copia si falla), borrado de la petición solo si todo va bien; cantidad 99.999.999 (enorme y gastable, no infinita). Cualquier petición ilegible o `pp.dat` sin claves deja el archivo intacto y conserva la petición.
- **Panel del Mod Menu** (`sandbox_toolkit.cpp/.h`, copias `.pre-m0864-modmenu.bak`): título «PVZ2 MOD MENU», subtítulo de mod integrado; página RECURSOS real con saldos actuales de `pp.dat`, botones «MONEDAS: 99.999.999» y «GEMAS: 99.999.999» que encolan la petición, aviso de aplicación al próximo inicio con copia y de que es cantidad enorme gastable (no infinito automático), cancelar solicitud y filas PENDIENTE honestas (soles infinitos, plantas instantáneas, cero soles de coste); página GAMEPLAY con filas PENDIENTE (saltar nivel, pasar de un golpe incluido contenido de mods) y World Keys apuntando a la pestaña WORLD KEYS. Se conservan herramientas, diagnóstico, configuración y World Keys.
- **Herramientas/tests**: `tools/mod_manager.py` admite `image` y `builtin` con las mismas validaciones; `tools/tests/test_mod_manager.py` y `tools/tests/test_sandbox_f8_wiring.py` actualizados; `Launcher/Pvz2Pc.Launcher.Tests/Program.cs` con prueba de tarjetas/imagen/builtin. Versiones 0.3.5 en Launcher, Installer y `AppInfo.cs`.
- **Compilación y pruebas**: `cmake -S . -B build-win64` + `cmake --build build-win64 --config Release --target pvz2native` → exit 0; exe 7.915.008 B, SHA-256 `6ef0a3a0022151498747c1300d95ff08211157fb337238c9babad00f5a5f0ab8`. `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release` → 0 errores/0 avisos. `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` → ALL PASS. `python3 -m pytest tools/tests -q` → 76 passed. Arnés C++ `test_mod_menu_resources.exe` → 16 PASS (cola, mezcla, cancelar, mod desactivado, aplicar solo monedas, copia idéntica, aplicar ambas, petición ilegible, `pp.dat` sin gemas intacto).
- **Pruebas in-game (copias desechables 8.8.1)**: `DESARROLLO\pruebas\MODS_M0864_20261218\E1_modmenu` con `mod_menu=1` y petición de monedas/gemas 99.999.999: antes `c=230272 g=219992`, después `c=99999999 g=99999999`, copia `pp.dat.bak-modmenu-20261219-002545`, petición borrada, log `SAVE write_pp source="mod_menu" result=OK`; stderr 566 B de avisos `SharedNotificationManagerRequired`, sin CRASH. Capturas del panel: `tab0_snap_view.png` (RECURSOS con saldos reales, botones y filas PENDIENTE) y `tab1_snap_small.png` (GAMEPLAY con filas PENDIENTE). Captura del Launcher aislado: `MODS_M0864_20261218\launcher_mods.png` (tarjeta Mod Menu con icono, «1 mod · 0 activos», casilla Activar).
- **Paquete 0.3.5 Alfa**: Launcher single-file 65.027.082 B SHA-256 `1602ae69bf98ef1f328a8bc571d246147916523f24c7aedb0216ef2697a33a56`; zip 24 entradas 62.197.857 B SHA-256 `1f163b1017c6e82d7df68a40bb9c2140ed10ee3ebef9786496e451247ac302ab` (`testzip=None`); instalador 127.076.996 B SHA-256 `c5248a76a392108308663fbfbe05651c6832b02120c5c828713a7efa50bb695e`. Instalación desatendida en `DESARROLLO\pruebas\INSTALADOR_0.3.5` exit 0, hashes del motor/Launcher coinciden, `paquete.json` 0.3.5/M0.8.64. Motor M0.8.64 instalado en `JUGAR` y `JUGAR_8.8.1` con backups `.pre-m0864.bak` de exe y `VERSION.txt`.
- **Pendiente**: `Launcher\App` no se sustituyó porque el Launcher PID 41788 seguía abierto; la 0.3.5 quedó en `Launcher\App_0.3.5` con `Launcher\Actualizar_Launcher_0.3.5.cmd` para cambiarla al cerrar el Launcher. Los cheats de gameplay (soles infinitos, plantas instantáneas, coste cero, saltar nivel, un golpe) siguen PENDIENTE: no hay hooks verificados y no se simula éxito. No se probó 13.5.2 con M0.8.64 ni otro PC; el perfil real y el OBB no se tocaron.


## 2026-12-19 — Hotfix 0.3.5: intercambio local sin desbordamiento de saldos

- **Causa**: el juego guarda monedas (`c`) y gemas (`g`) como enteros con signo de 32 bits (RTON `0x20`). El intercambio local del Launcher aceptaba tasas enormes y escribía varints sin límite; al superar 2.147.483.647 el juego interpretaba el saldo como negativo y mostraba 0 gemas. En el perfil real «Jugador 1» quedó `c=1.345.477.139`, `g=-1.539.387.569` (mostrado como 0), con copias `pp.dat.bak-exchange-*`.
- **Código**: `Launcher/Pvz2Pc.Launcher/SaveExchange.cs` lee también el tag RTON `0x20` (int32), rechaza saldos negativos, limita cualquier cambio a `int.MaxValue` (2.147.483.647) y rechaza resultados que lo superen sin tocar `pp.dat`. `Models.cs` limita las cuatro tasas a ese máximo en `Normalize()`.
- **Reparación**: nuevo `tools/repair_pp_balances.py` (copia `pp.dat.bak-repair-*`, reemplazo atómico, solo claves `c`/`g`). Aplicado al perfil real «Jugador 1» con el juego cerrado: `c=1.345.477.139` se mantiene, `g=-1.539.387.569 → 99.999.999`; copia `pp.dat.bak-repair-20261219-005005`.
- **Pruebas**: `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` → ALL PASS (incluye leer `0x20`, rechazar resultado > int32 max y rechazar saldo negativo); `dotnet build` Launcher 0.3.5 → 0 errores/0 avisos; reparación probada antes en copia desechable (`REPAIR_PP_20261219/pp_copy.dat`).
- **Paquete 0.3.5 corregido**: `Launcher/App_0.3.5` actualizado (DLL `471c258d…`), Launcher single-file `b7e6c4af…`; `PvZ2PCNative_0.3.5-alfa.zip` (62.198.259 B, SHA-256 `ec3b2116…feda`) e `Instalar_PvZ2PCNative_0.3.5-alfa.exe` (127.076.996 B, SHA-256 `4078234c…d302`); instalación desatendida en `INSTALADOR_0.3.5_FIX` exit 0 con hashes coincidentes. El Launcher PID 41788 se cerró y `Launcher\App` se sustituyó por la 0.3.5 corregida (copia anterior `App.pre-0.3.5`, DLL `471c258d…`).

## 2026-12-19 — FASE 3 verificación: tienda en copia desechable (M0.8.65)

- **Copia**: `D:\PVZ2PC\DESARROLLO\pruebas\FASE3_TIENDA_B_20261219` (userdata de FASE1, exe M0.8.65, config `maximized=1`, mod_menu=1). Partida real no tocada (hash `18c59571…` intacto).
- **Migración v1→v2**: log `legacy catalog migrated to v2: OK` (backup `store_catalog.ini.pre-v2.bak`). `rules=152 applied=168 changed=42 kept=114 premium_refused=0 conflicts=12 table_guard=0 growth_skipped=0 unknown=0`; `40 real-money key(s) converted (coins=20 gems=20; 50.0%/50.0%)`; `114 product occurrence(s) already priced kept unchanged`; RTON `160948 -> 160928 bytes (slot 163840)`.
- **Catálogo v2**: 152 productos (20 monedas / 132 gemas). Precios nativos conservados (Recursos: 4 Guanteletes 20 gemas, 16 75, 36 150, combustible 30; Lotes: Antiguo Egipto 20 paquetes 20 gemas, 120 paquetes 100 gemas). Convertidos con precios variados (plantas 10000–15000 monedas o 100–130 gemas; coin packs 20–800 gemas; gem packs 2000–180000 monedas; upgrades 2000–24000). Artículos especiales superiores (pinatahuntall 24000 monedas). Cada producto una sola moneda; exchange solo en packs (coins_to_gems/gems_to_coins).
- **Navegación in-game**: se abrió la tienda desde el mapa; pestañas Recursos y Lotes muestran precios nativos sin alterar; pestaña Plantas muestra «Hongo» (Toadstool) convertido (catálogo: 13000 monedas) con botón COMPRAR. Mejoras/Promociones/Diarias sin contenido en esta copia.
- **Cierre**: `taskkill` sin `/F` → `[exit] ... (saves) -- closing`; sin cierres inesperados.
- **Limitaciones**: el botón COMPRAR de la pestaña Plantas no respondió a clic inyectado en esta sesión, por lo que la compra efectiva de un artículo convertido (Hongo) no se verificó dentro del juego; el mecanismo de compra ya se validó en FASE 1 (Antiguo Egipto, 20 gemas descontadas y persistidas). Pendiente: probar compra de planta convertida y verificar descuento/entrega/persistencia; probar saldo insuficiente y producto ya desbloqueado.
- **Tests**: `python -m pytest tools/tests -q` → `92 passed, 14 subtests passed` (130,42 s). Hash motor M0.8.65 build `d39bdad8…185171` (sin recompilar en esta sesión).

## 2026-12-19 — FASE 4 investigación: ingeniería inversa del binario ARM32 (libPVZ2.so 13.5.2)

- **Herramientas disponibles**: capstone 5.0.7 (ARM32/Thumb), lief 1.0.0, scan_auto.py (clasificación ARM/Thumb por función, búsqueda de stores/callers/materializations), xref.py (xrefs, strings, dwords). Todas funcionan sobre el binario de 13.5.2.
- **Binario**: `libPVZ2.so` 13.5.2 ROW, SHA-256 `D7602782...280AF`, 8244 símbolos dinámicos (mayormente STL/libc; los símbolos del juego están eliminados).
- **Hallazgos estáticos**: strings RTTI y nombres de propiedades encontrados: `SunBank` (8 ocurrencias), `CollectableSun`, `SunDropperProperties`, `SunDropperModule`, `LevelMutatorMaxSunProps`, `LevelMutatorStartSunProps`, `MaxSunOverride`, `StartSunModifier`, `SunBankPerTier`, `SunMoneyPerShot`, `SunSuckInTime`, `SunMultiplierOnPlantfoodBurst`, `MaxSunPerZombieOnPlantfoodBurst`, `SunPerHitpoint`. El juego usa un sistema de datos dirigido por RTTI (property names en rodata).
- **RTTI typeinfo**: encontrado `7SunBank` en offset `0x1a2d966` (1 ocurrencia). El typeinfo correspondiente está en `0x1b137f0` (vptr `0x01b13800`). No se encontraron referencias directas en `.text` (probablemente se usa a través de vtables o constructores).
- **RTTI "Board"**: encontrado `5Board` en múltiples offsets. No se pudo vincular a una dirección de typeinfo utilizable.
- **Bloqueo**: para implementar soles infinitos, coste cero, enfriamiento instantáneo y plantas instantáneas se necesitan:
  1. La dirección de memoria del contador de soles en tiempo de ejecución (requiere ejecutar el juego y escanear memoria con dynarmic).
  2. El offset dentro del objeto Board/SunBank donde se almacena el valor.
  3. La función que lee/escribe ese valor.
  4. Un hook verificado para modificar el comportamiento.
  Ninguno de estos datos se puede obtener con análisis estático solo. Se requiere instrumentación dinámica (ejecutar el juego, capturar estado de memoria, comparar antes/después de acciones).
- **Estado**: FASE 4 BLOQUEADA. No se inventaron direcciones ni hooks. Las opciones de gameplay en el Mod Menu siguen marcadas como PENDIENTE. La infraestructura (capstone, lief, scan_auto.py, xref.py) está lista para cuando se disponga de tiempo para análisis dinámico.
- **Tests**: sin cambios en código; `python -m pytest tools/tests -q` → 92 passed, 14 subtests passed.

## 2026-12-19 — M0.8.66: instrumentación dinámica para ingeniería inversa (scan/watch en runtime)

- **Objetivo**: desbloquear FASE 4 proporcionando herramientas de análisis dinámico en tiempo de ejecución: escaneo de memoria invitada y vigilancia de escrituras, activables sin recompilar.
- **Cambios**:
  - `pvz2native/src/runtime/dynarmic_config.cpp`: nuevas funciones `pvz2_mem_scan(value)` (escanea toda la memoria invitada buscando un valor de 32 bits, imprime hasta 1000 coincidencias) y `pvz2_mem_watch(lo, hi, budget)` (arma `watch_arm` sobre un rango, imprime las instrucciones que escriben en él).
  - `pvz2native/src/main.c`: disparadores por archivos `scan.request` (lee valor de `scan_value.txt`, hex/decimal) y `watch.request` (lee rango de `watch_range.txt`, formato `LO HI BUDGET`), verificados cada 30 frames. Declaraciones `extern` añadidas.
  - Identidad actualizada a M0.8.66 en `main.c` (línea del `pvz2_event_log_identity`).
- **Uso para encontrar el contador de soles**:
  1. Crear `scan_value.txt` con el valor inicial de soles (ej. `50`).
  2. Crear `scan.request` en el directorio de trabajo.
  3. El motor escanea memoria invitada y lista las direcciones que contienen ese valor.
  4. Recoger un sol, crear `scan_value.txt` con el nuevo valor (ej. `75`), crear `scan.request`.
  5. Comparar las listas para encontrar la dirección que cambió.
  6. Crear `watch_range.txt` con `ADDR ADDR+4 128` y `watch.request` para ver qué instrucción escribe en esa dirección.
- **Compilación**: `compile-msvc.bat` → exit 0, exe `build-win64/pvz2native/Release/pvz2native.exe`, SHA-256 `e6d28c5ca51ce96dcbbbe8e6248fea57055f44cadb2725188c254ed46eeb739d`.
- **Tests Python**: `python3 -m pytest tools/tests` → 92 passed + 14 subtests (test_scan_auto_known_store.py se cuelga por ruta de herramienta inexistente, problema preexistente no relacionado con este cambio).
- **Limitaciones**: el escaneo y la vigilancia funcionan sobre memoria invitada ARM32 (img->mem). La vigilancia desactiva fastmem automáticamente. Se necesita ejecutar el juego en una copia desechable para usar estas herramientas. No se han encontrado aún direcciones del contador de soles.
- **Estado FASE 4**: INVESTIGADA (herramientas dinámicas disponibles). Hooks de gameplay siguen PENDIENTE hasta verificar direcciones.

## M0.8.67 — Event log deduplication and repeat counters

- Added consecutive-event deduplication to `pvz2native/src/diagnostics/event_log.cpp`: identical events (same category, event and details) are collapsed; the first occurrence is written, repeats increment a counter, and a `LOG/repeat` summary line is emitted when a different event arrives. Every 4096th repeat emits a `LOG/repeat_flood` marker. CRASH events and FORENSIC mode are never deduplicated. Pending repeats are flushed on rotation, footer and close.
- Category `LOG` is always allowed so summaries are recorded in every mode.
- Build: `compile-msvc.bat` → exit 0, exe `build-win64/pvz2native/Release/pvz2native.exe`, SHA-256 `4C6DD1CB9677B3B630CCEDD602D2D4637984560D285B043C7913B63AFC67D3D5`.
- Python tests: `python -m unittest discover -s tools/tests` → 84 tests, OK.


## 2026-12-19 — Misión Maestra: PvZ2 PC Native 0.3.6-alfa definitiva (Motor M0.8.67 + Actualizador GitHub + Repositorio independiente)

- **Identidad del motor**: `pvz2native/src/main.c` actualizado de `M0.8.66 (build m0866)` a `M0.8.67 (build m0867)` para coincidir con el código real de deduplicación en `diagnostics/event_log.cpp`.
- **Actualizador oficial de GitHub en el Launcher**:
  - Nuevo `Launcher/Pvz2Pc.Launcher/GitHubUpdater.cs`: consulta `https://api.github.com/repos/GERARD13AJ/PvZ2PCNative/releases?per_page=100`, canales `ESTABLE` (excluye pre-releases) y `BETA` (incluye pre-releases), comparación SemVer, lista blanca HTTPS de hosts oficiales, selección exclusiva de `Instalar_PvZ2PCNative_*.exe` (nunca snapshots), verificación SHA-256 (`digest` + validación cruzada con notas), descarga cancelable con progreso, y script de actualización con respaldo `Launcher.bak` y rollback.
  - `UpdateDialog.xaml` / `UpdateDialog.xaml.cs`: restauradas y unificadas las 3 opciones (1. Actualizar desde GitHub oficial, 2. Buscar en este PC con segundo plano cancelable, 3. Seleccionar archivo manualmente con advertencia y comprobación de identidad).
  - `Models.cs` / `MainWindow.xaml(.cs)`: nuevo ajuste `UpdateChannel` (`beta` / `estable`), selector en Ajustes, comprobación no bloqueante en segundo plano al abrir el Launcher con botón de notificación si hay nueva versión.
  - `LauncherSelfUpdate.cs`: corregido el filtro de PID (`find " %PID% "`) para evitar coincidencias por subcadena.
  - `Pvz2Pc.Launcher.csproj` y `Pvz2Pc.Installer.csproj`: metadatos de autoría `GERARD13AJ`.
  - `Pvz2Pc.Installer/Program.cs`: añadido soporte `--instalar-en <carpeta> --abrir` para actualizaciones automáticas conservando `Datos\`.
- **Compilaciones Release x64**:
  - Motor `pvz2native.exe` (`compile-msvc.bat` → exit 0): 7.938.560 B, SHA-256 `7561fafd29100c606ea61676bdf031196d543abaa5a94384d1dfab39b32cde38`.
  - `z.dll` (`zlib 1.3.1.1-motley`): 85.504 B, SHA-256 `be453d05edf451ad29238cd95c06a6a85a3b7a5b3e3f1902fe961b65d153e741`.
  - Launcher `PVZ2 PC Native Launcher.exe` (self-contained `win-x64` single-file): 140.244.104 B, SHA-256 `aa6a7a4824e7e83f554ac0699e1a7136e18a400b9495229d4dd90a5a4d71b45e`.
  - Paquete `PvZ2PCNative_0.3.6-alfa.zip`: 61.933.372 B, SHA-256 `8e4bcaecf4b12476f67e9d0c2c9a319d625c38795f70ff90889b4e93167e76e3`.
  - Instalador `Instalar_PvZ2PCNative_0.3.6-alfa.exe` (self-contained `win-x64`): 201.716.872 B, SHA-256 `de43fbd2f5254c6f990142e92d455d9764ba341890bc130394d40d38a5cf028c`.
- **Respaldo y GitHub**:
  - Backup completo de `GERARD13AJ/PvZ-2-RE` en `D:\PVZ2PC\DESARROLLO\Backups\GitHub_PvZ-2-RE_20261219` (`git fsck --full` OK, asset `197cd37a...` verificado).
  - Backup de `PUBLICAR\0.3.6-alfa` anterior en `D:\PVZ2PC\DESARROLLO\Backups\PUBLICAR_0.3.6-alfa_pre_rebuild_20261219`.
  - Repositorio público independiente `GERARD13AJ/PvZ2PCNative` creado (`fork=False`), 27 archivos públicos sin código fuente ni activos del juego, Release `v0.3.6-alfa` (pre-release) creada con el instalador único.

## 2026-12-20 — Actualizador: separar Launcher oficial e instalador oficial con verificación de confianza

- **Diagnóstico**: `LauncherSelfUpdate.IsCompatibleCandidate` rechazaba los instaladores porque exige `pvz2` + `launcher` en ProductName/FileDescription; el instalador oficial tiene `ProductName=PvZ2 PC Native` y `FileDescription=Instalar PvZ2 PC Native`.
- **Clasificación**: nuevo `Launcher/Pvz2Pc.Launcher/UpdatePayloadInspection.cs` (`UpdatePayloadKind { Unknown, Launcher, Installer }`). El Launcher conserva la regla de identidad existente y añade PE x64; el instalador exige identidad exacta `PvZ2 PC Native` + `Instalar PvZ2 PC Native`, PE x64, versión coherente y tamaño. `LauncherSelfUpdate.cs` añade validación PE x64 tras la cabecera MZ; la autoactualización del Launcher no cambia.
- **Confianza**: nuevo `Launcher/Pvz2Pc.Launcher/OfficialInstallerTrust.cs` con catálogo embebido de hashes/tamaños/assets oficiales 0.3.7 y 0.3.8 y verificación contra GitHub Releases oficiales (`OfficialInstallerVerifier.VerifyAsync`). `GitHubUpdater.cs` exige el asset exacto `Instalar_PvZ2PCNative_<versionSemVer>.exe` y amplía `VerifyInstallerFile` con tamaño, MZ, SHA-256, identidad, PE x64 y versión; añade `FetchReleasesJsonAsync`; `StageInstallerAndApply` propaga tamaño/versión esperados.
- **Tres vías**: `UpdateDialog.xaml.cs` / `.xaml` clasifican GitHub, búsqueda en PC y selección manual con el mismo inspector; el Launcher sigue la autoactualización, el instalador oficial verificado muestra confirmación (versión, SHA-256 completo, fuente/asset) y ejecuta la instalación completa; si la procedencia no se puede verificar se muestra `Procedencia no verificada` y no se instala; desconocidos/manipulados se rechazan.
- **Scripts de actualización**: `BuildUpdaterScript` y `BuildInstallerUpdateScript` usan rutas absolutas `%SystemRoot%\System32\tasklist.exe`, `find.exe` y `ping.exe` (evita que un `find` de otro PATH eclipse al de Windows y que `timeout` falle sin consola). El script del instalador reintenta hasta 4 veces el instalador oficial ya verificado ante bloqueos transitorios antes de hacer rollback.
- **Hook de pruebas**: `App.xaml.cs` añade `--update-file-test <archivo> [--update-file-test-log <log>]`, que usa la misma clasificación, verificación de confianza y staging que la selección manual, sin diálogos.
- **Pruebas**: `Pvz2Pc.Launcher.Tests/Program.cs` añade sección 17 (catálogo, hash modificado, tamaño, digest GitHub, asset incorrecto, versión incorrecta, PE no válido) y refuerza la comprobación de scripts.
- **Comandos y resultados**:
  - `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` → `ALL PASS`, exit 0.
  - `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release --no-incremental` → 0 advertencias, 0 errores, exit 0.
  - `dotnet publish Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release -r win-x64 --self-contained true -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -p:DebugType=None -p:DebugSymbols=false -o D:\PVZ2PC\DESARROLLO\pruebas\FIX_UPDATE_20261220\launcher_publish` → exit 0; `PVZ2 PC Native Launcher.exe` 140.280.968 B, SHA-256 `a4f4f1def2f8057b90f1896f0a2ccf14be3910106ea83a7fd5f7ef1a6e02fdb8`.
  - Arnés de matriz con binarios reales (`D:\PVZ2PC\DESARROLLO\pruebas\FIX_UPDATE_20261220\harness`): `HARNESS ALL PASS` (26 comprobaciones).
  - `powershell.exe -NoProfile -ExecutionPolicy Bypass -File "D:\PVZ2PC\DESARROLLO\pruebas\FIX_UPDATE_20261220\run_integration.ps1"` → `RESULT: ALL PASS`, exit 0 en dos ejecuciones consecutivas; 20 comprobaciones por ejecución.
- **Evidencias**: `D:\PVZ2PC\DESARROLLO\pruebas\FIX_UPDATE_20261220\logs\` (`unit_tests.txt`, `build.txt`, `publish.txt`, `matrix_harness.txt`, `integration_console.txt`, `integration_console_run2.txt`, `integration_results.txt`, logs `case_*_hook.txt`).
- **Sin tocar**: no se publicó en GitHub, no se modificaron Releases ni `D:\PVZ2PC\PUBLICAR`, no se sustituyeron instaladores publicados y no se modificó la instalación real ni las partidas del usuario. Solo se cerraron procesos de prueba propios bajo `FIX_UPDATE_20261220`; el proceso preexistente `Instalar_PvZ2PCNative_0.3.8-alfa` PID 9960 no se tocó.

## Fase 2 - Integracion real de logs universales (2026-12-20)

### Implementado
- Motor nativo C++: salida JSONL estructurada paralela al log de texto existente (`event_log.cpp`).
  - Archivo `<session>.jsonl` y segmentos `.part-NNN.jsonl` en rotacion.
  - Un evento por linea, UTF-8, esquema versionado (schema_version=1).
  - Campos: event_id, ts_utc, mono_s, seq, session_id, thread_id, frame, category, event, severity, details, fields, unknown (cid).
  - Cabecera de sesion (session_open) con identidad (engine, exe, version, so, format, mode, max_bytes).
  - Pie de sesion (session_end) con contadores.
  - Identidad registrada tambien como evento JSONL.
  - Escape JSON de caracteres especiales.
  - Rotacion y limites compartidos con el log de texto.
  - Escritura best-effort sin bloquear el hilo principal adicionalmente (reutiliza el mutex y buffer existentes).
- Python `tools/log_universal.py`: `load_universal` deriva identidad/sesion desde eventos JSONL (session_open/identity) para deteccion de version.
- C# `UniversalLogCompatibility.Detect`: reconoce archivos JSONL y extrae version/formato.
- Launcher: `UniversalLogReader.cs` (parser texto/JSONL) y `LogViewerWindow` (visor WPF con filtros por categoria/importancia, busqueda, detalles, estadisticas, compatibilidad).
- `OpenLastLog_Click` ahora abre el visor universal en lugar de notepad.

### Probado
- Compilacion nativa Release: 0 errores (warnings preexistentes).
- `event_log_tests`: PASS (texto + JSONL paralelo, rotacion, sellos).
- Python: 105 passed.
- Launcher: build Release 0 errores/advertencias; tests ALL PASS.
- JSONL generado verificado con Python (105 tests + carga de archivos reales).

### Pendiente
- Instrumentacion profunda de subsistemas (plantas, zombis, proyectiles, particulas, etc.) mas alla de los eventos ya existentes.
- Particle Forensics individual (no hay identificadores de particula en el motor aun).
- Escritura asincrona con cola dedicada (actualmente sincrona bajo mutex).
- Pruebas de rendimiento medidas (overhead) no cuantificadas aun.
- Visor: comparacion de sesiones y exportacion.

### Archivos modificados
- pvz2native/src/diagnostics/event_log.cpp
- tools/log_universal.py
- Launcher/Pvz2Pc.Launcher/UniversalLogCompatibility.cs
- Launcher/Pvz2Pc.Launcher/UniversalLogReader.cs (nuevo)
- Launcher/Pvz2Pc.Launcher/LogViewerWindow.xaml (nuevo)
- Launcher/Pvz2Pc.Launcher/LogViewerWindow.xaml.cs (nuevo)
- Launcher/Pvz2Pc.Launcher/MainWindow.xaml.cs

## Fase 1 - Auditoria del sistema de actualizaciones del Launcher (2026-12-21)

### Investigado
- Deteccion de versiones: GitHub Releases API por canal (beta/estable), SemVer con pre-release,
  asset exacto `Instalar_PvZ2PCNative_<version>.exe`, digest de la API o hash de las notas,
  tamano, identidad PE x64 y version del instalador.
- Separacion Launcher / instalador: `UpdatePayloadInspector` clasifica por metadatos PE; el
  instalador aplica el producto completo; `LauncherSelfUpdate` solo reemplaza el exe del launcher.
- Datos: el instalador nunca toca `Datos\`; el script de actualizacion solo reemplaza
  `Launcher\` y `JUGAR\`.

### Problemas encontrados y corregidos
- Notas de Release con varios SHA-256 (zip e instalador): se tomaba el primero aunque fuera el
  del zip. Ahora se usa el hash de la linea que nombra el asset; un cuerpo ambiguo (varios
  hashes distintos sin nombre) no se acepta.
- El instalador 0.3.9 no estaba en el catalogo de confianza interno (seleccion manual sin red
  fallaba como no verificada). Anadido con su hash y tamano reales.
- Script de actualizacion del instalador: el rollback solo restauraba `Launcher\` (no `JUGAR\`),
  no comprobaba que el backup se hubiera completado y no verificaba que el launcher existiera
  tras instalar. Ahora copia completa de `Launcher` y `JUGAR` a `.tmp` y renombra, aborta antes
  de instalar si el backup falla, comprueba el launcher nuevo, escribe `update_result.txt`
  (OK/FAIL), limpia backups/instalador/script, reabre el launcher y devuelve codigo 1 en fallo.
- Autoactualizacion del Launcher: no verificaba la copia ni reiniciaba tras fallo. Ahora compara
  con `fc /b`, reintenta y, si falla, restaura el `.bak` y reabre el launcher.
- Version: se rechaza un Launcher o instalador anterior a la version instalada.
- Descarga: se rechaza antes de descargar si el tamano anunciado no coincide con el publicado.
- Recuperacion: nuevo `UpdateRecovery.cs`; al arrancar el Launcher limpia backups/marcador
  obsoletos de una actualizacion interrumpida y muestra el resultado (OK/FAIL) una sola vez.

### Archivos modificados
- Launcher/Pvz2Pc.Launcher/GitHubUpdater.cs
- Launcher/Pvz2Pc.Launcher/LauncherSelfUpdate.cs
- Launcher/Pvz2Pc.Launcher/OfficialInstallerTrust.cs
- Launcher/Pvz2Pc.Launcher/UpdateDialog.xaml.cs
- Launcher/Pvz2Pc.Launcher/MainWindow.xaml.cs
- Launcher/Pvz2Pc.Launcher/UpdateRecovery.cs (nuevo)
- Launcher/Pvz2Pc.Launcher.Tests/Program.cs
- Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj

### Pendiente
- Descarga real de extremo a extremo desde GitHub con una Release nueva (no se publica nada).
- Prueba en PC antiguo; corte de luz a mitad de extraccion (si el launcher queda danado hay
  que volver a ejecutar el instalador).
- El paquete publicado 0.3.9 en `D:\PVZ2PC\PUBLICAR` no se ha tocado; estas correcciones van en
  la siguiente version.

## Fases 1.5, 2 y 3 - Revision del actualizador, Ajustes por categorias y perfil grafico separado de FPS (2026-12-22)

### FASE 1.5 - Revision final segura del actualizador
- Revisados GitHubUpdater.cs, LauncherSelfUpdate.cs, OfficialInstallerTrust.cs, UpdatePayloadInspection.cs,
  UpdateDialog.xaml(.cs), UpdateRecovery.cs y MainWindow.CheckUpdateRecovery.
- Clasificacion Launcher/instalador por identidad PE (ProductName/FileDescription/OriginalFilename),
  arquitectura PE x64 (0x8664 + PE32+), tamano y version; el nombre de archivo no decide.
- SHA-256: se comprueba sobre el .part completo antes de renombrar; el .part se borra si falla o se cancela.
- Downgrade: rechazado en la seleccion, el dialogo, StageInstallerAndApply y LauncherSelfUpdate.
- Rollback: el script restaura Launcher y JUGAR completos desde .bak; Datos no se toca.
- Mejora: si falla el backup de la autoactualizacion del Launcher, ahora reabre el ejecutable
  actual (`start "" "%CURRENT%"`) en lugar de dejar al usuario sin ventana.
- El resultado OK/FAIL se consume una sola vez (UpdateRecovery); un marcador reciente no toca backups.

### FASE 2 - Ajustes organizados
- Nuevo SettingsCatalog.cs: 8 categorias y 13 ajustes; busqueda sin tildes ni mayusculas por titulo,
  descripcion, palabras clave, categoria y propiedades.
- MainWindow.xaml: buscador, navegacion lateral de categorias, resumen de valores actuales y una
  tarjeta por categoria; todos los controles existentes conservan su nombre.
- MainWindow.xaml.cs: InitializeSettingsView, SelectSettingsCategory, ApplySettingsView,
  UpdateSettingsSummary y UpdateRenderInfo; el buscador filtra filas y oculta categorias vacias.
- Inventario: 14 propiedades de GameSettings; ActiveDataMod es un campo heredado sin uso ni UI;
  el resto se cubre con las 13 entradas. WindowWidth/WindowHeight/MaximizeAfterBoot se editan con
  el perfil grafico; el motor registrado y la carpeta de datos no viven en GameSettings.

### FASE 3 - Perfil grafico y FPS independientes
- Models.cs: ApplyPerformanceProfile ya no cambia FpsLimit; MatchingProfile compara solo VSync,
  Maximized, Fullscreen, MaximizeAfterBoot, WindowWidth y WindowHeight.
- Perfiles graficos distintos: Ultra (resolucion nativa, maximizada al arrancar, VSync), Alto
  (1920x1080, maximiza tras arrancar, VSync), Medio (1280x720, VSync), Bajo (1024x576, VSync),
  Muy bajo (1024x576, sin VSync).
- Compatibilidad no destructiva: estado antiguo Alto (resolucion completa) conserva graficos como
  Ultra y su FPS; antiguo Bajo (1280x720) conserva graficos como Medio y su FPS; Muy bajo antiguo
  sigue siendo Muy bajo; Ultra antiguo sigue Ultra.
- GameSettings.AppendEngineSettings escribe [video], [game], [mods], [log] y [cpu] de config.ini;
  MainWindow lo usa. Motor: fps_limit admite cualquier entero positivo (config.cpp, Kind::kFps);
  frame_limiter limita a min(fps_limit, refresco del monitor) con VSync. 144 es un limite valido,
  pero no garantizado: exige monitor de 144 Hz y un PC que lo alcance (medido antes: 119,9 FPS a
  120 en el PC de referencia).
- UI: combo de FPS con nota honesta; Personalizado deshabilitado como opcion manual; cambiar FPS
  no cambia el perfil.
- Pruebas: secciones 1-10 actualizadas (Ultra+144, Alto+144, JSON, config.ini, estados antiguos),
  seccion 19 (catalogo y buscador) y seccion 20 (descarga cancelada sin .part).

### Archivos modificados / nuevos
- Launcher/Pvz2Pc.Launcher/Models.cs
- Launcher/Pvz2Pc.Launcher/SettingsCatalog.cs (nuevo)
- Launcher/Pvz2Pc.Launcher/MainWindow.xaml
- Launcher/Pvz2Pc.Launcher/MainWindow.xaml.cs
- Launcher/Pvz2Pc.Launcher/LauncherSelfUpdate.cs
- Launcher/Pvz2Pc.Launcher.Tests/Program.cs
- Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj

### Pruebas ejecutadas
- `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release --nologo -v:minimal`
  -> compilacion correcta, 0 advertencias, 0 errores, exit 0.
- `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release`
  -> ALL PASS, exit 0.
- Captura local con `--captura --pestana Ajustes` y `PVZ2PC_DATA_ROOT` temporal: se ve la nueva
  pestana; con un state.json temporal Ultra+144 se muestra «Perfil grafico: Ultra · Limite de FPS:
  144» y el state.json guardado conserva Ultra y 144.

### Pendiente
- Descarga real desde GitHub, instalador autentico e interrupcion forzada (requieren autorizacion/Release).
- Prueba en PC antiguo y clic real en las demas categorias (no se automatizo el clic).
- No se ha tocado GitHub, PUBLICAR ni instalaciones reales. Version sin cambiar (0.3.9).

## 2026-12-22 — M0.8.69: Mummy Memory jugable (experimental), toques fantasma fuera, visor de logs
### Cambios
- `game/patches.cpp`: parches con huella, todo o nada, solo 13.5.2 y solo con `hotpackage_overlay`:
  `mummy_memory_touch_init` (0xeb7954.., falta el byte +0x341 del camello táctil) y `mummy_memory_placement`
  (0x954fdc..0x954ff0: el módulo llamaba al virtual genérico +0xf4, que volvía a avisar al mismo módulo; ahora
  llama a 0xeb7d24, la función propia del camello táctil para posición + retardo).
- `main.c`: eliminados los toques fijos de prueba en los frames 200, 500 y 800. Afectan a los motores de los paquetes
  0.3.6 a 0.3.9 (commit dd2670a1). Nuevo `PVZ2_TEST_TOUCH_FILE`, apagado de serie; con él las capturas se piden cada 3 frames.
- Launcher: `MummyMemoryMod.cs` crea los 3 niveles leyendo el OBB del usuario; interruptor por perfil, apagado de serie,
  exige motor M0.8.69. `LocalEngineRuntime` toma la versión de la línea «Motor:» de VERSION.txt.
- Launcher: el visor prefiere el Event Log de la última partida y el archivo de sesión copia los JSONL.
- Mod Menu F8: la fila MUMMY MEMORY indica ACTIVO/APAGADO.
### Pendiente
- Mummy Memory: ver una victoria. En la última oleada del Día 7 aparece un zombi abanderado normal; sin plantas podría
  hacer imposible ganar (no comprobado). Días 16 y 23 sin jugar.
- World Keys sin reiniciar: `PlayerInfo::UnlockGameFeature(this,id)` = 0x1aa1b2c (vector de features en +0x14c, avisa al
  resto del juego); jugador actual = singleton 0x29fd264, virtual +0xc. Hallado por análisis estático, sin llamar aún.
- Tienda 13.5.2 en partida y rendimiento del traductor: sin trabajo en esta ronda.

## 2026-12-22 — 0.3.10-alfa: Día 7 de Mummy Memory ganado, paquete e instalador
### Cambios
- Mummy Memory Día 7 no se podía ganar: el tutorial del juego añade 7 cartas (3 + 4) y mis oleadas sumaban un número par,
  así que siempre sobraba una. Primera oleada con un camello menos (52 cartas). El juego cuenta 3, 4 y 6 cartas por
  camello (0x9559b8, 0x955a28, 0x955a4c); Día 16 = 74 y Día 23 = 108, ya pares.
- `SuppressFlagZombie: true` en los 3 niveles: ya no entra el zombi abanderado.
- `main.c`: PNG de capturas con compresión 1 y filtro fijo; `PVZ2_SNAPSHOT_FBO_ONLY` para pruebas (la imagen de la ventana
  sale negra si está minimizada).
- `tools/build_release.py` (nuevo): monta el paquete, el manifiesto y el zip, y se niega si hay archivos del juego.
- Paquete: quitado de `config.ini` el texto antiguo `emulate_iap`; el motor no tiene esa opción.
- README: los enlaces apuntan a `GERARD13AJ/PvZ2PCNative`.
### Pendiente
- Días 16 y 23 sin jugar. El bot vio cartas paradas a medio girar al tocar una tercera muy rápido; no se vio jugando a mano.


## M0.8.70 (2026-12-22): mundos al instante y menos memoria (sin publicar)
- World Keys: abrir un mundo desde F8 llama entre frames a la funcion del propio juego (`PlayerInfo::UnlockGameFeature`, 13.5.2, VA 0x1aa1b2c) tras comprobar huella, gestor de perfiles y que el jugador cargado coincide con pp.dat. Si algo no cuadra no se llama a nada y se abre en el proximo arranque, como antes. Una llave que no se puede guardar ya no se gasta. Gancho de prueba: `PVZ2_TEST_OPEN_WORLD_FILE`.
- Memoria: la busqueda del catalogo de la tienda recorria los 1,5 GB del espacio del juego y los dejaba residentes; ahora se limita a la parte del heap usada (`GuestHeap::high_water`).
- dynarmic: la tabla de accesos fastmem pasa de hash map a bloques compactos (`fastmem_patch_table.h`); al vaciar la cache de codigo se devuelve la memoria y se avisa en el log. Cache del hilo principal: 128 -> 256 MB (`PVZ2_JIT_CACHE_MB` para medir).
- Compilacion: `cmake --build build-win64 --config Release --target pvz2native` -> exit 0; EXE SHA-256 `CB52F39DD66924062DE19B3C7B0E92D47C449903BE443A2B79DE4C289A2FC2FE` (despues solo cambio un comentario).
### 0.3.10-alfa publicada (2026-12-22, motor M0.8.70)
- Paquete e instalador rehechos con el EXE `C2A18673…F599F7`. Instalador SHA-256 `941168df…7f9851`, zip `fd8a759f…f7453d`. Release: https://github.com/GERARD13AJ/PvZ2PCNative/releases/tag/v0.3.10-alfa (docs `dec4476`).

### Limpieza de GitHub (2026-12-22)
- El usuario borró `GERARD13AJ/PvZ-2-RE` (API 404). Push de `origin` y `upstream` bloqueado (`NO_PUBLICAR`): el código fuente no se publica hasta que el usuario lo decida.
- `PvZ2PCNative`: commits y etiqueta v0.3.6-alfa reescritos con el correo noreply; árbol idéntico; copia previa en `DESARROLLO/Backups/PvZ2PCNative_public_antes_correo_20261222.bundle`.
- Pendiente: los commits del fork borrado siguen visibles por SHA en la red de SrDicov; solo puede quitarlos el soporte de GitHub.

## M0.8.71 (2026-12-22): World Keys en el mapa, icono y carga lenta (sin publicar)
- World Keys ya no se usan desde F8. Contador junto a las gemas y botón USAR LLAVE dentro de VISTA PREVIA, en el sitio de
  8.8.1 (`UseKeyButton`/`KeyImage` de su `WORLDPREVIEWDIALOG.RTON`). Al usar la llave se cierra la ventana y se llama a
  `UniverseMap::UnlockWorlds` (13.5.2, VA 0xa64038, con huella): animación y sonido originales del candado.
- Imágenes y letra: las originales, leídas al arrancar del OBB del usuario (`rsb_sprite.cpp`; cada imagen se comprueba con
  CRC-32). El programa no lleva nada de EA. Si faltan, avisa en el log y dibuja formas simples.
- Los controles los pinta el programa encima del fotograma (`mods/worldkeys_map.cpp`): 13.5.2 ya no tiene esos widgets.
  El texto «Completa X para desbloquear» se tapa con un trozo liso de la misma ventana.
- F8 > World Keys queda solo informativa. El launcher sigue pudiendo abrir mundos con el juego cerrado.
- Pantalla negra tras una carga lenta: `Native_onSurfaceCreated` se paraba al llegar a 20.000 millones de instrucciones.
  8.8.1 gasta 9.000 millones en una carga buena, esperando al hilo que lee el OBB; con el disco o la memoria saturados
  llega al límite. Ahora cada límite se anota con su posición y sigue; para a los 16. `PVZ2_TEST_TICK_BUDGET` lo baja en pruebas.
  Descartado: decidir según el avance de los otros hilos (no cuentan instrucciones y a ratos solo trabaja el principal).
- Icono propio (`tools/make_app_icon.py` -> `assets_app/app.ico`) en motor, launcher e instalador.
- Compilación: `cmake -S . -B build-win64`; `cmake --build build-win64 --config Release --target pvz2native` -> exit 0;
  EXE SHA-256 `f511730dc00275b15d89699e9ee45300c84a5e13f7f0d27ed2cb98995d357ab1`.
### Pendiente
- Tras reiniciar, la animación del candado de un mundo recién abierto se repite una vez.
- Premio del Día 6 de Egipto (llavero que cae y pantalla de premio) como en 8.8.1: no hecho.

## M0.8.71 (revisión b) — «No está la opción» de usar llave — 2026-12-22
- Aviso del usuario tras jugar en `PROBAR_0.3.11`. Su log (`log_a98e17a4`): 10 llaves, imágenes cargadas; tras ganar el Día 7 abrió
  tres veces la ventana de un mundo (por el número de llamadas, Mares piratas) y no usó ninguna llave. La primera apertura congeló
  el juego 2,9 s (fotogramas 79521-79522) y la X pulsada entre medias la cerró al aparecer.
- NO REPRODUCIDO: con su partida, sus gestos y su tamaño de ventana el botón sale siempre. Causa sin demostrar.
- Punto débil corregido (hipótesis, sin prueba de que fuera la causa): la dirección de la lista de mundos se guardaba una vez
  por sesión; ahora se lee de nuevo cada vez (`kWorldListPtrVa`).
- El log apunta en cada ventana `WORLDKEYS world_window` (mundo, estado, llaves y motivo) y `button_drawn` (sitio, color leído
  de la pantalla y error de OpenGL).
- Compilación: `cmake --build build-win64 --config Release --target pvz2native` -> exit 0;
  EXE SHA-256 `899c7694bec5e939f60c7a3c59ae07fae1d7f2336445c37364706904c67a5b1b` (copiado a `PROBAR_0.3.11`, partida intacta).

- `PROBAR_0.3.11` no abría con doble clic (`MISSING IMPORT __cxa_guard_acquire`): el AppData real del usuario no tiene `libNimble.so` ni
  `libc++_shared.so`; Claude veía otra carpeta. `config.ini` apunta ahora a `D:/PVZ2PC/PVZ2PCNative`. Abierto desde la terminal del usuario: PASS (460/461 imports, 46 FPS).

## M0.8.71 (revisión c) — la llave no se fundía al entrar en un nivel — 2026-12-22
- Aviso del usuario con captura: al entrar en un nivel la pantalla se funde a blanco y el contador de llaves quedaba encima.
- El contador se pinta sobre el fotograma ya hecho. Ahora lee el fundido del juego (`TransitionOverlayWidget`, `LawnApp+0x698`:
  sentido, estilo, duración e inicio), repite su curva y baja la opacidad igual. El estilo 1 (vuelta al mapa) no tapa y se ignora.
- El usuario confirmó en su partida que USAR LLAVE funciona: 10 -> 8 llaves (`future`, `dino`), `result=OK` en su log.
- Compilación: `cmake --build build-win64 --config Release --target pvz2native` -> exit 0;
  EXE SHA-256 `483a4fd7e59e57d7137b4b502a25622739b210d330867d1883bb7735b3f06757`.

## M0.8.72 — arrastrar sin saltos, rueda, teclado, mando y registro por pantallas — 2026-12-23
- **Almanaque que vuelve arriba (aviso del usuario).** Causa: un ratón da «mover» y «soltar» con microsegundos de diferencia y al
  juego le llegaban en el mismo fotograma; sus listas pierden la posición al frenar. `input_queue.cpp`: el «soltar» espera al
  fotograma siguiente al último «mover» y lleva la hora de su entrega. El juego pide los toques dos veces por fotograma, por eso
  separarlos solo por lotes no bastaba (primer intento, fallido).
- **`input/host_controls.cpp` (nuevo).** Rueda -> arrastre de un dedo (de lado en los mapas; Mayús la gira). Teclado: flechas o WASD
  mueven el puntero, Mayús izq. despacio, Espacio/Intro clic, Re Pág/Av Pág desplazan, Esc atrás (ya estaba). Mando: stick izq. o
  cruceta puntero, A clic, B/Start atrás, stick der. desplaza, LB despacio, RB rápido, Back/View panel F8.
  Intro solo se envía como tecla cuando el juego pide texto.
- **Registro.** `diagnostics/screen_watch.cpp` (nuevo, solo 13.5.2): apunta `SCREEN opened/closed` con el nombre original de cada
  ventana. Los fotogramas normales van en una línea por cada 600 (`NATIVE frames`); los de 33 ms o más conservan la suya. En la partida
  del usuario esas dos líneas eran 32 de 39 MB. El modo profundo las mantiene.
- **Hallazgos para el menú de mods (13.5.2, comprobados en memoria):** `LawnApp+0x5c4` = `Board`; `Board+0x73c` = `SeedChooser`;
  `SeedPacket` en `Board+0x754 + 0x18*i`; `WidgetManager+4` = lista de ventanas. `CheatManager` y `CheatUIPanel` existen pero sin
  ningún truco registrado (compilación `NonCheats`). `m_cheatKillZombie` pertenece a una clase con aturdimiento, no a `Zombie`.
- Compilación: `cmake --build build-win64 --config Release --target pvz2native` -> exit 0;
  EXE SHA-256 `5d9c5e0994fe64487f502e11d7c8b9719a2a3bbf26544687eff448fcb60cddef`.

## M0.8.73 — menú de mods: los cinco trucos que estaban en PENDIENTE — 2026-12-23
- `mods/level_tools.cpp` (nuevo; solo 13.5.2 / versionCode 1064, comprueba las primeras instrucciones de cada función y se
  desactiva si difieren). Usa el código original del juego; todo apagado en cada arranque, local y sin conexión.
  - **Pasar de un golpe**: `Zombie::TakeDamage` (0x106fb44), por donde pasa todo el daño; sube la cantidad y pone el indicador
    original «ignora la armadura». Los Zomboss quedan fuera.
  - **Saltar nivel**: `WaveManager::Update` (0xba06bc) con el reloj de oleadas adelantado, y la muerte del cortacésped (0x1078764)
    para cada zombi de `Board+0x3a0`. El nivel se gana por su camino normal, con premio. Se rinde a los 90 s si no hay oleadas.
  - **Soles infinitos**: `Board::SetSun` (0xe35be4) a 9990 cuando baja de 9000. **Plantas instantáneas**: espera de la ficha
    (0x1a78508, `+0x140`) a 0. **Coste cero**: `PlantType::GetCost` (0x10a6578) devuelve 0; al apagarlo se restaura.
- Posiciones: `Zombie+0x100` vida, `+0x104` máxima, `+0x321` segado; `Board+0xf4` soles; `WaveManager+0x1c/20/24/30`.
- Compilación: `cmake --build build-win64 --config Release --target pvz2native` -> exit 0; EXE SHA-256 `49315141ef8054ee80adb10d4b11322b31113dd6fa689f05382c955ccd1cc7b8`.

## M0.8.74 — la rueda ya no planta dentro de un nivel — 2026-12-23
- **Fallo (desde M0.8.72):** la rueda, Re Pág/Av Pág y el stick derecho se envían como un dedo que arrastra. En el césped, con una
  ficha cogida, ese toque plantaba. Reproducido en Cuevas congeladas Día 3.
- **Arreglo:** `pvz2_controls_block_scroll()` anula el gesto (y levanta el dedo si estaba a medias) mientras
  `pvz2_level_tools_on_lawn()` vale 1: hay tablero y su estado (`Board+0x9c`) no es 3 (elegir plantas). 5 = jugando.
- **Corrección:** `Board+0x73c` NO es el selector de plantas, como se creía: es un puntero a una ficha (`SeedPacket`). No se usa.
- Solo 13.5.2. En 8.8.1 no se conoce el estado del tablero y la rueda se comporta como antes.
- Compilación: `cmake --build build-win64 --config Release --target pvz2native` -> exit 0; EXE SHA-256 `337240f7fb430913dd952460c56eabefb4de58a71025e34f7c139f3621620f8f`.

## M0.8.75 — saltar nivel: zombis que aparecen tarde — 2026-12-23
- **Fallo:** «Saltar nivel» anotó ALL_WAVES_CLEARED y dejó de barrer, pero después aparecieron los 4 tripulantes del bobsleigh y el
  nivel siguió hasta que las plantas los mataron.
- **Arreglo:** tras darlo por limpio sigue quitando los zombis que aparezcan hasta que se cierra el tablero (registro LATE_ZOMBIE).
- Compilación: `cmake --build build-win64 --config Release --target pvz2native` -> exit 0; EXE SHA-256 `d926e8083f4fe3e8a29f31536127952201066f5a60296521ad2f1cbd7d7c5ceb`.

## 2026-12-23 - Launcher 0.3.11 instalado en este PC (motor M0.8.75), sin publicar

- Causa: el acceso directo del escritorio abria `Launcher\App` 0.3.6 (motor M0.8.64, sin icono) y su icono apuntaba a una carpeta de compilacion que ya no existe.
- `main.c` se identifica como `M0.8.75 (build m0875)` (seguia diciendo M0.8.71); launcher e instalador pasan a 0.3.11.
- Dos pruebas del launcher llevaban 0.3.10 escrito como version actual; ahora usan `AppInfo.Version` (`PVZ2_TEST_CURRENT_LAUNCHER` indica el exe si aun no hay paquete).
- Instalado: `PVZ2PCNative\Launcher\App` (anterior en `App.pre-0.3.11`, `state.json.pre-0.3.11.bak`, `acceso-directo.pre-0.3.11.lnk`) y motor en la carpeta nueva `PVZ2PCNative\JUGAR`, que el launcher encuentra antes que `D:\PVZ2PC\JUGAR` (esa no se toco). Partidas sin tocar.

## M0.8.76 — el último mundo («La grieta») en el mapa — 2026-12-23
- **Un mundo 13 es solo datos.** Una fila más en `worldmaplist.rton` y un `WorldData` más en `worldmapdata.rton`, servidos por
  hot-package. El juego busca el dibujo por el nombre (`IMAGE_UI_UNIVERSE_WORLDS_<NOMBRE>`): se usa `TWISTER`, que la 13.5.2 trae y no usa.
- **La grieta** (portal del final del mapa) es la única fila de `worldmaplist_utility.rton`; con la lista vacía, nuestra isla ocupa su sitio.
- **Los niveles necesitan un nombre que exista en el paquete.** Con `twister1` el nodo sale abierto pero el toque no hace nada; con
  `modern35`–`modern39` (vienen en el juego y ningún mundo los usa) entra. La regla se dedujo de esa prueba, no del código.
- `mods/extra_world.cpp` (nuevo; inactivo sin `hotpackage_overlay` y `textures/patches.txt`):
  - Dibujos: tras subir un atlas, pinta encima los PNG de `patches.txt` si el CRC-32 del atlas original coincide. El juego sube los
    atlas grandes por trozos seguidos (`glTexImage2D` sin datos y luego `glTexSubImage2D`); el CRC se acumula por textura.
  - Chile negro: el bucle de dificultad (0xd612f0–0xd613c8, solo 13.5.2, con comprobación de instrucciones) lee la dificultad en
    `sp+0x18` y los huecos en `sp+0x14`. Con dificultad 6 pone 1 y 1 y cambia el nombre del dibujo (`0x2a0ff80+0xc`) solo durante el bucle.
    El dibujo ocupa el hueco de `IMAGE_UI_UNITYDEFAULTS_BORDER`, un resto del editor sin uso conocido.
- `tools/build_last_world.py` + `tools/last_world_art.py`: generan mapa, textos en español, 4 niveles de cinta, el jefe y los dibujos a
  partir del OBB y del `main.pak` del primer juego **del propio usuario**. El arte resultante no entra en Git ni en ninguna versión publicada.
- Compilación: `cmake --build build-win64 --config Release --target pvz2native` -> exit 0; EXE SHA-256 `a4c84057ed45747544493d464f3af78982975c01b16d4e49feb1347042b2e540`.

## M0.8.77 — «Los orígenes»: 32 días, zona infinita y arte del primer juego — 2026-12-23
- **Nombre y chiles:** «La grieta» pasa a «Los orígenes»; 1 chile negro y 4 huecos, como los demás mundos.
- **Paquete propio** (`tools/rsb_patch.py`, `last_world_package.py`): copia privada del OBB (`origenes.obb`) con 9 zombis, 22 plantas y 6 jardines
  nuevos, hechos con los dibujos de la copia del usuario del primer juego. El original no se toca. El juego lee `PROPERTIES\RESOURCES.RTON`;
  se escriben los dos manifiestos.
- **32 días:** 1–7 día, 8–14 noche, 15–20 piscina, 21–26 piscina de noche, 27–31 tejado, 32 jefe; gargantuar el 16. Cinta en 8 días.
  **Sin niebla:** la 13.5.2 no trae ninguna (solo el efecto de una planta), así que 21–26 no esconden a los zombis.
- **Zona infinita** («Supervivencia: Infinita», se abre al ganar el día 16). Lo que exige el juego, visto en el código y probado:
  - el fichero del nivel debe llevar `dangerroom` en el nombre; no sobra ninguno, así que se renombra `dark30` (nadie lo usa) a
    `modern_dangerroom2` en el índice global, el grupo y los manifiestos;
  - `POPANIM_WORLDMAP_DANGER_NODE_<MUNDO>` y `IMAGE_WORLDMAP_DANGER_LEVEL_<MUNDO>`: sin la primera el mapa se queda bloqueado al abrirla;
  - el texto `NARRATIVE_DANGER_ROOM_INTRO_<MUNDO>_1`: sin él la mesa de cartas espera para siempre. **Solo está en español.**
  - `<Mundo>DangerRoomProps` en `propertysheets`: plantas iniciales y excluidas. Las cartas solo reparten plantas que tenga la partida, y las
    clásicas no se tienen; por eso las 8 van fijas y las cartas dan sol, nutrientes, cortacéspedes y poderes.
- **Mapa:** el nodo del jefe pide `POPANIM_WORLDMAP_ZOMBOSS_NODE_<MUNDO>`; sin él salía un sol suelto. Se usa el castillo de Tiempos modernos.
- **Cámara** (`mods/extra_world.cpp`): en los niveles de `textures/camera.txt` el zoom del tablero sube a ~1,33. Quita la franja vacía de la
  izquierda y agranda el juego sin deformarlo.
- **Abortos** (`libc_misc.cpp`): al mensaje se le añaden las direcciones de retorno y los textos que hay en la pila (máximo 2 informes).
- Compilación: `cmake --build build-win64 --config Release --target pvz2native` -> exit 0; EXE SHA-256 `8959af54d51c9bdc5ff28f8c5b5b1251580f72a13bf377f8cb9cb1723dcfd838`.

## M0.8.78 — «Los orígenes»: Zomboss del primer juego, niebla, seis idiomas y nombres de nivel propios — 2026-12-23
- **Zomboss** (`tools/last_world_boss.py`, nuevo): monta el robot del primer juego pieza a pieza con las etiquetas, eventos y duración del robot del
  futuro del 2, al que sustituye. Tipo nuevo `classic_zomboss` (grupo libre `PrizePinataZcorp`). Llama a zombis del primer juego
  (`ClassicBossSpawn1–4`); conserva caminar, misiles, embestida y 3 fases de 13000 del original. Las capas `Zomboss_Damage_State_*` solo se
  enseñan con daño, así que la pieza sana va siempre debajo.
- **Niebla** en los días 21–26 (3 a 5 columnas): `extra_world.cpp` la pinta entre el tablero y los botones; la antorcha abre un claro de 3x3.
  Se activa con `textures/fog.txt` y `fog.png`; direcciones solo de 13.5.2, con comprobación de instrucciones.
- **Textos** en es, en, fr, de, it y pt-br (`tools/last_world_text.py`).
- **Fallo corregido:** los nombres prestados (`modern35–44`, `pirate26–35`, `cowboy26–35`, `future26–27`) **sí se usan**: son las misiones de
  expansión de `QUESTS.RTON`. Con el mundo activado, esas misiones abrían nuestros niveles. Lo que decía M0.8.76 («ningún mundo los usa») era
  cierto pero no bastaba. Ahora 32 niveles de prueba internos, que ningún dato ni el motor nombran, se renombran a `twister1–32` en la copia
  privada (`rsb_patch.rename` cambia varios de una vez). El progreso del mundo se conserva; el juego vuelve una vez a Egipto al abrir.
- **Hallazgo:** los niveles de expansión siguen completos en 13.5.2 y 8.8.1.
- Compilación: `cmake --build build-win64 --config Release --target pvz2native` -> exit 0; EXE SHA-256 `e1d4d03145328357ff27c509041e3ba3fbf5c9129da3c2e90d09d7e221ac99a2`.

## 2026-12-23 — Los orígenes M0.8.80: roof, first-game Zomboss, pots, music; test profile in the launcher
- Roof and boss: `first_roof`, `first_boss`, `tools/last_world_boss_anim.py`. Bungees and van land on the board; the roof's left edge mirrors the drawing instead of a black strip. `PVZ2_BOSS_TEST=bungee|van|head` puts that attack first (tests only).
- Flower pots: `first_rules` also answers the lily pad's two "can a zombie eat me" questions (0x1405014, 0x1404f08) on pot levels; zombies walked past them before. The ice block rule 0x1070b60 is off on these levels.
- Music: the game's own boss music and garden ambience are silenced under ours, a long tune is not started twice; `PVZ2_AUDIO_DUMP=<file>` records what the game itself plays.
- Zombies: newspaper health and gargantuar health as in the first game (`tools/build_last_world.py`).
- Engine config: a `mod_hotpackage` folder beside the `.obb` is used by itself and wins over `hotpackage_overlay`, because a changed `.obb` only works with its data.
- `tools/rton_write.py`: 64-bit numbers are written as 0x40/0x46. Before, dates and ids of a save were written as 32-bit varints and the file could not be read back.
- `tools/install_test_profile.py`: adds or refreshes the engine, version and profile "PRUEBAS" in the launcher index with fixed ids, keeps a copy of the old index and checks that every other profile's files are unchanged. Must run from the user's own terminal (their %LOCALAPPDATA% is not the one the Claude app sees).
- Launcher: a finished `pvz2native` entry with no threads that Windows keeps until restart no longer counts as "already open". In source only; the installed launcher (0.3.11) still has the fault.
- Delivered to D:/PVZ2PC/PROBAR_GRIETA (engine, private obb, data, JUGAR_PRUEBAS.bat). Not published.

## M0.8.81 — El tejado: la cruz de plantar sigue la cuesta — 2026-12-23
- **Fallo** (fotos 202358 y 202409): la casilla elegida era la buena, pero la cruz (0xe35788) se pintaba plana y la planta de la mano (0xe34594) salía en la posición ya corregida, lejos del puntero.
- **Arreglo** (`mods/first_roof.cpp`, `runtime/dynarmic_config.cpp`): cada rectángulo de la cruz se pinta en tiras que bajan con el tejado, repitiendo la llamada original; lo que se lleva en la mano vuelve a estar bajo el puntero. En niveles sin tejado no cambia nada.
- **Launcher 0.3.12** instalado en `D:/PVZ2PC/PVZ2PCNative/Launcher/App` (el anterior en `App.pre-0.3.12`). El perfil PRUEBAS estaba en el índice de C:, que el launcher del usuario no lee; ahora está en el de D: y es el activo.
- `tools/install_test_profile.py`: `--active`. Regla nueva en AGENTS.md: el usuario prueba, el agente construye.
- Compilación: `cmake --build build-win64 --config Release --target pvz2native` -> exit 0; EXE SHA-256 `4b34ecf1237441c08ccf6c80367d1cf2de79c03c38c272bf9de83f27bf786ac3`.
- Estado: construido, esperando la prueba del usuario.

## M0.8.82 — Los orígenes: elegir tus propias plantas, una sola música y tamaños del primer juego — 2026-12-23
Compilado; **pendiente de que lo pruebe el usuario**.
- **Elegir plantas.** Los días sin cinta usaban `"SelectionMethod": "preset"` (ocho plantas fijas). Ahora usan la pantalla de elegir del propio juego (`chooser`, `AlwaysUseChooser`), con las plantas que la partida posee. Las del primer juego no están en ninguna partida: `first_rules.cpp` responde por ellas en 0x1aa1ef4 (nombre en r1 por 0x1aa1f08) y en la rejilla antigua (0xc806bc) mientras hay un nivel nuestro abierto. Fuera de este mundo no aparecen y la partida no se toca. Se conocen hasta el día del nivel o el más avanzado ganado (player+0x140); las de su tienda, tras ganar el día 32. `textures/rules.txt` lleva ahora el día de cada nivel y de cada planta.
- La zona infinita usa también `chooser`; las del primer juego están desde el principio y las cartas pueden traer las del jugador.
- **Música doble.** Causa: el juego pide `Play_Music_World` en los niveles normales aunque `LoadDefaultMusic` sea falso; solo estaba callada la del jefe. Ahora también es silencio en estos niveles (`last_world_music.py`).
- **Franja negra a la izquierda.** La ventana maximizada mide 1.90 de ancho por alto y la cámara tenía el tope en 1.33. Tope nuevo 1.43 (hasta 1.92); más ancho que eso, sigue la franja.
- **Chiles.** El juego hacía sitio para seis con dificultad 6; se escriben cinco sitios ([sp+0x14]).
- **Tamaños.** Zombis, plantas y cortacéspedes iban a 1.34; las casillas del primer juego miden 100 de alto y aquí 152: escala 1.52.
- La baldosa verde de la calle es del dibujo original del primer juego (`background1`): se queda.

## M0.8.83 — Los orígenes: la calle sin estirar — 2026-12-23
Compilado; **pendiente de que lo pruebe el usuario**.
- El usuario vio la calle «distorsionada a la parte de abajo y al final». Causa: `last_world_lawns.py` estiraba la calle para llenar los 1975 píxeles del césped de PvZ 2 y ponía una acera cruzándola por debajo.
- Ahora el dibujo del primer juego va a su tamaño, y la cámara se para donde acaba (columna 1699), como en el primer juego. El sitio de la calle es tablero+0x36c; se corrige en el campo y donde el juego lo lee al empezar el viaje (0xd0d154, 0xd0d15c, 0xd0d188, 0xd0d604).
- Bajo el dibujo, la carretera, el bordillo y las rayas continúan rectos; en la piscina, la valla y la hierba. Vale para día, noche, piscina, niebla, tejado y jefe.

## M0.8.84 — Los orígenes con candado y trucos en directo en F8 — 2026-12-23
Compilado; **pendiente de que lo pruebe el usuario**. No se ha publicado nada.
- **Los orígenes, aparcado por decisión del usuario** hasta que esté pulido y haya una forma legal de repartirlo. Sigue en el mapa, con el candado del juego y el texto «Necesitas 11 Llaves del Mundo y en el juego solo hay 10». `first_rules.cpp` responde «cerrado» para `twister` en 0xb8a1cc y 0xa61bac, tenga las llaves que tenga la partida. No se ha borrado nada. Para reabrirlo: `OPEN = True` en `tools/build_last_world.py`, que escribe la línea `open` en `rules.txt`.
- **`mods/player_tools.cpp` (nuevo)**: monedas y gemas al momento con las funciones del juego (0x1a98b70, 0x1a9f5e4); que no se gasten (0x1a98db0, 0x1a9f830; se recuerda en `sandbox_settings.ini`); desbloquear 210 plantas con 0x1aa15c8, con copia previa de `pp.dat`. Quedan fuera las seis que la tienda solo vende con dinero real.
- **`mods/level_tools.cpp`**: nutrientes infinitos (0xe1cd04), plantas invencibles (0x1aef584; `Plant::Kill` sigue pasando, así que la pala y las bombas funcionan), parar las oleadas, velocidad 0,5/2/3 (reloj+0x30) y matar a todos los zombis. Todos estos se apagan al cerrar.
- **F8**: RECURSOS y GAMEPLAY rehechos a dos columnas. En otras versiones del juego queda la página anterior (se aplica al próximo inicio).
- **Mummy Memory, días 16 y 23**: el módulo del minijuego dice cuántas cartas lleva cada camello (3, 4 y 6). Totales: 52, 74 y 108, todos pares: se pueden terminar. `build_mummy_memory.py` ahora se niega a crear un nivel impar.
- Compilación: `cmake build-win64` y `cmake --build build-win64 --config Release --target pvz2native`.

## M0.8.85 — Minijuegos y puzles: el menú original vuelve a abrirse — 2026-12-24
Construido; **pendiente de que lo pruebe el usuario**. No se ha publicado nada.
- El menú de Rompejarrones de 2014 sigue entero dentro de 13.5.2 (estado 23, `MiniGameDialog`); EA solo quitó su botón. No se ha hecho un menú nuevo: se ha vuelto a abrir el suyo.
- **Pantalla de modos**: cuarto hueco «Minijuegos» con el jarrón oficial (`HOTUI\GAMEMODESELECTIONSCREEN`). `mods/minigames.cpp` pide al juego que escuche el botón (0xb192cc), y al pulsarlo llama a la función del propio juego que va a ese menú (0x1110478). Al cerrar se vuelve a la pantalla de modos.
- **`tools/minigames.py` (nuevo)**: trece grupos de tres niveles. Los siete de jarrones originales (los de futuro, edad oscura y playa estaban apagados por el servidor), bolera, Bezombied (2), última defensa (2) y rarezas (aplasta al zombi, zombis invisibles y columnas, que EA dejó hechos en sus niveles de prueba).
- Los niveles son copias de los del juego puestas encima de niveles de prueba sin usar (`dev/*`), sin las recompensas de la aventura. No se pueden listar los de la aventura: el juego vuelve siempre a este menú al acabar un nivel de esa lista.
- `ARCADE_CONFIG` lleva un modo más, el último, con todos los grupos; el gancho 0x1249070 enseña ese. Cada nivel está además en su modo, que es de donde el juego saca sus poderes.
- `tools/rsb_patch.py`: `replace` puede cambiar y renombrar archivos del mismo grupo; busca los sitios en el índice como estaba y rechaza nombres que no existen.
- Faltan por hacer: «Yo, zombi», Zombotany y la tragaperras.
- Compilación: `cmake build-win64` y `cmake --build build-win64 --config Release --target pvz2native`; datos con `python tools/build_last_world.py <obb> <main.pak> <salida> <copia.obb>`.
## M0.8.86 — Trucos nuevos, saltar cualquier nivel y fallos de la prueba del 24 — 2026-12-24
Construido; **pendiente de que lo pruebe el usuario**. No se ha publicado nada.
- **Saltar nivel** se quedaba esperando oleadas en los niveles que no las tienen (jarrones, Bezombied, última defensa). El tablero pregunta en cada cuadro si sus reglas dan el nivel por ganado (0xe30904): ahora el truco contesta que sí y el juego gana el nivel por su propio camino. Con oleadas sigue adelantándolas y, si en 25 s no ha acabado, gana igual. Con Zomboss no se sabe si acaba bien.
- **Rábano casillero** y ultomate tienen su propia función de precio (0x148dd4c, 0x15f0c98); «cero soles» ya las cubre.
- **Plantar la fila entera** y **nutrientes a la fila entera**, dos trucos: repiten en el resto de la fila lo que hace el jugador, con las funciones del juego que dicen si se puede y que lo hacen. La planta imitadora no se repite.
- **Poderes gratis** (el modo gratis que ya trae el juego, 0x1956870) y **poderes infinitos** (el tiempo no baja, 0x83da40 y 0x83dc14), dos trucos. Uno infinito se suelta con clic derecho, con el botón de F8 o apagando el truco.
- **Monedas y gemas**: botón «AL MÁXIMO» (999 999 999); en el tope no se puede subir más, la cuenta se hace en 64 bits; gemas de 1000, 10 000 y 100 000.
- **Rueda del ratón hacia arriba**: el dedo simulado saltaba al 40 % de la altura, fuera de la lista de plantas. Ahora se queda en el puntero o lo más cerca posible, y no se pierde el paso que no cabía al volver a empezar.
- **Plantas del primer juego** (`classic_*`): fuera de Los orígenes cuentan como «HideInPlantViewers» (0x10a61b8), así que no salen en el selector de otros mundos.
- **Aplasta al zombi**: 13.5.2 ya no trae los cuatro dibujos del martillo; en su lugar se pide el sobre de Hammeruit.
- «Desbloquear todas las plantas» no abre mundos: 0xb8a0e4 mira la lista de mundos de la partida, no las plantas.
- Compilación: `cmake --build build-win64 --config Release --target pvz2native`. Los datos y el paquete son los de M0.8.85.

## M0.8.87 — Los orígenes encadenado y trucos para fila, columna y todo el campo — 2026-12-24
Construido; **pendiente de que lo pruebe el usuario**. No se ha publicado nada.
- **Los orígenes, prohibido** (`tools/last_world_lock.py`, nuevo): la isla oscura, con trece cadenas dibujadas al estilo de PvZ 2, el candado dorado del propio juego (`UI_Universe_Lock`) y un cartel «REQUIERE [llave] 10/11» con la llave y la letra del juego, en sus seis idiomas. Candado, llave y letra se leen del `.obb` del usuario.
- **Contador en directo**: `patches.txt` admite `lang=es` y `keys=5`. El motor pinta el número de Llaves del Mundo que quedan y lo repinta en la textura cuando cambia; se olvida de ella cuando el juego la borra.
- **Sin entrada ni vista previa**: el motor contesta que ese mundo es «próximamente» (0xa61b70), un estado que ya tiene el juego: sin botón y sin nada al tocar la isla. 0xd60734 evita que oscurezca las cadenas. El texto anterior de la vista previa se ha quitado.
- **Plantar** y **nutrientes**: cada uno con cuatro opciones en F8: solo una, horizontal, vertical y todo el campo. Los nutrientes se dan de tres en tres plantas por cuadro, para no ahogar un PC viejo.
- Para reabrir el mundo sigue bastando `OPEN = True` en `tools/build_last_world.py`: vuelve también la isla sin cadenas.
- Compilación: `cmake --build build-win64 --config Release --target pvz2native`; dibujos con `build_last_world.pictures`. `origenes.obb` y los niveles no cambian.

## M0.8.88 — Plantar en fila, columna y todo el campo, en las casillas correctas — 2026-12-24
Entregado el 2026-12-24 a las 11:29 en PROBAR_GRIETA y PRUEBAS. **El usuario confirma que plantar en horizontal, vertical y todo el campo va bien** y que le gusta la isla con cadenas. Los nutrientes por zonas los ha probado solo en parte.
- Fallo visto por el usuario en Egipto, día 11: con «todo el campo» los girasoles salían sobre lápidas y el resto quedaba vacío. También afectaba a horizontal y vertical, desde M0.8.86.
- Causa: 0xcc9df8 devuelve 1 cuando se puede plantar (`clz` del veredicto) y el motor lo leía como 0. Se saltaba las casillas buenas y plantaba en las prohibidas.
- Arreglo en `level_tools.cpp`: se planta solo si contesta 1. Los nutrientes ya leían bien sus dos preguntas (0x1bdf4e0 y 0x1bdee30), igual que el juego en 0x105df00 y 0x105e1c8.
- Compilación: `cmake --build build-win64 --config Release --target pvz2native`.

## Launcher 0.3.13 — Enviar registro, y publicación en GitHub — 2026-12-24
Publicado como pre-release `v0.3.13-alfa` con el sí del usuario (motor M0.8.88, EXE `66f855224af14f35`; solo cambia el texto de versión respecto al entregado `8ec6b01d8d27197e`).
- `SupportReport.cs` y botón «Enviar registro»: deja en el Escritorio un zip con los registros de las 3 últimas partidas y los datos del PC. Sin juego ni guardados.
- El juego no se ha abierto con este paquete público limpio.
- Después de publicar se corrigió la nota: el botón de actualizar solo sirve desde 0.3.7.

## Launcher 0.3.14 — El botón de actualizar rechazaba lo que descargaba — 2026-12-24
Publicado como pre-release `v0.3.14-alfa` con el sí del usuario, con capturas y descripción nuevas.
- Fallo: `DownloadAndVerifyInstallerAsync` guardaba la descarga como `….exe.part` y `UpdatePayloadInspector.TryInspect` rechaza todo lo que no acabe en `.exe`. Afecta al código de 0.3.8 a 0.3.13; visto de verdad en 0.3.10. La 0.3.7 no lleva esa comprobación y sí se actualiza.
- Arreglo en `GitHubUpdater.cs`: el nombre provisional acaba en `.part.exe`.
- Prueba nueva con un instalador real: `PVZ2_TEST_INSTALLER=<instalador>` antes de `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release`. Obligatoria antes de cada publicación.
- Las versiones ya instaladas de 0.3.8 a 0.3.13 no se pueden arreglar desde fuera: hay que ejecutar el instalador con doble clic sobre la misma carpeta.
- Fallo pendiente, visto después de publicar: 0.3.7 → 0.3.14 con el botón quedó a medias (motor nuevo, launcher y `paquete.json` viejos, `Launcher.bak`). `Install` falla al primer archivo ocupado y no reintenta; el script de 0.3.7 vuelve atrás solo con el launcher. No está demostrado qué proceso ocupaba el archivo. Arreglo previsto: que el instalador espere y reintente. Mientras, la página pide cerrar el launcher y usar el instalador.

## Los orígenes para todos, paso 1 — el constructor sin Python — 2026-12-24
Prioridad 1 del usuario: que cualquiera pueda usar el mundo del primer juego con sus propios archivos. En marcha; nada publicado ni entregado.
- `tools/build_last_world.py` se convierte en un solo EXE con PyInstaller (`--onefile`, con `pvz1_music.ps1` dentro): 23 MB, sin Python en el PATH, código 0 en 178 s, 1,2 GB de RAM en el PC principal. No lleva arte del juego: lee el OBB y el `main.pak` del jugador.
- Los 50 archivos de datos, imágenes y sonidos salen iguales a los entregados, salvo `boss.bin` y la copia del OBB. Causa vista en `boss.bin`: se recorría un `set` sin orden. Ordenado en `last_world_boss_anim.py` y `last_world_cast.py`; `boss.bin` ya sale igual con dos semillas. Falta confirmar la copia completa del OBB.
- La música necesita el `bass.dll` de la edición de PC; la de Android no lo trae.
- Falta: aceptar la edición gratuita de Android, integrarlo en el launcher y probarlo en el portátil viejo.

## Launcher 0.3.15 (sin publicar) — 2026-12-24
- Varias ventanas: `RunningGames.cs` sustituye al bloqueo «El juego ya está abierto». Solo se impide abrir dos veces la misma partida (mismo perfil y misma versión), leyendo `session.json`; cada sesión archiva solo su propio registro.
- Instalador: espera hasta 20 s si un archivo está ocupado (`ExtractWaiting`).
- «Los orígenes» para todos: `LastWorldMod.cs` y un panel en la pestaña World Keys. Busca el Plants vs. Zombies de PC del jugador (Steam y carpetas habituales, o elegido a mano), crea el mundo en `Datos/Mundo/<versión>` con `herramientas/ConstructorMundo.exe` y lo activa en el perfil. Nada de los juegos va en el paquete.
- `tools/build_last_world.py`: `OPEN = True`, la isla ya no está encadenada en los mundos nuevos. `tools/build_release.py` admite archivos añadidos (`ruta=archivo`).
- Constructor congelado con PyInstaller 6.22.2 (Python 3.14.6, numpy 1.26.4, Pillow 12.3.0); licencias en `LICENCIAS`.
- Medido: la copia del juego de 1 063 604 224 bytes solo difiere del original en 16 bloques de 64 KB y 127,75 MB añadidos al final. PENDIENTE: que el motor lea esa diferencia y no haga falta la copia entera.
- Decisión del usuario: no se puede obligar a comprar el primer juego. PENDIENTE: mirar la edición gratuita de Android (falta su permiso para descargarla) o un mundo solo con el arte de PvZ 2. La copia pirata de Archive.org no se usa.
- 8.8.1: las funciones del menú de mods no se encuentran por parecido (GCC/clang 6 frente a clang 21); hay que localizarlas una a una. PENDIENTE.
- El usuario descarta la edición de Android y la idea de dos calidades de mundo. Salida encontrada: la demo oficial y gratuita de Steam (app 3592, mismo depósito que el juego 3590). El launcher abre su página y, al volver, la encuentra solo.
- Decisión del usuario: un instalador de PvZ2 PC Native que no sea de una versión publicada ya no se bloquea al elegirlo a mano. `RiskyInstallerWindow.cs` avisa de los riesgos, pide marcar una casilla y por defecto no instala. La descarga automática sigue exigiendo el SHA-256 publicado, y cualquier otro programa se rechaza.
- La búsqueda de actualizaciones en el PC ofrecía un archivo de Windows por llevar «launcher» en el nombre (captura del usuario, 0.3.12): ahora mira también qué dice ser el archivo.
- Petición del usuario: todo lo nuestro junto en Ajustes y un clic para jugar al original. Nueva categoría «Extras de PC Native» (la primera): World Keys, menú de mods F8, botones de monedas y gemas, Los orígenes y Mummy Memory, por perfil. Antes estaban repartidos en World Keys y Mods.
- Un interruptor para todo, en Ajustes y en Inicio: `PlayerProfile.PlayOriginal`. Al arrancar el juego se leen `UsesModMenu`, `UsesWorldKeys`, `UsesMummyMemory`, `UsesLastWorld` y `UsesExchange`; los mods de recursos importados tampoco se cargan. Lo elegido se conserva y vuelve al encenderlo. Las partidas no se tocan.
- Los orígenes ofrece siempre las dos vías: carpeta del juego (GOTY) o demo gratis de Steam.
- Fallo corregido: la página no se enteraba al cambiar de versión en la Biblioteca, y decía «Solo existe para la 13.5.2» aunque estuviera elegida (leía `IsEnabled`, que también es falso cuando está apagado algo de alrededor).
- Ayuda de desarrollo: `--captura <png> --pestana <nombre> --alto <píxeles>` para ver una página larga entera.
- Cartel de archivo no verificado (petición del usuario): muestra siempre el nombre completo del archivo y la versión que dice ser; avisa si el nombre y el interior dicen versiones distintas, o si es la misma ya instalada. Un instalador cuya versión no se reconoce ya no se rechaza al elegirlo a mano: sale el cartel. La descarga automática lo sigue rechazando.

## Motor M0.8.89 y Los orígenes, segunda parte (sin publicar) — 2026-12-24
Pedido del usuario mientras jugaba a la 0.3.15. Construido, esperando su prueba.
- Maceta, seta congelada, petaseta y margarita no se ofrecían nunca al elegir plantas: no tenían hoja de niveles (la margarita la tenía con `UsesLeveling: false`). `SHEETS` en `build_last_world.py` se la da. Prueba de la causa: «invalid plant stats for plant classic_flowerpot» en el registro del usuario.
- `last_world_almanac.py`: textos propios de las 40 plantas en seis idiomas. Lo que hace cada una se toma del propio juego, salvo las cuatro que aquí son distintas.
- `last_world_cards.py`: fondos del almanaque del primer juego (día, noche, piscina, niebla, tejado) en sitio libre de los atlas. Antes el fondo era `TUTORIAL`, una imagen que no existe: la cruz.
- `last_world_map.py`: camino propio; el anterior era el de Modern Day, copiado.
- Dificultad: los puntos de cada oleada suben desde el día 8, hasta un 50 % más el día 31. La margarita llega el día 17, cuesta 50 y sus nutrientes dan 12 monedas.
- Mummy Memory: `mummy_cards.cpp`, en el final del reparto (0x955198), cuenta las cartas del nivel y reparte las sueltas al final. El parche `mummy_memory_tutorial` (0x955550) hace que el tutorial del día 7 salga siempre: sin sus 9 cartas el total es impar. La causa exacta del desajuste en el juego no está demostrada.
- Compilación: `cmake --build build-win64 --config Release --target pvz2native`; constructor con PyInstaller 6.22.2.
- Propuesta de nutrientes, mundo infinito y plantas nuevas: `REGISTROS DE PROJECTO/NUTRIENTES_ORIGENES_2026-12-24.md`. Sin hacer.
- Después del instalador `421a0999…` (petición del usuario): el fondo de cada planta es el del sitio donde el mundo la da (`last_world_cards.backdrop`). Irá en el siguiente instalador; el entregado lleva los fondos del almanaque del primer juego.
- Nutrientes de Los orígenes, primera tanda (decididos por el usuario): números en `RULES`, `SHEETS` y `PROJECTILES` de `build_last_world.py`; nuevo archivo de datos `projectiletypes`. Lista completa y lo que falta: `REGISTROS DE PROJECTO/NUTRIENTES_ORIGENES_2026-12-24.md`.
- Los orígenes, cuatro plantas más (44): guisantralladora (`megagatling`), melancoseta (`gloomvine`), espadaña (`homingthistle`) y mazorca cañón (`banana`), con dibujo del primer juego hecho en el PC del jugador. `last_world_cast.py` (`PLANT`, `LIKE`, `SIZE`, `LONGER`, `cob`), `build_last_world.py` (`POWERS`, `THROWN`, `PROJECTILES`, `RULES`, `SHEETS`); archivo de datos nuevo `powers`. El juego lo carga con la misma función que los demás (0x19cdfe4).
- Motor M0.8.90, `mods/first_food.cpp`: lo que hacen los nutrientes en Los orígenes además de lo de PvZ 2. (1) El nenúfar y la maceta se duplican con su propio tipo: el juego pide siempre el tipo «lilypad» por su nombre (0x14043c0), así que en el tejado la maceta no creaba nada. (2) Nenúfar y maceta dan además nutriente a las plantas que estén sobre los de alrededor (8 casillas). (3) La planta carnívora, al acabar de comer, a toda su fila. Lo que damos nosotros no vuelve a repartir. Compilado con `cmake --build build-win64 --config Release --target pvz2native`, sin errores.
- Motor M0.8.91, «se queda mejorada»: al acabar el nutriente (0x1aef078) la planta se cambia por otra como hace la imitadora del juego (0x1503958: su capa a 4, la nueva con 0xcca97c en la misma casilla y con el mismo nivel, y la vieja fuera con 0xb7f0a0). Qué se cambia por qué lo dice `textures/food.txt`, que escribe `tools/build_last_world.py`: repetidora -> guisantralladora; melancoseta, mazorca cañón, hielaguisantes, pinchohierba y pinchorroca -> su propia versión `classic_*_fed`, que no sale en ninguna lista ni en la zona infinita. La guisantralladora no se cambia: su componente guarda en +0x40 cuántos guisantes suelta (4; el juego ya la deja en 5 tras el nutriente) y se le pone 8. Los grupos de dibujo de la guisantralladora se cargan también con la repetidora. Compilado con `cmake --build build-win64 --config Release --target pvz2native`, sin errores.
- Motor M0.8.92, `mods/first_food.cpp`: papapum e hipnoseta de Los orígenes. Papapum: el juego lanza cada copia con 0x1458e20(componente, casilla); la casilla que elige se cambia (0x1458ee8) por una libre de alrededor (0xcc9df8 dice si cabe) y las demás se lanzan en el mismo fotograma con esa misma función. Hipnoseta: al darle nutriente se añade un `classic_gargantuar` en su fila (0xe2a3bc) y se le pone del lado de las plantas como hace el juego en 0x150895c; al morderla después, el juego lee su estado en 0x15085b8 y se le da cero, así que solo hipnotiza. `BRINGS` en `build_last_world.py` carga los dibujos y sonidos del Zombistein con la planta. `FOOD` en `last_world_almanac.py`: texto del nutriente de doce plantas en seis idiomas.
- Motor M0.8.93: nutriente de diez plantas más de Los orígenes. `textures/food.txt` tiene dos órdenes nuevas: `health <n>` (la vida, en +0x84, y su tope, en +0x88, por n una sola vez por planta, y otra vez entera) y `brings <zombi>` (un zombi de nuestro mundo del lado de las plantas; la hipnoseta pasa a usarla). En `build_last_world.py`: `HEALTH`, `BRINGS`, cuatro plantas más en `FED` (seta desesporada, seta marina, magnetoseta, lanzamaíz) y números nuevos en `SHEETS`. El alcance de las esporas es el ancho de su rectángulo de disparo (0xc6b6b8 lo copia al proyectil). Textos en seis idiomas en `FOOD`.
- Motor M0.8.94: nutriente de la petaseta y la seta congelada de Los orígenes. El juego contesta que no a dárselo (0xa9eea0, la respuesta sale por
  0xa9eeac): a las nuestras, mientras no han estallado, se les contesta que sí. Lo que reciben va a un componente que no hace nada (0x1ae7890) y el motor
  las cambia al momento por su versión `_fed`, con la luz y el sonido del juego (0x1aee3d0). `textures/food.txt` tiene dos órdenes nuevas: `waits <a> <b>`
  y `rushes <a>`, en fotogramas antes del final de la etiqueta. La animación lleva 45 fotogramas más de temblor (`HOLD` en `last_world_cast.py`) que solo
  se ven con el nutriente en la mano (`PlantfoodCursor`, dibujado en 0x105dc18); sin él, el motor salta al último. Compilado con
  `cmake --build build-win64 --config Release --target pvz2native`; mundo con `python tools/build_last_world.py <obb> <pak> <salida>`.
- Motor M0.8.95 y launcher 0.3.15: el mundo infinito, sin premios todavía. Nuevos `tools/infinite_world.py`, `mods/infinite_world.cpp` y `InfiniteWorldMod.cs`;
  `patches.txt` acepta `won=<a>[-<b>]`; dificultad 7 = dos chiles negros; botón «MUNDO INFINITO SIN LLAVES» en F8, solo para la sesión. Cómo funciona:
  `REGISTROS DE PROJECTO/MUNDO_INFINITO_2026-12-24.md`. Compilado con `cmake --build build-win64 --config Release --target pvz2native`; datos con
  `python tools/build_last_world.py --infinite <obb> <salida>` y `python tools/build_last_world.py <obb> <pak> <salida> <copia>`.
- Motor M0.8.96: la isla del mundo infinito no salía en el mapa (primera prueba del usuario). Causa: 0x1396520 solo da por existente un mundo de la lista si el
  paquete tiene un grupo `WorldExists_<nombre>`; Los orígenes usa `twister`, que ya lo trae, e `infinite` no. `infinite_world.cpp` cambia ese texto en 0x13965b4 por
  `WorldExists_modern` solo para nuestro mundo y lo apunta en el registro (`world_exists`). Los datos no cambian: no hay que volver a crear el mundo.
  Compilado con `cmake --build build-win64 --config Release --target pvz2native`.
- Motor M0.8.97: lo que `first_food.cpp` hace desde el M0.8.90 (evoluciones, vida doble, papapum alrededor, hipnoseta, petaseta y seta congelada) NO se había ejecutado
  nunca. Causa: `object_of` llamaba a 0x1fc6bf4 con la lista general en vez del almacén que devuelve 0x1fc9a7c, así que ninguna planta tenía tipo y se dejaba sin decir nada.
  Prueba: en el registro del usuario hay decenas de `PlantFoodUsed` y ni un `first_food`. Ahora, si una planta no tiene tipo, se apunta `result=NO_TYPE`.
- Los orígenes, `last_world_levels.py`: `SuppressFlagZombie`. El juego añade por su cuenta el zombi de la bandera en cada horda y la oleada ya traía el nuestro: salían dos.
  Está en el código, pero NO en el instalador de este apunte: irá con los dibujos de los nutrientes, que también obligan a volver a crear el mundo.
- Motor M0.8.98, tras la prueba del usuario con M0.8.97 (la nuez no cambiaba y la isla infinita no respondía):
  (1) `first_food.cpp`: el final del nutriente de la nuez no llegó en minuto y medio de su partida. Nuez, nuez alta y calabaza cambian al recibirlo (`now` en `textures/food.txt`);
  las demás se vigilan en +0xf8 además de en 0x1aef078, y si en dos minutos no acaban se apunta `result=NO_END`.
  (2) `first_rules.cpp`: el mapa marca cada isla una sola vez al entrar (0xa61b00, marcas en +0x12c). Si el mundo infinito se abre o se cierra con el mapa a la vista, se cambian las
  marcas y se llama a 0xd5f784; se apunta `island=open|shut`.
  (3) `tools/last_world_better.py`: dibujos de las que se quedan mejoradas, hechos en el PC del jugador: nuez cascarrabias, calabaza de hierro, plantorcha de obsidiana con fuego blanco,
  hielaguisantes con llama de hielo, seta desesporada grande. Cada una usa un grupo de dibujo libre (`FED_GROUP`). Su vida lleva ya dentro la de la armadura.
  (4) Mundo infinito, petición nueva del usuario: se abre con la primera llave y cada una de las otras añade su mundo al sorteo. Falta el resto de lo pedido
  (sus plantas, premios, «a ver cuánto aguantas», pantalla de aceptar el reto): `REGISTROS DE PROJECTO/MUNDO_INFINITO_2026-12-24.md`.
  Los dos mundos piden ahora el motor M0.8.98 y hay que volver a crear Los orígenes. Lleva también `SuppressFlagZombie`.
  Compilado con `cmake --build build-win64 --config Release --target pvz2native`; constructor con PyInstaller.

## 2026-12-24 - M0.8.99: translating faster, and the infinite world with all the player's plants

- dynarmic: register allocator scans only what a block has touched, no heap allocation per request or value; the block's
  memory slab is reused per thread; flat opcode table; verification pass without a tree; memory fallbacks in a table instead of a
  map; whole-program optimisation (/GL, /LTCG; CMakeLists backup `.pre-m0899-ltcg.bak`). `PVZ2_JIT_DUMP=<file>` writes every
  translated block; `PVZ2_SAMPLE_PERIOD_MS` shortens the profiler's period.
- Infinite world: the chooser offers the zone's cards and every plant of the player (0xc84040, 0x1051af4) and they are kept in
  the record; the buttons of the game's own screen between rounds say "take the challenge" / "leave it here"; strength goes up
  every two rounds and each round adds more points for ever.
- NOT done: the prizes in order, the second part with only basic rewards. The cards between rounds are still the game's.

## 2026-12-24 - M0.9.0: the infinite world's prizes, its sign, and its eleven original keys

- It opens with the keys of ALL eleven worlds (user's correction; 0.8.98 and 0.8.99 opened with one). The island shows the
  game's own key of each world, dark until that world is finished (patches.txt: `key=<n>`), and counts 0/11 to 10/11.
- A round won (record +0xc goes up by one) gives the next shop plant the player lacks (`prize` lines of infinite.txt, made
  from PLANTTYPES `Premium`), with the game's own 0x1aa15c8. The six sold only for real money are never given.
- With none left, the second part: coins (the game's CashOutRanks table) and gems, and two steps harder.
- A wooden sign with the game's font and button says what was won (`pvz2_sign_show`; `--sign-picture` draws it to a PNG).
- NOT done: the five missing PvZ 1 plants, which go first in the prizes, do not exist yet.

- Also in M0.9.0: in the infinite world the plants of the first game met in Los orígenes can be chosen (`guest` lines; never written in the save); first_rules hid them outside its own levels.

- Launcher: the M0.8.46g recovery import ran at every start of a launcher without paquete.json, adding a second 13.5.2 and forcing one profile to that engine. It now does nothing once any engine is registered (test added).

- Launcher, Los orígenes: two lines say which first game is used (Steam demo, GOTY or another folder, from Steam's own app records) and whether the world is on in this profile; the demo button hides once a game is found. The infinite world's text now says all eleven keys are needed.

## Motor M0.9.1 — maceta y mazorca cañón de Los orígenes; 0.3.15 en borrador — 2026-12-25

- Maceta (`first_food.cpp`): el nutriente del nenúfar (0x14042c0) crea la planta con el nombre fijo "lilypad" (0x140481c, `bl 0xcca97c`). Nuevo gancho en 0x140481c (r3, con respuesta) que, cuando la planta alimentada es nuestra maceta (en 0x14043e0 la referencia de tipo del nutriente no es la de la planta: se comparan 8 bytes), cambia el nombre por "classic_flowerpot" (texto corto guardado en el bloque `g_room`, 24 bytes más). Palabras nuevas comprobadas: 0x1404810 y 0x140481c.
- Mazorca cañón (`build_last_world.py`, `last_world_music.py`): ClassicCob 1800 de daño y radio 1,0; ClassicCobFed 1950 y 1,7; hoja de niveles `ActionSplashDamage` 1800 / 1950. Sonidos del plátano del PlantFramework: `Play_Plant_Banana_Attack_Start` y `Play_Plant_Banana_PlantFood_Fire` → `coblaunch`; Activate, Disarm, PlantFood_Start y PlantFood_Reload → silencio.
- Comprobado: motor compila; `--controls-selftest` 24/0; `--worldkeys-selftest` 21/0; ConstructorMundo.exe nuevo (PyInstaller 6.22.2) rc 0: 274 datos, 75 dibujos, 10 zombis / 44 plantas / 6 céspedes en juego.obb; ClassicCob 1800/1950 y `songs.txt` con `coblaunch.wav`; `--infinite` rc 0. Launcher: ALL PASS rc 0. Instalación aislada en `DESARROLLO\pruebas\0.3.15_M0901` rc 0 (motor M0.9.1 build m0901).
- Paquete 0.3.15-alfa nuevo: zip sha256 d2d6aecf221896f215a6d87511d831050e64ef8e3fd02b7f92a35bc317c34b7d; instalador sha256 aa8e7f615872af50731294c92581101180b221fa76ff1cd0a16d8cfb9e5f6aa5. Entregado en PROBAR_GRIETA (motor, VERSION.txt, z.dll, datos nuevos y origenes.obb nuevo). La instalación real del usuario no se tocó: su launcher y su juego estaban abiertos.
- Release v0.3.15-alfa creada como BORRADOR en GERARD13AJ/PvZ2PCNative (instalador y zip adjuntos), sin publicar. README, CHANGELOG, release-manifest y capturas nuevas del repo público, pendientes de su revisión.
- Pendiente de Los orígenes: el Zombistein hipnotizado no mata nada, falta el bailón que invoca la hipnoseta y los zombis del mundo nuevo no salen en el almanaque.
- Publicación (con el «sigue» del usuario tras enseñarle el borrador): release `v0.3.15-alfa` PUBLICADA como pre-release en `GERARD13AJ/PvZ2PCNative` (`isDraft: false`, `publishedAt` 2026-12-25T00:04:53Z), tag `v0.3.15-alfa` en el commit `5ef0317` del repo público; notas con 4 capturas más (12 en total).
- Repo público (`DESARROLLO\github_PvZ2PCNative_public`), commit `5ef0317` subido a `main`: README, CHANGELOG, SECURITY, `docs/COMPATIBILIDAD.md` y `release-manifest.json` a 0.3.15-alfa / motor M0.9.1 / instalador sha256 aa8e7f61…; capturas nuevas `assets/juego_los_origenes.png`, `assets/juego_jefe_zomboss.png` y `assets/juego_la_grieta.png`.
- Comprobado: la API de Releases devuelve `v0.3.15-alfa` primera, `draft=False`, `prerelease=True`, adjunto con digest `sha256:aa8e7f61…`; las URLs de descarga y de las imágenes responden; pruebas del launcher con `PVZ2_TEST_INSTALLER=Instalar_PvZ2PCNative_0.3.15-alfa.exe`: ALL PASS rc 0 (251 PASS).
- La instalación real del usuario sigue sin tocar: su launcher (PID 5420) y su juego (PID 23584) siguen abiertos.
- Instalación real actualizada el 2026-12-25 01:16 (launcher y juego cerrados): `Instalar_PvZ2PCNative_0.3.15-alfa.exe --instalar-en D:\PVZ2PC\PVZ2PCNative` rc 0. Motor M0.9.1 (`pvz2native.exe` sha256 72275566…, `z.dll` be453d…), launcher 0.3.15-alfa (sha256 6eb64d3e…) y `herramientas\ConstructorMundo.exe` nuevo (sha256 6350808c…); `JUGAR\VERSION.txt` dice M0.9.1.
- Datos del mundo: `Mundo\cac41…\juego.obb` ya era idéntico al nuevo (sha256 eb05b23…), no se tocó; `mod_hotpackage` sustituido por el nuevo (448 archivos, sha256 iguales al original; `music/coblaunch.wav`, ClassicCob 1800/1950). Copia del anterior en `DESARROLLO\Backups\mod_hotpackage_real_pre_m0901_20261225`. Se conservaron `levels\egypt7/16/23.rton` de Mummy Memory (451 archivos en total). El primer `robocopy` falló por la conversión de rutas de Git Bash (`/E` → `E:/`); se repitió con `MSYS2_ARG_CONV_EXCL='*'` rc 1 (copias hechas).
- El agente no abrió el juego: pendiente de la prueba del usuario (maceta y Mazorca Cañón).

## Motor M0.9.2 — hipnoseta de Los orígenes: Zombistein amigo que hace daño y bailón con 5 zombis extra — 2026-12-25

- Daño del Zombistein hipnotizado (`first_food.cpp`, `build_last_world.py`): la wiki y el código confirman que el Gargantuar hipnotizado solo aplasta si está en el bando zombi (flag +0x20 bit 1); en el bando planta el motor lo hace "comer" con EatDPS=0. Nuevo tipo oculto `classic_gargantuar_friend` = copia de `classic_gargantuar` (mismo grupo PAM PrizePinataExplosives) con hoja `ClassicGargantuarFriendDefault` (`ImpType=classic_imp`, `Hitpoints=3000`, `EatDPS=1500` = SmashDamage). Lo trae la hipnoseta con nutriente (`BRINGS["hypnoshroom"]`); come zombis con el bucle del motor (1500 DPS). `classic_gargantuar` enemigo no cambia.
- Bailón (`last_world_cast.py`, `last_world_package.py`, `last_world_text.py`, `build_last_world.py`): tipos nuevos `classic_dancer` (base tutorial, 500 de vida, 0.3 de velocidad) y `classic_backupdancer` (270, 0.3) con arte PvZ 1 (`zombie_dancer.reanim`, `zombie_backup.reanim`; tracks duplicados renombrados en el backup) en los grupos PAM libres `PrizePinataEnchantmint` y `PrizePinataArmamint` (ids POPANIM_EFFECTS_PRIZE_PINATA_ENCHANTMINT / ARMAMINT). Nombres en 6 idiomas: "Zombi bailón" / "Zombi extra" en español.
- `first_food.cpp`: `g_hypno` pasa a mapa planta→{itself, fila, x, alimentada}; `look_at_hypnos()` cada 12 frames busca nuestras hipnosetas en el césped (`plants_at`, `object_of`, `kind_of`, +8 = itself) porque el gancho `kBitten` (0x15085b8) no puede llamar al juego. Al morder una hipnoseta nuestra: se devuelve `g_room` (hipnosis normal, sin el Gargantuar nativo). Si no tenía nutriente: `bring_in("classic_dancer")` donde estaba la planta y 5 `classic_backupdancer` alrededor (sitios relativos {0,+110}, {-1,+30}, {1,+30}, {0,+210}, {-1,+130}, {1,+130}, {0,+320}, {-1,+230}, {1,+230}, {0,+430}; filas 0..4, x≤860), escalonados 12 frames cada uno. `bring()` se separa en `bring_in(name, fila, x)`.
- Comprobado: motor compila (M0.9.2 build m0902, sha256 3dcb8087…); `--controls-selftest` 24/0; `--worldkeys-selftest` 21/0; mundo completo rc 0: 274 datos, 75 dibujos, 12 zombis / 44 plantas / 6 céspedes en juego.obb (sha256 8847914a…); datos verificados (hoja Friend EatDPS 1500, hipnoseta carga los grupos del amigo, textos es "Zombi bailón"/"Zombi extra", manifiesto con los dos POPANIM en sus grupos); pruebas del launcher ALL PASS rc 0. Entregado en PROBAR_GRIETA (motor, z.dll, VERSION.txt, LEEME.txt, mod_hotpackage nuevo y origenes.obb nuevo).
- Instalación real actualizada (launcher y juego cerrados): motor M0.9.2, z.dll, `JUGAR\VERSION.txt` M0.9.2; `Mundo\cac41…\mod_hotpackage` sustituido (448 archivos iguales al build + egypt7/16/23 conservados = 451; copia del anterior en `DESARROLLO\Backups\mod_hotpackage_real_pre_m0902_20261225`); `Mundo\cac41…\juego.obb` nuevo (sha256 8847914a…).
- Sin publicar: ni commit ni release 0.3.16 (el launcher sigue en 0.3.15-alfa). El agente no abrió el juego: CONSTRUIDO, espera la prueba del usuario (hipnoseta con y sin nutriente).

## Motor M0.9.3 — almanaque de Los orígenes: sus 44 plantas y 12 zombis salen con su ficha — 2026-12-25

- Zombis (`build_last_world.py` `cast()`): la lista del almanaque es `DefaultGameProps.ZombieAlmanacOrder` de `propertysheets.rton` (212 nombres; los 243 tipos fuera de ella son variantes de evento: beghouled, bighead, feastivus, etc.). Se añaden al final los 12 tipos de `CAST`, sin `classic_gargantuar_friend` (oculto de la hipnoseta). `cast()` carga también `propertysheets` y `plantalmanacdata`; `files["propertysheets"]` pasa por `V.endless_rules()` como antes.
- Plantas (`build_last_world.py` `cast()`): el almanaque recorre las fichas de `PLANTALMANACDATA.RTON` (220 fichas) y por cada una consulta su tipo (`0x10a61b4` "is for lists" y `HideInPlantViewers` +0xa0 de `PlantTypes`; bucle de AlmanacManager 0xce5930, 0xce5a90-0xce5c00). Se añaden 44 fichas `classic_<kind>` copiadas de la planta de PvZ 2 que imitan (`LIKE.get(kind, kind)`); la marigold no tiene ficha en el juego: usa la de lilypad sin la fila Family (Cost, PacketCooldown, Hitpoints).
- Motor (`first_rules.cpp`): el gancho `kTypeHidden` (0x10a61b8, HideInPlantViewers) solo fuerza ocultar las `classic_*` dentro de niveles de otros mundos (`!g_ours && !g_visit && board != 0`). Con `board == 0` (mapa; el almanaque se abre desde ahí) queda el valor de los datos: 0 en `classic_*` (visibles) y 1 en `classic_*_fed` (ocultas). El selector de plantas de otros mundos sigue con board != 0 y las oculta igual que antes.
- Comprobado: motor compila (M0.9.3 build m0903, sha256 2af8a808…); `--controls-selftest` 24/0; `--worldkeys-selftest` 21/0; mundo completo rc 0: 275 datos, 75 dibujos, 12 zombis / 44 plantas / 6 céspedes (juego.obb sha256 8847914a…, sin cambios); datos verificados (ZombieAlmanacOrder 224 = 212 + 12, sin duplicados ni amigo; plantalmanacdata 264 = 220 + 44, marigold sin Family; textos ZOMBIE_CLASSIC_* y CLASSIC_* en es); launcher ALL PASS rc 0. Entregado en PROBAR_GRIETA (pvz2native.exe, z.dll, VERSION.txt, LEEME.txt; mod_hotpackage: propertysheets.rton sha256 2fb6bffe… y plantalmanacdata.rton sha256 37c58fe9… nuevos; origenes.obb igual). Antiguo motor guardado como pvz2native.M0.9.2.exe.
- Instalación real actualizada (launcher y juego cerrados): motor M0.9.3, z.dll, `JUGAR\VERSION.txt` M0.9.3; `JUGAR\pvz2native.M0.9.2.exe` guardado; mod_hotpackage: propertysheets.rton y plantalmanacdata.rton nuevos (452 archivos = 449 + egypt7/16/23 conservados; copia previa en `DESARROLLO\Backups\mod_hotpackage_real_pre_m0903_20261225`); juego.obb ya era el mismo (8847914a…).
- Sin publicar: ni commit ni release (el launcher sigue en 0.3.15-alfa). El agente no abrió el juego: CONSTRUIDO, espera la prueba del usuario (almanaque: pestaña Plantas y pestaña Zombis; y que en otros mundos no salgan).
## Motor M0.9.4 — el mundo infinito: Los orígenes en la mezcla — 2026-12-25

- Pedido del usuario: terminar lo que está medio añadido. Lo pendiente de este turno que se podía cerrar sin ingeniería inversa nueva: «Los jardines y zombis de Los orígenes salen en la mezcla solo si esa persona ya ha creado ese mundo» (MUNDO_INFINITO_2026-12-24.md).
- `tools/infinite_world.py`: `ORIGENES = "origenes"`; `origins(base, kinds, sheets)` crea 20 niveles `levels/infinite/origenes_<s>_<m>` (5 fuerzas × 4 maneras) desde la zona infinita de Los orígenes (`last_world_levels.endless`: jardín de la piscina, con marea y cortacéspedes de piscina). El generador toma los 8 zombis de esa base (classic, cone, bucket, door, newspaper, football, imp, gargantuar) con su `WavePointCost` (100, 200, 400, 400, 700, 700, 100, 1500) y las mismas mezclas de `pool()`: 0 todos; 1 classic/imp/cone/bucket ×1,2; 2 classic/bucket/door/newspaper/football/gargantuar; 3 classic/imp/cone/bucket/door/gargantuar ×1,05. Puntos de `STRENGTH` (150/35/8 … 500/125/30). `DangerRoomModuleProperties` = `InfiniteDangerRoomProps`; `LevelDefinition`: `ForceNextLevel=modern_dangerroom3`, `Name=[DANGER_ROOM_INFINITE_ORIGENES_<1..5>_LEVEL_NAME]`, `LoadDefaultMusic=True` (música de sala de peligro del juego: las canciones del 1 van por nombre de nivel y todas las rondas del infinito comparten `modern_dangerroom3`); `StartingSun` 150 de nuestra zona. Textos: `infinite_world.words(language, present, origins)` añade 5 nombres por idioma con el nombre de nuestro mundo («Los orígenes», «The Origins», «Les origines», «Die Ursprünge», «Le origini», «As Origens»); `notes(..., origins=True)` escribe `place origenes 5 4 -` (12 lugares).
- `tools/build_last_world.py`: solo la construcción completa (con Los orígenes) genera esos niveles desde `endless`; `--infinite` sola sigue igual (11 lugares, sin origenes).
- `pvz2native/src/mods/infinite_world.cpp`: `can_come` da por bueno un lugar sin llave propia (solo los datos del mundo que lo trae lo añaden). Ninguna palabra de `kCode` cambia. `main.c`: identidad M0.9.4 (build m0904).
- Comprobado: motor compila (sha256 `9ea61a7bad3cd9709f26f88069f343e0885fd4da86d062ce8bd4b11ba6a6eb47`; `z.dll` `c8ca2ba0…` sin cambios); `--controls-selftest` 24/0; `--worldkeys-selftest` 21/0; datos completos rc 0: 295 archivos (275 + 20 niveles de origenes), 75 dibujos; contra el mundo M0.9.3: solo +20 niveles y cambiados los 6 `lawnstrings-*.rton` y `textures/infinite.txt`; `infinite.txt`: 12 lugares (último `origenes`), 42 `guest`, 147 `prize`, 11 `key`; `origenes_2_1` decodifica: nombre ORIGENES_3, siguiente `modern_dangerroom3`, música True, sol 150, generador 336/84/16, 4 zombis; textos en los 6 idiomas; `--infinite` sola rc 0: 11 lugares y 0 origenes; pruebas del launcher ALL PASS rc 0.
- Entregado en PROBAR_GRIETA (pvz2native.exe, VERSION.txt M0.9.4, LEEME.txt nuevo; mod_hotpackage: +20 niveles y 7 archivos sustituidos; origenes.obb igual, `8847914a…`). Instalación real (juego y launcher cerrados): `JUGAR` motor `9ea61a7b…`, z.dll, VERSION.txt M0.9.4; `Mundo\cac41…\mod_hotpackage`: +20 niveles y 7 archivos sustituidos (copia de los 7 anteriores en `DESARROLLO\Backups\mod_hotpackage_real_pre_m0904_20261225`); juego.obb sin cambios. No se guardó copia `pvz2native.M0.9.3.exe` (se sobrescribió antes de copiarla; siguen M0.9.1 y M0.9.2).
- Sin publicar: ni commit ni release (launcher 0.3.15-alfa). El agente no abrió el juego: CONSTRUIDO, espera la prueba del usuario (varias rondas del mundo infinito: que salga «Los origenes - Ronda N» en el jardín de la piscina con sus zombis; y en el mundo infinito hecho solo con PvZ 2, que no salga).
- Sigue pendiente (registros NUTRIENTES_ORIGENES, MUNDO_INFINITO, IDEAS_PARA_APROBAR, FUNCIONES_DESEADAS): las cinco plantas del 1 como primeros premios (no existen; hoja paraguas, planterna, imán de oro y grano de café necesitan MOTOR, imitadora parte de `imitater`); los nutrientes MOTOR de NUTRIENTES_ORIGENES (carnívora disparar cabezas, tripitidora el gordo, pinchohierba conos y cubos, seta marina la marea, cactus resto, trébolador, bipetidora bolas, frustrella meteorito, ajo, pinchorroca devolver golpes); ideas aprobadas A3 trofeos, A4 tienda jugando, A6 «Yo, zombi», A7 minijuegos, A8 logros; perfiles internos, iconos/diálogo original de Keysplosion y saltar tutorial.
## Motor M0.9.5 — la marea de la seta marina; y las rondas de Los orígenes del infinito con sus reglas — 2026-12-25

- Petición del usuario: seguir con lo medio añadido. NUTRIENTES_ORIGENES, seta marina: «La marea: MOTOR».
- `pvz2native/src/mods/first_food.cpp`: orden nueva `tide <n>` en `textures/food.txt` (`TIDE = {"seashroom": 100}` en `build_last_world.py`). Al recibir nutriente una seta marina nuestra (`classic_seashroom`), `tide_back(n)` recorre la lista de zombis del tablero (board+0x3a0, como `level_tools.cpp`), y a los zombis vivos y no segados (vida en +0x100, segado en +0x321) que están en el carril del agua (y = 222 + 76·2 = 374, con margen ±20: es lo que da 0xe2a3bc a un zombi de la fila 2, y `pool.txt` dice carril 2, 1 carril) los mueve hacia atrás `n` puntos (tope x 900) con el +0x34 de su tabla, igual que `first_boss.cpp`: actualiza sitio, carril y disparos. Se apunta `tide=100 moved=N` en el registro de eventos (`first_food`).
- Almanaque (`last_world_almanac.py`, FOOD de `seashroom`): texto nuevo en los 6 idiomas que dice también lo de la marea.
- Rondas de Los orígenes dentro del mundo infinito (corrección de M0.9.4 en los datos, sin tocar el motor): `notes()` escribe `place origenes 5 4 modern_dangerroom2`; el motor pasa ese nombre a `pvz2_first_pool_on_level`, `pvz2_first_music_on_level`, `pvz2_first_rules_on_level`, `pvz2_first_mowers_on_level`, etc. (vfs.cpp). Así esas rondas usan un solo carril de agua como nuestra zona infinita, suenan con la música de la piscina del primer juego y ofrecen las plantas de Los orígenes (g_ours; sin bloques de hielo al matar con la seta congelada). `LoadDefaultMusic=False` en sus niveles para que suene la canción del 1 (los demás lugares del infinito siguen igual).
- `main.c`: M0.9.5 (build m0905).
- Comprobado: motor compila (sha256 `49c29031cab01574d8da17067c8a0d862bcf3d1c06af1dab547fa604294f2522`; z.dll `c8ca2ba0…` sin cambios); `--controls-selftest` 24/0; `--worldkeys-selftest` 21/0; mundo completo rc 0 (295 archivos, 75 dibujos); frente al M0.9.4 entregado: 28 archivos cambiados (6 lawnstrings, 20 niveles `origenes_*`, `textures/food.txt`, `textures/infinite.txt`) y ninguno nuevo ni borrado; `food.txt` tiene `classic_seashroom tide 100`; `infinite.txt` tiene `place origenes 5 4 modern_dangerroom2`; `origenes_2_1` con `LoadDefaultMusic=False`; texto nuevo de la seta marina en los 6 idiomas; pruebas del launcher ALL PASS rc 0.
- Entregado en PROBAR_GRIETA (pvz2native.exe `49c29031…`, VERSION.txt M0.9.5, LEEME.txt; mod_hotpackage: 28 archivos sustituidos). Instalación real (juego y launcher cerrados): `JUGAR` motor `49c29031…` (copia del M0.9.4 guardada como `pvz2native.M0.9.4.exe`), VERSION.txt M0.9.5; `mod_hotpackage` real: 28 archivos sustituidos (copia de los 28 anteriores en `DESARROLLO\Backups\mod_hotpackage_real_pre_m0905_20261225`). juego.obb sin cambios.
- Sin publicar: ni commit ni release. El agente no abrió el juego: CONSTRUIDO, espera la prueba del usuario (seta marina con nutriente en la piscina, con zombis en el carril del agua; y rondas de Los orígenes en el infinito: música del 1, un carril de agua).
## Motor M0.9.6 — dos arreglos de M0.9.4/M0.9.5 — 2026-12-25

- Arreglo 1 (música de las rondas de origenes dentro del mundo infinito): `infinite_world.origins()` ya no pone `LoadDefaultMusic=False`; lo pone `build_last_world.py` después de `music()`, y solo si las canciones se hicieron (el mismo `LoadDefaultMusic=False` de la zona infinita). Antes, si la música del primer juego no se podía hacer (`WARNING: without the first game's music`), esas rondas habrían quedado en silencio: el juego habría callado su música y no habría canción del 1. En este PC la música sí se hace, así que los datos quedan iguales: 0 archivos cambiados frente a M0.9.5.
- Arreglo 2 (`first_food.cpp`, marea de la seta marina): margen de la fila del agua `kWaterGap` 20 → 24 (la y del zombi puede moverse un poco al caminar/bailar en el agua; los carriles están a 76, así que ±24 no alcanza a los de al lado; la fila del agua es la 2, y = 374).
- `main.c`: M0.9.6 (build m0906). Motor compila (sha256 `55cd779d0ce9444e048da6e3b6ca2dad09e322328f3d392e9fcb9907a252f57e`); `--controls-selftest` 24/0; `--worldkeys-selftest` 21/0; mundo completo rc 0 (295 archivos) idéntico al entregado en M0.9.5; pruebas del launcher ALL PASS rc 0. `py_compile` de los tres módulos tocados, ok.
- Entregado en PROBAR_GRIETA y en la copia real `JUGAR` (juego y launcher cerrados): pvz2native.exe `55cd779d…`, VERSION.txt M0.9.6, LEEME cabecera M0.9.6; copia del motor M0.9.5 en `JUGAR\pvz2native.M0.9.5.exe`. Sin publicar: ni commit ni release. El agente no abrió el juego: CONSTRUIDO, espera la prueba del usuario.
## Motor M0.9.7 — pruebas rotas de la interfaz F8 y comentario viejo — 2026-12-25

- Bug encontrado al pasar la bateria de `tools/tests` (pytest): 2 fallos en `tools/tests/test_sandbox_f8_wiring.py` (103 pasaban). No era el programa: las pruebas seguian pidiendo cosas de versiones viejas del panel F8:
  - `test_world_keys_page_uses_the_real_module` exigia el boton «ABRIR (1 LLAVE)» y la llamada `pvz2_worldkeys_open_world(worlds[i].id)` dentro del panel. La pagina WORLD KEYS es ahora solo de lectura a proposito: las llaves se gastan en el mapa de mundos del propio juego (`worldkeys_map.cpp`), como en el original. Prueba corregida: comprueba que la pagina usa el modulo real (`available`, `keys_held`, `claimed`, `is_unlocked`), que NO gasta llaves (`assertNotIn` de `pvz2_worldkeys_open_world(` y del boton viejo) y que manda al mapa («Las llaves se usan en el mapa de mundos», «USAR LLAVE»).
  - `test_unverified_gameplay_is_labeled_not_faked` buscaba el texto «no se simula» de cuando los trucos de GAMEPLAY eran PENDIENTE; ahora son reales (`pvz2_level_tools_*`, `player_tools`). Prueba renombrada a `test_gameplay_tools_are_real_and_resources_are_not_faked`: mantiene las etiquetas, `pvz2_mod_menu_queue_resources`, `PVZ2_MOD_MENU_RESOURCE_AMOUNT`, «no es un infinito automatico», anade `pvz2_level_tools_skip_level()` y los `assertNotIn` de «SOL ILIMITADO» y «regalar».
- `pvz2native/src/mods/sandbox_toolkit.cpp`: comentario de cabecera de WORLD KEYS corregido (decia que abria mundos; ahora dice la verdad: solo lectura, las llaves se gastan en el mapa del juego). Solo comentario.
- `main.c`: M0.9.7 (build m0907). Compila (sha256 exe `1e15d48d1166146c6f3defa014edd30a4513e8d997b3711cdba808d125ace9b2`); `--controls-selftest` 24/0; `--worldkeys-selftest` 21/0; `test_sandbox_f8_wiring.py` 12/12; bateria entera de `tools/tests` verde (ver TEST_REPORT). Datos sin cambios (mismo mod_hotpackage de M0.9.6).
- Entregado en PROBAR_GRIETA y copia real `JUGAR` (juego y launcher cerrados): pvz2native.exe `1e15d48d…`, VERSION.txt y cabecera de LEEME M0.9.7; copia del motor M0.9.6 en `JUGAR\pvz2native.M0.9.6.exe`. Sin publicar. El agente no abrio el juego: CONSTRUIDO, espera la prueba del usuario.

## Motor M0.9.8 — selector del mundo infinito, ficha del Zombot y aviso de refresco — 2026-12-25

- Selector de plantas (bug del usuario: «En Mares Piratas aparece un catálogo de plantas reducido frente al que se muestra en Los orígenes»): en `pvz2native/src/mods/first_rules.cpp`, `known_day()` solo daba las plantas del primer juego en las rondas de otros lugares del mundo infinito (`g_visit`) cuando la partida tenia dias ganados de Los origenes o el truco F8 sin llaves; las rondas de origenes (`g_ours`, dia 33) las daban todas. Ahora `g_visit` devuelve siempre `kLastDay + 1`: los 12 lugares del mundo infinito (Mares Piratas incluido) ofrecen todas las plantas de Los origenes, igual que las rondas de origenes. Los niveles normales de PvZ 2 no cambian (`g_ours` y `g_visit` falsos: las `classic_*` siguen ocultas). Prueba: `tools/tests/test_last_world_helpers.py::InfiniteGuestCatalogTests` y datos: 42 `guest`, `place origenes 5 4 modern_dangerroom2`.
- Almanaque (bug del usuario: los zombis de Los origenes no salian bien): faltaban `ZOMBIE_CLASSIC_ZOMBOSS_DESCRIPTION` y `ZOMBIE_CLASSIC_ZOMBOSS_DESCRIPTION_HEADER` en los 6 idiomas. Causa: `last_world_almanac.words()` copiaba de `ZOMBIE_ZOMBOSSMECH_MODERN_FUTURE_*` (tipo sin textos); el Zombot del almanaque original es `zombossmech_future` (`ZOMBIE_ZOMBOSSMECH_FUTURE_*`). `build_last_world.zombie_text_sources()` manda el texto del jefe a `zombossmech_future`; el tipo y su comportamiento no cambian. Verificado en los 6 `lawnstrings-*.rton` nuevos: 0 textos faltantes para los 12 zombis (nombre, descripcion y cabecera). `ZombieAlmanacOrder`: 224 unicos, los 12 al final, sin `classic_gargantuar_friend`; `plantalmanacdata`: 264 fichas (44 `classic_*`).
- Rendimiento y FPS (pedido del usuario): medido en este PC que la pantalla (NVIDIA RTX 3050, 1920x1080) esta a 60 Hz y `EnumDisplaySettingsW` solo ofrece 1920x1080 a 50/59/60 Hz; con VSync el tope efectivo es 60 FPS aunque el limite sea 144. No hay limitador interno: `onDrawFrame` tarda ~4-6 ms. En `frame_limiter.c/.h`: `pvz2_frame_limit_effective_fps()` y `--video-selftest` (8/8); `pvz2_frame_limit_init()` registra resolucion y Hz de la pantalla y avisa si VSync impide llegar al limite (subir la pantalla a 144 Hz en Windows o quitar VSync). No se fuerza nada ni se cambia el sistema. `PROBAR_GRIETA/config.ini` y `config_pruebas.ini`: `fps_limit = 60` -> 144 (como el launcher).
- Refactor sin cambio de salida: `quiet_origins(files)` y `zombie_almanac_order(order)` en `build_last_world.py`, para pruebas deterministas. Mundo completo reconstruido en carpeta temporal (295 archivos, 75 dibujos): frente a lo entregado solo cambian los 6 `lawnstrings-*.rton` (0 nuevos, 0 borrados; 469 archivos iguales en todo lo demas). 8 canciones del primer juego para 33 niveles; `LoadDefaultMusic=False` en los 33 y en los 20 niveles `origenes_*`; `food.txt` con `classic_seashroom tide 100`; `pool.txt` carril 2, 1 carril en `modern_dangerroom2` y `twister15..26`.
- Hipnoseta y bailon (auditoria de datos, sin cambio): `classic_dancer` (id 468, grupo PAM libre `PrizePinataEnchantmint`) y `classic_backupdancer` (id 469, `PrizePinataArmamint`) estan en `zombietypes.rton`; `classic_gargantuar_friend` (id 471) y `classic_gargantuar` (467) comparten grupo `PrizePinataExplosives`; `food.txt`: `classic_hypnoshroom brings classic_gargantuar_friend`. Son los grupos PAM libres que ya describe M0.9.2; no se tocaron.
- Comprobado: motor compila (M0.9.8 build m0908, exe sha256 `5343e1aae031aa549d82347a8db51dffe38583f240d23337bec04f5caeff83e0`, 9.449.984 bytes); `--video-selftest` 8/8 PASS; `--controls-selftest` 24/0; `--worldkeys-selftest` 21/0; `python -m pytest tools/tests -q` -> **112 passed, 14 subtests passed** (7 pruebas nuevas en `tools/tests/test_last_world_helpers.py`, 105 -> 112); pruebas del launcher `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` -> ALL PASS rc 0; datos: 295 archivos, 75 dibujos; en los 6 idiomas 12 zombis x 3 textos (nombre, descripcion, cabecera) sin faltar.
- Entregado SOLO en `PROBAR_GRIETA` (la instalacion principal `JUGAR` NO se toca en esta mision; sigue en M0.9.7): `pvz2native.exe` `5343e1aa…`, copia del motor anterior en `PROBAR_GRIETA\\pvz2native.M0.9.7.exe`; 6 `lawnstrings-*.rton` sustituidos (`lawnstrings-es-es.rton` sha256 `e41a9d2a…`); `VERSION.txt` y `LEEME.txt` M0.9.8; configs a 144. Copia de los 6 lawnstrings anteriores en `D:/PVZ2PC/DESARROLLO/Backups/mod_hotpackage_pre_m0908_20261226`. Launcher sin cambios (0.3.15-alfa). Sin publicar: ni commit ni release. El agente no abrio el juego: CONSTRUIDO, espera la prueba del usuario.


## Motor M0.9.9 — nutriente del cactus (datos) — 2026-12-26

- Petición: MISION AUTONOMA COMPLETA (continuacion). NUTRIENTES_ORIGENES, Cactus: «Rafaga; se estira y se encoge muy deprisa para pinchar globos, zombis lejanos y los que tiene encima»; «Resto: MOTOR».
- Investigado en el OBB 13.5.2: el cactus ya tiene en su propia hoja (`CactusProps` / `CactusDefault`) lo necesario: `Actions` (disparo normal 2,0 s; disparo de nutriente 2,0 s; ataque a globos 1,2-1,5 s), `SpikeCooldown` 0,5, `SpikeDamage` 10, `SpikeRange` (rectangulo pegado a la planta: -45, ancho 95), `PFSpikeCooldown` 0,5, `PFSpikeDamage` 20 y `BonusDamage` 10. Su hoja de niveles escala `ActionDamageNormal`, `ActionXVelocity`, `Cactus_SpikeDamage`, `Cactus_BonusDamage` y `Cactus_PFSpikeDamage`. No hizo falta codigo nuevo del motor.
- `tools/build_last_world.py`, `FED["cactus"]`: reglas de la version abonada (props copiadas de `CactusDefault`): los tres `Actions` dividen sus tiempos de espera entre 5 (normal 0,4-0,4; nutriente 0,4-0,4; globos 0,24-0,3), `SpikeCooldown` 0,5 -> 0,2 y `PFSpikeCooldown` 0,5 -> 0,2. Numeros de la hoja de niveles: `ActionDamageNormal` x1,5 (30 -> 45 al nivel 1; 120 -> 180 al 10), `ActionXVelocity` x1,5 (333 -> 499,5; 733 -> 1099,5), `Cactus_SpikeDamage` x2 (10 -> 20; 40 -> 80), `Cactus_BonusDamage` x2 (45 -> 90; 180 -> 360), `Cactus_PFSpikeDamage` x2 (20 -> 40; 80 -> 320... el nivel 10 base es 40 -> 80; ver build). El juego convierte `classic_cactus` en `classic_cactus_fed` al acabar el nutriente (`textures/food.txt`), oculto de las listas, como los demas `FED`.
  (La hoja `classic_cactus` ya doblaba `Cactus_PFSpikeDamage` de 20-80 a 40-160; la abonada lo dobla otra vez a 80-320.)
- Prueba nueva en `tools/tests/test_last_world_helpers.py` (`CactusNutrientTests`): valida que los tres tiempos de espera bajan mas de 4 veces, que las dos esperas de pinchos bajan, y que las cinco cifras del cactus suben y son exactamente las de su hoja. `pytest tools/tests/test_last_world_helpers.py -q` -> 8 passed.
- Comprobado: motor compila con `cmake --build build-win64 --config Release --target pvz2native` rc 0; `pvz2native.exe` 9.449.984 bytes sha256 `e677f48b204e124e09325205993c119931fd0df53500dc163f17370bf9157d77`; `--video-selftest` 8/8 PASS; `--controls-selftest` 24/0; `--worldkeys-selftest <carpeta temporal>` 21/0; `python -m pytest tools/tests -q` -> 113 passed, 14 subtests passed en 80,68 s; launcher tests ALL PASS rc 0. Mundo completo a carpeta temporal rc 0 (295 archivos de datos, 75 dibujos, 8 canciones): frente a `PROBAR_GRIETA/mod_hotpackage` 469 archivos, 0 nuevos, 0 borrados, 4 cambiados (`plantlevels.rton`, `plantproperties.rton`, `planttypes.rton`, `textures/food.txt`). RTON generado: `ClassicCactusFedDefault` con tiempos (0,4/0,4), (0,4/0,4), (0,24/0,3), `SpikeCooldown` 0,2, `PFSpikeCooldown` 0,2; `classic_cactus_fed` con `ActionDamageNormal` 45-180, `ActionXVelocity` 499,5-1099,5, `Cactus_SpikeDamage` 20-80, `Cactus_BonusDamage` 90-360, `Cactus_PFSpikeDamage` 80-320; `food.txt` con `classic_cactus become classic_cactus_fed`.
- Entregado SOLO en `PROBAR_GRIETA`: exe nuevo y copia `pvz2native.M0.9.8.exe`; 4 archivos de datos nuevos con copia de los anteriores en `DESARROLLO/Backups/mod_hotpackage_pre_m0909_20261226`; `VERSION.txt` M0.9.9 (build m0909); `LEEME.txt` M0.9.9; configs sin cambio (`fps_limit = 144`). Launcher sin cambios (0.3.15-alfa). `JUGAR` NO se toco. Sin publicar: ni commit ni release. El agente no abrio el juego: CONSTRUIDO, espera la prueba del usuario. Los nutrientes MOTOR siguen pendientes: carnivora cabezas, tripitidora el gordo, pinchohierba conos/cubos, trebolador, bipetidora bolas, frustrella meteorito, ajo, pinchorroca devolver golpes.


## Motor M0.9.9 — corrección del nutriente de la seta solar (datos) — 2026-12-26 (continuación)

- Hallazgo: el build anterior ponía `"sunshroom": {"PlantFoodSunCount": 6}` en `tools/build_last_world.py` línea 140. La seta solar produce soles de 25 (`SunProducer25` en el OBB 13.5.2), así que ese valor daba 150 soles con abono. El documento `REGISTROS DE PROJECTO/NUTRIENTES_ORIGENES_2026-12-24.md` fija 450 soles para la seta solar abonada.
- Corrección: `"sunshroom": {"PlantFoodSunCount": 6}` -> `18` (18 × 25 = 450). El girasol (6 × 50 = 300) y la birasol (7 × 50 = 350) ya coincidían con el documento y no se tocaron.
- No se tocó el motor ni el Launcher. Sin nueva versión del motor: sigue M0.9.9 (build m0909). El cambio se aplica en el próximo build del mundo (requiere OBB + pak de PvZ1; no se regeneró el paquete en esta sesión).
- El exe en `build-win64/pvz2native/Release/pvz2native.exe` y en `PROBAR_GRIETA/pvz2native.exe` es el mismo (sha256 `e677f48b204e124e09325205993c119931fd0df53500dc163f17370bf9157d77`), sin cambios.


## Mod Menu: quitar plantas y limpiar mapa — 2026-12-26 (continuación)

- Añadidos en `level_tools.cpp`: `pvz2_level_tools_remove_all_plants()` y `pvz2_level_tools_clear_map()`, más sus flags `g_remove_all_plants`/`g_clear_map` y el búfer `g_kill_buf` (0x60 bytes, asignado con `kNewVa`).
- `remove_all_plants`: recorre las 45 casillas, obtiene la planta de cada una con `kCellPlantsVa` y la retira con `kKillPlantVa` (0x1aefd14), dejando los zombis.
- `clear_map`: primero retira los zombis con `kMowDownVa` (como `kill_all`) y después las plantas con `kKillPlantVa`.
- Declaraciones en `level_tools.h`.
- Botones nuevos en el Mod Menu (sandbox_toolkit.cpp, página GAMEPLAY): "QUITAR TODAS LAS PLANTAS" y "LIMPIAR TODO EL MAPA", junto a "MATAR A TODOS LOS ZOMBIS".
- Compila (rc 0, exe sha256 `c57e0ae51a1e38da2c6c6bf9ab569ff55231ad60482cdbe0d49d3e96d9d0be89`); --video-selftest 8/8, --controls-selftest 24/0. Entregado en PROBAR_GRIETA. NO probado jugando.


## Mod Menu: diagnóstico de kill_all — 2026-12-26

- `kill_all` ahora registra found/bosses/mowed/dead/killed para identificar por qué devuelve 0 en las pruebas anteriores.
- Compila (rc 0, exe sha256 `629db65eb765b555909c9fbe82ddecbfab8c4a15e445120f554ea18900a2ee61`); --video-selftest 8/8, --controls-selftest 24/0. Entregado en PROBAR_GRIETA. NO probado jugando.

## Mod Menu: reparación de remove_all_plants y clear_map — 2026-12-26

- Causa raíz: `remove_all_plants` y `clear_map` usaban el resultado de `kCellPlantsVa` (el contenedor de plantas de la casilla) como si fuera un puntero de planta, en lugar de resolver las plantas reales desde la lista de referencias (+0x70/+0x74) mediante `object_of` (portado de `first_food.cpp`).
- Fix: añadidos `g_ref`, `object_of()` y `plants_in_cell()` en `level_tools.cpp`; reescritas las secciones de eliminación de plantas en `remove_all_plants` y `clear_map` para resolver e iterar todas las plantas reales de cada casilla y matar cada una con `kKillPlantVa`.
- `clear_map` mantiene el orden: primero zombis (mowed), luego plantas.
- Compilación: Release x64, exit 0, sin errores (solo warnings preexistentes). Binario `build-win64/pvz2native/Release/pvz2native.exe` sha `9452544 B` → entregado como `PROBAR_GRIETA/pvz2native.exe` (backup `pvz2native.M0.9.9.orig.exe`).
- NO probado jugando. Pendiente de prueba del usuario.

## first_food: seguimiento del zombi Gargantúa (Hipnoseta) — 2026-12-26

- Hipnoseta: el Gargantúa invocado por nutriente ahora se registra en la estructura Hypno (campo `gargantuar`), capturando el puntero devuelto por `bring_in()`/`bring()` (ahora `bring()` devuelve el puntero).
- Añadido log `hypno gargantuar=<ptr> row=<n>` al invocar el Gargantúa, para que la prueba jugando confirme que la entidad se crea y se retiene.
- Este es un prerrequisito para aplicar daño desde el host (el binario no hace que un zombi del bando planta dañe a otros zombis); el daño real sigue pendiente de verificación jugando.
- Compilación: Release x64, exit 0, sin errores. Binario entregado en PROBAR_GRIETA/pvz2native.exe (9 453 056 B).
- NO probado jugando. Pendiente: confirmar que el Gargantúa aparece y reportar si causa daño.

## first_food: daño del Gargantúa de Hipnoseta — 2026-12-26

- Implementado daño real desde el host: en el tick, para cada Hipnoseta alimentada con Gargantúa vivo, se busca entre los zombis del tablero los que no son bailones/respaldo/gargantúa, están a menos de 250 px y tienen vida; se construye un DamageInfo (amount 25 en +0x10, flags 1 en +0x18) en un buffer guest de 32 bytes y se llama a Zombie::TakeDamage (0x106fb44) con el Gargantúa como atacante.
- Un zombi por tick para repartir el daño. Log `gargantuar=<ptr> damaged=1` al aplicar.
- Añadidos: constantes kBoardZombies/kZombieHitpoints/kZombieMowed/kTakeDamageVa, helper zombies(board), include de screen_watch.h para pvz2_guest_class_name, include de cmath.
- Compilación: Release x64, exit 0. Binario entregado (9 455 104 B).
- NO probado jugando. Pendiente: confirmar que el Gargantúa daña a los zombis y ajustar la cantidad (25/tick) según el resultado.
