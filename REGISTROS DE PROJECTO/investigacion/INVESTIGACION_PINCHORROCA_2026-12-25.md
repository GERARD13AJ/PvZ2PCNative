# Investigación: Pinchorroca (devolver golpes) — solo lectura — 2026-12-25

Motor: M0.9.9 (build m0909). Juego invitado: 13.5.2 (`libPVZ2.so`). Alcance: solo lectura. No se ha modificado el comportamiento de la Pinchorroca. El aguante (10× vida) y el daño (1.5×) ya están como datos desde M0.9.8; solo falta "devolver golpes".

## 1. Estado actual

| Campo | Valor |
|---|---|
| Framework del invitado | `PlantSpikerock` (hoja `SpikerockProps`/`PlantSpikeweed`) |
| Vida (datos) | 10× la base |
| Daño (datos) | 1.5× la base |
| "Devolver golpes" | No implementado (MOTOR) |
| Host | sin hooks específicos para Pinchorroca |
| Estado | Investigado. Diseño seguro documentado; implementación bloqueada hasta verificar la construcción del DamageInfo del mordisco |

## 2. Datos confirmados en el hotpackage

- `planttypes.rton` -> `classic_spikerock`: `PlantFramework = "PlantSpikerock"` (heredado del PvZ 2 base, no hay override en `LIKE` ni en `RULES`).
- `plantproperties.rton` -> `SpikerockProps`: `Hitpoints` base (se multiplica ×10 en el nivel), `ActionDamage` ×1.5. `PlantStats`: `damage3`, `range` (spikes), `recharge4`.
- `build_last_world.py`: `spikerock` está en `FED` (`{"Hitpoints": TIMES(10), "ActionDamage": TIMES(1.5)}`). No está en `RULES` (no cambia el framework).
- Conclusión de datos: el aguante y el daño ya se configuran por datos. Solo falta el efecto "devolver golpes", que el framework `PlantSpikerock` del invitado no implementa (sus strings son de spikes de contacto y slow, no de retaliación).

## 3. Cadenas encontradas en el binario invitado (libPVZ2.so, ARM32)

Búsqueda de cadenas imprimibles (sin decompilar). Resultados relevantes:

- `PlantSpikerock` (0x5be068) y `PlantSpikeweed` (0x5e5528) — frameworks de spikes.
- `PlantAnimRig_Spikerock` (0x5c61f0) — rig de animación.
- `Stop_Plant_Spikerock_Attack` (0x5c20c0) — parada del ataque.
- `Play_Plant_Spikerock_Attack` (0x5e1b80) — sonido de ataque.
- `m_spikeDamage` (0x5c2a48), `m_spikeLifeTime` (0x5fe400), `m_spikeSlowPercent` (0x5fe410), `m_lastSpikeTime` (0x6061d8), `m_plantfoodSpikes` (0x5d9ef8), `m_plantfoodSpikesActive` (0x5f6720) — estado interno del framework de spikes.
- `PassiveThornDamage` (0x5c6a90) — daño de espina pasiva (posible gancho para retaliación, pero no confirmado).
- `SpikeweedProps` (0x5acce0), `Spikerock` (0x66673d) — hojas de propiedades.

No hay cadena que indique "devolver golpes" / retaliación en el framework. El framework `PlantSpikerock` gestiona spikes de contacto (daño + slow), no retaliación al ser mordido. Por tanto el efecto "devolver golpes" requiere código host.

## 4. Puntos de daño conocidos (RE previa, NUTRIENTES_ORIGENES_2026-12-24.md)

- `Plant::TakeDamage` en `0x1aef584` (método virtual, vtable en `0x2975ba8`). Recibe r0 = planta, r1 = puntero a `DamageInfo`. Hook 4 de `level_tools.cpp` ya lo engancha.
- `DamageInfo`: `+0x0c` = puntero al zombi que ataca (0 = sin zombi); `+0x10` = cantidad (float); `+0x18` = flags (bit 1 = pasa la coraza); `+0x1a` = byte de flags.
- `Zombie::TakeDamage` en `0x106fb44` (10 llamadores BL). Copia el `DamageInfo` al entrar con el constructor de copia `0xa9f704(destino, origen)` en `0x106fc18`.
- El `DamageInfo` no es plano: sus primeros 12 bytes se copian con lógica de variante/cadena pequeña y desde `+0x2c` tiene listas/vectores; el constructor de copia `0xa9f704` reserva memoria. Por eso no se puede fabricar a mano con `memcpy` sin riesgo de corrupción o caída.

## 5. Diseño seguro pendiente (no implementado)

1. Enganchar el hook 4 de `level_tools.cpp` (ya existente) para plantas cuyo tipo sea `classic_spikerock`/`spikerock`.
2. Capturar atacante (`+0x0c`) y cantidad (`+0x10`) del `DamageInfo` en una cola propia de `first_food`.
3. Entre fotogramas, crear un `DamageInfo` válido con el propio juego: asignar memoria de invitado con `kNewVa` (0x2896d80) y llamar al constructor de copia `0xa9f704(dest, src)` sobre el `DamageInfo` original capturado.
4. Llamar a `Zombie::TakeDamage(atacante, copia)` una sola vez por golpe.
5. Evitar recursión (la Pinchorroca no debe devolver golpes al ser golpeada por su propia retaliación), doble daño con el daño de contacto, y valores raros en jefes/gargantuares.

## 6. Bloqueo

- Falta confirmar que `+0x0c` es siempre el zombi que muerde (no un zombi arbitrario) en el contexto de "Los orígenes".
- Falta confirmar el tamaño exacto del `DamageInfo` para asignar memoria suficiente (el host usa 32 bytes para el Gargantuar; el `DamageInfo` real tiene vectores desde `+0x2c`, así que 32 bytes puede ser insuficiente para una copia profunda).
- Falta localizar cómo construye el `DamageInfo` el código que muerde una planta (quién llama a `Plant::TakeDamage` por vtable) para asegurar que la retaliación no se dispara en casos no deseados (jefes, gargantuares).
- Por estas razones no se ha tocado código: una versión a medias arriesga caídas del invitado. El aguante (10×) y el daño (1.5×) siguen como en M0.9.8.

## 7. Siguiente paso recomendado

1. Prueba jugando del usuario: confirmar que la Pinchorroca aguanta 10× y hace 1.5× de daño (ya configurado por datos). Registrar en `PROBAR_GRIETA/registros/ultima_partida.log`.
2. Antes de implementar "devolver golpes": trazado dinámico del invitado para capturar el `DamageInfo` real de un mordisco a una Pinchorroca y confirmar tamaño y atacante. Sin inventar offsets.
3. Si la traza confirma tamaño y atacante, implementar el diseño seguro (sección 5) en `level_tools.cpp` + `first_food.cpp`, y marcar "built, waiting for user test".

## 8. Evidencia de solo lectura

- Hotpackage: `PROBAR_GRIETA/mod_hotpackage/plantproperties.rton` (`SpikerockProps`), `planttypes.rton` (`classic_spikerock`).
- Binario invitado: `PVZ2PCNative/GameVersions/cac41.../libPVZ2.so` (ARM32, despojado).
- RE previa: `REGISTROS DE PROJECTO/NUTRIENTES_ORIGENES_2026-12-24.md` (secciones "Pinchorroca").
- Código host: `pvz2native/src/mods/level_tools.cpp` (hook 4, `kTakeDamageVa`), `first_food.cpp` (`g_damage`, `kTakeDamageVa`).