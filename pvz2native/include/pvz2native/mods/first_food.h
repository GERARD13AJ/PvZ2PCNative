/* SPDX-License-Identifier: MIT */
/* What Plant Food does in the first game's world besides what PvZ 2 already does with it, as the
 * user wants it (REGISTROS DE PROJECTO/NUTRIENTES_ORIGENES_2026-12-24.md). */
#ifndef PVZ2NATIVE_MODS_FIRST_FOOD_H
#define PVZ2NATIVE_MODS_FIRST_FOOD_H

#ifdef __cplusplus
extern "C" {
#endif

/* reg: the register the hook reads and, if it is one that answers, gets its new value. */
int pvz2_first_food_hook_at(unsigned va, int *reg, int *answers);
/* Leaves the answer in the word under sp. */
void pvz2_first_food_on_hook(int hook, unsigned value, unsigned sp);
void pvz2_first_food_tick(void);

#ifdef __cplusplus
}
#endif

#endif
