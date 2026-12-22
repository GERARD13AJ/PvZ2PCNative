# Registro técnico de sistemas del juego (para recrearlos en cualquier versión)

Regla: aquí solo va lo COMPROBADO (en el binario, en los datos del OBB o jugando). Lo que falta por confirmar
se marca **PENDIENTE**. Cada entrada dice dónde está, cómo se registra y cómo se prueba. Actualizar este
archivo cada vez que se descubra algo nuevo.

Herramientas: `tools/rton_dump.py` (RTON→JSON), `tools/rton_write.py` (JSON→RTON),
`DESARROLLO\analisis\rsb_list.py` (lista de archivos del OBB), `tools/diagnostics/rsb_extract.py`
(extraer), `DESARROLLO\analisis\verified_refs.py` (referencias reales a un texto en el binario),
`DESARROLLO\analisis\dis2.py` (desensamblador ARM). Variables del motor: `PVZ2_TRACE_UNHOOKED`,
`PVZ2_TRACE_FS_PROBES`, `PVZ2_PC_SAMPLE_FRAME/COUNT`, `PVZ2_BKPT`, `PVZ2_TEST_DRAG`, `PVZ2_SNAPSHOT_FBO=1`.
Registro en tiempo real: `log.log` junto al ejecutable (`[log] event_log = 1`, por defecto; ver sección 8).

---

## 1. World Keys clásicas (8.8.1 = referencia original)

| Parte | 8.8.1 | 13.5.2 |
|---|---|---|
| Coleccionable | `worldkey` (`CollectableWorldKey`, imagen `IMAGE_ENDLEVEL_WORLDKEYS` = llavero, sonidos `Play_UI_Game_Reward_Key_World_Drop/PickUp`) en `COLLECTABLETYPES.RTON` | `worldkey_<mundo>` (una llave por mundo, `IMAGE_WORLDKEY_ICON_KEY_<MUNDO>`) |
| Cuándo cae | Antiguo Egipto Día 6 (Gargantuar), comprobado jugando | — |
| Premio | Pantalla «¡Tienes un PREMIO! Llaves de mundo» (`AWARD_SCREEN_WORLDKEY_TITLE/DESCRIPTION`) | Textos presentes, sin uso clásico |
| Contador en el mapa | `UIWorldMapWorldKeyBank` / `WorldMap_WorldKeyBank` (RTTI `WorldMap_WorldKeyBank` typeinfo 0x1aca9bc, vtable 0x1aca8d0; métodos 0x31da10, 0x31db70, 0x31dcbc, 0x31dd24), imagen `IMAGE_UI_HUD_WORLDMAP_WORLDKEY_HUD` 0x19c8d7d (ref 0x20926c; visto: «10») | **ELIMINADO** |
| Gastar llave | `UseKeyButton` (`$USEKEYBUTTON_HEADER/LABEL`), `UnlockWorld`, sonido `Play_UI_Map_WorldKey_Rise` | **ELIMINADO** |
| Regalo de llaves | `GrantWorldKeysSubsystem`, `AdaptorGrantWorldKeysDialog`, `ActionCheckForAndGiveGrantWorldKeys`, `WorldKeyGiftDialog`, `[GRANT_WORLDKEYS_*]` | **ELIMINADO** (solo queda `WORLDKEYGIFTDIALOG.RTON`) |
| Desbloqueo de mundo | `WORLDMAPLIST.RTON`: `UnlockedFrom = <mundo>_stargate_start` | Igual |
| Partida (pp.dat) | `gf` contiene 26 (`feature_worldkeys`) y 79 (`feature_grant_worldkeys`); `wmed` mundo 1 (Egipto) con evento 6 | Nuestro módulo usa `wmed` w=2 evento 6 y añade `<mundo>_stargate_start` a `gf` |
| Nº de llaves guardado | `NumWorldKeys` 0x19d4898 (junto a stats `MinibossEgypt`…) y `ReceivedWorldKey` 0x197c068 (junto a `CoinSpend`/`Transactions`; ref real 0x4c9cac, stats de fin de nivel, llama 0x106a958). **Confirmado en pantalla** por el usuario (captura 17-12-2026 21:26, perfil Jugador 1): el mapa marca 10 llaves. En los archivos de esa partida activa (pp.dat, global_save_data, local_profiles, loot, draper) **no hay ningún campo nuevo con 10**: pp.dat sigue con `wsk: []`, `gf` con 26 y 79 (tabla de 105 features en 0x1b42840: 26 `feature_worldkeys`, 79 `feature_grant_worldkeys`) y sin features de stargate; `wmed` mundo 1 evento 6. La partida estaba abierta (pp.dat escrito 21:25). **PENDIENTE**: mirar al guardar/cerrar y localizar dónde persiste el contador (posible contador derivado de 10 − mundos abiertos o variable en memoria) | — |
| Coleccionable (binario 8.8.1) | `CollectableWorldKey`: typeinfo 0x1b44ed4, vtable 0x1b44db0; ctor 0xc55fa4; 0xc56000 pasa los ids 0x1a (26) y 0x4f (79) a 0xdb2ca8 (features) | — |

Para recrearlas en una versión sin ellas: soltar el coleccionable al ganar Egipto Día 6, sumar al contador,
mostrar el contador en el mapa y, al tocar un mundo con candado, gastar una llave añadiendo
`<mundo>_stargate_start` a `gf`. En 13.5.2 hoy lo hacen el launcher (pestaña World Keys) y el overlay F8
(`pvz2native/src/runtime/worldkeys.cpp`, `mods/sandbox_toolkit.cpp`).

## 2. Nimble (SDK de EA) — lo que el motor debe imitar (8.8.1 lo necesita)

- **Avisos** (`dex/hooks/nimble.cpp`): el C++ registra oyentes con `Utility.registerReceiver(nombre,
  BaseNativeCallback(id))`; Java entrega con el nativo exportado
  `Java_com_ea_nimble_bridge_BaseNativeCallback_nativeCallback(env, obj, id, Object[]{nombre, datos})`.
  Solo se entrega `nimble.notification.componentIndependentSetupFinished`: sin él, `NimbleLifecycleDriverImpl`
  (+9) no está listo y `NimbleAgeVerificationService::setAge` no continúa (fondo turquesa tras la edad).
- **Componentes**: 23 componentes C++ llaman `NimbleCppComponentRegistrar.register(id)`; el motor ejecuta
  `NimbleCppComponent_setup → restore → resume` (nativos exportados) y responde `getComponentId(obj)`.
- **Persistencia**: `PersistenceService.getPersistenceForNimbleComponent` + `Persistence.setValue/
  getStringValue/getBoolValue/hasKey` → archivo `<userdata>/nimble_persistence.json`. La edad se guarda como
  `com.ea.nimble.cpp.agecomplianceservice.birthdate` (segundos Unix).
- **Nube / Google Play Games**: `Cloud_attemptSilentSync` → `Native_AuthStatusChanged(false)` (sin sesión).
- **Sin red**: cada `AndroidHttpTransaction.Start` se falla con `HttpTransactionError`; sockets fallan.

## 3. Datos sustituibles sin parchear (13.5.2; 8.8.1 PENDIENTE de comprobar)

- El juego lee `No_Backup/hotpackagestorage/<archivo>` antes que el OBB: `levels/<nivel>.rton` (4736
  nombres), `zombietypes.rton`, `levelmodules.rton`, `planttypes.rton`, etc. Lo vacía al arrancar
  (0x13d455c), por eso el motor sirve los mods desde `[mods] hotpackage_overlay` (solo lectura).
- También consulta `No_Backup/CDN.<versión>/<archivo>.rton` (en 8.8.1: `CDN.8.8`).
- 8.8.1 trae `STARTUPCONFIG.RTON` y `PERSONALCONFIG.RTON` («Starting level from personal config»): vía
  prevista por EA para abrir un nivel directo. **PENDIENTE** probarla.

## 4. Mummy Memory (13.5.2 conserva código y datos)

- Clases `CamelMinigameModule`, `CamelMinigameProperties`, `ZombieCamelTouch`, `ZombieCamelSubSystem`;
  zombis `camel_onehump/twohump/manyhump/segment_touch`; días originales Egipto 7, 16 y 23 (hasta 6.7.1).
- Campos y valores por defecto leídos del constructor (0x951100): ShowTutorial=false, CardTypesUsed=4,
  CardMatchingTime=0.5, CardMatchTime=0, CardNoMatchTime=1.5, InitialTutorialZombieRiseDelay=2,
  CamelSegmentRiseStagger=0.33, MinSpawnXStart=500, MinSpawnXEnd=200, MaxSpawnX=600,
  AdditionalXBufferBetweenChains=50. Generador: `tools/build_mummy_memory.py`.
- Bloqueo: con camellos de oleada normal, `F` (0x954cb0) → vtable[61] (0xeb375c) → init táctil (0xeb7938,
  nunca pone +0x341) → evento → `F` … recursión. **PENDIENTE**: cómo los creaba el original (el tutorial usa
  el subsistema 0x18bbe04). Wiki: sin plantas, sin cortacéspedes, sin banderas, 5 símbolos.

## 5. Edad (8.8.1)

- Pantalla nativa «Dinos tu edad» (`AdaptorAgeGate`). Al pulsar CONTINUAR: `AgeGate` (0xe0ab14) guarda
  `global_save_data` y llama `PlayerIdentityService::SetAge` (0xce5ef0) → Nimble. Tiempo máximo
  `NimbleAgeGateTimeOut = 10` s en `LIVECONFIG.RTON` (`PVZLiveConfig`).

## 6. Versiones en el motor

- Tabla por versión: `pvz2native/src/game/symbols.cpp` (8.8.1 añadida desde sus tablas JNI; huellas de
  onDrawFrame y GameAppInitialize). El launcher solo ofrece un motor para las versionCode que su
  `VERSION.txt` declara (`Soporta versionCode: 1064, 563`).
- Descarga 8.8.1: XAPK de APKPure, tamaño 698643944 bytes + SHA-256 de libPVZ2.so (390997e3…16d1) y
  OBB (52cb39e5…c69f). Datos del launcher en `D:\PVZ2PC\PVZ2PCNative`.

## 7. Cómo probar sin el jugador

- Navegar con toques: `PVZ2_TEST_DRAG="frame,x1,y1,x2,y2,pasos;…"` (máx. 8) + `PVZ2_IGNORE_HOST_INPUT=1`.
  13.5.2: JUGAR (479,492) → Aventura (190,290) → nodo del día (cambia de sitio).
  8.8.1: edad 17 = arrastre (298,252)→(404,252), CONTINUAR (479,450), Saltar guía (374,371).
- Capturas fiables: `PVZ2_SNAPSHOT_FBO=1` (salen invertidas). Siempre en copias desechables.

## 8. log.log del motor (M0.8.54)

- Archivo `log_<session-id>.log` en la carpeta del ejecutable; cada apertura reserva el nombre
  exclusivamente. Las rotaciones crean `log_<session-id>.part-NNN.log`; no se reemplazan ni borran
  sesiones/partes anteriores. Se activa con
  `[log] event_log = 1` (por defecto encendido; `0` lo apaga). Cabecera con las columnas:
  hora UTC con 9 decimales (ns) | segundos desde la apertura (QPC, ns) | `f=<frame>` | `t=<tid>` | CATEGORIA | evento : detalles.
- Categorías: `SESSION WINDOW INPUT NATIVE JAVA GUEST IMPORT FRAME WORLDKEYS HTTP SNAPSHOT MOD CRASH`.
  - `NATIVE`: una línea por llamada del host al juego (etiqueta, offset ELF, resultado, ms, imports, jni, ticks, returned).
  - `JAVA`: una línea por método Java (clase, hooked, retorno); `IMPORT`: solo con `[log] trace = 1` (límite de traza).
  - `INPUT`: eventos SDL en crudo + `test_drag_*` + cada evento entregado al juego en la cola.
  - `WORLDKEYS`: sesión, estado, keysplosion, open_world (solo 13.5.2; en 8.8.1 el módulo no actúa).
- Buffer 256 KiB, volcado cada 200 ms / 256 líneas y tras eventos `CRASH`, `ERROR` o `SESSION`.
  El crash handler no toma el mutex del logger: escribe un minidump exclusivo y conserva allí la
  identidad de sesión, excepción, hilo y snapshot atómico de contadores World Keys.
- Prueba: `TEST_REPORT.md` T-M0.8.54. Volumen observado: ~1,09 MB en 55 s en 13.5.2 y ~0,79 MB en 32 s en 8.8.1.

## 9. log.log M0.8.55: modos, correlación, persistencia y comparación

- Columnas conservadas de M0.8.54 (`UTC(ns) | +segundos | f= | t= | CATEGORÍA | evento : detalles`). Cada evento lleva `seq=N` (contador de la sesión) y, dentro de `pvz2_event_log_begin/end`, `cid=N` (ámbito de correlación por hilo; World Keys: `victory_begin…victory_end`, `open_world_begin…open_world_end`).
- Cabecera: `# session: id=… format=3 mode=… max_bytes=… started=… pid=…`, `# options: only=… exclude=…`, `# identity: at=… engine=… exe=… version=… so=…`, `# details:`. El pie `# end:` sella cada parte con SHA-256 e incluye contadores de escritura/pérdida. Los cierres normales usan `exit`/`close`; una excepción fatal queda identificada en el user stream del minidump, no se intenta bloquear el logger para añadir un pie.
- Configuración `[log]`: `event_log_mode=normal|detailed|deep|specialized` (por defecto `detailed`), `event_log_categories` (solo esas categorías), `event_log_exclude` (todas menos esas; `CRASH` nunca se filtra), `event_log_max_mb` (64 por defecto; `0` desactiva la rotación por tamaño). `event_log = 0` apaga el registro.
- Niveles: 1 = `SESSION WINDOW WORLDKEYS SAVE STORE PROGRESS SCREEN HTTP SNAPSHOT MOD CRASH ERROR VERIFY` (VERIFY desde M0.8.62); 2 = `INPUT JAVA GUEST NATIVE FRAME RESOURCE` + dominios; 3 = `IMPORT TRACE` (requieren además `trace = 1`). `normal` deja nivel 1; `detailed` niveles 1–2; `specialized` nivel 1 + dominios (`WORLDKEYS SAVE RESOURCE STORE PROGRESS SCREEN MUMMY PLANTS ZOMBIES ANIM ANIMATION`); `deep` todo y añade `NATIVE args` (offset, entry, r0–r3, stack_args, lr) con aviso por stdout.
- Rotación: si el siguiente evento supera `max_bytes`, primero se reserva en exclusiva el siguiente `.part-NNN.log`; luego se sella y cierra la parte activa. Si no puede reservarse, la parte activa permanece abierta y se registra el error. El launcher archiva todas las partes y minidumps que coinciden con la sesión. `tools/log_verify.py` descubre y enlaza automáticamente las partes de `log_<session-id>.log`, comprueba secuencias y sello de cada una. Los registros legados `log.log`/`log.prev.log` siguen siendo legibles.
- Categorías nuevas: `SAVE` (apertura/lectura/escritura/cierre de `pp.dat`, `global_save_data`, `local_profiles`, `nimble_persistence.json`, `worldkeys_state.json`, `draper_*`, `loot*`, `activequests`; además `read_pp`, `write_pp`, `read_state`, `write_state`, `write_nimble`), `RESOURCE` (assets en disco/overlay/RSB, fallos, tamaños), `STORE` (`catalog_read`, `market_patched`, `market_schedule`, `market_schedule_memory`; en esta última `bytes` es el tamaño de la región de memoria, no del catálogo).
- Herramientas (`tools/`): `log_format.py` (parser común; acepta M0.8.54 sin `seq`), `log_inspect.py` (resumen, filtros, `--export-json/--export-csv`), `log_compare.py` (comparación por categoría/evento; `NATIVE` alineado por etiqueta lógica sin `[frame]`; Java por `Clase.método`; recursos por nombre de archivo; guardados; tienda; World Keys; plantillas GUEST normalizadas; mapa offset→nombre lógico; Markdown/JSON), `worldkeys_save_diff.py` (diff de dos copias de `userdata`: RTON campo a campo y otros ficheros por SHA-256).
- Observado en 8.8.1: el arranque con una copia de perfil de 10 llaves lee `pp.dat` (solo lectura), `global_save_data.hash`, `global_save_data` y `local_profiles`; escribe `activequests`, `global_save_data` (idéntico al final) y `nimble_persistence.json`. No se observa escritura de contador de llaves en el arranque ni lectura de un campo de contador por el log. **Sin evidencia** de dónde vive el contador; `wsk: []` no se interpreta como ausencia de llaves.
- Límites: `log.log` registra la frontera host↔juego (llamadas `NATIVE`), métodos Java enganchados, líneas GUEST, recursos, guardados y tienda. No observa por sí solo funciones internas de 8.8.1 como `GrantWorldKeysSubsystem`, `WorldKeyGiftDialog`, `WorldMap_WorldKeyBank`, `UIWorldMapWorldKeyBank`, `UseKeyButton` o `NumWorldKeys`: eso requiere instrumentación de ejecución adicional (no implementada). No se traza cada instrucción ni se vuelca memoria.

## 8. Log de juego: acciones reales (M0.8.57, 18-12-2026)

- Idea: casi toda acción del juego pide un sonido con su nombre original. Escuchando las dos funciones
  de sonido se obtiene un registro de lo que pasa de verdad, con el nombre que le puso PopCap.
- Funciones (ELF VA), encontradas desde el código que carga cadenas `Play_...` y confirmadas con sondas
  dentro de un nivel real:

| Papel | 8.8.1 (563) | 13.5.2 (1064) | Argumentos |
|---|---|---|---|
| Sonido general (gestor de audio, por nombre) | `0x68a600` (gestor: `0x26091c`) | `0xd83960` | r1 = `const char*` (a veces r3) |
| Sonido de un objeto (planta, zombi, proyectil) | `0xc416f8` | `0x186abf0` | r0 = objeto, r1 = `std::string` |

- En `log.log` salen como `GAME sound` / `GAME object_sound` con `name="Play_..."`, `object=<clase RTTI>`
  (`Plant`, `ZombieCamel`...), `obj=<dirección>` (identifica cada planta/zombi durante la partida) y `caller`.
  Repeticiones seguidas se pliegan en `GAME repeat times=N`.
- Ejemplos vistos (Egipto Día 7, 8.8.1): `Play_SeedLift` (coger semilla), `Play_Plant` (plantar),
  `Play_CabbagePult_Throw`, `Play_Plant_Bloomerange_Attack`, `Play_Chomp_Soft`, `Play_limbs_pop`,
  `Play_CamelPanel_Hit/Break`, `Play_Zomb_Egypt_Sandstorm_Start/End`, `Play_UI_Game_Zombie_Alert`,
  `Play_UI_Game_Mower_Appear_Single`, `Play_Egypt_Lawnmower`, `Play_UI_Map_Select_Level`, `Play_Music_World`.
- Sondas para investigar sin recompilar: `PVZ2_TRACE_PROBE=68a600,c416f8` (VA en hex, máx. 128) y
  `PVZ2_TRACE_PROBE_LIMIT=N`; cada llamada sale como `PROBE hit` con registros, textos `t0..t3` y `class0`.
- Sitios FNV (constante 0x811c9dc5) de 8.8.1 que reciben nombres reales (útiles más adelante):
  `0x6db28c` (r1 = nombre de minijuego, p. ej. `vasebreaker_egypt`), `0x101c480` (nombres de imágenes),
  `0x102830c` (claves JSON/RTON). Lista completa en `DESARROLLO\analisis\probe_fnv881.txt`.
- Para una versión nueva: buscar referencias a `Play_Chomp`/`Play_Splat`/`Play_Music_World`
  (`verified_refs.py`), mirar el `bl` común tras cargar la cadena y confirmarlo con `PVZ2_TRACE_PROBE`.
- El launcher (0.2.6) crea al cerrar el juego `diario_partida.log` en la carpeta de la sesión: solo
  SESSION, GAME, INPUT, SAVE, WORLDKEYS, PROGRESS, SCREEN, STORE, MOD, CRASH, ERROR y VERIFY (VERIFY desde 0.3.3).

## 9. Premios de nivel (8.8.1, comprobado en los RTON del OBB, 18-12-2026)

- Cada nivel (`PACKAGES\LEVELS\<NIVEL>.RTON`, objeto `LevelDefinition`) define su premio:
  - `TUTORIAL4` y `TUTORIAL5` (Casa de Dave): `FirstRewardType "collectable"`, `FirstRewardParam "taco"`,
    `ReplayRewardParam "taco"`, `GameFeaturesToUnlock ["feature_coins"]`, `StartingSun 100` (Día 4),
    `VictoryModule RTID(VictoryOutroEndingInZombossNPC@LevelModules)` (escena final del tutorial).
  - `PIRATE7`: `FirstRewardType "note"`, `FirstRewardParam "note_pirate"`.
  - `EGYPT1`: `FirstRewardType "mapgadget"`, `GameFeaturesToUnlock ["feature_worldmap","feature_plantfood"]`.
  - Vasebreaker Egipto 1: `FirstRewardParam "big_moneybag"`.
- Para dar otro premio basta cambiar esos campos (p. ej. taco en PIRATE7, o `FirstRewardType "plant"` con el
  nombre de la planta). Vía de carga sin tocar el OBB: hotpackage (probada en 13.5.2, sección 3); en 8.8.1 el
  juego consulta `No_Backup/CDN.8.8/levels/<nivel>.rton` → **PENDIENTE** probar.
- JSON extraídos: `DESARROLLO\analisis\niveles881\`.


## 10. Log v3 M0.8.62: verificación y edad por cuenta (18-12-2026)

- **Formato 3** (`event_log.h/.cpp`): el pie `# end:` añade `sha256=<64 hex>` calculado sobre todos los bytes anteriores a esa línea; cada parte rotada se cierra con pie (`reason=rotate|size`) antes de renombrarse a `log.prev.log`; el hash se reinicia con cada cabecera. `sha256.cpp/.h` es una implementación propia (probada contra hashlib de Python en logs reales).
- **Categoría `VERIFY`** (nivel 1, presente en normal/detailed/specialized/deep), en `verify.cpp/.h` + `nimble.cpp`:
  - `VERIFY startup`: `so`, `obb`, `save_dir`, `userdata_dir` (existe/tamaño), `problems`, `result=OK|ISSUES`.
  - `VERIFY saves when=start|end`: inventario de `pp.dat`, `global_save_data`, `global_save_data.hash`, `local_profiles`, `nimble_persistence.json`, `worldkeys_state.json`; cada `VERIFY save_file` lleva `present`, `bytes`, `sha256` (si ≤16 MiB; `skipped_big` si es mayor) y `result`; `start` tras `SESSION open`, `end` antes del pie de salida.
  - `VERIFY age_persist`: al cargar `nimble_persistence.json` por primera vez en la sesión; `components=N`, `has_birthdate=0|1`, `result=REMEMBERED|ASK_ONCE` (`ASK_ONCE` también si el archivo no existe). No registra el valor de la fecha.
  - `VERIFY age_saved`: tras `setValue("birthdate")`; `value=stored result=OK`, sin el valor.
  - `SAVE write_nimble` incluye `age_birthdate=0|1`.
- **Persistencia de la edad**: `userdata/nimble_persistence.json` → `com.ea.nimble.cpp.agecomplianceservice.birthdate` (8.8.1; el perfil real guarda `1261090800`). Es por carpeta `userdata` = por cuenta/perfil: una cuenta nueva no tiene el archivo y el juego pregunta una vez; la misma cuenta ya no pregunta. Comprobado con copias del perfil real (ver TEST_REPORT T-M0.8.62). 13.5.2 no se probó con M0.8.62.
- **Herramienta** `tools/log_verify.py`: comprueba estructura, `seq` consecutivos (también entre `log.prev.log` y `log.log` de la misma sesión), tiempo no decreciente, pie final, `reason` válido, `write_errors=0`, `events` del pie y sello SHA-256; `--prev`, `--no-prev`, `--json`; salida 0 PASS / 1 FAIL / 2 uso. `log_inspect.py` muestra eventos `verify` y `sha256`.
