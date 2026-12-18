# PROGRESO DEL PROYECTO — ESTADO ACTUAL

**Última actualización:** 2026-11-07  
**Estado global:** NO JUGABLE  
**Versión investigada:** Plants vs. Zombies 2 ROW 13.5.2 — ARM32  
**Host:** Windows 11 x64  
**Directorio:** C:/Users/mark1/Desktop/pvz 2 = pc

## 1. Objetivo confirmado

Ejecutar el binario nativo Android ORIGINAL de Plants vs. Zombies 2 en Windows x64. Dynarmic traduce las instrucciones ARM; el proyecto implementa las interfaces de Android/POSIX, JNI, gráficos, audio, archivos y ciclo de vida que necesita el binario original. No se está creando un remake ni un clon de gameplay.

La base utilizada es SrDicov/PvZ-2-RE, un fork con licencia MIT de OptiJuegos/PvZ2Native. Deben conservarse las licencias, atribuciones y avisos de terceros.

## 2. Progreso desde el comienzo

### A. Investigación y preparación
- Se revisó la arquitectura de PvZ2Native y PvZ-2-RE, Dynarmic, los cargadores ELF32/ELF64 y el sistema de compilación.
- Se eligió Windows x64 como único destino de host para este proyecto.
- Se auditó el PC: Windows 11 Pro x64, Intel Core i5-10400F, 16 GB de RAM, NVIDIA RTX 3050.
- Se comprobó Visual Studio 2022, MSVC x64, Windows SDK, CMake, Ninja, Git, .NET y Python.
- Se conservó la licencia MIT y se mantuvieron separados los binarios y recursos propietarios del repositorio.

### B. Compilación nativa Windows
- Se corrigieron incompatibilidades de MSVC relacionadas con chrono, carga dinámica POSIX/Windows, ELF y creación de directorios.
- Se preparó el build CMake/Visual Studio x64 y se conservó el script upstream Win32 sin utilizarlo para el build soportado.
- Se añadió el staging de z.dll al lado del ejecutable.
- El runtime x64 ha compilado satisfactoriamente varias veces.
- Se añadieron --config y validación estricta de argumentos. --help devuelve 0 y una opción desconocida devuelve 2.

### C. Herramientas de inspección y mods
- Se creó un inspector de paquetes Android para revisar manifests, package name, versionCode, ABI, ELF, nombres OBB y hashes.
- Se creó un gestor local de mods con manifiestos, perfiles, dependencias, conflictos, prioridades y generación de overlays separados.
- La última suite Python registrada fue 29/29 pruebas sintéticas correctas. No son pruebas de gameplay.
- Los overlays todavía no están montados automáticamente por el VFS del runtime.

### D. Seguridad y límites de integridad
- Se retiró la emulación de compras/facturación y la fabricación de recibos, firmas, tokens o catálogos.
- Los imports A32/A64 sin implementar fallan de forma explícita; no se devuelve un éxito inventado.
- La creación/unión de hilos A64 sigue siendo parcial y se rechaza explícitamente cuando no está soportada.
- Las operaciones de compra y validación de pagos permanecen deshabilitadas.

### E. Launcher y perfiles
- Se creó un launcher WPF para Windows x64 con .NET 10.
- Incluye biblioteca local, perfiles, archivado/reactivación, registro de builds, validación ELF, hashes, configuración por perfil/build y detección de la carpeta Mods.
- Se publicó una versión autónoma para Windows x64 y se verificó que abre una ventana responsiva.
- Se añadió importación de APK/XAPK/APKM/ZIP y almacenamiento compartido por contenido.
- Las rutas de preferencias y userdata están separadas por perfil/build, pero la persistencia real todavía no se ha verificado jugando.

### F. Importación de PvZ2 13.5.2 ROW real
- Se descargó un XAPK real de la versión 13.5.2 ROW en el almacén local del usuario.
- Tamaño total registrado: 1.001.915.936 bytes.
- SHA-256 del paquete: baf8956da089acd4eb658aff146360c8e2e2e496ca3bcb905c11eff8c5ce56c1, coincidente con el digest publicado por APKPure para ese paquete.
- El paquete contenía el APK base y main.1064.com.ea.game.pvz2_row.obb.
- El APK declara ABI ARM32. Se extrajeron localmente libPVZ2.so (43.997.528 bytes) y el OBB (935.854.080 bytes).
- El contenido se registró para el perfil Jugador 1 con la clave cac41c9be6a788c85e2790034fcdc2ebcfe77ed938fd491a5e082adaed176a5b.
- El hash publicado no demuestra por sí mismo que el certificado sea el oficial de EA ni que el archivo esté libre de malware. Esas verificaciones siguen pendientes.

### G. Cargador ELF y compatibilidad 13.5.2
- La biblioteca 13.5.2 utiliza GNU hash y no contiene DT_HASH.
- Se implementó lectura de GNU hash en ELF32 y se pudieron resolver 11.767 símbolos dinámicos de la biblioteca real.
- SDL/OpenGL inicializa una ventana/contexto y detecta OpenGL 4.6 de NVIDIA RTX 3050.
- La ruta normal sigue rechazando 13.5.2 porque no existe una huella/fingerprint verificada para esta compilación en kVersions.
- No se han reutilizado offsets de otras versiones ni se han inventado direcciones para forzar el arranque.

### H. Carpeta de pruebas y registros
- Se creó PRUEBAS_USUARIO_PVZ2PC con Launcher, Runtime, Compiladores, Pruebas e Informes.
- El launcher se publicó y se abrió desde esa carpeta.
- El runtime y z.dll se copian desde Release y se comparan por SHA-256.
- Se creó un registro global JSONL segmentado en REGISTRO_GLOBAL, con rotación de 5 MiB por archivo, mutex y sin borrado automático.
- El launcher registra SESSION_START y, cuando una sesión termina, importa runtime.log al registro global. La importación no es en directo.
- El directorio REGISTROS DE PROJECTO se ha preparado ahora como índice humano de continuidad; los cinco archivos originales estaban a cero bytes y se han rellenado en esta actualización.

## 3. Estado comprobado por componente

| Componente | Estado | Qué significa |
|---|---|---|
| Build Windows x64 | PASS | MSVC/CMake termina con BUILD_EXIT=0 |
| Launcher WPF | PASS parcial | Se ha abierto y respondía; quedan pruebas manuales completas de sus pestañas |
| Runtime --help | PASS | Ejecutable empaquetado devuelve código 0 |
| Validación argumentos | PASS | Argumento desconocido devuelve código 2 |
| Archivos reales 13.5.2 | PASS de integridad local | Tamaños y hashes registrados; no equivale a firma oficial |
| ELF32 GNU hash | PASS parcial | Resuelve 11.767 símbolos |
| SDL/OpenGL/GPU | PASS parcial | Contexto y GPU detectados; aún no renderiza el juego |
| Fingerprint 13.5.2 | BLOCKED | No existe entrada validada en kVersions |
| Constructores/JNI principal | BLOCKED | La sonda no demuestra la secuencia completa |
| Menú principal | NOT TESTED | No alcanzado |
| Partida real | NOT TESTED | No iniciada |
| Audio y controles en juego | NOT TESTED | No alcanzados |
| Guardado y persistencia | NOT TESTED | No comprobados durante una sesión real |
| Mods dentro del juego | BLOCKED | Overlays generados pero VFS aún no los monta |
| ARM64 | PARTIAL | Soporte de hilos A64 sin completar |

## 4. Última sesión técnica: qué se cambió

- Se comprobó en el código Java descompilado de 13.5.2 que Log.getComponent() devuelve la interfaz com/ea/nimble/ILog, no una instancia de la clase utilitaria Log.
- Se modificó el hook de Nimble para devolver un objeto ILog estable y compartido por GuestRuntime.
- Se añadieron respuestas locales silenciosas para los métodos ILog que utiliza el arranque.
- Se añadió almacenamiento del objeto ILog en GuestRuntime para evitar objetos distintos por hilo.
- Se compiló el runtime y se probó la sonda interna.
- Se amplió el muestreo de PC para el tramo final de los constructores y se activó el muestreo de hilos/nested callbacks únicamente cuando pc_sample está habilitado.
- La sonda mostró que el trabajador tid=2 repite una espera periódica con llamadas que se resolvieron a mutex/condición temporizada y reloj. No está demostrado que sea la causa del bloqueo principal.
- El último log de la sonda confirma que libPVZ2.so .init_array[1195] devolvió el control. No hay evidencia suficiente de que 1196–1202 terminen ni de que JNI_OnLoad de libPVZ2.so complete.
- Después del constructor 1195, el último muestreo del hilo principal terminó en PC 0x00001004; a continuación solo quedaron muestras del hilo secundario. El proceso de prueba se terminó manualmente para no dejarlo consumiendo recursos. No se registró como crash ni como éxito.
- Se corrigieron conversiones en mensajes printf para que los registros ARM32 no pasen valores uint64_t a formatos %x de forma incorrecta.
- La compilación final posterior a estos cambios terminó con BUILD_EXIT=0. Quedan avisos C4244 de conversiones uint64_t/uint32_t por revisar de forma individual.
- Se copiaron pvz2native.exe y z.dll a PRUEBAS_USUARIO_PVZ2PC/Runtime; los hashes de origen y copia coinciden.
- El runtime empaquetado --help devolvió 0.

## 5. Qué toca ahora

La tarea inmediata NO es diseñar el menú ni añadir mods. Es conocer con exactitud qué llamada de host/JNI deja de devolver el control después del último constructor confirmado.

Orden:
1. Instrumentar entrada/salida de dispatch_svc y handle_import_call con límites de registro, nombre de función/slot, thread id, PC, LR y secuencia.
2. Repetir la sonda con salida completa a archivos separados y localizar la última llamada BEGIN sin END.
3. Identificar la función exacta que no retorna y comprobar su ABI/semántica real contra el código descompilado o los imports reales.
4. Completar y registrar los constructores 1196–1202 y el JNI_OnLoad principal, sin omitirlos a ciegas.
5. Derivar una huella verificable de la biblioteca 13.5.2 y sus funciones JNI/lifecycle/surface.
6. Añadir una entrada 13.5.2 a kVersions solo cuando los datos estén respaldados por el binario exacto y pruebas reproducibles.
7. Probar la ruta normal hasta el menú. Después validar VFS/OBB/RSB/RSG, gráficos, controles, audio y guardado.
8. Jugar una partida real, cerrar, reabrir y comprobar persistencia.

## 6. Regla para comunicar el estado

La compilación del host, la ventana del launcher, la carga ELF, la detección de OpenGL y una sonda de constructores son pruebas distintas. Ninguna equivale a una partida jugable. Mientras no se alcance el menú y se pruebe una partida completa, la etiqueta correcta es NO JUGABLE y no corresponde publicar 1.0.0.


## 2026-11-08 — Avance decisivo: constructores y JNI principal completados

**Esta sección sustituye el estado de bloqueo de la sonda descrito en las secciones anteriores.** El historial antiguo se conserva como contexto.

### Resultado demostrado
- Se analizó el binario ROW 13.5.2 ARM32 exacto. Su libPVZ2.so declara **1.202 entradas .init_array**, índices válidos 0–1201. El loader registra 1.203 constructores al sumar las entradas de los tres módulos cargados.
- La última sonda PRUEBAS_USUARIO_PVZ2PC/Informes/jni_probe_final_cleanup.stdout.log registra el retorno de libPVZ2.so .init_array[1196] hasta [1201].
- JNI_OnLoad [libPVZ2.so] terminó con retorno 0x00010004, halt sentinel normal, 3 imports y 9 llamadas JNI.
- Se capturaron **15 métodos nativos registrados** de las clases Java del juego.
- El log termina con “finished safely before version-specific startup” y “PROBE_EXIT=0”.
- Esto demuestra que los constructores de los módulos y el JNI_OnLoad principal pasan por la sonda. **No demuestra que arranque el ciclo de vida del juego, que aparezca el menú ni que una partida sea jugable.**

### Causa técnica corregida
- Se confirmó que los callbacks ARM anidados reutilizaban el mismo SP de invitado. Un callback hijo podía sobrescribir FP/LR y variables locales del callback padre mientras este estaba pausado.
- Se cambió hook_call_guest para reservar una pila independiente por nivel: 8 niveles de 128 KiB (1 MiB total por hilo invitado que usa este mecanismo), con límite explícito de profundidad.
- La traza muestra direcciones diferentes para padre y callback anidado, por ejemplo SP 0x032965a0 en profundidad 0 y SP 0x032765a0 en profundidad 1.
- Se mantuvo el JIT de callback reutilizable solo en profundidad 0; los callbacks reentrantes usan contexto JIT profundo independiente.
- El contexto TLS reutilizable se asocia al GuestRuntime propietario y se reinicia si cambia la sesión, para no reutilizar un JIT ligado a otra imagen/runtime.
- También se había implementado pthread_once con std::call_once y registrado CRYPTO_THREAD_run_once, con sincronización real entre llamadas concurrentes.

### Cierre de la sonda
- La sonda crea un trabajador invitado tid=2 en el constructor 1195 (start=0x0221a20c, arg=0x031917a0). La traza lo muestra repitiendo una espera/ciclo entre 0x022a2274, 0x022a22a0 y 0x022a2358.
- Se añadió la limpieza de diagnóstico en el mismo orden de vida de la sesión: audio::shutdown(), join_leftover_guest_threads(), liberar JIT principal, desvincular imagen y liberar ELF/runtime.
- Con esta limpieza, la sonda completa termina con código 0 y el proceso pvz2native.exe ya no queda activo.
- **Límite:** no aparece una línea explícita “[thread 2] finished” en el log. El tipo exacto del trabajador y su terminación individual deben confirmarse; no se etiqueta como hilo de audio sin evidencia.

### Build distribuido a pruebas
- compile-msvc.bat completó el build Release x64 con código 0.
- EXE Release y Runtime SHA-256: 09358FE6353D9685B347DAE1F5C661C6CB695FD80C1DB44962462E5E8D89F6A4.
- z.dll Release y Runtime SHA-256: 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE.
- Runtime empaquetado --help: código 0.
- Persisten warnings C4244 de conversiones uint64_t/uint32_t en dynarmic_config.cpp; no se han silenciado ni declarado resueltos.

### Estado y siguiente prioridad
**Estado global: NO JUGABLE todavía.** El bloqueo de la sonda de constructores/JNI ya está superado. El bloqueo principal ahora es la ruta normal: obtener fingerprint verificado de 13.5.2, derivar de sus 15 registros JNI las entradas lifecycle/surface y añadir su perfil de versión solo con evidencia del ELF exacto. Después habrá que arrancar GameApp, cargar OBB/RSB/RSG, mostrar el menú y probar render/controles/audio/guardados y una partida completa.


## 2026-11-08 — Identificación parcial de tid=2 y nueva validación

- Se añadió diagnóstico a \`libc_pthread.cpp\`: \`pthread_create\` registra LR, atributos, rutina de inicio, argumento y las primeras ocho palabras del bloque de argumento. No cambia la semántica de creación.
- Se añadió \`fflush(stdout)\` después del mensaje de fin de los hilos invitados para evitar perder esa evidencia por buffering.
- La nueva sonda \`jni_probe_tid2_identity.stdout.log\` confirma \`pthread_create\` durante \`.init_array[1161]\`, tid=2, start \`0x0221a20c\`, arg \`0x031917a0\`; el bloque contiene callable \`0x022a21f0\` y contexto \`0x03191740\`.
- Desensamblado y PLT identifican un proxy de hilo que invoca la callable, libera su bloque y llama a \`pthread_exit\`. La callable conduce al worker \`0x022a2200\`, que usa mutexes, condición temporizada y una cola de tareas. El propietario y el subsistema exacto aún no están identificados.
- Corrección de cronología: el hilo se crea en constructor 1161; las notas anteriores que decían 1195 quedan supersedidas.
- En esta ejecución retornan \`.init_array[1196–1201]\`, JNI_OnLoad devuelve \`0x00010004\` y quedan registrados 15 métodos nativos. La limpieza posterior no termina porque tid=2 sigue esperando; se detuvo manualmente el proceso identificado. \`PROBE_EXIT=-1\` no es un crash confirmado.
- Build Release x64: BUILD SUCCESSFUL, exit 0. EXE SHA-256: \`812EDF7FE623E74100EFC1E9438F53D6ABC8B671E7BA7CC1A67EFEB3BC702118\`. z.dll SHA-256: \`4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE\`. Release y Runtime coinciden.
- Runtime \`--help\`: exit 0. \`git diff --check\`: OK. Suite Python de herramientas: 29/29 OK en esta sesión.
- No se ha alcanzado el arranque normal, el menú ni una partida. Estado global: NO JUGABLE.

El análisis detallado está en \`PRUEBAS_USUARIO_PVZ2PC/Informes/ANALISIS_TID2_2026-11-08.md\`.


## 2026-11-08 — M0.8.4: pthread detached respetado y preflight con salida limpia

- Se confirmó en el constructor 1161 la secuencia pthread_attr_init → pthread_attr_setstacksize(0x10000) → pthread_attr_setdetachstate(1) → pthread_create → pthread_attr_destroy. El valor 1 solicita PTHREAD_CREATE_DETACHED; PLT slot 260 es pthread_attr_setdetachstate.
- Causa del atasco anterior: el shim aceptaba pthread_attr_setdetachstate mediante c_ok y pthread_create ignoraba el parámetro attr. De esa forma trataba el hilo detached del juego como joinable y join_leftover_guest_threads() esperaba una finalización que no se produce en este preflight.
- Corregido GuestRuntime y libc_pthread.cpp: estado detach por dirección de atributo, init joinable, setter validado, destroy elimina estado; create respeta detached, detach comparte la misma ruta y el resultado detached transitorio se limpia al finalizar el worker.
- La rama PVZ2_JNI_PROBE ahora apaga audio host, vacía logs y termina el proceso aislado mediante std::_Exit; no libera guest memory mientras el detached worker podría acceder a ella. Solo se aplica al preflight diagnóstico, no al camino normal de juego.
- Build Release x64: BUILD SUCCESSFUL exit 0; Runtime EXE/z.dll sincronizados con Release. --help exit 0; suite Python 29/29; git diff --check exit 0.
- Nueva sonda jni_probe_detach_fixed.stdout.log: se registra detach=1, detached guest thread tid=2, constructores 1196–1201, JNI_OnLoad 0x00010004, 15 nativos, marcador seguro y PROBE_EXIT=0 por sí mismo en 38,30 s. Cero procesos pvz2native.exe tras la prueba.
- No aparece [thread 2] finished: el host cierra el proceso completo por _Exit; la terminación individual del worker no está demostrada. La ruta normal de apagado debe validar el lifecycle del propietario.
- Informe de detalle: PRUEBAS_USUARIO_PVZ2PC/Informes/ANALISIS_TID2_2026-11-08.md.

**Estado global: NO JUGABLE.** El preflight está superado y ahora cierra limpiamente, pero no se ha ejecutado GameAppInitialize, no hay menú ni partida. Falta fingerprint 13.5.2 y validación de lifecycle/surface/frame.


## 2026-11-08 — M0.8.5: arranque normal de 13.5.2 alcanza el bucle de frames

**Estado global: NO JUGABLE.** Esta actualización sustituye la afirmación anterior de que el arranque normal se bloqueaba antes de GameApp/fingerprint.

### Cambios de compatibilidad
- Se registró `strtoll_l` y `strtoull_l` mediante el conversor de 64 bits existente. La cuarta cadena de argumentos es `locale_t`; el runtime solo ofrece locale C.
- Se añadió `sincosf` con la ABI ARM32 softfp y validación de ambos punteros de salida.
- Se añadió `__vsprintf_chk` con validación de `object_size`, límites de memoria invitada y fallo explícito ante desbordamiento.
- Copias previas guardadas en `PRUEBAS_USUARIO_PVZ2PC/Informes/SourceBackups/M0.8.5`.

### Build y pruebas
- Release x64: BUILD SUCCESSFUL mediante `compile-msvc.bat`.
- SHA-256 EXE: `EF31FE6682F5E5628615C2213A0427B07B8E5FBA136F583C9F3044D2FCA0EAEC`.
- SHA-256 z.dll: `4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE`.
- Smoke test CLI: `--help` = 0; argumento desconocido = 2.
- Suite Python: 29/29 tests OK.
- Runtime aislado: `PRUEBAS_USUARIO_PVZ2PC/Runtime/M085`; perfil separado `M085Preflight` y `persist_saves=0`. No se utilizó el perfil normal del jugador.

### Resultado de arranque real
- Las 1.202 entradas `.init_array` de `libPVZ2.so` (índices 0–1201) devolvieron el control.
- `JNI_OnLoad [libPVZ2.so]` devolvió `0x00010004`.
- `Native_GameAppInitialize`, `Native_applicationWillFinishLaunching` y los callbacks de lifecycle/superficie se ejecutaron.
- El OBB indexó 9.425 archivos de 2.666 RSG; el indexador omitió 25 entradas.
- Se creó la ventana real `PvZ 2: RE - 59 FPS`; se registraron más de 1.500 callbacks de frame.
- Captura de ventana: `PRUEBAS_USUARIO_PVZ2PC/Informes/captura_m085_printwindow.png`. El área de juego aparece negra; no hay menú visible.
- No aparecen imports A32 nuevos sin implementar en este log; los tres imports reparados ya no detienen este arranque.

### Bloqueos actuales demostrados
- `Native_onDrawFrame[1]` registra que no retornó: SP 162 palabras por debajo del esperado. El mensaje de retorno posterior no debe contarse como retorno normal de esa llamada.
- Cuatro llamadas a puntero nulo en LR offsets `0x750bc4`, `0x855734`, `0x217791c` y `0x2334271`.
- OpenGL compila shaders, pero la primera composición final muestreada da 0/9 píxeles no negros; se registran uploads de `screenMatrix` con NaN/Inf.
- `size("ASSET:main.pak") -> -1`; el índice OBB existe, pero la lectura/obtención de recursos debe validarse individualmente.
- Falla la escritura de `snapshot2.dat.tmp` y `SavePackage` de la tabla Player profiles.
- `mmap` sigue rechazándose deliberadamente con MAP_FAILED/ENOMEM; falta comprobar si los mapas solicitados por esta versión necesitan soporte real.
- Audio, entrada real, menú, nivel, guardado/reapertura y salida al menú no están validados.

### Siguiente prioridad
1. Localizar el origen de los cuatro punteros nulos y la desviación de SP del segundo frame.
2. Comparar el framebuffer interno y la composición final para localizar por qué la ventana queda negra; revisar matriz, texturas y recursos reales.
3. Auditar el acceso a RSB/RSG y la resolución del esquema ASSET; no asumir que indexar equivale a cargar los recursos.
4. Reparar la ruta de userdata/creación de snapshots y decidir con pruebas si hace falta implementar mmap para el caso real.
5. Alcanzar el menú visible; después probar input, audio, una partida completa y persistencia.

**No se ha alcanzado una versión jugable.** La ventana a 59 FPS es un avance de ejecución, no evidencia de menú ni gameplay.

---

## Plan M0.8.6 — 2026-11-08 (Próximo hito)

### Análisis de causa raíz (completado en esta sesión)

1. **Matriz `screenMatrix` corrupta (NaN/Inf) → Ventana negra**
   - Causa: `gl_glViewport` recibe `width=0` en el framebuffer 0 (composite pass).
   - El comentario en `libgles.cpp:555-558` lo documenta: el motor lee x/y/w/h de un cache de render-state con stride 124 (`sub_ABC650`), pero **w cae en y y h cae en w** (desplazado una entrada).
   - Resultado: `glViewport(0, 0, 0, 1280)` → proyección ortográfica `2/width = 2/0 = inf` → vértices NaN → rasterizador no emite fragmentos → pantalla negra.
   - El fix actual en `gl_glViewport` sustituye viewport degenerado por tamaño drawable, pero **solo se aplica cuando `g_bound_fbo == 0`**. El problema es que el **frame 1** (y frames subsiguientes que fallan) **no usan framebuffer 0 en ese momento**; usan un FBO offscreen.

2. **SP desviado en `Native_onDrawFrame[1]` (162 palabras profundo)**
   - El frame 1 salta a `0x00000000` (puntero nulo) desde LR `0x2334271` **antes** de que la función retorne normalmente.
   - Esto rompe el frame pointer / stack frame y la comprobación SP al final de `run_guest_call` detecta la desviación.
   - El "returned" log posterior es un artefacto del halt sentinel, **no un retorno real**.

3. **Cuatro llamadas a puntero nulo (Null Call) en LR offsets:**
   - `0x750bc4` (frame 6)
   - `0x855734` (frame 7)
   - `0x217791c` (frame 13)
   - `0x2334271` (frame 1)
   - Todos corresponden a **vtable slots no inicializados** (el log dice "branch to 0x00000000 -- a null/uninitialised function pointer").
   - El `ExceptionRaised` en `dynarmic_config.cpp` detecta esto correctamente: es un `NoExecuteFault` por debajo de la trampoline table → objeto con vtable a cero.

4. **Fallo `fopen("./No_Backup/snapshot2.dat.tmp")`**
   - Directorio `userdata` **no existe** en el host (`Profiles/M085Preflight/GameData/.../userdata` está vacío).
   - `libc_stdio.cpp:c_fopen` llama a `fopen(hpath.c_str(), mode.c_str())` sin crear directorios padres.
   - `vfs.cpp` traduce `./No_Backup/...` correctamente, pero **nadie crea el directorio antes de abrir**.
   - En `android_game_app.cpp:354` SÍ se crea `save_dir` para `prefs.dat`, pero **no `userdata_dir`**.

5. **`size("ASSET:main.pak") -> -1`**
   - El recurso `main.pak` no está en el índice RSB (o está comprimido).
   - `RsbIndex::find` normaliza a `MAIN.PAK` (mayúsculas, backslashes).
   - El log del indexador dice "9.425 files indexed from 2.666 RSGs (25 skipped)".

---

### Plan de trabajo M0.8.6 (orden de prioridad)

| Tarea | Descripción | Archivos a tocar |
|---|---|---|
| **M0.8.6.1** Crear `userdata_dir` antes de `fopen` | En `libc_stdio.cpp:c_fopen`, tras `vfs::translate`, crear `std::filesystem::create_directories(parent_path)` igual que hace `c_mkdir` y `android_game_app.cpp` para `prefs.dat`. | `pvz2native/src/dependencies/libc_stdio.cpp` |
| **M0.8.6.2** Fix viewport en **FBO offscreen** (scene pass) | El fix actual en `gl_glViewport` solo corrige `framebuffer 0` (composite). El pass de escena usa FBO ≠ 0 y pasa `width=0` → corrompe `screenMatrix` que se usa en el composite siguiente. Extender la corrección a **cualquier viewport con w==0 \| h==0** (con el mismo `pvz2_surface_width/height`). | `pvz2native/src/dependencies/libgles.cpp` (`gl_glViewport`) |
| **M0.8.6.3** Investigar cache de render-state (stride 124, `sub_ABC650`) | La raíz upstream es que el motor escribe mal su cache. Añadir log diagnóstico en `gl_glViewport` para ver `lr` y el valor que el motor pretendía escribir, y comparar con `sub_ABC650` en el ELF para confirmar el offset del bug. | `pvz2native/src/dependencies/libgles.cpp`, análisis ELF |
| **M0.8.6.4** Localizar vtables null → Null Calls | Los 4 LR offsets (`0x750bc4`, `0x855734`, `0x217791c`, `0x2334271`) apuntan a **call sites** que dereferencian vtables a cero. Usar `jadx` / desensamblador para identificar qué objetos no se construyeron (probablemente `AndroidAppDriver`, `AndroidAsyncIOFileDriver`, `SexyAppBase` o sus subobjetos). Cross-referenciar con `GameSymbols::probe` (driver_vtable, publish_thunk, file_driver). | `pvz2native/src/game/symbols.cpp` (probe offsets), desensamblado ELF |
| **M0.8.6.5** Validar índice RSB para `main.pak` | Comprobar si `MAIN.PAK` existe en `entries_` del `RsbIndex`. Si no, el motor no puede leer recursos principales → menú negro. Añadir log de "asset miss" con nombre normalizado. | `pvz2native/src/runtime/rsb_index.cpp`, `android_game_app.cpp:get_asset_file_size` |
| **M0.8.6.6** Build, test y registro | `compile-msvc.bat` → Release x64 → copiar a `PRUEBAS_USUARIO_PVZ2PC/Runtime/M086/` → ejecutar con `config.m086.ini` (persist_saves=1) → capturar ventana, logs, actualizar `ESTADO_ACTUAL.md`, `IMPLEMENTATION_LOG.md`, `TEST_REPORT.md`, `REGISTRO.md`. | Scripts de build, carpeta de pruebas |

---

### Criterios de éxito M0.8.6

1. `fopen("./No_Backup/...")` **no falla** (directorio creado).
2. Ventana muestra **algo que no sea negro total** (aunque sea splash/logo).
3. `Native_onDrawFrame[1]` **retorna con SP correcto** (sin mensaje "did NOT return").
4. **Cero** Null Calls nuevos en los primeros 10 frames.
5. `size("ASSET:main.pak")` devuelve **valor > 0** (recurso encontrado).
6. Logs y capturas guardados en `PRUEBAS_USUARIO_PVZ2PC/Informes/`.
7. `REGISTROS DE PROJECTO/*` actualizados con la entrada del hito.

---

### Estado global: **NO JUGABLE** (M0.8.6 en progreso)

La versión 1.0.0 sigue reservada hasta menú visible, partida completa, controles, audio y persistencia validados (POLITICA_VERSIONES.md).
---

## Actualización 2026-11-08 — M0.8.6, M0.8.7 y M0.8.8

M0.8.6 corrigió la traducción del directorio No_Backup como raíz completa userdata_dir y endureció c_mkdir. El log M086 muestra snapshot2.dat.tmp -> OK en el perfil aislado. La apertura del fichero no prueba un ciclo completo de guardado/relectura.

M0.8.7 localizó HttpTransactionError(J)V del ELF exacto 13.5.2 en 0x021B0640, validado mediante reubicación R_ARM_RELATIVE y desensamblado. Se mapeó únicamente para ROW 13.5.2. El callback encola fallo offline, sin respuesta HTTP satisfactoria ficticia. M087 registra dos llamadas y abre snapshot2.dat.tmp y global_save_data.hash.

M087GLProbe compiló el fragment shader plano magenta, pero el framebuffer de ventana siguió en 0/9 no negros. El fallo no puede explicarse solo por muestreo de textura; rasterización o destino del composite siguen bajo investigación. screenMatrix continúa recibiendo Inf/NaN. Frame 1 conserva SP anómalo y Null Call; los cuatro call sites continúan sin resolución.

M0.8.8 añadió una medición del backbuffer después del clear del host y después del frame invitado, además de consultas no invasivas de alpha test, logic op, polygon mode, multisample, sample coverage, sRGB, depth clamp, clip planes y buffers. Build Release: EXE F8FB3B38742563B95B010690A487EA78CF41FAB2FE426960F2FD748A9E28D235; z.dll 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE. CLI 0/2; Python 29/29; diff-check 0.

Runtime/M088 está preparado con M088GLProbe, persist_saves=0, debug_clear=1 y flat_fragment=1. Su ejecución se aplazó porque había otra instancia M086 activa, PID 44708, iniciada por timeout.exe con config.m086.ini. No se detuvo ni se lanzó una segunda instancia. No hay confirmación visual M088.

Estado global: NO JUGABLE. Menú, partida, input, audio y persistencia completa siguen pendientes.
 
## Actualización 2026-11-08 — A/B gráfico M088 y sonda M0.8.9

El A/B M088, con el mismo EXE y perfiles aislados, demuestra:
- flat_fragment=1: 9/9 muestras GL_BACK magenta (255,0,255,255).
- flat_fragment=0: 0/9 muestras no negras (0,0,0,255), mismo clear, viewport, buffers y estados GL.
- Estado consultado sin alpha test, logic op, wireframe, sample coverage, sRGB, depth clamp o clipping. El destino y el dibujo constante sí funcionan; el fallo está en el shader original o las entradas que consume.
- Frame 1 aún tiene Null Call LR 0x2334271 y SP 162 palabras bajo el esperado; tras el halt FBO1 queda activo.

M0.8.9 añade fragment_probe: 1 textura cruda, 2 color varying, 3 texture*color sin premultiplicar y 4 UV gradient. flat_fragment conserva magenta y tiene prioridad. La prueba solo afecta al shader compuesto con texVarying0/colorVarying/sampler2D tex.

Release EXE D8BBD8EBED7FC5D3BCAADAB5E200D40B0E37701CC1AA74BDB5B0FDEC5AA66AE5; z.dll 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE. CLI 0/2, Python 29/29, diff-check 0. Runtime/M089 preparado con cuatro configs y perfiles separados; ejecución pendiente por otra instancia M086 externa PID38860 bajo timeout.exe. No se detuvo ni se solapó otra ventana.

Estado global NO JUGABLE.
 
### Resultados M0.8.9 — textura y color varying

Probe 1 (raw texture) produce 6/9 muestras RGB no negras; se registran valores como 56,240,142,255, 32,242,142,255, 121,108,111,255 y tres negras. Por tanto texture2D/UV sí obtienen color en parte del composite; la textura no está completamente vacía ni negra.

Probe 2 (vertex colour) da 9/9 píxeles blancos 255,255,255,255. El color varying no es negro. Se aplicó en fragment shaders con IDs 7,9,16,18 por coincidir con la interfaz diagnosticada.

Próximo: ejecutar probe 3 (texture*color, sin premultiply) para comparar con el original que además ejecuta color.rgb *= color.a. Probe 4 (UV gradient) queda como apoyo. No corregir shader todavía sin esa evidencia.

Los procesos M089Texture PID45200 y M089Colour PID33292 fueron detenidos tras guardar logs. Una instancia M086 externa PID45980, config.m086.ini, apareció al intentar iniciar probe 3 (CreationDate 04:25:02); no se cerró ni se inició otro proceso de juego.
 
### Resultado probe3 y M0.8.10 — 2026-11-08

Probe3 (texture*color sin premultiplicar) produce 6/9 píxeles no negros, con exactamente los mismos nueve RGBA que el raw texture probe. Probe2 sigue dando 9/9 blanco. Esto indica que textura/UV, color varying y producto directo funcionan; la diferencia que deja negro al shader original se concentra en el código adicional de variable local o en color.rgb *= color.a y salida del valor local. No declarar aún que la operación alpha es la causa.

M0.8.10 añade dos modos que reproducen esa diferencia:
- 5: lowp vec4 color = texture2D(...) * colorVarying; gl_FragColor=color; sin multiplicación alpha.
- 6: mismo bloque local, incluye color.rgb *= color.a, y escribe color.
La primera compilación tropezó con un acceso privado preexistente en android_game_app.cpp (rsb_index.entries_); se respaldó y cambió a método público rsb_index.size(). Build Release correcta: EXE 20F5D5A98E165C395E688632B22E9C92E4E2BE1C79A116254C675C35C81B7A40; z.dll 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE. CLI 0/2, Python 29/29, diff-check 0.

Runtime/M0810 preparado con perfiles separados. La ejecución de probe5/6 espera a que M086 externo PID22736 (config.m086.ini, desde 04:32:52) termine. No se detuvo ni se abrió otra instancia simultánea.
 
Probe5 de M0.8.10 (variable local sin alpha multiply) también produce 6/9 muestras no negras, con los mismos RGBA que los probes 1 y 3. Los shaders 7, 9, 16 y 18 muestran local-colour-no-alpha-multiply. Esto prueba que la variable local lowp vec4 color y gl_FragColor=color funcionan. El delta que resta frente al shader original es la instrucción color.rgb *= color.a. Probe6 debe confirmar si esa línea concreta causa el negro. M086 externo PID43776 sigue activo; no se lanzó el modo6.
 
Probe6 de M0.8.10 reproduce la variable local y color.rgb *= color.a. Resultado: 6/9 píxeles no negros, pero muy oscuros: 0,2,1; 46,41,42; 26,31,27; 50,49,45; máximo sum RGB=144. Esto es mucho más oscuro que probe5, pero no es negro absoluto. El original medido en M0.8.8 sí era 0/9. No afirmar que el alpha multiply sea toda la causa.

Se preparó config.original.ini con fragment_probe=0, perfil M0810OriginalControl, para ejecutar el shader original en M0.8.10. Una instancia M086 externa PID46180, parent timeout.exe PID32472, inició 04:40:11 y bloqueó el lanzamiento seguro. No se detuvo.
 
El control original M0810 (fragment_probe=0) se ejecutó en perfil M0810OriginalControl y dio exactamente la misma salida que probe6: seis píxeles no negros, pero muy oscuros (0,2,1; 0,2,1; 0,2,1; 46,41,42; 26,31,27; 50,49,45), máximo sum RGB=144, más tres negras. Por tanto, el shader original de la build actual es equivalente al modo6 a nivel de salida. El resultado de M088 (0/9 negro absoluto) no se reproduce en M0810 y no debe presentarse como estado actual.

snapshot2.dat.tmp abre OK. Frame1 sigue con Null Call LR0x2334271, SP -162 palabras y FBO1 tras el halt. Los otros tres call sites nulos siguen. Se cerró solo PID34828 (propio) tras guardar normal_boot_1352_m0810_original.stdout.log.
 
M0.8.11 añade dos probes de alfa al fragment_probe: modo7 representa color.a en RGB gris con alpha de salida constante; modo8 emite explicitamente vec4(color.rgb * vec3(color.a), color.a). El objetivo es comprobar si el alfa interno es realmente bajo y si el compound assignment se comporta distinto de una expresión vectorial. Los cambios fuente están hechos y se guardaron backups; build y ejecución aún no confirmados. No se tocó el shader original.

## Continuidad M0.8.13 — 2026-11-08

M0.8.13 introduce la paridad Java de Resources_GetAssetFileInfo (disco primero, RSB después). La rama de disco está verificada en Runtime/M0813/m0813.stdout.log para global_save_data.hash (24 bytes), global_save_data (941 bytes) y el OBB. Build Release x64 y CLI --help/argumento inválido pasan.

Persisten los bloqueos de juego: frame 1 no retorna normalmente; cuatro NULL CALL sites 0x2334271, 0x750bc4, 0x855734 y 0x217791c; screenMatrix no finita y composite muy oscuro; MAIN.PAK ausente del índice RSB. No se ha alcanzado menú ni partida. Estado NO JUGABLE.

Pista nueva: el primer NULL CALL se produce tras abrir los saves y el volcado de memoria contiene un banco Wwise BKHD/AkSilence. Investigar la inicialización real del servicio/objeto de audio a partir del ELF 13.5.2 y de la cadena de llamadas; no crear vtables ni devolver callbacks inventados. Informe completo: PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0813_20261108.md.

## Continuidad M0.8.14 — 2026-11-08

Se aisló el primer bloqueo: el slot global candidato 0x02b9a794 permanece en 0 durante los ocho checkpoints del arranque, incluida la creación de superficie y el primer ciclo de frames. Native_onDrawFrame[1] ejecuta BLX r2 con r2=0 en ELF VA 0x0233426e. La hipótesis principal es un servicio nativo de archivos/recursos no creado o no publicado, posiblemente AndroidAsyncIOFileDriver; aún falta demostrar identidad exacta y localizar su constructor. La extracción independiente PopStudio 6.1 confirma que el OBB contiene miles de recursos y bancos BNK/WEM; por ello, los bytes BKHD/AkSilence del stack no bastan para culpar a la ausencia de bancos de audio. Se separan cinco líneas de trabajo en el informe M0814. Estado NO JUGABLE.


## 08/11/2026 — M0815/M0816: watchpoint y censo JNI ampliado
- Se instrumentó de forma diagnóstica el rango global cargado 0x02b9a778–0x02b9a7d8 antes de los constructores; no se modifica la memoria del juego.
- M0815 registró dos escrituras de .init_array[1178] en +0x58 y +0x5C, ambas con 0xFFFFFFFF. No se registró escritura en el campo candidato +0x1C (0x02b9a794).
- El constructor es real, pero estas escrituras no inicializan el campo que causa la llamada nula. La clase propietaria y el escritor esperado siguen sin identificar.
- M0816 amplió el censo JNI a 128 entradas; registró 85 métodos durante el arranque. Resources_GetUserDataFolder se invocó una vez y aparece conectado al hook, por lo que la hipótesis concreta de que nunca se registre o nunca se llame pierde fuerza.
- Se observan varias llamadas Glue/CSDK/Nimble sin implementar, aún sin relación causal probada con el bloqueo.
- El primer Native_onDrawFrame vuelve a registrar cuatro sitios de llamada nula. El proceso siguió en el bucle del host hasta aproximadamente el frame 47507, pero eso no prueba renderizado correcto ni jugabilidad.
- No se ha creado un arreglo artificial ni una primera versión jugable. Informe completo: PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0815_M0816_WATCHPOINT_JNI_20261108.md.


## Actualización más reciente — M0815/M0816 — 2026-11-08

### La versión 13.5.2 ya está identificada
- La entrada `13.5.2-row-arm32` existe en `pvz2native/src/game/symbols.cpp`.
- Fingerprints: GameAppInitialize `0xE28DB01CE92D4FF0`; Native_onDrawFrame `0xE79F0000E59F0024`.
- M0816 confirma en log: `libPVZ2.so identified as 13.5.2-row-arm32 ... verified`.
- La tabla incluye los natives GameAppInitialize, Application lifecycle, SurfaceCreated/Changed y onDrawFrame. No volver a tratar la falta de fingerprint como bloqueo actual.
- M0816 pasó por GameAppInitialize, WillFinishLaunching, LifecycleObserver, WillBecomeForeground, SurfaceCreated, SurfaceChanged y DidBecomeActive.

### Watchpoint del primer NULL CALL
- M0815 armó vigilancia de escritura antes de los constructores en el rango runtime `[0x02b9a778,0x02b9a7d8)`, base ELF relativa `0x02a9a778`.
- El campo candidato que consume el primer fallo es runtime `0x02b9a794` = contexto + `0x1C`. En los checkpoints siguió en cero.
- `.init_array[1178]` escribió `0xFFFFFFFF` en `+0x58` y `+0x5C`; no se observó escritura en `+0x1C`.
- El primer frame alcanza ELF VA `0x0233426e`, instrucción `BLX r2`, con `r2=0`, LR `0x02434271`. No retorna normalmente; SP queda 162 palabras bajo el esperado.

### JNI
- M0816 amplió el límite del censo a 128 líneas y registró 85 métodos en el informe inicial.
- `SexyAppFrameworkActivity.Resources_GetUserDataFolder` aparece una vez y resuelve al hook existente. `Resources_GetAppSupportDataFolder`, `Resources_GetCacheDataFolder` y `Resources_GetAssetFileInfo` también aparecen.
- Se identificaron llamadas Glue/CSDK/Nimble no implementadas como pistas, no como causas probadas. Ver log M0816 para la lista completa.

### Resultado de ejecución
- Cuatro NULL CALL sites continúan: `0x2334271`, `0x750bc4`, `0x855734`, `0x217791c`.
- M0816 alcanzó aproximadamente el frame host 47.507, con 27 imports y 5 JNI por muestra de frame; el primer frame invitado no retornó normalmente. No es prueba de menú ni gameplay.
- M0815 se detuvo manualmente tras >3.600 frames de diagnóstico. M0816 ya no estaba activo en la comprobación final; el motivo de su salida no está identificado.
- No se escribió ningún puntero artificial ni se modificó el OBB.
- Informe: `PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0815_M0816_WATCHPOINT_JNI_20261108.md`.
- Estado global NO JUGABLE. Próxima prioridad: demostrar la identidad y el escritor legítimo del objeto/slot en `0x02b9a794`; separar la rama JNI Glue/CSDK y los otros tres null calls; render y MAIN.PAK son ramas distintas.

## M0.8.18 - 2026-11-08 - Slot 0x02a9a794: publicador localizado y no alcanzable

Informe: `PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0818_OWNERSHIP_SLOT_20261108.md`.

Avance real: el diagnostico del primer frame deja de ser una hipotesis sobre RTTI.
- El slot `0x02a9a794` es un global independiente del bloque `.bss` `0x02a9a750...0x02a9a7cc`
  (cada global del bloque tiene su propia `R_ARM_RELATIVE` en el GOT `0x029e160c...0x029e16a4`).
- Su unico escritor es la funcion `0x023328bc`: `0x02332cb2` publica el objeto y llama a su
  virtual `+8`; `0x02332d02` publica `0` en la ruta de fallo.
- `0x023328bc` no tiene ninguna rama, referencia PC-relativa ni relocacion que la nombre:
  es inalcanzable en este binario. El watchpoint que nunca vio escrituras en `+0x1c` decia
  la verdad.
- Datos corregidos: `global.app` (`0x02a9a764`) era un byte de guarda de `init_array[1176]`;
  los natives del ciclo de vida son ARM y parte de los campos `probe` se derivaron con el
  decodificador equivocado (`publish_thunk` descartado).
- Codigo: retirada la llamada experimental al constructor `0x021a0828`.
- Build `ab2cc61f...` probada en M0818: 4.428 frames (normal) y 1.620 (flat), mismos 4
  NULL CALL, frame 1 no retorna normalmente (SP 162 palabras), 27 imports fijos en regimen.
- Estado global: NO JUGABLE. Siguiente: quien debia llamar a `0x023328bc`.

## M0.8.19 - 2026-11-08 - Correccion: la premisa del slot unico era un error de lectura

Informe: `PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0818_OWNERSHIP_SLOT_20261108.md`.

- `stores` en el bloque `0x02a9a740:0x02a9a7e0` devuelve **282** impactos, no 2. Los
  "2 stores" de M0.8.18 salieron de un `tail` truncado, no del recuento del comando.
- `xref.py` decodifica todas las funciones como Thumb en `stores`/`callers`/`scan`/`dwords`
  (lineas 344, 435, 540, 585). Sus "0 callers" no son prueba de inalcanzabilidad.
- El cuerpo del supuesto publicador (`0x023328bc..0x02332ea8`, 1516 bytes) es Thumb al
  100 % y contiene `movs r0,#0; str r0,[r5,#0x1c]; beq` con `beq` constante: pone el global
  a 0, no publica ni llama a ninguna virtual.
- Los NULL CALL se deduplican (`static std::set`, `dynarmic_config.cpp:578`) y son eventos
  de arranque; `lr=0x02434271` cae en el copy ctor de `EA::Nimble::Json::Value::CZString`.
- Se retiran, por tanto, dos conclusiones de M0.8.18; siguen validas la separacion de
  globals, la correccion de `global.app` y las medidas de ejecucion.
- Siguiente: escaner con modo por funcion y reidentificacion del escritor real.

### 7. El recuento de escritores sigue SIN establecerse (2026-11-08)

Reescaneo con modo por funcion (52.710 funciones decodificadas, 25.855 omitidas por no
decodificar limpiamente en ningun modo): **0 stores** en `0x02a9a740..0x02a9a7e0`.
Es un **falso negativo**: el rastreador implementado solo maneja la forma de 3 operandos
`add rD, rX, #imm`, pero `0x023328bc` obtiene su base con `add r1, pc` (2 operandos), de modo
que `fp` queda desconocido y el store `0x02332cb2` resulta invisible.

Por tanto los tres recuentos de este ciclo son inconsistentes:

| metodo | resultado | veredicto |
|---|---|---|
| `xref.py stores` (Thumb-only) | 282 impactos | no fiable: decodifica ARM como Thumb |
| recuento citado en M0.8.18 | 2 | no fiable: salida truncada |
| reescaneo con modo por funcion | 0 | no fiable: falta `add rD, pc` de 2 operandos |

Ninguno se usa como evidencia. Lo unico establecido por **lectura directa de instrucciones**
(no por escaner) es la semantica del tramo `0x02332cac..0x02332cb6` descrita en el punto 3, y
que `0x023328bc..0x02332ea8` es Thumb al 100 % frente al 1 % en ARM.

Requisito para cerrar la pregunta: un unico escaner con (a) modo por funcion verificado contra
`.ARM.exidx`, (b) propagacion de `add rD, pc` en ambas formas, (c) contraste con la salida
completa (sin `tail`) y (d) prueba de regresion con el tramo `0x02332cb2` como caso conocido.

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
