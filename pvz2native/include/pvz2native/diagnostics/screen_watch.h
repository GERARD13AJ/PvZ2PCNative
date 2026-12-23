/* SPDX-License-Identifier: MIT */
/* Names the game's own open screens in the real-time log (M0.8.72). */
#ifndef PVZ2NATIVE_DIAGNOSTICS_SCREEN_WATCH_H
#define PVZ2NATIVE_DIAGNOSTICS_SCREEN_WATCH_H
#ifdef __cplusplus
extern "C" {
#endif
/* Once per frame, on the game thread, between game calls. Only reads. */
void pvz2_screen_watch_tick(int frame_index);
#ifdef __cplusplus
}
#endif
#ifdef __cplusplus
#include <cstdint>
#include <string>
/* C++ class name of a live game object ("ZombieBasic"); "" when unreadable. */
std::string pvz2_guest_class_name(std::uint32_t object);
#endif
#endif
