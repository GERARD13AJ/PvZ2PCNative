/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_MODS_WORLDKEYS_MAP_H
#define PVZ2NATIVE_MODS_WORLDKEYS_MAP_H

#ifdef __cplusplus
extern "C" {
#endif

/* The two World Keys widgets 8.8.1 has on its maps and 13.5.2 lost: the key
 * counter beside the gems and the "use key" button in the preview window of a
 * locked world. Drawn by the host over the finished frame; the logic is in
 * runtime/worldkeys.cpp. */

/* x,y,w,h: the game's rectangle in the drawable (origin top-left). */
void pvz2_worldkeys_map_render(int drawable_w, int drawable_h, int x, int y, int w, int h);

/* Offers a touch (PVZ2_TOUCH_*, in game coordinates of a game_w x game_h
 * surface). Returns 1 when the button took it and the game must not see it. */
int pvz2_worldkeys_map_touch(int action, int x, int y, int game_w, int game_h);

/* A sign over the game for a few seconds, with its own lettering: a title and what was won (UTF-8). Any thread. */
void pvz2_sign_show(const char *title, const char *text);
/* Paints that sign alone into a PNG, to look at it without the game. 0 if it could not. */
int pvz2_sign_picture(const char *title, const char *text, const char *png);

#ifdef __cplusplus
}
#endif

#endif /* PVZ2NATIVE_MODS_WORLDKEYS_MAP_H */
