# Sistema de logs y diagnóstico — PvZ2 PC Native

El motor `M0.8.67` integra el sistema de registro **log v3** (`log.log` junto a `pvz2native.exe`), diseñado para diagnosticar fallos, medir rendimiento y comparar el comportamiento del juego entre distintos ordenadores y versiones.

## Modos disponibles (`[log] event_log_mode`)

| Modo | Qué registra | Impacto estimado |
|---|---|---|
| **NORMAL** (por defecto en Launcher) | Sesión, arranque, entradas, acciones del juego instrumentadas, guardados, PC/FPS, errores y verificaciones `VERIFY` | Bajo (~25 % menos CPU/frame que DETAILED en pruebas previas) |
| **DETAILED** | Todo lo anterior + llamadas Java/nativas detalladas y recursos | Medio/alto (~3 MB/min) |
| **DEEP** | Todo lo anterior + argumentos y trazas de importación (con `trace = 1`) | Alto (solo depuración) |
| **SPECIALIZED** | World Keys, guardados, recursos, tienda y progreso sin ruido general del motor | Bajo |
| **DISCOVERY** | Orientado a investigar sistemas, objetos o funciones desconocidas | Variable |
| **FORENSIC** | Captura intensiva temporal **sin deduplicación** para investigar un fallo o secuencia concreta | Muy alto |

## Características integradas (M0.8.62 – M0.8.67)

- **Columnas con precisión de nanosegundos:** reloj UTC, segundos desde apertura, frame, hilo, categoría, evento, `seq` y `cid` de correlación.
- **Rotación por tamaño:** cuando `log.log` supera el límite (`event_log_max_mb`), cierra la parte actual con su pie y SHA-256 (`reason=rotate`) y continúa en una nueva.
- **Deduplicación y contadores de repetición (M0.8.67):** los eventos consecutivos idénticos se agrupan y se emite `LOG/repeat` (y `LOG/repeat_flood` cada 4096 repeticiones). **Los eventos `CRASH` y el modo `FORENSIC` nunca se agrupan.**
- **Integridad SHA-256 (log v3):** cada parte y el cierre final incluyen la huella SHA-256 del contenido anterior en su pie `# end:`.
- **Coste de captura medido:** el pie de cada sesión registra eventos, bytes, rotaciones y el coste aproximado del propio registro.
- **Escaneo/vigilancia de memoria en runtime (M0.8.66):** disparadores opcionales por archivo (`scan.request` / `watch.request`) sobre memoria invitada ARM32 para investigación técnica.

## Herramientas incluidas (`herramientas\`)

Requieren Python 3:

- `python herramientas\log_verify.py log.log` — comprueba integridad SHA-256 de todas las partes y detecta truncamientos o manipulaciones.
- `python herramientas\log_inspect.py log.log` — resumen, contadores por categoría, filtros, `VERIFY` y exportación JSON/CSV.
- `python herramientas\log_compare.py logA.log logB.log` — comparación estructurada entre versiones o equipos.

## Transparencia sobre la instrumentación

No todo el código interno del juego Android está instrumentado todavía. En los registros se distinguen los datos capturados directamente por el host (`SESSION`, `WINDOW`, `INPUT`, `NATIVE`, `JAVA`, `SAVE`, `VERIFY`, `CRASH`, etc.) de los datos inferidos o pendientes de hook verificado (por ejemplo, contadores internos de gameplay aún no localizados).
