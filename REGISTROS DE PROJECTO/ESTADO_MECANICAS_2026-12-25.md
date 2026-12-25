# ESTADO DE MECÁNICAS — 2026-12-25 (motor M0.9.9)

Leyenda: INV=Investigado, DC=Diagnóstico confirmado, IMP=Implementado, CMP=Compilado, TA=Tests automáticos, PPJ=Pendiente de prueba jugando, VJ=Verificado jugando, BLQ=Bloqueado (con justificación).

## Tabla maestra (símbolos)

| Mecánica | Estado |
|---|---|
| remove_all_plants (F8) | 🔬 IMP, CMP, ⏳ PPJ |
| clear_map (F8) | 🔬 IMP, CMP, ⏳ PPJ |
| kill_all (F8) diagnóstico | 🔬 IMP, CMP, ⏳ PPJ |
| Seta Solar nutriente (450 soles) | 🔬 IMP, CMP, ⏳ PPJ |
| Nutriente del Cactus | 🔬 IMP, CMP, ⏳ PPJ |
| Hipnoseta -> Gargantúa | 🔬 IMP, CMP, ⏳ PPJ |
| Zombi bailón + bailarines | 🔬 INV |
| Starfruit (5 direcciones) | 🔬 INV |
| Mazorcañón (Cob Cannon) | 🔬 INV |
| Pinchorroca (thorns) | 🔬 INV/BLQ |
| Cebolla Aturdidora (Stunion) | 🔬 INV |
| Trebolador (Blover) + zombis voladores | 🔬 INV |
| Petaseta | ❌ Sin investigar |
| Seta Congelada | ❌ Sin investigar |
| Magnetoseta | 🔬 INV | Framework PlantMagnetShroom (cost 100, recharge3). Pendiente investigación completa. |
| Magnetoseta Dorada | ❌ Sin investigar (no está en hotpackage base) |
| Plantorcha (multiplicación de disparos) | 🔬 INV | Framework PlantTorchwood: special (rect) + damage 20 + explode row burns (damage 900, manual). Multiplicación de disparos es propio del PvZ1; PvZ2 convierte guisantes en bolas de fuego. Pendiente. |
| Tripitidora | 🔬 INV | Framework PlantThreepeater: proyectil ThreepeaterPeaDefault, multilane, cost 300. Pendiente investigación completa. |
| Nuez Cascarrabias | 🔬 INV | Framework PlantWallnut (armor2, recharge2, cost 50). Pendiente investigación completa. |
| Calabaza (capas/transparencia) | 🔬 INV | Framework PlantPumpkin (armor2, recharge2, cost 150). Transparencia/capas pendiente. |
| Cactus y sus habilidades | 🔬 INV | Framework PlantCactus: 3 acciones (normal, plantfood, air attack). Datos en hotpackage. Pendiente investigación completa. |
| Bipetidora | ❌ Sin investigar |
| Frustrella | ❌ Sin investigar |
| Carnívora | ❌ Sin investigar |
| Hoja paraguas | ❌ Sin investigar |
| Planterna | ❌ Sin investigar |
| Imán de oro | ❌ Sin investigar |
| Grano de café | ❌ Sin investigar |
| Auditoría de inventario y nutrientes | ❌ Sin investigar |
| Capturas reales M0.9.9 | ⏳ PPJ |
| Publicación de la Release 0.3.16 | ⏳ BLQ |
| JUGAR principal | ✅ Protegido |

## Núcleo (ya entregado, pendiente de prueba jugando)

| Mecánica | Estado | Notas |
|---|---|---|
| remove_all_plants (F8) | IMP, CMP, PPJ | Fix de resolución de plantas en level_tools.cpp (g_ref/object_of/plants_in_cell). Binario bdb7ab6b. |
| clear_map (F8) | IMP, CMP, PPJ | Elimina zombis y después plantas. Mismo fix. |
| kill_all (F8) diagnóstico | IMP, CMP, PPJ | Registra found, bosses, mowed, dead, killed. |
| Seta Solar nutriente (450 soles) | IMP, CMP, PPJ | Verificado en código. |
| Nutriente del Cactus | INV/IMP, CMP, PPJ | Datos en hotpackage. |
| Hipnoseta -> Gargantúa | IMP, CMP, PPJ | Seguimiento (Hypno.gargantuar) + daño vía TakeDamage (25/tick). NO verificado jugando. Notas de Release corregidas a "mecánica implementada, pendiente de verificación". |
| Zombi bailón + bailarines | INV | Código de invocación existe (answer_the_hypno). Pendiente verificar. |

## Plantas / mecánicas pendientes

| Mecánica | Estado | Notas |
|---|---|---|
| Starfruit (5 direcciones) | INV | Datos confirmados: framework PlantStarFruit, PlantStats range 5way, StarFruitShot, Plant Food 10 proyectiles. No hay override en LIKE/RULES; se hereda del PvZ 2 base. Investigación en investigacion/INVESTIGACION_STARFRUIT_2026-12-25.md. Pendiente prueba jugando. |
| Mazorcañón (Cob Cannon) | INV | Datos correctos (TriggerType manual, ClassicCob, 1800/3x3). Investigación en investigacion/INVESTIGACION_COB_CANNON_2026-12-25.md. VA del invitado no localizadas (binario despojado). Pendiente prueba jugando. |
| Pinchorroca (thorns) | INV/BLQ | Datos (10x vida, 1.5x daño) OK. Framework PlantSpikerock del invitado no hace retaliación. Investigación en investigacion/INVESTIGACION_PINCHORROCA_2026-12-25.md. Implementación bloqueada: falta verificar tamaño del DamageInfo y atacante real. |
| Cebolla Aturdidora (Stunion) | INV | Frameworks distintos confirmados: PlantStunion (stun 12 s, gas, veneno) vs PlantChilibean (damage 500, stun 7 s). Ninguna en LIKE. Investigación en investigacion/INVESTIGACION_CEBOLLA_ATURDIDORA_2026-12-25.md. Pendiente prueba jugando. |
| Trebolador (Blover) + zombis voladores | INV | Niebla manejada en host (first_music/extra_world). Zombis voladores controlados por binario. |
| Petaseta | INV | Pendiente. |
| Seta Congelada | INV | Pendiente. |
| Magnetoseta | INV | Pendiente. |
| Magnetoseta Dorada | INV/BLQ | Falta en inventario según usuario. Investigar existencia en catálogo. |
| Plantorcha (multiplicación de disparos) | INV | Intentar recuperar la mecánica solicitada. No sustituir automáticamente por "convierte guisantes en bolas de fuego". |
| Tripitidora | INV | Pendiente. |
| Nuez Cascarrabias | INV | Pendiente. |
| Calabaza (capas/transparencia) | INV | Pendiente. |
| Ajo (comportamiento PvZ1) | INV | PvZ 2 base hace cambio de fila (GarlicSubsystem, GarlicAffectedZombieRecord). Comportamiento PvZ1 (parar, girar, envenenar) no está en el invitado; requiere código host. Investigación en investigacion/INVESTIGACION_AJO_2026-12-25.md. |
| Auditoría completa de inventario y nutrientes | INV | Comparar catálogo, identificadores, recursos, plantas disponibles. No desbloquear/añadir plantas automáticamente. |

## Sistemas

| Sistema | Estado | Notas |
|---|---|---|
| Capturas reales M0.9.9 | PPJ | Requieren ejecución manual por el usuario. |
| Publicación de la Release 0.3.16 | BLQ | Requiere autorización del usuario. Sigue draft+prerelease. |
| JUGAR principal | Protegido | sha 6ef0a3a0... (M0.8.64) intacto. No modificar. |
EOF
echo "written"