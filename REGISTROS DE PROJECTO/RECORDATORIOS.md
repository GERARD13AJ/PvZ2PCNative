# RECORDATORIOS Y REGLAS PARA TODOS LOS CHATS

## Lectura y continuidad
- Leer primero el archivo de la raíz: 1- LEER INPORTANTE.md.
- Es una guía del usuario, no un archivo ejecutable ni un recurso que haya que implementar.
- La carpeta de registros oficial es C:/Users/mark1/Desktop/pvz 2 = pc/REGISTROS DE PROJECTO.
- Revisar LEEME_PRIMERO.md, PROGRESO.md, ERRORES.md, CRITICO DE ARREGLO.md, RECORDATORIOS.md y REGISTRO.md.
- Comprobar el estado real del PC y los informes antes de asumir que algo sigue igual.
- Registrar cada modificación técnica en IMPLEMENTATION_LOG.md y cada prueba en TEST_REPORT.md.
- Mantener ESTADO_ACTUAL.md sincronizado con lo que realmente se ha probado.

## Objetivo técnico
- El juego objetivo es el Plants vs. Zombies 2 Android ORIGINAL.
- No crear un clon, remake ni reimplementar gameplay desde cero.
- El host soportado es Windows x64. No compilar Win32.
- Solo se traduce CPU ARM con Dynarmic; el resto son capas nativas de compatibilidad.
- Mantener las funciones, símbolos, fingerprints y offsets específicos de cada versión separados.

## Integridad y seguridad
- No añadir direcciones inventadas ni reutilizar offsets de otra versión.
- Un import desconocido debe fallar de forma explícita.
- No falsear JNI_OnLoad, retornos, objetos ni callbacks para aparentar un arranque completo.
- No tocar la verificación de compras ni fabricar recibos, firmas, tokens o callbacks de pago.
- No fingir servicios de EA ni capacidades online.
- No borrar APK, OBB, .so, archivos personales, carpetas de usuario ni logs.
- No usar git reset --hard, git clean -xfd ni operaciones destructivas.
- No desactivar Defender, cambiar políticas de seguridad o ejecutar limpieza destructiva.
- Comprobar espacio libre y filesystem antes de builds/descargas grandes. C: es NTFS; D: es exFAT y no debe utilizarse como build tree de Visual Studio.
- Mantener binarios y recursos propietarios fuera del repositorio y fuera de Git.

## Build y pruebas
- El build oficial es build-win64 en Release x64.
- El ejecutable de desarrollo está en build-win64/pvz2native/Release/pvz2native.exe.
- La carpeta de pruebas del usuario es PRUEBAS_USUARIO_PVZ2PC.
- Después de compilar, comparar SHA-256 al sincronizar Runtime/pvz2native.exe y Runtime/z.dll.
- --help es una prueba del CLI, no del juego.
- 29/29 Python tests es una suite sintética del inspector/mod manager, no una prueba de gameplay.
- Una ventana SDL/OpenGL no demuestra que el menú del juego se haya dibujado.
- Una sonda JNI/constructores no es una sesión jugable.
- No dejar sondas colgadas consumiendo recursos; guardar logs y detener solo el proceso de prueba identificado.

## Versiones
- kVersions no contiene una entrada verificada de 13.5.2.
- No habilitar la ruta normal hasta disponer de fingerprint y JNI/símbolos confirmados.
- 1.0.0 queda reservada hasta alcanzar menú, partida real, controles, audio y persistencia, según POLITICA_VERSIONES.md.
- El launcher puede administrar perfiles/builds aunque el runtime de una versión siga bloqueado.

## Estado actual que no se debe olvidar
- 13.5.2 ROW ARM32 está importada localmente.
- GNU hash está implementado en ELF32 y se identifican 11.767 símbolos dinámicos.
- El arranque normal se rechaza de forma segura por fingerprint desconocido.
- La sonda llegó al retorno de init_array[1195], pero no ha confirmado 1196–1202 ni JNI_OnLoad principal.
- El hilo tid=2 muestra un bucle de espera periódica; no está confirmado como causa del bloqueo principal.
- Última compilación: BUILD_EXIT=0. Runtime empaquetado --help: 0. Quedan warnings C4244 por revisar.
- Ningún proceso pvz2native.exe de diagnóstico debe permanecer abierto al finalizar una sesión de documentación.

## Comunicación
Explicar siempre qué se ha comprobado, qué es hipótesis, qué falta y cuál es el siguiente paso. No decir que el juego está terminado o listo para jugar mientras no exista evidencia de una partida real.


## Estado revisado — 2026-11-08 (esta sección sustituye el resumen antiguo)

- El binario exacto es PvZ2 ROW 13.5.2 ARM32.
- libPVZ2.so tiene 1.202 entradas .init_array, índices 0–1201; el loader informa 1.203 constructores sumando los tres módulos.
- La sonda final registra retorno de 1196–1201, JNI_OnLoad principal 0x00010004, 15 métodos nativos y PROBE_EXIT=0.
- Causa corregida: pilas invitadas compartidas entre callbacks ARM anidados. Ahora hay pila independiente de 128 KiB por profundidad, máximo 8 niveles.
- pthread_once usa std::call_once y existe el import CRYPTO_THREAD_run_once.
- El cierre de la sonda llama a audio shutdown y join de los hilos guardados antes de liberar imagen/runtime. El proceso ya no queda abierto.
- tid=2 se vio en bucle de espera 0x022a2274–0x022a2358. La identidad no está confirmada y no hay línea “[thread 2] finished”; no etiquetarlo como audio ni decir que acabó individualmente.
- Runtime Release y carpeta Runtime están sincronizados: EXE SHA256 09358FE6353D9685B347DAE1F5C661C6CB695FD80C1DB44962462E5E8D89F6A4; z.dll 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE.
- --help devuelve 0. Build Release x64 devuelve 0.
- El arranque normal sigue bloqueado por fingerprint no validado en kVersions. No se ha probado menú ni partida; NO JUGABLE.
- Siguiente prioridad: identificar tid=2; derivar fingerprint, 15 JNI/lifecycle/surface de la versión exacta; arrancar ruta normal y probar menú/recursos.


## Estado revisado — 2026-11-08 (instrumentación adicional)

- El log nuevo demuestra que tid=2 se crea en \`.init_array[1161]\`, no en 1195. La referencia anterior a 1195 queda supersedida.
- El argumento de pthread_create contiene callable \`0x022a21f0\` y contexto \`0x03191740\`. El proxy \`0x0221a20c\` llama esa callable y luego ejecuta operator delete y pthread_exit.
- \`0x022a2200\` es un worker de cola con mutexes y condición temporizada; el propietario/subsistema y el significado de \`contexto + 0x48\` no están confirmados. No llamarlo hilo de audio ni modificar la bandera.
- El PLT confirma pthread_mutex_lock/unlock, pthread_cond_timedwait, pthread_cond_signal y gettimeofday.
- La sonda nueva alcanzó los constructores 1196–1201, JNI_OnLoad 0x00010004 y 15 métodos, pero no finalizó la limpieza; se detuvo manualmente el único proceso de diagnóstico. \`PROBE_EXIT=-1\` no significa crash invitado.
- Build Release x64 y Runtime sincronizados; EXE SHA-256 \`812EDF7FE623E74100EFC1E9438F53D6ABC8B671E7BA7CC1A67EFEB3BC702118\`; z.dll SHA-256 \`4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE\`.
- \`--help\` exit 0; \`git diff --check\` OK; suite Python actual 29/29.
- Sigue faltando fingerprint 13.5.2; no hay GameAppInitialize ni menú ni partida probados. NO JUGABLE.


## Recordatorio actualizado — 2026-11-08 (M0.8.4)

- El constructor 1161 solicita pthread_attr_setdetachstate(1) antes de crear tid=2. Este valor se confirmó en el ELF y en el log; PLT slot 260 corresponde a pthread_attr_setdetachstate.
- Se corrigió el shim para preservar detachstate y separar el std::thread host en pthread_create. No se debe volver a tratar todos los guest threads como joinable.
- La sonda preflight finaliza el proceso con std::_Exit porque el modo probe no ejecuta el lifecycle normal que detendría al worker. No libera imagen/runtime debajo de un hilo detached.
- jni_probe_detach_fixed.stdout.log: detach=1, detached guest thread tid=2, constructores 1196–1201, JNI_OnLoad 0x00010004, 15 métodos y PROBE_EXIT=0.
- No aparece [thread 2] finished; el hilo no ha demostrado su retorno normal. El cierre de workers en sesiones normales sigue pendiente de validar.
- Build Release/Runtime sincronizados, --help exit 0, Python tools tests 29/29, git diff --check 0.
- Estado global sigue NO JUGABLE hasta validar fingerprint/lifecycle 13.5.2, menú y una partida real.

---

## Recordatorio actualizado — 2026-11-08 (M0.8.6: arranque normal, ventana negra)

- **M0.8.5 completado:** 13.5.2 arranca normal, constructores/JNI PASS, 1500+ frames, PERO ventana negra, SP desviado, 4 Null Calls, userdata write FAIL, main.pak NOT FOUND.
- **Causa raíz ventana negra:** `glViewport(0,0,0,1280)` en pass escena (FBO offscreen) → `screenMatrix` NaN/Inf → composite con matriz corrupta → 0 píxeles. Fix actual en `gl_glViewport` solo cubre `framebuffer 0` (composite), **no FBO offscreen**.
- **SP desviado frame 1:** Null call en LR `0x2334271` **antes** de retorno → rompe stack frame → check SP detecta 162 palabras profundo.
- **4 Null Calls:** LR offsets `0x750bc4`, `0x855734`, `0x217791c`, `0x2334271` → todos `NoExecuteFault` por vtable a 0 (objetos no construidos). Falta `.probe` en `kVersions[13.5.2]` para diagnosticar `AndroidAppDriver` / `AsyncIOFileDriver`.
- **userdata write FAIL:** Directorio `userdata` no existe. `c_fopen` no crea padres. `android_game_app.cpp` crea `save_dir` pero no `userdata_dir`.
- **main.pak -1:** Índice RSB 9.425 archivos, `MAIN.PAK` no encontrado (o comprimido).

### Próximas 6 tareas (orden estricto)
1. `libc_stdio.cpp:c_fopen` → `create_directories(parent(hpath))` antes de `fopen`.
2. `libgles.cpp:gl_glViewport` → corregir `w==0||h==0` en **todos** FBOs, no solo framebuffer 0.
3. Añadir log diagnóstico `lr` + x/y/w/h en `gl_glViewport`; comparar con `sub_ABC650` (stride 124).
4. Mapear `.probe` para 13.5.2 en `symbols.cpp` (driver_vtable, publish_thunk, file_driver, gate offsets) desde ELF exacto.
5. Verificar `MAIN.PAK` en `RsbIndex::entries_`; log "asset miss" normalizado.
6. Build `M086`, test con `persist_saves=1`, capturar ventana/logs, actualizar TODOS los registros.

**No tocar:** audio, input, mods, tienda, online, 1.0.0. Primero: **ventana no negra + frame 1 OK + 0 null calls + userdata OK + main.pak found**.
---

## Recordatorio — M0.8.6/M0.8.7/M0.8.8 (2026-11-08)

- No_Backup se traduce ahora como userdata_dir completo; snapshot2.dat.tmp y global_save_data.hash se abren OK en perfiles aislados. El ciclo persistente completo sigue pendiente.
- ROW 13.5.2: HttpTransactionError(J)V = 0x021B0640, validado mediante R_ARM_RELATIVE y desensamblado. Encola fallo offline; no fabricar respuestas ni compras.
- El shader magenta plano de M087 compila, pero el framebuffer final queda 0/9 no negro. Sigue abierto el problema de rasterización/destino, no solo el muestreo de textura.
- M088 añade lecturas de framebuffer y estados GL sin alterarlos. Ejecutarlo solo cuando otra instancia pvz2native haya terminado.
- Se observó PID 44708 en Runtime/M086 con config.m086.ini, lanzado por timeout.exe; no se cerró al no confirmarse su propiedad.
- No resolver por intuición los cuatro Null Calls ni el SP de frame 1. Desensamblar offsets exactos.
- Estado global NO JUGABLE.
 
## Recordatorio M0.8.8/M0.8.9 — 2026-11-08

- A/B M088: shader magenta = 9/9 píxeles visibles; shader original = 0/9, mismos estados GL y backbuffer. El fallo está en el shader original o sus datos.
- fragment_probe: 1 textura cruda, 2 color varying, 3 texture*color sin premultiplicar, 4 UV gradient. flat_fragment sigue como magenta independiente.
- M089 EXE D8BBD8EBED7FC5D3BCAADAB5E200D40B0E37701CC1AA74BDB5B0FDEC5AA66AE5; z.dll 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE; tests 29/29; CLI 0/2.
- Ejecutar config.texture.ini tras salir M086 externo PID38860 (timeout 180s). No detenerlo ni solapar.
- Frame1 null LR0x2334271/SP 162 palabras/FBO1 sigue siendo bloqueo aparte. Estado NO JUGABLE.
 
- M0.8.9 probe1 texture: 6/9 muestras no negras; texture2D/UV dan color en parte de la escena.
- M0.8.9 probe2 vertex-colour: 9/9 blancos. colorVarying no está negro.
- Falta probe3 texture*color sin premultiply; no asumir que la causa ya es el alfa hasta medirlo.
- Probe3 quedó pendiente al aparecer M086 externa PID45980 a las 04:25:02. No detenerla ni ejecutar otro PvZ2 en paralelo.
 
- Probe3 texture*color sin premultiply da los mismos 6/9 colores que raw texture; el producto directo funciona.
- Probe2 colorVarying es blanco en 9/9.
- M0.8.10 probe5 (variable local sin alpha multiply) y probe6 (variable local con la operación original) están preparados para determinar si color.rgb *= color.a causa el negro.
- M0810 EXE SHA 20F5D5A98E165C395E688632B22E9C92E4E2BE1C79A116254C675C35C81B7A40; z.dll 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE; tests 29/29.
- Esperar a M086 externo PID22736. Estado NO JUGABLE.
 
- M0.8.10 probe5 (variable local sin alpha multiply) = 6/9, igual que raw texture y texture*colour directo. La variable local está descartada como causa.
- Probe6 con color.rgb *= color.a es el último A/B necesario. Está pendiente mientras M086 externo PID43776 permanezca activo.
 
- M0810 probe6 con alpha multiply: 6/9 píxeles visibles, pero muy oscuros (máximo sum RGB 144); no es el negro absoluto del original M088.
- No declarar alpha multiply como causa única ni parchear aún. Ejecutar control original con M0810/config.original.ini cuando M086 externo PID46180 termine.
 
- Control original M0810 = modo6; ambos dan 6/9 píxeles muy oscuros, máximo sum RGB 144. El shader actual no es 0/9 negro absoluto, aunque resulta casi negro. M088 0/9 no reproducido.
- Siguiente: medir color.a como gris y comparar multiply vectorial explícito frente a color.rgb *= color.a; no parchear aún.
- Frame1 Null Call/SP 162/FBO1 continúa.
 
- M0.8.11 añade probe7 alpha-as-grey y probe8 explicit-rgb-times-vec3-alpha. Fuente modificada, build/test pendiente.
- No parchear shader normal hasta medir los dos resultados.

## Recordatorio M0.8.13 — 2026-11-08

- La paridad disco de Resources_GetAssetFileInfo está corregida y verificada en Runtime/M0813: global_save_data.hash 24 bytes, global_save_data 941 bytes; el OBB también se detecta como archivo.
- Runtime M0813 es aislado y usa persist_saves=0; no mezclar esos datos con el perfil del jugador.
- Build EXE SHA 580D31B33885AD5236A4A2D9B99E1DADF2B2137D27A13656981AA05AB24AA8C7; z.dll SHA 4D6914F00FDD8DDD3220A3795406E9E5A03C5ADAF1789AC650BAA8A2C5A5C9CE.
- Los cuatro NULL CALL siguen. El primer site está ligado por evidencia a una ruta que carga un banco Wwise BKHD/AkSilence, pero el objeto exacto no está identificado.
- screenMatrix no finita; composite muy oscuro. MAIN.PAK no existe como entrada exacta en el RSB indexado.
- No hacer el juego parecer funcional con callbacks falsos ni vtables fabricadas. Estado NO JUGABLE.


## Recordatorio vigente — actualización M0815/M0816 — 2026-11-08

- El fingerprint 13.5.2 YA existe en `pvz2native/src/game/symbols.cpp`; M0816 lo identifica como `13.5.2-row-arm32 (verified)`. No volver a añadirlo ni afirmar que falta.
- M0816 ejecuta GameAppInitialize y lifecycle/superficie. El bloqueo principal actual ocurre en el primer Native_onDrawFrame.
- No se ha identificado aún el objeto en el slot runtime `0x02b9a794`; base `0x02b9a778`, offset +0x1C. RTTI AndroidAsyncIOFileDriver es solo un candidato.
- M0815 watchpoint observó el constructor 1178 escribiendo +0x58/+0x5C = -1; no observó escritura +0x1C. Verificar cobertura del watchpoint antes de afirmar que nunca se escribe.
- M0816 censo: 85 métodos Java en informe inicial; Resources_GetUserDataFolder está llamado y hookeado. Varias llamadas Glue/CSDK/Nimble no implementadas son pistas, no causas confirmadas.
- Cuatro null sites: 0x2334271, 0x750bc4, 0x855734, 0x217791c. Analizarlos separadamente.
- M0816 alcanzó ~47.507 llamadas del bucle de frames del host; el primer frame no retornó. No equivale a menú/juego.
- MAIN.PAK no está como entrada exacta tras extracción PopStudio 6.1; no inventar una entrada ni culpar al OBB sin comprobar el formato.
- El worker tid=2 se crea desde constructor 1161 y solicita detached. La corrección de detachstate está aplicada; cierre normal de sesión aún requiere prueba. No nombrarlo como audio sin evidencia.
- No fabricar vtables, callbacks, objetos, éxito de JNI, respuestas HTTP 200 ni compras.
- No tocar ni redistribuir assets propietarios. No hacer operaciones destructivas con Git, discos, Defender o políticas de Windows.
- Build: Windows x64 Release en C: NTFS; D: exFAT no es build tree. Verificar espacio libre. Runtime y z.dll se sincronizan por SHA-256.
- El árbol Git tiene numerosos cambios previos y no está limpio; revisar `git status --short`. No reset/clean/checkout destructivo ni pisar backups.
- Estado global NO JUGABLE hasta menú real y una partida completada con controles/audio/persistencia probados.

---

## Recordatorio vigente — 2026-12-25 (motor M0.9.7)

Esta sección sustituye a los resúmenes antiguos de este archivo en cuanto al estado del motor y los mods. El estado completo, el plan y la receta de compilación están en `CONTINUIDAD_ACTUAL_2026-12-25.md` (leerlo primero).

- El juego ya arranca y se juega (13.5.2 y 8.8.1). Lo de «NO JUGABLE», «falta el fingerprint 13.5.2» y «la sonda no pasa de los constructores» es historial de noviembre de 2026 y está superado.
- El USUARIO juega y prueba; el agente compila y NO abre el juego. Se entrega en `D:/PVZ2PC/PROBAR_GRIETA` + perfil PRUEBAS del launcher. Fotos en `D:/PVZ2PC/FOTOS_PRUEBAS`; log en `D:/PVZ2PC/PROBAR_GRIETA/registros/ultima_partida.log`.
- Hasta que el usuario lo pruebe, se registra como «CONSTRUIDO, espera la prueba del usuario», nunca como que funciona.
- Último entregado: motor M0.9.7 (exe `1e15d48d1166146c6f3defa014edd30a4513e8d997b3711cdba808d125ace9b2`), datos de 295 archivos y 75 dibujos, copia en `JUGAR` con versión M0.9.7. Launcher 0.3.15-alfa. Sin commit, sin push, sin release, sin publicar.
- Ahora espera la prueba del usuario: (1) mundo infinito con rondas «Los orígenes - Ronda N» (piscina, un carril de agua, música PvZ1, zombis clásicos); (2) seta marina con nutriente empujando zombis del agua (registro `first_food tide=100 moved=N`); (3) mundo infinito hecho solo con PvZ 2 sin nada de Los orígenes.
- Después: 5 plantas del 1 como primeros premios (imitadora parte de `imitater`; hoja paraguas, planterna, imán de oro y grano de café = MOTOR); nutrientes MOTOR (carnívora cabezas, tripitidora el gordo, pinchohierba conos/cubos, cactus resto, trébolador, bipetidora bolas, frustrella meteorito, ajo, pinchorroca devolver golpes); ideas aprobadas A3 trofeos, A4 tienda jugando, A6 «Yo, zombi», A7 minijuegos, A8 logros; perfiles internos, iconos/diálogo Keysplosion y saltar tutorial.
- Los MOTOR necesitan ingeniería inversa del binario 13.5.2 (`libPVZ2.so`, VA == offset, capstone 5.0.7) y no se pueden probar sin el usuario.
- Si el usuario dice «sigue»: pinchorroca «devolver golpes» o ajo; alternativa Imitadora (base `imitater`).
- Reglas de siempre: no tocar datos del usuario con el juego o el launcher abiertos; hacer copia antes de cambiar scripts existentes; no descargar assets; no tocar compras, pagos ni EA; no commit/push/release sin permiso.
