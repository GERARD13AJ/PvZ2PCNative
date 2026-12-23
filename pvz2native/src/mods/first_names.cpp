/* SPDX-License-Identifier: MIT */
/* See first_names.h. Read from libPVZ2.so 13.5.2 (versionCode 1064, ARM32), refused for
 * any other. The game compares a std::string (libc++, 32 bits: size and a "long" bit,
 * size, text) with a plant's name in two steps, first the size and then the text, or in
 * one call to its operator==. "classic_" is taken off in each: the size loses eight, the
 * text starts eight later, and operator== gets a string of its own below the stack. */
#include <pvz2native/mods/first_names.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/game/symbols.h>

#include "../runtime/runtime_internal.h"

namespace {

constexpr const char *kVersion = "13.5.2-row-arm32";
constexpr char kPrefix[] = "classic_";
constexpr std::uint32_t kSkip = sizeof(kPrefix) - 1, kFar = 0x400;
enum Kind { kSize, kText, kString };
struct Site {
    std::uint32_t va, word;
    Kind kind;
    int object, offset, size;   /* registers and place of the string; only for kSize */
};
constexpr Site kSites[] = {
    {0x1ad8a74, 0xe350000b, kSize, 7, 4, 0},
    {0x0e2b180, 0xe3500007, kSize, 5, 4, 0},
    {0x147a55c, 0xe3500007, kSize, 5, 4, 0},
    {0x1721f84, 0xe3500007, kSize, 5, 4, 0},
    {0x172cbdc, 0xe3500007, kSize, 4, 4, 0},
    {0x0ca1ea8, 0xe3500007, kSize, 6, 4, 0},
    {0x1325514, 0xe3560007, kSize, 5, 4, 6},
    {0x0b03ed4, 0xe350000a, kSize, 5, 4, 0},
    {0x0e63174, 0xe1520000, kSize, 5, 4, 0},
    {0x0e69b88, 0xe1520001, kSize, 7, 4, 1},
    {0x0b27e40, 0xe3500009, kSize, 7, 4, 0},
    {0x0b27d8c, 0xe350000a, kSize, 7, 4, 0},
    {0x16e9ecc, 0xe350000a, kSize, 13, 0, 0},
    {0x16e9f6c, 0xe355000d, kSize, 13, 0, 5},
    {0x0ff0db4, 0xe1520000, kSize, 7, 4, 0},
    {0x0b76064, 0xe3500006, kSize, 5, 4, 0},
    {0x0f745d0, 0xe1520000, kSize, 5, 0, 0},
    {0x10a5d08, 0xe355000b, kSize, 6, 0, 5},
    {0x0fa73c0, 0xe1520000, kSize, 6, 4, 0},
    {0x0b7680c, 0xe3500007, kSize, 4, 4, 0},
    {0x0b76a20, 0xe3500007, kSize, 4, 4, 0},
    {0x16adaa0, 0xe351000d, kSize, 0, 0, 1},
    {0x1ad8a8c, 0xeb36f8e7, kText, 0, 0, 0},
    {0x0e2b1a0, 0xeb69af22, kText, 0, 0, 0},
    {0x147a57c, 0xeb50722b, kText, 0, 0, 0},
    {0x1721fa4, 0xeb45d3a1, kText, 0, 0, 0},
    {0x172cbfc, 0xeb45a88b, kText, 0, 0, 0},
    {0x0ca1ec8, 0xeb6fd3d8, kText, 0, 0, 0},
    {0x1325534, 0xeb55c63d, kText, 0, 0, 0},
    {0x0b03ef4, 0xeb764bcd, kText, 0, 0, 0},
    {0x0e63198, 0xeb68cf24, kText, 0, 0, 0},
    {0x0e69bac, 0xeb68b49f, kText, 0, 0, 0},
    {0x0b27e60, 0xeb75bbf2, kText, 0, 0, 0},
    {0x0b27dac, 0xeb75bc1f, kText, 0, 0, 0},
    {0x16e9f54, 0xeb46b3b5, kText, 0, 0, 0},
    {0x16e9f84, 0xeb46b3a9, kText, 0, 0, 0},
    {0x0ff0dd8, 0xeb629814, kText, 0, 0, 0},
    {0x0b76084, 0xeb748369, kText, 0, 0, 0},
    {0x0f745f4, 0xeb648a0d, kText, 0, 0, 0},
    {0x10a5d20, 0xeb5fc442, kText, 0, 0, 0},
    {0x0fa73e4, 0xeb63be91, kText, 0, 0, 0},
    {0x0b7682c, 0xeb74817f, kText, 0, 0, 0},
    {0x0b76a40, 0xeb7480fa, kText, 0, 0, 0},
    {0x16adab4, 0xeb47a4dd, kText, 0, 0, 0},
    {0x0fa76d4, 0xebe40965, kString, 0, 0, 0},
    {0x0ff6d3c, 0xebe2cbcb, kString, 0, 0, 0},
    {0x0ff6dcc, 0xebe2cba7, kString, 0, 0, 0},
};

std::uint8_t *at(std::uint32_t a) { return reinterpret_cast<std::uint8_t *>(pvz2native::runtime::g_image->mem) + a; }
bool in_memory(std::uint32_t a, std::uint32_t n) {
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    return img != nullptr && a >= 0x1000u && (std::uint64_t)a + n <= img->mem_size;
}
std::uint32_t word(std::uint32_t a) {
    std::uint32_t v = 0;
    std::memcpy(&v, at(a), 4);
    return v;
}
bool ours(std::uint32_t text) { return in_memory(text, kSkip) && std::memcmp(at(text), kPrefix, kSkip) == 0; }

bool supported() {
    static int known = -1;
    if (known >= 0) return known != 0;
    if (pvz2native::runtime::g_image == nullptr || pvz2native::sym().version == nullptr) return false;
    known = std::strcmp(pvz2native::sym().version, kVersion) == 0;
    for (const Site &s : kSites) {
        const std::uint32_t a = static_cast<std::uint32_t>(pvz2native::runtime::g_image->so_base) + s.va;
        const std::uint32_t v = in_memory(a, 4) ? word(a) : 0;
        if (known && v != s.word) {
            std::printf("pvz2: [names] code at 0x%x differs (%08x); the copied plants keep their names\n", s.va, v);
            known = 0;
        }
    }
    return known != 0;
}

} // namespace

extern "C" int pvz2_first_names_hook_at(unsigned va, int *object, int *out) {
    int hook = 0;
    for (const Site &s : kSites) {
        ++hook;
        if (s.va != va) continue;
        if (!supported()) return 0;
        *object = s.kind == kSize ? s.object : 0;
        *out = s.kind == kSize ? s.size : 0;
        return hook;
    }
    return 0;
}

extern "C" void pvz2_first_names_on_hook(int hook, unsigned object, unsigned value, unsigned sp) {
    const Site &s = kSites[hook - 1];
    if (s.kind == kText) {
        if (ours(value)) value += kSkip;
    } else {
        const std::uint32_t string = s.kind == kSize ? object + s.offset : value;
        if (in_memory(string, 12) && (*at(string) & 1) != 0 && ours(word(string + 8))) {
            const std::uint32_t size = word(string + 4), text = word(string + 8);
            if (s.kind == kSize) {
                if (value == size && size > kSkip) value -= kSkip;
            } else if (in_memory(sp - kFar, 12)) {
                const std::uint32_t bare[3] = {word(string), size - kSkip, text + kSkip};
                std::memcpy(at(sp - kFar), bare, sizeof(bare));
                value = sp - kFar;
            }
            static bool said[sizeof(kSites) / sizeof(kSites[0])] = {};
            if (!said[hook - 1]) {
                said[hook - 1] = true;
                pvz2_event_log_printf("MODS", "names", "%.*s asked at 0x%x", static_cast<int>(size < 64 ? size : 64),
                                      reinterpret_cast<const char *>(at(text)), s.va);
            }
        }
    }
    if (in_memory(sp - 4, 4)) std::memcpy(at(sp - 4), &value, 4);
}
