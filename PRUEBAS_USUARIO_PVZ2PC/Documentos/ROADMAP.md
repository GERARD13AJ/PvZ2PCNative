# Roadmap

## M0 — Establish a safe, reproducible baseline
- [x] Confirm target directory was empty before first checkout.
- [x] Audit Windows, CPU, GPU, RAM, disks and toolchain.
- [x] Compare PvZ2Native and PvZ-2-RE architecture/build configuration.
- [x] Record reuse and licence decisions.
- [x] Check out source baseline and preserve upstream LICENSE/README.
- [x] Add local x64 MSVC compile script; preserve original script.
- [x] Generate CMake Visual Studio 2022 x64 build.
- [x] Compile Release `pvz2native.exe` for x64.
- [x] Execute the full `compile-msvc.bat` wrapper successfully.
- [x] Verify PE machine type, `z.dll` staging and `--help` startup.
- [x] Add APK/ELF inspector, Android binary/text manifest parsing and OBB filename comparison; pass synthetic tests.
- [x] Add offline mod profile/manifest/dependency/priority manager and safe overlay staging; pass synthetic tests.
- [x] Remove fake-purchase emulation and all purchase/receipt executable patches.
- [x] Change unknown A32/A64 imports to fail closed rather than return fabricated zero.
- [x] Make A64 thread creation failure explicit in logs.
- [x] Run the post-safety executable smoke test and the combined 29-test Python suite.

## M1 — Verify supplied game package
- [ ] User supplies the path to their lawful original APK and matching OBB.
- [x] Implement package name/versionCode parsing and conventional OBB filename comparison in the inspector.
- [ ] Run the inspector on the user's actual APK/OBB and verify their content/version pairing.
- [ ] Identify ABI, hash relevant files, and inspect ELF dependencies/symbols.
- [ ] Confirm matching OBB and resource layout.
- Acceptance: report contains hashes, ELF metadata and a version decision; no proprietary file enters Git.

## M2 — Validate ELF and guest runtime
- [ ] Audit ELF32/ELF64 headers, PT_LOAD mapping, dynamic tables and relocations.
- [ ] Test malformed/truncated ELF inputs and arithmetic/bounds safety.
- [ ] Verify guest memory maps, callbacks, threads, TLS and guest ABI calling conventions.
- [ ] Audit every required imported Android/POSIX symbol for the selected binary.
- [x] Ensure unknown imports fail loudly.
- [ ] Implement and test ARM64 worker-thread creation/join.
- Acceptance: automated tests pass; all required imports are implemented or explicitly blocked.

## M3 — Bring-up a known ARM32 version
- [ ] Start with a version whose symbols/fingerprint are backed by evidence.
- [ ] Verify constructors, JNI_OnLoad and lifecycle order.
- [ ] Validate VFS and OBB/RSB/RSG reads.
- [ ] Reach menu and capture logs.
- Acceptance: reproducible boot on the user's exact files.

## M4 — ARM64 / Reflourished
- [ ] Audit A64 loader/JIT separately from A32.
- [ ] Implement A64 worker-thread and TLS behaviour.
- [ ] Verify Reflourished's extra libraries, dependency order and JNI hooks.
- [ ] Validate version fingerprints and relocations.
- Acceptance: no unsupported address guesses; exact supported release is documented.

## M5 — Render, audio and controls
- [ ] Verify GLES/OpenGL state, shader/API use, textures, viewport and scaling in-game.
- [ ] Verify audio lifecycle and OpenSL ES mapping in-game.
- [ ] Verify pointer/touch mapping, keyboard text, focus, resize and fullscreen in-game.
- Acceptance: video/audio/input tested in a real game session.

## M6 — Offline mod and level tooling
- [x] Mod manifest validation and per-game-version profiles (CLI).
- [x] Dependency resolution, cycle/conflict detection and deterministic load order.
- [x] Priority-based resource collision detection and separate overlay staging.
- [ ] Connect staged overlays to the native VFS without modifying original resources.
- [ ] Safe backup/restore and version-specific patch registry.
- [ ] RTON/JSON/RSB/RSG read/write adapters.
- [ ] Offline custom-level workflow with real-game validation.
- Acceptance: mods are reversible, version-gated and tested against original assets.

## M7 — Quality and distribution
- [ ] Automated runtime tests and reproducible MSVC build.
- [ ] Launcher/configuration UX.
- [ ] Third-party notices and licence audit.
- [ ] Package without proprietary game files.
- Acceptance: every requested capability labelled COMPLETED, PARTIAL or BLOCKED with evidence.

## Explicitly blocked
- Real game boot and playable status: 13.5.2 ROW is imported and mapped, but normal startup safely rejects it because no verified 13.5.2 fingerprint/JNI table exists; constructor/JNI probe also remains incomplete.
- Full ARM64 compatibility: A64 guest threading remains unimplemented.
- Purchase flow: intentionally disabled; no local receipt or validation spoofing.


## M0.5 — Launcher hand-off and profile paths (2026-11-07)
- [x] Add explicit --config <path> support to the native runtime; reject unknown, missing and duplicate arguments.
- [x] Add an explicit [paths] userdata setting and route No_Backup files to that configured directory.
- [x] Keep the engine's save preference directory separate from userdata.
- [x] Compile the native Windows x64 runtime after the changes.
- [x] Verify --help returns 0 and an unknown option returns exit code 2.
- [ ] Verify the generated per-profile paths using a real PvZ2 session and trace every game file read/write.

## M0.6 — Launcher alpha
- [x] Create a .NET 10 WPF launcher project.
- [x] Persist launcher state as JSON outside the repository.
- [x] Create, rename, archive and reactivate arbitrary player profiles.
- [x] Register extracted local ARM32/ARM64 ELF libraries and a user-selected OBB; calculate hashes without copying proprietary files.
- [x] Revalidate both hashes before launching.
- [x] Generate profile/build-specific config and call the native runtime with --config.
- [x] Automatically create and display the user's Mods folder.
- [x] Compile the WPF launcher with zero warnings and zero errors.
- [x] Start the launcher process and verify the Windows main window is responding.
- [ ] Validate profile create/archive/reactivate interactions by UI automation.
- [ ] Verify two distinct profiles remain isolated during actual PvZ2 gameplay.
- [x] Import APK/XAPK/APKM/ZIP packages; inspect manifest, package, versionCode, ELF ABI, OBB name and SHA-256.
- [x] Store game runtime assets once per content key under GameVersions; deduplicate identical .so + OBB payloads.
- [x] Store a preferred build per local player profile; keep profile preferences/userdata paths separate.
- [x] Add hand-checked archive catalogue and a direct HTTPS downloader for the exact 13.5.2 ROW XAPK. It does not open the browser.
- [x] Verify the real 13.5.2 XAPK whole-file SHA-256 against APKPure's published digest; extract APK + matching OBB; inspect package/versionCode/ARM32 ELF; register one shared build in Jugador 1.
- [ ] Exercise the new WPF download button end-to-end. The endpoint and file were verified from Windows, the importer processed the real package, and the WPF build passed, but the UI click-path has not yet been tested.
- [ ] Add individually verified direct URLs, byte counts and published hashes for historic releases. Unverified archive entries remain non-downloadable.
- [x] Implement GNU hash parsing/exports in the ELF32 loader; real 13.5.2 library now resolves 11,767 dynamic symbols despite having no DT_HASH.
- [ ] Derive and independently validate 13.5.2 ARM32 fingerprints and JNI/native symbol table before enabling boot for that build.
- [ ] Verify Android APK signing certificate against a trusted EA certificate and add an antivirus scan step. Published package hash match is not signer verification or a malware guarantee.
- [ ] Implement the in-game local-player selector. Current local profiles are launcher-side save slots, not EA online accounts.
- [ ] Verify per-profile save isolation during actual PvZ2 gameplay.
- [ ] Connect staged mods to the native VFS and implement real mod toggles.



## M0.7 — Carpeta de pruebas del usuario y registro global (2026-11-07)
- [x] Reunir la aplicación compilada y el runtime en PRUEBAS_USUARIO_PVZ2PC.
- [x] Crear Compiladores con accesos a MSVC x64, CMake, Ninja, MSBuild, .NET y Windows SDK instalados.
- [x] Crear scripts para abrir el launcher, verificar la instalación y ejecutar pruebas.
- [x] Publicar el launcher WPF autónomo para Windows x64.
- [x] Copiar el runtime y verificar sus hashes contra la compilación original.
- [x] Crear el registro global segmentado, con rotación por límite de tamaño y sin borrar archivos anteriores.
- [x] Añadir lista de pruebas manuales e informe de estado.
- [x] Definir que 1.0.0 será el primer estado jugable demostrado, no la versión final del proyecto.
- [ ] Revisar manualmente las pestañas y operaciones del launcher.
- [ ] Terminar la inicialización de constructores/JNI de 13.5.2; se han añadido alias Unicode, __vsnprintf_chk y hooks de Nimble, pero la sonda aún no completa la secuencia.
- [ ] Integrar y verificar la tabla de símbolos de la versión 13.5.2.
- [ ] Alcanzar el menú y comprobar una partida completa, audio, controles y persistencia.
- [ ] Conectar el sistema de mods al VFS y probarlo con recursos originales.
- [ ] Preparar carpeta Compartir y artefactos públicos solo cuando el usuario lo solicite en una fase posterior.


## M0.7.1 — Registro central de sesiones del runtime (2026-11-07)
- [x] El logger importa salidas en bloques para mejorar el manejo de logs grandes.
- [x] Conectar el launcher al registro global al iniciar una sesión nativa.
- [x] Importar runtime.log al registro global cuando termina el proceso del runtime.
- [x] Publicar de nuevo el launcher y comprobar que compila.
- [x] Repetir el smoke test completo de la carpeta de pruebas.
- [ ] Validar la importación completa con una sesión real de Plants vs. Zombies 2 cuando el juego pueda iniciarse y cerrarse normalmente.


## M0.8 — 13.5.2 native compatibility investigation (2026-11-07)

- [x] Implement GNU hash parsing sufficiently to resolve 11,767 dynamic symbols from the real 13.5.2 ARM32 library.
- [x] Build the x64 runtime after the Unicode locale import, fortified stdio import, JNI sequencing and Nimble Log hook changes.
- [x] Verify that libNimble JNI_OnLoad returns JNI_VERSION_1_6 when run after that module's own constructors.
- [x] Sync the latest runtime executable and z.dll into PRUEBAS_USUARIO_PVZ2PC and compare source/package SHA-256.
- [x] Re-run the launcher/runtime/Python/integrity checks; latest report: INFORME_PRUEBAS_20261107_215736.md.
- [x] Capture a reproducible normal-startup log for the 13.5.2 unknown-version rejection: PRUEBAS_USUARIO_PVZ2PC/Informes/runtime_start_13_5_2.log.
- [ ] Derive and independently validate 13.5.2 ARM32 fingerprints and the JNI method table for game lifecycle, surface and frame callbacks.
- [ ] Complete all 13.5.2 constructors/JNI initialisation; the diagnostic probe remains incomplete.
- [ ] Reach the real menu and test VFS/OBB/RSB/RSG reads, graphics, audio, input, saves and a complete session.

**Current status:** NOT PLAYABLE. The normal runtime rejects 13.5.2 safely because there is no matching verified entry in kVersions. The diagnostic probe is not gameplay and has not completed all native initialisation.


## M0.8.1 — Continuidad de diagnóstico y estado real 13.5.2 (2026-11-07)
- [x] Leer la guía de continuidad del usuario sin implementarla como código.
- [x] Comprobar que los cinco registros de REGISTROS DE PROJECTO estaban vacíos y rellenarlos.
- [x] Crear un índice de continuidad para futuros chats y corregir tres nombres de archivo.
- [x] Actualizar ESTADO_ACTUAL.md, IMPLEMENTATION_LOG.md y TEST_REPORT.md con el estado real de la última sesión.
- [x] Corregir el hook EA Nimble: Log.getComponent() devuelve ILog; el runtime mantiene un objeto ILog estable.
- [x] Ampliar la instrumentación de constructores y muestreo de hilos solo cuando pc_sample está habilitado.
- [x] Compilar Release x64 con BUILD_EXIT=0 y sincronizar pvz2native.exe/z.dll en la carpeta de pruebas; hashes de origen y copia coinciden.
- [x] Verificar el runtime empaquetado --help con código 0.
- [ ] Instrumentar dispatch_svc y handle_import_call para identificar la última llamada que no devuelve el control después de .init_array[1195].
- [ ] Confirmar .init_array[1196]–[1202] y JNI_OnLoad de libPVZ2.so.
- [ ] Derivar fingerprint y JNI/símbolos de 13.5.2 antes de añadir kVersions.
- [ ] Alcanzar el menú real y validar una partida completa.

**Estado tras M0.8.1:** NO JUGABLE. La sonda es parcial y no inicia el ciclo de juego; el arranque normal sigue rechazando 13.5.2 por fingerprint no reconocido.


## M0.8.2 — Reentrant guest stacks and complete 13.5.2 constructor/JNI preflight (2026-11-08)

This milestone supersedes the incomplete-probe status in M0.8.1. Historical entries remain as they were when recorded.

- [x] Disassemble and inspect the nested callback path around 13.5.2 libPVZ2.so init_array[1196].
- [x] Fix nested guest callback stack aliasing: reserve 128 KiB per nesting level, up to 8 levels, and reject deeper recursion explicitly.
- [x] Tie reusable nested JIT TLS state to its owning GuestRuntime.
- [x] Keep pthread_once synchronized with std::call_once and register CRYPTO_THREAD_run_once.
- [x] Confirm libPVZ2.so init_array[1196]–[1201] return; all 1,202 entries of that library complete.
- [x] Confirm JNI_OnLoad [libPVZ2.so] returns 0x00010004 and records 15 native methods.
- [x] Correct JNI probe teardown ordering; final probe exits with PROBE_EXIT=0.
- [x] Rebuild Release x64 and sync Runtime executable/z.dll by matching SHA-256; --help exits 0.
- [ ] Identify the exact worker routine started as tid=2 at 0x0221a20c and its lifecycle; the log shows repeated wait-loop samples and no explicit thread-finished marker.
- [ ] Derive and independently validate 13.5.2 ARM32 fingerprint and game lifecycle/surface/frame JNI addresses.
- [ ] Allow normal startup only after version data is validated.
- [ ] Reach the real menu and test OBB/RSB/RSG, rendering, controls, audio, saves and a complete gameplay session.

**Current status:** constructor/JNI preflight PASS; normal game startup BLOCKED by missing verified 13.5.2 fingerprint/lifecycle table; gameplay NOT TESTED; overall NO JUGABLE.


## M0.8.3 — Worker tid=2: creator and queue routine partially decoded (2026-11-08)

- [x] Add bounded diagnostic logging to the guest \`pthread_create\` import (caller, routine, argument and first eight words).
- [x] Flush explicit guest-thread completion messages.
- [x] Locate thread creation in constructor 1161; capture the callable/context pair.
- [x] Decode the proxy and map the queue worker's mutex/condition/timed-wait imports through ELF PLT relocations.
- [x] Rebuild Release x64, sync Runtime, verify \`--help\`, and rerun the 29 Python tooling tests.
- [ ] Identify the owner of context \`0x03191740\`, the meaning/setter of its byte at +0x48, and the correct worker shutdown/wakeup path.
- [ ] Produce a clean diagnostic exit with an explicit tid=2 completion record.
- [ ] Derive and independently validate the ROW 13.5.2 fingerprint and JNI lifecycle/surface/frame entrypoints.
- [ ] Enable normal startup, reach the real menu, verify OBB/RSB/RSG loading and complete a real level with input/audio/save persistence.

**Current status:** constructor/JNI stage reached in the new run; worker cleanup INCOMPLETE; normal startup remains BLOCKED by missing verified 13.5.2 version data; gameplay NOT TESTED; overall NO JUGABLE.


## M0.8.4 — pthread detached semantics and clean preflight (2026-11-08)

- [x] Prove constructor 1161 requests detachstate 1 before pthread_create.
- [x] Preserve pthread attr detachstate in GuestRuntime; implement init/set/destroy and host std::thread detach.
- [x] Remove detached workers from the joinable map and prevent stale join return bookkeeping.
- [x] Make the isolated JNI probe exit cleanly without freeing guest state beneath detached workers.
- [x] Rebuild Release x64 and synchronize Runtime; verify --help, 29 Python tests and git diff --check.
- [x] Confirm final constructors, JNI_OnLoad, 15 methods and PROBE_EXIT=0.
- [ ] Identify the queue worker owner and prove its individual stop/exit path during normal game lifecycle.
- [ ] Validate safe handling of detached worker lifetime in normal pvz2_session_end().
- [ ] Derive and independently validate ROW 13.5.2 fingerprint and JNI lifecycle/surface/frame entrypoints.
- [ ] Allow normal startup only after version data is validated.
- [ ] Reach the real menu, verify OBB/RSB/RSG, rendering/input/audio/save and complete a real level.

**Current status:** constructor/JNI preflight PASS; diagnostic process clean-exit PASS; guest worker's own exit and normal-session detached-worker teardown NOT PROVEN; normal boot BLOCKED; gameplay NOT TESTED; overall NO JUGABLE.


## M0.8.5 — Verified 13.5.2 normal startup reaches frame loop (2026-11-08)

- [x] Back up the three modified dependency files before editing.
- [x] Register Bionic `strtoll_l` and `strtoull_l` using the existing 64-bit conversion path; the runtime currently supports only the C locale.
- [x] Implement Bionic/GNU `sincosf` with validated ARM32 softfp arguments and checked guest output pointers.
- [x] Implement fortified `__vsprintf_chk` with destination-size and guest-memory bounds checks.
- [x] Build Release x64 successfully with `compile-msvc.bat`; executable SHA-256 `EF31FE6682F5E5628615C2213A0427B07B8E5FBA136F583C9F3044D2FCA0EAEC`; z.dll SHA-256 unchanged at `4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE`.
- [x] Verify `--help` exit 0, unknown argument exit 2, and the synthetic Python tooling suite 29/29.
- [x] Create an isolated Runtime/M085 copy and dedicated profile/config with `persist_saves=0`; do not use the player's normal save profile.
- [x] Confirm all 1,202 libPVZ2.so init_array entries (0–1201) return in the normal boot run; JNI_OnLoad returns `0x00010004`.
- [x] Confirm `Native_GameAppInitialize`, `Native_applicationWillFinishLaunching`, lifecycle callbacks and the first `Native_onDrawFrame` calls execute.
- [x] Index 9,425 files from 2,666 RSGs in the supplied OBB (25 entries skipped by the indexer).
- [x] Reach a live SDL window titled `PvZ 2: RE - 59 FPS`; more than 1,500 frame callbacks are recorded after startup.
- [x] Capture the actual PvZ window with PrintWindow: the window is active but its client area is black.
- [ ] Fix the first-frame stack imbalance: `Native_onDrawFrame[1]` halted with SP 162 words below the expected return SP; investigate the guest call/return sequence.
- [ ] Resolve the four null-function-pointer call sites reported in this run (LR offsets `0x750bc4`, `0x855734`, `0x217791c`, `0x2334271`) without substituting fake success.
- [ ] Diagnose the black composite: the first sampled final window composite reports 0/9 non-black pixels; screenMatrix had non-finite values.
- [ ] Verify the RSB/RSG asset reads beyond indexing; investigate `size("ASSET:main.pak") -> -1` and the OBB path translation logs.
- [ ] Fix and verify save-file creation: `snapshot2.dat.tmp` open failed and Player profiles SavePackage reported failure.
- [ ] Review the deliberate `mmap` MAP_FAILED/ENOMEM implementation against the memory mappings actually requested by this game version.
- [ ] Test real keyboard/mouse controls, audio lifecycle, a complete playable level, exit-to-menu and persistent save/reopen.

**M0.8.5 result:** normal startup reaches the native frame loop and keeps a window alive, but the window is black. This is a significant boot milestone, not a playable build. Overall status remains **NO JUGABLE**; 1.0.0 acceptance is not met.
## M0.8.6 — rutas de datos y trazas RGBA (2026-11-08)
- [x] Reemplazar No_Backup como raíz completa por userdata_dir en vfs::translate.
- [x] Hacer que c_mkdir comunique errores y valide el directorio.
- [x] Registrar muestras RGBA de FBO y framebuffer de ventana.
- [x] Build Release, CLI, 29 tests Python y git diff-check.
- [x] Confirmar apertura de snapshot2.dat.tmp en perfil aislado.
- [ ] Confirmar serialización/relectura de guardado tras reiniciar.
- [ ] Resolver pantalla negra, screenMatrix no finita, SP de frame 1 y cuatro call sites nulos.
- [ ] Verificar RSB/RSG y ASSET:main.pak size -1.
Resultado: mejora de apertura de save path, pero sin menú ni gameplay. NO JUGABLE.

## M0.8.7 — callback HTTP offline (2026-11-08)
- [x] Derivar HttpTransactionError(J)V desde tabla JNI exacta y R_ARM_RELATIVE del ELF 13.5.2.
- [x] Validar el callback por desensamblado; encola el error en el motor.
- [x] Mapear offset 0x021B0640 solo en ROW 13.5.2.
- [x] Confirmar en M087 dos llamadas al callback.
- [x] Build Release, CLI, 29 tests y hash Runtime/Release coincidente.
- [ ] Demostrar procesamiento de todos los fallos HTTP durante arranque completo.
- [ ] Resolver rasterización, SP y Null Calls.
Resultado: llamada offline del callback ejercitada; sin fake success. NO JUGABLE.

## M0.8.8 — instrumentación framebuffer (2026-11-08)
- [x] Medir backbuffer tras clear host y tras frame invitado.
- [x] Consultar alpha test, logic op, polygon mode, multisampling, coverage, sRGB, depth clamp y clip planes sin cambiarlos.
- [x] Build Release y sincronizar Runtime/M088.
- [x] --help 0; inválido 2; Python 29/29; git diff-check 0.
- [ ] Ejecutar Runtime/M088 cuando no haya otro pvz2native activo.
- [ ] Interpretar lecturas pre/post y localizar estado que descarta rasterización.
- [ ] Mostrar menú original y validar un nivel completo, controles, audio y persistencia.
Bloqueo operativo: otra instancia M086 fue detectada en ejecución; no se cerró por no confirmarse su propiedad.
Estado global: NO JUGABLE.
## M0.8.8 — A/B shader original vs constante (2026-11-08)
- [x] flat_fragment=1 escribe 9/9 píxeles al GL_BACK.
- [x] Shader original en mismo M088 deja 0/9 muestras no negras.
- [x] Estados GL consultados: alpha/logic off, polygon FILL, coverage off, sRGB/depth clamp/clipping off.
- [x] Confirmar clear host y FBO 0 después del primer frame.
- [ ] Resolver shader original separando textura, UV, color varying y premultiplicación.
- [ ] Resolver Null Call frame 1 y SP 162 palabras abajo; frame 1 termina con FBO 1 activo.
Resultado: el destino funciona con shader constante; original sigue negro. NO JUGABLE.

## M0.8.9 — diagnóstico de entradas shader (2026-11-08)
- [x] Añadir fragment_probe: 1 textura cruda, 2 color varying, 3 texture*color sin premultiply, 4 UV gradient.
- [x] Mantener flat_fragment magenta independiente y prioritario.
- [x] Aplicar solo al shader compuesto identificado.
- [x] Build Release y Runtime/M089 sincronizado.
- [x] CLI 0/2, Python 29/29, diff-check 0.
- [ ] Ejecutar config.texture.ini cuando no haya otro pvz2native activo.
- [ ] Interpretar muestras texture/colour/alpha y continuar con el modo que corresponda.
Bloqueo operativo: instancia M086 externa PID 38860 bajo timeout.exe (180 s), no detener.
Estado global NO JUGABLE.
 
### M0.8.9 — datos preliminares de textura y color (2026-11-08)
- [x] Probe 1 raw texture: 6/9 muestras no negras; texture2D devuelve valores visibles en el composite.
- [x] Probe 2 vertex colour: 9/9 muestras blancas; colorVarying no es negro.
- [ ] Probe 3 texture*color sin premultiplicar; bloqueado temporalmente por instancia M086 externa PID45980.
- [ ] Probe 4 UV gradient si el modo 3 no resuelve la causa.
- [ ] Corregir el shader original solo después de confirmar la causa por A/B.
Interpretación provisional: ni la textura completa ni el color varying están enteramente negros. Falta aislar alpha/premultiplicación y expresión original.
 
## M0.8.9/0.8.10 — localizar el bloque local/alfa del shader (2026-11-08)
- [x] Raw texture: 6/9 muestras no negras.
- [x] Vertex colour: 9/9 blanco.
- [x] Texture*colour sin premultiplicar: 6/9 no negras, exactamente igual a raw texture.
- [x] Añadir probe 5 local colour sin alpha multiply.
- [x] Añadir probe 6 local colour con el alpha multiply original.
- [x] Build Release M0810; fix de acceso privado RsbIndex usando size() público.
- [x] CLI 0/2, Python 29/29, diff 0.
- [ ] Ejecutar probe5 y probe6 cuando M086 externo termine.
Interpretación: el producto directo no introduce el negro; la diferencia restante parece residir en la variable local o en la operación color.rgb *= color.a / la escritura de salida. Confirmar con A/B antes de parchear. Estado NO JUGABLE.
- [x] Probe5 local-colour-no-alpha-multiply: 6/9 muestras visibles, iguales a probes 1 y 3.
- [ ] Probe6 local-colour-with-alpha-multiply para confirmar la instrucción restante.
Interpretación actual: variable local color no es la causa. La línea color.rgb *= color.a es la única diferencia aún no medida.
 
### M0.8.10 — resultado del bloque local y siguiente control
- [x] Probe5 local-colour-no-alpha-multiply: 6/9 muestras visibles.
- [x] Probe6 local-colour-with-alpha-multiply: 6/9 visibles pero muy oscuras (RGB 0,2,1; 46,41,42; 26,31,27; máximo sum 144).
- [ ] Comparar shader original (fragment_probe=0) con misma build M0810 y perfil M0810OriginalControl.
- [ ] Si el original vuelve a 0/9, comparar shader original multiline exacto con la versión en una sola línea y revisar el source rewrite/driver compiler.
- [ ] No parchear alpha multiply todavía: no explica por sí sola el negro absoluto.
Bloqueo: M086 externo PID46180 activo, parent timeout PID32472, start 04:40:11. No cerrar.
 
### Control original M0810
- [x] Ejecutar fragment_probe=0 sobre la misma build M0810.
- [x] Resultado original idéntico al modo6: 6/9 píxeles oscuros, máximo sum RGB 144.
- [ ] Aislar si color.a tiene valor bajo o si el compound assignment color.rgb *= color.a se compila mal.
- [ ] Comparar alpha-only y vectorial explícito antes de modificar shader normal.
- [ ] Resolver Null Call frame1/FBO1 y otros tres Null Calls.
Nota: el resultado 0/9 de M088 original no se ha reproducido en M0810.
 
### M0.8.11 — lectura de alpha y multiplicación explícita
- [x] Añadir modo7 para mostrar color.a como escala de grises.
- [x] Añadir modo8 para probar color.rgb * vec3(color.a) sin compound assignment.
- [ ] Confirmar BUILD SUCCESSFUL y hash Release/Runtime.
- [ ] Ejecutar modos 7 y 8 en perfiles aislados y comparar RGBA.
- [ ] Decidir si la oscuridad procede de alpha real, precisión lowp o una diferencia del driver.
No modificar shader normal hasta medir ambos modos.


## M0.8.15–M0.8.16 — causa del primer frame (2026-11-08)

### Completado
- [x] 13.5.2-row-arm32 presente en kVersions y fingerprint verificado por M0816.
- [x] GameAppInitialize, Application lifecycle y Surface callbacks se ejecutan en el runtime normal de prueba.
- [x] Watchpoint de escritura en el bloque global runtime 0x02b9a778–0x02b9a7d8 armado antes de los constructores.
- [x] Identificadas dos escrituras de .init_array[1178] en +0x58 y +0x5C, valor 0xFFFFFFFF.
- [x] Comprobado que el campo candidato +0x1C (runtime 0x02b9a794) sigue en cero en los checkpoints y no recibió una escritura observada por el watchpoint.
- [x] Censo JNI ampliado a 128 líneas; 85 métodos registrados en el informe inicial. Resources_GetUserDataFolder aparece llamado y conectado a su hook.
- [x] Informe y continuidad sincronizados en REGISTROS DE PROJECTO, ESTADO_ACTUAL.md, IMPLEMENTATION_LOG.md, TEST_REPORT.md y README.md.

### P0 — trabajo activo
- [ ] Identificar el tipo real del objeto esperado en ELF-relative 0x02a9a794.
- [ ] Buscar xrefs de lectura/escritura, relocaciones/literal pools y todos los stores relevantes del slot.
- [ ] Localizar ctor/dtor, propietario y ruta de publicación del objeto. AndroidAsyncIOFileDriver es candidato RTTI, no conclusión.
- [ ] Verificar la cobertura completa del watchpoint y distinguir "no se observó" de "nadie escribe".
- [ ] Trazar por caller los métodos Glue/CSDK/Nimble no implementados; no añadir hooks en bloque.
- [ ] Resolver por separado los otros NULL CALL sites 0x750bc4, 0x855734 y 0x217791c.

### P1 — ramas separadas
- [ ] Renderer/screenMatrix/viewport: A/B en la misma build y perfil.
- [ ] Resolver discrepancia ASSET:main.pak sin añadir recursos inventados ni alterar el OBB.
- [ ] Probar escritura/cierre/reapertura de userdata en una sesión real.

### Criterios de salida
- Frame 1 retorna con SP restaurado.
- Se resuelven todos los NULL CALL sites sin falsificar objetos/callbacks.
- Menú real visible con recursos originales.
- Input, audio, resolución/foco y persistencia probados.
- Una partida real se inicia, se juega, se abandona y se reabre con datos compatibles.

Estado global sigue **NO JUGABLE**; no se ha alcanzado el menú ni una partida completa.
Documento de continuidad principal: PROMPT_MAESTRO_CONTINUIDAD_PVZ2PC_2026-11-08.md.

## M0.8.18 - Propiedad del slot 0x02a9a794 (2026-11-08)

- [x] Anadir `tools/elf/xref.py` (solo lectura) con barrido por `.ARM.exidx`, propagacion
      de constantes, busqueda de ramas independiente de alineacion y calculo correcto del
      literal Thumb.
- [x] Demostrar que `[0x02a9a778+0x1c]` es el global independiente `0x02a9a794` (una
      `R_ARM_RELATIVE` por global en el GOT `0x029e160c...0x029e16a4`).
- [x] Localizar el unico publicador: funcion `0x023328bc`, stores `0x02332cb2` (objeto) y
      `0x02332d02` (NULL en la ruta de fallo), seguido de `blx [vptr+8]`.
- [x] Demostrar que `0x023328bc` no tiene ramas, referencias PC-relativas ni relocaciones:
      no es alcanzable desde el binario.
- [x] Corregir `global.app`: `0x02a9a764` es un byte de guarda (`init_array[1176]`), no
      LawnApp; mapeado a 0.
- [x] Eliminar la llamada experimental al constructor `0x021a0828` en `lifecycle.cpp`.
- [x] Recompilar Release x64 y ejecutar A/B en perfil aislado M0818 (4.428 frames normal,
      1.620 flat, 4 NULL CALL, 29/29 tests, `git diff --check` 0).
- [ ] Identificar el llamador previsto de `0x023328bc` o demostrar que es codigo muerto.
- [ ] Analizar en ARM el cuerpo real `0x01c82470` de
      `Native_applicationWillFinishLaunching` y localizar el store real de LawnApp.
- [ ] Resolver los otros tres NULL CALL (`0x750bc4`, `0x855734`, `0x217791c`).
- [ ] Alcanzar el menu real y una partida completa (sigue NO JUGABLE).

## M0.8.19 - Correccion de metodo (2026-11-08)

- [x] Detectado que `stores` devuelve 282 impactos en el bloque del slot, no 2: la cifra de
      M0.8.18 venia de una salida truncada.
- [x] Detectado que `xfref.py` decodifica todas las funciones como Thumb en
      `stores`/`callers`/`scan`/`dwords`: los resultados no prueban alcanzabilidad.
- [x] Determinado que el cuerpo `0x023328bc..0x02332ea8` es Thumb (100 % vs 1 % en ARM) y
      que su store escribe un cero con `beq` constante: es limpieza, no publicacion.
- [x] Determinado que los NULL CALL se deduplican (`static std::set`) y son registros de
      arranque, no sintomas por frame; `lr=0x02434271` es el copy ctor de
      `EA::Nimble::Json::Value::CZString`.
- [ ] Clasificar el modo (Thumb/ARM) por funcion en `xref.py` y reejecutar
      `stores`/`callers`/`scan`.
- [ ] Reidentificar el escritor real de `0x02a9a794` con el escaner corregido.
- [ ] Reconcilir la edicion concurrente de `lifecycle.cpp` (`run_async_io_driver_init`,
      llamada a `0x00746878`) cuando la otra sesion termine.
- [ ] Alcanzar el menu real y una partida completa (sigue NO JUGABLE).
