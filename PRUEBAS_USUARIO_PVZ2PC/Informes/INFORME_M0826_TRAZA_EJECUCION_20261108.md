# Informe M0.8.26 — Traza de ejecución del inicializador del motor

**Fecha:** 2026-11-08 23:35
**Binario probado:** `build-win64/pvz2native/Release/pvz2native.exe` (7.350.784 bytes,
SHA-256 prefijo `edac5c478485b8594d65244ed4a8bfb7`), copia en
`PRUEBAS_USUARIO_PVZ2PC/Runtime/M0818/pvz2native.exe`.
**Perfil:** `config.normal.ini`, 150 s (`timeout`), 25.554 líneas de log.
**Veredicto:** el juego sigue **NO JUGABLE**. Pero la pregunta que bloqueaba el diagnóstico
desde M0.8.18 tiene por fin respuesta medida, no inferida.

---

## 1. La pregunta que había que cerrar

En M0.8.18 se concluyó —sin traza— que el objeto global `0x02a9a778` «no se publicaba» y que
`0x023328bc` no se ejecutaba. Esa conclusión se apoyaba en que el slot `+0x1c` valía 0. El
problema lógico: **la propia función escribe 0 en `+0x1c`** en su rama de salida temprana
(`0x02332cb2: str r0,[r5,#0x1c]` con `r0=0`). Por tanto `+0x1c == 0` no distingue

- «la función nunca corrió», de
- «la función corrió y tomó la rama cero».

Cualquier conclusión basada en ese campo era ambigua. Éste es el defecto que arregla M0.8.26.

## 2. El discriminador elegido (y por qué es válido)

Del censo de stores de la función (`tools/elf/scan_auto.py ... stores`, ver
`tools/elf/logs/scan_auto_m0819.log`), los 18 dwords del objeto reciben exactamente estos
valores:

| campo | store | valor |
|-------|-------|-------|
| `+0x08` | `0x02332a40` / `0x02332b08` | `0x10` / `0` |
| `+0x18` | `0x02332c28` | `0x10` |
| `+0x1c` | `0x02332cb2` / `0x02332d02` | `0` / puntero base |
| **`+0x20`** | **`0x023329fc`** | **`0x10` (único store, sin rama cero)** |
| `+0x28` | `0x02332a68` / `0x02332ba0` | `0x10` / `0` |
| `+0x2c` | `0x02332ac2` / `0x02332c0e` | `0x10` / `0` |
| `+0x30` | `0x02332b86` / `0x02332ca6` | `0x10` / `0` |
| `+0x34` | `0x02332bf4` / `0x02332ccc` | `0x10` / `0` |
| `+0x38` | `0x02332c8c` | `0x10` |
| **`+0x44`** | **`0x02332af0`** | **`0x0233410b` (puntero de código, sin rama cero)** |

`+0x20` se escribe `0x10` una sola vez en toda la función y **ningún** store de la función
escribe 0 ahí. `+0x44` recibe además un puntero de código. Son huellas de escritura única: si
valen 0, la función no alcanzó esas instrucciones. No hace falta adivinar nada.

## 3. Qué se cambió

`pvz2native/src/diagnostics/guest_probe.cpp`, bloque `[gate-candidate]` (ya existente para
13.5.2): además del slot `0x2a9a794`, vuelca los 18 dwords de `0x2a9a778..0x2a9a7bf` y
clasifica `+0x20` y `+0x44`. **Solo lectura**: `rd32()` con comprobación de límites, ninguna
escritura, ningún cambio de registros ni de PC. Seis puntos de control por ejecución
(antes/después de `WillFinishLaunching`, `LifecycleObserver`, `WillBecomeForeground`,
`Notify*`, `DidBecomeActive` y tras los primeros frames).

## 4. Resultado medido

Literal del log, idéntico en los seis puntos:

```
[gate-candidate] ... 0x02b9a778 +0x00: 00000000 00000000 00000000 00000000 00000000 00000000
[gate-candidate] ... 0x02b9a778 +0x18: 00000000 032b20b0 00000000 00000000 00000000 00000000
[gate-candidate] ... 0x02b9a778 +0x30: 00000000 00000000 00000000 00000000 00000000 00000000
[gate-candidate] ... +0x20=00000000 (0x023328bc NEVER reached 0x023329fc)  +0x44=00000000
```

1. **`0x023328bc` no se ejecuta nunca** durante todo el arranque, ni siquiera tras 7.245
   frames. Queda refutada por medición la duda que quedaba abierta.
2. El objeto `0x02a9a778` sólo tiene `+0x1c = 0x032b20b0`, y ese valor es **exactamente** el
   que escribe a mano `run_async_io_driver_init` en `lifecycle.cpp`. Es decir: **el único
   escritor de ese objeto es nuestro código de host**; el motor no lo toca.
3. El global del driver, `0x02b9a798`, sigue **NULL** en todos los puntos.
4. `createNativeApplicationLifecycleObserver` halta con excepción 0 en `pc=0x02a9c8c0`,
   `lr=0x02bb0117`; `onSurfaceCreated` halta en `pc=0x007e8b64`, `lr=0x02267948`. Ambos PC
   caen en datos (`.data.rel.ro`) ejecutados como código: es la firma de un objeto que no
   existe y cuya vtable se lee de ceros. Son consecuencia, no causa.
5. Los 7.245 frames salen con `ticks_used=5`, `import_calls=0`, `jni_calls=0`: `onDrawFrame`
   no drena ningún mensaje porque no hay app que los produzca.

## 5. Qué cambia respecto a la corrida anterior

| métrica | antes (`normal.stdout.log`) | ahora (`normal_m0826.stdout.log`) |
|---|---|---|
| máximo de ticks en una llamada | 1.916.915.057 | 7.210 |
| `NULL CALL` registrados | 4 | 1 |
| líneas de log | 13.065 | 25.554 |
| frames | ~1.6k, con void-walks de 645 M ticks | 7.245, todos 5 ticks |

La publicación manual del `file_driver` **sí** elimina los saltos al vacío (el motor ya no
recorre memoria a cero hasta la tabla de trampolines). Es una mejora real de estabilidad, pero
**no** es la solución: sin `app` ni driver global, el bucle de frames es un no-op perfecto.
Queda registrada como estado fabricado por el host que debe desaparecer cuando la cadena real
sea alcanzable; hoy es lo único que evita los void-walks.

## 6. Por qué no se puede «arreglar» escribiendo más slots

La cadena estática termina en una tabla de `.data.rel.ro` (`0x0299b9bc…`, entrada
`0x0218d828 → 0x023328bc`, con `0x0299b9b8 → 0x0299ba28` vía `R_ARM_RELATIVE`). Cero
materializaciones de esa tabla en código: se invoca por puntero desde un objeto que nunca se
construye. Escribir el resultado de esa cadena a mano sería inventar el estado, que es
exactamente lo que prohíben las reglas del proyecto y lo que la evidencia de arriba demuestra
que no funciona (5 ticks por frame tras hacerlo).

## 7. Siguiente paso concreto

1. Localizar quién **debería** invocar la tabla `0x0299b9bc`: es una tabla de plugin/framework
   registrada por una llamada Java que el runtime no engancha. La vía es instrumentar la tabla
   de hooks JNI (`jni_env.cpp`, `hook_table()`) para registrar las clases/métodos que el motor
   pide durante `WillFinishLaunching` y ver cuál devuelve 0 sin que nos enteremos.
2. Sólo con el `app` construido tiene sentido tocar `createNativeApplicationLifecycleObserver`
   y `onSurfaceCreated`; hoy su fallo es síntoma.
3. `Native_applicationWillFinishLaunching` (ELF `0x0216096c`) es un envoltorio de cola: 0
   stores en `0x216096c:0x216156c`, así que el global del `app` no se localiza por ahí y
   `symbols.cpp` sigue con `.app = 0` (correcto: no inventar la dirección).

## 8. Reproducibilidad

```
MSBuild.exe build-win64/PvZ-2-RE.sln -p:Configuration=Release -p:Platform=x64 -m -v:m -nologo
# exit 0, 7.350.784 bytes
cd PRUEBAS_USUARIO_PVZ2PC/Runtime/M0818
timeout 150 ./pvz2native.exe --config config.normal.ini > normal_m0826.stdout.log 2>&1
grep -m 6 "gate-candidate" normal_m0826.stdout.log
grep "driver=\[0x02b9a798\]" normal_m0826.stdout.log
grep -c "NULL CALL" normal_m0826.stdout.log
```

Incidente: el primer enlace falló con `LNK1104` porque un proceso previo retenía el `.exe`
(PID 41320, ruta dentro de `build-win64`). Se cerró sólo ese proceso; no se tocó ninguna otra
instancia.

## 9. Estado

- **NO JUGABLE**: sin menú, sin partida, sin audio, sin input útil.
- Lo que sí está probado: ELF cargado (11.767 símbolos, 482 imports, 1.202 `init_array`),
  `JNI_OnLoad` de `libNimble.so` y `libPVZ2.so`, `GameAppInitialize` (7.210 ticks, 123
  imports), superficie 960x540 con `glClear` real (centro `15,18,25,255`), y un bucle de
  frames estable que no crashea.
- Lo que falta: que el motor construya su `LawnApp`, y con ella el `AndroidAppDriver`.

---

## 10. Actualización M0.8.27 — el punto exacto del salto a NULL

Con el volcado ampliado a 0x100 bytes se lee la identidad completa del `JavaMethod` que el motor
intentaba invocar:

```
com/popcap/SexyAppFramework/AndroidNotification.<init>()V
com/popcap/SexyAppFramework/AndroidNotification.deleteNotificationChannel(Ljava/lang/String;)V
Uninitialized Java Method
```

El fallo ocurre en `ELF VA 0x021a560c`, con `r5=0x00007000` = `kJniEnvPtrAddr` (el JNIEnv falso).
Secuencia ARM:

```
0x021a55fc  ldr  r0, [r7]
0x021a5600  ldr  r1, [r0, #0x34]
0x021a5604  mov  r0, r7
0x021a5608  blx  r1          ; r1 == 0
0x021a560c  ldr  r1, [pc, #0x70]   <-- lr del fallo
```

Es una llamada virtual a través del slot `+0x34` de un objeto. La tabla del JNIEnv falso tiene
los 236 slots con stub, así que **no** es un hueco de nuestra implementación JNI.

Registro de honestidad: el dump muestra `r7=0` y `r2=0x032b3240` a la vez, lo que es
incompatible con ejecutar `ldr r0,[r7]` sin abortar antes en `0x021a55fc`. Por eso este informe
no afirma qué slot es: hace falta capturar el estado en el punto exacto.

## 11. Actualización M0.8.28 — el puente AndroidNotification no era la causa

Se añadieron `AndroidNotification.<init>` y `deleteNotificationChannel` como no-ops (ambos
`void`; es el valor por defecto correcto de Java y no fabrica objetos). Compilado (exit 0) y
ejecutado 45 s: el NULL CALL, el `sp` del halt (0x15fffe50), el driver NULL y el histograma de
ticks son **idénticos**. Hipótesis refutada y registrada; el hook se conserva por paridad con la
capa Java real.

Consecuencia para el siguiente intento: el fallo no está en qué métodos Java ofrecemos, sino en
el objeto que el motor usa como receptor de la llamada virtual — llega nulo desde su propio
código, antes de tocar JNI.
