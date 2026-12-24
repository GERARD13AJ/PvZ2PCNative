# Historial de versiones — PvZ2 PC Native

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
