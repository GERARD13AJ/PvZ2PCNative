# Historial de versiones — PvZ2 PC Native

## 0.3.16-alfa (Motor M0.9.11) — 2026-12-27 *(Borrador / Draft, no publicado)*

### Aviso importante: M0.9.11 no está confirmado estable

- En una sesión de prueba, el motor M0.9.11 se quedó a **0 FPS** con errores de memoria (`[heap] EXHAUSTED`, `std::bad_alloc`, `std::length_error`) y bloqueo de `Native_onDrawFrame`. La causa raíz no está demostrada ni reparada. No se debe considerar M0.9.11 estable.
- Los cambios de datos del 27-12 (sonidos y fichas de nutrientes) **no cambian el motor** ni corrigen esa congelación.

### Datos de Los orígenes (27-12-2026)

- **Sonidos originales del primer juego:** 49 asociaciones nuevas en `music/songs.txt` (131 eventos en total) para Seta Congelada, Hielaguisantes, Cactus, Puff-shroom, Espadaña, Pinchorroca, Fumoseta, Magnetoseta, Hipnoseta, Ajo, Margarita, Plantorcha, sol al salir, explosión inversa, nutrientes y otros eventos. Se reproducen en el PC del jugador desde su `main.pak`; el paquete no incluye WAV ni recursos del juego.
- **Fichas de nutrientes en el almanaque:** textos propios en los 6 idiomas para 10 plantas: Girasol (300 de sol), Birasol (350), Seta Solar (450), Tripitidora, Coltapulta, Melonpulta, Melonpulta Congelada, Seta Miedica, Bipetidora y Cactus.
- El constructor `herramientas/ConstructorMundo.exe` se regeneró con estos datos. Los sonidos y las fichas aún no se han probado dentro del juego: esperan la prueba del usuario.

### Nuevo

- **Tutorial del launcher (Launcher 0.3.16):** guía paso a paso con capturas reales de la ventana para quien empieza sin saber nada. Explica qué es el launcher, todas las pestañas y los botones principales. Se abre sola la primera vez, tiene botón «Saltar» y se puede ver otra vez en **Ajustes → Ayuda y guía**. También hay un botón «TUTORIAL» en Inicio y una categoría nueva **Ayuda y guía** con primeros pasos y teclas útiles; está pensada para crecer con más ayuda en el futuro.
- **Mod Menu (F8):** nuevos botones «Quitar todas las plantas» y «Limpiar todo el mapa».
- **Diagnóstico de «Matar a todos los zombis»:** ahora registra found, bosses, mowed, dead y killed.
- **Seta solar:** su nutriente da ahora 450 soles (antes 150).
- **Nutriente del Cactus:** disparos y globos 5× más rápidos, pinchos cercanos a 0,2 s y ×2, daño y velocidad ×1,5.
- **Música del mundo infinito:** la música por defecto solo se desactiva si la nueva música se carga bien.
- **Selector de plantas arreglado en el mundo infinito.**
- **kWaterGap** aumentado de 20 a 24 puntos.
- **Ficha del Zombot clásico** en 6 idiomas.
- **Aviso de Hz/VSync** y `--video-selftest`.
- **Rendimiento en PC modestos y sin GPU:** menos consultas y llamadas OpenGL por fotograma (caché del tamaño y estado de la textura de pantalla, sin repetir `glUseProgram`/`glBindTexture` con el mismo estado y sin limpiar el fondo que se va a sobrescribir).
- **Resolución interna ajustada a la ventana:** la textura de render fuera de pantalla se recorta al tamaño real de la ventana (1920×1009 en vez de 2922×1536) sin cambiar el tamaño que ve el juego ni las texturas de móvil; `[video] cap_render_target = 0` lo desactiva.
- **Caché JIT del hilo principal a 512 MB** por defecto (`[cpu] jit_cache_mb`, 32–1024; `PVZ2_JIT_CACHE_MB` tiene prioridad).
- **Registro más ligero:** `[log] event_log_mode` pasa a `normal` por defecto; los reintentos a la misma dirección de red se anotan una sola vez.
- **Diagnóstico `[stall]` y `[hitch]`:** avisos cuando el hilo principal se bloquea 250 ms o más o un fotograma pasa de 250 ms.
- **Launcher 0.3.16: botón «Compilar motor»** en Ajustes → Avanzado: compila el código en Windows x64 con Visual Studio, guarda una copia previa en `COPIAS_SEGURIDAD\CompilacionMotor`, registra el motor compilado y lo deja listo para JUGAR.

### Corregido

- **Mummy Memory (Días 7, 16 y 23):** el Día 7 ya no lleva tutorial: el tutorial del juego repartía cartas sueltas y el juego las contaba dos veces (registro del usuario del 24-12: 51 cartas repartidas y dos cartas distintas sin pareja al final). Ahora los niveles tienen 46, 74 y 108 cartas (número par), el motor cuenta sus propias cartas y empareja las sueltas en la última oleada con el contador de cartas de esa oleada del propio juego (`+0xa4`), sin leer los contadores del juego; se quitó el parche `mummy_memory_tutorial` que forzaba el tutorial en los tres días.
- **dynarmic:** el monitor exclusivo ya no se indexa fuera de rango tras crear muchos hilos (corrupción de memoria y cierres esporádicos).
- **Ventanas maximizadas de 1366×768:** el escalado ya no lee fuera de la pantalla (área cliente de 697 px de alto con juego de 720).
- **Hipnoseta con nutriente:** el zombi gigante ataca a los zombis enemigos de su fila, a 1500 de daño por segundo (antes el golpe se aplicaba al propio gigante aliado), y registra el objetivo.

### Lo que aún no está comprobado

- El tutorial del launcher está compilado y sus pantallas se han revisado con capturas; falta comprobar en una sesión real que se abre solo la primera vez, que «Saltar» lo cierre y que se repita desde Ajustes → Ayuda y guía.
- Los nuevos botones del Mod Menu no se han probado dentro del juego por el agente; se entregan para prueba del usuario.
- Los parches de rendimiento y el arreglo de la hipnoseta con nutriente están compilados y con pruebas automáticas, pero no se han probado jugando.
- Falta probar el botón «Compilar motor» desde el launcher en Windows.
- El arreglo de Mummy Memory (Días 7, 16 y 23) está compilado y con pruebas automáticas, pero no se ha probado jugando: falta la prueba del usuario.
- Los sonidos originales de Los orígenes y las fichas de nutrientes del 27-12 están generados y validados por datos, pero no se han probado dentro del juego.
- El motor M0.9.11 no está confirmado estable: la congelación a 0 FPS con errores de memoria y bloqueo de `Native_onDrawFrame` sigue pendiente de causa y reparación.
- Los orígenes y el mundo infinito siguen siendo experimentales.

No incluye archivos del juego: el launcher descarga el juego oficial gratuito y comprueba su SHA-256.

## 0.3.15-alfa (Motor M0.9.1) — 2026-12-25 *(Pre-release)*

### Cómo actualizar

- Cierra el launcher y el juego. Descarga el instalador de esta página, ejecútalo con doble clic y elige la misma carpeta. Tus partidas y perfiles se conservan.
- El botón **Actualizar** de la 0.3.14 ya funciona; si falla, usa el instalador.

### Nuevo

- **Los orígenes (nuevo mundo, experimental, solo 13.5.2):** 32 días y una zona infinita, con las plantas, los zombis, el jefe Zomboss, la música, la niebla y el tejado del primer Plants vs. Zombies. Se crea en tu PC desde **Ajustes → Extras de PC Native → Los orígenes** con tu Plants vs. Zombies de PC (GOTY) o su demo gratuita de Steam; no se descarga ni se reparte nada del primer juego.
- **El mundo infinito (experimental, solo 13.5.2):** se abre con las llaves de los once mundos y crece con cada llave nueva, con mundos mezclados, rondas y premios.
- **Ajustes → Extras de PC Native:** un solo sitio para encender o apagar World Keys, menú de trucos F8, botones de monedas y gemas, Los orígenes y Mummy Memory, con un interruptor general.
- **Varias ventanas a la vez:** la 13.5.2 y la 8.8.1 juntas, o la misma versión con dos perfiles.
- **Instalador más seguro:** si un archivo está ocupado, espera hasta 20 segundos en vez de dejar la actualización a medias.
- **Actualizar con un archivo elegido a mano:** aviso con el nombre, la versión y los riesgos si no es de una versión publicada.
- **Mummy Memory (experimental):** las últimas cartas se reparten contando las que faltan para que siempre tengan pareja.
- Lo demás de la 0.3.14 y la 0.3.13.

### Corregido

- **Maceta:** su nutriente ya crea macetas del primer juego en las casillas de al lado; antes creaba nenúfares.
- **Mazorca Cañón:** al disparar suena el lanzamiento de la mazorca del primer juego (antes sonaba el plátano) y cada mazorca hace 1800 de daño en tres por tres (antes 1200). Con nutriente, 1950 de daño y más área.
- **Botón de actualizar:** las versiones siguientes ya se instalan con el botón (desde la 0.3.14).

### Lo que aún no está comprobado

- **Los orígenes** y **el mundo infinito** son experimentales.
- Fallos conocidos de Los orígenes: el zombi gigante que invoca la hipnoseta con nutriente no hace daño, falta el bailón que lo acompaña y los zombis del mundo nuevo aún no salen en el almanaque.
- Mummy Memory: el Día 7 está ganado; los Días 16 y 23 no se han jugado hasta el final.
- Mando: está hecho, pero falta probarlo con uno de verdad.
- En portátiles modestos el juego puede ir lento. Prueba el perfil **Bajo** o **Muy bajo** en Ajustes.

No incluye archivos del juego: el launcher descarga el juego oficial gratuito y comprueba su SHA-256.

## 0.3.14-alfa (Motor M0.8.88) — 2026-12-24 *(Pre-release)*

- Arreglado el botón de actualizar: descargaba la versión nueva y luego la rechazaba. Afectaba a las versiones 0.3.8 a 0.3.13.
- Para llegar a esta versión: cierra el launcher, ejecuta el instalador y elige la misma carpeta. El botón de la 0.3.7 a veces deja la actualización a medias; el instalador lo arregla.
- Capturas nuevas en la página.

## 0.3.13-alfa (Motor M0.8.88) — 2026-12-24 *(Pre-release)*

### Cómo actualizar

- **Desde 0.3.7:** abre el launcher, pulsa **Actualizar** → **Buscar en GitHub** → **Descargar e instalar**. Tus partidas se conservan.
- **Desde 0.3.8, 0.3.9 o 0.3.10:** el botón de esas versiones descarga el archivo y luego lo rechaza por un fallo suyo. Descarga el instalador de esta página, ejecútalo con doble clic y elige la misma carpeta. Tus partidas se conservan.
- **En la 0.3.7 no uses «Seleccionar un archivo»:** esa versión tiene un fallo y rechaza el instalador bueno. Si no tienes el botón de GitHub, ejecuta el instalador con doble clic y elige la misma carpeta.

### Nuevo

- **Enviar registro:** botón en el inicio que deja en el Escritorio un solo archivo con tus últimas partidas anotadas, para informar de fallos. No lleva el juego ni tus guardados.
- **World Keys en el mapa (solo 13.5.2):** la llave se usa tocando el mundo, que se abre al momento.
- **Trucos en directo en el menú F8 (solo 13.5.2, sin conexión):** monedas y gemas, plantas invencibles, nutrientes, velocidad, saltar nivel, plantar y dar nutrientes en horizontal, vertical o todo el campo, y poderes gratis o infinitos.
- **Controles:** arrastrar con el ratón va suave, la rueda mueve listas y mapas, y se puede jugar con teclado.
- El programa y el acceso directo ya tienen icono.

### Lo que aún no está comprobado

- Mando: está hecho, pero falta probarlo con uno de verdad.
- Mummy Memory (experimental, apagado de serie): el Día 7 está ganado; los Días 16 y 23 no se han jugado hasta el final.
- En portátiles modestos el juego puede ir lento. Prueba el perfil **Bajo** o **Muy bajo** en Ajustes.

No incluye archivos del juego: el launcher descarga el juego oficial gratuito y comprueba su SHA-256.

## 0.3.10-alfa (Motor M0.8.70) — 2026-12-22 *(Pre-release)*

### Corregido

- **Toques fantasma:** las versiones 0.3.6 y 0.3.7 tocaban la pantalla solas tres veces al arrancar. Actualiza si usas una de ellas.
- El instalador y el launcher usan el paquete 0.3.10 y rechazan volver a una versión anterior por error.

### Nuevo

- **World Keys al momento (13.5.2):** los mundos que abres con llave desde el menú F8 se abren sin reiniciar. Si ya estás en el mapa de mundos, sal y vuelve a entrar para verlo.
- **Mucha menos memoria:** en nuestra prueba, el juego 13.5.2 recién arrancado pasó de 2,6 GB a 1 GB de RAM.
- **Mummy Memory (experimental, solo 13.5.2, apagado de serie):** el minijuego clásico de las cartas en los Días 7, 16 y 23 de Antiguo Egipto. Se activa por perfil en la pestaña World Keys.
- Registro JSONL de cada sesión y visor en el launcher, con filtros y búsqueda.
- Ajustes con buscador y categorías.

### Lo que aún no está comprobado

- Mummy Memory: el Día 7 está jugado y ganado. Los Días 16 y 23 no se han probado todavía.
- En portátiles modestos el juego puede ir lento.

No incluye archivos del juego: el launcher descarga el juego oficial gratuito y comprueba su SHA-256.

## 0.3.6-alfa (Motor M0.8.67) — 2026-12-19 *(Pre-release)*
- **Distribución oficial unificada:** migración a repositorio público independiente `GERARD13AJ/PvZ2PCNative` (solo presentación, documentación, licencias y Releases; sin código fuente).
- **Motor `M0.8.67 (build m0867)`:** recompilado en Release x64 junto con `z.dll` (`zlib 1.3.1.1-motley`).
  - Deduplicación de eventos consecutivos idénticos en `log.log` (`LOG/repeat` y marcador `LOG/repeat_flood` cada 4096 repeticiones).
  - Eventos `CRASH` y modo `FORENSIC` nunca se deduplican.
  - Identidad del motor actualizada en `log.log` a `M0.8.67 (build m0867)`.
- **Launcher `0.3.6-alfa`:** recompilado como ejecutable único **self-contained `win-x64`** (.NET 10 incluido).
  - **Actualizador automático desde GitHub Releases** (`GERARD13AJ/PvZ2PCNative`) usando `/releases?per_page=100`.
  - **Canales `ESTABLE` y `BETA`** seleccionables en *Ajustes* y en el diálogo *Actualizar*.
  - Comparación de versiones **SemVer** (numérica + precedencia de pre-release).
  - Seguridad reforzada: solo HTTPS, lista blanca de hosts oficiales, selección exclusiva de `Instalar_PvZ2PCNative_*.exe`, verificación SHA-256 (`digest` + validación cruzada), cancelación de descarga y respaldo de `Launcher\` ante fallos.
  - Conserva las **3 opciones** en *Actualizar*: 1) Actualizar desde GitHub, 2) Buscar en este PC (con búsqueda en segundo plano cancelable), 3) Seleccionar archivo manualmente (con advertencia y verificación de identidad).
  - Consulta en segundo plano al abrir el Launcher (sin bloquear si estás sin conexión).
- **Instalador `Instalar_PvZ2PCNative_0.3.6-alfa.exe`:** actualizado con metadatos de autoría (`GERARD13AJ`) y soporte `--instalar-en <carpeta> --abrir` para actualizaciones automáticas conservando `Datos\`.
- **Herramientas de diagnóstico incluidas** en `herramientas\`: `log_inspect.py`, `log_compare.py`, `log_verify.py`, `log_format.py`.
- **Manifiesto de integridad:** `MANIFIESTO_SHA256.json` generado para los 28 archivos de la distribución.

## 0.3.5-alfa (Motor M0.8.64) — 2026-12-18 / 2026-12-19
- Pestaña **Mods** con tarjetas e imagen (`image` en `mod.json` o `icon.png`/`image.png`/`cover.png`/`preview.png`).
- **Mod Menu** integrado activable por perfil (`F8` dentro del juego) con sección RECURSOS (99.999.999 monedas/gemas aplicadas al siguiente inicio con respaldo de `pp.dat`).
- Hotfix del intercambio local para evitar desbordamiento int32 en saldos de `pp.dat`.

## 0.3.4-alfa (Motor M0.8.63) — 2026-12-18
- Tienda de **Plantas**: las plantas (incluidas las premium) se pueden adquirir por 100 gemas mediante la confirmación y entrega originales del juego en 8.8.1.

## 0.3.3-alfa (Motor M0.8.62) — 2026-12-18
- Edad recordada por cuenta (`userdata/nimble_persistence.json`).
- Sistema de logs v3 con sello **SHA-256**, eventos `VERIFY` y `log_verify.py`.

## 0.3.2-alfa (Motor M0.8.59) — 2026-12-18
- Inclusión de las bibliotecas redistribuibles de Visual C++ (`msvcp140.dll`, `vcruntime140.dll`, `vcruntime140_1.dll`) junto al motor.

## 0.3.1-alfa (Motor M0.8.59) — 2026-12-18
- Primer instalador en un solo archivo; todos los datos quedan en `<carpeta>\Datos\`.
- Modo `NORMAL` de log por defecto (~25 % menos CPU/frame que `DETAILED`).

## 0.3.0-alfa (Motor M0.8.58) — 2026-12-18
- Primera publicación empaquetada pública con `paquete.json`.
