# Comparativa de contenido: PvZ2 8.8.1 frente a 13.5.2 (17-12-2026)

Datos sacados de los OBB originales (8.8.1 versionCode 563 y 13.5.2 versionCode 1064) con
`DESARROLLO\analisis\rsb_list.py`, `cmp_versions.py` y `worlds.py`. JSON extraídos en
`DESARROLLO\analisis\wk881` y `wk1352`.

## Mundos y niveles
- Las dos versiones tienen los 11 mundos principales con los mismos días: Egipto 35 (13.5.2: 37 archivos),
  Piratas 35, Salvaje Oeste 35, Futuro 35, Edad Oscura 30, Playa 32, Era Glacial 32, Ciudad Perdida 34,
  Neón 33, Dinosaurios 42, Moderno 44. Danger Room de cada mundo, Vasebreaker, Lawn of Doom y desafíos.
- Archivos de nivel: 8.8.1 = 2043, 13.5.2 = 4736. La diferencia está en eventos (5 frente a 1763),
  Battlez/Rifts (414 frente a 648), Arena/Joust (197 frente a 597) y niveles DEV: casi todo depende de servidores.
- Solo en 8.8.1: 185 niveles de Arena en el formato antiguo y `STARTUPCONFIG.RTON` / `PERSONALCONFIG.RTON`
  (configuración que permite arrancar un nivel concreto; útil para pruebas).

## World Keys
- Desbloqueo de mundos idéntico: `WORLDMAPLIST` usa `UnlockedFrom = <mundo>_stargate_start` en ambas.
- 8.8.1 (sistema clásico, el que quiere el usuario): un coleccionable genérico `worldkey`
  (`CollectableWorldKey`, imagen `IMAGE_ENDLEVEL_WORLDKEYS` = llavero, sonidos Key_World_Drop/PickUp).
  Las llaves se acumulan y se gastan en el mundo que elija el jugador (contador en el mapa, carrusel).
  Comprobado jugando: Día 6 de Egipto suelta el llavero y sale «Llaves de mundo» (T-M0.8.52).
- 13.5.2: llaves por mundo `worldkey_<mundo>` (`CollectableKeys`, `IMAGE_WORLDKEY_ICON_KEY_<MUNDO>`) y
  funciones `feature_unlock_world_<mundo>` que abren directamente `<mundo>_stargate_start`. Sin contador.
- La clase `CollectableWorldKey` existe en las dos. Falta saber si el código del contador/carrusel genérico
  sigue en 13.5.2; si no, hay que reconstruir esa interfaz (hoy está en el launcher y en el overlay F8).

## Lo que no funcionará sin servidores (en ninguna de las dos)
- Arena (Joust), Battlez (Rifts), Penny's Pursuit, eventos temporales, tienda real, nube.

## Código de World Keys (cadenas del binario, 17-12-2026)
- En 8.8.1 y NO en 13.5.2: `UIWorldMapWorldKeyBank` / `WorldMap_WorldKeyBank` (contador del mapa,
  imagen `IMAGE_UI_HUD_WORLDMAP_WORLDKEY_HUD`), `UseKeyButton` (`$USEKEYBUTTON_HEADER/LABEL`), `UnlockWorld`,
  `NumWorldKeys` / `ReceivedWorldKey` (dato de partida), `GrantWorldKeysSubsystem`,
  `AdaptorGrantWorldKeysDialog`, `ActionCheckForAndGiveGrantWorldKeys`, `WorldKeyGiftDialog`,
  textos `[GRANT_WORLDKEYS_*]`, sonido `Play_UI_Map_WorldKey_Rise`.
- Conclusión: 8.8.1 tiene el sistema clásico completo y funciona en nuestro motor (contador «10» visto por el
  usuario en el mapa de Egipto). En 13.5.2 ese código fue eliminado; recuperarlo allí exige reconstruir
  contador y botón en el motor imitando 8.8.1.

## Código de World Keys de 8.8.1 localizado en el binario (M0.8.54, 17-12-2026)
- `CollectableWorldKey`: typeinfo 0x1b44ed4, vtable 0x1b44db0; ctor 0xc55fa4, 0xc55ff8, 0xc56000 (pasa los
  ids de feature 0x1a=26 y 0x4f=79 a 0xdb2ca8; en la tabla de 8.8.1 son `feature_worldkeys` y
  `feature_grant_worldkeys`, y `pp.dat` `gf` ya trae 26 y 79), 0xc56024, 0xc56038/0xc56040.
- `WorldMap_WorldKeyBank`: RTTI typeinfo 0x1aca9bc, vtable 0x1aca8d0; métodos 0x31da10, 0x31db70,
  0x31dcbc, 0x31dd24; texto 0x1972ba0 (refs 0x31d9e4/0x31dad8). `UIWorldMapWorldKeyBank`: texto
  0x19c0770 (refs 0xf6a650/0xf6a8f8). HUD: `IMAGE_UI_HUD_WORLDMAP_WORLDKEY_HUD` 0x19c8d7d (ref 0x20926c).
- `UseKeyButton`: texto 0x199a2e0, refs reales 0x9165c0/0x916640 (constructor de UI 0x916540-0x91665c).
- Stats: `NumWorldKeys` 0x19d4898 (junto a `MinibossEgypt`…), `ReceivedWorldKey` 0x197c068 (junto a
  `CoinSpend`/`Transactions`), ref real 0x4c9cac (stats al final del nivel, llama 0x106a958).
- Partida 8.8.1 (`pp.dat`): `wmed` mundo `w:1` evento 6; `gf` [63,104,102,0,2,5,4,83,6,22,23,24,34,30,26,79,27];
  `local_profiles` LastLevelPlayed=egypt6, WorldID 1, EventID 6. Sin contador de llaves visible en
  `pp.dat`/`gsd`/`local_profiles` (`wsk: []` en la copia); el premio «Llaves de mundo» estaba pendiente de
  reclamar en las capturas, así que el campo exacto del contador queda **PENDIENTE**.
- Tabla de features de 8.8.1 (`tools/diagnostics/feature_table.py`): 105 entradas en 0x1b42840; índice 26 =
  `feature_worldkeys`, 79 = `feature_grant_worldkeys` (también 22/23/24/30/34 powerups, 83 `nimble_connect_award_gp`).
  El `gf` del perfil activo [63,104,102,0,2,5,4,83,6,22,23,24,34,30,26,79,27] no contiene stargates de otros mundos.
- Confirmado por el usuario (captura 17-12-2026 21:26): el contador del mapa de 8.8.1 marca 10 llaves con Egipto
  en el Día 8. En la copia en disco de esa partida activa no hay campo con 10 (`wsk: []`); el juego aún no había
  reescrito pp.dat (21:25) al hacer la captura → **PENDIENTE** localizar la persistencia del contador.
- `GrantWorldKeysSubsystem`, `WorldKeyGiftDialog`, `AdaptorGrantWorldKeysDialog`, `[GRANT_WORLDKEYS_*]` y
  `ActionCheckForAndGiveGrantWorldKeys`: presentes en 8.8.1 (regalo de llaves; sin probar en juego).
- Herramienta: `tools/diagnostics/rtti_vtable.py` (extrae vtables por RTTI con nombres manglados).
  `tools/diagnostics/wk881_probe.py` es una heurística PIC con falsos positivos: no usar como prueba.
- En 13.5.2 no existe nada de ese código; el módulo `pvz2native/src/runtime/worldkeys.cpp` sigue siendo la
  reconstrucción (solo 13.5.2) y el Launcher ahora muestra en la pestaña World Keys un panel propio para 8.8.1
  en vez de la reconstrucción (M0.8.54).

## Registro comparado de arranque (M0.8.55, 17-12-2026)

Informe generado con `tools/log_compare.py` a partir de `LOG5_ROT_20261217/log.prev.log` (13.5.2)
y `LOG5_881_20261217/log.prev.log` (8.8.1), ambos con `[log] event_log_mode=detailed`:
`COMPARATIVA_LOGS_ARRANQUE_13.5.2_VS_8.8.1_M0.8.55.md`.

- Funciones nativas (nombre lógico común) con offsets distintos en cada versión, por ejemplo
  `Native_onDrawFrame` 0x2167bbc (13.5.2) frente a 0x11b09dc (8.8.1), `Native_GameAppInitialize`
  0x21612dc frente a 0x11aabc8, `Native_onSurfaceCreated` 0x2167874 frente a 0x11b0844.
- Solo en el registro de 8.8.1: `PumpMessageQueue`, `Native_NotifyAppRunning`, `Native_NotifyFocusChange`,
  `Native_NotifySurfaceChange`. Solo en 13.5.2: `SetCurrentNetworkStatus` y los métodos Java de consentimiento.
- Guardados observados: 13.5.2 abre/cierra `pp.dat` mediante los hooks propios (`SAVE read_pp`) y usa
  `worldkeys_state.json`; 8.8.1 usa `open_fd_read/open_write` sobre `No_Backup/...` (`pp.dat`, `global_save_data`,
  `local_profiles`, `activequests`). Recursos: ambos cargan el OBB principal y recursos de guardado; los nombres
  concretos y recuentos están en el informe.
- El registro de arranque no cubre una partida de Antiguo Egipto Día 6 ni el gasto de una llave; no hay aún
  conclusión sobre el contador de World Keys de 8.8.1. Las etiquetas lógicas comunes se asignan solo por la
  etiqueta `NATIVE` presente en el log; el resto es «solo en A/B».


## Guardado de la edad (18-12-2026, M0.8.62)

- 8.8.1: la edad se guarda por cuenta en `userdata/nimble_persistence.json`, componente
  `com.ea.nimble.cpp.agecomplianceservice`, clave `birthdate` (epoch en segundos, como texto).
  Comprobado en copias desechables: con `birthdate` presente el juego entra directo al menú; sin el
  archivo pregunta «Dinos tu edad.» y al continuar guarda el valor y no vuelve a preguntar en el
  siguiente arranque. El log v3 lo verifica con `VERIFY age_persist` (`REMEMBERED`/`ASK_ONCE`),
  `VERIFY age_saved` y `SAVE write_nimble … age_birthdate=0|1`.
- 13.5.2: el motor M0.8.62 no se probó in-game con 13.5.2 en esta ronda; el mismo componente Nimble
  existe en el perfil real de 13.5.2, pero la persistencia de la edad en 13.5.2 queda por comprobar.
