/* SPDX-License-Identifier: MIT */
/* The first game's Zomboss, whole: its own animations, drawn by the engine, and its own
 * attacks. PvZ 2's robot stays in the level unseen, for its health bar and the victory. */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void pvz2_first_boss_on_level(const char *name);
/* before each thing of the board is drawn: 3 a new picture, 1 the lawn's list, 2 the screen's */
void pvz2_first_boss_on_draw(int hook, unsigned entry, unsigned graphics);
/* around each drawing call of the game */
void pvz2_first_boss_around_draw(int after);
/* once a frame, with the game stopped */
void pvz2_first_boss_tick(void);
/* the reference to a kind of zombie by its name, or 0; for the 13.5.2 only */
unsigned pvz2_first_boss_type_named(const char *name);

#ifdef __cplusplus
}
#endif
