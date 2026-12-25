/* SPDX-License-Identifier: MIT */
/* See infinite_world.h. Read from libPVZ2.so 13.5.2 (versionCode 1064, ARM32), refused for any other:
 * - At the start 0xa97ae0 goes through the levels its package lists and keeps each with
 *   0xa983dc(list, name text*, path text*), called only from 0xa97d80 with the path 16 bytes below the
 *   name. A level that is not kept there does not exist. A test level nothing uses lends us its place:
 *   its two texts are changed on the way in. What is inside comes from the hot-package folder.
 * - Pictures named after the world: a printf-like 0x1fb1eb8(out, format, name) makes the names of the
 *   places on the map (0xa7f974, the boss 0xa7f670), of the plate with the round (0x192b9ec) and of the
 *   island (0x1185fcc), and 0x17f8c5c(out, format*, name text*) those of the island (0xd5fa84) and of the
 *   island away (0xd5fbcc). The name is at r2 in all of them, and ours is changed there.
 * - The player comes by 0xb8a0e4(world's row, player) and 0x1aa4c2c(player, world's name): the second one
 *   finds the record of an endless zone, 0x48 bytes each in the list at player+0x174: the world's name
 *   and, at +0xc, the round it is on.
 * - A world of the list is there only if 0x1396520(list, row) says so: it asks for the package group
 *   "WorldExists_" + its name, which the game has for its own worlds. Ours asks for the one of modern
 *   (M0.8.96: without this the island was never made, and nothing said why).
 * - It opens with the keys of all the worlds (the user, 2026-12-24): each finished world lights its own on the island in chains.
 * - You go in with every plant you have (the user, 2026-12-24). The record's own cards are the list at +0x18, the
 *   same numbers as the player's plants (player+0x11c): 0xc804fc(chooser, list) shows them, called at 0xc84040
 *   and, back from the screen between rounds, at 0x1051af4. There r1 becomes a list of both. The player's are also put
 *   in the record (0x9c67f4(list, from, to, how many)), so that the prize cards are of plants still missing.
 * - The game's own screen between rounds, 0x185c424(screen), has its copy of the record at +0xb8; the text of each of
 *   its buttons is r2 when 0x18a4194 is called: to go on (0x185f5fc), to start (0x185f80c, 0x185fa5c), and to keep it
 *   and leave (0x185f04c). In our world those are to take the challenge and to leave it there.
 * - Each round won gives a prize: the round in the record goes up by one when it is. While the player lacks any plant of the
 *   shop (the numbers in infinite.txt against player+0x11c) it is the next of them; with none left the second part begins:
 *   only coins and gems, and harder. The coins are the game's own table for its endless zones (CashOutRanks).
 * - The days won are at player+0x140: 20 bytes a world, its number and then where its list is.
 * - Los orígenes comes as one more place (its endless pool and its zombies) when its world's data is here: a place
 *   with no key of its own can come (can_come). */
#include <pvz2native/mods/infinite_world.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include <pvz2native/config.h>
#include <pvz2native/dependencies/dependency.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/game/symbols.h>
#include <pvz2native/mods/first_rules.h>
#include <pvz2native/mods/player_tools.h>
#include <pvz2native/mods/worldkeys_map.h>

#include "../runtime/runtime_internal.h"

namespace {

constexpr const char *kVersion = "13.5.2-row-arm32";
constexpr char kName[] = "infinite";
struct Word { std::uint32_t va, value; };
struct Hook { std::uint32_t va; int reg; bool answers; };
enum { kNone, kListed, kPlace, kBossPlace, kPlate, kIslandB, kIsland, kIslandAway, kWorldAsked, kRecordAsked, kExists,
       kCards, kCardsAgain, kScreen, kGoOn, kStart, kStartAgain, kLeave };
constexpr Hook kHooks[] = {{0, 0, false}, {0xa983dc, 1, false}, {0xa7f974, 2, true}, {0xa7f670, 2, true}, {0x192b9ec, 2, true}, {0x1185fcc, 2, true},
                           {0xd5fa84, 2, true}, {0xd5fbcc, 2, true}, {0xb8a0e4, 1, false}, {0x1aa4c2c, 0, false}, {0x13965b4, 1, false},
                           {0xc84040, 1, true}, {0x1051af4, 1, true}, {0x185c424, 0, false}, {0x185f5fc, 2, false}, {0x185f80c, 2, false}, {0x185fa5c, 2, false}, {0x185f04c, 2, false}};
constexpr Word kCode[] = {{0xa983dc, 0xe92d48f0}, {0xa97d34, 0xe28d5028}, {0xa97d38, 0xe28d7018}, {0xa97d78, 0xe1a01005}, {0xa97d7c, 0xe1a02007}, {0xa97d80, 0xeb000195},
                          {0xa7f974, 0xeb54c94f}, {0xa7f670, 0xeb54ca10}, {0x192b9ec, 0xeb1a1931}, {0x1185fcc, 0xeb38afb9}, {0xd5fa84, 0xeb2a6474}, {0xd5fbcc, 0xeb2a6422},
                          {0xb8a0e4, 0xe92d4ff0}, {0x1aa4c2c, 0xe92d4ff0}, {0x1aa4c54, 0xe5b07174}, {0x1aa4cdc, 0xe2877048}, {0x139659c, 0xebdcfad9}, {0x13965b0, 0xe1a01005}, {0x13965b4, 0xebdbd116},
                          {0xc84038, 0xe2801018}, {0xc84040, 0xebfff12d}, {0x1051af0, 0xe2851018}, {0x1051af4, 0xebf0ba80}, {0x9c67f4, 0xe92d4df0}, {0x185c424, 0xe92d4c70},
                          {0x185f5fc, 0xeb0112e4}, {0x185f80c, 0xeb011260}, {0x185fa5c, 0xeb0111cc}, {0x185f04c, 0xeb011450}, {0x185f5ec, 0xe28d2038}, {0x185f038, 0xe28d2044}};
constexpr std::uint32_t kPathBelow = 0x10, kDaysWon = 0x140, kWorldSize = 0x14, kRecords = 0x174, kRecordSize = 0x48, kRecordRound = 0xc, kRecordCards = 0x18, kScreenRecord = 0xb8, kPlants = 0x11c, kAssignVa = 0x9c67f4, kNewVa = 0x2896d80;
/* Our block in the game's memory: the names to use, as the game's short text and as plain letters. */
constexpr std::uint32_t kIslandText = 0, kIslandLetters = 0x10, kMapLetters = 0x20, kList = 0x40, kListed0 = 0x4c, kMostCards = 1000, kBlock = kListed0 + 4 * kMostCards;
constexpr int kLookAgain = 30, kLookWhenKnown = 120;

struct Key { int world, day; std::string name; };
struct Place { std::string name, rules; int strengths = 0, mixes = 0; };
struct Pick { int round = 0, place = 0, strength = 0, mix = 0; };

bool g_loaded = false, g_listed = false, g_no_memory = false;
std::string g_level, g_lent, g_island, g_maps, g_go, g_stop;
std::vector<Key> g_needs;
std::vector<Place> g_places;
std::atomic<std::uint32_t> g_player{0};
std::atomic<int> g_won{0};
std::atomic<unsigned> g_have{0};   /* which ones, a bit each, in the order of g_needs */
std::atomic<bool> g_no_keys{false}; /* the trick of the mod menu */
std::uint32_t g_block = 0;
int g_wait = 0;
std::mutex g_lock;                 /* what follows: files are asked for from more than one thread */
Pick g_pick;
std::vector<int> g_bag;            /* places still to come before any is repeated */
bool g_pick_read = false;
bool g_screen_ours = false;        /* the screen between rounds is of this world */
struct Prize { std::uint32_t number; std::string plant, name; };
std::vector<Prize> g_prizes;
std::vector<Prize> g_guests;       /* plants of the first game */
int g_round_seen = 0;              /* the round this player was on; 0: not known */
bool g_only_basics = false;        /* no prizes left: the second part */
struct Seen { std::uint32_t record = 0, cards = 0, cards_end = 0, plants = 0, plants_end = 0; } g_seen;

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

std::string folder() { return pvz2_config()->hotpackage_overlay_dir; }

void load() {
    if (g_loaded) return;
    g_loaded = true;
    if (folder().empty()) return;
    std::ifstream in(folder() + "/textures/infinite.txt");
    std::string line, level;
    while (std::getline(in, line)) {
        std::istringstream s(line);
        std::string what;
        if (!(s >> what) || what[0] == '#') continue;
        if (what == "level") s >> level >> g_lent;
        else if (what == "island") s >> g_island;
        else if (what == "maps") s >> g_maps;
        else if (what == "buttons") s >> g_go >> g_stop;
        else if (what == "guest") {
            Prize p;
            if (s >> p.number >> p.plant) g_guests.push_back(p);
        } else if (what == "prize") {
            Prize p;
            std::string names;
            if (!(s >> p.number >> p.plant) || !std::getline(s >> std::ws, names)) continue;
            std::istringstream each(names);
            const std::string language = std::string(pvz2_config()->user_locale).substr(0, 2) + "=";
            for (std::string one; std::getline(each, one, '|');)
                if (one.size() > 3 && (one.compare(0, 3, language) == 0 || (p.name.empty() && one.compare(0, 3, "en=") == 0))) p.name = one.substr(3);
            if (!p.name.empty()) g_prizes.push_back(p);
        } else if (what == "key") {
            Key k{};
            if (s >> k.world >> k.day >> k.name) g_needs.push_back(k);
        } else if (what == "place") {
            Place p;
            if (s >> p.name >> p.strengths >> p.mixes >> p.rules && p.strengths > 0 && p.mixes > 0 && p.name.find_first_of("./\\") == std::string::npos) g_places.push_back(p);
        } else std::printf("pvz2: [infinite] unknown line: %s\n", line.c_str());
    }
    if (level.empty()) return;
    if (g_places.empty() || g_needs.empty() || g_lent.size() < level.size() || g_island.size() > 10 || g_maps.empty() || g_maps.size() > 15) {
        std::printf("pvz2: [infinite] infinite.txt is not whole; no infinite world\n");
        return;
    }
    if (g_go.size() > 31 || g_stop.size() > 31) g_go.clear(), g_stop.clear();
    if (g_island == "-") g_island.clear();
    g_level = level;
    std::printf("pvz2: [infinite] %zu places, %zu keys to open it%s\n", g_places.size(), g_needs.size(), pvz2_config()->infinite_world ? "" : "; switched off");
}

bool there() {
    load();
    return !g_level.empty() && pvz2_config()->infinite_world != 0;
}

bool supported() {
    static int known = -1;
    if (known >= 0) return known != 0;
    if (image() == nullptr || pvz2native::sym().version == nullptr) return false;
    known = there() && std::strcmp(pvz2native::sym().version, kVersion) == 0;
    for (const Word &w : kCode)
        if (known && word(so() + w.va) != w.value) {
            std::printf("pvz2: [infinite] code at 0x%x differs (%08x); no infinite world\n", w.va, word(so() + w.va));
            known = 0;
        }
    return known != 0;
}

/* The game's text: short, twice its length and itself; or long, how much fits | 1, its length and where it is. */
bool text_at(std::uint32_t at, std::string &out, std::uint32_t &letters) {
    std::uint8_t head = 0;
    if (!read(at, &head, 1)) return false;
    const std::uint32_t length = (head & 1) != 0 ? word(at + 4) : head >> 1u;
    letters = (head & 1) != 0 ? word(at + 8) : at + 1;
    if (length > 200) return false;
    out.assign(length, '\0');
    return length == 0 || read(letters, out.data(), length);
}

bool same(const std::string &a, const std::string &b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return std::tolower((unsigned char)x) == std::tolower((unsigned char)y); });
}

/* "…tutorial_plantlevels2" -> "…modern_dangerroom3", where it is: ours is never longer. */
bool lend(std::uint32_t at) {
    std::string now;
    std::uint32_t letters = 0;
    if (!text_at(at, now, letters) || now.size() < g_lent.size() || !same(now.substr(now.size() - g_lent.size()), g_lent)) return false;
    const bool capitals = std::isupper((unsigned char)now.back()) || std::isupper((unsigned char)now[now.size() - g_lent.size()]);
    std::string ours = now.substr(0, now.size() - g_lent.size()) + g_level;
    if (capitals) std::transform(ours.end() - (std::ptrdiff_t)g_level.size(), ours.end(), ours.end() - (std::ptrdiff_t)g_level.size(), [](unsigned char c) { return (char)std::toupper(c); });
    const std::uint32_t length = (std::uint32_t)ours.size();
    std::uint8_t head = 0;
    if (!read(at, &head, 1) || !write(letters, ours.c_str(), length + 1)) return false;
    const std::uint8_t brief = (std::uint8_t)(length * 2);
    return (head & 1) != 0 ? write(at + 4, &length, 4) : write(at, &brief, 1);
}

/* "WorldExists_infinite" -> "WorldExists_modern", where it is: a long text, and the new one is shorter. */
void exists(std::uint32_t at) {
    constexpr char kAsked[] = "WorldExists_infinite", kThere[] = "WorldExists_modern";
    static_assert(sizeof(kThere) <= sizeof(kAsked));
    std::string now;
    std::uint32_t letters = 0;
    if (!text_at(at, now, letters) || now != kAsked || letters == at + 1) return;
    const std::uint32_t length = sizeof(kThere) - 1;
    const bool done = write(letters, kThere, sizeof(kThere)) && write(at + 4, &length, 4);
    static bool told = false;
    if (told) return;
    told = true;
    std::printf("pvz2: [infinite] its world %s\n", done ? "is one of the game's" : "could NOT be put among the game's; no island");
    pvz2_event_log_printf("MODS", "infinite_world", "world_exists=%d", done ? 1 : 0);
}

/* How many of the worlds this player has finished. */
int count_won(std::uint32_t player) {
    std::uint32_t at = word(player + kDaysWon);
    const std::uint32_t end = word(player + kDaysWon + 4);
    if (player == 0 || at == 0 || end < at || end - at > 512 * kWorldSize) return 0;
    std::vector<bool> have(g_needs.size());
    for (; at < end; at += kWorldSize) {
        std::uint8_t world = 0;
        if (!read(at, &world, 1)) break;
        const std::uint32_t from = word(at + 4), to = word(at + 8);
        if (from == 0 || to < from || to - from > 2048) continue;
        for (std::size_t i = 0; i < g_needs.size(); ++i) {
            if (g_needs[i].world != world) continue;
            for (std::uint32_t p = from; p < to; p += 2) {
                std::uint16_t day = 0;
                if (read(p, &day, 2) && day == g_needs[i].day) have[i] = true;
            }
        }
    }
    unsigned bits = 0;
    for (std::size_t i = 0; i < have.size() && i < 32; ++i) bits |= have[i] ? 1u << i : 0;
    g_have = bits;
    return (int)std::count(have.begin(), have.end(), true);
}

void see(std::uint32_t player) {
    if (player == 0) return;
    const bool first = g_player.exchange(player) != player;
    if (first) g_round_seen = 0, g_only_basics = false;
    const int won = count_won(player), before = g_won.exchange(won);
    if (first || won != before) pvz2_event_log_printf("MODS", "infinite_world", "keys=%d of=%d open=%d", won, (int)g_needs.size(), won == (int)g_needs.size() ? 1 : 0);
}

bool named_ours(std::uint32_t text) {
    std::string name;
    std::uint32_t letters = 0;
    return text_at(text, name, letters) && same(name, kName);
}

/* This world's record of a player, or 0 if there is none yet. */
std::uint32_t record_of(std::uint32_t player) {
    std::uint32_t at = player != 0 ? word(player + kRecords) : 0;
    const std::uint32_t end = player != 0 ? word(player + kRecords + 4) : 0;
    if (at == 0 || end < at || end - at > 64 * kRecordSize) return 0;
    for (; at < end; at += kRecordSize)
        if (named_ours(at)) return at;
    return 0;
}

/* The round the player is on: 1 if none was ever played, 0 if there is no player yet. */
int round_now() {
    const std::uint32_t player = g_player;
    if (player == 0) return 0;
    const std::uint32_t at = record_of(player);
    return at != 0 ? std::clamp((int)word(at + kRecordRound), 1, 1000000) : 1;
}

/* A list of numbers of the game (where it starts and ends). false if that is no such list. */
bool numbers(std::uint32_t list, std::vector<std::uint32_t> &out) {
    const std::uint32_t from = word(list), to = word(list + 4);
    if (to < from || ((to - from) & 3u) != 0 || (to - from) / 4 > kMostCards) return false;
    const std::size_t before = out.size();
    out.resize(before + (to - from) / 4);
    return to == from || read(from, out.data() + before, to - from);
}

/* The cards of a list and every plant of the player, none twice, in our memory. How many; 0 if it could not be. */
std::uint32_t all_cards(std::uint32_t list, std::uint32_t player, std::uint32_t *already, bool guests = false) {
    std::vector<std::uint32_t> cards, plants;
    if (g_block == 0 || player == 0 || !numbers(list, cards) || !numbers(player + kPlants, plants)) return 0;
    *already = (std::uint32_t)cards.size();
    for (const std::uint32_t p : plants)
        if (std::find(cards.begin(), cards.end(), p) == cards.end()) cards.push_back(p);
    /* Those of the first game only to choose from: never in the save, which must do without that world. */
    if (guests)
        for (const Prize &p : g_guests)
            if (pvz2_first_rules_has_met(p.plant.c_str()) != 0 && std::find(cards.begin(), cards.end(), p.number) == cards.end()) cards.push_back(p.number);
    if (cards.empty() || cards.size() > kMostCards) return 0;
    const std::uint32_t n = (std::uint32_t)cards.size(), from = g_block + kListed0;
    const std::uint32_t as_list[3] = {from, from + 4 * n, from + 4 * kMostCards};
    return write(from, cards.data(), 4 * n) && write(g_block + kList, as_list, sizeof(as_list)) ? n : 0;
}

/* The player's plants, in the record. Only between frames, and only when either list is not as it was left. */
void keep_cards() {
    const std::uint32_t player = g_player, record = record_of(player);
    if (record == 0 || g_block == 0) return;
    const std::uint32_t list = record + kRecordCards;
    const auto now = [&] { return Seen{record, word(list), word(list + 4), word(player + kPlants), word(player + kPlants + 4)}; };
    const Seen s = now();
    if (std::memcmp(&s, &g_seen, sizeof(s)) == 0) return;
    if (pvz2_player_tools_player() != player) return;   /* another player by now: see() will say so */
    std::uint32_t before = 0;
    const std::uint32_t n = all_cards(list, player, &before);
    if (n > before) {
        const std::uint32_t args[4] = {list, g_block + kListed0, g_block + kListed0 + 4 * n, n};
        pvz2native::call_guest_between_frames_n(so() + kAssignVa, args, 4);
        const bool done = word(list + 4) - word(list) == 4 * n;
        std::printf("pvz2: [infinite] cards of the zone: %u, now %u with the player's plants%s\n", before, n, done ? "" : " (the game did NOT take them)");
        pvz2_event_log_printf("MODS", "infinite_world", "cards_before=%u cards=%u ok=%d", before, n, done ? 1 : 0);
    }
    g_seen = now();
}

/* What the sign says, in the player's language. */
struct Say { char lang[3]; const char *won, *plant, *coins, *gems, *last; };
const Say &say() {
    static const Say kSay[] = {
        {"en", "Round %d survived!", "New plant: %s", "%d coins", "%d gems", "How long can you last?"},
        {"es", "¡Ronda %d superada!", "Planta nueva: %s", "%d monedas", "%d gemas", "¡A ver cuánto aguantas!"},
        {"fr", "Manche %d réussie !", "Nouvelle plante : %s", "%d pièces", "%d gemmes", "Jusqu'où tiendrez-vous ?"},
        {"de", "Runde %d geschafft!", "Neue Pflanze: %s", "%d Münzen", "%d Edelsteine", "Wie lange hältst du durch?"},
        {"it", "Round %d superato!", "Nuova pianta: %s", "%d monete", "%d gemme", "Quanto resisterai?"},
        {"pt", "Rodada %d vencida!", "Planta nova: %s", "%d moedas", "%d gemas", "Até onde você aguenta?"}};
    for (const Say &one : kSay)
        if (std::strncmp(pvz2_config()->user_locale, one.lang, 2) == 0) return one;
    return kSay[0];
}

/* The next plant of the shop the player has not got, or null. */
const Prize *next_prize(std::uint32_t player, std::size_t from = 0) {
    std::vector<std::uint32_t> own;
    if (!numbers(player + kPlants, own)) return nullptr;
    for (std::size_t i = from; i < g_prizes.size(); ++i)
        if (std::find(own.begin(), own.end(), g_prizes[i].number) == own.end()) return &g_prizes[i];
    return nullptr;
}

/* A round was won. Only between frames. */
void reward(std::uint32_t player, int round) {
    constexpr int kCoins[] = {100, 300, 600, 1000, 1500, 2100, 2800, 3600, 4500, 5500}, kMore = 1000, kMostCoins = 50000, kMostGems = 10;
    const Say &words = say();
    char title[96], text[128], coins[40], gems[40];
    std::snprintf(title, sizeof(title), words.won, round);
    for (const Prize *p = next_prize(player); p != nullptr; p = next_prize(player, (std::size_t)(p - g_prizes.data()) + 1)) {
        if (pvz2_player_tools_give_plant(p->plant.c_str()) == 0) continue; /* the game would not: the next one */
        std::snprintf(text, sizeof(text), words.plant, p->name.c_str());
        pvz2_sign_show(title, text);
        std::printf("pvz2: [infinite] round %d won: the plant %s\n", round, p->plant.c_str());
        pvz2_event_log_printf("MODS", "infinite_prize", "round=%d plant=%s", round, p->plant.c_str());
        return;
    }
    const bool begins = !g_only_basics;
    g_only_basics = true;
    const int c = round <= 10 ? kCoins[round - 1] : std::min(kCoins[9] + (round - 10) * kMore, kMostCoins), g = std::min(kMostGems, 1 + round / 5);
    pvz2_player_tools_add(c, g);
    std::snprintf(coins, sizeof(coins), words.coins, c);
    std::snprintf(gems, sizeof(gems), words.gems, g);
    std::snprintf(text, sizeof(text), "%s + %s", coins, gems);
    pvz2_sign_show(begins ? words.last : title, text);
    std::printf("pvz2: [infinite] round %d won: %d coins and %d gems, no plants left to win\n", round, c, g);
    pvz2_event_log_printf("MODS", "infinite_prize", "round=%d coins=%d gems=%d", round, c, g);
}

/* Watches the round of the record: one more than it was, for the same player, is a round won. */
void watch_round() {
    const std::uint32_t player = g_player, record = record_of(player);
    const int now = record != 0 ? std::clamp((int)word(record + kRecordRound), 0, 1000000) : 0, before = g_round_seen;
    if (now == before) return;
    if (player == 0 || pvz2_player_tools_player() != player) return;
    g_round_seen = now;
    if (before >= 1 && now == before + 1) reward(player, before);
}

/* A button's text becomes ours, where it is: its memory holds 31 letters and ours are never longer. */
void button(std::uint32_t text, const std::string &ours) {
    if (!g_screen_ours || ours.empty()) return;
    const std::uint32_t head = word(text), room = head & ~1u, letters = word(text + 8), length = (std::uint32_t)ours.size();
    const bool done = (head & 1u) != 0 && length < room && write(letters, ours.c_str(), length + 1) && write(text + 4, &length, 4);
    if (!done) std::printf("pvz2: [infinite] the button %s could NOT be put\n", ours.c_str());
}

std::string pick_file() {
    std::string dir = pvz2_config()->userdata_dir;
    while (!dir.empty() && (dir.back() == '/' || dir.back() == '\\')) dir.pop_back();
    return dir.empty() ? "" : dir + "/infinite_world.txt";
}

void read_pick() {
    g_pick_read = true;
    std::ifstream in(pick_file());
    std::string line;
    Pick p;
    const auto place = [](const std::string &name) {
        for (std::size_t i = 0; i < g_places.size(); ++i) if (g_places[i].name == name) return (int)i;
        return -1;
    };
    p.place = -1;
    while (std::getline(in, line)) {
        std::istringstream s(line);
        std::string what, name;
        s >> what;
        if (what == "round") s >> p.round >> name >> p.strength >> p.mix, p.place = place(name);
        else if (what == "next") while (s >> name) if (place(name) >= 0) g_bag.push_back(place(name));
    }
    if (p.place >= 0 && p.round > 0 && p.strength >= 0 && p.strength < g_places[p.place].strengths && p.mix >= 0 && p.mix < g_places[p.place].mixes) g_pick = p;
}

/* Whether a place can come: its world is finished. A place with no key of its own comes whenever the data has
 * it: Los orígenes is one of those, and only the data its own world makes brings it. */
bool can_come(int place) {
    if (g_no_keys) return true;
    for (std::size_t i = 0; i < g_needs.size() && i < 32; ++i)
        if (g_needs[i].name == g_places[place].name) return (g_have >> i & 1u) != 0;
    return true;
}

void draw_lots(int round) {
    static std::mt19937 lots{std::random_device{}()};
    const int before = g_pick.round > 0 ? g_pick.place : -1;
    g_bag.erase(std::remove_if(g_bag.begin(), g_bag.end(), [](int i) { return !can_come(i); }), g_bag.end());
    if (g_bag.empty()) {
        for (std::size_t i = 0; i < g_places.size(); ++i) if (can_come((int)i)) g_bag.push_back((int)i);
        if (g_bag.empty()) return;                   /* shut: nobody gets here */
        std::shuffle(g_bag.begin(), g_bag.end(), lots);
        if (g_bag.size() > 1 && g_bag.back() == before) std::swap(g_bag.front(), g_bag.back());
    }
    Pick p;
    p.round = round;
    p.place = g_bag.back();
    g_bag.pop_back();
    /* Harder and harder, every two rounds, but never the same for everybody: a little less or up to two more. */
    constexpr int kLuck[] = {-1, 0, 0, 0, 1, 1, 2};
    p.strength = std::clamp(std::min(4, (round - 1) / 2 + (g_only_basics ? 2 : 0)) + kLuck[lots() % 7], 0, g_places[p.place].strengths - 1);
    p.mix = (int)(lots() % (unsigned)g_places[p.place].mixes);
    g_pick = p;
    const Place &where = g_places[p.place];
    std::printf("pvz2: [infinite] round %d: %s, strength %d of %d, mix %d\n", round, where.name.c_str(), p.strength + 1, where.strengths, p.mix);
    pvz2_event_log_printf("MODS", "infinite_world", "round=%d place=%s strength=%d mix=%d", round, where.name.c_str(), p.strength + 1, p.mix);
    /* So that the same round is the same place after closing the game. Whole or not at all. */
    const std::string file = pick_file(), partial = file + ".new";
    if (file.empty()) return;
    {
        std::ofstream out(partial, std::ios::trunc);
        out << "round " << p.round << ' ' << where.name << ' ' << p.strength << ' ' << p.mix << "\nnext";
        for (const int i : g_bag) out << ' ' << g_places[i].name;
        out << '\n';
        if (!out.flush()) {
            std::printf("pvz2: [infinite] the round could not be written in %s\n", partial.c_str());
            return;
        }
    }
    std::remove(file.c_str());
    if (std::rename(partial.c_str(), file.c_str()) != 0) std::printf("pvz2: [infinite] the round could not be kept in %s\n", file.c_str());
}

void put(char *out, unsigned size, const std::string &text) { std::snprintf(out, size, "%s", text.c_str()); }

} // namespace

extern "C" int pvz2_infinite_world_serve(const char *rel, char *out, unsigned size, char *level, unsigned level_size) {
    load();
    level[0] = '\0';
    if (g_level.empty()) return 0;
    if (!there()) {
        if (std::strcmp(rel, "worldmaplist.rton") != 0) return 0;
        put(out, size, "worldmaplist_without.rton");
        return 1;
    }
    if (rel != "levels/" + g_level + ".rton") return 0;
    std::lock_guard<std::mutex> hold(g_lock);
    if (!g_pick_read) read_pick();
    const int round = round_now();
    if (round != 0 && round != g_pick.round) draw_lots(round);
    if (g_pick.round == 0) return 0;            /* the game only looks whether the level exists */
    const Place &p = g_places[g_pick.place];
    put(out, size, std::string("levels/") + kName + "/" + p.name + "_" + std::to_string(g_pick.strength) + "_" + std::to_string(g_pick.mix) + ".rton");
    if (p.rules != "-") put(level, level_size, p.rules);
    return 1;
}

extern "C" int pvz2_infinite_world_level(const char *name) {
    std::string level = name;
    if (level.rfind("levels/", 0) == 0) level.erase(0, 7);
    if (level.size() > 5 && level.compare(level.size() - 5, 5, ".rton") == 0) level.erase(level.size() - 5);
    return there() && !g_level.empty() && level == g_level ? 1 : 0;
}
extern "C" int pvz2_infinite_world_needed(void) { return there() ? (int)g_needs.size() : 0; }
extern "C" int pvz2_infinite_world_won(void) { return g_no_keys ? (int)g_needs.size() : g_won.load(); }
extern "C" unsigned pvz2_infinite_world_which(void) { return g_no_keys ? ~0u : g_have.load(); }
extern "C" int pvz2_infinite_world_has_no_keys(void) { return g_no_keys ? 1 : 0; }
extern "C" void pvz2_infinite_world_no_keys(int on) {
    g_no_keys = on != 0;
    pvz2_event_log_printf("MODS", "infinite_world", "no_keys=%d keys=%d", on != 0 ? 1 : 0, g_won.load());
}

extern "C" int pvz2_infinite_world_lock(unsigned text) {
    if (!there()) return 0;
    std::string name;
    std::uint32_t letters = 0;
    return text_at(text, name, letters) && same(name, kName) ? (pvz2_infinite_world_won() < (int)g_needs.size() ? 1 : 2) : 0;
}

extern "C" int pvz2_infinite_world_hook_at(unsigned va, int *reg, int *answers) {
    for (int i = 1; i < (int)(sizeof(kHooks) / sizeof(kHooks[0])); ++i) {
        if (va != kHooks[i].va || !supported()) continue;
        *reg = kHooks[i].reg;
        *answers = kHooks[i].answers ? 1 : 0;
        return i;
    }
    return kNone;
}

extern "C" void pvz2_infinite_world_on_hook(int hook, unsigned value, unsigned sp) {
    std::uint32_t answer = value;
    if (hook == kListed && !g_listed && lend(value)) {
        g_listed = lend(value - kPathBelow);
        std::printf("pvz2: [infinite] level %s %s\n", g_level.c_str(), g_listed ? "is in the game's list" : "could NOT get its path; it will not open");
        pvz2_event_log_printf("MODS", "infinite_world", "level=%s listed=%d", g_level.c_str(), g_listed ? 1 : 0);
    }
    if (hook == kExists) exists(value);
    if (hook == kWorldAsked || hook == kRecordAsked) see(value);
    if (hook >= kPlace && hook <= kIslandB && g_block != 0) {
        char now[sizeof(kName)] = {};
        const bool ours = read(value, now, sizeof(now)) && now[sizeof(now) - 1] == '\0' && same(now, kName);
        if (ours && hook != kIslandB) answer = g_block + kMapLetters;
        if (ours && hook == kIslandB && !g_island.empty()) answer = g_block + kIslandLetters;
    }
    if ((hook == kIsland || hook == kIslandAway) && g_block != 0 && !g_island.empty()) {
        std::string now;
        std::uint32_t letters = 0;
        if (text_at(value, now, letters) && same(now, kName)) answer = g_block + kIslandText;
    }
    if ((hook == kCards || hook == kCardsAgain) && named_ours(value - kRecordCards)) {
        std::uint32_t before = 0;
        const std::uint32_t n = all_cards(value, g_player, &before, true);
        if (n != 0) answer = g_block + kList;
        std::printf("pvz2: [infinite] plants to choose from: %u of the zone, %u with the player's%s\n", before, n, n != 0 ? "" : " (could NOT be put together)");
    }
    if (hook == kScreen) g_screen_ours = named_ours(value + kScreenRecord);
    if (hook >= kGoOn && hook <= kStartAgain) button(value, g_go);
    if (hook == kLeave) button(value, g_stop);
    if (kHooks[hook].answers) write(sp - 4, &answer, 4);
}

extern "C" void pvz2_infinite_world_tick(void) {
    if (!supported()) return;
    if (g_block == 0 && !g_no_memory) {
        std::uint8_t ours[kBlock] = {};
        ours[kIslandText] = (std::uint8_t)(g_island.size() * 2);
        std::memcpy(ours + kIslandText + 1, g_island.data(), g_island.size());
        std::memcpy(ours + kIslandLetters, g_island.data(), g_island.size());
        std::memcpy(ours + kMapLetters, g_maps.data(), g_maps.size());
        g_block = pvz2native::call_guest_between_frames(so() + kNewVa, kBlock, 0);
        if (g_block == 0 || !write(g_block, ours, kBlock)) {
            std::printf("pvz2: [infinite] no memory for the names of its pictures\n");
            g_block = 0, g_no_memory = true;
        }
    }
    watch_round();
    keep_cards();
    if (--g_wait > 0) return;
    see(pvz2_player_tools_player());
    g_wait = g_player != 0 ? kLookWhenKnown : kLookAgain;
}
