# Investigación: Starfruit (5 direcciones) — solo lectura — 2026-12-25

Motor: M0.9.9 (build m0909). Juego invitado: 13.5.2 (`libPVZ2.so` en `D:/PVZ2PC/PVZ2PCNative/GameVersions/cac41c9be6a788c85e2790034fcdc2ebcfe77ed938fd491a5e082adaed176a5b/`). Alcance: solo lectura. No se ha modificado el comportamiento del Starfruit.

## 1. Estado actual

| Campo | Valor |
|---|---|
| Framework del invitado | `PlantStarFruit` (hoja `StarFruitDefault` en `plantproperties.rton`) |
| PlantStats range | `5way` (confirma disparo en 5 direcciones) |
| Proyectil normal | `StarFruitShot` (`projectiletypes.rton`) |
| Proyectil alimentado | `StarFruitGiantShot` (Plant Food: 10 proyectiles, 2.0 s) |
| Coste / recarga | 150 soles / 5.0 s |
| Vida | 300 |
| Host | sin hooks; comportamiento controlado por el invitado |
| Estado | Investigado. Datos confirmados; comportamiento viene del framework del invitado |

## 2. Datos confirmados en el hotpackage (PROBAR_GRIETA/mod_hotpackage)

- `planttypes.rton` -> `classic_starfruit`: `PlantFramework = "PlantStarFruit"`, `Properties = "RTID(StarFruitDefault@PlantProperties)"`, `PlantResourceGroups = ["PrizePinataBirthdayz", "PlantStarFruit", "PlantStarfruitAudio"]`, `HomeWorld = "tutorial"`. No hay override de `PlantFramework` ni de `Properties`: se reutilizan los del PvZ 2 base.
- `plantproperties.rton` -> `StarFruitDefault`: `Actions[0]` = projectile `StarFruitShot`, `CooldownTimeMin 1.35`, `CooldownTimeMax 1.5`. `Actions[1]` = projectile `StarFruitGiantShot` (Plant Food). `PlantFoodDurationSeconds = 2.0`, `PlantFoodProjectileCount = 10`. `PlantStats` incluye `{Type: "range", Value: "5way"}` y `{Type: "damage", Value: "damage2"}`.
- `build_last_world.py`: starfruit no está en `LIKE` (no cambia de framework) ni en `RULES` (no cambia propiedades). `STAND["starfruit"] = (197, 243)`. `PLANT["starfruit"] = ("starfruit", "anim_idle", "anim_shoot", {}, [])`. Por tanto el generador no altera el comportamiento de disparo: se hereda el del PvZ 2 base.
- Conclusión de datos: el hotpackage no redefine el disparo; lo hereda del framework `PlantStarFruit` del invitado, cuya estadística de alcance es `5way`. Es decir, el Starfruit ya queda configurado para disparar en 5 direcciones con los datos actuales.

## 3. Cadenas encontradas en el binario invitado (libPVZ2.so, ARM32)

Búsqueda de cadenas imprimibles (sin decompilar):

- `PlantStarFruit` (offset 0x5c2128) — framework del Starfruit en el invitado.
- `StarFruitProps` (0x5a0d80) y `14StarFruitProps` (0x68d789) — hoja de propiedades del framework.
- `Play_Plant_StarFruit_Attack` (0x5f26c0) — sonido de ataque.
- `starfruit` (0x676c93) — nombre del tipo.
- `BEGHOULED_Starfruit` (0x59c070) — variante Beghouled.

Estas cadenas confirman que el invitado posee un framework dedicado `PlantStarFruit` con su propia hoja de propiedades (`StarFruitProps`), coherente con un disparo en varias direcciones gestionado por el invitado. No se han localizado las funciones que generan las 5 trayectorias: el invitado está despojado de símbolos.

## 4. Preguntas y estado de respuesta

1. ¿Dispara en 5 direcciones como en el primer juego?
   - Los datos (`PlantStats range: 5way`) y el framework `PlantStarFruit` del invitado indican que sí: es la misma planta del PvZ 2 base, que dispara en 5 direcciones.
   - Estado: Configurado en datos. Pendiente de verificación jugando.

2. ¿El host debe interceptar algo?
   - No. No hay hooks de Starfruit en el host (`first_food.cpp`, `level_tools.cpp`). El comportamiento viene del invitado.
   - Estado: No implementado en el host (no se necesita).

3. ¿El Plant Food funciona (10 proyectiles gigantes)?
   - `PlantFoodProjectileCount = 10`, `PlantFoodDurationSeconds = 2.0`, proyectil `StarFruitGiantShot`. Configurado en datos.
   - Estado: Configurado en datos. Pendiente de verificación jugando.

4. ¿Hay algún riesgo visual?
   - `PopAnim` de `classic_starfruit` es `POPANIM_EFFECTS_PRIZE_PINATA_BIRTHDAYZ` (grupo de premio piñata reutilizado para el dibujo, como otras plantas clásicas). El dibujo final sale del framework `PlantStarFruit` sobre ese grupo. Si la animación `anim_shoot` del reanim `starfruit` no encaja con el framework, podría haber un desfase visual, pero no de jugabilidad. Pendiente de verificación jugando.

## 5. Riesgos y límites

- No se han inventado offsets, estructuras ni funciones. Solo se han listado cadenas del binario y datos del hotpackage.
- El invitado está despojado: no hay símbolos de `PlantStarFruit`.
- No se ha modificado el comportamiento del Starfruit.
- El Starfruit es planta premium del PvZ 2 base; en "Los orígenes" se ofrece como planta clásica con el mismo comportamiento.

## 6. Siguiente paso recomendado

1. Prueba jugando del usuario: plantar Starfruit en "Los orígenes", verificar que dispara en 5 direcciones (izquierda, arriba-izquierda, arriba, abajo-izquierda, abajo), que el Plant Food lanza 10 proyectiles gigantes y que el dibujo acompaña. Registrar en `PROBAR_GRIETA/registros/ultima_partida.log` y fotos en `FOTOS_PRUEBAS`.
2. Si falla el disparo en 5 direcciones, revisar si el framework `PlantStarFruit` requiere una condición (nivel, mundo, premium) que no se cumple en el contexto de "Los orígenes", y entonces localizar las VA del invitado por trazado dinámico sin inventar offsets.
3. No cambiar `CooldownTimeMin/Max` (1.35/1.5) ni `PlantFoodProjectileCount` (10) sin evidencia de juego.

## 7. Evidencia de solo lectura

- Hotpackage: `PROBAR_GRIETA/mod_hotpackage/planttypes.rton` (`classic_starfruit`), `plantproperties.rton` (`StarFruitDefault`), `projectiletypes.rton` (`StarFruitShot`).
- Binario invitado: `PVZ2PCNative/GameVersions/cac41.../libPVZ2.so` (ARM32, despojado).
- Generador de datos: `tools/build_last_world.py` (secciones PLANT, STAND; starfruit no está en LIKE ni en RULES).
- Animación: `tools/last_world_cast.py` línea 258 (`"starfruit": ("starfruit", "anim_idle", "anim_shoot", {}, [])`).
- Código host: `pvz2native/src/mods/first_food.cpp`, `level_tools.cpp` (sin referencias a StarFruit).