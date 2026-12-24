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
 * is the screen's: nothing has to be stretched, and everything looks bigger.
 *
 * Fog: 13.5.2 kept the first game's layer for it (RENDER_LAYER_FOG, 600000:
 * over zombies and shots, under the sun counter and the buttons) but nothing
 * that uses it. The board is drawn from two sorted lists (0xe34920; an entry
 * has its function at +0x14 and its layer at +0x18). The first entry past that
 * layer gets a small guest stub that empties the game's batch and goes on to
 * the entry's own function; the fog is drawn right after that batch. An entry
 * has the thing it draws at +0xc: that is how a torchwood is seen, which keeps
 * the cells beside it clear. */
#include <pvz2native/mods/extra_world.h>
#include <pvz2native/mods/infinite_world.h>
#include <pvz2native/mods/first_roof.h>
#include <pvz2native/runtime/worldkeys.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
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
constexpr std::uint32_t kDifficulty = 0x18, kPlaces = 0x14, kScorched = 6, kMostScorched = 7;
/* A leftover of the UI editor that no screen uses; the overlay repaints it. */
constexpr char kSparePicture[] = "IMAGE_UI_UNITYDEFAULTS_BORDER";
constexpr std::uint32_t kAppVa = 0x2a34944, kAppSize = 0x48, kAppBoard = 0x5c4, kBoardZoom = 0x354, kBoardStreet = 0x36c;
constexpr float kGameZoom = 1.2f;
/* In a 768 pixel high lawn picture: where its middle part starts, the first
 * column that is not made up, and the grid's top and height. */
constexpr float kMiddle = 278.f, kEdge = 268.f, kGridTop = 205.f, kGridHeight = 486.4f;
constexpr float kStreetEnd = 1699.f; /* where the first game's picture ends: its camera stops there */
constexpr float kMaxZoom = 1.43f, kSpaceAbove = 0.545f; /* 1.43: windows up to 1.92 wide per high */
constexpr float kUsualZoom = 1.33f, kMostAbove = 0.75f; /* closer than it, the first lane keeps its room under the edge */
constexpr float kRoofTop = 0.068f, kRoofHeight = 0.93f, kRoofRight = 1302.f; /* where the part seen while playing ends */
struct Word { std::uint32_t va, value; };
constexpr Word kCode[] = {{0xd6134c, 0xe1500008}, {0xd612e8, 0xe1500008}, {kLookUpVa, 0xe92d4bf0},
                          {0x751dd8, 0xe2815010}, {0x751e00, 0xe594900c}, {0xe34920, 0xe92d4ff0},
                          {0xe34974, 0xe5942014}, {0xe349f8, 0xe5982014}, {0x217d490, 0xe5848014}};
constexpr std::uint32_t kBoardDrawVa = 0xe34920, kDrawBVa = 0xe349f8, kDrawAVa = 0xe34974, kFlushVa = 0x217d42c;
constexpr std::uint32_t kEntryDraw = 0x14, kEntryLayer = 0x18, kFogLayer = 600000, kBoardState = 0x9c, kPlaying = 5;
constexpr std::uint32_t kEntryOwner = 0xc, kPlantTable = 0x2979b18, kPlantKind = 0x64, kPlantRow = 0x98, kPlantColumn = 0x9c;
constexpr std::uint32_t kTorchwoodTable = 0x2941ed0;
constexpr std::uint32_t kDeviceBatch = 0x25e4, kDeviceCount = 0x25f8;

struct Patch {
    int kind, w, h, x, y;
    std::uint32_t crc;
    std::string file;
    int iw = 0, ih = 0;
    std::vector<std::uint8_t> rgba;
    int keys = -1;                 /* only with so many World Keys in hand; -1 always */
    int won = -1, won_to = -1;     /* only with so many worlds finished, from one to the other; -1 always */
    int key = -1; /* painted when that key of the infinite world is won */
    bool waits() const { return keys >= 0 || won >= 0 || key >= 0; }
};
std::vector<Patch> g_patches;
/* Atlases on the screen with a picture that depends on the keys. */
struct Counting { GLint texture; int kind; unsigned format; int w, h; std::uint32_t crc; };
std::vector<Counting> g_counting;
constexpr int kMostKeys = 10;
std::atomic<int> g_keys{0};        /* held now */
int g_keys_painted = 0;
std::atomic<int> g_won{0};         /* worlds finished: the keys of the infinite one */
int g_won_painted = 0;
std::atomic<unsigned> g_which{0};   /* which of them, a bit each */
unsigned g_which_painted = 0;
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
/* textures/fog.txt: level and columns under fog, from the right. fog.png: eight clouds side by side. */
std::map<std::string, int> g_fog_levels;
std::vector<std::uint8_t> g_fog_picture;
int g_fog_w = 0, g_fog_h = 0;
GLuint g_fog_texture = 0;
std::atomic<int> g_fog_columns{0};
std::atomic<bool> g_fog_restart{false};
std::uint32_t g_fog_stub = 0;       /* guest code; 0 not made, 1 refused */
std::uint32_t g_fog_entry = 0;      /* the entry that has the stub now */
std::uint32_t g_fog_function = 0;   /* and its own function */
int g_fog_when = 0;                 /* 0 nothing to draw, 1 before the next GL draw, 2 after it */
bool g_fog_done = false;            /* this time the board is drawn */
std::chrono::steady_clock::time_point g_fog_since, g_fog_last;
bool g_fog_light[5][9] = {};        /* a torchwood stands here */
float g_fog_thick[6][10] = {};      /* 0 clear, 1 whole */
std::atomic<bool> g_fog_blow{false};
float g_fog_blown = -1;             /* seconds since a blover blew it away; negative when it is there */
constexpr float kBlowOut = 1.2f, kBlowClear = 20.f, kBlowBack = 8.f;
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

/* The two letters of the game's language; English for one the first game's world has no words in. */
std::string language() {
    const std::string now = std::string(pvz2_config()->user_locale).substr(0, 2);
    for (const char *l : {"es", "en", "de", "fr", "it", "pt"})
        if (now == l) return now;
    return "en";
}

/* Lines: <rgb|alpha|rgba> <crc32 of the original atlas> <w> <h> <x> <y> <png> [lang=<es>] [keys=<0>] [won=<0>[-<10>]] [key=<0>]
 * The last four are when it is painted: a later line goes over the ones before. */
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
        std::string when;
        bool other_language = false;
        while (s >> when) {
            if (when.compare(0, 5, "keys=") == 0) p.keys = std::atoi(when.c_str() + 5);
            else if (when.compare(0, 4, "won=") == 0) {
                const std::size_t dash = when.find('-');
                p.won = std::atoi(when.c_str() + 4);
                p.won_to = dash == std::string::npos ? p.won : std::atoi(when.c_str() + dash + 1);
            } else if (when.compare(0, 4, "key=") == 0) p.key = std::atoi(when.c_str() + 4);
            else if (when.compare(0, 5, "lang=") == 0) other_language = when.compare(5, std::string::npos, language()) != 0;
        }
        if (other_language) continue;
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
    std::ifstream fog(dir + "/textures/fog.txt");
    while (std::getline(fog, line)) {
        std::istringstream s(line);
        std::string level;
        int columns = 0;
        if (s >> level >> columns && level[0] != '#' && columns > 0 && columns <= 9) g_fog_levels[level] = columns;
    }
    if (!g_fog_levels.empty()) {
        int n = 0;
        stbi_uc *px = stbi_load((dir + "/textures/fog.png").c_str(), &g_fog_w, &g_fog_h, &n, 4);
        if (px != nullptr && g_fog_w >= 8) g_fog_picture.assign(px, px + (std::size_t)g_fog_w * g_fog_h * 4);
        else {
            std::printf("pvz2: [extraworld] fog.png not usable; no fog\n");
            g_fog_levels.clear();
        }
        stbi_image_free(px);
    }
    if (!g_patches.empty()) std::printf("pvz2: [extraworld] %zu picture patches\n", g_patches.size());
}

bool supported();

/* Brings the camera closer in our levels. The game sets its zoom once per
 * board; a value of ours stays, a fresh board has the game's again. */
void closer() {
    std::uint32_t app = 0, board = 0;
    std::int32_t size[2] = {};
    float zoom[3] = {};
    if (!g_close || !supported() || !read(so() + kAppVa, &app, 4) || !read(app + kAppBoard, &board, 4) || board == 0) return;
    if (!read(board + kBoardZoom, zoom, sizeof(zoom)) || zoom[0] != kGameZoom || !read(app + kAppSize, size, sizeof(size))) return;
    if (size[0] < 100 || size[1] < 100) return;
    const float w = (float)size[0], h = (float)size[1], s = h / 768.f;
    const float scroll = w - 1024.f * s - kMiddle * s;       /* while playing, from the picture's left */
    const float right = (w - (zoom[0] * scroll + (1 - zoom[0]) * zoom[1])) / zoom[0]; /* last column on screen */
    float k = std::min(kMaxZoom, w / (right - kEdge * s)), rows = 0, up = 0;
    const bool roof = pvz2_first_roof_view(&rows, &up) != 0; /* further away, for all of its slope to be seen */
    const float row = kGridHeight / 5 * s;
    if (roof) k = std::min(k, h * kRoofHeight / (rows * row));
    if (!roof && !(k > zoom[0] + 0.005f)) return;                     /* a narrow screen does not show the edge */
    const float x = w - k * (roof ? kRoofRight * s : right);
    const float rest = h - kGridHeight * s * k;
    const float above = std::max(rest * kSpaceAbove, std::min(rest * kMostAbove, (h - kGridHeight * s * kUsualZoom) * kSpaceAbove));
    const float y = roof ? h * kRoofTop - (kGridTop * s - up * row) * k : above - kGridTop * s * k;
    const float ours[3] = {k, (x - k * scroll) / (1 - k), y / (1 - k)};
    if (write(board + kBoardZoom, ours, sizeof(ours)))
        pvz2_event_log_printf("MODS", "lawn_camera", "zoom=%.4f x=%.1f y=%.1f screen=%dx%d", ours[0], ours[1], ours[2], size[0], size[1]);
}

/* How far the camera goes to the right to show the street (screen pixels from the middle
 * picture's left side to the screen's): the game goes on to the end of a wider picture. */
std::int32_t street(std::int32_t games) {
    std::uint32_t app = 0, board = 0;
    std::int32_t size[2] = {};
    float zoom[3] = {};
    if (!g_close || !supported() || !read(so() + kAppVa, &app, 4) || !read(app + kAppBoard, &board, 4) || board == 0) return games;
    if (!read(board + kBoardZoom, zoom, sizeof(zoom)) || !read(app + kAppSize, size, sizeof(size)) || size[0] < 100 || size[1] < 100 || zoom[0] < 0.5f) return games;
    const float s = (float)size[1] / 768.f, right = ((float)size[0] - (1 - zoom[0]) * zoom[1]) / zoom[0];
    const auto ours = (std::int32_t)((kStreetEnd - kMiddle) * s - right);
    return std::min(games, ours);
}

void camera() {
    closer();
    std::uint32_t app = 0, board = 0;
    std::int32_t now = 0;
    if (!g_close || !supported() || !read(so() + kAppVa, &app, 4) || !read(app + kAppBoard, &board, 4) || board == 0 || !read(board + kBoardStreet, &now, 4)) return;
    const std::int32_t ours = street(now);
    if (ours < now && write(board + kBoardStreet, &ours, 4)) pvz2_event_log_printf("MODS", "lawn_camera", "street=%d games=%d", ours, now);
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

void paint(int kind, unsigned target, unsigned format, int w, int h, std::uint32_t crc, bool only_keys = false) {
    GLint align = 4;
    bool counts = false;
    if (!only_keys && g_counting.empty()) g_keys_painted = g_keys, g_won_painted = g_won, g_which_painted = g_which;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &align);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (const Patch &p : g_patches) {
        if (p.kind != kind || p.w != w || p.h != h || p.crc != crc) continue;
        if (p.waits()) counts = true;
        if (only_keys && !p.waits()) continue;
        if (p.keys >= 0 && p.keys != g_keys_painted) continue;
        if (p.won >= 0 && (g_won_painted < p.won || g_won_painted > p.won_to)) continue;
        if (p.key >= 0 && (g_which_painted >> p.key & 1u) == 0) continue;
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
    if (counts && !only_keys) {
        GLint texture = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
        g_counting.push_back({texture, kind, format, w, h, crc});
    }
}

void forget(GLint texture) {
    g_counting.erase(std::remove_if(g_counting.begin(), g_counting.end(), [&](const Counting &c) { return c.texture == texture; }), g_counting.end());
}

/* The number of keys has changed with the island on the screen. */
void count_again() {
    GLint bound = 0;
    g_keys_painted = g_keys, g_won_painted = g_won, g_which_painted = g_which;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    for (const Counting &c : g_counting) {
        glBindTexture(GL_TEXTURE_2D, (GLuint)c.texture);
        paint(c.kind, GL_TEXTURE_2D, c.format, c.w, c.h, c.crc, true);
    }
    glBindTexture(GL_TEXTURE_2D, (GLuint)bound);
}

bool board_view(std::uint32_t &board, std::int32_t (&size)[2], float (&zoom)[3]) {
    std::uint32_t app = 0;
    return read(so() + kAppVa, &app, 4) && read(app + kAppBoard, &board, 4) && board != 0 &&
           read(board + kBoardZoom, zoom, sizeof(zoom)) && read(app + kAppSize, size, sizeof(size)) && size[0] >= 100 && size[1] >= 100;
}

/* Clouds on every cell of the last columns, one row more than the lawn, each
 * getting a little lighter and darker in slow waves; they come in from the
 * street when the level starts. */
void draw_fog() {
    std::uint32_t board = 0;
    std::int32_t size[2] = {};
    float zoom[3] = {};
    if (!board_view(board, size, zoom)) return;
    const auto now = std::chrono::steady_clock::now();
    if (g_fog_restart.exchange(false)) {
        g_fog_since = g_fog_last = now;
        g_fog_blown = -1;
        g_fog_blow = false;
        for (auto &row : g_fog_thick) for (float &v : row) v = 1;
        pvz2_event_log_printf("MODS", "fog", "columns=%d", g_fog_columns.load());
    }
    const float t = std::chrono::duration<float>(now - g_fog_since).count();
    const float passed = std::min(0.1f, std::chrono::duration<float>(now - g_fog_last).count()), step = passed / 0.8f;
    g_fog_last = now;
    for (int r = 0; r < 6; ++r)
        for (int c = 0; c < 10; ++c) {
            bool lit = false;
            for (int pr = 0; pr < 5; ++pr)
                for (int pc = 0; pc < 9; ++pc) lit = lit || (g_fog_light[pr][pc] && std::abs(pr - r) <= 1 && std::abs(pc - c) <= 1);
            g_fog_thick[r][c] = std::clamp(g_fog_thick[r][c] + (lit ? -step : step), 0.f, 1.f);
        }
    /* A blover: out to the street at once, clear for a while, and slowly back. */
    if (g_fog_blow.exchange(false)) {
        if (g_fog_blown < 0) g_fog_blown = 0;
        else g_fog_blown = std::min(g_fog_blown, kBlowOut);
    }
    float gone = 0;
    if (g_fog_blown >= 0) {
        g_fog_blown += passed;
        const float back = g_fog_blown - kBlowOut - kBlowClear;
        gone = std::min(1.f, g_fog_blown / kBlowOut);
        if (back > 0) gone = 1 - back / kBlowBack;
        if (back >= kBlowBack) gone = 0, g_fog_blown = -1;
        if (gone >= 1) return;
    }
    const float in = std::min(1.f, t / 3.f), away = 420.f * (1 - in) * (1 - in) + 900.f * gone * gone;
    const float w = (float)size[0], h = (float)size[1], s = h / 768.f, scroll = w - 1024.f * s - kMiddle * s;
    const auto sx = [&](float p) { return zoom[0] * (p * s - scroll) + (1 - zoom[0]) * zoom[1]; };
    const auto sy = [&](float p) { return zoom[0] * p * s + (1 - zoom[0]) * zoom[2]; };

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
    if (g_fog_texture == 0) {
        GLint align = 4;
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &align);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glGenTextures(1, &g_fog_texture);
        glBindTexture(GL_TEXTURE_2D, g_fog_texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, g_fog_w, g_fog_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, g_fog_picture.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, align);
    }
    glBindTexture(GL_TEXTURE_2D, g_fog_texture);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    for (const GLenum off : {GL_DEPTH_TEST, GL_ALPHA_TEST, GL_CULL_FACE, GL_STENCIL_TEST, GL_LIGHTING, GL_FOG}) glDisable(off);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, w, h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glBegin(GL_QUADS);
    const int columns = g_fog_columns.load();
    for (int c = 9 - columns; c < 10; ++c)
        for (int r = 0; r < 6; ++r) {
            const int look = (c * 5 + r * 3 + c * r) % 8;
            const float wave = 13 + 4 * std::sin(t * 0.7f + r) + 8 * std::sin(t * 1.25f + c * 2.1f);
            const float shade = 1 - (look + wave) * 1.5f / 255, blue = 1 - (look + wave) / 255;
            const float x = 534 + 81.92f * c - 15 + away, y = kGridTop + 97.28f * r - 66;
            const float x0 = sx(x), x1 = sx(x + 215), y0 = sy(y), y1 = sy(y + 214);
            const float u0 = look / 8.f + 0.5f / g_fog_w, u1 = (look + 1) / 8.f - 0.5f / g_fog_w;
            if (g_fog_thick[r][c] <= 0) continue;
            glColor4f(shade, shade, blue, in * g_fog_thick[r][c]);
            glTexCoord2f(u0, 0); glVertex2f(x0, y0);
            glTexCoord2f(u1, 0); glVertex2f(x1, y0);
            glTexCoord2f(u1, 1); glVertex2f(x1, y1);
            glTexCoord2f(u0, 1); glVertex2f(x0, y1);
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

/* push {r0,r1,r4,lr}; the device of the graphics empties its batch; pop; go to the word at the end */
constexpr std::uint32_t kFogStub[] = {0xe92d4013, 0xe5910058, 0xe5900004, 0xe5902000, 0xe5922174,
                                      0xe12fff32, 0xe8bd4013, 0xe59ff000, 0xe1a00000, 0};
}  // namespace

extern "C" void pvz2_extra_world_on_draw(int hook, unsigned entry, unsigned graphics) {
    if (g_fog_columns == 0 || g_fog_stub <= 1) return;
    if (g_fog_entry != 0) {                       /* the entry's own function back */
        write(g_fog_entry + kEntryDraw, &g_fog_function, 4);
        g_fog_entry = 0;
    }
    if (hook == 3) {
        g_fog_done = false;
        std::memset(g_fog_light, 0, sizeof(g_fog_light));
        return;
    }
    std::uint32_t layer = 0, holder = 0, device = 0, table = 0, flush = 0, count = 0, board = 0, state = 0;
    std::uint8_t active = 0;
    std::int32_t size[2];
    float zoom[3];
    if (g_fog_done || !read(entry + kEntryLayer, &layer, 4)) return;
    std::uint32_t owner = 0, owner_table = 0, kind = 0, kind_table = 0, cell[2] = {};
    if (layer < kFogLayer && read(entry + kEntryOwner, &owner, 4) && (owner & 3) == 0 && read(owner, &owner_table, 4) &&
        owner_table == so() + kPlantTable && read(owner + kPlantKind, &kind, 4) && read(kind, &kind_table, 4) &&
        kind_table == so() + kTorchwoodTable && read(owner + kPlantRow, cell, sizeof(cell)) && cell[0] < 5 && cell[1] < 9)
        g_fog_light[cell[0]][cell[1]] = true;
    if (layer < kFogLayer || layer > 0x10000000u) return;
    g_fog_done = true;
    if (!board_view(board, size, zoom) || !read(board + kBoardState, &state, 4) || state < kPlaying) return;
    if (!read(graphics + 0x58, &holder, 4) || !read(holder + 4, &device, 4) || !read(device, &table, 4) || !read(table + 0x174, &flush, 4) ||
        flush != so() + kFlushVa || !read(device + kDeviceBatch, &active, 1) || !read(device + kDeviceCount, &count, 4) ||
        !read(entry + kEntryDraw, &g_fog_function, 4) || !write(g_fog_stub + sizeof(kFogStub) - 4, &g_fog_function, 4) ||
        !write(entry + kEntryDraw, &g_fog_stub, 4)) {
        g_fog_stub = 1;
        std::printf("pvz2: [extraworld] the game's batch was not where expected; no fog\n");
        pvz2_event_log_printf("MODS", "fog", "result=REFUSED flush=0x%x", flush - so());
        return;
    }
    g_fog_entry = entry;
    g_fog_when = active == 1 && count != 0 ? 2 : 1;
}

extern "C" void pvz2_extra_world_blow_fog(void) {
    if (g_fog_columns == 0) return;
    g_fog_blow = true;
    pvz2_event_log_printf("MODS", "fog", "result=BLOWN");
}

extern "C" void pvz2_extra_world_around_draw(int after) {
    if (after == 0 && !g_counting.empty() && (g_keys != g_keys_painted || g_won != g_won_painted || g_which != g_which_painted)) count_again();
    if (g_fog_when != (after ? 2 : 1)) return;
    g_fog_when = 0;
    draw_fog();
}

extern "C" void pvz2_texture_patch(int kind, unsigned target, unsigned format, int w, int h, const void *source,
                                   unsigned bytes) {
    if (!g_loaded) load_patches();
    if (g_patches.empty() || target != GL_TEXTURE_2D) return;
    GLint texture = 0;
    if (!g_filling.empty() || !g_counting.empty() || source == nullptr) {
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
        forget(texture);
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

extern "C" void pvz2_texture_gone(unsigned texture) {
    if (!g_counting.empty()) forget((GLint)texture);
}

extern "C" int pvz2_extra_world_hook_at(unsigned va) {
    const int hook = va == kLoopVa ? 1 : va == kLoopEndVa ? 2 : va == kBoardDrawVa ? 3 : va == kDrawBVa ? 4 : va == kDrawAVa ? 5 : 0;
    return hook != 0 && supported() ? hook : 0;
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
    if (index != 0 || g_swapped || g_black_state != 1 || !read(sp + kDifficulty, &difficulty, 4) || difficulty < kScorched || difficulty > kMostScorched) return;
    if (!read(holder, &g_red, sizeof(g_red)) || !write(holder, &g_black, sizeof(g_black))) return;
    g_swapped = true;
    const std::uint32_t black = difficulty - kScorched + 1, places = 5;
    write(sp + kDifficulty, &black, 4);
    write(sp + kPlaces, &places, 4);                 /* the game made room for as many as the difficulty */
}

extern "C" void pvz2_extra_world_on_level(const char *name) {
    if (!g_loaded) load_patches();
    g_close = g_close_levels.count(name) != 0;
    const auto fog = g_fog_levels.find(name);
    g_fog_columns = fog == g_fog_levels.end() ? 0 : fog->second;
    g_fog_restart = true;
}

extern "C" int pvz2_extra_world_street(int games) {
    closer();                                      /* the first trip may start before the first tick */
    return street(games);
}

extern "C" void pvz2_extra_world_tick(void) {
    g_keys = std::clamp(pvz2_worldkeys_keys_held(), 0, kMostKeys);
    g_which = pvz2_infinite_world_which();
    g_won = std::clamp(pvz2_infinite_world_won(), 0, std::max(0, pvz2_infinite_world_needed()));
    camera();
    if (g_fog_columns != 0 && g_fog_stub == 0 && supported()) {
        g_fog_stub = pvz2native::call_guest_between_frames(so() + kNewVa, sizeof(kFogStub), 0);
        if (g_fog_stub == 0 || !write(g_fog_stub, kFogStub, sizeof(kFogStub))) {
            std::printf("pvz2: [extraworld] no memory for the fog\n");
            g_fog_stub = 1;
        }
    }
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
