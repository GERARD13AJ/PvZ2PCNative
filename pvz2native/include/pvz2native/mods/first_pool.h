/* SPDX-License-Identifier: MIT */
/* The first game's pool: PvZ 2 only has a tide that covers whole columns. */
#ifndef PVZ2NATIVE_MODS_FIRST_POOL_H
#define PVZ2NATIVE_MODS_FIRST_POOL_H

#ifdef __cplusplus
extern "C" {
#endif

void pvz2_first_pool_on_level(const char *name);
int pvz2_first_pool_hook_at(unsigned va);
void pvz2_first_pool_on_hook(int hook, unsigned r0, unsigned r1, unsigned r4);

#ifdef __cplusplus
}
#endif

#endif
