# PvZ2 PC Native

> **Creado, dirigido y mantenido por [GERARD13AJ](https://github.com/GERARD13AJ).**
>
> **Versión actual publicada:** `0.3.15-alfa` *(Pre-release · Motor `M0.9.1` · Launcher `0.3.15-alfa` · Windows x64)*
>
> ⬇️ **[Descargar `Instalar_PvZ2PCNative_0.3.15-alfa.exe`](https://github.com/GERARD13AJ/PvZ2PCNative/releases/tag/v0.3.15-alfa)**
>
> 🧪 **Próxima versión en preparación (borrador actualizado el 2027-01-01, aún no publicada):** `0.3.16-alfa` *(Motor `M0.9.18` · Launcher `0.3.16-alfa` · Windows x64)*. Todavía no tiene descarga pública; cuando se publique aparecerá en Releases.

**PvZ2 PC Native** permite ejecutar **Plants vs. Zombies 2** de Android de forma nativa en PC con **Windows x64**, sin emulador de Android. La CPU ARM/AArch64 del juego se traduce mediante Dynarmic JIT a x86-64, mientras que el entorno Android/POSIX, OpenGL ES, audio y sistema de archivos se ejecutan con APIs nativas de escritorio.

> [!NOTE]
> Este repositorio es la **página oficial de presentación, documentación y descargas** de **PvZ2 PC Native**. **No contiene código fuente** ni archivos protegidos del juego (APK, OBB, `.so`, imágenes o audio de EA/PopCap).

> [!WARNING]
> **El borrador 0.3.16-alfa no está publicado todavía.** Lleva el motor M0.9.18, que corrige las congelaciones conocidas del M0.9.11. Lo ha probado un robot de pruebas en una copia aislada; falta la prueba de una persona.

---

## 📸 Capturas reales

| Mapa de mundos | Usar una llave |
|---|---|
| <img src="assets/juego_mapa_mundos.png" alt="Mapa de mundos con el contador de llaves" width="400"> | <img src="assets/juego_usar_llave.png" alt="Ventana para abrir un mundo con una llave" width="400"> |

| Menú de trucos (F8) | Mummy Memory (experimental) |
|---|---|
| <img src="assets/juego_menu_f8.png" alt="Menú de trucos dentro del juego" width="400"> | <img src="assets/juego_mummy_memory.png" alt="Minijuego Mummy Memory en Antiguo Egipto" width="400"> |

| Plantas de Los orígenes | Antiguo Egipto |
|---|---|
| <img src="assets/juego_plantas_los_origenes.png" alt="Plantas de Los orígenes: 44 presentes y 5 pendientes del primer juego" width="400"> | <img src="assets/juego_mapa_egipto.png" alt="Mapa de Antiguo Egipto" width="400"> |

| Menú principal |
|---|
| <img src="assets/juego_menu_principal.png" alt="Menú principal del juego" width="400"> |

| Los orígenes: Día 1 | Los orígenes: Supervivencia infinita |
|---|---|
| <img src="assets/juego_origenes_dia1.png" alt="Los orígenes, Día 1" width="400"> | <img src="assets/juego_origenes_infinita.png" alt="Los orígenes, Supervivencia: Infinita, nivel 1" width="400"> |

### Launcher 0.3.15-alfa (última versión publicada)

| Inicio | Descargar versiones |
|---|---|
| <img src="assets/launcher_inicio_0315.png" alt="Pantalla de inicio del launcher 0.3.15" width="400"> | <img src="assets/launcher_versiones_0315.png" alt="Catálogo de versiones del launcher 0.3.15" width="400"> |

| Biblioteca | Perfiles |
|---|---|
| <img src="assets/launcher_biblioteca_0315.png" alt="Pestaña Biblioteca del launcher 0.3.15" width="400"> | <img src="assets/launcher_perfiles_0315.png" alt="Pestaña Perfiles del launcher 0.3.15" width="400"> |

| Mods | World Keys |
|---|---|
| <img src="assets/launcher_mods_0315.png" alt="Pestaña Mods del launcher 0.3.15" width="400"> | <img src="assets/launcher_worldkeys_0315.png" alt="Pestaña World Keys del launcher 0.3.15" width="400"> |

| Ajustes | |
|---|---|
| <img src="assets/launcher_ajustes_0315.png" alt="Pestaña Ajustes del launcher 0.3.15" width="400"> | |

### Launcher 0.3.16-alfa (borrador no publicado): tutorial

| Inicio con el botón TUTORIAL | Tutorial, paso 1 |
|---|---|
| <img src="assets/launcher_inicio_0316.png" alt="Inicio del launcher 0.3.16 con el botón TUTORIAL" width="400"> | <img src="assets/tutorial_0316_paso_01.png" alt="Tutorial del launcher 0.3.16, paso 1: Inicio" width="400"> |

El tutorial tiene 8 pasos. Puedes ver todas las pantallas en [`docs/TUTORIAL.md`](docs/TUTORIAL.md). Las capturas de todas las versiones del launcher, de la 0.3.6 a la 0.3.16, están en [`docs/CAPTURAS_VERSIONES.md`](docs/CAPTURAS_VERSIONES.md).

### Dentro del juego, versión 0.3.16-alfa (borrador)

| Jefe Zomboss, Día 32 | Mundo infinito |
|---|---|
| <img src="assets/juego_0316_jefe.png" alt="Los orígenes, Día 32, contra el jefe Zomboss" width="400"> | <img src="assets/juego_0316_infinito.png" alt="Mapa del mundo infinito" width="400"> |

| Mundo infinito, ronda 1 | Frustrella con nutriente |
|---|---|
| <img src="assets/juego_0316_infinito_ronda.png" alt="Ronda 1 del mundo infinito en la piscina" width="400"> | <img src="assets/juego_0316_frustrella.png" alt="Meteorito de estrellas de la Frustrella" width="400"> |

| Melancoseta con nutriente | Mod Menu (F8) |
|---|---|
| <img src="assets/juego_0316_nutriente.png" alt="Melancoseta con nutriente" width="400"> | <img src="assets/juego_0316_mod_menu.png" alt="Página GAMEPLAY del Mod Menu" width="400"> |

> Capturas del 1 de enero de 2027, tomadas del propio juego por el robot de pruebas con el motor M0.9.18.

*Capturas reales. Las del juego son de versiones de desarrollo; las del launcher de la 0.3.15 son de la última versión publicada y las de la 0.3.16 son del borrador no publicado. Las capturas del launcher se hicieron con una instalación limpia, sin partidas ni archivos del juego.*

---

## ✨ Características principales

### Launcher de escritorio (`0.3.16-alfa`, self-contained `.NET 10`)
- **Tutorial para empezar (nuevo):** guía paso a paso con capturas reales de la ventana para quien no conoce el launcher. Se abre sola la primera vez, tiene botón «Saltar» y se puede ver otra vez en **Ajustes → Ayuda y guía**; también hay un botón «TUTORIAL» en Inicio. La categoría **Ayuda y guía** incluye primeros pasos y teclas útiles.
- **Sin instalación manual de .NET 10:** publicado como ejecutable único `win-x64` independiente.
- **Botón «Compilar motor» (nuevo en la 0.3.16):** en *Ajustes → Avanzado* compila el código en Windows x64 con Visual Studio, guarda una copia previa en `COPIAS_SEGURIDAD\CompilacionMotor`, registra el motor compilado y lo deja listo para JUGAR.
- **Descarga guiada y verificada del juego:** el Launcher comprueba tamaño y SHA-256 de los archivos antes de importarlos; todo queda aislado dentro de `<carpeta>\Datos\`.
- **Actualizador automático desde GitHub Releases:**
  - Consulta oficial por HTTPS a `GERARD13AJ/PvZ2PCNative` (`/releases?per_page=100`).
  - Dos canales seleccionables en *Ajustes* y en *Actualizar*: **`BETA`** (incluye pre-releases como `0.3.15-alfa` y, cuando se publique, `0.3.16-alfa`) y **`ESTABLE`** (solo versiones finales).
  - Comparación numérica y consciente de pre-releases (**SemVer**).
  - Verificación de integridad **SHA-256** (`digest` de la API de GitHub y validación cruzada con las notas de la Release), cabecera PE (`MZ`), identidad del instalador, cancelación de descarga y respaldo de `Launcher\` ante fallos.
  - Conserva las **3 opciones** en *Actualizar*: **1.** Actualizar desde GitHub · **2.** Buscar en este PC (rápida + segundo plano cancelable) · **3.** Seleccionar archivo manualmente (con advertencia y verificación).
- **Perfiles múltiples:** partidas, preferencias, mods y tasas de intercambio independientes por perfil.
- **Perfiles de rendimiento:** `Ultra`, `Alto`, `Medio`, `Bajo`, `Muy bajo` y `Personalizado` para adaptarse a distintos PCs.
- **Ajustes → «Extras de PC Native»:** World Keys, menú de trucos F8, botones de monedas y gemas, Los orígenes y Mummy Memory, con un interruptor general para pasar del juego original al modificado.
- **Los orígenes:** crea el mundo nuevo para `13.5.2` en tu PC con tu Plants vs. Zombies de PC (GOTY) o su demo gratuita de Steam.
- **Varias ventanas a la vez:** la `13.5.2` y la `8.8.1` juntas, o la misma versión con dos perfiles.
- **Instalador más seguro:** espera a que se liberen los archivos ocupados antes de dejar la actualización a medias.
- **Actualizar con un archivo elegido a mano:** aviso con el nombre, la versión y los riesgos si no es de una versión publicada.
- **Mods con tarjetas e imagen** y **Mod Menu integrado** (`F8`).

### Motor nativo (`M0.9.11`, build `m0911`, Release x64)
- Recompilado en **Windows x64 Release (MSVC 14.44)** con `z.dll` (`zlib 1.3.1.1-motley`).
- Incluye las DLLs redistribuibles de Visual C++ (`msvcp140.dll`, `vcruntime140.dll`, `vcruntime140_1.dll`, `14.44.35211.0`) para evitar errores de `MSVCP140.dll` en equipos limpios.
- **Mummy Memory arreglado (Días 7, 16 y 23):** el Día 7 ya no lleva tutorial y los tres días tienen 46, 74 y 108 cartas (número par). El motor cuenta sus propias cartas y empareja las sueltas en la última oleada; ya no quedan dos cartas distintas sin pareja.
- **Los orígenes (experimental, solo `13.5.2`):** mundo nuevo con las plantas, los zombis, el jefe Zomboss, la música, la niebla y el tejado del primer Plants vs. Zombies, creado en tu PC (32 días y zona infinita).
- **El mundo infinito (experimental, solo `13.5.2`):** se abre con las llaves de los once mundos y crece con cada llave nueva; música y selector de plantas corregidos.
- **Maceta y Mazorca Cañón:** el nutriente de la maceta crea macetas del primer juego (antes nenúfares) y la Mazorca Cañón suena y hace el daño del primer juego (1800, con nutriente 1950).
- **Mod Menu (`F8`), en directo en `13.5.2`:** monedas y gemas, plantas invencibles, nutrientes, velocidad, saltar nivel, plantar y dar nutrientes en horizontal, vertical o todo el campo, poderes gratis o infinitos y los nuevos botones **«Quitar todas las plantas»** y **«Limpiar todo el mapa»**. Solo para la partida local, sin conexión. «Matar a todos los zombis» registra `found`, `bosses`, `mowed`, `dead` y `killed`.
- **Nutrientes clásicos:** la Seta Solar da 450 soles con su nutriente (antes 150) y el Cactus dispara 5× más rápido, con pinchos cercanos a 0,2 s y daño y velocidad ×1,5.
- **Rendimiento en PC modestos y sin GPU:** menos consultas y llamadas OpenGL por fotograma, resolución interna ajustada a la ventana (`[video] cap_render_target = 0` lo desactiva) y caché JIT del hilo principal de 512 MB (`[cpu] jit_cache_mb`, 32–1024; `PVZ2_JIT_CACHE_MB` tiene prioridad).
- **Corregido:** fallo de dynarmic que podía corromper la memoria tras crear muchos hilos; recorte en ventanas maximizadas de 1366×768; Hipnoseta con nutriente (el zombi gigante ataca a los enemigos de su fila a 1500 de daño por segundo).
- **Ajustes:** `kWaterGap` de 20 a 24 puntos, ficha del Zombot clásico en 6 idiomas, aviso de Hz/VSync y `--video-selftest`.
- **World Keys:** sistema original en `8.8.1` y reconstrucción local en `13.5.2`.
- **Edad recordada por cuenta** (`userdata/nimble_persistence.json`).
- **Tienda local (pestaña Plantas en `8.8.1`):** plantas (incluidas premium) por 100 gemas mediante el flujo y entrega originales del juego.
- **Enviar registro:** el launcher deja en el Escritorio un solo archivo con las últimas partidas anotadas, sin el juego ni los guardados.

### Datos de Los orígenes incluidos en el borrador 0.3.16 (27-12-2026)
- **Sonidos originales del primer juego:** 49 asociaciones nuevas en `music/songs.txt` (131 eventos en total) para Seta Congelada, Hielaguisantes, Cactus, Puff-shroom, Espadaña, Pinchorroca, Fumoseta, Magnetoseta, Hipnoseta, Ajo, Margarita, Plantorcha, sol al salir, explosión inversa, nutrientes y otros eventos. Se generan en tu PC desde tu `main.pak`; el paquete no incluye WAV ni recursos del juego.
- **Fichas de nutrientes en el almanaque:** textos propios en los 6 idiomas para Girasol (300 de sol), Birasol (350), Seta Solar (450), Tripitidora, Coltapulta, Melonpulta, Melonpulta Congelada, Seta Miedica, Bipetidora y Cactus.
- El `ConstructorMundo.exe` del borrador 0.3.16 se regeneró con estos datos.

> [!NOTE]
> Los sonidos y las fichas están generados y validados por datos, pero **no se han probado dentro del juego**: esperan la prueba del usuario. El tutorial del launcher está compilado y revisado con capturas, pero falta probarlo en una sesión real. El 01-01-2027 un robot probó 41 plantas con su nutriente, el jefe y el mundo infinito. La release 0.3.16 sigue en borrador y sin publicar.

### Sistema avanzado de logs v3 y diagnóstico
- Modos: **`NORMAL`** (por defecto, bajo impacto), **`DETAILED`**, **`DEEP`**, **`SPECIALIZED`**, **`DISCOVERY`** y **`FORENSIC`**.
- **Deduplicación (M0.8.67):** agrupa eventos consecutivos idénticos con `LOG/repeat` y `LOG/repeat_flood` (sin agrupar nunca eventos `CRASH` ni el modo `FORENSIC`).
- **Sello SHA-256** en cada parte rotada y en el cierre final, con eventos `VERIFY` y herramientas incluidas (`log_verify.py`, `log_inspect.py`, `log_compare.py`, `log_format.py`).
- **Registro más ligero y avisos (M0.9.10):** `event_log_mode` es `normal` por defecto, los reintentos a la misma dirección de red se anotan una sola vez y se avisa con `[stall]`/`[hitch]` si el hilo principal o un fotograma pasan de 250 ms.
- Consulta [`docs/LOGS_Y_DIAGNOSTICO.md`](docs/LOGS_Y_DIAGNOSTICO.md) para más detalles.

---

## 💻 Requisitos y compatibilidad

- **Sistema operativo:** Windows 10 / 11 de **64 bits (x64)** (sin soporte de 32 bits).
- **Gráfica:** compatible con OpenGL 3.0+.
- **Espacio en disco:** ~3 GB libres recomendados.
- **Internet:** necesario únicamente para descargar el juego la primera vez y comprobar actualizaciones.

> [!IMPORTANT]
> Probado en el PC principal de desarrollo (`i5-10400F`, `RTX 3050`, `16 GB RAM`, Windows 11 Pro x64). La prueba física en equipos antiguos/modestos sigue **pendiente**; consulta [`docs/COMPATIBILIDAD.md`](docs/COMPATIBILIDAD.md).

---

## 📦 Instalación y descarga oficial

La última versión publicada es la `0.3.15-alfa`. La `0.3.16-alfa` está en preparación (borrador no publicado, actualizado el 01-01-2027) y todavía no tiene descarga pública.

Los archivos oficiales adjuntos a cada Release son el instalador ejecutable y, en las versiones que lo incluyen, un archivo ZIP con el contenido del paquete:

- **Versión:** `0.3.15-alfa` *(Pre-release · Motor `M0.9.1`)*
- **Instalador:** `Instalar_PvZ2PCNative_0.3.15-alfa.exe` — SHA-256 `aa8e7f615872af50731294c92581101180b221fa76ff1cd0a16d8cfb9e5f6aa5`
- **ZIP (contenido del paquete):** `PvZ2PCNative_0.3.15-alfa.zip` — SHA-256 `d2d6aecf221896f215a6d87511d831050e64ef8e3fd02b7f92a35bc317c34b7d`
- **Descarga:** **[Ir a Releases](https://github.com/GERARD13AJ/PvZ2PCNative/releases/tag/v0.3.15-alfa)**

1. Ejecuta `Instalar_PvZ2PCNative_0.3.15-alfa.exe`.
2. Elige la carpeta donde instalar (todo —programa, juego descargado, perfiles, partidas y logs— quedará dentro de esa carpeta, en `Datos\`).
3. Reinstalar o actualizar encima **conserva `Datos\`**.
4. Abre **PvZ 2 PC Native**, ve a **Descargar versiones**, elige `8.8.1` o `13.5.2`, y pulsa **JUGAR**.

Verifica tu descarga en PowerShell:
```powershell
Get-FileHash .\Instalar_PvZ2PCNative_0.3.15-alfa.exe -Algorithm SHA256
```

---

## 🕓 Historial de versiones

| Versión | Motor | Fecha | Resumen |
|---|---|---|---|
| **0.3.16-alfa** *(borrador sin publicar)* | `M0.9.18` | 2027-01-01 | Mummy Memory arreglado, nuevos botones del Mod Menu, rendimiento en PC modestos, botón «Compilar motor», tutorial del launcher; datos del 27-12: 49 sonidos originales y 10 fichas de nutrientes. corregidas las congelaciones, las estrellas de la Frustrella, los nenúfares y la cinta del jefe |
| **0.3.15-alfa** | `M0.9.1` | 2026-12-25 | Los orígenes, mundo infinito, Extras de PC Native, arreglos de maceta y Mazorca Cañón |
| **0.3.14-alfa** | `M0.8.88` | 2026-12-24 | Arreglado el botón de actualizar, que rechazaba las descargas desde la 0.3.8 |
| **0.3.13-alfa** | `M0.8.88` | 2026-12-24 | World Keys en el mapa, trucos en directo en `F8`, controles con rueda y teclado, botón «Enviar registro» |
| **0.3.10-alfa** | `M0.8.70` | 2026-12-22 | Sin toques fantasma, Mummy Memory experimental, registro JSONL con visor, ajustes con buscador |
| **0.3.6-alfa** | `M0.8.67` | 2026-12-19 | Repositorio oficial independiente, actualizador automático GitHub (`ESTABLE`/`BETA`), deduplicación de logs, manifiesto SHA-256 |
| **0.3.5-alfa** | `M0.8.64` | 2026-12-18 | Pestaña Mods con tarjetas e imagen, Mod Menu integrado (`F8`), hotfix int32 en intercambio local |
| **0.3.4-alfa** | `M0.8.63` | 2026-12-18 | Tienda de Plantas (premium por 100 gemas con flujo original en 8.8.1) |
| **0.3.3-alfa** | `M0.8.62` | 2026-12-18 | Edad recordada por cuenta, logs v3 con sello SHA-256 |
| **0.3.2-alfa** | `M0.8.59` | 2026-12-18 | DLLs de Visual C++ incluidas con el motor |
| **0.3.1-alfa** | `M0.8.59` | 2026-12-18 | Primer instalador único, datos en `Datos\`, log `NORMAL` por defecto |
| **0.3.0-alfa** | `M0.8.58` | 2026-12-18 | Primera publicación pública empaquetada |

Historial detallado en [`CHANGELOG.md`](CHANGELOG.md).

---

## 👥 Créditos, autoría y asistentes de IA

**PvZ2 PC Native** ha sido **creado, dirigido y desarrollado por [GERARD13AJ](https://github.com/GERARD13AJ)**.
Durante su desarrollo han colaborado distintas herramientas de inteligencia artificial como asistentes de ingeniería, programación y documentación:

<table>
  <tr>
    <td align="center" width="25%">
      <a href="https://github.com/GERARD13AJ">
        <img src="https://avatars.githubusercontent.com/u/216363426?v=4" width="96" height="96" alt="GERARD13AJ" /><br />
        <strong>GERARD13AJ</strong>
      </a><br />
      <sub><strong>Creador, autor y responsable</strong><br />Idea, dirección y desarrollo de PvZ2 PC Native</sub>
    </td>
    <td align="center" width="25%">
      <a href="https://github.com/claude">
        <img src="https://avatars.githubusercontent.com/u/81847?v=4" width="96" height="96" alt="Claude — Anthropic" /><br />
        <strong>Claude — Anthropic</strong>
      </a><br />
      <sub>Asistencia de IA durante el desarrollo</sub>
    </td>
    <td align="center" width="25%">
      <a href="https://github.com/openai">
        <img src="https://avatars.githubusercontent.com/u/14957082?v=4" width="96" height="96" alt="ChatGPT — OpenAI" /><br />
        <strong>ChatGPT — OpenAI</strong>
      </a><br />
      <sub>Asistencia de IA durante el desarrollo</sub>
    </td>
    <td align="center" width="25%">
      <a href="https://github.com/CodebuffAI">
        <img src="https://avatars.githubusercontent.com/u/189203002?v=4" width="96" height="96" alt="Freebuff" /><br />
        <strong>Freebuff</strong>
      </a><br />
      <sub>Asistencia de desarrollo mediante IA (CodebuffAI)</sub>
    </td>
  </tr>
</table>

> **Nota sobre la sección automática «Contributors» de GitHub:** GitHub únicamente incluye en su lista nativa *Contributors* a cuentas con commits reales firmados con su correo verificado en la rama principal del repositorio. Las herramientas de inteligencia artificial son asistentes y no deben suplantarse ni recibir commits fabricados ni permisos de escritura innecesarios; por ello se reconocen aquí de forma visual, clara y transparente.

---

## 📜 Dependencias externas, licencias y aviso legal

- **Autoría:** `GERARD13AJ` es el creador y responsable de **PvZ2 PC Native** (Launcher, integración en PC, sistema de diagnóstico, actualizador, empaquetado e investigación).
- **Componentes y bibliotecas de terceros:** se conservan íntegramente sus avisos y licencias en la carpeta [`LICENCIAS/`](LICENCIAS/):
  - `Dynarmic` (y submódulos: `fmt`, `mcl`, `robin-map`, `biscuit`, `oaknut`, `zycore`, `zydis`)
  - `SDL2`
  - `zlib` (`1.3.1.1-motley`)
  - `glad`
  - `stb` (`stb_image` v2.28)
  - `Microsoft Visual C++ Redistributable` (`14.44.35211.0`)
  - `PvZ-2-RE` (base de código de SrDicov y colaboradores, licencia MIT): su aviso de copyright se conserva íntegro en [`LICENCIAS/MIT_heredado_PvZ-2-RE_SrDicov.txt`](LICENCIAS/MIT_heredado_PvZ-2-RE_SrDicov.txt). Ese aviso cubre el código heredado de ese componente, no la autoría de todo PvZ2 PC Native.
- **Marca registrada:** *Plants vs. Zombies 2* es propiedad y marca registrada de **Electronic Arts Inc. / PopCap Games**. Este proyecto no es oficial ni está afiliado, patrocinado ni aprobado por EA/PopCap.
- **Sin servidores de EA:** Arena, Battlez, eventos online, compras con dinero real y guardado en la nube no funcionan.
- **Software en estado ALFA:** se distribuye sin garantía. Haz copias de seguridad de tus partidas.

---

## 📚 Documentación adicional

- [`docs/TUTORIAL.md`](docs/TUTORIAL.md) — Capturas de los 8 pasos del tutorial del launcher (borrador 0.3.16).
- [`docs/CAPTURAS_VERSIONES.md`](docs/CAPTURAS_VERSIONES.md) — Capturas del launcher de todas las versiones, de la 0.3.6 a la 0.3.16.
- [`docs/COMPATIBILIDAD.md`](docs/COMPATIBILIDAD.md) — Requisitos, hardware y perfiles de rendimiento.
- [`docs/LOGS_Y_DIAGNOSTICO.md`](docs/LOGS_Y_DIAGNOSTICO.md) — Modos de log, integridad SHA-256 y herramientas.
- [`docs/GUIA_PUBLICACION.md`](docs/GUIA_PUBLICACION.md) — Procedimiento reutilizable para futuras versiones.
- [`SECURITY.md`](SECURITY.md) — Política de seguridad y verificación de descargas.
- [`CHANGELOG.md`](CHANGELOG.md) — Registro detallado de cambios.
