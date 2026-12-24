/* SPDX-License-Identifier: MIT */
/* Deals the three levels many times, the game's choice being any symbol: never one alone at the end. */
#include <cstdio>
#include <random>
#include <pvz2native/mods/mummy_cards.h>

int main() {
    std::mt19937 dice(20261224);
    int bad = 0, kept = 0, all = 0;
    for (int types = 3; types <= 5; ++types)
        for (int game = 0; game < 20000; ++game) {
            int counts[8] = {types == 3 ? 9 : 0};
            const int total = pvz2_mummy_cards_total(types);
            for (int left = total; left > 0; --left) {
                const int chosen = static_cast<int>(dice() % static_cast<unsigned>(types));
                const int now = pvz2_mummy_cards_choose(chosen, counts, types, left, dice());
                if (now < 0 || now >= types) { ++bad; break; }
                kept += now == chosen; ++all; ++counts[now];
            }
            for (int i = 0; i < types; ++i) bad += counts[i] & 1;
        }
    const int two[3] = {1, 1, 0};
    if (pvz2_mummy_cards_choose(2, two, 3, 0, 0) != 2 || pvz2_mummy_cards_choose(2, two, 3, 2, 1) != 1) ++bad;
    std::printf("mummy cards: %s (%d of %d as the game chose)\n", bad == 0 ? "PASS" : "FAIL", kept, all);
    return bad != 0;
}
