/* SPDX-License-Identifier: MIT */
/* Mummy Memory (Ancient Egypt days 7, 16 and 23): the last cards always have a partner. */
#ifndef PVZ2NATIVE_MODS_MUMMY_CARDS_H
#define PVZ2NATIVE_MODS_MUMMY_CARDS_H

#ifdef __cplusplus
/* The symbol for the next card. chosen: the game's own choice. counts: cards of each symbol
 * dealt before this one. left: cards still to deal, this one included; 0 or less, unknown. */
int pvz2_mummy_cards_choose(int chosen, const int *counts, int types, int left, unsigned dice);
/* Cards of the waves of the level with that many symbols, without the tutorial's; 0, not ours. */
int pvz2_mummy_cards_total(int types);
extern "C" {
#endif
int pvz2_mummy_cards_hook_at(unsigned va);
/* The game has dealt a card and is about to count it. Gives the symbol it has in the end. */
unsigned pvz2_mummy_cards_dealt(unsigned module, unsigned camel, unsigned type, unsigned types);
#ifdef __cplusplus
}
#endif
#endif
