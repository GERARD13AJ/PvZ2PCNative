# ESTADO ACTUAL — PVZ2 PC NATIVE

**Fecha:** 2026-11-07, última revisión aproximada 22:59 (hora local)  
**Veredicto:** NO JUGABLE — build de pruebas  
**Build objetivo:** Windows x64 / Release  
**Juego investigado:** Plants vs. Zombies 2 ROW 13.5.2 — ARM32  
**Carpeta de pruebas:** PRUEBAS_USUARIO_PVZ2PC

## Resumen ejecutivo

El launcher y el runtime de Windows x64 compilan. El launcher abre. El runtime incluido responde a --help. Los archivos reales de PvZ2 13.5.2 se importaron y registraron localmente. ELF32 ya resuelve GNU hash y 11.767 símbolos dinámicos de la biblioteca real.

**El juego aún no arranca normalmente.** La ruta normal detecta que el binario no tiene una huella verificada dentro de kVersions y lo rechaza con código 1. La sonda de constructores/JNI es solo una prueba interna: el último log confirma el retorno de init_array[1195], pero no demuestra que terminen 1196–1202 ni el JNI_OnLoad principal. No se ha alcanzado el menú ni se ha jugado una partida.

## Comprobaciones y resultados

| Componente | Estado | Evidencia / límite |
|---|---|---|
| Compilación nativa Windows x64 | PASS | Última compilación CMake/MSVC Release: BUILD_EXIT=0 |
| Warnings de compilación | WARN | Persisten avisos C4244 de conversiones uint64_t/uint32_t; los avisos C4477 de los printf de diagnóstico se corrigieron |
| Runtime incluido en la carpeta de pruebas | PASS | Copiado desde Release y SHA-256 comparado |
| SHA-256 pvz2native.exe | PASS | 8CA1C901F893FA991C7F02BF0E5A3C56B64FC1C8C15633E26DB98C2215C5E50F |
| SHA-256 z.dll | PASS | 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE |
| Runtime empaquetado --help | PASS | Código de salida 0 |
| Opción de runtime desconocida | PASS anterior | Código de salida 2 en los informes de la sesión anterior; no repetida en esta última compilación |
| Launcher WPF | PASS parcial | Publicado y abierto en una prueba anterior; siguen pendientes comprobaciones manuales de todas las operaciones |
| Suite Python | PASS anterior | 29/29 en la última ejecución documentada a las 21:57:47; no se ha repetido tras los cambios C++ de diagnóstico |
| Archivos reales 13.5.2 | PASS de inventario/hash | XAPK, APK, OBB y ELF ARM32 extraídos en el almacén local; hash coincide con digest publicado por APKPure |
| Verificación de certificado EA/antivirus | PENDIENTE | Coincidir con un hash publicado no acredita la firma oficial ni ausencia de malware |
| SDL/OpenGL/GPU | PASS parcial | Se comprobó contexto OpenGL 4.6 NVIDIA RTX 3050; no implica renderizado del juego |
| ELF32 GNU hash | PASS parcial | 11.767 símbolos dinámicos resueltos |
| Fingerprint 13.5.2 | BLOCKED | No existe entrada verificada en kVersions |
| Arranque normal del juego | BLOCKED | Rechazo seguro de versión desconocida, código 1 |
| Constructores/JNI principal | BLOCKED | La sonda no confirmó la secuencia completa |
| Menú / partida / gráficos del juego | NOT TESTED | No alcanzados |
| Audio / controles / persistencia | NOT TESTED | No alcanzados |
| Mods dentro del juego | BLOCKED | Los overlays aún no están montados por el VFS |

## Archivos reales locales

- Paquete: Plants vs. Zombies 2 ROW 13.5.2.
- XAPK: 1.001.915.936 bytes.
- SHA-256 del XAPK: baf8956da089acd4eb658aff146360c8e2e2e496ca3bcb905c11eff8c5ce56c1.
- APK: com.ea.game.pvz2_row.apk.
- OBB: main.1064.com.ea.game.pvz2_row.obb (935.854.080 bytes).
- Biblioteca: libPVZ2.so (43.997.528 bytes, ARM32).
- Clave local: cac41c9be6a788c85e2790034fcdc2ebcfe77ed938fd491a5e082adaed176a5b.
- Ubicación: %LOCALAPPDATA%/PVZ2PCNative/GameVersions/<clave>.
- El contenido propietario está fuera del repositorio y no se incluye en la carpeta de pruebas.

El hash del paquete coincide con el digest publicado por APKPure. No se ha certificado el firmante de EA ni se ha realizado una comprobación antivirus independiente.

## Última sonda de constructores/JNI

Logs:
- jni_probe_main_tick.stdout.log
- jni_probe_main_tick.stderr.log

Hallazgos:
1. La sonda llega a registrar que libPVZ2.so .init_array[1195] devolvió el control.
2. El último muestreo del hilo principal registrado es tid=1 sample=467968, PC=0x00001004.
3. Después de ese punto siguen apareciendo muestras del trabajador tid=2 en el ciclo de espera periódica; el log no muestra una finalización global de constructores ni el resultado final de JNI_OnLoad.
4. tid=2 recorre repetidamente aproximadamente 0x022A2274–0x022A2358. El desensamblado y las direcciones de import apuntan a mutex, condition variable temporizada y reloj. No está demostrado que sea la causa del bloqueo principal.
5. El proceso de sonda se detuvo manualmente para evitar que siguiera consumiendo recursos sin progreso visible. No se registró como crash ni como prueba superada.
6. La sonda se ejecutó con el runtime de diagnóstico anterior a los últimos cambios de formato printf. El runtime final se recompiló después y se comprobó con --help; la sonda no se repitió tras esos cambios de formato.

**Próxima investigación:** instrumentar entrada/salida de dispatch_svc y handle_import_call, localizar la última llamada BEGIN sin END y determinar qué constructor/import/JNI impide que el hilo principal continúe.

## Estado del proceso

Al cerrar esta actualización:
- No hay ningún proceso pvz2native.exe activo.
- No se ha dejado ninguna sonda ejecutándose en segundo plano.
- El runtime empaquetado está sincronizado con Release por SHA-256.
- No se ha tocado kVersions ni se han introducido offsets de otra versión.

## Qué falta para jugar

1. Aislar la llamada que no devuelve el control después de init_array[1195].
2. Confirmar init_array[1196]–[1202] y JNI_OnLoad de libPVZ2.so.
3. Derivar y validar fingerprint, JNI registrations y funciones lifecycle/surface de 13.5.2.
4. Habilitar el arranque normal solo con datos verificados.
5. Llegar al menú real y validar lectura de OBB/RSB/RSG.
6. Probar render, controles, audio y guardado.
7. Jugar una partida real, cerrar y reabrir para verificar persistencia.

La versión 1.0.0 sigue reservada hasta que se cumplan los criterios de POLITICA_VERSIONES.md.


## Actualización operativa — 2026-11-08 (estado más reciente)

**Veredicto global: NO JUGABLE todavía.** La sonda de constructores/JNI ya completa; la ruta normal aún no está validada.

### Nueva evidencia
- libPVZ2.so ARM32 de 13.5.2: 1.202 entradas .init_array (0–1201); tres módulos suman 1.203 constructores en el loader.
- La sonda jni_probe_final_cleanup.stdout.log confirma que .init_array[1196]–[1201] retornan.
- JNI_OnLoad de libPVZ2.so devuelve 0x00010004 (retorno normal); se registran 15 métodos nativos.
- Mensaje de la sonda: “finished safely before version-specific startup”; “PROBE_EXIT=0”.
- La causa del antiguo bloqueo del constructor 1196 se identificó en el runtime: callbacks anidados compartían SP. Ahora cada nivel tiene una pila invitada independiente de 128 KiB; límite 8 niveles. La traza enseña SP distintos entre profundidad 0 y 1.
- La rama de sonda incorpora apagado y limpieza del runtime antes de destruir imagen y GuestRuntime. El proceso ya no permanece activo y el código de salida del proceso fue 0.
- tid=2 se inicia en 0x0221a20c (arg 0x031917a0) durante el constructor 1195 y aparece en una espera periódica 0x022a2274–0x022a2358. Su rutina y terminación individual siguen sin identificarse; no afirmar que sea específicamente audio.
- Build Release x64: BUILD SUCCESSFUL, exit 0.
- Runtime empaquetado --help: exit 0.
- SHA-256 EXE en Release y Runtime: 09358FE6353D9685B347DAE1F5C661C6CB695FD80C1DB44962462E5E8D89F6A4.
- SHA-256 z.dll en Release y Runtime: 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE.
- Warnings C4244 de conversiones uint64_t/uint32_t siguen pendientes.

### Lo que esto NO demuestra
- No se ha habilitado la ruta normal: kVersions no tiene fingerprint validado para esta build 13.5.2.
- La sonda termina antes de arranque version-specific; no muestra el menú.
- No se han probado carga de OBB/RSB/RSG, render del juego, audio de gameplay, entrada, guardado o partida.
- 1.0.0 sigue bloqueada por criterios de aceptación.

### Siguiente trabajo
1. Identificar la rutina real de tid=2 y cómo termina/se gestiona.
2. Derivar fingerprint seguro de 13.5.2 y comprobar las 15 funciones JNI registradas con Dex/desensamblado.
3. Derivar los offsets ARM32 reales de GameAppInitialize/lifecycle/surface/frame, distinguiendo ARM/Thumb.
4. Añadir la versión a kVersions solo tras validarla.
5. Lanzar la ruta normal, llegar al menú real y probar recursos, controles, audio y una partida completa.


## Actualización operativa — 2026-11-08 (sonda tid=2)

- El \`runtime.log\` adjunto corresponde a un intento de arranque normal que rechaza ROW 13.5.2 porque no hay fingerprint verificado en \`kVersions\`. El loader resuelve 11.767 símbolos, mapea los módulos y crea contexto OpenGL 4.6; no llega a GameApp ni al menú.
- Nuevo build Release x64 compilado y sincronizado. EXE SHA-256: \`812EDF7FE623E74100EFC1E9438F53D6ABC8B671E7BA7CC1A67EFEB3BC702118\`. z.dll SHA-256: \`4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE\`. \`--help\` exit 0.
- Suite Python actual: 29/29 OK.
- El log \`jni_probe_tid2_identity.stdout.log\` demuestra retornos de constructores 1196–1201, JNI_OnLoad 0x00010004 y 15 métodos nativos. También localiza la creación de tid=2 en constructor 1161 y captura callable/contexto.
- El worker se comporta como consumidor de una cola con mutex y condición temporizada; su propietario y la señal normal de cierre siguen sin conocerse.
- La limpieza de esta ejecución no terminó naturalmente. Se detuvo manualmente el proceso \`pvz2native.exe\` tras verificar que era el proceso de la sonda. \`PROBE_EXIT=-1\` significa terminación externa, no crash confirmado.
- No queda proceso \`pvz2native.exe\` activo. El informe de análisis está en \`ANALISIS_TID2_2026-11-08.md\`.

**Estado global: NO JUGABLE.** El fingerprint sigue bloqueando el arranque normal. Menú, recursos en ejecución y partida real siguen sin probarse.


## Estado revisado 2026-11-08 — P0.2 / M0.8.4

- La espera que impedía cerrar la sonda se explicó por la semántica detached ignorada. Constructor 1161 llama pthread_attr_setdetachstate(1) y después pthread_create. El shim ya conserva ese estado y separa el std::thread host.
- La nueva sonda alcanza los retornos 1196–1201, JNI_OnLoad 0x00010004, 15 métodos y termina con PROBE_EXIT=0. No queda proceso.
- El modo preflight acaba con _Exit porque no ha iniciado el lifecycle y no puede pedir al propietario del worker que cierre. No se ha demostrado [thread 2] finished; la gestión del worker detached en una sesión normal sigue pendiente.
- Build Release correcto; hashes Release/Runtime coinciden; --help exit 0; suite Python 29/29; git diff --check 0.
- El runtime.log aportado sigue mostrando rechazo de versión: falta fingerprint verificado de 13.5.2 en kVersions.

**Estado global: NO JUGABLE.** No se ha ejecutado GameAppInitialize ni se ha alcanzado el menú. OBB/RSB/RSG en ejecución, render, controles, audio del juego y una partida siguen sin probar.


## Actualización M0.8.5 — 2026-11-08, prueba normal aislada

**Veredicto: NO JUGABLE.** La ruta normal ya supera la identificación 13.5.2 y alcanza el bucle de frames; la ventana resultante sigue negra.

| Comprobación | Resultado | Evidencia / límite |
|---|---|---|
| Build Release x64 | PASS | `compile-msvc.bat`, BUILD SUCCESSFUL |
| Runtime `--help` | PASS | Exit 0 |
| Argumento desconocido | PASS | Exit 2 esperado |
| Suite Python | PASS | 29/29 |
| Hash EXE | PASS | `EF31FE6682F5E5628615C2213A0427B07B8E5FBA136F583C9F3044D2FCA0EAEC` |
| Hash z.dll | PASS | `4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE` |
| Imports nuevos | PASS parcial | No se reportan `strtoll_l`, `strtoull_l`, `sincosf` ni `__vsprintf_chk` como missing en la nueva ejecución |
| Constructores libPVZ2 | PASS | Índices 0–1201: 1.202 entradas devuelven |
| JNI_OnLoad | PASS | Retorno `0x00010004` |
| GameApp / lifecycle | PASS parcial | GameAppInitialize y callbacks de aplicación/superficie ejecutados |
| Índice del OBB | PASS parcial | 9.425 archivos / 2.666 RSG; 25 omitidos. No demuestra que todos los recursos se puedan leer |
| Ventana / bucle de frames | PASS parcial | Ventana `PvZ 2: RE - 59 FPS`; más de 1.500 callbacks registrados |
| Menú / imagen del juego | FAIL / NOT REACHED | Captura PrintWindow completamente negra; composición final muestreada 0/9 píxeles no negros |
| Frame callback | BLOCKED parcial | Frame 1 informa SP 162 palabras por debajo del esperado; no se cuenta como retorno normal |
| Punteros nulos | BLOCKED | Cuatro sitios de llamada registrados, offsets LR 0x750bc4, 0x855734, 0x217791c y 0x2334271 |
| RSB/RSG assets | PARTIAL | Índice generado; `ASSET:main.pak` size -1; lectura real no validada completa |
| Guardado | FAIL | `snapshot2.dat.tmp` no abre; SavePackage de Player profiles falla |
| Audio / teclado / ratón / partida / persistencia | NOT TESTED | No se han superado los criterios de juego real |

El test se lanzó desde `Runtime/M085` con `config.m085.ini`, perfil `M085Preflight` y `persist_saves=0`; no se empleó el perfil normal del jugador. La ejecución se cerró tras capturar la ventana y los logs para no dejar el runtime consumiendo recursos.

**Conclusión:** la fase de constructor/JNI/fingerprint está superada en el arranque normal. El bloqueo principal actual es el renderizado/estado de la escena, con fallos de retorno/punteros y recursos/guardados pendientes. La build no debe etiquetarse como jugable ni como 1.0.0.

---

## Plan M0.8.6 — 2026-11-08 (Análisis y próximas tareas)

### Causa raíz confirmada (esta sesión)

| Bloqueo | Causa técnica | Archivo / Línea |
|---|---|---|
| Ventana negra / screenMatrix NaN/Inf | `glViewport(0,0,0,1280)` en pass escena (FBO offscreen) → proyección `2/0=inf` → matriz corrupta. Fix actual en `gl_glViewport` **solo corrige `framebuffer 0` (composite)**, no el pass de escena. | `libgles.cpp:549-599` |
| SP desviado frame 1 (162 palabras) | Null Call en LR `0x2334271` **antes** del retorno → rompe stack frame. | `dynarmic_config.cpp:1439` |
| 4 Null Calls (LR: 0x750bc4, 0x855734, 0x217791c, 0x2334271) | Vtable slots a 0 → objetos no construidos (`AndroidAppDriver`, `AsyncIOFileDriver`, etc.). Falta `.probe` en `kVersions[13.5.2]`. | `symbols.cpp` (probe vacío para 13.5.2) |
| userdata write FAIL | Directorio `userdata` no existe. `c_fopen` no crea padres. `android_game_app.cpp:354` crea `save_dir` pero no `userdata_dir`. | `libc_stdio.cpp:438` |
| main.pak size -1 | `MAIN.PAK` no en `RsbIndex::entries_` (9.425 archivos indexados, 25 skipped). | `rsb_index.cpp`, `android_game_app.cpp:233` |

### Tareas M0.8.6 (orden estricto)

1. **M0.8.6.1** `libc_stdio.cpp:c_fopen` → `std::filesystem::create_directories(parent(hpath))` antes de `fopen`.
2. **M0.8.6.2** `libgles.cpp:gl_glViewport` → corregir `w==0||h==0` en **todos** FBOs (quitar condición `g_bound_fbo==0` para viewport degenerado).
3. **M0.8.6.3** Log diagnóstico en `gl_glViewport`: `lr`, x, y, w, h recibidos; comparar con `sub_ABC650` (stride 124) en ELF.
4. **M0.8.6.4** Añadir `.probe` a `kVersions[13.5.2]` en `symbols.cpp`: `driver_vtable`, `publish_thunk`, `file_driver`, `gate_skip_frame`, `gate_focus`, `gate_running`, `gate_surface`, `app_driver_field` desde ELF exacto 13.5.2.
5. **M0.8.6.5** Verificar `MAIN.PAK` en `RsbIndex::entries_`; log "asset miss" con nombre normalizado en `get_asset_file_size`.
6. **M0.8.6.6** Build `M086` (`compile-msvc.bat`), copiar a `Runtime/M086/`, `config.m086.ini` con `persist_saves=1`, ejecutar, capturar ventana/logs, actualizar **todos** los registros.

### Criterios de éxito M0.8.6

- `fopen("./No_Backup/...")` → OK (directorio creado).
- Ventana muestra **contenido no negro** (splash/logo).
- `Native_onDrawFrame[1]` retorna con SP correcto (sin "did NOT return").
- **0 Null Calls** en frames 1–10.
- `size("ASSET:main.pak")` > 0.
- Logs y capturas en `PRUEBAS_USUARIO_PVZ2PC/Informes/`.
- `REGISTROS DE PROJECTO/*`, `IMPLEMENTATION_LOG.md`, `TEST_REPORT.md` actualizados.

**Estado global: NO JUGABLE (M0.8.6 en progreso).**
---

## Estado revisado 2026-11-08 — M0.8.8

**Veredicto: NO JUGABLE.** El arranque normal ROW 13.5.2 avanza por constructores/JNI/lifecycle y llega al bucle de frames, pero no muestra el menú.

### Avances confirmados
- M0.8.6 corrige la traducción de No_Backup como raíz userdata_dir y valida c_mkdir; snapshot2.dat.tmp abre OK en M086.
- M0.8.7 mapea HttpTransactionError(J)V en 0x021B0640, validado por R_ARM_RELATIVE y desensamblado. M087 registra dos llamadas al callback offline.
- M087 abre snapshot2.dat.tmp y global_save_data.hash en el perfil aislado. Persistencia completa tras reinicio no probada.
- El shader magenta constante se compila en M087GLProbe, pero el framebuffer final sigue 0/9 no negro (RGBA 0,0,0,0).
- M0.8.8 añade lecturas del backbuffer después del clear del host y después del frame, y consulta estados GL adicionales sin modificarlos.

### Build / tests M0.8.8
- EXE Release/Runtime: F8FB3B38742563B95B010690A487EA78CF41FAB2FE426960F2FD748A9E28D235.
- z.dll Release/Runtime: 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE.
- --help 0; argumento inválido 2; Python 29/29; git diff --check 0.
- Runtime/M088 preparado: config.m088gl.ini, perfil M088GLProbe, persist_saves=0, debug_clear=1 y flat_fragment=1.
- La prueba M088 sigue pendiente: otra instancia M086 estaba activa cuando se intentó lanzar; no se cerró ni se abrieron dos runtimes simultáneos.

### Bloqueos activos
- Renderizado/framebuffer negro; causa no aislada.
- screenMatrix Inf/NaN.
- Frame 1 SP 162 palabras abajo por Null Call en LR 0x2334271.
- Cuatro Null Call sites: 0x750bc4, 0x855734, 0x217791c, 0x2334271.
- ASSET:main.pak size -1; lectura RSB/RSG completa no validada.
- Escritura/relectura persistente completa, audio, controles y nivel completo no probados.

**Siguiente paso:** ejecutar M088 cuando la instancia M086 termine y estudiar las lecturas pre/post de framebuffer.
**Estado global NO JUGABLE; no cumple criterios 1.0.0.**
 
## Actualización 2026-11-08 — A/B shader M088 y M0.8.9

**Hallazgo:** con el mismo M088 y estado GL, flat_fragment=1 muestra 9/9 píxeles magenta en GL_BACK, mientras flat_fragment=0 (shader original) deja 0/9 no negros. Clear host correcto. Estado consultado: alpha_test=0, logic_op=0, polygon FILL, sample coverage=0, framebuffer_sRGB=0, depth_clamp=0, clip_planes=0, draw/read GL_BACK. SDL/OpenGL/backbuffer sí pueden dibujar; la ruta del shader original o sus entradas necesitan aislarse.

Frame1 sigue con Null Call LR0x2334271; SP 162 palabras bajo lo esperado y FBO1 activo después del halt. Otros Null Calls en 0x750bc4, 0x855734 y 0x217791c.

M0.8.9 añade fragment_probe: 1 textura cruda, 2 color varying, 3 textura*color sin premultiplicar, 4 UV gradient. Mantiene flat_fragment magenta separado y aplica la sonda solo al shader compuesto identificado. Runtime/M089 listo con perfiles separados. EXE SHA D8BBD8EBED7FC5D3BCAADAB5E200D40B0E37701CC1AA74BDB5B0FDEC5AA66AE5; z.dll 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE. CLI 0/2, Python 29/29, diff-check 0.

La primera ejecución M089 está pendiente porque otra instancia M086 (PID38860) se mantiene activa bajo timeout.exe. No se cerró ni se lanzó otro runtime.

**Estado global NO JUGABLE.** No hay menú ni partida real demostrada.
 
### M0.8.9 — probes de entrada disponibles
- Probe 1 raw texture: 6/9 muestras del composite no negras; texture2D/UV devuelven color en parte de la cuadrícula.
- Probe 2 vertex colour: 9/9 muestras blancas (255,255,255,255).
- Estas mediciones descartan textura completamente vacía/negra y color varying completamente negro. Aún no localizan por qué el shader original devuelve negro.
- Probe 3 (texture*color sin premultiplicar) sigue pendiente. Una instancia M086 externa, PID45980, iniciada a las 04:25:02 con config.m086.ini, bloqueó el lanzamiento seguro. No se detuvo.
- El estado global sigue NO JUGABLE.
 
### M0.8.9 probe3 y M0.8.10
- Probe1 textura cruda: 6/9 muestras no negras.
- Probe2 color varying: 9/9 muestras blancas.
- Probe3 producto textura×color sin premultiplicar: 6/9 no negras, RGBA idéntico al modo textura cruda.
La diferencia del shader original que permanece bajo sospecha es el bloque de variable local o la operación color.rgb *= color.a; todavía no está probado.

M0.8.10 añade probe5 con la misma variable local y sin alpha multiply, y probe6 con el bloque y multiplicación original. Build Release y Runtime EXE SHA 20F5D5A98E165C395E688632B22E9C92E4E2BE1C79A116254C675C35C81B7A40; z.dll 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE. CLI 0/2; Python 29/29; diff-check 0.

La prueba probe5/6 no ha comenzado: instancia M086 externa PID22736 activa desde 04:32:52; no se cerró.
Estado global NO JUGABLE.
 
Probe5 M0.8.10 (variable local color sin premultiplicación) produce 6/9 muestras visibles, igual que los modos raw texture y texture*colour directo. Esto descarta la variable local como causa. Falta el modo6 que incluye la instrucción original color.rgb *= color.a. La prueba está pendiente por M086 externo PID43776. Juego NO JUGABLE.
 
Probe6 M0.8.10, que incluye color.rgb *= color.a, obtiene 6/9 muestras visibles pero mucho más oscuras (RGB 0,2,1; 46,41,42; 26,31,27; máximo sum 144). No reproduce el negro absoluto 0/9 observado en el shader original M0.8.8. No se ha confirmado la causa raíz. Se preparó un control del shader original M0.8.10 con fragment_probe=0 y perfil M0810OriginalControl; no pudo empezar porque M086 externo PID46180 estaba activo.
 
### Control original M0810 — resultado
El shader original con fragment_probe=0, en la misma M0.8.10, da la misma salida que el modo6: 6/9 píxeles de color muy oscuro (máximo sum RGB 144) y tres negros. Por tanto, el shader de la build actual no es 0/9 negro absoluto; es casi negro. El resultado de M088 no se reproduce. snapshot2.dat.tmp abre OK. Frame1 sigue sin retorno normal, con Null Call y FBO1 activo; otros tres Null Calls siguen pendientes.
 
M0.8.11 añade dos pruebas al selector de fragment shader: probe7 (color.a como gris) y probe8 (RGB multiplicado explícitamente por vec3(alpha)). La finalidad es distinguir alpha realmente bajo frente a un problema del compound assignment/precisión. La edición fuente y backups están hechos; la build Release y la ejecución de estas pruebas están pendientes de confirmación. No se ha corregido el shader original.

## Actualización M0.8.13 — 2026-11-08

Se corrigió y probó la primera rama de Resources_GetAssetFileInfo: cuando la ruta existe en el disco, el hook devuelve esa ruta con offset 0 y longitud real, igual que el Java original 13.5.2. La prueba M0813 confirmó global_save_data.hash (24 bytes), global_save_data (941 bytes) y el OBB como archivos de disco. Build Release x64 y smoke CLI PASS.

El estado del juego sigue **NO JUGABLE**. Persisten cuatro NULL CALL sites (0x2334271, 0x750bc4, 0x855734, 0x217791c), frame 1 no retorna normalmente, screenMatrix sigue no finita y la imagen muestreada continúa muy oscura (6/9 píxeles no negros, máximo RGB sum 144). MAIN.PAK no está presente como entrada exacta del índice RSB (9.425 nombres indexados). No se probó menú ni partida real.

La primera llamada nula ocurre durante una ruta donde el stack contiene un banco Wwise con cabecera BKHD y texto AkSilence; es una pista de la ruta de audio, no una identificación definitiva del objeto. Siguiente prioridad: identificar el servicio/objeto Wwise esperado y su inicialización real, sin fabricar vtables ni callbacks. Después resolver los otros tres sites y el render.
Informe: INFORME_M0813_20261108.md. El proceso propio se detuvo y no queda pvz2native.exe abierto.


## Actualización operativa más reciente — M0815/M0816 — 2026-11-08

### Identidad de versión y ciclo de vida
La entrada de versión `13.5.2-row-arm32` está presente en `pvz2native/src/game/symbols.cpp`. Sus patrones de 8 bytes son:
- GameAppInitialize: `0xE28DB01CE92D4FF0` en offset `0x21612dc`.
- Native_onDrawFrame: `0xE79F0000E59F0024` en offset `0x2167bbc`.

M0816 registra identificación verificada de 13.5.2. Se ejecutaron GameAppInitialize (0x022612dc runtime), WillFinishLaunching, LifecycleObserver, WillBecomeForeground, SurfaceCreated, SurfaceChanged y DidBecomeActive. Por tanto, la antigua nota de que falta fingerprint o no se ha llamado GameAppInitialize queda supersedida.

### Primer frame y watchpoint
- Primer NULL CALL: ELF VA `0x0233426e`, instrucción `BLX r2`, `r2=0`, LR runtime `0x02434271` (offset 0x2334271).
- Contexto: runtime `0x02b9a778`; slot/objeto candidato `0x02b9a794` (contexto +0x1C), leído como cero.
- M0815 vigiló `[0x02b9a778,0x02b9a7d8)` desde antes de los constructores. .init_array[1178] escribió `0xFFFFFFFF` en +0x58 y +0x5C; ninguna escritura en +0x1C quedó registrada.
- No se ha probado aún la clase propietaria ni el motivo por el que el objeto no se publica. AndroidAsyncIOFileDriver es solo un candidato de RTTI.

### JNI y llamadas pendientes
M0816 registró 85 métodos en el censo inicial. Resources_GetUserDataFolder se llamó una vez y llegó a su hook; no es correcto decir que esa función nunca se registra o se llama. Se vieron métodos Glue/CSDK/Nimble no implementados; su relevancia debe confirmarse por el caller.

### Otros bloqueos
Los cuatro sitios NULL CALL son 0x2334271, 0x750bc4, 0x855734 y 0x217791c. El primer frame no retorna normalmente; SP queda 162 palabras bajo el esperado. El host siguió llamando al bucle de frames hasta aproximadamente 47.507, pero no se acreditó menú ni gameplay.
MAIN.PAK sigue ausente como entrada exacta en el índice extraído por PopStudio 6.1; no se ha demostrado que cause el primer null. Render/screenMatrix sigue siendo rama independiente con resultados de pruebas anteriores variables por build.
Persistencia completa, audio real, controles, una partida completa y cierre/reapertura no están demostrados.

Informe detallado: `INFORME_M0815_M0816_WATCHPOINT_JNI_20261108.md`.
**Estado global: NO JUGABLE.**


## Nota de limpieza de proceso M0816 — 2026-11-08

Al cierre documental, el PID principal M0816 (41816) ya no aparece. Windows todavía enumera un PID 40904 llamado pvz2native.exe, cuyo proceso padre registrado es 41816. La consulta devuelve ruta ejecutable y línea de comandos vacías, 0 hilos, 0 handles propios y memoria de 48 KB; tasklist muestra estado Unknown. Stop-Process devuelve Access Denied. No se debe afirmar que el proceso esté ejecutando el juego ni que se haya eliminado. La evidencia es compatible con un objeto de proceso terminado pero aún enumerado por el sistema; no se pudo confirmar el estado kernel definitivo. No seguir intentando terminarlo con operaciones destructivas. Revalidar en una sesión nueva antes de lanzar otro runtime.


## Verificación posterior de procesos — 2026-11-08
La enumeración posterior de Get-Process ya no encuentra ningún pvz2native.exe. Por tanto, el último estado observado no muestra procesos de prueba activos. La comprobación anterior del PID 40904 devolvió Access Denied, pero la entrada desapareció después; no se registró la causa exacta.

## Actualizacion M0.8.18 - 2026-11-08

- Informe: `PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0818_OWNERSHIP_SLOT_20261108.md`.
- Se localizo el **unico** sitio que publica el objeto del primer frame: funcion
  `0x023328bc`, `str r0,[r5,#0x1c]` en `0x02332cb2` seguido de comprobacion de nulo y
  `blx [vptr+8]`; en la ruta de fallo publica `0` en `0x02332d02`.
- Esa funcion **no esta referenciada** por ninguna rama, referencia PC-relativa ni
  relocacion del binario: no puede haberse ejecutado. Explica el slot nulo mejor que la
  hipotesis del constructor fallido.
- `0x02a9a794` es un global independiente, no un campo de estructura.
- `global.app` corregido: `0x02a9a764` es un byte de guarda de inicializacion estatica.
- Retirada la llamada experimental al constructor `0x021a0828`; build Release x64 nueva
  (`ab2cc61f...`) probada en perfil aislado M0818: 4.428 frames, los mismos 4 NULL CALL,
  frame 1 no retorna normalmente (SP 162 palabras), estado estacionario de 27 imports.
- Sigue NO JUGABLE: sin menu, sin partida.

## Correccion M0.8.19 - 2026-11-08

La conclusion de M0.8.18 ("el slot tiene un unico escritor inalcanzable") **queda
retirada**; detalle en `PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0818_OWNERSHIP_SLOT_20261108.md`.

- `stores` sobre el bloque del slot devuelve **282** impactos, no 2 (la cifra anterior
  venia de un `tail` truncado). Hay escritores como `0x02389688`, `0x0238a338`,
  `0x0238ae98`, `0x0238afcc`.
- `tools/elf/xref.py` decodifica todo como Thumb en `stores`/`callers`/`scan`/`dwords`; los
  "0 callers" no prueban inalcanzabilidad.
- El cuerpo `0x023328bc..0x02332ea8` es Thumb (100 %) y su store escribe 0 con `beq`
  constante: limpia el global, no lo publica.
- Los NULL CALL se deduplican con un `static std::set`: son registros de arranque, no
  fallos por frame. `lr=0x02434271` esta en el copy ctor de `EA::Nimble::Json::Value::CZString`.
- Las medidas de ejecucion (4.428 / 1.620 frames, 27 imports) siguen siendo validas para el
  EXE `ab2cc61f...`. Estado global: **NO JUGABLE**.
