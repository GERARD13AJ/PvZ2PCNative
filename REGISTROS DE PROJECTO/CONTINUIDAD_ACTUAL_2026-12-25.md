# CONTINUIDAD ACTUAL — 2026-12-25 — motor M0.9.8 (leer esto primero)

Este archivo es el resumen vigente para seguir trabajando. Manda sobre las notas
antiguas de RECORDATORIOS.md, LEEME_PRIMERO.md, PROGRESO.md y ERRORES.md cuando
digan «NO JUGABLE», «falta el fingerprint 13.5.2» o «la sonda no pasa de los
constructores»: todo eso es historial de noviembre de 2026 y está superado.

## Estado en una línea

El motor M0.9.8 está compilado, comprobado sin abrir el juego y entregado SOLO en
`D:/PVZ2PC/PROBAR_GRIETA` en esta misión (la copia real `D:/PVZ2PC/PVZ2PCNative/JUGAR`
sigue en M0.9.7 y NO se ha tocado). **CONSTRUIDO, espera la prueba del usuario.**
El agente no abre el juego.

## Lo último entregado (M0.9.7)

- Motor: `pvz2native.exe` sha256 `1e15d48d1166146c6f3defa014edd30a4513e8d997b3711cdba808d125ace9b2`.
- Datos (`mod_hotpackage`): 295 archivos, 75 dibujos; **0 cambios frente a M0.9.5**.
- `VERSION.txt` y cabecera de `LEEME.txt`: M0.9.7.
- En `JUGAR` hay copias de motores anteriores: `pvz2native.M0.9.1.exe`, `M0.9.2`,
  `M0.9.4`, `M0.9.5`, `M0.9.6` (no hay copia de M0.9.3).
- Backups de los datos reales antes de tocar:
  `D:/PVZ2PC/DESARROLLO/Backups/mod_hotpackage_real_pre_m0904_20261225` y
  `.../mod_hotpackage_real_pre_m0905_20261225`.
- `juego.obb` y `origenes.obb` sin cambios.
- Launcher 0.3.15-alfa. **Sin commit, sin push, sin release, sin publicar.**

## Qué tiene que probar el usuario

1. **Mundo infinito con Los orígenes** (partida que ya tenga ese mundo): en las
   rondas que toque `origenes` debe salir «Los orígenes - Ronda N» en el jardín
   de la piscina, con sus zombis clásicos, un solo carril de agua, música de la
   piscina del primer juego y las plantas de Los orígenes disponibles.
2. **Seta marina con nutriente** (M0.9.5 + M0.9.6): la marea empuja hacia atrás
   a los zombis que están en el carril del agua. En el registro debe salir
   `first_food tide=100 moved=N` (N = zombis empujados).
3. **Mundo infinito hecho solo con PvZ 2** (`build_last_world.py --infinite`):
   no debe salir nada de Los orígenes (11 lugares, ninguna ronda).

- Fotos del usuario: `D:/PVZ2PC/FOTOS_PRUEBAS`.
- Log de la partida: `D:/PVZ2PC/PROBAR_GRIETA/registros/ultima_partida.log`.
- Última foto/log recibidos: 23-dic-2026 (no hay nada nuevo de M0.9.3 a M0.9.7).

## Hecho en este tramo (M0.9.3 → M0.9.7), todo esperando prueba del usuario

- **M0.9.3**: almanaque de Los orígenes (entradas y textos en los 6 idiomas) y
  arreglo de la hipnoseta (come zombis a 1500/s).
- **M0.9.4**: lugar `origenes` en el mundo infinito solo en los datos que crea
  Los orígenes. 12 lugares en total; `can_come` admite lugares sin llave propia.
  `--infinite` sola sigue con 11 lugares y ningún `origenes`.
- **M0.9.5**: marea de la seta marina en `pvz2native/src/mods/first_food.cpp`
  (orden `tide <n>` en `textures/food.txt`; empuja 100 puntos con vtable+0x34 a
  los zombis de y=374). Las rondas de `origenes` usan
  `place origenes 5 4 modern_dangerroom2`: un carril de agua, música PvZ1,
  plantas de Los orígenes. Texto del almanaque de la seta marina en 6 idiomas.
- **M0.9.6**: arreglo de música: `LoadDefaultMusic=False` solo si `music()`
  tuvo éxito (`tools/build_last_world.py` lo aplica tras `music()` si
  `files[V.ENDLESS]` lo tiene). Arreglo de la marea: `kWaterGap` 20 → 24.
- **M0.9.7**: arreglo de 2 pruebas rotas de `tools/tests/test_sandbox_f8_wiring.py`
  (pedían cosas viejas del panel F8; la página WORLD KEYS es solo lectura y los
  trucos de GAMEPLAY son reales) y comentario de cabecera de WORLD KEYS corregido
  en `pvz2native/src/mods/sandbox_toolkit.cpp` (solo comentario).

## Comprobaciones hechas (sin abrir el juego)

- Motor M0.9.7 compila: `cmake --build build-win64 --config Release --target pvz2native`.
- `--controls-selftest`: 24 PASS, 0 FAIL. `--worldkeys-selftest`: 21 PASS, 0 FAIL.
- `python -m pytest tools/tests -q`: **105 passed, 14 subtests passed**
  (antes: 2 failed, 103 passed; el fallo era de las pruebas, no del programa).
- Pruebas del launcher: ALL PASS.
- Mundo completo: 295 archivos, 75 dibujos; `--infinite` sola: 232 archivos,
  62 dibujos, 0 orígenes (salida borrada después).
- Entregado en `PROBAR_GRIETA` y `JUGAR` con el juego y el launcher cerrados.

## Pendiente, en orden

1. **Las 5 plantas del 1 como primeros premios** del mundo infinito: imitadora
   (parte de `imitater`), hoja paraguas, planterna, imán de oro y grano de café
   (estas 4 = MOTOR).
2. **Nutrientes MOTOR** (ver `NUTRIENTES_ORIGENES_2026-12-24.md`): carnívora
   disparar cabezas, tripitidora el gordo, pinchohierba conos y cubos, cactus
   resto, trébolador, bipetidora bolas, frustrella meteorito, ajo (se paran y
   se envenenan), pinchorroca devolver golpes.
3. **Ideas aprobadas** (ver `IDEAS_PARA_APROBAR_2026-12-23.md`): A3 trofeos,
   A4 tienda jugando, A6 «Yo, zombi», A7 minijuegos, A8 logros.
4. Perfiles internos, iconos/diálogo original de Keysplosion y saltar tutorial
   (ver `FUNCIONES_DESEADAS.md`).

**Bloqueo**: los nutrientes MOTOR y las plantas restantes necesitan ingeniería
inversa del binario 13.5.2 (`D:/PVZ2PC/PVZ2PCNative/GameVersions/cac41…/libPVZ2.so`,
VA == offset, capstone 5.0.7) y no se pueden probar sin el usuario.

## Si el usuario dice «sigue»

Atacar **pinchorroca «devolver golpes»** (buscar en el binario cómo el juego
daña a un zombi) o **ajo**; alternativa: **Imitadora** (base `imitater`).

## Receta de compilar, comprobar y entregar

1. Compilar: `cmake --build build-win64 --config Release --target pvz2native`.
2. Regenerar mundo (4 argumentos):
   `python tools/build_last_world.py <obb> "C:/Program Files (x86)/Steam/steamapps/common/Plants Vs Zombies/main.pak" <out>/mod_hotpackage`
   (5.º argumento opcional = copia del obb).
3. Self-tests: `pvz2native.exe --controls-selftest` y `--worldkeys-selftest`.
4. Pruebas: `python -m pytest tools/tests -q` (tarda ~80 s) y pruebas del launcher.
5. Antes de copiar a `JUGAR`: comprobar que no hay procesos abiertos:
   `tasklist | grep -i "pvz2\|launcher\|instalar" | grep -vi artcraft` (vacío).
6. Copiar a `PROBAR_GRIETA` y a `JUGAR` guardando antes `pvz2native.M0.9.x.exe`
   en `JUGAR`; actualizar `VERSION.txt` y la cabecera de `LEEME.txt`
   (CRLF: editar con `read_bytes().replace()`).
7. Subir la identidad en `pvz2native/src/main.c` (~línea 1172,
   `pvz2_event_log_identity("M0.9.x (build m09xx)", ...)`).
8. Apuntar en `IMPLEMENTATION_LOG.md` y `TEST_REPORT.md`, y aquí y en
   `MUNDO_INFINITO_2026-12-24.md` / `NUTRIENTES_ORIGENES_2026-12-24.md` si toca.
9. Hasta prueba del usuario, decir siempre «CONSTRUIDO, espera la prueba del usuario».

## Rutas y datos útiles

- Taller: `D:\PVZ2PC\pvz 2 = pc` (Git Bash: `/d/PVZ2PC/pvz 2 = pc`).
- OBB: `D:/PVZ2PC/PVZ2PCNative/GameVersions/cac41c9be6a788c85e2790034fcdc2ebcfe77ed938fd491a5e082adaed176a5b/main.1064.com.ea.game.pvz2_row.obb`.
- Pak del 1: `C:/Program Files (x86)/Steam/steamapps/common/Plants Vs Zombies/main.pak`.
- Python: añadir `tools` y `tools/diagnostics` al `sys.path`; `rton_dump.decode(Path)`.
- Zombis: carril y = 222 + 76·fila; costes WavePointCost: classic 100, imp 100,
  cone 200, bucket 400, door 400, newspaper 700, football 700, gargantuar 1500.
- `first_food.cpp`: `tide_back(how)`, `kWaterGap=24.0f`, `kWaterY=374`,
  `kFarX=900`, `kBoardZombies=0x3a0`, `kZombieHitpoints=0x100`, `kZombieMowed=0x321`,
  `kMoveSlot=0x34`, `kThingX=0x14`, `kRoomPlace=0x90`; orden `tide` en `load()`/`fed()`.
- `infinite_world.cpp`: `can_come` true si el lugar no tiene llave.
- `worldkeys_map.cpp`: las llaves se gastan en el mapa de mundos del juego.
- `sandbox_toolkit.cpp`: página WORLD KEYS solo lectura.
- `dependencies/vfs.cpp` (~125-137): llama `on_level(rules[0] ? rules : nombre nivel)`.
- `tools/infinite_world.py`: `ORIGENES="origenes"`, `ORIGENES_RULES="modern_dangerroom2"`.
- `tools/build_last_world.py`: `TIDE={"seashroom": 100}` y tras `music()` pone
  `LoadDefaultMusic=False` en `levels/infinite/origenes_*` solo si `quiet`.
- Git: sin commits nuevos.
  - Modificados: `IMPLEMENTATION_LOG.md`, `TEST_REPORT.md`, `main.c`,
    `first_food.cpp`, `first_rules.cpp`, `infinite_world.cpp`, `sandbox_toolkit.cpp`,
    `build_last_world.py`, `infinite_world.py`, `last_world_almanac.py`,
    `last_world_cast.py`, `last_world_music.py`, `last_world_package.py`,
    `last_world_text.py`, `test_sandbox_f8_wiring.py`, registros.
  - Sin trackear: `event_log.obj`, `event_log_tests.obj`, `novedades_0.3.15.txt`, `sha256.obj`.

## Reglas que no se deben olvidar

- El USUARIO juega y prueba; el agente compila y **NO abre el juego**.
- No decir que algo funciona hasta que el usuario lo pruebe.
- No tocar datos del usuario con el juego o el launcher abiertos.
- Nada de compras, pagos, EA ni servicios online; no descargar assets.
- Sin commit, push, release ni publicar sin permiso del usuario.
- Antes de cambiar scripts existentes, hacer copia de seguridad.

## Dónde está el detalle

- `IMPLEMENTATION_LOG.md` (secciones M0.9.3 a M0.9.7) y `TEST_REPORT.md`.
- `REGISTROS DE PROJECTO/MUNDO_INFINITO_2026-12-24.md` (mundo infinito).
- `REGISTROS DE PROJECTO/NUTRIENTES_ORIGENES_2026-12-24.md` (nutrientes por planta).
- `REGISTROS DE PROJECTO/IDEAS_PARA_APROBAR_2026-12-23.md` (ideas A3–A8, etc.).
- `REGISTROS DE PROJECTO/FUNCIONES_DESEADAS.md` (funciones que EA quitó).
- `D:/PVZ2PC/PROBAR_GRIETA/LEEME.txt` y `VERSION.txt` (M0.9.7).

## Lo último entregado (M0.9.8, solo PROBAR_GRIETA)

- Motor: `pvz2native.exe` sha256 `5343e1aae031aa549d82347a8db51dffe38583f240d23337bec04f5caeff83e0` (9.449.984 bytes, M0.9.8 build m0908); `PROBAR_GRIETA/pvz2native.M0.9.7.exe` guardado.
- Datos: solo cambian los 6 `lawnstrings-*.rton` (ficha del Zombot del Dr. Zomboss en los 6 idiomas); `mod_hotpackage` sigue con 295 archivos de datos y 75 dibujos (469 archivos en total); `VERSION.txt` y `LEEME.txt` M0.9.8; `config.ini`/`config_pruebas.ini` con `fps_limit = 144` (como el launcher). Backup de los 6 anteriores en `DESARROLLO/Backups/mod_hotpackage_pre_m0908_20261226`.
- Arreglos de M0.9.8:
  1. Selector del mundo infinito: `first_rules.cpp` `known_day()` devuelve `kLastDay + 1` en `g_visit`; todos los lugares (Mares Piratas incluido) dan todas las plantas de Los orígenes, como las rondas de origenes. Niveles normales de PvZ 2 sin cambio.
  2. Almanaque: el Zombot clásico ya tiene nombre, descripción y cabecera en los 6 idiomas (copia de `ZOMBIE_ZOMBOSSMECH_FUTURE_*`; antes leía el tipo sin textos `zombossmech_modern_future`).
  3. FPS: causa medida = pantalla a 60 Hz (1920x1080 solo ofrece 50/59/60 Hz en este PC); con VSync el tope es 60 aunque el límite sea 144. Motor: aviso en el registro con resolución/Hz y tope efectivo (`pvz2_frame_limit_init`, `--video-selftest` 8/8). No se fuerza nada.
- Pruebas: `--video-selftest` 8/8; `--controls-selftest` 24/0; `--worldkeys-selftest` 21/0; `python -m pytest tools/tests -q` -> 112 passed, 14 subtests passed (7 nuevas en `tools/tests/test_last_world_helpers.py`); launcher tests ALL PASS rc 0. Sin probar jugando.
- Siguiente si el usuario dice «sigue»: pinchorroca «devolver golpes» o ajo (RE del binario 13.5.2), o Imitadora (base `imitater`, que sí existe en `planttypes`; las otras 4 de las 5 plantas no tienen tipo base: plantern/umbrella/coffee/goldmagnet no existen en el OBB). Pendientes sin cambio: 5 plantas como premios, nutrientes MOTOR, ideas A3/A4/A6/A7/A8, perfiles internos, Keysplosion visual, saltar tutorial, multiversión.


## Sesión de auditoría y RE (2026-12-26, tras M0.9.8)

- Sin cambios de código ni build nueva en esta sesión; el motor sigue M0.9.8 (build m0908), `PROBAR_GRIETA/pvz2native.exe` sha256 `5343e1aae031aa549d82347a8db51dffe38583f240d23337bec04f5caeff83e0`.
- Auditoría de textos del paquete entregado (`PROBAR_GRIETA/mod_hotpackage`): 1548 claves de las 44 plantas clásicas en 6 idiomas (nombre, descripción, cabecera, consejo, comida y descripción de comida; las que faltan en su planta base tampoco se exigen): 0 faltan, 0 vacías. Zombis: 12 × 2 claves × 6 idiomas: 0 faltan, 0 vacías.
- Almanaque de zombis: `ZombieAlmanacOrder` en `propertysheets.rton` tiene 224 entradas, 12 clásicas; `classic_gargantuar_friend` no está (correcto).
- Hipnoseta (datos entregados): `textures/food.txt` línea 19 `classic_hypnoshroom brings classic_gargantuar_friend`; en `zombieproperties.rton` `ClassicGargantuarFriendDefault` tiene `EatDPS` 1500 (su base `ClassicGargantuarDefault` tiene 0; `SmashDamage` 1500 y velocidad 0,24 iguales). `ClassicDancerDefault` y `ClassicBackupdancerDefault` tienen `EatDPS` 100. Sin prueba de juego del efecto.
- Pinchorroca «devolver golpes»: nueva investigación del binario anotada en `NUTRIENTES_ORIGENES_2026-12-24.md` (sección final). Se conocen los puntos de daño, el atacante en `DamageInfo+0x0c` y que `DamageInfo` no se puede fabricar a mano (constructor de copia `0xa9f704`). No implementado: falta ver cómo se construye el `DamageInfo` del mordisco y crear pruebas reproducibles antes de tocar el motor.
- Pruebas ya ejecutadas para M0.9.8 (código sin cambios desde entonces): `pytest tools/tests -q` 112 passed + 14 subtests; `--controls-selftest` 24/0; `--worldkeys-selftest` 21/0; launcher tests ALL PASS; comparación del mundo en temporal: 295 archivos, 75 dibujos, 0 nuevos, 0 borrados, 6 `lawnstrings-*.rton` cambiados.


## M0.9.9 — nutriente del cactus (datos), 2026-12-26

- Motor M0.9.9 (build m0909), `PROBAR_GRIETA/pvz2native.exe` sha256 `e677f48b204e124e09325205993c119931fd0df53500dc163f17370bf9157d77` (9.449.984 bytes); copia previa `PROBAR_GRIETA/pvz2native.M0.9.8.exe`. Solo `main.c` cambio en el codigo (identidad).
- Datos: `FED["cactus"]` en `tools/build_last_world.py`. La version abonada `classic_cactus_fed` usa las propiedades y cifras propias del cactus: disparos y ataque a globos 5 veces mas rapidos (0,4 s y 0,24-0,3 s), pinchos cercanos cada 0,2 s con el doble de dano, `Cactus_SpikeDamage` x2, `Cactus_BonusDamage` x2, `Cactus_PFSpikeDamage` x2, `ActionDamageNormal` x1,5 y `ActionXVelocity` x1,5. `food.txt`: `classic_cactus become classic_cactus_fed`. En `PROBAR_GRIETA/mod_hotpackage` cambiaron 4 archivos (`plantlevels.rton`, `plantproperties.rton`, `planttypes.rton`, `textures/food.txt`); copia de los 4 anteriores en `DESARROLLO/Backups/mod_hotpackage_pre_m0909_20261226`; `VERSION.txt`/`LEEME.txt` M0.9.9. `JUGAR` sin tocar.
- Pruebas: pytest 113 passed + 14 subtests (80,68 s; +1 `CactusNutrientTests`); `--video-selftest` 8/8; `--controls-selftest` 24/0; `--worldkeys-selftest` 21/0; launcher ALL PASS rc 0; mundo temporal 295 archivos/75 dibujos, 0 nuevos, 0 borrados, 4 cambiados. Sin prueba jugando.
- Sigue pendiente: carnivora cabezas, tripitidora el gordo, pinchohierba conos/cubos, trebolador, bipetidora bolas, frustrella meteorito, ajo, pinchorroca devolver golpes; 5 plantas como premios; perfiles internos, Keysplosion visual, saltar tutorial, multiversion; pruebas del usuario de M0.9.2-M0.9.9.
