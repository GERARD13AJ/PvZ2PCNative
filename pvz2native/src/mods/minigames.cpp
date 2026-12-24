/* SPDX-License-Identifier: MIT */
/* See minigames.h. Read from libPVZ2.so 13.5.2 (versionCode 1064, ARM32), refused for any other:
 *  - The game goes through states; the manager is at 0x2a0ba48, +0xa24 the state now, +0xa8c the one
 *    to go back to. 26 is the mode screen, 23 the arcade menu, 0x110faa4(manager) says if it is changing.
 *  - 0x1110478(manager, text*, fade, fade) goes to the arcade menu. The game itself comes back there
 *    after a level of its arcade list, but nothing opens it any more. Its way back is the world map.
 *  - 0x11bd0a8 is the end of the mode screen's setting up (r4 the screen). 0xb192cc(screen, name, id,
 *    0, 0) tells it to listen to a button; 0x11bc80c(listener, id) hears it, and only minds 0 to 3.
 *  - The hammer of the whack level has four pictures, by how worn it is, that 13.5.2 no longer ships:
 *    it showed the pink square of a missing one. It gets the Hammer-uit's packet, by its name.
 *  - 0x1249070 gives the menu the first mode of the list (config+0x1c, 0x68 each, its name first). */
#include <pvz2native/mods/minigames.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include <pvz2native/dependencies/dependency.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/game/symbols.h>

#include "../runtime/runtime_internal.h"

namespace {

constexpr const char *kVersion = "13.5.2-row-arm32";
constexpr std::uint32_t kShownVa = 0x11bd0a8, kHeardVa = 0x11bc80c, kModeVa = 0x1249070;
constexpr std::uint32_t kListenVa = 0xb192cc, kOpenVa = 0x1110478, kChangingVa = 0x110faa4;
struct Fingerprint { std::uint32_t va, words[6]; };
constexpr Fingerprint kCode[] = {
    {kModeVa - 4, {0xe595101c, 0xe28600b4, 0xeb001b94, 0xe1a00004, 0xe1a01006, 0xeb00003e}},
    {kShownVa - 4, {0xeb0000e5, 0xe51b0014, 0xe59f1060, 0xe08f1001, 0xe5911000, 0xe5911000}},
    {kHeardVa, {0xe92d4830, 0xe28db008, 0xe1a05001, 0xe1a04000, 0xebfdc3f6, 0xebfd4c9f}},
    {kListenVa, {0xe92d4bf0, 0xe28db018, 0xe24dd010, 0xe1a05000, 0xe59f016c, 0xe3510000}},
    {kOpenVa, {0xe92d48f0, 0xe28db010, 0xe59f7098, 0xe1a04000, 0xe1a05003, 0xe1a06002}},
    {kChangingVa, {0xe92d4800, 0xe1a0b00d, 0xe590001c, 0xe8bd4800, 0xeadc6abf, 0xe92d4830}},
};
constexpr std::uint32_t kStatesVa = 0x2a0ba48, kNewVa = 0x2896d80;
constexpr std::uint32_t kStateNow = 0xa24, kStateBack = 0xa8c, kModeScreen = 26, kArcadeMenu = 23;
constexpr std::uint32_t kModes = 0x1c, kModeSize = 0x68, kButton = 7, kFade = 5;
constexpr char kName[] = "MinigamesButton", kAll[] = "minigames"; /* as in tools/minigames.py */
struct Picture { std::uint32_t va; const char *name; };
constexpr Picture kHammers[] = {{0x65f0dc, "IMAGE_UI_HUD_INGAME_WHACK_HAMMER_ICON"}, {0x646835, "IMAGE_UI_HUD_INGAME_WHACK_HAMMER_ICON_BROKEN"},
                                {0x637aa9, "IMAGE_UI_HUD_INGAME_WHACK_HAMMER_ICON_VERY_BROKEN"}, {0x67aaca, "IMAGE_UI_HUD_INGAME_WHACK_HAMMER_ICON_SUPER"}};
constexpr char kHammerUit[] = "IMAGE_UI_PACKETS_HAMMERUIT";
constexpr std::uint32_t kEmpty = 0x20, kBlock = 0x30;

std::uint32_t g_screen = 0, g_block = 0;
bool g_pressed = false, g_opened = false;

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

void say(const char *what, unsigned value) {
    std::printf("pvz2: [minigames] %s (%u)\n", what, value);
    std::fflush(stdout);
    pvz2_event_log_printf("MODS", "minigames", "what=%s value=%u", what, value);
}

bool supported() {
    static int known = -1;
    if (known >= 0) return known != 0;
    if (pvz2native::runtime::g_image == nullptr || pvz2native::sym().version == nullptr) return false;
    known = std::strcmp(pvz2native::sym().version, kVersion) == 0;
    for (const Fingerprint &f : kCode) {
        std::uint32_t words[6] = {};
        if (known && (!read(so() + f.va, words, sizeof(words)) || std::memcmp(words, f.words, sizeof(words)) != 0)) {
            std::printf("pvz2: [minigames] code at 0x%x differs; the minigame menu cannot be opened\n", f.va);
            known = 0;
        }
    }
    return known != 0;
}

/* Before any level, so before the game looks for them. */
void name_hammers() {
    static bool done = false;
    if (done || !supported()) return;
    done = true;
    unsigned named = 0;
    for (const Picture &p : kHammers) {
        std::string now(std::strlen(p.name) + 1, '\0');
        if (read(so() + p.va, now.data(), (std::uint32_t)now.size()) && std::strcmp(now.c_str(), p.name) == 0 &&
            write(so() + p.va, kHammerUit, sizeof(kHammerUit))) ++named;
    }
    say(named == 4 ? "HAMMER_PICTURES" : "HAMMER_PICTURES_DIFFER", named);
}

/* Two texts in the game's memory: the button's name and an empty one. */
bool block() {
    if (g_block != 0) return true;
    std::uint8_t clean[kBlock] = {};
    std::memcpy(clean, kName, sizeof(kName));
    g_block = pvz2native::call_guest_between_frames(so() + kNewVa, kBlock, 0);
    if (g_block != 0 && write(g_block, clean, kBlock)) return true;
    g_block = 0;
    return false;
}

} // namespace

extern "C" int pvz2_minigames_hook_at(unsigned va) {
    if (va != kShownVa && va != kHeardVa && va != kModeVa) return 0;
    if (!supported()) return 0;
    return va == kShownVa ? 1 : va == kHeardVa ? 2 : 3;
}

extern "C" void pvz2_minigames_on_hook(int hook, unsigned value) {
    if (hook == 1) g_screen = value;
    if (hook == 2 && value == kButton) g_pressed = true;
}

/* Ours has every pack. Without it (the game's own package) the menu stays as it was. */
extern "C" unsigned pvz2_minigames_mode(unsigned first, unsigned config) {
    const std::uint32_t end = u32(config + kModes + 4);
    std::uint32_t n = 0;
    for (std::uint32_t mode = first; mode != 0 && mode + kModeSize <= end && n < 64; mode += kModeSize, ++n) {
        char text[sizeof(kAll)] = {};      /* its short text: twice the length, and the letters */
        std::uint8_t twice = 0;
        if (read(mode, &twice, 1) && twice == 2 * (sizeof(kAll) - 1) && read(mode + 1, text, sizeof(kAll) - 1) && std::strcmp(text, kAll) == 0) {
            say("MENU_WITH_ALL_PACKS", n);
            return mode;
        }
    }
    say("NO_MODE_OF_OURS", n);
    return first;
}

extern "C" void pvz2_minigames_tick(void) {
    name_hammers();
    if (g_screen == 0 && !g_pressed && !g_opened) return;
    const std::uint32_t states = u32(so() + kStatesVa);
    if (g_screen != 0) {
        if (block()) {
            const std::uint32_t args[5] = {g_screen, g_block, kButton, 0, 0};
            pvz2native::call_guest_between_frames_n(so() + kListenVa, args, 5);
        }
        g_screen = 0;
    }
    if (g_pressed) {
        g_pressed = false;
        const std::uint32_t now = states != 0 ? u32(states + kStateNow) : 0;
        if (now == kModeScreen && block() && (pvz2native::call_guest_between_frames(so() + kChangingVa, states, 0) & 0xffu) == 0) {
            const std::uint32_t args[4] = {states, g_block + kEmpty, kFade, kFade};
            pvz2native::call_guest_between_frames_n(so() + kOpenVa, args, 4);
            g_opened = true;
            say("OPENING", now);
        } else {
            say("NOT_NOW", now);
        }
    }
    /* Closing the menu goes back to where it was opened, also after a level. */
    if (g_opened && states != 0 && u32(states + kStateNow) == kArcadeMenu && u32(states + kStateBack) != kModeScreen) {
        write(states + kStateBack, &kModeScreen, 4);
        say("BACK_TO_THE_MODE_SCREEN", kModeScreen);
    }
}
