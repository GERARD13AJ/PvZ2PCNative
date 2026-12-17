# Análisis de tid=2 — 2026-11-08

**Binario investigado:** Plants vs. Zombies 2 ROW 13.5.2, ARM32.  
**Biblioteca:** \`libPVZ2.so\` exacta importada en el perfil local.  
**Objetivo:** identificar el hilo creado durante los constructores y entender por qué la limpieza de la sonda puede quedarse esperando.

## Evidencia de creación

En \`jni_probe_tid2_identity.stdout.log\` aparece dentro de \`.init_array[1161]\`:

- Importación \`pthread_create\`, retorno en LR \`0x0221a140\`.
- Start routine: \`0x0221a20c\`.
- Argumento: \`0x031917a0\`.
- Resultado: tid \`2\`, status \`0\`.
- Las primeras palabras del argumento son \`0x022a21f0\` y \`0x03191740\`.

**Corrección histórica:** el log demuestra que el \`pthread_create\` de tid=2 ocurre durante el constructor **1161**, no durante el 1195. La nota anterior que lo situaba en 1195 queda sustituida por esta evidencia.

## Cadena de llamadas desensamblada

- \`0x0221a20c\` lee dos palabras del argumento: función \`0x022a21f0\` y contexto \`0x03191740\`; llama a la función con el contexto como \`r0\`.
- Después libera el bloque de argumento mediante el PLT de \`operator delete(void*, unsigned int)\` y llama a \`pthread_exit\`. Es un proxy de hilo para invocar una callable.
- \`0x022a21f0\` es un pequeño thunk que termina saltando a \`0x022a2200\`.
- El cuerpo en \`0x022a2200\` trabaja con una estructura de cola: consulta un contador en \`+0x54\`, usa bloqueos y condición, y recorre el trabajo pendiente.
- La rutina usa los PLT identificados como \`pthread_mutex_lock\` (\`0x02997840\`), \`pthread_mutex_unlock\` (\`0x02997850\`), \`gettimeofday\` (\`0x02997420\`), \`pthread_cond_signal\` (\`0x02997bd0\`) y \`pthread_cond_timedwait\` (\`0x02997be0\`).
- El muestreo en \`0x022a2358\` muestra \`r0=0x6e\` (110), compatible con el timeout de la espera temporizada.
- La rutina consulta también un byte en \`contexto + 0x48\`; su significado exacto y quién lo modifica siguen sin demostrarse.

El patrón es el de un trabajador que espera tareas en una cola. **No se ha identificado el propietario ni el subsistema exacto.** No debe etiquetarse como hilo de audio por intuición. Tampoco coincide con el hilo específico \`bq_pump_thread\` creado por nuestra capa OpenSL ES, que usa otro trampoline y argumento cero; esto no excluye que el propietario de este worker pertenezca a algún motor que use audio.

## Resultado de la nueva sonda

- Los constructores finales \`1196–1201\` retornan.
- \`JNI_OnLoad [libPVZ2.so]\` devuelve \`0x00010004\`.
- Se registran los 15 métodos nativos y aparece el marcador de finalización segura antes del arranque version-specific.
- Después, tid=2 continúa en el bucle de espera. La limpieza ejecuta \`audio::shutdown()\` y llega a la unión de los hilos restantes, pero el proceso no termina por sí solo.
- Tras 169,55 s se verificó la línea de comandos del proceso PID 3008 y se detuvo **solo ese proceso de diagnóstico**. El archivo termina en \`PROBE_EXIT=-1\`; ese valor refleja la terminación manual del host, no un crash demostrado del binario invitado.
- No queda ningún proceso \`pvz2native.exe\` abierto.

**Log:** \`PRUEBAS_USUARIO_PVZ2PC/Informes/jni_probe_tid2_identity.stdout.log\`  
**Stderr:** \`PRUEBAS_USUARIO_PVZ2PC/Informes/jni_probe_tid2_identity.stderr.log\`

## Build y pruebas del host

- \`compile-msvc.bat\`: Release x64, BUILD SUCCESSFUL, exit 0.
- SHA-256 EXE Release y Runtime: \`812EDF7FE623E74100EFC1E9438F53D6ABC8B671E7BA7CC1A67EFEB3BC702118\`.
- SHA-256 \`z.dll\` Release y Runtime: \`4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE\`.
- Runtime \`--help\`: exit 0.
- \`git diff --check\`: sin errores.
- \`python -m unittest discover -s tools\\tests -p test_*.py -v\`: 29/29 OK.

## Pendiente

1. Identificar el dueño de la estructura \`0x03191740\` y la semántica del byte \`+0x48\`.
2. Localizar la ruta real que señala y despierta al worker para su cierre normal; no escribir flags ni cancelar/detachar el hilo a ciegas.
3. Repetir una sonda que termine limpiamente y demuestre la finalización individual del hilo.
4. Derivar el fingerprint 13.5.2 y las funciones JNI/lifecycle/surface respaldadas por este ELF.

**Estado global: NO JUGABLE.** Esta investigación no inicia GameApp, no muestra el menú y no prueba una partida.


## 2026-11-08 — Causa de la espera de limpieza y corrección aplicada

### Causa confirmada en el ELF

El constructor 1161 ejecuta exactamente esta secuencia (visible en jni_probe_tid2_identity.stdout.log):

1. pthread_attr_init(attr=0x15ffff50).
2. pthread_attr_setstacksize(attr, 0x10000).
3. pthread_attr_setdetachstate(attr, 1).
4. pthread_create(..., attr=0x15ffff50, start=0x0221a20c, arg=0x031917a0).
5. pthread_attr_destroy(attr).

La tabla PLT del ELF identifica el slot 260 como pthread_attr_setdetachstate; el desensamblado de la función llamante carga r1=1 antes de llamar a ese slot. POSIX define ese valor como PTHREAD_CREATE_DETACHED.

Antes de esta corrección, el shim registraba pthread_attr_setdetachstate en c_ok y c_create ignoraba attr. Por tanto, convertía erróneamente ese hilo separado en un std::thread joinable dentro de GuestRuntime::threads. join_leftover_guest_threads() intentaba unirlo y esperaba indefinidamente a un worker que no tenía por qué terminar durante la sonda. Esta es la causa demostrada del bloqueo de cierre de las sondas anteriores.

### Corrección aplicada

- GuestRuntime ahora conserva el estado detach de cada pthread_attr_t inicializado, bajo un mutex.
- pthread_attr_init registra el estado predeterminado joinable.
- pthread_attr_setdetachstate valida y guarda joinable/detached.
- pthread_attr_destroy elimina el registro del atributo.
- pthread_create consulta el estado y, si es detached, separa el std::thread host y lo quita del mapa de hilos que deben unirse.
- pthread_detach usa el mismo mecanismo de transferencia de propiedad.
- El worker elimina el marcador transitorio de detached al acabar, sin dejar un resultado de join obsoleto.
- La rama de preflight es un proceso diagnóstico aislado y no ejecuta el lifecycle que pediría al propietario del worker que se cerrase. Por eso, una vez apagado el audio host, vacía los logs y usa std::_Exit sin destruir GuestRuntime ni la imagen mientras un hilo separado podría seguir referenciándolos. Esta salida abrupta es exclusiva de PVZ2_JNI_PROBE; el camino normal no usa este atajo.

### Prueba de integración posterior

Log: jni_probe_detach_fixed.stdout.log.

- La traza muestra detach=1.
- La traza confirma detached guest thread tid=2.
- tid=2 empieza con la misma rutina y contexto capturados anteriormente.
- Los constructores 1196–1201 retornan.
- JNI_OnLoad [libPVZ2.so] devuelve 0x00010004.
- Se registran 15 métodos nativos.
- Se escribe el marcador finished safely before version-specific startup.
- El proceso termina por sí mismo con PROBE_EXIT=0; tiempo medido por el runner: 38,30 s.
- Después de la prueba Get-Process pvz2native devuelve cero procesos.

**Límite de la evidencia:** no aparece [thread 2] finished. La sonda termina el proceso completo con _Exit; por ello demuestra la semántica detach correcta y el cierre limpio del proceso de prueba, pero no que el worker haya ejecutado su propia ruta de salida normal. Hay que validar el apagado del worker durante el lifecycle real antes de declarar seguro el cierre de una sesión de juego.

### Build y tests

- Release x64: BUILD SUCCESSFUL, exit 0.
- Release/Runtime EXE SHA-256: F4F877AFF422EE7DB24616AA0FC148BAF30A... (consultar hash completo en el propio archivo de build/log; ambos ficheros coinciden).
- Release/Runtime z.dll SHA-256: 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE (coinciden).
- Runtime --help: exit 0.
- Python tools suite: 29/29 OK.
- git diff --check: exit 0.

**Estado global: NO JUGABLE.** La sonda de constructores/JNI ya tiene cierre de proceso limpio, pero no ha llamado a GameAppInitialize, no ha mostrado el menú y no ha ejecutado una partida. La huella 13.5.2 y sus offsets version-specific siguen sin validarse.
