/* SPDX-License-Identifier: MIT */
/* See first_rules.h. textures/rules.txt in the mod folder has every level of the world, a line
 * each, and "pots" after those where plants need one:
 *   <level> [pots]
 * Read from libPVZ2.so 13.5.2 (versionCode 1064, ARM32), refused for any other:
 * - 0xccb004(planter, cell{column,row}*, type ref*, bool, int) says why a plant cannot go in a
 *   cell, 0 if it can. The type itself is at sl by 0xccb524, and the answer at r4 when it ends
 *   at 0xccb1d0. 0x22 is "a lily pad first", whose words are at r1 by 0xe266ec.
 * - A flower pot is a type of ours with PvZ 2's lily pad for body: both hold a plant on them.
 * - A zombie killed by an ice bloom (what our ice-shroom is made of) becomes a block of ice:
 *   by 0x1070b60 r0 says if the plant that hit it was one.
 * - 0x1405014 says if a zombie can eat a lily pad: never on dry land. By 0x14050dc r8 says if
 *   its cell is under water, and then only what stands on it is eaten before. 0x1404f08 asks the
 *   same, at r6 by 0x1404f84. */
#include <pvz2native/mods/first_rules.h>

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
enum { kNone, kCell, kType, kVerdict, kAdvice, kIceBlock, kEaten, kFood };
constexpr Hook kHooks[] = {{0, 0, false}, {0xccb004, 1, false}, {0xccb524, 10, false}, {0xccb1d0, 4, true}, {0xe266ec, 1, true}, {0x1070b60, 0, true}, {0x14050dc, 8, true}, {0x1404f84, 6, true}};
constexpr Word kCode[] = {{0xccb004, 0xe92d4ff0}, {0xccb520, 0xeb4b9f97}, {0xccb524, 0xe5970000}, {0xccb1d0, 0xe59d0020}, {0xccb1e8, 0x01a00004},
                          {0xe266e8, 0xe08f1001}, {0x1070b5c, 0xe12fff32}, {0x1070b60, 0xe5967064}, {0x1070b64, 0xe3500000},
                          {0x14050dc, 0xe3580000}, {0x14050e0, 0x0a000003}, {0x1404f84, 0xe3560000}, {0x1404f88, 0x0a000006}};
constexpr std::uint32_t kPlantTable = 0x2979b18, kPlantKind = 0x64, kPlantCell = 0x98, kPotBody = 0x2928818, kPotType = 0x29329d8,
                        kOwner = 0xc, kNewVa = 0x2896d80, kNeedsLilyPad = 0x22;
constexpr char kWords[] = "[ADVICE_CLASSIC_NEEDS_POT]";
constexpr int kColumns = 9, kRows = 5;

std::map<std::string, bool> g_levels;              /* ours, and whether plants need a pot */
bool g_loaded = false, g_ours = false, g_needed = false, g_no_memory = false;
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

/* The lawn's cell of a plant, or false. */
bool cell_of(std::uint32_t thing, int &column, int &row) {
    std::int32_t cell[2] = {};                     /* row, column */
    if (word(thing) != so() + kPlantTable || !read(thing + kPlantCell, cell, sizeof(cell))) return false;
    if (cell[0] < 0 || cell[0] >= kRows || cell[1] < 0 || cell[1] >= kColumns) return false;
    row = cell[0], column = cell[1];
    return true;
}

} // namespace

extern "C" void pvz2_first_rules_on_level(const char *name) {
    if (!g_loaded) {
        g_loaded = true;
        if (pvz2_config()->hotpackage_overlay_dir[0] != '\0') {
            std::ifstream in(std::string(pvz2_config()->hotpackage_overlay_dir) + "/textures/rules.txt");
            std::string line;
            while (std::getline(in, line)) {
                std::istringstream s(line);
                std::string level, what;
                if (!(s >> level) || level[0] == '#') continue;
                s >> what;
                g_levels[level] = what == "pots";
            }
        }
    }
    const auto it = g_levels.find(name);
    g_ours = it != g_levels.end();
    g_needed = g_ours && it->second;
    g_asked = Asked{};
    std::memset(g_pots, 0, sizeof(g_pots));
    if (g_ours) pvz2_event_log_printf("MODS", "first_rules", "level=%s pots=%d", name, g_needed ? 1 : 0);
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

extern "C" void pvz2_first_rules_tick(void) {
    if (!g_needed || g_words != 0 || g_no_memory || !supported()) return;
    g_words = pvz2native::call_guest_between_frames(so() + kNewVa, sizeof(kWords), 0);
    if (g_words == 0 || !write(g_words, kWords, sizeof(kWords))) {
        std::printf("pvz2: [rules] no memory for the words about the pot; the ones about the lily pad stay\n");
        g_words = 0, g_no_memory = true;
    }
}
