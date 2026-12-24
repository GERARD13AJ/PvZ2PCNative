/* SPDX-License-Identifier: MIT */
/* The infinite world (M0.8.95, 13.5.2): one endless zone whose every round is in another world of the
 * game. Its data are made by tools/infinite_world.py; textures/infinite.txt in the hot-package folder
 * says what there is. Without that file none of this does anything. */
#ifndef PVZ2NATIVE_MODS_INFINITE_WORLD_H
#define PVZ2NATIVE_MODS_INFINITE_WORLD_H

#ifdef __cplusplus
extern "C" {
#endif

int pvz2_infinite_world_hook_at(unsigned va, int *reg, int *answers);
/* `value` is that register's; the answer, if the hook has one, goes to the word under `sp`. */
void pvz2_infinite_world_on_hook(int hook, unsigned value, unsigned sp);

/* The game asks for a file of the hot-package folder. 1: serve `out` instead of `rel`. `level` gets the
 * level whose rules a round has, or stays empty. */
int pvz2_infinite_world_serve(const char *rel, char *out, unsigned size, char *level, unsigned level_size);

/* How many of the game's worlds are finished (each gives a key), and how many keys it takes; 0 if there is no such world. */
int pvz2_infinite_world_level(const char *name); /* whether this is its level */
int pvz2_infinite_world_won(void);
unsigned pvz2_infinite_world_which(void); /* which keys are won, a bit each in the order of infinite.txt */
int pvz2_infinite_world_needed(void);
/* Mod menu: open it without the keys, until the game is closed. The save is not touched. */
void pvz2_infinite_world_no_keys(int on);
int pvz2_infinite_world_has_no_keys(void);
/* The game's text at this place is the name of this world: 1 if its island is still locked, 2 if it is open. 0: another name. */
int pvz2_infinite_world_lock(unsigned text);

void pvz2_infinite_world_tick(void); /* game thread, between frames */

#ifdef __cplusplus
}
#endif
#endif
