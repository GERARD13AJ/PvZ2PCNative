/* SPDX-License-Identifier: MIT */
/* See first_mowers.h. textures/mowers.txt in the mod folder:
 *   <level> <lane from the top, 0 first> <animation id> <sound>
 * Read from libPVZ2.so 13.5.2 (versionCode 1064, ARM32), refused for any other:
 * the module's PlaceMower(this, lane) (0x1c854b8) runs once for each lane, also
 * when machines come back, and asks 0x1c84f54 for the animation, which reads the
 * text at +0x50 of the module's properties (r0 there, at 0x1c84ffc); the event of
 * the sound is at +0x5c. The names of a level have the same length, so the lane's
 * own are written over those texts. */
#include <pvz2native/mods/first_mowers.h>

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
#include <pvz2native/mods/first_music.h>

#include "../runtime/runtime_internal.h"

namespace {

constexpr const char *kVersion = "13.5.2-row-arm32";
constexpr std::uint32_t kPlaceVa = 0x1c854b8, kAnimationVa = 0x1c84ffc, kAnimationText = 0x50, kSoundText = 0x5c;
struct Word { std::uint32_t va, value; };
constexpr Word kCode[] = {{kPlaceVa, 0xe92d4ff0}, {0x1c854c8, 0xe1a05001}, {0x1c84ff8, 0xe1a00005}, {kAnimationVa, 0xe5f01050}};

struct Lane { std::string animation, sound; };
std::map<std::string, std::map<int, Lane>> g_levels;
std::map<int, Lane> g_lanes; /* of the level being played */
bool g_loaded = false;
int g_lane = -1;

bool in_memory(std::uint32_t a, std::uint32_t n) {
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    return img != nullptr && a >= 0x1000u && (std::uint64_t)a + n <= img->mem_size;
}
std::uint8_t *at(std::uint32_t a) { return reinterpret_cast<std::uint8_t *>(pvz2native::runtime::g_image->mem) + a; }
std::uint32_t u32(std::uint32_t a) {
    std::uint32_t v = 0;
    if (in_memory(a, 4)) std::memcpy(&v, at(a), 4);
    return v;
}

void load() {
    g_loaded = true;
    if (pvz2_config()->hotpackage_overlay_dir[0] == '\0') return;
    std::ifstream in(std::string(pvz2_config()->hotpackage_overlay_dir) + "/textures/mowers.txt");
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream s(line);
        std::string level;
        int lane = -1;
        Lane l;
        if (!(s >> level) || level[0] == '#') continue;
        if (s >> lane >> l.animation >> l.sound && lane >= 0 && lane < 5) g_levels[level][lane] = l;
        else std::printf("pvz2: [mowers] bad line in mowers.txt: %s\n", line.c_str());
    }
    if (!g_levels.empty()) std::printf("pvz2: [mowers] machines by lane for %zu levels\n", g_levels.size());
}

bool supported() {
    static int known = -1;
    if (known >= 0) return known != 0;
    if (pvz2native::runtime::g_image == nullptr || pvz2native::sym().version == nullptr) return false;
    known = std::strcmp(pvz2native::sym().version, kVersion) == 0;
    for (const Word &w : kCode)
        if (known && u32(static_cast<std::uint32_t>(pvz2native::runtime::g_image->so_base) + w.va) != w.value) {
            std::printf("pvz2: [mowers] code at 0x%x differs (%08x); one machine for all lanes\n", w.va,
                        u32(static_cast<std::uint32_t>(pvz2native::runtime::g_image->so_base) + w.va));
            known = 0;
        }
    return known != 0;
}

/* libc++ text; long when the first bit is set. True if the lane's own is there afterwards. */
bool write_text(std::uint32_t text, const std::string &wanted) {
    if (!in_memory(text, 12) || (*at(text) & 1u) == 0) return false;
    const std::uint32_t length = u32(text + 4), data = u32(text + 8);
    if (length != wanted.size() || !in_memory(data, length)) return false;
    std::memcpy(at(data), wanted.data(), length);
    return true;
}

} // namespace

extern "C" void pvz2_first_mowers_on_level(const char *name) {
    if (!g_loaded) load();
    const auto it = g_levels.find(name);
    g_lanes = it == g_levels.end() ? std::map<int, Lane>{} : it->second;
}

extern "C" int pvz2_first_mowers_hook_at(unsigned va) {
    const int hook = va == kPlaceVa ? 1 : va == kAnimationVa ? 2 : 0;
    return hook != 0 && supported() ? hook : 0;
}

extern "C" void pvz2_first_mowers_on_hook(int hook, unsigned r0, unsigned r1) {
    if (hook == 1) {
        g_lane = static_cast<int>(r1 & 0xffu);
        return;
    }
    const auto it = g_lanes.find(g_lane);
    if (it == g_lanes.end()) return;
    const bool drawn = write_text(r0 + kAnimationText, it->second.animation), heard = write_text(r0 + kSoundText, it->second.sound);
    pvz2_event_log_printf("MODS", "mower", "result=%s lane=%d animation=%s sound=%s", drawn && heard ? "OK" : "DOES_NOT_FIT", g_lane,
                          drawn ? it->second.animation.c_str() : "-", heard ? it->second.sound.c_str() : "-");
}
