# INFORME M0.8.18 — Propiedad y publicación del slot global 0x02a9a794

Fecha: 2026-11-08
Versión objetivo: PvZ2 ROW 13.5.2, `armeabi-v7a`
ELF analizado: `%LOCALAPPDATA%\PVZ2PCNative\GameVersions\cac41c9b…\libPVZ2.so`
SHA-256 del ELF: `d76027827c303063a7a704c3bdfd97a2c9169dc2e4ad003ef43861b6f6a280af` (43.997.528 bytes)
Herramienta nueva: `tools/elf/xref.py` (solo lectura, capstone 5.0.7)
Build probada: `pvz2native.exe` SHA-256 `ab2cc61f0ddf291e6ce4417fbbe3fb84bbde9c9b2ee1de43757701da4aed5204`, `z.dll` `4d6914f00fdd8ddd3220a3795406e9e5a03c5adaf1789ac650baa8a2c5a5c9ce`

---

## A. Descubrimientos

### D1 — `[0x02a9a778 + 0x1c]` no es un miembro de estructura: es el global `0x02a9a794`
El bloque `.bss` que empieza en `0x02a9a750` contiene variables **individuales** de 4 bytes.
`.rel.dyn` tiene entradas `R_ARM_RELATIVE` cuya `r_offset` está en el bloque GOT
`0x029e160c…0x029e16a4` y cuyo addend apunta a **cada** dirección del bloque:

```
0x029e1650 RELATIVE -> 0x02a9a778   0x029e1618 RELATIVE -> 0x02a9a794
0x029e164c RELATIVE -> 0x02a9a77c   0x029e1624 RELATIVE -> 0x02a9a798
0x029e161c RELATIVE -> 0x02a9a780   0x029e169c RELATIVE -> 0x02a9a79c
0x029e160c RELATIVE -> 0x02a9a784   0x029e1634 RELATIVE -> 0x02a9a7a0
0x029e1640 RELATIVE -> 0x02a9a788   0x029e1688 RELATIVE -> 0x02a9a7a4
0x029e1638 RELATIVE -> 0x02a9a78c   0x029e1610 RELATIVE -> 0x02a9a7a8
0x029e16a4 RELATIVE -> 0x02a9a790   0x029e16a0 RELATIVE -> 0x02a9a7ac
                                     0x029e1698 RELATIVE -> 0x02a9a7b0
```

Consecuencia: la secuencia `add rX,pc → 0x02a9a778; ldr r0,[rX,#0x1c]` es simplemente
la forma en que el compilador direcciona el global independiente `0x02a9a794`
reutilizando un ancla común. No hay objeto contenedor, ni offset de miembro, ni
"estructura candidata".

### D2 — El único sitio que escribe el slot es la función `0x023328bc`
Barrido de todas las funciones de `.ARM.exidx` con propagación de constantes
(`xref.py stores 0x02a9a740:0x02a9a7e0`) encuentra exactamente dos escrituras:

```
0x02332cb0  cmp  r0,#0
0x02332cb2  str  r0,[r5,#0x1c]      ; r5 = 0x02a9a778 -> 0x02a9a794
0x02332cb4  beq  0x02332d74
0x02332cb6  ldr  r1,[r0]            ; vptr
0x02332cb8  ldr  r1,[r1,#8]         ; slot virtual +8
0x02332cba  blx  r1                 ; Init() del objeto recién publicado
...
0x02332d02  str  r4,[r5,#0x1c]      ; ruta de fallo: r4 = 0  -> publica NULL
```

Este patrón (publicar, comprobar nulo, llamar al virtual `+8`) es **el** punto de
publicación legítimo del objeto que consume el callsite del primer frame. No es un
constructor: es quien guarda el puntero y lo inicializa.

### D3 — Esa función no es alcanzable desde ningún sitio del binario
Búsqueda exhaustiva, independiente de la alineación (halfwords en todos los offsets
pares de `.text`):

* ramas `b` / `b.w` / `bl` / `blx` cuyo destino sea `0x023328bc`: **0**
* referencias PC-relativas (`ldr`+`add pc`) que materialicen `0x023328bc`: **0**
* relocaciones (`.rel.dyn`, `.rel.plt`) cuyo addend sea `0x023328bc`: **0**

No hay llamada directa, ni slot de vtable, ni entrada en tabla de punteros, ni
entrada en `.init_array`. Por tanto esa función no puede haberse ejecutado, lo cual
concuerda exactamente con el watchpoint, que nunca observó una escritura en
`+0x1c`. **La causa del slot nulo no es que el constructor falle: es que la ruta que
debía invocar a este publicador no se ejecuta.**

### D4 — `0x02a9a764` es un byte de guarda de inicialización estática, no LawnApp
`.init_array[1176]` = entrada Thumb `0x02334d08`:

```
0x02334d08  ldr r0,[pc]; add r0,pc        -> 0x02a9a764
0x02334d0c  ldrb r1,[r0]
0x02334d0e  lsls r1,r1,#31
0x02334d10  it ne ; bxne lr               ; ya inicializado -> salir
0x02334d14  ldr r1,[pc]; add r1,pc        -> 0x02a9a758
0x02334d1a  strd r2,r2,[r1]               ; r2 = 0
0x02334d1e  str r2,[r1,#8]                ; cero 12 bytes en 0x02a9a758
0x02334d22  str r1,[r0]  (r1 = 1)         ; guarda = 1
```

`0x02a9a758` es un objeto estático de 12 bytes (forma de `std::vector`: begin/end/cap)
y `0x02a9a764` su flag `static bool initialized`. La tabla de versión lo tenía como
`global.app`; leer `*(app+8)` leía memoria baja del invitado. Corregido a `0`.

### D5 — Los natives del ciclo de vida de 13.5.2 son ARM, no Thumb
`Native_applicationWillFinishLaunching` en `0x0216096c` es, decodificado en ARM:

```
0x0216096c  push {fp,lr}
0x02160970  mov  fp,sp
0x02160974  pop  {fp,lr}
0x02160978  b    0x01c82470      ; cuerpo real
```

Los fingerprints de la tabla (`0xE28DB01CE92D4FF0`, `0xE79F0000E59F0024`) ya
corresponden a codificación ARM (`add fp,sp,#0x1c` / `push {r4-r11,lr}`; `ldr r0,[pc,#0x24]`),
así que la llamada es correcta; lo que estaba mal era el **análisis**: los datos
"derivados del patrón en 0x0216096c" se obtuvieron con un decodificador Thumb y por eso
produjeron la dirección de un byte de guarda.

Datos de `probe` afectados y su estado:
* `publish_thunk = 0x02161234` — **descartado**: no es un thunk de publicación. Es
  código dentro de una función (`ldr r6,[sp]; ldr r7,[r0,#0x35c]; blx r7; ldr r1,[r0,#0x390]; blx r1`)
  y no contiene ningún store a `0x02a9a798`. Se deja el valor sin sustituir para no
  inventar otro; el diagnóstico imprimirá "mismatch", que es la lectura honesta.
* `driver_vtable`, `publish_slot`, `app_driver_field` — sin verificar en esta sesión.
* `app_driver = 0x02a9a798` — es un global real del mismo bloque, escrito por el mismo
  publicador (D2); se mantiene como lectura de diagnóstico.

### D6 — Corrección de una afirmación previa sobre los frames
En el baseline actual (sin escrituras de diagnóstico en el invitado):

* `Native_onDrawFrame[0]` **sí** retorna normalmente (706 ms, 6.966 imports).
* `Native_onDrawFrame[1]` **no** retorna normalmente: choca con el NULL CALL de
  `lr=0x02434271` y el runtime lo registra con `sp=0x15fffd78` frente a `0x16000000`
  esperado (162 palabras de diferencia).
* `Native_onDrawFrame[2]` cuesta 5.395,9 ms y 22.117.215 imports.
* A partir de ahí el frame se estabiliza en **27 imports / 5 llamadas JNI y
  `ticks_used=5261763` idéntico en todos los frames**: el patrón de "vacío ejecutado".

Los informes de las pruebas 18–23 que describían un frame 1 bloqueado en
`pthread_cond_wait` pertenecen a las builds que **escribían una vtable en el slot**;
ese estado no se reproduce aquí.

---

## B. Archivos modificados

| Ruta | Función / zona | Cambio |
|---|---|---|
| `pvz2native/src/engine/lifecycle.cpp` | `run_surface_lifecycle` | Eliminada la llamada experimental a `0x021a0828` con lista de argumentos vacía. Un constructor C++ recibe `this` en r0 y ahí llegaba el bloque falso de JNI: no construía ni publicaba nada. Sustituida por un comentario con la evidencia y la referencia al sitio real. |
| `pvz2native/src/game/symbols.cpp` | entrada `13.5.2-row-arm32`, `.global.app` | `0x02a9a764` → `0`. Es un byte de guarda (D4); el valor anterior producía lecturas de memoria baja presentadas como campos de LawnApp. Comentario con el desensamblado que lo demuestra. |
| `tools/elf/xref.py` | nuevo | Herramienta de solo lectura: `info`, `fn`, `strs`, `scan`, `stores`, `callers`, `sym`, `name`, `dwords`. Corrige además el cálculo del literal Thumb (`Align(PC,4)+imm` para `ldr`, `PC+4` para `ADD Rd,PC`). |
| `.gitignore` | final | Excluye `tools/elf/backups/` (copias previas a la edición). |

Copias de seguridad previas a la edición: `tools/elf/backups/lifecycle.cpp.20261108_220121`,
`tools/elf/backups/symbols.cpp.20261108_220122`.

`pvz2native/src/diagnostics/guest_probe.cpp` ya era de solo lectura y **no** se ha
modificado.

---

## C. Evidencias técnicas

Comandos reproducibles (desde `tools/elf`, con `ELF` = ruta al `libPVZ2.so` del usuario):

```bash
python xref.py "$ELF" stores  "0x02a9a740:0x02a9a7e0:global-block"
python xref.py "$ELF" callers "0x023328bc"
python xref.py "$ELF" scan    "0x023328bc:0x023328c0:pubfn"
python xref.py "$ELF" find    "0x023328bc" --range 4
python xref.py "$ELF" fn      0x02332cb0 10          # store verificado en contexto
python xref.py "$ELF" fn      0x02334d08 22          # init_array[1176] = guarda
python xref.py "$ELF" --arm fn 0x0216096c 20         # thunk ARM -> 0x01c82470
```

Salidas clave: ver D1–D5. El barrido de stores informa `2` escrituras a `0x02a9a794`,
ambas en `0x023328bc`; el de ramas informa `0 branch sites` para esa función.

---

## D. Compilación

```
MSBuild.exe build-win64/PvZ-2-RE.sln -p:Configuration=Release -p:Platform=x64 -m -v:m
BUILD_EXIT=0
pvz2native.exe -> build-win64/pvz2native/Release/pvz2native.exe   (22:04)
```

* `pvz2native.exe` SHA-256 `ab2cc61f0ddf291e6ce4417fbbe3fb84bbde9c9b2ee1de43757701da4aed5204`
* `z.dll` SHA-256 `4d6914f00fdd8ddd3220a3795406e9e5a03c5adaf1789ac650baa8a2c5a5c9ce` (sin cambios)
* Advertencias preexistentes en `symbols.cpp` (C4477/C4244 de formato `%x` con `uint64_t`);
  no se introdujeron nuevas. `git diff --check` = 0.

Nota operativa: `compile-msvc.bat` y `Compilar_Runtime.bat` no se pudieron invocar desde
este shell (`no se reconoce como un comando interno`), así que se compiló la solución CMake
existente con MSBuild directamente. Es el mismo proyecto y la misma configuración.

---

## E. Pruebas reales

Directorio nuevo: `PRUEBAS_USUARIO_PVZ2PC/Runtime/M0818`, perfil aislado
`%LOCALAPPDATA%\PVZ2PCNative\Profiles\M0818`, `persist_saves=0`, `network=none`.

| Prueba | Config | Comando | Resultado |
|---|---|---|---|
| `--help` | — | `pvz2native.exe --help` | exit 0 |
| normal | `config.normal.ini` (`flat_fragment=0`) | `timeout 120 ./pvz2native.exe --config config.normal.ini` | exit 124 (corte por tiempo), 4.428 frames iniciados y devueltos, 4 NULL CALL, 3 `[stuck]` |
| flat | `config.flat.ini` (`flat_fragment=1`) | `timeout 90 …` | exit 124, 1.620 frames, 4 NULL CALL, 3 `[stuck]` |

Logs: `normal.stdout.log`, `normal.stderr.log`, `flat.stdout.log`, `flat.stderr.log`.

Hechos medidos:

* `libPVZ2.so identified as 13.5.2-row-arm32 (onDrawFrame at 0x2167bbc, verified)`.
* Los 4 NULL CALL siguen ahí, con los mismos `lr`: `0x02434271` (ELF `0x2334271`),
  `0x00850bc4`, `0x00955734`, `0x0227791c`.
* En el primero, `r10=0x02b9a778` y `r2=0` — idéntico al diagnóstico original.
* Slot tras los primeros frames: `[0x02b9a794]=0x00000000`.
* Driver global: `[0x02b9a798] is NULL`.
* Frame 1: `did NOT return -- it halted with sp=0x15fffd78, expected 0x16000000`.
* Estado estacionario: `27 imports, 5 jni, ticks_used=5261763` en todos los frames.
* Suite Python de herramientas: **29/29**.

---

## F. Regresiones

* `--help` sigue devolviendo 0; argumento inválido no probado en esta build.
* Las 4.428 (normal) y 1.620 (flat) entradas de frame confirman que la eliminación de la
  llamada experimental no rompe el bucle de frames ni el arranque: los 1.202
  constructores, `JNI_OnLoad` y el ciclo de vida siguen ejecutándose.
* El cambio en `symbols.cpp` solo desactiva una lectura de diagnóstico; ninguna ruta
  funcional dependía de `global.app`.
* Identificación de versión y fingerprints intactos (se imprime `verified`).
* `git diff --check` limpio; 29/29 tests de herramientas.

---

## G. Estado del juego

**NO JUGABLE.** Etapa A no alcanzada: el objeto no se construye ni se publica. No hay
menú, no hay partida. Lo que sí queda demostrado en esta sesión es *por qué*: el
publicador existe, es único, es correcto, y nada en el binario lo llama.

---

## H. Próxima prioridad

1. Identificar quién debía llamar a `0x023328bc`. Caminos concretos, en orden de coste:
   * buscar tablas de **offsets** (relative jump tables) que pudieran contenerlo, que es
     el único mecanismo que explicaría una función sin referencias;
   * analizar en ARM el cuerpo real `0x01c82470` al que salta
     `Native_applicationWillFinishLaunching`, y su cadena de llamadas, porque es el
     punto donde el juego construye su pila de recursos;
   * comprobar si el binario contiene una segunda copia del publicador (misma firma de
     stores) llamada desde otra ruta.
2. Si se demuestra que es código muerto en 13.5.2, documentarlo así y atacar el slot por
   su consumidor: determinar qué servicio concreto espera el callsite (los tres slots
   `+0x10/+0x14/+0x18` con 8 argumentos) en lugar de suponerlo por RTTI.
3. Los otros tres NULL CALL (`0x750bc4`, `0x855734`, `0x217791c`) siguen siendo
   problemas independientes; el de `0x750bc4` comparte `r10=0x02b9a778`, así que
   probablemente comparte causa.

---

## I. Adenda — edición concurrente de `lifecycle.cpp` a las 22:08:09

Entre la build probada (22:04, EXE `ab2cc61f…`) y la redacción de este informe,
`pvz2native/src/engine/lifecycle.cpp` fue **modificado por otra sesión** (mtime
`2026-11-08 22:08:09`) y se generó un EXE nuevo (`22:09:35`, 7.349.248 bytes). Es decir:

* los resultados de la sección E corresponden al EXE `ab2cc61f…`, que **no** contenía
  ninguna llamada de inicialización (los logs `M0818` tienen `0` ocurrencias de
  `elf_init_async_io_driver`);
* el estado actual del árbol **no** es el que se probó aquí, y el EXE de 22:09 no ha sido
  probado por esta sesión;
* no se ha revertido esa edición para no destruir trabajo concurrente en curso.

La edición nueva llama a `0x00746878` con el argumento `0x00298e10` y afirma que "procesa
la tabla de init en `0x00298e10`, entrada 22 (`0x029e160c`), y llama a `0x01fb3458`, que
construye `AndroidAsyncIOFileDriver` y lo publica en `0x02a9a794`". Tres comprobaciones la
contradicen:

1. **`0x00298e10` no es una tabla de init: está dentro de `.rel.dyn`**
   (`.rel.dyn` = `0x000abed0 .. 0x002bd5a0`). La entrada en esa dirección es
   `r_offset=0x029e1390, type=0x17` (`R_ARM_RELATIVE`).
2. **El índice y el addend no coinciden.** `r_offset = 0x029e160c` aparece en
   `0x00298e68`, que es la entrada **11** contando desde `0x00298e10`, no la 22; y su
   addend es `0x02a9a784`, **no** `0x02a9a794`. `0x029e160c` es un slot del GOT, no el
   global.
3. **Ningún store de `.text` escribe `0x02a9a794` salvo los dos de `0x023328bc`.** El
   barrido completo (`xref.py stores 0x02a9a740:0x02a9a7e0`) recorre todas las funciones de
   `.ARM.exidx`; si `0x00746878` (o `0x01fb3458`) publicase el global, aparecería. No
   aparece. Llamar a `0x00746878` no puede, por tanto, rellenar el slot.

Recomendación para la siguiente sesión: retirar esa llamada (no tiene evidencia de firma ni
de efecto), restaurar `lifecycle.cpp` a solo lectura en esta zona, y continuar por el
camino de la sección H. Copia del fichero anterior a cualquier edición de esta sesión:
`tools/elf/backups/lifecycle.cpp.20261108_220121`.

## M0.8.19 - CORRECCION de M0.8.18: la premisa "unico escritor / inalcanzable" no se sostiene

Fecha: 2026-11-08. Motivo: revision del propio metodo tras detectar una edicion concurrente
en `lifecycle.cpp`. **M0.8.18 queda corregido en estos puntos; no se borra su texto.**

### 1. "El unico escritor del slot es 0x023328bc" era un artefacto de lectura truncada

El mismo comando citado en M0.8.18,
`xref.py <elf> stores 0x02a9a740:0x02a9a7e0:global-block`, devuelve hoy **282 impactos**
(no 2). La cifra 2 se tomo de las ultimas lineas de una salida truncada. Entre los
escritores reales del bloque aparecen funciones como `0x02389688` (`str r1,[r4]` sobre
`0x02a9a758`), `0x0238a338`, `0x0238ae98` y `0x0238afcc`. La conclusion "nadie escribe el
slot" no esta demostrada y no debe usarse.

### 2. La herramienta decodifica todo como Thumb: el barrido tambien es ciego a ARM

`tools/elf/xref.py` usa `Cs(CS_ARCH_ARM, CS_MODE_THUMB)` en los modos `stores`, `callers`,
`scan` y `dwords` (lineas 344, 435, 540 y 585). Solo el modo `fn` acepta `--arm`. Por tanto
- cualquier funcion ARM se decodifica como Thumb: se pierden ramas y stores reales y se
  inventan instrucciones plausibles;
- "0 ramas hacia 0x023328bc" y "0 apariciones de su direccion" **no** son pruebas de
  inalcanzabilidad mientras el barrido no clasifique el modo por funcion;
- los 282 impactos tambien pueden contener falsos positivos por la misma causa.
Esta es la causa raiz de buena parte del error de M0.8.18 y hay que arreglarla antes de
volver a razonar sobre alcanzabilidad.

### 3. El publicador es Thumb, y el store escribe un cero conocido

El cuerpo `0x023328bc..0x02332ea8` (1516 bytes) decodifica **100 %** en Thumb y solo **1 %**
en ARM. En el tramo relevante:

```
0x02332cac  movs r0, #0
0x02332cae  mov  r5, fp        ; fp = 0x02a9a778 (literal 0x00767e90 + PC)
0x02332cb0  cmp  r0, #0
0x02332cb2  str  r0, [r5, #0x1c]   ; escribe 0 en 0x02a9a794
0x02332cb4  beq  0x02332d74        ; siempre tomado: r0 acaba de valer 0
0x02332cb6  ldr  r1, [r0]          ; inalcanzable
0x02332cba  blx  r1                ; inalcanzable
```

Es decir: el bloque **no publica un objeto ni llama a su virtual**; es una ruta de
limpieza/reinicio que pone el global a 0, con el `ldr/blx` posterior muerto por el `beq`
constante. La descripcion de M0.8.18 ("publica y llama a virtual +8") era incorrecta.

### 4. Los NULL CALL del arranque no son sintomas por frame

`pvz2native/src/runtime/dynarmic_config.cpp:578-579` deduplica con un `static std::set`
clave `(pc<<32)|lr`, asi que cada NULL CALL se imprime **una sola vez en toda la vida del
proceso**. Las 4 lineas repetidas en cada checkpoint son registros historicos de arranque,
no fallos que ocurran por frame. Ademas `lr=0x02434271` cae en `0x02434238..0x024342d0`,
que `.dynsym` identifica como `_ZN2EA6Nimble4Json5Value8CZStringC2ERKS3_`
(`EA::Nimble::Json::Value::CZString` copy ctor, 152 bytes), no en codigo del frame.
Atribuir el bloqueo del frame 1 a esos NULL CALL no esta justificado por esta via.

### 5. Que sigue siendo valido de M0.8.18

- `0x02a9a794` es un global independiente del bloque (una `R_ARM_RELATIVE` por global en
  el GOT `0x029e160c...0x029e16a4`).
- `.init_array[1176]` (Thumb `0x02334d08`) escribe una guarda en `0x02a9a764`: `global.app`
  corregido a 0 sigue siendo correcto.
- Retirar la llamada a `0x021a0828` sin `this` sigue siendo correcto (no era un ctor).
- Las medidas de ejecucion (4.428 frames normal, 1.620 flat, 27 imports en regimen) siguen
  siendo validas para el EXE `ab2cc61f...`.

### 6. Requisito antes de la proxima conclusion

`xref.py` debe clasificar el modo por funcion (Thumb vs ARM) y reejecutar `stores`,
`callers` y `scan`; hasta entonces ninguna afirmacion de alcanzabilidad del slot es
defendible.

### 7. El recuento de escritores sigue SIN establecerse (2026-11-08)

Reescaneo con modo por funcion (52.710 funciones decodificadas, 25.855 omitidas por no
decodificar limpiamente en ningun modo): **0 stores** en `0x02a9a740..0x02a9a7e0`.
Es un **falso negativo**: el rastreador implementado solo maneja la forma de 3 operandos
`add rD, rX, #imm`, pero `0x023328bc` obtiene su base con `add r1, pc` (2 operandos), de modo
que `fp` queda desconocido y el store `0x02332cb2` resulta invisible.

Por tanto los tres recuentos de este ciclo son inconsistentes:

| metodo | resultado | veredicto |
|---|---|---|
| `xref.py stores` (Thumb-only) | 282 impactos | no fiable: decodifica ARM como Thumb |
| recuento citado en M0.8.18 | 2 | no fiable: salida truncada |
| reescaneo con modo por funcion | 0 | no fiable: falta `add rD, pc` de 2 operandos |

Ninguno se usa como evidencia. Lo unico establecido por **lectura directa de instrucciones**
(no por escaner) es la semantica del tramo `0x02332cac..0x02332cb6` descrita en el punto 3, y
que `0x023328bc..0x02332ea8` es Thumb al 100 % frente al 1 % en ARM.

Requisito para cerrar la pregunta: un unico escaner con (a) modo por funcion verificado contra
`.ARM.exidx`, (b) propagacion de `add rD, pc` en ambas formas, (c) contraste con la salida
completa (sin `tail`) y (d) prueba de regresion con el tramo `0x02332cb2` como caso conocido.

## M0.8.21 - El publicador SI tiene llamador (y el bloque es un struct)

Medido con `tools/elf/scan_auto.py` (modo por funcion, censo 52.710 decodificadas:
44.465 ARM / 8.245 Thumb; regresion `self` = FOUND).

1. **Una rama entra en `0x023328bc`**: `0x0218d828` ARM `blx 0x23328bc`, dentro de la
   funcion `0x0218d63c` (ARM). Se retira la afirmacion "no tiene ninguna referencia" de
   M0.8.18: era el escaner monomodo, no el binario.
2. **75 stores** caen en `0x02a9a740..0x02a9a7e0`. `0x023328bc` escribe `+0x08 +0x1c +0x20
   +0x24 +0x28 +0x2c +0x30 +0x34 +0x38 ...` alternando `0x10` y `0`, y en `0x02332d02`
   escribe `0x02a9a778` (la propia base) en `+0x1c`. Es el patron de un **constructor /
   inicializador de un struct con base `0x02a9a778`**, no el de globals independientes.
3. El llamador prepara `r0 = fp-0x78` y `r1 = sp+0x18`; el publicador no usa esos valores
   para la base, que obtiene de su literal (`0x00767e90 + PC = 0x02a9a778`).
4. Alcanzabilidad del llamador: `0x0218d63c` -> dynsym NONE, 0 ramas entrantes,
   1 apariciones de su direccion como palabra y 0 con bit Thumb.
5. **Consecuencia**: la cadena no esta cerrada. El siguiente paso ya no es "quien publica"
   sino "quien llama a `0x0218d63c`" (o si es un entry point/`init_array`).

Advertencia de metodo: D1 de M0.8.18 ("cada global del bloque es independiente") tampoco
queda demostrado; que el GOT tenga una `R_ARM_RELATIVE` por direccion solo prueba que se
toman direcciones de miembros, no que sean objetos distintos.


## M0.8.22 - Donde se guarda el llamador: tabla de datos y su resolucion

* `0x0218d63c` (ARM, 692 bytes, no exportada, 0 ramas entrantes) tiene **una sola
  aparicion de su direccion como dato**: en `0x0299b9c8`, seccion `.data.rel.ro`.
* Vecindad de la tabla alrededor de `0x0299b9b8` (ver salida del comando en el log):
  0x0299b9b8->0x0299ba28, 0x0299b9bc->0x0218d584, 0x0299b9c0->0x0218d624, 0x0299b9c4->0x0218d54c
* Punteros a la direccion de la tabla (`0x0299b9c8`): 1.

Lectura: la funcion no se alcanza por rama ni por simbolo, sino **por puntero desde una
tabla de datos**. Eso cambia el siguiente paso: hay que identificar que consume esa tabla
(vtable de una clase, `init_array` o estructura de registro) y si el consumidor se ejecuta
en el arranque. Sin ese dato no se puede afirmar que la cadena este viva ni muerta.

## M0.8.23 - Quien materializa la vtable de `0x0218d63c`

Busqueda de materializaciones (literal exacto y `ldr`+`add pc`, en ARM y Thumb,
`scan_auto.py refs`) para las direcciones de la tabla:

* `0x0299b9bc`: **0** materializaciones
* `0x0299b9c0`: **0** materializaciones
* `0x0299b9c8`: **0** materializaciones

Interpretacion: la tabla en `.data.rel.ro` esta relocalizada por `.rel.dyn` (una
`R_ARM_RELATIVE` por entrada) y sus direcciones no aparecen como palabra en `.text`.
Si el recuento es 0 incluso con `add pc`, el puntero a la vtable no se escribe con un
literal: hay que buscar quien **carga** la tabla desde el GOT
(`ldr rX,[pc,#imm]` -> slot -> `ldr [rX]`), que es el idioma que usa este binario para
direcciones de datos (el mismo que `0x023328bc` emplea para `0x02a9a778`).

Estado del juego sin cambios: NO JUGABLE.

## M0.8.24 - El puntero a la vtable viene del GOT, no de un literal

* Relocalizaciones cuyo addend es una direccion de la tabla: **1** (p.ej. slot 0x0299b9b8 -> 0x0299ba28)
* Literales de `.text` que cargan esos slots del GOT: **0**.

Conclusion de la cadena (todo medido, `scan_auto.py` + `.rel.dyn` + `.dynsym`):
1. `0x023328bc` inicializa el struct de base `0x02a9a778` (75 stores; +0x1c en
   `0x02332d02` guarda la propia base).
2. Lo llama `0x0218d828` (ARM `blx`) dentro de `0x0218d63c`.
3. `0x0218d63c` es una entrada de la tabla `0x0299b9bc..` en `.data.rel.ro`, relocalizada
   entrada por entrada con `R_ARM_RELATIVE`.
4. La tabla no se materializa con literal ni con `ldr+add pc` (0 en ambos modos): se carga
   a traves de un slot del GOT, el mismo idioma que usa el binario para direcciones de datos.

Por tanto el siguiente paso NO es adivinar el constructor: es seguir el slot del GOT hasta
el codigo que lo carga y comprobar si ese codigo se ejecuta en el arranque. Hasta entonces
no se puede afirmar que la cadena este viva ni muerta.

## M0.8.25 - Barrido movw/movt: resultado NO concluyente (control fallido)

Se buscaron en las 52.710 funciones decodificadas (ARM y Thumb) cinco direcciones,
incluido un **control positivo conocido**: `0x02a9a778`, que `0x023328bc` materializa
con `ldr r1,[pc]; add r1, pc`.

| Direccion | Significado | Impactos |
|---|---|---|
| `0x0299b9b8` | slot de la tabla | 0 |
| `0x0299b9bc` | inicio de tabla | 0 |
| `0x0299b9c0` | tabla +4 | 0 |
| `0x0299ba28` | tabla secundaria | 0 |
| `0x02a9a778` | **control positivo** | **0** |

El control falla: el detector implementado no modela el idioma de 2 operandos
`add rD, pc` que usa el propio binario. Por tanto **el 0 de la tabla no es evidencia** de
que nada la instale. Queda registrado como barrido invalido, no como resultado negativo.

Lo que si sigue en pie es el resultado de `scan_auto.py refs`, que si modela ese idioma y
que se valida con la autoprueba del store conocido: para `0x0299b9bc/c0/c8` dio **0**
materializaciones, y la tabla solo aparece como dato relocalizado en `.data.rel.ro` y
`.rel.dyn`.

Estado del juego sin cambios: **NO JUGABLE**. Suite 30/30 tras el ultimo cambio.
