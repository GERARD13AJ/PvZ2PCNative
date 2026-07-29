/* SPDX-License-Identifier: MIT */
/* Custom mouse cursor loading from an SVG file (.svg) or local asset.
 * Uses libresvg dynamically if present to render a crisp high-DPI cursor. */

#ifndef PVZ2NATIVE_GFX_CURSOR_H
#define PVZ2NATIVE_GFX_CURSOR_H

#ifdef __cplusplus
extern "C" {
#endif

void pvz2_init_custom_cursor(void);
void pvz2_cleanup_custom_cursor(void);

#ifdef __cplusplus
}
#endif

#endif /* PVZ2NATIVE_GFX_CURSOR_H */
