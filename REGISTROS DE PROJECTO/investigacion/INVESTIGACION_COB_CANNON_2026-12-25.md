# Investigación: Mazorcañón (Cob Cannon) — solo lectura — 2026-12-25

Motor: M0.9.9 (build m0909). Juego invitado: 13.5.2 (`libPVZ2.so` en `D:/PVZ2PC/PVZ2PCNative/GameVersions/cac41c9be6a788c85e2790034fcdc2ebcfe77ed938fd491a5e082adaed176a5b/`). Alcance: solo lectura. No se ha modificado el comportamiento del Mazorcañón.

## 1. Estado actual

| Campo | Valor |
|---|---|
| Framework del invitado | `PlantBanana` (propertysheet `BananaPropertySheet`) |
| TriggerType (hotpackage) | `manual` (`plantproperties.rton`, alias `ClassicCobcannonDefault` y `...FedDefault`) |
| Proyectil | `ClassicCob` / `ClassicCobFed` (`projectiletypes.rton`) |
| Tipo de disparo | lobbed (`SpawnOffset y=-600`) |
| SplashDamage | 1800 (normal) / 1950 (alimentado) |
| SplashRadius | 1.0 (normal) / 1.7 (alimentado) |
| Host | sin hooks actuales; comportamiento controlado por el binario invitado |
| Estado | Investigado. Diagnóstico parcialmente confirmado (datos confirmados; VA del invitado no identificadas) |

## 2. Datos confirmados en el hotpackage

- `plantproperties.rton` -> `ClassicCobcannonDefault`: `Actions[0].Type = "projectile"`, `Projectile = "RTID(ClassicCob@ProjectileTypes)"`, `CooldownTimeMin/Max = 20.0`, `SpawnOffset = {x:0, y:-600}`, `TriggerType = "manual"`. `FireTime = 1.0`, `PlantfoodFireTime = 0.5`, `NumPlantfoodRockets = 8`, `TargetOffset = {x:0, y:-20}`.
- `ClassicCobcannonFedDefault`: mismo, con `ClassicCobFed`, SplashDamage 1950, SplashRadius 1.7.
- `projectiletypes.rton` -> `ClassicCob`: SplashDamage 1800, SplashRadius 1.0, AttachedPAM = POPANIM_EFFECTS_CHERRYBOMB_EXPLOSION_TOP (explosion cereza), ImpactPAMAnimationToPlay = ["explosion"]. `ClassicCobFed`: SplashDamage 1950, SplashRadius 1.7.
- `planttypes.rton` -> `classic_cobcannon` / `classic_cobcannon_fed`: sin Actions propias (vienen de plantproperties).
- `build_last_world.py`: `THROWN = {"cobcannon": ["PlantCherryBomb", COB[0]]}`; framework `banana` con `ActionSplashDamage: [1800]*10`. `FED["cobcannon"] = ({"Actions": throws("ClassicCob","ClassicCobFed")}, {"ActionSplashDamage": lambda v: [n+150 for n in v]})`.

Conclusion de datos: el hotpackage ya configura el Mazorcañón como planta de disparo manual con proyectil lobbed y daño en área 3x3. Los datos coinciden con los valores del primer juego (1800 en 3x3; 1950 y más área al alimentarlo).

## 3. Cadenas encontradas en el binario invitado (libPVZ2.so, ARM32)

Búsqueda de cadenas imprimibles (sin decompilar). Resultados relevantes:

- `PlantBanana` (offset 0x597470) — framework del Mazorcañón en el invitado.
- `BananaPropertySheet` (0x59b5c8) — hoja de propiedades del framework.
- `m_manualPlantsActive` (0x5963b0) — subsistema de plantas manuales activas.
- `m_tutorialBanana` (0x590390) — tutorial del plátano/banana.
- `m_zombieKilledByBanana` (0x58ec88) — contador de zombis muertos por banana.
- `TossTargetRect` (0x5967a8) — rectángulo de selección de objetivo al lanzar.
- `m_targetLocation` (0x598878) — ubicación de objetivo.
- `targetCellY` (0x591110) — fila de la celda objetivo.
- `m_explosionTargetX` (0x59b6c8) — X del objetivo de explosión.
- `PlantfoodProjectileDistance`, `m_plantfoodProjectileFired`, `m_projectileSpawnCount`, `m_projectileSpawnXVelocityOverride`.
- `m_forcedTarget` (0x590308), `m_targetPoints` (0x591b70).

Estas cadenas indican que el invitado posee un subsistema de plantas manuales (`m_manualPlantsActive`) y seguimiento de objetivos (`TossTargetRect`, `m_targetLocation`, `targetCellY`, `m_explosionTargetX`), coherente con un disparo manual elegido por el jugador. No se han localizado las funciones que implementan ese subsistema: el invitado está despojado de símbolos (solo símbolos de runtime/STL).

## 4. Preguntas del usuario y estado de respuesta

1. Cómo funciona el apuntado manual original.
   - No se puede responder desde el host: la lógica está en el invitado (ARM32, despojado).
   - Los datos (TriggerType: manual) y las cadenas (m_manualPlantsActive, TossTargetRect, m_targetLocation) indican que el invitado implementa el apuntado manual por sí mismo.
   - Estado: Diagnóstico parcial. Pendiente confirmar jugando que al tocar el Mazorcañón se permite elegir la celda y se dispara.

2. Qué función recibe la orden de selección del objetivo.
   - No identificada. No hay símbolos. Candidatas a localizar por trazado dinámico: strings `TossTargetRect`, `m_targetLocation`, `targetCellY`, `m_explosionTargetX`.
   - Estado: Bloqueado (requiere desensamblado/trazado dinámico del invitado).

3. Cómo se desencadena el disparo.
   - El invitado gestiona el disparo a partir de `TriggerType: manual` y el cooldown de 20 s. El host no intercepta.
   - Estado: Implementado en el invitado (según datos). Pendiente de verificación jugando.

4. Cómo se genera y procesa el proyectil.
   - `ClassicCob` (SplashDamage 1800, SplashRadius 1.0, lobbed, AttachedPAM explosión cereza).
   - El invitado genera el proyectil con SpawnOffset {0, -600} y lo procesa como lobbed.
   - Estado: Configurado en datos. Pendiente de verificación jugando (trayectoria y explosión).

5. Qué controla la explosión y el daño en área.
   - `SplashDamage` y `SplashRadius` del proyectil (`ClassicCob`: 1800 / 1.0; `ClassicCobFed`: 1950 / 1.7).
   - Estado: Configurado en datos. Pendiente de verificación jugando (radio 3x3).

6. Qué funciones pueden interceptarse desde el código host.
   - Actualmente ninguna para el Mazorcañón. El host no tiene hooks de plantas manuales.
   - Para interceptar habría que localizar las VA del invitado (apuntado, disparo, impacto).
   - El host ya sabe llamar a funciones del invitado por VA (patrón de first_food.cpp: kTakeDamageVa, kNewVa, etc.) y a aplicar daño (Zombie::TakeDamage).
   - Estado: No implementado. Viable técnicamente si se localizan las VA; requiere ingeniería inversa adicional (no inventar offsets).

7. Si existe una forma técnicamente viable de recuperar el comportamiento original sin crear una simulación incorrecta.
   - Los datos ya configuran el comportamiento original (TriggerType manual, ClassicCob, 1800/3x3). Si el invitado honra esos datos, no hace falta simular nada en el host.
   - Si el invitado no honra `TriggerType: manual` en el contexto de "Los orígenes" (por ejemplo, porque el framework banana espera otra condición), entonces habría que interceptar, y eso requiere VA no disponibles hoy.
   - Estado: Hipótesis: el invitado debería manejarlo con los datos actuales. Verificación pendiente jugando.

## 5. Riesgos y límites

- No se han inventado offsets, estructuras ni funciones. Solo se han listado cadenas encontradas en el binario y datos del hotpackage.
- El invitado está despojado: no hay símbolos de `PlantBanana` ni de manual targeting.
- Localizar las VA requeriría desensamblado dinámico (variables `PVZ2_BKPT`, `PVZ2_TRACE_*`, `dis2.py`) y tiempo de prueba con el usuario. No se ha hecho en esta pasada (solo lectura).
- No se ha modificado el comportamiento del Mazorcañón.

## 6. Siguiente paso recomendado

1. Prueba jugando del usuario: plantar Mazorcañón en "Los orígenes", tocarlo y verificar que permite elegir celda, que lanza la mazorca, que explota en 3x3 y que el daño es 1800. Registrar en `PROBAR_GRIETA/registros/ultima_partida.log` y fotos en `FOTOS_PRUEBAS`.
2. Si falla, localizar las VA del invitado mediante trazado dinámico (sin inventar) y decidir si hace falta interceptar desde el host.
3. No cambiar SplashDamage (1800) ni el radio (1.0) sin evidencia de juego.

## 7. Evidencia de solo lectura

- Hotpackage: `PROBAR_GRIETA/mod_hotpackage/plantproperties.rton`, `projectiletypes.rton`, `planttypes.rton`.
- Binario invitado: `PVZ2PCNative/GameVersions/cac41.../libPVZ2.so` (ARM32, despojado).
- Código host: `pvz2native/src/mods/first_food.cpp`, `level_tools.cpp` (sin referencias a Cob/Banana/Manual/Target).
- Generador de datos: `tools/build_last_world.py` (secciones PROJECTILES, THROWN, FED).
EOF