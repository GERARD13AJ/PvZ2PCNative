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
