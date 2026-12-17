# Registro técnico de sistemas del juego (para recrearlos en cualquier versión)

Regla: aquí solo va lo COMPROBADO (en el binario, en los datos del OBB o jugando). Lo que falta por confirmar
se marca **PENDIENTE**. Cada entrada dice dónde está, cómo se registra y cómo se prueba. Actualizar este
archivo cada vez que se descubra algo nuevo.

Herramientas: `tools/rton_dump.py` (RTON→JSON), `tools/rton_write.py` (JSON→RTON),
`DESARROLLO\analisis\rsb_list.py` (lista de archivos del OBB), `tools/diagnostics/rsb_extract.py`
(extraer), `DESARROLLO\analisis\verified_refs.py` (referencias reales a un texto en el binario),
`DESARROLLO\analisis\dis2.py` (desensamblador ARM). Variables del motor: `PVZ2_TRACE_UNHOOKED`,
`PVZ2_TRACE_FS_PROBES`, `PVZ2_PC_SAMPLE_FRAME/COUNT`, `PVZ2_BKPT`, `PVZ2_TEST_DRAG`, `PVZ2_SNAPSHOT_FBO=1`.

---

## 1. World Keys clásicas (8.8.1 = referencia original)

| Parte | 8.8.1 | 13.5.2 |
|---|---|---|
| Coleccionable | `worldkey` (`CollectableWorldKey`, imagen `IMAGE_ENDLEVEL_WORLDKEYS` = llavero, sonidos `Play_UI_Game_Reward_Key_World_Drop/PickUp`) en `COLLECTABLETYPES.RTON` | `worldkey_<mundo>` (una llave por mundo, `IMAGE_WORLDKEY_ICON_KEY_<MUNDO>`) |
| Cuándo cae | Antiguo Egipto Día 6 (Gargantuar), comprobado jugando | — |
| Premio | Pantalla «¡Tienes un PREMIO! Llaves de mundo» (`AWARD_SCREEN_WORLDKEY_TITLE/DESCRIPTION`) | Textos presentes, sin uso clásico |
| Contador en el mapa | `UIWorldMapWorldKeyBank` / `WorldMap_WorldKeyBank`, imagen `IMAGE_UI_HUD_WORLDMAP_WORLDKEY_HUD` (visto: «10») | **ELIMINADO** |
| Gastar llave | `UseKeyButton` (`$USEKEYBUTTON_HEADER/LABEL`), `UnlockWorld`, sonido `Play_UI_Map_WorldKey_Rise` | **ELIMINADO** |
| Regalo de llaves | `GrantWorldKeysSubsystem`, `AdaptorGrantWorldKeysDialog`, `ActionCheckForAndGiveGrantWorldKeys`, `WorldKeyGiftDialog`, `[GRANT_WORLDKEYS_*]` | **ELIMINADO** (solo queda `WORLDKEYGIFTDIALOG.RTON`) |
| Desbloqueo de mundo | `WORLDMAPLIST.RTON`: `UnlockedFrom = <mundo>_stargate_start` | Igual |
| Partida (pp.dat) | `gf` contiene 26 (`feature_worldkeys`) y 79 (`feature_grant_worldkeys`); `wmed` mundo 1 (Egipto) con evento 6 | Nuestro módulo usa `wmed` w=2 evento 6 y añade `<mundo>_stargate_start` a `gf` |
| Nº de llaves guardado | Texto `NumWorldKeys` / `ReceivedWorldKey` en el binario. **PENDIENTE**: campo exacto (no está entre los campos cortos de pp.dat; mirar campos largos y `global_save_data`) | — |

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
