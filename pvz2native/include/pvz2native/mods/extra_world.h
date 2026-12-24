/* SPDX-License-Identifier: MIT */
/* Pictures and the "scorched" difficulty mark for a world supplied by a
 * hot-package overlay (M0.8.76). Inactive unless the overlay folder has
 * textures/patches.txt; the game's own files are never written. */
#ifndef PVZ2NATIVE_MODS_EXTRA_WORLD_H
#define PVZ2NATIVE_MODS_EXTRA_WORLD_H

#ifdef __cplusplus
extern "C" {
#endif

enum { PVZ2_TEXTURE_RGB = 0, PVZ2_TEXTURE_ALPHA = 1, PVZ2_TEXTURE_RGBA = 2 };

/* After an atlas was uploaded to the bound texture: paints the overlay's
 * pictures over it when `source` is exactly the atlas they were made for.
 * `target`/`format` are the GL values of that upload. Without `source` the
 * game fills the texture later, in consecutive pieces: see the next one. */
void pvz2_texture_patch(int kind, unsigned target, unsigned format, int w, int h, const void *source,
                        unsigned bytes);
/* After a piece of the bound texture was uploaded. */
void pvz2_texture_patch_part(unsigned target, int x, int y, int w, int h, const void *source);

/* The game deletes a texture. A picture that depends on the World Keys held is painted again on
 * its atlas when they change (M0.8.87), and that must not be on another one with the same number. */
void pvz2_texture_gone(unsigned texture);

/* Difficulty 6 = one scorched chile in the first of the usual five places; 7 = two (M0.8.95). */
int pvz2_extra_world_hook_at(unsigned va);
void pvz2_extra_world_on_difficulty(int hook, unsigned sp, unsigned index);
void pvz2_extra_world_tick(void);

/* Fog of the first game (M0.8.78) in the levels of textures/fog.txt. on_draw is
 * called while the board is drawn, sorted by layer, for every thing in it;
 * around_draw before and after each GL draw. */
void pvz2_extra_world_on_draw(int hook, unsigned entry, unsigned graphics);
void pvz2_extra_world_around_draw(int after);
/* A blover blew: the fog leaves for some seconds. */
void pvz2_extra_world_blow_fog(void);

/* The game opened levels/<name>.rton: textures/camera.txt lists the ones with a
 * lawn of the first game, which are seen from closer (M0.8.77). */
void pvz2_extra_world_on_level(const char *name);
/* How far the camera goes to show the street, from what the game would do (M0.8.83). */
int pvz2_extra_world_street(int games);

#ifdef __cplusplus
}
#endif
#endif
