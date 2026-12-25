/* SPDX-License-Identifier: MIT */
/* Everything here was read from libPVZ2.so 13.5.2 (versionCode 1064, ARM32) and
 * is refused for any other build:
 *  - Zombie::TakeDamage(this, DamageInfo *) is the one function all damage to a
 *    zombie goes through. DamageInfo: +0x10 amount, +0x18 flags; flag 1 is the
 *    game's own "goes past the armour" (its Kill() uses it).
 *  - The lawn mower's kill marks the zombie (+0x321) and calls its Kill().
 *  - WaveManager::Update(this) starts the next wave when the clock passes +0x20
 *    and 4 s have gone by since +0x24; +0x30 is 4 when no wave is left.
 *  - Board::SetSun(this, amount) stores the sun (+0xf4) and tells the sun bar
 *    and the seed packets.
 *  - SeedPacket's recharge check compares the clock with m_cooldownEndTime
 *    (+0x140) and makes the packet ready.
 *  - PlantType::GetCost(this, level) is what packets, bar and planting ask.
 *  - Plant::TakeDamage(this, DamageInfo *) leaves at once if the amount is below 0. Plant::Kill()
 *    (the shovel, a bomb that has gone off) comes by it too, with all the health (+0x84) and flag 1.
 *  - 0xe1cd04(board, count) sets the plant food (+0xcc, at most the byte +0x256) and its counter.
 *  - The clock object has the speed of the level at +0x30: 1, or 1.5 with the game's fast button.
 *  - Two kinds of plant have a price of their own over GetCost: the tile turnip (0x148dd4c, dearer
 *    with each one) and the ultomato (0x15f0c98).
 *  - While a level is played its board asks every frame, by 0xe30900, whether all its rules say it is
 *    won (waves, vases, matches...); the answer is at r0 by 0xe30904, and a yes wins it as always.
 *  - The finger powers: 0x1956870 is "free: no" when their button is pressed, and the game's own
 *    "free: yes" asks for no money and no wait. Their time goes down at 0x83da40 (the clock) and at
 *    0x83dc14 (each use). 0xbb5710(their manager) ends the one in use; 0xe19fc0(board) finds it.
 *  - The plant in hand goes to the lawn at 0x1887ba0, 0xac3378(column, row, r2, imitater, type ref*,
 *    level, x), and is at r0 by 0x1887ba4: its type's ref at +0xe0, its row and column at +0x98.
 *    0xcc9df8(planter, cell{column,row}*, type ref*, level) is 1 if a plant can go there, 0 if not.
 *  - A plant food goes to the plants of a cell at 0x105e1d4 (they are at r4). 0xcc9800(planter, cell*)
 *    finds a cell's; 0x1bdf4e0 and 0x1bdee30 say if they can take it, and 0x1bdefe0 gives it. */
#include <pvz2native/mods/level_tools.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <pvz2native/dependencies/dependency.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/diagnostics/screen_watch.h>
#include <pvz2native/game/symbols.h>

#include "../runtime/runtime_internal.h"

namespace {

constexpr const char *kVersion = "13.5.2-row-arm32";
constexpr std::uint32_t kTakeDamageVa = 0x106fb44;
constexpr std::uint32_t kMowDownVa = 0x1078764;
constexpr std::uint32_t kWaveUpdateVa = 0xba06bc;
constexpr std::uint32_t kSetSunVa = 0xe35be4;
constexpr std::uint32_t kPacketRechargeVa = 0x1a78508;
constexpr std::uint32_t kGetCostVa = 0x10a6578;
constexpr std::uint32_t kPlantDamageVa = 0x1aef584, kSetPlantFoodVa = 0xe1cd04, kClockVa = 0x29fd2cc;
constexpr std::uint32_t kTurnipCostVa = 0x148dd4c, kUltomatoCostVa = 0x15f0c98, kWonVa = 0xe30904;
constexpr std::uint32_t kPowerFreeVa = 0x1956870, kPowerClockVa = 0x83da40, kPowerUseVa = 0x83dc14, kPowersVa = 0xe19fc0, kEndPowerVa = 0xbb5710;
constexpr std::uint32_t kPlantingVa = 0x1887ba0, kPlantedVa = 0x1887ba4, kPutPlantVa = 0xac3378, kMayPlantVa = 0xcc9df8, kPlanterVa = 0x29fe59c;
constexpr std::uint32_t kFedVa = 0x105e1d4, kCellPlantsVa = 0xcc9800, kFeedableVa = 0x1bdf4e0, kCanFeedVa = 0x1bdee30, kFeedVa = 0x1bdefe0, kNewVa = 0x2896d80;
struct Fingerprint { std::uint32_t va, words[6]; };
constexpr Fingerprint kCode[] = {
    {kTakeDamageVa, {0xe92d4ff0, 0xe28db01c, 0xe24dd004, 0xed2d8b02, 0xe24ddd0a, 0xe1a04000}},
    {kMowDownVa, {0xe92d4800, 0xe1a0b00d, 0xe24dd060, 0xe59f1090, 0xf2c00050, 0xe08f1001}},
    {kWaveUpdateVa, {0xe92d48f0, 0xe28db010, 0xe1a04000, 0xe5d00034, 0xe3500000, 0x0a000000}},
    {kSetSunVa, {0xe92d48f0, 0xe28db010, 0xe1a05001, 0xe59f1074, 0xe79f1001, 0xe58050f4}},
    {kPacketRechargeVa, {0xe92d4c10, 0xe28db008, 0xe59f2088, 0xe79f2002, 0xe3520000, 0x1a000015}},
    {kGetCostVa, {0xe92d4c70, 0xe28db010, 0xe3e02000, 0xe3a03000, 0xe1a06001, 0xe1a05000}},
    {kPlantDamageVa, {0xe92d4ff0, 0xe28db01c, 0xe24ddf47, 0xe1a08000, 0xe59f0298, 0xe08f0000}},
    {kSetPlantFoodVa, {0xe92d48f0, 0xe28db010, 0xe59f2084, 0xe1c11fc1, 0xe79f2002, 0xe5d05256}},
    {kTurnipCostVa, {0xe92d4ff0, 0xe28db01c, 0xe24dd054, 0xe1a06000, 0xe59f06c4, 0xe1a04001}},
    {kUltomatoCostVa, {0xe92d48f0, 0xe28db010, 0xe1a04001, 0xe1a05000, 0xeb00000c, 0xe1a06000}},
    {kWonVa, {0xe3500000, 0x0afffff8, 0xe59f00b0, 0xe79f0000, 0xe5900000, 0xe59f10a8}},
    {kPowerFreeVa, {0xe3a02000, 0xe3a03000, 0xebc975d4, 0xe3a04001, 0xe1a00004, 0xe8bd88f0}},
    {kPowerClockVa, {0xee310a40, 0xeeb50a40, 0xed840a07, 0xeef1fa10, 0x9a000000, 0xe8bd88f0}},
    {kPowerUseVa, {0xee380a40, 0xeeb50a40, 0xeef1fa10, 0xceb01a40, 0xeeb51a40, 0xed841a07}},
    {kPowersVa, {0xe92d4c10, 0xe28db008, 0xe1a04000, 0xebf6644d, 0xe1a01000, 0xe1a00004}},
    {kEndPowerVa, {0xe92d4df0, 0xe28db018, 0xe24dd010, 0xe1a08000, 0xe59f0278, 0xe2885028}},
    {kPlantingVa, {0xebc8edf4, 0xe1a06000, 0xe28d0010, 0xeb1cadf4, 0xe59f01ec, 0xe79f0000}},
    {kPutPlantVa, {0xe92d4bf0, 0xe28db018, 0xe24dd048, 0xe1a07000, 0xe59f01dc, 0xf2c00050}},
    {kMayPlantVa, {0xe92d4c70, 0xe28db010, 0xe24dd018, 0xe59f0084, 0xe1a05003, 0xe1a06002}},
    {kFedVa, {0xe1a00004, 0xe3a01001, 0xeb2e037f, 0xe59f00ec, 0xe79f0000, 0xe5905000}},
    {kCellPlantsVa, {0xe92d4830, 0xe28db008, 0xe24dd018, 0xe59f00cc, 0xe1a04001, 0xe08f0000}},
    {kFeedableVa, {0xe92d4bf0, 0xe28db018, 0xe24dd010, 0xe59f10f8, 0xe3a04000, 0xe08f1001}},
    {kCanFeedVa, {0xe92d4ff0, 0xe28db01c, 0xe24dd014, 0xe59f1194, 0xe08f1001, 0xe5911000}},
    {kFeedVa, {0xe92d4ff0, 0xe28db01c, 0xe24dd034, 0xe1a09001, 0xe59f13c0, 0xe08f1001}},
};
/* What a switch changes in the game's code, and what was there. */
struct Patch { int tool; std::uint32_t va; int words; std::uint32_t on[2], off[2]; };
/* mov r0,#0 ; bx lr. mov r2,#1. vmov.f32 s0,s2 and s0,s16: the time left as it was. */
constexpr Patch kPatches[] = {
    {PVZ2_TOOL_FREE_PLANTS, kGetCostVa, 2, {0xe3a00000, 0xe12fff1e}, {0xe92d4c70, 0xe28db010}},
    {PVZ2_TOOL_FREE_PLANTS, kTurnipCostVa, 2, {0xe3a00000, 0xe12fff1e}, {0xe92d4ff0, 0xe28db01c}},
    {PVZ2_TOOL_FREE_PLANTS, kUltomatoCostVa, 2, {0xe3a00000, 0xe12fff1e}, {0xe92d48f0, 0xe28db010}},
    {PVZ2_TOOL_FREE_POWERS, kPowerFreeVa, 1, {0xe3a02001}, {0xe3a02000}},
    {PVZ2_TOOL_ENDLESS_POWERS, kPowerClockVa, 1, {0xeeb00a41}, {0xee310a40}},
    {PVZ2_TOOL_ENDLESS_POWERS, kPowerUseVa, 1, {0xeeb00a48}, {0xee380a40}},
};
constexpr std::uint32_t kBoardSun = 0xf4, kPacketReadyAt = 0x140;
constexpr std::uint32_t kSunRefill = 9990, kSunLow = 9000;
constexpr const char *kToolName[PVZ2_TOOL_COUNT] = {"one_hit", "infinite_sun", "no_recharge", "free_plants", "infinite_plant_food", "strong_plants", "no_waves",
                                                         "free_powers", "endless_powers"};
constexpr const char *kAreaName[] = {"one", "row", "column", "all"};
constexpr std::uint32_t kBoardFood = 0xcc, kBoardMostFood = 0x256, kPlantHealth = 0x84, kClockSpeed = 0x30;
constexpr float kNever = 1.0e9f;
constexpr std::uint32_t kLawnAppPtrVa = 0x2a34944, kAppBoard = 0x5c4, kBoardZombies = 0x3a0;
/* The board's own state: 3 while plants are chosen, 5 while the level is played. */
constexpr std::uint32_t kBoardState = 0x9c, kStateChoosing = 3, kStateLastPlaying = 6;
constexpr std::uint32_t kPlantType = 0xe0, kPlantCell = 0x98;
constexpr std::uint32_t kKillPlantVa = 0x1aefd14, kDeadPart = 0x60;
constexpr int kRows = 5, kColumns = 9;
constexpr std::uint32_t kZombieHitpoints = 0x100, kZombieMowed = 0x321;
constexpr std::uint32_t kInfoAmount = 0x10, kInfoFlags = 0x18, kPastArmour = 1;
constexpr std::uint32_t kWaveIndex = 0x1c, kWaveNext = 0x20, kWaveLast = 0x24, kWaveState = 0x30;
constexpr float kOneHitDamage = 100000.0f;
/* In updates of the board, which stand still in a pause. A level without waves is won at once; one
 * with them has this long to end by itself, and the game this long to take the win. */
constexpr int kSkipSettle = 30, kSkipWaves = 60 * 25, kSkipTaking = 60 * 10;

std::atomic<bool> g_tool[PVZ2_TOOL_COUNT] = {};
bool g_patched[PVZ2_TOOL_COUNT] = {};
std::atomic<bool> g_end_power{false};
struct Planted { std::uint32_t flag, level, extra, plant; bool copy; };
Planted g_planted = {};            /* the last plant the player put, until the rest is done */
std::uint32_t g_fed = 0, g_cell = 0;
std::atomic<int> g_area[PVZ2_AREA_COUNT] = {};
std::vector<int> g_hungry;         /* cells, counted along the rows, whose plants get plant food next */
std::atomic<bool> g_force_win{false};
std::atomic<int> g_updates{0};      /* of the board while it is played, since the skip was asked */
int g_forced_at = 0;
int g_board_frames = 0;
std::atomic<float> g_speed{1.0f};
std::atomic<bool> g_kill_all{false};
std::atomic<bool> g_remove_all_plants{false};
std::atomic<bool> g_clear_map{false};
std::uint32_t g_kill_buf = 0;
std::uint32_t g_ref = 0;           /* scratch reference used by object_of */
float g_speed_set = 0.0f;           /* what we left in the clock, 0 if nothing */
bool g_waves_held = false;
std::atomic<bool> g_skip_request{false};
std::atomic<bool> g_on_lawn{false};
std::atomic<int> g_skip{PVZ2_SKIP_IDLE};
std::atomic<std::uint32_t> g_board{0};
int g_skip_frames = 0, g_clear_frames = 0, g_killed = 0;
std::uint32_t g_waves = 0;         /* the WaveManager seen by the hook for this board */
std::uint32_t g_wave_state = 0, g_wave_index = 0;
bool g_wave_started = false;

bool read(std::uint32_t a, void *out, std::uint32_t n) {
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    if (img == nullptr || a < 0x1000u || (std::uint64_t)a + n > img->mem_size) return false;
    std::memcpy(out, static_cast<const std::uint8_t *>(img->mem) + a, n);
    return true;
}
bool write(std::uint32_t a, const void *in, std::uint32_t n) {
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    if (img == nullptr || a < 0x1000u || (std::uint64_t)a + n > img->mem_size) return false;
    std::memcpy(static_cast<std::uint8_t *>(img->mem) + a, in, n);
    return true;
}
std::uint32_t u32(std::uint32_t a) { std::uint32_t v = 0; return read(a, &v, 4) ? v : 0; }
float f32(std::uint32_t a) { float v = 0; return read(a, &v, 4) ? v : 0; }
std::uint32_t so() { return static_cast<std::uint32_t>(pvz2native::runtime::g_image->so_base); }

/* The world bosses fight in phases; ending one from outside is not something the
 * game does, so they are left alone. */
bool is_boss(std::uint32_t zombie) { return pvz2_guest_class_name(zombie).find("Zomboss") != std::string::npos; }

std::vector<std::uint32_t> zombies(std::uint32_t board) {
    const std::uint32_t a = u32(board + kBoardZombies), b = u32(board + kBoardZombies + 4);
    std::vector<std::uint32_t> out;
    if (a == 0 || b < a || ((b - a) & 3u) != 0 || b - a > 4096u) return out;
    out.resize((b - a) / 4);
    if (!out.empty() && !read(a, out.data(), b - a)) out.clear();
    return out;
}

std::uint32_t cell(int column, int row);

/* The game object behind a reference of its (see first_food.cpp). Returns 0 if none. */
std::uint32_t object_of(std::uint32_t ref) {
    if (g_ref == 0) g_ref = pvz2native::call_guest_between_frames(so() + kNewVa, 16, 0);
    if (g_ref == 0 || (pvz2native::call_guest_between_frames(so() + 0x74f5c0, ref, 0) & 0xffu) == 0) return 0;
    const std::uint32_t all = pvz2native::call_guest_between_frames(so() + 0x1fc3e1c, 0, 0);
    const std::uint32_t make[3] = {g_ref, all, ref};
    pvz2native::call_guest_between_frames_n(so() + 0x1fca728, make, 3);
    const std::uint32_t store = (pvz2native::call_guest_between_frames(so() + 0x1fb34b4, g_ref, 0) & 0xffu) == 0
                                    ? pvz2native::call_guest_between_frames(so() + 0x1fc9a7c, all, pvz2native::call_guest_between_frames(so() + 0x1fb33b8, g_ref, 0))
                                    : 0;
    std::uint32_t found = 0;
    if (store != 0) found = pvz2native::call_guest_between_frames(so() + 0x1fc6bf4, store, g_ref);
    pvz2native::call_guest_between_frames(so() + 0x1fb3384, g_ref, 0);
    return found;
}

/* Every plant standing in a cell, resolved from its reference list. */
std::vector<std::uint32_t> plants_in_cell(int column, int row) {
    std::vector<std::uint32_t> out;
    const std::uint32_t planter = u32(so() + kPlanterVa);
    const std::uint32_t at = cell(column, row);
    if (planter == 0 || at == 0) return out;
    const std::uint32_t container = pvz2native::call_guest_between_frames(so() + kCellPlantsVa, planter, at);
    if (container == 0) return out;
    const std::uint32_t from = u32(container + 0x70), to = u32(container + 0x74);
    if (from == 0 || to < from || to - from > 64u) return out;
    for (std::uint32_t ref = from; ref < to; ref += 8) {
        const std::uint32_t plant = object_of(ref);
        if (plant != 0) out.push_back(plant);
    }
    return out;
}

/* A cell in the game's memory, for the calls that take one. */
std::uint32_t cell(int column, int row) {
    if (g_cell == 0) g_cell = pvz2native::call_guest_between_frames(so() + kNewVa, 16, 0);
    const std::int32_t at[2] = {column, row};
    return g_cell != 0 && write(g_cell, at, sizeof(at)) ? g_cell : 0;
}

/* Whether the cell gets the same as the one the player used, which is not in it. */
bool in_area(int area, int c, int r, int column, int row) {
    if (c == column && r == row) return false;
    return area == PVZ2_AREA_ALL || (area == PVZ2_AREA_ROW && r == row) || (area == PVZ2_AREA_COLUMN && c == column);
}

/* The same plant in the rest of the area, wherever the game lets one be. An imitater is left alone. */
void plant_area() {
    const Planted p = g_planted;
    const int area = g_area[PVZ2_AREA_PLANT];
    g_planted = Planted{};
    const std::uint32_t planter = u32(so() + kPlanterVa);
    const int row = (int)u32(p.plant + kPlantCell), column = (int)u32(p.plant + kPlantCell + 4);
    if (planter == 0 || row < 0 || row >= kRows || column < 0 || column >= kColumns) return;
    int put = 0;
    for (int i = 0; i < kRows * kColumns && !p.copy; ++i) {
        const int c = i % kColumns, r = i / kColumns;
        const std::uint32_t at = in_area(area, c, r, column, row) ? cell(c, r) : 0;
        if (at == 0) continue;
        const std::uint32_t ask[4] = {planter, at, p.plant + kPlantType, p.level};
        /* 1 if the plant may go there, 0 if not: a grave, another plant, water... */
        if ((pvz2native::call_guest_between_frames_n(so() + kMayPlantVa, ask, 4) & 0xffu) == 0) continue;
        const std::uint32_t args[7] = {(std::uint32_t)c, (std::uint32_t)r, p.flag, 0, p.plant + kPlantType, p.level, p.extra};
        put += pvz2native::call_guest_between_frames_n(so() + kPutPlantVa, args, 7) != 0;
    }
    pvz2_event_log_printf("MODS", "plant_area", "area=%s row=%d column=%d imitater=%d more=%d", kAreaName[area], row, column, p.copy ? 1 : 0, put);
}

/* The plant food the player has just given: its cell, and the others that wait for theirs. */
void feed_area() {
    const std::uint32_t planter = u32(so() + kPlanterVa);
    const auto plants = [&](int c, int r) {
        const std::uint32_t at = cell(c, r);
        return at != 0 ? pvz2native::call_guest_between_frames(so() + kCellPlantsVa, planter, at) : 0u;
    };
    if (planter == 0) return;
    if (g_fed != 0) {
        const int area = g_area[PVZ2_AREA_FOOD];
        int from = -1;
        for (int i = 0; from < 0 && i < kRows * kColumns; ++i)
            if (plants(i % kColumns, i / kColumns) == g_fed) from = i;
        g_fed = 0;
        for (int i = 0; from >= 0 && i < kRows * kColumns; ++i)
            if (in_area(area, i % kColumns, i / kColumns, from % kColumns, from / kColumns)) g_hungry.push_back(i);
        pvz2_event_log_printf("MODS", "feed_area", "area=%s row=%d column=%d", kAreaName[area], from / kColumns, from % kColumns);
    }
    /* A few at a time: a whole lawn at once is a lot for an old PC. */
    for (int fed = 0; fed < 3 && !g_hungry.empty();) {
        const int i = g_hungry.front();
        g_hungry.erase(g_hungry.begin());
        const std::uint32_t p = plants(i % kColumns, i / kColumns);
        if (p == 0 || (pvz2native::call_guest_between_frames(so() + kFeedableVa, p, 0) & 0xffu) == 0 ||
            (pvz2native::call_guest_between_frames(so() + kCanFeedVa, p, 0) & 0xffu) == 0) continue;
        pvz2native::call_guest_between_frames(so() + kFeedVa, p, 1);
        ++fed;
    }
}

void end_skip(int state, const char *why) {
    g_skip = state;
    g_force_win = false;
    std::printf("pvz2: [leveltools] skip level: %s (waves %u, zombies removed %d, %d frames)\n", why,
                g_wave_index, g_killed, g_skip_frames);
    std::fflush(stdout);
    pvz2_event_log_printf("MODS", "skip_level", "result=%s wave=%u wave_state=%u killed=%d frames=%d", why,
                          g_wave_index, g_wave_state, g_killed, g_skip_frames);
}

} // namespace

extern "C" int pvz2_level_tools_supported(void) {
    static int known = -1;
    if (known >= 0) return known;
    if (pvz2native::runtime::g_image == nullptr || pvz2native::sym().version == nullptr) return 0;
    known = std::strcmp(pvz2native::sym().version, kVersion) == 0;
    for (const Fingerprint &f : kCode) {
        std::uint32_t words[6] = {};
        if (known && (!read(so() + f.va, words, sizeof(words)) || std::memcmp(words, f.words, sizeof(words)) != 0)) {
            std::printf("pvz2: [leveltools] code at 0x%x differs; level tools inactive\n", f.va);
            known = 0;
        }
    }
    return known;
}

extern "C" int pvz2_level_tools_hook_at(unsigned va) {
    constexpr std::uint32_t kHooks[] = {kTakeDamageVa, kWaveUpdateVa, kPacketRechargeVa, kPlantDamageVa, kWonVa, kPlantingVa, kPlantedVa, kFedVa};
    for (int i = 0; i < (int)(sizeof(kHooks) / sizeof(kHooks[0])); ++i)
        if (va == kHooks[i]) return pvz2_level_tools_supported() ? i + 1 : 0;
    return 0;
}

extern "C" void pvz2_level_tools_on_hook(int hook, unsigned r0, unsigned r1) {
    if (hook == 1) {
        const float amount = f32(r1 + kInfoAmount);
        if (!g_tool[PVZ2_TOOL_ONE_HIT] || !(amount > 0.0f) || is_boss(r0)) return;
        const std::uint32_t flags = u32(r1 + kInfoFlags) | kPastArmour;
        write(r1 + kInfoAmount, &kOneHitDamage, 4);
        write(r1 + kInfoFlags, &flags, 4);
        return;
    }
    if (hook == 3) {
        const float ready = 0.0f;
        if (g_tool[PVZ2_TOOL_NO_RECHARGE] && f32(r0 + kPacketReadyAt) < 1.0e30f) write(r0 + kPacketReadyAt, &ready, 4);
        return;
    }
    if (hook == 4) {
        const float amount = f32(r1 + kInfoAmount), nothing = -1.0f;
        const bool kill = (u32(r1 + kInfoFlags) & kPastArmour) != 0 && amount == f32(r0 + kPlantHealth);
        if (g_tool[PVZ2_TOOL_STRONG_PLANTS] && amount > 0.0f && !kill) write(r1 + kInfoAmount, &nothing, 4);
        return;
    }
    if (hook == PVZ2_LEVEL_HOOK_WON) {              /* r1 is the stack: the answer goes under it */
        const std::uint32_t state = u32(g_board + kBoardState);
        std::uint32_t won = r0;
        if (state > kStateChoosing && state <= kStateLastPlaying) {
            ++g_updates;
            if (g_force_win) won = 1;
        }
        write(r1 - 4, &won, 4);
        return;
    }
    if (hook == PVZ2_LEVEL_HOOK_PLANTING) {
        g_planted = Planted{r0, u32(r1 + 4), u32(r1 + 8), 0, u32(r1 + 12) != 0};
        return;
    }
    if (hook == PVZ2_LEVEL_HOOK_PLANTED) {
        g_planted.plant = g_area[PVZ2_AREA_PLANT] != PVZ2_AREA_ONE ? r0 : 0;
        return;
    }
    if (hook == PVZ2_LEVEL_HOOK_FED) {
        g_fed = g_area[PVZ2_AREA_FOOD] != PVZ2_AREA_ONE ? r0 : 0;
        return;
    }
    g_waves = r0;
    g_wave_state = u32(r0 + kWaveState);
    g_wave_index = u32(r0 + kWaveIndex);
    /* FLT_MAX until the level really starts, so the seed chooser is left alone. */
    g_wave_started = f32(r0 + kWaveNext) < 1.0e30f;
    if (!g_wave_started || g_wave_state == 0 || g_wave_state > 2) return;
    const float past = -1000.0f;
    if (g_skip != PVZ2_SKIP_RUNNING) {
        /* No wave comes until 4 s after the last one, so that one is put far ahead. */
        if (g_tool[PVZ2_TOOL_NO_WAVES] != g_waves_held) {
            g_waves_held = !g_waves_held;
            write(r0 + kWaveLast, g_waves_held ? &kNever : &past, 4);
        } else if (g_waves_held) {
            write(r0 + kWaveLast, &kNever, 4);
        }
        return;
    }
    g_waves_held = false;
    write(r0 + kWaveNext, &past, 4);
    write(r0 + kWaveLast, &past, 4);
}

extern "C" int pvz2_level_tools_in_level(void) { return g_board != 0 ? 1 : 0; }
extern "C" int pvz2_level_tools_on_lawn(void) { return g_on_lawn ? 1 : 0; }
extern "C" int pvz2_level_tools_get(int tool) { return tool >= 0 && tool < PVZ2_TOOL_COUNT && g_tool[tool] ? 1 : 0; }
extern "C" void pvz2_level_tools_set(int tool, int on) {
    if (tool < 0 || tool >= PVZ2_TOOL_COUNT) return;
    g_tool[tool] = on != 0 && pvz2_level_tools_supported() != 0;
    std::printf("pvz2: [leveltools] %s: %s\n", kToolName[tool], g_tool[tool] ? "ON" : "OFF");
    std::fflush(stdout);
    pvz2_event_log_printf("MODS", kToolName[tool], "on=%d", g_tool[tool] ? 1 : 0);
}
extern "C" int pvz2_level_tools_area(int what) { return what >= 0 && what < PVZ2_AREA_COUNT ? g_area[what].load() : PVZ2_AREA_ONE; }
extern "C" void pvz2_level_tools_set_area(int what, int area) {
    if (what < 0 || what >= PVZ2_AREA_COUNT || area < PVZ2_AREA_ONE || area > PVZ2_AREA_ALL || pvz2_level_tools_supported() == 0) return;
    g_area[what] = area;
    pvz2_event_log_printf("MODS", what == PVZ2_AREA_PLANT ? "plant_area" : "feed_area", "set=%s", kAreaName[area]);
}
extern "C" float pvz2_level_tools_speed(void) { return g_speed; }
extern "C" void pvz2_level_tools_set_speed(float speed) {
    g_speed = speed;
    pvz2_event_log_printf("MODS", "speed", "x=%.2f", speed);
}
extern "C" void pvz2_level_tools_kill_all(void) { g_kill_all = true; }
extern "C" void pvz2_level_tools_remove_all_plants(void) { g_remove_all_plants = true; }
extern "C" void pvz2_level_tools_clear_map(void) { g_clear_map = true; }
extern "C" void pvz2_level_tools_skip_level(void) { g_skip_request = true; }
extern "C" void pvz2_level_tools_end_power(void) { g_end_power = true; }
extern "C" int pvz2_level_tools_skip_state(void) { return g_skip; }

extern "C" void pvz2_level_tools_tick(void) {
    if (!pvz2_level_tools_supported()) return;
    const std::uint32_t app = u32(so() + kLawnAppPtrVa);
    const std::uint32_t board = app != 0 ? u32(app + kAppBoard) : 0;
    if (board != g_board) {
        if (g_skip == PVZ2_SKIP_RUNNING) end_skip(PVZ2_SKIP_FAILED, "LEVEL_CLOSED");
        else g_skip = PVZ2_SKIP_IDLE;
        g_board = board;
        g_board_frames = 0;
        g_waves = 0;
        g_wave_started = g_waves_held = false;
        g_wave_state = g_wave_index = 0;
        g_planted = Planted{};
        g_fed = 0;
        g_hungry.clear();
    }
    if (board != 0) ++g_board_frames;
    g_on_lawn = board != 0 && u32(board + kBoardState) != kStateChoosing;
    const std::uint32_t sun = board != 0 ? u32(board + kBoardSun) : 0;
    for (int tool = 0; tool < PVZ2_TOOL_COUNT; ++tool) {
        if (g_tool[tool] == g_patched[tool]) continue;
        g_patched[tool] = !g_patched[tool];
        for (const Patch &p : kPatches)
            if (p.tool == tool) pvz2native::runtime::write_guest_code(so() + p.va, g_patched[tool] ? p.on : p.off, p.words);
        /* Packets look at their price again when the sun changes. */
        if (tool == PVZ2_TOOL_FREE_PLANTS && board != 0 && g_board_frames > 120) pvz2native::call_guest_between_frames(so() + kSetSunVa, board, sun);
        if (tool == PVZ2_TOOL_ENDLESS_POWERS && !g_patched[tool]) g_end_power = true;
    }
    if (g_end_power.exchange(false) && g_on_lawn && g_board_frames > 120) {
        const std::uint32_t powers = pvz2native::call_guest_between_frames(so() + kPowersVa, board, 0);
        if (powers != 0) pvz2native::call_guest_between_frames(so() + kEndPowerVa, powers, 0);
        pvz2_event_log_printf("MODS", "end_power", "result=%s", powers != 0 ? "OK" : "NO_POWERS_IN_THIS_LEVEL");
    }
    if (g_planted.plant != 0 && g_on_lawn) plant_area();
    if ((g_fed != 0 || !g_hungry.empty()) && g_on_lawn) feed_area();
    if (g_tool[PVZ2_TOOL_SUN] && g_board_frames > 120 && sun < kSunLow) {
        pvz2native::call_guest_between_frames(so() + kSetSunVa, board, kSunRefill);
    }
    if (g_tool[PVZ2_TOOL_PLANT_FOOD] && g_on_lawn && g_board_frames > 120) {
        std::uint8_t food = 0, most = 0;
        if (read(board + kBoardFood, &food, 1) && read(board + kBoardMostFood, &most, 1) && food < most)
            pvz2native::call_guest_between_frames(so() + kSetPlantFoodVa, board, most);
    }
    if (const std::uint32_t clock = u32(so() + kClockVa)) {
        const float now = f32(clock + kClockSpeed), want = g_speed, own = 1.0f;
        if (want != 1.0f && g_on_lawn) {
            /* Only over the game's two speeds or ours: anything else is the game's business. */
            if ((now == 1.0f || now == 1.5f || now == g_speed_set) && now != want) write(clock + kClockSpeed, &want, 4);
            g_speed_set = want;
        } else if (g_speed_set != 0.0f) {
            if (now == g_speed_set) write(clock + kClockSpeed, &own, 4);
            g_speed_set = 0.0f;
        }
    }
    if (g_kill_all.exchange(false) && g_on_lawn) {
        int killed = 0, found = 0, bosses = 0, mowed_n = 0, dead = 0;
        for (const std::uint32_t z : zombies(board)) {
            ++found;
            const std::vector<std::uint32_t> now = zombies(board);
            std::uint8_t mowed = 0;
            if (std::find(now.begin(), now.end(), z) == now.end()) continue;
            if (!(f32(z + kZombieHitpoints) > 0.0f)) { ++dead; continue; }
            if (is_boss(z)) { ++bosses; continue; }
            if (!read(z + kZombieMowed, &mowed, 1) || mowed != 0) { ++mowed_n; continue; }
            pvz2native::call_guest_between_frames(so() + kMowDownVa, z, 0);
            ++killed;
        }
        pvz2_event_log_printf("MODS", "kill_all", "found=%d killed=%d bosses=%d mowed=%d dead=%d", found, killed, bosses, mowed_n, dead);
    }
    if (g_remove_all_plants.exchange(false) && g_on_lawn) {
        if (g_kill_buf == 0) g_kill_buf = pvz2native::call_guest_between_frames(so() + kNewVa, kDeadPart, 0);
        int removed = 0;
        if (g_kill_buf != 0) {
            std::uint32_t zero[kDeadPart / 4] = {};
            for (int i = 0; i < kRows * kColumns; ++i) {
                const int c = i % kColumns, r = i / kColumns;
                for (std::uint32_t plant : plants_in_cell(c, r)) {
                    write(g_kill_buf, zero, kDeadPart);
                    const std::uint32_t args[2] = {plant, g_kill_buf};
                    pvz2native::call_guest_between_frames_n(so() + kKillPlantVa, args, 2);
                    ++removed;
                }
            }
        }
        pvz2_event_log_printf("MODS", "remove_all_plants", "removed=%d", removed);
    }
    if (g_clear_map.exchange(false) && g_on_lawn) {
        if (g_kill_buf == 0) g_kill_buf = pvz2native::call_guest_between_frames(so() + kNewVa, kDeadPart, 0);
        // zombies first
        {
            int killed = 0;
            for (const std::uint32_t z : zombies(board)) {
                const std::vector<std::uint32_t> now = zombies(board);
                std::uint8_t mowed = 0;
                if (std::find(now.begin(), now.end(), z) == now.end() || !(f32(z + kZombieHitpoints) > 0.0f) || is_boss(z) ||
                    !read(z + kZombieMowed, &mowed, 1) || mowed != 0) continue;
                pvz2native::call_guest_between_frames(so() + kMowDownVa, z, 0);
                ++killed;
            }
        }
        // then plants
        int removed = 0;
        if (g_kill_buf != 0) {
            std::uint32_t zero[kDeadPart / 4] = {};
            for (int i = 0; i < kRows * kColumns; ++i) {
                const int c = i % kColumns, r = i / kColumns;
                for (std::uint32_t plant : plants_in_cell(c, r)) {
                    write(g_kill_buf, zero, kDeadPart);
                    const std::uint32_t args[2] = {plant, g_kill_buf};
                    pvz2native::call_guest_between_frames_n(so() + kKillPlantVa, args, 2);
                    ++removed;
                }
            }
        }
        pvz2_event_log_printf("MODS", "clear_map", "plants=%d", removed);
    }
    if (g_skip_request.exchange(false) && board != 0 && g_skip != PVZ2_SKIP_RUNNING) {
        g_skip = PVZ2_SKIP_RUNNING;
        g_skip_frames = g_clear_frames = g_killed = 0;
        g_updates = g_forced_at = 0;
        pvz2_event_log_printf("MODS", "skip_level", "result=STARTED waves=%d", g_waves != 0 ? 1 : 0);
    }
    /* After the win too: some zombies leave others behind a moment later (the
     * bobsled its crew), and the level only ends when none is left. */
    if (g_skip != PVZ2_SKIP_RUNNING && g_skip != PVZ2_SKIP_WON) return;
    const bool won = g_skip == PVZ2_SKIP_WON;
    const int updates = g_updates;
    if (!won) {
        ++g_skip_frames;
        if (g_forced_at != 0 && u32(board + kBoardState) > kStateLastPlaying) return end_skip(PVZ2_SKIP_WON, "THE_GAME_TOOK_THE_WIN");
        if (g_forced_at != 0 && updates > g_forced_at + kSkipTaking) return end_skip(PVZ2_SKIP_FAILED, "THE_GAME_DID_NOT_TAKE_THE_WIN");
        if (updates < kSkipSettle) return;          /* choosing plants, the way in, a pause */
        if (g_forced_at == 0 && (!g_wave_started || updates > kSkipWaves)) {
            g_forced_at = updates;
            g_force_win = true;
            pvz2_event_log_printf("MODS", "skip_level", "result=WIN_ASKED waves=%d wave=%u updates=%d", g_wave_started ? 1 : 0, g_wave_index, updates);
        }
    } else if (!g_wave_started) {
        return;
    }
    int left = 0;
    for (const std::uint32_t z : zombies(board)) {
        /* One kill can remove others: only call on what is still listed. */
        const std::vector<std::uint32_t> now = zombies(board);
        if (std::find(now.begin(), now.end(), z) == now.end() || !(f32(z + kZombieHitpoints) > 0.0f)) continue;
        ++left;
        std::uint8_t mowed = 0;
        if (is_boss(z) || !read(z + kZombieMowed, &mowed, 1) || mowed != 0) continue;
        pvz2native::call_guest_between_frames(so() + kMowDownVa, z, 0);
        ++g_killed;
        if (won) pvz2_event_log_printf("MODS", "skip_level", "result=LATE_ZOMBIE killed=%d", g_killed);
    }
    if (won) return;
    g_clear_frames = g_wave_state == 4 && left == 0 ? g_clear_frames + 1 : 0;
    if (g_clear_frames == 30) end_skip(PVZ2_SKIP_WON, "ALL_WAVES_CLEARED");
}
