# Test report

## Environment checks — 2026-11-07
| Check | Result | Evidence |
|---|---|---|
| Windows architecture | PASS | Windows 11 Pro build 26200, 64-bit |
| CPU | PASS | Intel Core i5-10400F, 6C/12T |
| GPU detection | PASS | NVIDIA GeForce RTX 3050, 4 GB reported |
| RAM detection | PASS | 15.9 GB |
| C: filesystem | PASS | NTFS |
| D: filesystem | WARN | exFAT; not selected for build output |
| Visual Studio 2022 install | PASS | Community 17.14.36616.10 |
| MSVC toolset | PASS | MSVC 19.44.35219 x64 |
| Windows SDK | PASS | 10.0.26100.0 |
| CMake | PASS | VS-bundled CMake 3.31.6 |
| Ninja | PASS | 1.12.1 |
| Git | PASS | Git for Windows detected |
| Boost headers | PASS | Bundled Boost 1.84.0; CMakeCache points to project copy |
| CMake generator | PASS | Visual Studio 17 2022, platform x64 |
| Release host build, initial | PASS | `cmake --build build-win64 --config Release --target pvz2native --parallel 4`, exit code 0 |
| Full MSVC wrapper | PASS | `compile-msvc.bat`, exit code 0; generated executable and copied z.dll |
| Release host build, after safety changes | PASS | Incremental MSBuild rebuild of the same x64 target, exit code 0 |
| Executable architecture | PASS | DUMPBIN reports `8664 machine (x64)` |
| Executable file | PASS | `build-win64\pvz2native\Release\pvz2native.exe`, 7,316,480 bytes at initial build |
| Runtime dependency | PASS | `z.dll` (85,504 bytes) staged beside executable |
| `--help` startup smoke test | PASS | Exit code 0 after `z.dll` staged in executable directory |
| Package inspector + mod manager tests | PASS | 29/29 synthetic Python unit tests pass (17 inspector, 12 mod manager) |
| User game APK/OBB | BLOCKED | Not supplied in the project workspace |
| Real game boot/menu | NOT TESTED | No original game binary/assets supplied |
| Graphics/audio/input/battle | NOT TESTED | Requires a verified original game version and matching data |

## Package inspector test details

Command:
`python -m unittest discover -s tools\tests -p 'test_*.py' -v`

Inspector-only suite: **17 tests passed**. Mod-manager suite: **12 tests passed**. Latest combined run: **29 tests passed in 0.277 seconds**.

- ARM32 ELF shared-library header accepted.
- ARM64 ELF shared-library header accepted.
- Wrong machine type rejected.
- Big-endian ELF rejected.
- Non-ET_DYN ELF rejected.
- Truncated ELF header rejected.
- ARM64 library detected inside a synthetic APK without extraction.
- ABI folder / ELF architecture mismatch rejected.
- OBB report correctly leaves APK/OBB pairing unverified.
- Text AndroidManifest.xml parsing extracts package name and versionCode.
- Synthetic binary Android XML parsing extracts package name and versionCode.
- A conventional OBB filename match is reported without marking the pair verified.
- OBB filename mismatch is detected.
- versionCodeMajor prevents the inspector from guessing a legacy OBB filename.

These are synthetic fixtures, not a test of the user's original PvZ2 files. Re-run after any further code changes.

## Windows portability fixes

- Converted pthread absolute-deadline duration explicitly to the host system_clock duration for MSVC.
- Added Windows LoadLibrary/GetProcAddress/FreeLibrary cursor-library wrappers; Linux continues to use dlopen/dlsym/dlclose.
- Added a Windows-only minimal ELF64 ABI header with compile-time structure-size checks; Linux continues using the system `elf.h`.
- Added `<direct.h>` for the Windows `_mkdir` declaration.
- Added a CMake post-build copy of Zlib's `z.dll` beside the executable and matching staging in `compile-msvc.bat`.

## Runtime integrity changes

- Removed `emulate_iap` configuration, emulated purchase delivery and code that fabricated product catalogues, receipts, signatures or purchase tokens.
- Removed purchase-connectivity and receipt-verdict executable patch offsets. The patch entry point is now deliberately a no-op.
- Purchase hooks explicitly report that no billing provider is available; no purchase is marked paid or validated.
- Unknown A32 and A64 imported symbols now halt guest execution and log the missing symbol. They no longer continue with a fabricated return value of zero.
- A64 guest worker-thread creation/join remain unimplemented. Thread creation logs the limitation and returns failure (the guest pthread shim maps it to EAGAIN).

## Warnings and limitations

- The build still reports warnings including deprecated C runtime names (`strdup`, `freopen`, `fopen`) and integer/printf format conversions in inherited source. They were not globally suppressed.
- CMake reports upstream minimum-version deprecation and developer policy warnings. Build generation and compilation nevertheless succeed.
- The full batch wrapper succeeded before the safety audit. The post-safety incremental build also succeeded. The post-safety executable `--help` smoke test passed, and the latest combined suite of 29 Python tests passed. The subsequent manifest-parser/mod-manager tooling changes do not change native C++ build inputs.
- The source search for APK/OBB was limited to likely project roots. No result is not proof there is no game copy elsewhere.
- A successful compile does not prove gameplay compatibility. No original PvZ2 APK, OBB, ELF, RSB/RSG or other proprietary assets were copied, extracted or committed.


## Mod manager test details

Command:
`python -m unittest tools.tests.test_mod_manager -v`

Twelve synthetic tests verify:
- Dependency activation and topological load order.
- Dependency-cycle rejection.
- Conflict rejection.
- Game-version compatibility checks.
- Source and target path-traversal rejection.
- Optional SHA-256 verification.
- Priority-based override and separate overlay generation.
- No-overwrite protection for existing overlay outputs.
- Protection of the reserved `overlay-manifest.json` metadata file.
- Equal-priority collision rejection.
- Refusal to disable a dependency while dependents remain unless cascade is explicit.
- Detection of manually incomplete profiles with missing dependencies.

The generated overlay metadata records `runtime_mounted=false`. This validates the staging tool only; no real PvZ2 resources were supplied and the native VFS does not yet mount these overlays.


## Launcher and profile-path integration — 2026-11-07

| Test | Result | Evidence / limitation |
|---|---|---|
| Native rebuild after --config and userdata changes | PASS | compile-msvc.bat completed; Windows x64 executable and z.dll generated |
| Native --help | PASS | Exit code 0; help includes --config <path> |
| Native unknown argument | PASS | --unknown-option returns exit code 2 |
| Native missing --config value | PASS | --config without a value returns exit code 2 and prints an explicit error |
| WPF launcher build | PASS | dotnet build ... -c Release; 0 warnings, 0 errors |
| WPF launcher process | PASS | Windows process reported Responding=True, main window title PVZ 2 PC Native Launcher |
| Launcher data bootstrap | PASS | JSON state created with one profile; Launcher, Mods, Profiles and Sessions directories created under LocalAppData |
| Profile create/archive/reactivate through UI | NOT YET TESTED | Handlers implemented; manual/UI automation needed |
| Local ELF parser against an actual user library | NOT TESTED | No actual .so supplied |
| OBB association and Android signing certificate | NOT IMPLEMENTED | UI explicitly marks these facts unverified |
| Per-profile gameplay save isolation | NOT TESTED | Separate save and userdata paths are generated, but actual game I/O must be traced |
| Mods folder detection | PARTIAL | Directory is created and child folders are listed; runtime overlay mounting remains absent |
| Real PvZ2 boot/menu/battle | BLOCKED | No lawful original APK/OBB/native files supplied |

The launcher does not copy proprietary game files. It records their original paths, hashes and file metadata. Before launching, it recomputes both hashes and blocks if either file differs from the registered digest. This does not establish the files' legal provenance or that the OBB matches the native library.

## Version catalogue and package import — 2026-11-07

| Test | Result | Evidence / limitation |
|---|---|---|
| WPF launcher after catalogue/import changes | PASS | .NET SDK 10.0.402; Release build, 0 warnings and 0 errors |
| WPF launcher startup | PASS | Main window title PVZ 2 PC Native Launcher; Responding=True |
| XAPK nested APK + manifest import | PASS | Synthetic fixture; package name/versionCode parsed |
| ELF architecture extraction | PASS | Synthetic ARM32 library extracted and ELF header validated |
| OBB name matching/extraction | PASS | Synthetic matching OBB copied to shared version store |
| Duplicate install deduplication | PASS | Second import reuses same content key; no duplicate version folder remains |
| Standalone APK + external OBB | PASS | Exact expected OBB filename accepted; same payload deduplicates |
| Published package SHA-256 mismatch | PASS | Synthetic wrong expected digest rejected before registering install |
| Automatic download watcher | IMPLEMENTED, NOT END-TO-END TESTED | Watches standard Downloads folder; provider page still requires user to press its own download control |
| Real APKMirror 13.5.2 bundle import | NOT TESTED | No real game package downloaded or supplied |
| Android signing-certificate verification | NOT IMPLEMENTED | Whole-file hash is checked only where a source-published expected hash is pinned |
| Antivirus scan | NOT IMPLEMENTED | No zero-virus guarantee |
| Profile preferred-build mapping | IMPLEMENTED, SYNTHETIC/STATIC CHECKS ONLY | Global content store and profile-specific save paths; real session isolation still unverified |
| In-game profile/account menu | NOT IMPLEMENTED | Current local profiles are selected in the launcher, not inside the game |
| Actual game boot or playable session | BLOCKED | No original game files in the workspace; none of these tests launch PvZ2 |

The 13.5.2 entry pins the published SHA-256 of the exact APKMirror bundle. A different file (for example the separate base APK rather than the complete bundle) will intentionally fail this hash check. APKMirror and Uptodown are third-party archives, not EA's official delivery channel. The app opens provider pages and does not scrape or bypass their download controls.


## Real PvZ 2 13.5.2 package and native probe — 2026-11-07 (supersedes earlier "no original files" status)

| Test | Result | Evidence / limitation |
|---|---|---|
| APKPure direct HTTPS endpoint from Windows PC | PASS | HTTP 302 to data.winudf.com; no browser was opened |
| Complete 13.5.2 ROW XAPK download | PASS | 1,001,915,936 bytes; published whole-package SHA-256 matched |
| Real XAPK archive inspection | PASS | Contains base APK and main.1064.com.ea.game.pvz2_row.obb |
| Real Android manifest/ELF import | PASS | Package com.ea.game.pvz2_row, version 13.5.2, code 1064, ARM32 |
| Real library extraction | PASS | libPVZ2.so, 43,997,528 bytes; SHA-256 recorded |
| Real OBB extraction | PASS | main.1064.com.ea.game.pvz2_row.obb, 935,854,080 bytes; SHA-256 recorded |
| Launcher build registration | PASS | Build stored in Launcher\state.json and preferred by Jugador 1 |
| Direct downloader source compiled | PASS | WPF Release build, 0 warnings and 0 errors; actual UI button click not yet tested |
| Native Windows x64 rebuild | PASS | compile-msvc.bat, generated pvz2native.exe + z.dll |
| SDL/OpenGL startup with real files | PASS, PARTIAL | SDL setup, OpenGL 4.6 and NVIDIA RTX 3050 GPU check all passed |
| ARM32 ELF mapping with real library | PASS, PARTIAL | 42 MB image mapped, 184 imports; loader reports no DT_HASH (GNU hash only) |
| 13.5.2 version identification | BLOCKED | No known fingerprint in kVersions; engine rejects startup safely |
| GNU hash symbol exports | NOT IMPLEMENTED | Loader currently says GNU-hash-only exports are invisible to symbol lookup |
| Menu, levels, graphics in-game, audio, controls, save I/O | NOT TESTED | Execution never passed version detection |
| Overall playable status | NOT PLAYABLE | No menu or playable frame has been reached |

Actual package SHA-256: baf8956da089acd4eb658aff146360c8e2e2e496ca3bcb905c11eff8c5ce56c1. This matches APKPure's published digest for its XAPK; it does not independently certify EA's signing certificate or malware-free status.

The direct downloader implementation is compiled into the launcher, but the WPF button has not been clicked in an end-to-end UI test. The package was downloaded from the endpoint directly from Windows and validated, then imported with the launcher's PackageArchiveImporter and registered in state.json.

The native run demonstrates that the host graphics setup and ELF mapping can reach the real 13.5.2 library. It does not demonstrate a game boot: the version detector rejected the unknown fingerprint. The immediate next native work is robust GNU hash parsing/export lookup, then deriving the correct 13.5.2 ARM32 native entry points and fingerprints before allowing boot.


## Carpeta de pruebas del usuario y log global — 2026-11-07

| Comprobación | Resultado | Evidencia / límite |
|---|---|---|
| Publicación autónoma del launcher | PASS | dotnet publish -c Release -r win-x64 --self-contained true, salida 0 |
| Launcher desde la carpeta de pruebas | PASS | Ventana PVZ 2 PC Native Launcher, Responding=True |
| Acceso Abrir_Launcher.bat | PASS | Batch ejecutado; proceso de ventana localizado y cerrado tras la prueba |
| Runtime empaquetado | PASS | SHA-256 de pvz2native.exe y z.dll coincide con Release del proyecto |
| Runtime --help empaquetado | PASS | Código de salida 0; muestra --config |
| Runtime argumento desconocido | PASS | Código de salida 2; error explícito |
| Suite Python | PASS | 29 tests ejecutados, todos OK |
| Herramientas de compilación | PASS | MSVC x64, Linker, MSBuild, DevCmd, CMake, Ninja, Windows SDK, .NET, Python y Git localizados |
| Archivos reales 13.5.2 | PASS | Tamaño + SHA-256 de biblioteca principal, OBB y dos dependencias coinciden con los valores registrados |
| Registrar_Actividad.bat | PASS | Añade una nota al registro global |
| Rotación del registro | PASS | Con límite temporal de prueba 256 KiB generó un segmento archivado y siguió escribiendo. El valor por defecto es 5 MiB |
| UI: biblioteca, catálogo, perfiles, mods y ajustes | PENDIENTE MANUAL | Launcher abre; interacción de cada pestaña aún debe revisarse por el usuario |
| Juego original 13.5.2 | BLOCKED | Constructor ARM32 detenido en towupper_l; no se alcanzó menú |
| Audio, controles, partida y persistencia | NO PROBADO | Requiere arranque completo del juego |
| Publicación 1.0.0 | NO AUTORIZADA AÚN | Solo cuando se demuestre el primer estado jugable según POLITICA_VERSIONES.md |

El paquete de pruebas no duplica APK/XAPK/OBB propietarios. El launcher sigue usando el almacén local de %LOCALAPPDATA%\PVZ2PCNative\GameVersions. No se ha creado la carpeta Compartir.


## Registro global integrado con las sesiones del runtime — 2026-11-07

| Comprobación | Resultado | Evidencia / límite |
|---|---|---|
| Launcher tras los cambios del registrador | PASS | Recompilado y publicado autónomo por Compilar_Launcher.bat, código 0 |
| Búsqueda del registrador desde la carpeta publicada | Implementado | Recorre los directorios ascendentes buscando tools/project-log.ps1 |
| Evento de inicio de sesión nativa | Implementado | Registra PID, perfil, versión, ejecutable y config |
| Importación de runtime.log al terminar | Código compilado | Cierra el log, importa su contenido y registra el código de salida; falta test con sesión real |
| Importación agrupada | PASS | Prueba con archivo de 1.000 líneas |
| Suite automatizada después del cambio | PASS | 29/29 tests |
| Smoke test después del cambio | PASS | Probar_Todo.bat código 0; launcher responde y runtime CLI pasa |
| Juego original 13.5.2 | BLOCKED | El constructor ARM32 sigue detenido en towupper_l; no se pudo probar una sesión real |


## Estado actualizado de la compatibilidad real 13.5.2 — 2026-11-07

| Comprobación | Resultado | Evidencia / límite |
|---|---|---|
| Compilación incremental del runtime tras cambios de compatibilidad | PASS | MSVC/CMake; `pvz2native.vcxproj` generado, `BUILD_EXIT=0` |
| Runtime sincronizado en PRUEBAS_USUARIO_PVZ2PC\Runtime | PASS | Copia desde Release; SHA-256 de ejecutable y DLL comparado con el origen |
| Runtime empaquetado `--help` | PASS | Código 0 |
| Runtime empaquetado, opción desconocida | PASS | Código 2 y mensaje `unknown argument` |
| Arranque normal con 13.5.2 | BLOCKED | Carga archivos, resuelve GNU hash (11.767 símbolos), inicializa OpenGL y detecta RTX 3050; después `game_symbols_detect` rechaza la versión con código 1 porque no coincide con ninguna entrada de `kVersions` |
| Fingerprints actuales | BLOCKED | La tabla solo incluye 1.6.10, 4.5.2, 9.6.1 y 1.4.2-arm64; no se añadieron offsets o huellas inventadas para 13.5.2 |
| Compatibilidad adicional investigada mediante sonda JNI | PARTIAL | Corregidos alias Unicode `_l`, import `__vsnprintf_chk`, orden de constructores/JNI_OnLoad por módulo y objeto Log local. La compilación pasa |
| Inicialización completa mediante sonda | BLOCKED | La última sonda dejó de avanzar durante la secuencia de constructores de `libPVZ2.so`; no confirmó el retorno de toda la secuencia ni la finalización del JNI principal. El proceso de prueba se detuvo |
| Menú / partida / audio / controles / guardado | NOT TESTED | No se ha alcanzado el menú ni una sesión jugable |
| Estado general | NOT PLAYABLE | El launcher y CLI funcionan; la compatibilidad de juego 13.5.2 no está terminada |

La sonda `PVZ2_JNI_PROBE=1` solo ejecuta constructores y JNI_OnLoad; no inicia el ciclo de vida del juego. Un resultado de sonda no se considera un resultado jugable. La versión 1.0.0 continúa reservada.


## 2026-11-07 — Verificación tras la instrumentación JNI/constructores
| Comprobación | Resultado | Evidencia / límite |
|---|---|---|
| Build Release Windows x64 | PASS | CMake/MSBuild, target pvz2native, BUILD_EXIT=0 |
| Warnings MSVC | WARN | Persisten C4244 de conversiones uint64_t/uint32_t; los C4477 de formatos printf del diagnóstico se corrigieron |
| Copia runtime a carpeta de pruebas | PASS | pvz2native.exe y z.dll copiados desde Release |
| Hash EXE | PASS | 8CA1C901F893FA991C7F02BF0E5A3C56B64FC1C8C15633E26DB98C2215C5E50F; coincide con Release |
| Hash z.dll | PASS | 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE; coincide con Release |
| Runtime empaquetado --help | PASS | Código 0 |
| Runtime empaquetado, argumento desconocido | PASS anterior | Código 2 documentado en informes anteriores; no repetido en esta actualización |
| Launcher WPF | PASS parcial anterior | Ventana responsiva en smoke test; no se reejecutó aquí |
| Suite Python | PASS anterior | 29/29 en informe previo 21:57:47; no reejecutada tras cambios C++ de esta actualización |
| Sonda de constructores | PARTIAL/BLOCKED | init_array[1195] devolvió control; 1196–1202 y JNI_OnLoad principal no confirmados |
| Proceso de sonda | DETENIDO MANUALMENTE | Se paró al no aparecer finalización; no se registró como crash ni como resultado exitoso |
| Arranque normal de 13.5.2 | BLOCKED | Fingerprint ausente en kVersions; rechazo seguro de versión desconocida, código 1 |
| Menú / partida / audio / controles / persistencia | NOT TESTED | Ninguno alcanzado |
| Estado de publicación | NOT 1.0.0 | No se cumplen los criterios de POLITICA_VERSIONES.md |

La sonda se ejecutó con el binario de diagnóstico anterior a los últimos casts de formato. Después se recompiló, se sincronizó el ejecutable definitivo y se verificó --help. No se repitió la sonda tras los cambios de formato, porque estos solo afectan a la impresión de registros.


## 2026-11-08 — Nested-stack fix and final JNI preflight

| Test | Result | Evidence / limitation |
|---|---|---|
| Release Windows x64 build after nested stack and probe-cleanup changes | PASS | compile-msvc.bat; BUILD SUCCESSFUL; exit 0 |
| Runtime --help | PASS | Exit code 0 |
| Runtime EXE copied to user test folder | PASS | Release and Runtime SHA-256 both 09358FE6353D9685B347DAE1F5C661C6CB695FD80C1DB44962462E5E8D89F6A4 |
| Runtime z.dll copied to user test folder | PASS | Release and Runtime SHA-256 both 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE |
| Nested callback guest stack separation | PASS, traced | Parent depth 0 SP 0x032965a0; nested depth 1 SP 0x032765a0 |
| libPVZ2.so constructors 1196–1201 | PASS | All six final constructor entries have return records in jni_probe_final_cleanup.stdout.log |
| JNI_OnLoad main library | PASS | Returned 0x00010004; normal guest-return sentinel; 3 imports and 9 JNI calls |
| JNI native registrations | PASS | 15 methods listed after JNI_OnLoad |
| Probe final process exit | PASS | PROBE_EXIT=0; no pvz2native.exe process remained afterward |
| Worker tid=2 lifecycle | PARTIAL / UNRESOLVED | Starts at 0x0221a20c and repeatedly samples a wait loop; no explicit [thread 2] finished line, exact worker identity unknown |
| Normal 13.5.2 game startup | BLOCKED | No verified fingerprint or lifecycle offsets in kVersions |
| Menu, OBB/RSB/RSG load, rendering, controls, audio and gameplay | NOT TESTED | Probe deliberately stops before version-specific startup |

The probe used PVZ2_JNI_PROBE=1. It executes constructors and JNI_OnLoad, prints registered native methods, then performs diagnostic cleanup. It deliberately does not call GameAppInitialize or start the game's normal lifecycle. This result must not be described as playable status.

The previous 0xC0000409 exit was reproduced in the first run after fixing nested stacks. WER identified BEX64 in ucrtbase.dll; the diagnostic branch was destroying GuestRuntime while a worker still existed. The probe branch now calls the existing audio shutdown and leftover-thread join routines before destroying the runtime. The next run exits with code 0. The worker's exact origin and explicit completion marker remain a separate follow-up.

The Python inspector/mod-manager suite (29 synthetic tests) was not rerun after these native C++ changes. Its prior 29/29 result remains historical evidence only, not a new test result for this build.


## 2026-11-08 — Latest native diagnostics and host tests

| Test | Result | Evidence / interpretation |
|---|---|---|
| Release x64 build | PASS | \`compile-msvc.bat\`, BUILD SUCCESSFUL, exit 0 |
| Runtime EXE / z.dll synchronization | PASS | SHA-256 source and Runtime copies match |
| Packaged Runtime \`--help\` | PASS | Exit 0 |
| \`git diff --check\` | PASS | No whitespace errors |
| Python inspector / mod-manager tests | PASS | \`python -m unittest discover -s tools\\tests -p test_*.py -v\`: 29/29 |
| Constructors 1196–1201 in new probe | PASS | Each final constructor returned |
| Main \`JNI_OnLoad\` in new probe | PASS | Returned 0x00010004; 15 native methods registered |
| tid=2 individual termination / probe cleanup | INCOMPLETE | Worker continues a timed condition wait; cleanup did not return; diagnostic process manually stopped |
| Normal game boot / menu / gameplay | BLOCKED / NOT TESTED | 13.5.2 fingerprint still absent from validated \`kVersions\` |

The new probe log ends with \`PROBE_EXIT=-1\` because the exact host diagnostic process was stopped after it remained active during cleanup. This is not recorded as a crash. It supersedes any broad reading of the earlier clean-close probe: the previous \`PROBE_EXIT=0\` belongs to the earlier run and does not prove this newly instrumented run closes cleanly.

The Python suite is synthetic tooling coverage only. It does not validate the Android binary, game rendering, audio, controls, saves or gameplay. Overall status remains **NO JUGABLE**.


## 2026-11-08 — M0.8.4 detached-worker integration test

| Test | Result | Evidence |
|---|---|---|
| Release x64 build | PASS | BUILD SUCCESSFUL, exit 0 |
| Runtime EXE and z.dll sync | PASS | Source and staged SHA-256 hashes match |
| Runtime --help | PASS | Exit 0 |
| Python tooling suite | PASS | 29/29 |
| git diff --check | PASS | Exit 0 |
| Guest attr detachstate capture | PASS | Constructor 1161 requests state 1 |
| Host std::thread detachment | PASS | Log says detached guest thread tid=2 |
| Constructors 1196–1201 | PASS | All return normally |
| JNI_OnLoad | PASS | 0x00010004; 15 native methods registered |
| Probe process exit | PASS | PROBE_EXIT=0; 38.30 s; no lingering process |
| Guest worker's own exit | NOT PROVEN | No [thread 2] finished; probe uses _Exit because no game lifecycle runs in this mode |
| Normal game boot/menu/gameplay | BLOCKED / NOT TESTED | 13.5.2 fingerprint/lifecycle table remains unverified |

The previous probe hang was caused by ignoring the guest's detached thread attribute. The new implementation respects this POSIX ownership mode. The diagnostic process then exits cleanly without joining the detached worker or freeing memory while it could still be running.

This test is a successful constructors/JNI preflight, not normal game startup. Overall state remains **NO JUGABLE**.


## 2026-11-08 — M0.8.5 normal boot / black-window diagnosis

| Test | Result | Evidence |
|---|---|---|
| MSVC Release x64 build | PASS | `compile-msvc.bat`; BUILD SUCCESSFUL |
| CLI --help / invalid argument | PASS | Exit 0 / exit 2 |
| Python inspector + mod-manager tests | PASS | 29/29 |
| Runtime EXE SHA-256 | PASS | `EF31FE6682F5E5628615C2213A0427B07B8E5FBA136F583C9F3044D2FCA0EAEC` |
| z.dll SHA-256 | PASS | `4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE` |
| New A32 imports | PASS partial | `strtoll_l`, `strtoull_l`, `sincosf`, `__vsprintf_chk` no longer reported missing in this run |
| 13.5.2 normal constructors | PASS | 1,202/1,202 libPVZ2 init_array entries returned |
| Main JNI_OnLoad | PASS | 0x00010004 |
| Native GameApp/lifecycle callbacks | PASS partial | GameAppInitialize, application lifecycle and surface path execute |
| OBB index | PASS partial | 9,425 files, 2,666 RSGs, 25 skipped |
| First frame / render | FAIL | Frame 1 has SP imbalance (162 words); final composite samples 0/9 non-black pixels; screenshot black |
| Native callback pointers | FAIL | Four null-call sites logged |
| Assets and save path | FAIL/PARTIAL | main.pak size -1; snapshot2.dat.tmp open fails; Player profiles SavePackage fails |
| Playable level | NOT TESTED | Menu not visible; controls/audio/persistence not tested |

Runtime test folder: `PRUEBAS_USUARIO_PVZ2PC/Runtime/M085`. Config: `config.m085.ini`; dedicated profile: `M085Preflight`; saves disabled for this diagnostic run. Evidence log: `PRUEBAS_USUARIO_PVZ2PC/Informes/normal_boot_1352_m085.stdout.log`; screenshot: `PRUEBAS_USUARIO_PVZ2PC/Informes/captura_m085_printwindow.png`.

The window title reaching 59 FPS and repeated frame callbacks are not proof of rendering or gameplay. Overall status remains **NO JUGABLE**.
## 2026-11-08 — Validación M0.8.6 / M0.8.7 / M0.8.8

| Build / prueba | Resultado | Evidencia y límite |
|---|---|---|
| M0.8.6 Release x64 | PASS | BUILD SUCCESSFUL |
| M0.8.6 CLI / Python | PASS | --help 0; inválido 2; 29/29 |
| M0.8.6 userdata | PASS parcial | snapshot2.dat.tmp abre OK en perfil aislado; ciclo persistente completo no probado |
| M0.8.6 render | FAIL | Composite 0/9 no negros; screenMatrix Inf/NaN; frame 1 SP 162 palabras abajo |
| M0.8.7 Release x64 | PASS | EXE D300B992F262E86AC49D9DE80B62E31316EEF51C4AE238CE8EA9A0CE2207856A |
| M0.8.7 CLI / Python | PASS | --help 0; inválido 2; 29/29 |
| M0.8.7 HTTP offline | PASS parcial | Dos llamadas al callback nativo HttpTransactionError; no se emula éxito |
| M0.8.7 userdata | PASS parcial | snapshot2.dat.tmp y global_save_data.hash abren OK; persistencia tras reinicio no probada |
| M0.8.7 pantalla | FAIL | Shader magenta compilado, framebuffer final 0/9 no negros |
| M0.8.8 Release x64 | PASS | EXE F8FB3B38742563B95B010690A487EA78CF41FAB2FE426960F2FD748A9E28D235 |
| M0.8.8 CLI / Python / diff | PASS | --help 0; inválido 2; 29/29; diff-check 0 |
| M0.8.8 runtime visual | NOT RUN | Otra instancia M086 activa; se evitó concurrencia |
| Menú, nivel, controles, audio, persistencia | NOT TESTED | No hay build jugable demostrada |

M0.8.8 añade medición antes/después del frame y estados GL adicionales. No es una corrección gráfica probada. Estado global: NO JUGABLE.
## 2026-11-08 — A/B M088 y M0.8.9 fragment_probe

| Test | Resultado | Evidencia y límite |
|---|---|---|
| M088 magenta constante | PASS | 9/9 muestras GL_BACK son 255,0,255,255 |
| M088 shader original | FAIL | 0/9 muestras no negras; RGBA 0,0,0,255 |
| Estado GL consultado | PASS parcial | alpha/logic off; polygon FILL; sample coverage off; sRGB/depth clamp/clipping off |
| Backbuffer tras frame 0 | PASS | FBO 0 y píxel magenta después del frame |
| Frame 1 | FAIL | Null Call LR 0x2334271; SP 162 palabras abajo; FBO 1 queda activo tras el halt |
| M0.8.9 Release x64 | PASS | BUILD SUCCESSFUL |
| EXE Release/Runtime M089 | PASS | SHA D8BBD8EBED7FC5D3BCAADAB5E200D40B0E37701CC1AA74BDB5B0FDEC5AA66AE5 |
| z.dll Release/Runtime | PASS | SHA 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE |
| CLI | PASS | --help 0; argumento inválido 2 |
| Python tooling | PASS | 29/29 |
| git diff --check | PASS | exit 0 |
| M089 runtime fragment_probe | NOT RUN | Otra instancia M086 activa; se evitó concurrencia |

M0.8.9 separa textura cruda, color varying, producto sin premultiplicar y UV gradient. Los resultados aún no están disponibles. Estado global NO JUGABLE.
## 2026-11-08 — Resultados iniciales M0.8.9

| Modo | Resultado | Evidencia y límite |
|---|---|---|
| probe 1 raw texture | PASS parcial | 6/9 muestras RGB no negras; demuestra que texture2D devuelve color en parte del composite |
| probe 2 vertex colour | PASS | 9/9 muestras 255,255,255,255; colorVarying no está negro |
| probe 3 texture*colour sin premultiply | NOT RUN | Otra instancia M086 activa bloqueó el lanzamiento seguro |
| probe 4 UV gradient | NOT RUN | Pendiente; primero probar modo 3 |
| frame 1 | FAIL | Null Call LR0x2334271 y SP 162 palabras abajo; FBO1 activo tras halt |

Los modos 1 y 2 indican que textura y color varying pueden entregar valores visibles. Falta aislar la multiplicación/premultiplicación del alfa.
## 2026-11-08 — Resultado probe 3 y build M0.8.10

| Prueba | Resultado | Evidencia |
|---|---|---|
| M089 probe 1 raw texture | PASS parcial | 6/9 muestras no negras |
| M089 probe 2 vertex-colour | PASS | 9/9 blanco |
| M089 probe 3 texture*colour sin premultiply | PASS parcial | 6/9 muestras no negras; RGBA idéntico a raw texture |
| M089 probe 5 local colour no alpha | NOT RUN | Preparado en M0810 |
| M089 probe 6 local colour con alpha original | NOT RUN | Preparado en M0810 |
| M0.8.10 build Release x64 | PASS | BUILD SUCCESSFUL |
| M0.8.10 EXE Release/Runtime | PASS | SHA 20F5D5A98E165C395E688632B22E9C92E4E2BE1C79A116254C675C35C81B7A40 |
| M0.8.10 z.dll | PASS | SHA 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE |
| CLI / Python / diff | PASS | --help 0; invalid 2; Python 29/29; diff 0 |

El producto texture*colour directo no explica el negro. Siguiente A/B: mismo bloque de variable local sin y con alpha multiplication. Ejecución bloqueada temporalmente por M086 externa PID22736.
### M0.8.10 — probe5
- Variable local color sin alpha multiply: PASS parcial, 6/9 muestras no negras.
- RGBA igual que probe1/probe3. Demuestra que la declaración lowp vec4 color y su asignación a gl_FragColor no causan el negro.
- Probe6 con color.rgb *= color.a: NOT RUN, por otra instancia M086 externa.
### M0.8.10 — A/B de variable local y alpha

| Test | Resultado | Evidencia |
|---|---|---|
| Probe5 local colour sin alpha multiply | PASS parcial | 6/9 no negras, mismo RGBA que raw texture y texture*colour directo |
| Probe6 local colour con alpha multiply | PASS parcial | 6/9 no negras, pero mucho más oscuro; máximos RGB sum 144 |
| Shader original M0.8.8 | FAIL | 0/9 muestras no negras |
| Shader original M0.8.10 control | NOT RUN | M086 externo PID46180 ya estaba activo |
| Juego / menú | NO JUGABLE | No hay gameplay probado |

La multiplicación de alpha oscurece fuertemente en la reproducción, pero no basta para explicar el negro absoluto del shader original. Falta controlar el original sobre el mismo M0810.
### M0.8.10 — control del shader original
- Shader original (fragment_probe=0) en la misma build M0810: 6/9 muestras no negras, exactamente igual al modo6 con variable local y alpha multiply.
- RGBA: 0,2,1; 0,2,1; 0,2,1; 46,41,42; 26,31,27; 50,49,45; tres negras. Máximo sum RGB 144.
- El shader original no se mantiene negro absoluto en M0810; la salida es muy oscura. El 0/9 de M088 no se reproduce. Aún no hay menú visible ni juego real; frame1 y Null Calls siguen fallando.
### M0.8.11 — diagnóstico de alfa
- Modo 7 (color.a como gris, salida alpha constante): añadido al código; build/test pendiente.
- Modo 8 (producto RGB por vec3(color.a) explícito): añadido al código; build/test pendiente.
- No se ha cambiado el shader normal. No hay resultados de ejecución todavía.

## 2026-11-08 — M0.8.13 Resources_GetAssetFileInfo

| Prueba | Resultado | Evidencia |
|---|---|---|
| Release x64 | PASS | BUILD SUCCESSFUL; wrapper oficial; exit 0 |
| EXE Release / Runtime M0813 | PASS | SHA-256 580D31B33885AD5236A4A2D9B99E1DADF2B2137D27A13656981AA05AB24AA8C7 |
| z.dll Release / Runtime | PASS | SHA-256 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE |
| CLI --help | PASS | Exit 0 |
| CLI argumento desconocido | PASS | Exit 2 esperado |
| Resources_GetAssetFileInfo: global_save_data.hash | PASS | Log disk file; size 0x18; libc open OK |
| Resources_GetAssetFileInfo: global_save_data | PASS | Log disk file; size 0x3ad; libc open OK |
| Detección del OBB como archivo de disco | PASS | Log disk file; size 0x37c80000 |
| Native_GameAppInitialize | PASS parcial | Se ejecuta; no demuestra lifecycle completo |
| Frame 1 | FAIL | NULL CALL LR 0x2334271; SP 162 palabras bajo lo esperado |
| Otros NULL CALL | FAIL | LR 0x750bc4, 0x855734 y 0x217791c |
| Render | FAIL | screenMatrix no finita; composite 6/9 muestras no negras, máximo RGB sum 144 |
| MAIN.PAK | NOT FOUND | El índice del OBB no contiene una entrada exacta MAIN.PAK |
| Menú / partida real | NOT TESTED | No alcanzados |

El runtime M0813 se detuvo tras capturar 1.110 llamadas de frame posteriores al primer frame defectuoso. El proceso se detuvo manualmente; no se presenta como crash ni como éxito de gameplay. Ver informe completo INFORME_M0813_20261108.md. Estado global NO JUGABLE.

## 2026-11-08 — M0.8.14 causa raíz del primer frame

| Prueba | Resultado | Evidencia |
|---|---|---|
| Build Release x64 con sonda | PASS | BUILD SUCCESSFUL |
| Runtime M0814Probe aislado | PASS parcial | Arranque, lifecycle y superficie ejecutados; perfil separado, network none, persist_saves 0 |
| Sonda slot candidato 0x02b9a794 | NULL en 8/8 | Antes/después de WillFinishLaunching, lifecycle observer, foreground, Notify, DidBecomeActive y primeros frames |
| Primer frame | FAIL | NULL CALL LR 0x02334271; BLX r2 en 0x0233426e, r2=0 |
| Otros NULL CALL | FAIL | 0x750bc4, 0x855734 y 0x217791c |
| RSB independiente PopStudio 6.1 | PASS parcial | 9.428 ficheros extraídos (~4,77 GB); incluye BNK/WEM/PTX |
| MAIN.PAK | NOT FOUND | No aparece en la extracción independiente; falta determinar si es requisito o ruta obsoleta |
| Menú / partida / input jugable | NOT TESTED | No alcanzados |

La sonda no prueba todavía la identidad exacta del slot 0x2a9a794. La hipótesis principal es un servicio de archivos/recursos no creado o no publicado, posiblemente AndroidAsyncIOFileDriver. No se considera resuelto el motivo de su ausencia. El proceso se detuvo manualmente después de capturar la evidencia. Informe: PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0814_CAUSA_RAIZ_20261108.md.


## 08/11/2026 — M0815/M0816: watchpoint y censo JNI ampliado
- Se instrumentó de forma diagnóstica el rango global cargado 0x02b9a778–0x02b9a7d8 antes de los constructores; no se modifica la memoria del juego.
- M0815 registró dos escrituras de .init_array[1178] en +0x58 y +0x5C, ambas con 0xFFFFFFFF. No se registró escritura en el campo candidato +0x1C (0x02b9a794).
- El constructor es real, pero estas escrituras no inicializan el campo que causa la llamada nula. La clase propietaria y el escritor esperado siguen sin identificar.
- M0816 amplió el censo JNI a 128 entradas; registró 85 métodos durante el arranque. Resources_GetUserDataFolder se invocó una vez y aparece conectado al hook, por lo que la hipótesis concreta de que nunca se registre o nunca se llame pierde fuerza.
- Se observan varias llamadas Glue/CSDK/Nimble sin implementar, aún sin relación causal probada con el bloqueo.
- El primer Native_onDrawFrame vuelve a registrar cuatro sitios de llamada nula. El proceso siguió en el bucle del host hasta aproximadamente el frame 47507, pero eso no prueba renderizado correcto ni jugabilidad.
- No se ha creado un arreglo artificial ni una primera versión jugable. Informe completo: PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0815_M0816_WATCHPOINT_JNI_20261108.md.


## M0815/M0816 — 2026-11-08 — resultados

### M0815
- Build Release x64 PASS. EXE SHA256 A74DBC86A6F4DB6EFBC75AAB0C6BE87F6A3E8533CD58A5E26F9CE73E80CCE4DB; z.dll 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE.
- Watchpoint armed before constructors. Two writes by .init_array[1178]: runtime 0x02b9a7d4 and 0x02b9a7d0, values 0xFFFFFFFF.
- No write to candidate slot 0x02b9a794 observed. First frame still branches to null at LR 0x02434271.
- M0815 process stopped manually after >3,600 diagnostic frames.

### M0816
- Build Release x64 PASS. EXE SHA256 F3BE78C367745530BF5B716B57DF8FDB56341C0C0FF8BA3A682FF346060BDE07; z.dll hash unchanged.
- Runtime identifies 13.5.2-row-arm32 as verified, runs GameAppInitialize and lifecycle/surface, and records JNI_OnLoad libPVZ2.so = 0x00010004 and .init_array[1201] return.
- Full first census: 85 methods. Resources_GetUserDataFolder invoked once and hooked.
- First frame null call and all three other NULL CALL sites remain. Logs continue host frame loop to approximately 47,507; no gameplay proof.
- At final check M0816 process was no longer active; reason not established.
- Synthetic Python tools tests are not gameplay; menu/playable status NOT TESTED. Overall NO JUGABLE.

Full evidence: PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0815_M0816_WATCHPOINT_JNI_20261108.md and Runtime/M0815Watch + Runtime/M0816Census logs.


## Nota de limpieza de proceso M0816 — 2026-11-08

Al cierre documental, el PID principal M0816 (41816) ya no aparece. Windows todavía enumera un PID 40904 llamado pvz2native.exe, cuyo proceso padre registrado es 41816. La consulta devuelve ruta ejecutable y línea de comandos vacías, 0 hilos, 0 handles propios y memoria de 48 KB; tasklist muestra estado Unknown. Stop-Process devuelve Access Denied. No se debe afirmar que el proceso esté ejecutando el juego ni que se haya eliminado. La evidencia es compatible con un objeto de proceso terminado pero aún enumerado por el sistema; no se pudo confirmar el estado kernel definitivo. No seguir intentando terminarlo con operaciones destructivas. Revalidar en una sesión nueva antes de lanzar otro runtime.


## Verificación posterior de procesos — 2026-11-08
La enumeración posterior de Get-Process ya no encuentra ningún pvz2native.exe. Por tanto, el último estado observado no muestra procesos de prueba activos. La comprobación anterior del PID 40904 devolvió Access Denied, pero la entrada desapareció después; no se registró la causa exacta.

## M0.8.18 - A/B tras retirar la escritura experimental del slot (2026-11-08)

Build: `pvz2native.exe` `ab2cc61f0ddf291e6ce4417fbbe3fb84bbde9c9b2ee1de43757701da4aed5204`,
`z.dll` `4d6914f00fdd8ddd3220a3795406e9e5a03c5adaf1789ac650baa8a2c5a5c9ce`.
Perfil aislado `M0818` con `persist_saves=0` y `network=none`. Directorio de prueba:
`PRUEBAS_USUARIO_PVZ2PC/Runtime/M0818` (logs `normal.*` y `flat.*`).

| Prueba | Comando | Resultado |
|---|---|---|
| CLI | `pvz2native.exe --help` | exit 0 |
| normal | `timeout 120 ./pvz2native.exe --config config.normal.ini` | exit 124 (corte), 4.428 frames, 4 NULL CALL, 3 `[stuck]` |
| flat | `timeout 90 ./pvz2native.exe --config config.flat.ini` | exit 124 (corte), 1.620 frames, 4 NULL CALL, 3 `[stuck]` |
| herramientas | `python -m pytest tools/tests -q` | 29 passed |
| estilo | `git diff --check` | exit 0 |

Medidas:
- `libPVZ2.so identified as 13.5.2-row-arm32 (onDrawFrame at 0x2167bbc, verified)`.
- `Native_onDrawFrame[0]` retorna normalmente (706,1 ms, 6.966 imports).
- `Native_onDrawFrame[1]` NO retorna normalmente: `sp=0x15fffd78` frente a `0x16000000`
  esperado (162 palabras), tras el NULL CALL `lr=0x02434271`.
- `Native_onDrawFrame[2]`: 5.395,9 ms, 22.117.215 imports.
- Estado estacionario: `27 imports, 5 jni, ticks_used=5261763` en todos los frames.
- `[0x02b9a794]=0x00000000` y `[0x02b9a798] is NULL` en todos los checkpoints.
- 4 NULL CALL con los mismos `lr`: `0x02434271`, `0x00850bc4`, `0x00955734`, `0x0227791c`.

Conclusion: retirar la escritura experimental no cambia el arranque (1.202 constructores,
JNI_OnLoad, ciclo de vida y bucle de frames intactos) y devuelve el diagnostico a un estado
honesto. Los informes 18-23 (frame 1 bloqueado en `cond_wait`) describen builds que
escribian una vtable en el slot; ese estado no se reproduce. Estado global: NO JUGABLE.

## M0.8.19 - Correccion de interpretacion de las pruebas M0.8.18 (2026-11-08)

Las medidas de ejecucion de M0.8.18 siguen siendo validas para el EXE `ab2cc61f...`
(4.428 frames normal, 1.620 flat, 27 imports / 5 JNI / `ticks_used=5261763` en regimen,
slot `[0x02b9a794]=0`). Lo que se corrige es su interpretacion:

- los 4 NULL CALL no se repiten por frame: `dynarmic_config.cpp:578-579` los deduplica con
  un `static std::set` sobre `(pc<<32)|lr`; cada uno se imprime una sola vez por proceso.
  Son registros de arranque, no un fallo por frame;
- `lr=0x02434271` pertenece a `_ZN2EA6Nimble4Json5Value8CZStringC2ERKS3_`
  (`EA::Nimble::Json::Value::CZString` copy ctor, `0x02434238..0x024342d0`, 152 bytes), no a
  codigo del bucle de frames;
- el "unico escritor del slot" y el "publicador inalcanzable" de M0.8.18 no estan
  demostrados: `stores` devuelve 282 impactos y el escaner decodifica todo como Thumb.
  Detalle en `PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0818_OWNERSHIP_SLOT_20261108.md`.

## M0.8.20 - Verificacion del launcher 0.2.1 (2026-11-08)

| Prueba | Comando | Resultado |
|---|---|---|
| Publicacion | `dotnet publish Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release -r win-x64 --self-contained true -o PRUEBAS_USUARIO_PVZ2PC/Launcher_0.2.1` | exit 0 |
| Version del PE | `(Get-Item ...).VersionInfo.FileVersion` | `0.2.1.0` |
| Tamano | `du -sh PRUEBAS_USUARIO_PVZ2PC/Launcher_0.2.1` | 141 MB |
| Disco | `df -h .` | 14 GB libres (99 % usado) |

Intentos fallidos y su causa:
- `dotnet publish ... -o PRUEBAS_USUARIO_PVZ2PC/Launcher` -> **error MSB3027/MSB3021**: el
  `.dll` estaba bloqueado por `PVZ2 PC Native Launcher` PID 19876. No se cerro el proceso; se
  publico en `Launcher_0.2.1` y el acceso directo elige la carpeta nueva.

**No verificado:** no se abrio la ventana del launcher 0.2.1 para inspeccion visual (habia una
instancia del usuario activa). No se afirma que la UI nueva se vea correctamente: solo que
compila, publica y declara la version 0.2.1.0.

## M0.8.21 - Llamador del publicador hallado con escaner mode-aware
Medido con `tools/elf/scan_auto.py` (modo por funcion, censo 52.710 decodificadas:
44.465 ARM / 8.245 Thumb; regresion `self` = FOUND).

1. **Una rama entra en `0x023328bc`**: `0x0218d828` ARM `blx 0x23328bc`, dentro de la
   funcion `0x0218d63c` (ARM). Se retira la afirmacion "no tiene ninguna referencia" de
   M0.8.18: era el escaner monomodo, no el binario.
2. **75 stores** caen en `0x02a9a740..0x02a9a7e0`. `0x023328bc` escribe `+0x08 +0x1c +0x20
   +0x24 +0x28 +0x2c +0x30 +0x34 +0x38 ...` alternando `0x10` y `0`, y en `0x02332d02`
   escribe `0x02a9a778` (la propia base) en `+0x1c`. Es el patron de un **constructor /
   inicializador de un struct con base `0x02a9a778`**, no el de globals independientes.
3. El llamador prepara `r0 = fp-0x78` y `r1 = sp+0x18`; el publicador no usa esos valores
   para la base, que obtiene de su literal (`0x00767e90 + PC = 0x02a9a778`).
4. Alcanzabilidad del llamador: `0x0218d63c` -> dynsym NONE, 0 ramas entrantes,
   1 apariciones de su direccion como palabra y 0 con bit Thumb.
5. **Consecuencia**: la cadena no esta cerrada. El siguiente paso ya no es "quien publica"
   sino "quien llama a `0x0218d63c`" (o si es un entry point/`init_array`).

Advertencia de metodo: D1 de M0.8.18 ("cada global del bloque es independiente") tampoco
queda demostrado; que el GOT tenga una `R_ARM_RELATIVE` por direccion solo prueba que se
toman direcciones de miembros, no que sean objetos distintos.
