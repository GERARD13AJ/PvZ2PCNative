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
