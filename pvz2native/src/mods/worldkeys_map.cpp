/* SPDX-License-Identifier: MIT */
/* World Keys widgets on the world map -- see mods/worldkeys_map.h.
 *
 * Images and lettering are the game's own, read at run time from the user's
 * .obb (13.5.2 still packs them): nothing of the game ships with this program.
 * Places and sizes follow 8.8.1: the counter left of the gems, and UseKeyButton
 * + KeyImage of its WORLDPREVIEWDIALOG.RTON (220 units wide, centred 43 units
 * above the bottom of the window). Sizes here are in 1/540 of the game's height. */
#include <pvz2native/mods/worldkeys_map.h>
#include <pvz2native/config.h>
#include <pvz2native/input/input_queue.h>
#include <pvz2native/runtime/rsb_sprite.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/runtime/worldkeys.h>

#include <glad/gl.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <chrono>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

extern "C" int stbi_write_png(char const *, int, int, int, const void *, int); /* in main.c */

namespace {

struct Box { float x, y, w, h; };

constexpr Box kCounter{-393.0f, 2.5f, 59.6f, 43.0f}; /* x from the right edge */
/* Preview window, x from its centre. */
constexpr Box kUseKey{-120.0f, 450.0f, 218.0f, 59.0f}; /* painted area: button and key */
constexpr Box kButton{-96.5f, 455.6f, 193.0f, 48.0f};  /* the button itself */
constexpr Box kKey{-118.7f, 452.2f, 44.4f, 55.5f};
constexpr Box kLabel{-218.0f, 463.0f, 436.0f, 33.0f};  /* 13.5.2's "Complete X to unlock" */
constexpr Box kWood{-284.0f, 463.0f, 60.0f, 33.0f};    /* bare window beside it */
constexpr float kCloseX = 263.0f, kCloseY = 47.0f;     /* its close button */
constexpr float kCounterFont = 21.0f, kButtonFont = 23.5f;

/* --- the game's art (13.5.2) ----------------------------------------------- */

using pvz2native::RsbReader;
constexpr RsbReader::Sprite kHudSprite{"UI_WorldMap_1536", RsbReader::Format::Etc1A8, 1024, 2048, 605, 890, 180, 130, 0xcfefea41};
constexpr RsbReader::Sprite kKeySprite{"UI_World_Preview_Common_1536", RsbReader::Format::Etc1A8, 128, 256, 1, 1, 120, 150, 0xad7a2065};
constexpr RsbReader::Sprite kButtonSprite{"UI_AlwaysLoaded_1536", RsbReader::Format::Rgba8888, 4096, 4096, 396, 1372, 225, 130, 0xe8432f8a};
constexpr RsbReader::Sprite kButtonDownSprite{"UI_AlwaysLoaded_1536", RsbReader::Format::Rgba8888, 4096, 4096, 623, 1418, 225, 130, 0x7ab701e2};
/* PRIMEFONTS/FBUSV8C5EI.TTF, the face of the game's counters and buttons. */
constexpr std::uint32_t kFontBegin = 204800, kFontSize = 69032;

struct Image {
    int w = 0, h = 0;
    std::vector<std::uint8_t> rgba; /* empty: not available */
};
struct Art {
    Image hud, key, button, button_down;
    bool font = false;
    std::atomic<bool> ready{false};
};
Art *g_art = nullptr; /* never freed: the loader thread may outlive main() */

void load_art(Art *art) {
    RsbReader obb(pvz2_config()->obb_path);
    const auto load = [&](const RsbReader::Sprite &ref, Image *image) {
        image->w = ref.w;
        image->h = ref.h;
        return obb.sprite(ref, &image->rgba);
    };
    int missing = !load(kHudSprite, &art->hud) + !load(kKeySprite, &art->key) + !load(kButtonSprite, &art->button) +
                  !load(kButtonDownSprite, &art->button_down);
#ifdef _WIN32
    std::vector<std::uint8_t> ttf;
    DWORD faces = 0;
    /* Private to this process; Windows keeps its own copy of the data. */
    art->font = obb.bytes("LoadingFonts", 0, kFontBegin, kFontSize, &ttf) && std::memcmp(ttf.data(), "\0\1\0\0", 4) == 0 &&
                AddFontMemResourceEx(ttf.data(), (DWORD)ttf.size(), nullptr, &faces) != nullptr;
#endif
    missing += !art->font;
    std::printf("pvz2: [worldkeys] map widgets: %s\n",
                missing == 0 ? "original images and font read from the .obb"
                             : "[!] some original images are missing from this .obb; plain shapes are used instead");
    art->ready.store(true, std::memory_order_release);
}

/* [WORLD_PREVIEW_USE_KEY] of the game's six languages. */
const wchar_t *use_key_text() {
    static const struct { char lang[3]; const wchar_t *text; } kText[] = {
        {"es", L"USAR LLAVE"}, {"de", L"SCHL\u00dcSSEL"}, {"fr", L"UTILISER CL\u00c9"},
        {"it", L"USA CHIAVE"}, {"pt", L"USAR CHAVE"},
    };
    for (const auto &t : kText)
        if (std::strncmp(pvz2_config()->user_locale, t.lang, 2) == 0) return t.text;
    return L"USE KEY";
}

/* --- painting --------------------------------------------------------------- */

struct Rgba { float r, g, b, a; };
struct Bitmap {
    int w = 0, h = 0;
    std::vector<Rgba> px; /* premultiplied */
    void reset(int width, int height) { w = width; h = height; px.assign((std::size_t)w * h, Rgba{0, 0, 0, 0}); }
    void over(int x, int y, float r, float g, float b, float a) {
        if (x < 0 || y < 0 || x >= w || y >= h || a <= 0.0f) return;
        Rgba &d = px[(std::size_t)y * w + x];
        const float k = 1.0f - a;
        d = {r * a + d.r * k, g * a + d.g * k, b * a + d.b * k, a + d.a * k};
    }
};

float cover(float dist) { return std::clamp(0.5f - dist, 0.0f, 1.0f); } /* dist in pixels, <0 inside */

float round_box(float x, float y, float cx, float cy, float hw, float hh, float r) {
    const float dx = std::fabs(x - cx) - hw + r, dy = std::fabs(y - cy) - hh + r;
    return std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f)) + std::min(std::max(dx, dy), 0.0f) - r;
}

/* An image scaled into (ox, oy, dw, dh). cap > 0: its first and last `cap`
 * columns keep their proportions and the middle stretches ("3slice"). */
void draw_image(Bitmap &b, const Image &image, float ox, float oy, float dw, float dh, float cap = 0.0f) {
    if (image.rgba.empty()) {
        for (int y = 0; y < b.h; ++y)
            for (int x = 0; x < b.w; ++x)
                b.over(x, y, 0.36f, 0.22f, 0.66f, cover(round_box(x + 0.5f, y + 0.5f, ox + dw / 2, oy + dh / 2, dw / 2, dh / 2, dh * 0.15f)));
        return;
    }
    const float unit = dh / image.h, edge = cap * unit;
    const auto column = [&](float d) {
        if (cap <= 0.0f) return d * image.w / dw;
        if (d < edge) return d / unit;
        if (d > dw - edge) return image.w - (dw - d) / unit;
        return cap + (d - edge) * (image.w - 2 * cap) / (dw - 2 * edge);
    };
    for (int y = (int)std::floor(oy); y < oy + dh + 1; ++y) {
        const float cy = (y + 0.5f - oy) / unit, hy = std::max(0.5f / unit, 0.5f);
        for (int x = (int)std::floor(ox); x < ox + dw + 1; ++x) {
            const float x0 = column(x - ox), x1 = column(x + 1 - ox), cx = (x0 + x1) / 2, hx = std::max((x1 - x0) / 2, 0.5f);
            float sum[4] = {0, 0, 0, 0}, total = 0; /* average of the source pixels under this one */
            for (int j = (int)std::floor(cy - hy); j < cy + hy; ++j) {
                for (int i = (int)std::floor(cx - hx); i < cx + hx; ++i) {
                    const float k = (std::min(i + 1.0f, cx + hx) - std::max((float)i, cx - hx)) *
                                    (std::min(j + 1.0f, cy + hy) - std::max((float)j, cy - hy));
                    if (k <= 0.0f) continue;
                    total += k;
                    if (i < 0 || j < 0 || i >= image.w || j >= image.h) continue;
                    const std::uint8_t *p = &image.rgba[((std::size_t)j * image.w + i) * 4];
                    const float a = p[3] / 255.0f * k;
                    for (int c = 0; c < 3; ++c) sum[c] += p[c] / 255.0f * a;
                    sum[3] += a;
                }
            }
            if (sum[3] > 0.0f) b.over(x, y, sum[0] / sum[3], sum[1] / sum[3], sum[2] / sum[3], sum[3] / total);
        }
    }
}

/* White text with a dark outline, vertically centred on cy. Returns its width. */
float draw_label(Bitmap &b, const wchar_t *text, float x, float cy, float height, bool centred) {
#ifdef _WIN32
    HDC dc = CreateCompatibleDC(nullptr);
    if (dc == nullptr) return 0.0f;
    HFONT font = CreateFontW(-(int)std::lround(height), 0, 0, 0, g_art->font ? FW_BOLD : FW_BLACK, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                             VARIABLE_PITCH | FF_SWISS, g_art->font ? L"fbUsv8C5eI Regular" : L"Segoe UI Black");
    HGDIOBJ old_font = SelectObject(dc, font);
    SIZE size{};
    GetTextExtentPoint32W(dc, text, (int)wcslen(text), &size);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = std::max<LONG>(size.cx, 1);
    info.bmiHeader.biHeight = -std::max<LONG>(size.cy, 1);
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void *bits = nullptr;
    HBITMAP dib = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (dib != nullptr) {
        HGDIOBJ old_bmp = SelectObject(dc, dib);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        TextOutW(dc, 0, 0, text, (int)wcslen(text));
        GdiFlush();
        const std::uint32_t *src = static_cast<const std::uint32_t *>(bits);
        const auto at = [&](int px, int py) {
            return px < 0 || py < 0 || px >= size.cx || py >= size.cy ? 0.0f : (src[py * size.cx + px] & 255u) / 255.0f;
        };
        const int left = (int)std::lround(centred ? x - size.cx * 0.5f : x);
        const int top = (int)std::lround(cy - size.cy * 0.5f);
        const float ring = std::max(1.0f, height * 0.11f);
        const int reach = (int)std::ceil(ring);
        for (int py = -reach; py < size.cy + reach; ++py) {
            for (int px = -reach; px < size.cx + reach; ++px) {
                float edge = 0.0f;
                for (int j = -reach; j <= reach; ++j)
                    for (int i = -reach; i <= reach; ++i)
                        edge = std::max(edge, at(px + i, py + j) * std::clamp(ring + 0.5f - std::hypot((float)i, (float)j), 0.0f, 1.0f));
                b.over(left + px, top + py, 0.05f, 0.04f, 0.10f, edge);
                b.over(left + px, top + py, 1.0f, 1.0f, 1.0f, at(px, py));
            }
        }
        SelectObject(dc, old_bmp);
        DeleteObject(dib);
    }
    SelectObject(dc, old_font);
    DeleteObject(font);
    DeleteDC(dc);
    return (float)size.cx;
#else
    (void)b; (void)text; (void)x; (void)cy; (void)height; (void)centred;
    return 0.0f;
#endif
}

Bitmap paint_counter(int keys, float s) {
    Bitmap b;
    b.reset((int)std::ceil(kCounter.w * s), (int)std::ceil(kCounter.h * s));
    draw_image(b, g_art->hud, 0, 0, kCounter.w * s, kCounter.h * s);
    wchar_t text[16];
    swprintf(text, 16, L"%d", keys);
    draw_label(b, text, kCounter.w * 129 / 180 * s, kCounter.h * 65 / 130 * s, kCounterFont * s, true);
    return b;
}

Bitmap paint_use_key(int pressed, float s) {
    Bitmap b;
    b.reset((int)std::ceil(kUseKey.w * s), (int)std::ceil(kUseKey.h * s));
    const float x = (kButton.x - kUseKey.x) * s, y = (kButton.y - kUseKey.y) * s;
    draw_image(b, pressed ? g_art->button_down : g_art->button, x, y, kButton.w * s, kButton.h * s, 75);
    draw_label(b, use_key_text(), x + kButton.w / 2 * s, y + kButton.h * 0.47f * s, kButtonFont * s, true);
    if (!g_art->key.rgba.empty()) draw_image(b, g_art->key, (kKey.x - kUseKey.x) * s, (kKey.y - kUseKey.y) * s, kKey.w * s, kKey.h * s);
    return b;
}

/* --- the sign ---------------------------------------------------------------- */

constexpr float kSignW = 470.0f, kSignH = 150.0f, kSignY = 176.0f;
constexpr double kSignSeconds = 5.0, kSignIn = 0.22, kSignOut = 0.45;
std::mutex g_sign_mutex;
std::wstring g_sign_title, g_sign_text; /* both under the mutex */
std::chrono::steady_clock::time_point g_sign_since;
int g_sign_number = 0; /* 0: none yet */

std::wstring wide(const char *text) {
#ifdef _WIN32
    wchar_t out[160] = {};
    MultiByteToWideChar(CP_UTF8, 0, text, -1, out, 159);
    return out;
#else
    return std::wstring(text, text + std::strlen(text));
#endif
}

/* As high as asked, or less if it would not fit in `most`. */
void fitted_label(Bitmap &b, const std::wstring &text, float x, float cy, float height, float most) {
    Bitmap probe;
    const float wide_now = draw_label(probe, text.c_str(), 0, 0, height, false);
    draw_label(b, text.c_str(), x, cy, wide_now > most ? height * most / wide_now : height, true);
}

Bitmap paint_sign(int, float s) {
    std::wstring title, text;
    {
        std::lock_guard<std::mutex> hold(g_sign_mutex);
        title = g_sign_title, text = g_sign_text;
    }
    Bitmap b;
    b.reset((int)std::ceil(kSignW * s), (int)std::ceil(kSignH * s));
    const float cx = kSignW * s / 2, cy = kSignH * s / 2, hw = cx - 7 * s, hh = cy - 7 * s, r = 20 * s;
    for (int y = 0; y < b.h; ++y) {
        for (int x = 0; x < b.w; ++x) {
            const float px = x + 0.5f, py = y + 0.5f, t = (float)y / b.h;
            const float d = round_box(px, py, cx, cy, hw, hh, r);
            b.over(x, y, 0.0f, 0.0f, 0.0f, 0.45f * std::clamp(1.0f - round_box(px, py, cx, cy + 3 * s, hw, hh, r) / (4 * s), 0.0f, 1.0f));
            b.over(x, y, 0.23f, 0.11f, 0.03f, cover(d));                                                  /* outline */
            b.over(x, y, 1.0f - 0.18f * t, 0.84f - 0.32f * t, 0.30f - 0.20f * t, cover(d + 2.5f * s));    /* gold */
            b.over(x, y, 0.23f, 0.11f, 0.03f, cover(d + 8 * s));
            /* Planks, as the signs of the game. */
            const float plank = std::fmod(py, 34 * s) / (34 * s), grain = 0.02f * std::sin(px / (23 * s) + 3 * std::sin(py / (5 * s)));
            const float light = (plank < 0.05f ? 0.62f : 1.0f) * (1.05f - 0.2f * plank) + grain;
            b.over(x, y, 0.44f * light, 0.26f * light, 0.13f * light, cover(d + 10 * s));
        }
    }
    fitted_label(b, title, cx, 45 * s, 33 * s, (kSignW - 60) * s);
    draw_image(b, g_art->button, 38 * s, 74 * s, (kSignW - 76) * s, 52 * s, 75);
    fitted_label(b, text, cx, (74 + 52 * 0.47f) * s, 24 * s, (kSignW - 130) * s);
    return b;
}

/* How much of it is to be seen now, 0 if there is none; `number` tells one sign from another. */
float sign_now(int *number) {
    std::lock_guard<std::mutex> hold(g_sign_mutex);
    *number = g_sign_number;
    if (g_sign_number == 0) return 0.0f;
    const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_sign_since).count();
    if (t >= kSignSeconds) return 0.0f;
    return (float)std::clamp(std::min(t / kSignIn, (kSignSeconds - t) / kSignOut), 0.02, 1.0);
}

struct Texture {
    GLuint id = 0;
    int key = -1;      /* what is painted: number of keys, or pressed */
    float scale = 0.0f;
    int w = 0, h = 0;
    void ensure(int wanted, float s, Bitmap (*paint)(int, float)) {
        if (id != 0 && key == wanted && scale == s) {
            glBindTexture(GL_TEXTURE_2D, id);
            return;
        }
        const Bitmap b = paint(wanted, s);
        std::vector<std::uint8_t> out(b.px.size() * 4);
        for (std::size_t i = 0; i < b.px.size(); ++i) {
            const float c[4] = {b.px[i].r, b.px[i].g, b.px[i].b, b.px[i].a};
            for (int k = 0; k < 4; ++k) out[i * 4 + k] = (std::uint8_t)std::lround(std::clamp(c[k], 0.0f, 1.0f) * 255.0f);
        }
        if (id == 0) glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, b.w, b.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, out.data());
        key = wanted;
        scale = s;
        w = b.w;
        h = b.h;
    }
    /* Pixel for pixel, so that the lettering stays sharp. */
    void draw(float x, float y) const {
        const float l = std::round(x), t = std::round(y);
        glBegin(GL_QUADS);
        glTexCoord2f(0, 0); glVertex2f(l, t);
        glTexCoord2f(1, 0); glVertex2f(l + w, t);
        glTexCoord2f(1, 1); glVertex2f(l + w, t + h);
        glTexCoord2f(0, 1); glVertex2f(l, t + h);
        glEnd();
    }
};

Texture g_counter_tex, g_button_tex, g_sign_tex;
GLuint g_wood_tex = 0;
bool g_button_shown = false;
bool g_button_held = false;
bool g_button_logged = false; /* this window's button is already in the log */
int g_close_step = 0; /* frames left of the tap on the window's close button */
int g_close_x = 0, g_close_y = 0;

/* 13.5.2 writes "Complete X to unlock" where 8.8.1 has the button: cover it
 * with the bare piece of the window beside it, mirrored so it has no seams. */
void cover_label(int drawable_h, float centre, float top, float s) {
    const int sx = (int)std::lround(centre + kWood.x * s), sy = (int)std::lround(top + kWood.y * s);
    const int sw = (int)std::lround(kWood.w * s), sh = (int)std::lround(kWood.h * s);
    if (g_wood_tex == 0) glGenTextures(1, &g_wood_tex);
    glBindTexture(GL_TEXTURE_2D, g_wood_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glReadBuffer(GL_BACK);
    glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, sx, drawable_h - sy - sh, sw, sh, 0);
    const float end = centre + (kLabel.x + kLabel.w) * s;
    glBegin(GL_QUADS);
    bool mirror = true;
    for (float x = (float)(sx + sw); x < end; x += sw, mirror = !mirror) {
        const float l = mirror ? 1.0f : 0.0f, r = 1.0f - l, y = (float)sy;
        glTexCoord2f(l, 1); glVertex2f(x, y);
        glTexCoord2f(r, 1); glVertex2f(x + sw, y);
        glTexCoord2f(r, 0); glVertex2f(x + sw, y + sh);
        glTexCoord2f(l, 0); glVertex2f(x, y + sh);
    }
    glEnd();
}

/* Once per window: where the button went and what is really on the screen
 * there, read back, so a "there is no button" report can be checked. */
void log_button(float x, float y, int drawable_w, int drawable_h) {
    g_button_logged = true;
    std::uint8_t px[4] = {0, 0, 0, 0};
    const int cx = (int)(x + g_button_tex.w * 0.35f), cy = (int)(y + g_button_tex.h * 0.80f);
    glReadPixels(cx, drawable_h - 1 - cy, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
    const unsigned error = glGetError();
    std::printf("pvz2: [worldkeys] USE KEY button drawn at %d,%d size %dx%d in a %dx%d window; pixel %d,%d = "
                "%d,%d,%d gl_error=0x%x\n", (int)x, (int)y, g_button_tex.w, g_button_tex.h, drawable_w, drawable_h,
                cx, cy, px[0], px[1], px[2], error);
    pvz2_event_log_printf("WORLDKEYS", "button_drawn", "x=%d y=%d w=%d h=%d window=%dx%d rgb=%d,%d,%d gl_error=0x%x",
                          (int)x, (int)y, g_button_tex.w, g_button_tex.h, drawable_w, drawable_h, px[0], px[1], px[2],
                          error);
}

}  // namespace

extern "C" void pvz2_sign_show(const char *title, const char *text) {
    std::lock_guard<std::mutex> hold(g_sign_mutex);
    g_sign_title = wide(title), g_sign_text = wide(text);
    g_sign_since = std::chrono::steady_clock::now();
    ++g_sign_number;
}

extern "C" int pvz2_sign_picture(const char *title, const char *text, const char *png) {
    if (g_art != nullptr) return 0;
    g_art = new Art;
    load_art(g_art);
    pvz2_sign_show(title, text);
    const Bitmap b = paint_sign(0, 2.0f);
    std::vector<std::uint8_t> out;
    for (const Rgba &p : b.px) {
        const float a = std::max(p.a, 1e-6f), c[4] = {p.r / a, p.g / a, p.b / a, p.a};
        for (const float v : c) out.push_back((std::uint8_t)std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f));
    }
    return stbi_write_png(png, b.w, b.h, 4, out.data(), b.w * 4);
}

extern "C" void pvz2_worldkeys_map_render(int drawable_w, int drawable_h, int x, int y, int w, int h) {
    if (g_close_step > 0 && --g_close_step == 0) pvz2_input_push_touch(PVZ2_TOUCH_UP, g_close_x, g_close_y);
    if (g_art == nullptr) {
        int any = 0;
        if (!pvz2_worldkeys_available() && sign_now(&any) == 0.0f) return;
        g_art = new Art;
        std::thread(load_art, g_art).detach();
    }
    int keys = 0;
    const int view = g_art->ready.load(std::memory_order_acquire) ? pvz2_worldkeys_map_view(&keys) : PVZ2_WORLDKEYS_MAP_NONE;
    g_button_shown = view == PVZ2_WORLDKEYS_MAP_USE_KEY;
    if (!g_button_shown) g_button_held = g_button_logged = false;
    int sign = 0;
    const float shown = g_art->ready.load(std::memory_order_acquire) ? sign_now(&sign) : 0.0f;
    if ((view == PVZ2_WORLDKEYS_MAP_NONE && shown == 0.0f) || h < 100 || w < 100) return;

    GLint read_fbo = 0, draw_fbo = 0, array_buffer = 0, program = 0, vao = 0, matrix_mode = GL_MODELVIEW;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read_fbo);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw_fbo);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &array_buffer);
    glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    glGetIntegerv(GL_MATRIX_MODE, &matrix_mode);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);
    glUseProgram(0);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, drawable_w, drawable_h);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, drawable_w, drawable_h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glActiveTexture(GL_TEXTURE0);
    glMatrixMode(GL_TEXTURE);
    glPushMatrix();
    glLoadIdentity();
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    /* Under the game's own fade to and from white, like the rest of the bar. */
    const float light = 1.0f - pvz2_worldkeys_map_fade();
    glColor4f(light, light, light, light);

    const float s = h / 540.0f;
    if (g_button_shown) {
        cover_label(drawable_h, x + w * 0.5f, (float)y, s);
        g_button_tex.ensure(g_button_held ? 1 : 0, s, paint_use_key);
        const float bx = x + w * 0.5f + kUseKey.x * s, by = y + kUseKey.y * s;
        g_button_tex.draw(bx, by);
        if (!g_button_logged) log_button(bx, by, drawable_w, drawable_h);
    } else if (view == PVZ2_WORLDKEYS_MAP_COUNTER) {
        g_counter_tex.ensure(keys, s, paint_counter);
        g_counter_tex.draw(x + w + kCounter.x * s, y + kCounter.y * s);
    }
    if (shown > 0.0f) {
        glColor4f(shown, shown, shown, shown);
        g_sign_tex.ensure(sign, s, paint_sign);
        g_sign_tex.draw(x + (w - g_sign_tex.w) * 0.5f, y + (kSignY - 26.0f * (1.0f - shown)) * s);
    }

    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(static_cast<GLenum>(matrix_mode));
    glPopClientAttrib();
    glPopAttrib();
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(array_buffer));
    glUseProgram(static_cast<GLuint>(program));
    glBindVertexArray(static_cast<GLuint>(vao));
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(read_fbo));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(draw_fbo));
}

extern "C" int pvz2_worldkeys_map_touch(int action, int x, int y, int game_w, int game_h) {
    if (!g_button_shown && !g_button_held) return 0;
    const float s = game_h / 540.0f;
    const float left = game_w * 0.5f + kButton.x * s, top = kButton.y * s;
    const bool inside = x >= left && x < left + kButton.w * s && y >= top && y < top + kButton.h * s;
    if (action == PVZ2_TOUCH_DOWN) {
        g_button_held = inside;
        return inside ? 1 : 0;
    }
    if (!g_button_held) return 0;
    if (action == PVZ2_TOUCH_UP) {
        g_button_held = false;
        if (inside && g_button_shown) {
            pvz2_worldkeys_map_use_key();
            g_close_x = (int)std::lround(game_w * 0.5f + kCloseX * s);
            g_close_y = (int)std::lround(kCloseY * s);
            g_close_step = 4;
            pvz2_input_push_touch(PVZ2_TOUCH_DOWN, g_close_x, g_close_y);
        }
    }
    return 1;
}
