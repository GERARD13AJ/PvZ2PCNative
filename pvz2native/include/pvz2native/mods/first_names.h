/* SPDX-License-Identifier: MIT */
/* The first game's plants are copies of PvZ 2's with their own name, "classic_<name>".
 * The game asks for some plants by name ("is this a gravebuster?"): here the copy
 * answers with the name of the plant it comes from. */
#ifndef PVZ2NATIVE_MODS_FIRST_NAMES_H
#define PVZ2NATIVE_MODS_FIRST_NAMES_H

#ifdef __cplusplus
extern "C" {
#endif

/* 0, or a hook: `object` is the register to hand over and `out` the one that takes the
 * word left at sp - 4. */
int pvz2_first_names_hook_at(unsigned va, int *object, int *out);
void pvz2_first_names_on_hook(int hook, unsigned object, unsigned value, unsigned sp);

#ifdef __cplusplus
}
#endif

#endif
