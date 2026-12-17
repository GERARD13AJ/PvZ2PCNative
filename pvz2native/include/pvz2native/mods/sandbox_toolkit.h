/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_MODS_SANDBOX_TOOLKIT_H
#define PVZ2NATIVE_MODS_SANDBOX_TOOLKIT_H

#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Built-in, profile-scoped host overlay. It deliberately has no API to mutate
 * guest memory or game saves. Those controls must wait for verified game hooks. */
void pvz2_sandbox_toolkit_init(int enabled, const char *profile_data_dir);
int pvz2_sandbox_toolkit_handle_event(const SDL_Event *event);
int pvz2_sandbox_toolkit_consume_capture_request(void);
void pvz2_sandbox_toolkit_capture_result(int success, const char *detail);
void pvz2_sandbox_toolkit_render(SDL_Window *window, unsigned frame_number,
                                 double fps, double frame_interval_ms,
                                 const char *runtime_status);

#ifdef __cplusplus
}
#endif

#endif
