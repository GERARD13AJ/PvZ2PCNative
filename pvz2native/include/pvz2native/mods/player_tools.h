/* SPDX-License-Identifier: MIT */
/* Mod menu: the player's coins, gems and plants, changed while the game runs (M0.8.84).
 * Local and offline; it calls the game's own functions, never its shop. */
#ifndef PVZ2NATIVE_MODS_PLAYER_TOOLS_H
#define PVZ2NATIVE_MODS_PLAYER_TOOLS_H

#ifdef __cplusplus
extern "C" {
#endif

int pvz2_player_tools_supported(void); /* 0: other game version, or its code differs */
/* What the player has now; 0 while no player is loaded. */
int pvz2_player_tools_balances(int *coins, int *gems);
void pvz2_player_tools_add(int coins, int gems);

/* Spending takes nothing away. May be set before the game is loaded. */
enum { PVZ2_KEEP_COINS = 0, PVZ2_KEEP_GEMS, PVZ2_KEEP_COUNT };
void pvz2_player_tools_keep(int what, int on);
/* Up to the most there may be, which nothing here goes past. */
void pvz2_player_tools_fill(int what);
int pvz2_player_tools_most(void);

/* Every plant but those the shop only sells for real money. For good: it is saved. */
void pvz2_player_tools_unlock_plants(void);
enum { PVZ2_PLANTS_IDLE = 0, PVZ2_PLANTS_RUNNING, PVZ2_PLANTS_DONE, PVZ2_PLANTS_FAILED };
int pvz2_player_tools_plants_state(int *added);

/* One plant, for good, as the game gives it; only between frames. 1: the player has it now and had not.
 * 0: it could not be. Never one the shop only sells for real money. */
int pvz2_player_tools_give_plant(const char *name);

unsigned pvz2_player_tools_player(void); /* where the player is, or 0; only between frames */
void pvz2_player_tools_tick(void); /* game thread, between frames */

#ifdef __cplusplus
}
#endif
#endif
