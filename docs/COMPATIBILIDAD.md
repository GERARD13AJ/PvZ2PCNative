# Compatibilidad y perfiles de rendimiento — PvZ2 PC Native

## Arquitectura soportada

- **Windows 10 / 11 de 64 bits (x64)** únicamente.
- No hay soporte para sistemas de 32 bits (x86).
- Gráfica con soporte **OpenGL 3.0 o superior** (OpenGL 2.0 mínimo en el motor; recomendado 3.0+).
- Espacio libre recomendado: **~3 GB** para la instalación y el paquete descargado del juego.

> [!WARNING]
> El motor **M0.9.11** del borrador 0.3.16 **no está confirmado estable**: se observó una congelación a 0 FPS con errores de memoria y bloqueo de `Native_onDrawFrame`. La causa no está demostrada ni reparada. Los cambios de datos de Los orígenes del 27-12 no modifican el motor.

## Dependencias incluidas

- **Launcher (`0.3.16-alfa`, borrador no publicado):** compilado como aplicación **self-contained** para `win-x64` (.NET 10 incluido en un único ejecutable). No requiere instalar manualmente .NET 10. Incluye un tutorial paso a paso con capturas reales, botón «Saltar», botón «TUTORIAL» en Inicio y repetición desde **Ajustes → Ayuda y guía**.
- **Motor nativo (`M0.9.11`, build `m0911`):** incluye `z.dll` (`zlib 1.3.1.1-motley`) y las bibliotecas redistribuibles de Microsoft Visual C++ (`msvcp140.dll`, `vcruntime140.dll`, `vcruntime140_1.dll`, versión `14.44.35211.0`) para evitar errores de DLL faltantes en PCs limpios.
- **Herramientas de análisis de logs (`herramientas\`):** scripts Python 3 opcionales (`log_inspect.py`, `log_compare.py`, `log_verify.py`, `log_format.py`).

## Perfiles de rendimiento en Ajustes

| Perfil | Resolución de arranque | Límite de FPS | VSync | Recomendado para |
|---|---|---|---|---|
| **Ultra** | Nativa / completa | 120 FPS | Activado | PCs potentes y monitores de 120 Hz+ |
| **Alto** (por defecto) | Nativa / completa | 60 FPS | Activado | PCs medios y altos |
| **Medio** | 1280 × 720 (escalado tras arranque) | 60 FPS | Activado | Equipos modestos / portátiles |
| **Bajo** | 1280 × 720 (escalado tras arranque) | 30 FPS | Activado | Equipos antiguos / CPU limitada |
| **Muy bajo** | 1024 × 576 (escalado tras arranque) | 30 FPS | Desactivado | Equipos muy modestos |
| **Personalizado** | Editable | 30 / 60 / 120 / 144 | Editable | Ajuste manual |

> El juego usa el reloj real para avanzar la lógica: limitar los FPS a 30 no ralentiza el tiempo de juego.

## Estado real de pruebas por hardware

| Equipo | Especificaciones | Estado |
|---|---|---|
| PC de desarrollo (principal) | Intel Core i5-10400F (6C/12T), NVIDIA GeForce RTX 3050, 16 GB RAM, Windows 11 Pro x64 | **Probado** (compilación, tests, instalación, Launcher) |
| PC antiguo / modesto (equipo secundario) | Pendiente de detección y prueba física | **Pendiente** — no se garantiza rendimiento ni compatibilidad universal hasta probarlo en el equipo real |

## Versiones del juego

| Versión | Arquitectura | Estado |
|---|---|---|
| **8.8.1** (versionCode 563) | ARM32 | Probada (World Keys clásicas, tienda de plantas con gemas, edad recordada, logs v3) |
| **13.5.2** | ARM32 | Probada (arranque, juego y World Keys por reconstrucción local) |
| Otras versiones | ARM32 / ARM64 | No validadas todavía |

> Las funciones dependientes de los servidores de EA (Arena, Battlez, eventos online, compras con dinero real y guardado en la nube) **no funcionan** al ejecutarse en modo offline local.
