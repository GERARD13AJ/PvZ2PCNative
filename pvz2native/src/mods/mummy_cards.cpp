/* SPDX-License-Identifier: MIT */
/* See mummy_cards.h. The game evens the symbols out only in the last four cards of what it
 * takes for the last wave, and a level can end with a sun and a cone that match nothing (the
 * user's day 7, 2026-12-24). Here every card is counted: while there are as many symbols
 * without a partner as cards to deal, the next one is one of those. The rest is the game's.
 *
 * Read from libPVZ2.so 13.5.2 (versionCode 1064, ARM32), refused for any other:
 * - 0x955198, the end of the deal (0x954cb0): r8 module, sb camel, r4 symbol, r5 how many
 *   symbols. Module +0x98 cards dealt by symbol, the tutorial's nine included; +0x78 is 9
 *   while playing. The tutorial's do not come this way.
 * - Camel +0x344 its symbol (0xeb895c only writes it); its picture is put on later. */
#include <pvz2native/mods/mummy_cards.h>

#ifndef PVZ2_MUMMY_CARDS_TESTING
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>

#include <pvz2native/config.h>
#include <pvz2native/dependencies/dependency.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/game/symbols.h>

#include "../runtime/runtime_internal.h"
#endif

int pvz2_mummy_cards_choose(int chosen, const int *counts, int types, int left, unsigned dice) {
    int alone = 0;
    for (int i = 0; i < types; ++i) alone += counts[i] & 1;
    if (left <= 0 || alone == 0 || alone < left) return chosen;
    int skip = static_cast<int>(dice % static_cast<unsigned>(alone));
    for (int i = 0; i < types; ++i)
        if ((counts[i] & 1) != 0 && skip-- == 0) return i;
    return chosen;
}

int pvz2_mummy_cards_total(int types) {        /* tools/build_mummy_memory.py checks these */
    return types == 3 ? 45 : types == 4 ? 74 : types == 5 ? 108 : 0;
}

#ifndef PVZ2_MUMMY_CARDS_TESTING
namespace {

constexpr std::uint32_t kDealt = 0x955198, kCounts = 0x98, kCamelType = 0x344;
constexpr std::uint32_t kWords[] = {0xe5980098, 0xe7901104, 0xe2811001, 0xe7801104};
constexpr int kMostTypes = 16;

std::uint32_t g_module = 0;
int g_dealt = 0, g_sum = -1;                    /* of the waves; all of them after the last one */
std::mt19937 g_dice{std::random_device{}()};

const pvz2_elf_image_t *image() { return pvz2native::runtime::g_image; }
bool in_memory(std::uint32_t a, std::uint32_t n) { return image() != nullptr && a >= 0x1000u && (std::uint64_t)a + n <= image()->mem_size; }
std::uint8_t *at(std::uint32_t a) { return reinterpret_cast<std::uint8_t *>(image()->mem) + a; }

bool supported() {
    static int known = -1;
    if (known >= 0) return known != 0;
    if (image() == nullptr || pvz2native::sym().version == nullptr) return false;
    known = std::strcmp(pvz2native::sym().version, "13.5.2-row-arm32") == 0 && pvz2_config()->hotpackage_overlay_dir[0] != '\0';
    if (known && std::memcmp(at(static_cast<std::uint32_t>(image()->so_base) + kDealt), kWords, sizeof(kWords)) != 0) {
        std::printf("pvz2: [mummy] the deal of the cards differs; it stays as it is\n");
        known = 0;
    }
    return known != 0;
}

}  // namespace

int pvz2_mummy_cards_hook_at(unsigned va) { return va == kDealt && supported() ? 1 : 0; }

unsigned pvz2_mummy_cards_dealt(unsigned module, unsigned camel, unsigned type, unsigned types) {
    std::uint32_t list = 0;
    int counts[kMostTypes];
    if (types == 0 || types > kMostTypes || !in_memory(module, kCounts + 4) || !in_memory(camel, kCamelType + 4)) return type;
    std::memcpy(&list, at(module + kCounts), 4);
    if (!in_memory(list, types * 4)) return type;
    std::memcpy(counts, at(list), types * 4);
    int sum = 0;
    for (unsigned i = 0; i < types; ++i) sum += counts[i];
    if (module != g_module || sum != g_sum) { g_module = module; g_dealt = 0; }   /* another game */
    const int total = pvz2_mummy_cards_total(static_cast<int>(types)), left = total - g_dealt;
    if (g_dealt == 0 && total != 0 && ((sum + total) & 1) != 0) {
        std::printf("pvz2: [mummy] an odd number of cards (%d before the waves); one will have no partner\n", sum);
        pvz2_event_log_printf("MODS", "mummy_cards_odd", "before=%d total=%d", sum, total);
    }
    const unsigned now = static_cast<unsigned>(pvz2_mummy_cards_choose(static_cast<int>(type), counts, static_cast<int>(types), left, g_dice()));
    if (now != type) std::memcpy(at(camel + kCamelType), &now, 4);
    ++g_dealt;
    g_sum = sum + 1;
    pvz2_event_log_printf("MODS", "mummy_card", "number=%d of=%d symbol=%u game_chose=%u", g_dealt, total, now, type);
    return now;
}
#endif
