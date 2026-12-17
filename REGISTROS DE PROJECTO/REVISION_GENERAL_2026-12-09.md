# REVISIÓN GENERAL DEL PROYECTO — 2026-12-09

Revisión hecha en modo **solo lectura**: no se ha cambiado código, no se ha compilado
y no se ha ejecutado el juego. Solo se han leído documentos, logs, fuentes y el estado
del disco. Este archivo es el punto de partida para la siguiente sesión (humano o IA).

---

## 1. Resumen en 30 segundos

- **Estado real: NO JUGABLE.** Último resultado comprobado: M0.8.40 (09-11-2026).
  El juego 13.5.2 se carga, se identifica, ejecuta el arranque y el primer fotograma,
  y se para en el segundo fotograma con una llamada a puntero nulo (NULL CALL).
  Nunca se ha visto el menú.
- **Bloqueo inmediato que no es del juego:** el disco **C: tiene 19 MB libres**.
  Con eso no se puede compilar ni probar nada sin riesgo. Hay que liberar espacio antes.
- **El error más caro del proyecto:** se eligió la versión **13.5.2**, que el proyecto
  original (PvZ-2-RE) **nunca ha soportado**, en vez de una que el original ya dice que
  **llega al menú (1.6.10 y 4.5.2)**. Llevamos ~40 hitos (M0.8.1 → M0.8.41) persiguiendo
  fallos de 13.5.2.
- **Todo el trabajo sigue sin guardar en Git.** La carpeta del escritorio es la única copia.

---

## 2. Qué hay exactamente (verificado hoy)

| Cosa | Estado | Evidencia |
|---|---|---|
| Base | Clon de `SrDicov/PvZ-2-RE` v0.0.1, 1 commit (`f2b366fc`) | `git log` |
| Cambios propios | 43 archivos modificados (+2.697 / −984 líneas) y ~43 elementos sin rastrear, **nada commiteado** | `git status` |
| Versiones que trae el original | 1.6.10, 4.5.2 (ARM32, "llega al menú"), 9.6.1, Reflourished 1.4.2 ARM64 | `README.upstream.md`, `git show HEAD:pvz2native/src/game/symbols.cpp` |
| Versión añadida por nosotros | 13.5.2 ROW ARM32 (`13.5.2-row-arm32`) | `pvz2native/src/game/symbols.cpp:314` |
| Archivos del juego | `libPVZ2.so`, `libNimble.so`, `libc++_shared.so`, OBB 936 MB, fuera de Git | `%LOCALAPPDATA%\PVZ2PCNative\GameVersions\cac41c9b…` |
| Último ejecutable | `build-win64\pvz2native\Release\pvz2native.exe` = binario M0.8.40 (SHA-256 `c845a4f5…`, igual que `Runtime\M0840`) | `sha256sum` |
| Cambios M0.8.41 | Editados el 13-11 en `session.cpp`, `dynarmic_config.cpp/.h`, `lifecycle.cpp`, **sin compilar**; copias `*.pre-m0841-*.bak` | `diff` contra los `.bak` |
| Disco C: | **19 MB libres** de 931 GB | `df -h` |
| Disco D: | exFAT, 556 GB libres, con "dirty bit" | auditoría 05-12 |

### Lo que funciona (con pruebas)
- Cargar el ELF ARM32 de 13.5.2 (incluido GNU hash) e identificar la versión.
- Ejecutar constructores, `JNI_OnLoad`, `Native_GameAppInitialize` y el ciclo de vida.
- Ventana SDL + OpenGL 4.6 en la RTX 3050; shaders del juego compilan.
- Launcher WPF compila (0 avisos, 0 errores).

### Lo que NO funciona
- Segundo `Native_onDrawFrame`: NULL CALL en `lr=0x022a3b5c` (campo `+0x84` de
  `Sexy::AndroidFileSearch` vale 0). Después hay **otros 3 NULL CALL** (`lr` 0x850bc4,
  0x955734, 0x227791c).
- Menú, partida, audio comprobado, controles, guardado: **nada demostrado**.

---

## 3. Fallos que hemos cometido (lo más importante)

Cada fallo: qué pasó → por qué es un problema → qué cambiaría.

### F-01. Elegir 13.5.2 en vez de una versión ya soportada
- **Qué pasó:** desde el 07-11 se trabajó solo con 13.5.2 ROW, que no estaba en las tablas
  del proyecto original. El original dice que 1.6.10 / 4.5.2 "Boots to menu".
- **Problema:** cada versión del juego necesita sus propias direcciones y sus propias
  respuestas Java/JNI. Con 13.5.2 había que descubrirlo todo desde cero (Glue, CSDK,
  Nimble, analítica…). 40 hitos y seguimos antes del menú.
- **Qué cambiaría:** primero demostrar que **nuestra compilación de Windows** llega al
  menú con una versión que el original ya soporta (4.5.2 o 1.6.10), y solo después
  portar las diferencias a 13.5.2. Eso separa "¿falla nuestro port de Windows?" de
  "¿falla la compatibilidad con 13.5.2?". **Solo con una copia legal propia del usuario**
  (por ejemplo, sacada de su propio móvil); no se descarga nada de webs espejo.

### F-02. La regla de `AGENTS.md` no se actualizó cuando cambió la decisión
- **Qué pasó (07-11):** se añadió `Launcher/Pvz2Pc.Launcher/DirectPackageDownloader.cs`
  para que el launcher descargue el juego solo, pero `AGENTS.md` seguía diciendo "Do not
  download". Las reglas y el código se contradecían, y cada IA nueva lo veía como un error.
- **Corrección del usuario (09-12):** la descarga automática desde el launcher **está bien
  hecha y es lo que se quiere**, para que la gente no tenga que descargar nada a mano.
  En esta revisión yo la marqué como fallo: **ese juicio era incorrecto**.
- **Hecho el 09-12:** `AGENTS.md` actualizado. El launcher puede descargar, con fuente fija
  y tamaño y SHA-256 comprobados. Los archivos nunca van a Git.
- **Qué cambiaría:** cada vez que el usuario cambie una decisión, actualizar la regla en el
  mismo momento.
- Detalle aparte: había **dos copias idénticas de 1 GB** del XAPK (mismo SHA-256
  `baf8956d…`). Ahora están en `D:\PVZ2PC\PVZ2PCNative\Downloads\`; se puede borrar una.

### F-03. Fabricar estado del juego desde fuera (la causa más probable del fallo actual)
- **Qué pasó:** `engine::run_async_io_driver_init()` (`pvz2native/src/engine/lifecycle.cpp:205`)
  llama **desde el host** a la fábrica interna del juego `0x021a2fe8` y escribe el
  resultado en la variable global `0x02a9a794`. En el juego real eso lo hace el propio
  juego durante su arranque.
- **Problema:** el objeto queda **a medio configurar**: el arranque real, además de crearlo,
  le da su miembro `+0x84` (setter `0x021a30e4`). Como nosotros solo lo creamos,
  `+0x84` vale 0 → el NULL CALL de M0.8.40 es muy probablemente **consecuencia de
  nuestra propia inyección**, no un fallo nuevo del juego.
  Peor: el log dice `(SexyAppBase's ctor reached its file-driver line)` cuando en
  realidad el valor lo puso el host → **el diagnóstico miente**.
- **Qué cambiaría:** quitar la inyección (o dejarla detrás de una opción apagada por
  defecto) y averiguar **por qué el arranque real no crea el objeto**. La pista ya
  estaba en M0.8.26: el inicializador `0x023328bc` **nunca se ejecuta**. Esa es la
  pregunta de verdad; el campo `+0x84` es un síntoma.

### F-04. Perseguir síntomas uno a uno
- Cada hito arregla o vigila el NULL CALL más cercano (M0.8.14 → M0.8.41) y aparece el
  siguiente. Hay 4 NULL CALL a la vez en M0.8.40.
- **Qué cambiaría:** buscar qué tienen en común (¿mismo objeto global sin inicializar?
  ¿misma respuesta Java que falta?) antes de tocar ninguno.

### F-05. Experimento M0.8.40 con la vigilancia en el sitio equivocado
- `maybe_watch_file_driver()` vigilaba `[objeto, objeto+0x20)`; el campo importante está
  en `+0x84`. Una ejecución completa no pudo responder a la pregunta.
- **Qué cambiaría:** antes de cada prueba, escribir en una línea "qué dirección miro y qué
  espero ver"; y comprobarlo contra el desensamblado.

### F-06. Pista nueva no investigada: ruta `&N`
- En M0.8.40: `privateFilePath("&N")`, `checkPrivateDirectoryExists() -> false` y todos
  los `fopen(".../userdata/&N/tags/app_version")` fallan, **incluso en escritura**.
- `&N` parece un argumento basura (texto leído de un sitio incorrecto). **Hipótesis, no
  demostrada:** el hook de Glue (`dex/hooks/android_platform.cpp`) lee mal el argumento
  jstring, o el juego pasa un campo sin inicializar (relacionado con F-03).
- **Qué cambiaría:** comprobar este hook antes que más NULL CALLs; es barato.

### F-07. Nada en Git y una sola copia
- Todo el trabajo (≈2.700 líneas, documentos, herramientas, launcher) vive solo en el
  escritorio. Tres árboles de compilación de ~360 MB cada uno sin rastrear.
- **Qué cambiaría:** commit local en una rama propia (sin subir a GitHub) en cuanto haya
  un poco de espacio. Es lo más barato para no perder nada.

### F-08. Documentación desordenada y desfasada
- `IMPLEMENTATION_LOG.md` y `TEST_REPORT.md` terminan en M0.8.32. M0.8.33–M0.8.40 solo
  existen como carpetas en `PRUEBAS_USUARIO_PVZ2PC\Runtime\M0833…M0840` y comentarios.
- `ESTADO_ACTUAL.md` de la raíz dice M0.8.26 (atrasado 15 hitos).
- El `README.md` propio fue sobrescrito; la mejor copia está en
  `PRUEBAS_USUARIO_PVZ2PC\Documentos\README.md`.
- Hay **muchos** archivos de estado repartidos: 7 en `REGISTROS DE PROJECTO`, 6 en la raíz,
  informes en `PRUEBAS_USUARIO_PVZ2PC\Informes`, `inbox\`, `investigation.cany\`…
- **Qué cambiaría:** un único `ESTADO_ACTUAL.md` corto que se actualiza al final de cada
  sesión, y el resto como historial.

### F-09. Cambiar de IA sin traspaso limpio
- Se pasó por OpenRouter, Gemini, Codex, Craft Anything, Claude… Cada uno dejó su propio
  sistema (`craft.json`, `feed.json`, `transcript.json`, `agent-session.jsonl`,
  `investigation.cany`, `make.bat` con un `clean` que **borra todos los build-win64**).
- **Qué cambiaría:** no mezclar herramientas en la carpeta del proyecto; cada sesión
  termina actualizando `ESTADO_ACTUAL.md`. **Nunca ejecutar `make clean`.**

### F-10. Errores de método ya detectados antes (no repetir)
- M0.8.18/M0.8.19: conclusiones sacadas de una lectura incorrecta de memoria y de un
  escáner que solo miraba un modo ARM (ARM vs Thumb). Se corrigieron, pero muestran que
  hay que validar las herramientas antes de fiarse de un "no hay referencias".

### F-11. Disco C: lleno
- 19 MB libres. Lo que más ocupa en la raíz de C: es `pagefile.sys` = **39 GiB**
  (archivo de paginación, muy grande) y `hiberfil.sys` = 6,4 GiB.
- En nuestras cosas: XAPK duplicado (2 × 0,93 GiB), 3 árboles de build (~1 GiB),
  Papelera 365 MB, `%TEMP%` ~1 GB.
- **Qué cambiaría:** vigilar el espacio antes de cada sesión; nunca compilar con < 5 GB.

---

## 4. Qué haría ahora (orden recomendado)

**Paso 0 — Espacio (lo hace el usuario, son ajustes de Windows):**
1. Configuración → Sistema → Almacenamiento → *Archivos temporales* (vaciar Papelera,
   temporales, restos de Windows Update).
2. Opcional y muy eficaz: Sistema → Información → Configuración avanzada → Rendimiento →
   Memoria virtual → "Administrar automáticamente". Un pagefile de 39 GiB es enorme.
3. Borrar **una** de las dos copias del XAPK de 1 GB (son idénticas en tamaño; comprobar
   hash antes).
   Objetivo: **≥ 10 GB libres** en C:.

**Paso 1 — Guardar el trabajo:** `git switch -c trabajo-local` + commit local de fuentes y
documentos (sin builds, sin juego, sin logs grandes). No se sube a ningún sitio.

**Paso 2 — Decidir el camino:**
- **Ruta A (recomendada, la más corta hacia "PvZ2 en PC"):** si el usuario tiene una copia
  legal propia de **4.5.2** o **1.6.10**, compilar y comprobar que llega al menú. Eso
  demuestra que el port de Windows funciona.
- **Ruta B (seguir con 13.5.2):** ver el paso 3.

**Paso 3 — Si seguimos con 13.5.2 (redefinir M0.8.41):**
1. Ejecución de referencia **sin** `run_async_io_driver_init` (inyección desactivada) y ver
   dónde se para el juego por sí solo. Esa es la información que falta.
2. Comprobar el hook `privateFilePath` (`&N`).
3. Solo después, la vigilancia de `+0x84` que ya está escrita (código M0.8.41).
4. Una sola variable por prueba, con perfil aislado `persist_saves=0`, `network=none`.

**Paso 4 — Mantener un solo `ESTADO_ACTUAL.md` al día.**

---

## 5. Reglas para quien continúe (checklist)

- [ ] Medir espacio en C: antes de compilar (`df -h /c` o Explorador). < 5 GB → no compilar.
- [ ] No `make`, no `make clean`, no `git clean`, no `git reset --hard`, no borrar builds.
- [ ] No descargar APK/OBB. Solo archivos que dé el usuario.
- [ ] No escribir en memoria del juego valores inventados ni llamar a sus constructores
      desde fuera "para que funcione". Si hace falta para diagnosticar: opción apagada por
      defecto y anotado en el log como **inyectado por el host**.
- [ ] Antes de cada prueba: hipótesis, qué se mira, qué se espera, una sola variable.
- [ ] Copia `.bak` antes de editar; anotar comando y resultado en `IMPLEMENTATION_LOG.md`
      y `TEST_REPORT.md`.
- [ ] No decir "funciona" sin una prueba reproducible.
- [ ] Al terminar: actualizar `ESTADO_ACTUAL.md` y este registro.

---

## 6. Registro de esta sesión (2026-12-09)

- Tipo: revisión de solo lectura. Sin cambios de código, sin compilación, sin ejecución.
- Comandos usados: `git status`, `git diff --stat`, `git show HEAD:…`, `diff -u` contra los
  `.bak` de M0.8.41, `grep` sobre `Runtime\M0840\m0840.stdout.log`, `sha256sum` de los exe,
  `df -h`, `du -sh` de carpetas.
- Archivos escritos: este documento y entradas fechadas que apuntan aquí en
  `ESTADO_ACTUAL.md`, `REGISTROS DE PROJECTO\ERRORES.md` e `IMPLEMENTATION_LOG.md`.
- Resultado: estado sigue **NO JUGABLE**; bloqueo inmediato = espacio en C:.

---

## 7. Segunda parte de la sesión (2026-12-09, tarde)

### Decisiones del usuario
- **Pasar todo a D:.** Hecho con copia, comprobación de cada archivo por SHA-256 y, después, borrado
  en C: (ver la tabla de abajo).
- **El launcher sí debe descargar el juego solo.** `AGENTS.md` actualizado; F-02 corregido arriba.
- Seguir un poco más con 13.5.2; si no avanza, probar otras versiones para aprender.
- Funciones deseadas: llaves de mundo originales y perfiles/guardados dentro del juego. Ver
  `FUNCIONES_DESEADAS.md` (solo investigación, nada implementado).

### Traslado a D:
| Origen | Destino | Archivos | Resultado |
|---|---|---|---|
| `C:\Users\mark1\Desktop\pvz 2 = pc` | `D:\PVZ2PC\pvz 2 = pc` | 27.424 (2,1 GB) | copia idéntica (SHA-256 uno a uno). En C: sigue habiendo una carpeta normal: Windows no deja cambiarla mientras Claude la usa. Hay que ejecutar `D:\PVZ2PC\TERMINAR_MOVER_PROYECTO_A_D.bat` con Claude cerrado. |
| `%LOCALAPPDATA%\PVZ2PCNative` | `D:\PVZ2PC\PVZ2PCNative` | 38.601 (10 GB) | **Hecho.** Copia idéntica (SHA-256 uno a uno). Lo de C: se borró y ahora `%LOCALAPPDATA%\PVZ2PCNative` es un enlace (junction) a D:. C: pasa de 19 MB a 9,2 GB libres. |
- Hashes en `D:\PVZ2PC\_verificacion\`. Logs de robocopy en `D:\PVZ2PC\robocopy_*.log`.
- D: es lento (1,5–5 MB/s) y sigue marcado como "Full Repair Needed". Eso es un riesgo.

### Nuevos fallos y lecciones
- **F-12. El nombre "file_driver" probablemente es falso en 13.5.2.** El hueco `0x02a9a794`
  está en `0x02a9a778 + 0x1c`, dentro de la estructura que monta `0x023328bc`. A esa función
  solo la llama `0x0218d63c`, que es el slot +0x0c de la vtable de
  **`Sexy::WwiseInteractiveAudioDriver`** (el driver de audio). La dirección se tomó por
  analogía de versiones antiguas y nunca se comprobó. Inyectar ahí un `AndroidFileSearch`
  pudo ser un error de concepto, no solo un objeto "a medio configurar".
- **F-13. Medí mal el espacio.** Lancé hashes y logs sobre un C: con 19 MB y llegó a 0 bytes
  durante la sesión. Antes de escribir nada, hay que liberar espacio.
- **F-14. `sed -i` cambió los saltos de línea** de `guest_probe.cpp` (CRLF → LF). Detectado
  por el tamaño y corregido. Hay que comprobar los saltos de línea después de editar con sed.
- **F-15. El `.bat` del build falló la primera vez** porque se lanzó sin la ruta completa. Usar siempre
  `cmd /c call "<ruta completa>\compile-msvc.bat"`.

### Resultado técnico M0.8.42 (detalle en `TEST_REPORT.md`, T-M0.8.42)
- Sin inyección: el juego no publica nada él solo y **se cuelga en `onSurfaceCreated`** al
  cargar el OBB (0 frames). Con inyección: carga en 9 s y llega a los 4 NULL CALL de siempre.
- La vigilancia de `+0x84` (M0.8.41): **sin escrituras** en todo el arranque.
- `main.pak` NOT FOUND es correcto: el APK real tampoco lo trae. E-021 descartado como bug.
- **Ningún log muestra actividad de Wwise.** Nueva hipótesis principal (sin demostrar): el
  audio Wwise nunca se inicializa, y por eso falta la estructura `0x02a9a778` y el juego se
  cuelga o llama a punteros nulos.

### Siguiente experimento más informativo
1. Averiguar quién crea `WwiseInteractiveAudioDriver` y quién llama a su slot +0x0c en el
   arranque real (análisis estático: buscar a quién llama el constructor que instala la vtable `0x0299b9bc`).
2. Comprobar en los logs si el juego pide algo de audio (OpenSL, `AudioManager` por JNI) que
   nuestros hooks responden mal.
3. No volver a inyectar objetos en `0x02a9a794`.

---

## 8. Tercera parte (2026-12-09, noche): el juego llega a la pantalla de título

**Decisiones del usuario:** World Keys (el sistema de entre la 1.7 y la 8.9.1, mundo a mundo); interruptor
para cada función nueva y un modo "original" (ver `FUNCIONES_DESEADAS.md` §6).

**Resultado:** sin inyección del host, el juego 13.5.2 arranca, inicializa Wwise y OpenSL, carga textos y
tablas, y muestra **su pantalla de título original** (frame 150). Después se queda en la pantalla de
carga turquesa. Sigue **NO JUGABLE**. Detalle: `TEST_REPORT.md` T-M0.8.43 e `IMPLEMENTATION_LOG.md` M0.8.43.

**La cadena real del fallo de M0.8.40 (ya resuelta):**
`mmap` rechazado → Wwise no puede reservar memoria → `StreamMgr::Create` devuelve NULL → no hay motor de sonido →
variables globales vacías → cuelgue o NULL CALL. Después: `android.os.Build.MANUFACTURER` devolvía NULL en silencio → `AK_Fail`.
Después: solo 8 hilos → `abort()`. Después: versión "1" → aviso de "actualiza el juego".
Ninguno de estos fallos estaba en el juego: **todos eran del runtime**.

### Fallos y lecciones de esta parte
- **F-16. Comentarios que afirmaban cosas falsas.** "Todos los llamadores recurren a malloc" (mmap) y
  "ningún campo aparece en ninguna traza" (JNI). Dos suposiciones no comprobadas taparon la causa durante semanas.
  Lección: una respuesta inventada (0/NULL/"1") **tiene que dejar rastro en el log**.
- **F-17. Las herramientas de análisis mentían:** `xref.py fn` muestra los literales desplazados 4 bytes, y
  `xref.py callers` no encontró llamadas `bl` que sí existen. Se escribieron escáneres nuevos y se
  validaron primero con un caso conocido (la fábrica de AndroidFileSearch).
- **F-18. Las barras invertidas se pierden** al pasar scripts por el comando: `\n` acaba convertido en un
  salto de línea real (rompió un `printf` y dos parches). Usar `chr(92)` o la herramienta Edit.
- **F-19. Borré una prueba sin querer:** limpié `snapshot_frame_*.png` antes de otra ejecución y perdí la
  primera captura del título. Recuperada repitiendo la prueba. Lección: no borrar resultados; renombrarlos.
- **F-20. Las capturas externas de Windows salen negras** con esta ventana OpenGL; solo vale la captura interna.
- **F-21. El filtro de PowerShell** bloquea `Remove-Item Env:...` como si fuera una ruta del sistema; usar `$env:X = $null`.
- **Pendiente de revisar (no tocado):** `purchase_driver.cpp` y el comentario de `currency_code` dicen que las
  compras "son emuladas y gratis". Eso choca con `AGENTS.md` ("no falsear pagos"). Viene del proyecto original.

### Siguiente paso más informativo
Averiguar qué espera la pantalla de carga. Candidatos, por orden:
1. `Graphics_GetGLViewScaleFactor`→0 (en Android, 1.0).
2. Servicios Nimble sin hook (`Base.setupNimble`, `SynergyEnvironment`, `NimbleMTX`).
3. El flujo de consentimiento (`Consent: show`).
4. `SDK_INT`=0 y `Context.AUDIO_SERVICE`=NULL.

Cada uno con su prueba, comparando con el Java original (`D:\PVZ2PC\PVZ2PCNative\Analysis\PvZ2_13.5.2\class_analysis\sources`).
- **F-22 (10-12). Fallo en mi `TERMINAR_MOVER_PROYECTO_A_D.bat`:** el paso 2 daba "todavía hay diferencias"
  aunque la copia fuera idéntica, porque robocopy `/L` siempre escribe una línea en blanco (2 bytes) y el
  script miraba si el archivo tenía más de 0 bytes. Corregido: ahora mira el código de salida de robocopy
  (0 = idéntico). Copia anterior del script en `TERMINAR_MOVER_PROYECTO_A_D.bat.v1.bak`. El script se paró
  sin tocar nada, como debía. La única diferencia real después era la fecha de un paquete de `.git`, porque
  Git la refresca mientras se usa (SHA-256 idéntico).
