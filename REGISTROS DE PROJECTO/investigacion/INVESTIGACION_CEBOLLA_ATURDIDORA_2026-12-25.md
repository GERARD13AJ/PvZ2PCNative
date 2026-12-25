# Investigación: Cebolla Aturdidora (Stunion) vs Frijol (Chili Bean) — solo lectura — 2026-12-25

Motor: M0.9.9 (build m0909). Juego invitado: 13.5.2 (`libPVZ2.so`). Alcance: solo lectura. No se ha modificado el comportamiento de ninguna de las dos plantas.

## 1. Estado actual

| Campo | Valor |
|---|---|
| Framework Stunion | `PlantStunion` (hoja `StunionProps`/`StunionDefault`) |
| Framework Chili Bean | `PlantChilibean` (hoja `ChilibeanProps`/`ChilibeanDefault`) |
| Subsistema Stunion | `PlantStunionSubSystem` (gas + aturdimiento + veneno) |
| Subsistema Chili Bean | `PlantChilibeanSubSystem` (gas + aturdimiento) |
| Host | sin hooks específicos para ninguna de las dos |
| Estado | Investigado. Frameworks y propiedades distintos confirmados; no se comporta como Chili Bean |

## 2. Datos confirmados en el hotpackage

- `planttypes.rton`:
  - `stunion`: `PlantFramework = "PlantStunion"`, `Properties = "RTID(StunionDefault@PlantProperties)"`.
  - `chilibean`: `PlantFramework = "PlantChilibean"`, `Properties = "RTID(ChilibeanDefault@PlantProperties)"`.
  - Ninguna está en `LIKE` (no se remapea a la otra). Cada una conserva su framework propio.
- `plantproperties.rton`:
  - `StunionDefault`: Cost 25, `Actions` = special con `TriggerType: rect`, `StunDuration: 12.0` (normal) y `18.0` (Plant Food), `Projectile: RTID(StunionPlantfood@ProjectileTypes)` para el Plant Food. `PlantStats`: range close, recharge2.
  - `ChilibeanDefault`: Cost 50, `Actions` = special con `TriggerType: rect`, `Damage: 500`, `StunDuration: 7.0`. `PlantStats`: damage6, range touch, recharge2.
  - Diferencias claras: Stunion aturde 12 s (18 s con Plant Food) y libera gas; Chili Bean hace 500 de daño y aturde 7 s.
- `build_last_world.py`: ni `stunion` ni `chilibean` están en `LIKE` ni en `RULES`. Se comportan como las plantas base del PvZ 2.

## 3. Cadenas encontradas en el binario invitado (libPVZ2.so, ARM32)

- `PlantStunion` (0x5ee638) y `PlantChilibean` (0x5e19e8) — frameworks distintos.
- `PlantStunionSubSystem` (0x5e7d90) y `PlantChilibeanSubSystem` (0x5bcd08) — subsistemas distintos.
- `StunionGasProjectile` (0x5d1e60) y `Stunion_PoisonDPS` (0x5d5408) — Stunion tiene proyectil de gas y daño por segundo de veneno.
- `Effect_ChilibeanGasCloud` (0x5f8b98), `POPANIM_EFFECTS_CHILIBEAN_GAS_ATTACK` (0x5c8d28), `POPANIM_EFFECTS_CHILIBEAN_STUN_CLOUD` (0x600720) — Chili Bean tiene nube de gas y nube de aturdimiento.
- `POPANIM_EFFECTS_STUNION_PF_BURPCLOUD_PROJECTILE` (0x5f6188) — Stunion Plant Food lanza nube de eructo.
- `EffectAnimRig_StunionProjectile` (0x5ab0a0) — rig de animación del proyectil de Stunion.
- `StunionProps` (0x58bc50) y `ChilibeanProps` (0x5a6b70) — hojas de propiedades distintas.

Estas cadenas confirman que el invitado posee frameworks y subsistemas dedicados y distintos para cada planta. Stunion incluye veneno (`Stunion_PoisonDPS`) y proyectil de gas (`StunionGasProjectile`); Chili Bean incluye nube de gas (`Effect_ChilibeanGasCloud`) y aturdimiento. No hay mezcla entre ambas.

## 4. Preguntas y estado de respuesta

1. ¿Stunion se comporta como Chili Bean?
   - No. Frameworks distintos (`PlantStunion` vs `PlantChilibean`), subsistemas distintos, propiedades distintas (stun 12 s + gas + veneno vs damage 500 + stun 7 s).
   - Estado: Confirmado por datos y cadenas. No se comporta como Chili Bean.

2. ¿La activación por proximidad funciona?
   - `TriggerType: rect` con `RectTriggerRange` en ambos. El invitado gestiona la detección por rectángulo.
   - Estado: Configurado en datos. Pendiente de verificación jugando.

3. ¿La nube de gas y el aturdimiento funcionan?
   - Stunion: gas + stun 12 s (18 s Plant Food) + veneno (`Stunion_PoisonDPS`).
   - Chili Bean: gas + stun 7 s + 500 de daño.
   - Estado: Configurado en datos. Pendiente de verificación jugando.

4. ¿Los efectos visuales y sonidos están?
   - Stunion: `POPANIM_EFFECTS_STUNION_PF_BURPCLOUD_PROJECTILE`, `EffectAnimRig_StunionProjectile`.
   - Chili Bean: `POPANIM_EFFECTS_CHILIBEAN_GAS_ATTACK`, `POPANIM_EFFECTS_CHILIBEAN_STUN_CLOUD`, `Effect_ChilibeanGasCloud`, sonidos `Play_ChiliBean_Fart`, `Play_Plant_ChiliBean_Nitro_End`, `Play_ChiliBean_PF`.
   - Estado: Recursos presentes en el invitado. Pendiente de verificación jugando.

5. ¿El host debe interceptar algo?
   - No. No hay hooks de Stunion ni de Chili Bean en el host. El comportamiento viene del invitado.
   - Estado: No implementado en el host (no se necesita).

## 5. Riesgos y límites

- No se han inventado offsets ni funciones. Solo cadenas del binario y datos del hotpackage.
- El invitado está despojado: no hay símbolos de `PlantStunion` ni de `PlantChilibean`.
- No se ha modificado el comportamiento de ninguna planta.
- Ambas plantas son del PvZ 2 base; en "Los orígenes" no aparecen como plantas clásicas (no están en PLANT/STAND del cast), pero están disponibles como plantas del PvZ 2 base.

## 6. Siguiente paso recomendado

1. Prueba jugando del usuario: plantar Stunion y Chili Bean en niveles con zombis, verificar activación por proximidad, nube de gas, aturdimiento (12 s Stunion, 7 s Chili Bean), veneno en Stunion, daño 500 en Chili Bean, Plant Food de Stunion (nube de eructo + stun 18 s). Registrar en `PROBAR_GRIETA/registros/ultima_partida.log` y fotos en `FOTOS_PRUEBAS`.
2. Confirmar que ninguna de las dos se comporta como la otra.
3. No cambiar `StunDuration` (12/18/7) ni `Damage` (500) sin evidencia de juego.

## 7. Evidencia de solo lectura

- Hotpackage: `PROBAR_GRIETA/mod_hotpackage/planttypes.rton` (`stunion`, `chilibean`), `plantproperties.rton` (`StunionDefault`, `ChilibeanDefault`).
- Binario invitado: `PVZ2PCNative/GameVersions/cac41.../libPVZ2.so` (ARM32, despojado).
- Generador de datos: `tools/build_last_world.py` (ninguna en LIKE ni en RULES).
- Código host: `pvz2native/src/mods/first_food.cpp`, `level_tools.cpp` (sin referencias a Stunion/Chilibean).