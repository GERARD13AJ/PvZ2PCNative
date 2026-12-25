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

## T-M0.8.26 — Traza de ejecución del inicializador (2026-11-08 23:35)

| # | Prueba | Comando | Resultado |
|---|--------|---------|-----------|
| 1 | Compilación Release x64 | `MSBuild.exe build-win64/PvZ-2-RE.sln -p:Configuration=Release -p:Platform=x64 -m` | PASA — exit 0, 0 errores |
| 2 | Arranque instrumentado 150 s | `timeout 150 ./pvz2native.exe --config config.normal.ini` | PASA (ejecuta y corta por tiempo, exit 124), 25.554 líneas |
| 3 | ¿Ejecuta `0x023328bc`? | `grep gate-candidate normal_m0826.stdout.log` | NO — `+0x20=0` y `+0x44=0` en los 6 puntos de control |
| 4 | ¿Publica el motor el driver? | `grep "driver=\[0x02b9a798\]"` | NO — NULL en todos los puntos |
| 5 | ¿Late el bucle de frames? | histograma de `ticks_used` | NO — 7.245 frames de 5 ticks, 0 imports |
| 6 | Regresión de saltos al vacío | comparación con `normal.stdout.log` | MEJORA — máximo 1.916.915.057 → 7.210 ticks; NULL CALL 4 → 1 |

Estado: el juego sigue **NO JUGABLE** (sin menú, sin partida). La prueba 3 es la que decide:
el inicializador del motor no se ejecuta, así que ninguna escritura manual de slots puede
producir el estado que él construye.

## T-M0.8.27 / T-M0.8.28 — NULL CALL de WillFinishLaunching y puente AndroidNotification

| # | Prueba | Comando | Resultado |
|---|--------|---------|-----------|
| 1 | Compilar volcado de 0x100 | `MSBuild ... Release x64` | PASA — exit 0 |
| 2 | Leer clase completa del JavaMethod | `grep "\[NULL MEM\] r8" normal_m0827.stdout.log` | PASA — `AndroidNotification.<init>()V` y `deleteNotificationChannel(Ljava/lang/String;)V` |
| 3 | Localizar instrucción del salto | desensamblado ARM 0x021a55fc..0x021a5608 | PASA — `ldr r0,[r7]; ldr r1,[r0,#0x34]; mov r0,r7; blx r1` |
| 4 | ¿Es un hueco de JNIEnv? | banner `[dex] JNIEnv ...` | NO — 236 slots, todos con stub |
| 5 | Hook AndroidNotification A/B | `MSBuild` + 45 s run | FALLA como arreglo — NULL CALL idéntico, mismo sp, driver NULL |

Estado: **NO JUGABLE**. Se descarta la hipótesis del hook ausente; el puntero nulo llega en el
objeto de la llamada virtual, no en la resolución del método Java.

## T-M0.8.29 — Alcanzabilidad del constructor 0x021a55d4

| Prueba | Resultado |
|--------|-----------|
| Ramas ARM directas al constructor | 0 |
| Llamadas Thumb BL/BLX | 0 |
| Referencias literales (vtable) | 3, todas en `.data.rel.ro` |

Confirma despacho virtual: el objeto receptor de `blx r1` viene de una vtable construida en
ejecución, no de una llamada directa. Sigue **NO JUGABLE**.

### Addendum T-M0.8.29

Direcciones de los 3 slots de vtable: 0x0299867c, 0x02998760, 0x029989f8 (`.data.rel.ro`).
Cero llamadas directas al constructor en todo `.text`. Datos válidos pese a la codificación
del log crudo.

## T-M0.8.30 / T-M0.8.31 — PVZ2_BKPT y llamador del JavaMethod

| Prueba | Comando | Resultado |
|--------|---------|-----------|
| Compilar instrumento BKPT | `MSBuild ... Release x64` | PASA — exit 0 |
| Parar en el `blx r1` | `PVZ2_BKPT=21a5608` + 60 s | PASA — pc=0x022a5608, palabra previa 0xe12fff31, r1=0 en el punto exacto |
| Parar en la entrada | `PVZ2_BKPT=21a55d4` + 60 s | PASA — r2=0, lr=0x02261a74 |
| ¿Sobrevive el NULL CALL? | grep en ambos logs | 0 en ambos: la parada ocurre antes |

Causa localizada: el llamador de ELF 0x02161a70 pasa NULL como tercer argumento; el
constructor lee `*(NULL)` (callbacks de memoria devuelven 0) y salta a 0. Sigue **NO JUGABLE**.

## T-M0.8.32 — Receptor del despacho en 0x02161a58

```
elf32_loader: [BKPT] ELF 0x02161a58 -> runtime 0x02261a58, was 0xe5902000, now BKPT #0
pvz2: [BKPT] stopped at pc=0x02261a58 r15=0x02261a5c lr=0x022aeea4 sp=0x15fffe68
pvz2: [BKPT] r0=0x00007000 r1=0xdeadbeef r2=0xdeadbeef r3=0x00008130 r4=0x03191270 r5=0x03191260 r6=0x032b2804 r7=0x00007000
pvz2: [BKPT] r8=0x0319126c r9=0x03191264 r10=0x00000000 r11=0x15fffe70 ip=0x02cab2fc
pvz2: [BKPT] [r7]=0x02a9c61c (vptr)
pvz2: [BKPT] [[r7]+0x34]=0x022a328c (call target)
```

Parada reproducible con `PVZ2_BKPT=2161a58`; 0 NULL CALL porque el invitado se detiene antes.

### Resolución T-M0.8.32

`r0=0x7000` (kJniEnvPtrAddr) desreferenciado como objeto C++, `r1=r2=0xdeadbeef` (centinela),
vptr `[0x7000]=0x02a9c61c`, slot `+0x60` elegido y tercer argumento forzado a 0 antes del
`blx r3` que entra en 0x021a55d4. Cadena completa verificada con paradas reales.

## T-M0.8.42 — Línea base sin inyección del host y vigilancia de +0x84 (2026-12-09)
- Build: `cmd /c call "C:\Users\mark1\Desktop\pvz 2 = pc\compile-msvc.bat"` → BUILD SUCCESSFUL (log `D:\PVZ2PC\build_m0842.log`). Incluye las ediciones M0.8.41 y M0.8.42.
- EXE `PRUEBAS_USUARIO_PVZ2PC/Runtime/M0842/pvz2native.exe` SHA-256 `0df212dee1440e9b96591d779fbc9b882e478e3fecea2e11a5f588d2f0e4e38f`; z.dll `4d6914f0…` (igual que M0840).
- Perfiles aislados `D:\PVZ2PC\pruebas\M0842A|B`, `persist_saves=0`, `network=none`, es_ES, 960x540. Cada ejecución se cerró a la fuerza a los 60 s.
- **A** (`PVZ2_HOST_FILE_DRIVER=0`, `config.m0842A.ini`): 3.822 líneas. `WillFinishLaunching` vuelve (SexyAppRun 676 ms), pero ni `0x02b9a798` (AndroidAppDriver) ni `0x02b9a794` se publican; `0x023328bc` sigue sin ejecutarse. `ASSET:main.pak` NOT FOUND (el APK real tampoco lo trae: comprobado en el XAPK). `onSurfaceCreated` abre el OBB (`/C:/…` → OK), crea los hilos 3 y 4 y **no vuelve en 55 s**: 0 frames.
- **B** (inyección activa + `PVZ2_WATCH_FILE_DRIVER=1`, `config.m0842B.ini`): vigilancia en `[0x032b25f4,0x032b25f8)` (objeto+0x84, valor inicial 0). **Ninguna escritura observada en 60 s.** `onSurfaceCreated` vuelve en 9,0 s; 791 frames; reaparecen los mismos 4 NULL CALL de M0840 (lr 0x022a3b5c, 0x00850bc4, 0x00955734, 0x0227791c) → M0840 es reproducible.
- Estático: la única referencia a `0x0218d63c` (el llamador de `0x023328bc`) es el slot +0x0c de la vtable `0x0299b9bc`, cuyo RTTI es `N4Sexy27WwiseInteractiveAudioDriverE` (base `N4Sexy23IInteractiveAudioDriverE`). En ninguno de los dos logs aparece actividad Wwise/AK.
- Estado: **NO JUGABLE**.

## T-M0.8.43 — Wwise, mmap, JNI, hilos, versión y memoria (2026-12-09, noche)
Perfiles aislados `D:\PVZ2PC\pruebas\M0842C`, `M0843`, `M0843i`, `M0843j`; `persist_saves=0`, `network=none`, es_ES, 960x540; `PVZ2_HOST_FILE_DRIVER=0` (sin inyección del host) en todas las pruebas de esta tanda. Cada build: `cmd /c call "C:\Users\mark1\Desktop\pvz 2 = pc\compile-msvc.bat"` → BUILD SUCCESSFUL (logs `D:\PVZ2PC\build_m0842b..m0843g.log`).

| Prueba | Cambio | Resultado |
|---|---|---|
| C/D (`PVZ2_BKPT=218d63c`) | punto de parada en Wwise Init | se alcanza en onSurfaceCreated, lr ELF 0x00c3bbd4 |
| E (BKPT 218d780/790/7e0) | resultados de los pasos de Wwise | MemoryMgr::Init=1; **StreamMgr::Create=NULL** |
| F (BKPT 218d790 + dump) | estado de MemoryMgr | inicializado, hooks presentes; el fallo es la reserva → log `mmap() -- refused` |
| M0843 | mmap anónimo | onSurfaceCreated ya no se cuelga (9,5 s); desaparece el NULL CALL de +0x84; 4.427 frames; SoundEngine::Init sigue fallando |
| BKPT Thumb 2332da5 | qué paso falla | 0x23a28a8→0x23c2e58→0x23c3298 devuelve AK_Fail: `GetStaticObjectField(android/os/Build.MANUFACTURER)` = NULL |
| M0843c | campos estáticos JNI | **Wwise arranca**: `[0x02b9a794]=0x04960080` lo escribe el juego. Nuevos fallos visibles: `out of guest thread stack slots (max 8)` → abort; falta `exp2f` |
| M0843d | 24 hilos reciclables + 15 imports | 150 s, 5.415 frames, **0 NULL CALL, 0 MISSING IMPORT, 0 abort** |
| M0843g (`PVZ2_SNAPSHOT_FRAMES`) | captura PNG interna | **pantalla de título original visible** con aviso "Hay disponible una nueva versión" |
| M0843h | versionCode 1064 / versionName 13.5.2 | aviso desaparece (`Version: 13.5.2`); el juego carga LawnStrings, tablas, perfil, audio OpenSL (2 ch, 32 kHz) y se queda en la pantalla turquesa de carga |
| M0843j | espacio de direcciones 1,5 GB | heap 219/1451 MB (antes 219/275): la memoria no era el bloqueo; sigue la pantalla turquesa |

- EXE final `Runtime/M0843/pvz2native_g.exe`. Las capturas son arte del juego: se guardan fuera de Git, en `D:\PVZ2PC\pruebas\` y en `Runtime/M0843/*.png`.
- Las capturas externas (CopyFromScreen y PrintWindow) salen negras con esta ventana GL. Solo `PVZ2_SNAPSHOT_FRAMES` da una imagen fiable.
- Bloqueo actual: la pantalla de carga espera. El censo JNI en estado estable solo tiene `Config_ConfigKeyExists` y `UI_ProcessEvents` en cada frame. Hay servicios sin hook: Nimble (`Base.setupNimble`, `SynergyEnvironment`, `NimbleMTX`), `Graphics_GetGLViewScaleFactor`→0, `getCpuCoreCount`→0, `SDK_INT`→0, `Context.AUDIO_SERVICE`→NULL.
- Estado: **NO JUGABLE**, pero por primera vez **llega a la pantalla de título original**.
- Repetición `snap_k` (EXE `pvz2native_g.exe`, perfil `M0843k`): el frame 150 muestra la **pantalla de título original "Plants vs. Zombies 2 — Lawn Legends"**, sin avisos (`D:\PVZ2PC\pruebas\M0843_pantalla_titulo_frame150.png`). A partir del frame 300, la pantalla de carga turquesa.

## T-M0.8.44 — Pantalla de carga turquesa (2026-12-10)
Proyecto ya en `D:\PVZ2PC\pvz 2 = pc` (junctions verificados). Build desde D:: `cmd /c call "D:\PVZ2PC\pvz 2 = pc\compile-msvc.bat"` → BUILD SUCCESSFUL (~4 min; logs `D:\PVZ2PC\build_m0844a..d.log`). Todas las pruebas: `PVZ2_HOST_FILE_DRIVER=0`, perfiles `D:\PVZ2PC\pruebas\M0844*`, `persist_saves=0`, `network=none`.

| Prueba | Cambio | Resultado |
|---|---|---|
| M0844a (`trace=1` + `PVZ2_TRACE_STEADY_ONLY=1`) | traza de los frames 300-301 | cada frame: UI_ProcessEvents, ~5 dibujos (6/12/54/444 vértices), avisa al hilo de E/S (cond_signal → inflate). No espera ningún import ni JNI concreto |
| M0844b | escala GL 0,5 y Set real; SDK_INT=34; AUDIO_SERVICE="audio"; ERROR_DOMAIN="NimbleError" | 0 campos UNKNOWN; el juego fija la escala en 1,42373; sigue la pantalla turquesa |
| M0844c/e (clics por PostMessage) | registro de toques activado | los toques llegan al juego (`[input] touch DOWN/UP`); la pantalla no cambia |
| M0844f | `Native_SetCurrentNetworkStatus(0)` cada 60 frames | se llama 223 veces sin error; sigue la pantalla turquesa (frame 3600) |

- El usuario vio y capturó la pantalla de título con la barra de carga, el consejo "Una planta es invulnerable mientras dura el efecto de los Nutrientes" y "©2026 Electronic Arts Inc.", y después el túnel turquesa.
- Nuevo fallo visto: al maximizar la ventana (1920x1009), el juego sigue dibujando a 1365x768 en la esquina inferior izquierda.
- M0844d (una ejecución): la ventana se cerró en el frame 1282 sin error en el log ni en el registro de Windows. Probablemente se cerró a mano; no se ha repetido.
- Estado: **NO JUGABLE**.

## T-M0.8.44b — Consentimiento de Glu desbloqueado: el juego llega al tutorial (2026-12-10)
| Prueba | Cambio | Resultado |
|---|---|---|
| M0844g (`PVZ2_TRACE_SEEKS=1`) | registro de las posiciones leídas del OBB | 177 lecturas, todas en los primeros ~30 s (hasta el frame 329). El túnel NO esperaba datos |
| M0844h/i | `AndroidPlatform.scheduleEvent` → `onTimerEvent` (alineación de jlong corregida) | el temporizador de 10 s se dispara; `Consent: loadConsent-cb ... timedOut:true`; el juego pasa a `requestCMPConsentInfo` y espera de nuevo |
| M0844j | `requestCMPConsentInfo` → `onRequestCMPConsentInfoComplete(false)` (respuesta offline de UMP) | `CMP Region Enabled: 0` → `tryShow ... ageGateApply: true` → `showStarted`; espera `showConsent` (sin hook) |
| M0844k | `showConsent` → `onShowConsentComplete("WebView not available in this port")` + `deleteConsentCallbacks` (rama catch del Java) | `showError` → `showFinished` → **carga del nivel** (flor, pantalla de Egipto) → **tutorial del patio: "Listos..." y "¡Arrastra un Paquete de semillas al patio!"** (frame 5400; captura `D:\PVZ2PC\pruebas\M0844_tutorial_patio_frame5400.png`). 8.600 frames en 200 s |

- Errores pendientes en M0844k:
  - En el frame 533: `ABORT MESSAGE: ... uncaught exception std::out_of_range: map::at: key not found`, y después `MISSING IMPORT openlog`. Ese frame se cortó a la mitad.
  - No se ve el paquete de semillas del tutorial.
- Estado: **NO JUGABLE todavía**, pero por primera vez se llega a un nivel.

## T-M0.8.44c — Excepción `map::at` corregida: tutorial completo en pantalla (2026-12-10)
- Cadena de la excepción, obtenida con `PVZ2_TRACE_UNWIND=1`: lanzador `0x8896cc` (std::out_of_range) ← función `0x1dd1a84`, que lee
  `usageSharing`/`internalTargetedAds` de un mapa que devuelve un proveedor global (`0x02a37388`). La clase que escribe esas claves es
  `GluRevSDKWrapper` (vtable `0x0298b6ac`: slot 10 = SetUsageSharing, slot 11 = SetInternalTargetedAds).
- Dato de origen: `GluAnalytics.getCustomProperties()` (classes2.dex) devuelve SIEMPRE un `HashMap` con las dos claves
  (por defecto `true`). El runtime devolvía `null` (método sin hook y sin colecciones Java).
- M0844m: con un JSON de consentimiento válido (`PVZ2_TEST_CONSENT_RESULT`, solo para la prueba) se produce la misma excepción → el consentimiento NO era la causa.
- M0844n: `read/writeProperties` corregidos (String[] reales) + `readSharedProperty` → datos limpios (`gdpr: apply=false`, `agegate: apply=true`). La excepción sigue.
- **M0844o**: emulación de colecciones Java (`java_util.cpp`) + `getCustomProperties` → `{usageSharing=1, internalTargetedAds=1}` →
  **0 excepciones, 0 MISSING, 0 NULL CALL en 180 s**. En el frame 6000 se ve el tutorial completo: sol 100, el paquete del
  Lanzaguisantes (100) con la flecha azul y "¡Arrastra un Paquete de semillas al patio!" (`D:\PVZ2PC\pruebas\M0844_tutorial_con_semillas_frame6000.png`).
- EXE `Runtime/M0844/javautil/pvz2native.exe`, SHA-256 `6B782BBC4614ADC2543C7D3043EFA194D686FA60294569E4FE3260BC9910D049`.
- Estado: nivel cargado y dibujado. **Falta comprobar que se puede jugar** (arrastrar la planta).

## T-M0.8.44d — Ventana escalable y entrada (2026-12-10)
- M0844q: con la superficie fija, al maximizar (SC_MAXIMIZE) ya no hay `ReinitForSurfaceChange`; la imagen se escala a 1920x1009 con bandas negras (frame 6600).
- M0844r/s: los clics simulados con PostMessage no sirven para probar (SDL usa la posición real del cursor en el UP). Se sustituyen por `PVZ2_TEST_DRAG`.
- M0844t/u: los toques llegan al bucle nativo (`0x2166c94`: buffer de 0x400 → tabla de 8 manejadores `0x299ab48`; toque = `0x21665a8`, registros de 48 bytes, fase en +36, inicio del toque → `0x2171434`). **El paquete del tutorial todavía no se coge** con arrastre ni con toque-toque.
- Pista para seguir: `0x2171434` solo entrega el toque (app vtable+0x198) si `[app+0xE8]!=0` (multitáctil) o `[app+0xE9]==0` (no hay otro toque activo). Hay que leer esos bytes y las coordenadas que devuelve `0x203afd4`.
- Estado: nivel visible, **interacción todavía sin confirmar**. NO JUGABLE.

## T-M0.8.44e — Causa de la vista ampliada/recortada (2026-12-10, noche)
- Pruebas zoomA..G, vp, fbo (perfiles `D:\PVZ2PC\pruebas\M0844zoom*`, `PVZ2_IGNORE_HOST_INPUT=1` para que no entren clics reales):
  - La ampliación NO la causan los toques (sale también sin ningún toque) ni solo el factor GLView (con 1,0 sale igual). Con factor 0 no se dibuja nada.
  - Un segundo `onSurfaceChanged` tampoco lo corrige.
  - Traza de un frame: FBO1 1365x768 → FBO2 (mundo) → FBO1 → `glViewport(0,0,960,540)` → framebuffer 0 → UN solo quad que muestrea la textura de FBO1.
  - **`PVZ2_SNAPSHOT_FBO=1`: FBO1 contiene el frame COMPLETO y correcto** (título con barra y consejo; nivel entero con el texto del tutorial), guardado boca abajo como toda textura GL. El fallo está solo en el tamaño de ese último quad.
- Arreglo empezado (SIN compilar ni probar): `libgles.cpp` ya anota los dibujos a la ventana y la textura que usan (`pvz2_gl_take_present_texture`).
- Falta: en `main.c`, tras el frame, si hubo 1 dibujo a la ventana, copiar esa textura (FBO propio + `glBlitFramebuffer` con giro vertical) escalada a toda la ventana; si no, usar `present_scaled`.
- Otros pendientes vistos por el usuario:
  - basura en pantalla durante el arranque (no se limpia ni se presenta la ventana mientras arranca);
  - arranque lento (el OBB se lee de D:, USB lento);
  - fallo esporádico de dynarmic `assertion failed: args.size() == inst->NumArgs()` (prueba zoomD);
  - el paquete del tutorial no se coge (los toques llegan al juego y se entregan a la app).

## T-M0.8.44f — PRIMERA PLANTA: imagen correcta, arranque limpio y entrada que funciona (2026-12-11)
Build `D:\PVZ2PC\build_m0844w.log` → BUILD SUCCESSFUL. EXE `Runtime/M0844/present/pvz2native.exe`
SHA-256 `08E2C8571EF9BB616249E067CC460AEECE27F1C19F48026572EABEC7E7F8BC3B`.
Perfiles `D:\PVZ2PC\pruebas\M0844present` y `M0844present2`, con `PVZ2_IGNORE_HOST_INPUT=1` y `PVZ2_HOST_FILE_DRIVER=0`.
- Cambio 1 (`main.c` `present_game_texture` + `libgles.cpp` `pvz2_gl_take_present_texture`): el host muestra la textura
  que el último dibujo del juego lleva a la ventana (FBO 1365x768), escalada a la ventana y girada en vertical. Mensaje:
  `[present] showing the game's frame texture 4 (1365x768) scaled to the window`.
- Cambio 2 (`libgles.cpp`): `glTexImage2D/glTexSubImage2D` con `pixels = NULL` del juego → NULL de verdad + textura a ceros.
  Antes, `GuestCall::ptr(0)` apuntaba al inicio de la memoria del emulador y se subía como imagen: **esa era la basura de colores del arranque**.
- Resultado (frames 30/200/1500/4500): logo de EA, título completo con barra de carga y consejo, pantalla de carga completa y nivel entero.
  Captura: `D:\PVZ2PC\pruebas\M0844_arranque_titulo_carga_nivel.png`.
- Arrastre `PVZ2_TEST_DRAG=5000,50,94,440,272,30`: el Lanzaguisantes sigue al dedo (5015) y **se planta** (5100, "¡Bien hecho!...");
  después "¡Toca el sol para recogerlo!" (5600). Captura: `D:\PVZ2PC\pruebas\M0844_PLANTADO_tutorial.png`.
- Por qué antes no se cogía: la vista mal escalada ponía el paquete en un sitio distinto de donde el juego lo comprueba.
- Con la ventana maximizada (1920x1009, el usuario la cambió) se escala bien; quedan bandas laterales finas porque 1920x1009 no es 16:9.
- Estado: **el tutorial es jugable**. Falta probar el resto del juego.

## T-M0.8.45 — Arranque más rápido y ratón real (2026-12-11, tarde)
Builds `D:\PVZ2PC\pvz2_build_m0845a.log` (medición) y `pvz2_build_m0845b.log` (arreglos) → BUILD SUCCESSFUL.
Comprobado espacio antes: C: 6,92 GB, D: 332 GB libres.

### 1. Medición por constructor (`Runtime/M0845/ctortime`, SHA-256 `57189D5A…9884E5`, `verbose=0`, `PVZ2_IGNORE_HOST_INPUT=1`)
- Nuevo registro `[ctor-time]` al final de cada módulo (siempre activo): total y los 12 más lentos.
- libPVZ2.so: 1202 constructores, **31 557,9 ms**. Uno solo, **`[1196]` 0x0251c031, tardaba 17 433,8 ms** con solo 4 429 ticks y 91 imports.
- `[1196]` (Thumb, VA de archivo 0x0241c030) registra los servicios de Nimble (`com.ea.nimble.cpp.networkclientmanager`,
  `networkservice`, `agecomplianceservice`, `/proxy/identity/geoagerequirements`) e inicializa OpenSSL
  (intenta abrir `/Users/varikatla/.../openssl.cnf`, falla, normal). En el log detallado de M0844/present hay **1 194 llamadas
  anidadas** al invitado dentro de ese constructor.
- Causa: `hook_call_guest` reutilizaba un Jit solo en el nivel 0; en el nivel ≥1 creaba **un Jit nuevo por cada llamada**
  (código nuevo + retraducir todo) ≈ 15 ms × 1 194.

### 2. Arreglo y resultado (`Runtime/M0845/raton`, SHA-256 `C0A7A6C3…2083A4`, `verbose=0`, `[log] input=1`, SIN ignorar el ratón)
- Un Jit reutilizable por nivel de anidamiento (`nested_ctxs[8]` por hilo).
- `[1196]`: 17 433,8 ms → **120,4 ms**. Constructores de libPVZ2: 31 557,9 ms → **14 217,2 ms**.
- `JNI_OnLoad [libPVZ2]` a los ~16 s del lanzamiento (antes ~32 s). **Nivel del tutorial visible a los ~91 s** (antes ~138 s).
- Siguiente punto lento medido: `Native_onSurfaceCreated` 9 956,7 ms con **6 213 887 llamadas a imports** y 654 M ticks.

### 3. Ratón real (queja del usuario: "no puedo coger el paquete de semillas en las pruebas")
- Causa principal: las ventanas de prueba se lanzaban con `PVZ2_IGNORE_HOST_INPUT=1`, que **ignora a propósito** el ratón real;
  y "se cogió solo" era el arrastre automático `PVZ2_TEST_DRAG`. No era un fallo del juego.
- En la ventana `raton` (sin ese interruptor) el usuario jugó con su ratón: toque en el paquete (59,81) y toque en el patio
  (360,256) → **planta colocada** ("¡Bien hecho! También puedes plantar tocando…"); después arrastres y recogida de soles
  con la ventana maximizada (coordenadas hasta x=1243): **50 soles, "¡Sigue recogiendo soles!", 60 FPS**.
  Capturas: `D:\PVZ2PC\pruebas\M0845_raton_real_plantado.png`, `M0845_raton_real_soles.png`. Sin `queue full` en el log.
- La ventana `raton` ya llevaba (build m0845b) la cola de entrada que junta los MOVE seguidos (como Android), para que un
  arrastre largo con frames lentos nunca pueda expulsar el DOWN. Por eso esta prueba no distingue si sin ese cambio habría fallado.
- Prevención añadida (compilada en `pvz2_build_m0845c.log`): con `PVZ2_IGNORE_HOST_INPUT` el título de la ventana dice
  `[PRUEBA: ratón desactivado]`.
- Estado: **tutorial jugable con el ratón real**, plantando por toque-toque y por arrastre.

## T-M0.8.45b — Toques que dejaban de acertar al maximizar: arreglo de fondo (2026-12-11, noche)
Problema del usuario: en `M0845/raton` no podía recoger más soles ("¡Sigue recogiendo soles!", 50 soles).
- Registro: a 960x540 todos los toques acertaban (planta por toque-toque, primer sol). Tras maximizar, el juego hizo
  `ReinitForSurfaceChange` a 1920x1009 y desde entonces más de 30 toques sin efecto.
- Prueba objetiva: clic real (`drag_real.ps1`) en (1372,150), justo sobre un sol visible → llega al juego en (1372,150)
  y el sol NO se recoge (`cap_user2/3.png`). Conclusión: tras la reorganización en caliente, lo dibujado y la zona de toque
  del juego dejan de coincidir. Un móvil nunca cambia la superficie con el juego en marcha.
- Arreglo (build `D:\PVZ2PC\pvz2_build_m0845e.log`, EXE `Runtime/M0845/maxi`, SHA-256 `35F2CEA6…5FA9CD`):
  la superficie del juego queda fija también tras el arranque (escalar imagen + traducir toques; `PVZ2_LIVE_RESIZE=1`
  recupera lo antiguo); nueva opción `[video] maximized = 1` (por defecto) para que la ventana nazca maximizada y el juego
  arranque ya al tamaño final; al restaurar, la ventana toma la proporción del juego (sin bordes).
- Resultado (`M0845/maxi`, ventana maximizada 1920x1009, `PVZ2_IMPORT_PROFILE=1`): el juego elige sus gráficos HD
  (`Resize: 2922x1536`, textura de frame 2922x1536), sin bordes; **se planta, se recogen soles y se llega a
  "Tu casa - Día 1" con la OLEADA FINAL** (`cap_4.png`, `D:\PVZ2PC\pruebas\M0845_maxi_oleada_final.png`).
  Ojo: el usuario jugó a la vez que mis arrastres reales (DOWN ajenos en el registro), así que la prueba mezcla los dos.
- Perfil de `Native_onSurfaceCreated` (10 204 ms): `malloc` 1 586 775 llamadas = 1 269 ms (800 ns cada una),
  `free` 677 336 = 365 ms, `pthread_once` 171 ms; `pthread_cond_timedwait` 26 s es de hilos que esperan (no del principal).
  El resto (~7,5 s) es traducción/ejecución ARM (668 M ticks).

## T-M0.8.45c — Cierre, Esc, cursor y rendimiento real (2026-12-11 noche / 12 madrugada)
Build `D:\PVZ2PC\logs_compilacion\pvz2_build_m0845k.log` → BUILD SUCCESSFUL; EXE SHA-256 `767495…7d9f99` (copiado a `D:\PVZ2PC\JUGAR`).
- Caja negra (juego2): `EXECUTE of 0x27030723000`, memoria `committed, protect=0x4` (RW) en una reserva de 1 MiB;
  `[rsp]` en el `.exe` → rutina con `InitOnceBeginInitialize` + salto por puntero a código Xbyak = SpinLock de dynarmic.
- Prueba `M0845/prueba` (copia de la partida): Esc NO cierra (el diálogo de Dave avanza: el juego recibe BACK); X →
  `HandleApplicationDidEnterBackground` + `[exit] ... closing` en 572 ms, sin evento de error de Windows ni volcado.
  `cursor: built-in 48x48 arrow cursor active`. Egipto en reposo: 60 FPS, 3 ms/frame.
- Partida del usuario `M0845/juego3` (cierre limpio con X): juego sostenido **46-50 FPS** = ~21 ms/frame con ~11 M
  instrucciones ARM y ~35 000 imports por frame (≈520 MIPS); tirones de 1,5-7,5 s al cambiar de pantalla (carga).
- Tienda/eventos: "servicio no disponible" = sin red (diseño actual). Jalapeño: las semillas por monedas
  (`alm_seeds_jalapeno_5_coins`) son de subida de nivel; el desbloqueo es `alm_plantunlock.jalapeno.nonconsume` (pago).
  Comportamiento original, no fallo del port.
- Revisión automática multiagente: NO completada (se agotó el cupo de uso; 18 de 19 agentes fallaron). Pendiente de repetir.

## T-M0.8.45d — Asignador rápido, perfil en partida y bloqueo del día 11 (2026-12-12, 00:30-00:55)
Build `D:\PVZ2PC\logs_compilacion\pvz2_build_m0845m.log` → BUILD SUCCESSFUL (perfilador con TSC + listas de bloques pequeños).
- `onSurfaceCreated` (con perfilador): 10 204 ms → **7 881 ms**; `malloc` 800 → **335 ns/llamada** (1 269 → 532 ms).
  En partida, `malloc` 201 ns y `free` 112 ns.
- Partida ligera (Egipto día 11 al empezar, perfil `[import-profile]`): 60 FPS, 4,2 ms/frame, 2,3 M instr ARM y ~4 500
  imports por frame; el hilo de la ventana pasa 0,65 ms/frame dentro de imports (`glDrawArrays` 3,5 µs/llamada,
  `glUseProgram` 1,2 µs, `glBindFramebuffer` 12,7 µs).
- Estado pesado reproducido (pantalla de elegir plantas / entrada a nivel): **10,6 M instr y 33 268 imports por frame, 43 FPS**
  (el usuario vio 11,1 M / 35 264 a 47 FPS).
- **Bloqueo del día 11** (copia de la partida del usuario): tras el diálogo de Penny ("coordenada bloqueada en el tiempo") y
  los objetivos, el tablero se dibuja pero nada avanza (capturas idénticas píxel a píxel, toques y pausa sin efecto); con
  el `.exe` anterior (m0845k) el mismo camino queda en negro tras `LevelStarting` → NO lo causa el asignador nuevo.
  Traza de un frame congelado: 21 dibujos/frame, sin bucles de espera de E/S. Hilos bloqueados iguales que en sesiones
  buenas. Abierto: puede depender de la forma de mis clics automáticos (en las partidas manuales del usuario los niveles
  iban bien). Pendiente de que el usuario pruebe el día 11 a mano.
- El asignador nuevo NO está aún en `D:\PVZ2PC\JUGAR` (falta validarlo en una partida normal completa).

## T-M0.8.45e — `[cpu] accuracy`: safe frente a auto (2026-12-12, 00:57-01:01)
Build `D:\PVZ2PC\logs_compilacion\pvz2_build_m0845n.log` → BUILD SUCCESSFUL. Misma copia de partida (`M0845perf2`), una ventana cada vez.
- safe: constructores 12 599 ms; `onSurfaceCreated` 7 601 ms (654 M instr); estado estable 2,38 ms/frame.
- auto (UnfuseFMA + IgnoreStandardFPCRValue + InaccurateNaN, como yuzu): 12 395 ms; 7 612 ms; 2,35 ms/frame.
- Conclusión: sin ganancia medible (el juego no está limitado por coma flotante; el coste es traducir código nuevo y
  las entradas/salidas del traductor por import). Se deja `safe` por defecto; la opción queda para pruebas.

## T-M0.8.45f — CORRECCIÓN: el "congelado del día 11" era el monitor apagado (2026-12-12, 01:10)
- A partir de ~00:37 Windows apagó la pantalla por inactividad (el usuario se fue a dormir) y dejó de componer: las
  capturas devolvían la última imagen (prueba: dos capturas de pantalla completa idénticas píxel a píxel, con el reloj y
  el overlay de la GPU sin cambiar) y las ventanas nuevas no se pintaban (negro en OpenGL, blanco en el launcher WPF).
- El registro del juego desmiente el congelado: durante el "congelado" del día 11 el trabajo por frame CRECIÓ (2 449 →
  4 894 imports, 1,86 → 2,42 M instr), lo normal cuando entran zombis. El nivel seguía jugándose.
- Por tanto T-M0.8.45d queda corregido: NO hay prueba de un fallo del día 11, y las pantallas negras del A/B no
  significan nada. Las mediciones de CPU del registro (`[perf]`) sí son válidas.
- Lección (apuntada en ERRORES.md): antes de interpretar una captura, comprobar que la pantalla se está componiendo
  (dos capturas seguidas con el reloj de la barra de tareas avanzando).

## T-M0.8.46a — ¿Qué es el 27 % de "ntdll" en la pantalla pesada? (2026-12-12, 01:14-01:38)
Muestreador `PVZ2_SAMPLE_PROFILE=1`, ~1 000 muestras/s del hilo de la ventana, copia de partida `D:\PVZ2PC\pruebas\M0845samp`,
carpeta `PRUEBAS_USUARIO_PVZ2PC\Runtime\M0845\samp`, una ventana cada vez, monitor apagado (los `[perf]` y `[sample]` son válidos).
Pantalla pesada = elegir plantas de Antiguo Egipto día 10 (clics JUGAR 959,919 → Aventura 383,560 → nivel 957,414).
- Por función exportada: `ntdll!ZwQueryInformationThread` 17,7-20,3 %, `ntdll!ZwSetEvent` 5,4-5,8 % (son llamadas al sistema).
- Por llamante: `KERNELBASE!GetExitCodeThread` y `KERNELBASE!SetEvent`.
- Por primer marco nuestro en la pila (resuelto con `pvz2native.map`): `gl_glDrawArrays`, `gl_glUniformMatrix4fv`
  (`sole_mat4_location`), `gl_glTexImage2D`, `gl_glCheckFramebufferStatus`, `probe_framebuffer_contents`.
- Conclusión: son las consultas GL de diagnóstico (glGetIntegerv/glGetError) que hacíamos en cada dibujo: el driver de NVIDIA
  sincroniza su hilo en cada una. En la sesión anterior el mismo estado había medido solo 2,4 % de ntdll: el driver activa o
  desactiva su modo multihilo según su propio criterio, por eso el coste "aparecía y desaparecía".

## T-M0.8.46b — Fastmem (2026-12-12, 01:28-01:33)
Build `pvz2_build_m0846a.log`. Registro: `pvz2: [cpu] fastmem on: guest loads/stores are one host instruction`. Ningún `[CRASH]`.
- Arranque: `onSurfaceCreated` 7 705-7 783 ms (antes 7 601-8 069 ms): sin cambio (el arranque lo domina traducir código).
- Pantalla pesada: el tiempo dentro del código traducido baja de ~14,3 ms/frame (77 % de 18,6 ms) a ~11,3 ms (58 % de 19,5 ms):
  **-21 %**. El total por frame no bajó en esa prueba porque las sincronizaciones de GL (T-M0.8.46a) subieron a la vez.

## T-M0.8.46c — Estado GL propio: 60 FPS en la pantalla pesada (2026-12-12, 01:40-01:43)
Build `pvz2_build_m0846d.log`, fastmem activo. Mismo camino de clics.
| Estado | Antes (m0845o) | Después (m0846d) |
|---|---|---|
| Título | 2,0-2,2 ms/frame | **1,05-1,07 ms/frame** |
| Elegir plantas (10,6 M instr ARM, 33 268 imports/frame) | 51-53 FPS, 18,6-19,5 ms, 510-531 frames de cada 10 s por encima de 16,7 ms, 543-572 MIPS | **60,0 FPS, 14,1-14,2 ms, 6 frames de 600 por encima de 16,7 ms, 745-751 MIPS** |
- Llamadas al sistema que quedan en la pantalla pesada: `GetExitCodeThread` 3,7-3,9 %, `SetEvent` 0,4-0,6 %, desde el propio
  `glDrawArrays`/`glUniformMatrix4fv` del driver y la presentación del frame (una vez por frame): trabajo normal del driver.
  El hilo pasa 12,5-13,3 % durmiendo en el limitador de 60 FPS (margen libre).
- Imagen correcta: las sondas de píxeles siguen leyendo contenido real en el framebuffer del juego y en la ventana (9/9
  píxeles con color, mismos valores en ambos); capturas `snapshot_frame_1350/2550/3780/6480/10890.png` correctas (título,
  presentación del nivel, elegir plantas, "¡A PLANTAR!", partida con girasoles).

## T-M0.8.46d — Estabilidad: 3 h 36 min de partida con fastmem + estado GL propio (2026-12-12, 01:44-05:22)
Build `pvz2_build_m0846e.log`. Antiguo Egipto día 10 con 6 plantas elegidas, 3 girasoles plantados con clics automáticos;
luego el nivel siguió solo hasta perder ("Zombis... comer... cerebro...", pantalla correcta) y se quedó en esa pantalla.
- 1 301 informes `[perf]` seguidos, media **59,89 FPS**, cero `[CRASH]`. Durante el combate: 60 FPS, 2,8-5,3 ms/frame,
  2,0-4,2 M instr y 4 300-6 800 imports por frame.
- Los 5 informes por debajo de 55 FPS son todos cargas: arranque (20,8), título (41,2), entrar al mapa (36,0, frame máximo
  1,3 s), entrar al nivel (22,1, frame máximo **6,0 s**) y empezar el nivel (54,6). Siguiente objetivo: esos tirones de carga
  (traducir código nuevo + cargar recursos).
- Cierre con la X: `[exit] game told it is going to the background (saves) -- closing`, salida limpia.
- El asignador de bloques pequeños (M0.8.45) queda validado también en esta partida larga.

## T-M0.8.46e — Versión final m0846g (con los arreglos de la revisión) (2026-12-12, 05:37-05:44)
Builds `pvz2_build_m0846f.log` (heap circular + strcmp directo) y `pvz2_build_m0846g.log` (+ 5 arreglos). Una ventana cada vez.
- m0846f, entrar al nivel: tirón máximo 5 615 ms (antes 5 968 ms; poca mejora: el tirón es sobre todo traducir código nuevo).
- m0846g: arranque normal (`[cpu] fastmem on`, sin `[CRASH]`, sin errores GL); título 1,03 ms/frame a 60 FPS; elegir plantas
  **60,0 FPS, 13,97 ms/frame** (antes 14,1-14,2); nivel Antiguo Egipto día 10 iniciado, girasol plantado y soles: captura
  `snapshot_frame_6210.png` correcta; cierre con X limpio (`[exit] ... saves`).
- Launcher publicado: `--captura` desde la ruta del acceso directo → exit 0, muestra "Motor M0.8.46" (leído de
  `JUGAR\VERSION.txt`); `state.json` intacto (RuntimePath `D:\PVZ2PC\JUGAR\pvz2native.exe`, perfil "Jugador 1", build 13.5.2,
  ajustes por defecto).

## T-M0.8.46f — ¿Qué hay dentro de los tirones de carga? (2026-12-12, 05:48-05:52)
Build m0846h, `PVZ2_SAMPLE_PROFILE=1`, mismo camino (título → mapa → Egipto día 10 → elegir plantas → empezar). Registro:
`PRUEBAS_USUARIO_PVZ2PC\Runtime\M0845\samp_prev\run.stdout.m0846h_hitch.log`.
| Tirón | Duración | Reparto |
|---|---|---|
| Arranque (frame 1, incluye constructores y onSurfaceCreated) | 22,7 s | pvz2native.exe 76,5 % (traductor dynarmic: RegAlloc...), ntdll 16,3 % (heap del host, `ZwReadFile` 2,9 %), juego traducido 4,4 % |
| Entrar al mapa (frame 207) | 1,4 s | ntdll 56,8 %: **`ZwQueryFullAttributesFile` 47 %** (comprobar si existen archivos: disco D: lento) |
| Frames 1562 / 1751 | 1,3 / 1,8 s | juego traducido 85-88 % |
| **Entrar al nivel (frame 2065)** | **5,6 s** | **juego traducido 63,6 %**, pvz2native.exe 26,2 % (`wcscmp` 3 %, heap, despacho de imports), ntdll 7,3 % |
- Conclusión: el tirón grande NO es traducir código ni leer disco: es el propio juego trabajando (cargar el nivel) a la
  velocidad del código traducido (~750 MIPS). Siguiente paso: perfilar QUÉ funciones del juego son (PC del juego
  acumulado por función de libPVZ2.so), y quitar el coste fijo por import (`pvz2_config()`, `gl_strict_enabled()`,
  `import_profile_on()` en cada llamada). El tirón del mapa apunta a comprobaciones de existencia de archivos en el disco
  lento D: (cachear `stat` de la carpeta de datos).

## T-M0.8.46g — Funciones del juego dentro de los tirones (2026-12-12, 05:58-06:02)
Build m0846i, mismo camino. Registro `samp_prev\run.stdout.m0846i_guestpc.log`. Direcciones = 0x00100000 + offset en libPVZ2.so.
- Entrar al nivel (5,6 s; juego 60,7 %): repartido, sin un único culpable: `0x020ae4ec` 4,4 %, `0x020b2834` 3,7 %, `0x02c60ebc` 3,7 %,
  `0x020c704c` 2,7 %...
- Tirones de 1,3-1,8 s (juego 84 %): siempre `0x020ca79c`, `0x0146ccbc`, `0x020c6c0c/20/3c`, `0x01497570`, `0x0084f64c`.
  Desensamblado (`analisis\disasm_range.py`): es el sistema de reflexión/punteros débiles del motor (registro `0x1fc3e1c`,
  clave desde nombre `0x1fca728`, búsqueda `0x1fc9a7c` → `0x1fc6bf4`, que comprueba tipo, límite y ranura de 32 bytes), con
  cadenas de llamadas a funciones diminutas (`0x1fb33b8`, `0x1fb33cc`, `0x1fb33ec`, `0x1fb3384`, `0x1fb34b4`). Las muestras caen en
  los puntos de RETORNO: el coste es el ir y volver de llamadas, no cálculo.
- Decisión: no reimplementar funciones internas del juego en nativo por ahora (riesgo alto, beneficio solo en cargas; en
  partida ya hay 60 FPS). Queda documentado como camino si hiciera falta.

## T-Launcher-M0846g — Sesiones iniciadas desde el Launcher (2026-12-13)

Registros de `%LOCALAPPDATA%\PVZ2PCNative\Sessions\1f369a097420404e8acc8236f692d755\eb19db6ce6799abad34851f3e55507f96b7d8a1170c2ef611dcae5f407d05b6e\runs`.
Motor M0.8.46g, SHA-256 `2B05ED4388FC3213CC22F526DFD9987B6BD835FEA7F592674E9DB8A3922B4981`, juego 13.5.2 ARM32.

| Sesión | Duración | Código | Evidencia y límite |
|---|---:|---:|---|
| `20261213T091644650Z-a47183e7` | 24 min | 0 | Ejecutó `StartLevel intro1`; registró `touch DOWN/UP`; el cierre fue por evento de background/save. Log de 163.745.695 bytes (~156 MiB). |
| `20261213T094110622Z-e835bf46` | 0,8 min | 0 | Primer intervalo 21,6 FPS, max 3,96 s; el siguiente 52,7 FPS. |
| `20261213T094851273Z-19f5ebcf` | 1,6 min | 0 | Primer intervalo 21,8 FPS, max 3,71 s; siguiente 53,6 FPS; después hubo ventanas de 60 FPS. |
| `20261213T095033182Z-482a566e` | 8,4 min | 0 | Registró eventos táctiles y ventanas de 60,0/59,7 FPS con 0 frames >16,7 ms en esos intervalos. |

Los cuatro intentos terminaron normalmente con código 0; el runtime registra que el juego pidió pasar a background y guardar. Esto demuestra que JUGAR llegó a iniciar el motor y que el runtime recibió eventos táctiles. No demuestra una plantación manual confirmada ni 60 FPS estables durante toda una sesión. Los intervalos iniciales de 21–22 FPS y los frames de varios segundos confirman que falta resolver los tirones de carga.

## 2026-12-13 — Toolkit diagnóstico y compilación aislada

### Compilación

- Motor: `cmake --build build-win64-sandbox-20261213 --config Release --target pvz2native --parallel 8`
  (CMake de Visual Studio 2022 usado por ruta absoluta) — código de salida 0. Se generaron
  `build-win64-sandbox-20261213/pvz2native/Release/pvz2native.exe` y `z.dll`.
- Launcher: `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj --configuration Release --artifacts-path build-launcher-sandbox-20261213`
  — correcto, 0 advertencias y 0 errores.
- `py -3.14 -m unittest discover -s tools/tests -v` — 29 pruebas, todas correctas. Cubren el inspector de paquetes y el
  gestor de overlays, no el dibujo/OpenGL del Toolkit dentro del juego.
- `git diff --check` para los archivos existentes modificados — sin errores de whitespace; Git solo informó de la conversión
  LF→CRLF habitual de este checkout.

### No probado en esta ejecución

- No se inició el motor ni el Launcher. La aparición del panel, el funcionamiento de F8, la captura y la conservación
  interactiva de los perfiles quedan **NOT TESTED**.
- No se probó la plantación manual, estabilidad de partida, Mummy Memory ni World Keys.
- No se abrió ni modificó ningún archivo de guardado de Jugador 1 o Prueba M0.8.46g.


### Búsqueda de rastros históricos (solo lectura)

- No se encontró un paquete 5.2.1 en las ubicaciones locales examinadas.
- Se confirmaron cadenas de World Keys y sus identificadores visuales en el ELF/índice RSB de 13.5.2. Se consideran evidencia
  de recursos y rutas heredadas presentes, no evidencia suficiente de que el comportamiento clásico esté activo.
- Los perfiles originales quedaron sin cambios.


- En la inspección puntual del RSB actual se validó que hay recursos originales World Key, retos `key_gate` y una
  recompensa lineal desde Egypt25. La extracción/decode se hizo solo en
  `%LOCALAPPDATA%\Temp\PVZ2WorldKeyResearch-20261213-01`; el OBB y los guardados originales no se modificaron.


## Continuación 2026-12-13 — verificación acotada

- py -3.14 -m unittest discover -s tools/tests -v: 29 pruebas, OK. Cubren inspección de paquetes y overlays del gestor; no ejercitan el panel F8 ni gameplay.
- Binario de desarrollo del motor: build-win64-sandbox-20261213/pvz2native/Release/pvz2native.exe, 7,601,664 bytes, SHA-256 CA2FA6C273FB9D9875096180ED49F8FF6F96FD93CFE7CC79BB5A637C3F0A6D98.
- z.dll: 85,504 bytes, SHA-256 BAC850D8D94CEB3966A5E759C380C7ABD42A4E83FD8FEF9320A0E84999A77C29.
- Launcher compilado: build-launcher-sandbox-20261213/bin/Pvz2Pc.Launcher/release/PVZ2 PC Native Launcher.dll, 250,880 bytes, SHA-256 83BF3412E7EE57991A17AE40AA2F24B2591FF3B1713F3C8F3D7FC5E33683F8C7.
- git diff --check terminó con código 1 por una línea en blanco al final de pvz2native/src/dependencies/libgles.cpp:1840; el resto de avisos fueron conversiones LF/CRLF del checkout. No se alteró ese archivo en esta fase.
- No se inició Launcher ni motor durante esta continuación. El menú F8, captura, interacción de perfil, plantación y persistencia real siguen NOT TESTED. No se modificaron partidas.
- World Keys clásicas: investigadas, no implementadas ni activadas. Toolkit: panel integrado de diagnóstico/captura compilado; aún no es un cargador de mods ni implementa recursos de gameplay.

## T-SANDBOX-CSV — Exportación de métricas (2026-12-13)

- Comando: `cmake --build C:\Users\mark1\AppData\Local\Temp\PVZ2PC_SandboxToolkit_Build_20261213 --config Release --target pvz2native --parallel 8` (CMake de VS 2022, ruta explícita).
- Resultado: **PASS**, exit 0; `sandbox_toolkit.cpp` compiló y se enlazó. Warnings MSB8029 indican salida bajo Temp; no son errores del cambio.
- `py -3.14 -m unittest discover -s tools/tests -v`: **29 PASS**. Estas pruebas cubren importación de paquetes y mod manager, no la UI C++.
- `git diff --check` en el archivo editado: **PASS**.
- Fuente en D: coincide byte por byte con el candidato C:; el backup coincide con el SHA original.
- Panel F8, escritura CSV por clic/ENTER, ratón, captura PNG y estabilidad dentro de una partida: **NOT TESTED**; no se inició el juego en este ciclo.

## T-SANDBOX-CSV-HARNESS — interacción y exportación aisladas (2026-12-13)

- Se compiló un harness C++ temporal en `C:\PVZ2PC_SandboxToolkit_CsvTest_20261213\sandbox_csv_test.exe`, incluyendo el `sandbox_toolkit.cpp` integrado y usando stubs de tamaño de ventana (1000x600). No inició el juego ni modificó partidas.
- Secuencia comprobada: F8 abre el panel; clic sintético selecciona Diagnóstico; clic sintético activa `EXPORTAR CSV`; ENTER vuelve a exportar.
- Resultado: **PASS**. Se crearon dos CSV distintos mediante modo exclusivo. Ambos contienen, en orden, `16.7000/0`, `33.4000/1`, `50.0000/1`; muestras inválidas 0 y 300001 ms quedaron fuera. Los dos archivos coinciden byte por byte y no se sobrescribieron.
- Límite: no se probó el dibujo OpenGL, ratón físico/HiDPI ni la integración dentro de una partida real. La captura PNG del juego sigue **NOT TESTED**.

## T-DOWNLOADER-PARTIAL — temporales de descarga exclusivos (2026-12-13)

- Launcher Release: `dotnet build "D:\PVZ2PC\pvz 2 = pc\Launcher\Pvz2Pc.Launcher\Pvz2Pc.Launcher.csproj" --configuration Release --artifacts-path C:\Users\mark1\AppData\Local\Temp\PVZ2PC_LauncherBuild_20261213_114a79aaf712449c9c0280cf32dd09fa` — **PASS**, 0 advertencias, 0 errores. DLL: `PVZ2 PC Native Launcher.dll`, 251,392 bytes, SHA-256 `D0C432440DB19F86B5E3240AA57B532DFD451D981CEF792E3F06AA63AD08DD7F`.
- Harness C# temporal: `dotnet run --project C:\Users\mark1\AppData\Local\Temp\PVZ2PC_DownloaderSmoke_20261213_ba59b971b2844370bdd42d82ecf8c85d\DownloaderSmoke.csproj --configuration Release` — **PASS**. Dos invocaciones obtuvieron temporales exclusivos distintos; un `.partial` previo conservó su contenido.
- `py -3.14 -m unittest discover -s tools/tests -v`, ejecutado desde la raiz del proyecto — **29/29 PASS**. Una primera invocacion desde `D:\PVZ2PC` no encontro el paquete `tools`; al repetir desde la raiz correcta, la suite paso.
- Fuente: `Launcher/Pvz2Pc.Launcher/DirectPackageDownloader.cs`, SHA-256 `04C5B8D9EE9E575BF8FAF428C4C16286ED16DABEAF3A3E6146C3C73BB931E70D`. Backup previo verificado: SHA-256 `409BA3FB1942A27D12ACBF6FA1EE3C1359D3217E65A7FDE8157ACE6686359D8E`.
- No se hizo una descarga de red ni se inicio el Launcher o el juego. La prueba cubre la creacion exclusiva y la preservacion de temporales, no el proveedor remoto ni una importacion completa.

## T-SANDBOX-FPS-BUDGET — medicion del presupuesto de 60 FPS (2026-12-13)

- CMake Release: `cmake --build C:\Users\mark1\AppData\Local\Temp\PVZ2PC_SandboxToolkit_Build_20261213 --config Release --target pvz2native --parallel 8` — **PASS**, exit 0. Persisten warnings MSB8029 por compilar bajo Temp.
- Harness nativo C++: compilado con CMake en `C:\Users\mark1\AppData\Local\Temp\PVZ2PC_SandboxCsvHarnessV2_20261213_b00a4001646f43628fdb1bd5feb767b5\build\Release\sandbox_csv_test.exe`. Simulo F8, seleccion de Diagnostico por clic, exportacion por clic y ENTER; no inicia el juego.
- **PASS** al repetir la comprobacion con filas esperadas corregidas: CSV mantiene `over_33_3_ms` y agrega `over_16_7_ms`; 16.7000 -> `0,0`, 33.4000 -> `1,1`, 50.0000 -> `1,1`. Dos exportaciones distintas tienen el mismo contenido y no se sobrescriben. El primer aserto del harness tenia mal esperado el valor de 33.4 ms en la columna antigua; el codigo no requirio cambios por ese fallo.
- Fuente integrada: `sandbox_toolkit.cpp`, SHA-256 `24257141F92895552EE389A42BE4356645BD6006D33076446E83376CE830D4AC`; backup previo verificado `CEB98FC451525100E4FC254B5D25FD844B737E8297B8693274FA35E6E1269334`.
- Ejecutable de desarrollo: 7,607,296 bytes, SHA-256 `B2652D7E248D9D98F571E4CBFF609806BCD20D7E7225D300B25D842F98D0B3B2`. No se copio al build de D: ni se inicio.
- No probados: OpenGL dibujado, HiDPI/raton fisico ni FPS dentro del juego. El contador son intervalos entre comienzos de frame e incluye presentacion/esperas; no atribuye la causa del coste.

## T-MUMMY-MEMORY-LOCAL — comprobacion de recursos 13.5.2 (2026-12-13)

- Consulta de solo lectura al indice RSB 13.5.2: 9,425 nombres indexados en el analisis previo; cero nombres con `mummy`, `memory` o `brainbuster`. Si aparecen recursos Camel Zombie, incluido el cartel/board flip; no confirma reglas ni niveles Mummy Memory.
- `tools/diagnostics` contiene lectores de nombres/indice RSB, pero no se identifico un decoder RTON reutilizable. Los JSON de niveles actuales examinados antes no acreditan el contenido historico.
- La referencia historica indica Egypt 7/16/23 en la edicion internacional, China 6/12, emparejar simbolos volteando los carteles de Camel Zombies y retirada en 6.7.1. Fuentes: [Mummy Memory](https://plantsvszombies.wiki.gg/wiki/Mummy_Memory), [historial](https://plantsvszombies.wiki.gg/wiki/Plants_vs._Zombies_2/Update_history).
- **BLOCKED** para la recuperacion autentica: falta el nivel/script historico verificable. No se invento un juego sustituto ni se altero el OBB.

## T-LAUNCHER-MOD-INVENTORY — lectura de manifiestos Mods (2026-12-13)

- Launcher Release: `dotnet build "D:\PVZ2PC\pvz 2 = pc\Launcher\Pvz2Pc.Launcher\Pvz2Pc.Launcher.csproj" --configuration Release --artifacts-path C:\Users\mark1\AppData\Local\Temp\PVZ2PC_LauncherModInventoryFinal_20261213_e8c0813e44a642758de625a0b7ac2dd3` — **PASS**, 0 advertencias, 0 errores. DLL 261,632 bytes; SHA-256 `CDD612884714C1A6937607BB49B0A19EB381ADA9F85D9D1E7DD2AEF6C40C5AAC`.
- Harness: `dotnet run --project C:\Users\mark1\AppData\Local\Temp\PVZ2PC_ModInventorySmoke_20261213_51804bfbc7b84826bbdb2c010633a7e5\ModInventorySmoke.csproj --configuration Release` — **PASS**. Distingue manifiesto parseable, ausente, JSON roto e ID distinto de carpeta; acepta hash opcional null y verifica que el archivo fuente no se modifica.
- Archivos: `ModManifestInventory.cs` SHA-256 `F17413B0B26027F546FC0B911A733BEF3B840A69CD226BAEEB7713BAE684A97A`; `MainWindow.xaml.cs` SHA-256 `01BF75D8A6A7FA69618EE4BCF8CAB215F869228F696C6E0D3A50E2D9F9E0A503`; `MainWindow.xaml` SHA-256 `4207B4A5238D8D852823FB3C752D707B9B2E5483A5F337C8A6727612B0239847`.
- Backups verificados: `MainWindow.xaml.cs` SHA-256 `F195B5BFC8DB63C265BF6E0338657A68C39575D72E685AFA18DADD3253B79B1E`; `MainWindow.xaml` SHA-256 `534316265E98EA5D0A1329979842298EAD7115F3ED4D794FB9645EC21E8FA009`.
- **NOT TESTED**: apertura e interacción de la ventana WPF. El resultado solo parsea campos básicos; no valida rutas/hash de recursos, disponibilidad de dependencias, compatibilidad del build ni montaje. No se inició juego ni se cambiaron perfiles/partidas.

## T-STORE-POLICY — limites oficiales y viabilidad tecnica (2026-12-13)

- EA permite mods para la mayoría de los juegos PvZ bajo su política, pero prohíbe el lucro/fees y funciones de transacción monetaria, así como saltarse puertas de monetización o desbloquear moneda/contenido premium en el juego oficial; la política también restringe distribución/promo y dice que no aplica a versiones chinas. Fuente oficial: [PvZ Mod Policy](https://help.ea.com/en/articles/plants-vs-zombies/mod-policy/).
- Revisión local: `purchase_driver.cpp` devuelve `CanMakePayments=false`, rechaza pagos y no tiene catálogo. El Launcher no tiene una tienda de artículos propios y el runtime todavía no monta mods. **No se implementó tienda** en esta fase.
- El camino RSB es comprobable: `Resources_GetAssetFileInfo` consulta primero una ruta traducida del host y después el índice RSB; `Resources_GetAssetFileSize` consulta el RSB únicamente. El futuro overlay deberá interceptar ambos de forma coherente, usar rutas acotadas al perfil y demostrar que el OBB original permanece intacto. Este ciclo solo revisó el código; no cambió el motor.


## 2026-12-13 - Native resource overlay lookup

| Area | Result | Evidence |
|---|---|---|
| Release build | PASS | CMake Release pvz2native, clean build, exit 0; new overlay object linked. Existing MSB8029/MSVC warnings remain. |
| Overlay resolver | PASS | Temporary C++ harness: 11 cases; valid asset and both slash styles, real size, missing file, traversal/absolute path, No_Backup, manifest, main.rsb, OBB, reserved device name, and disabled root. |
| Symlink containment | PASS | Directory symlink to a file outside the overlay root was rejected. |
| Runtime config | PASS | Omitted key stays empty; relative and absolute paths resolve as expected. |
| Python tooling regression | PASS | py -3.14 -m unittest discover tools/tests -v: 29/29. |
| Actual game asset override / gameplay | NOT TESTED | Game was not started; Launcher does not yet stage or enable profile overlays. |

Build output: C:/Users/mark1/AppData/Local/Temp/PVZ2PC_SandboxToolkit_Build_20261213/pvz2native/Release/pvz2native.exe (7,620,608 bytes, SHA-256 0BACF389463E1C384A07D9A20749E0A6D2009995C740ED5C310C675A55F9A553). The preceding temporary executable was preserved at the C: temp backup with SHA-256 B2652D7E248D9D98F571E4CBFF609806BCD20D7E7225D300B25D842F98D0B3B2.

Build diagnostic: initial incremental attempt -> LNK2019 unresolved resource_overlay::resolve; clean-first Release rebuild -> PASS and new object linked. The initial attempt did not overwrite the saved prior EXE.

## 2026-12-13 — Importación y activación de resource overlays

| Área | Resultado | Evidencia |
|---|---|---|
| Build Launcher | PASS | x64 Release desde copia C: aislada; exit 0, 0 advertencias, 0 errores. |
| Manifiesto/hash | PASS | Harness temporal verifica SHA-256 de todos los archivos declarados y rechaza hashes alterados. |
| Copia aislada | PASS | Solo se copian entradas listadas; archivos adicionales del staging no pasan a la instalación del perfil. |
| Rutas | PASS | Se rechazan traversal y destinos protegidos como `main.rsb`/`.obb`; validación de versión exacta por `VersionName`. |
| Perfiles | PASS | IDs separados por perfil y GameBuild; round-trip de JSON. Importar deja el overlay apagado hasta activar el interruptor. |
| Suite Python existente | PASS | `py -3.14 -m unittest discover tools/tests -v`: 29/29. |
| Launcher abierto/interfaz | NOT TESTED | No se inició el Launcher para evitar leer/escribir el estado real del usuario en esta validación aislada. |
| Reemplazo visible dentro del juego | NOT TESTED | No se inició el motor ni se afirmó compatibilidad visual/de juego. |
| Datos originales | PASS | Hashes del EXE M0.8.46g y del OBB cotejados con los esperados; no fueron modificados. |

Artefacto: `C:/Users/mark1/AppData/Local/Temp/PVZ2PC_LauncherOverlayActivation_20261213/out-isolated/PVZ2 PC Native Launcher.exe`, 162,816 bytes, SHA-256 `B2C380ED42F7D3D9A50C17BFDE0AAD138B31ADD532BB062D0E72234CE9E63DDD`. No es un paquete distribuible ni se copió al Launcher instalado.
## 2026-12-13 — Sandbox Toolkit FPS history

| Área | Resultado | Evidencia |
|---|---|---|
| Release build | PASS | CMake Release x64, objetivo `pvz2native`; exit 0. |
| Buffer de medición | BUILD PASS / RUNTIME NOT TESTED | La ventana se amplió a 3.600 muestras y se muestra el conteo/capacidad. La compilación enlazó el nuevo objeto. |
| CSV histórico | NOT TESTED EN JUEGO | Conserva orden circular cronológico; requiere una sesión para validar captura y contenido real. |
| Efecto en FPS | NOT CLAIMED | El cambio amplía diagnóstico; no altera el bucle del juego ni se midió rendimiento. |

Artefacto: `C:/Users/mark1/AppData/Local/Temp/PVZ2PC_SandboxToolkit_Build_20261213/pvz2native/Release/pvz2native.exe`, 7,620,608 bytes, SHA-256 `CB6ACBEFE940DB549FC575CEC2C3E7AD1525104576673985D65729AD49801BC2`. El build previo se preservó en el directorio `PVZ2PC_SandboxToolkit_Preserved_20261213_0BACF389`.
Exact command record:
- Launcher: `dotnet build C:\Users\mark1\AppData\Local\Temp\PVZ2PC_LauncherOverlayActivation_20261213\source\Pvz2Pc.Launcher.csproj --configuration Release --output C:\Users\mark1\AppData\Local\Temp\PVZ2PC_LauncherOverlayActivation_20261213\out-isolated --verbosity minimal`.
- Overlay harness: `dotnet run --project C:\Users\mark1\AppData\Local\Temp\PVZ2PC_LauncherOverlayActivation_20261213\overlay-tests\OverlayTests.csproj --configuration Release`.
- Regression: `py -3.14 -m unittest discover tools/tests -v` (project root).
- Native build: Visual Studio CMake `cmake.exe --build C:\Users\mark1\AppData\Local\Temp\PVZ2PC_SandboxToolkit_Build_20261213 --config Release --target pvz2native --parallel 2`.
## Revisión de capacidad del runtime — 2026-12-13

| Área | Resultado | Evidencia |
|---|---|---|
| Capacidad overlay explícita | PASS | `EngineRuntime.SupportsResourceOverlay` false por defecto para registros heredados; harness lo comprueba. |
| M0.8.46g con overlay | BLOQUEADO | Este binario histórico no contiene el resolver; el Launcher impide que se active o que se envíe su clave. |
| Runtime de desarrollo registrado | NOT AVAILABLE | No se modificó `state.json` ni se registró un runtime de desarrollo. |
| Launcher build final | PASS | Release desde copia C: aislada: exit 0, 0 warnings, 0 errors. DLL 291,840 bytes; SHA-256 `8B824995F8D8395BECC07485A561B2A62E199E8AC9DF43BBFDCEDC08BAD19138`. |
| Overlay visual / gameplay | NOT TESTED | No existe runtime registrado con la capacidad; el juego no se inició. |

La integración no declara overlays jugables. Próximo paso técnico: registrar un motor experimental por hash y dependencias con capacidad explícita; después, prueba de recurso inocuo en perfil desechable y cotejo del OBB.
## 2026-12-13 — Fallo de F8 del Sandbox Toolkit

### Causa y corrección

1. La captura del Launcher identifica el motor elegido como M0.8.46g. El ejecutable histórico disponible `D:\PVZ2PC\JUGAR\pvz2native.exe` fue comprobado de nuevo: 7,534,080 bytes, SHA-256 `2B05ED4388FC3213CC22F526DFD9987B6BD835FEA7F592674E9DB8A3922B4981`. Esa imagen no incluye el Toolkit; la sesión del Launcher analizada antes tampoco escribía `[mods] sandbox_toolkit=1`.
2. En la build que sí contenía el Toolkit, el primer frame de overlay se dibujaba mientras el juego dejaba activo GLSL program 11. El renderer del Toolkit usaba OpenGL fijo y heredaba ese estado. Se agregó una consulta diagnóstica y se cambió el renderer para desvincular el shader durante el dibujo y restaurarlo al terminar.
3. Se añadieron trazas SDL para foco de ventana, F8 recibido, `repeat`, IDs de ventana, resultado del handler, primera presentación y cierres por X/Escape.

### Verificación

- Compilación Release CMake `pvz2native`: exit 0. Se conservan warnings MSB8029 por la build aislada bajo Temp.
- Build de prueba: `C:\Users\mark1\AppData\Local\Temp\PVZ2PC_F8_Test_20261213_RenderFix\engine\pvz2native.exe`, 7,621,632 bytes, SHA-256 `CC792A9E8043E4914303FD814294A804E69C047EA193846F99AA7B1DF0D512AD`; `z.dll` SHA-256 `58802A37AB6864A68EB089DE61DC13C0B6B76C18966DA59BCB6F490846E9E345`.
- Config aislada `config.ini`: `[mods] sandbox_toolkit=1`, `persist_saves=0`, nuevas carpetas `Profile\save`, `Profile\userdata` y `Profile\sandbox`. El OBB y ELF se leyeron desde la copia de recuperación sin editarlos; sus SHA-256 verificados siguieron siendo libPVZ2 `D76027827C303063A7A704C3BDFD97A2C9169DC2E4AD003EF43861B6F6A280AF`, libc++ `AF383654DAF4CF0829615460419A180F84EDD9D8BF51AA0F81ED0DB811BF8491`, Nimble `25E971A1D9CC283284B24ED35EF4CC2151592E92E1399A0EE1A679E125F08586` y OBB `7EF2889B9A56BC208405304DB2AAF238EE532F858A7BCBE73F98AD8966AA589B`.
- Registro de ejecución `Logs\runtime-20261213T213045747Z-58f52551.log`: `init enabled=1`; ventana y foco confirmados; `StartLevel intro1`; `SDL F8 keydown repeat=0 ... keyboard_focus=1`; `overlay opened`; `handler handled=1`; primera presentación con `guest_program=11`; `overlay closed by mouse`; segunda apertura y `overlay closed by Escape`.
- Captura interna del frame con el panel visible: `Profile\sandbox\sandbox_capture_20261213_223221_94900_3637.png`, SHA-256 `5A5384A93C09669CBB3D7C47710202677936D0798F2202E8B7F25476B7460EF7`.
- `py -3.14 -m unittest discover tools/tests -v`: 33/33 PASS; cuatro pruebas nuevas cubren wiring de F8, los dos pumps SDL y el desenganche/restauración del programa GL.
- El juego se cerró normalmente por la ventana de prueba. El log termina con `game told it is going to the background (saves) -- closing`; el script de esta prueba no guardó el código de salida en los metadatos.

### Protección y alcance

- Backups SHA verificados en `_task_backups/F8RenderBeforeFix-20261213/` y en la copia previa a añadir las trazas (consultar la carpeta F8 correspondiente bajo `_task_backups/`).
- No se sobrescribió M0.8.46g; su hash sigue coincidiendo con el esperado. No se modificaron Launcher/state.json, perfiles o partidas originales ni el OBB.
- **F8 está verificado en la build aislada de desarrollo.** La build histórica que selecciona el Launcher no puede abrir una función que no contiene. No se afirma que el botón JUGAR de la instalación actual esté integrado con el binario de prueba.

## 2026-12-14 — Registro de motor local arbitrario (Launcher)

| Área | Resultado | Evidencia |
|---|---|---|
| Compilación Launcher | PASS | Copia aislada, `dotnet build ... -c Release -o ...\out --verbosity minimal`: exit 0, 0 warnings, 0 errors; DLL SHA-256 `67D293F60C1498B3B79A0D8184EE11566AA62BBF2DEBD7B37A70753E281615BA`. |
| Importación en almacén temporal | PASS | Harness con `new LauncherStore(<temp>)`: nombre «Sandbox Toolkit – F8 Test», SHA-256 `2A0A...C0648`, `z.dll` copiada, build asociada, segundo intento devuelve «ya registrado», estado persiste. |
| Rechazo de archivo inválido | PASS | Un `.exe` de texto se rechaza con «no es un ejecutable de Windows»; no se añade al estado. |
| Registro real del motor F8 | PASS | `Runtimes\local-2a0a763e55e05980\pvz2native.exe` con SHA-256 `2A0A763E55E05980C606ACFA92ABEEAD1DCB58B346700CAA3BCB5DBCF03C0648` y `z.dll` `5880...E345`; backup de state previo conservado. |
| Interfaz Ajustes | PASS (captura) | `--captura ... --pestana Ajustes`: exit 0; combo y cabecera muestran «Sandbox Toolkit – F8 Test · Experimental». La pulsación real del botón nuevo no se ejecutó en esta máquina. |
| Arranque del juego con este motor | NOT TESTED | No se inició PvZ2. La compatibilidad y el funcionamiento de F8 con este EXE no están verificados. |

Comandos exactos:
- `dotnet build Pvz2Pc.Launcher.csproj -c Release -o C:\Users\mark1\AppData\Local\Temp\PVZ2PC_LauncherLocalEngine_20261214\out --verbosity minimal` (desde la copia aislada del proyecto).
- `dotnet run --project Harness.csproj -c Release` (sandbox) -> SANDBOX PASS.
- `dotnet run --project Register.csproj -c Release` (almacén real, con backup) -> REGISTER PASS.
- `PVZ2 PC Native Launcher.exe --captura ...\ajustes.png --pestana Ajustes` -> exit 0.

## 2026-12-14 — Sandbox Toolkit completo, F8 in-game, Launcher y D:

| Prueba | Resultado | Evidencia / límite |
|---|---|---|
| Build Release x64 del runtime con la UI nueva | PASS | CMake/MSBuild exit 0; warnings heredados MSB8029/C4996. EXE 7.646.208 bytes, SHA-256 `F8453C8FF7673DE3779123F21D3214697C1C2E13B5908C061872B0FFD8FF857A`. |
| Suite Python | PASS | `python -m unittest discover -s tools/tests -p 'test_*.py'` -> 40/40, 0,23 s. Incluye 11 pruebas de wiring del Toolkit. |
| Causa del rectángulo rojo | PASS (diagnóstico) | Motor antiguo `2A0A...` sin `glUseProgram(0)` ni log de `guest_program`; build `CC792A...` mostró `guest_program=11`. El panel nuevo aísla programa/VAO/FBO/viewport. |
| F8 abre/cierra dentro de PvZ2 | PASS | Log `runtime-20261214T183449-tab2.log`: `SDL F8 keydown`, `overlay opened`, `overlay closed`; capturas 5000 (panel) y 5400 (cerrado). |
| Interfaz completa y legible | PASS | Capturas 1920x1009: `snapshot_frame_3000.png`, `3400`, y `evidencia_diagnostico.jpg`. Cinco páginas, textos y controles visibles; sin bloque rojo. |
| Ratón: pestañas | PASS | Log `tab selected by mouse: GAMEPLAY` (frame 3029), `HERRAMIENTAS` (3419), `CONFIGURACION` (3824). |
| Ratón: botón CAPTURAR PANTALLA | PASS | `capture requested from panel`; PNG `sandbox_capture_20261214_193609_78800_3029.png`, 778.090 bytes. |
| Ratón: botón EXPORTAR CSV | PASS | CSV `sandbox_frame_intervals_1797273371_0.csv`, 55.098 bytes, 3.119 muestras, cabecera correcta. |
| Ratón: X | PASS | `overlay closed by X` en el log de la sesión final `runtime-20261214T183449-tab2.log`. |
| Escape | PASS | `overlay closed by Escape`; el proceso siguió vivo y a 60 FPS, sin BACK accidental (se consume el key-up). |
| Cambio de resolución | PASS | Ventana redimensionada a 1349x729; captura `snapshot_frame_4200.png` con panel, pestañas y textos completos. |
| Persistencia de ajustes | PASS | `sandbox_settings.ini` con `frame_history=0` tras el clic; `sandbox_events.log` con el evento. |
| Registro en el Launcher | PASS | `LocalEngineRuntime.Import`: `local-f8453c8ff7673de3`, Experimental, EXE y `z.dll` con hash. Backup `state-before-fullui-engine-20261214-193749.json`. |
| Launcher muestra el motor | PASS | Capturas `ajustes_fullui.png` e `inicio_fullui.png`: nombre, estado, SHA-256 y ruta. «Jugador 1» selecciona el motor. |
| JUGAR inicia el motor seleccionado | PASS (perfil temporal) | Perfil aislado «Prueba FullUI (temporal)», build `eb19...`: PID 21080, ruta `Runtimes\local-f8453c8ff7673de3\pvz2native.exe`, título «booting: static constructors». Estado restaurado y perfil eliminado. |
| Toolkit con el perfil real «Jugador 1» | NOT TESTED | El usuario debe abrir el acceso directo y pulsar JUGAR; no se tocó su partida. |
| Herramientas de soles/monedas/gemas | NOT IMPLEMENTED | Sin hook de saldo verificado. La UI lo marca NO DISPONIBLE; no hay botones que aparenten funcionar. |
| World Keys clásicas / Mummy Memory | BLOCKED | Sin datos históricos 5.2.1 verificables; no se tocaron partidas. |
| Mods in-game / tienda / partidas internas / benchmark | NOT TESTED | No implementados en este ciclo; no se afirma nada sobre ellos. |
| D: identidad y salud | PASS | WD Elements SE SSD, 1 TB USB, disco Healthy/OK; volumen exFAT Warning/Full Repair Needed, dirty bit activo. |
| D: escritura/lectura real | PASS | 64 MiB en 212 ms; lectura + SHA-256 en 357 ms; 100 archivos en 571 ms; rename 9 ms; carpeta temporal eliminada. |
| D: errores de eventos | PASS (sin errores) | Sin eventos disk/NTFS/volmgr/usbstor Error/Warning en 7 días. |
| D: SMART | BLOCKED | `Get-StorageReliabilityCounter` requiere elevación; no se forzó. |
| D: CHKDSK | INCOMPLETE | Solo lectura; «Acceso denegado» por volumen en uso; 38 % en 120 s y timeout. No se ejecutó `/f`. |
| Integridad histórica | PASS | M0.8.46g `2B05ED4388FC3213CC22F526DFD9987B6BD835FEA7F592674E9DB8A3922B4981`; OBB `7EF2889B9A56BC208405304DB2AAF238EE532F858A7BCBE73F98AD8966AA589B`. |

Notas:
- Las capturas y logs citados viven en `%TEMP%\PVZ2PC_F8_FullUI_20261214` y `%TEMP%\PVZ2PC_LauncherFullUI_20261214`; los PNG contienen arte del juego y no se copian al repositorio.
- La primera prueba in-game usó rutas `/tmp` en `config.ini` y falló al guardar ajustes; se repitió con rutas Windows y pasó. No era un fallo del Toolkit.
- JUGAR con el build parcial `cac41...` se rechaza por falta de `libNimble.so`; el build `eb19...` (el del perfil real) valida y arranca. Es una limitación del paquete, no del motor.
- Una compilación y una prueba con eventos sintéticos no demuestran jugabilidad completa. Aquí se abrió el juego real, se dibujó el panel y se enviaron eventos de ratón/teclado por la API de Windows (`mouse_event`/`PostMessage`) a la ventana; no fue una simulación interna del Toolkit.

## Rendimiento M0.8.47 — 2026-12-14

Pruebas reales sobre PvZ2 13.5.2 (`eb19…`, OBB `7EF2889B…589B`) con una copia desechable del perfil. Host: i5-10400F, RTX 3050, 16 GB, Windows 11. Ventana 1920x1009; drawable del escritorio 2922x1536 por escala ~152%.

| Prueba | Resultado | Evidencia |
|---|---|---|
| Baseline F845, mapa/tienda | PASS | 59–60 FPS; `bench_base_final.log`; textura 2922x1536 |
| Baseline F845, Día 14 | PASS | 59,8 FPS; 3,39 ms de media; 2 frames >16,7 ms; GPU 24% |
| Baseline, transición a nivel | FAIL (rendimiento) | Pico medido de 1.132 ms en carga de plantas |
| M0.8.47, textura 1280 interno | PASS | `1365x768` en `bench_720auto_final.log`; 76,7% menos píxeles |
| M0.8.47, Día 14 estable | PASS | 60,0 FPS; P50 16,63–16,69; P95 17,90–18,05; P99 18,47–23,11 ms; 0–1 >33,3; 0 >100 ms; GPU 8% |
| M0.8.47, mapa principal | PASS | 60,0 FPS; P99 18,36 ms; GPU 38% |
| M0.8.47, auto-maximizar | PASS | `video: maximized after boot; internal surface stays 1280x720`; ventana 1920x1009 |
| Mapeo de toques tras auto-max | PASS | Clics reales abrieron Aventura, nivel 14 y el selector; se jugó el Día 14 |
| Launcher → JUGAR | PASS | Config generada: `width=1280`, `height=720`, `maximize_after_boot=1`, `fps_limit=60`, `vsync=1`; PID del runtime nuevo |
| F8 en motor nuevo | PASS | `SDL F8 keydown`, `overlay opened`, panel dibujado |
| Proceso y FPS estables | PASS | 60 FPS con plantas y zombis; sin caída de proceso |
| Perfil Bajo / Muy bajo en nivel | NOT TESTED | No se ejecutó un nivel a 30 FPS; no afirmar 30 FPS estables |
| Hardware de gama baja | NOT TESTED | No hay equipo; los 30 FPS son estimación |
| Caché de recursos / carga asíncrona | NOT IMPLEMENTED | El pico de 620 ms persiste |
| Regresión de partida/OBB | PASS (integridad) | F845 `F8453C8F…857A`; OBB `7EF2889B…589B`; backup de `state.json` |

Notas:
- El baseline F845 no tenía percentiles (el formato `[perf]` se amplió después); sus cifras son media/máximo y FPS. No se inventan P95/P99 para el antes.
- Las cifras de GPU proceden del OSD del propio juego y son porcentaje instantáneo, no un contador formal. La textura interna y los FPS sí salen del log.
- La escena de Día 14 no fue idéntica entre antes y después (plantas/zombis distintos), pero la comparación de GPU 24% → 8% y de textura 2922x1536 → 1365x768 es directa.
- El primer arranque sigue mostrando picos de 3,7 s y la transición de 620 ms; no se consideran resueltos.

### Perfil Bajo 30 FPS — verificación de menú

| Prueba | Resultado | Evidencia |
|---|---|---|
| Límite 30 FPS y VSync | PASS | `video: frame limit 30 FPS (vsync on...)`; 300–301 frames por ventana de 10 s |
| Estabilidad de frame a 30 FPS | PASS | P50 33,36–33,37 ms; P95 34,34–34,39; P99 34,71–35,19; 0 pausas >100 ms |
| Contador >16,7 ms corregido | PASS | 300–301 de 300–301 frames; coherente con P50 33,4 ms |
| F8 en el build corregido | PASS | `SDL F8 keydown`, `overlay opened`; el juego siguió dibujando a 30 FPS |
| Render interno y auto-max | PASS | 1365x768; `maximized after boot`; superficie 1280x720 |
| Simulación a velocidad original en nivel | NOT TESTED | No se jugó un nivel a 30 FPS; el límite es de presentación, no cambia el tick |
| Hardware de gama baja | NOT TESTED | Sin equipo; sólo estimación |

Nota: la verificación fue en el menú con una copia desechable. El límite de 30 FPS no altera la lógica ni el tick del juego, pero **no se midió** el Día 14 a 30 FPS ni la velocidad de la simulación en un nivel.

## Sesión real con el runtime v2 y perfiles del Launcher — 2026-12-14 22:00

Prueba no controlada sobre la partida real del usuario («Jugador 1»), que estaba en curso: no se relanzó ni se interrumpió el juego. Sirve como evidencia de integración y de rendimiento en vivo, no como A/B.

| Prueba | Resultado | Evidencia |
|---|---|---|
| JUGAR inicia el runtime v2 | PASS | `session.json`: `runtimeId=local-2ec70caf6340771d`, EXE `2EC70CAF…FE7C`, PID 15484, padre = Launcher 5144, inicio 20:55:30Z |
| Partida jugable desde el Launcher | PASS | Antiguo Egipto Día 14 con plantas y zombis; `%TEMP%\live_game_now.png`; título «PvZ 2: RE - 120 FPS» |
| Config aplicada por el Launcher | PASS | `fps_limit=120`, `vsync=1`, `maximized=1`, `maximize_after_boot=0`, sin `width`/`height`: resolución completa 1920x1009, textura 2922x1536 |
| Rendimiento en vivo (5,3 min) | PASS | 32 ventanas, 33.211 frames, FPS mediana 118,9; P95 mediana 9,7 ms; 308 >16,7 ms, 79 >33,3 ms, 31 >100 ms |
| Arranque | FAIL (rendimiento) | Primera ventana 39,9 FPS; `onDrawFrame` máx. 3.618,8 ms |
| Pausas durante el juego | FAIL (rendimiento) | 20 frames >100 ms desde la ventana 3; causa no identificada; `verbose=1` activo |
| Etiqueta de perfil coherente | FIXED (build) | 120 FPS se guardaba como «Alto» y Ultra/Alto eran idénticos; corregido y probado con el harness |
| Pruebas automáticas de perfiles | PASS | `dotnet run -c Release` en `Launcher/Pvz2Pc.Launcher.Tests`: 12/12 PASS |
| Launcher Release | PASS | `dotnet build -c Release`: 0 advertencias, 0 errores; DLL 330.752 bytes, SHA-256 `7F44860B…25CB` |
| Despliegue de la DLL | PASS | Copiada a `Launcher\RepairBuild`; la instancia abierta usa la DLL anterior hasta reabrir |
| Bajo / Muy bajo en nivel real | NOT TESTED | La partida estaba en uso; no se relanzó el juego |
| Hardware de gama baja | NOT TESTED | Sin equipo; 30 FPS sigue siendo estimación |

Notas:
- Las cifras salen del bloque `[perf]` que el propio motor escribe cada 10 s; el conteo de frames >16,7/33,3/100 ms es por ventana y aquí se sumó.
- La sesión tenía el registro detallado activado. Que ese registro cause las pausas es una **hipótesis**; no se midió un A/B con el registro apagado.
- La captura contiene arte del juego y queda solo en `%TEMP%`; no se copia al repositorio.
- Hashes de referencia verificados de nuevo: F845 `F8453C8F…857A`, M0.8.46g `2B05ED43…4981`, OBB `7EF2889B…589B`.

## Perfil Bajo 30 FPS en menú, mapas y selector — 2026-12-14 22:50

| Prueba | Resultado | Evidencia |
|---|---|---|
| Config 1280x720 / 30 FPS / auto-max | PASS | `video: launching at 1280x720`; `frame limit 30 FPS`; `maximized after boot`; textura 1365x768 |
| Estabilidad en menú y mapas | PASS | 38 ventanas, 10.763 frames, mediana 30,0 FPS; P50 33,26–33,39; P95 34,7–35,7; P99 35–39 ms |
| Pausas en estado estable | PASS | 0–1 frames >100 ms por ventana de 10 s |
| Arranque | FAIL (rendimiento) | Primera ventana 12,0 FPS; pico 3.617,8 ms; 30 frames >100 ms en total (0,28 %) |
| Iniciar el nivel desde el selector | BLOCKED | «¡A POR ELLOS!» no responde a `WM_LBUTTON*` ni a `PVZ2_TEST_DRAG`; semillas, pausa y navegación sí responden |
| Gameplay a 30 FPS | NOT TESTED | No se pudo iniciar el nivel; no se afirma |
| Captura con pantalla apagada | PASS | `PVZ2_SNAPSHOT_ON_REQUEST=1` + `snapshot.request` -> PNG 1920x1009 |
| Diálogo de alquiler sin red | WARN | Una corrida quedó bloqueada (`[stuck] pthread_cond_wait`); otra mostró error de conexión y siguió |
| Integridad | PASS | Perfil desechable, `persist_saves=0`; F845, M0.8.46g y OBB sin cambios |

Notas:
- A 30 FPS el contador «>33,3 ms» ronda el 50 % por construcción (P50 33,32 ms); no indica un fallo.
- La navegación se hizo con clics posteados a la ventana y capturas internas del motor; no se movió el ratón real.

## Perfil Bajo 30 FPS en Antiguo Egipto Día 14 — 2026-12-14 23:10

| Prueba | Resultado | Evidencia |
|---|---|---|
| Iniciar el nivel | PASS | El botón «¡A POR ELLOS!» se activa con los 6 huecos llenos; con 5 queda deshabilitado |
| Nivel a 30 FPS | PASS | 12 ventanas, 3.603 frames: mediana 30,0 FPS (mín. 29,6); P50 33,25–33,38; P95 34,47–34,87; P99 34,85–40,65 ms |
| Pausas en el nivel | PASS | 2 frames >100 ms en ~2 min de nivel |
| Carga de CPU por frame | PASS | `onDrawFrame` 3,1–4,2 ms con presupuesto de 33,3 ms |
| Nivel completo | PASS | Los zombis llegan a la casa; pantalla «Zombis... comer... cerebro...» |
| Velocidad de simulación | PASS (por diseño) | El invitado usa el reloj real (`clock_gettime`/`time`/`gettimeofday`); el limitador solo retrasa la presentación. Sin comparación cronometrada 30 vs 60 |
| Siembra con toques sintéticos | FAIL (arnés) | El contador de soles no bajó de 50 y no apareció ninguna planta; el nivel se jugó sin plantas |
| Integridad | PASS | Perfil desechable, `persist_saves=0`; F845 `F8453C8F…857A`, M0.8.46g `2B05ED43…4981`, OBB `7EF2889B…589B` verificados |

## Sandbox Toolkit: telemetria de proceso — 2026-12-15

| Prueba | Resultado | Evidencia |
|---|---|---|
| Compilacion `build-win64-sandbox-20261213` | PASS | `cmake --build … --target pvz2native`, salida 0, SHA-256 `222337142A51E2B3…1694` |
| Panel abre en DIAGNOSTICO | PASS | `[sandbox] init enabled=1`, captura interna `snapshot_frame_1080.png` |
| Linea PROCESO con valores reales | PASS | RAM 1292 MB (priv. 3937 MB), CPU 19 %, hilo 23084 14 %, 28 hilos, activo 00:01:20 |
| Sin solapamiento con el pie | PASS | Revision visual de `t3.jpg` (panel 1920x1009) |
| No disponible fuera de Windows | PASS (codigo) | Rama `#else` muestra «no disponible»; no se probo otro sistema |

## Tienda original con economía local y catálogo por producto — 2026-12-15

Perfil desechable `%TEMP%/PVZ2PC_StoreCatalog_20261215`; perfil original, OBB y motores históricos intactos.

| Prueba | Resultado | Evidencia |
|---|---|---|
| Compilación final | PASS | `cmake --build build-win64-sandbox-20261213 --config Release --target pvz2native` → exit 0; EXE SHA-256 `45B3F062E51DFF0E1EFDC5F742C613432F14054CA41734C25E2E6F93259E9AD0` |
| Tienda original conservada | PASS | Interfaz, pestañas, navegación y diseño originales; sin tienda independiente ni tienda en F8 |
| Catálogo por defecto | PASS | 2100 productos soft originales con sus precios/monedas originales; distribución en pestañas principales **124 monedas / 137 gemas (47,5 % / 52,5 %)** |
| Parche en memoria de 3 copias RTON | PASS | `2178186→2178183`, `2178993→2178990`, `2179750→2179747` bytes; OBB sin modificar; `output.size() <= original_len` |
| Compra en gemas | PASS | `.10.coins = gems 7`: tarjeta mostró 7 gemas; descontó 493→486; +10 semillas; `c` quedó en 900 |
| Compra en monedas | PASS | `.25.coins = coins 1111`: descontó 9110→7999; +25 semillas |
| Precio crecido con compensación de `Comment` | PASS | `.50.gems = coins 7000` (original 125 gemas): tarjeta mostró 7000 monedas; descontó 7900→900; +50 semillas; persistió tras reiniciar |
| Persistencia | PASS | Tras reinicio: 493 gemas, 900 monedas, semillas 135/250, precio 7000 visible; tras compra de 7 gemas `pp.dat` en `c=900`, `g=486`, semillas 145/250 con `mme` de los SKU |
| Saldo insuficiente de monedas | PASS | `.50.gems = coins 99999` con 7900 monedas abrió el modal original «Obtener monedas»; sin débito ni `mme` nuevo (`pp.dat` 7900/493) |
| Saldo insuficiente de gemas | PASS | Tarjeta de 500 gemas con 493 abrió «Obtener gemas»; sin débito ni concesión |
| Producto premium rechazado | PASS | `POTW_shadowpeashooter_T10 = coins 1` → `premium_refused=14`; no se desbloqueó |
| Línea con dos monedas | PASS | `seeds.shadowpeashooter.10.gems = coins 1 + gems 2` → `1 invalid line(s) ignored`; resto del catálogo aplicado |
| Integridad | PASS | OBB `7EF2889B…589B`, F845 `F8453C8F…857A`, M0.8.46g `2B05ED43…4981`; perfiles originales con fechas 12–14 dic sin cambios |

Limitación conocida: el icono del botón del diálogo de confirmación sigue el sufijo original del SKU (`.coins`/`.gems`) aunque el precio visible, el icono de la tarjeta y el débito usan la moneda configurada. Los 3 productos con `SoftCurrency` en token de tabla RTON `0x90` omiten el cambio de moneda (`table_guard`); en la configuración por defecto no se cambia ninguno.

## Integración Launcher y catálogo automático — 2026-12-15

Perfil desechable `%TEMP%/PVZ2PC_StoreAuto_20261215`, config sin `[store]`; motor registrado en el Launcher para «Jugador 1».

| Prueba | Resultado | Evidencia |
|---|---|---|
| Diagnóstico de la sesión del usuario | PASS | Sesión `20261215T160158771Z-afb84b1f`: `local-2ec70caf6340771d`, `engineSha256=2EC70CAF…FE7C`; sin líneas `[store]`; perfil sin `store_catalog.ini` |
| Generación automática sin `[store] catalog` | PASS | Log: `generated default catalog ...\Profile\userdata\store_catalog.ini` (2100 productos: 862 coins / 1238 gems; 124/137 en pestañas principales); `changed=0 premium_refused=13`, RTON original intacto |
| Tienda original visible | PASS | Captura `store_autogen.jpg`: pestaña Especial con precios originales 125 gemas, 500 gemas y 5000 monedas; tarjetas PASADO/premium sin precio |
| Edición del catálogo generado | PASS | Línea `seeds.shadowpeashooter.10.coins = gems 7`: `changed=1`; 3 copias RTON parcheadas `2178186→2178184`, `2178993→2178991`, `2179750→2179748` |
| Compilación | PASS | `cmake --build build-win64-sandbox-20261213 --config Release --target pvz2native` → exit 0; EXE `6C6691598928178841CEA367819B5B36122B5FFF0087704F44134FC191A3F50A` |
| Registro en Launcher | PASS (archivos y estado) | Runtime `local-6c66915989281788`; EXE y `z.dll` verificados; backup `state-before-store-catalog-20261215-171851.json`; perfil activo apunta al runtime nuevo |
| Arranque desde el Launcher abierto | PENDIENTE | El Launcher y el juego del usuario seguían abiertos; deben cerrarse y reabrirse para cargar el estado nuevo |

Nota: la pestaña «Promociones» de la captura del usuario contiene ofertas premium/real-money (`SoftCurrency none/0`); no llevan precio en monedas/gemas por diseño.

## Intercambio local monedas → gemas — 2026-12-15

| Prueba | Resultado | Evidencia |
|---|---|---|
| Compilación del Launcher | PASS | `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release` → 0 errores; DLL `cdcf2935…` |
| Botón en Inicio | PASS (visual) | Captura `launcher_home.png`: «CAMBIAR MONEDAS → GEMAS» y texto «1000 monedas = 10 gemas» |
| `SaveExchange` sobre copia del `pp.dat` real | PASS | 13710 monedas / 0 gemas → 1000→10 → `c=12710`, `g=10`; `rton_dump` confirma |
| Flujo completo en perfil desechable | PASS | `%TEMP%/PVZ2PC_ExchangeBuy_20261215`: 1000 monedas → 10 gemas; Papapum 3 gemas → `c=0`, `g=7`; log `PlantLevelInfo::AddXP: PlantName = potatomine, XP = 3` |
| Capturas del flujo | NO VERIFICADO | Las capturas 1800/2100/2400/2800 salieron negras por una transición de render; el `pp.dat` y el log sí confirman la compra |
| Perfil real | NO TOCADO | El cambio se aplica cuando el usuario pulse el botón; el juego debe estar cerrado |

Limitación: los paquetes de gemas de la tienda original siguen siendo real-money (`SoftCurrency none/0`); el intercambio es local desde el Launcher, no dentro de la tienda.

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

## T-M0.8.47a — World Keys (Keysplosion 5.3.1) dentro del juego (2026-12-16, 18:18-19:00)
Copia desechable de la partida del usuario (`PARTIDA_GUARDADA`, Egipto Día 10) en `D:\PVZ2PC\DESARROLLO\pruebas\WK_20261216\`; la
original no se tocó. Motor m0847b/c, `[mods] keysplosion = 1`.
- Autocomprobación `pvz2native.exe --worldkeys-selftest` sobre la copia: **PASS 32/32** (con el lector RTON viejo daba
  `egypt8_won=0`: fallo encontrado y corregido).
- `python -m pytest tools/tests -q` → **60 passed** (pruebas de motor reescritas al diseño pp.dat, incluida una con el formato
  exacto de enteros de la partida real).
- Sesión 1: `[worldkeys] Keysplosion! Ancient Egypt - Day 8 completed: +10 World Keys`; estado guardado keys=10.
- Se gastaron 2 llaves (Jurásico y Tiempos modernos, a propósito no consecutivos). Sesión 2: `opened in the game's save
  (pp.dat gf): dino, modern`. En el juego, el carrusel de mundos muestra **Tiempos modernos y Pantano del Jurásico SIN
  candado** (0/34 y 0/32 niveles, botón REVISAR) y Playa, Neón, Futuro, Edad oscura, Cuevas y Ciudad perdida CON candado.
  Entrar al Jurásico arranca **su Día 1 con la presentación original** (Dave y Penny). Capturas `snapshot_frame_2760/7980/9120/11490.png`.
- Tras cerrar con la X, el juego reescribió `pp.dat` conservando 112 (dino) y 114 (modern) en `gf`, `l = "dino1"`, mundos 11 y
  12 en `wmed`; estado keys=8.
- El motor lee el estado escrito por el launcher (JSON con la lista en varias líneas): keys=7, añade `pirate` (105).
- Launcher (acceso directo del escritorio → `Launcher\App`): registra solo «JUGAR · M0.8.47» y lo elige para «Jugador 1»;
  botón JUGAR activo; pestaña World Keys visible (0 llaves en ese perfil: está vacío; la partida real es `PARTIDA_GUARDADA`).
- No probado aún: abrir un mundo pulsando el botón del launcher con el ratón y jugar desde el launcher con la partida
  importada (el flujo de archivo que usa está probado arriba).

## T-M0.8.47b — Keysplosion atada al Gargantuar real de 13.5.2 (Día 6) (2026-12-16, 19:20-19:30)
- Datos (`WORLDMAPDATA`, `egypt6.rton` extraído con `rsb_extract.py`): el mapa muestra "6" → `egypt6`, tipo `miniboss`,
  `FirstIntroNarrative EGYPT_INTRO_GARGANTUAR`, zombi `egypt_gargantuar`; "8" → `egypt8`, tipo normal. Fuentes históricas (wiki World
  Key y Update history 5.3.1): en 5.3.1 era "Day 8" (el Gargantuar se movió con la reordenación de 8.9.1).
- Motor m0847d (`pvz2_build_m0847d.log`): disparador = evento 6 de Egipto. Autocomprobación con la copia de la partida real: PASS
  33/33 (`egypt8` ya no da nada; `egypt6` da 10). `pytest test_worldkeys*.py`: 19 passed. JUGAR = m0847d (SHA `640da7ab…45fb`).

## T-M0.8.47c — ¿El contador de llaves original del HUD sale solo activando las funciones? (2026-12-16, noche)
Pregunta del usuario: en el juego original había un contador «llave + número» arriba, a la izquierda de gemas y monedas.
Copia desechable `D:\PVZ2PC\DESARROLLO\pruebas\HUD_20261216\` (partida de prueba WK, Jurásico y Tiempos modernos abiertos),
motor m0847d, `keysplosion = 1`. Se añadieron a `gf` las funciones originales 3 (`feature_keys`) y 26 (`feature_worldkeys`) con
`python tools/diagnostics/ppdat_features.py <copia>/userdata/pp.dat --add 3 26` (copia `.bak-features` guardada).
- Resultado (captura `snapshot_frame_1320.png`, mapa del Pantano Jurásico): la barra superior muestra atrás, almanaque, maceta zen
  con candado, regadera con candado, gemas 0 y monedas 7260. **No aparece el contador de llaves.**
- Conclusión: en 13.5.2 esas dos funciones por sí solas no muestran el contador. Hace falta saber qué lo dibuja (o si su código
  sigue en el binario). Investigación de ingeniería inversa en curso; no se declara nada sobre el HUD.


## T-M0.8.48 — World Keys: hito de Egipto por versión en el modelo Python (2026-12-16)
- Motivo: el motor (m0847d) ya dispara la Keysplosion con el Gargantuar real de 13.5.2 (Día 6 = `egypt6`, evento 6 de `wmed`), pero `tools/worldkeys.py` seguía disparando solo con `egypt8`; el plan maestro pide no tratar el Día 8 como identificador universal.
- Cambio: `tools/worldkeys.py` añade `parse_game_version`, `EGYPT_REORG_VERSION = (7, 1, 1)`, `EGYPT_GARGANTUAR_BEFORE_REORG = "egypt8"`, `EGYPT_GARGANTUAR_AFTER_REORG = "egypt6"` y `keysplosion_level_for_version(version)`; `WorldKeys(profile, version="13.5.2")` usa el nivel hito de su versión (`version`, `milestone_level`). El formato de estado v2 no cambia. Se quitó `KEYSPLOSION_LEVEL` como constante fija.
- Mapa aplicado: pre-7.1.1 (5.2.1, 5.3.1, 6.9.1, 7.0.0) → `egypt8` (Día 8); 7.1.1+ (7.1.1, 8.8.1, 8.9.1, 13.5.2) → `egypt6` (Día 6). Evidencia: datos de 13.5.2 (`egypt6` = miniboss `egypt_gargantuar`, evento 6) y captura propia del usuario en 8.8.1 (estatua sobre el nivel 6). La confirmación de la entrega de recompensa en 8.8.1 por el usuario sigue pendiente.
- Pruebas: `python3 -m pytest tools/tests/test_worldkeys.py tools/tests/test_worldkeys_engine.py -q` → **23 passed** (4 nuevas pruebas de versión: mapeo, 13.5.2 no dispara con egypt8, 5.3.1 usa egypt8, 8.8.1 usa egypt6; las 15 anteriores adaptadas al hito). La autocomprobación del motor no cambia (`--worldkeys-selftest` con la copia real: PASS 33/33 en T-M0.8.47b).
- Comentario obsoleto corregido en `pvz2native/include/pvz2native/config.h` (hablaba de `egypt8` en `local_profiles` y `global_save_data`; ahora describe `pp.dat`, evento 6 y `gf`). Solo comentario; sin cambio de binario.
- Límite: el motor nativo sigue admitiendo solo 13.5.2; las demás versiones (5.2.1, 5.3.1, 7.1.1, 8.8.1) aún no tienen motor/hooks adaptados.

## T-M0.8.48b — Intercambio bidireccional monedas ↔ gemas en el Launcher (2026-12-16)
- Estado anterior: solo existía «CAMBIAR MONEDAS → GEMAS» (1000→10) en la pantalla de inicio; faltaba el objeto inverso (gemas → monedas) del plan maestro §9.
- `Launcher/Pvz2Pc.Launcher/SaveExchange.cs`: núcleo común `ExchangeCore`. `Exchange(pp, coinCost, gemGain)` (monedas → gemas) y `ExchangeGemsForCoins(pp, gemCost, coinGain)` (gemas → monedas). Comprueba el saldo antes de tocar nada; aritmética `checked`; saldos nunca negativos; copia `.bak-exchange-*` única; reemplazo de ambos valores en un solo archivo temporal que sustituye `pp.dat` (atómico); no toca otros campos.
- `Launcher/Pvz2Pc.Launcher/Models.cs`: tasas configurables en Ajustes: `ExchangeCoinCost`/`ExchangeGemGain` (por defecto 1000 monedas → 10 gemas) y `ExchangeGemCost`/`ExchangeCoinGain` (por defecto 10 gemas → 800 monedas). `Normalize()` rechaza tasas ≤ 0, enormes (> 100 000 000) o una ida y vuelta rentable (comprar y vender no puede multiplicar recursos) y las devuelve a los valores por defecto.
- `MainWindow.xaml` / `MainWindow.xaml.cs`: segundo botón «CAMBIAR GEMAS → MONEDAS»; los textos muestran las tasas guardadas; campos de tasas en Ajustes que guardan al salir del campo; ambos botones piden confirmación y muestran los saldos nuevos.
- Pruebas: `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release` → 0 errores, 0 advertencias. `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` → **ALL PASS** (24 comprobaciones: 12 previas + 12 nuevas: compra 13710−1000→12710 con 10 gemas; copia de seguridad; venta 10→800 (13510/0); dos copias con nombres distintos; persistencia en `pp.dat`; monedas insuficientes y gemas insuficientes rechazadas sin cambios; ida y vuelta 1000→10→800 pierde valor; tasas por defecto, rentables reiniciadas, tasa cero reiniciada y tasas válidas conservadas).
- Copia desechable del `pp.dat` real (13710 monedas / 0 gemas) con el mismo `SaveExchange.cs`: compra → 12710/10; venta → 13510/0; venta con 0 gemas rechazada («No hay gemas suficientes»). `tools/rton_dump.py` decodifica la copia: único campo distinto del original = `c` (`g` sigue 0). El `pp.dat` real no se tocó.
- Límite: no se pulsó el botón en la ventana del Launcher (no se lanzó la GUI). El binario nuevo está en `Launcher/Pvz2Pc.Launcher/bin/Release/net10.0-windows/`; no se publicó en `%LOCALAPPDATA%` porque la carpeta `PVZ2PCNative\Launcher\App` no existe en este PC. El intercambio es del Launcher (no de la tienda en pantalla); los precios de la tienda con monedas/gemas no cambian.

## T-M0.8.48c — Pagina WORLD KEYS en el overlay F8 (2026-12-16, noche)
- Motor: `pvz2native.exe` nuevo (7760896 bytes) compilado con `cmake --build build-win64 --config Release --target pvz2native`.
- Pruebas automaticas: `python3 -m pytest tools/tests/test_sandbox_f8_wiring.py tools/tests/test_worldkeys.py tools/tests/test_worldkeys_engine.py -q` -> **35 passed** (incluye 6 paginas del panel y uso real de la API `pvz2_worldkeys_*`).
- Prueba in-game: copia desechable `D:\PVZ2PC\DESARROLLO\pruebas\MODMENU_20261216\` (`keysplosion = 1`, `sandbox_toolkit = 1`, userdata de prueba con `keys=8`, `claimed=1`, 3/11 mundos abiertos), `PVZ2_SANDBOX_TEST_OPEN=1 PVZ2_SANDBOX_TEST_TAB=5 PVZ2_SNAPSHOT_FRAMES=900,1500`, `so` -> `GameVersions\eb19db6ce...\native\libPVZ2.so` y `obb` -> `GameVersions\cac41c9b...\main...obb`.
- Log: `pvz2: [sandbox] test hooks opened panel on page 5`; `pvz2: [worldkeys] state: keys=8 claimed=1 unlocked=3/11`; `pvz2: [sandbox] overlay first rendered frame=1`; `pvz2: [snapshot] frame 900 960x540 -> snapshot_frame_900.png (ok)`. Sin `MISSING IMPORT`; `exit=124` por `timeout 50` (el segundo frame, 1500, no llego a tiempo).
- Captura `snapshot_frame_900.png` (232258 bytes): barra de 6 pestanas con WORLD KEYS activa, «LLAVES DISPONIBLES: 8», «Keysplosion recibida», 10 mundos en 2 columnas (MARES PIRATAS, VAQUERO SALVAJE, CANON HELADO, CIUDAD PERDIDA, FUTURO LEJANO, EDAD OSCURA, PLAYA DE LAS OLAS, NEON OCHENTERO, PANTANO JURASICO, TIEMPOS MODERNOS); 8 botones «ABRIR (1 LLAVE)» y PANTANO JURASICO / TIEMPOS MODERNOS con «ABIERTO».
- Nota del intento fallido anterior: el error `__cxa_guard_acquire` no era del binario nuevo; la copia apuntaba `so` a una carpeta sin las dependencias `libNimble.so` / `libc++_shared.so` y el loader las busca junto al `.so`. Corregida la ruta de `so`, el mismo exe arranca y pinta el panel.
- No probado en esta sesion: clic real con raton sobre «ABRIR (1 LLAVE)» (la apertura de mundos esta probada in-game en T-M0.8.47a/b y en `--worldkeys-selftest`), ni el reinicio posterior a la apertura desde el panel. Captura tomada sobre la pantalla de carga.

## T-M0.8.48d — Catalogo multiversion honesto en el Launcher (2026-12-16, noche)
- Objetivo: el plan maestro exige matriz de compatibilidad para 5.2.1, 5.3.1, 7.1.1 y 8.8.1 sin marcarlas compatibles por suposicion. El catalogo no las tenia.
- Cambios: `VersionCatalog.cs` con las cuatro entradas prioritarias (`PriorityVersion = true`, `VersionCode = 0`, sin descarga directa, compatibilidad «Sin motor adaptado · importacion local», `WorldKeysStage` con etapa A/B/C y Dia 8 / Dia 6). `MainWindow.xaml.cs` muestra la etapa de World Keys y «VersionCode: no verificado» cuando es 0. `Pvz2Pc.Launcher.Tests.csproj` compila `VersionCatalog.cs`.
- Comprobaciones: `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release` -> 0 errores, 0 advertencias. `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` -> ALL PASS (incluye 17 comprobaciones nuevas: 5.2.1/5.3.1/7.1.1/8.8.1 presentes una vez, no compatibles ni descargables, fuente HTTPS de archivo sin enlace directo, etapa A clasicas / B Dia 8 / C Dia 6, 13.5.2 primera, catalogo unico).
- No probado: GUI del Launcher (no se abrio), descarga o ejecucion de esas versiones (no hay paquetes verificados ni motor adaptado). No se toco ninguna partida real.

## T-M0.8.49 — Arranque de PvZ2 8.8.1 (2026-12-17, madrugada)
- Prueba en `D:\PVZ2PC\DESARROLLO\pruebas\V881_20261217\` (partida nueva vacía), `PVZ2_SNAPSHOT_FRAMES=300,900,1800 timeout 75`:
  `[version] libPVZ2.so identified as 8.8.1-row-arm32 (onDrawFrame at 0x11b09dc, verified)`; sin imports que falten; único aviso
  `dlopen("libcrashlytics.so")` → NULL (se pide y el juego sigue). Capturas 300/900/1800 correctas.
- Frame 1800: pantalla nativa **«Dinos tu edad.»** (dos nueces bebé, barra de edad en 0, texto de Acuerdo de usuario y
  Política de privacidad de EA, botón CONTINUAR). Es la puerta de edad/consentimiento de EA, dibujada por el juego (no web).
  Probable «función de la edad» que el usuario echaba de menos (13.5.2 la muestra como web y nuestro port responde «error»).
  **No se rellenó**: aceptar el acuerdo y elegir la edad es decisión del jugador.
- Comprobación de la carpeta `JUGAR_8.8.1`: arranque de 25 s → versión 8.8.1 verificada.
- No probado aún: pasar de la pantalla de edad, menú, jugar, guardar, audio, entrada, rendimiento ni World Keys en 8.8.1.

## T-M0.8.49b — 8.8.1 después de la pantalla de edad (2026-12-17 08:18, prueba del usuario)
- El usuario abrió `D:\PVZ2PC\JUGAR_8.8.1\Jugar 8.8.1.bat` y contestó él mismo la pantalla de edad. Log: `JUGAR_8.8.1\registros\ultima_partida.log`.
- Resultado: **se queda para siempre en el fondo turquesa de carga** (captura del usuario). No es un cuelgue: 60 FPS estables,
  pero solo 0,10 M instrucciones ARM por frame (el juego espera algo en un bucle).
- Lo que sí funciona: edad contestada; guarda `No_Backup/global_save_data` (+ `.hash`) en `PARTIDA_8.8.1/userdata`; el CDN
  sin red aplica `forceupdateconfig.json` y extrae los TAR locales; 60 FPS.
- Último evento antes de parar: `GooglePlayPurchaseDriver.<init>` → `[store] ... no billing provider` → dos `Refresh ignored`.
  La 13.5.2 usa `NimblePurchaseDriver` y en ese punto sigue con Synergy/Tags/Consent; la 8.8.1 no registra nada más.
- Pistas descartadas: la 8.8.1 no tiene callbacks nativos del driver de compras (ni exportados ni en la tabla JNI), y no
  llama a `Cloud_*`. Los `[stuck]` de `pthread_cond_wait`/`sem_wait` son hilos de trabajo en reposo.
- Causa: **sin identificar**. Siguiente paso: averiguar qué condición espera la pantalla de carga de 8.8.1 (desensamblado
  o traza del hilo principal). No se fingirá ninguna compra ni se saltará la verificación de pagos.

## T-M0.8.50 — Mummy Memory por hot-package overlay (2026-12-17, copia desechable `DESARROLLO\pruebas\MM_20261217`)
- Partida: copia de `PARTIDA_GUARDADA` (original intacta). Overlay: `mod_hotpackage\levels\egypt7/16/23.rton`.
- Navegación automática con `PVZ2_TEST_DRAG` (JUGAR 479,492 → Aventura 190,290 → Día 7) y `PVZ2_IGNORE_HOST_INPUT=1`.
- Resultado 1 (OK): el juego abre `egypt7.rton` desde el overlay (`[mods] hot-package overlay serves levels/egypt7.rton`), carga el tablero de Egipto sin plantas, sin semillas ni cortacéspedes, y aparece un camello del minijuego con su panel de piedra (`capturas\mm1_f5300_inicio.png`, `mm1_f5800_camello_tutorial.png`).
- Resultado 2 (FALLO): el primer fotograma del nivel no termina: `[halt] pc=0x0084f5f8`; recursión `0x954ff4 → 0xeb37a4 → 0x1dcb944 → 0xeb79a8 → 0x20b32f8 → …` (direcciones con base 0x100000). Causa: el módulo (vtable[7] 0x953ff8) llama a `Zombie` vtable[61] (0xeb375c) en cada camello; si el byte `+0x341` es 0 llama a vtable[52]; la versión táctil (0xeb7938) emite el evento que vuelve a llamar al módulo y NUNCA pone `+0x341` (solo lo hace la base 0xeb092c). Con camellos creados por el gestor de oleadas normal, el nivel se cuelga. Igual con `ShowTutorial` false.
- Conclusión: el overlay y el nivel funcionan como mecanismo; falta saber cómo creaba el original los camellos táctiles (probablemente el propio módulo, no `SpawnZombiesJitteredWaveActionProps`). No jugable todavía.
- Análisis adicional (2026-12-17, 2ª vuelta): la función recursiva es `F` = 0x954cb0 (recibe `this` = módulo+0x20 y el zombi nuevo). Si el campo `[this+0x78]` vale 9 (medido con `PVZ2_BKPT=954da0`: r1=9), F monta la cadena (`ZombieCamelSubSystem` 0x18bbc14 devuelve el segmento anterior) y SIEMPRE llama a vtable[61] del propio zombi → recursión con camellos táctiles. Con otro valor solo llama a 0xeb895c y suma un contador. El tutorial original (0x955404) crea los camellos con el subsistema (0x18bbe04), fija `m_bouncingArrowPos` (+0x68/+0x6c) y llama al cambio de estado 0x952b24 (estados 1..9; llamadas directas desde 0x9546a0 y 0x955940). En ejecución, 0x952b24 se llama cada fotograma desde 0x9546a4 con r1=6. Pendiente: qué fija el valor 9 y cómo entraban los camellos en el original. `PVZ2_BKPT` en funciones llamadas cada fotograma no detiene el juego (se repite).

## T-M0.8.49c — 8.8.1 con edad 17 (2026-12-17, a petición del usuario, copia `DESARROLLO\pruebas\V881_CARGA_20261217`)
- El usuario pidió en el chat contestar la pantalla de edad con 17 años. Hecho con `PVZ2_TEST_DRAG="2000,298,252,404,252,20;2200,479,450,479,450,1"` (la barra marca 17; captura frame 2100) y CONTINUAR (acepta el acuerdo de EA de esa pantalla, en la copia de pruebas, no en `PARTIDA_8.8.1`).
- Resultado: igual que la prueba del usuario — fondo turquesa indefinido (frames 2400-9000). Tras CONTINUAR solo se escribe `global_save_data`; ningún mensaje, petición HTTP ni llamada Java nueva.
- Orden de arranque: CDN (8 peticiones fallidas, TAR extraídos) → `GooglePlayPurchaseDriver` + 2 `Refresh` ignorados → pantalla de edad → CONTINUAR → espera.
- `pc_sample`: el hilo principal solo dibuja (memcmp/memclr/glBindTexture...), sin pista del estado que espera.
- Hipótesis abiertas: (a) validación de edad de Nimble (`AdaptorAgeValidationSpinner`, `/proxy/identity/geoagerequirements`) que necesita Java Nimble (componentes registrados con `NimbleCppComponentRegistrar.register`, nunca arrancados con `NimbleCppComponent_setup/restore/resume`); debilitada porque 13.5.2 registra igual y carga. (b) respuesta de la tienda (`Refresh` sin aviso). Sin confirmar.

## T-M0.8.51 — 8.8.1 llega al menú principal (2026-12-17, copia `DESARROLLO\pruebas\V881_CARGA_20261217`)
- Edad 17 + CONTINUAR (a petición del usuario) con el motor M0.8.51: el log muestra `[nimble] delivering nimble.notification.componentIndependentSetupFinished to callback id=3`.
- Frame 5000: jardín delantero con «¿Quieres jugar la guía básica de Plants Vs. Zombies?» (Saltar / Jugar) — `capturas\v881_tras_edad_guia_basica.png`.
- Toque en «Saltar» (374,371) → frame 6000: menú principal de 8.8.1 con perfil «Usuario Dave» y JUGAR — `capturas\v881_menu_principal.png`.
- Regresión 13.5.2 (copia `MM_20261217`): llega al menú principal en el frame 3000 como antes (también recibe el aviso y `AuthStatusChanged(false)`).
- No probado aún: jugar un nivel, Egipto, Día 6 / llaves nativas, guardado entre arranques, audio, si la edad se recuerda al reiniciar.

## T-M0.8.52 — 8.8.1 jugada por el usuario (2026-12-17, 18:35-19:00, `JUGAR_8.8.1`, motor M0.8.51)
- Capturas del usuario en `D:\PVZ2PC\JUGAR_8.8.1\CAPTURAS` (20): Casa de Usuario Dave Día 5 jugando; Antiguo Egipto Día 2 con monedas; tienda/tutorial de piñata; Antiguo Egipto Día 6 con el llavero cayendo; pantalla «¡Tienes un PREMIO! Llaves de mundo — ¡Utilízalas para desbloquear nuevos mundos y viajar a otras épocas!». 60 FPS en la barra de título.
- Conclusión: el sistema ORIGINAL de World Keys de 8.8.1 (Keysplosion Día 6, premio) funciona en nuestro motor. Guardado: pp.dat actualizado durante la partida.
- Launcher M0.8.52: compila y pruebas ALL PASS; GUI y descarga real sin probar.

## T-M0.8.54 — `log.log` en tiempo real y panel World Keys de 8.8.1 en el Launcher (2026-12-17, noche)
- Compilación motor: `cmake -S . -B build-win64` (reconfigura para incluir `event_log.cpp`) y `cmake --build build-win64 --config Release --target pvz2native` → exit 0; `pvz2native.exe` 7.812.608 bytes, sha256 `1c213bb9a29ed8e0bfbc52656a575aeb41514c931647d65f3342fd940c77456b`. Solo avisos C4996 ya habituales.
- Launcher: `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release` → 0 errores, 0 avisos; `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` → ALL PASS.
- **Prueba 1 — 13.5.2 con `[log] event_log = 1`**, copia desechable `D:\PVZ2PC\DESARROLLO\pruebas\LOG_20261217` (userdata de `MODMENU_20261216`, `keysplosion=1`, `sandbox_toolkit=1`), `PVZ2_SANDBOX_TEST_OPEN=1 PVZ2_SANDBOX_TEST_TAB=5 PVZ2_TEST_DRAG="300,479,450,479,450,3" timeout 55 ./pvz2native.exe`:
  - `SESSION version`: `version=13.5.2-row-arm32 so_base=0x00100000 so_span=0x2a9cddd`; `WORLDKEYS state`: `keys=8 claimed=1 unlocked=3/11`; 4 `WINDOW`; `INPUT` con `test_drag_down/up` + `deliver` (touch down 479,450; move; up) + clic real de raton; `JAVA` miles de lineas; `GUEST` 155; `NATIVE Native_onDrawFrame[...]` con offset 0x2167bbc, result, `guest_ms≈1.03-1.09`, imports≈1028, jni=15, ticks=448579, returned=1; `HTTP` presente.
  - `log.log` = 1.086.407 bytes en 55 s (~20 KB/s), con marcas `2026-12-17T20:13:...Z +34.658553700s` (ns) y frame `f=1405` al final. `[perf] 10.0s: 602 frames (60.1 fps) | onDrawFrame avg 1.09 ms` → sin caída de rendimiento apreciable.
  - Nota: el primer intento falló porque `GameVersions\eb19…\native\libPVZ2.so` ya no existía; se apuntó a `D:/PVZ2PC/PVZ2PCNative/GameVersions/cac41…/libPVZ2.so` (carpeta con `libNimble.so` y `libc++_shared.so`; `exit=1` con `__cxa_guard_acquire` si faltan). No es fallo del motor.
- **Prueba 2 — 8.8.1 con el mismo exe**, copia desechable `LOG_881_20261217` (copia de `PARTIDA_8.8.1`), `timeout 32`: `SESSION version=8.8.1-row-arm32 so_base=0x00100000 so_span=0x1c57d4c`; `SESSION started ok=1`; `log.log` 791.847 bytes; 4.105 `JAVA`, 1.179 `NATIVE` (onDrawFrame 0x11b09dc y PumpMessageQueue 0x11b0834, con guest_ms/imports/ticks/returned), 50 `GUEST`, 18 `HTTP`, 4 `WINDOW`, 4 `SESSION`; frame 584 al corte. Rendimiento de la ventana de 10 s (incluye carga): 327 frames, 32,7 fps, onDrawFrame avg 19,15 ms (8.8.1 ya era más pesado en arranque; no hay medida previa en esta sesión para comparar).
- **8.8.1 World Keys (análisis estático)**: vtables/RTTI y referencias listadas en `IMPLEMENTATION_LOG.md` M0.8.54 y `REGISTROS DE PROJECTO/REGISTRO_TECNICO_SISTEMAS.md`; sin prueba in-game nueva de llaves en esta sesión. El premio de la partida analizada seguía pendiente → contador exacto PENDIENTE.
- **Límites**: no se abrió la GUI del Launcher (panel nuevo de 8.8.1 sin ver en pantalla); la instalación `Launcher\App` no se tocó porque el Launcher estaba abierto (PID 22180) — el binario nuevo está en `PRUEBAS_USUARIO_PVZ2PC/Launcher_0.2.5`; los tests del motor acabaron por `timeout` (no se probó el volcado en `exit` limpio ni en crash); no se ejecutaron los tests de Python (no se tocaron scripts de Python).


## T-M0.8.55 — 2026-12-17 (noche): log v2, modos, rotación, herramientas y comparación

| Prueba | Resultado | Evidencia |
|---|---|---|
| Compilación Release | PASS | `cmake --build build-win64 --config Release --target pvz2native` exit 0; sha256 `313d646cb34b5f3287936c804a5ad18be8228b66dff254d8dbaba9a670734be2` |
| Tests | PASS | 40 passed: `test_worldkeys.py`, `test_worldkeys_engine.py`, `test_sandbox_f8_wiring.py` y `test_log_tools.py` (5 nuevos) |
| 13.5.2 detailed, rotación 1 MiB, cierre ventana (`LOG5_ROT_20261217`) | PASS | 57,909 s, frame 1598, 7776 eventos, 1.345.988 bytes, `rotations=1`, `write_errors=0`, `cost_ms=48.451`, `cost_pct=0.0837`, pie `reason=exit`; `log.prev.log` 1.048.458 bytes / 6117 eventos y `log.log` 299.593 bytes / 1659 eventos, 0 líneas no reconocidas; 601 frames/10 s = 60,0 FPS (P50 16,66 / P95 17,87 ms); cabecera tras rotación con `rotated=size` e identidad en líneas separadas. |
| 8.8.1 detailed, rotación, cierre (`LOG5_881_20261217`) | PASS | 38,878 s, frame 1008, 9272 eventos, 1.488.259 bytes, `rotations=1`, `cost_pct=0.1117`, pie `reason=exit`, 60,0 FPS; `SAVE open_fd_read` de `global_save_data`, `pp.dat`, `local_profiles`, `activequests`; escritura de `activequests`, `global_save_data`, `nimble_persistence.json`. |
| Modos `normal` y `specialized` 12 s (`LOG4_NORM`, `LOG4_SPEC`) | PASS | Solo SAVE/WORLDKEYS/SESSION/WINDOW; sin JAVA/NATIVE/GUEST/RESOURCE/INPUT. |
| `specialized` 30 s (`LOG5_SPEC2`) | PASS | SAVE=12, STORE=11, RESOURCE=8, SESSION=4, WINDOW=3, WORLDKEYS=2, HTTP=2; sin JAVA/NATIVE/GUEST/INPUT. |
| `deep` + cierre (`LOG4_DEEP_20261217`) | PASS | Aviso por stdout; 554 eventos `NATIVE args` con entry/r0-r3/stack_args/lr; 40,137 s, `cost_pct=0.0473`; sin eventos `IMPORT` porque no se activó `[log] trace`. |
| Fallo inducido (`PVZ2_TEST_CRASH=1`, `LOG4_CRASH_20261217`) | PASS | `CRASH test_trigger`, `CRASH host_exception`, pie `reason=crash`, `write_errors=0`; minidump `crash_20261217_220055.dmp`; se conservan las líneas previas. |
| Copia de 10 llaves 8.8.1 (`WK10_881_20261217`) + `worldkeys_save_diff.py` | PASS (observación) | 37,44 s, 9002 eventos, `rotations=1`, `cost_pct=0.1167`, cierre limpio; diff antes/después: solo `+ nimble_persistence.json` (114 bytes); `pp.dat` solo lectura; no localiza el contador. |
| `log_inspect.py` sobre logs reales M0.8.54/M0.8.55 | PASS | Resume el log M0.8.54 (6847 eventos) y los rotados M0.8.55; filtros y export verificados. |
| `log_compare.py` arranque 13.5.2 vs 8.8.1 | PASS | Informe `REGISTROS DE PROJECTO/COMPARATIVA_LOGS_ARRANQUE_13.5.2_VS_8.8.1_M0.8.55.md` (6117 vs 6497 eventos; nombres nativos comunes con offsets distintos; solo-A/solo-B). |
| Instalación `JUGAR` / `JUGAR_8.8.1` | PASS | Exe `313d646c…`; backups `.pre-m0855.bak`; `VERSION.txt` actualizado en `JUGAR` y creado en `JUGAR_8.8.1`. |

Fallos corregidos: (1) `sanitize()` de cabecera eliminaba el salto de línea de `# identity` y pegaba `# details`; corregido en `append_header` y en `pvz2_event_log_identity`; (2) `log_compare.py` no incluía `session` en el diccionario comparado; corregido; (3) faltaba `tmp_path` en un test; corregido.

No verificado / límites: no se jugó Antiguo Egipto Día 6 en 8.8.1 ni se gastó una llave (perfil real intacto); contador de llaves de 8.8.1 sin localizar; sin trazado de ejecución nativa interna de 8.8.1; el coste medido es el tiempo de escritura del log, no el impacto total; GUI del Launcher no abierta.

## T-M0.8.57 (2026-12-18) — log de juego
- Build: `cmake --build build-win64 --config Release --target pvz2native` → OK.
- 8.8.1, copia `DESARROLLO\pruebas\GAMELOG_881_20261218` (partida 8.8.1 copiada, nunca la original): JUGAR → Aventura → isla de Egipto → Día 7 → 3 arrastres de semillas. Modo `detailed`, 240 s: `[trace] hooks: game=2`, 188 líneas `GAME` (p. ej. `Play_CamelPanel_Break object=ZombieCamel`, `Play_CabbagePult_Throw object=Plant`, `Play_UI_Game_Zombie_Alert`), 60,0 FPS (P50 16,6 ms), log.log 11,9 MB.
- Sondas previas en el mismo nivel: `0x68a600` 52 llamadas y `0xc416f8` 429, todas con nombres `Play_/Stop_/Set_`.
- 13.5.2, copia `MM_20261217`: sondas `0xd83960` (Play_Music_Opening_Splash, Play_UI_Game_Intro_Cam_Pan…) y `0x186abf0` (Play_Plant, Play_Dirt_Rise en la pantalla de selección); motor final hasta el mapa: 9 líneas GAME, 60 FPS, sin excepciones.
- Launcher: `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests -c Release` → ALL PASS (incluye diario_partida).
- No probado: sesión real desde la GUI del launcher (generación de diario_partida.log en uso real).

## T-M0.8.60 (2026-12-18)
- Build: cmake (VS2022) `--build build-win64 --config Release --target pvz2native` → OK.
- 8.8.1 `GAMELOG_881_20261218`, 60 s, `trace_hooks.txt` con 1 línea buena + 1 mala: `[trace] hooks: game=3`, `trace_hooks_file added=1 bad=1`, `trace_hooks_bad_line line=3`, 0 excepciones. No probado: hooks nuevos reales en nivel (aún no hay direcciones verificadas). No instalado en JUGAR.

## T-M0.8.61 / 0.3.3 Alfa — Ajustes del Launcher visibles y tasas libres (2026-12-18)

| Prueba | Resultado | Evidencia |
|---|---|---|
| Compilación Launcher | PASS | `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release` → 0 errores, 0 avisos; versión 0.3.3.0 |
| Tests Launcher | PASS | `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` → ALL PASS (45 PASS; incluye tasas rentables y grandes conservadas, cero resetea solo su campo, intercambio con tasas arbitrarias 500→100 / 10→900) |
| Captura Ajustes (build de trabajo, `--captura ... --pestana Ajustes`, `PVZ2PC_DATA_ROOT` temporal) | PASS | Se ve la tarjeta «Juego» completa (perfil, maximizada, pantalla completa, cursor, FPS, VSync, idioma) y debajo el inicio de «Intercambio local»; sin solapamiento |
| Captura Ajustes con el Launcher instalado (`D:\PVZ2PC\PVZ2PCNative\Launcher\App`) | PASS | Título «v0.3.3 Alfa»; misma vista correcta; exit 0 |
| Publicación e instalación | PASS | `dotnet publish Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release -r win-x64 --self-contained true` exit 0; App anterior en `App.pre-0.3.3-ajustes`; App nueva FileVersion 0.3.3.0 |

No verificado: escritura manual de los cuatro campos en la ventana real (lógica cubierta por tests; el manejador exige entero positivo); diseño en ventana maximizada 1600x900 (captura de 1204x761; el ScrollViewer muestra el resto); no se regeneró el paquete de PUBLICAR ni el instalador.


## T-M0.8.62 / 0.3.3 Alfa — edad una vez por cuenta y log v3 verificado (2026-12-18)

| Prueba | Resultado | Evidencia |
|---|---|---|
| Compilación motor | PASS | `cmake -S . -B build-win64` + `cmake --build build-win64 --config Release --target pvz2native` → 0 errores; `pvz2native.exe` 7.867.392 B SHA-256 `64cf2ae1a4a5039e15864a2fc34562705f5ac32778d001282fed2b0c7741236c` (primer build `c7dcb3b3…`; se añadió `VERIFY age_persist … ASK_ONCE` cuando falta el archivo y se recompiló, solo `nimble.cpp` + enlace). |
| Tests Python | PASS | `python3 -m pytest tools/tests -q` → `72 passed in 87.53s` (7 en `test_log_tools.py`). |
| Launcher build y tests | PASS | `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release` → 0 errores/0 avisos; `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` → `45 PASS`, `ALL PASS`. |
| Fallo controlado y modos | PASS | Copia `EDAD_M0862_20261218\CRASH`, `PVZ2_TEST_CRASH=1` con el exe final en `normal`, `specialized`, `detailed`: 11 eventos, 8 `VERIFY`, pie `reason=crash`, `seal=OK`; `log_verify.py` PASS en los tres. |
| A — perfil real con edad guardada | PASS | `A_real` (copia del userdata 8.8.1 real, `birthdate=1261090800`), sesión `8a068fd6`, 13.149 eventos, cierre `reason=exit` `write_errors=0`; captura frame 2100 = menú «Hola de nuevo… JUGAR» (sin pantalla de edad); `VERIFY age_persist … components=2 has_birthdate=1 result=REMEMBERED`; `SAVE write_nimble … components=2 age_birthdate=1`; 0 `setValue("birthdate")`; `log_verify.py` PASS. |
| B — cuenta nueva (sin `nimble_persistence.json`) | PASS | `B_nueva` (misma copia sin ese archivo), sesión `aab05a4c`, 22.585 eventos, cierre `reason=exit`; captura 2100 = «Dinos tu edad.» con 17, captura 2300 = menú; `VERIFY age_persist … components=0 has_birthdate=0 result=ASK_ONCE`; toque en CONTINUAR (frame 2203): `SAVE write_nimble … components=2 age_birthdate=1` y `VERIFY age_saved … value=stored result=OK`; archivo con `birthdate=1261090800`; 0 `setValue("birthdate")` en el registro; `log_verify.py` PASS. |
| B2 — segundo arranque de la misma copia | PASS | Sesión `dcd04d32`, 13.179 eventos, captura 2100 = menú directo; `VERIFY age_persist … REMEMBERED`; sin `setValue("birthdate")`; `log_verify.py` PASS. `log.prev.log` es la sesión B (otra sesión: el verificador no la enlaza). |
| C — rotación real (1 MB) | PASS | `C_rot` con `event_log_max_mb=1`, sesión `c6e263d1`: `log.prev.log` 1.048.644 B, seq 5367..11122, pie `reason=size events=11123 seal=OK`; `log.log` 380.649 B, seq 11123..13197, pie `reason=exit events=13197 seal=OK`; `log_verify.py` PASS. La primera parte rotada se pierde (solo se conserva `log.prev.log`), normal. |
| Log manipulado / truncado | PASS | `A_tampered.log` (un byte cambiado) → `seal=BAD`, exit 1; `A_truncated.log` (sin pie) → «falta el pie # end:», exit 1. |
| ZIP y instalador | PASS | Zip 24 entradas, `testzip() = None`, 62.460.312 B, SHA-256 `4d9b8160…696da3`. Instalador publicado 127.339.140 B, SHA-256 `4694fa3d…e1fe50`. `--instalar-en DESARROLLO\pruebas\INSTALADOR_0.3.3` exit 0; hashes de `JUGAR\pvz2native.exe` (`64cf2ae1…`) y del Launcher (`77200884…`) coinciden; `paquete.json` 0.3.3/M0.8.62; reinstalación exit 0 y conserva `Datos\prueba_reinstalacion.txt`. |
| Launcher instalado | PASS | `--captura` con el Launcher del instalador (datos en `INSTALADOR_0.3.3\Datos`): exit 0; captura muestra «v0.3.3 Alfa» y «Paquete 0.3.3 Alfa.». |
| Instalación en `JUGAR` / `JUGAR_8.8.1` | PASS | Ambos con SHA-256 `64cf2ae1…41236c`; backups `.pre-m0862.bak` de exe y `VERSION.txt`; `VERSION.txt` con M0.8.62. |

Limitaciones: no probado en otro PC ni instalación encima de 0.3.2 desde otro PC; 13.5.2 no se probó con M0.8.62 (pruebas in-game solo con 8.8.1); no se jugó un nivel en estas pruebas (solo arranque/menú/edad); no se probó el Launcher nuevo desde la GUI con una sesión real (solo captura e instalación desatendida); la partida real y el Launcher del usuario (PID 39224 / 33500) siguieron abiertos y no se tocaron; `Launcher\App` local no se sustituyó por estar el Launcher abierto.


## T-M0.8.63 / 0.3.4 Alfa — tienda: plantas premium con 100 gemas por el flujo original (2026-12-18)

| Prueba | Resultado | Evidencia |
|---|---|---|
| Compilación limpia del motor | PASS | `cmake --build build-win64 --config Release --target pvz2native` exit 0; `pvz2native.exe` 7.886.336 B SHA-256 `3b48b8b08d54429dc7fe0f5144ce852a0863b66a2a6736d8c1aeae970922ba11`; sin código de depuración (`PVZ2_STORE_DEBUG*`, `PVZ2_STORE_DUMP`, `make_plain_text_value` eliminados) |
| Tests Python | PASS | `python3 -m pytest tools/tests -q` → `72 passed in 81.50s` |
| Launcher build y tests | PASS | `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release` → 0 errores/0 avisos; `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` → `ALL PASS` |
| Precio nativo de `.g100` (D20/D21, catálogo vacío) | PASS | Schedule original sin cambios de plantas; `D21_orig_scroll/snapshot_frame_1480_readable.png`: al deslizar a la página de `.g100` las cartas muestran «100» gemas nativamente; las `.t5` de la página inicial siguen con COMPRAR |
| Por qué fallaba solo con SoftCurrency/SoftCost (D22/D23) | PASS (diagnóstico) | Con `SoftCurrency=gems`, `SoftCost=100`, `MaxPurchase=0` pero SKU `.t5`: «Confirmación de compra» no aparecía; clic en carta `.t5` daba «Error: servicio no disponible» (facturación). Las `.g100` sí mostraban 100 |
| Reescritura de sufijo SKU (D22/D25) | PASS | `catalog: rules=67 applied=99 changed=47 premium_refused=2 conflicts=0 table_guard=0 growth_skipped=0 unknown=0`; 38 claves de planta con precio; `patched MARKET_SCHEDULE.RTON in memory: 160948 -> 160948 bytes (slot 163840)`; `D25_all/snapshot_frame_1400_readable.png` muestra cartas premium con «100» gemas (Cactus/Hongo corregidos con préstamo de `Comment`) |
| Compra completa Lanzaguisantes de fuego (D23/D24) | PASS | `D23_buy/snapshot_frame_1520_readable.png`: diálogo nativo «Confirmación de compra / ¿Quieres comprar Lanzaguisantes de fuego?» con botón 100 gemas; `D24_confirm/snapshot_frame_1800_readable.png`: «Gracias por comprar Lanzaguisantes de fuego / Las plantas compradas con joyas no se comparten con todos los perfiles.»; gemas 219.992 → 219.892; `pp.dat` 0xD65 → 0xD67 |
| Persistencia tras reiniciar (D26) | PASS | Misma `userdata` de D24 copiada a `D26_persist`; carga `pp.dat` 0xD67; `D26_persist/snapshot_frame_1400_readable.png`: 219.892 gemas y Lanzaguisantes de fuego ya no aparece en la tienda (queda desbloqueada); el resto sigue comprable |
| Binario limpio final compra Jalapeño (D27) | PASS | `D27_clean`: mismo log de catálogo; `snapshot_frame_1800_readable.png`: «Gracias por comprar Jalapeño», gemas 219.992 → 219.892 en copia fresca |
| 13.5.2 arranque con binario final (`V1352_clean`) | PASS (sin navegar tienda) | `generated default catalog` 2136 productos/46 plantas; `changed=101 premium_refused=43 table_guard=0 growth_skipped=0`; 36 claves de planta; RTON 2178186→2178186 y 2178993→2178993; `snapshot_frame_1400_fbo1` con escena renderizada; 0 CRASH |
| Paquete 0.3.4 Alfa | PASS | Launcher single-file 64.990.966 B SHA-256 `80e5d6cfd1e2b9dee263530c23d2b4d9bfb5cd489a990ff19157b766b64bb4aa`; zip 24 entradas 62.472.954 B SHA-256 `2a051fedc614be373bcca2d324b69da58a452da1d21b7abe6e525572f79b183d`, `testzip() = None`; instalador 127.351.940 B SHA-256 `3689022161adcce9f60fd525b85d06ead99dd5ecfea9ede05e6f2968476c8092` |
| Instalador y Launcher instalado | PASS | `--instalar-en DESARROLLO\pruebas\INSTALADOR_0.3.4` exit 0; hashes de `JUGAR\pvz2native.exe` (`3b48b8b0…`) y Launcher (`80e5d6cf…`) coinciden; reinstalación exit 0 y conserva `Datos\prueba_reinstalacion.txt`; `--captura ... --pestana Ajustes` exit 0 y muestra «v0.3.4 Alfa» / «Paquete 0.3.4 Alfa.» |
| Instalación en `JUGAR` / `JUGAR_8.8.1` / `Launcher\App` | PASS | Exe M0.8.63 (`3b48b8b0…`) en ambos con backups `.pre-m0863.bak` de exe y `VERSION.txt`; `Launcher\App` 257 archivos versión 0.3.4.0, anterior en `App.pre-0.3.4`; no había procesos del Launcher/juego abiertos |

Limitaciones: solo se compraron dos plantas (Lanzaguisantes de fuego y Jalapeño); las demás se comprobaron por precio/LOG, no una a una; no se probó la compra de mentas (`.m100`) en pantalla; en 13.5.2 solo se comprobó arranque/render y el parcheo del catálogo, no la navegación a la tienda; no se probó en otro PC; el perfil real del usuario y el OBB no se modificaron.


## T-M0.8.64 / 0.3.5 Alfa — mods con imagen y Mod Menu como mod integrado (2026-12-18, noche)

| Prueba | Resultado | Evidencia |
|---|---|---|
| Compilación motor M0.8.64 | PASS | `cmake -S . -B build-win64` exit 0; `cmake --build build-win64 --config Release --target pvz2native` exit 0; exe 7.915.008 B SHA-256 `6ef0a3a0022151498747c1300d95ff08211157fb337238c9babad00f5a5f0ab8` |
| Compilación Launcher 0.3.5 | PASS | `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release` → 0 errores, 0 avisos |
| Pruebas Launcher | PASS | `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` → ALL PASS (incluye tarjetas con imagen, fallback `icon.png`, rechazo de `../` y builtin incorrecto) |
| Pruebas Python | PASS | `python3 -m pytest tools/tests -q` → 76 passed |
| Arnés de recursos (`mod_menu_resources`) | PASS | `test_mod_menu_resources.exe` → 16 PASS: cola de monedas/gemas, mezcla, cancelar, mod desactivado no aplica, aplicar solo monedas conserva gemas, copia idéntica al original, segundo apply sin petición no hace nada, aplicar ambas, una copia por apply, petición ilegible rechazada sin tocar `pp.dat`, `pp.dat` sin clave de gemas rechazado intacto |
| Aplicación real en copia 8.8.1 (`E1_modmenu`) | PASS | Petición `set_coins=99999999 set_gems=99999999`; antes `c=230272 g=219992`, después `c=99999999 g=99999999`; copia `pp.dat.bak-modmenu-20261219-002545`; petición borrada; log `SAVE write_pp source="mod_menu" result=OK`; stderr 566 B de avisos `SharedNotificationManagerRequired`, sin CRASH |
| Panel Mod Menu en juego (capturas) | PASS | `E3_modmenu_snap`/`tab0_snap_view.png`: RECURSOS muestra saldos reales 230.272 / 219.992, botones MONEDAS/GEMAS 99.999.999, aviso de cantidad enorme gastable y filas PENDIENTE; `tab1_snap_small.png`: GAMEPLAY con SALTAR NIVEL, PASAR DE UN GOLPE, WORLD KEYS CLASSIC y MUMMY MEMORY (PENDIENTE/PESTANA 6) |
| Launcher aislado con Mods | PASS | `PVZ2PC_DATA_ROOT=...\launcher_data --captura ...\launcher_mods.png --pestana Mods` exit 0; la captura muestra la tarjeta «Mod Menu» con icono, «1 mod · 0 activos», casilla «Activar», y `Mods\mod-menu\{mod.json,icon.png}` extraídos; LEEME nuevo |
| Paquete 0.3.5 Alfa | PASS | Launcher single-file 65.027.082 B SHA-256 `1602ae69bf98ef1f328a8bc571d246147916523f24c7aedb0216ef2697a33a56`; zip 24 entradas 62.197.857 B SHA-256 `1f163b1017c6e82d7df68a40bb9c2140ed10ee3ebef9786496e451247ac302ab`, `testzip=None`; instalador 127.076.996 B SHA-256 `c5248a76a392108308663fbfbe05651c6832b02120c5c828713a7efa50bb695e` |
| Instalador desatendido | PASS | `Instalar_PvZ2PCNative_0.3.5-alfa.exe --instalar-en DESARROLLO\pruebas\INSTALADOR_0.3.5` exit 0; hashes de `JUGAR\pvz2native.exe` (`6ef0a3a0…`) y Launcher (`1602ae69…`) coinciden; `paquete.json` 0.3.5/M0.8.64 |
| Instalación local | PASS (parcial) | Motor M0.8.64 (`6ef0a3a0…`) en `JUGAR` y `JUGAR_8.8.1` con backups `.pre-m0864.bak` de exe y `VERSION.txt`; `Launcher\App` no se sustituyó porque el Launcher PID 41788 estaba abierto: la 0.3.5 quedó en `Launcher\App_0.3.5` y `Launcher\Actualizar_Launcher_0.3.5.cmd` |

Limitaciones: los cheats de gameplay (soles infinitos, plantas instantáneas, cero soles de coste, saltar nivel, pasar de un golpe el juego y el contenido de mods) no están implementados; el panel los muestra como PENDIENTE porque no hay hooks verificados y no se simula éxito. Los botones del panel se probaron mediante el arnés de `mod_menu_resources` (cola/aplicación), no con un clic real de ratón en la ventana de prueba (los mensajes `PostMessage` no llegaron a SDL en el entorno de prueba). No se probó 13.5.2 con M0.8.64 ni otro PC; el perfil real, el OBB y el juego/Launcher en ejecución no se tocaron.


## T-HOTFIX-0.3.5 — 2026-12-19: intercambio local y reparación de saldos

| Prueba | Resultado | Evidencia |
|---|---|---|
| Lectura de saldos RTON `0x20` | PASS | `SaveExchange` lee `c=1.345.477.139`, `g=99.999.999`; test «exchange reads int32 balances written by the game» |
| Rechazo de resultado > int32 max | PASS | test «exchange rejects a result above int32 max without changes»; `pp.dat` intacto |
| Rechazo de saldo negativo | PASS | test «exchange rejects a negative balance without changes»; `pp.dat` intacto |
| Tasas enormes limitadas | PASS | test «large positive rates are clamped to int32 max» |
| Reparación en copia | PASS | `tools/repair_pp_balances.py` sobre `REPAIR_PP_20261219/pp_copy.dat`: `c=1.345.477.139`, `g=-1.539.387.569 → 99.999.999`, copia `.bak-repair-*` |
| Reparación perfil real «Jugador 1» | PASS | `pp.dat` real: `c=1.345.477.139`, `g=99.999.999`; copia `pp.dat.bak-repair-20261219-005005`; juego cerrado durante el cambio |
| Launcher 0.3.5 corregido | PASS | `dotnet build` 0 errores/0 avisos; tests ALL PASS; `App_0.3.5` DLL `471c258d…`; single-file `b7e6c4af…` |
| Instalador 0.3.5 corregido | PASS | `Instalar_PvZ2PCNative_0.3.5-alfa.exe --instalar-en DESARROLLO\pruebas\INSTALADOR_0.3.5_FIX` exit 0; Launcher instalado `b7e6c4af…`; motor `6ef0a3a0…` |

Limitación: no se abrió el juego tras reparar el perfil real para ver las gemas en pantalla; el archivo se verificó con el lector de `repair_pp_balances.py`. El Launcher local se cerró y `Launcher\App` ya es la 0.3.5 corregida (DLL `471c258d…`, copia anterior `App.pre-0.3.5`).

## T-FASE3-2026-12-19 — Tienda en copia desechable (M0.8.65)

| Prueba | Resultado | Evidencia |
|---|---|---|
| Migración catálogo v1→v2 | PASS | log `legacy catalog migrated to v2: OK`; backup `store_catalog.ini.pre-v2.bak` |
| Conteo y balance | PASS | `rules=152 applied=168 changed=42 kept=114 premium_refused=0 conflicts=12 table_guard=0 growth_skipped=0 unknown=0`; `40 real-money converted (coins=20 gems=20; 50.0%/50.0%)` |
| RTON tamaño | PASS | `160948 -> 160928 bytes (slot 163840)` |
| Precios nativos en tienda | PASS | Recursos: 4 Gaunt. 20 gemas, 16 75, 36 150, combustible 30; Lotes: Antiguo Egipto 20/100 gemas |
| Precios convertidos variados | PASS | Catálogo: plantas 10000–15000 monedas o 100–130 gemas; coin packs 20–800 gemas; gem packs 2000–180000 monedas |
| Partida real intacta | PASS | hash `18c59571…` sin cambios |
| Cierre limpio | PASS | `[exit] ... (saves) -- closing` |
| Suite Python | PASS | `92 passed, 14 subtests passed` (130,42 s) |
| Compra de artículo convertido (Hongo) | NO VERIFICADO | Botón COMPRAR no respondió a clic inyectado en esta sesión; mecanismo validado en FASE 1 |

Limitación: la compra efectiva de un artículo convertido y la persistencia posterior no se verificaron en esta sesión por problemas de inyección de clic en el botón COMPRAR de la pestaña Plantas. Pendiente para la siguiente iteración.
## M0.8.66 — Dynamic analysis tools

- Build: compile-msvc.bat → exit 0, SHA-256 e6d28c5ca51ce96dcbbbe8e6248fea57055f44cadb2725188c254ed46eeb739d
- Python tests: 92 passed + 14 subtests (pre-existing test_scan_auto_known_store.py hangs due to missing tools/elf/scan_auto.py path)

## M0.8.67 — Event log deduplication and repeat counters

- Build: `compile-msvc.bat` → exit 0, SHA-256 `4C6DD1CB9677B3B630CCEDD602D2D4637984560D285B043C7913B63AFC67D3D5`.
- Python tests: `python -m unittest discover -s tools/tests` → Ran 84 tests, OK.

## Actualizador del Launcher (pruebas aisladas) — 2026-12-19

Entorno de prueba (no tocó la instalación habitual):
- A (v0.3.5): `D:\PVZ2PC\test update\A` (ejecutable publicado).
- B (v0.3.6): `D:\PVZ2PC\test update\B` (ejecutable publicado).
- Datos aislados: `D:\PVZ2PC\test update\dataA` (variable `PVZ2PC_DATA_ROOT`).

Resultados:
- PASS: auto-actualización end-to-end (A -> B) mediante `--self-update-test`: el script esperó al cierre del proceso, copió el ejecutable, arrancó el nuevo y el hash de A pasó a ser el de B.
- PASS: hash final de A coincide con B (`dbb5f12260671e73759f69acb761dfb1b41b43bfd7e9a34945dc2b7c10c12790`).
- PASS: tests automatizados del launcher (`dotnet run` del proyecto de tests) — 90+ checks, `ALL PASS`, incluyendo validación de candidato, hash y generación del script con rutas con espacios.
- PASS: build Release del launcher con 0 advertencias y 0 errores.
- PASS: validación de identidad rechaza archivos que no son el launcher (cabecera MZ ausente o identidad desconocida).
- NO PROBADO: descarga web/GitHub de extremo a extremo (no hay URL autorizada configurada por el usuario).
- NO PROBADO: búsqueda completa por todos los discos y su cancelación en la UI.
- NO PROBADO: inyección de fallos (permisos, archivo corrupto a mitad, reinicio fallido) — la lógica de copia con reintento y restauración desde `.bak` está implementada, pero no se forzó.
- Instalación habitual (`D:\PVZ2PC\JUGAR`, perfiles, partidas, logs): no modificada.


## T-MISION-MAESTRA-2026-12-19 — Distribución 0.3.6-alfa definitiva y GitHub oficial

| Prueba | Resultado | Evidencia |
|---|---|---|
| Compilación motor `pvz2native` (M0.8.67) | PASS | `compile-msvc.bat` exit 0; SHA-256 `7561fafd29100c606ea61676bdf031196d543abaa5a94384d1dfab39b32cde38` |
| Compilación Launcher Release + publish self-contained | PASS | 0 errores / 0 advertencias; SHA-256 `aa6a7a4824e7e83f554ac0699e1a7136e18a400b9495229d4dd90a5a4d71b45e` |
| Tests unitarios Launcher (incl. `GitHubUpdater`) | PASS | `dotnet run` Release → `ALL PASS` (exit 0) |
| Tests unitarios Python | PASS | `python -m unittest discover -s tools/tests` → `Ran 84 tests in 0.875s — OK` |
| Dependencias PE (`dumpbin /dependents`) | PASS | `z.dll`, `MSVCP140.dll`, `VCRUNTIME140.dll`, `VCRUNTIME140_1.dll` presentes en `JUGAR\` |
| Backup mirror `GERARD13AJ/PvZ-2-RE` | PASS | `git fsck --full` sin errores; asset SHA-256 coincide con `digest` |
| Instalación limpia desde cero | PASS | `Instalar_PvZ2PCNative_0.3.6-alfa.exe --instalar-en DESARROLLO\pruebas\INSTALADOR_0.3.6_DEFINITIVO` exit 0 |
| Verificación de manifiesto instalado | PASS | `MANIFIESTO_SHA256.json`: 28/28 archivos coinciden (0 discrepancias) |
| Actualización encima conserva `Datos\` | PASS | `Datos\prueba_conservacion.txt` intacto tras reinstalar (exit 0) |
| Capturas Launcher instalado (`Inicio`/`Ajustes`/`Mods`) | PASS | `--captura` exit 0 en las 3 pestañas; muestra `v0.3.6 Alfa` y selector de canal |
| Verificación PE motor + `M0.8.67` + `herramientas/*.py` | PASS | PE x64 (`0x8664`), `M0.8.67 (build m0867)` y `repeat_flood` presentes, 4 scripts compilan |
| Auditoría cero código fuente en `GERARD13AJ/PvZ2PCNative` | PASS | 27 archivos públicos (docs, capturas, licencias, manifest); 0 `.c/.cpp/.h/.cs/.csproj/.sln/.obb/.so/.apk` |
| Prueba física en PC antiguo/modesto (padre) | PENDIENTE | Sin acceso físico a ese equipo en esta sesión |
| Eliminación de `GERARD13AJ/PvZ-2-RE` | PENDIENTE APROBACIÓN | Requiere aprobación explícita del usuario (y permiso `delete_repo` / eliminación manual en GitHub) |

## T-UPDATE-2026-12-20 — Separación Launcher/instalador oficial y verificación de procedencia

Ámbito aislado: `D:\PVZ2PC\DESARROLLO\pruebas\FIX_UPDATE_20261220`; binarios reales de `D:\PVZ2PC\PUBLICAR` copiados o leídos sin modificarlos. Logs completos en `D:\PVZ2PC\DESARROLLO\pruebas\FIX_UPDATE_20261220\logs\`.

| Prueba | Resultado | Evidencia |
|---|---|---|
| Compilación Launcher Release | PASS | `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release --no-incremental` → 0 advertencias, 0 errores, exit 0 |
| Tests unitarios Launcher (incl. sección 17) | PASS | `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` → `ALL PASS`, exit 0 |
| Publicación aislada single-file win-x64 | PASS | `dotnet publish ... -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -p:DebugType=None -p:DebugSymbols=false -o ...\launcher_publish` exit 0; 140.280.968 B; SHA-256 `a4f4f1def2f8057b90f1896f0a2ccf14be3910106ea83a7fd5f7ef1a6e02fdb8` |
| Matriz real de clasificación/verificación (arnés) | PASS | 26 comprobaciones `PASS`, `HARNESS ALL PASS`: Launcher 0.3.7/0.3.8, Instalador 0.3.7/0.3.8, modificado mismo tamaño, añadido 1 byte, EXE desconocido, hash/tamaño/versión incorrectos, Launcher como instalador |
| Selección manual instalador oficial 0.3.8 sobre paquete 0.3.7 aislado | PASS | Mismo pipeline que el botón manual vía `--update-file-test`: `INSTALLER_STAGED`, `TRUST_STATUS=Verified` (catálogo), hash `8600df5f…`; instalado Launcher `2268b7a1…`, motor `eb4e2c95…`, `z.dll` `58a5c811…`; `Launcher.bak` y script eliminados; 5 marcadores de `Datos` intactos |
| Selección manual instalador oficial 0.3.7 sobre paquete 0.3.7 aislado | PASS | `INSTALLER_STAGED`, `TRUST_STATUS=Verified` (catálogo), hash `5ac0e26b…`; Launcher instalado `d9c8a1e3…`, versión 0.3.7; 5 marcadores de `Datos` intactos |
| EXE modificado (instalador 0.3.8, mismo tamaño, 1 byte alterado) | PASS | Rechazado exit 2, `TRUST_STATUS=HashMismatch`, `RESULT=REJECTED`; Launcher del paquete sin cambios; sin staging ni rollback; marcadores intactos |
| EXE desconocido (notepad.exe renombrado como instalador) | PASS | Rechazado exit 1, `KIND=Unknown`, `RESULT=REJECTED`; Launcher del paquete sin cambios; marcadores intactos |
| Identidad incorrecta | PASS | Launcher 0.3.8 renombrado como instalador se clasifica como Launcher (`KIND=Launcher`, `LAUNCHER_STAGED`) y sigue autoactualización; `VerifyInstallerFile` rechaza identidad Launcher para instalador y el EXE desconocido se rechaza por identidad |
| Launcher 0.3.7 y Launcher 0.3.8 como Launcher | PASS | Ambos `KIND=Launcher`, `RESULT=LAUNCHER_STAGED`; Launcher final `d9c8a1e3…` y `2268b7a1…` respectivamente; 5 marcadores de `Datos` intactos en cada caso |
| Conservación de Datos/partidas/perfiles/mods/configs/logs | PASS | En los 7 casos aislados (A–G) permanecen intactos: `Datos\marca_datos.txt`, `Datos\Profiles\perfil_prueba\save.dat`, `Datos\Mods\mod_prueba\mod.json`, `Datos\Sessions\log_prueba.log`, `Datos\config.ini` |
| Copias de seguridad y rollback | PASS | `Launcher.bak` se crea antes de instalar y se elimina tras éxito; rollback restaura Launcher si el instalador falla; el script reintenta hasta 4 veces el instalador ya verificado ante bloqueo transitorio antes de rollback |
| Integración completa repetida | PASS | `powershell.exe -NoProfile -ExecutionPolicy Bypass -File ...\run_integration.ps1` → `RESULT: ALL PASS`, exit 0 en dos ejecuciones consecutivas (20 comprobaciones cada una) |
| GitHub / PUBLICAR / instalación real | PASS (sin cambios) | No se publicó nada en GitHub; no se modificaron Releases ni `D:\PVZ2PC\PUBLICAR`; no se tocó la instalación real ni las partidas; solo procesos de prueba propios cerrados |
| Clic real de ratón/teclado en la ventana WPF | NO PROBADO | La selección manual se demostró invocando el mismo pipeline de clasificación, verificación y staging usado por el botón de selección manual (`--update-file-test`), sin automatizar el diálogo WPF |
| Descarga real de extremo a extremo desde GitHub de 0.3.8 | NO PROBADO | 0.3.8 no está publicada en GitHub; la lógica de asset exacto, digest y versión se validó con pruebas unitarias y JSON simulado |

Hashes de binarios usados: Launcher 0.3.7 `d9c8a1e3fc13c4c464e2cabd5b689d2cc8b6d11ddeabe792d8118e7b67e9d1eb`; Launcher 0.3.8 `2268b7a1ea05f0cde2afa0ade148e4bb6d972c4b0e9090fac56b7894e7d07409`; Instalador 0.3.7 `5ac0e26bfb9faecd159769020e4a9bf9f504629cd94b405c8376e3284e508c3c` (203.744.392 B); Instalador 0.3.8 `8600df5f3f5f76ae5a988c5780b9a4a9c7468cdacbeed463cd2e2d0f091f28d2` (201.737.352 B).

## T-UPDATE-2026-12-21 — Fase 1: auditoría del sistema de actualizaciones del Launcher

Ámbito aislado: `D:\PVZ2PC\DESARROLLO\pruebas\FASE1_SCRIPT_TEST` (paquetes simulados; instalador y launcher simulados con un stub local). No se tocó `D:\PVZ2PC\PUBLICAR`, GitHub, ni ninguna instalación real.

| Prueba | Resultado | Evidencia |
|---|---|---|
| Compilación Launcher Release | PASS | `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release --no-incremental` → 0 advertencias, 0 errores, exit 0 |
| Tests unitarios Launcher (sección 18 nueva) | PASS | `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` → `ALL PASS`, exit 0 |
| Catálogo de confianza con instalador 0.3.9 | PASS | hash `20191df231c1b84ddc05d36e2c0dbbf3bb218717aa8337177196e9ef14c71563`, 201.548.936 B |
| Notas de Release con dos hashes (zip + instalador) | PASS | se elige el hash de la línea del instalador; digest distinto → rechazado por conflicto; cuerpo ambiguo sin nombre → rechazado |
| Rechazo de versión anterior (instalador 0.3.8 y Launcher 0.3.8 reales sobre 0.3.9) | PASS | motivo «anterior a la instalada (0.3.9-alfa)»; el Launcher 0.3.9 real se acepta |
| Script de actualización real ejecutado (escenario OK) | PASS | `cmd /c apply_installer_update.cmd` exit 0; `update_result.txt`=OK; `installed_ok.txt` presente; `Launcher.bak`, `JUGAR.bak`, marcador, instalador y script eliminados; `Datos\partida.dat` intacto |
| Script de actualización real ejecutado (instalador falla tras romper Launcher y JUGAR) | PASS | exit 1; `update_result.txt`=FAIL; `Launcher` y `JUGAR` restaurados desde backup (sin `installed_ok.txt`); backups, marcador y script eliminados; `Datos` intacto |
| Integración del script (20 comprobaciones) | PASS | `powershell.exe -NoProfile -ExecutionPolicy Bypass -File run_script_test.ps1` → `SCRIPT TEST ALL PASS`, exit 0; log en `FASE1_SCRIPT_TEST\script_test.log` |
| Recuperación de actualización interrumpida (marcador antiguo, resultado OK/FAIL) | PASS | `UpdateRecovery.RecoverOnStartup`: marcador reciente no toca nada; marcador antiguo limpia backups y avisa; OK/FAIL se muestran una vez |
| Diálogo WPF de actualización (clic real) | NO PROBADO | la UI no se abrió en esta sesión; los cambios están cubiertos por tests y por la ejecución real del script generado |
| Descarga real desde GitHub Releases y corte de luz a mitad de instalación | NO PROBADO | no hay Release nueva publicada; el corte de luz a mitad de extracción requiere reejecutar el instalador |

## T-UPDATE-2026-12-22 — Fases 1.5, 2 y 3: actualizador, Ajustes y perfiles/FPS

Ámbito: solo código fuente y pruebas locales. No se tocó GitHub, `D:\PVZ2PC\PUBLICAR`, ninguna instalación real ni las partidas del usuario.

| Prueba | Resultado | Evidencia |
|---|---|---|
| Revisión FASE 1.5 del actualizador (clasificación, SHA-256, x64, tamaño, versión, downgrade, rollback, Datos, recuperación, resultado único) | PASS (revisión + tests) | Código revisado; pruebas de catálogo/confianza, downgrade, scripts y recuperación en la sección 18; nueva prueba de descarga interrumpida (sección 20) |
| Descarga cancelada no deja `.part` ni instalador final | PASS | `GitHubUpdater.DownloadAndVerifyInstallerAsync` con flujo HTTP interrumpido → excepción capturada y `Directory.GetFiles(staging).Length == 0` (sección 20) |
| Autoactualización con fallo de backup reabre el Launcher actual | PASS (script) | `BuildUpdaterScript` contiene `echo backup_failed & start "" "%CURRENT%"`; probado en test unitario |
| Compilación Launcher Release | PASS | `dotnet build Launcher/Pvz2Pc.Launcher/Pvz2Pc.Launcher.csproj -c Release --nologo -v:minimal` → 0 advertencias, 0 errores, exit 0 |
| Tests unitarios | PASS | `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` → `ALL PASS`, exit 0 |
| Ultra + 60/120/144 FPS, Alto + 144, Medio + 120, Bajo + 60, Muy bajo + 144 | PASS | Cada combinación conserva perfil y FPS (`profile=... fps=...`), sección 1-3 |
| Cambiar FPS no cambia el perfil ni genera Personalizado | PASS | Ultra con 30/60/120/144 FPS sigue Ultra; Personalizado solo aparece al cambiar un valor gráfico (sección 3-4) |
| Cinco perfiles con gráficos distintos | PASS | 5 firmas distintas de VSync/maximizada/pantalla completa/maximize_after_boot/tamaño (sección 5) |
| Persistencia y compatibilidad de estados antiguos | PASS | JSON round-trip Ultra+144; legado Alto/Ultra/Bajo/Muy bajo conserva gráficos y FPS sin migración destructiva (sección 8-9) |
| `config.ini` recibe los valores correctos | PASS | Ultra+144 → `fps_limit = 144`, `vsync = 1`, `maximized = 1`, sin `width/height`; Alto+144 → `width = 1920`, `height = 1080`, `maximize_after_boot = 1`, `fps_limit = 144`, `resource_overlay`, log y fastmem (sección 10) |
| Catálogo de Ajustes cubre todas las propiedades visibles de `GameSettings` | PASS | 13 entradas / 8 categorías; `ActiveDataMod` es campo heredado sin uso ni UI; `missing=` vacío (sección 19) |
| Buscador encuentra todos los ajustes | PASS | 13/13 por título; búsquedas por palabras clave (`fps 144`, `monedas`, `cursor`, `perfil`, `vsync`, `maximizada`, `pantalla completa`, `fastmem`, `idioma`, `registro detallado`, `canal beta`, `motor registrado`, `carpeta datos`), sin tildes ni mayúsculas; consulta desconocida → 0 (sección 19) |
| Captura local de la nueva pestaña Ajustes | PASS (vista básica) | `--captura --pestana Ajustes` con `PVZ2PC_DATA_ROOT` temporal, exit 0; imagen revisada: buscador, 8 categorías, resumen de valores actuales y tarjeta de Gráficos. Con `state.json` temporal Ultra+144: resumen «Perfil gráfico: Ultra · Límite de FPS: 144», `SAVED_PROFILE=Ultra SAVED_FPS=144` |
| Clic real en categorías/buscador y cambio de combos en la ventana WPF | NO PROBADO | la captura muestra la vista inicial; la lógica de búsqueda y perfiles está cubierta por tests, pero no se automatizó el clic real |
| Descarga real desde GitHub, instalador auténtico, corte de luz y PC antiguo | NO PROBADO | requieren autorización/Release o hardware no disponible; no se inventa que estén superadas |
| GitHub / PUBLICAR / instalación real / datos del usuario | PASS (sin cambios) | No se publicó nada, no se modificó GitHub ni `D:\PVZ2PC\PUBLICAR`, no se instaló ni ejecutó el juego sobre datos reales; las capturas usaron una carpeta temporal borrada al terminar |

## 2026-12-22 — M0.8.69 (build m0869), exe SHA-256 f07eea5c8c8424604f84804a7e6716710b853a2139fc1666d76a9154d904819a
- Motor: `cmake --build build-win64 --config Release --target pvz2native` -> correcto.
- Launcher: `dotnet build Launcher/Pvz2Pc.Launcher -c Release` -> 0 advertencias, 0 errores.
- `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests -c Release` -> 199 PASS, ALL PASS. Con `PVZ2_TEST_OBB` y
  `PVZ2_TEST_MUMMY_REFERENCE`, los 3 niveles son idénticos byte a byte a `tools/build_mummy_memory.py`.
- `python -m pytest -q tools` -> 105 passed.
- Mummy Memory Día 7 (copia desechable de la partida, toques por script): PASS entra sin bloqueo, camellos por oleadas,
  las cartas giran, las parejas se destruyen, derrota y REINTENTAR. NO PROBADO: victoria, Días 16 y 23, el interruptor
  del launcher pulsado a mano en un arranque real.
- Pruebas nativas de event_log/crash: no repetidas tras M0.8.69.

## 2026-12-22 — 0.3.10-alfa (motor M0.8.69, exe SHA-256 8b8645d7cfc68b8226f131ebfa60b3a0c10b9532b4eafb01a4dc50ea4123ab1f)
- Mummy Memory Día 7 completo, jugado a mano por el usuario en una copia desechable: PASS, `evt=LevelWon`, 52 `ZombieKilled`,
  vuelta al mapa; 52-60 FPS en este PC. Antes de corregirlo, el nivel corto dejaba siempre 1 carta de 13.
- `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests -c Release` (con OBB y referencia): 205 PASS, ALL PASS.
- `python -m pytest -q tools/tests`: 105 passed. Nativas `event_log_tests` y `crash_handler_tests`: PASS.
- Instalador `Instalar_PvZ2PCNative_0.3.10-alfa.exe` (203785354 B, 955e340cca03bdec16f469749a361ae8b1c6efa7d99465581a83e29e41a230a5):
  `--instalar-en` limpio, reinstalación y actualización desde 0.3.7, exit 0; 29 archivos iguales al manifiesto; `Datos` conservado.
- Launcher instalado, `--captura --pestana "World Keys"` con datos aislados: exit 0, muestra v0.3.10 Alfa.
- NO PROBADO: Días 16 y 23, el interruptor pulsado a mano en un arranque real, y la actualización real desde GitHub.


## T-M0.8.70 - Mundos en vivo, tienda y memoria (2026-12-22, copia desechable, 13.5.2)
| Prueba | Resultado | Evidencia |
|---|---|---|
| Abrir Mares Piratas, Tiempos Modernos y Salvaje Oeste sin reiniciar | PASS | `opened live by the game's own unlock` (105, 114, 106); animacion y dialogo originales; Tiempos Modernos muestra el Dia 1 |
| Mapa de mundos ya en pantalla | LIMITACION | El candado sigue hasta salir y volver a entrar |
| Persistencia tras cerrar y reiniciar | PASS | `keys=7 unlocked=4/11`; pp.dat lo escribio el juego |
| Botones de F8 con raton para abrir mundos | NOT TESTED | Se uso el gancho de prueba, que llama a la misma funcion |
| `--worldkeys-selftest` | PASS | 21 comprobaciones, 0 fallos |
| Tienda: pestanas | PASS | Las 7 cargan |
| Tienda: compra con monedas | PASS | 7420 -> 6420; semillas de Bumeran 7 -> 12 |
| Tienda: producto de dinero real | PASS (rechazado) | Mensaje original "servicio no disponible", sin cierre |
| Memoria residente tras arrancar | PASS | 2597 MB -> 1009 MB (1 medicion de cada; mismo guardado) |
| onSurfaceCreated | INFO | 8,0-8,6 s antes, 7,5 s despues (1 medicion) |
| FPS en el portatil, sesion larga con M0.8.70, 8.8.1 con M0.8.70 | NOT TESTED | |
| Cierre de la prueba PID 54908 | SIN EXPLICAR | Termino a los 41 s, a la vez que el comando que la lanzo; sin volcado ni registro de Windows. No se repitio en los 2 arranques siguientes |
### Publicación 0.3.10-alfa con M0.8.70 (2026-12-22)
- Instalación limpia y actualización desde el instalador 0.3.7: exit 0, 29 ficheros coinciden con el manifiesto, `Datos` conservados: PASS.
- 8.8.1 arranca (57 FPS estable, 689 MB) y cierra bien: PASS. 13.5.2 con Mummy Memory: entra en el Día 7, 665 MB en el menú: PASS.
- Un arranque terminó a los 4 s porque se pulsó la X de la ventana (`WINDOW close`): no es un fallo.
- NOT TESTED: actualización desde GitHub con el launcher instalado, FPS en el portátil, Días 16 y 23.

## T-M0.8.71 - World Keys en el mapa, icono y carga lenta (2026-12-22, copias desechables)
| Prueba | Resultado | Evidencia |
|---|---|---|
| Imágenes y letra originales leídas del OBB 13.5.2 | PASS | 4 imágenes con CRC correcto + fuente; 0,1-1,4 s |
| Contador en el mapa, comparado con la captura 07 de 8.8.1 | PASS | Misma llave, letra y sitio; aparece a la vez que las gemas |
| VISTA PREVIA > USAR LLAVE (Pantano del Jurásico) | PASS | 5 -> 4 llaves, ventana cerrada, animación original, `result=OK` |
| Igual con ventana 1284x761 (Edad Oscura) | PASS | 4 -> 3 llaves |
| Soltar fuera del botón / cerrar con la X | PASS | No gasta llave |
| 0 llaves | PASS | Contador 0, texto original, sin botón |
| Persistencia tras cerrar y reiniciar | PASS | `unlocked=8/11`; la animación del candado se repite una vez |
| Límite de carga bajado (700 M, onSurfaceCreated usa 805 M) | FAIL antes, PASS ahora | Antes `did NOT return` y negro; ahora llega al menú y al mapa |
| Freno final del límite (100 M) | PASS | Para a los 16 avisos |
| 8.8.1 con M0.8.71 | PASS (arranque) | 61 FPS, llega a la pantalla de edad; no se siguió: hay que aceptar el acuerdo de EA |
| `--worldkeys-selftest` | PASS | 21 comprobaciones, 0 fallos |
| `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests -c Release` | PASS | 203 PASS, ALL PASS |
| Instalador con carga de prueba | PASS (compila) | Icono presente en los 3 EXE; no se ejecutó |
| Un arranque de 13.5.2 terminó solo en el fotograma 1 | SIN EXPLICAR | Sin error en el registro de Windows ni en el log; no se repitió en los 7 arranques siguientes |
| Otros idiomas del botón, portátil, partida real | NOT TESTED | |

## M0.8.71 (revisión b) — botón USAR LLAVE — 2026-12-22 (copia de la partida del usuario, toques por script)
| Prueba | Resultado | Notas |
|---|---|---|
| Reproducir «no está la opción» (motor anterior) | NO REPRODUCIDO | VISTA PREVIA, tocar la isla, ventana grande, y sus gestos exactos tras salir de un nivel: el botón sale |
| Llaves dadas en el mismo arranque, ventana 1936x1048 (motor nuevo) | PASS | Piratas, Oeste y Cuevas: `USE_KEY_SHOWN` y `button_drawn` sin error |
| USAR LLAVE en Cuevas congeladas | PASS | 10 -> 9 llaves, `original unlock played` |
| `--worldkeys-selftest` | PASS | 21 comprobaciones, 0 fallos |
| Tras GANAR un nivel (lo que hizo el usuario), ratón real | NOT TESTED | |
| `JUGAR_PRUEBA.bat` abierto por el usuario | FAIL antes, PASS ahora | Ruta de AppData -> ruta de D:; comprobado desde la terminal, fuera de la app |

## M0.8.71 (revisión c) — fundido del contador — 2026-12-22 (copia desechable; entrar y salir de Cuevas congeladas 1)
| Prueba | Resultado | Notas |
|---|---|---|
| Entrar en un nivel | FAIL antes (captura del usuario), PASS ahora | La llave se desvanece con la barra; en blanco no se ve |
| Volver al mapa | PASS | La llave sale a la vez que las gemas |
| USAR LLAVE con ratón real, partida del usuario | PASS | 10 -> 8; `future` y `dino` abiertos; nivel de `future` ganado |
| `--worldkeys-selftest` | PASS | 21 comprobaciones, 0 fallos |

## M0.8.72 — arrastre, rueda, teclado, mando y registro — 2026-12-23 (copia desechable de la partida del usuario)
| Prueba | Resultado | Notas |
|---|---|---|
| Arrastre del usuario en el almanaque, soltando en el mismo fotograma | FAIL antes (2 de 2 vuelve arriba), PASS ahora | Los gestos exactos de su registro; cuadrícula y ficha de planta |
| Primer intento (separar solo por lotes) | FAIL | El juego pide toques dos veces por fotograma |
| Rueda en almanaque, ficha de planta y mapa | PASS | Enviada por la herramienta de prueba, no con una rueda física |
| Puntero por teclado: abrir una planta y volver | PASS | Teclas simuladas por la herramienta de prueba |
| Mando | PASS solo con mando virtual de SDL | Ningún mando real probado |
| Registro: ventanas con nombre y fotogramas resumidos | PASS | `AdaptorAlmanacTabbedDialog` apuntado; 34 líneas de fotograma en vez de ~2000 |
| `pvz2native.exe --controls-selftest` | PASS | 18 comprobaciones, 0 fallos |
| `--worldkeys-selftest` | PASS | 21 comprobaciones, 0 fallos |
| Mummy Memory Días 8 y 9 | NO PROBADO | |

## M0.8.73 — trucos del menú de mods — 2026-12-23 (copia desechable, 13.5.2, Cuevas congeladas Días 1 a 4)
| Prueba | Resultado | Notas |
|---|---|---|
| Referencia sin truco | 9 golpes por zombi básico | 190 de vida, 25 por guisante |
| Pasar de un golpe | PASS | 190 -> 0 con el primer daño |
| Saltar nivel a mitad (Día 1) | PASS | Cayeron básicos, conos y cubos; entregó la planta nueva |
| Saltar nivel (Día 2) | PASS | 46 zombis en 42 fotogramas; saco de monedas |
| Saltar nivel pedido antes de empezar (Día 3, cinta) | PASS | No tocó a los zombis de la presentación; 89 zombis |
| Saltar nivel con el botón del panel (Día 4) | PASS | 59 zombis |
| Coste cero y sin recarga | PASS | 8 plantas de 100 seguidas con 50 soles; al apagar vuelven precio y espera |
| Soles infinitos | PASS | 9990 en la barra; una planta normal resta 100 |
| `--controls-selftest` / `--worldkeys-selftest` | PASS | 18 y 21 comprobaciones |
| Zomboss, Mummy Memory, minijuegos, 8.8.1 | NO PROBADO | En 8.8.1 el código no se activa |

## M0.8.74 — rueda dentro de un nivel — 2026-12-23 (copia desechable, 13.5.2)
| Prueba | Resultado | Notas |
|---|---|---|
| Antes del arreglo, Día 3, ficha cogida y rueda | FALLO reproducido | Plantó el lanzaguisantes |
| Día 5 (cinta), ficha cogida y rueda; luego clic | PASS | La rueda no planta; el clic sí |
| Día 4 (con selector), girasol cogido y rueda; luego clic | PASS | Soles 50 -> 50 con la rueda, 0 tras el clic |
| Rueda en el selector de plantas y en el mapa | PASS | Siguen desplazando |
| Nivel 4 saltado con el menú, tras reiniciar | PASS | Seguía ganado y el 5 abierto |
| `--controls-selftest` / `--worldkeys-selftest` | PASS | 21 y 21 comprobaciones |
| Mando real; 8.8.1 | NO PROBADO | |

## M0.8.75 y viabilidad del último mundo — 2026-12-23 (copia desechable, 13.5.2, dos niveles propios por hot-package)
| Prueba | Resultado | Notas |
|---|---|---|
| Saltar nivel con bobsleigh, sin plantas | PASS | 25 zombis, bolsa de monedas |
| Saltar nivel con el bobsleigh ya en el césped (2 veces) | PASS | El barrido tardío no llegó a dispararse: ese caso exacto no se ha vuelto a reproducir |
| Nivel propio en el jardín (`TutorialStage`, `ModernStage`) | PASS | Cinta con 12 plantas del primer juego; 7 oleadas |
| Zombis: periódico, futbolista, zomboni, bobsleigh, catapulta, globo, Gargantúa | PASS | Todos salieron en la lista del tablero |
| Nivel propio ganado: premio y siguiente nivel abierto | PASS | |
| Zomboss (`zombossmech_modern_future`) en el jardín | PASS parcial | Aparece, ataca e invoca; no se jugó hasta vencerlo |
| Mundo nuevo en el mapa, llave 11, chile negro, dibujos nuevos | NO PROBADO | |
| `--controls-selftest` / `--worldkeys-selftest` | PASS | 21 y 21 comprobaciones |

## 2026-12-23 - Launcher 0.3.11 + motor M0.8.75

- Motor (`cmake --build build-win64 --config Release --target pvz2native`): `--controls-selftest` 21/21 y `--worldkeys-selftest` 21/21 PASS. SHA-256 `0701472a5778ae7dc94b818da2ddb2db07154da60947c285c629340a854d4fb7`.
- `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/... -c Release`: primero 2 FAIL (version escrita a mano), corregidas; repetido 202 PASS, 0 FAIL.
- Launcher abierto con el acceso directo: ventana 0.3.11, icono propio, motor M0.8.75 registrado y elegido en `Jugador 1`: PASS.
- NOT TESTED: boton JUGAR del launcher con este motor (el perfil no tiene partida de 13.5.2).

## M0.8.76 — «La grieta» — 2026-12-23 (copia desechable, 13.5.2, 960x540, atlas de 768)
| Prueba | Resultado | Notas |
|---|---|---|
| Isla propia al final del mapa, sin el portal | PASS | Dibujo y silueta propios |
| Un solo chile negro; Tiempos modernos sigue con 5 rojos | PASS | Egipto, 2 rojos y 3 huecos |
| Nombre, ventana REVISAR y rótulos en español | PASS | Solo español; en otros idiomas faltan los textos |
| Entrar en un nivel llamado `twister1` | FAIL | El toque no hace nada; corregido con nombres del paquete |
| Días 1 a 4: entrar, premio y nivel siguiente | PASS | Ganados con «Saltar nivel», no plantando |
| Día 5, jefe: entra y aparece el Zomboss | PASS parcial | No se jugó hasta vencerlo; es el robot del 2 |
| Cerrar y volver a abrir: 4/5 y día 5 abierto | PASS | |
| `--controls-selftest` / `--worldkeys-selftest` | PASS | 21 y 21 comprobaciones |
| Atlas de 1536, partida al quitar el mundo, dificultad real de los niveles, 8.8.1 con este motor | NO PROBADO | |

## M0.8.77 — «Los orígenes» — 2026-12-23 (copia desechable, 13.5.2, 1365x768)
| Prueba | Resultado | Notas |
|---|---|---|
| Nombre, 1 chile de 5, 32 días en la ficha y en el mapa | PASS | La ficha «Este mundo contiene» sale sin plantas |
| Días 1, 3, 5, 6, 16, 21, 27 y 32: entran y se juegan | PASS | Un día de cada escenario; 5 y 6 ganados con «Saltar nivel», no plantando |
| Los otros 24 días | NO PROBADO | Salen del mismo generador |
| Los 9 zombis del primer juego | PASS parcial | Vistos juntos; no se comprobó el lanzamiento del diablillo ni periódico y futbolista |
| Cámara: jardín sin deformar y sin casa repetida | PASS | Solo en 16:9 |
| Zona infinita: aparece, se abre, Dave habla, cartas, nivel 1 y pantalla del 2 | PASS | Nivel 1 ganado con «Saltar nivel»; se abrió tras el día 6 en una variante de prueba |
| Zona infinita: abrirse al ganar el día 16 | NO PROBADO | Mismo mecanismo que la variante |
| Zona infinita: salir y volver a entrar | PASS | |
| Jefe, día 32 | PASS parcial | Aparece el Zomboss del 2; no se jugó hasta vencerlo. Una silueta blanca de zombi sin explicar |
| `length_error` (el fallo de la pantalla blanca) | PASS | 0 en todas las partidas de esta tanda |
| Archivos entregados en `PROBAR_GRIETA`, con la partida desechable | PASS | Arranca, abre el mapa y el día 3; la partida de la carpeta, misma huella antes y después |
| `--controls-selftest` / `--worldkeys-selftest` | PASS | 21 y 21 comprobaciones |
| `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/... -c Release` | PASS | ALL PASS |
| Otros idiomas, 4:3 y 16:10, dificultad real, 8.8.1 con este motor | NO PROBADO | En otro idioma la zona infinita se quedaría en la mesa de cartas |

## M0.8.78 — «Los orígenes» — 2026-12-23 (copia desechable, 13.5.2, 1365x768)
| Prueba | Resultado | Notas |
|---|---|---|
| Jefe, día 32: entrada, saltos, portales, misiles, congelado | PASS | Nivel abierto en el hueco del día 3 |
| Jefe vencido: se rompe, bolsa, monedas y vuelta al mapa | PASS | Con la vida bajada a 700 por fase solo en la prueba; con la real (13000) NO PROBADO |
| Jefe: embestida y cada estado de daño por separado | NO PROBADO | |
| Jefe en las filas de arriba | PASS parcial | La cabeza se sale de la pantalla |
| Niebla de 3 y 5 columnas; antorcha; día sin niebla después | PASS | 4 columnas NO PROBADO |
| Nombres nuevos `twister1–32`: mapa, progreso, días 2 y 3, jefe | PASS | Los demás días NO PROBADO con este nombre |
| Misiones de expansión, abiertas en el juego | NO PROBADO | Comprobado solo que ya no se sustituyen sus archivos |
| Textos en inglés: mapa, zona infinita, Dave | PASS | fr, de, it y pt-br generados, NO PROBADO en el juego |
| Archivos entregados en `PROBAR_GRIETA`, con la partida desechable | PASS | Partida de la carpeta: misma huella antes y después |
| `--controls-selftest` / `--worldkeys-selftest <carpeta>` | PASS | 21 y 21 comprobaciones |
| `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/... -c Release` | PASS | ALL PASS |
| Dificultad real, 4:3 y 16:10, 8.8.1 con este motor | NO PROBADO | |

## 2026-12-23 — M0.8.80 (13.5.2, disposable save)
| Check | Result | Evidence |
|---|---|---|
| Engine build | PASS | VS CMake, `--build build-win64 --config Release --target pvz2native` |
| `pvz2native.exe --controls-selftest` / `--worldkeys-selftest <dir>` | PASS | 21/0 and 21/0 |
| `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/... -c Release` | PASS | ALL PASS (before the "already open" fix, which has no test) |
| Data and obb build, `tools/build_last_world.py` | PASS | 50 data files, 5 pictures; same data after the rton_write fix |
| `rton_write.py --selftest` on two real saves and twister32 | PASS | 3 OK |
| Day 32: bungees take three plants, van on the board, pots eaten, only our song | PASS | seen and in the log |
| Test profile, rehearsal on a copy with the launcher's own code | PASS | index loads, files validated by SHA-256, other profiles kept |
| Test profile, real launcher index | PASS | 32 files of other profiles unchanged |
| Launcher settings from the user's terminal: world map, day 27 | PASS | day 27 opens (state 5) with 25 pots, ~60 fps |
| JUGAR_PRUEBAS.bat opens with the PRUEBAS save | PASS | log paths |
| Pressing JUGAR in the launcher window with PRUEBAS | NOT TESTED | blocked until restart by a dead process, PID 31104 |
| Pot stays after a bungee; boss hit in all five lanes; pause/retry; victory with real health; ice block; zombie costumes; days 28-31 to the end; tunes in other levels | NOT TESTED | the user will try them |

## M0.8.81 y launcher 0.3.12 — 2026-12-23
| Check | Result | Evidence |
|---|---|---|
| `pvz2native.exe --controls-selftest` / `--worldkeys-selftest` | PASS | 21/0 y 21/0 |
| Launcher tests (0.3.12) | PASS | ALL PASS |
| Perfil PRUEBAS en el índice de D: | PASS | captura del launcher y validación con su propio código; 7426 archivos de otros perfiles sin cambios |
| Forma de la cruz en la cuesta | PASS (simulación) | la misma fórmula pintada sobre la foto del usuario sigue las baldosas |
| Cruz y planta en la mano dentro del juego | NOT TESTED | construido, esperando la prueba del usuario |
| JUGAR con el perfil PRUEBAS | NOT TESTED | esperando la prueba del usuario |

## M0.8.82 — 2026-12-23
| Check | Result | Evidence |
|---|---|---|
| Motor x64 Release | PASS | `comp.sh`, código 0 |
| `--controls-selftest` | PASS | 21 comprobaciones, 0 fallos |
| `--worldkeys-selftest` | PASS | 21 comprobaciones, 0 fallos |
| Datos y paquete de Los orígenes | PASS | `build_last_world.py`, código 0: 50 datos, 10 zombis, 40 plantas, 6 céspedes |
| Instrucciones de los ganchos nuevos | PASS | 5 de 5 iguales en `libPVZ2.so` 13.5.2 |
| Causa de la música doble | PASS | registro del usuario: `Play_Music_World result=OK` al entrar en el nivel |
| Pantalla de elegir, una sola música, cámara, chiles y tamaños dentro del juego | NOT TESTED | lo prueba el usuario |

## M0.8.83 — 2026-12-23
| Check | Result | Evidence |
|---|---|---|
| Motor x64 Release | PASS | `comp.sh`, código 0 |
| `--controls-selftest` / `--worldkeys-selftest` | PASS | 21 y 21 comprobaciones, 0 fallos |
| Datos y paquete de Los orígenes | PASS | `build_last_world.py`, código 0 |
| Instrucciones de los ganchos de la cámara | PASS | 4 de 4 iguales en `libPVZ2.so` 13.5.2 |
| Los seis dibujos en la vista final de la calle | PASS | mirados fuera del juego, sin estirar |
| Viaje de la cámara dentro del juego | NOT TESTED | lo prueba el usuario |

## M0.8.84 — 2026-12-23
| Check | Result | Evidence |
|---|---|---|
| Motor x64 Release | PASS | `cmake --build build-win64 --config Release --target pvz2native`, código 0; EXE SHA-256 empieza por `a06dbdcb859fabc9` |
| `--controls-selftest` / `--worldkeys-selftest` | PASS | 21 y 21 comprobaciones, 0 fallos |
| Instrucciones de las funciones y ganchos | PASS | 105 palabras, 0 distintas en `libPVZ2.so` 13.5.2 |
| Datos de Los orígenes | PASS | `build_last_world.py`, código 0; solo cambian los textos del candado |
| Mummy Memory: cartas pares | PASS (cálculo) | días 7, 16 y 23: 52, 74 y 108; el 52 coincide con los 52 `ZombieKilled` del día ganado |
| Candado, trucos en directo y Mummy Memory 16/23 dentro del juego | NOT TESTED | lo prueba el usuario |

## M0.8.85 — 2026-12-24
| Check | Result | Evidence |
|---|---|---|
| Motor x64 Release | PASS | `cmake --build build-win64 --config Release --target pvz2native`, código 0; EXE SHA-256 empieza por `7fa13d412b8dcfae` |
| `--controls-selftest` / `--worldkeys-selftest` | PASS | 21 y 21 comprobaciones, 0 fallos |
| Instrucciones de los ganchos y funciones de los minijuegos | PASS | 6 bloques de 6 palabras, 0 distintos en `libPVZ2.so` 13.5.2 |
| Paquete con los minijuegos | PASS | comparado archivo a archivo con el original: 5219 archivos, 20 cambiados y 33 renombrados, todos los esperados |
| Referencias de los 18 niveles, el menú y la pantalla de modos | PASS | todas las `RTID` y los textos nuevos existen; los paquetes `tool_projectile_bowlingbulb*` son los del nivel original |
| Perfil PRUEBAS | PASS | `install_test_profile.py`: DONE, partida conservada, 7426 archivos de otros perfiles sin cambios |
| Botón, menú, los 13 grupos, ganar un nivel y volver, dentro del juego | NOT TESTED | lo prueba el usuario |
## M0.8.86 — 2026-12-24
| Check | Result | Evidence |
|---|---|---|
| Motor x64 Release | PASS | `cmake --build build-win64 --config Release --target pvz2native`, código 0; EXE SHA-256 empieza por `5d28268b0fde09d3` |
| `--controls-selftest` / `--worldkeys-selftest` | PASS | 24 y 21 comprobaciones, 0 fallos; 3 nuevas: la rueda sube una lista que ocupa la mitad de abajo |
| Instrucciones de los ganchos y cambios de código | PASS | 240 palabras y textos de 4 módulos, 0 distintos en `libPVZ2.so` 13.5.2; los 9 cambios, desensamblados |
| M0.8.85, prueba del usuario | PARTIAL | el menú de minijuegos abre y vuelve; primer nivel de jarrones ganado; bolera pasable. Fallos: saltar nivel, rueda, precio del rábano, plantas `classic_*` a la vista, cuadro rosa del martillo |
| Todo lo de M0.8.86 dentro del juego | NOT TESTED | lo prueba el usuario |

## M0.8.87 — 2026-12-24
| Check | Result | Evidence |
|---|---|---|
| Motor x64 Release | PASS | `cmake --build build-win64 --config Release --target pvz2native`, código 0; EXE SHA-256 empieza por `dbb628d3c575d7d9` |
| `--controls-selftest` / `--worldkeys-selftest` | PASS | 24 y 21 comprobaciones, 0 fallos |
| Instrucciones de los ganchos y cambios de código | PASS | 247 palabras y textos de 4 módulos, 0 distintos en `libPVZ2.so` 13.5.2 |
| Dibujos de la isla cerrada | PASS | mirados fuera del juego, compuestos sobre una captura del mapa, en español y alemán; 41 líneas en `patches.txt` |
| Textos | PASS | los seis `lawnstrings` se vuelven a escribir idénticos antes del cambio; solo cambia una entrada en cada uno |
| Isla, contador y trucos dentro del juego | NOT TESTED | lo prueba el usuario |

## M0.8.88 — 2026-12-24
| Check | Result | Evidence |
|---|---|---|
| Plantar por zonas en M0.8.87 | FAIL | captura del usuario: Egipto día 11, girasoles sobre lápidas |
| Sentido de la respuesta de 0xcc9df8 | PASS | código de la función y llamadas del juego en 0x7b2ffc y 0x7b34d4: 0 = no se puede |
| Motor x64 Release | PASS | código 0; EXE SHA-256 empieza por `8ec6b01d8d27197e` |
| `--controls-selftest` / `--worldkeys-selftest` | PASS | 24 y 21 comprobaciones, 0 fallos |
| Instrucciones de los ganchos | PASS | 247 palabras, 0 distintas |
| Plantar por zonas dentro del juego | PASS | probado por el usuario el 2026-12-24; nutrientes por zonas, solo en parte |

## Launcher 0.3.13 y 0.3.14 — 2026-12-24
| Check | Result | Evidence |
|---|---|---|
| Autopruebas del motor reconstruido | PASS | controles 24, World Keys 21, 247 palabras y 0 distintas |
| Instalador 0.3.13 de cero, sobre 0.3.7 y sobre 0.3.10 | PASS | código 0, 29 archivos con su SHA-256, `Datos` conservado |
| 0.3.7 → 0.3.13 con el botón, desde la publicación real | PASS | launcher, motor y `paquete.json` nuevos, `Datos` conservado |
| 0.3.10 → 0.3.13 con el botón | FAIL | «El archivo no es un ejecutable (.exe)»; la versión anterior queda intacta |
| Descarga completa de un instalador real, código anterior | FAIL | el mismo mensaje, reproducido en la prueba nueva |
| Pruebas del launcher 0.3.14 con su instalador real | PASS | 208 PASS, 0 FAIL |
| Instalador 0.3.14 de cero, sobre 0.3.13 y sobre 0.3.10 | PASS | código 0, 29 archivos con su SHA-256, `Datos` conservado |
| Actualizar con el botón desde 0.3.14 a una versión posterior real | NOT TESTED | no existe todavía una versión posterior publicada |
| Abrir el juego con el paquete público limpio | NOT TESTED | lo prueba el usuario |
| 0.3.7 → 0.3.14 con el botón, desde la publicación real | FAIL | motor nuevo pero launcher 0.3.7 y `Launcher.bak`; intermitente (con 0.3.10 y 0.3.13 llegó a ir bien) |
| Instalador 0.3.14 sobre esa copia a medias | PASS | ver la salida: código 0, 29 archivos con su SHA-256, `Datos` conservado |
| Página, 8 capturas y enlace de descarga | PASS | HTTP 200; instalador de 204231818 bytes |

## Launcher 0.3.15 — 2026-12-24
| Check | Result | Evidence |
|---|---|---|
| Pruebas del launcher, con la creación real del mundo entero | PASS | `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests -c Release`: 228 PASS, 0 FAIL |
| Constructor congelado, dos veces | PASS | datos y copia del juego idénticos |
| Instalador con el launcher bloqueado 12 s | PASS | esperó y terminó con código 0 (primera compilación de 0.3.15) |
| Instalador final de cero y sobre la primera 0.3.15 | PASS | código 0, 35 archivos con su SHA-256 |
| Dos juegos abiertos a la vez | NOT TESTED | construido, espera la prueba del usuario |
| Botón «Crear el mundo» pulsado en el launcher, y entrar en el mundo | NOT TESTED | construido, espera la prueba del usuario |
| Demo oficial de Steam frente al juego completo | PASS | `main.pak`: 3195 archivos comunes, 3193 iguales; los 2 distintos no se usan; `bass.dll` idéntico |
| Mundo entero creado solo con la demo | PASS | datos y copia del juego idénticos byte a byte a los creados con el juego completo |
| Instalador con «Extras de PC Native» (sha `3828015d…`): pruebas del launcher | PASS | 232 PASS, 0 FAIL, con `PVZ2_TEST_INSTALLER` |
| El mismo, instalado en una carpeta aislada | PASS | código 0, 35 archivos con su SHA-256; ningún archivo del juego dentro |
| Página de extras e Inicio, con los extras encendidos y apagados | PASS | fotos con `--captura`, datos aislados, revisadas a ojo |
| Pulsar los interruptores en el launcher y jugar al original con una partida que ya usó los extras | NOT TESTED | construido, espera la prueba del usuario |
| Instalador 0.3.15 (sha `3828015d…`) sobre una copia aislada de 0.3.14 con partidas inventadas | PASS | código 0; `Datos` idéntico byte a byte; el resto idéntico al paquete nuevo |
| Cartel con nombre y versión, y un instalador real con la versión estropeada | PASS | `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests -c Release` con `PVZ2_TEST_INSTALLER`: 239 PASS, 0 FAIL; cartel revisado a ojo |
| Botón de actualizar 0.3.14 → 0.3.15 desde GitHub | NOT TESTED | solo se puede probar cuando 0.3.15 esté publicada |
| Instalador 0.3.15 final (sha `4c4e4576…`): pruebas, instalación aislada y encima de 0.3.14 | PASS | 239 PASS, 0 FAIL; código 0; `Datos` idéntico; programa idéntico al paquete |
| Datos de Los orígenes (M0.8.89): 40 plantas con hoja de niveles, nombre, textos y fondo en seis idiomas | PASS | comprobado leyendo los archivos generados; el constructor empaquetado da lo mismo que el de Python |
| Reparto de Mummy Memory: 20 000 partidas simuladas de cada nivel | PASS | `pvz2native_mummy_cards_tests`: ninguna carta sin pareja (54, 74 y 108 cartas) |
| Jugar el tejado, ver fichas, fondos y mapa nuevos; Mummy Memory hasta el final | NOT TESTED | construido, espera la prueba del usuario |
| Instalador 0.3.15 con motor M0.8.89 (sha `421a0999…`): pruebas del launcher e instalación aislada encima de otra | PASS | 239 PASS, 0 FAIL; código 0; programa idéntico al paquete |
| Nutrientes de Los orígenes, primera tanda | NOT TESTED | datos generados y leídos otra vez con los números pedidos; en el juego, espera la prueba del usuario |
| Instalador 0.3.15 con la primera tanda de nutrientes (sha `3c47a021…`) | PASS | 239 PASS, 0 FAIL; instalación aislada con código 0 e idéntica al paquete; el constructor empaquetado da los mismos datos que el de Python |
| Los orígenes: guisantralladora, melancoseta, espadaña y mazorca cañón | NOT TESTED | constructor con código 0, 52 archivos, comprobación de datos OK, números y textos leídos otra vez, dibujos revisados en una hoja; en el juego, espera la prueba del usuario |
| Motor M0.8.90: nenúfar, maceta y carnívora reparten nutriente; `--controls-selftest` y `--worldkeys-selftest` | PASS solo lo automático | compila sin errores; 24 y 21 comprobaciones, 0 fallos. La de las llaves salió con código 2 la primera vez porque se lanzó sin su carpeta de usar y tirar; repetida con `--worldkeys-selftest <carpeta vacía>`, código 0. El reparto en el juego, NOT TESTED: espera al usuario |
| Instalador 0.3.15 con motor M0.8.90 y 44 plantas (sha `10f55485…`) | PASS | 239 PASS, 0 FAIL; instalación aislada con código 0 e idéntica al paquete; el constructor empaquetado da los mismos datos que el de Python |
| Motor M0.8.91, plantas que se quedan mejoradas: datos de las seis, zona infinita sin cartas secretas, `--controls-selftest` y `--worldkeys-selftest <carpeta vacía>` | PASS solo lo automático | mundo creado con código 0; números leídos de vuelta como se querían; 24 y 21 comprobaciones, 0 fallos. El cambio de planta dentro del juego, NOT TESTED: espera al usuario |
| Instalador 0.3.15 con motor M0.8.91 y plantas que se quedan mejoradas (sha `11d97e72…`) | PASS | 239 PASS, 0 FAIL; instalación aislada con código 0 e idéntica al paquete; el constructor empaquetado da los mismos datos que el de Python |
| Motor M0.8.92, papapum e hipnoseta: compilación, mundo creado de nuevo, textos en seis idiomas, `--controls-selftest` y `--worldkeys-selftest <carpeta vacía>` | PASS solo lo automático | mundo con código 0, 52 archivos; 12 textos en cada idioma; 24 y 21 comprobaciones, 0 fallos. Las papapums de alrededor y el Zombistein dentro del juego, NOT TESTED: esperan al usuario |
| Motor M0.8.93, nutriente de diez plantas más: compilación, mundo creado de nuevo, números y textos leídos de vuelta, zona infinita sin cartas secretas, `--controls-selftest` y `--worldkeys-selftest <carpeta vacía>` | PASS solo lo automático | mundo con código 0, 52 archivos; 24 y 21 comprobaciones, 0 fallos. Todo lo que pasa dentro del juego, NOT TESTED: espera al usuario |
| Instalador 0.3.15 con motor M0.8.93 y doce plantas más con nutriente (sha `3805ff78…`) | PASS | 239 PASS, 0 FAIL; instalación aislada con código 0 e idéntica al paquete; el constructor empaquetado da los mismos datos que el de Python |
| Motor M0.8.94, petaseta y seta congelada con nutriente: compilación, 59 palabras de código comprobadas contra el juego, mundo creado de nuevo, fotogramas y órdenes de las dos animaciones, números y textos leídos de vuelta, `--controls-selftest` y `--worldkeys-selftest <carpeta vacía>` | PASS solo lo automático | mundo con código 0, 52 archivos; petaseta espera del fotograma 20 al 64 y para en el 65, congelada del 18 al 62 y suelta el hielo en el 63; 24 y 21 comprobaciones, 0 fallos. Dentro del juego, NOT TESTED: espera al usuario |
| Instalador 0.3.15 con motor M0.8.94, petaseta y seta congelada (sha `5f5b28b7…`) | PASS | 239 PASS, 0 FAIL; instalación aislada con código 0; el constructor empaquetado da los mismos datos que el de Python y crea el paquete del juego completo, y dentro de él las dos animaciones paran y sueltan sus órdenes donde toca |
- 2026-12-24, M0.8.95 (el mundo infinito): CONSTRUIDO, NO PROBADO EN EL JUEGO, espera al usuario. 119 palabras de código y 47 ganchos comparados con libPVZ2.so 13.5.2, 0 distintas. Datos de los dos modos (solo PvZ 2 y con Los orígenes): 220 rondas, textos en 6 idiomas, 11 llaves, OK. Isla propia en la copia del paquete: no pisa ninguna imagen y la hoja queda igual. Constructor empaquetado `--infinite`: salida idéntica a la de Python. `--controls-selftest` 24/0, `--worldkeys-selftest` 21/0. Launcher e instalador: 245 PASS, 0 FAIL; instalación aislada, código 0 e idéntica. Instalador 0.3.15 sha256 `b81ba19a974b1e514a223d8baf8d4acedbd600dcd868f0989f9dffaa8d5c1015`. Sin publicar.
- 2026-12-24, M0.8.95, prueba del usuario: Los orígenes sale en el mapa; la isla del mundo infinito, NO (FAIL). Arreglo en M0.8.96: CONSTRUIDO, NO PROBADO EN EL JUEGO, espera al usuario. 122 palabras de código y 48 ganchos comparados con libPVZ2.so 13.5.2, 0 distintas; datos de los dos modos OK; `--controls-selftest` 24/0, `--worldkeys-selftest <carpeta vacía>` 21/0. Launcher e instalador: 245 PASS, 0 FAIL; instalación aislada con código 0 y el motor nuevo dentro. Instalador 0.3.15 sha256 `549452536e24495926344c0e62d15469acbc5123505ce0e9fab93a47c15ff9be`. Sin publicar.
- 2026-12-24, prueba del usuario con M0.8.95: ninguna evolución ni efecto de los nutrientes de Los orígenes (FAIL), y dos zombis de bandera por horda (FAIL). Todo lo que se dio por construido en los apartados M0.8.90 a M0.8.94 de `first_food.cpp` no funcionaba. Arreglo en M0.8.97: CONSTRUIDO, NO PROBADO EN EL JUEGO, espera al usuario. 122 palabras de código y 48 ganchos, 0 distintas; `--controls-selftest` 24/0, `--worldkeys-selftest` 21/0; launcher e instalador 245 PASS, 0 FAIL; instalación aislada con código 0. Instalador 0.3.15 sha256 `34fc77436617b93eff4bf17d1c7fd1f0298978b3096ad2c8f29b7b3c311d1622`. Sin publicar.
- 2026-12-24, prueba del usuario con M0.8.97: el nutriente del girasol funciona (PASS); la nuez no cambia (FAIL); la isla del mundo infinito no responde (FAIL). Arreglo y dibujos en M0.8.98: CONSTRUIDO, NO PROBADO EN EL JUEGO, espera al usuario. 125 palabras de código y 48 ganchos, 0 distintas; `--controls-selftest` 24/0, `--worldkeys-selftest <carpeta vacía>` 21/0; mundo completo con copia del paquete hecho por el constructor empaquetado: datos, 220 rondas, evoluciones y sus cinco dibujos dentro del paquete, OK; launcher e instalador 245 PASS, 0 FAIL; instalación aislada con código 0. Dibujos aprobados por el usuario sobre la hoja de comparación. Instalador 0.3.15 sha256 `1448c9771a683df3baa1683c96dfa14e201109b9b9dced0e882c3e5c61d0ba19`. Sin publicar.

## 2026-12-24 - M0.8.99 (game never opened; built, waiting for the user's test)

- `PVZ2_JNI_PROBE=1 pvz2native.exe` (constructors only, this PC): libPVZ2.so 13009.8 / 12982.0 ms before, 7145.0 / 6718.3 ms after.
- `PVZ2_JIT_DUMP`, old against new: 147,6xx common blocks, none of another size; in 9000 of them disassembled the only
  differences are addresses (17085 instructions, 0 of another kind).
- controls selftest PASS 24/0, worldkeys selftest PASS 21/0, code fingerprints 137 words and 55 hooks, 0 different,
  packed builder `--infinite` rc 0 and data check INF OK.

- Installer of M0.8.99: `Instalar_PvZ2PCNative_0.3.15-alfa.exe` sha256 `b6a88391b8a2bf4e976131fa94fb3623024c0de84433d1fb6cfd69872c879fe7`; launcher and installer tests 245 PASS, rc 0; installed in an isolated folder, rc 0. Unpublished, not installed for the user (their launcher was open).

## 2026-12-24 - M0.9.0 (game never opened by the agent; built, waiting for the user's test)

- controls 24/0, worldkeys 21/0, code fingerprints 0 different, builder --infinite and full world rc 0, launcher and installer tests 245 PASS, isolated install rc 0. Installer sha256 2b656c0553d2db36b7e3f206b6df615c98c5e3cc326fbbaf6bf753f157dea2df. Unpublished.
- From the user's own session with M0.8.99: constructors 6758.0 ms; the infinite chooser was given 210 plants of 210.

- Launcher fix (recovery engine) rebuilt: 0.3.15 installer sha256 02cffeab0568e460053566e43b3d2753e31507bee2f3b3a7d0d5f2ca39db02b8 ; results in the release script: tests rc 0 246  PASS.

## 2026-12-25 - M0.9.1 (game never opened; built, waiting for the user's test)

- controls selftest PASS 24/0, worldkeys selftest PASS 21/0; ConstructorMundo.exe nuevo rc 0 (274 data files, 75 pictures, 10 zombies / 44 plants / 6 lawns in juego.obb, `--infinite` rc 0); ClassicCob 1800/1950 and ActionSplashDamage 1800/1950 in the world data; `songs.txt` maps Banana events to coblaunch.wav or silence; launcher tests ALL PASS rc 0; isolated install rc 0 (engine M0.9.1, ConstructorMundo sha256 6350808c5a31c130047c4359f4ba483d6338ecaedc7980e784ee2d40a383ae40).
- Package 0.3.15-alfa: zip sha256 d2d6aecf221896f215a6d87511d831050e64ef8e3fd02b7f92a35bc317c34b7d (87860657 B), installer sha256 aa8e7f615872af50731294c92581101180b221fa76ff1cd0a16d8cfb9e5f6aa5 (227759242 B), engine M0.9.1. Delivered to PROBAR_GRIETA. Release v0.3.15-alfa is a DRAFT, unpublished. Not tested in the game.
- Publication: release `v0.3.15-alfa` published as pre-release at 2026-12-25T00:04:53Z; tag `v0.3.15-alfa` at public commit `5ef0317`; Releases API lists it first with digest sha256:aa8e7f61…; download URL and the 3 new raw screenshots return HTTP 206; launcher tests with `PVZ2_TEST_INSTALLER=Instalar_PvZ2PCNative_0.3.15-alfa.exe` ALL PASS rc 0 (251 PASS). Real user installation not updated yet (launcher and game still open). Still NOT TESTED in the game by the user.
- Real user installation updated on 2026-12-25 01:16: installer --instalar-en rc 0; engine M0.9.1, launcher 0.3.15-alfa, z.dll and ConstructorMundo hashes match the package. New world data copied: 448 files hash-equal to the verified build, plus 3 Mummy Memory levels kept (451 files); juego.obb unchanged (sha256 eb05b23…). Game not opened by the agent; waiting for the user's test (maceta, Mazorca Canon).

## 2026-12-25 - M0.9.2 (game never opened; built, waiting for the user's test)

- Hypno-shroom of Los orígenes: the fed Zombistein is now `classic_gargantuar_friend` (EatDPS 1500, its smash damage) so it bites zombies to death; without food the bitten plant brings a `classic_dancer` and 5 `classic_backupdancer` around it, one each 12 frames; the biter is still hypnotised. NOT TESTED in the game.
- controls selftest PASS 24/0; worldkeys selftest PASS 21/0; full world build rc 0: 274 data files, 75 pictures, 12 zombies / 44 plants / 6 lawns in juego.obb (sha256 8847914a…); `zombietypes.rton` sha256 2305180a… equal in build, PROBAR_GRIETA and real install; launcher tests ALL PASS rc 0 (`dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release`).
- Engine M0.9.2 (build m0902) sha256 3dcb8087b8e763052c4636199f8738c6a2fc5f30412e74dc473943775908a82d, z.dll c8ca2ba0b43eff89a4bb0886d31266415633ed55d48f69b0c2d1ead6f7c8bf6b. Delivered to PROBAR_GRIETA (engine, z.dll, VERSION/LEEME, mod_hotpackage, origenes.obb). Real install updated with the game and launcher closed; backup `DESARROLLO\Backups\mod_hotpackage_real_pre_m0902_20261225`; 451 files (448 + egypt7/16/23).
- Not published: no commit, no release; launcher stays 0.3.15-alfa.

## 2026-12-25 - M0.9.3 (game never opened; built, waiting for the user's test)

- Almanac of Los orígenes: `DefaultGameProps.ZombieAlmanacOrder` gets the 12 `CAST` zombie types (224 names, no duplicates, no `classic_gargantuar_friend`); `plantalmanacdata.rton` gets 44 `classic_*` cards copied from their PvZ 2 like (`LIKE`), marigold from lilypad without Family (264 cards); `kTypeHidden` hook hides classic plants only inside other worlds' levels (board != 0); strings ZOMBIE_CLASSIC*/CLASSIC_* already present. NOT TESTED in the game.
- controls selftest PASS 24/0; worldkeys selftest PASS 21/0; full world build rc 0: 275 data files, 75 pictures, 12 zombies / 44 plants / 6 lawns in juego.obb (sha256 8847914a…, unchanged); launcher tests ALL PASS rc 0.
- Engine M0.9.3 (build m0903) sha256 2af8a8082dea5279c537a22aa891e9a9b8595f473050d758a680c4f155ca5ef7, z.dll c8ca2ba0b43eff89a4bb0886d31266415633ed55d48f69b0c2d1ead6f7c8bf6b; propertysheets.rton sha256 2fb6bffe1169970ea4d1a0cecb3e27b872ce4cd9d6b506db2c29ac46f2d1eee1, plantalmanacdata.rton sha256 37c58fe9e577ec7b94f8a8d144518d99c2d6abb08b518eacae5a447abe689930. Delivered to PROBAR_GRIETA; real install updated with the game and launcher closed (452 files = 449 + egypt7/16/23; backup `DESARROLLO\Backups\mod_hotpackage_real_pre_m0903_20261225`).
- Not published: no commit, no release; launcher stays 0.3.15-alfa.
## 2026-12-25 — M0.9.4: Los orígenes en la mezcla del mundo infinito

- Cambio: lugar nuevo `origenes` en el mundo infinito cuando los datos son los de Los orígenes (20 niveles `levels/infinite/origenes_<s>_<m>` desde su zona infinita de piscina, con sus 8 zombis y las mezclas de los otros lugares); `can_come` admite lugares sin llave propia; `--infinite` sola no cambia.
- Motor: compila (sha256 exe `9ea61a7bad3cd9709f26f88069f343e0885fd4da86d062ce8bd4b11ba6a6eb47`); `--controls-selftest`: PASS 24/0; `--worldkeys-selftest`: PASS 21/0.
- Datos: build completo rc 0 (295 archivos, 75 dibujos); diferencia con M0.9.3: +20 niveles, 6 lawnstrings y `textures/infinite.txt`; `infinite.txt` con 12 lugares, 42 guest, 147 prize, 11 key; textos `DANGER_ROOM_INFINITE_ORIGENES_1..5_LEVEL_NAME` en es/en/fr/de/it/pt; `--infinite` sola rc 0 con 11 lugares y sin origenes.
- Launcher: `dotnet run … Pvz2Pc.Launcher.Tests` ALL PASS rc 0.
- Entregado a PROBAR_GRIETA e instalado en la copia real (juego y launcher cerrados); respaldo de los 7 archivos sustituidos del mod_hotpackage real. No se abrió el juego: pendiente de la prueba del usuario.
## 2026-12-25 — M0.9.5: marea de la seta marina; reglas de las rondas de Los orígenes del infinito

- Motor: `tide_back` en `first_food.cpp` (orden `tide <n>`); compila (sha256 exe `49c29031cab01574d8da17067c8a0d862bcf3d1c06af1dab547fa604294f2522`); `--controls-selftest` PASS 24/0; `--worldkeys-selftest` PASS 21/0.
- Datos: build completo rc 0 (295 archivos, 75 dibujos); frente a M0.9.4: 28 cambiados (6 lawnstrings, 20 niveles origenes, food.txt, infinite.txt), 0 nuevos, 0 borrados; `classic_seashroom tide 100`; `place origenes 5 4 modern_dangerroom2`; `LoadDefaultMusic=False` en origenes; texto de la seta marina en 6 idiomas.
- Launcher: pruebas ALL PASS rc 0.
- Entregado a PROBAR_GRIETA e instalado en la copia real (cerrada); copia del motor M0.9.4 y de los 28 archivos sustituidos guardada. No se abrió el juego: pendiente de la prueba del usuario.
## 2026-12-25 — M0.9.6: arreglos de música de origenes en el infinito y del margen de la marea

- Motor: compila (sha256 exe `55cd779d0ce9444e048da6e3b6ca2dad09e322328f3d392e9fcb9907a252f57e`); `--controls-selftest` PASS 24/0; `--worldkeys-selftest` PASS 21/0.
- Datos: build completo rc 0 (295 archivos); 0 archivos cambiados frente a M0.9.5; `origenes_2_1` con `LoadDefaultMusic=False` solo cuando la música existe.
- Launcher: pruebas ALL PASS rc 0. `py_compile` ok.
- Entregado a PROBAR_GRIETA e instalado en la copia real; copia del motor M0.9.5 guardada. No se abrió el juego: pendiente de la prueba del usuario.

- Extra M0.9.6: mundo infinito hecho solo (`--infinite`) rc 0: 11 `place`, 0 origenes en `infinite.txt`, 0 niveles de origenes, ningun texto ORIGENES (232 archivos, 62 dibujos). Carpeta temporal borrada. Revision a mano de `first_food.cpp` (marea, hipnoseta, maceta, papapum, fin del nutriente): sin mas bugs a la vista.
## 2026-12-25 — M0.9.7: arreglo de 2 pruebas rotas de la interfaz F8 (WORLD KEYS y GAMEPLAY)

- `python -m pytest tools/tests -q`: antes 2 fallidas y 103 pasadas (mas 14 subtests). Fallos: `test_sandbox_f8_wiring.py::...::test_world_keys_page_uses_the_real_module` (pedia `pvz2_worldkeys_open_world(worlds[i].id)` y «ABRIR (1 LLAVE)») y `::test_unverified_gameplay_is_labeled_not_faked` (pedia «no se simula»). Eran pruebas viejas: la pagina WORLD KEYS es de solo lectura (las llaves se gastan en el mapa del juego) y los trucos de GAMEPLAY ya son reales.
- Corregidas las dos pruebas y el comentario de cabecera de WORLD KEYS en `sandbox_toolkit.cpp` (solo comentario). `python -m pytest tools/tests/test_sandbox_f8_wiring.py -q` -> 12 passed.
- Motor M0.9.7 compila (sha256 exe `1e15d48d1166146c6f3defa014edd30a4513e8d997b3711cdba808d125ace9b2`); `--controls-selftest` PASS 24/0; `--worldkeys-selftest` PASS 21/0. Datos sin cambios frente a M0.9.6. Entregado a PROBAR_GRIETA e instalado en la copia real (copia del motor M0.9.6 guardada). No se abrio el juego: pendiente de la prueba del usuario.

## 2026-12-25 — M0.9.8: selector del mundo infinito, ficha del Zombot, aviso de refresco

- Comandos y resultados reales (juego nunca abierto por el agente):
  - `cmake --build build-win64 --config Release --target pvz2native` -> rc 0; exe sha256 `5343e1aae031aa549d82347a8db51dffe38583f240d23337bec04f5caeff83e0`, 9.449.984 bytes.
  - `pvz2native.exe --video-selftest` -> 8/8 PASS rc 0 (nuevo).
  - `pvz2native.exe --controls-selftest` -> 24 checks, 0 failures rc 0.
  - `pvz2native.exe --worldkeys-selftest <carpeta temporal>` -> 21 checks, 0 failures rc 0.
  - `python -m pytest tools/tests -q` -> **112 passed, 14 subtests passed** en 82.53 s rc 0 (antes 105 + 14; +7 pruebas en `tools/tests/test_last_world_helpers.py`: musica/silencio de origenes, orden y textos de los 12 zombis en 6 idiomas, constantes de marea contra `pool.txt`, catalogo de invitadas del mundo infinito).
  - `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` -> ALL PASS rc 0 (linea base, launcher sin cambios).
- Datos: build completo a carpeta temporal rc 0 (295 archivos, 75 dibujos, 8 canciones para 33 niveles); comparado con `PROBAR_GRIETA/mod_hotpackage`: 469 archivos, 0 nuevos, 0 borrados, solo 6 cambiados (`lawnstrings-*.rton`). Validacion de los nuevos: 6 idiomas x 12 zombis x (nombre, descripcion, cabecera) = 0 faltantes; `ZombieAlmanacOrder` 224 unicos; 264 fichas de planta (44 `classic_*`); `classic_seashroom tide 100`; `pool.txt` carril 2 en `modern_dangerroom2` y `twister15..26`; `infinite.txt` 42 `guest` y `place origenes 5 4 modern_dangerroom2`.
- Entregado solo en `PROBAR_GRIETA` (nada en `JUGAR`): exe `5343e1aa…`, `pvz2native.M0.9.7.exe` guardado, 6 lawnstrings nuevos, VERSION/LEEME M0.9.8, configs `fps_limit = 144`. Backups de los 6 lawnstrings anteriores en `DESARROLLO/Backups/mod_hotpackage_pre_m0908_20261226`.
- NO probado jugando: el agente no abre el juego. Queda para el usuario: selector en una ronda de Mares Piratas del mundo infinito, ficha del Zombot en el almanaque, aviso de Hz en el registro, y todo lo de M0.9.2-M0.9.7 (hipnoseta, marea, musica).


## 2026-12-26 — M0.9.9: nutriente del cactus (datos)

- Comandos y resultados reales (el agente no abrio el juego):
  - `cmake --build build-win64 --config Release --target pvz2native` -> rc 0; `pvz2native.exe` 9.449.984 bytes, sha256 `e677f48b204e124e09325205993c119931fd0df53500dc163f17370bf9157d77` (solo cambio `main.c`: identidad M0.9.9 build m0909).
  - `pvz2native.exe --video-selftest` -> 8/8 PASS rc 0.
  - `pvz2native.exe --controls-selftest` -> 24 checks, 0 failures rc 0.
  - `pvz2native.exe --worldkeys-selftest <carpeta temporal>` -> 21 checks, 0 failures rc 0.
  - `python -m pytest tools/tests -q` -> **113 passed, 14 subtests passed** en 80,68 s rc 0 (antes 112 + 14; nueva `CactusNutrientTests` en `tools/tests/test_last_world_helpers.py`; solo ese archivo: 8 passed en 0,37 s).
  - `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` -> ALL PASS rc 0 (launcher sin cambios).
- Datos: `tools/build_last_world.py` (backup `DESARROLLO/Backups/build_last_world_pre_m0909_20261226.py`) anade `FED["cactus"]`. Mundo completo en carpeta temporal `D:/PVZ2PC/DESARROLLO/_m0909_world` rc 0: 295 archivos de datos, 75 dibujos, 8 canciones para 33 niveles. Frente a `PROBAR_GRIETA/mod_hotpackage`: 469 archivos, 0 nuevos, 0 borrados, 4 cambiados (`plantlevels.rton`, `plantproperties.rton`, `planttypes.rton`, `textures/food.txt`). Verificado en los RTON generados: `ClassicCactusFedDefault` con `Actions` normal (0,4/0,4), nutriente (0,4/0,4), globos (0,24/0,3), `SpikeCooldown` 0,2 y `PFSpikeCooldown` 0,2; `classic_cactus_fed` con `ActionDamageNormal` 45-180, `ActionXVelocity` 499,5-1099,5, `Cactus_SpikeDamage` 20-80, `Cactus_BonusDamage` 90-360, `Cactus_PFSpikeDamage` 80-320; `food.txt` con `classic_cactus become classic_cactus_fed`.
- Entregado solo en `PROBAR_GRIETA` (nada en `JUGAR`): exe `e677f48b…` y copia del anterior `pvz2native.M0.9.8.exe`; 4 archivos de datos sustituidos (copia de los 4 anteriores en `DESARROLLO/Backups/mod_hotpackage_pre_m0909_20261226`); `VERSION.txt` M0.9.9 (build m0909); `LEEME.txt` M0.9.9; configs `fps_limit = 144` sin cambio.
- NO probado jugando: queda para el usuario dar nutriente a un cactus en Los origenes y ver que dispara mucho mas rapido, que pincha globos y zombis cercanos, y que conserva la mejora al acabar el nutriente. No se pudo medir si el estiramiento visual acompana a los disparos.


## 2026-12-26 (continuación) — corrección del nutriente de la seta solar (datos)

- `tools/build_last_world.py` línea 140: `sunshroom` `PlantFoodSunCount` 6 -> 18 (450 soles abonados, antes 150).
- `python -m pytest tools/tests -q` -> **113 passed, 14 subtests passed** en 80,83 s rc 0 (sin cambio de número de pruebas; el cambio es de datos).
- `cmake --build build-win64 --config Release --target pvz2native` -> rc 0 (motor sin cambios; exe sha256 `e677f48b204e124e09325205993c119931fd0df53500dc163f17370bf9157d77`).
- `pvz2native.exe --video-selftest` -> 8/8 PASS rc 0.
- `pvz2native.exe --controls-selftest` -> 24 checks, 0 failures rc 0.
- `pvz2native.exe --worldkeys-selftest <carpeta temporal>` -> 21 checks, 0 failures rc 0.
- `dotnet run --project Launcher/Pvz2Pc.Launcher.Tests/Pvz2Pc.Launcher.Tests.csproj -c Release` -> ALL PASS rc 0.
- NO probado jugando: queda para el usuario dar abono a una seta solar y comprobar que suelta ~450 soles.
