# REGISTRO HISTÓRICO — PVZ2 PC NATIVE

Este documento resume el proyecto desde su inicio y conserva la secuencia de hitos. Los detalles técnicos y los logs completos permanecen en IMPLEMENTATION_LOG.md, TEST_REPORT.md y PRUEBAS_USUARIO_PVZ2PC/Informes.

## 2026-11-07 — Auditoría inicial del PC
- Se conectó el PC DESKTOP-DCB2B5V mediante la conexión autorizada del usuario.
- Se identificó Windows 11 Pro x64, CPU Intel Core i5-10400F, GPU NVIDIA RTX 3050 y 16 GB de RAM.
- Se revisaron los discos: C: NTFS y D: exFAT. Se eligió C: para el build de Visual Studio.
- Se localizaron Visual Studio 2022, MSVC x64, Windows SDK, CMake, Ninja, Git, .NET y Python.
- Se comprobó que otro repositorio personal de PvZ no era el destino y no se modificó.

## 2026-11-07 — Investigación del código base
- Se compararon OptiJuegos/PvZ2Native y SrDicov/PvZ-2-RE.
- Se confirmó que PvZ-2-RE es un fork y que tiene caminos A32/A64, cargadores ELF y runtime Dynarmic.
- Se seleccionó el fork MIT como punto de partida, preservando licencias y atribuciones.
- Se decidió no incorporar código GPL de PyVZ2 y usar las herramientas de recursos externas solo como referencia hasta revisar integración/licencias.
- Se definió que el objetivo sería el binario original de Android y no un clon.

## 2026-11-07 — Preparación del repositorio
- Se comprobó que C:/Users/mark1/Desktop/pvz 2 = pc estaba vacío antes del checkout.
- Se descargó la base SrDicov/PvZ-2-RE en esa carpeta.
- Se crearon AGENTS.md, PROJECT_SPEC.md, ROADMAP.md, ARCHITECTURE_DECISIONS.md, IMPLEMENTATION_LOG.md y TEST_REPORT.md.
- Se preparó compile-msvc.bat para x64 y se conservó el script upstream Win32 como compile-msvc.upstream.bat.
- Se añadió build-win64 a .gitignore.

## 2026-11-07 — Compilación Windows x64
- Se corrigieron problemas de portabilidad de chrono, carga dinámica POSIX/Windows, definición ELF y _mkdir.
- Se añadió el staging de z.dll junto al ejecutable.
- Se verificó la arquitectura PE x64.
- El build Release x64 y el wrapper de compilación terminaron correctamente.
- El primer --help falló por falta de z.dll; se corrigió el staging y después --help devolvió 0.

## 2026-11-07 — Herramientas del proyecto
- Se implementó el inspector de paquetes Android/ELF y parser de manifests.
- Se añadió el gestor de mods offline con perfiles, manifiestos, dependencias, conflictos, versiones, prioridades y overlays.
- Se corrigieron pruebas sintéticas y la suite combinada llegó a 29/29.
- Se documentó que los overlays aún no están montados por el VFS.

## 2026-11-07 — Auditoría de seguridad e integridad
- Se eliminaron rutas que simulaban compras o fabricaban recibos, firmas y tokens.
- Se retiraron los parches ejecutables relacionados con verificación de compras.
- Los imports desconocidos pasaron a detener el runtime con un mensaje explícito.
- La creación/unión de hilos A64 se dejó como limitación explícita en lugar de fingir éxito.

## 2026-11-07 — Launcher y perfiles
- Se creó el launcher WPF .NET 10 x64.
- Se implementaron perfiles locales, registro de builds, hashes, validación al iniciar, configuración por perfil/build y detección de carpeta Mods.
- Se separaron las rutas de preferencias y userdata.
- Se publicó el launcher como aplicación autónoma y se verificó que la ventana respondía.
- Los perfiles son ranuras locales del launcher, no cuentas EA ni selector dentro del juego.

## 2026-11-07 — Importación del paquete real 13.5.2 ROW
- Se obtuvo el XAPK real de Plants vs. Zombies 2 ROW 13.5.2.
- El archivo completo fue de 1.001.915.936 bytes y su SHA-256 coincidió con el digest publicado por APKPure: baf8956da089acd4eb658aff146360c8e2e2e496ca3bcb905c11eff8c5ce56c1.
- Se extrajeron localmente el APK base y el OBB main.1064.com.ea.game.pvz2_row.obb.
- El APK anuncia ABI ARM32; se obtuvo libPVZ2.so de 43.997.528 bytes y OBB de 935.854.080 bytes.
- El build se registró en la biblioteca local del launcher con la clave cac41c9be6a788c85e2790034fcdc2ebcfe77ed938fd491a5e082adaed176a5b.
- La coincidencia del hash publicado no demuestra firma oficial de EA ni ausencia de malware.

## 2026-11-07 — Primera ejecución nativa con archivos 13.5.2
- SDL creó ventana y contexto OpenGL; se detectó OpenGL 4.6 de NVIDIA RTX 3050.
- ELF32 mapeó libPVZ2.so, pero inicialmente no podía resolver exports porque la biblioteca usa GNU hash y no DT_HASH.
- El runtime rechazó la versión desconocida al no encontrar fingerprint en kVersions.
- No se alcanzó el menú, una partida ni el ciclo de vida del juego.

## 2026-11-07 — GNU hash y carpeta de pruebas
- Se añadió soporte GNU hash para ELF32 y se resolvieron 11.767 símbolos dinámicos de la biblioteca 13.5.2.
- Se creó PRUEBAS_USUARIO_PVZ2PC con launcher, runtime, herramientas y reportes.
- Se publicaron launcher y runtime; los hashes de runtime y z.dll se compararon con los archivos de Release.
- Se creó REGISTRO_GLOBAL con JSONL, rotación de 5 MiB, mutex y conservación de segmentos.
- Se conectó el launcher al registro global para importar runtime.log al terminar una sesión.
- Se mantuvo la versión general en estado de pruebas, no 1.0.0.

## 2026-11-07 — Diagnóstico de compatibilidad 13.5.2
- El arranque normal sigue rechazando 13.5.2 porque no hay fingerprint/tabla verificados en kVersions.
- Se abrió una sonda interna para estudiar constructores y JNI sin ejecutar el ciclo de juego.
- Se añadieron alias de locale Bionic para funciones con sufijo _l y el import protegido __vsnprintf_chk.
- Se revisó el orden de constructores y JNI_OnLoad por módulo.
- Se analizó el código Java descompilado de EA Nimble. Log.getComponent() devuelve ILog; el hook inicial fabricaba un tipo incorrecto.
- Se cambió el hook para devolver un único objeto ILog de GuestRuntime y se añadieron los métodos de interfaz utilizados por el arranque.
- La sonda avanzó hasta registrar el retorno de libPVZ2.so .init_array[1195]. No se confirmó el retorno de los siete constructores posteriores ni el JNI_OnLoad principal.
- Se añadieron muestreos del hilo principal y trabajador. tid=2 repite una espera periódica; no se ha demostrado que sea el bloqueo principal.
- El último muestreo del hilo principal quedó en PC 0x00001004 y después solo continuaron logs del trabajador. La sonda se detuvo manualmente para no mantener un proceso sin progreso visible.
- Se corrigieron formatos printf del diagnóstico con casts explícitos para registros ARM32.
- La compilación x64 posterior terminó con BUILD_EXIT=0. Persisten warnings C4244 de conversiones que deben revisarse.
- Se copió el runtime recién compilado a PRUEBAS_USUARIO_PVZ2PC/Runtime. SHA-256 de pvz2native.exe: 8CA1C901F893FA991C7F02BF0E5A3C56B64FC1C8C15633E26DB98C2215C5E50F. SHA-256 de z.dll: 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE. Ambos coinciden con Release.
- El runtime empaquetado --help devolvió código 0.
- Se comprobó que no quedaba un proceso pvz2native.exe activo al cerrar esta sesión.

## 2026-11-07 — Organización de la continuidad entre chats
- Se leyó 1- LEER INPORTANTE.md. Se confirmó que es una guía para el asistente y no debe instalarse ni implementarse.
- Se comprobó la ruta oficial REGISTROS DE PROJECTO.
- Los cinco documentos que había dentro estaban a 0 bytes. Se corrigieron los nombres PROGRESO/ERRORES/CRITICO DE ARREGLO y se preparó un índice LEEME_PRIMERO.md.
- Se crearon registros de progreso, errores, reparaciones prioritarias, recordatorios y cronología para que el siguiente chat pueda continuar con contexto verificable.


## 2026-11-07 — Confirmación del cierre de documentación
- Se verificó que los seis documentos de continuidad tienen contenido y tamaños mayores que cero.
- Se actualizó el resumen operativo de la carpeta de pruebas y se añadieron entradas a IMPLEMENTATION_LOG.md, TEST_REPORT.md y ROADMAP.md.
- Se corrigió el README principal para reflejar que 13.5.2 sí está importada, pero continúa sin ser compatible/jugable.
- Se registró HANDOFF_UPDATED en REGISTRO_GLOBAL/PROYECTO_ACTUAL.log mediante el registrador del proyecto.
- Estado del registro global: un segmento archivado, archivo activo de aproximadamente 495.648 bytes, límite normal 5 MiB; no se borraron segmentos.
- Verificación final: no hay proceso pvz2native.exe activo.


## 2026-11-08 — Pila separada para callbacks anidados y sonda completa

- Se revisó de nuevo la guía de continuidad, los cinco registros, AGENTS.md y el estado operativo en la carpeta de pruebas.
- Se desensamblaron instrucciones ARM32 de los callbacks implicados en el constructor 1196. La traza anterior mostraba que los callbacks anidados podían usar el mismo SP y corromper el contexto del padre.
- Se cambió hook_call_guest: reserva 8 pilas de 128 KiB, una por nivel, y rechaza profundidad superior al límite con log explícito. El SP del callback se calcula desde el nivel actual.
- Se ligó el JIT callback TLS al GuestRuntime propietario para evitar reutilizar el contexto si cambia la sesión.
- Se mantuvo el JIT reutilizable solo a profundidad 0; los callbacks profundos/reentrantes usan contexto independiente.
- Se mantuvo la sincronización pthread_once / CRYPTO_THREAD_run_once mediante std::call_once implementada en la sesión anterior.
- Se reconstruyó el Release x64 mediante compile-msvc.bat; BUILD SUCCESSFUL, código 0.
- Se sincronizó Runtime/pvz2native.exe y Runtime/z.dll con Release. SHA-256 EXE 09358FE6353D9685B347DAE1F5C661C6CB695FD80C1DB44962462E5E8D89F6A4; z.dll 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE. Ambos coinciden.
- Runtime --help: exit 0.
- Primera sonda con pilas separadas avanzó por los 1.202 constructores de libPVZ2.so y JNI_OnLoad, pero abortó al cerrar (0xC0000409). WER registró BEX64 en ucrtbase.dll; el hilo invitado tid=2 seguía activo.
- Se ajustó la limpieza de la rama PVZ2_JNI_PROBE: audio::shutdown(), join_leftover_guest_threads(), release_main_ctx(), desvinculación de sesión, liberar ELF y destruir runtime.
- La segunda sonda jni_probe_final_cleanup.stdout.log registró todos los constructores finales 1196–1201, JNI_OnLoad retorno 0x00010004, 15 métodos nativos, mensaje de finalización segura y PROBE_EXIT=0.
- La traza mostró tid=2 comenzando en 0x0221a20c y repitiendo el ciclo 0x022a2274–0x022a2358. No se identificó aún la rutina exacta; no apareció un mensaje explícito “[thread 2] finished”.
- No queda ningún proceso pvz2native.exe activo tras la prueba.
- Estado correcto: constructores/JNI principal superados en la sonda; arranque normal, menú, recursos en juego, controles, audio y partida aún no demostrados.


## 2026-11-08 — Captura de argumento e investigación del worker tid=2

- Se amplió el log de \`pthread_create\` para registrar LR, rutina, argumento y ocho palabras del bloque recibido; se añadió vaciado explícito del log al finalizar los hilos.
- Se recompiló Release x64 y se sincronizaron EXE y z.dll; sus SHA-256 Release/Runtime coinciden. \`--help\` volvió a devolver 0.
- El log localiza la creación de tid=2 en constructor 1161. La rutina proxy \`0x0221a20c\` lee la callable \`0x022a21f0\` y contexto \`0x03191740\`; la callable salta al worker \`0x022a2200\`.
- La tabla PLT de LIEF identifica los helpers de mutex, condición temporizada, señal y reloj usados por el worker. Se trata de un patrón de cola de tareas; no se ha confirmado el módulo propietario ni su subsistema.
- La nueva sonda registra 1196–1201, JNI_OnLoad 0x00010004 y 15 métodos nativos, pero no termina durante la unión del worker. Tras verificar la línea de comandos, se detuvo solo el proceso \`pvz2native.exe\` de diagnóstico; el log refleja \`PROBE_EXIT=-1\`.
- Se ejecutó la suite Python actual con \`python -m unittest discover -s tools\\tests -p test_*.py -v\`: 29/29 OK.
- Se conserva el estado NO JUGABLE. La ruta normal aún rechaza 13.5.2 por fingerprint no validado; no hay menú ni partida.


## 2026-11-08 — M0.8.4 pthread detach y preflight exitoso

- Confirmado en log y desensamblado: constructor 1161 inicializa pthread attr, configura stacksize 0x10000 y detachstate 1, crea tid=2 y destruye attrs. El shim ignoraba esa propiedad.
- Añadidos estados de atributos por guest address a GuestRuntime; pthread_attr_init, pthread_attr_setdetachstate y pthread_attr_destroy implementados; pthread_create respeta detached y pthread_detach comparte la ruta.
- Ajustada la finalización del worker para limpiar el marcador detached pendiente sin producir un resultado join obsoleto.
- La rama de diagnóstico no destruye runtime ni imagen bajo el worker detached: apaga audio host, vacía salida y termina el proceso aislado con _Exit.
- Build Release x64 correcto; EXE y z.dll Runtime coinciden con Release. --help exit 0; Python 29/29; git diff --check 0.
- Sonda final: jni_probe_detach_fixed.stdout.log, detach=1, detached guest thread tid=2, constructor final 1196–1201, JNI_OnLoad 0x00010004, 15 métodos, PROBE_EXIT=0; duración del runner 38,30 s; cero procesos residuales.
- La salida individual del hilo no está demostrada. La limpieza normal durante gameplay debe validar el owner/destructor del worker.
- No hay menú ni partida; NO JUGABLE.

---

## 2026-11-08 — Plan M0.8.6: Arranque normal, ventana negra, Null Calls, userdata

**Contexto:** M0.8.5 demostró que 13.5.2 arranca normalmente (constructores, JNI, lifecycle, 1500+ frames). Sin embargo:
- Ventana completamente negra (captura PrintWindow: 0/9 píxeles no negros).
- `screenMatrix` uploads con NaN/Inf detectados en log.
- `Native_onDrawFrame[1]` SP desviado 162 palabras (no retorno real).
- 4 Null Calls en LR: `0x750bc4`, `0x855734`, `0x217791c`, `0x2334271` (vtable slots a 0).
- `fopen("./No_Backup/snapshot2.dat.tmp")` FAIL (directorio userdata no existe).
- `size("ASSET:main.pak") -> -1` (recurso principal no indexado).

**Análisis causa raíz (esta sesión):**
1. `gl_glViewport` recibe `width=0` en pass escena (FBO offscreen). Fix actual solo corrige `framebuffer 0` (composite). Pass escena corrompe `screenMatrix` ANTES del composite → `2/0 = inf` → NaN/Inf → vértices NaN → rasterizador no emite.
2. Frame 1 salta a `0x00000000` desde LR `0x2334271` (Null Call) → rompe stack frame → check SP falla.
3. 4 Null Calls = 4 vtable slots a 0 (objetos no construidos: `AndroidAppDriver`, `AsyncIOFileDriver`, etc.). Falta `.probe` en `kVersions[13.5.2]`.
4. `userdata_dir` no creado: `c_fopen` no llama `create_directories`. `android_game_app.cpp` sí crea `save_dir` para `prefs.dat`.
5. `main.pak` no en índice RSB (9.425 archivos, 25 skipped).

**Plan M0.8.6 (6 tareas, orden estricto):**
1. `libc_stdio.cpp:c_fopen` → `create_directories(parent(hpath))`.
2. `libgles.cpp:gl_glViewport` → fix `w==0||h==0` en **todos** FBOs.
3. Log diagnóstico `lr` + viewport values en `gl_glViewport`; comparar con `sub_ABC650` (stride 124).
4. Añadir `.probe` a `kVersions[13.5.2]` en `symbols.cpp` (driver_vtable, publish_thunk, file_driver, gate offsets) desde ELF exacto.
5. Verificar `MAIN.PAK` en `RsbIndex::entries_`; log asset miss.
6. Build `M086`, test `persist_saves=1`, capturar, actualizar todos los registros.

**Estado global: NO JUGABLE (M0.8.6 en progreso).**
---

## 2026-11-08 — M0.8.6: userdata y RGBA
- Backups de vfs.cpp, libc_unistd.cpp y libgles.cpp guardados.
- vfs::translate reemplaza No_Backup completo por userdata_dir; c_mkdir propaga errores y valida el directorio.
- Sonda GL ampliada a nueve muestras RGBA en FBO y ventana.
- Release correcto; CLI --help 0 / inválido 2; Python 29/29; diff-check 0.
- normal_boot_1352_m086.stdout.log muestra snapshot2.dat.tmp -> OK. La ventana sigue negra.

## 2026-11-08 — M0.8.7: callback HTTP offline ROW 13.5.2
- HttpTransactionError(J)V localizado en el ELF exacto, offset 0x021B0640; R_ARM_RELATIVE y desensamblado confirmados.
- Mapeado solo para 13.5.2-row-arm32; dos llamadas registradas en normal_boot_1352_m087.stdout.log.
- snapshot2.dat.tmp y global_save_data.hash abren OK. No hay fake HTTP success ni emulación de compra.
- Release D300B992F262E86AC49D9DE80B62E31316EEF51C4AE238CE8EA9A0CE2207856A; tests 29/29.
- Shader plano magenta compila pero no escribe píxeles en framebuffer de ventana. NO JUGABLE.

## 2026-11-08 — M0.8.8: sonda framebuffer
- Añadida medición backbuffer después de clear host y después del frame invitado durante dos frames.
- Añadidas consultas de estados OpenGL potencialmente descartantes sin mutar el estado.
- Release F8FB3B38742563B95B010690A487EA78CF41FAB2FE426960F2FD748A9E28D235; z.dll 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE.
- --help 0, inválido 2, Python 29/29, diff-check 0.
- Runtime/M088 está preparado, pero su prueba visual no arrancó por otra instancia Runtime/M086 activa bajo timeout.exe. No se cerró ni se lanzó una segunda ventana.
- Sigue NO JUGABLE.
 
## 2026-11-08 — A/B M088 y M0.8.9

- M088GLProbe magenta: clear host correcto y 9/9 píxeles GL_BACK 255,0,255,255.
- M088OriginalProbe: mismo EXE/viewport/buffers/estado GL; 0/9 muestras no negras (0,0,0,255).
- Estados descartantes consultados están apagados: alpha test, logic op, sample coverage, sRGB, depth clamp, clip planes; polygon FILL.
- Conclusión: el destino funciona; shader original o entradas (textura/UV/color/alpha) causan el negro. Aún falta separar cada entrada.
- Frame1 mantiene Null Call LR0x2334271, SP -162 palabras y FBO1 enlazado al salir del halt.
- M0.8.9 añade fragment_probe 1 textura, 2 color varying, 3 producto sin premultiply y 4 UV gradient; flat_fragment magenta sigue independiente.
- Release SHA D8BBD8EBED7FC5D3BCAADAB5E200D40B0E37701CC1AA74BDB5B0FDEC5AA66AE5; z.dll 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE. CLI 0/2, Python 29/29, diff-check 0.
- Runtime/M089 listo; ejecución pendiente por instancia M086 externa PID38860 bajo timeout.exe. No se detuvo ni se solapó.
- Sigue NO JUGABLE.
 
## M0.8.9 — probe 1 y probe 2
- Raw texture: 6/9 muestras RGB no negras; valores incluyen 56,240,142,255 y 121,108,111,255; tres muestras negras.
- Vertex colour: 9/9 muestras blancas (255,255,255,255).
- Resultado: textura/UV y color varying individualmente pueden aportar valores visibles. El shader original sigue negro; resta comprobar producto y premultiplicación.
- Probe3 pendiente por M086 externa PID45980; no se detuvo el proceso.
 
## M0.8.9 probe3 / M0.8.10
- Probe3 (texture*color directo sin alpha multiply) da 6/9 no negros, mismo RGBA que raw texture. Probe2 color varying da 9/9 blancos.
- M0.8.10 añade probe5 (variable local sin alpha op) y probe6 (variable local con color.rgb *= color.a).
- Fix compilación de android_game_app.cpp: usar rsb_index.size() público en vez de entries_ privado; backup guardado.
- Build Release M0810 hash EXE 20F5D5A98E165C395E688632B22E9C92E4E2BE1C79A116254C675C35C81B7A40; z.dll 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE.
- CLI 0/2, Python 29/29, diff-check 0.
- M0810 mode 5/6 pending due M086 external PID22736; no concurrent run.
- Sigue NO JUGABLE.
 
- M0.8.10 probe5 local-colour-no-alpha-multiply: 6/9 no negros, mismos RGBA que probes 1 y 3. La variable local color funciona; falta medir color.rgb *= color.a.
- M086 externo PID43776 (04:36:31) sigue activo; probe6 aún no ejecutado.
 
- M0810 probe6 variable local + alpha multiply: 6/9 visibles, muy oscuros (0,2,1; 46,41,42; 26,31,27; 50,49,45).
- No iguala shader original M088 (0/9). Queda preparado config.original.ini en perfil M0810OriginalControl; ejecución bloqueada por instancia M086 externa PID46180.
 
- M0810 original (probe0) produce exactamente el mismo RGBA que modo6: seis píxeles oscuros, tres negros, máximo sum RGB 144.
- snapshot2.dat.tmp se abre OK.
- Frame1 Null Call LR0x2334271/SP -162 deja FBO1 enlazado. Los cuatro Null Calls siguen.
- Se detuvo solo PID34828 (control original propio) y se confirmó salida.
 
M0.8.11: añadido modo7 para visualizar color.a en gris y modo8 para multiplicación explícita RGB*vec3(alpha). Solo diagnostican el shader compuesto identificado. No se cambia la ruta normal. Compilación y tests todavía no confirmados.

## Continuidad M0.8.13 — 2026-11-08

M0.8.13 introduce la paridad Java de Resources_GetAssetFileInfo (disco primero, RSB después). La rama de disco está verificada en Runtime/M0813/m0813.stdout.log para global_save_data.hash (24 bytes), global_save_data (941 bytes) y el OBB. Build Release x64 y CLI --help/argumento inválido pasan.

Persisten los bloqueos de juego: frame 1 no retorna normalmente; cuatro NULL CALL sites 0x2334271, 0x750bc4, 0x855734 y 0x217791c; screenMatrix no finita y composite muy oscuro; MAIN.PAK ausente del índice RSB. No se ha alcanzado menú ni partida. Estado NO JUGABLE.

Pista nueva: el primer NULL CALL se produce tras abrir los saves y el volcado de memoria contiene un banco Wwise BKHD/AkSilence. Investigar la inicialización real del servicio/objeto de audio a partir del ELF 13.5.2 y de la cadena de llamadas; no crear vtables ni devolver callbacks inventados. Informe completo: PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0813_20261108.md.


## 2026-11-08 — M0815/M0816: watchpoint y censo JNI

- Se añadió en session.cpp un watchpoint diagnóstico para el bloque ROW 13.5.2 runtime 0x02b9a778–0x02b9a7d8, armado antes de los constructores.
- M0815 registró .init_array[1178] escribiendo 0xFFFFFFFF en los campos +0x58 y +0x5C. No se observó escritura en +0x1C (slot candidato runtime 0x02b9a794).
- Se amplió el censo JNI de 8 a 128 entradas. M0816 identificó 85 métodos Java durante la primera fase del arranque.
- Confirmado: Resources_GetUserDataFolder aparece una vez y está conectado al hook; AppSupportDataFolder, CacheDataFolder y AssetFileInfo también fueron llamados.
- Quedan llamadas Glue/CSDK/Nimble sin implementar que requieren análisis por caller y firma; no se implementarán en bloque.
- M0816 confirma detección de 13.5.2-row-arm32, GameAppInitialize, lifecycle y superficie; primer frame entra en BLX r2 con r2=0, LR 0x02434271.
- Persisten cuatro NULL CALL sites. El host llegó a ~47.507 llamadas de frame, pero Native_onDrawFrame[1] no retornó normalmente y no se acreditó menú ni jugabilidad.
- M0815 se detuvo manualmente tras guardar evidencia; M0816 ya no estaba activo en la comprobación final y se desconoce el motivo de su salida.
- Informe: INFORME_M0815_M0816_WATCHPOINT_JNI_20261108.md. Builds M0815/M0816 Release x64; EXE hashes A74DBC86A6F4DB6EFBC75AAB0C6BE87F6A3E8533CD58A5E26F9CE73E80CCE4DB y F3BE78C367745530BF5B716B57DF8FDB56341C0C0FF8BA3A682FF346060BDE07 respectivamente; z.dll hash 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE.
- Estado global NO JUGABLE.
