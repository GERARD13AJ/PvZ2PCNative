/* SPDX-License-Identifier: MIT */
/* Mod menu: one-hit zombies, sun, seed packets and skip level (M0.8.73). Local and
 * offline; they drive the game's own damage, death and wave code. */
#ifndef PVZ2NATIVE_MODS_LEVEL_TOOLS_H
#define PVZ2NATIVE_MODS_LEVEL_TOOLS_H

#ifdef __cplusplus
extern "C" {
#endif

int pvz2_level_tools_supported(void); /* 0: other game version, or its code differs */
int pvz2_level_tools_in_level(void);
/* 1 while the lawn takes the touches: a scroll gesture there would plant. */
int pvz2_level_tools_on_lawn(void);

/* Switches; all off at every start. */
enum { PVZ2_TOOL_ONE_HIT = 0, PVZ2_TOOL_SUN, PVZ2_TOOL_NO_RECHARGE, PVZ2_TOOL_FREE_PLANTS,
       PVZ2_TOOL_PLANT_FOOD, PVZ2_TOOL_STRONG_PLANTS, PVZ2_TOOL_NO_WAVES,
       PVZ2_TOOL_FREE_POWERS, PVZ2_TOOL_ENDLESS_POWERS, PVZ2_TOOL_COUNT };
int pvz2_level_tools_get(int tool);
void pvz2_level_tools_set(int tool, int on);

/* Where else goes the plant the player puts, and the plant food given: nowhere (at every start), the
 * rest of the row, of the column, or the whole lawn. */
enum { PVZ2_AREA_PLANT = 0, PVZ2_AREA_FOOD, PVZ2_AREA_COUNT };
enum { PVZ2_AREA_ONE = 0, PVZ2_AREA_ROW, PVZ2_AREA_COLUMN, PVZ2_AREA_ALL };
int pvz2_level_tools_area(int what);
void pvz2_level_tools_set_area(int what, int area);

/* The clock of the level: 1 is the game's own, which then decides (it has its fast button). */
float pvz2_level_tools_speed(void);
void pvz2_level_tools_set_speed(float speed);

void pvz2_level_tools_kill_all(void); /* the zombies on the lawn now, but no Zomboss */
void pvz2_level_tools_remove_all_plants(void); /* every plant on the lawn, leaving zombies */
void pvz2_level_tools_clear_map(void); /* plants and zombies on the lawn */

/* Ends the finger power in use (lightning, ice, throwing...): an endless one has no other end. */
void pvz2_level_tools_end_power(void);

/* Won at once, with or without waves. */
enum { PVZ2_SKIP_IDLE = 0, PVZ2_SKIP_RUNNING, PVZ2_SKIP_WON, PVZ2_SKIP_FAILED };
void pvz2_level_tools_skip_level(void);
int pvz2_level_tools_skip_state(void);

void pvz2_level_tools_tick(void); /* game thread, between frames */

/* Used by the code translator: is there a hook at this address, and run it. The two values are r0 and
 * r1 up to the fourth; then r0 (r2 when planting, r4 when feeding) and the stack. WON answers under it. */
enum { PVZ2_LEVEL_HOOK_WON = 5, PVZ2_LEVEL_HOOK_PLANTING, PVZ2_LEVEL_HOOK_PLANTED, PVZ2_LEVEL_HOOK_FED };
int pvz2_level_tools_hook_at(unsigned va);
void pvz2_level_tools_on_hook(int hook, unsigned r0, unsigned r1);

#ifdef __cplusplus
}
#endif
#endif
