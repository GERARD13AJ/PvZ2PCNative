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
