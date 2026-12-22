/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_MODS_SANDBOX_TOOLKIT_H
#define PVZ2NATIVE_MODS_SANDBOX_TOOLKIT_H

#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Built-in Mod Menu mod (legacy internal name sandbox_toolkit). Profile-scoped
 * host overlay opened with F8. Monedas/gemas en cantidad enorme se piden aqui y
 * se aplican a pp.dat al siguiente inicio (mod_menu_resources); el resto de
 * controles de gameplay esperan hooks verificados. */
void pvz2_sandbox_toolkit_init(int enabled, const char *profile_data_dir);
void pvz2_sandbox_toolkit_set_userdata(const char *userdata_dir);
int pvz2_sandbox_toolkit_handle_event(const SDL_Event *event);
int pvz2_sandbox_toolkit_visible(void);
int pvz2_sandbox_toolkit_consume_capture_request(void);
void pvz2_sandbox_toolkit_capture_result(int success, const char *detail);
void pvz2_sandbox_toolkit_render(SDL_Window *window, unsigned frame_number,
                                 double fps, double frame_interval_ms,
                                 const char *runtime_status);

#ifdef __cplusplus
}
#endif

#endif
