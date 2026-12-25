## 2026-12-25 — Motor M0.9.7 entregado (espera la prueba del usuario)

- **Motor M0.9.7**: exe `1e15d48d1166146c6f3defa014edd30a4513e8d997b3711cdba808d125ace9b2`; datos de 295 archivos y 75 dibujos (0 cambios frente a M0.9.5); entregado en `D:/PVZ2PC/PROBAR_GRIETA` y copiado a `D:/PVZ2PC/PVZ2PCNative/JUGAR` (copia del motor M0.9.6 guardada; también hay M0.9.1, M0.9.2, M0.9.4 y M0.9.5). `VERSION.txt` y `LEEME.txt`: M0.9.7. Launcher 0.3.15-alfa. Sin commit, sin release, sin publicar. Backups de datos reales en `D:/PVZ2PC/DESARROLLO/Backups/mod_hotpackage_real_pre_m0904_20261225` y `...pre_m0905_20261225`.
- **Comprobado sin abrir el juego**: `--controls-selftest` 24/0; `--worldkeys-selftest` 21/0; `pytest tools/tests` 105 passed y 14 subtests; pruebas del launcher ALL PASS; `--infinite` sola: 11 lugares y 0 orígenes.
- **Qué incluye**: M0.9.3 almanaque de Los orígenes y arreglo de la hipnoseta; M0.9.4 lugar `origenes` en el mundo infinito solo en los datos que crean Los orígenes; M0.9.5 marea de la seta marina y rondas de `origenes` con las reglas de la zona infinita (`modern_dangerroom2`: un carril de agua, música PvZ1, plantas de Los orígenes); M0.9.6 arreglo de música (`LoadDefaultMusic=False` solo si `music()` tuvo éxito) y `kWaterGap` 20 → 24; M0.9.7 arreglo de 2 pruebas rotas de la interfaz F8 y comentario de WORLD KEYS.
- **Espera la prueba del usuario**: rondas «Los orígenes - Ronda N» (piscina, un carril de agua, música PvZ1, zombis clásicos); seta marina con nutriente que empuja zombis del agua (registro `first_food tide=100 moved=N`); y que el mundo infinito hecho solo con PvZ 2 no muestre nada de Los orígenes.
- **Estado completo y pendientes**: `REGISTROS DE PROJECTO/CONTINUIDAD_ACTUAL_2026-12-25.md`. El agente no abre el juego: CONSTRUIDO, espera la prueba del usuario.

## 2026-12-19 — Hotfix 0.3.5: intercambio local sin desbordamiento

- **Bug del intercambio**: el juego guarda `c`/`g` como int32 con signo; el intercambio aceptaba tasas enormes y al superar 2.147.483.647 el saldo se volvía negativo (gemas mostradas como 0). `SaveExchange` ahora lee RTON `0x20`, rechaza saldos negativos y resultados > int32 max; `Models.Normalize()` limita las tasas a ese máximo.
- **Perfil real «Jugador 1» reparado**: `c=1.345.477.139`, `g=-1.539.387.569 → 99.999.999` con `tools/repair_pp_balances.py` y copia `pp.dat.bak-repair-20261219-005005` (juego cerrado).
- **Paquete 0.3.5 corregido**: `App_0.3.5` DLL `471c258d…`; zip `ec3b2116…`; instalador `4078234c…`; instalación desatendida OK. `Launcher\App` local ya es la 0.3.5 corregida (DLL `471c258d…`, copia anterior `App.pre-0.3.5`).

## 2026-12-18 (noche) — M0.8.64 / 0.3.5 Alfa: mods con imagen y Mod Menu como mod integrado

- **Mods**: la pestaña Mods muestra tarjetas con imagen (`image` en `mod.json` o autodetección `icon.png`/`image.png`/`cover.png`/`preview.png`; PNG/JPG/BMP/GIF ≤4 MiB, ruta relativa segura). El Mod Menu es un mod integrado (`mods/mod-menu`, `builtin: "mod_menu"`, `files: []`, icono propio) que se activa por perfil con la casilla «Activar» de su tarjeta; el Launcher lo extrae a `Mods\mod-menu` si falta y escribe `[mods] mod_menu = 1/0` (alias legacy `sandbox_toolkit`).
- **Dentro del juego (F8)**: el panel se llama «PVZ2 MOD MENU». En RECURSOS muestra los saldos reales de `pp.dat` y permite pedir monedas y/o gemas en cantidad enorme (99.999.999, gastable, no infinita); la petición se aplica al siguiente inicio antes de que el juego lea `pp.dat`, con copia `pp.dat.bak-modmenu-*`, reemplazo atómico y verificación. En GAMEPLAY y en RECURSOS los cheats sin hook verificado (soles infinitos, plantas instantáneas, coste cero, saltar nivel, un golpe) aparecen como PENDIENTE sin simular éxito.
- **Probado**: motor M0.8.64 (`6ef0a3a0…`) compila; Launcher 0.3.5 compila; Launcher tests ALL PASS; pytest 76 passed; arnés de recursos 16 PASS; copia 8.8.1 aplicó 230.272/219.992 → 99.999.999/99.999.999 con copia y log `SAVE write_pp source="mod_menu"`; capturas del panel RECURSOS/GAMEPLAY y del Launcher con la tarjeta Mod Menu y su icono.
- **Publicado** en `D:\PVZ2PC\PUBLICAR`: `PvZ2PCNative_0.3.5-alfa.zip` (62.197.857 B, SHA-256 `1f163b10…302ab`) e `Instalar_PvZ2PCNative_0.3.5-alfa.exe` (127.076.996 B, SHA-256 `c5248a76…b695e`); Launcher 0.3.5 (`1602ae69…`), motor M0.8.64. Instalación desatendida 0.3.5 OK. Motor instalado en `JUGAR` y `JUGAR_8.8.1` (backups `.pre-m0864.bak`).
- **Pendiente**: `Launcher\App` no se sustituyó porque el Launcher PID 41788 seguía abierto; la 0.3.5 está en `Launcher\App_0.3.5` y `Launcher\Actualizar_Launcher_0.3.5.cmd` la cambia al cerrar el Launcher. Cheats de gameplay pendientes de hooks verificados; no probado 13.5.2 con M0.8.64 ni otro PC. Detalle: `IMPLEMENTATION_LOG.md` M0.8.64 y `TEST_REPORT.md` T-M0.8.64.

## 2026-12-18 — M0.8.63 / 0.3.4 Alfa: plantas premium de la tienda comprables con 100 gemas (flujo original)

- **Tienda 8.8.1 arreglada sin tocar facturación ni EA**: la pestaña Plantas decide el precio por el sufijo del SKU (`.g100` = 100 gemas, `.t5` = dinero real); el catálogo local ahora pone `SoftCurrency=gems`, `SoftCost=100`, `MaxPurchase=0` y reescribe el sufijo a `.g100` para las plantas `*.nonconsume*` (incluye Cactus y Hongo). Probado en copias desechables: cartas premium con «100» gemas, diálogo original «Confirmación de compra», descuento 219.992→219.892, diálogo original «Gracias por comprar Lanzaguisantes de fuego», `pp.dat` 0xD65→0xD67 y tras reiniciar la planta sigue desbloqueada y las gemas descontadas. Con el binario limpio final se compró Jalapeño igual. 13.5.2 arranca y renderiza sin cierres con el mismo binario.
- **Publicado** en `D:\PVZ2PC\PUBLICAR`: `PvZ2PCNative_0.3.4-alfa.zip` (62.472.954 B, SHA-256 `2a051fed…183d`) e `Instalar_PvZ2PCNative_0.3.4-alfa.exe` (127.351.940 B, SHA-256 `36890221…8092`); Launcher 0.3.4, motor M0.8.63 (`3b48b8b0…ba11`). Instalación desatendida/reinstalación y captura «v0.3.4 Alfa» OK. Motor instalado en `JUGAR` y `JUGAR_8.8.1` (backups `.pre-m0863.bak`); `Launcher\App` sustituido (anterior `App.pre-0.3.4`). Detalle: `IMPLEMENTATION_LOG.md` M0.8.63 y `TEST_REPORT.md` T-M0.8.63.

## 2026-12-18 (noche) — M0.8.62 / 0.3.3 Alfa: edad recordada por cuenta y log v3 con verificación

- **Edad**: perfil real (copia) → menú directo sin preguntar, `VERIFY age_persist … REMEMBERED`, sin `setValue("birthdate")`; copia sin `nimble_persistence.json` (cuenta nueva) → «Dinos tu edad.» → 17 → guarda `birthdate=1261090800` (`VERIFY age_saved`) → segundo arranque menú directo (`REMEMBERED`). La persistencia es por `userdata`; la causa anterior era el motor M0.8.51.
- **Log v3** (formato 3): sello SHA-256 en el pie y en cada parte rotada; `VERIFY startup/saves/save_file/age_persist/age_saved` en todos los modos; `SAVE write_nimble … age_birthdate=0/1`; `tools/log_verify.py` (PASS en logs reales y rotados; FAIL en manipulado/truncado); `log_inspect.py` muestra `verify` y `sha256`; diario del Launcher admite `VERIFY`.
- **Publicado** `D:\PVZ2PC\PUBLICAR`: `PvZ2PCNative_0.3.3-alfa.zip` (62.460.312 B, SHA-256 `4D9B8160…696DA3`) e `Instalar_PvZ2PCNative_0.3.3-alfa.exe` (127.339.140 B, SHA-256 `4694FA3D…E1FE50`); Launcher 0.3.3, motor M0.8.62 (`64cf2ae1…41236C`). Instalación desatendida y reinstalación probadas en `DESARROLLO\pruebas\INSTALADOR_0.3.3`; captura «v0.3.3 Alfa». Motor instalado en `JUGAR` y `JUGAR_8.8.1` (backups `.pre-m0862.bak`). `Launcher\App` local no se sustituyó (PID 33500 abierto). Detalle: `IMPLEMENTATION_LOG.md` M0.8.62 y `TEST_REPORT.md` T-M0.8.62.

## 2026-12-17 (noche, continuación) — M0.8.55: `log.log` como herramienta de investigación (modos, filtros, rotación, herramientas)

- **Motor**: M0.8.55 instalado en `JUGAR` y `JUGAR_8.8.1` (sha256 `313d646cb…`, backups `.pre-m0855.bak`, `VERSION.txt` al día). `log.log` conserva el formato M0.8.54 y añade `seq`, `cid`, comentarios `# session/# identity/# details`, pie `# end` con coste/errores, rotación por tamaño a `log.prev.log`, modos `normal/detailed/deep/specialized`, filtros `[log] event_log_categories/event_log_exclude`, `event_log_max_mb`, y nuevas categorías `SAVE/RESOURCE/STORE`.
- **Herramientas**: `tools/log_inspect.py` (resumen/filtros/JSON/CSV), `tools/log_compare.py` (comparación entre versiones por nombres lógicos: NATIVE sin `[frame]`, Java, recursos, guardados, tienda, World Keys), `tools/worldkeys_save_diff.py` (diff de copias de `userdata` con RTON decodificado); tests `tools/tests/test_log_tools.py` (5; total 40 passed).
- **Pruebas**: 13.5.2 57,9 s / 7776 eventos / 1 rotación / 0 errores / coste 0,0837 % / 60 FPS / cierre `reason=exit`; 8.8.1 38,9 s / 9272 eventos / 1 rotación / coste 0,1117 % / 60 FPS; modos normal/specialized/deep verificados (deep = 554 `NATIVE args` + aviso); fallo inducido con pie `reason=crash` y minidump. Informe de arranque 13.5.2 vs 8.8.1 en `REGISTROS DE PROJECTO/COMPARATIVA_LOGS_ARRANQUE_13.5.2_VS_8.8.1_M0.8.55.md`.
- **World Keys 8.8.1**: copia desechable del perfil real de 10 llaves arrancó con el log nuevo; el diff antes/después solo muestra `nimble_persistence.json` nuevo y `pp.dat` solo se abre en lectura. El contador exacto sigue **PENDIENTE**; no hay trazado de ejecución nativa interna de 8.8.1. La integración visual en el mapa de 13.5.2 (contador, botón de gastar, diálogo) sigue pendiente. MUMMY/PLANTS/ZOMBIES/ANIM son categorías definidas sin instrumentación aún.
- Detalle en `IMPLEMENTATION_LOG.md` M0.8.55 y `TEST_REPORT.md` T-M0.8.55.

## 2026-12-17 (noche) — M0.8.54: `log.log` en tiempo real (ns) y World Keys originales de 8.8.1 en el Launcher

- **`log.log` junto al `pvz2native.exe`** (interruptor `[log] event_log = 1`, por defecto encendido; `0` lo apaga). Cada línea lleva hora UTC con nanosegundos, segundos desde la apertura, frame, hilo, categoría y evento: `SESSION`, `WINDOW`, `INPUT` (SDL en crudo + cada toque/tecla/atrás entregado al juego), `NATIVE` (cada función nativa que llama el host: offset, resultado, ms, imports, jni, ticks), `JAVA` (cada método Java, enganchado o no), `GUEST` (mensajes del juego), `IMPORT` (solo con `[log] trace = 1`), `WORLDKEYS`, `HTTP`, `SNAPSHOT`, `MOD`, `CRASH`. Se vuelca cada 200 ms/256 líneas y en fallo/salida; al abrir rota el anterior a `log.prev.log`. Sirve para que cualquier IA sepa qué pasó en el juego sin capturas.
- **Probado**: copia 13.5.2 `DESARROLLO\pruebas\LOG_20261217` → 55 s, frame 1405, 60,1 FPS, `log.log` de 1,08 MB con `SESSION/WORLDKEYS/WINDOW/INPUT/JAVA/GUEST/NATIVE/HTTP`. Copia 8.8.1 `LOG_881_20261217` → 32 s, frame 584, `log.log` de 0,79 MB (`version=8.8.1-row-arm32`, `NATIVE` onDrawFrame/PumpMessageQueue, `JAVA`, `GUEST`, `HTTP`).
- **World Keys de 8.8.1**: el sistema es original del motor (`CollectableWorldKey` con features 26 `feature_worldkeys` y 79 `feature_grant_worldkeys`; `WorldMap_WorldKeyBank`/`UIWorldMapWorldKeyBank` para el llavero del mapa; `UseKeyButton` para gastar; stats `NumWorldKeys`/`ReceivedWorldKey`; `GrantWorldKeysSubsystem`/`WorldKeyGiftDialog`). La pestaña World Keys del Launcher ahora, si la versión elegida es 8.8.1, oculta la reconstrucción de 13.5.2 y muestra un panel con ese sistema original. Sigue **PENDIENTE** el campo exacto donde `pp.dat` guarda el contador.
- Instalado en `JUGAR` y `JUGAR_8.8.1` (M0.8.54, copias `.pre-m0854.bak`). Launcher nuevo en `PRUEBAS_USUARIO_PVZ2PC\Launcher_0.2.5` (la carpeta `Launcher\App` no se sustituyó porque el Launcher estaba abierto).

## 2026-12-16 (noche) — World Keys: el disparador es el Gargantuar de Egipto = Día 6 en 13.5.2

- El usuario recordaba el Día 6 y tenía razón para ESTA versión: en 13.5.2 el nivel del Gargantuar se muestra como Día 6
  (`egypt6`, nodo "miniboss", narración `EGYPT_INTRO_GARGANTUAR`); en la 5.3.1 era el Día 8 (wiki). `egypt8` hoy es un nivel normal.
  Motor M0.8.47d (JUGAR) dispara la Keysplosion al completar el evento 6 de Egipto. Pruebas: autocomprobación 33/33, pytest 19/19.
- Para usarlo: launcher → Ajustes → motor «JUGAR · M0.8.47d» (se registra solo al abrir el launcher) → JUGAR una vez → World Keys.

## 2026-12-16 (tarde) — M0.8.47: World Keys clásicas FUNCIONANDO dentro del juego

- **Keysplosion 5.3.1**: al completar Antiguo Egipto - Día 8 recibes **10 llaves** de golpe; cada una abre el mundo que elijas
  en la pestaña **World Keys** del launcher. Usa el sistema de mundos del PROPIO juego (las mismas "funciones" que da el
  juego al conseguir una llave), sin parchear su código.
- Probado con una copia de la partida real (Egipto Día 10): 10 llaves; abiertos Jurásico y Tiempos modernos; el carrusel del
  juego los muestra sin candado y el Jurásico arranca su Día 1. El juego conserva los mundos al guardar.
- (Corregido, E-R10: el acceso directo NO estaba roto; lo cambié por un error de diagnóstico y Windows lo redirigió a mi launcher en D:, que funciona.) El launcher registra solo el motor de JUGAR
  (M0.8.47) y lo elige. Para usar World Keys con tu progreso: launcher → "Importar partida" (trae `PARTIDA_GUARDADA`) → JUGAR una
  vez (se entregan las llaves) → pestaña World Keys → abrir mundos → JUGAR.
- Siguiente: Mod Menu dentro de Mods (petición del usuario).

## 2026-12-16 — Carpetas de D:\PVZ2PC ordenadas (petición del usuario)

- La raíz de `D:\PVZ2PC` queda con 6 elementos: `JUGAR`, `PARTIDA_GUARDADA`, `PVZ2PCNative`, `pvz 2 = pc`, `DESARROLLO` y
  `LEEME_MAPA_CARPETAS.txt` (reescrito en lenguaje claro).
- **RUTAS NUEVAS** (para cualquier agente): `analisis`, `logs_compilacion`, `pruebas`, `_verificacion`, `Backups`, `Builds`,
  `RECUPERACION_M0846_TEST` y `TERMINAR_MOVER_PROYECTO_A_D.bat(.v1.bak)` están ahora en `D:\PVZ2PC\DESARROLLO\`.
  Movimientos dentro del mismo volumen (renombrados), contenido contado tras mover. Nada de `pvz 2 = pc` se movió.
- CORREGIDO (E-R10): desde mi shell `%LOCALAPPDATA%\PVZ2PCNative` PARECE una junction a D:, pero el Windows real del usuario tiene ahí una carpeta normal con los datos del otro agente. El mapa del 13-12 tenía razón.
- Nueva guía `pvz 2 = pc\LEEME - QUE ES CADA CARPETA.txt`. Volumen D: sigue en "Full Repair Needed" (decisión del usuario).

## 2026-12-12 (madrugada) — M0.8.46: 60 FPS también en la pantalla pesada

- **Elegir plantas (la pantalla que daba 43-53 FPS): 60 FPS estables**, 14 ms por frame (antes 18,6-19,5 ms). Título: 1 ms por frame.
- Causa encontrada con un muestreador nuevo: en cada dibujo preguntábamos cosas al driver de NVIDIA (restos de cuando se
  cazaba la pantalla negra) y cada pregunta obligaba al juego a esperar al hilo del driver. Ahora llevamos nuestra propia
  copia de ese estado. Además, "fastmem": el código traducido lee la memoria del juego con una sola instrucción (-21 % de
  tiempo dentro del juego traducido).
- Prueba larga: **3 h 36 min de partida seguida, media 59,9 FPS, cero cierres**. Solo bajan los FPS en las cargas (entrar a
  un nivel congela hasta 6 s): es el siguiente objetivo.
- Revisión de código independiente (17 agentes): 5 fallos menores confirmados y corregidos. **Ya está en
  `D:\PVZ2PC\JUGAR`** (M0.8.46, build m0846g; la anterior en `JUGAR\anteriores`).
- **Launcher nuevo publicado en el acceso directo del escritorio** (antes abría uno del 8 de noviembre): pestaña Ajustes con
  interruptores (pantalla completa, maximizada, cursor propio, FPS, idioma, modo rápido, registro detallado), tema oscuro
  completo, instrucciones de mods, catálogo legible y la versión del motor leída de `JUGAR\VERSION.txt`.
- Herramienta nueva: con `PVZ2_SNAPSHOT_ON_REQUEST=1` el juego guarda una captura cuando aparece `snapshot.request`
  (sirve con el monitor apagado).

## 2026-12-12 — M0.8.45c: se juega por mundos (Tu casa → Egipto, mapa), cierre seguro, carpetas ordenadas

- **Para jugar: `D:\PVZ2PC\JUGAR\Jugar.bat`** (última versión + tu partida en `D:\PVZ2PC\PARTIDA_GUARDADA`).
  Mapa de carpetas: `D:\PVZ2PC\LEEME_MAPA_CARPETAS.txt`.
- Esc = menú de pausa/atrás (antes cerraba y fallaba). X = el juego guarda y sale limpio. Cursor propio grande.
- Rendimiento medido en partida: 46-50 FPS sostenidos (21 ms/frame) y tirones de 1,5-7,5 s en las cargas. Siguiente:
  perfil de imports por frame y bajar su coste (35 000 por frame).
- Sin red por diseño: tienda, eventos y lo que pida conexión dan "servicio no disponible".

## 2026-12-11 (noche) — M0.8.45b: se juega "Tu casa - Día 1" hasta la oleada final

- Causa de "no puedo coger nada más": al maximizar, el juego se reorganizaba en caliente y los toques dejaban de acertar.
  Arreglo de fondo, como en un móvil: el tamaño del juego se fija al arrancar y nunca cambia; la ventana nace maximizada.
- Con eso: gráficos HD, sin bordes, se planta, se recogen soles, oleada final. Prueba `M0845/maxi`.

## 2026-12-11 (tarde) — M0.8.45: arranca 47 s antes y se juega con el ratón

- **Nivel del tutorial a los ~91 s** del lanzamiento (antes ~138 s). Un solo constructor (OpenSSL de Nimble) perdía 17 s
  porque el emulador creaba un JIT nuevo en cada llamada anidada; ahora se reutiliza uno por nivel.
- **El usuario jugó con su propio ratón**: plantó tocando paquete y patio, arrastró y recogió soles (50) en ventana maximizada a 60 FPS.
- Por qué "no se cogía el paquete" en las pruebas: esas ventanas ignoraban el ratón a propósito (`PVZ2_IGNORE_HOST_INPUT`).
  Desde M0.8.45 el título lo avisa: `[PRUEBA: ratón desactivado]`.
- Pendiente: `onSurfaceCreated` (10 s, 6,2 M llamadas a imports), fallo esporádico de dynarmic, probar más allá del tutorial.


## 2026-12-11 — M0.8.44: ¡el tutorial se juega!

- Arranque limpio: logo de EA, título con barra de carga, pantalla de carga y nivel, todo completo como en el móvil.
- **Se planta el primer Lanzaguisantes** (arrastrando) y el tutorial avanza ("¡Bien hecho!" → "¡Toca el sol!").
- Arreglos clave: el host muestra el frame completo del juego (la textura de 1365x768) en vez del último quad mal escalado,
  y las texturas que el juego crea vacías ya no reciben basura de la memoria del emulador.
- Pendiente: sin bordes en cualquier tamaño de ventana, arranque más rápido (el OBB está en D:, un USB lento),
  fallo esporádico de dynarmic y probar el juego más allá del tutorial.

## 2026-12-10 (noche) — M0.8.44: el juego llega al primer nivel (tutorial)

- Desbloqueado sin trucos: los temporizadores y el consentimiento de Glu (respuestas como en un Android sin conexión) y una emulación mínima de colecciones Java.
- Se ve el patio del tutorial con el sol (100), el paquete del Lanzaguisantes y "¡Arrastra un Paquete de semillas al patio!".
- La ventana se puede maximizar: la imagen se escala y el juego no se descoloca.
- Pendiente: **coger el paquete todavía no funciona** (los toques llegan al juego pero no seleccionan nada). Sigue NO JUGABLE.
- Aviso: el formulario de edad/consentimiento de EA es una página web (sin WebView en este port). Hoy se responde "error", lo mismo que hace el Java cuando no puede mostrarla. Rellenarlo es una decisión del jugador y no se hace automáticamente.

## 2026-12-10 — M0.8.44

- Proyecto y datos ya viven en `D:\PVZ2PC` (enlaces desde C: verificados). Compila desde D: (~4 min).
- Sigue **NO JUGABLE**: título + barra de carga + consejo, luego túnel turquesa sin avanzar.
- Arreglado: escala GL, SDK_INT, AUDIO_SERVICE, ERROR_DOMAIN y aviso de red cada segundo. Ninguno desbloqueó la carga.
- Comprobado: los toques llegan al juego. Pendiente: ventana maximizada dibuja en una esquina.

## 2026-12-09 (noche) — M0.8.43: pantalla de título original

- Sin inyección del host, el juego arranca, inicializa audio (Wwise + OpenSL) y **muestra su pantalla de
  título original "Lawn Legends"** (`D:\PVZ2PC\pruebas\M0843_pantalla_titulo_frame150.png`).
- Después se queda en la pantalla de carga turquesa: **todavía NO JUGABLE**.
- 0 NULL CALL, 0 MISSING IMPORT y 0 abort en 150-240 s. EXE: `PRUEBAS_USUARIO_PVZ2PC/Runtime/M0843/pvz2native_g.exe`.
- Para probar: `PVZ2_HOST_FILE_DRIVER=0` y, para ver la imagen, `PVZ2_SNAPSHOT_FRAMES=150,300`.
- Siguiente: qué espera la pantalla de carga (ver `REVISION_GENERAL_2026-12-09.md` §8).

## 2026-12-09 (tarde) — M0.8.42

- Compilado y probado M0.8.41 + M0.8.42. Sigue **NO JUGABLE**.
- Sin inyección del host: el juego se cuelga en `onSurfaceCreated` (0 frames). Con inyección:
  los mismos 4 NULL CALL de M0.8.40. Nadie escribe en `+0x84`.
- Nueva pista principal: la estructura `0x02a9a778` (donde estaba el falso "file_driver") la
  inicializa `Sexy::WwiseInteractiveAudioDriver`, y el audio Wwise no arranca nunca.
- Datos trasladados a `D:\PVZ2PC` (verificado por SHA-256). Falta cambiar la carpeta del
  proyecto en C: por un enlace: ejecutar `D:\PVZ2PC\TERMINAR_MOVER_PROYECTO_A_D.bat` con Claude cerrado.
- Detalle: `REGISTROS DE PROJECTO/REVISION_GENERAL_2026-12-09.md` §7 y `FUNCIONES_DESEADAS.md`.

## 2026-12-09 — Revisión general

- Último resultado comprobado: **M0.8.40** (09-11-2026). Sigue **NO JUGABLE**: el segundo
  `Native_onDrawFrame` se para en un NULL CALL (`lr=0x022a3b5c`, `AndroidFileSearch+0x84 = 0`)
  y hay otros 3 NULL CALL después. Menú nunca visto.
- Cambios M0.8.41 escritos el 13-11 pero **sin compilar**.
- **Bloqueo inmediato:** C: tiene 19 MB libres. No compilar hasta liberar ≥ 10 GB.
- Fallos, causas probables y plan: `REGISTROS DE PROJECTO/REVISION_GENERAL_2026-12-09.md`.
- Las entradas de abajo son historial (M0.8.26 está desfasado).

## 2026-11-08 23:35 — M0.8.26

- Añadida huella de escritura única en `guest_probe.cpp` (`+0x20` de `0x2a9a778`), sin escribir
  estado del invitado.
- Compilado Release x64 (exit 0) y ejecutado 150 s: `0x023328bc` NO se ejecuta en ningún
  momento del arranque; el objeto global queda a cero salvo el campo que escribe el host.
- El driver global (`0x02b9a798`) sigue NULL; `createNativeApplicationLifecycleObserver` y
  `onSurfaceCreated` halvan ejecutando datos de `.data.rel.ro`.
- Los 7.245 frames son no-ops de 5 ticks con 0 imports.
- Sigue **NO JUGABLE**. Informe: `PRUEBAS_USUARIO_PVZ2PC/Informes/INFORME_M0826_TRAZA_EJECUCION_20261108.md`.

## Revisión 2026-12-19 — qué ha pasado desde el 18 por la tarde (en orden)

Hecho por otra sesión (commit `dd2670a1`, firmado "Freebuff") salvo M0.8.60. Detalle completo en `IMPLEMENTATION_LOG.md` y `TEST_REPORT.md`.

| Orden | Versión | Qué es | De qué está hecho |
|---|---|---|---|
| 1 | M0.8.60 | Enganches de juego ampliables sin recompilar (`trace_hooks.txt`, modo «único»), World Keys 8.8.1 en todos los modos (solo cambios), Mummy Memory 13.5.2 | `runtime/guest_trace.cpp` |
| 2 | M0.8.61 / 0.3.3 | Ajustes del Launcher visibles, tasas de cambio libres | `MainWindow.xaml(.cs)`, `Models.cs` |
| 3 | M0.8.62 / 0.3.3 | Edad recordada por cuenta; log v3 con sello SHA-256 (`VERIFY`) | `diagnostics/sha256.cpp`, `verify.cpp`, `nimble.cpp` |
| 4 | M0.8.63 / 0.3.4 | Plantas de la tienda comprables con 100 gemas por el flujo original | `runtime/store_catalog.cpp` |
| 5 | M0.8.64 / 0.3.5 | Pestaña Mods con imágenes; Mod Menu (F8) como mod integrado; monedas/gemas por `mod_menu_requests.ini` | `mods/mod_menu_resources.cpp`, `BuiltInMods.cs`, `ModManifestInventory.cs` |
| 6 | Hotfix 0.3.5 | Intercambio de saldos limitado a int32 (gemas negativas en «Jugador 1» reparadas a 99.999.999) | `SaveExchange.cs`, `tools/repair_pp_balances.py` |
| 7 | M0.8.65 | Catálogo de tienda v2 (152 productos), probado en copia | `store_catalog.cpp` |
| 8 | FASE 4 | Investigación de soles/cheats: BLOQUEADA en estático, sin direcciones inventadas | — |
| 9 | M0.8.66 | Escaneo/vigilancia de memoria en marcha (`scan.request`, `watch.request`) | `dynarmic_config.cpp`, `main.c` |
| 10 | M0.8.67 | Log: eventos repetidos seguidos se agrupan (`LOG repeat`) | `diagnostics/event_log.cpp` |
| 11 | Launcher 0.3.6 | Ventana de actualización nueva + autoactualización probada A→B | `UpdateDialog.xaml(.cs)`, `LauncherSelfUpdate.cs` |
| 12 | Paquete 0.3.6 | `PUBLICAR\PvZ2PCNative_0.3.6-alfa(.zip)` + `Instalar_PvZ2PCNative_0.3.6-alfa.exe`; README con créditos | commits `dd2670a1`, `f7489331` |

### Comprobación (2026-12-19, esta sesión)
- Árbol git limpio; todo lo anterior está en `main`.
- Motor: compila (cmake VS2022, Release) sin errores; arranque 8.8.1 de 60 s en `GAMELOG_881_20261218`: `world_keys=39 game=2`, 60,1 FPS, 0 excepciones.
- Launcher: tests `ALL PASS`. Python: `91 passed, 14 subtests` + `test_scan_auto_known_store.py` 1 passed (tarda 82 s; NO se cuelga, contra lo anotado en M0.8.66).
- Paquete 0.3.6: `paquete.json` 0.3.6/M0.8.66; exe `4c6dd1cb…` = build M0.8.67 (coincide con su VERSION.txt).

### Cosas desordenadas encontradas (no corregidas)
1. La identidad del motor dice `M0.8.66 (build m0866)` aunque el exe publicado ya incluye M0.8.67 (agrupación de repetidos). Subir a M0.8.67 en `main.c`, `paquete.json` y `VERSION.txt` en la próxima publicación.
2. En tu PC, `D:\PVZ2PC\JUGAR` y `JUGAR_8.8.1` siguen con M0.8.64 (`6ef0a3a0…`); no se instaló el motor 0.3.6.
3. El log se llena de líneas `LOG repeat` (≈1990 de 11080 en 60 s de arranque): funciona, pero se podría agrupar mejor.
4. Siguen PENDIENTES: trucos de juego del Mod Menu (soles infinitos, etc.), compra de planta convertida dentro del juego, descarga web de actualizaciones (sin URL configurada), funciones de sprites/niveles/pantallas para el log (búsqueda parada), ventana en pantallas 1366x768, FPS del portátil (24-57 FPS, `guest_avg` 6-34 ms: el cuello es la CPU traduciendo ARM).
