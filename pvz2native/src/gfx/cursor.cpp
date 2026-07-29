// SPDX-License-Identifier: MIT
/* Loads a custom SVG mouse cursor and renders it at high DPI using libresvg,
 * converting premultiplied RGBA into an SDL color cursor. */

#include <pvz2native/gfx/cursor.h>
#include <pvz2native/config.h>

#include <SDL.h>
#include <dlfcn.h>
#include <unistd.h>
#include <cstdio>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>

namespace {

SDL_Cursor *g_custom_cursor = nullptr;
void *g_resvg_handle = nullptr;

struct resvg_options;
struct resvg_render_tree;

struct resvg_transform {
    float a;
    float b;
    float c;
    float d;
    float e;
    float f;
};

struct resvg_size {
    float width;
    float height;
};

typedef resvg_options* (*fn_resvg_options_create)(void);
typedef void (*fn_resvg_options_destroy)(resvg_options*);
typedef int32_t (*fn_resvg_parse_tree_from_file)(const char*, const resvg_options*, resvg_render_tree**);
typedef resvg_size (*fn_resvg_get_image_size)(const resvg_render_tree*);
typedef void (*fn_resvg_render)(const resvg_render_tree*, resvg_transform, uint32_t, uint32_t, char*);
typedef void (*fn_resvg_tree_destroy)(resvg_render_tree*);

bool load_svg_cursor(const char *path) {
    void *h = dlopen("libresvg.so", RTLD_NOW);
    if (!h) h = dlopen("libresvg.so.0.47", RTLD_NOW);
    if (!h) h = dlopen("libresvg.so.0", RTLD_NOW);
    if (!h) {
        printf("cursor: libresvg not available, keeping default system cursor\n");
        return false;
    }
    g_resvg_handle = h;

    auto opt_create = (fn_resvg_options_create)dlsym(h, "resvg_options_create");
    auto opt_destroy = (fn_resvg_options_destroy)dlsym(h, "resvg_options_destroy");
    auto parse_file = (fn_resvg_parse_tree_from_file)dlsym(h, "resvg_parse_tree_from_file");
    auto get_size = (fn_resvg_get_image_size)dlsym(h, "resvg_get_image_size");
    auto render = (fn_resvg_render)dlsym(h, "resvg_render");
    auto tree_destroy = (fn_resvg_tree_destroy)dlsym(h, "resvg_tree_destroy");

    if (!opt_create || !opt_destroy || !parse_file || !get_size || !render || !tree_destroy) {
        printf("cursor: missing symbols in libresvg, keeping default cursor\n");
        dlclose(h);
        g_resvg_handle = nullptr;
        return false;
    }

    resvg_options *opt = opt_create();
    resvg_render_tree *tree = nullptr;
    int32_t err = parse_file(path, opt, &tree);
    if (err != 0 || !tree) {
        printf("cursor: failed to parse SVG '%s' (err %d)\n", path, err);
        opt_destroy(opt);
        dlclose(h);
        g_resvg_handle = nullptr;
        return false;
    }

    resvg_size sz = get_size(tree);
    if (sz.width <= 0.0f || sz.height <= 0.0f) {
        sz.width = 512.0f;
        sz.height = 512.0f;
    }

    /* 48x48: 1.5x standard desktop cursor size, sharp and beautiful. */
    const uint32_t W = 48;
    const uint32_t H = 48;
    std::vector<uint8_t> pixels(W * H * 4, 0);

    resvg_transform transform = {
        (float)W / sz.width, 0.0f,
        0.0f, (float)H / sz.height,
        0.0f, 0.0f
    };
    render(tree, transform, W, H, (char *)pixels.data());

    tree_destroy(tree);
    opt_destroy(opt);

    /* Un-premultiply alpha so SDL blending works cleanly without darkened fringes. */
    for (size_t i = 0; i < pixels.size(); i += 4) {
        uint8_t r = pixels[i + 0];
        uint8_t g = pixels[i + 1];
        uint8_t b = pixels[i + 2];
        uint8_t a = pixels[i + 3];
        if (a > 0 && a < 255) {
            pixels[i + 0] = (uint8_t)std::min(255, (r * 255) / a);
            pixels[i + 1] = (uint8_t)std::min(255, (g * 255) / a);
            pixels[i + 2] = (uint8_t)std::min(255, (b * 255) / a);
        }
    }

    uint32_t rmask = 0x000000ff;
    uint32_t gmask = 0x0000ff00;
    uint32_t bmask = 0x00ff0000;
    uint32_t amask = 0xff000000;
    SDL_Surface *surf = SDL_CreateRGBSurfaceFrom(pixels.data(), W, H, 32, W * 4,
                                                 rmask, gmask, bmask, amask);
    if (!surf) {
        printf("cursor: SDL_CreateRGBSurfaceFrom failed: %s\n", SDL_GetError());
        return false;
    }

    /* Hotspot coordinate calculation: in cursor.svg the pointer tip is at (109.57, 25.71)
     * within a 512x512 viewBox (~21.4% X, ~5.0% Y), which maps precisely to (10, 2) at 48x48. */
    int hot_x = (int)(W * 109.57f / 512.0f);
    int hot_y = (int)(H * 25.71f / 512.0f);
    if (hot_x >= (int)W) hot_x = 0;
    if (hot_y >= (int)H) hot_y = 0;

    SDL_Cursor *cursor = SDL_CreateColorCursor(surf, hot_x, hot_y);
    SDL_FreeSurface(surf);

    if (!cursor) {
        printf("cursor: SDL_CreateColorCursor failed: %s\n", SDL_GetError());
        return false;
    }

    if (g_custom_cursor) {
        SDL_FreeCursor(g_custom_cursor);
    }
    g_custom_cursor = cursor;
    SDL_SetCursor(g_custom_cursor);
    printf("cursor: custom %ux%u color cursor active from '%s' (hotspot %d,%d)\n",
           W, H, path, hot_x, hot_y);
    return true;
}

}  // namespace

extern "C" void pvz2_init_custom_cursor(void) {
    const char *candidates[] = {
        pvz2_config()->cursor_path,
        "./cursor.svg",
        "cursor.svg"
    };

    for (const char *path : candidates) {
        if (path && path[0] != '\0' && access(path, R_OK) == 0) {
            printf("cursor: attempting load from '%s'\n", path);
            if (load_svg_cursor(path)) {
                return;
            }
        }
    }
}

extern "C" void pvz2_cleanup_custom_cursor(void) {
    if (g_custom_cursor) {
        SDL_FreeCursor(g_custom_cursor);
        g_custom_cursor = nullptr;
    }
    if (g_resvg_handle) {
        dlclose(g_resvg_handle);
        g_resvg_handle = nullptr;
    }
}
