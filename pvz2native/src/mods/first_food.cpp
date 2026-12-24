/* SPDX-License-Identifier: MIT */
/* See first_food.h. Read from libPVZ2.so 13.5.2 (versionCode 1064, ARM32), refused for any other:
 * - 0x1ae7884(plant) gives Plant Food to one plant, whoever asked for it. The plants of a cell get
 *   it one by one from 0x1bdefe0(cell's plants, 1); their list is at +0x70, 8 bytes each.
 * - 0x14042c0 is what a lily pad does with it. It asks for the type called "lilypad" and puts one in
 *   each of the four cells around that will have it. By 0x14042f0 r1 is the pad and by 0x14043e0 where
 *   the type is taken from: the pad's own (+0xe0) is given, so that a flower pot makes flower pots.
 *   For PvZ 2's lily pad it is the same type.
 * - An object behind a reference is found as the game does by 0x1bdf054.
 * Ours, on top: a pad or a pot also feeds the plants standing on the ones around it, and the
 * chomper, once it has eaten, the rest of its row. What we feed does not feed anybody else. */
#include <pvz2native/mods/first_food.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <pvz2native/dependencies/dependency.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/game/symbols.h>
#include <pvz2native/mods/first_rules.h>

#include "../runtime/runtime_internal.h"

namespace {

constexpr const char *kVersion = "13.5.2-row-arm32";
struct Word { std::uint32_t va, value; };
constexpr Word kCode[] = {{0x1ae7884, 0xe92d4800}, {0x1ae788c, 0xe5900064}, {0x1ae7894, 0xe59110ac}, {0x14042ec, 0xe5981004}, {0x14042f0, 0xe5d100fa}, {0x14043dc, 0xe2841020}, {0x14043e0, 0xe28d0050}, {0x1bdefe0, 0xe92d4ff0}, {0x1bdf004, 0xe1c047d0}, {0xcc9800, 0xe92d4830}, {0x74f5c0, 0xe92d4c70}, {0x1fc3e1c, 0xe92d4c70}, {0x1fca728, 0xe92d4ff0}, {0x1fb34b4, 0xe92d4800}, {0x1fb33b8, 0xe92d4800}, {0x1fc9a7c, 0xe3110a02}, {0x1fc6bf4, 0xe92d4df0}, {0x1fb3384, 0xe92d4c10}};
enum { kNone, kFedPlant, kPad, kPadType };
struct Hook { std::uint32_t va; int reg; bool answers; };
constexpr Hook kHooks[] = {{0, 0, false}, {0x1ae7884, 0, false}, {0x14042f0, 1, false}, {0x14043e0, 1, true}};
constexpr std::uint32_t kPlantTable = 0x2979b18, kPlantCell = 0x98, kPlantType = 0xe0, kTypeName = 4, kCellPlants = 0x70;
constexpr std::uint32_t kAppVa = 0x2a34944, kAppBoard = 0x5c4, kPlanterVa = 0x29fe59c, kNewVa = 0x2896d80;
constexpr std::uint32_t kCellVa = 0xcc9800, kFeedableVa = 0x1bdf4e0, kCanFeedVa = 0x1bdee30, kFeedVa = 0x1bdefe0;
constexpr int kRows = 5, kColumns = 9;
constexpr int kPadWait = 20, kChomperWait = 200;     /* frames: the chomper pulls, eats and swallows first */

struct Waiting { int cell, frames; bool on_pad; };
std::vector<std::uint32_t> g_fed;                    /* plants fed since the last frame, by the player or the game */
std::vector<Waiting> g_waiting;
std::uint32_t g_pad = 0, g_cell = 0, g_ref = 0;
bool g_feeding = false;

const pvz2_elf_image_t *image() { return pvz2native::runtime::g_image; }
std::uint32_t so() { return static_cast<std::uint32_t>(image()->so_base); }
bool in_memory(std::uint32_t a, std::uint32_t n) { return image() != nullptr && a >= 0x1000u && (std::uint64_t)a + n <= image()->mem_size; }
bool read(std::uint32_t a, void *out, std::uint32_t n) {
    if (!in_memory(a, n)) return false;
    std::memcpy(out, reinterpret_cast<const std::uint8_t *>(image()->mem) + a, n);
    return true;
}
bool write(std::uint32_t a, const void *in, std::uint32_t n) {
    if (!in_memory(a, n)) return false;
    std::memcpy(reinterpret_cast<std::uint8_t *>(image()->mem) + a, in, n);
    return true;
}
std::uint32_t word(std::uint32_t a) { std::uint32_t v = 0; return read(a, &v, 4) ? v : 0; }
std::uint32_t call(std::uint32_t va, std::uint32_t a, std::uint32_t b = 0) { return pvz2native::call_guest_between_frames(so() + va, a, b); }

bool supported() {
    static int known = -1;
    if (known >= 0) return known != 0;
    if (image() == nullptr || pvz2native::sym().version == nullptr) return false;
    known = std::strcmp(pvz2native::sym().version, kVersion) == 0;
    for (const Word &w : kCode)
        if (known && word(so() + w.va) != w.value) {
            std::printf("pvz2: [food] code at 0x%x differs (%08x); Plant Food stays as PvZ 2's\n", w.va, word(so() + w.va));
            known = 0;
        }
    return known != 0;
}

/* The object a reference of the game leads to, or 0. */
std::uint32_t object_of(std::uint32_t ref) {
    if (g_ref == 0) g_ref = call(kNewVa, 16);
    if (g_ref == 0 || (call(0x74f5c0, ref) & 0xffu) == 0) return 0;
    const std::uint32_t all = call(0x1fc3e1c, 0), make[3] = {g_ref, all, ref};
    std::uint32_t found = 0;
    pvz2native::call_guest_between_frames_n(so() + 0x1fca728, make, 3);
    if ((call(0x1fb34b4, g_ref) & 0xffu) == 0 && (call(0x1fc9a7c, all, call(0x1fb33b8, g_ref)) & 0xffu) != 0) found = call(0x1fc6bf4, all, g_ref);
    call(0x1fb3384, g_ref);
    return found;
}

/* "chomper" for a plant of the first game, "" for any other. */
std::string kind_of(std::uint32_t plant) {
    const std::uint32_t text = object_of(plant + kPlantType) + kTypeName;
    std::uint8_t head = 0;
    if (!read(text, &head, 1)) return "";
    const std::uint32_t length = (head & 1) != 0 ? word(text + 4) : head >> 1u, from = (head & 1) != 0 ? word(text + 8) : text + 1;
    char name[48] = {};
    if (length < 9 || length >= sizeof(name) || !read(from, name, length) || std::strncmp(name, "classic_", 8) != 0) return "";
    return name + 8;
}

/* What holds the plants of a cell, or 0. */
std::uint32_t plants_at(int i) {
    const std::uint32_t planter = word(so() + kPlanterVa);
    if (g_cell == 0) g_cell = call(kNewVa, 16);
    const std::int32_t at[2] = {i % kColumns, i / kColumns};
    return planter != 0 && g_cell != 0 && write(g_cell, at, sizeof(at)) ? call(kCellVa, planter, g_cell) : 0;
}

/* Whether these plants stand on a pad or a pot of the first game; others: how many are not one. */
bool on_pad(std::uint32_t plants, int *others) {
    bool pad = false;
    *others = 0;
    const std::uint32_t from = word(plants + kCellPlants), to = word(plants + kCellPlants + 4);
    if (plants == 0 || from == 0 || to < from || to - from > 64u) return false;
    for (std::uint32_t ref = from; ref < to; ref += 8) {
        const std::uint32_t plant = object_of(ref);
        if (plant == 0) continue;
        if (pvz2_first_rules_is_pot(plant) != 0) pad = pad || !kind_of(plant).empty();
        else ++*others;
    }
    return pad;
}

void wait_for(int cell, int frames, bool pads) {
    for (const Waiting &w : g_waiting)
        if (w.cell == cell) return;
    g_waiting.push_back(Waiting{cell, frames, pads});
}

/* A plant has just been given Plant Food: who else gets some, and when. */
void fed(std::uint32_t plant, std::vector<int> &done) {
    std::int32_t at[2] = {};                         /* row, column */
    if (word(plant) != so() + kPlantTable || !read(plant + kPlantCell, at, sizeof(at))) return;
    const int row = at[0], column = at[1], cell = row * kColumns + column;
    if (row < 0 || row >= kRows || column < 0 || column >= kColumns) return;
    const std::string kind = kind_of(plant);
    if (kind.empty()) return;
    if (kind == "chomper")
        for (int c = 0; c < kColumns; ++c)
            if (c != column) wait_for(row * kColumns + c, kChomperWait, false);
    bool seen = false;
    for (int d : done) seen = seen || d == cell;
    int others = 0;
    const bool pad = !seen && on_pad(plants_at(cell), &others);
    done.push_back(cell);
    if (pad)
        for (int r = row - 1; r <= row + 1; ++r)
            for (int c = column - 1; c <= column + 1; ++c)
                if (r >= 0 && r < kRows && c >= 0 && c < kColumns && r * kColumns + c != cell) wait_for(r * kColumns + c, kPadWait, true);
    pvz2_event_log_printf("MODS", "first_food", "plant=%s row=%d column=%d on_pad=%d waiting=%d", kind.c_str(), row, column, pad ? 1 : 0, (int)g_waiting.size());
}

} // namespace

extern "C" int pvz2_first_food_hook_at(unsigned va, int *reg, int *answers) {
    for (int i = 1; i < (int)(sizeof(kHooks) / sizeof(kHooks[0])); ++i) {
        if (va != kHooks[i].va || !supported()) continue;
        *reg = kHooks[i].reg;
        *answers = kHooks[i].answers ? 1 : 0;
        return i;
    }
    return kNone;
}

extern "C" void pvz2_first_food_on_hook(int hook, unsigned value, unsigned sp) {
    std::uint32_t answer = value;
    if (hook == kFedPlant && !g_feeding && g_fed.size() < 64) g_fed.push_back(value);
    if (hook == kPad) g_pad = value;
    if (hook == kPadType && word(g_pad) == so() + kPlantTable) answer = g_pad + kPlantType;
    write(sp - 4, &answer, 4);
}

extern "C" void pvz2_first_food_tick(void) {
    if (g_fed.empty() && g_waiting.empty()) return;
    if (!supported() || word(word(so() + kAppVa) + kAppBoard) == 0) {
        g_fed.clear();
        g_waiting.clear();
        return;
    }
    std::vector<std::uint32_t> now;
    std::vector<int> done;
    now.swap(g_fed);
    for (std::uint32_t plant : now) fed(plant, done);
    int given = 0;                                   /* a couple a frame: a whole row at once is a lot for an old PC */
    for (std::size_t i = 0; i < g_waiting.size();) {
        Waiting &w = g_waiting[i];
        if (w.frames > 0) --w.frames;
        if (w.frames > 0 || given >= 2) {
            ++i;
            continue;
        }
        const Waiting ready = w;
        g_waiting.erase(g_waiting.begin() + (std::ptrdiff_t)i);
        const std::uint32_t plants = plants_at(ready.cell);
        int others = 1;
        if (plants == 0 || (ready.on_pad && (!on_pad(plants, &others) || others == 0))) continue;
        if ((call(kFeedableVa, plants) & 0xffu) == 0 || (call(kCanFeedVa, plants) & 0xffu) == 0) continue;
        g_feeding = true;
        call(kFeedVa, plants, 1);
        g_feeding = false;
        ++given;
    }
}
