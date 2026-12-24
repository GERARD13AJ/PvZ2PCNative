/* SPDX-License-Identifier: MIT */
/* Rules of the first game that PvZ 2 does not have: on the roof nothing grows without a
 * flower pot, and its ice-shroom does not leave blocks of ice behind. */
#ifndef PVZ2NATIVE_MODS_FIRST_RULES_H
#define PVZ2NATIVE_MODS_FIRST_RULES_H

#ifdef __cplusplus
extern "C" {
#endif

void pvz2_first_rules_on_level(const char *name);
/* reg: the register the hook reads and, if it is one that answers, gets its new value. */
int pvz2_first_rules_hook_at(unsigned va, int *reg, int *answers);
/* Leaves the answer in the word under sp. */
void pvz2_first_rules_on_hook(int hook, unsigned value, unsigned sp);
/* hook: 3 the lawn starts being drawn, 5 an entry of it (see extra_world). */
void pvz2_first_rules_on_draw(int hook, unsigned entry);
/* Whether this thing of the lawn is a flower pot (or a lily pad), and whether it stands on one. */
int pvz2_first_rules_is_pot(unsigned thing);
int pvz2_first_rules_on_pot(unsigned thing);
/* Whether the player has met this plant of the first game (classic_...), and its world is on. */
int pvz2_first_rules_has_met(const char *plant);
void pvz2_first_rules_tick(void);

#ifdef __cplusplus
}
#endif

#endif
