# PVZ2 PC Native — Informe general del paquete 0.2.1

**Fecha:** 8 de noviembre de 2026
**Ámbito:** launcher, runtime nativo x64, paquete de pruebas, estado del juego y correcciones de método.
**Veredicto:** **NO JUGABLE.** Sin menú y sin partida verificada. Todo lo demás de este informe es
medible y reproducible; el estado del juego no se maquilla.

---

## 1. Resumen ejecutivo

| Área | Estado | Evidencia |
|---|---|---|
| Launcher WPF | Compila y se publica; versión **0.2.1.0** | `dotnet publish` exit 0; PE FileVersion `0.2.1.0` |
| Paquete de pruebas | Consolidado en `PRUEBAS_USUARIO_PVZ2PC` (376 MB) | manifiesto SHA-256 en la raíz del paquete |
| Runtime nativo x64 | Compila; arranca; ejecuta el bucle de frames | 4.428 frames (normal), 1.620 (flat) |
| Menú / partida | **No alcanzados** | sin captura de menú; frame 1 no retorna normalmente |
| Herramienta de análisis | **No fiable todavía** (monomodo) | censo de modos: 87 % de bytes son ARM |
| Registro documental | Corregido y trazable | M0.8.18, M0.8.19 en 8 documentos |

La conclusión importante de esta sesión no es un avance de jugabilidad, sino haber descubierto
que **el instrumento con el que se estaba razonando medía mal**. Eso detuvo una línea de trabajo
que llevaba varias sesiones persiguiendo un "publicador inalcanzable" que era, en realidad, una
rutina de limpieza mal leída.

---

## 2. Qué se ha hecho hoy

### 2.1 Launcher 0.2.1 (nuevo)

Cambios aplicados sobre `Launcher/Pvz2Pc.Launcher`:

1. **Versión** `0.1.0` → `0.2.1` en `Pvz2Pc.Launcher.csproj`.
2. **Resolución del runtime reescrita** (`MainWindow.xaml.cs`, `ResolveRuntimePath`). Antes solo
   buscaba `build-win64\pvz2native\Release\pvz2native.exe` subiendo por los directorios padre: un
   launcher copiado fuera del árbol de desarrollo no encontraba nada. Ahora acumula tres
   candidatos por nivel (`build-win64\...`, `Runtime\pvz2native.exe`,
   `PRUEBAS_USUARIO_PVZ2PC\Runtime\pvz2native.exe`) y elige **el más reciente por fecha**, de modo
   que una build nueva de desarrollo gana a una copia vieja del paquete y viceversa.
3. **Aviso de estado visible** en la cabecera (`BuildStatusText`): "Build de pruebas M0.8.19 ·
   Estado: NO JUGABLE — sin menú ni partida verificada". El launcher ya no puede confundirse con
   una versión terminada.
4. **Publicación autocontenida** (`-r win-x64 --self-contained true`) en
   `PRUEBAS_USUARIO_PVZ2PC\Launcher_0.2.1` (141 MB), con su propio runtime .NET.
5. **`Abrir_Launcher.bat` reescrito**: prefiere `Launcher_0.2.1` y cae a `Launcher` si no existe.
   Motivo concreto y medido: al intentar publicar sobre `Launcher\`, Windows devolvió
   `MSB3027/MSB3021` porque el `.dll` estaba bloqueado por el proceso **PID 19876**
   (`PVZ2 PC Native Launcher`). No se cerró el proceso del usuario; se publicó en carpeta nueva.

### 2.2 Paquete consolidado

Todo el contenido de trabajo queda reunido bajo `PRUEBAS_USUARIO_PVZ2PC`:

```
PRUEBAS_USUARIO_PVZ2PC/
  Abrir_Launcher.bat          <- abre la versión más reciente (0.2.1)
  Probar_Todo.bat             <- verificaciones del paquete
  Registrar_Actividad.bat
  LEEME_PRIMERO.md            <- guía + estado
  MANIFIESTO_SHA256.txt       <- hashes de los artefactos principales
  Launcher_0.2.1/             <- launcher NUEVO autocontenido (141 MB)
  Launcher/                   <- launcher anterior (se conserva)
  Runtime/                    <- pvz2native.exe + z.dll actuales + historial M0.8.x
  Herramientas/               <- xref.py, inspect_game_package.py, mod_manager.py, project-log.ps1
  Documentos/                 <- README, ROADMAP, IMPLEMENTATION_LOG, TEST_REPORT, AGENTS,
                                 ARCHITECTURE_DECISIONS, PROJECT_SPEC, LEER IMPORTANTE, ESTADO_ACTUAL
  Informes/                   <- 131 informes, incluido este
  Compiladores/, Pruebas/, SourceBackups/
```

No se copian APK, OBB, `.so` ni recursos de EA/PopCap: siguen fuera del paquete y fuera de Git.
El almacén de versiones del launcher continúa en `%LOCALAPPDATA%\PVZ2PCNative\GameVersions`.

### 2.3 Correcciones de método (M0.8.19)

Se retiraron dos afirmaciones de M0.8.18 que no se sostenían:

| Afirmación retirada | Por qué era falsa |
|---|---|
| "El slot `0x02a9a794` tiene un único escritor: `0x023328bc`" | El mismo comando `stores` devuelve **282** impactos; la cifra "2" salió de leer un `tail` truncado |
| "Ese publicador publica el objeto y llama a su virtual `+8`" | El cuerpo es Thumb (100 % de decodificación frente a 1 % en ARM) y en `0x02332cac` hace `movs r0,#0` → `str r0,[r5,#0x1c]` → `beq` **siempre tomado**: el `ldr`/`blx` posterior es inalcanzable |

Y una tercera, de interpretación:

| Afirmación retirada | Por qué era falsa |
|---|---|
| "Hay 4 NULL CALL por frame" | `dynarmic_config.cpp:578-579` los deduplica con un `static std::set` sobre `(pc<<32)\|lr`: se imprimen **una vez por proceso**. Son registros de arranque |

---

## 3. Evidencia técnica del estado del juego

### 3.1 Binario analizado

| Dato | Valor |
|---|---|
| Fichero | `libPVZ2.so` (ROW 13.5.2, ARM32) |
| SHA-256 | `d76027827c303063a7a704c3bdfd97a2c9169dc2e4ad003ef43861b6f6a280af` |
| Tamaño | 43.997.528 bytes |
| Perfil | `13.5.2-row-arm32`, `onDrawFrame` en `0x02167bbc` (verificado) |
| Layout | `.text` `0x007467e0`+`0x02150534`; `.bss` `0x029fce70`; `.rel.dyn` `0x000abed0..0x002bd5a0` |

### 3.2 El "publicador" del slot, leído instrucción a instrucción

```
0x023328bc  push  {r4, r5, r6, r7, lr}      ; inicio real según .ARM.exidx
0x023328be  add   r7, sp, #0xc
0x023328c0  push.w {r8, sb, sl, fp}
0x023328c6  mov   sb, r0
0x023328ca  mov   r5, r1
0x023328c8  ldr   r0, [pc, #0x390]          ; 0x00767e90
0x023328cc  add   r0, pc                    ; -> 0x02a9a778
...
0x02332cac  movs  r0, #0
0x02332cae  mov   r5, fp                    ; fp = 0x02a9a778
0x02332cb0  cmp   r0, #0
0x02332cb2  str   r0, [r5, #0x1c]           ; escribe 0 en 0x02a9a794
0x02332cb4  beq   0x02332d74                ; siempre tomado
0x02332cb6  ldr   r1, [r0]                  ; inalcanzable
0x02332cba  blx   r1                        ; inalcanzable
```

Conclusiones válidas (lectura directa, no escáner):

* la función mide **1516 bytes** (`0x023328bc..0x02332ea8`, entrada 72146 de `.ARM.exidx`);
* decodifica **100 %** en Thumb y **1 %** en ARM: es Thumb;
* el store **escribe un cero conocido**, no un objeto;
* el `blx` que durante sesiones se describió como "llamada virtual" es código muerto.

Y un negativo que sí es robusto (scan de bytes, independiente del modo): la dirección
`0x023328bc` **no aparece como palabra de 32 bits en ningún punto del fichero** — ni con bit
Thumb (`0x023328bd`) ni desplazada — y **no está en `.dynsym`**. No hay tabla de punteros ni
símbolo exportado que la alcance por nombre.

### 3.3 Los NULL CALL

* Deduplicados globalmente (`static std::set`, `(pc<<32)|lr`): una impresión por proceso.
* `lr=0x02434271` cae en `0x02434238..0x024342d0`, que `.dynsym` identifica como
  `_ZN2EA6Nimble4Json5Value8CZStringC2ERKS3_` — el *copy constructor* de
  `EA::Nimble::Json::Value::CZString` (152 bytes, tamaño exacto). No es código del bucle de frames.
* Por tanto, atribuir el fallo del frame 1 a esos NULL CALL no está justificado con esta vía.

### 3.4 El defecto de la herramienta

`tools/elf/xref.py` crea los decodificadores con `CS_MODE_THUMB` fijo en `stores`, `callers`,
`scan` y `dwords` (líneas 344, 435, 540, 585). Solo el modo `fn` acepta `--arm`.

Censo medido sobre `.ARM.exidx`:

| Modo | Funciones | Bytes |
|---|---|---|
| ARM | **44.465** | 9.527.184 (87 %) |
| Thumb | 8.245 | ~1,4 MB (13 %) |
| No decodificables en ningún modo | 25.825 | — |

Consecuencia: cualquier función ARM se lee como Thumb. "0 ramas hacia X" y los recuentos de
`stores` **no prueban nada** mientras esto no se corrija. Además:

| Método | Resultado | Veredicto |
|---|---|---|
| `xref.py stores` (Thumb fijo) | 282 impactos | no fiable |
| recuento citado en M0.8.18 | 2 | no fiable (salida truncada) |
| reescaneo con modo por función | 0 | no fiable (falta `add rD, pc` de 2 operandos) |

### 3.5 Medidas de ejecución válidas

Para el EXE `ab2cc61f0ddf291e6ce4417fbbe3fb84bbde9c9b2ee1de43757701da4aed5204`:

| Prueba | Resultado |
|---|---|
| `--help` | exit 0 |
| normal, 120 s | 4.428 frames, 4 NULL CALL, 3 `[stuck]`, slot `[0x02b9a794]=0` |
| flat, 90 s | 1.620 frames, 4 NULL CALL |
| régimen | `27 imports, 5 jni, ticks_used=5261763` idéntico en todos los frames |
| frame 1 | no retorna normalmente: `sp=0x15fffd78` vs `0x16000000` (162 palabras) |

---

## 4. Inventario y hashes

`MANIFIESTO_SHA256.txt` en la raíz del paquete:

| Artefacto | SHA-256 |
|---|---|
| `Launcher_0.2.1/PVZ2 PC Native Launcher.exe` | `32bfb095ccbd94b9bb6ce5f01ec6f7212785bb5b3930a9d5aee5b0766d3a1c70` |
| `Runtime/pvz2native.exe` | `96737055148394b78b33f8f6324ed701c26a5c8d01013b497dcb7bb70d6e1172` |
| `Runtime/z.dll` | `4d6914f00fdd8ddd3220a3795406e9e5a03c5adaf1789ac650baa8a2c5a5c9ce` |
| `Herramientas/xref.py` | `f5c80ebb99c73415e6cbfaff9726d1fe952dd00d8a1cebbd0a3dda57f6c09eee` |

Tamaños: paquete 376 MB; launcher 0.2.1 141 MB. Disco C: 14 GB libres (99 % usado).

---

## 5. Cómo usarlo (y qué esperar)

1. Doble clic en `Abrir_Launcher.bat` → abre `Launcher_0.2.1`.
2. El launcher arranca con el perfil activo y la lista de versiones ya importada.
3. "JUGAR" lanza el runtime con la configuración del perfil. **Espera una ventana que no llega
   al menú.** Es el comportamiento conocido, no un fallo del launcher.
4. `Probar_Todo.bat` ejecuta las verificaciones del paquete.

**Verificación del launcher en esta sesión:** compilación y publicación (exit 0) y lectura de la
versión del PE (`0.2.1.0`). **No se ha abierto la ventana nueva para inspección visual** porque
había una instancia del usuario activa (PID 19876); la comprobación visual queda pendiente.

---

## 6. Lo que NO está verificado

* Menú principal, partida, controles, audio y guardado reales.
* Que la ventana del juego muestre imagen correcta (histórico: ventana negra; los informes
  M0.8.8–M0.8.10 documentan la investigación de shader).
* El runtime copiado al paquete es la build de las 22:39 generada por otra sesión de trabajo y
  **no ha sido probado por esta sesión**. El EXE con medidas válidas es `ab2cc61f…`, conservado
  en `Runtime/M0818/`.
* El launcher 0.2.1: no verificado visualmente (ver arriba).
* Aislamiento real de guardado por perfil; montaje de overlays de mods; ARM64.

---

## 7. Riesgos y conflictos abiertos

1. **Edición concurrente.** `pvz2native/src/engine/lifecycle.cpp` fue modificado por otra sesión
   a las 22:30 y 22:38, y hay 3–4 procesos `MSBuild` activos. El árbol actual llama a
   `0x00746878` con el argumento `0x00298e10` desde `session.cpp:220`.
2. **Esa premisa es falsa.** `0x00298e10` está dentro de `.rel.dyn` (`.rel.dyn` =
   `0x000abed0..0x002bd5a0`); la entrada en esa dirección es
   `r_offset=0x029e1390, type=0x17` (`R_ARM_RELATIVE`). El `r_offset=0x029e160c` que cita el
   comentario aparece en `0x00298e68`, que es la entrada **11** (no la 22), y su addend es
   `0x02a9a784`, no `0x02a9a794`.
3. **No se ha revertido** esa edición para no destruir trabajo en curso. Debe reconciliarse
   cuando la otra sesión termine.
4. **Disco:** C: al 99 %. Cualquier build adicional debe vigilar el espacio.

---

## 8. Próximos pasos, en orden

1. **Un solo escáner fiable** en `xref.py`: modo por función verificado contra `.ARM.exidx`,
   propagación de `add rD, pc` en sus dos formas, lectura de la salida completa (sin `tail`) y
   prueba de regresión con el tramo `0x02332cb2` como caso conocido.
2. Con ese escáner, **reidentificar el escritor real de `0x02a9a794`**. Hasta entonces, ninguna
   afirmación de alcanzabilidad es defendible.
3. **Reconciliar** `lifecycle.cpp` (retirar la llamada fabricada a `0x00746878`) y repetir el A/B
   en perfil aislado.
4. **Explicar la desviación de pila del frame 1** (162 palabras) con el escáner corregido, sin
   atribuirla a los NULL CALL de arranque.
5. Menú, partida, controles, audio y persistencia. Solo entonces la versión 1.0.0.

---

## 9. Índice de evidencia

* `Informes/INFORME_M0818_OWNERSHIP_SLOT_20261108.md` — ciclo del slot, con las correcciones
  M0.8.19 y el punto 7 sobre los recuentos no fiables.
* `Informes/ESTADO_ACTUAL.md` — estado y corrección vigentes.
* `Documentos/TEST_REPORT.md`, `Documentos/IMPLEMENTATION_LOG.md` — comandos y resultados.
* `Documentos/ROADMAP.md` — casillas abiertas y cerradas.
* `Runtime/M0818/` — EXE probado, configs y logs `normal.*` / `flat.*`.
* `MANIFIESTO_SHA256.txt` — hashes de los artefactos del paquete.

---

## 10. Conclusión

El paquete 0.2.1 está consolidado, el launcher es más robusto y encuentra su runtime sin
intervención, y el registro documental es ahora honesto sobre lo que se sabe y lo que no.

El juego sigue **NO JUGABLE**. Y el motivo de fondo ya no es una hipótesis sobre un constructor:
es que la herramienta de análisis decodificaba el 87 % del código en el modo equivocado, lo que
invalidaba las conclusiones que se estaban usando para decidir el siguiente paso. Arreglar el
instrumento es, hoy, el camino más corto hacia el menú.
