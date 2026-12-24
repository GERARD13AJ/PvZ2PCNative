/* SPDX-License-Identifier: MIT */
/* See player_tools.h. Read from libPVZ2.so 13.5.2 (versionCode 1064, ARM32), refused for any other:
 *  - 0x1a98b70(player, amount, source*) adds coins (player+0xbc) and 0x1a9f5e4 gems (+0xc4). Both
 *    tell the counters on screen and ask for the save. The source is four texts for statistics.
 *  - Spending takes the amount away at 0x1a98db0 (coins) and 0x1a9f830 (gems): "sub r2,r0,r7".
 *  - 0x1aa15c8(player, name*, 2, 1, reason*, empty*) gives a plant for good, as the game does when it
 *    makes a new player; a name it does not know or a plant already owned changes nothing. The numbers
 *    of those owned are the list at player+0x11c.
 *  - The player is what virtual +0xc of the profile manager answers, as in worldkeys.cpp. */
#include <pvz2native/mods/player_tools.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include <pvz2native/dependencies/dependency.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/game/symbols.h>

#include "../runtime/runtime_internal.h"

namespace {

constexpr const char *kVersion = "13.5.2-row-arm32";
constexpr std::uint32_t kAddCoinsVa = 0x1a98b70, kAddGemsVa = 0x1a9f5e4, kGivePlantVa = 0x1aa15c8;
constexpr std::uint32_t kSpendVa[PVZ2_KEEP_COUNT] = {0x1a98db0, 0x1a9f830};
constexpr std::uint32_t kTakeAway = 0xe0402007, kTakeNothing = 0xe1a02000; /* sub r2,r0,r7 ; mov r2,r0 */
struct Fingerprint { std::uint32_t va, words[6]; };
constexpr Fingerprint kCode[] = {
    {kAddCoinsVa, {0xe92d48f0, 0xe28db010, 0xe24dd020, 0xe1a06000, 0xe59f01a8, 0xe3510000}},
    {kAddGemsVa, {0xe92d4df0, 0xe28db018, 0xe24dd020, 0xe1a07000, 0xe59f01b4, 0xe3510000}},
    {kSpendVa[0], {kTakeAway, 0xe58420bc, 0xe59f0164, 0xe79f0000, 0xe3500000, 0x1a000006}},
    {kSpendVa[1], {kTakeAway, 0xe58420c4, 0xe59f0168, 0xe79f0000, 0xe3500000, 0x1a000006}},
    {kGivePlantVa, {0xe92d4ff0, 0xe28db01c, 0xe24dd05c, 0xe1a09000, 0xe59f0514, 0xe1a06001}},
};
constexpr std::uint32_t kProfilesVa = 0x29fd264, kNewVa = 0x2896d80;
constexpr std::uint32_t kCoins = 0xbc, kGems = 0xc4, kPlants = 0x11c;
constexpr int kMost = 999999999, kPlantsPerFrame = 4, kLookAgain = 60;
/* Our block in the game's memory: an empty source, two texts, and a name. */
constexpr std::uint32_t kBlock = 0x80, kReason = 0x40, kEmpty = 0x4c, kName = 0x58, kLetters = 0x64;

/* Without what the player could not hold (parts of other plants) and without the six that the
 * shop only gives for real money. */
constexpr const char *kPlantNames[] = {
    "sunflower", "peashooter", "wallnut", "potatomine", "bloomerang", "cabbagepult", "iceburg", "gravebuster", "twinsunflower", "bonkchoy",
    "repeater", "snowpea", "kernelpult", "snapdragon", "powerlily", "spikeweed", "coconutcannon", "cherry_bomb", "springbean", "spikerock",
    "threepeater", "squash", "splitpea", "chilibean", "torchwood", "lightningreed", "tallnut", "jalapeno", "peapod", "melonpult", "wintermelon",
    "imitater", "laser_bean", "blover", "citron", "empea", "starfruit", "holonut", "magnifyinggrass", "powerplant", "hypnoshroom", "sunshroom",
    "puffshroom", "fumeshroom", "sunbean", "peanut", "magnetshroom", "chomper", "lilypad", "tanglekelp", "bowlingbulb", "homingthistle", "guacodile",
    "banana", "ghostpepper", "sweetpotato", "sapfling", "hurrikale", "hotpotato", "pepperpult", "chardguard", "firepeashooter", "stunion", "xshot",
    "dandelion", "lavaguava", "redstinger", "akee", "endurian", "toadstool", "stallia", "goldleaf", "phatbeet", "celerystalker", "thymewarp",
    "electricblueberry", "garlic", "sporeshroom", "intensivecarrot", "jackolantern", "grapeshot", "primalpeashooter", "primalwallnut",
    "perfumeshroom", "coldsnapdragon", "primalsunflower", "primalpotatomine", "shrinkingviolet", "moonflower", "nightshade", "shadowshroom",
    "bloominghearts", "dusklobber", "escaperoot", "grimrose", "goldbloom", "electriccurrant", "wasabiwhip", "kiwibeast", "aloe", "applemortar",
    "witchhazel", "parsnip", "missiletoe", "caulipower", "electricpeashooter", "hollyknight", "filamint", "peppermint", "wintermint", "enlightenmint",
    "reinforcemint", "bombardmint", "ailmint", "enchantmint", "containmint", "enforcemint", "armamint", "concealmint", "spearmint", "appeasemint",
    "shadowpeashooter", "poisonpeashooter", "slingpea", "snappea", "zoybeanpod", "dazeychain", "electricitea", "blastberry", "pokra", "imppear",
    "pumpkin", "pyrevine", "icebloom", "dartichoke", "ultomato", "gumnut", "shinevine", "tumbleweed", "olivepit", "puffball", "explodeovine",
    "murkadamia", "turkeypult", "headbutter", "boingsetta", "stickybombrice", "hocus", "gloomvine", "draftodil", "boomflower", "pvine", "inferno",
    "solarsage", "powervine", "noctarine", "heathseeker", "iceweed", "tigergrass", "teleportatomine", "blockoli", "buttercup", "bramblebush",
    "rhubarbarian", "megagatling", "levitater", "tombtangler", "vamporcini", "meteorflower", "chillypepper", "waterrabbit", "buzzbutton", "boomberry",
    "seaflora", "maybee", "scaredyshroom", "bamboospartan", "sundewtangler", "beansprout", "nightcap", "cranjelly", "buduhboom", "iceshroom",
    "dragonbruit", "electricpeel", "seashroom", "guardshroom", "aquavine", "mangofier", "blastspinner", "doomshroom", "blazeleaf", "frostbonnet",
    "znakelily", "sweetheartsnare", "hammeruit", "seashooter", "cornfetti", "devourbloom", "sourshot", "brainstem", "lemonaid", "rose",
    "blazingknight", "sakura", "voltsnapdragon", "thornwhip", "pyroak", "cactalog", "baneberry",
};
constexpr int kPlantCount = (int)(sizeof(kPlantNames) / sizeof(kPlantNames[0]));

std::atomic<int> g_add_coins{0}, g_add_gems{0}, g_coins{0}, g_gems{0}, g_state{PVZ2_PLANTS_IDLE}, g_added{0};
std::atomic<bool> g_keep[PVZ2_KEEP_COUNT] = {}, g_fill[PVZ2_KEEP_COUNT] = {}, g_known{false}, g_asked{false}, g_unlock{false};
bool g_patched[PVZ2_KEEP_COUNT] = {};
int g_wait = 0, g_next = 0, g_before = 0;
std::uint32_t g_block = 0;

bool in_memory(std::uint32_t a, std::uint32_t n) {
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    return img != nullptr && a >= 0x1000u && (std::uint64_t)a + n <= img->mem_size;
}
bool read(std::uint32_t a, void *out, std::uint32_t n) {
    if (!in_memory(a, n)) return false;
    std::memcpy(out, static_cast<const std::uint8_t *>(pvz2native::runtime::g_image->mem) + a, n);
    return true;
}
bool write(std::uint32_t a, const void *in, std::uint32_t n) {
    if (!in_memory(a, n)) return false;
    std::memcpy(static_cast<std::uint8_t *>(pvz2native::runtime::g_image->mem) + a, in, n);
    return true;
}
std::uint32_t u32(std::uint32_t a) { std::uint32_t v = 0; return read(a, &v, 4) ? v : 0; }
std::uint32_t so() { return static_cast<std::uint32_t>(pvz2native::runtime::g_image->so_base); }

/* How many plants the player owns, or -1 if that is no player. */
int owned(std::uint32_t player) {
    const std::uint32_t a = u32(player + kPlants), b = u32(player + kPlants + 4);
    if (player == 0 || a == 0 || b < a || ((b - a) & 3u) != 0 || b - a > 4096u) return -1;
    return (int)((b - a) / 4);
}

std::uint32_t player() {
    const std::uint32_t manager = u32(so() + kProfilesVa), getter = manager != 0 ? u32(u32(manager) + 0xc) : 0;
    if (getter < so() || getter >= so() + pvz2native::runtime::g_image->so_span) return 0;
    const std::uint32_t p = pvz2native::call_guest_between_frames(getter, manager, 0);
    return owned(p) >= 0 ? p : 0;
}

bool block() {
    if (g_block != 0) return true;
    g_block = pvz2native::call_guest_between_frames(so() + kNewVa, kBlock, 0);
    std::uint8_t clean[kBlock] = {};
    std::memcpy(clean + kReason, "\x06map", 4); /* the game's short text: twice its length, and itself */
    if (g_block != 0 && write(g_block, clean, kBlock)) return true;
    g_block = 0;
    return false;
}

void say(const char *what, const char *result, int before, int after) {
    std::printf("pvz2: [player] %s: %s (%d -> %d)\n", what, result, before, after);
    std::fflush(stdout);
    pvz2_event_log_printf("MODS", what, "result=%s before=%d after=%d", result, before, after);
}

void add(const char *what, std::uint32_t p, std::uint32_t field, std::uint32_t function, int wanted) {
    const int before = (int)u32(p + field);
    /* Never past the top: a number that overflows turns negative. */
    const int amount = (int)std::min<std::int64_t>({wanted, (std::int64_t)kMost - before, INT32_MAX});
    if (amount <= 0) return say(what, "ALREADY_AT_THE_TOP", before, before);
    const std::uint32_t args[4] = {p, (std::uint32_t)amount, g_block, 0};
    pvz2native::call_guest_between_frames_n(so() + function, args, 4);
    const int after = (int)u32(p + field);
    say(what, after == before + amount ? "OK" : "THE_GAME_DID_NOT_ADD_IT", before, after);
}

void give(std::uint32_t p, const char *name) {
    const std::uint32_t n = (std::uint32_t)std::strlen(name);
    if (kLetters + n + 1 > kBlock) return;
    const std::uint32_t text[3] = {(kBlock - kLetters) | 1u, n, g_block + kLetters}; /* its long text */
    write(g_block + kName, text, sizeof(text));
    write(g_block + kLetters, name, n + 1);
    const std::uint32_t args[6] = {p, g_block + kName, 2, 1, g_block + kReason, g_block + kEmpty};
    pvz2native::call_guest_between_frames_n(so() + kGivePlantVa, args, 6);
}

} // namespace

extern "C" int pvz2_player_tools_supported(void) {
    static int known = -1;
    if (known >= 0) return known;
    if (pvz2native::runtime::g_image == nullptr || pvz2native::sym().version == nullptr) return 0;
    known = std::strcmp(pvz2native::sym().version, kVersion) == 0;
    for (const Fingerprint &f : kCode) {
        std::uint32_t words[6] = {};
        if (known && (!read(so() + f.va, words, sizeof(words)) || std::memcmp(words, f.words, sizeof(words)) != 0)) {
            std::printf("pvz2: [player] code at 0x%x differs; coins, gems and plants cannot be changed live\n", f.va);
            known = 0;
        }
    }
    return known;
}

extern "C" int pvz2_player_tools_balances(int *coins, int *gems) {
    g_asked = true;
    *coins = g_coins;
    *gems = g_gems;
    return g_known ? 1 : 0;
}
extern "C" void pvz2_player_tools_add(int coins, int gems) {
    g_add_coins += coins;
    g_add_gems += gems;
}
extern "C" void pvz2_player_tools_fill(int what) {
    if (what >= 0 && what < PVZ2_KEEP_COUNT) g_fill[what] = true;
}
extern "C" int pvz2_player_tools_most(void) { return kMost; }
extern "C" void pvz2_player_tools_keep(int what, int on) {
    if (what >= 0 && what < PVZ2_KEEP_COUNT) g_keep[what] = on != 0;
}
extern "C" void pvz2_player_tools_unlock_plants(void) { g_unlock = true; }
extern "C" int pvz2_player_tools_plants_state(int *added) {
    *added = g_added;
    return g_state;
}

extern "C" unsigned pvz2_player_tools_player(void) { return pvz2_player_tools_supported() ? player() : 0; }

extern "C" int pvz2_player_tools_give_plant(const char *name) {
    const auto same = [&](const char *known) { return std::strcmp(known, name) == 0; };
    if (!pvz2_player_tools_supported() || std::none_of(std::begin(kPlantNames), std::end(kPlantNames), same)) return 0;
    const std::uint32_t p = player();
    if (p == 0 || !block()) return 0;
    const int before = owned(p);
    give(p, name);
    const int after = owned(p);
    say("give_plant", after > before ? "OK" : "THE_GAME_DID_NOT_ADD_IT", before, after);
    return after > before ? 1 : 0;
}

extern "C" void pvz2_player_tools_tick(void) {
    if (!pvz2_player_tools_supported()) return;
    for (int i = 0; i < PVZ2_KEEP_COUNT; ++i) {
        if (g_keep[i] == g_patched[i]) continue;
        g_patched[i] = !g_patched[i];
        pvz2native::runtime::write_guest_code(so() + kSpendVa[i], g_patched[i] ? &kTakeNothing : &kTakeAway, 1);
        say(i == PVZ2_KEEP_COINS ? "keep_coins" : "keep_gems", g_patched[i] ? "ON" : "OFF", 0, 0);
    }
    const bool work = g_add_coins != 0 || g_add_gems != 0 || g_fill[PVZ2_KEEP_COINS] || g_fill[PVZ2_KEEP_GEMS] || g_unlock || g_state == PVZ2_PLANTS_RUNNING;
    if (!work && (!g_asked || --g_wait > 0)) return;
    g_asked = false;
    g_wait = kLookAgain;
    const std::uint32_t p = player();
    g_known = p != 0;
    if (p == 0 || (work && !block())) {
        if (!work) return;
        say("player", p == 0 ? "NO_PLAYER_YET" : "NO_MEMORY", 0, 0);
        g_add_coins = g_add_gems = 0;
        g_fill[PVZ2_KEEP_COINS] = g_fill[PVZ2_KEEP_GEMS] = false;
        if (g_unlock.exchange(false) || g_state == PVZ2_PLANTS_RUNNING) g_state = PVZ2_PLANTS_FAILED;
        return;
    }
    if (const int n = g_add_coins.exchange(0)) add("add_coins", p, kCoins, kAddCoinsVa, n);
    if (const int n = g_add_gems.exchange(0)) add("add_gems", p, kGems, kAddGemsVa, n);
    if (g_fill[PVZ2_KEEP_COINS].exchange(false)) add("fill_coins", p, kCoins, kAddCoinsVa, INT32_MAX);
    if (g_fill[PVZ2_KEEP_GEMS].exchange(false)) add("fill_gems", p, kGems, kAddGemsVa, INT32_MAX);
    if (g_unlock.exchange(false) && g_state != PVZ2_PLANTS_RUNNING) {
        g_state = PVZ2_PLANTS_RUNNING;
        g_next = 0;
        g_before = owned(p);
    }
    if (g_state == PVZ2_PLANTS_RUNNING) {
        for (int i = 0; i < kPlantsPerFrame && g_next < kPlantCount; ++i) give(p, kPlantNames[g_next++]);
        g_added = owned(p) - g_before;
        if (g_next == kPlantCount) {
            g_state = PVZ2_PLANTS_DONE;
            say("unlock_plants", "OK", g_before, owned(p));
        }
    }
    g_coins = (int)u32(p + kCoins);
    g_gems = (int)u32(p + kGems);
}
