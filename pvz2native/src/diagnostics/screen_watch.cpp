/* SPDX-License-Identifier: MIT */
/* The game keeps its open screens in one list (WidgetManager's children) and
 * every one of them carries its C++ class name, so the log can say "PlantAlmanac
 * opened" instead of leaving it to be guessed from sounds and touches. Read-only,
 * and only for the build whose layout was checked; other versions log nothing. */
#include <pvz2native/diagnostics/screen_watch.h>

#include <cstdint>
#include <cstring>
#include <map>
#include <string>

#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/game/symbols.h>
#include "../runtime/runtime_internal.h"

namespace {

constexpr const char *kVersion = "13.5.2-row-arm32";
constexpr std::uint32_t kLawnAppPtrVa = 0x2a34944;
constexpr std::uint32_t kAppWidgetManager = 0x290;
constexpr std::uint32_t kManagerWidgets = 0x4; /* std::list {prev,next,size}; node {prev,next,widget} */
constexpr int kEveryFrames = 6;
constexpr int kMaxWidgets = 4096; /* only against a broken list */

bool read(std::uint32_t addr, void *out, std::uint32_t bytes) {
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    if (img == nullptr || addr < 0x1000u || (std::uint64_t)addr + bytes > img->mem_size) return false;
    std::memcpy(out, static_cast<const std::uint8_t *>(img->mem) + addr, bytes);
    return true;
}
bool u32(std::uint32_t addr, std::uint32_t *out) { return (addr & 3u) == 0 && read(addr, out, 4); }

} // namespace

/* "N4Sexy13WidgetManagerE" / "8MainMenu" -> last name in it; "" when unreadable. */
std::string pvz2_guest_class_name(std::uint32_t object) {
    std::uint32_t vtable = 0, type = 0, name = 0;
    char raw[96] = {};
    if (!u32(object, &vtable) || !u32(vtable - 4, &type) || !u32(type + 4, &name) ||
        !read(name, raw, sizeof(raw) - 1)) {
        return "";
    }
    std::string last;
    const char *p = raw[0] == 'N' ? raw + 1 : raw;
    while (*p >= '0' && *p <= '9') {
        std::size_t n = 0;
        while (*p >= '0' && *p <= '9' && n < 100) n = n * 10 + (std::size_t)(*p++ - '0');
        if (n == 0 || n > std::strlen(p)) return "";
        last.assign(p, n);
        p += n;
    }
    for (const char c : last)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) return "";
    return last;
}

namespace {

struct Open { int count = 0, since = 0; };
std::map<std::string, Open> g_open; /* by class: the almanac alone adds hundreds of small widgets */

} // namespace

extern "C" void pvz2_screen_watch_tick(int frame) {
    if (frame % kEveryFrames != 0 || !pvz2_event_log_enabled()) return;
    static const bool supported = pvz2native::sym().version != nullptr &&
                                  std::strcmp(pvz2native::sym().version, kVersion) == 0;
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    if (!supported || img == nullptr) return;
    std::uint32_t app = 0, manager = 0, node = 0;
    if (!u32(static_cast<std::uint32_t>(img->so_base) + kLawnAppPtrVa, &app) || app == 0 ||
        !u32(app + kAppWidgetManager, &manager) || manager == 0) {
        return;
    }
    const std::uint32_t end = manager + kManagerWidgets;
    std::map<std::string, Open> now;
    if (!u32(end + 4, &node)) return;
    for (int i = 0; node != end; ++i) {
        std::uint32_t widget = 0;
        if (node == 0 || i >= kMaxWidgets || !u32(node + 8, &widget) || !u32(node + 4, &node)) return;
        const std::string name = pvz2_guest_class_name(widget);
        if (!name.empty()) ++now[name].count;
    }
    std::string all;
    for (auto &w : now) {
        all += (all.empty() ? "" : ",") + w.first;
        const auto it = g_open.find(w.first);
        w.second.since = it != g_open.end() ? it->second.since : frame;
    }
    for (const auto &w : g_open) {
        if (now.count(w.first) == 0) {
            pvz2_event_log_printf("SCREEN", "closed", "class=%s frames=%d", w.first.c_str(), frame - w.second.since);
        }
    }
    for (const auto &w : now) {
        if (g_open.count(w.first) == 0) {
            pvz2_event_log_printf("SCREEN", "opened", "class=%s count=%d open=\"%s\"", w.first.c_str(),
                                  w.second.count, all.c_str());
        }
    }
    g_open.swap(now);
}
