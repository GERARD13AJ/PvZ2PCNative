# Investigación: Ajo (comportamiento PvZ1) — solo lectura — 2026-12-25

Motor: M0.9.9 (build m0909). Juego invitado: 13.5.2 (`libPVZ2.so`). Alcance: solo lectura. No se ha modificado el comportamiento del Ajo.

## 1. Estado actual

| Campo | Valor |
|---|---|
| Framework del invitado | `PlantGarlic` (hoja `GarlicProps`/`GarlicDefault`) |
| Comportamiento del PvZ 2 base | Cambio de fila (los zombis que lo muerden cambian de fila) |
| Comportamiento deseado (PvZ1) | Parar, girarse un poco y envenenarse |
| Host | sin hooks específicos para Ajo |
| Estado | Investigado. PvZ 2 base hace cambio de fila; el comportamiento PvZ1 requiere código host (no implementado) |

## 2. Datos confirmados en el hotpackage

- `planttypes.rton` -> `classic_garlic`: `PlantFramework = "PlantGarlic"`, `Properties = "RTID(GarlicDefault@PlantProperties)"` (heredado del PvZ 2 base, sin override en `LIKE` ni en `RULES`).
- `build_last_world.py`: `garlic` no está en `LIKE` ni en `RULES`. Se comporta como el Ajo del PvZ 2 base.
- Conclusión de datos: el Ajo clásico usa el framework `PlantGarlic` del invitado sin cambios. El comportamiento que se obtiene es el del PvZ 2 base (cambio de fila), no el del PvZ1 (parar, girar, envenenar).

## 3. Cadenas encontradas en el binario invitado (libPVZ2.so, ARM32)

- `PlantGarlic` (0x5ca158) — framework del Ajo.
- `GarlicProps` (0x5cdda8) y `11GarlicProps` (0x6a9488) — hoja de propiedades.
- `GarlicSubsystem` (0x5a2e68) y `15GarlicSubsystem` (0x6a94e3) — subsistema de afectados.
- `GarlicAffectedZombieRecord` (0x58fd30) y `std::vector<GarlicAffectedZombieRecord>` (0x5e5a98) — registro de zombis afectados (los que cambian de fila).
- `m_garlicAffectedZombies` (0x5aef50) — lista de zombis afectados.
- `GarlicEat Absolute` (0x5a2e50) y `GarlicPlantfood Absolute` (0x6018b0) — animaciones de comer y Plant Food.
- `POPANIM_EFFECTS_GARLIC_STINK_LINES` (0x5cddb8) y `Effect_GarlicStinkLines` (0x5d5ca0) — efecto visual de olor.
- `PlantAnimRig_Garlic` (0x5a6ba8) — rig de animación.

Estas cadenas confirman que el invitado gestiona el Ajo mediante un `GarlicSubsystem` que registra zombis afectados (cambio de fila), no mediante parada/giro/envenenamiento. El comportamiento PvZ1 (parar, girar, envenenar) no está en el framework.

## 4. Preguntas y estado de respuesta

1. ¿El Ajo del PvZ 2 base hace cambio de fila?
   - Sí: `GarlicAffectedZombieRecord` + `m_garlicAffectedZombies` + `GarlicSubsystem`.
   - Estado: Confirmado por cadenas. Pendiente de verificación jugando.

2. ¿El comportamiento PvZ1 (parar, girar, envenenar) está en el invitado?
   - No hay cadenas ni subsistema que sugieran parada/giro/envenenamiento. El framework solo gestiona el cambio de fila.
   - Estado: No disponible en el invitado. Requiere código host.

3. ¿El host puede implementar el comportamiento PvZ1?
   - Requiere manipular zombis (detener, cambiar dirección, aplicar daño de veneno periódico) desde el host. El host ya manipula zombis (`pvz2native` tiene `Zombie::TakeDamage` en 0x106fb44 y lectura de estado), pero no hay hooks de Ajo ni lógica de envenenamiento.
   - Estado: No implementado. Requiere diseño seguro + trazado dinámico.

## 5. Riesgos y límites

- No se han inventado offsets ni funciones. Solo cadenas del binario y datos del hotpackage.
- El invitado está despojado: no hay símbolos de `PlantGarlic` ni de `GarlicSubsystem`.
- No se ha modificado el comportamiento del Ajo.
- El Ajo clásico se comportará como el del PvZ 2 base (cambio de fila) hasta que se implemente el comportamiento PvZ1 en el host.

## 6. Siguiente paso recomendado

1. Prueba jugando del usuario: plantar Ajo en "Los orígenes", verificar que los zombis que lo muerden cambian de fila. Registrar en `PROBAR_GRIETA/registros/ultima_partida.log`.
2. Decidir con el usuario si se quiere el comportamiento PvZ1 (parar, girar, envenenar) o si se acepta el del PvZ 2 base (cambio de fila). Si se quiere PvZ1, hacer trazado dinámico para localizar cómo manipular estado/dirección de un zombi sin inventar offsets, y diseñar el envenenamiento periódico.
3. No cambiar `GarlicProps` ni el framework sin evidencia de juego.

## 7. Evidencia de solo lectura

- Hotpackage: `PROBAR_GRIETA/mod_hotpackage/planttypes.rton` (`classic_garlic`), `plantproperties.rton` (`GarlicDefault`/`GarlicProps`).
- Binario invitado: `PVZ2PCNative/GameVersions/cac41.../libPVZ2.so` (ARM32, despojado).
- Generador de datos: `tools/build_last_world.py` (garlic no está en LIKE ni en RULES).
- Código host: `pvz2native/src/mods/first_food.cpp`, `level_tools.cpp` (sin referencias a Garlic).