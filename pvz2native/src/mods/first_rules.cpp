/* SPDX-License-Identifier: MIT */
/* See first_rules.h. textures/rules.txt in the mod folder has every level of the world, a line
 * each, "pots" in those where plants need one, and the first game's plants with the day they come:
 *   <level> <pots|-> <day>
 *   plant <type> <day>
 * Read from libPVZ2.so 13.5.2 (versionCode 1064, ARM32), refused for any other:
 * - 0xccb004(planter, cell{column,row}*, type ref*, bool, int) says why a plant cannot go in a
 *   cell, 0 if it can. The type itself is at sl by 0xccb524, and the answer at r4 when it ends
 *   at 0xccb1d0. 0x22 is "a lily pad first", whose words are at r1 by 0xe266ec.
 * - A flower pot is a type of ours with PvZ 2's lily pad for body: both hold a plant on them.
 * - A zombie killed by an ice bloom (what our ice-shroom is made of) becomes a block of ice:
 *   by 0x1070b60 r0 says if the plant that hit it was one.
 * - 0x1aa1ef4(player, type's name*) says if the save owns a plant: the player is at r0 by 0x1aa1f00
 *   and the name at r1 by 0x1aa1f08. The save owns none of the first game's, so while one of our
 *   levels is open those already met are asked for as its peashooter, and the game's own screen for
 *   choosing plants offers them beside the player's. The save itself is not touched. Its older grid
 *   compares numbers instead: the type is at r4 by 0xc806a4 and what is owned at r3 by 0xc806bc.
 * - 0xd0d0e4 says from where to where the camera goes; how far the street is, board+0x36c, is just
 *   read at r1 by 0xd0d154 and 0xd0d15c and at r0 by 0xd0d188, and by 0xd0d3a4 at r1 by 0xd0d604 (see extra_world).
 * - The days won are at player+0x140: 20 bytes a world, its number and then where its list is.
 * - 0xb8a0e4(world's row, whose first field is its name, player) says at r6 by 0xb8a1cc if the world is
 *   open; the map only asks it if the row names what opens it, whose length is at r0 by 0xa61bac with
 *   the row at r7 by 0xa61b9c. The answer for ours is always no, whatever keys the player has, unless
 *   rules.txt has the line "open": the world is put away until it is finished (the user, 2026-12-23).
 *   Nor can its island be entered or looked into: 0x1398eb4(list, row*) says if a world is only "coming soon",
 *   with the row at r1 by 0xa61b68 and the answer at r0 by 0xa61b70, and such an island has no button and no
 *   preview. By 0xd60730 r5 is the island about to be drawn (its row's number at +0x130) and by 0xd60734 r0 its
 *   state: with bit 2, "open", the game does not darken it, for ours has its chains painted (last_world_lock.py).
 *   The map asks all this once, on the way in (0xa61b00), and marks each island at +0x12c: 4 "coming soon", with no
 *   button, or else 8, and 2 open or 0x20 shut, and then 0xd5f784(island) reads how far the player is. The infinite
 *   world can open with the map in sight, and nothing took the 4 away: its island stayed dead (M0.8.98).
 * - 0x1405014 says if a zombie can eat a lily pad: never on dry land. By 0x14050dc r8 says if
 *   its cell is under water, and then only what stands on it is eaten before. 0x1404f08 asks the
 *   same, at r6 by 0x1404f84.
 * - 0x10a61b4(type) says if a plant is for lists (the chooser, the almanac, what may be offered);
 *   at r2 by 0x10a61b8 is its "HideInPlantViewers". The first game's are hidden inside other
 *   worlds' levels; on the map, where the almanac opens from, they stay as their data says. */
#include <pvz2native/mods/first_rules.h>
#include <pvz2native/mods/extra_world.h>
#include <pvz2native/mods/infinite_world.h>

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
struct Word { std::uint32_t va, value; };
struct Hook { std::uint32_t va; int reg; bool answers; };
enum { kNone, kCell, kType, kVerdict, kAdvice, kIceBlock, kEaten, kFood, kPlayer, kOwned, kGridType, kGridOwned, kStreetA, kStreetB, kStreetC, kStreetD, kRowAsked, kRowOpener, kWorldAsked, kWorldOpen, kTypeAsked, kTypeHidden, kSoonAsked, kSoon, kIsland, kIslandState };
constexpr Hook kHooks[] = {{0, 0, false}, {0xccb004, 1, false}, {0xccb524, 10, false}, {0xccb1d0, 4, true}, {0xe266ec, 1, true}, {0x1070b60, 0, true}, {0x14050dc, 8, true}, {0x1404f84, 6, true},
                            {0x1aa1f00, 0, false}, {0x1aa1f08, 1, true}, {0xc806a4, 4, false}, {0xc806bc, 3, true},
                            {0xd0d154, 1, true}, {0xd0d15c, 1, true}, {0xd0d188, 0, true}, {0xd0d604, 1, true},
                            {0xa61b9c, 7, false}, {0xa61bac, 0, true}, {0xb8a0e4, 0, false}, {0xb8a1cc, 6, true}, {0x10a61b4, 0, false}, {0x10a61b8, 2, true},
                            {0xa61b68, 1, false}, {0xa61b70, 0, true}, {0xd60730, 5, false}, {0xd60734, 0, true}};
constexpr Word kCode[] = {{0xccb004, 0xe92d4ff0}, {0xccb520, 0xeb4b9f97}, {0xccb524, 0xe5970000}, {0xccb1d0, 0xe59d0020}, {0xccb1e8, 0x01a00004},
                          {0xe266e8, 0xe08f1001}, {0x1070b5c, 0xe12fff32}, {0x1070b60, 0xe5967064}, {0x1070b64, 0xe3500000},
                          {0x14050dc, 0xe3580000}, {0x14050e0, 0x0a000003}, {0x1404f84, 0xe3560000}, {0x1404f88, 0x0a000006},
                          {0x1aa1f00, 0xe1a04000}, {0x1aa1f08, 0xe1a05001}, {0x1aa0888, 0xe5951140}, {0xc806a4, 0xe5941010}, {0xc806bc, 0xe1530001}, {0xd0d150, 0xe597136c}, {0xd0d158, 0xe597136c}, {0xd0d184, 0xe597036c}, {0xd0d600, 0xe595136c},
                          {0xa61b9c, 0xe5d7100c}, {0xa61bac, 0xe3500000}, {0xa61bf4, 0xeb04a13a}, {0xb8a0e4, 0xe92d4ff0}, {0xb8a1cc, 0xe1a00006}, {0x10a61b4, 0xe5d020a0}, {0x10a61b8, 0xe3a01000},
                          {0xa61b64, 0xe0210897}, {0xa61b68, 0xe1a00005}, {0xa61b70, 0xe3500000}, {0xa61b74, 0x0a000003}, {0xd60730, 0xe5d5012c}, {0xd60734, 0xe3100002},
                          {0xd6144c, 0xe3130004}, {0xd5f784, 0xe92d4c70}, {0xa61b80, 0xeb0c010b}, {0xa61c08, 0xeb0c00e0}};
constexpr std::uint32_t kPlantTable = 0x2979b18, kPlantKind = 0x64, kPlantCell = 0x98, kPotBody = 0x2928818, kPotType = 0x29329d8,
                        kOwner = 0xc, kNewVa = 0x2896d80, kNeedsLilyPad = 0x22;
constexpr char kWords[] = "[ADVICE_CLASSIC_NEEDS_POT]";
constexpr int kColumns = 9, kRows = 5;
constexpr std::uint32_t kAppVa = 0x2a34944, kAppBoard = 0x5c4, kDaysWon = 0x140, kWorldSize = 0x14, kTypeName = 4, kTypeNumber = 0x10;
constexpr std::uint8_t kOurWorld = 13;
constexpr int kLastDay = 32;                       /* once it is won, the first game's shop plants too */
constexpr char kAlwaysOwned[12] = "\x14peashooter"; /* the game's short text: twice its length, and itself */

struct Level { bool pots = false; int day = 0; };
std::map<std::string, Level> g_levels;             /* ours */
std::map<std::string, int> g_plants;               /* the first game's, and the day each comes */
int g_day = 0;
std::uint32_t g_type_asked = 0;
std::uint32_t g_player = 0, g_type = 0, g_owned = 0; /* g_owned: kAlwaysOwned in the game's memory */
constexpr char kOurName[] = "twister";
constexpr std::uint32_t kWorldListVa = 0x2a351f0, kWorldRow = 0x98, kIslandRow = 0x130, kOpenBit = 2;
constexpr std::uint32_t kIslandMarks = 0x12c, kIslandReadVa = 0xd5f784, kMarkOpen = 2, kMarkSoon = 4, kMarkThere = 8, kMarkShut = 0x20;
std::uint32_t g_infinite_island = 0;                 /* drawn since the last frame, so it is there */
bool g_closed = false, g_row_ours = false, g_world_ours = false, g_world_open = false, g_soon_ours = false, g_island_ours = false;
bool g_loaded = false, g_ours = false, g_visit = false /* the infinite world: its plants come too, not its rules */, g_needed = false, g_no_memory = false;
std::uint32_t g_words = 0;                         /* our words in the game's memory */
struct Asked { std::uint32_t sp = 0, type = 0; std::int32_t cell[2] = {-1, -1}; } g_asked;
bool g_pots[2][kColumns][kRows] = {};              /* of the last whole frame, and of the one being drawn */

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

bool supported() {
    static int known = -1;
    if (known >= 0) return known != 0;
    if (image() == nullptr || pvz2native::sym().version == nullptr) return false;
    known = std::strcmp(pvz2native::sym().version, kVersion) == 0;
    for (const Word &w : kCode)
        if (known && word(so() + w.va) != w.value) {
            std::printf("pvz2: [rules] code at 0x%x differs (%08x); PvZ 2's own rules stay\n", w.va, word(so() + w.va));
            known = 0;
        }
    return known != 0;
}

/* The last day the player knows the plants of: this level's or the furthest one won.
 * In the infinite world every place gives the same plants as a round of Los origenes
 * (g_ours, day 33): all of its 40, even when the save has no day of that world won yet.
 * Otherwise a round of another world (Mares Piratas and the rest) showed a smaller
 * catalogue than a round of Los origenes; the user reported this as a bug. */
int known_day() {
    if (g_visit) return kLastDay + 1;
    int day = g_day;
    std::uint32_t at = word(g_player + kDaysWon);
    const std::uint32_t end = word(g_player + kDaysWon + 4);
    if (g_player == 0 || at == 0 || end < at || end - at > 64 * kWorldSize) return day;
    for (; at < end; at += kWorldSize) {
        std::uint8_t world = 0;
        if (!read(at, &world, 1) || world != kOurWorld) continue;
        const std::uint32_t from = word(at + 4), to = word(at + 8);
        if (from == 0 || to < from || to - from > 512) break;
        for (std::uint32_t p = from; p < to; p += 2) {
            std::uint16_t won = 0;
            if (read(p, &won, 2) && won <= kLastDay && won > day) day = won;
            if (won == kLastDay) return kLastDay + 1;
        }
    }
    return day;
}

/* The name of a plant of the first game at this place, or "". */
std::string first_plant(std::uint32_t text) {
    std::uint8_t head = 0;
    if (!read(text, &head, 1)) return "";
    const std::uint32_t length = (head & 1) != 0 ? word(text + 4) : head >> 1u, from = (head & 1) != 0 ? word(text + 8) : text + 1;
    char name[48] = {};
    if (length < 9 || length >= sizeof(name) || !read(from, name, length) || std::strncmp(name, "classic_", 8) != 0) return "";
    return name;
}

/* Whether the text of the game at this place names a plant of the first game that is known in this level. */
bool known(std::uint32_t text) {
    if ((!g_ours && !g_visit) || g_plants.empty()) return false;
    const std::string name = first_plant(text);
    if (name.empty()) return false;
    if (word(word(so() + kAppVa) + kAppBoard) == 0) return false;   /* the map and the almanac stay as they are */
    const auto it = g_plants.find(name);
    return it != g_plants.end() && it->second <= known_day();
}

/* The lawn's cell of a plant, or false. */
bool cell_of(std::uint32_t thing, int &column, int &row) {
    std::int32_t cell[2] = {};                     /* row, column */
    if (word(thing) != so() + kPlantTable || !read(thing + kPlantCell, cell, sizeof(cell))) return false;
    if (cell[0] < 0 || cell[0] >= kRows || cell[1] < 0 || cell[1] >= kColumns) return false;
    row = cell[0], column = cell[1];
    return true;
}

void load();

/* Whether this is the name of a world of ours, and it is put away. The infinite one is until its keys are won. */
bool put_away(std::uint32_t text) {
    if (pvz2_infinite_world_lock(text) == 1) return true;
    std::uint8_t raw[sizeof(kOurName)] = {};
    load();
    return g_closed && read(text, raw, sizeof(raw)) && raw[0] == (sizeof(kOurName) - 1) * 2 && std::memcmp(raw + 1, kOurName, sizeof(kOurName) - 1) == 0;
}

void load() {
    if (!g_loaded) {
        g_loaded = true;
        if (pvz2_config()->hotpackage_overlay_dir[0] != '\0') {
            std::ifstream in(std::string(pvz2_config()->hotpackage_overlay_dir) + "/textures/rules.txt");
            std::string line;
            bool open = false;
            while (std::getline(in, line)) {
                std::istringstream s(line);
                std::string level, what;
                if (!(s >> level) || level[0] == '#') continue;
                Level l;
                int day = 0;
                if (level == "open") {
                    open = true;
                    continue;
                }
                s >> what >> day;
                if (level == "plant") {
                    g_plants[what] = day;
                    continue;
                }
                l.pots = what == "pots";
                l.day = day;
                g_levels[level] = l;
            }
            g_closed = !open && !g_levels.empty();
            if (g_closed) std::printf("pvz2: [rules] the last world is put away: no key opens it\n");
        }
    }
}

} // namespace

extern "C" void pvz2_first_rules_on_level(const char *name) {
    load();
    const auto it = g_levels.find(name);
    g_ours = it != g_levels.end();
    g_visit = !g_ours && pvz2_infinite_world_level(name) != 0;
    g_needed = g_ours && it->second.pots;
    g_day = g_ours ? it->second.day : 0;
    g_type = 0;
    g_asked = Asked{};
    std::memset(g_pots, 0, sizeof(g_pots));
    if (g_ours) pvz2_event_log_printf("MODS", "first_rules", "level=%s pots=%d day=%d known_day=%d plants=%d", name, g_needed ? 1 : 0, g_day, known_day(), (int)g_plants.size());
}

extern "C" int pvz2_first_rules_hook_at(unsigned va, int *reg, int *answers) {
    for (int i = 1; i < (int)(sizeof(kHooks) / sizeof(kHooks[0])); ++i) {
        if (va != kHooks[i].va || !supported()) continue;
        *reg = kHooks[i].reg;
        *answers = kHooks[i].answers ? 1 : 0;
        return i;
    }
    return kNone;
}

extern "C" void pvz2_first_rules_on_hook(int hook, unsigned value, unsigned sp) {
    std::uint32_t answer = value;
    if (hook == kIceBlock && g_ours) answer = 0;
    if (g_needed && (hook == kEaten || hook == kFood)) answer = 1;
    if (g_needed && hook == kCell) {
        g_asked = Asked{};
        if (read(value, g_asked.cell, sizeof(g_asked.cell))) g_asked.sp = sp;
    }
    if (g_needed && hook == kType) g_asked.type = value;
    if (g_needed && hook == kVerdict) {
        const Asked a = g_asked;
        g_asked = Asked{};
        const int c = a.cell[0], r = a.cell[1];
        const bool here = a.type != 0 && a.sp - sp == 0x48 && c >= 0 && c < kColumns && r >= 0 && r < kRows;   /* 9 registers and 0x24 */
        if (here && value == 0 && word(a.type) != so() + kPotType && !g_pots[0][c][r]) {
            answer = kNeedsLilyPad;
            pvz2_event_log_printf("MODS", "first_rules", "needs_pot column=%d row=%d", c, r);
        }
    }
    if (g_needed && hook == kAdvice && g_words != 0) answer = g_words;
    if (hook == kPlayer) g_player = value;
    if (hook == kOwned && g_owned != 0 && known(value)) answer = g_owned;
    if (hook == kGridType) g_type = known(value + kTypeName) ? value : 0;
    if (hook == kGridOwned && g_type != 0) answer = word(g_type + kTypeNumber);
    if (hook >= kStreetA && hook <= kStreetD && g_ours) answer = (std::uint32_t)pvz2_extra_world_street((std::int32_t)value);
    if (hook == kRowAsked) g_row_ours = put_away(value);
    if (hook == kRowOpener && g_row_ours) answer = 1;
    if (hook == kWorldAsked) g_world_ours = put_away(value), g_world_open = pvz2_infinite_world_lock(value) == 2;
    if (hook == kWorldOpen && g_world_ours) answer = 0;
    if (hook == kWorldOpen && g_world_open) answer = 1;      /* its keys are the finished worlds, not the ones in hand */
    if (hook == kSoonAsked) g_soon_ours = put_away(value);
    if (hook == kSoon && g_soon_ours) answer = 1;
    if (hook == kIsland) g_island_ours = put_away(word(word(so() + kWorldListVa) + 4) + word(value + kIslandRow) * kWorldRow);
    if (hook == kIsland && pvz2_infinite_world_lock(word(word(so() + kWorldListVa) + 4) + word(value + kIslandRow) * kWorldRow) != 0) g_infinite_island = value;
    if (hook == kIslandState && g_island_ours) answer = value | kOpenBit;
    if (hook == kTypeAsked) g_type_asked = value;
    if (hook == kTypeHidden && !g_ours && !g_visit && word(word(so() + kAppVa) + kAppBoard) != 0 && !first_plant(g_type_asked + kTypeName).empty()) answer = 1;
    write(sp - 4, &answer, 4);
}

extern "C" void pvz2_first_rules_on_draw(int hook, unsigned entry) {
    if (!g_needed || !supported()) return;
    if (hook == 3) {
        std::memcpy(g_pots[0], g_pots[1], sizeof(g_pots[0]));
        std::memset(g_pots[1], 0, sizeof(g_pots[1]));
        return;
    }
    int column = 0, row = 0;
    const std::uint32_t thing = hook == 5 ? word(entry + kOwner) : 0;
    if (thing != 0 && pvz2_first_rules_is_pot(thing) && cell_of(thing, column, row)) g_pots[1][column][row] = true;
}

extern "C" int pvz2_first_rules_is_pot(unsigned thing) {
    return supported() && word(thing) == so() + kPlantTable && word(word(thing + kPlantKind)) == so() + kPotBody ? 1 : 0;
}

extern "C" int pvz2_first_rules_on_pot(unsigned thing) {
    int column = 0, row = 0;
    return g_needed && supported() && cell_of(thing, column, row) && g_pots[0][column][row] && !pvz2_first_rules_is_pot(thing) ? 1 : 0;
}

/* The infinite world's island follows its keys while the map is in sight. */
static void light_island() {
    const std::uint32_t island = g_infinite_island;
    g_infinite_island = 0;
    if (island == 0 || !supported()) return;
    const int lock = pvz2_infinite_world_lock(word(word(so() + kWorldListVa) + 4) + word(island + kIslandRow) * kWorldRow);
    const std::uint32_t before = word(island + kIslandMarks), clean = before & ~(kMarkOpen | kMarkSoon | kMarkThere | kMarkShut);
    if (lock == 0 || (lock == 1) == ((before & kMarkSoon) != 0)) return;
    const std::uint32_t now = lock == 1 ? clean | kMarkSoon : clean | kMarkThere | kMarkOpen;
    const bool done = write(island + kIslandMarks, &now, 4);
    if (done && lock == 2) pvz2native::call_guest_between_frames(so() + kIslandReadVa, island, 0);
    pvz2_event_log_printf("MODS", "infinite_world", "island=%s marks=%x before=%x done=%d", lock == 1 ? "shut" : "open", now, before, done ? 1 : 0);
}

extern "C" int pvz2_first_rules_has_met(const char *plant) {
    const auto it = g_plants.find(plant);
    return it != g_plants.end() && it->second <= known_day() ? 1 : 0;
}

extern "C" void pvz2_first_rules_tick(void) {
    light_island();
    if ((!g_ours && !g_visit) || g_no_memory || !supported()) return;
    if (g_owned == 0) {
        g_owned = pvz2native::call_guest_between_frames(so() + kNewVa, sizeof(kAlwaysOwned), 0);
        if (g_owned == 0 || !write(g_owned, kAlwaysOwned, sizeof(kAlwaysOwned))) {
            std::printf("pvz2: [rules] no memory; the first game's plants cannot be chosen\n");
            g_owned = 0, g_no_memory = true;
            return;
        }
    }
    if (!g_needed || g_words != 0) return;
    g_words = pvz2native::call_guest_between_frames(so() + kNewVa, sizeof(kWords), 0);
    if (g_words == 0 || !write(g_words, kWords, sizeof(kWords))) {
        std::printf("pvz2: [rules] no memory for the words about the pot; the ones about the lily pad stay\n");
        g_words = 0, g_no_memory = true;
    }
}
