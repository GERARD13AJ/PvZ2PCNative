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
 *  - The clock object has the speed of the level at +0x30: 1, or 1.5 with the game's fast button. */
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
};
constexpr std::uint32_t kGetCostOriginal[2] = {0xe92d4c70, 0xe28db010};
constexpr std::uint32_t kReturnZero[2] = {0xe3a00000, 0xe12fff1e}; /* mov r0,#0 ; bx lr */
constexpr std::uint32_t kBoardSun = 0xf4, kPacketReadyAt = 0x140;
constexpr std::uint32_t kSunRefill = 9990, kSunLow = 9000;
constexpr const char *kToolName[PVZ2_TOOL_COUNT] = {"one_hit", "infinite_sun", "no_recharge", "free_plants", "infinite_plant_food", "strong_plants", "no_waves"};
constexpr std::uint32_t kBoardFood = 0xcc, kBoardMostFood = 0x256, kPlantHealth = 0x84, kClockSpeed = 0x30;
constexpr float kNever = 1.0e9f;
constexpr std::uint32_t kLawnAppPtrVa = 0x2a34944, kAppBoard = 0x5c4, kBoardZombies = 0x3a0;
/* The board's own state: 3 while plants are chosen, 5 while the level is played. */
constexpr std::uint32_t kBoardState = 0x9c, kStateChoosing = 3;
constexpr std::uint32_t kZombieHitpoints = 0x100, kZombieMowed = 0x321;
constexpr std::uint32_t kInfoAmount = 0x10, kInfoFlags = 0x18, kPastArmour = 1;
constexpr std::uint32_t kWaveIndex = 0x1c, kWaveNext = 0x20, kWaveLast = 0x24, kWaveState = 0x30;
constexpr float kOneHitDamage = 100000.0f;
constexpr int kSkipGiveUpFrames = 60 * 90;

std::atomic<bool> g_tool[PVZ2_TOOL_COUNT] = {};
bool g_cost_patched = false;
int g_board_frames = 0;
std::atomic<float> g_speed{1.0f};
std::atomic<bool> g_kill_all{false};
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

void end_skip(int state, const char *why) {
    g_skip = state;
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
    if (va != kTakeDamageVa && va != kWaveUpdateVa && va != kPacketRechargeVa && va != kPlantDamageVa) return 0;
    if (!pvz2_level_tools_supported()) return 0;
    return va == kTakeDamageVa ? 1 : va == kWaveUpdateVa ? 2 : va == kPacketRechargeVa ? 3 : 4;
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
extern "C" float pvz2_level_tools_speed(void) { return g_speed; }
extern "C" void pvz2_level_tools_set_speed(float speed) {
    g_speed = speed;
    pvz2_event_log_printf("MODS", "speed", "x=%.2f", speed);
}
extern "C" void pvz2_level_tools_kill_all(void) { g_kill_all = true; }
extern "C" void pvz2_level_tools_skip_level(void) { g_skip_request = true; }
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
    }
    if (board != 0) ++g_board_frames;
    g_on_lawn = board != 0 && u32(board + kBoardState) != kStateChoosing;
    const std::uint32_t sun = board != 0 ? u32(board + kBoardSun) : 0;
    if (g_tool[PVZ2_TOOL_FREE_PLANTS] != g_cost_patched) {
        g_cost_patched = !g_cost_patched;
        pvz2native::runtime::write_guest_code(so() + kGetCostVa, g_cost_patched ? kReturnZero : kGetCostOriginal, 2);
        /* Packets look at their price again when the sun changes. */
        if (board != 0 && g_board_frames > 120) pvz2native::call_guest_between_frames(so() + kSetSunVa, board, sun);
    }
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
        int killed = 0;
        for (const std::uint32_t z : zombies(board)) {
            const std::vector<std::uint32_t> now = zombies(board);
            std::uint8_t mowed = 0;
            if (std::find(now.begin(), now.end(), z) == now.end() || !(f32(z + kZombieHitpoints) > 0.0f) || is_boss(z) ||
                !read(z + kZombieMowed, &mowed, 1) || mowed != 0) continue;
            pvz2native::call_guest_between_frames(so() + kMowDownVa, z, 0);
            ++killed;
        }
        pvz2_event_log_printf("MODS", "kill_all", "killed=%d", killed);
    }
    if (g_skip_request.exchange(false) && board != 0 && g_skip != PVZ2_SKIP_RUNNING) {
        g_skip = PVZ2_SKIP_RUNNING;
        g_skip_frames = g_clear_frames = g_killed = 0;
        pvz2_event_log_printf("MODS", "skip_level", "result=STARTED waves=%d", g_waves != 0 ? 1 : 0);
    }
    /* After the win too: some zombies leave others behind a moment later (the
     * bobsled its crew), and the level only ends when none is left. */
    if (g_skip != PVZ2_SKIP_RUNNING && g_skip != PVZ2_SKIP_WON) return;
    const bool won = g_skip == PVZ2_SKIP_WON;
    if (!won && ++g_skip_frames > kSkipGiveUpFrames) {
        end_skip(PVZ2_SKIP_FAILED, g_waves == 0 ? "NO_WAVES_IN_THIS_LEVEL" : g_wave_started ? "NOT_FINISHED" : "NOT_STARTED");
        return;
    }
    if (!g_wave_started) return;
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
