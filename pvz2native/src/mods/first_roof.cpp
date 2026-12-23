/* SPDX-License-Identifier: MIT */
/* See first_roof.h. textures/roof.txt in the mod folder:
 *   <level> <pixels down per column> <pixels per row> <pixels up, all of it>
 * in pixels of the first game: 20 85 and what makes room for the lowest corner.
 * The game keeps its flat 9x5 grid; what goes up and down is what is seen and touched.
 * Read from libPVZ2.so 13.5.2 (versionCode 1064, ARM32), refused for any other:
 * - 0xe34920 draws the board from two sorted lists. Those of the lawn are drawn with the
 *   board's zoom on top of the device's transforms: device+0x25e8 and +0x25ec are the
 *   beginning and the end of a vector of 3x3 matrices, used vertex by vertex, so what
 *   changes there between two entries only moves the second one. What lives on the
 *   lawn has one function to be drawn (0x186aff4), its owner at +0xc and its x at +0x14.
 * - 0xe1d914 turns a touch into a place of the lawn in pixels, left at r4. The things on
 *   the lawn and its rectangle count 600 from the top to the bottom of the screen. */
#include <pvz2native/mods/first_roof.h>
#include <pvz2native/mods/first_rules.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

#include <pvz2native/config.h>
#include <pvz2native/dependencies/dependency.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/game/symbols.h>

#include "../runtime/runtime_internal.h"

namespace {

constexpr const char *kVersion = "13.5.2-row-arm32";
constexpr std::uint32_t kTouchVa = 0xe1d9a8;
struct Word { std::uint32_t va, value; };
constexpr Word kCode[] = {{0xe1d9a0, 0xed841a00}, {0xe1d9a4, 0xed840a01}, {0xe34974, 0xe5942014}, {0x217a518, 0xe30215e8}};
constexpr std::uint32_t kOwner = 0xc, kFunction = 0x14, kStack = 0x25e8, kMatrix = 0x24, kDownwards = 0x14, kThingX = 0x14, kThingDrawVa = 0x186aff4, kAppVa = 0x2a34944, kAppHeight = 0x4c;
constexpr float kLeft = 200.f, kColumn = 64.f, kRow = 76.f; /* the lawn, in the units of what lives on it */
constexpr float kUphill = 5.f, kHeight = 600.f, kOnPot = 5.f / 85.f; /* rows a plant stands higher in a pot */

struct Roof { float slope = 0, up = 0; }; /* in rows: down per column, up everywhere */
std::map<std::string, Roof> g_levels;
Roof g_roof;
bool g_loaded = false;
std::uint32_t g_at = 0; /* matrix moved for the entry being drawn */
float g_was = 0, g_is = 0;

std::uint8_t *at(std::uint32_t a) { return reinterpret_cast<std::uint8_t *>(pvz2native::runtime::g_image->mem) + a; }
bool in_memory(std::uint32_t a, std::uint32_t n) {
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    return img != nullptr && a >= 0x1000u && (std::uint64_t)a + n <= img->mem_size;
}
template <class T> bool get(std::uint32_t a, T &v) {
    if (!in_memory(a, sizeof(T))) return false;
    std::memcpy(&v, at(a), sizeof(T));
    return true;
}

void load() {
    g_loaded = true;
    if (pvz2_config()->hotpackage_overlay_dir[0] == '\0') return;
    std::ifstream in(std::string(pvz2_config()->hotpackage_overlay_dir) + "/textures/roof.txt");
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream s(line);
        std::string level;
        float down = 0, row = 0, up = 0;
        if (!(s >> level) || level[0] == '#') continue;
        if (s >> down >> row >> up && down > 0 && row >= down && up >= 0 && up < row) g_levels[level] = {down / row, up / row};
        else std::printf("pvz2: [roof] bad line in roof.txt: %s\n", line.c_str());
    }
}

bool supported() {
    static int known = -1;
    if (known >= 0) return known != 0;
    if (pvz2native::runtime::g_image == nullptr || pvz2native::sym().version == nullptr) return false;
    known = std::strcmp(pvz2native::sym().version, kVersion) == 0;
    for (const Word &w : kCode) {
        std::uint32_t v = 0;
        get(static_cast<std::uint32_t>(pvz2native::runtime::g_image->so_base) + w.va, v);
        if (known && v != w.value) {
            std::printf("pvz2: [roof] code at 0x%x differs (%08x); the roof stays flat\n", w.va, v);
            known = 0;
        }
    }
    return known != 0;
}

/* Rows down at this many columns from the lawn's left side; past it, no further. */
float down(float columns) { return (kUphill - std::clamp(columns, 0.f, kUphill)) * g_roof.slope - g_roof.up; }

/* Pixels of the screen for each unit of the lawn; 0 if not known. */
float scale() {
    std::uint32_t app = 0;
    std::int32_t height = 0;
    const std::uint32_t so = static_cast<std::uint32_t>(pvz2native::runtime::g_image->so_base);
    return get(so + kAppVa, app) && get(app + kAppHeight, height) && height >= 100 ? (float)height / kHeight : 0.f;
}

} // namespace

extern "C" void pvz2_first_roof_on_level(const char *name) {
    if (!g_loaded) load();
    const auto it = g_levels.find(name);
    g_roof = it == g_levels.end() ? Roof{} : it->second;
    g_at = 0;
    if (g_roof.slope > 0) pvz2_event_log_printf("MODS", "roof", "level=%s slope=%.4f up=%.4f", name, g_roof.slope, g_roof.up);
}

extern "C" int pvz2_first_roof_hook_at(unsigned va) { return va == kTouchVa && supported() ? 1 : 0; }

extern "C" void pvz2_first_roof_on_touch(unsigned point) {
    std::int32_t p[2];
    const float s = g_roof.slope > 0 ? scale() : 0;
    if (s <= 0 || !get(point, p)) return;
    p[1] -= (std::int32_t)(down(((float)p[0] / s - kLeft) / kColumn) * kRow * s);
    std::memcpy(at(point), p, sizeof(p));
}

extern "C" void pvz2_first_roof_on_draw(int hook, unsigned entry, unsigned graphics) {
    if (g_roof.slope <= 0 || !supported()) return;
    if (hook == 3) {                              /* a new frame: nothing moved, the graphics not known yet */
        g_at = 0;
        return;
    }
    std::uint32_t holder = 0, device = 0, stack[2] = {};
    if (!get(graphics + 0x58, holder) || !get(holder + 4, device) || !get(device + kStack, stack)) return;
    const std::uint32_t top = stack[1] - kMatrix;
    if (g_at != 0) {
        float now = 0;
        if (g_at == top && stack[1] > stack[0] && get(top + kDownwards, now) && now == g_is) std::memcpy(at(top + kDownwards), &g_was, 4);
        g_at = 0;
    }
    if (hook != 5 || stack[1] <= stack[0]) return;
    std::uint32_t owner = 0, function = 0;
    const std::uint32_t so = static_cast<std::uint32_t>(pvz2native::runtime::g_image->so_base);
    float where = 0, zoom = 0;
    if (!get(entry + kFunction, function) || function != so + kThingDrawVa || !get(entry + kOwner, owner) ||
        !get(owner + kThingX, where) || !get(top + 0x10, zoom) || !get(top + kDownwards, g_was)) return;
    const float rows = down((where - kLeft) / kColumn) - (pvz2_first_rules_on_pot(owner) != 0 ? kOnPot : 0.f);
    g_is = g_was + rows * kRow * scale() * zoom;
    if (!std::isfinite(g_is)) return;
    std::memcpy(at(top + kDownwards), &g_is, 4);
    g_at = top;
}

/* The camera of a roof: rows from the top of the lawn's flat side to its lowest corner, and rows it is drawn up. */
extern "C" int pvz2_first_roof_view(float *rows, float *up) {
    if (g_roof.slope <= 0 || !supported()) return 0;
    *rows = 5.f + kUphill * g_roof.slope;
    *up = g_roof.up;
    return 1;
}
