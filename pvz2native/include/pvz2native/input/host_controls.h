/* SPDX-License-Identifier: MIT */
/* Mouse wheel, keyboard pointer and gamepad (M0.8.72). The game only knows
 * touches: the wheel becomes a finger drag, and the pointer keys and the
 * gamepad become a mouse, so every screen (and the F8 panel) takes them. */
#ifndef PVZ2NATIVE_INPUT_HOST_CONTROLS_H
#define PVZ2NATIVE_INPUT_HOST_CONTROLS_H

#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

/* `which` of the mouse events made here, to tell them from the real mouse. */
#define PVZ2_CONTROLS_MOUSE_ID 0x50565A32u

typedef void (*Pvz2TouchSink)(int phase, int x, int y);

/* `move_cursor` = 0 leaves the PC's own cursor alone (automated tests). */
void pvz2_controls_init(int move_cursor);
/* Returns 1 when the event was a control and must not go anywhere else. */
int pvz2_controls_handle_event(const SDL_Event *event);
/* A wheel step at game position (x,y); dx/dy in wheel notches. */
void pvz2_controls_wheel(int x, int y, float dx, float dy);
/* 1: the wheel, Page keys and right stick do nothing (a level being played). */
void pvz2_controls_block_scroll(int blocked);
/* Once per frame, after the events. */
void pvz2_controls_tick(SDL_Window *window, float dt, int game_w, int game_h, Pvz2TouchSink sink);
/* Test only: holds a key down for some frames. */
void pvz2_controls_test_key(int scancode, int frames);
int pvz2_controls_selftest(void);

#ifdef __cplusplus
}
#endif
#endif
