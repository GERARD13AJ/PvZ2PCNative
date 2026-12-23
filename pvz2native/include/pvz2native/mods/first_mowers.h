/* SPDX-License-Identifier: MIT */
/* Another machine for some lanes of a level: PvZ 2 has one kind for all of them. */
#ifndef PVZ2NATIVE_MODS_FIRST_MOWERS_H
#define PVZ2NATIVE_MODS_FIRST_MOWERS_H

#ifdef __cplusplus
extern "C" {
#endif

void pvz2_first_mowers_on_level(const char *name);
int pvz2_first_mowers_hook_at(unsigned va);
void pvz2_first_mowers_on_hook(int hook, unsigned r0, unsigned r1);

#ifdef __cplusplus
}
#endif

#endif
