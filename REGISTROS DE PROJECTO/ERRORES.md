# ERRORES, BLOQUEOS Y LIMITACIONES CONOCIDAS

**Actualizado:** 2026-11-07  
**Alcance:** estado real del repositorio y de la versión 13.5.2 ROW ARM32.

## E-001 — No existe fingerprint validado para 13.5.2
**Estado:** BLOQUEO ACTIVO / CONFIRMADO.

El arranque normal carga el entorno SDL/OpenGL, el binario ARM32 y resuelve sus símbolos GNU hash, pero game_symbols_detect rechaza la biblioteca porque no coincide con ninguna entrada validada de kVersions. El proceso termina con código 1.

No se debe introducir un fingerprint inventado ni reutilizar los offsets de 1.6.10, 4.5.2, 9.6.1 o 1.4.2-arm64.

**Solución pendiente:** obtener una huella reproducible de la biblioteca exacta 13.5.2 y derivar su tabla de símbolos/funciones con pruebas independientes.

## E-002 — La sonda no confirma todos los constructores ni JNI_OnLoad principal
**Estado:** BLOQUEO ACTIVO.

El último archivo jni_probe_main_tick.stdout.log registra que libPVZ2.so .init_array[1195] devolvió el control. La tabla contiene 1.203 entradas; el log no demuestra el retorno de las entradas 1196–1202 ni el resultado final de JNI_OnLoad para libPVZ2.so.

La sonda es una ejecución interna de constructores/JNI. No arranca el ciclo de vida normal del juego, no muestra el menú y no prueba gameplay.

**Solución pendiente:** registrar el retorno de cada constructor final y el resultado de JNI_OnLoad; no saltarse entradas para forzar un resultado.

## E-003 — La ejecución de diagnóstico deja de mostrar progreso en el hilo principal
**Estado:** CAUSA EXACTA TODAVÍA NO AISLADA.

En jni_probe_main_tick.stdout.log, después del retorno confirmado de .init_array[1195], el último muestreo principal registrado es tid=1 sample=467968 con PC=0x00001004. Después continúan muestras del hilo secundario tid=2, pero no hay una salida de inicialización que demuestre el retorno de todo el proceso.

El proceso se detuvo manualmente para evitar que continuase consumiendo CPU/memoria sin dar un resultado. No se registró como un crash ni como un éxito.

**Hipótesis de trabajo, no conclusión:** puede existir una llamada JNI/import de host que no devuelve el control, una espera o una secuencia de inicialización que aún no está instrumentada. Hay que obtener la última llamada BEGIN sin END antes de decidir.

## E-004 — Hilo secundario tid=2 en espera periódica
**Estado:** OBSERVADO; no confirmado como causa del bloqueo.

La sonda muestrea repetidamente el área ARM aproximada 0x022A2274–0x022A2358. El desensamblado y la resolución de stubs apuntan a rutas de mutex, condition variable temporizada y reloj. Su comportamiento parece el de un trabajador que espera eventos y vuelve a intentarlo.

No eliminar este hilo, no desactivar pthreads ni sustituir las esperas por retornos inventados. Primero hay que saber qué espera el hilo principal.

## E-005 — Warnings de conversiones C4244
**Estado:** ADVERTENCIA DE COMPILACIÓN.

El build x64 termina con BUILD_EXIT=0, pero MSVC sigue informando de conversiones uint64_t a uint32_t en dynarmic_config.cpp. Son avisos que deben revisarse caso por caso para confirmar que cada truncamiento es válido para registros/direcciones ARM32.

Los avisos de formato C4477 detectados en los printf de diagnóstico se corrigieron mediante conversiones explícitas a unsigned; la compilación posterior ya no muestra esos avisos C4477.

## E-006 — Firma de EA y análisis antivirus sin completar
**Estado:** PENDIENTE DE SEGURIDAD.

El SHA-256 del XAPK coincide con el digest publicado por APKPure. Esto verifica coincidencia con ese digest, no certifica que el certificado de firma sea el oficial de EA ni que el archivo esté libre de malware.

No afirmar que la descarga es oficial de EA o que es 100 % segura. Mantener pendiente la verificación del certificado y el análisis antivirus.

## E-007 — Pruebas de launcher incompletas
**Estado:** PARCIAL.

El launcher WPF se ha compilado, publicado y abierto con una ventana responsiva. No está demostrado que todas las operaciones de todas las pestañas hayan sido probadas end-to-end. La ruta de descarga directa también necesita comprobarse mediante clic en la UI.

## E-008 — Persistencia y perfiles no verificados dentro del juego
**Estado:** PENDIENTE.

El launcher genera rutas separadas para preferencias y userdata por perfil/build, pero no se ha trazado una sesión real de juego. No afirmar que el aislamiento de guardados ya está demostrado.

## E-009 — Mods preparados, pero no montados en el VFS
**Estado:** PENDIENTE.

El gestor puede validar manifiestos, dependencias, conflictos, prioridades y generar overlays. El runtime todavía no monta esos overlays automáticamente en el VFS. Por tanto, los mods no están activos en el juego.

## E-010 — ARM64 incompleto
**Estado:** LIMITACIÓN CONOCIDA.

La ruta A64 tiene soporte de compilación y loader, pero la creación/unión de hilos de invitado no está completada. No anunciar ARM64 como jugable.

## E-011 — Documentación anterior con afirmaciones no reproducidas
**Estado:** REVISAR CUANDO SE ACTUALICE LA DOCUMENTACIÓN PÚBLICA.

README.upstream.md y readme_spanish.md conservan información del proyecto de origen/fork, incluyendo referencias a versiones o estados de soporte. Esas afirmaciones no deben presentarse como resultados reproducidos en este PC. El estado operativo vigente está en PROGRESO.md, ESTADO_ACTUAL.md, TEST_REPORT.md y la tabla kVersions.

## E-012 — 1.0.0 no está autorizada
**Estado:** BLOQUEADO POR CRITERIOS DE ACEPTACIÓN.

No se ha alcanzado el menú, no se ha completado una partida y no se han validado controles, audio ni persistencia. La política de versiones reserva 1.0.0 para el primer estado jugable demostrado.


## Actualización 2026-11-08 — Revisión de errores tras la nueva sonda

### E-002 — Constructores/JNI principal incompletos
**Estado nuevo: RESUELTO PARA LA SONDA DE INICIALIZACIÓN.**

El log jni_probe_final_cleanup.stdout.log confirma los retornos de .init_array[1196]–[1201], además de los anteriores, y JNI_OnLoad de libPVZ2.so devuelve 0x00010004. Se registran 15 métodos nativos. La sonda final termina con PROBE_EXIT=0. Esto no prueba el ciclo de vida del juego ni el menú.

### E-003 — Bloqueo en constructor 1196
**Estado nuevo: CAUSA CORREGIDA Y PASO VERIFICADO.**

Causa encontrada en el runtime: los callbacks ARM reentrantes compartían la misma pila de invitado. Los callbacks anidados podían pisar la pila/retorno del padre. Se implementó una pila de 128 KiB por profundidad (8 niveles), y la traza muestra SP distintos. Después de la corrección, 1196–1201 y JNI_OnLoad completan. La llamada anterior a memset con destino 0x1 no se ha demostrado como causa raíz; se conserva como observación diagnóstica histórica, no como explicación activa.

### E-013 — Trabajador invitado tid=2 durante inicialización
**Estado: OBSERVADO / IDENTIDAD Y TERMINACIÓN INDIVIDUAL NO CONFIRMADAS.**

Comienza en 0x0221a20c con argumento 0x031917a0 durante .init_array[1195]. La traza muestra ciclos repetidos por 0x022a2274–0x022a2358. La sonda termina con código 0 tras aplicar el apagado y la limpieza de hilos, y no queda proceso pvz2native activo. Sin embargo, el log no contiene una línea explícita “[thread 2] finished”; no afirmar qué subsistema lo creó ni que sea el trabajador de audio hasta identificarlo.

### E-014 — Arranque normal 13.5.2 y fingerprint
**Estado: BLOQUEO ACTIVO / CONFIRMADO.**

La tabla kVersions todavía no incluye una huella validada de esta biblioteca exacta. No se ha añadido ninguna huella u offset inventado. La ruta normal continúa rechazando una versión no identificada de forma segura. Próximo trabajo: fingerprint y funciones JNI/lifecycle/surface respaldadas por análisis estático y pruebas del binario 13.5.2.

### E-015 — Menú y partida real
**Estado: NO PROBADO.**

No existe evidencia de menú, lectura completa de recursos, render del juego, entrada, audio funcional durante gameplay, guardado o partida completa. La sonda se detiene antes del arranque version-specific. El proyecto sigue NO JUGABLE y 1.0.0 no está autorizada.


### E-016 — Worker invitado tid=2 y limpieza de la sonda
**Estado: RUTINA PARCIALMENTE IDENTIFICADA / CIERRE SIN RESOLVER.**

La evidencia nueva sitúa la creación de tid=2 en el constructor 1161, por \`pthread_create\`, con start \`0x0221a20c\` y argumento \`0x031917a0\`. El proxy invoca la callable \`0x022a21f0\`, que salta al worker \`0x022a2200\`. El desensamblado muestra una cola de tareas y esperas con mutex/condición temporizada. El PLT confirma \`pthread_mutex_lock/unlock\`, \`pthread_cond_timedwait\`, \`pthread_cond_signal\` y \`gettimeofday\`.

El contexto es \`0x03191740\`; el byte \`+0x48\` se consulta, pero no se conoce su semántica ni su setter. El propietario y subsistema siguen sin nombre. No etiquetar el worker como audio ni tocar ese byte por suposición.

La sonda nueva llega a los retornos de constructores 1196–1201 y JNI_OnLoad 0x00010004, registra 15 métodos y alcanza el marcador seguro. Después permanece en limpieza/espera de tid=2. El proceso de diagnóstico identificado se terminó manualmente; \`PROBE_EXIT=-1\` representa esa terminación externa, no un crash probado. No hay proceso residual.

La nota histórica que situaba la creación en constructor 1195 queda corregida: el nuevo log demuestra constructor 1161. Véase \`ANALISIS_TID2_2026-11-08.md\`.


### E-016 — Worker invitado tid=2 y limpieza de la sonda
**Estado actualizado: CAUSA DE LA ESPERA DE PREFLIGHT CORREGIDA; APAGADO NORMAL AÚN SIN VALIDAR.**

La causa demostrada fue la pérdida de la semántica PTHREAD_CREATE_DETACHED: el constructor 1161 solicita detachstate 1, pero el shim lo aceptaba como no-op y conservaba el std::thread en el mapa joinable. La sonda intentaba unirlo durante join_leftover_guest_threads().

Se ha implementado el seguimiento de detachstate y el detach del hilo host. La sonda de preflight ahora termina su proceso aislado mediante _Exit después de vaciar los logs, sin liberar memoria que el worker detached pudiera usar. La nueva prueba termina por sí sola con exit 0 y no deja procesos residuales.

No se ha demostrado que tid=2 ejecute su retorno normal: no aparece [thread 2] finished. El propietario y la ruta normal de apagado todavía deben validarse durante el lifecycle real. La nota anterior que describía el cierre de la sonda como bloqueo activo queda supersedida para el modo preflight.

El juego sigue NO JUGABLE: no fingerprint validado 13.5.2, no menú ni gameplay.

---

## Actualización 2026-11-08 — Errores del arranque normal M0.8.5

### E-017 — Ventana negra / matriz de proyección corrupta (screenMatrix NaN/Inf)
**Estado:** BLOQUEO ACTIVO / CONFIRMADO.

La primera composición final muestreada da **0/9 píxeles no negros**. Los logs registran:
```
[gl] program 11: screenMatrix upload is non-finite (inf/nan) -- substituting the last finite one
```

Causa raíz identificada en `libgles.cpp:549-599` y comentario en `libgles.cpp:555-558`:
- `gl_glViewport` recibe `width=0` en el **framebuffer 0** (pass de composite).
- El motor lee x/y/w/h de un cache de render-state (`sub_ABC650`) con **stride 124 bytes**, pero **w cae en y y h cae en w** (desplazado una entrada).
- Resultado: `glViewport(0, 0, 0, 1280)` → proyección ortográfica `2/width = 2/0 = inf` → matriz con NaN/Inf → vértices NaN → rasterizador no emite fragmentos.
- El fix actual **solo corrige cuando `g_bound_fbo == 0`** (composite), pero el **pass de escena (FBO offscreen) pasa width=0 primero**, corrompiendo `screenMatrix` que luego se usa en el composite.

**Solución pendiente:** Extender la corrección de viewport degenerado a **cualquier FBO** (no solo framebuffer 0), y/o diagnosticar `sub_ABC650` para confirmar el offset exacto del cache corrupto.

### E-018 — SP desviado en Native_onDrawFrame[1] (162 palabras profundo)
**Estado:** BLOQUEO ACTIVO / CONFIRMADO.

Log:
```
[!] Native_onDrawFrame[1] did NOT return -- it halted with sp=0x15fffd78, expected 0x16000000 (162 words deep)
```

El frame 1 **no retorna normalmente**: salta a `0x00000000` (puntero nulo) desde LR `0x2334271` **antes** del retorno. La comprobación SP en `run_guest_call` (dynarmic_config.cpp:1439) detecta la desviación. El log "returned" posterior es artefacto del halt sentinel, **no retorno real**.

### E-019 — Cuatro llamadas a puntero nulo (Null Calls) en onDrawFrame
**Estado:** BLOQUEO ACTIVO / CONFIRMADO.

Cuatro call sites distintos reportados una vez cada uno:
| Frame | LR (offset) | Registros |
|---|---|---|
| 1 | 0x2334271 | r0=0 r1=0x15fffd9c r2=0 r3=0x00489c78 |
| 6 | 0x750bc4 | r0=0 r1=0x0318d0a0 r2=0 r3=0 |
| 7 | 0x855734 | r0=0 r1=0x0318d0a0 r2=0 r3=0 |
| 13 | 0x217791c | r0=0x00041f2e r1=0 r2=6 r3=0 |

Todos: `NoExecuteFault` por debajo de trampoline table → **vtable slot a cero** (objeto no construido). El motor dereferencia vtable de objeto nulo.

**Candidatos probables** (por `GameSymbols::probe` y código Java): `AndroidAppDriver` (driver_vtable=0x1d0eb90 en 9.6.1, no mapeado en 13.5.2), `AndroidAsyncIOFileDriver` (file_driver), `SexyAppBase` o subobjetos. Falta mapear `probe` para 13.5.2.

### E-020 — Fallo escritura snapshot2.dat.tmp (userdata_dir no existe)
**Estado:** BLOQUEO ACTIVO / CONFIRMADO.

Log:
```
fopen("./No_Backup/snapshot2.dat.tmp" [./C:/Users/.../userdata/snapshot2.dat.tmp], "w+b") -> FAIL
[guest D] PvZ2Debug: PVZDB::SavePackageForTableToFile - RtDbTable::SavePackage failed for Table (idx:83, namePlayer profiles)
```

Causa: Directorio `userdata` **no existe** en host. `c_fopen` en `libc_stdio.cpp:438` llama `fopen(hpath.c_str(), mode)` sin crear directorios padres. `vfs.cpp` traduce la ruta correctamente pero nadie crea el directorio.

En `android_game_app.cpp:354` SÍ se crea `save_dir` para `prefs.dat` (`create_directories`), pero **no `userdata_dir`**.

**Solución:** En `c_fopen`, tras `vfs::translate`, crear `std::filesystem::create_directories(parent_path(hpath))`.

### E-021 — ASSET:main.pak no encontrado (size -1)
**Estado:** BLOQUEO ACTIVO / CONFIRMADO.

Log: `size("ASSET:main.pak") -> -1`.

El índice RSB indexó 9.425 archivos / 2.666 RSGs (25 skipped). `RsbIndex::normalize` convierte a `MAIN.PAK` (mayúsculas, backslashes). El recurso principal del juego no está en el índice (o está en un RSG comprimido que `RsbIndex` salta por `flag == 1`).

**Solución:** Auditar `RsbIndex::load` para confirmar si `MAIN.PAK` existe en `entries_`. Si no, el motor no puede cargar recursos → menú negro.
---

## Revisión 2026-11-08 — estado posterior a M0.8.7/M0.8.8

### Corregidos parcialmente / nueva evidencia
- userdata y snapshot2.dat.tmp: vfs::translate reemplaza No_Backup completo por userdata_dir; c_mkdir valida errores y destino. M086/M087 muestran snapshot2.dat.tmp -> OK. Escritura, serialización y relectura tras reinicio siguen sin probarse.
- global_save_data.hash: M087 muestra apertura OK. No equivale a persistencia completa.
- HTTP sin callback: mapeado HttpTransactionError(J)V para 13.5.2 en 0x021B0640, con evidencia de R_ARM_RELATIVE y desensamblado. M087 registra dos llamadas al callback de error offline.

### Bloqueos activos
- Pantalla negra / rasterización: framebuffer final 0/9 no negro. Shader magenta constante compilado en M087GLProbe tampoco escribe píxeles visibles; la textura no es la única hipótesis. Causa raíz aún abierta.
- screenMatrix: siguen apareciendo uploads Inf/NaN; la última matriz finita es un workaround, no la causa corregida.
- Native_onDrawFrame[1]: Null Call desde LR 0x2334271 antes del retorno real; SP 162 palabras por debajo.
- Null Calls restantes: LR 0x750bc4, 0x855734, 0x217791c y 0x2334271; no asignar propietarios ni fake callbacks sin desensamblar.
- ASSET:main.pak size -1; OBB indexa 9425 archivos / 2666 RSG / 25 skipped, pero la lectura completa no está validada.
- mmap: sigue MAP_FAILED/ENOMEM por diseño; relevancia real no demostrada.

### Próximo orden
1. Ejecutar M088 cuando no haya otro pvz2native activo; leer backbuffer tras clear y tras frame.
2. Usar estados GL consultados para aislar el descarte, sin alterarlos.
3. Desensamblar los cuatro Null Call sites y explicar el SP de frame 1.
4. Verificar ASSET:main.pak y lecturas RSB/RSG.
5. Probar escritura, cierre y relectura de saves.
 
## Actualización 2026-11-08 — aislamiento shader original

M088 comparó el fragment shader original y el constante:
- Magenta constante: GL_BACK recibe 9/9 píxeles magenta.
- Shader original: GL_BACK recibe 0/9 píxeles no negros.
- Alpha test, logic op, polygon no-FILL, sample coverage, sRGB, depth clamp y clipping no aparecen activos.
Esto demuestra que SDL/OpenGL/backbuffer pueden dibujar; el fallo se concentra en el shader original o sus entradas. No se ha determinado aún si fallan la textura, UV, color varying o el alpha/premultiplicado.

Frame 1 continúa bloqueado: branch a null desde LR 0x2334271, SP 162 palabras bajo lo esperado y FBO1 sigue enlazado tras el halt. Otros tres Null Calls.

M0.8.9 añade fragment_probe: modo 1 raw texture, 2 colorVarying, 3 texture*color sin premultiply, 4 UV gradient. Solo se aplica al shader compuesto con texVarying0/colorVarying/sampler2D tex. flat_fragment magenta mantiene prioridad.

Pendiente ejecutar el modo textura cuando Runtime/M086 externo PID38860 termine. No cerrar ese proceso ni iniciar dos runtimes simultáneos.
 
### M0.8.9 — actualización de diagnóstico del fragment shader
- Raw texture probe: 6/9 muestras no negras; texture2D devuelve valores de color en parte del composite. No es una textura completamente vacía/negra.
- Vertex colour probe: 9/9 muestras blancas; colorVarying no está negro.
- El shader original sigue negro. Como las entradas individuales tienen salida visible, investigar producto texture*color y color.rgb *= color.a. No declarar aún bug de premultiplicación: el resultado del modo 3 no está medido.
- Probe 3 pendiente por otra instancia M086 externa PID45980; no detener proceso ajeno.
 
### Estado del shader original tras probe3 y M0.8.10
- Probe1 textura cruda: 6/9 píxeles con color.
- Probe2 color varying: 9/9 blancos.
- Probe3 textura*color directo sin premultiplicar: 6/9, mismo RGBA que probe1.
- Esto acota la diferencia que provoca negro al bloque que usa una variable local y/o la operación color.rgb *= color.a; no hay demostración todavía de que sea el alpha multiply por sí mismo.
- M0.8.10 añade probe5 (variable local sin multiplicación) y probe6 (misma local con operación original). Aún no ejecutados por M086 externo PID22736.
- Estado global NO JUGABLE.
 
Probe5 variable local sin multiplicación alpha: 6/9 no negros, idéntico a probes 1 y 3. La variable local no es suficiente para producir el negro. La diferencia restante frente al original es color.rgb *= color.a; probe6 está pendiente.
 
### Probe6 — límite de la hipótesis alpha
Probe6 que reproduce color.rgb *= color.a no queda completamente negro: 6/9 muestras siguen visibles, aunque muy oscuras (RGB 0,2,1; 46,41,42; 26,31,27; 50,49,45). La premultiplicación reduce mucho el brillo, pero no reproduce el negro 0/9 del shader original M0.8.8 (0/9). Falta control original con la misma build M0810; config.original.ini está preparado.
 
### Control original M0810 — actualización
El shader original M0810 (fragment_probe=0) y modo6 son idénticos en las muestras: 6/9 píxeles muy oscuros, máximo sum RGB 144. El shader actual no es completamente negro, pero sí casi negro. El antiguo 0/9 de M088 no se ha reproducido. El frame1 continúa bloqueado por Null Call/SP anómalo y FBO1 activo.
 
M0.8.11 amplía el diagnóstico sin modificar la ruta original: probe7 muestra color.a como gris; probe8 multiplica RGB por vec3(alpha) explícitamente. Build y ejecución pendientes de confirmar. La causa del RGB muy oscuro sigue sin aislarse.

## Continuidad M0.8.13 — 2026-11-08

M0.8.13 introduce la paridad Java de Resources_GetAssetFileInfo (disco primero, RSB después). La rama de disco está verificada en Runtime/M0813/m0813.stdout.log para global_save_data.hash (24 bytes), global_save_data (941 bytes) y el OBB. Build Release x64 y CLI --help/argumento inválido pasan.

Persisten los bloqueos de juego: frame 1 no retorna normalmente; cuatro NULL CALL sites 0x2334271, 0x750bc4, 0x855734 y 0x217791c; screenMatrix no finita y composite muy oscuro; MAIN.PAK ausente del índice RSB. No se ha alcanzado menú ni partida. Estado NO JUGABLE.

Pista nueva: el primer NULL CALL se produce tras abrir los saves y el volcado de memoria contiene un banco Wwise BKHD/AkSilence. Investigar la inicialización real del servicio/objeto de audio a partir del ELF 13.5.2 y de la cadena de llamadas; no crear vtables ni devolver callbacks inventados. Informe completo: PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0813_20261108.md.

## M0.8.14 — bloqueo raíz pendiente de identificación exacta (2026-11-08)

El primer NULL CALL se produce en 0x0233426e (LR 0x02334271): se carga un objeto de [r10+0x1c] y se llama al slot virtual +0x14; en ejecución el destino es cero. La sonda registra el slot global candidato runtime 0x02b9a794 como 0 en 8/8 puntos, antes del lanzamiento y después de crear superficie/actividad/frames. No se ha demostrado aún que el slot sea exactamente AndroidAsyncIOFileDriver, aunque la RTTI de esa clase y el patrón de interfaz de archivo/recurso son compatibles. No inicializar el puntero a mano. Siguientes tareas: mapear constructor y escrituras del global; reconstruir llamadas Java faltantes; contrastar MAIN.PAK; tratar los otros tres NULL CALL y screenMatrix como fallos posiblemente separados. Informe M0814.


## 08/11/2026 — M0815/M0816: watchpoint y censo JNI ampliado
- Se instrumentó de forma diagnóstica el rango global cargado 0x02b9a778–0x02b9a7d8 antes de los constructores; no se modifica la memoria del juego.
- M0815 registró dos escrituras de .init_array[1178] en +0x58 y +0x5C, ambas con 0xFFFFFFFF. No se registró escritura en el campo candidato +0x1C (0x02b9a794).
- El constructor es real, pero estas escrituras no inicializan el campo que causa la llamada nula. La clase propietaria y el escritor esperado siguen sin identificar.
- M0816 amplió el censo JNI a 128 entradas; registró 85 métodos durante el arranque. Resources_GetUserDataFolder se invocó una vez y aparece conectado al hook, por lo que la hipótesis concreta de que nunca se registre o nunca se llame pierde fuerza.
- Se observan varias llamadas Glue/CSDK/Nimble sin implementar, aún sin relación causal probada con el bloqueo.
- El primer Native_onDrawFrame vuelve a registrar cuatro sitios de llamada nula. El proceso siguió en el bucle del host hasta aproximadamente el frame 47507, pero eso no prueba renderizado correcto ni jugabilidad.
- No se ha creado un arreglo artificial ni una primera versión jugable. Informe completo: PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0815_M0816_WATCHPOINT_JNI_20261108.md.


## Corrección de estado — 2026-11-08, tras M0815/M0816

Esta sección supersede el estado antiguo de E-001, E-002 y E-014 cuando afirman que no hay fingerprint 13.5.2 o que no se han completado los constructores/JNI.

### E-001 / E-014 — fingerprint 13.5.2
**Estado actualizado: RESUELTO para identificación del binario y entrada de símbolos.**
- `symbols.cpp` contiene `13.5.2-row-arm32` con fingerprints GameAppInitialize `0xE28DB01CE92D4FF0` y onDrawFrame `0xE79F0000E59F0024`.
- M0816 confirma la identificación exacta en tiempo de ejecución.
- Funciones de GameAppInitialize/lifecycle/surface/frame existen en la tabla y se ejecutan en M0816.
- No confundir "fingerprint verificado" con "compatibilidad completa".

### E-002 — constructores y JNI_OnLoad
**Estado actualizado: RESUELTO para preflight y confirmado en M0816.**
- libPVZ2.so .init_array tiene índices 0–1201; M0816 registra .init_array[1201] como retornado.
- JNI_OnLoad de libPVZ2.so devuelve 0x00010004.
- El registro previo confirma 15 métodos nativos.
- Esto no resuelve los bloqueos del primer frame.

### E-015 — primer fotograma y cuatro llamadas nulas
**Estado: BLOQUEO ACTIVO.**
- Primer null: LR `0x02434271` (offset `0x02334271`), llamada `BLX r2` en ELF VA `0x0233426e`, con `r2=0`.
- Contexto candidato: base runtime `0x02b9a778`; campo `+0x1C` runtime `0x02b9a794`, leído cero.
- Los otros sites permanecen en LR/offsets `0x00850bc4`, `0x00955734` y `0x0227791c` (offsets relativos registrados `0x750bc4`, `0x855734`, `0x217791c`).
- En frame 1 la ejecución no retorna normalmente y el SP queda 162 palabras por debajo del esperado.

### E-017 — quién debe rellenar el campo +0x1C
**Estado: CAUSA RAÍZ AÚN NO IDENTIFICADA.**
- M0815 watchpoint vigiló `[0x02b9a778,0x02b9a7d8)` desde antes de los constructores.
- .init_array[1178] escribió +0x58 y +0x5C = 0xFFFFFFFF. No se observó escritura en +0x1C.
- RTTI `N4Sexy24AndroidAsyncIOFileDriverE` existe en el ELF, pero todavía no demuestra que sea el objeto guardado en +0x1C.
- No confirmado: clase, propietario, constructor que debe publicar el objeto y condición que impide hacerlo. No inventar vtable/puntero/hook.

### E-018 — JNI de Glue/CSDK/Nimble
**Estado: PISTAS, causalidad no probada.**
- M0816 censó 85 métodos en el primer informe.
- `Resources_GetUserDataFolder` sí se llamó una vez y aparece conectado al hook existente; descartar la explicación simplista de que nunca se registra/se llama.
- Quedan varios métodos no implementados como `AndroidPlatform.privateFilePath`, `checkPrivateDirectoryExists`, `getApplicationVersion`, `generateUUID`, `getApplicationID`, entre otros. Implementar solo después de trazar llamada, firma, argumentos, valor requerido y relación con el objeto.

### E-019 — estado de M0816
- M0816 ejecutó el lifecycle y siguió el bucle host hasta aproximadamente 47.507 frames, pero el primer frame no retornó normalmente. No es gameplay.
- Al verificar al final, el proceso M0816 ya no estaba activo; el motivo de salida no quedó determinado.
- El proceso M0815 sí se detuvo manualmente tras capturar >3.600 frames.
- El proyecto sigue NO JUGABLE: no menú/partida completa demostrados; pantalla muy oscura/no validada, controles, audio y persistencia completa pendientes.


## Nota de limpieza de proceso M0816 — 2026-11-08

Al cierre documental, el PID principal M0816 (41816) ya no aparece. Windows todavía enumera un PID 40904 llamado pvz2native.exe, cuyo proceso padre registrado es 41816. La consulta devuelve ruta ejecutable y línea de comandos vacías, 0 hilos, 0 handles propios y memoria de 48 KB; tasklist muestra estado Unknown. Stop-Process devuelve Access Denied. No se debe afirmar que el proceso esté ejecutando el juego ni que se haya eliminado. La evidencia es compatible con un objeto de proceso terminado pero aún enumerado por el sistema; no se pudo confirmar el estado kernel definitivo. No seguir intentando terminarlo con operaciones destructivas. Revalidar en una sesión nueva antes de lanzar otro runtime.


## Verificación posterior de procesos — 2026-11-08
La enumeración posterior de Get-Process ya no encuentra ningún pvz2native.exe. Por tanto, el último estado observado no muestra procesos de prueba activos. La comprobación anterior del PID 40904 devolvió Access Denied, pero la entrada desapareció después; no se registró la causa exacta.

## E-M0.8.18 - El diagnostico atribuia al constructor un fallo que era de alcance

Error corregido: durante varias sesiones el slot nulo `0x02a9a794` se explico como "el
constructor de `AndroidAsyncIOFileDriver` muere antes de publicar". La evidencia de esta
sesion no sostiene esa lectura:
- el publicador es la funcion `0x023328bc` (stores `0x02332cb2` y `0x02332d02`, con
  `blx [vptr+8]` inmediatamente despues);
- esa funcion no esta referenciada por ninguna rama, referencia PC-relativa ni relocacion;
- por tanto nunca se ejecuto, y el watchpoint que no vio escrituras en `+0x1c` era correcto.
Consecuencia practica: seguir buscando "el constructor" no llevara a nada mientras no se
identifique quien debia llamar al publicador.

Errores de datos corregidos:
- `global.app = 0x02a9a764` era un byte de guarda de inicializacion estatica
  (`init_array[1176]`), no el LawnApp. Mapeado a 0.
- `probe.publish_thunk = 0x02161234` no es un thunk de publicacion: es codigo dentro de una
  funcion y no escribe `0x02a9a798`. Marcado como descartado, sin inventar sustituto.

Error de metodo corregido en la herramienta: el literal Thumb se calcula como
`Align(PC,4)+imm` para `ldr` y `PC+4` para `ADD Rd,PC`. Usar un solo valor leia el pool dos
bytes desplazado cuando la instruccion caia en `2 mod 4` y producia direcciones plausibles
pero falsas.

Error eliminado del runtime: `lifecycle.cpp` llamaba a `0x021a0828` con lista de argumentos
vacia y lo llamaba "constructor". Un ctor recibe `this` en r0 y ahi llegaba el bloque falso
de JNI; nunca podia publicar el global.

## E-M0.8.19 - Dos errores de metodo que invalidaron la conclusion de M0.8.18

1. **Lectura de salida truncada.** El comando `stores` se ejecuto canalizado a `tail`; se
   tomaron las ultimas lineas como el resultado completo y se concluyo "un unico escritor
   (`0x023328bc`)". El recuento real es **282** impactos en el bloque. Regla: no clasificar
   un resultado por un `tail`; leer el recuento que imprime la herramienta.
2. **Decodificacion monomodo.** `xref.py` usa `CS_MODE_THUMB` en `stores`, `callers`, `scan`
   y `dwords`; solo `fn` acepta `--arm`. Las funciones ARM se leen como Thumb, de modo que
   "0 ramas" y "0 apariciones del puntero" no son evidencia de inalcanzabilidad. Las 282
   impactos tambien pueden tener falsos positivos.

Consecuencia: la afirmacion "el publicador existe y es inalcanzable" queda retirada. Lo que
queda demostrado es mas modesto: `0x02a9a794` es un global independiente, `.init_array[1176]`
escribe la guarda de `0x02a9a764`, y el cuerpo `0x023328bc..0x02332ea8` limpia el global con
un cero (Thumb, `beq` constante), sin publicar objeto.

## Revisión 2026-12-09 — errores de proceso y de enfoque

Detalle completo en `REVISION_GENERAL_2026-12-09.md`. Resumen:

- **E-R01** Se eligió 13.5.2 (no soportada por PvZ-2-RE) en vez de validar antes el port de
  Windows con 1.6.10/4.5.2, que el original declara "llega al menú".
- **E-R02** (corregido el mismo día) `AGENTS.md` prohibía descargar mientras el launcher ya
  descargaba el juego, que es lo que quiere el usuario. El error era no haber actualizado la
  regla, no el descargador. Regla actualizada el 09-12. Hay dos copias idénticas de 1 GB del XAPK.
- **E-R03** `run_async_io_driver_init()` crea `Sexy::AndroidFileSearch` desde el host y lo
  publica en `0x02a9a794`. El objeto queda sin su miembro `+0x84` → causa más probable del
  NULL CALL de M0.8.40. El log `[gate] … SexyAppBase's ctor reached its file-driver line`
  es engañoso porque el valor lo escribió el host.
- **E-R04** Vigilancia M0.8.40 en `[obj, obj+0x20)` en lugar de `+0x84`.
- **E-R05** `privateFilePath("&N")` con argumento basura; los `fopen` de `userdata/&N/...`
  fallan. Sin investigar.
- **E-R06** Todo el trabajo sin commit; documentación parada en M0.8.32; C: con 19 MB libres.

## E-R07 — Ventanas de prueba que ignoraban el ratón sin decirlo (2026-12-11)
Las pruebas automáticas se lanzaban con `PVZ2_IGNORE_HOST_INPUT=1` (para que los clics no estropeasen las medidas), pero la
ventana no lo indicaba. El usuario intentó jugar en ellas y no podía coger el paquete; la vez que "se cogió solo" era
`PVZ2_TEST_DRAG`. **Corregido:** el título dice `[PRUEBA: ratón desactivado]`. Regla: avisar al usuario de qué ventana es de prueba.

## E-M0.8.45 — Jit nuevo en cada llamada anidada (2026-12-11)
`hook_call_guest` solo reutilizaba el Jit del nivel 0; en niveles ≥1 creaba uno por llamada. El constructor [1196] (OpenSSL/Nimble,
1 194 llamadas) tardaba 17,4 s. **Corregido** con un Jit por nivel: 120 ms. Ver T-M0.8.45.

## E-R08 — Capturas congeladas confundidas con un fallo del juego (2026-12-12)
Con el monitor apagado por inactividad, Windows deja de componer y las capturas repiten la última imagen o salen negras.
Se tomó como "el día 11 se congela" y como pantallas negras del juego. El registro (`[perf]`) mostraba que el juego
seguía funcionando. Regla: antes de deducir nada de una captura, verificar que la pantalla está viva (dos capturas con
el reloj avanzando) y contrastar con el registro.

## E-M0.8.46 — Consultas de diagnóstico a OpenGL en cada dibujo: -23 % de rendimiento (2026-12-12)
Para cazar la pantalla negra (M0.8.5-M0.8.44) el envoltorio de `glDrawArrays` preguntaba al driver el framebuffer, la
textura activa y los errores en CADA dibujo, y `glUniformMatrix4fv` el programa activo. Con la "optimización multihilo"
de NVIDIA cada `glGet*`/`glGetError` obliga al hilo del juego a esperar al hilo del driver (`SetEvent` +
`GetExitCodeThread`): 23 % del hilo de la ventana en la pantalla de elegir plantas (43-53 FPS). Como el driver activa o
desactiva ese modo a su criterio, el coste aparecía y desaparecía entre sesiones (2,4 % frente a 27 %), lo que lo hacía
parecer ruido. **Corregido** (M0.8.46): copia propia del estado y diagnósticos de GL solo al principio o con
`[gl] strict = 1` → 60 FPS. Reglas: (1) el código de diagnóstico de una investigación se apaga cuando la investigación
termina; (2) nunca `glGet*`/`glGetError` en un camino que se ejecute por dibujo; (3) medir con el muestreador (por llamante)
antes de suponer dónde va el tiempo.

## E-R09 — Copia de seguridad que falló y comando que siguió adelante (2026-12-12)
Para publicar el launcher nuevo se renombró antes la carpeta del viejo (`RepairBuild` → `RepairBuild_anterior_2026-11-08`),
pero el renombrado falló ("acceso denegado") y la publicación iba encadenada con `;`, así que sobrescribió el launcher del
8-11-2026 sin copia. Sin datos del usuario dentro (comprobado), pero la regla se incumplió. Regla: en PowerShell, cualquier
paso destructivo va detrás de `if ($?) { ... }` o de una comprobación explícita de que la copia existe; nunca con `;`.

## E-M0.8.47 — World Keys escrito en el archivo equivocado y lector RTON que perdía enteros (2026-12-16)
1. El primer diseño (12-16 mañana, otro agente) abría mundos escribiendo cadenas en `global_save_data →
   m_unlockedGameFeatures`. Ese archivo no es donde el juego guarda las funciones desbloqueadas (está en `pp.dat → gf`, como
   números) y además tiene un `.hash` de comprobación. Nunca se había probado dentro del juego. Corregido en M0.8.47.
2. El lector RTON heredado saltaba los enteros de 1, 2 y 4 bytes (0x08/0x10/0x12/0x26) sin guardar su valor: `"w": 2` se leía
   como 0 y la victoria de Egipto 8 no se veía. Detectado al probar con la partida real. Regla: probar siempre los
   analizadores con un archivo REAL, no solo con archivos sintéticos hechos por nosotros.
3. (Mío) Al ordenar D:\PVZ2PC moví `RECUPERACION_M0846_TEST`, que el launcher del otro agente busca por ruta fija; el launcher
   dejó de encontrarlo. Corregido (busca también en DESARROLLO). Regla: antes de mover carpetas, buscar también en el CÓDIGO
   del launcher (no solo en documentos) referencias a esas rutas.

## E-R10 — Mi vista de AppData no es la real (Claude desktop virtualiza AppData) (2026-12-16)
Desde las herramientas de Claude Code (app de escritorio empaquetada), `C:\Users\mark1\AppData\Local\PVZ2PCNative` se ve como una
junction a `D:\PVZ2PC\PVZ2PCNative`, incluso sin sandbox. Pero el launcher que abre el usuario ve OTRA carpeta: la real, con los
datos del otro agente (perfil 71764f02…, versión eb19…, motor `Runtimes\local-4f69ab5b94dd0033`). Prueba: el juego del usuario
corría desde `…\PVZ2PCNative\Runtimes\local-4f69…\pvz2native.exe`, ruta que desde mi shell "no existe".
Consecuencias de mi error de diagnóstico: (1) dije que el acceso directo estaba roto (apuntaba a
`…\Launcher\LocalEngineRegistration-20261214\publish`, que en el AppData real SÍ existe) y lo cambié; Windows no encontró mi ruta
y lo redirigió a `D:\PVZ2PC\PVZ2PCNative\Launcher\App` (mi launcher, que lee el AppData real y funciona). El original está en
`D:\PVZ2PC\DESARROLLO\Backups\accesos_directos\`. (2) El registro del motor de JUGAR y los cambios de state.json que hice
desde mi shell fueron a la copia de D:, no al estado real; el launcher real registra el motor de JUGAR solo al arrancar.
(3) El mapa del otro agente tenía razón: "D:\PVZ2PC\PVZ2PCNative no es un enlace a AppData".
Regla: NO fiarse de lo que mi shell ve bajo AppData; usar rutas en D: o preguntar/mirar la pantalla del usuario.
