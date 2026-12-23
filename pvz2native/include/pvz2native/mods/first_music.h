/* SPDX-License-Identifier: MIT */
/* Plays the songs a mod folder brings (music/songs.txt) in the levels it names,
 * mixed over the game's own sound, and its sound effects in place of the game's
 * there. Neither is ever part of the engine. It also writes down, in every
 * level, each sound the game asks for and whether it had it. */
#ifndef PVZ2NATIVE_MODS_FIRST_MUSIC_H
#define PVZ2NATIVE_MODS_FIRST_MUSIC_H

#ifdef __cplusplus
extern "C" {
#endif

void pvz2_first_music_on_level(const char *name); /* the game opened this level's file */
void pvz2_first_music_tick(void);                 /* game thread, between frames */
int pvz2_first_music_hook_at(unsigned va);
void pvz2_first_music_on_hook(int hook, unsigned sp, unsigned r0);
int pvz2_first_music_play(const char *sound); /* a sound of the mod folder by its event's name */
/* SDL's audio thread: adds to what the game already put in the block. */
void pvz2_first_music_mix(void *stream, int bytes, int channels, int rate, int bits);

#ifdef __cplusplus
}
#endif

#endif
