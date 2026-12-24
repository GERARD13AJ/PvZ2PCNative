/* SPDX-License-Identifier: MIT */
/* The fourth button of the mode screen: it opens the minigame menu the game still has
 * inside (M0.8.85). The button and the levels are data, see tools/minigames.py. */
#ifndef PVZ2NATIVE_MODS_MINIGAMES_H
#define PVZ2NATIVE_MODS_MINIGAMES_H

#ifdef __cplusplus
extern "C" {
#endif

void pvz2_minigames_tick(void); /* game thread, between frames */

/* Used by the code translator. 1: the mode screen is up (r4). 2: one of its buttons (r1).
 * 3: the menu takes the mode r1 of the list at r5+0x1c, and gets the answer in r1. */
int pvz2_minigames_hook_at(unsigned va);
void pvz2_minigames_on_hook(int hook, unsigned value);
unsigned pvz2_minigames_mode(unsigned first, unsigned config);

#ifdef __cplusplus
}
#endif
#endif
