// SPDX-License-Identifier: MIT
/* Loads a custom SVG mouse cursor and renders it at high DPI using libresvg,
 * converting premultiplied RGBA into an SDL color cursor. */

#include <pvz2native/gfx/cursor.h>
#include <pvz2native/config.h>

#include <SDL.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#ifndef R_OK
#define R_OK 4
#endif
#define access _access
#else
#include <dlfcn.h>
#include <unistd.h>
#endif
#include <cstdio>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>

namespace {

void *open_resvg_library() {
#ifdef _WIN32
    HMODULE module = LoadLibraryA("resvg.dll");
    if (!module) module = LoadLibraryA("libresvg.dll");
    return reinterpret_cast<void *>(module);
#else
    void *module = dlopen("libresvg.so", RTLD_NOW);
    if (!module) module = dlopen("libresvg.so.0.47", RTLD_NOW);
    if (!module) module = dlopen("libresvg.so.0", RTLD_NOW);
    return module;
#endif
}

void *resolve_resvg_symbol(void *handle, const char *name) {
    if (!handle || !name) return nullptr;
#ifdef _WIN32
    return reinterpret_cast<void *>(
        GetProcAddress(reinterpret_cast<HMODULE>(handle), name));
#else
    return dlsym(handle, name);
#endif
}

void close_resvg_library(void *handle) {
    if (!handle) return;
#ifdef _WIN32
    FreeLibrary(reinterpret_cast<HMODULE>(handle));
#else
    dlclose(handle);
#endif
}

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
    void *h = open_resvg_library();
    if (!h) {
        printf("cursor: libresvg not available, keeping default system cursor\n");
        return false;
    }
    g_resvg_handle = h;

    auto opt_create = (fn_resvg_options_create)resolve_resvg_symbol(h, "resvg_options_create");
    auto opt_destroy = (fn_resvg_options_destroy)resolve_resvg_symbol(h, "resvg_options_destroy");
    auto parse_file = (fn_resvg_parse_tree_from_file)resolve_resvg_symbol(h, "resvg_parse_tree_from_file");
    auto get_size = (fn_resvg_get_image_size)resolve_resvg_symbol(h, "resvg_get_image_size");
    auto render = (fn_resvg_render)resolve_resvg_symbol(h, "resvg_render");
    auto tree_destroy = (fn_resvg_tree_destroy)resolve_resvg_symbol(h, "resvg_tree_destroy");

    if (!opt_create || !opt_destroy || !parse_file || !get_size || !render || !tree_destroy) {
        printf("cursor: missing symbols in libresvg, keeping default cursor\n");
        close_resvg_library(h);
        g_resvg_handle = nullptr;
        return false;
    }

    resvg_options *opt = opt_create();
    resvg_render_tree *tree = nullptr;
    int32_t err = parse_file(path, opt, &tree);
    if (err != 0 || !tree) {
        printf("cursor: failed to parse SVG '%s' (err %d)\n", path, err);
        opt_destroy(opt);
        close_resvg_library(h);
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

/* M0.8.45: a cursor drawn here, needing no file and no DLL -- like an Android
 * emulator's own pointer. The game was made for touch and never draws one, and
 * the Windows cursor can be anything (a player's thin crosshair vanished over
 * the lawn mid-level). A big white arrow with a black outline and a soft
 * shadow reads on every background the game has. Rasterised with 4x4
 * supersampling for clean edges. */
namespace builtin {

struct Pt { float x, y; };

/* Classic pointer, in a 32x32 design grid; the tip (hotspot) is at (2,2). */
const Pt kArrow[] = {{2.0f, 2.0f},   {2.0f, 25.0f},  {7.5f, 19.5f}, {11.5f, 28.5f},
                     {15.0f, 27.0f}, {11.0f, 18.5f}, {18.5f, 18.5f}};
constexpr int kArrowN = sizeof(kArrow) / sizeof(kArrow[0]);

bool inside(float x, float y) {
    bool in = false;
    for (int i = 0, j = kArrowN - 1; i < kArrowN; j = i++) {
        const Pt &a = kArrow[i], &b = kArrow[j];
        if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x) in = !in;
    }
    return in;
}

float edge_distance(float x, float y) {
    float best = 1e9f;
    for (int i = 0, j = kArrowN - 1; i < kArrowN; j = i++) {
        const Pt &a = kArrow[j], &b = kArrow[i];
        const float dx = b.x - a.x, dy = b.y - a.y;
        float t = ((x - a.x) * dx + (y - a.y) * dy) / (dx * dx + dy * dy);
        t = std::max(0.0f, std::min(1.0f, t));
        const float px = a.x + t * dx - x, py = a.y + t * dy - y;
        best = std::min(best, std::sqrt(px * px + py * py));
    }
    return best;
}

bool create(int size) {
    constexpr float kOutline = 1.6f;  /* black border width, design units */
    constexpr float kShadow = 1.4f;   /* shadow offset, design units */
    constexpr int kSub = 4;           /* supersampling per axis */
    const float unit = 32.0f / (float)size;
    std::vector<uint8_t> rgba((size_t)size * size * 4, 0);
    for (int py = 0; py < size; ++py) {
        for (int px = 0; px < size; ++px) {
            float r = 0, g = 0, b = 0, a = 0; /* premultiplied accumulation */
            for (int sy = 0; sy < kSub; ++sy) {
                for (int sx = 0; sx < kSub; ++sx) {
                    const float x = (px + (sx + 0.5f) / kSub) * unit;
                    const float y = (py + (sy + 0.5f) / kSub) * unit;
                    if (inside(x, y)) {                                   /* white fill */
                        r += 1; g += 1; b += 1; a += 1;
                    } else if (edge_distance(x, y) <= kOutline) {         /* black outline */
                        a += 1;
                    } else if (inside(x - kShadow, y - kShadow) ||
                               edge_distance(x - kShadow, y - kShadow) <= kOutline) {
                        a += 0.35f;                                       /* soft shadow */
                    }
                }
            }
            const float n = (float)(kSub * kSub);
            uint8_t *p = &rgba[((size_t)py * size + px) * 4];
            const float alpha = a / n;
            p[3] = (uint8_t)std::lround(alpha * 255.0f);
            if (alpha > 0.0f) { /* straight (non-premultiplied) colour */
                p[0] = (uint8_t)std::lround(std::min(1.0f, r / n / alpha) * 255.0f);
                p[1] = (uint8_t)std::lround(std::min(1.0f, g / n / alpha) * 255.0f);
                p[2] = (uint8_t)std::lround(std::min(1.0f, b / n / alpha) * 255.0f);
            }
        }
    }
    SDL_Surface *surf = SDL_CreateRGBSurfaceFrom(rgba.data(), size, size, 32, size * 4,
                                                 0x000000ff, 0x0000ff00, 0x00ff0000, 0xff000000);
    if (!surf) {
        printf("cursor: built-in cursor surface failed: %s\n", SDL_GetError());
        return false;
    }
    const int hot = (int)std::lround(2.0f / unit);
    SDL_Cursor *cursor = SDL_CreateColorCursor(surf, hot, hot);
    SDL_FreeSurface(surf);
    if (!cursor) {
        printf("cursor: SDL_CreateColorCursor (built-in) failed: %s\n", SDL_GetError());
        return false;
    }
    if (g_custom_cursor) SDL_FreeCursor(g_custom_cursor);
    g_custom_cursor = cursor;
    SDL_SetCursor(g_custom_cursor);
    printf("cursor: built-in %dx%d arrow cursor active (hotspot %d,%d)\n", size, size, hot, hot);
    return true;
}

}  // namespace builtin

}  // namespace

extern "C" void pvz2_init_custom_cursor(void) {
    const char *configured = pvz2_config()->cursor_path;
    /* [paths] cursor = system keeps the Windows cursor as it is. */
    const std::string cfg_path = configured ? configured : "";
    const auto ends_with = [&](const char *tail) {
        const std::string t(tail);
        return cfg_path.size() >= t.size() &&
               cfg_path.compare(cfg_path.size() - t.size(), t.size(), t) == 0;
    };
    if (cfg_path == "system" || ends_with("/system") || ends_with("\\system")) {
        printf("cursor: [paths] cursor = system -- keeping the system cursor\n");
        return;
    }
    const char *candidates[] = {
        configured,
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
    /* No SVG cursor (or no libresvg to draw it): the built-in one, 48 px. */
    builtin::create(48);
}

extern "C" void pvz2_cleanup_custom_cursor(void) {
    if (g_custom_cursor) {
        SDL_FreeCursor(g_custom_cursor);
        g_custom_cursor = nullptr;
    }
    if (g_resvg_handle) {
        close_resvg_library(g_resvg_handle);
        g_resvg_handle = nullptr;
    }
}
