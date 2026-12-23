/* SPDX-License-Identifier: MIT */
/* The first game's roof: its first five columns go uphill, which no lawn of PvZ 2 does. */
#ifndef PVZ2NATIVE_MODS_FIRST_ROOF_H
#define PVZ2NATIVE_MODS_FIRST_ROOF_H

#ifdef __cplusplus
extern "C" {
#endif

void pvz2_first_roof_on_level(const char *name);
/* Where a touch has just become a place of the lawn. */
int pvz2_first_roof_hook_at(unsigned va);
void pvz2_first_roof_on_touch(unsigned point);
/* hook: 3 the lawn starts being drawn, 4 an entry over it, 5 an entry of it (see extra_world). */
void pvz2_first_roof_on_draw(int hook, unsigned entry, unsigned graphics);
/* For the camera: rows from the top of the lawn to its lowest corner, and rows all of it is
 * drawn higher than on other lawns. 0 if the lawn is not a roof. */
int pvz2_first_roof_view(float *rows, float *up);

#ifdef __cplusplus
}
#endif

#endif
