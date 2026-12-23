/* SPDX-License-Identifier: MIT */
/* See extra_world.h. The addresses were read from libPVZ2.so 13.5.2
 * (versionCode 1064, ARM32) and are refused for any other build.
 *
 * The world map draws the difficulty in one loop: [sp+0x18] is the world's
 * Difficulty, [sp+0x14] the number of places (never under 5) and r8 the place.
 * The filled chile comes from a static picture holder: name at +0xc, and at
 * +0x10 the id, looked up by the game from that name whenever it is 0. So for
 * our world the holder gets another name, and its own back after the loop. The
 * five places stay, like in every world: one filled and four silhouettes.
 *
 * Camera: the board is drawn, and touches are read, through a zoom at
 * Board+0x354 (1.2) around the point at +0x358/+0x35c, on top of the scroll at
 * +0x24. The first game's lawn pictures end nearer the house than PvZ 2's, so
 * in the levels the overlay names the zoom grows until the picture's own edge
 * is the screen's: nothing has to be stretched, and everything looks bigger. */
#include <pvz2native/mods/extra_world.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <glad/gl.h>
#include <zlib.h>

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#include <stb_image.h>

#include <pvz2native/config.h>
#include <pvz2native/dependencies/dependency.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/game/symbols.h>

#include "../runtime/runtime_internal.h"

namespace {

constexpr const char *kVersion = "13.5.2-row-arm32";
constexpr std::uint32_t kLoopVa = 0xd612f0;      /* top of the difficulty loop */
constexpr std::uint32_t kLoopEndVa = 0xd613c8;   /* after it, or without it */
constexpr std::uint32_t kLookUpVa = 0x751dc4;    /* the holder's id, from its name if 0 */
constexpr std::uint32_t kNewVa = 0x2896d80;      /* operator new */
constexpr std::uint32_t kChileHolderVa = 0x2a0ff80, kHolderName = 0xc, kHolderId = 0x10;
constexpr std::uint32_t kDifficulty = 0x18, kScorched = 6;
/* A leftover of the UI editor that no screen uses; the overlay repaints it. */
constexpr char kSparePicture[] = "IMAGE_UI_UNITYDEFAULTS_BORDER";
constexpr std::uint32_t kAppVa = 0x2a34944, kAppSize = 0x48, kAppBoard = 0x5c4, kBoardZoom = 0x354;
constexpr float kGameZoom = 1.2f;
/* In a 768 pixel high lawn picture: where its middle part starts, the first
 * column that is not made up, and the grid's top and height. */
constexpr float kMiddle = 278.f, kEdge = 268.f, kGridTop = 205.f, kGridHeight = 486.4f;
constexpr float kMaxZoom = 1.33f, kSpaceAbove = 0.545f;
struct Word { std::uint32_t va, value; };
constexpr Word kCode[] = {{0xd6134c, 0xe1500008}, {0xd612e8, 0xe1500008}, {kLookUpVa, 0xe92d4bf0},
                          {0x751dd8, 0xe2815010}, {0x751e00, 0xe594900c}};

struct Patch {
    int kind, w, h, x, y;
    std::uint32_t crc;
    std::string file;
    int iw = 0, ih = 0;
    std::vector<std::uint8_t> rgba;
};
std::vector<Patch> g_patches;
/* Atlases the game is still filling, piece after piece. */
struct Filling {
    GLint texture;
    int kind, w, h;
    unsigned format;
    std::uint32_t crc;
    std::size_t done;
};
std::vector<Filling> g_filling;
bool g_loaded = false, g_scorch_art = false;
struct Picture { std::uint32_t name, id[2]; }; /* as in the holder, from +0xc */
Picture g_red{}, g_black{};
bool g_swapped = false;
std::set<std::string> g_close_levels; /* levels/<name>.rton files of the overlay with a first game lawn */
std::atomic<bool> g_close{false};
int g_black_state = 0; /* 0 not made, 1 ready, -1 refused */

const pvz2_elf_image_t *image() { return pvz2native::runtime::g_image; }
bool read(std::uint32_t a, void *out, std::uint32_t n) {
    if (image() == nullptr || a < 0x1000u || (std::uint64_t)a + n > image()->mem_size) return false;
    std::memcpy(out, static_cast<const std::uint8_t *>(image()->mem) + a, n);
    return true;
}
bool write(std::uint32_t a, const void *in, std::uint32_t n) {
    if (image() == nullptr || a < 0x1000u || (std::uint64_t)a + n > image()->mem_size) return false;
    std::memcpy(static_cast<std::uint8_t *>(image()->mem) + a, in, n);
    return true;
}
std::uint32_t so() { return static_cast<std::uint32_t>(image()->so_base); }

/* Lines: <rgb|alpha|rgba> <crc32 of the original atlas> <w> <h> <x> <y> <png> */
void load_patches() {
    g_loaded = true;
    const std::string dir = pvz2_config()->hotpackage_overlay_dir;
    if (dir.empty()) return;
    std::ifstream in(dir + "/textures/patches.txt");
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream s(line);
        std::string kind, crc;
        Patch p{};
        if (!(s >> kind) || kind[0] == '#') continue;
        if (!(s >> crc >> p.w >> p.h >> p.x >> p.y >> p.file) || p.file.find("..") != std::string::npos) {
            std::printf("pvz2: [extraworld] bad line in patches.txt: %s\n", line.c_str());
            continue;
        }
        p.kind = kind == "rgb" ? PVZ2_TEXTURE_RGB : kind == "alpha" ? PVZ2_TEXTURE_ALPHA : PVZ2_TEXTURE_RGBA;
        p.crc = static_cast<std::uint32_t>(std::strtoul(crc.c_str(), nullptr, 16));
        int n = 0;
        stbi_uc *px = stbi_load((dir + "/textures/" + p.file).c_str(), &p.iw, &p.ih, &n, 4);
        if (px == nullptr || p.x < 0 || p.y < 0 || p.x + p.iw > p.w || p.y + p.ih > p.h) {
            std::printf("pvz2: [extraworld] picture %s not usable\n", p.file.c_str());
            stbi_image_free(px);
            continue;
        }
        p.rgba.assign(px, px + (std::size_t)p.iw * p.ih * 4);
        stbi_image_free(px);
        g_patches.push_back(std::move(p));
    }
    std::ifstream levels(dir + "/textures/camera.txt");
    while (std::getline(levels, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty() && line[0] != '#') g_close_levels.insert(line);
    }
    if (!g_patches.empty()) std::printf("pvz2: [extraworld] %zu picture patches\n", g_patches.size());
}

bool supported();

/* Brings the camera closer in our levels. The game sets its zoom once per
 * board; a value of ours stays, a fresh board has the game's again. */
void camera() {
    std::uint32_t app = 0, board = 0;
    std::int32_t size[2] = {};
    float zoom[3] = {};
    if (!g_close || !supported() || !read(so() + kAppVa, &app, 4) || !read(app + kAppBoard, &board, 4) || board == 0) return;
    if (!read(board + kBoardZoom, zoom, sizeof(zoom)) || zoom[0] != kGameZoom || !read(app + kAppSize, size, sizeof(size))) return;
    if (size[0] < 100 || size[1] < 100) return;
    const float w = (float)size[0], h = (float)size[1], s = h / 768.f;
    const float scroll = w - 1024.f * s - kMiddle * s;       /* while playing, from the picture's left */
    const float right = (w - (zoom[0] * scroll + (1 - zoom[0]) * zoom[1])) / zoom[0]; /* last column on screen */
    const float k = std::min(kMaxZoom, w / (right - kEdge * s));
    if (!(k > zoom[0] + 0.005f)) return;                     /* a narrow screen does not show the edge */
    const float x = w - k * right, y = (h - kGridHeight * s * k) * kSpaceAbove - kGridTop * s * k;
    const float ours[3] = {k, (x - k * scroll) / (1 - k), y / (1 - k)};
    if (write(board + kBoardZoom, ours, sizeof(ours)))
        pvz2_event_log_printf("MODS", "lawn_camera", "zoom=%.4f x=%.1f y=%.1f screen=%dx%d", ours[0], ours[1], ours[2], size[0], size[1]);
}

bool supported() {
    static int known = -1;
    if (known >= 0) return known != 0;
    if (image() == nullptr || pvz2native::sym().version == nullptr) return false;
    known = std::strcmp(pvz2native::sym().version, kVersion) == 0 && pvz2_config()->hotpackage_overlay_dir[0] != '\0';
    for (const Word &w : kCode) {
        std::uint32_t v = 0;
        if (known && (!read(so() + w.va, &v, 4) || v != w.value)) {
            std::printf("pvz2: [extraworld] code at 0x%x differs (%08x); scorched chile inactive\n", w.va, v);
            known = 0;
        }
    }
    return known != 0;
}

void paint(int kind, unsigned target, unsigned format, int w, int h, std::uint32_t crc) {
    GLint align = 4;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &align);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (const Patch &p : g_patches) {
        if (p.kind != kind || p.w != w || p.h != h || p.crc != crc) continue;
        const std::size_t n = (std::size_t)p.iw * p.ih;
        std::vector<std::uint8_t> out;
        if (kind == PVZ2_TEXTURE_RGBA) out = p.rgba;
        else if (kind == PVZ2_TEXTURE_ALPHA) for (std::size_t i = 0; i < n; ++i) out.push_back(p.rgba[i * 4 + 3]);
        else for (std::size_t i = 0; i < n; ++i) out.insert(out.end(), &p.rgba[i * 4], &p.rgba[i * 4] + 3);
        glTexSubImage2D(target, 0, p.x, p.y, p.iw, p.ih, format, GL_UNSIGNED_BYTE, out.data());
        const unsigned error = glGetError();
        if (kind == PVZ2_TEXTURE_RGBA && error == 0) g_scorch_art = true;
        std::printf("pvz2: [extraworld] %s painted at %d,%d of a %dx%d atlas (kind %d, gl_error=0x%x)\n", p.file.c_str(),
                    p.x, p.y, w, h, kind, error);
        pvz2_event_log_printf("MODS", "picture_patch", "file=\"%s\" kind=%d x=%d y=%d atlas=%dx%d gl_error=0x%x",
                              p.file.c_str(), kind, p.x, p.y, w, h, error);
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, align);
}

}  // namespace

extern "C" void pvz2_texture_patch(int kind, unsigned target, unsigned format, int w, int h, const void *source,
                                   unsigned bytes) {
    if (!g_loaded) load_patches();
    if (g_patches.empty() || target != GL_TEXTURE_2D) return;
    GLint texture = 0;
    if (!g_filling.empty() || source == nullptr) {
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
        g_filling.erase(std::remove_if(g_filling.begin(), g_filling.end(), [&](const Filling &f) { return f.texture == texture; }),
                        g_filling.end());
    }
    bool wanted = false;
    for (const Patch &p : g_patches) wanted = wanted || (p.kind == kind && p.w == w && p.h == h);
    if (!wanted) return;
    if (source == nullptr) g_filling.push_back({texture, kind, w, h, format, (std::uint32_t)crc32(0, Z_NULL, 0), 0});
    else paint(kind, target, format, w, h, (std::uint32_t)crc32(0, static_cast<const Bytef *>(source), bytes));
}

extern "C" void pvz2_texture_patch_part(unsigned target, int x, int y, int w, int h, const void *source) {
    if (g_filling.empty() || target != GL_TEXTURE_2D || w <= 0 || h <= 0) return;
    GLint texture = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
    const auto f = std::find_if(g_filling.begin(), g_filling.end(), [&](const Filling &v) { return v.texture == texture; });
    if (f == g_filling.end()) return;
    const std::size_t texel = f->kind == PVZ2_TEXTURE_ALPHA ? 1 : 4, all = (std::size_t)f->w * f->h * texel;
    const std::size_t bytes = (std::size_t)w * h * texel;
    /* Only consecutive pieces can be recognised; anything else is not an atlas load. */
    if (((std::size_t)y * f->w + x) * texel != f->done || (h > 1 && w != f->w) || f->done + bytes > all) {
        g_filling.erase(f);
        return;
    }
    f->crc = (std::uint32_t)crc32(f->crc, static_cast<const Bytef *>(source), (uInt)bytes);
    f->done += bytes;
    if (f->done < all) return;
    const Filling full = *f;
    g_filling.erase(f);
    paint(full.kind, target, full.format, full.w, full.h, full.crc);
}

extern "C" int pvz2_extra_world_hook_at(unsigned va) {
    return (va == kLoopVa || va == kLoopEndVa) && supported() ? (va == kLoopVa ? 1 : 2) : 0;
}

extern "C" void pvz2_extra_world_on_difficulty(int hook, unsigned sp, unsigned index) {
    const std::uint32_t holder = so() + kChileHolderVa + kHolderName;
    if (hook == 2) {
        if (!g_swapped) return;
        read(holder, &g_black, sizeof(g_black)); /* keeps the id the game found */
        write(holder, &g_red, sizeof(g_red));
        g_swapped = false;
        return;
    }
    std::uint32_t difficulty = 0;
    if (index != 0 || g_swapped || g_black_state != 1 || !read(sp + kDifficulty, &difficulty, 4) || difficulty != kScorched) return;
    if (!read(holder, &g_red, sizeof(g_red)) || !write(holder, &g_black, sizeof(g_black))) return;
    g_swapped = true;
    const std::uint32_t one = 1;
    write(sp + kDifficulty, &one, 4);
}

extern "C" void pvz2_extra_world_on_level(const char *name) {
    if (!g_loaded) load_patches();
    g_close = g_close_levels.count(name) != 0;
}

extern "C" void pvz2_extra_world_tick(void) {
    camera();
    if (g_black_state != 0 || !g_scorch_art || !supported()) return;
    g_black_state = -1;
    g_black.name = pvz2native::call_guest_between_frames(so() + kNewVa, sizeof(kSparePicture), 0);
    if (g_black.name == 0 || !write(g_black.name, kSparePicture, sizeof(kSparePicture))) {
        std::printf("pvz2: [extraworld] no memory for the scorched chile\n");
        return;
    }
    g_black_state = 1;
    std::printf("pvz2: [extraworld] scorched chile ready\n");
    pvz2_event_log_printf("MODS", "scorched_chile", "result=READY");
}
