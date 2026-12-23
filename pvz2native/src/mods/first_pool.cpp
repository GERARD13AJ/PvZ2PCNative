/* SPDX-License-Identifier: MIT */
/* See first_pool.h. textures/pool.txt in the mod folder:
 *   <level> <first lane of water, 0 is the top> <lanes>
 * The level brings the game's own tide, up to the last column, so everything that
 * knows about water works by itself: what floats, what swims, what sinks. The tide
 * asks one function for the rectangle of its water, and the lawn's height in it is
 * cut here to the lanes of the pool. Read from libPVZ2.so 13.5.2 (versionCode 1064,
 * ARM32), refused for any other: TideModule's rectangle (0xb024c4) leaves x, y,
 * width and height at r0 and returns at 0xb02538. Its caller (0xb01e18) then makes
 * the region 200 taller on each side, which would reach the other lanes: undone at
 * 0xb01e80, with the rectangle at r4. The pictures of the beach (0xb00770) are not
 * shown, the pool is in the lawn: the squares, whose place is at r1, go far below the
 * screen; the waves, which move by themselves, get a colour (at r1) without alpha. */
#include <pvz2native/mods/first_pool.h>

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
constexpr std::uint32_t kRectVa = 0xb024c4, kDoneVa = 0xb02538;
struct Word { std::uint32_t va, value; };
constexpr std::uint32_t kGrownVa = 0xb01e80, kSquares = 0xb00f08,
    kWaves[] = {0xb00cd4, 0xb01570, 0xb01980};
constexpr Word kCode[] = {{kRectVa, 0xe92d4c10}, {0xb0252c, 0xe8801002}, {kDoneVa, 0xe8bd8c10},
                          {0xb01e6c, 0xe59d1020}, {0xb01e78, 0xe2810e19}, {kGrownVa, 0xeb5307e5},
                          {kSquares, 0xeb0d159d}, {kWaves[0], 0xe12fff32}, {kWaves[1], 0xe12fff32}, {kWaves[2], 0xe12fff32}};
constexpr std::int32_t kGrown = 200;
constexpr float kAway = 5000.0f;
enum Hook { kNone, kRect, kRegion, kSquare, kWave };
constexpr int kLanes = 5;

struct Pool { int first = 0, lanes = 0; };
std::map<std::string, Pool> g_levels;
Pool g_pool;
bool g_loaded = false, g_said = false;

std::uint8_t *at(std::uint32_t a) { return reinterpret_cast<std::uint8_t *>(pvz2native::runtime::g_image->mem) + a; }
bool in_memory(std::uint32_t a, std::uint32_t n) {
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    return img != nullptr && a >= 0x1000u && (std::uint64_t)a + n <= img->mem_size;
}

void load() {
    g_loaded = true;
    if (pvz2_config()->hotpackage_overlay_dir[0] == '\0') return;
    std::ifstream in(std::string(pvz2_config()->hotpackage_overlay_dir) + "/textures/pool.txt");
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream s(line);
        std::string level;
        Pool p;
        if (!(s >> level) || level[0] == '#') continue;
        if (s >> p.first >> p.lanes && p.first >= 0 && p.lanes > 0 && p.first + p.lanes <= kLanes) g_levels[level] = p;
        else std::printf("pvz2: [pool] bad line in pool.txt: %s\n", line.c_str());
    }
}

bool supported() {
    static int known = -1;
    if (known >= 0) return known != 0;
    if (pvz2native::runtime::g_image == nullptr || pvz2native::sym().version == nullptr) return false;
    known = std::strcmp(pvz2native::sym().version, kVersion) == 0;
    for (const Word &w : kCode) {
        std::uint32_t v = 0;
        const std::uint32_t a = static_cast<std::uint32_t>(pvz2native::runtime::g_image->so_base) + w.va;
        if (in_memory(a, 4)) std::memcpy(&v, at(a), 4);
        if (known && v != w.value) {
            std::printf("pvz2: [pool] code at 0x%x differs (%08x); the tide stays as it is\n", w.va, v);
            known = 0;
        }
    }
    return known != 0;
}

} // namespace

extern "C" void pvz2_first_pool_on_level(const char *name) {
    if (!g_loaded) load();
    const auto it = g_levels.find(name);
    g_pool = it == g_levels.end() ? Pool{} : it->second;
    g_said = false;
}

extern "C" int pvz2_first_pool_hook_at(unsigned va) {
    int hook = va == kDoneVa ? kRect : va == kGrownVa ? kRegion : va == kSquares ? kSquare : kNone;
    for (const std::uint32_t w : kWaves) if (va == w) hook = kWave;
    return hook != kNone && supported() ? hook : kNone;
}

extern "C" void pvz2_first_pool_on_hook(int hook, unsigned r0, unsigned r1, unsigned r4) {
    if (g_pool.lanes == 0) return;
    if (hook == kWave) {
        if (in_memory(r1, 16)) std::memset(at(r1) + 12, 0, 4);
        return;
    }
    if (hook == kSquare) {
        float y = 0;
        if (!in_memory(r1, 12)) return;
        std::memcpy(&y, at(r1) + 4, 4);
        y += kAway;
        std::memcpy(at(r1) + 4, &y, 4);
        return;
    }
    const std::uint32_t where = hook == kRegion ? r4 : r0;
    std::int32_t rect[4];
    if (!in_memory(where, sizeof(rect))) return;
    std::memcpy(rect, at(where), sizeof(rect));
    if (hook == kRegion) {
        rect[1] += kGrown;
        rect[3] -= 2 * kGrown;
    } else {
        const std::int32_t lane = rect[3] / kLanes;
        rect[1] += g_pool.first * lane;
        rect[3] = g_pool.lanes * lane;
    }
    std::memcpy(at(where), rect, sizeof(rect));
    if (hook == kRegion && !g_said) {
        pvz2_event_log_printf("MODS", "pool", "region x=%d y=%d w=%d h=%d", rect[0], rect[1], rect[2], rect[3]);
        g_said = true;
    }
}
