# PLAN CRÍTICO DE ARREGLO — ORDEN DE TRABAJO

**Actualizado:** 2026-11-07  
**Objetivo inmediato:** conseguir que la inicialización real de 13.5.2 termine con datos demostrados, sin trucos ni offsets inventados.

## P0 — Resolver la inicialización nativa de 13.5.2

### P0.1 — Encontrar la llamada que no devuelve el control
1. Usar como base jni_probe_main_tick.stdout.log y jni_probe_main_tick.stderr.log.
2. El último constructor que aparece como completado es .init_array[1195].
3. Instrumentar el punto común de JNI y el despacho de imports:
   - entrada y salida;
   - thread id;
   - índice del constructor activo;
   - número de llamada;
   - JNI slot o nombre de import;
   - PC y LR del invitado;
   - resultado y si la llamada retorna.
4. Limitar el volumen del log, vaciarlo tras eventos críticos y guardar cada prueba con nombre nuevo.
5. Repetir la sonda y localizar el último BEGIN que no tenga su END correspondiente.
6. No implementar hooks adicionales hasta conocer qué llamada concreta se queda dentro.

**Éxito:** una línea o secuencia reproducible identifica la llamada exacta y el hilo que no devuelve el control.

### P0.2 — Completar la cola de constructores y el JNI_OnLoad principal
- Confirmar individualmente .init_array[1196] hasta .init_array[1202].
- Registrar el retorno y valor de JNI_OnLoad de libPVZ2.so.
- Mantener el orden real de dependencias, constructores y JNI_OnLoad.
- Contrastar el comportamiento con el descompilado de 13.5.2.
- No saltar constructores ni devolver JNI_VERSION_1_6 por defecto sin demostrar que es la respuesta real.

**Éxito:** todos los constructores y el JNI_OnLoad de la biblioteca principal terminan con logs identificables.

### P0.3 — Identificar 13.5.2 sin adivinar
- Trabajar con el libPVZ2.so exacto importado y sus segmentos.
- Obtener hashes y patrones de bytes estables de código, no solo un nombre de versión.
- Derivar las entradas nativas reales de GameAppInitialize, lifecycle, superficie, eventos y render.
- Comprobar cada dirección contra el desensamblado y contra la ABI ARM32.
- Aislar los datos de esta versión en un perfil independiente.
- Añadir kVersions solo con huella, símbolos y offsets justificados.

**Éxito:** el detector reconoce exactamente el binario 13.5.2 y rechaza cualquier variante no comprobada.

### P0.4 — Llegar al ciclo de vida normal
- Confirmar los registros JNI nativos.
- Confirmar callbacks de Activity y Surface.
- Confirmar inicialización de GameApp y llamada de frames.
- Conservar el comportamiento fail-closed para imports desconocidos.

**Éxito:** el arranque normal alcanza el menú real; no basta con que la sonda de constructores termine.

## P1 — Recursos y render del juego
- Verificar la apertura del OBB real desde el runtime.
- Seguir las lecturas del RSB/RSG y comparar rutas, offsets y tamaños.
- Confirmar que se decodifican recursos originales.
- Validar texturas, shaders, viewport, escala y resolución.
- No escribir ni alterar el OBB original.
- Mantener un log de errores de archivos y de recursos.

**Éxito:** el menú aparece con recursos correctos y sin fallos de lectura.

## P2 — Controles, audio y sesión jugable
- Mapear ratón/teclado a los eventos táctiles esperados.
- Probar foco, cambio de tamaño y pantalla completa.
- Inicializar audio OpenSL ES/SDL y comprobar reproducción/pausa.
- Abrir una partida real y completar una prueba jugable.
- Cerrar y reabrir para comprobar preferencias y userdata.

**Éxito:** una partida se juega, se abandona correctamente y el estado compatible persiste al volver a abrir.

## P3 — Pulido y publicación
- Revisión individual de warnings C4244 de MSVC.
- Ejecutar de nuevo la suite Python 29/29 después de los siguientes cambios relevantes.
- Revisar manualmente la UI del launcher.
- Verificar firma/certificado del paquete y análisis antivirus.
- Montar overlays de mods en VFS solo tras definir un diseño reversible y versionado.
- Actualizar pruebas, registros y notas de versión.

## Orden que no se debe alterar

No empezar por mods, tienda, online, interfaz visual nueva o publicación 1.0.0. Primero se resuelve la compatibilidad nativa del binario 13.5.2. El launcher y las herramientas ya dan una base, pero el juego no está en estado jugable.


## Reordenación de prioridades — 2026-11-08

### P0.1 — Cerrado: completar constructores y JNI_OnLoad
- Ya se ha demostrado la vuelta de .init_array[1196]–[1201].
- JNI_OnLoad de libPVZ2.so devuelve 0x00010004.
- 15 métodos nativos quedan registrados.
- La sonda termina con PROBE_EXIT=0.
- Evidencia: PRUEBAS_USUARIO_PVZ2PC/Informes/jni_probe_final_cleanup.stdout.log.

### P0.2 — Investigar el trabajador tid=2
- Identificar quién crea start routine 0x0221a20c y por qué permanece en el ciclo 0x022a2274–0x022a2358.
- Seguir el punto de creación, atributos, detach/join y rutina de espera desde el ELF y el registro de pthread.
- No asumir que es el hilo de audio ni eliminarlo.
- Éxito: nombre/origen de la rutina y vida de hilo demostrados; terminación o política de sesión documentada sin fugas.

### P0.3 — Identificar 13.5.2 sin adivinar
- Derivar fingerprint reproducible del ELF exacto, con hashes y patrones de código.
- Contrastar las 15 JNINativeMethod registradas con firmas Java/Dex y el desensamblado ARM32.
- Derivar GameAppInitialize, lifecycle, surface y frame entrypoints; comprobar ARM/Thumb y ABI.
- Añadir kVersions solo cuando cada dato esté justificado.

### P0.4 — Arranque normal
- Habilitar solo la versión 13.5.2 validada.
- Ejecutar Application lifecycle y GameAppInitialize.
- Confirmar carga OBB/RSB/RSG y aparición del menú real.

### Después — P1/P2
- Render y recursos.
- Ratón/teclado, foco y resize.
- Audio de juego real.
- Persistencia y una partida completa, salida y reapertura.

No volver a priorizar la investigación de constructor 1196 como bloqueo activo: esa parte está superada por la corrección de las pilas anidadas y la sonda final 0.


## Repriorización — 2026-11-08, después de instrumentar tid=2

### P0.2 — Identidad y ciclo de vida del worker (ABIERTO)
- Confirmada la creación de tid=2 durante constructor 1161 y capturados rutina, argumento y contexto.
- Decodificado el proxy \`0x0221a20c\` y la callable \`0x022a21f0 → 0x022a2200\`.
- El worker usa mutex, condición temporizada y una cola; el propietario y su señal de cierre no están identificados.
- Investigar quién modifica el byte de estado \`contexto + 0x48\`, quién despierta la condición y cuál es la ruta de apagado normal.
- No escribir flags, no cancelar ni detachar el hilo y no liberar el runtime mientras el worker pueda acceder a él.
- Éxito: el worker termina por la ruta normal, aparece su mensaje de finalización y la sonda cierra sin forzar el proceso.

### P0.3 — Fingerprint y ciclo de vida 13.5.2 (SIN CAMBIO)
Derivar fingerprint, GameAppInitialize, callbacks lifecycle/surface y frame entrypoints desde el ELF/Dex exactos. No añadir offsets hasta validarlos independientemente.

### Estado
La sonda sigue alcanzando constructores finales y JNI_OnLoad, pero esta nueva ejecución no completó su cierre. Arranque normal, menú y gameplay siguen sin probarse. Estado global: NO JUGABLE.


## Actualización 2026-11-08 — P0.2 preflight de hilos

**Corregido en modo diagnóstico:** se encontró y reparó la pérdida de PTHREAD_CREATE_DETACHED. El constructor 1161 solicita attr detachstate 1 y el shim ignoraba ese estado. Ahora los atributos se guardan por dirección, pthread_create separa el hilo host cuando procede y el worker no queda en la lista de join.

La sonda PVZ2_JNI_PROBE termina el proceso aislado por _Exit después del preflight, porque no ejecuta el lifecycle que detendría al propietario del detached worker. Esta es una salida diagnóstica controlada y no una prueba de apagado normal.

**Pendiente en ruta real:** comprobar quién solicita el cierre del worker, si el destructor del propietario establece su stop state y despierta la condición, y asegurar que pvz2_session_end() solo libera el runtime después de que cualquier worker detached haya dejado de usarlo. No afirmar que [thread 2] finished está probado.

La sonda posterior a la corrección: constructor/JNI PASS, exit 0; menú y gameplay siguen NOT TESTED. Estado global NO JUGABLE.

---

## Repriorización — 2026-11-08, arranque normal M0.8.5 → M0.8.6

### P0 — Renderizado, Null Calls y Userdata (BLOQUEAN MENÚ)

#### P0.1 — Fix `userdata_dir` creation en `fopen` (CRÍTICO, FÁCIL)
- **Archivo:** `pvz2native/src/dependencies/libc_stdio.cpp` función `c_fopen`
- **Cambio:** Tras `vfs::translate`, crear `std::filesystem::create_directories(parent_path)` antes de `fopen`.
- **Por qué:** `snapshot2.dat.tmp` falla porque el directorio no existe. `android_game_app.cpp:354` ya lo hace para `save_dir`/`prefs.dat`.
- **Éxito:** Log muestra `fopen(...) -> OK` para `./No_Backup/snapshot2.dat.tmp`.

#### P0.2 — Fix viewport degenerado en **cualquier FBO** (CRÍTICO)
- **Archivo:** `pvz2native/src/dependencies/libgles.cpp` función `gl_glViewport`
- **Cambio:** Extender la corrección `w==0 || h==0` a **todos los framebuffers** (no solo `g_bound_fbo == 0`). El pass de escena (FBO offscreen) corrompe `screenMatrix` antes del composite.
- **Por qué:** `glViewport(0,0,0,1280)` → `2/0 = inf` en proyección → `screenMatrix` NaN/Inf → vértices NaN → 0 píxeles en pantalla.
- **Éxito:** Log **no** muestra "screenMatrix upload is non-finite" en frames 1–10; ventana muestra contenido no negro.

#### P0.3 — Diagnosticar cache render-state `sub_ABC650` (INVESTIGACIÓN)
- **Acción:** Añadir log en `gl_glViewport` con `lr` y valores x/y/w/h recibidos. Comparar con desensamblado de `sub_ABC650` (stride 124, offset w/h).
- **Por qué:** El fix de viewport es workaround; la raíz es que el motor escribe mal su cache (w→y, h→w). Confirmar offset exacto para posible patch futuro.
- **Éxito:** Offset confirmado y documentado en `ERRORES.md` / `IMPLEMENTATION_LOG.md`.

#### P0.4 — Localizar vtables null → 4 Null Calls (CRÍTICO)
- **Offsets LR:** `0x750bc4`, `0x855734`, `0x217791c`, `0x2334271`.
- **Método:** Desensamblar call sites en ELF 13.5.2; identificar qué vtable slot se dereferencia (objeto + offset). Cross-referenciar con `GameSymbols::probe` (9.6.1 tiene `driver_vtable`, `publish_thunk`, `file_driver`; 13.5.2 **no tiene probe mapeado**).
- **Candidatos:** `AndroidAppDriver` (no publicado → vtable a 0), `AndroidAsyncIOFileDriver`, `SexyAppBase` subobjetos.
- **Acción inmediata:** Añadir `.probe` a `kVersions[13.5.2]` en `symbols.cpp` con offsets derivados del ELF exacto (usar `jadx` / IDA / Ghidra).
- **Éxito:** Cero Null Calls en primeros 10 frames; `probe` offsets validados contra objeto vivo.

#### P0.5 — Validar `ASSET:main.pak` en índice RSB (CRÍTICO)
- **Acción:** Log en `get_asset_file_size` / `RsbIndex::find` con nombre normalizado. Verificar si `MAIN.PAK` existe en `entries_`.
- **Por qué:** Sin `main.pak` el motor no carga recursos del menú → ventana negra aunque render funcione.
- **Éxito:** `size("ASSET:main.pak")` devuelve valor > 0.

---

### P1 — Build, Test y Registro M0.8.6
- `compile-msvc.bat` → Release x64 BUILD SUCCESSFUL.
- Copiar `pvz2native.exe` + `z.dll` a `PRUEBAS_USUARIO_PVZ2PC/Runtime/M086/`.
- Config `config.m086.ini` con `persist_saves=1`.
- Ejecutar, capturar ventana (PrintWindow), logs stdout/stderr.
- Actualizar: `ESTADO_ACTUAL.md`, `IMPLEMENTATION_LOG.md`, `TEST_REPORT.md`, `REGISTRO.md`, `PROGRESO.md`, `ERRORES.md`.

---

### Orden inalterable
No empezar por audio, input, mods, tienda, online o 1.0.0. Primero: **ventana no negra + frame 1 retorna + 0 null calls + userdata write + main.pak found**. Eso desbloquea menú visible.
---

## Actualización crítica 2026-11-08 — prioridad tras M0.8.8

userdata ya abre snapshot2.dat.tmp y global_save_data.hash en perfiles de prueba; falta validar contenido persistido y relectura tras reinicio.

ROW 13.5.2 tiene HttpTransactionError(J)V mapeado en 0x021B0640 y M087 registra dos llamadas al callback de fallo offline. No se debe sustituir por HTTP 200 ni simular compras.

La prioridad principal sigue siendo rasterización/framebuffer:
- M087GLProbe compiló un shader magenta constante; el framebuffer final sigue 0/9 no negro.
- M0.8.8 mide framebuffer tras el clear del host y al volver del frame; consulta alpha test, logic op, polygon mode, multisampling, sample coverage, framebuffer sRGB, depth clamp, clipping y read/draw buffers sin modificarlos.
- M088 está compilado y empaquetado, pero la prueba no ha podido empezar por una instancia M086 activa iniciada desde timeout.exe. No cerrar procesos cuya propiedad no esté confirmada.

Después:
1. Leer las medidas de M088 cuando la instancia existente termine.
2. Aislar screenMatrix Inf/NaN y viewport en FBO vs framebuffer 0.
3. Desensamblar los cuatro Null Call sites; el SP de frame 1 no es un retorno normal.
4. Verificar RSB/RSG y ASSET:main.pak.
5. Probar persistencia completa.

No empezar por mods, audio, tienda, online ni 1.0.0. Estado global: NO JUGABLE.
 
## Prioridad crítica tras A/B M088 — 2026-11-08

Queda probado que el framebuffer funciona con shader magenta constante (9/9 píxeles), pero el shader original en el mismo M088 deja 0/9. Se descarta un fallo global del backbuffer/SDL/OpenGL; el problema está en el shader original o sus datos de entrada.

Siguiente diagnóstico con M0.8.9:
1. Raw sample texture2D(tex, texVarying0.xy).
2. colorVarying solamente.
3. Texture*color sin premultiplicación.
4. Gradiente UV.

El selector fragment_probe solo aplica al composite shader que contiene texVarying0/colorVarying/sampler2D tex. flat_fragment conserva el magenta constante. Ejecutar primero el modo textura.

El frame 1 sigue con Null Call LR0x2334271 y SP 162 palabras abajo; tras el halt FBO1 permanece activo. Resolver también los otros tres Null Calls.

M089 compilado y empaquetado, pero espera a que termine la instancia externa M086 PID38860. No detenerla. Estado global NO JUGABLE.
 
## M0.8.9 — siguiente discriminación de causa

La textura cruda produce color en 6/9 muestras y el color varying es blanco en 9/9. Por tanto, texture2D/UV y colorVarying individualmente no están totalmente vacíos o negros. El shader original sigue negro.

El siguiente test decisivo es probe 3: texture2D(tex, texVarying0.xy) * colorVarying, sin color.rgb *= color.a. Si produce la imagen, la diferencia exacta está en la operación de premultiplicación/alfa o en cómo se aplica al resultado; si vuelve negro, investigar el producto/interfaz o estados ligados a esa ruta.

Probe 4 UV gradient solo si sigue haciendo falta. No parchear el shader aún.
 
## Prioridad tras probe3 — M0.8.10 (2026-11-08)
Probe1 raw texture y probe3 texture*colour directo generan el mismo RGBA: 6/9 píxeles no negros. Probe2 vertex colour da 9/9 blanco. El shader original sigue negro en M088. La diferencia ya no parece estar en las entradas individuales ni en la multiplicación texture*colour normal.

Siguiente comparación controlada:
- probe5: misma variable local lowp vec4 color y salida gl_FragColor=color, sin color.rgb *= color.a.
- probe6: idéntico, pero con color.rgb *= color.a.
Si 5 visible y 6 negro, el alpha multiply/aliasing de asignación queda implicado; si ambos visibles, revisar la compilación/original exacto y otros estados; si ambos negros, investigar la variable local o precisión.

M0810 compilado y listo; no ejecutar hasta que termine M086 externo PID22736. No detener proceso ajeno ni tocar el shader normal.
 
Probe5 ya demuestra que el bloque lowp vec4 color = texture2D(...) * colorVarying; gl_FragColor=color; sin la línea alpha produce el composite visible (6/9). La variable local no es la causa. El único delta pendiente por medir es color.rgb *= color.a; ejecutar probe6 con el mismo bloque completo antes de reparar el shader.
 
### Precaución con el diagnóstico alpha — 2026-11-08
Probe5 (local variable sin alpha) = 6/9; probe6 (local variable + color.rgb *= color.a) = 6/9, pero mucho más oscuro. El alpha multiply por sí solo no reproduce el negro absoluto del shader original M0.8.8 (0/9). Antes de parchear, ejecutar config.original.ini de M0810 con perfil M0810OriginalControl. Si el original sigue negro, revisar la diferencia multiline/one-line del source rewrite y el código fuente exacto entregado al driver.
 
### Actualización tras control original M0810
El shader original en M0810 produce exactamente el mismo RGBA que el modo6 (variable local + color.rgb *= color.a): 6/9 muestras oscuras, máximo sum RGB=144. Por lo tanto, la hipótesis de que el driver compila la operación de forma distinta al modo6 no está respaldada; ambas rutas coinciden en este build. La salida es casi negra, no 0/9 completamente negra.

Siguiente diagnóstico útil: modo alpha-only para medir color.a dentro de la variable local y expresión explícita color.rgb * vec3(color.a) para separar precisión/aliasing. No parchear shader aún. El bloqueo frame1/Null Call se mantiene.
 
M0.8.11 añade probe7 (alpha como gris) y probe8 (producto vectorial explícito RGB*vec3(alpha)). Ejecutar ambos después de confirmar la compilación. Si alpha gris es bajo, la textura/color varying o el varying alpha entregan un alpha reducido. Si alpha gris es alto pero mode6 se oscurece, investigar compound assignment/precisión lowp/driver. No parchear shader normal aún.

## Prioridad crítica tras M0.8.13 — 2026-11-08

1. Investigar el objeto/servicio esperado en el primer NULL CALL LR 0x2334271. La memoria de M0812/M0813 contiene un banco Wwise BKHD y texto AkSilence; confirmar la ruta y su propietario antes de tocar el shim de audio.
2. Resolver los otros NULL CALL sites 0x750bc4, 0x855734 y 0x217791c con sus caller return sites ya extraídos del stack. No inventar offsets ni vtables.
3. Resolver screenMatrix no finita y el composite oscuro. La primera medición M0813 sigue con 6/9 muestras no negras y máximo RGB sum 144.
4. Investigar MAIN.PAK solo como discrepancia de recurso: el OBB contiene 2.666 RSG, 9.425 nombres y no hay entrada exacta MAIN.PAK. No parchear normalización ni inventar entradas.
5. Tras ello, probar menú, audio/controles, una partida real, guardado, cierre y reapertura.
Estado NO JUGABLE; no publicar como versión jugable.


## Nueva prioridad crítica — después de M0815/M0816 — 2026-11-08

Esta sección reemplaza el orden antiguo que priorizaba añadir fingerprint o repetir el constructor 1196. Esas tareas están superadas.

### P0-A — Identificar el objeto global leído en el primer frame
1. Abrir el desensamblado exacto alrededor de ELF VA `0x02334234–0x02334271`.
2. Seguir desde `r10=0x02b9a778` el load `[r10+0x1C]`, la lectura de vtable y el slot virtual `+0x14`.
3. Confirmar con xrefs/relocations/literal pools quién referencia y quién escribe el BSS ELF-relative `0x02a9a794`; calcular PCs Thumb con la semántica correcta.
4. Auditar todos los tipos de escritura relevantes y la cobertura del watchpoint; M0815 no observó escritura +0x1C, pero no se debe convertir una ausencia en prueba absoluta sin verificar cobertura.
5. Identificar clase, layout, propietario, constructor, orden de vida y ruta de publicación del objeto. RTTI `AndroidAsyncIOFileDriver` es candidato, no conclusión.
6. Éxito: demostrar el escritor esperado y por qué no se ejecuta/publica, o demostrar que el slot corresponde a otra clase/servicio.

### P0-B — JNI Java/Glue/CSDK
- Usar el censo M0816 completo; `Resources_GetUserDataFolder` está llamado y conectado a su hook.
- Registrar para métodos candidatos: clase, nombre, firma, thread, PC/LR, argumentos, retorno y uso del valor por el llamador.
- Priorizar `AndroidPlatform.privateFilePath`, `checkPrivateDirectoryExists`, `getApplicationVersion`, `generateUUID`, `getApplicationID`, `SexyAppFrameworkActivity.instance`, `java/lang/Object.GetActivity` solo después de demostrar qué llamada nativa depende de ellos.
- No implementar 85 hooks en bloque.

### P0-C — Otros NULL CALL sites
Analizar por separado LR offsets `0x750bc4`, `0x855734` y `0x217791c`. No asumir una única causa ni reutilizar el arreglo del primer site.

### P1 — Render y recursos, rama separada
- Resolver `screenMatrix` no finita y composite muy oscuro con pruebas A/B de la misma build/config.
- Tratar `ASSET:main.pak` size -1 como discrepancia: PopStudio 6.1 extrajo 9.428 archivos (~4,77 GB), con miles de RTON/PTX/PAM/WEM/BNK; no encontró MAIN.PAK exacto. No inventar entrada ni declarar corrupto el OBB.
- El viewport/FBO y shader original se diagnosticaron en builds anteriores; comprobar primero el código y los logs actuales antes de repetir.

### P2 — Vida de sesión
Validar cierre correcto del worker detached iniciado desde .init_array[1161], audio, controles, escritura/relectura de userdata y una partida completa. No confundir detach del host ni salida de preflight por _Exit con cierre normal del juego.

### P3 — Pulido
Warnings C4244, suite Python 29/29 (sintética), launcher, firma/antivirus y overlays solo después de cumplir hitos de menú y gameplay.

**Regla de experimento:** cada prueba debe separar hipótesis. Escribir predicción y resultado esperado de cada rama antes de ejecutar; cambiar una variable; conservar baseline; guardar logs por build/perfil; comparar hashes; tener reversión clara. Maximizar información por ejecución, no probar cambios aleatorios.

## C-M0.8.18 - Que NO hay que volver a hacer con el slot 0x02a9a794

1. No escribir una vtable (ni el address point `0x0299c530`) en `0x02a9a794`. El codigo
   consume `*(slot)` como puntero a objeto y luego `*(vptr+0x14)`: un nivel de indireccion
   menos. Las pruebas 18-23 lo hicieron y el resultado fue un frame 1 que no retorna.
2. No llamar a `0x021a0828` "como constructor" con argumentos vacios. Sin `operator new` y
   sin `this` no hay instancia; el store del vptr cae en memoria del shim JNI.
3. No seguir buscando un "constructor que falla". El publicador esta identificado
   (`0x023328bc`, stores `0x02332cb2`/`0x02332d02`) y es inalcanzable: no tiene ramas,
   referencias PC-relativas ni relocaciones. Falta encontrar quien debia llamarlo, no
   reparar su cuerpo.
4. No dar por buenos datos `probe` sin re-verificarlos: los natives del ciclo de vida son
   ARM y varios campos se derivaron con decodificador Thumb. `global.app` ya esta corregido
   (era un byte de guarda) y `publish_thunk` esta descartado.
5. Un build correcto, 4.428 frames o un `--help` con exit 0 no son juego funcional. El
   estado sigue siendo NO JUGABLE.

## C-M0.8.19 - Correcciones sobre C-M0.8.18

1. **No citar "un unico escritor" del slot.** El recuento real de `stores` en el bloque es
   282. La cifra 2 vino de una salida truncada. Antes de afirmar unicidad, leer el total.
2. **No usar `xref.py` para probar alcanzabilidad mientras sea monomodo.** `stores`,
   `callers`, `scan` y `dwords` decodifican todo como Thumb; las funciones ARM quedan mal
   leidas. Primero clasificar el modo por funcion.
3. **`0x023328bc` no es el publicador.** Es Thumb, y en `0x02332cac` hace `movs r0,#0`,
   `str r0,[r5,#0x1c]` (r5 = fp = `0x02a9a778`) y `beq` siempre tomado: deja el global a 0.
   El `ldr r1,[r0]` / `blx r1` posterior es inalcanzable.
4. **No leer los NULL CALL como fallos por frame.** Estan deduplicados con un `static
   std::set` y se imprimen una vez por proceso; son registros de arranque.
5. **`lr=0x02434271` no es codigo del frame**: es el copy ctor de
   `EA::Nimble::Json::Value::CZString` (`0x02434238`, 152 bytes).
6. Sigue vigente: no escribir vtables ni punteros falsos en `0x02a9a794`, y **NO JUGABLE**.
