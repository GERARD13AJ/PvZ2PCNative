/* SPDX-License-Identifier: MIT */
/* See first_boss.h. In the mod folder: textures/boss.txt, a level by line, and
 * textures/boss.bin, written by tools/last_world_boss_anim.py from the player's own copy
 * of the first game (the format is there).
 *
 * What it does, as in the first game: puts zombies on a lane with its hand, stamps on two
 * lanes of the right side, drops a camper van on three columns of two lanes, sends three
 * bungee zombies for plants and lowers its head to spit a ball of fire or ice that rolls
 * along a lane. An ice-shroom puts the fire out, a jalapeno in its lane melts the ice.
 * It can only be hurt with its head down.
 *
 * Read from libPVZ2.so 13.5.2 (versionCode 1064, ARM32), refused for any other:
 * - [so+0x29fd2cc] TimeMgr: +0x24 seconds of the game (stops with the pause, runs with
 *   the fast button).
 * - Board +0x3a0/+0x3a4 its zombies. The robot of PvZ 2 is class ZombieZombossMech_Future
 *   (vtable 0x28ecef8), its health at +0x100 and all of it at +0x104.
 * - 0xe2a3bc(board, type, row, -5, 6, -1) adds a zombie at the right end of a row, as the
 *   weasel's log does at 0x870814; its place is changed by the vtable's +0x34. The types
 *   by name are a std::map at [so+0x29fdc44]+4 (0x78b714 looks one up).
 * - 0x1aefd14(plant, damage) kills a plant. What kind it is, by the class at plant+0x64.
 * - 0xe34920 draws the board from two sorted lists: see extra_world.cpp. */
#include <pvz2native/mods/first_boss.h>
#include <pvz2native/mods/first_rules.h>
#include <pvz2native/mods/first_music.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <glad/gl.h>

#include <pvz2native/config.h>
#include <pvz2native/dependencies/dependency.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/game/symbols.h>

#include "../runtime/runtime_internal.h"

namespace {

constexpr const char *kVersion = "13.5.2-row-arm32";
struct Word { std::uint32_t va, value; };
constexpr Word kCode[] = {{0xe2a3bc, 0xe92d48f0}, {0x1aefd14, 0xe92d4c70}, {0xe34974, 0xe5942014}, {0x78b714, 0xe92d4bf0}, {0x217d42c, 0xe92d4df0}};
constexpr std::uint32_t kAppVa = 0x2a34944, kAppBoard = 0x5c4, kAppSize = 0x48, kBoardState = 0x9c, kBoardZoom = 0x354, kBoardZombies = 0x3a0;
constexpr std::uint32_t kTimeVa = 0x29fd2cc, kTimeNow = 0x24, kTypesVa = 0x29fdc44, kAddZombieVa = 0xe2a3bc, kKillPlantVa = 0x1aefd14, kNewVa = 0x2896d80;
constexpr std::uint32_t kRobotTable = 0x28ecef8, kPlantTable = 0x2979b18, kPlantKind = 0x64, kPlantRow = 0x98, kThingX = 0x14, kHealth = 0x100;
constexpr std::uint32_t kEntryOwner = 0xc, kEntryDraw = 0x14, kEntryLayer = 0x18, kFlushVa = 0x217d42c, kDeviceBatch = 0x25e4, kDeviceCount = 0x25f8;
constexpr std::int32_t kPlaying = 5, kLost = 10;
constexpr int kDeadPart = 0x60;                    /* what a call that kills a plant is given */

/* push {r0,r1,r4,lr}; the device of the graphics empties its batch; pop; go to the word at the end */
constexpr std::uint32_t kStub[] = {0xe92d4013, 0xe5910058, 0xe5900004, 0xe5902000, 0xe5922174,
                                   0xe12fff32, 0xe8bd4013, 0xe59ff000, 0xe1a00000, 0, 0xe12fff1e /* bx lr */};
constexpr std::uint32_t kStubNext = 9 * 4, kStubNothing = 10 * 4;

/* --- the first game's animations ------------------------------------------------- */
struct Frame { float x, y, kx, ky, sx, sy, a; std::int32_t look; };
struct Picture { float x, y, w, h; };
enum Group { kBody, kBackLeg, kFrontLeg, kBackArm };
struct Track { std::string name; Group group = kBody; bool glow = false; std::vector<Frame> frames; };
struct Reanim { float fps = 12; int frames = 0; std::vector<Track> tracks; std::map<std::string, std::pair<int, int>> clips; };
struct Place { float a, b, c, d, x, y; };          /* x' = a x + b y + x, y' = c x + d y + y */

std::vector<Picture> g_pictures;
std::map<std::string, int> g_picture_names;
std::map<std::string, Reanim> g_reanims;
std::vector<std::uint8_t> g_sheet;                 /* until it is a texture */
int g_sheet_w = 0, g_sheet_h = 0;
GLuint g_texture = 0;
std::set<std::string> g_levels;
bool g_listed = false, g_ready = false, g_here = false;

/* --- the fight ------------------------------------------------------------------- */
enum Phase { kEnter, kIdle, kSpawn, kStomp, kVan, kBungeeIn, kBungeeHold, kBungeeOut, kHeadIn, kHeadWait, kHeadSpit, kHeadAfter, kHeadOut, kDeath, kSurrender };
constexpr const char *kPhaseNames[] = {"enter", "idle", "spawn", "stomp", "van", "bungee_in", "bungee_hold", "bungee_out", "head_in", "head_wait", "head_spit", "head_after", "head_out", "death", "surrender"};
struct Plant { std::uint32_t at, kind; int row, column; };
struct Bungee { int row, column; float since; bool took, shouted; };
struct Pop { float x, y, since, size; int look; };
struct Ball { bool on = false, ice = false, rolling = false; int row = 0; float since = 0; };
struct Fight {
    std::uint32_t board = 0, robot = 0;
    bool started = false, hit = false;
    Phase phase = kEnter;
    float since = 0, now = 0, last_health = 0, hurt = -10, laugh = -10, frozen = 0, shake = -10, health = 1;
    int row = 0, column = 0;
    float next_spawn = 0, next_stomp = 0, next_bungee = 0, next_head = 0, next_pop = 0;
    bool ice = false, van = false;
    Ball ball;
    std::vector<Bungee> bungees;
    std::vector<Pop> pops;
} g;
std::mt19937 g_dice{std::random_device{}()};

std::vector<Plant> g_seen, g_plants, g_before;     /* being drawn, in the last picture, in the one before */
std::uint32_t g_stub = 0, g_kill = 0;              /* our words in the game's memory */
bool g_no_memory = false;

struct Part { std::uint32_t layer; int what; };    /* what: a Group, 10 the ball, 20+ a bungee, 30 the pops */
constexpr int kBallPart = 10, kPopPart = 30, kBungeePart = 20;
std::vector<Part> g_parts;
std::size_t g_part = 0, g_from = 0, g_to = 0;      /* next to draw; those due now */
std::uint32_t g_entry = 0, g_function = 0;         /* the entry whose function we changed */
int g_when = 0;                                    /* draw around the next call: 1 before, 2 after */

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
template <class T> T get(std::uint32_t a, T other = T{}) { T v{}; return read(a, &v, sizeof(T)) ? v : other; }

bool supported() {
    static int known = -1;
    if (known >= 0) return known != 0;
    if (image() == nullptr || pvz2native::sym().version == nullptr) return false;
    known = std::strcmp(pvz2native::sym().version, kVersion) == 0;
    for (const Word &w : kCode)
        if (known && get<std::uint32_t>(so() + w.va) != w.value) {
            std::printf("pvz2: [boss] code at 0x%x differs (%08x); PvZ 2's robot stays\n", w.va, get<std::uint32_t>(so() + w.va));
            known = 0;
        }
    return known != 0;
}

std::string folder() { return std::string(pvz2_config()->hotpackage_overlay_dir) + "/textures/"; }
int dice(int from, int to) { return std::uniform_int_distribution<int>(from, to)(g_dice); }
float between(float from, float to) { return std::uniform_real_distribution<float>(from, to)(g_dice); }

Group group_of(const std::string &t) {
    if (t.rfind("Boss_innerleg", 0) == 0) return kBackLeg;
    if (t.rfind("Boss_outerleg", 0) == 0 || t == "Boss_body2") return kFrontLeg;
    if (t.rfind("Boss_innerarm", 0) == 0 || t.rfind("Boss_RV", 0) == 0) return kBackArm;
    return kBody;
}

bool load() {
    std::ifstream in(folder() + "boss.bin", std::ios::binary);
    char mark[4] = {};
    std::uint32_t n[4] = {};
    if (!in.read(mark, 4) || std::memcmp(mark, "PB01", 4) != 0 || !in.read(reinterpret_cast<char *>(n), sizeof(n)) ||
        n[0] == 0 || n[0] > 4096 || n[1] == 0 || n[1] > 4096 || n[2] > 1000 || n[3] > 20) return false;
    g_sheet_w = (int)n[0], g_sheet_h = (int)n[1];
    for (std::uint32_t i = 0; i < n[2]; ++i) {
        char name[33] = {};
        std::uint32_t box[4] = {};
        if (!in.read(name, 32) || !in.read(reinterpret_cast<char *>(box), sizeof(box)) || box[0] + box[2] > n[0] || box[1] + box[3] > n[1]) return false;
        g_picture_names[name] = (int)i;
        g_pictures.push_back({(float)box[0], (float)box[1], (float)box[2], (float)box[3]});
    }
    for (std::uint32_t i = 0; i < n[3]; ++i) {
        char name[25] = {};
        std::uint32_t size[2] = {};
        Reanim r;
        if (!in.read(name, 24) || !in.read(reinterpret_cast<char *>(&r.fps), 4) || !in.read(reinterpret_cast<char *>(size), sizeof(size)) ||
            size[0] > 200 || size[1] == 0 || size[1] > 5000 || !(r.fps > 0)) return false;
        r.frames = (int)size[1];
        for (std::uint32_t t = 0; t < size[0]; ++t) {
            char track[33] = {};
            Track one;
            one.frames.resize(size[1]);
            if (!in.read(track, 32) || !in.read(reinterpret_cast<char *>(one.frames.data()), (std::streamsize)(size[1] * sizeof(Frame)))) return false;
            one.name = track;
            one.group = group_of(one.name);
            one.glow = one.name == "additive" || one.name == "superglow";
            for (const Frame &f : one.frames) if (f.look >= (int)g_pictures.size()) return false;
            if (one.name.rfind("anim_", 0) == 0) {
                int from = -1, to = -1;
                for (int f = 0; f < r.frames; ++f) if (one.frames[f].look != -1) { if (from < 0) from = f; to = f; }
                if (from >= 0) r.clips[one.name] = {from, to};
            }
            r.tracks.push_back(std::move(one));
        }
        g_reanims[name] = std::move(r);
    }
    g_sheet.resize((std::size_t)g_sheet_w * g_sheet_h * 4);
    if (!in.read(reinterpret_cast<char *>(g_sheet.data()), (std::streamsize)g_sheet.size())) return false;
    for (const char *r : {"zombie_boss", "zombie_boss_driver", "zombie_boss_fireball", "zombie_boss_iceball", "zombie_bungi"}) if (g_reanims.count(r) == 0) return false;
    for (const char *c : {"anim_enter", "anim_idle", "anim_spawn_1", "anim_spawn_5", "anim_stomp_1", "anim_stomp_4", "anim_RV_1", "anim_bungee_1_enter", "anim_bungee_1_leave",
                          "anim_head_enter", "anim_head_idle", "anim_head_attack_1", "anim_head_attack_5", "anim_head_leave", "anim_death"})
        if (g_reanims["zombie_boss"].clips.count(c) == 0) return false;
    return true;
}

/* --- where things are ------------------------------------------------------------ */
/* A place of the first game's screen (800x600) on the picture of the roof, 768 high. */
constexpr float kRowScale = 97.28f / 85.f, kColumnScale = 81.92f / 80.f, kPageLeft = 534.f, kPageTop = 205.f, kRoofUp = 52.f;
float page_x(float x) { return kPageLeft + (x - 40) * kColumnScale; }
float page_y(float y) { return kPageTop + (y - 80 - kRoofUp) * kRowScale; }
/* A drawing keeps its shape: its rows' size both ways, in place around one x. */
Place on_page(float around) { return {kRowScale, 0, 0, kRowScale, page_x(around) - around * kRowScale, page_y(0)}; }
Place mul(const Place &p, const Place &q) {
    return {p.a * q.a + p.b * q.c, p.a * q.b + p.b * q.d, p.c * q.a + p.d * q.c, p.c * q.b + p.d * q.d, p.a * q.x + p.b * q.y + p.x, p.c * q.x + p.d * q.y + p.y};
}
float slope(float x) { return 20.f * std::max(0.f, 5.f - (x - 40) / 80.f); }  /* pixels down at this x */
float lane(int row, float x) { return 80.f + 85.f * (float)row + slope(x); }  /* top of its tile */
float lawn_x(float x) { return 200.f + (x - 40) * 0.8f; }                     /* the same x for PvZ 2's lawn */
constexpr float kLastLane = 526.f;                                               /* its y there, for the robot to count all five from it */

/* --- the fight ------------------------------------------------------------------- */
const std::pair<int, int> &clip(const std::string &name) { return g_reanims["zombie_boss"].clips[name]; }
void play(const char *sound) { pvz2_first_music_play(sound); }

void go(Phase p) {
    g.phase = p;
    g.since = g.now;
    g.hit = false;
    pvz2_event_log_printf("MODS", "first_boss", "phase=%s row=%d column=%d ice=%d health=%.3f", kPhaseNames[p], g.row, g.column, g.ice ? 1 : 0, g.health);
}

/* The boss's clip now and how many of its frames a second. */
struct Now { std::pair<int, int> clip; float rate; bool loop; };
Now playing() {
    switch (g.phase) {
        case kEnter: return {clip("anim_enter"), 12, false};
        case kSpawn: return {clip("anim_spawn_" + std::to_string(g.row + 1)), 12, false};
        case kStomp: return {clip("anim_stomp_" + std::to_string(g.row + 1)), 12, false};
        case kVan: return {clip("anim_RV_1"), 16, false};
        case kBungeeIn: return {clip("anim_bungee_1_enter"), 12, false};
        case kBungeeHold: return {{clip("anim_bungee_1_enter").second, clip("anim_bungee_1_enter").second}, 12, false};
        case kBungeeOut: return {clip("anim_bungee_1_leave"), 12, false};
        case kHeadIn: return {clip("anim_head_enter"), 12, false};
        case kHeadWait: case kHeadAfter: return {clip("anim_head_idle"), 12, true};
        case kHeadSpit: return {clip("anim_head_attack_" + std::to_string(g.row + 1)), 12, false};
        case kHeadOut: return {clip("anim_head_leave"), 12, false};
        case kDeath: return {clip("anim_death"), 12, false};
        case kSurrender: return {{clip("anim_death").second, clip("anim_death").second}, 12, false};
        default: return {clip("anim_idle"), 12, true};
    }
}
float frame_of(const Now &n, float t) {
    const float length = (float)(n.clip.second - n.clip.first), f = std::max(0.f, t) * n.rate;
    return (float)n.clip.first + (n.loop && length > 0 ? std::fmod(f, length + 1) : std::min(f, length));
}
bool over() { const Now n = playing(); return !n.loop && (g.now - g.since) * n.rate >= (float)(n.clip.second - n.clip.first); }
bool head_down() { return g.phase == kHeadWait || g.phase == kHeadSpit || g.phase == kHeadAfter; }

/* top: a bungee takes the plant and leaves its flower pot, unless there is nothing else. */
void remove_plants(int row0, int row1, float from, float to, bool top = false) {
    std::vector<Plant> rest;
    int count = 0;
    const bool plants = top && std::any_of(g_plants.begin(), g_plants.end(), [&](const Plant &p) {
        const float x = 40.f + 80.f * (float)p.column + 40;
        return p.row >= row0 && p.row <= row1 && x >= from && x <= to && pvz2_first_rules_is_pot(p.at) == 0;
    });
    for (const Plant &p : g_plants) {
        const float x = 40.f + 80.f * (float)p.column + 40;
        if (p.row < row0 || p.row > row1 || x < from || x > to || get<std::uint32_t>(p.at) != so() + kPlantTable || (plants && pvz2_first_rules_is_pot(p.at) != 0)) { rest.push_back(p); continue; }
        const std::uint32_t zero[kDeadPart / 4] = {}, args[2] = {p.at, g_kill};
        write(g_kill, zero, sizeof(zero));
        pvz2native::call_guest_between_frames_n(so() + kKillPlantVa, args, 2);
        ++count;
    }
    g_plants = rest;
    if (count > 0) pvz2_event_log_printf("MODS", "first_boss", "plants=%d rows=%d-%d x=%.0f-%.0f", count, row0, row1, from, to);
}

std::uint32_t type_named(const char *name) {
    const std::uint32_t types = get<std::uint32_t>(so() + kTypesVa);
    const std::string wanted = name;
    std::uint32_t node = types == 0 ? 0 : get<std::uint32_t>(types + 8);
    for (int steps = 0; node != 0 && steps < 64; ++steps) {
        std::uint32_t words[3] = {};
        if (!read(node + 0x10, words, sizeof(words))) return 0;
        const bool far = (words[0] & 1) != 0;
        const std::uint32_t length = far ? words[1] : (words[0] & 0xff) >> 1;
        std::string key(std::min<std::uint32_t>(length, 200), 0);
        if (!read(far ? words[2] : node + 0x11, key.data(), (std::uint32_t)key.size())) return 0;
        const int order = std::memcmp(wanted.data(), key.data(), std::min(wanted.size(), key.size()));
        if (order == 0 && wanted.size() == key.size()) return node + 0x20;
        node = get<std::uint32_t>(node + (order < 0 || (order == 0 && wanted.size() < key.size()) ? 0 : 4));
    }
    return 0;
}

/* The later, the harder. */
const char *next_zombie() {
    static const char *const kinds[][5] = {{"classic", "classic", "classic_cone", "classic_newspaper", "classic_cone"},
                                           {"classic_cone", "classic_bucket", "classic_newspaper", "classic_door", "classic"},
                                           {"classic_cone", "classic_bucket", "classic_door", "classic_football", "classic_newspaper"},
                                           {"classic_bucket", "classic_door", "classic_football", "classic_gargantuar", "classic_cone"}};
    return kinds[std::clamp((int)((1 - g.health) * 4.5f), 0, 3)][dice(0, 4)];
}

/* Moves a zombie the way the game does, which also tells its lanes and its shots. */
bool move_to(std::uint32_t zombie, float x, float y = -1) {
    float place[3] = {};
    const std::uint32_t table = zombie == 0 ? 0 : get<std::uint32_t>(zombie), move = table == 0 ? 0 : get<std::uint32_t>(table + 0x34);
    if (move < so() || !read(zombie + kThingX, place, sizeof(place))) return false;
    if (y < 0) y = place[1];
    if (place[0] == x && place[1] == y) return true;
    place[0] = x, place[1] = y;
    write(g_kill, place, sizeof(place));
    const std::uint32_t args[2] = {zombie, g_kill};
    pvz2native::call_guest_between_frames_n(move, args, 2);
    return true;
}

void put_zombie() {
    const char *name = next_zombie();
    const std::uint32_t type = type_named(name);
    std::uint32_t zombie = 0;
    if (type != 0) {
        const std::uint32_t args[6] = {g.board, type, (std::uint32_t)g.row, (std::uint32_t)-5, 6, (std::uint32_t)-1};
        zombie = pvz2native::call_guest_between_frames_n(so() + kAddZombieVa, args, 6);
    }
    if (!move_to(zombie, lawn_x(600))) {
        std::printf("pvz2: [boss] could not add %s (type %08x zombie %08x)\n", name, type, zombie);
        pvz2_event_log_printf("MODS", "first_boss", "result=NO_ZOMBIE type=%s", name);
        return;
    }
    pvz2_event_log_printf("MODS", "first_boss", "zombie=%s row=%d", name, g.row);
}

bool plants_in(int row0, int row1, int column0, int column1) {
    for (const Plant &p : g_plants) if (p.row >= row0 && p.row <= row1 && p.column >= column0 && p.column <= column1) return true;
    return false;
}

void pop(float x, float y, float size) {
    static const char *const names[] = {"bossexplosion1", "bossexplosion2", "bossexplosion3"};
    const auto it = g_picture_names.find(names[dice(0, 2)]);
    if (it != g_picture_names.end()) g.pops.push_back({x, y, g.now, size, it->second});
}

float ball_x() {                                   /* centre of the ball */
    if (!g.ball.rolling) return 560;
    const Reanim &r = g_reanims[g.ball.ice ? "zombie_boss_iceball" : "zombie_boss_fireball"];
    const auto c = r.clips.at("anim_role");
    float speed = 36;
    for (const Track &t : r.tracks)
        if (t.name == "_ground") speed = (t.frames[c.second].x - t.frames[c.first + 1].x) / (float)(c.second - c.first - 1) * 2;
    return 560 - speed * (g.now - g.ball.since);
}

void end_ball(const char *why) {
    const float x = ball_x(), y = lane(g.ball.row, x) - 10;
    for (int i = 0; i < 5; ++i) pop(x + between(-50, 50), y + between(-60, 40), between(0.8f, 1.4f));
    g.ball.on = false;
    play("Classic_Boss_Explosion");
    pvz2_event_log_printf("MODS", "first_boss", "ball=%s ended_by=%s", g.ball.ice ? "ice" : "fire", why);
}

void choose() {
    const bool head = g.now >= g.next_head, stomp = g.now >= g.next_stomp, fall = g.now >= g.next_bungee;
    if (head && !g.ball.on) {
        g.row = dice(0, 4);
        g.ice = dice(0, 1) == 1;
        play("Classic_Boss_Hydraulic");
        return go(kHeadIn);
    }
    if (stomp) {
        std::vector<int> rows;
        for (int r = 0; r < 4; ++r) if (plants_in(r, r + 1, 5, 8)) rows.push_back(r);
        g.next_stomp = g.now + between(rows.empty() ? 8.f : 45.f, rows.empty() ? 12.f : 55.f);
        if (!rows.empty()) {
            g.row = rows[(std::size_t)dice(0, (int)rows.size() - 1)];
            play("Classic_Boss_Hydraulic_Short");
            return go(kStomp);
        }
    }
    if (fall) {
        g.next_bungee = g.now + between(40, 50);
        g.van = !g.van;
        if (g.van) {
            g.row = dice(0, 3), g.column = dice(0, 2);
            play("Classic_Boss_RV");
            return go(kVan);
        }
        g.row = 0, g.column = dice(0, 2);
        return go(kBungeeIn);
    }
    if (g.now >= g.next_spawn) {
        g.row = dice(0, 4);
        play("Classic_Boss_Hydraulic_Short");
        g.next_spawn = g.now + 1.75f + (g.health > 0.75f ? between(4.5f, 5.5f) : g.health > 0.5f ? between(3.5f, 4.5f) : between(1.5f, 2.5f));
        return go(kSpawn);
    }
}

void step(float passed) {
    const float t = g.now - g.since, frame = t * playing().rate;
    switch (g.phase) {
        case kEnter:
            if (over()) {
                g.next_spawn = g.now + 1;
                g.next_stomp = g.now + between(30, 40);
                g.next_bungee = g.now + between(35, 45);
                g.next_head = g.now + between(40, 45);
                if (const char *test = std::getenv("PVZ2_BOSS_TEST"); test != nullptr) {   /* tests need not wait for their turn */
                    if (std::strcmp(test, "bungee") == 0) g.next_bungee = g.now, g.van = true;
                    if (std::strcmp(test, "van") == 0) g.next_bungee = g.now, g.van = false;
                    if (std::strcmp(test, "head") == 0) g.next_head = g.now;
                }
                go(kIdle);
            }
            break;
        case kIdle: choose(); break;
        case kSpawn:
            if (!g.hit && frame >= 12) { g.hit = true; put_zombie(); }
            if (over()) go(kIdle);
            break;
        case kStomp:
            if (!g.hit && frame >= 16) {
                g.hit = true;
                g.shake = g.now;
                play("Classic_Boss_Stomp");
                remove_plants(g.row, g.row + 1, 440, 700);
                g.laugh = g.now;
            }
            if (over()) go(kIdle);
            break;
        case kVan:
            if (!g.hit && frame >= 24) {
                g.hit = true;
                g.shake = g.now;
                play("Classic_Boss_Stomp");
                remove_plants(g.row, g.row + 1, 40.f + 80.f * (float)g.column, 40.f + 80.f * (float)(g.column + 3));
                g.laugh = g.now;
            }
            if (over()) go(kIdle);
            break;
        case kBungeeIn:
            if (over()) {
                std::vector<int> rows = {0, 1, 2, 3, 4};
                std::shuffle(rows.begin(), rows.end(), g_dice);
                for (int i = 0; i < 3; ++i) g.bungees.push_back({rows[(std::size_t)i], g.column + i, g.now + 0.25f * (float)i, false, false});
                go(kBungeeHold);
            }
            break;
        case kBungeeHold: if (g.bungees.empty()) go(kBungeeOut); break;
        case kHeadIn: if (over()) go(kHeadWait); break;
        case kHeadWait: if (t >= 5) go(kHeadSpit); break;
        case kHeadSpit:
            if (!g.hit && frame >= 14) {
                g.hit = true;
                g.ball = {true, g.ice, false, g.row, g.now};
                play("Classic_Boss_Spit");
            }
            if (over()) go(kHeadAfter);
            break;
        case kHeadAfter:
            if (t >= 3) {
                play("Classic_Boss_Hydraulic");
                go(kHeadOut);
            }
            break;
        case kHeadOut:
            if (over()) {
                g.next_head = g.now + between(38, 48);
                go(kIdle);
            }
            break;
        case kBungeeOut: if (over()) go(kIdle); break;
        case kDeath:
            if (g.now >= g.next_pop) {
                g.next_pop = g.now + between(0.15f, 0.4f);
                pop(between(480, 780), between(90, 480), between(1.2f, 2.4f));
                if (dice(0, 2) == 0) play("Classic_Boss_Explosion");
            }
            if (over()) go(kSurrender);
            break;
        default: break;
    }
    if (g.ball.on) {
        if (!g.ball.rolling && g.now - g.ball.since >= 1) g.ball.rolling = true, g.ball.since = g.now;
        if (g.ball.rolling) {
            const float x = ball_x();
            remove_plants(g.ball.row, g.ball.row, x - 25, x + 60);
            if (x < -120) g.ball.on = false;
        }
    }
    for (auto it = g.bungees.begin(); it != g.bungees.end();) {
        const float age = g.now - it->since;
        if (!it->shouted && age >= 1.6f) it->shouted = true, play("Classic_Boss_Bungee");
        if (!it->took && age >= 4.2f) {
            it->took = true;
            play("Classic_Boss_Floop");
            remove_plants(it->row, it->row, 40.f + 80.f * (float)it->column, 40.f + 80.f * (float)(it->column + 1), true);
        }
        it = age >= 5.2f ? g.bungees.erase(it) : std::next(it);
    }
    g.pops.erase(std::remove_if(g.pops.begin(), g.pops.end(), [](const Pop &p) { return g.now - p.since > 0.7f; }), g.pops.end());
    (void)passed;
}

std::string class_of(std::uint32_t kind) {
    const std::uint32_t table = get<std::uint32_t>(kind), info = table < so() ? 0 : get<std::uint32_t>(table - 4), name = info < so() ? 0 : get<std::uint32_t>(info + 4);
    char text[40] = {};
    if (name < so() || !read(name, text, sizeof(text) - 1)) return {};
    return text;
}

/* An ice-shroom or a jalapeno that was there and is not any more has done its work. */
void look_for_blasts() {
    for (const Plant &p : g_before) {
        bool still = false;
        for (const Plant &q : g_plants) still = still || q.at == p.at;
        if (still) continue;
        const std::string kind = class_of(p.kind);
        if (kind == "13PlantIceBloom") {
            if (g.ball.on && !g.ball.ice) end_ball("ice-shroom");
            if (head_down()) g.frozen = 4;
        }
        if (kind == "13PlantJalapeno" && g.ball.on && g.ball.ice && g.ball.row == p.row) end_ball("jalapeno");
    }
    g_before = g_plants;
}

bool find_robot() {
    std::uint32_t list[2] = {};
    if (!read(g.board + kBoardZombies, list, sizeof(list)) || list[1] < list[0] || list[1] - list[0] > 4000) return false;
    for (std::uint32_t a = list[0]; a < list[1]; a += 4) {
        const std::uint32_t z = get<std::uint32_t>(a);
        if (z != 0 && get<std::uint32_t>(z) == so() + kRobotTable) { g.robot = z; return true; }
    }
    return false;
}

/* --- drawing --------------------------------------------------------------------- */
struct View { float w, h, s, scroll, zoom[3]; };
bool view(View &v) {
    std::int32_t size[2] = {};
    const std::uint32_t app = get<std::uint32_t>(so() + kAppVa), board = app == 0 ? 0 : get<std::uint32_t>(app + kAppBoard);
    if (board == 0 || !read(board + kBoardZoom, v.zoom, sizeof(v.zoom)) || !read(app + kAppSize, size, sizeof(size)) || size[0] < 100 || size[1] < 100) return false;
    constexpr float kMiddle = 278.f;
    v.w = (float)size[0], v.h = (float)size[1], v.s = v.h / 768.f, v.scroll = v.w - 1024.f * v.s - kMiddle * v.s;
    return true;
}

Frame between_frames(const Track &t, float at, bool &seen) {
    const int i = std::clamp((int)at, 0, (int)t.frames.size() - 1);
    Frame a = t.frames[(std::size_t)i];
    seen = a.look >= 0;
    const float q = at - (float)i;
    if (a.look == -1 || q <= 0 || i + 1 >= (int)t.frames.size() || t.frames[(std::size_t)i + 1].look == -1) return a;
    const Frame &b = t.frames[(std::size_t)i + 1];
    const auto turn = [q](float x, float y) { float d = std::fmod(y - x, 360.f); if (d > 180) d -= 360; if (d < -180) d += 360; return x + d * q; };
    a.x += (b.x - a.x) * q, a.y += (b.y - a.y) * q, a.sx += (b.sx - a.sx) * q, a.sy += (b.sy - a.sy) * q, a.a += (b.a - a.a) * q;
    a.kx = turn(a.kx, b.kx), a.ky = turn(a.ky, b.ky);
    return a;
}
Place place_of(const Frame &f) {
    constexpr float d = 3.14159265f / 180;
    return {std::cos(f.kx * d) * f.sx, -std::sin(f.ky * d) * f.sy, std::sin(f.kx * d) * f.sx, std::cos(f.ky * d) * f.sy, f.x, f.y};
}

struct Ink { float r = 1, g = 1, b = 1, a = 1; };
void quad(const View &v, const Place &p, int look, const Ink &ink, bool glow = false) {
    if (look < 0 || look >= (int)g_pictures.size() || ink.a <= 0) return;
    const Picture &q = g_pictures[(std::size_t)look];
    const float u0 = q.x / (float)g_sheet_w, u1 = (q.x + q.w) / (float)g_sheet_w, v0 = q.y / (float)g_sheet_h, v1 = (q.y + q.h) / (float)g_sheet_h;
    glColor4f(ink.r * ink.a, ink.g * ink.a, ink.b * ink.a, glow ? 0 : ink.a);
    for (const auto &c : {std::pair<float, float>{0, 0}, {1, 0}, {1, 1}, {0, 1}}) {
        const float x = p.a * c.first * q.w + p.b * c.second * q.h + p.x, y = p.c * c.first * q.w + p.d * c.second * q.h + p.y;
        glTexCoord2f(c.first > 0 ? u1 : u0, c.second > 0 ? v1 : v0);
        glVertex2f(v.zoom[0] * (x * v.s + v.scroll) + (1 - v.zoom[0]) * v.zoom[1], v.zoom[0] * y * v.s + (1 - v.zoom[0]) * v.zoom[2]);
    }
}

int named(const char *name) { const auto it = g_picture_names.find(name); return it == g_picture_names.end() ? -1 : it->second; }

/* The part's picture as hurt as the boss is, or blue before a ball of ice. */
int look_now(const Track &t, int look) {
    static const std::vector<std::pair<const char *, const char *>> kinds = {{"Boss_head", "zombie_boss_head"}, {"Boss_jaw", "zombie_boss_jaw"},
        {"Boss_outerleg_foot", "zombie_boss_foot"}, {"Boss_innerleg_foot", "zombie_boss_foot"}, {"Boss_outerarm_hand", "zombie_boss_outerarm_hand"}};
    if (g.ice && head_down() && t.name == "Boss_eyeglow_red") { const int blue = named("zombie_boss_eyeglow_blue"); return blue < 0 ? look : blue; }
    if (g.health > 2 / 3.f) return look;
    for (const auto &k : kinds)
        if (t.name == k.first && look == named(k.second)) {
            const int hurt = named((std::string(k.second) + (g.health > 1 / 3.f ? "_damage1" : "_damage2")).c_str());
            return hurt < 0 ? look : hurt;
        }
    return look;
}

void draw_reanim(const View &v, const Reanim &r, float at, const Place &where, const Ink &ink) {
    for (const Track &t : r.tracks) {
        bool seen = false;
        const Frame f = between_frames(t, at, seen);
        Ink i = ink;
        i.a *= f.a;
        if (seen) quad(v, mul(where, place_of(f)), f.look, i, t.glow);
    }
}

void draw_driver(const View &v, const Place &head) {
    const Reanim &r = g_reanims["zombie_boss_driver"];
    const auto run = [&](const char *c, float since, bool loop) {
        const auto it = r.clips.find(c);
        const std::pair<int, int> k = it == r.clips.end() ? std::pair<int, int>{0, 0} : it->second;
        const float f = std::max(0.f, g.now - since) * r.fps, n = (float)(k.second - k.first);
        return (float)k.first + (loop ? std::fmod(f, n + 1) : std::min(f, n));
    };
    float at = 0;
    if (g.phase == kDeath) at = run("anim_death", g.since + 3.5f, false);
    else if (g.phase == kSurrender) at = g.now - g.since < 14 / r.fps ? run("anim_flag", g.since, false) : run("anim_flag_loop", g.since + 14 / r.fps, true);
    else if (g.now - g.hurt < 0.6f) at = run("anim_damage", g.hurt, true);
    else if (g.now - g.laugh < 2.5f) at = run("anim_laugh", g.laugh, true);
    else if (g.phase == kHeadSpit || g.phase == kStomp || g.phase == kVan) at = run("anim_drive", g.since, true);
    else at = run("anim_idle", 0, true);
    draw_reanim(v, r, at, mul(head, {1, 0, 0, 1, 62, -80}), {});
}

void draw_boss(const View &v, Group group) {
    const Now n = playing();
    const float at = frame_of(n, g.now - g.since);
    const Place where = on_page(700);
    Ink ink;
    if (g.frozen > 0) ink = {0.45f, 0.62f, 1, 1};
    const Reanim &r = g_reanims["zombie_boss"];
    for (const Track &t : r.tracks) {
        if (t.group != group) continue;
        bool seen = false;
        const Frame f = between_frames(t, at, seen);
        if (!seen) continue;
        Place p = mul(where, place_of(f));
        if (g.phase == kVan && group == kBackArm) {   /* it falls on the first column and the second and third lanes */
            /* its middle is at 143 there and at 160 on the lawn; the boss grows around 700, as wide as tall */
            p.x += 80.f * kColumnScale * (float)g.column + (700.f - 160.f) * (kRowScale - kColumnScale) + 17.f * kRowScale;
            p.y += (85.f * (float)(g.row - 1) - 20.f * (float)g.column) * kRowScale;
        }
        if (t.name == "Boss_head") draw_driver(v, p);
        Ink i = ink;
        i.a = f.a;
        quad(v, p, look_now(t, f.look), i);
    }
}

void draw_ball(const View &v) {
    if (!g.ball.on) return;
    const Reanim &r = g_reanims[g.ball.ice ? "zombie_boss_iceball" : "zombie_boss_fireball"];
    const float x = ball_x(), t = g.now - g.ball.since;
    const auto c = r.clips.at(g.ball.rolling ? "anim_role" : "anim_form");
    const float n = (float)(c.second - c.first), at = (float)c.first + (g.ball.rolling ? std::fmod(t * 2, n) : std::min(t * 16, n));
    draw_reanim(v, r, at, mul(on_page(x), {1, 0, 0, 1, x - 97, lane(g.ball.row, x) - 88}), {});
}

void draw_bungee(const View &v, const Bungee &b) {
    const float age = g.now - b.since, x = 40.f + 80.f * (float)b.column + 40, y = lane(b.row, x) + 40;
    if (age < 0) return;
    const Reanim &r = g_reanims["zombie_bungi"];
    if (age < 2.2f) {                              /* the mark on the plant it wants */
        const float in = std::min(1.f, age / 0.6f), away = 260 * (1 - in);
        quad(v, mul(on_page(x), {1, 0, 0, 1, x - 35, y - 38 - away}), named("bungeetarget"), {1, 1, 1, in});
    }
    if (age < 1.6f) return;
    const auto run = [&](const char *c, float t) {
        const auto k = r.clips.at(c);
        return std::min((float)k.first + t * r.fps, (float)k.second);
    };
    float up = 0, at = 0;
    if (age < 2.2f) up = 620 * (2.2f - age) / 0.6f, at = run("anim_drop", 0);
    else if (age < 2.5f) at = run("anim_drop", age - 2.2f);
    else if (age < 3.8f) at = run("anim_grab", age - 2.5f);
    else if (age < 4.2f) at = run("anim_hold", age - 3.8f);
    else up = 620 * (age - 4.2f) * (age - 4.2f), at = run("anim_raise", age - 4.2f);
    const Place where = mul(on_page(x), {1, 0, 0, 1, x - 45, y - 75 - up});
    const int cord = named("bungeecord");
    if (cord >= 0) quad(v, mul(where, {1, 0, 0, (700.f) / g_pictures[(std::size_t)cord].h, 42, -690}), cord, {});
    draw_reanim(v, r, at, where, {});
}

void draw_pops(const View &v) {
    for (const Pop &p : g.pops) {
        const float t = std::clamp((g.now - p.since) / 0.7f, 0.f, 1.f), k = p.size * (0.5f + 0.7f * t);
        const Picture &q = g_pictures[(std::size_t)p.look];
        quad(v, mul(on_page(p.x), {k, 0, 0, k, p.x - q.w * k / 2, p.y - q.h * k / 2}), p.look, {1, 1, 1, 1 - t * t});
    }
}

void draw_parts() {
    View v{};
    if (!view(v)) return;
    GLint program = 0, vao = 0, buffer = 0, mode = 0, unit = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &buffer);
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glUseProgram(0);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glActiveTexture(GL_TEXTURE0);
    if (g_texture == 0) {
        GLint align = 4;
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &align);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glGenTextures(1, &g_texture);
        glBindTexture(GL_TEXTURE_2D, g_texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, g_sheet_w, g_sheet_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, g_sheet.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, align);
        std::vector<std::uint8_t>().swap(g_sheet);
    }
    glBindTexture(GL_TEXTURE_2D, g_texture);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    for (const GLenum off : {GL_DEPTH_TEST, GL_ALPHA_TEST, GL_CULL_FACE, GL_STENCIL_TEST, GL_LIGHTING, GL_FOG}) glDisable(off);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, v.w, 0, v.h, -1, 1);                /* the game draws into a picture that is upside down */
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glBegin(GL_QUADS);
    for (std::size_t i = g_from; i < g_to && i < g_parts.size(); ++i) {
        const int what = g_parts[i].what;
        if (what <= kBackArm) draw_boss(v, (Group)what);
        else if (what == kBallPart) draw_ball(v);
        else if (what == kPopPart) draw_pops(v);
        else if (what - kBungeePart < (int)g.bungees.size()) draw_bungee(v, g.bungees[(std::size_t)(what - kBungeePart)]);
    }
    glEnd();
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode((GLenum)mode);
    glPopClientAttrib();
    glPopAttrib();
    glActiveTexture((GLenum)unit);
    glUseProgram((GLuint)program);
    glBindVertexArray((GLuint)vao);
    glBindBuffer(GL_ARRAY_BUFFER, (GLuint)buffer);
}

/* What lives on a row is drawn between these layers. */
constexpr std::uint32_t kFirstRow = 400000, kOneRow = 16000;
std::uint32_t after_row(int row) { return kFirstRow + kOneRow * (std::uint32_t)(row + 1); }

void list_parts() {
    g_parts.clear();
    g_part = 0;
    if (!g.started) return;
    const bool stomp = g.phase == kStomp;
    g_parts.push_back({after_row(stomp && g.row < 2 ? g.row + 1 : 1), kBackLeg});
    g_parts.push_back({after_row(stomp && g.row >= 2 ? g.row + 1 : 3), kFrontLeg});
    g_parts.push_back({after_row(4), kBackArm});
    if (g.ball.on) g_parts.push_back({after_row(g.ball.row), kBallPart});
    for (std::size_t i = 0; i < g.bungees.size(); ++i) g_parts.push_back({after_row(g.bungees[i].row), kBungeePart + (int)i});
    g_parts.push_back({after_row(4) + 1, kBody});
    g_parts.push_back({after_row(4) + 2, kPopPart});
    std::stable_sort(g_parts.begin(), g_parts.end(), [](const Part &a, const Part &b) { return a.layer < b.layer; });
}

void shake() {
    static std::uint32_t moved = 0;
    static float was = 0;
    const bool on = g.now - g.shake < 0.4f && g.now >= g.shake;
    if (moved != 0 && moved == g.board) write(g.board + kBoardZoom + 8, &was, 4);
    moved = 0;
    if (!on) return;
    float zoom[3] = {};
    if (!read(g.board + kBoardZoom, zoom, sizeof(zoom)) || std::fabs(1 - zoom[0]) < 0.01f) return;
    was = zoom[2];
    const float up = 7 * std::sin((g.now - g.shake) * 50) * (1 - (g.now - g.shake) / 0.4f), there = was + up / (1 - zoom[0]);
    if (write(g.board + kBoardZoom + 8, &there, 4)) moved = g.board;
}

} // namespace

extern "C" void pvz2_first_boss_on_level(const char *name) {
    if (!g_listed) {
        g_listed = true;
        if (pvz2_config()->hotpackage_overlay_dir[0] != '\0') {
            std::ifstream in(folder() + "boss.txt");
            std::string level;
            while (in >> level) if (level[0] != '#') g_levels.insert(level);
        }
    }
    g = Fight{};
    g_seen.clear(), g_plants.clear(), g_before.clear(), g_parts.clear();
    g_here = g_levels.count(name) != 0;
    if (!g_here || g_ready) return;
    g_ready = load();
    if (!g_ready) {
        std::printf("pvz2: [boss] textures/boss.bin is missing or damaged; PvZ 2's robot stays\n");
        pvz2_event_log_printf("MODS", "first_boss", "result=NO_DATA");
        g_levels.clear();
        g_here = false;
        return;
    }
    pvz2_event_log_printf("MODS", "first_boss", "result=READY pictures=%zu atlas=%dx%d", g_pictures.size(), g_sheet_w, g_sheet_h);
}

extern "C" void pvz2_first_boss_on_draw(int hook, unsigned entry, unsigned graphics) {
    if (g_entry != 0) {                            /* the entry's own function back */
        write(g_entry + kEntryDraw, &g_function, 4);
        g_entry = 0;
    }
    if (!g_here || g_stub == 0) return;
    if (hook == 3) {
        g_plants = g_seen;
        g_seen.clear();
        list_parts();
        return;
    }
    const std::uint32_t owner = get<std::uint32_t>(entry + kEntryOwner), layer = get<std::uint32_t>(entry + kEntryLayer);
    const std::uint32_t table = owner != 0 && (owner & 3) == 0 ? get<std::uint32_t>(owner) : 0;
    if (hook == 5 && table == so() + kPlantTable) {
        std::uint32_t cell[2] = {};
        if (read(owner + kPlantRow, cell, sizeof(cell)) && cell[0] < 5 && cell[1] < 9) {
            bool known = false;
            for (const Plant &p : g_seen) known = known || p.at == owner;
            if (!known) g_seen.push_back({owner, get<std::uint32_t>(owner + kPlantKind), (int)cell[0], (int)cell[1]});
        }
    }
    if (table == so() + kRobotTable) {             /* unseen: the first game's is drawn instead */
        const std::uint32_t nothing = g_stub + kStubNothing;
        if (read(entry + kEntryDraw, &g_function, 4) && write(entry + kEntryDraw, &nothing, 4)) g_entry = entry;
        return;
    }
    std::size_t to = g_part;
    while (to < g_parts.size() && (hook == 4 || g_parts[to].layer <= layer)) ++to;
    if (to == g_part) return;
    const std::uint32_t holder = get<std::uint32_t>(graphics + 0x58), device = holder == 0 ? 0 : get<std::uint32_t>(holder + 4),
                        methods = device == 0 ? 0 : get<std::uint32_t>(device), flush = methods == 0 ? 0 : get<std::uint32_t>(methods + 0x174);
    if (flush != so() + kFlushVa || !read(entry + kEntryDraw, &g_function, 4) || !write(g_stub + kStubNext, &g_function, 4) || !write(entry + kEntryDraw, &g_stub, 4)) {
        static bool told = false;
        if (!told) pvz2_event_log_printf("MODS", "first_boss", "result=NOT_DRAWN flush=0x%x", flush - so());
        told = true;
        return;
    }
    g_entry = entry;
    g_from = g_part, g_to = g_part = to;
    g_when = get<std::uint8_t>(device + kDeviceBatch) == 1 && get<std::uint32_t>(device + kDeviceCount) != 0 ? 2 : 1;
}

extern "C" void pvz2_first_boss_around_draw(int after) {
    if (g_when != (after ? 2 : 1)) return;
    g_when = 0;
    draw_parts();
}

extern "C" unsigned pvz2_first_boss_type_named(const char *name) { return image() != nullptr ? type_named(name) : 0; }

extern "C" void pvz2_first_boss_tick(void) {
    if (!g_here || !g_ready || g_no_memory || !supported()) return;
    if (g_stub == 0) {
        g_stub = pvz2native::call_guest_between_frames(so() + kNewVa, sizeof(kStub), 0);
        g_kill = pvz2native::call_guest_between_frames(so() + kNewVa, kDeadPart, 0);
        if (g_stub == 0 || g_kill == 0 || !write(g_stub, kStub, sizeof(kStub))) {
            std::printf("pvz2: [boss] no memory for the first game's boss\n");
            g_stub = 0, g_no_memory = true;
            return;
        }
    }
    const std::uint32_t app = get<std::uint32_t>(so() + kAppVa), board = app == 0 ? 0 : get<std::uint32_t>(app + kAppBoard);
    const std::uint32_t clock = get<std::uint32_t>(so() + kTimeVa);
    if (board == 0 || clock == 0) return;
    if (g.board != board) g = Fight{}, g.board = board;
    const std::int32_t state = get<std::int32_t>(board + kBoardState);
    const float now = get<float>(clock + kTimeNow), passed = std::clamp(now - g.now, 0.f, 0.25f);
    g.now = now;
    const bool robot = find_robot();
    if (!g.started) {
        if (state != kPlaying || !robot) return;
        g.started = true;
        g.now = now;
        go(kEnter);
    }
    if (passed <= 0 || state == kLost) return;     /* paused, or lost */
    const float health = robot ? get<float>(g.robot + kHealth) : 0, all = robot ? get<float>(g.robot + kHealth + 4) : 0;
    g.health = robot && all > 0 ? std::clamp(health / all, 0.f, 1.f) : 0;
    if (health < g.last_health - 0.5f) g.hurt = now;
    g.last_health = health;
    if (g.phase < kDeath && (!robot || health <= 0)) {
        g.ball.on = false;
        g.bungees.clear();
        g.frozen = 0;
        go(kDeath);
    }
    look_for_blasts();
    if (g.frozen > 0) {                            /* time stops for the boss, not for its ball or the bungees */
        g.frozen -= passed;
        g.since += passed;
    }
    step(passed);
    if (robot && g.phase < kDeath) {               /* only within reach with its head down */
        const float x = head_down() || (g.phase == kHeadIn && now - g.since > 4) ? lawn_x(500) : 1600.f;
        move_to(g.robot, x, kLastLane);
    }
    shake();
}
