/* SPDX-License-Identifier: MIT */
/* See first_food.h. Read from libPVZ2.so 13.5.2 (versionCode 1064, ARM32), refused for any other:
 * - 0x1ae7884(plant) gives Plant Food to one plant, whoever asked for it. The plants of a cell get
 *   it one by one from 0x1bdefe0(cell's plants, 1); their list is at +0x70, 8 bytes each.
 * - 0x14042c0 is what a lily pad does with it. It asks for the type called "lilypad" and puts one in
 *   each of the four cells around that will have it. By 0x14042f0 r1 is the pad and by 0x14043e0 where
 *   the type is taken from: the pad's own (+0xe0) is given, so that a flower pot makes flower pots.
 *   For PvZ 2's lily pad it is the same type.
 * - An object behind a reference is found as the game does by 0x1bdf054: 0x1fc9a7c(all, which) gives the
 *   store it is in, and 0x1fc6bf4(store, reference) the object. Until M0.8.97 the second one was asked with
 *   "all", so there was never a plant and nothing of this file was ever done.
 * - 0x1aef078(plant) ends the food of a plant: +0xf8 is 1 from its start (0x1aee3d0) to here. +0x7c is
 *   3 and bit 2 of +0x24 is on when the plant is going away.
 * - The imitater turns into its plant at 0x1503958 so: its own layer (+0x110) to 4, which is none, the
 *   new one with 0xcca97c(planter, column, row, name*, {+4 flag, +8 level, +0xc mastery}*), and itself
 *   away with 0xb7f0a0(plant). A plant has its level at +0xfc and its mastery at +0x100.
 * - The gatling keeps at +0x40 of its component (the plant's +0x64) how many peas it shoots at a time:
 *   4, put at 0x166f814, and 5 once it has been fed.
 * - The potato mine throws each of its copies with 0x1458e20(component, cell{column, row}*): by
 *   0x1458eac r7 is the plant and by 0x1458ee8 r5 the cell, which the game picks anywhere on the lawn.
 *   0xcc9df8(planter, cell*, type*, level) is whether a plant may go in a cell.
 * - A zombie that bites the hypno-shroom is hypnotised or, when +0x7c of the plant (r0 by 0x15085b8) is 5,
 *   which its food leaves there, becomes a gargantuar. That one is made at 0x150895c so: added, on the
 *   plants' side with 0x186a528(zombie, 1) and 0x106cecc(zombie, 1), put in its place with 0x7e2d94(zombie,
 *   place*), and given 0x17 and 0x19 for ever with 0x106f114(zombie, what, seconds, 0, 0, text*).
 *   0xe2a3bc adds a zombie to a row: see first_boss.cpp.
 * - The ones that burst never take food: 0xa9eea0(component), +0xa8 of their table, says no, by 0xa9eeac
 *   in r0, and 0x1aef43c(plant) asks it after the rest. By 0x1ae7890 r0 is the component that gets the food
 *   (+0xac of its table): ours goes to one that does nothing, for these have no animation for it.
 *   0x14f9508 (cherry bomb) and 0x15eee40 (ice bloom) see each frame whether theirs is over; by 0x14f9524
 *   and 0x15eee5c r4 is the component, whose plant is at +4.
 * - 0xa41ea8(plant) is what draws it: at +0x18 the animation, there at +0x48 its main sprite, with the
 *   frame it is at in +8 (a float) and its frames from +0x10 to +0x14 of what +0x14 leads to, 28 bytes
 *   each; +0xc of one is 1 where it stops, the last of a label. One step never passes over a whole frame.
 * - The plant food in the player's hand is a PlantfoodCursor: 0x105dc18 draws it, every frame.
 * What a plant is left like when its food ends is in textures/food.txt of our world, one a line:
 *   <type> become <type>     the same plant, better: a type no list shows
 *   <type> peas <n>          the gatling's
 *   <type> health <n>        as many times its health, once and for all, and whole again. A plant has it
 *                            at +0x84, the most it can have at +0x88, and what refers to itself at +8
 *   <type> brings <zombie>   a zombie on the plants' side, where it is, as soon as it is fed
 *   <type> waits <a> <b>     about to burst, from a frames before the end of its label to b it holds its breath
 *                            while there is plant food in the player's hand; if not, it goes straight to b.
 *                            Until then it can be fed, and becomes the other one at once
 *   <type> rushes <a>        straight to a frames before the end
 *   <type> now 1             all of it as soon as it is fed: the food of PvZ 2's nuts is an armour, whose end
 *                            (0x14565ac says when) did not come in a minute and a half of the user's game
 * The end of the others is watched for in +0xf8 too, not only waited for at 0x1aef078.
 * Ours, on top: a pad or a pot also feeds the plants standing on the ones around it, and the
 * chomper, once it has eaten, the rest of its row. What we feed does not feed anybody else.
 * The potato mine fills the cells around it, and what PvZ 2 throws beyond those goes where it did.
 * Whoever bites a fed hypno-shroom is only hypnotised: its gargantuar came with the food.
 * Whoever bites one without food is hypnotised too, and a dancing zombie of the first game comes out where the plant
 * was, on the plants' side, with five of its backup dancers around it, one after another. Our hypno-shrooms are known
 * by looking for them on the lawn (+0xe0 is their type, a reference, so only 0x1bdf054 finds it).
 * The Zombistein of the food neither eats nor smashes plants while it is on the plants' side: the game only smashes
 * on its own side, and a zombie it meets is eaten. Its own sheet, ClassicGargantuarFriendDefault in
 * build_last_world.py, has EatDPS 1500: the SmashDamage of its pole, so the zombies die as a smash would kill them.
 * The sea-shroom's tide (`<type> tide <n>`): the zombies walking in the water lane go back n units, each moved by the
 * +0x34 of its table as the boss moves its zombies (first_boss.cpp: it takes a place{x,y,z} and updates the lane and
 * the shots). A zombie's lane y is 222 + 76 * row, as 0xe2a3bc gives it; the water lane of our pool is the second
 * one, y 374 (textures/pool.txt: first 2, one lane). Only living zombies that still walk are moved. */
#include <pvz2native/mods/first_food.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include <cmath>

#include <pvz2native/config.h>
#include <pvz2native/dependencies/dependency.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/diagnostics/screen_watch.h>
#include <pvz2native/game/symbols.h>
#include <pvz2native/mods/first_boss.h>
#include <pvz2native/mods/first_rules.h>

#include "../runtime/runtime_internal.h"

namespace {

constexpr const char *kVersion = "13.5.2-row-arm32";
struct Word { std::uint32_t va, value; };
constexpr Word kCode[] = {{0x1ae7884, 0xe92d4800}, {0x1ae788c, 0xe5900064}, {0x1ae7894, 0xe59110ac}, {0x14042ec, 0xe5981004}, {0x14042f0, 0xe5d100fa}, {0x14043dc, 0xe2841020}, {0x14043e0, 0xe28d0050}, {0x1404810, 0xe28d3028}, {0x140481c, 0xebe31856}, {0x1bdefe0, 0xe92d4ff0}, {0x1bdf004, 0xe1c047d0}, {0xcc9800, 0xe92d4830}, {0x74f5c0, 0xe92d4c70}, {0x1fc3e1c, 0xe92d4c70}, {0x1fca728, 0xe92d4ff0}, {0x1fb34b4, 0xe92d4800}, {0x1fb33b8, 0xe92d4800}, {0x1fc9a7c, 0xe3110a02}, {0x1fc6bf4, 0xe92d4df0}, {0x1fb3384, 0xe92d4c10}, {0x1aef078, 0xe92d48f0}, {0x1aef07c, 0xe28db010}, {0x1aef0a4, 0xe5c450f8}, {0xcca97c, 0xe92d4bf0}, {0xcca984, 0xe24dd020}, {0xcca898, 0xeb4ba2ee}, {0xcca89c, 0xe5990004}, {0xb7f0a0, 0xe92d4830}, {0xb7f0ac, 0xe1a05000}, {0x1503988, 0xe5c41010}, {0x166f810, 0xe3a02004}, {0x166f814, 0xe1c424f0}, {0x166ffa4, 0xe5980040},
                          {0x1458e20, 0xe92d4ff0}, {0x1458eac, 0xe1c789d8}, {0x1458ee8, 0xe1c520d0}, {0x1458eec, 0xe58d2018}, {0xcc9df8, 0xe92d4c70},
                          {0x15085b8, 0xe590007c}, {0x15085bc, 0xe3500005}, {0xe2a3bc, 0xe92d48f0}, {0x186a528, 0xe92d4800}, {0x106cecc, 0xe92d48f0}, {0x7e2d94, 0xe92d4c10}, {0x106f114, 0xe92d4bf0},
                          {0x1ae7890, 0xe5901000}, {0xa9eea0, 0xe92d4800}, {0xa9eea8, 0xe3a00000}, {0xa9eeac, 0xe8bd8800}, {0xa9eeb0, 0xe92d4800}, {0xa9eeb8, 0xe3a00000}, {0x14f9524, 0xe5940004}, {0x15eee5c, 0xe5940004},
                          {0x105dc18, 0xe92d48f0}, {0x1aee3d0, 0xe92d48f0}, {0x1aee3f4, 0xe5d400f8}, {0x1aef43c, 0xe92d4830}, {0xa41ea8, 0xe92d4830}, {0xd025cc, 0xe5900018}, {0x2030464, 0xe0827103}, {0x2030468, 0xe5d7300c}};
enum { kNone, kFedPlant, kPad, kPadType, kPadName, kEnded, kThrower, kThrown, kBitten, kGiven, kAsked, kTakes, kBurstA, kBurstB, kInHand };
struct Hook { std::uint32_t va; int reg; bool answers; };
constexpr Hook kHooks[] = {{0, 0, false}, {0x1ae7884, 0, false}, {0x14042f0, 1, false}, {0x14043e0, 1, true}, {0x140481c, 3, true}, {0x1aef078, 0, false}, {0x1458eac, 7, false}, {0x1458ee8, 5, true}, {0x15085b8, 0, true},
                          {0x1ae7890, 0, true}, {0xa9eea0, 0, false}, {0xa9eeac, 0, true}, {0x14f9524, 4, false}, {0x15eee5c, 4, false}, {0x105dc18, 0, false}};
constexpr std::uint32_t kPlantTable = 0x2979b18, kPlantCell = 0x98, kPlantType = 0xe0, kTypeName = 4, kCellPlants = 0x70;
constexpr std::uint32_t kAppVa = 0x2a34944, kAppBoard = 0x5c4, kPlanterVa = 0x29fe59c, kNewVa = 0x2896d80;
constexpr std::uint32_t kCellVa = 0xcc9800, kFeedableVa = 0x1bdf4e0, kCanFeedVa = 0x1bdee30, kFeedVa = 0x1bdefe0;
constexpr std::uint32_t kPutNamedVa = 0xcca97c, kRemoveVa = 0xb7f0a0, kGatlingTable = 0x295590c, kPeas = 0x40;
constexpr std::uint32_t kComponent = 0x64, kFlags = 0x24, kState = 0x7c, kInFood = 0xf8, kLevel = 0xfc, kMastery = 0x100, kLayer = 0x110, kItself = 8, kHealth = 0x84, kWhole = 0x88;
constexpr std::uint32_t kThrowVa = 0x1458e20, kMayPlantVa = 0xcc9df8, kMineTable = 0x2929a10;
constexpr std::uint32_t kAddZombieVa = 0xe2a3bc, kSideVa = 0x186a528, kTeamVa = 0x106cecc, kPutVa = 0x7e2d94, kGiveVa = 0x106f114, kThingX = 0x14;
constexpr std::uint32_t kBoardZombies = 0x3a0, kZombieHitpoints = 0x100, kZombieMowed = 0x321, kMoveSlot = 0x34, kTakeDamageVa = 0x106fb44;
constexpr float kWaterY = 222.0f + 76.0f * 2.0f, kWaterGap = 24.0f, kFarX = 900.0f;
constexpr std::uint32_t kStartFoodVa = 0x1aee3d0, kCanEatVa = 0x1aef43c, kDrawnVa = 0xa41ea8, kNothingVa = 0xa9eeb0, kGivesFood = 0xac;
constexpr std::uint32_t kAnimation = 0x18, kSprite = 0x48, kFrame = 8, kFrames = 0x14, kFirstFrame = 0x10, kEndFrame = 0x14, kFrameSize = 28, kStops = 0xc;
/* Our words in the game's memory: nothing at all, which is also an empty text, then a cell, a place
 * and a component that does nothing with its food, with its table. */
constexpr std::uint32_t kRoomCell = 0x80, kRoomPlace = 0x90, kRoomNobody = 0xa0, kRoomTable = 0xa8;
/* Its name, a short text of the game's, for the pot its food plants (0x140481c): the game's own there says "lilypad". */
constexpr std::uint32_t kRoomName = kRoomTable + kGivesFood + 4, kRoom = kRoomName + 24;
constexpr char kPotName[] = "classic_flowerpot";
constexpr int kRows = 5, kColumns = 9;
constexpr int kHandLasts = 3;
constexpr int kPadWait = 20, kChomperWait = 200;     /* frames: the chomper pulls, eats and swallows first */

struct After { std::string become, brings; int peas = 0, health = 0, waits = 0, goes = 0, rushes = 0, tide = 0; bool now = false; };
std::map<std::string, After> g_after;                /* by plant, without its "classic_" */
std::vector<std::uint32_t> g_ended;                  /* plants whose food has ended since the last frame */
std::uint32_t g_new = 0;
bool g_loaded = false;
struct Watched { std::uint64_t itself; int frames; bool eating; };
std::map<std::uint32_t, Watched> g_watched;          /* fed plants whose food is not over yet */
constexpr int kWatchFrames = 7200;                   /* two minutes: the longest food takes twenty seconds */
struct Waiting { int cell, frames; bool on_pad; };
struct Fed { std::uint32_t plant; bool ours; };
std::vector<Fed> g_fed;                              /* plants fed since the last frame, and whether we did it */
std::map<std::uint32_t, std::vector<int>> g_mines;   /* the cells a fed potato mine has yet to fill */
std::vector<std::uint32_t> g_throwing;               /* those that began in this frame */
struct Hypno { std::uint64_t itself; int row; float x; bool fed; std::uint32_t gargantuar; };
struct Summon { int row; float x; int frames; };
std::map<std::uint32_t, Hypno> g_hypno;              /* our hypno-shrooms on the lawn: fed ones already brought their gargantuar */
std::uint32_t g_damage = 0;                          /* guest buffer for a DamageInfo (32 bytes: +0x10 amount, +0x18 flags) */
std::vector<Hypno> g_dancers;                        /* those eaten without food: their dancing zombie still has to come out */
std::vector<Summon> g_summon;                        /* its backup dancers, each at its frame */
int g_look = 0;                                      /* frames since our hypno-shrooms were last looked for */
constexpr int kLookFrames = 12, kAround = 5, kRightmost = 860, kFirstBackup = 12;   /* frames between backups: a fifth of a second each */
std::set<std::uint64_t> g_hard;                      /* the ones that already have their health for good */
std::vector<std::uint32_t> g_bursting;               /* components about to burst, seen since the last frame */
std::set<std::uint32_t> g_open;                      /* plants about to burst that still take their food */
int g_hand = 0;                                      /* frames since the plant food was in the player's hand, down to 0 */
std::uint32_t g_room = 0, g_thrower = 0, g_asked = 0;
std::vector<Waiting> g_waiting;
std::uint32_t g_pad = 0, g_cell = 0, g_ref = 0;
bool g_feeding = false, g_pot = false;               /* the pad being fed is the first game's pot, not PvZ 2's lily pad */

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
    const std::uint32_t store = (call(0x1fb34b4, g_ref) & 0xffu) == 0 ? call(0x1fc9a7c, all, call(0x1fb33b8, g_ref)) : 0;
    if (store != 0) found = call(0x1fc6bf4, store, g_ref);
    call(0x1fb3384, g_ref);
    return found;
}

/* "chomper" for a plant of the first game, "" for any other. */
std::string kind_of(std::uint32_t plant) {
    const std::uint32_t type = object_of(plant + kPlantType), text = type + kTypeName;
    std::uint8_t head = 0;
    if (type == 0 || !read(text, &head, 1)) {
        static bool told = false;
        if (!told) {
            told = true;
            std::printf("pvz2: [food] a plant without a type; its Plant Food stays as PvZ 2's\n");
            pvz2_event_log_printf("MODS", "first_food", "result=NO_TYPE plant=%08x", plant);
        }
        return "";
    }
    const std::uint32_t length = (head & 1) != 0 ? word(text + 4) : head >> 1u, from = (head & 1) != 0 ? word(text + 8) : text + 1;
    char name[48] = {};
    if (length < 9 || length >= sizeof(name) || !read(from, name, length) || std::strncmp(name, "classic_", 8) != 0) return "";
    return name + 8;
}

/* The zombies on the board (port of level_tools::zombies). */
std::vector<std::uint32_t> zombies(std::uint32_t board) {
    std::vector<std::uint32_t> out;
    const std::uint32_t a = word(board + kBoardZombies), b = word(board + kBoardZombies + 4);
    if (a == 0 || b < a || (b - a) > 1024u) return out;
    for (std::uint32_t ref = a; ref < b; ref += 4)
        if (std::uint32_t z = word(ref); z != 0) out.push_back(z);
    return out;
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

bool room() {
    if (g_room != 0) return true;
    const std::uint8_t nothing[kRoom] = {};
    std::uint8_t name[24] = {};
    name[0] = (std::uint8_t)((sizeof(kPotName) - 1) << 1);
    std::memcpy(name + 1, kPotName, sizeof(kPotName));
    const std::uint32_t at = call(kNewVa, kRoom), table = at + kRoomTable, does = so() + kNothingVa;
    if (at != 0 && write(at, nothing, kRoom) && write(at + kRoomNobody, &table, 4) && write(table + kGivesFood, &does, 4)
        && write(at + kRoomName, name, sizeof(name))) g_room = at;
    return g_room != 0;
}

bool may_plant(std::uint32_t plant, int cell) {
    const std::int32_t at[2] = {cell % kColumns, cell / kColumns};
    const std::uint32_t planter = word(so() + kPlanterVa), args[4] = {planter, g_room + kRoomCell, plant + kPlantType, word(plant + kLevel)};
    return planter != 0 && write(g_room + kRoomCell, at, sizeof(at)) && (pvz2native::call_guest_between_frames_n(so() + kMayPlantVa, args, 4) & 0xffu) != 0;
}

/* A zombie of the first game, on the plants' side, at x of this row. */
std::uint32_t bring_in(const char *name, int row, float x) {
    const std::uint32_t board = word(word(so() + kAppVa) + kAppBoard), type = pvz2_first_boss_type_named(name);
    const std::uint32_t add[6] = {board, type, (std::uint32_t)row, (std::uint32_t)-5, 2, (std::uint32_t)-1};
    const std::uint32_t zombie = type != 0 && g_room != 0 ? pvz2native::call_guest_between_frames_n(so() + kAddZombieVa, add, 6) : 0;
    float place[3] = {};
    const bool there = zombie != 0 && read(zombie + kThingX, place, sizeof(place));
    if (there) {
        place[0] = x;
        call(kSideVa, zombie, 1);
        call(kTeamVa, zombie, 1);
        write(g_room + kRoomPlace, place, sizeof(place));
        call(kPutVa, zombie, g_room + kRoomPlace);
        for (std::uint32_t what : {0x17u, 0x19u}) {
            const std::uint32_t give[6] = {zombie, what, 0x7f7fffffu, 0, 0, g_room};
            pvz2native::call_guest_between_frames_n(so() + kGiveVa, give, 6);
        }
    }
    return there ? zombie : 0;
}

/* A zombie of the first game, on the plants' side, where the plant is. */
std::uint32_t bring(const char *name, std::uint32_t plant, int row) {
    float x = 0;
    read(plant + kThingX, &x, 4);
    const std::uint32_t zombie = bring_in(name, row, x + 20);
    pvz2_event_log_printf("MODS", "first_food", "brings=%s row=%d x=%d done=%d", name, row, (int)x, zombie != 0 ? 1 : 0);
    return zombie;
}

/* Our hypno-shrooms on the lawn, found as the game finds a plant behind a reference. */
void look_at_hypnos() {
    std::set<std::uint32_t> seen;
    for (int cell = 0; cell < kRows * kColumns; ++cell) {
        const std::uint32_t plants = plants_at(cell);
        if (plants == 0) continue;
        const std::uint32_t from = word(plants + kCellPlants), to = word(plants + kCellPlants + 4);
        if (from == 0 || to < from || to - from > 64u) continue;
        for (std::uint32_t ref = from; ref < to; ref += 8) {
            const std::uint32_t plant = object_of(ref);
            if (plant == 0 || kind_of(plant) != "hypnoshroom") continue;
            seen.insert(plant);
            if (g_hypno.count(plant) != 0) continue;
            std::uint64_t itself = 0;
            float x = 0;
            if (read(plant + kItself, &itself, 8) && read(plant + kThingX, &x, 4)) g_hypno[plant] = Hypno{itself, cell / kColumns, x, false, 0};
        }
    }
    for (auto it = g_hypno.begin(); it != g_hypno.end();)
        it = seen.count(it->first) == 0 ? g_hypno.erase(it) : std::next(it);
}

/* The dancing zombie and its backup dancers come out where the hypno-shroom was eaten. */
void answer_the_hypno(const Hypno &h) {
    const std::uint32_t dancer = bring_in("classic_dancer", h.row, h.x + 20);
    static const int around[][2] = {{0, 110}, {-1, 30}, {1, 30}, {0, 210}, {-1, 130}, {1, 130}, {0, 320}, {-1, 230}, {1, 230}, {0, 430}};
    int put = 0;
    for (const auto &near : around) {
        const int row = h.row + near[0];
        if (put >= kAround) break;
        if (row < 0 || row >= kRows || h.x + near[1] > kRightmost) continue;
        g_summon.push_back(Summon{row, h.x + near[1], kFirstBackup * (put + 1)});
        ++put;
    }
    pvz2_event_log_printf("MODS", "first_food", "dancer row=%d x=%d done=%d around=%d", h.row, (int)h.x, dancer != 0 ? 1 : 0, put);
}

/* The rest of the cells around a potato mine that has begun to throw. */
void fill_around(std::uint32_t plant) {
    const auto it = g_mines.find(plant);
    if (it == g_mines.end()) return;
    const std::vector<int> cells = it->second;
    g_mines.erase(it);
    const std::uint32_t component = word(plant + kComponent);
    if (word(plant) != so() + kPlantTable || word(component) != so() + kMineTable) return;
    int thrown = 0;
    for (int cell : cells) {
        if (!may_plant(plant, cell)) continue;       /* it leaves the cell written */
        call(kThrowVa, component, g_room + kRoomCell);
        ++thrown;
    }
    pvz2_event_log_printf("MODS", "first_food", "plant=potatomine around=%d", thrown);
}

/* The plant leaves its place to a better one, a type no list shows. */
void turn(std::uint32_t plant, const std::string &kind, const std::string &name, int row, int column) {
    const std::uint32_t planter = word(so() + kPlanterVa);
    if (name.empty() || planter == 0) return;
    if (g_new == 0) g_new = call(kNewVa, 96);        /* the name (12), its letters (from 16) and the orders (from 64) */
    const std::uint32_t text[3] = {48 | 1, (std::uint32_t)name.size(), g_new + 16};
    const std::uint32_t orders[6] = {0, 0, word(plant + kLevel), word(plant + kMastery), 0, 0}, layer = word(plant + kLayer), none = 4;
    if (g_new == 0 || !write(g_new, text, sizeof(text)) || !write(g_new + 16, name.c_str(), (std::uint32_t)name.size() + 1) || !write(g_new + 64, orders, sizeof(orders))) return;
    write(plant + kLayer, &none, 4);
    const std::uint32_t put[5] = {planter, (std::uint32_t)column, (std::uint32_t)row, g_new, g_new + 64};
    const std::uint32_t better = pvz2native::call_guest_between_frames_n(so() + kPutNamedVa, put, 5);
    if (better != 0) call(kRemoveVa, plant);
    else write(plant + kLayer, &layer, 4);
    pvz2_event_log_printf("MODS", "first_food", "after plant=%s row=%d column=%d level=%d become=%s done=%d", kind.c_str(), row, column, (int)orders[2], name.c_str(), better != 0 ? 1 : 0);
}

/* Those about to burst: who can still be fed, who holds its breath and who goes off. */
void burst() {
    std::vector<std::uint32_t> now;
    now.swap(g_bursting);
    const std::set<std::uint32_t> before = g_open;
    std::set<std::uint32_t> seen;
    g_open.clear();
    const bool in_hand = g_hand > 0;
    if (g_hand > 0) --g_hand;
    for (std::uint32_t component : now) {
        const std::uint32_t plant = word(component + 4);
        std::uint8_t flags = 4;
        if (word(plant) != so() + kPlantTable || !seen.insert(plant).second || !read(plant + kFlags, &flags, 1) || (flags & 4) != 0 || word(plant + kState) == 3) continue;
        const std::string kind = kind_of(plant);
        const auto it = g_after.find(kind);
        if (it == g_after.end() || (it->second.waits == 0 && it->second.rushes == 0) || !room()) continue;
        const After &a = it->second;
        const std::uint32_t sprite = word(word(call(kDrawnVa, plant) + kAnimation) + kSprite), frames = word(sprite + kFrames), first = word(frames + kFirstFrame);
        const int count = (int)((word(frames + kEndFrame) - first) / kFrameSize);
        float frame = -1;
        if (sprite == 0 || first == 0 || !read(sprite + kFrame, &frame, 4) || !(frame >= 0) || frame >= (float)count || count > 2000) continue;
        int last = (int)frame;
        std::uint8_t stops = 0;
        while (last < count && read(first + (std::uint32_t)last * kFrameSize + kStops, &stops, 1) && stops == 0) ++last;
        if (stops == 0) continue;
        const int left = last - (int)frame, to = a.rushes > 0 ? a.rushes : a.goes;
        const bool go = a.rushes > 0 ? left > to : left > to && left <= a.waits && !in_hand;
        if (go) {
            const float there = (float)(last - to);
            write(sprite + kFrame, &there, 4);
            pvz2_event_log_printf("MODS", "first_food", "goes off plant=%s left=%d", kind.c_str(), left);
        } else if (a.rushes == 0 && left > to) {
            g_open.insert(plant);
            if (before.count(plant) == 0) pvz2_event_log_printf("MODS", "first_food", "about to burst plant=%s left=%d can=%d", kind.c_str(), left, (int)(call(kCanEatVa, plant) & 0xffu));
        }
    }
}

/* As many times its health, once and for all, and whole again. */
void toughen(std::uint32_t plant, const std::string &kind, int times, int row, int column) {
    std::uint64_t itself = 0;
    float whole = 0;
    if (times <= 1 || !read(plant + kItself, &itself, 8) || !read(plant + kWhole, &whole, 4) || !(whole > 0)) return;
    if (g_hard.insert(itself).second) whole *= (float)times;
    write(plant + kWhole, &whole, 4);
    write(plant + kHealth, &whole, 4);
    pvz2_event_log_printf("MODS", "first_food", "after plant=%s row=%d column=%d health=%d", kind.c_str(), row, column, (int)whole);
}

/* The sea-shroom's tide: the zombies of the water lane go back. */
void tide_back(int how) {
    const std::uint32_t board = word(word(so() + kAppVa) + kAppBoard);
    std::uint32_t list[2] = {};
    if (board == 0 || !room() || !read(board + kBoardZombies, list, sizeof(list)) || list[1] < list[0] || ((list[1] - list[0]) & 3u) != 0 || list[1] - list[0] > 4096u) return;
    int moved = 0;
    for (std::uint32_t at = list[0]; at < list[1]; at += 4) {
        const std::uint32_t zombie = word(at);
        float place[3] = {}, health = 0;
        std::uint8_t mowed = 0;
        if (zombie == 0 || !read(zombie + kThingX, place, sizeof(place)) || !read(zombie + kZombieHitpoints, &health, 4) || !(health > 0) || !read(zombie + kZombieMowed, &mowed, 1) || mowed != 0) continue;
        const float dy = place[1] - kWaterY;
        if (dy < -kWaterGap || dy > kWaterGap || place[0] < 90.f || place[0] >= kFarX) continue;
        const std::uint32_t table = word(zombie), move = table == 0 ? 0 : word(table + kMoveSlot);
        if (move < so() || !in_memory(move, 4)) continue;
        place[0] += (float)how;
        if (place[0] > kFarX) place[0] = kFarX;
        if (!write(g_room + kRoomPlace, place, sizeof(place))) continue;
        const std::uint32_t args[2] = {zombie, g_room + kRoomPlace};
        pvz2native::call_guest_between_frames_n(move, args, 2);
        ++moved;
    }
    pvz2_event_log_printf("MODS", "first_food", "tide=%d moved=%d", how, moved);
}

/* A plant has just been given Plant Food, by us or not: what it does, who else gets some, and when. */
void fed(std::uint32_t plant, bool ours, std::vector<int> &done) {
    g_mines.erase(plant);                            /* another plant may have had its place in memory */
    g_hypno.erase(plant);
    std::int32_t at[2] = {};                         /* row, column */
    if (word(plant) != so() + kPlantTable || !read(plant + kPlantCell, at, sizeof(at))) return;
    const int row = at[0], column = at[1], cell = row * kColumns + column;
    if (row < 0 || row >= kRows || column < 0 || column >= kColumns) return;
    const std::string kind = kind_of(plant);
    if (kind.empty()) return;
    if (g_open.erase(plant) != 0) {                  /* about to burst: there is no time for an animation */
        const auto better = g_after.find(kind);
        call(kStartFoodVa, plant);                   /* its light and its sound */
        if (better != g_after.end()) turn(plant, kind, better->second.become, row, column);
        return;
    }
    if (kind == "potatomine" && room()) {
        std::vector<int> cells;
        for (int r = row - 1; r <= row + 1; ++r)
            for (int c = column - 1; c <= column + 1; ++c)
                if (r >= 0 && r < kRows && c >= 0 && c < kColumns && r * kColumns + c != cell && may_plant(plant, r * kColumns + c)) cells.push_back(r * kColumns + c);
        if (!cells.empty()) g_mines[plant] = cells;
        pvz2_event_log_printf("MODS", "first_food", "plant=potatomine row=%d column=%d free=%d", row, column, (int)cells.size());
    }
    const auto after = g_after.find(kind);
    if (after != g_after.end() && after->second.tide > 0) tide_back(after->second.tide);
    if (after != g_after.end() && !after->second.brings.empty() && room()) {
        if (kind == "hypnoshroom") {                /* its gargantuar comes now, so the one who bites it brings nothing */
            std::uint64_t itself = 0;
            float x = 0;
            read(plant + kItself, &itself, 8);
            read(plant + kThingX, &x, 4);
            const std::uint32_t gz = bring(after->second.brings.c_str(), plant, row);
            g_hypno[plant] = Hypno{itself, row, x, true, gz};
            pvz2_event_log_printf("MODS", "first_food", "hypno gargantuar=%u row=%d", gz, row);
        } else {
            bring(after->second.brings.c_str(), plant, row);
        }
    }
    if (after != g_after.end() && after->second.now) {
        toughen(plant, kind, after->second.health, row, column);
        turn(plant, kind, after->second.become, row, column);
    } else if (after != g_after.end() && after->second.waits == 0 && (after->second.health > 1 || after->second.peas > 0 || !after->second.become.empty())) {
        Watched w{0, 0, false};
        if (read(plant + kItself, &w.itself, 8)) g_watched[plant] = w;
    }
    if (ours) return;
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

void load() {
    if (g_loaded) return;
    g_loaded = true;
    if (pvz2_config()->hotpackage_overlay_dir[0] == '\0') return;
    std::ifstream in(std::string(pvz2_config()->hotpackage_overlay_dir) + "/textures/food.txt");
    std::string line;
    if (!in) return;                                 /* no world of ours */
    while (std::getline(in, line)) {
        std::istringstream s(line);
        std::string plant, what, value;
        if (!(s >> plant >> what >> value) || plant.compare(0, 8, "classic_") != 0) continue;
        After &a = g_after[plant.substr(8)];
        if (what == "become" && value.size() < 48) a.become = value;
        if (what == "peas") a.peas = std::atoi(value.c_str());
        if (what == "health") a.health = std::atoi(value.c_str());
        if (what == "brings") a.brings = value;
        if (what == "tide") a.tide = std::atoi(value.c_str());
        if (what == "now") a.now = value == "1";
        if (what == "rushes") a.rushes = std::atoi(value.c_str());
        if (what == "waits") {
            a.waits = std::atoi(value.c_str());
            s >> a.goes;
        }
    }
}

/* Its Plant Food is over: what it stays like. */
void ended(std::uint32_t plant) {
    std::int32_t at[2] = {};                         /* row, column */
    std::uint8_t food = 1, flags = 4;
    if (word(plant) != so() + kPlantTable || !read(plant + kPlantCell, at, sizeof(at)) || !read(plant + kInFood, &food, 1) || !read(plant + kFlags, &flags, 1)) return;
    if (food != 0 || (flags & 4) != 0 || word(plant + kState) == 3 || at[0] < 0 || at[0] >= kRows || at[1] < 0 || at[1] >= kColumns) return;
    const std::string kind = kind_of(plant);
    const auto it = g_after.find(kind);
    if (it == g_after.end() || it->second.waits > 0) return;
    const std::uint32_t component = word(plant + kComponent);
    if (it->second.peas > 0 && word(component) == so() + kGatlingTable) {
        const std::int32_t peas = it->second.peas;
        write(component + kPeas, &peas, 4);
        pvz2_event_log_printf("MODS", "first_food", "after plant=%s row=%d column=%d peas=%d", kind.c_str(), at[0], at[1], peas);
    }
    toughen(plant, kind, it->second.health, at[0], at[1]);
    turn(plant, kind, it->second.become, at[0], at[1]);
}

/* The fed ones, one by one, until their food is over. */
void watch() {
    std::vector<std::uint32_t> over;
    for (auto it = g_watched.begin(); it != g_watched.end();) {
        const std::uint32_t plant = it->first;
        std::uint64_t itself = 0;
        std::uint8_t food = 0;
        const bool same = word(plant) == so() + kPlantTable && read(plant + kItself, &itself, 8) && itself == it->second.itself && read(plant + kInFood, &food, 1);
        if (food != 0) it->second.eating = true;
        const bool late = same && ++it->second.frames >= kWatchFrames;
        if (late) pvz2_event_log_printf("MODS", "first_food", "result=NO_END plant=%s eating=%d state=%d", kind_of(plant).c_str(), (int)food, (int)word(plant + kState));
        if (same && food == 0 && it->second.eating) over.push_back(plant);
        it = !same || late || (food == 0 && it->second.eating) ? g_watched.erase(it) : std::next(it);
    }
    for (std::uint32_t plant : over) ended(plant);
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
    if (hook == kFedPlant && g_fed.size() < 64) g_fed.push_back(Fed{value, g_feeding});
    if (hook == kEnded && g_ended.size() < 64) g_ended.push_back(value);
    if (hook == kPad) {
        g_pad = value;
        g_pot = false;
    }
    if (hook == kThrower) g_thrower = value;
    if (hook == kThrown) {
        const auto it = g_mines.find(g_thrower);     /* gone by the time we throw the rest ourselves */
        if (it != g_mines.end() && !it->second.empty()) {
            const std::int32_t at[2] = {it->second.front() % kColumns, it->second.front() / kColumns};
            it->second.erase(it->second.begin());
            if (write(g_room + kRoomCell, at, sizeof(at))) answer = g_room + kRoomCell;
            g_throwing.push_back(g_thrower);
        }
    }
    if (hook == kBitten) {
        const auto it = g_hypno.find(value);
        if (it != g_hypno.end()) {
            std::uint64_t itself = 0;
            const bool same = read(value + kItself, &itself, 8) && itself == it->second.itself;
            if (g_room != 0) answer = g_room;        /* only hypnotised: PvZ 2's gargantuar of the food does not come */
            if (same && !it->second.fed && g_dancers.size() < 8) g_dancers.push_back(it->second);
            g_hypno.erase(it);
        }
    }
    if (hook == kGiven && g_room != 0 && g_open.count(word(value + 4)) != 0) answer = g_room + kRoomNobody;
    if (hook == kAsked) g_asked = value;
    if (hook == kTakes && !g_open.empty() && g_open.count(word(g_asked + 4)) != 0) answer = 1;
    if ((hook == kBurstA || hook == kBurstB) && g_bursting.size() < 64) g_bursting.push_back(value);
    if (hook == kInHand) g_hand = kHandLasts;
    if (hook == kPadType && word(g_pad) == so() + kPlantTable) {
        answer = g_pad + kPlantType;
        std::uint64_t theirs = 0, ours = 0;                  /* its own type against the lily pad the nutrient names */
        g_pot = read(value, &theirs, 8) && read(g_pad + kPlantType, &ours, 8) && theirs != ours;
    }
    if (hook == kPadName && g_pot && g_room != 0) answer = g_room + kRoomName;
    write(sp - 4, &answer, 4);
}

extern "C" void pvz2_first_food_tick(void) {
    if (g_room == 0 && supported() && word(word(so() + kAppVa) + kAppBoard) != 0) room();   /* the pot's name, ready before its food */
    if (!supported() || word(word(so() + kAppVa) + kAppBoard) == 0) {
        g_fed.clear();
        g_waiting.clear();
        g_watched.clear();
        g_ended.clear();
        g_throwing.clear();
        g_mines.clear();
        g_hypno.clear();
        g_dancers.clear();
        g_summon.clear();
        g_look = 0;
        g_hard.clear();
        g_bursting.clear();
        g_open.clear();
        g_hand = 0;
        return;
    }
    if (++g_look >= kLookFrames) {                   /* what eats a hypno-shroom may be any zombie: they are looked for before it does */
        g_look = 0;
        look_at_hypnos();
    }
    if (g_dancers.empty() && g_summon.empty() && g_fed.empty() && g_waiting.empty() && g_watched.empty() && g_ended.empty() && g_throwing.empty() && g_mines.empty() && g_hard.empty() && g_bursting.empty() && g_open.empty() && g_hand == 0 && g_hypno.empty()) return;
    load();
    /* Gargantua damage: the binary does not make a zombie on the plants' side damage other zombies,
       so the host applies TakeDamage to enemy zombies near each fed hypno-shroom's gargantuar. */
    if (g_damage == 0) g_damage = pvz2native::call_guest_between_frames(so() + 0x2896d80, 32, 0);
    if (g_damage != 0) {
        const std::uint32_t board = word(word(so() + kAppVa) + kAppBoard);
        for (const auto &kv : g_hypno) {
            const Hypno &h = kv.second;
            if (!h.fed || h.gargantuar == 0) continue;
            float ghp = 0;
            if (!read(h.gargantuar + kZombieHitpoints, &ghp, 4) || ghp <= 0.0f) continue;
            float gx = h.x;
            read(h.gargantuar + kThingX, &gx, 4);
            int damaged = 0;
            for (const std::uint32_t z : zombies(board)) {
                if (z == h.gargantuar) continue;
                float zhp = 0;
                if (!read(z + kZombieHitpoints, &zhp, 4) || zhp <= 0.0f) continue;
                std::uint8_t mowed = 0;
                if (read(z + kZombieMowed, &mowed, 1) && mowed != 0) continue;
                const std::string cn = pvz2_guest_class_name(z);
                if (cn.find("Dancer") != std::string::npos || cn.find("dancer") != std::string::npos) continue;
                if (cn.find("Gargantuar") != std::string::npos || cn.find("gargantuar") != std::string::npos) continue;
                float zx = 0;
                if (!read(z + kThingX, &zx, 4)) continue;
                if (std::fabs(zx - gx) > 250.0f) continue;
                /* build DamageInfo: amount at +0x10, flags at +0x18 (flag 1 = past armour) */
                std::uint8_t zero[32] = {};
                write(g_damage, zero, 32);
                float amount = 25.0f;
                std::uint32_t flags = 1;
                write(g_damage + 0x10, &amount, 4);
                write(g_damage + 0x18, &flags, 4);
                const std::uint32_t args[2] = {h.gargantuar, g_damage};
                pvz2native::call_guest_between_frames_n(so() + kTakeDamageVa, args, 2);
                ++damaged;
                if (damaged >= 1) break;   /* one zombie per tick to spread damage */
            }
            if (damaged > 0)
                pvz2_event_log_printf("MODS", "first_food", "gargantuar=%u damaged=%d", h.gargantuar, damaged);
        }
    }
    std::vector<Hypno> dancers;
    dancers.swap(g_dancers);
    for (const Hypno &h : dancers) answer_the_hypno(h);
    for (std::size_t i = 0; i < g_summon.size();) {
        if (--g_summon[i].frames > 0) {
            ++i;
            continue;
        }
        const Summon s = g_summon[i];
        g_summon.erase(g_summon.begin() + (std::ptrdiff_t)i);
        const std::uint32_t zombie = bring_in("classic_backupdancer", s.row, s.x);
        pvz2_event_log_printf("MODS", "first_food", "backup row=%d x=%d done=%d", s.row, (int)s.x, zombie != 0 ? 1 : 0);
    }
    std::vector<std::uint32_t> over;
    over.swap(g_ended);
    for (std::uint32_t plant : over) {
        g_watched.erase(plant);
        ended(plant);
    }
    watch();
    std::vector<std::uint32_t> throwing;
    throwing.swap(g_throwing);
    for (std::uint32_t plant : throwing) fill_around(plant);
    std::vector<Fed> now;
    std::vector<int> done;
    now.swap(g_fed);
    for (const Fed &f : now) fed(f.plant, f.ours, done);
    burst();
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
