/* SPDX-License-Identifier: MIT */
/* Built-in Mod Menu mod (legacy internal name sandbox_toolkit).
 *
 * This is the in-game panel of the "mod-menu" mod in the Launcher's Mods tab.
 * It is a host overlay: it draws after the game has presented its frame. It
 * never writes guest memory. Save edits go only through mod_menu_resources:
 * coins/gems en cantidad enorme are queued here and applied to pp.dat at the
 * next launch before the game reads its save (with a backup).
 *
 * Real functions in this slice:
 *   - F8 / Escape / mouse / X panel control, six mouse-operated tabs.
 *   - RECURSOS: real coins/gems balances from pp.dat and one-shot 99,999,999
 *     requests applied at the next start. Infinite or automatic refill and
 *     the level/plant cheats are labeled PENDIENTE, never faked.
 *   - WORLD KEYS: shows the keys held by the real Keysplosion module and which
 *     worlds are open. Read only: the keys are spent on the game's own map
 *     (worldkeys_map.cpp), as in the original.
 *   - Live frame timing, averages, maxima, slow-frame history and event log.
 *   - PNG capture of the presented frame (served by main.c).
 *   - CSV export and clearing of the measured frame intervals.
 *   - Per-profile settings persisted in sandbox_settings.ini.
 *
 * OpenGL: the guest often leaves its own GLSL program, VAO and framebuffer
 * bound after composing the frame. All of that state is saved, the fixed
 * pipeline is isolated, and every value is restored before returning. */

#include <pvz2native/mods/sandbox_toolkit.h>
#include <pvz2native/config.h>
#include <pvz2native/mods/mod_menu_resources.h>
#include <pvz2native/mods/level_tools.h>
#include <pvz2native/mods/infinite_world.h>
#include <pvz2native/mods/player_tools.h>
#include <pvz2native/runtime/worldkeys.h>

#include <glad/gl.h>
#include <stb_easy_font.h>

#include <algorithm>
#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#if defined(_WIN32)
#include <direct.h>
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#pragma comment(lib, "psapi.lib")
#else
#include <sys/stat.h>
#endif

namespace {

/* ------------------------------------------------------------------------- */
/* State                                                                     */
/* ------------------------------------------------------------------------- */

bool g_enabled = false;
bool g_visible = false;
bool g_first_render_logged = false;
bool g_capture_requested = false;
int g_category = 0;
unsigned g_current_frame = 0;

char g_profile_data_dir[1024]{};
char g_userdata_dir[1024]{};
char g_resource_status[256] = "";
bool g_balances_valid = false;
long long g_display_coins = 0;
long long g_display_gems = 0;
bool g_pending_coins = false;
bool g_pending_gems = false;
long long g_pending_coins_amount = 0;
long long g_pending_gems_amount = 0;
bool g_pending_invalid = false;
bool g_resources_dirty = true;
unsigned g_resource_sample_frame = 0;
char g_settings_path[1200]{};
char g_events_path[1200]{};
char g_settings_status[128] = "SIN ARCHIVO DE AJUSTES";
char g_capture_status[256] = "NO CAPTURAS EN ESTA SESION";
char g_metrics_export_status[256] = "SIN EXPORTACIONES EN ESTA SESION";
unsigned g_capture_count = 0;
char g_last_capture[128] = "";

unsigned char g_font_vertices[256 * 1024]{};

constexpr int kCategoryCount = 6;
constexpr std::size_t kFrameHistorySize = 3600;
constexpr std::size_t kEventLogSize = 64;
constexpr std::size_t kSlowFrameSize = 12;

const char *const kCategories[kCategoryCount] = {
    "RECURSOS", "GAMEPLAY", "HERRAMIENTAS", "DIAGNOSTICO", "CONFIGURACION", "WORLD KEYS"};

enum Category {
    kResources = 0,
    kGameplay = 1,
    kTools = 2,
    kDiagnostics = 3,
    kSettingsPage = 4,
    kWorldKeys = 5,
};

struct Settings {
    bool frame_history = true;
    bool event_log = true;
    bool screenshots = true;
    bool escape_closes = true;
    bool block_input = true;
    bool keep_coins = false;   /* these two are kept: "permanent" */
    bool keep_gems = false;
};
Settings g_settings;

double g_frame_history[kFrameHistorySize]{};
std::size_t g_frame_history_count = 0;
std::size_t g_frame_history_next = 0;

struct EventEntry {
    bool used = false;
    unsigned frame = 0;
    std::time_t when = 0;
    char text[112]{};
};
EventEntry g_events[kEventLogSize];
std::size_t g_event_count = 0;
std::size_t g_event_next = 0;

struct SlowEntry {
    unsigned frame = 0;
    double interval_ms = 0.0;
};
SlowEntry g_slow_frames[kSlowFrameSize];
std::size_t g_slow_count = 0;
std::size_t g_slow_next = 0;

char g_gl_version[128] = "N/D";
char g_gl_renderer[128] = "N/D";
char g_glsl_version[128] = "N/D";
GLint g_guest_program = 0;
GLint g_read_fbo = 0;
GLint g_draw_fbo = 0;
int g_window_width = 0;
int g_window_height = 0;
int g_drawable_width = 0;
int g_drawable_height = 0;
unsigned g_overlay_frames = 0;

struct UiInput {
    bool click = false;
    float click_x = 0.0f;
    float click_y = 0.0f;
    bool mouse = false;
    float mouse_x = 0.0f;
    float mouse_y = 0.0f;
};
UiInput g_ui;

/* Input arrives before the frame is drawn. A click is remembered until the
 * next render, where the actual control rectangle is known (the layout may
 * depend on the current drawable size). Hover is tracked the same way. */
bool g_pending_click = false;
float g_pending_click_x = 0.0f;
float g_pending_click_y = 0.0f;
bool g_mouse_valid = false;
float g_mouse_x = 0.0f;
float g_mouse_y = 0.0f;
/* Escape is the game's BACK key. After the panel consumes the key down, its
 * key up must not reach the game either, or it can trigger a second BACK. */
bool g_swallow_escape_keyup = false;

void clear_pending_input() {
    g_pending_click = false;
    g_pending_click_x = 0.0f;
    g_pending_click_y = 0.0f;
    g_mouse_valid = false;
    g_mouse_x = 0.0f;
    g_mouse_y = 0.0f;
}

struct Color {
    GLubyte r = 255;
    GLubyte g = 255;
    GLubyte b = 255;
    GLubyte a = 255;
};

constexpr Color kPanel(10, 24, 19, 255);
constexpr Color kPanelEdge(70, 99, 78, 255);
constexpr Color kHeader(24, 58, 41, 255);
constexpr Color kTabIdle(18, 40, 30, 255);
constexpr Color kTabHover(31, 66, 47, 255);
constexpr Color kTabActive(48, 112, 68, 255);
constexpr Color kText(226, 235, 220);
constexpr Color kMuted(154, 175, 159);
constexpr Color kGold(244, 197, 66);
constexpr Color kWarning(238, 186, 92);
constexpr Color kDanger(226, 120, 103);
constexpr Color kGood(142, 219, 154);
constexpr Color kButton(36, 86, 55, 250);
constexpr Color kButtonHover(48, 112, 70, 255);
constexpr Color kButtonBorder(98, 160, 112, 255);
constexpr Color kDisabled(27, 38, 32, 240);

float g_s = 1.0f;

float px(float value) { return value * g_s; }

bool contains(float x, float y, float left, float top, float width, float height) {
    return x >= left && x < left + width && y >= top && y < top + height;
}

/* ------------------------------------------------------------------------- */
/* Small utilities                                                           */
/* ------------------------------------------------------------------------- */

bool ensure_directory(const char *path) {
    if (path == nullptr || path[0] == '\0') return false;
#if defined(_WIN32)
    const int result = _mkdir(path);
#else
    const int result = mkdir(path, 0755);
#endif
    return result == 0 || errno == EEXIST;
}

void copy_basename(char *out, std::size_t out_size, const char *path) {
    if (out == nullptr || out_size == 0) return;
    out[0] = '\0';
    if (path == nullptr) return;
    const char *slash = std::strrchr(path, '/');
    const char *backslash = std::strrchr(path, '\\');
    const char *name = path;
    if (slash != nullptr) name = slash + 1;
    if (backslash != nullptr && backslash + 1 > name) name = backslash + 1;
    std::snprintf(out, out_size, "%s", name);
}

const char *bool_text(bool value) { return value ? "ON" : "OFF"; }

/* ------------------------------------------------------------------------- */
/* Event log                                                                 */
/* ------------------------------------------------------------------------- */

void add_event(const char *format, ...) {
    if (format == nullptr) return;
    if (!g_settings.event_log) return;
    EventEntry &entry = g_events[g_event_next];
    entry.used = true;
    entry.frame = g_current_frame;
    entry.when = std::time(nullptr);
    va_list args;
    va_start(args, format);
    std::vsnprintf(entry.text, sizeof(entry.text), format, args);
    va_end(args);
    g_event_next = (g_event_next + 1) % kEventLogSize;
    g_event_count = std::min(g_event_count + 1, kEventLogSize);

    if (g_settings.event_log && g_events_path[0] != '\0') {
        FILE *file = std::fopen(g_events_path, "a");
        if (file != nullptr) {
            char stamp[32] = "unknown-time";
            const std::time_t now = std::time(nullptr);
            const std::tm *tm_info = std::localtime(&now);
            if (tm_info != nullptr) {
                std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", tm_info);
            }
            std::fprintf(file, "%s frame=%u %s\n", stamp, entry.frame, entry.text);
            std::fclose(file);
        }
    }
}

/* The setting itself is changed through this helper so the on/off action is
 * always visible in the in-memory log, even when file logging is disabled. */
void add_forced_event(const char *format, ...) {
    if (format == nullptr) return;
    EventEntry &entry = g_events[g_event_next];
    entry.used = true;
    entry.frame = g_current_frame;
    entry.when = std::time(nullptr);
    va_list args;
    va_start(args, format);
    std::vsnprintf(entry.text, sizeof(entry.text), format, args);
    va_end(args);
    g_event_next = (g_event_next + 1) % kEventLogSize;
    g_event_count = std::min(g_event_count + 1, kEventLogSize);
}

/* ------------------------------------------------------------------------- */
/* Settings                                                                  */
/* ------------------------------------------------------------------------- */

void save_settings() {
    if (g_settings_path[0] == '\0') {
        std::snprintf(g_settings_status, sizeof(g_settings_status),
                      "SIN CARPETA DE DATOS: no se guardan ajustes");
        return;
    }
    FILE *file = std::fopen(g_settings_path, "w");
    if (file == nullptr) {
        std::snprintf(g_settings_status, sizeof(g_settings_status),
                      "ERROR AL GUARDAR: sandbox_settings.ini");
        return;
    }
    std::fprintf(file, "; PVZ2 Sandbox Toolkit settings (per profile)\n");
    std::fprintf(file, "[settings]\n");
    std::fprintf(file, "frame_history=%d\n", g_settings.frame_history ? 1 : 0);
    std::fprintf(file, "event_log=%d\n", g_settings.event_log ? 1 : 0);
    std::fprintf(file, "screenshots=%d\n", g_settings.screenshots ? 1 : 0);
    std::fprintf(file, "escape_closes=%d\n", g_settings.escape_closes ? 1 : 0);
    std::fprintf(file, "block_input=%d\n", g_settings.block_input ? 1 : 0);
    std::fprintf(file, "keep_coins=%d\n", g_settings.keep_coins ? 1 : 0);
    std::fprintf(file, "keep_gems=%d\n", g_settings.keep_gems ? 1 : 0);
    const bool okay = std::fflush(file) == 0;
    if (std::fclose(file) != 0 || !okay) {
        std::snprintf(g_settings_status, sizeof(g_settings_status),
                      "ERROR AL GUARDAR: sandbox_settings.ini");
        return;
    }
    std::snprintf(g_settings_status, sizeof(g_settings_status), "AJUSTES GUARDADOS");
}

void load_settings() {
    g_settings = Settings{};
    if (g_profile_data_dir[0] == '\0') {
        std::snprintf(g_settings_status, sizeof(g_settings_status),
                      "SIN CARPETA DE DATOS: ajustes de sesion");
        return;
    }
    std::snprintf(g_settings_path, sizeof(g_settings_path), "%s/sandbox_settings.ini",
                  g_profile_data_dir);
    std::snprintf(g_events_path, sizeof(g_events_path), "%s/sandbox_events.log",
                  g_profile_data_dir);

    FILE *file = std::fopen(g_settings_path, "r");
    if (file == nullptr) {
        std::snprintf(g_settings_status, sizeof(g_settings_status), "AJUSTES PREDETERMINADOS");
        save_settings();
        return;
    }
    char line[256];
    while (std::fgets(line, sizeof(line), file) != nullptr) {
        char key[64]{};
        int value = 0;
        if (std::sscanf(line, "%63[^=]=%d", key, &value) != 2) continue;
        if (std::strcmp(key, "frame_history") == 0) g_settings.frame_history = value != 0;
        else if (std::strcmp(key, "event_log") == 0) g_settings.event_log = value != 0;
        else if (std::strcmp(key, "screenshots") == 0) g_settings.screenshots = value != 0;
        else if (std::strcmp(key, "escape_closes") == 0) g_settings.escape_closes = value != 0;
        else if (std::strcmp(key, "block_input") == 0) g_settings.block_input = value != 0;
        else if (std::strcmp(key, "keep_coins") == 0) g_settings.keep_coins = value != 0;
        else if (std::strcmp(key, "keep_gems") == 0) g_settings.keep_gems = value != 0;
    }
    std::fclose(file);
    pvz2_player_tools_keep(PVZ2_KEEP_COINS, g_settings.keep_coins ? 1 : 0);
    pvz2_player_tools_keep(PVZ2_KEEP_GEMS, g_settings.keep_gems ? 1 : 0);
    std::snprintf(g_settings_status, sizeof(g_settings_status), "AJUSTES CARGADOS");
}

/* ------------------------------------------------------------------------- */
/* Frame metrics                                                             */
/* ------------------------------------------------------------------------- */

void record_frame_interval(double frame_interval_ms) {
    if (!g_settings.frame_history) return;
    if (frame_interval_ms <= 0.0 || frame_interval_ms > 300000.0) return;
    g_frame_history[g_frame_history_next] = frame_interval_ms;
    g_frame_history_next = (g_frame_history_next + 1) % kFrameHistorySize;
    g_frame_history_count = std::min(g_frame_history_count + 1, kFrameHistorySize);
    if (frame_interval_ms > 16.7) {
        g_slow_frames[g_slow_next].frame = g_current_frame;
        g_slow_frames[g_slow_next].interval_ms = frame_interval_ms;
        g_slow_next = (g_slow_next + 1) % kSlowFrameSize;
        g_slow_count = std::min(g_slow_count + 1, kSlowFrameSize);
    }
}

struct FrameStats {
    double average_ms = 0.0;
    double max_ms = 0.0;
    unsigned over_16_7 = 0;
    unsigned over_33_3 = 0;
    std::size_t samples = 0;
};

FrameStats compute_stats(double current_interval_ms) {
    FrameStats stats;
    stats.samples = g_frame_history_count;
    double total = 0.0;
    for (std::size_t i = 0; i < g_frame_history_count; ++i) {
        const double sample = g_frame_history[i];
        total += sample;
        stats.max_ms = std::max(stats.max_ms, sample);
        if (sample > 16.7) ++stats.over_16_7;
        if (sample > 33.3) ++stats.over_33_3;
    }
    stats.average_ms = stats.samples == 0 ? current_interval_ms
                                          : total / static_cast<double>(stats.samples);
    return stats;
}

void clear_frame_history() {
    g_frame_history_count = 0;
    g_frame_history_next = 0;
    g_slow_count = 0;
    g_slow_next = 0;
    std::snprintf(g_metrics_export_status, sizeof(g_metrics_export_status),
                  "HISTORIAL DE FRAMES BORRADO");
    add_event("HISTORIAL DE FRAMES BORRADO");
    std::printf("pvz2: [sandbox] frame history cleared\n");
    std::fflush(stdout);
}

bool export_frame_history_csv() {
    if (g_profile_data_dir[0] == '\0') {
        std::snprintf(g_metrics_export_status, sizeof(g_metrics_export_status),
                      "EXPORTACION FALLIDA: ruta de perfil no configurada");
        return false;
    }
    if (g_frame_history_count == 0) {
        std::snprintf(g_metrics_export_status, sizeof(g_metrics_export_status),
                      "SIN MUESTRAS: espera unos frames");
        return false;
    }

    char path[1200]{};
    const long long epoch_seconds = static_cast<long long>(std::time(nullptr));
    FILE *file = nullptr;
    for (unsigned suffix = 0; suffix < 100; ++suffix) {
        const int length = std::snprintf(path, sizeof(path),
                                         "%s/sandbox_frame_intervals_%lld_%u.csv",
                                         g_profile_data_dir, epoch_seconds, suffix);
        if (length < 0 || static_cast<std::size_t>(length) >= sizeof(path)) break;
        errno = 0;
#if defined(_WIN32)
        FILE *candidate = nullptr;
        const int open_error = static_cast<int>(fopen_s(&candidate, path, "wx"));
        if (open_error == 0) file = candidate;
#else
        file = std::fopen(path, "wx");
        const int open_error = errno;
#endif
        if (file != nullptr) break;
        if (open_error != EEXIST) break;
    }
    if (file == nullptr) {
        std::snprintf(g_metrics_export_status, sizeof(g_metrics_export_status),
                      "EXPORTACION FALLIDA: no se pudo crear el archivo");
        return false;
    }

    bool okay = std::fprintf(file,
                             "sample_index,interval_ms,over_33_3_ms,over_16_7_ms\n") >= 0;
    const std::size_t oldest =
        (g_frame_history_next + kFrameHistorySize - g_frame_history_count) % kFrameHistorySize;
    for (std::size_t i = 0; okay && i < g_frame_history_count; ++i) {
        const double sample = g_frame_history[(oldest + i) % kFrameHistorySize];
        okay = std::fprintf(file, "%zu,%.4f,%d,%d\n", i + 1, sample,
                            sample > 33.3 ? 1 : 0, sample > 16.7 ? 1 : 0) >= 0;
    }
    if (std::fflush(file) != 0) okay = false;
    if (std::fclose(file) != 0) okay = false;
    if (!okay) {
        std::remove(path);
        std::snprintf(g_metrics_export_status, sizeof(g_metrics_export_status),
                      "EXPORTACION FALLIDA: error al escribir CSV");
        return false;
    }

    char name[128]{};
    copy_basename(name, sizeof(name), path);
    std::snprintf(g_metrics_export_status, sizeof(g_metrics_export_status),
                  "CSV GUARDADO: %.200s", name);
    add_event("CSV EXPORTADO: %s", name);
    std::printf("pvz2: [sandbox] exported %zu frame intervals to %s\n",
                g_frame_history_count, path);
    std::fflush(stdout);
    return true;
}

/* ------------------------------------------------------------------------- */
/* Drawing primitives                                                        */
/* ------------------------------------------------------------------------- */

void draw_rect(float x, float y, float width, float height, Color color) {
    glColor4ub(color.r, color.g, color.b, color.a);
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + width, y);
    glVertex2f(x + width, y + height);
    glVertex2f(x, y + height);
    glEnd();
}

void draw_border(float x, float y, float width, float height, float thickness, Color color) {
    draw_rect(x, y, width, thickness, color);
    draw_rect(x, y + height - thickness, width, thickness, color);
    draw_rect(x, y, thickness, height, color);
    draw_rect(x + width - thickness, y, thickness, height, color);
}

void draw_text(float x, float y, const char *text, float scale, Color color) {
    if (text == nullptr || text[0] == '\0') return;
    char clean[512]{};
    std::size_t out = 0;
    for (std::size_t i = 0; text[i] != '\0' && out + 1 < sizeof(clean); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        clean[out++] = (c >= 32 && c <= 126) ? static_cast<char>(c) : '?';
    }
    const int quads = stb_easy_font_print(0.0f, 0.0f, clean, nullptr, g_font_vertices,
                                          static_cast<int>(sizeof(g_font_vertices)));
    if (quads <= 0) return;

    glColor4ub(color.r, color.g, color.b, 255);
    glPushMatrix();
    glTranslatef(x, y, 0.0f);
    glScalef(scale, scale, 1.0f);
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_FLOAT, 16, g_font_vertices);
    glDrawArrays(GL_QUADS, 0, quads * 4);
    glDisableClientState(GL_VERTEX_ARRAY);
    glPopMatrix();
}

void textf(float x, float y, float scale, Color color, const char *format, ...) {
    char buffer[512]{};
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    draw_text(x, y, buffer, scale, color);
}

float text_width(const char *text, float scale) {
    if (text == nullptr) return 0.0f;
    return static_cast<float>(stb_easy_font_width(const_cast<char *>(text))) * scale;
}

void draw_text_centered(float center_x, float y, const char *text, float scale, Color color) {
    draw_text(center_x - text_width(text, scale) * 0.5f, y, text, scale, color);
}

void draw_wrapped(float x, float y, float max_width, float scale, float line_height,
                  Color color, const char *text, int max_lines = 4) {
    if (text == nullptr || max_lines <= 0) return;
    char line[256]{};
    std::size_t used = 0;
    int line_number = 0;
    const char *cursor = text;
    while (*cursor != '\0' && line_number < max_lines) {
        const char *word_end = cursor;
        while (*word_end != '\0' && *word_end != ' ') ++word_end;
        const std::size_t word_length = static_cast<std::size_t>(word_end - cursor);
        const float candidate_width =
            text_width(line, scale) + (used > 0 ? 6.0f * scale : 0.0f) +
            static_cast<float>(word_length) * 6.0f * scale;
        if (used > 0 && candidate_width > max_width) {
            draw_text(x, y + static_cast<float>(line_number) * line_height, line, scale, color);
            ++line_number;
            line[0] = '\0';
            used = 0;
        }
        if (word_length > 0) {
            if (used > 0 && used + 1 < sizeof(line)) line[used++] = ' ';
            const std::size_t copy = std::min(word_length, sizeof(line) - used - 1);
            std::memcpy(line + used, cursor, copy);
            used += copy;
            line[used] = '\0';
        }
        cursor = *word_end == ' ' ? word_end + 1 : word_end;
    }
    if (used > 0 && line_number < max_lines) {
        draw_text(x, y + static_cast<float>(line_number) * line_height, line, scale, color);
    }
}

void section_title(float x, float &y, const char *title) {
    draw_text(x, y, title, px(1.65f), kGold);
    y += px(16.0f);
    draw_rect(x, y, px(60.0f), px(2.0f), kGold);
    y += px(16.0f);
}

void divider(float x, float y, float width) {
    draw_rect(x, y, width, 1.0f, Color(58, 82, 65, 220));
}

void draw_pill(float x, float y, const char *text, Color color) {
    const float w = text_width(text, px(0.95f)) + px(14.0f);
    draw_rect(x, y, w, px(17.0f), Color(color.r, color.g, color.b, 55));
    draw_border(x, y, w, px(17.0f), 1.0f, Color(color.r, color.g, color.b, 200));
    draw_text(x + px(7.0f), y + px(5.0f), text, px(0.95f), color);
}

/* ------------------------------------------------------------------------- */
/* Immediate-mode controls (actions run while drawing the frame)             */
/* ------------------------------------------------------------------------- */

bool click_in(float x, float y, float width, float height) {
    if (!g_ui.click) return false;
    if (!contains(g_ui.click_x, g_ui.click_y, x, y, width, height)) return false;
    g_ui.click = false;
    return true;
}

bool hover_in(float x, float y, float width, float height) {
    return g_ui.mouse && contains(g_ui.mouse_x, g_ui.mouse_y, x, y, width, height);
}

bool ui_button(float x, float y, float width, float height, const char *label, bool enabled,
               bool primary = false) {
    const bool hover = enabled && hover_in(x, y, width, height);
    const Color base = enabled ? (primary ? kButton : Color(28, 58, 43, 245))
                               : kDisabled;
    const Color fill = hover ? kButtonHover : base;
    draw_rect(x, y, width, height, fill);
    draw_border(x, y, width, height, 1.0f,
                enabled ? (primary ? kButtonBorder : Color(62, 92, 72, 255))
                        : Color(45, 58, 49, 255));
    const float text_scale = px(1.25f);
    draw_text_centered(x + width * 0.5f, y + height * 0.5f - px(5.0f), label,
                       text_scale, enabled ? kText : kMuted);
    return click_in(x, y, width, height) && enabled;
}

bool ui_toggle(float x, float y, float width, float height, const char *label,
               const char *detail, bool &value) {
    const bool hover = hover_in(x, y, width, height);
    draw_rect(x, y, width, height, hover ? Color(29, 54, 41, 245)
                                         : Color(22, 42, 32, 240));
    draw_border(x, y, width, height, 1.0f, Color(56, 80, 63, 230));
    draw_text(x + px(12.0f), y + px(8.0f), label, px(1.15f), kText);
    draw_text(x + px(12.0f), y + px(24.0f), detail, px(0.95f), kMuted);
    const float pill_w = px(54.0f);
    const float pill_x = x + width - pill_w - px(12.0f);
    const float pill_y = y + (height - px(20.0f)) * 0.5f;
    const Color pill = value ? kGood : Color(150, 110, 105, 255);
    draw_rect(pill_x, pill_y, pill_w, px(20.0f), Color(pill.r, pill.g, pill.b, 50));
    draw_border(pill_x, pill_y, pill_w, px(20.0f), 1.0f, pill);
    draw_text_centered(pill_x + pill_w * 0.5f, pill_y + px(6.0f), bool_text(value),
                       px(0.95f), pill);
    if (click_in(x, y, width, height)) {
        value = !value;
        return true;
    }
    return false;
}

/* ------------------------------------------------------------------------- */
/* Pages                                                                     */
/* ------------------------------------------------------------------------- */

void refresh_resources_view(bool force) {
    if (!force && !g_resources_dirty && g_current_frame - g_resource_sample_frame < 60)
        return;
    g_resource_sample_frame = g_current_frame;
    g_resources_dirty = false;
    g_balances_valid = pvz2_mod_menu_read_balances(g_userdata_dir, &g_display_coins,
                                                   &g_display_gems) == 0;
    long long pending_coins = 0, pending_gems = 0;
    const int pending = pvz2_mod_menu_pending_resources(g_userdata_dir, &pending_coins,
                                                       &pending_gems);
    g_pending_invalid = pending < 0;
    g_pending_coins = pending > 0 && pending_coins > 0;
    g_pending_gems = pending > 0 && pending_gems > 0;
    g_pending_coins_amount = g_pending_coins ? pending_coins : 0;
    g_pending_gems_amount = g_pending_gems ? pending_gems : 0;
}

void format_thousands(long long value, char *out, std::size_t size) {
    if (out == nullptr || size == 0) return;
    char digits[32]{};
    std::snprintf(digits, sizeof(digits), "%lld", value);
    const std::size_t n = std::strlen(digits);
    std::size_t pos = 0;
    for (std::size_t i = 0; i < n && pos + 2 < size; ++i) {
        if (i > 0 && (n - i) % 3 == 0) out[pos++] = '.';
        out[pos++] = digits[i];
    }
    out[pos] = '\0';
}

/* Other versions: the amount is written in the save at the next start. */
void draw_resources_next_start(float x, float &y, float width) {
    section_title(x, y, "RECURSOS DEL MOD MENU");
    refresh_resources_view(false);

    char line[256]{};
    char coins_text[32]{};
    char gems_text[32]{};
    format_thousands(g_display_coins, coins_text, sizeof(coins_text));
    format_thousands(g_display_gems, gems_text, sizeof(gems_text));

    draw_rect(x, y, width, px(66.0f), Color(22, 42, 32, 240));
    draw_border(x, y, width, px(66.0f), 1.0f, Color(56, 80, 63, 230));
    draw_text(x + px(12.0f), y + px(7.0f),
              "MONEDAS Y GEMAS: CANTIDAD ENORME (GASTABLE)", px(1.1f), kGold);
    if (g_balances_valid) {
        std::snprintf(line, sizeof(line), "EN PP.DAT: %s monedas - %s gemas", coins_text,
                      gems_text);
        draw_text(x + px(12.0f), y + px(24.0f), line, px(0.95f), kText);
    } else {
        draw_text(x + px(12.0f), y + px(24.0f),
                  "PP.DAT: todavia no hay una partida guardada en este perfil.", px(0.95f),
                  kWarning);
    }
    if (g_pending_invalid) {
        draw_text(x + px(12.0f), y + px(43.0f),
                  "SOLICITUD ILEGIBLE: revisa mod_menu_requests.ini", px(0.9f), kDanger);
    } else if (g_pending_coins || g_pending_gems) {
        char pending_coins_text[32]{};
        char pending_gems_text[32]{};
        format_thousands(g_pending_coins_amount, pending_coins_text,
                         sizeof(pending_coins_text));
        format_thousands(g_pending_gems_amount, pending_gems_text,
                         sizeof(pending_gems_text));
        std::snprintf(line, sizeof(line), "PENDIENTE: monedas %s - gemas %s (proximo inicio)",
                      g_pending_coins ? pending_coins_text : "-",
                      g_pending_gems ? pending_gems_text : "-");
        draw_text(x + px(12.0f), y + px(43.0f), line, px(0.9f), kWarning);
    } else {
        draw_text(x + px(12.0f), y + px(43.0f), "SIN SOLICITUD PENDIENTE", px(0.9f), kMuted);
    }
    y += px(76.0f);

    const float button_gap = px(10.0f);
    const float button_w = (width - button_gap) * 0.5f;
    char amount_text[32]{};
    format_thousands(PVZ2_MOD_MENU_RESOURCE_AMOUNT, amount_text, sizeof(amount_text));
    char button_label[64]{};
    std::snprintf(button_label, sizeof(button_label), "MONEDAS: %s", amount_text);
    if (ui_button(x, y, button_w, px(34.0f), button_label, true, true)) {
        if (pvz2_mod_menu_queue_resources(g_userdata_dir, 1, 0,
                                          PVZ2_MOD_MENU_RESOURCE_AMOUNT) == 0) {
            std::snprintf(g_resource_status, sizeof(g_resource_status),
                          "SOLICITADO: monedas = %s. Se aplicara al proximo inicio.",
                          amount_text);
            add_event("RECURSOS: solicitadas monedas %s", amount_text);
        } else {
            std::snprintf(g_resource_status, sizeof(g_resource_status),
                          "ERROR: no se pudo guardar la solicitud de monedas.");
        }
        g_resources_dirty = true;
    }
    std::snprintf(button_label, sizeof(button_label), "GEMAS: %s", amount_text);
    if (ui_button(x + button_w + button_gap, y, button_w, px(34.0f), button_label, true,
                  true)) {
        if (pvz2_mod_menu_queue_resources(g_userdata_dir, 0, 1,
                                          PVZ2_MOD_MENU_RESOURCE_AMOUNT) == 0) {
            std::snprintf(g_resource_status, sizeof(g_resource_status),
                          "SOLICITADO: gemas = %s. Se aplicara al proximo inicio.",
                          amount_text);
            add_event("RECURSOS: solicitadas gemas %s", amount_text);
        } else {
            std::snprintf(g_resource_status, sizeof(g_resource_status),
                          "ERROR: no se pudo guardar la solicitud de gemas.");
        }
        g_resources_dirty = true;
    }
    y += px(40.0f);

    if (g_pending_coins || g_pending_gems || g_pending_invalid) {
        if (ui_button(x, y, px(210.0f), px(26.0f), "CANCELAR SOLICITUD", true)) {
            if (pvz2_mod_menu_cancel_pending(g_userdata_dir) == 0) {
                std::snprintf(g_resource_status, sizeof(g_resource_status),
                              "Solicitud pendiente cancelada.");
                add_event("RECURSOS: solicitud cancelada");
            } else {
                std::snprintf(g_resource_status, sizeof(g_resource_status),
                              "ERROR: no se pudo cancelar la solicitud.");
            }
            g_resources_dirty = true;
        }
        y += px(32.0f);
    }

    if (g_resource_status[0] != '\0') {
        draw_wrapped(x, y, width, px(0.9f), px(14.0f), kWarning, g_resource_status, 2);
        y += px(30.0f);
    } else {
        draw_wrapped(x, y, width, px(0.9f), px(14.0f), kMuted,
                     "Se aplica al proximo inicio con copia de pp.dat. Es una cantidad enorme "
                     "que se gasta; no es un infinito automatico.",
                     2);
        y += px(30.0f);
    }

    draw_wrapped(x, y, width, px(1.0f), px(16.0f), kMuted,
                 "Los trucos en directo solo existen para la version 13.5.2.", 2);
}

/* A switch of the level, half a page wide. */
struct ToolRow {
    int tool;
    const char *name;
    const char *detail;
};

void draw_tool_grid(float x, float &y, float width, const ToolRow *rows, int count) {
    const float gap = px(10.0f), half = (width - gap) * 0.5f;
    for (int i = 0; i < count; ++i) {
        bool on = pvz2_level_tools_get(rows[i].tool) != 0;
        if (ui_toggle(x + (i % 2) * (half + gap), y, half, px(40.0f), rows[i].name, rows[i].detail, on)) {
            pvz2_level_tools_set(rows[i].tool, on ? 1 : 0);
            add_event("TRUCO: %s = %s", rows[i].name, bool_text(on));
        }
        if (i % 2 == 1 || i + 1 == count) y += px(45.0f);
    }
}

/* Where the plant or the plant food goes besides the player's own cell. */
void draw_area_row(float x, float &y, float width, int what, const char *name) {
    static const char *const areas[4] = {"SOLO UNA", "HORIZONTAL", "VERTICAL", "TODO EL CAMPO"};
    const float gap = px(8.0f), label_w = px(180.0f), button_w = (width - label_w - gap * 3.0f) / 4.0f;
    draw_text(x, y + px(12.0f), name, px(1.15f), kText);
    const int now = pvz2_level_tools_area(what);
    for (int i = 0; i < 4; ++i) {
        const float bx = x + label_w + (button_w + gap) * i;
        if (ui_button(bx, y, button_w, px(34.0f), areas[i], true, i == now) && i != now) {
            pvz2_level_tools_set_area(what, i);
            add_event("TRUCO: %s %s", name, areas[i]);
        }
        if (i == now) draw_border(bx, y, button_w, px(34.0f), 2.0f, kGood);
    }
    y += px(40.0f);
}

/* A copy of the save as it was before the first time. */
bool copy_save_once() {
    std::error_code error;
    const std::string save = std::string(g_userdata_dir) + "/pp.dat", copy = save + ".antes_de_todas_las_plantas";
    if (std::filesystem::exists(copy, error)) return true;
    return std::filesystem::copy_file(save, copy, error) && !error;
}

void draw_resources_page(float x, float &y, float width) {
    if (pvz2_player_tools_supported() == 0 || pvz2_level_tools_supported() == 0) {
        draw_resources_next_start(x, y, width);
        return;
    }
    section_title(x, y, "RECURSOS EN DIRECTO");
    int coins = 0, gems = 0;
    const bool known = pvz2_player_tools_balances(&coins, &gems) != 0;
    const float gap = px(10.0f), label_w = px(190.0f), button_w = (width - label_w - gap * 4.0f) / 4.0f;
    static const int amounts[2][3] = {{10000, 100000, 1000000}, {1000, 10000, 100000}};
    for (int kind = 0; kind < 2; ++kind) {
        char amount[32]{}, text[64]{};
        format_thousands(kind == 0 ? coins : gems, amount, sizeof(amount));
        std::snprintf(text, sizeof(text), "%s: %s", kind == 0 ? "MONEDAS" : "GEMAS", known ? amount : "-");
        draw_text(x, y + px(12.0f), text, px(1.2f), known ? kGold : kMuted);
        /* At the top nothing goes up until something is spent. */
        const bool room = known && (kind == 0 ? coins : gems) < pvz2_player_tools_most();
        for (int i = 0; i < 3; ++i) {
            format_thousands(amounts[kind][i], amount, sizeof(amount));
            std::snprintf(text, sizeof(text), "+%s", amount);
            if (ui_button(x + label_w + gap + (button_w + gap) * i, y, button_w, px(34.0f), text, room, true)) {
                pvz2_player_tools_add(kind == 0 ? amounts[kind][i] : 0, kind == 1 ? amounts[kind][i] : 0);
                add_event("RECURSOS: %s %s", kind == 0 ? "MONEDAS" : "GEMAS", text);
            }
        }
        if (ui_button(x + label_w + gap + (button_w + gap) * 3.0f, y, button_w, px(34.0f), room || !known ? "AL MAXIMO" : "ESTA AL MAXIMO", room, true)) {
            pvz2_player_tools_fill(kind == 0 ? PVZ2_KEEP_COINS : PVZ2_KEEP_GEMS);
            add_event("RECURSOS: %s AL MAXIMO", kind == 0 ? "MONEDAS" : "GEMAS");
        }
        y += px(40.0f);
    }
    const float half = (width - gap) * 0.5f;
    if (ui_toggle(x, y, half, px(40.0f), "LAS MONEDAS NO SE GASTAN", "Compras y sigues con las mismas. Se recuerda.",
                  g_settings.keep_coins)) {
        pvz2_player_tools_keep(PVZ2_KEEP_COINS, g_settings.keep_coins ? 1 : 0);
        add_event("RECURSOS: MONEDAS FIJAS = %s", bool_text(g_settings.keep_coins));
        save_settings();
    }
    if (ui_toggle(x + half + gap, y, half, px(40.0f), "LAS GEMAS NO SE GASTAN", "Compras y sigues con las mismas. Se recuerda.",
                  g_settings.keep_gems)) {
        pvz2_player_tools_keep(PVZ2_KEEP_GEMS, g_settings.keep_gems ? 1 : 0);
        add_event("RECURSOS: GEMAS FIJAS = %s", bool_text(g_settings.keep_gems));
        save_settings();
    }
    y += px(45.0f);
    static const ToolRow rows[4] = {
        {PVZ2_TOOL_SUN, "SOLES INFINITOS", "La barra se rellena sola en el nivel."},
        {PVZ2_TOOL_PLANT_FOOD, "NUTRIENTES INFINITOS", "Siempre llenos durante el nivel."},
        {PVZ2_TOOL_NO_RECHARGE, "PLANTAS INSTANTANEAS", "Las fichas no tienen que recargarse."},
        {PVZ2_TOOL_FREE_PLANTS, "CERO SOLES DE COSTE", "Todas cuestan 0, tambien el rabano casillero."},
    };
    draw_tool_grid(x, y, width, rows, 4);

    /* For good, so it is asked twice. */
    static bool sure = false;
    static bool no_copy = false;
    int added = 0;
    const int state = pvz2_player_tools_plants_state(&added);
    if (ui_button(x, y, width, px(34.0f),
                  state == PVZ2_PLANTS_RUNNING ? "DESBLOQUEANDO PLANTAS..."
                  : sure                       ? "SEGURO? ES PARA SIEMPRE. PULSA OTRA VEZ"
                                               : "DESBLOQUEAR TODAS LAS PLANTAS",
                  known && state != PVZ2_PLANTS_RUNNING, true)) {
        if (sure) {
            no_copy = !copy_save_once();
            if (!no_copy) pvz2_player_tools_unlock_plants();
            add_event("RECURSOS: TODAS LAS PLANTAS%s", no_copy ? " (SIN COPIA: NO SE HIZO)" : "");
        }
        sure = !sure;
    }
    y += px(42.0f);
    char result[160]{};
    if (no_copy) std::snprintf(result, sizeof(result), "No se pudo copiar antes la partida, asi que no se ha tocado nada.");
    else if (state == PVZ2_PLANTS_FAILED) std::snprintf(result, sizeof(result), "No se pudo: todavia no hay una partida cargada.");
    else if (state == PVZ2_PLANTS_DONE) std::snprintf(result, sizeof(result), "Listo: %d plantas nuevas. Hay una copia de la partida de antes.", added);
    draw_wrapped(x, y, width, px(0.95f), px(14.0f), result[0] != '\0' ? kWarning : kMuted,
                 result[0] != '\0' ? result
                                   : "Solo da plantas: no abre mundos. Las seis que la tienda solo vende con dinero real no entran. "
                                     "Los interruptores del nivel se apagan al cerrar el juego.", 2);
    y += px(30.0f);
}

void draw_gameplay_page(float x, float &y, float width) {
    section_title(x, y, "GAMEPLAY");

    /* The folder may be there for other worlds only. */
    static const bool mummy = pvz2_config()->hotpackage_overlay_dir[0] != '\0' &&
                              std::ifstream(std::string(pvz2_config()->hotpackage_overlay_dir) + "/levels/egypt7.rton").good();
    const bool tools = pvz2_level_tools_supported() != 0;
    if (tools) {
        static const ToolRow rows[5] = {
            {PVZ2_TOOL_ONE_HIT, "MATAR DE UN GOLPE", "Con cono o cubo tambien. No a Zomboss."},
            {PVZ2_TOOL_STRONG_PLANTS, "PLANTAS INVENCIBLES", "No pierden vida. La pala sigue sirviendo."},
            {PVZ2_TOOL_FREE_POWERS, "PODERES GRATIS", "Rayo, hielo, lanzar... sin pagar ni esperar."},
            {PVZ2_TOOL_ENDLESS_POWERS, "PODERES INFINITOS", "No se acaban. Clic derecho: soltar el poder."},
            {PVZ2_TOOL_NO_WAVES, "PARAR LAS OLEADAS", "No llegan mas hasta que lo apagues."},
        };
        const float gap = px(10.0f), half = (width - gap) * 0.5f, grid_y = y;
        draw_tool_grid(x, y, width, rows, 5);
        static const float speeds[4] = {1.0f, 2.0f, 3.0f, 0.5f};
        static const char *const names[4] = {"VELOCIDAD: NORMAL", "VELOCIDAD: X2", "VELOCIDAD: X3", "VELOCIDAD: LENTA"};
        int speed = 0;
        for (int i = 0; i < 4; ++i)
            if (pvz2_level_tools_speed() == speeds[i]) speed = i;
        if (ui_button(x + half + gap, grid_y + px(90.0f), half, px(40.0f), names[speed], true, speed != 0)) {
            speed = (speed + 1) % 4;
            pvz2_level_tools_set_speed(speeds[speed]);
            add_event("TRUCO: %s", names[speed]);
        }
        draw_area_row(x, y, width, PVZ2_AREA_PLANT, "AL PLANTAR UNA:");
        draw_area_row(x, y, width, PVZ2_AREA_FOOD, "AL DAR NUTRIENTES:");
        if (ui_button(x, y, half, px(34.0f), "MATAR A TODOS LOS ZOMBIS", pvz2_level_tools_on_lawn() != 0, true)) {
            pvz2_level_tools_kill_all();
            add_event("TRUCO: MATAR A TODOS");
        }
        if (ui_button(x + half + gap, y, half, px(34.0f), "QUITAR TODAS LAS PLANTAS", pvz2_level_tools_on_lawn() != 0, true)) {
            pvz2_level_tools_remove_all_plants();
            add_event("TRUCO: QUITAR PLANTAS");
        }
        y += px(40.0f);
        if (ui_button(x, y, width, px(34.0f), "LIMPIAR TODO EL MAPA", pvz2_level_tools_on_lawn() != 0, true)) {
            pvz2_level_tools_clear_map();
            add_event("TRUCO: LIMPIAR MAPA");
        }
        y += px(40.0f);
        const int skip = pvz2_level_tools_skip_state();
        const bool ready = pvz2_level_tools_in_level() != 0 && skip != PVZ2_SKIP_RUNNING;
        if (ui_button(x + half + gap, y, half, px(34.0f),
                      skip == PVZ2_SKIP_RUNNING ? "SALTANDO NIVEL..."
                      : skip == PVZ2_SKIP_WON   ? "NIVEL SUPERADO"
                      : skip == PVZ2_SKIP_FAILED ? "SALTAR NIVEL (NO SE PUDO; REINTENTAR)"
                      : ready                   ? "SALTAR NIVEL"
                                                : "SALTAR NIVEL (ENTRA EN UN NIVEL)",
                      ready && skip != PVZ2_SKIP_WON, true)) {
            pvz2_level_tools_skip_level();
            add_event("GAMEPLAY: SALTAR NIVEL");
        }
        y += px(40.0f);
        const bool powers = pvz2_level_tools_get(PVZ2_TOOL_ENDLESS_POWERS) != 0, infinite = pvz2_infinite_world_needed() > 0;
        if (infinite) {
            const bool open = pvz2_infinite_world_has_no_keys() != 0;
            if (ui_button(powers ? x + half + gap : x, y, powers ? half : width, px(34.0f),
                          open ? "MUNDO INFINITO SIN LLAVES: SI" : "MUNDO INFINITO SIN LLAVES: NO", true, open)) {
                pvz2_infinite_world_no_keys(open ? 0 : 1);
                add_event("TRUCO: MUNDO INFINITO SIN LLAVES = %s", bool_text(!open));
            }
        }
        if (powers) {
            if (ui_button(x, y, infinite ? half : width, px(34.0f), infinite ? "SOLTAR EL PODER" : "SOLTAR EL PODER QUE ESTAS USANDO", pvz2_level_tools_on_lawn() != 0, true)) {
                pvz2_level_tools_end_power();
                add_event("TRUCO: SOLTAR PODER");
            }
        }
        if (powers || infinite) y += px(40.0f);
    } else {
        draw_wrapped(x, y, width, px(1.0f), px(16.0f), kMuted,
                     "SALTAR NIVEL y PASAR DE UN GOLPE solo existen para la version 13.5.2.", 2);
        y += px(36.0f);
    }
    draw_text(x, y + px(2.0f), mummy ? "MUMMY MEMORY: ACTIVO (Egipto dias 7, 16 y 23)" : "MUMMY MEMORY: APAGADO (se activa en el launcher)",
              px(1.0f), mummy ? kGood : kMuted);
    y += px(20.0f);
    draw_wrapped(x, y, width, px(1.0f), px(16.0f), kMuted,
                 "SALTAR NIVEL gana el nivel con su premio, tambien jarrones, Bezombied y ultima defensa. "
                 "Si no se acaba al momento, cierra este menu y quita la pausa. Monedas y gemas: RECURSOS.",
                 3);
    y += px(54.0f);
}

void draw_tools_page(float x, float &y, float width) {
    section_title(x, y, "HERRAMIENTAS LOCALES");

    const float button_h = px(34.0f);
    if (ui_button(x, y, width, button_h, "CAPTURAR PANTALLA", g_settings.screenshots, true)) {
        if (g_profile_data_dir[0] == '\0') {
            std::snprintf(g_capture_status, sizeof(g_capture_status),
                          "CAPTURA FALLIDA: ruta de perfil no configurada");
        } else {
            g_capture_requested = true;
            std::snprintf(g_capture_status, sizeof(g_capture_status), "CAPTURA SOLICITADA...");
            add_event("CAPTURA SOLICITADA");
            std::printf("pvz2: [sandbox] capture requested from panel\n");
            std::fflush(stdout);
        }
    }
    y += button_h + px(6.0f);
    if (!g_settings.screenshots) {
        draw_text(x, y, "Capturas desactivadas en Configuracion.", px(0.9f), kWarning);
    } else {
        draw_text(x, y, g_capture_status, px(0.9f), kMuted);
    }
    y += px(20.0f);

    if (ui_button(x, y, width, button_h, "EXPORTAR HISTORIAL CSV",
                  g_frame_history_count > 0)) {
        export_frame_history_csv();
    }
    y += button_h + px(6.0f);
    draw_text(x, y, g_metrics_export_status, px(0.9f), kMuted);
    y += px(20.0f);

    if (ui_button(x, y, width, button_h, "BORRAR HISTORIAL DE FRAMES",
                  g_frame_history_count > 0)) {
        clear_frame_history();
    }
    y += button_h + px(12.0f);

    draw_text(x, y, "SALIDA DE DATOS", px(1.0f), kGold);
    y += px(17.0f);
    if (g_profile_data_dir[0] == '\0') {
        draw_text(x, y, "Sin carpeta de datos en esta sesion.", px(0.9f), kWarning);
        y += px(16.0f);
    } else {
        draw_wrapped(x, y, width, px(0.85f), px(14.0f), kMuted, g_profile_data_dir, 3);
        y += px(48.0f);
    }
    draw_text(x, y, "Las capturas y CSV quedan en esa carpeta.", px(0.9f), kMuted);
    y += px(20.0f);
}

/* Host process numbers for the DIAGNOSTICO page: RAM, CPU of the whole process
 * and of its busiest thread, thread count and uptime. They are sampled at most
 * once per second, only while the panel is on screen, so the measurement never
 * becomes the cost it is measuring. */
struct ProcessSample {
    bool valid = false;
    unsigned long long last_sample_ms = 0;
    unsigned long long last_process_100ns = 0;
    unsigned long long last_system_100ns = 0;
    double process_cpu_percent = 0.0;
    double busiest_thread_percent = 0.0;
    unsigned busiest_thread_id = 0;
    unsigned thread_count = 0;
    unsigned long long working_set_mb = 0;
    unsigned long long private_mb = 0;
    unsigned long long uptime_seconds = 0;
};

ProcessSample g_process;

#if defined(_WIN32)
struct ThreadSample {
    unsigned id = 0;
    unsigned long long cpu_100ns = 0;
};
ThreadSample g_thread_samples[128];
unsigned g_thread_sample_count = 0;

unsigned long long filetime_100ns(const FILETIME &ft) {
    return (static_cast<unsigned long long>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}

void refresh_process_sample() {
    const unsigned long long now = GetTickCount64();
    if (g_process.valid && now - g_process.last_sample_ms < 1000) return;
    g_process.last_sample_ms = now;

    FILETIME created{}, exited{}, kernel{}, user{};
    if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) return;
    const unsigned long long process_100ns = filetime_100ns(kernel) + filetime_100ns(user);

    FILETIME idle{}, sys_kernel{}, sys_user{};
    unsigned long long system_100ns = 0;
    if (GetSystemTimes(&idle, &sys_kernel, &sys_user))
        system_100ns = filetime_100ns(sys_kernel) + filetime_100ns(sys_user);

    if (g_process.last_system_100ns != 0 && system_100ns > g_process.last_system_100ns) {
        const double system_delta = static_cast<double>(system_100ns - g_process.last_system_100ns);
        const double process_delta = static_cast<double>(process_100ns - g_process.last_process_100ns);
        const double cores = static_cast<double>(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS));
        if (cores > 0.0 && system_delta > 0.0)
            g_process.process_cpu_percent = process_delta / system_delta * cores * 100.0;
    }
    g_process.last_process_100ns = process_100ns;
    g_process.last_system_100ns = system_100ns;

    PROCESS_MEMORY_COUNTERS_EX mem{};
    if (GetProcessMemoryInfo(GetCurrentProcess(),
                             reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&mem), sizeof(mem))) {
        g_process.working_set_mb = mem.WorkingSetSize / (1024ull * 1024ull);
        g_process.private_mb = static_cast<unsigned long long>(mem.PrivateUsage) / (1024ull * 1024ull);
    }

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        THREADENTRY32 entry{};
        entry.dwSize = sizeof(entry);
        const DWORD pid = GetCurrentProcessId();
        unsigned count = 0;
        unsigned busiest_id = 0;
        double busiest = -1.0;
        ThreadSample next[128];
        unsigned next_count = 0;
        if (Thread32First(snapshot, &entry)) {
            do {
                if (entry.th32OwnerProcessID != pid) continue;
                ++count;
                HANDLE thread = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ThreadID);
                if (thread == nullptr) continue;
                FILETIME t_created{}, t_exited{}, t_kernel{}, t_user{};
                if (GetThreadTimes(thread, &t_created, &t_exited, &t_kernel, &t_user) &&
                    next_count < 128) {
                    const unsigned long long cpu = filetime_100ns(t_kernel) + filetime_100ns(t_user);
                    double percent = 0.0;
                    for (unsigned i = 0; i < g_thread_sample_count; ++i) {
                        if (g_thread_samples[i].id != entry.th32ThreadID) continue;
                        const unsigned long long delta = cpu - g_thread_samples[i].cpu_100ns;
                        percent = static_cast<double>(delta) / 10000.0; /* 100ns -> ms */
                        break;
                    }
                    /* Percent of one core over the sample span. */
                    const unsigned long long span_ms = 1000;
                    percent = percent / static_cast<double>(span_ms) * 100.0;
                    if (percent > busiest) { busiest = percent; busiest_id = entry.th32ThreadID; }
                    next[next_count].id = entry.th32ThreadID;
                    next[next_count].cpu_100ns = cpu;
                    ++next_count;
                }
                CloseHandle(thread);
            } while (Thread32Next(snapshot, &entry));
        }
        CloseHandle(snapshot);
        g_thread_sample_count = next_count;
        for (unsigned i = 0; i < next_count; ++i) g_thread_samples[i] = next[i];
        g_process.thread_count = count;
        g_process.busiest_thread_id = busiest_id;
        g_process.busiest_thread_percent = busiest > 0.0 ? busiest : 0.0;
    }

    FILETIME now_file{};
    GetSystemTimeAsFileTime(&now_file);
    const unsigned long long created_100ns = filetime_100ns(created);
    const unsigned long long now_100ns = filetime_100ns(now_file);
    if (now_100ns > created_100ns) g_process.uptime_seconds = (now_100ns - created_100ns) / 10000000ull;
    g_process.valid = true;
}
#else
void refresh_process_sample() { g_process.valid = false; }
#endif

void draw_stat_line(float x, float &y, float width, const char *label, const char *value,
                    Color color) {
    draw_text(x, y, label, px(1.0f), kMuted);
    draw_text(x + width - text_width(value, px(1.0f)), y, value, px(1.0f), color);
    y += px(19.0f);
}

void draw_diagnostics_page(float x, float &y, float width, double fps,
                           double frame_interval_ms, const char *runtime_status) {
    section_title(x, y, "DIAGNOSTICO DEL FRAME");
    const FrameStats stats = compute_stats(frame_interval_ms);

    const float gap = px(22.0f);
    const float column = (width - gap) * 0.5f;
    const float right = x + column + gap;
    float left_y = y;
    float right_y = y;

    draw_text(x, left_y, "RENDIMIENTO", px(1.1f), kGold);
    left_y += px(20.0f);
    char value[128];

    std::snprintf(value, sizeof(value), "%.1f", fps);
    draw_stat_line(x, left_y, column, "FPS PRESENTADOS", value, kGood);
    std::snprintf(value, sizeof(value), "%u", g_current_frame);
    draw_stat_line(x, left_y, column, "FRAME ACTUAL", value, kText);
    std::snprintf(value, sizeof(value), "%.2f ms", frame_interval_ms);
    draw_stat_line(x, left_y, column, "INTERVALO ACTUAL", value, kText);
    std::snprintf(value, sizeof(value), "%zu / %zu", g_frame_history_count,
                  kFrameHistorySize);
    draw_stat_line(x, left_y, column, "MUESTRAS", value, kText);
    std::snprintf(value, sizeof(value), "%.2f ms", stats.average_ms);
    draw_stat_line(x, left_y, column, "MEDIA", value, kText);
    std::snprintf(value, sizeof(value), "%.2f ms", stats.max_ms);
    draw_stat_line(x, left_y, column, "MAXIMO", value, kWarning);
    std::snprintf(value, sizeof(value), "%u", stats.over_16_7);
    draw_stat_line(x, left_y, column, "FRAMES >16.7 MS", value, kWarning);
    std::snprintf(value, sizeof(value), "%u", stats.over_33_3);
    draw_stat_line(x, left_y, column, "FRAMES >33.3 MS", value, kDanger);

    draw_text(right, right_y, "ENTORNO", px(1.1f), kGold);
    right_y += px(20.0f);
    draw_stat_line(right, right_y, column, "GL", g_gl_version, kMuted);
    draw_stat_line(right, right_y, column, "GPU", g_gl_renderer, kMuted);
    std::snprintf(value, sizeof(value), "%dx%d", g_window_width, g_window_height);
    draw_stat_line(right, right_y, column, "VENTANA", value, kText);
    std::snprintf(value, sizeof(value), "%dx%d", g_drawable_width, g_drawable_height);
    draw_stat_line(right, right_y, column, "DIBUJO", value, kText);
    std::snprintf(value, sizeof(value), "%d", static_cast<int>(g_guest_program));
    draw_stat_line(right, right_y, column, "PROGRAMA HUESPED", value, kText);
    std::snprintf(value, sizeof(value), "%d / %d", static_cast<int>(g_read_fbo),
                  static_cast<int>(g_draw_fbo));
    draw_stat_line(right, right_y, column, "FBO LECTURA/ESCRITURA", value, kText);
    std::snprintf(value, sizeof(value), "%u", g_capture_count);
    draw_stat_line(right, right_y, column, "CAPTURAS", value, kText);
    draw_text(right, right_y, "ULTIMA:", px(0.95f), kMuted);
    right_y += px(17.0f);
    draw_text(right, right_y, g_last_capture[0] != '\0' ? g_last_capture : "NINGUNA",
              px(0.85f), kMuted);
    right_y += px(20.0f);

    /* Host process numbers in two compact lines, sampled at most once per
     * second, so the page keeps its height and the footer stays clear. */
    refresh_process_sample();
    char proc_line[192];
    if (!g_process.valid) {
        draw_text(right, right_y, "PROCESO: no disponible en este sistema.", px(0.85f),
                  kWarning);
        right_y += px(16.0f);
    } else {
        std::snprintf(proc_line, sizeof(proc_line), "PROCESO  RAM %llu MB (priv. %llu MB)",
                      g_process.working_set_mb, g_process.private_mb);
        draw_text(right, right_y, proc_line, px(0.85f), kMuted);
        right_y += px(16.0f);
        const unsigned long long h = g_process.uptime_seconds / 3600ull;
        const unsigned long long m = (g_process.uptime_seconds / 60ull) % 60ull;
        const unsigned long long s = g_process.uptime_seconds % 60ull;
        if (g_process.busiest_thread_id != 0) {
            std::snprintf(proc_line, sizeof(proc_line),
                          "CPU %.0f %%  hilo %u: %.0f %%  %u hilos  activo %02llu:%02llu:%02llu",
                          g_process.process_cpu_percent, g_process.busiest_thread_id,
                          g_process.busiest_thread_percent, g_process.thread_count, h, m, s);
        } else {
            std::snprintf(proc_line, sizeof(proc_line), "CPU %.0f %%  %u hilos  activo %02llu:%02llu:%02llu",
                          g_process.process_cpu_percent, g_process.thread_count, h, m, s);
        }
        draw_text(right, right_y, proc_line, px(0.85f), kMuted);
        right_y += px(16.0f);
    }

    y = std::max(left_y, right_y) + px(6.0f);
    divider(x, y, width);
    y += px(10.0f);

    draw_text(x, y, "FRAMES LENTOS (>16.7 MS)", px(1.05f), kGold);
    y += px(18.0f);
    if (g_slow_count == 0) {
        draw_text(x, y, "Sin frames lentos en el historial.", px(0.9f), kMuted);
        y += px(17.0f);
    } else {
        char line[256]{};
        std::size_t idx = (g_slow_next + kSlowFrameSize - g_slow_count) % kSlowFrameSize;
        const std::size_t shown = std::min<std::size_t>(g_slow_count, 3);
        std::size_t offset = 0;
        for (std::size_t i = 0; i < shown; ++i) {
            const SlowEntry &entry = g_slow_frames[(idx + g_slow_count - shown + i) %
                                                   kSlowFrameSize];
            offset += static_cast<std::size_t>(std::snprintf(
                line + offset, sizeof(line) - offset, "#%u %.1f ms  ", entry.frame,
                entry.interval_ms));
            if (offset >= sizeof(line)) break;
        }
        draw_text(x, y, line, px(0.9f), kWarning);
        y += px(18.0f);
    }

    draw_text(x, y, "REGISTRO DE EVENTOS", px(1.05f), kGold);
    y += px(18.0f);
    if (g_event_count == 0) {
        draw_text(x, y, "Sin eventos registrados.", px(0.9f), kMuted);
        y += px(17.0f);
    } else {
        const std::size_t shown = std::min<std::size_t>(g_event_count, 4);
        const std::size_t oldest = (g_event_next + kEventLogSize - g_event_count) % kEventLogSize;
        for (std::size_t i = 0; i < shown; ++i) {
            const EventEntry &entry = g_events[(oldest + g_event_count - shown + i) %
                                               kEventLogSize];
            char stamp[16]{};
            const std::tm *tm_info = std::localtime(&entry.when);
            if (tm_info != nullptr) std::strftime(stamp, sizeof(stamp), "%H:%M:%S", tm_info);
            textf(x, y, px(0.85f), kMuted, "%s #%u %s", stamp, entry.frame, entry.text);
            y += px(15.0f);
        }
    }
    if (runtime_status != nullptr && runtime_status[0] != '\0') {
        y += px(2.0f);
        textf(x, y, px(0.8f), Color(120, 140, 128), "RUNTIME: %.100s", runtime_status);
        y += px(14.0f);
    }
    draw_text(x, y, "Medido en el host; los intervalos incluyen pausas de carga.",
              px(0.8f), kMuted);
    y += px(16.0f);
}

/* WORLD KEYS page: state of the Keysplosion module (worldkeys.cpp).
 * Read only: keys are spent on the world map (worldkeys_map.cpp). */
void draw_worldkeys_page(float x, float &y, float width) {
    section_title(x, y, "WORLD KEYS - KEYSPLOSION 5.3.1");
    if (!pvz2_worldkeys_available()) {
        draw_rect(x, y, width, px(62.0f), Color(48, 38, 18, 210));
        draw_border(x, y, width, px(62.0f), 1.0f, Color(150, 116, 48, 230));
        draw_text(x + px(12.0f), y + px(10.0f), "WORLD KEYS NO DISPONIBLE EN ESTA SESION",
                  px(1.1f), kWarning);
        draw_wrapped(x + px(12.0f), y + px(30.0f), width - px(24.0f), px(0.9f), px(14.0f),
                     kMuted,
                     "Activa World Keys en el Launcher (pestana World Keys del perfil) o "
                     "[mods] keysplosion = 1. Solo funciona en la version 13.5.2.",
                     2);
        y += px(74.0f);
        return;
    }

    const int keys = pvz2_worldkeys_keys_held();
    const bool claimed = pvz2_worldkeys_claimed() != 0;
    draw_rect(x, y, width, px(46.0f), Color(22, 42, 32, 240));
    draw_border(x, y, width, px(46.0f), 1.0f, Color(56, 80, 63, 230));
    textf(x + px(12.0f), y + px(7.0f), px(1.25f), kGold, "LLAVES DISPONIBLES: %d", keys);
    draw_text(x + px(12.0f), y + px(27.0f),
              claimed ? "Keysplosion recibida: cada llave abre el mundo que elijas."
                      : "Keysplosion pendiente: vence al Gargantuar de Egipto (Dia 6).",
              px(0.9f), kMuted);
    y += px(54.0f);

    struct WorldRow {
        const char *id;
        const char *name;
    };
    const WorldRow worlds[10] = {
        {"pirate", "MARES PIRATAS"},     {"cowboy", "VAQUERO SALVAJE"},
        {"iceage", "CANON HELADO"},      {"lostcity", "CIUDAD PERDIDA"},
        {"future", "FUTURO LEJANO"},     {"dark", "EDAD OSCURA"},
        {"beach", "PLAYA DE LAS OLAS"},  {"eighties", "NEON OCHENTERO"},
        {"dino", "PANTANO JURASICO"},    {"modern", "TIEMPOS MODERNOS"},
    };
    const float gap = px(8.0f);
    const float col_w = (width - px(12.0f)) * 0.5f;
    const float cell_h = px(50.0f);
    for (int i = 0; i < 10; ++i) {
        const int col = i % 2;
        const int row = i / 2;
        const float cx = x + col * (col_w + px(12.0f));
        const float cy = y + row * (cell_h + gap);
        const bool unlocked = pvz2_worldkeys_is_unlocked(worlds[i].id) == 1;
        draw_rect(cx, cy, col_w, cell_h, Color(20, 38, 29, 235));
        draw_border(cx, cy, col_w, cell_h, 1.0f, Color(50, 74, 58, 230));
        draw_text(cx + px(10.0f), cy + px(7.0f), worlds[i].name, px(1.0f), kText);
        if (unlocked) {
            draw_pill(cx + px(10.0f), cy + px(25.0f), "ABIERTO", kGood);
        } else if (keys <= 0) {
            draw_pill(cx + px(10.0f), cy + px(25.0f), "SIN LLAVES", kWarning);
        } else {
            draw_pill(cx + px(10.0f), cy + px(25.0f), "CERRADO", kMuted);
        }
    }
    y += 5 * (cell_h + gap) + px(4.0f);
    draw_wrapped(x, y, width, px(0.85f), px(14.0f), kMuted,
                 "Las llaves se usan en el mapa de mundos, como en la version 8.8.1: en un mundo "
                 "cerrado pulsa VISTA PREVIA y luego USAR LLAVE.",
                 2);
    y += px(34.0f);
}

void draw_settings_page(float x, float &y, float width) {
    section_title(x, y, "FUNCIONES INDEPENDIENTES");

    const float row_h = px(42.0f);
    struct ToggleSpec {
        const char *label;
        const char *detail;
        bool *value;
        const char *event_name;
    };
    const ToggleSpec toggles[5] = {
        {"HISTORIAL DE FRAMES", "Graba hasta 60 s de intervalos.",
         &g_settings.frame_history, "HISTORIAL DE FRAMES"},
        {"REGISTRO DE EVENTOS", "Anota aperturas, acciones y capturas.",
         &g_settings.event_log, "REGISTRO DE EVENTOS"},
        {"CAPTURAS DE PANTALLA", "Habilita el boton de captura.",
         &g_settings.screenshots, "CAPTURAS DE PANTALLA"},
        {"ESCAPE CIERRA EL PANEL", "Si se desactiva, Escape no cierra.",
         &g_settings.escape_closes, "ESCAPE CIERRA EL PANEL"},
        {"BLOQUEAR ENTRADA DEL JUEGO", "Evita tocar el juego bajo el panel.",
         &g_settings.block_input, "BLOQUEAR ENTRADA"},
    };
    for (const ToggleSpec &toggle : toggles) {
        if (ui_toggle(x, y, width, row_h, toggle.label, toggle.detail, *toggle.value)) {
            save_settings();
            add_event("AJUSTE: %s = %s", toggle.event_name, bool_text(*toggle.value));
            std::printf("pvz2: [sandbox] setting %s=%d\n", toggle.event_name,
                        *toggle.value ? 1 : 0);
            std::fflush(stdout);
        }
        y += row_h + px(4.0f);
    }
    y += px(2.0f);

    if (ui_button(x, y, width, px(32.0f), "RESTAURAR VALORES PREDETERMINADOS", true,
                  true)) {
        g_settings = Settings{};
        save_settings();
        add_forced_event("AJUSTES RESTAURADOS");
        std::printf("pvz2: [sandbox] settings restored to defaults\n");
        std::fflush(stdout);
    }
    y += px(38.0f);

    draw_text(x, y, g_settings_status, px(0.95f),
              std::strstr(g_settings_status, "ERROR") != nullptr ? kDanger : kMuted);
    y += px(18.0f);
    if (g_settings_path[0] != '\0') {
        char name[128]{};
        copy_basename(name, sizeof(name), g_settings_path);
        textf(x, y, px(0.85f), kMuted, "ARCHIVO: %s", name);
        y += px(16.0f);
    }
    draw_wrapped(x, y, width, px(0.9f), px(15.0f), kMuted,
                 "Desactivar una funcion no borra capturas, CSV ni historial existente.",
                 2);
    y += px(34.0f);
}

/* ------------------------------------------------------------------------- */
/* Layout, input and OpenGL state                                            */
/* ------------------------------------------------------------------------- */

struct OverlayLayout {
    int drawable_width = 0;
    int drawable_height = 0;
    float left = 0.0f;
    float top = 0.0f;
    float panel_width = 0.0f;
    float panel_height = 0.0f;
    float header_height = 0.0f;
    float tab_top = 0.0f;
    float tab_height = 0.0f;
    float content_x = 0.0f;
    float content_y = 0.0f;
    float content_width = 0.0f;
    float footer_y = 0.0f;
};

bool calculate_layout(SDL_Window *window, OverlayLayout *layout) {
    if (window == nullptr || layout == nullptr) return false;
    SDL_GL_GetDrawableSize(window, &layout->drawable_width, &layout->drawable_height);
    if (layout->drawable_width < 400 || layout->drawable_height < 300) return false;
    g_s = std::max(0.75f, std::min({layout->drawable_height / 640.0f,
                                    layout->drawable_width / 900.0f, 2.0f}));
    layout->panel_width = std::min(static_cast<float>(layout->drawable_width) - px(12.0f),
                                   px(860.0f));
    layout->panel_height = std::min(static_cast<float>(layout->drawable_height) - px(12.0f),
                                    px(560.0f));
    layout->left = (static_cast<float>(layout->drawable_width) - layout->panel_width) * 0.5f;
    layout->top = (static_cast<float>(layout->drawable_height) - layout->panel_height) * 0.5f;
    layout->header_height = px(58.0f);
    layout->tab_top = layout->top + layout->header_height;
    layout->tab_height = px(38.0f);
    layout->content_x = layout->left + px(22.0f);
    layout->content_y = layout->tab_top + layout->tab_height + px(10.0f);
    layout->content_width = layout->panel_width - px(44.0f);
    layout->footer_y = layout->top + layout->panel_height - px(24.0f);
    return true;
}

void draw_tab_bar(const OverlayLayout &layout) {
    const float tab_width = layout.panel_width / static_cast<float>(kCategoryCount);
    for (int i = 0; i < kCategoryCount; ++i) {
        const float tx = layout.left + tab_width * i;
        const bool active = i == g_category;
        const bool hover = hover_in(tx + 2.0f, layout.tab_top, tab_width - 4.0f,
                                    layout.tab_height);
        draw_rect(tx + 2.0f, layout.tab_top, tab_width - 4.0f, layout.tab_height,
                  active ? kTabActive : (hover ? kTabHover : kTabIdle));
        if (active) {
            draw_rect(tx + 2.0f, layout.tab_top + layout.tab_height - px(3.0f),
                      tab_width - 4.0f, px(3.0f), kGold);
        }
        draw_text_centered(tx + tab_width * 0.5f,
                           layout.tab_top + layout.tab_height * 0.5f - px(5.0f),
                           kCategories[i], px(1.02f),
                           active ? kText : (hover ? kText : kMuted));
        if (click_in(tx + 2.0f, layout.tab_top, tab_width - 4.0f, layout.tab_height)) {
            if (g_category != i) {
                g_category = i;
                add_event("PESTANA: %s", kCategories[i]);
                std::printf("pvz2: [sandbox] tab selected by mouse: %s\n", kCategories[i]);
                std::fflush(stdout);
            }
        }
    }
}

void draw_panel_frame(const OverlayLayout &layout) {
    draw_rect(layout.left, layout.top, layout.panel_width, layout.panel_height, kPanel);
    draw_border(layout.left, layout.top, layout.panel_width, layout.panel_height, 1.0f,
                kPanelEdge);
    draw_rect(layout.left, layout.top, layout.panel_width, layout.header_height, kHeader);
    draw_rect(layout.left, layout.top + layout.header_height - px(2.0f),
              layout.panel_width, px(2.0f), kGold);
    draw_text(layout.left + px(18.0f), layout.top + px(10.0f), "PVZ2 MOD MENU",
              px(1.8f), kGold);
    draw_text(layout.left + px(18.0f), layout.top + px(38.0f),
              "MOD INTEGRADO - RECURSOS LOCALES, WORLD KEYS Y DIAGNOSTICO", px(0.95f), kMuted);

    const float close_x = layout.left + layout.panel_width - px(42.0f);
    const float close_y = layout.top + px(11.0f);
    const float close_size = px(30.0f);
    const bool close_hover = hover_in(close_x, close_y, close_size, close_size);
    draw_rect(close_x, close_y, close_size, close_size,
              close_hover ? Color(126, 58, 48, 250) : Color(45, 82, 61, 245));
    draw_text_centered(close_x + close_size * 0.5f, close_y + px(8.0f), "X", px(1.25f),
                       kText);
    if (click_in(close_x, close_y, close_size, close_size)) {
        g_visible = false;
        g_capture_requested = false;
        g_ui.click = false;
        add_event("PANEL CERRADO: X");
        std::printf("pvz2: [sandbox] overlay closed by X\n");
        std::fflush(stdout);
        return;
    }

    draw_tab_bar(layout);
    draw_rect(layout.left + px(14.0f), layout.footer_y - px(6.0f),
              layout.panel_width - px(28.0f), 1.0f, Color(58, 82, 65, 220));
    draw_text(layout.left + px(18.0f),               layout.footer_y + px(2.0f),
              "F8: ABRIR/CERRAR   ESC: CERRAR   CLICK: PESTANAS Y CONTROLES", px(0.92f),
              kMuted);
}

void draw_current_page(const OverlayLayout &layout, unsigned frame_number, double fps,
                       double frame_interval_ms, const char *runtime_status) {
    float y = layout.content_y;
    switch (g_category) {
        case kResources:
            draw_resources_page(layout.content_x, y, layout.content_width);
            break;
        case kGameplay:
            draw_gameplay_page(layout.content_x, y, layout.content_width);
            break;
        case kTools:
            draw_tools_page(layout.content_x, y, layout.content_width);
            break;
        case kDiagnostics:
            draw_diagnostics_page(layout.content_x, y, layout.content_width, fps,
                                  frame_interval_ms, runtime_status);
            break;
        case kWorldKeys:
            draw_worldkeys_page(layout.content_x, y, layout.content_width);
            break;
        case kSettingsPage:
            draw_settings_page(layout.content_x, y, layout.content_width);
            break;
        default:
            break;
    }
    (void)frame_number;
}

void request_capture() {
    if (!g_settings.screenshots) return;
    if (g_profile_data_dir[0] == '\0') {
        std::snprintf(g_capture_status, sizeof(g_capture_status),
                      "CAPTURA FALLIDA: ruta de perfil no configurada");
        return;
    }
    g_capture_requested = true;
    std::snprintf(g_capture_status, sizeof(g_capture_status), "CAPTURA SOLICITADA...");
    add_event("CAPTURA SOLICITADA");
    std::printf("pvz2: [sandbox] capture requested from keyboard\n");
    std::fflush(stdout);
}

}  // namespace

/* ------------------------------------------------------------------------- */
/* Public API                                                                */
/* ------------------------------------------------------------------------- */

extern "C" void pvz2_sandbox_toolkit_init(int enabled, const char *profile_data_dir) {
    g_enabled = enabled != 0;
    g_visible = false;
    g_first_render_logged = false;
    g_capture_requested = false;
    g_category = kResources;
    g_current_frame = 0;
    g_frame_history_count = 0;
    g_frame_history_next = 0;
    g_slow_count = 0;
    g_slow_next = 0;
    g_event_count = 0;
    g_event_next = 0;
    g_capture_count = 0;
    g_last_capture[0] = '\0';
    g_overlay_frames = 0;
    g_gl_version[0] = '\0';
    g_gl_renderer[0] = '\0';
    g_glsl_version[0] = '\0';
    std::snprintf(g_gl_version, sizeof(g_gl_version), "N/D");
    std::snprintf(g_gl_renderer, sizeof(g_gl_renderer), "N/D");
    std::snprintf(g_glsl_version, sizeof(g_glsl_version), "N/D");
    g_ui = UiInput{};
    clear_pending_input();
    g_swallow_escape_keyup = false;
    g_capture_status[0] = '\0';
    g_metrics_export_status[0] = '\0';
    g_resource_status[0] = '\0';
    g_userdata_dir[0] = '\0';
    g_balances_valid = false;
    g_display_coins = 0;
    g_display_gems = 0;
    g_pending_coins = false;
    g_pending_gems = false;
    g_pending_coins_amount = 0;
    g_pending_gems_amount = 0;
    g_pending_invalid = false;
    g_resources_dirty = true;
    g_resource_sample_frame = 0;
    std::snprintf(g_capture_status, sizeof(g_capture_status), "NO CAPTURAS EN ESTA SESION");
    std::snprintf(g_metrics_export_status, sizeof(g_metrics_export_status),
                  "SIN EXPORTACIONES EN ESTA SESION");
    g_profile_data_dir[0] = '\0';
    g_settings_path[0] = '\0';
    g_events_path[0] = '\0';

    if (profile_data_dir != nullptr && profile_data_dir[0] != '\0') {
        std::snprintf(g_profile_data_dir, sizeof(g_profile_data_dir), "%s", profile_data_dir);
        ensure_directory(g_profile_data_dir);
    }
    load_settings();

    /* Test/QA hook: the production panel always starts hidden. This variable
     * exists so a visual test can open a page without synthetic input and is
     * harmless when unset. */
    const char *initial_open = std::getenv("PVZ2_SANDBOX_TEST_OPEN");
    if (g_enabled && initial_open != nullptr && initial_open[0] == '1') {
        g_visible = true;
        const char *initial_tab = std::getenv("PVZ2_SANDBOX_TEST_TAB");
        if (initial_tab != nullptr) {
            const int tab = std::atoi(initial_tab);
            if (tab >= 0 && tab < kCategoryCount) g_category = tab;
        }
        std::printf("pvz2: [sandbox] test hooks opened panel on page %d\n", g_category);
    }

    add_event("TOOLKIT INICIADO");
    std::printf("pvz2: [sandbox] init enabled=%d profile_output=\"%s\" settings=%s\n",
                g_enabled ? 1 : 0, g_profile_data_dir, g_settings_status);
    std::fflush(stdout);
}

extern "C" void pvz2_sandbox_toolkit_set_userdata(const char *userdata_dir) {
    g_userdata_dir[0] = '\0';
    if (userdata_dir != nullptr && userdata_dir[0] != '\0')
        std::snprintf(g_userdata_dir, sizeof(g_userdata_dir), "%s", userdata_dir);
    g_resources_dirty = true;
    g_resource_sample_frame = 0;
}

extern "C" int pvz2_sandbox_toolkit_visible(void) { return g_visible ? 1 : 0; }

extern "C" int pvz2_sandbox_toolkit_handle_event(const SDL_Event *event) {
    if (event == nullptr) return 0;
    if (event->type == SDL_KEYUP && event->key.keysym.sym == SDLK_ESCAPE &&
        g_swallow_escape_keyup) {
        g_swallow_escape_keyup = false;
        return 1;
    }
    if (event->type == SDL_KEYDOWN && event->key.repeat == 0 &&
        event->key.keysym.sym == SDLK_F8) {
        if (!g_enabled) {
            std::printf("pvz2: [sandbox] F8 ignored: toolkit is disabled by config\n");
            std::fflush(stdout);
            return 0;
        }
        g_visible = !g_visible;
        g_ui.click = false;
        g_ui.mouse = false;
        clear_pending_input();
        g_capture_requested = false;
        g_first_render_logged = false;
        if (!g_visible) g_swallow_escape_keyup = false;
        add_event(g_visible ? "PANEL ABIERTO: F8" : "PANEL CERRADO: F8");
        std::printf("pvz2: [sandbox] overlay %s\n", g_visible ? "opened" : "closed");
        std::fflush(stdout);
        return 1;
    }
    if (!g_enabled) return 0;
    if (!g_visible) return 0;

    if (event->type == SDL_WINDOWEVENT &&
        (event->window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
         event->window.event == SDL_WINDOWEVENT_RESIZED ||
         event->window.event == SDL_WINDOWEVENT_MAXIMIZED ||
         event->window.event == SDL_WINDOWEVENT_RESTORED)) {
        g_mouse_valid = false;
        g_pending_click = false;
        g_ui.mouse = false;
        g_ui.click = false;
        return g_settings.block_input ? 1 : 0;
    }

    if (event->type == SDL_MOUSEMOTION) {
        SDL_Window *window = SDL_GetWindowFromID(event->motion.windowID);
        if (window != nullptr) {
            int win_w = 0, win_h = 0, draw_w = 0, draw_h = 0;
            SDL_GetWindowSize(window, &win_w, &win_h);
            SDL_GL_GetDrawableSize(window, &draw_w, &draw_h);
            if (win_w > 0 && win_h > 0) {
                g_mouse_valid = true;
                g_mouse_x = static_cast<float>(event->motion.x) * draw_w / win_w;
                g_mouse_y = static_cast<float>(event->motion.y) * draw_h / win_h;
            }
        }
        return g_settings.block_input ? 1 : 0;
    }

    if (event->type == SDL_MOUSEBUTTONDOWN) {
        SDL_Window *window = SDL_GetWindowFromID(event->button.windowID);
        if (window != nullptr) {
            int win_w = 0, win_h = 0, draw_w = 0, draw_h = 0;
            SDL_GetWindowSize(window, &win_w, &win_h);
            SDL_GL_GetDrawableSize(window, &draw_w, &draw_h);
            if (win_w > 0 && win_h > 0) {
                g_pending_click = true;
                g_pending_click_x = static_cast<float>(event->button.x) * draw_w / win_w;
                g_pending_click_y = static_cast<float>(event->button.y) * draw_h / win_h;
                g_mouse_valid = true;
                g_mouse_x = g_pending_click_x;
                g_mouse_y = g_pending_click_y;
            }
        }
        return g_settings.block_input ? 1 : 0;
    }

    if (event->type == SDL_KEYDOWN && event->key.repeat == 0) {
        switch (event->key.keysym.sym) {
            case SDLK_ESCAPE:
                if (g_settings.escape_closes) {
                    g_visible = false;
                    g_ui.click = false;
                    clear_pending_input();
                    g_capture_requested = false;
                    g_swallow_escape_keyup = true;
                    add_event("PANEL CERRADO: ESC");
                    std::printf("pvz2: [sandbox] overlay closed by Escape\n");
                    std::fflush(stdout);
                }
                return 1;
            case SDLK_LEFT:
                g_category = (g_category + kCategoryCount - 1) % kCategoryCount;
                add_event("PESTANA: %s", kCategories[g_category]);
                return 1;
            case SDLK_RIGHT:
                g_category = (g_category + 1) % kCategoryCount;
                add_event("PESTANA: %s", kCategories[g_category]);
                return 1;
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
            case SDLK_SPACE:
                if (g_category == kTools) {
                    request_capture();
                } else if (g_category == kDiagnostics) {
                    export_frame_history_csv();
                } else if (g_category == kSettingsPage) {
                    g_settings = Settings{};
                    save_settings();
                    add_forced_event("AJUSTES RESTAURADOS");
                }
                return 1;
            default:
                return 1;
        }
    }
    if (event->type == SDL_KEYUP || event->type == SDL_TEXTINPUT ||
        event->type == SDL_MOUSEBUTTONUP || event->type == SDL_MOUSEWHEEL) {
        return g_settings.block_input ? 1 : 0;
    }
    return 0;
}

extern "C" int pvz2_sandbox_toolkit_consume_capture_request(void) {
    const bool requested = g_capture_requested;
    g_capture_requested = false;
    return requested ? 1 : 0;
}

extern "C" void pvz2_sandbox_toolkit_capture_result(int success, const char *detail) {
    if (success) {
        char name[128]{};
        copy_basename(name, sizeof(name), detail != nullptr ? detail : "image.png");
        ++g_capture_count;
        std::snprintf(g_last_capture, sizeof(g_last_capture), "%s", name);
        std::snprintf(g_capture_status, sizeof(g_capture_status), "CAPTURA OK: %.200s", name);
        add_event("CAPTURA OK: %s", name);
    } else {
        std::snprintf(g_capture_status, sizeof(g_capture_status), "CAPTURA FALLIDA: %.200s",
                      detail != nullptr ? detail : "error sin detalle");
        add_event("CAPTURA FALLIDA: %s", detail != nullptr ? detail : "error sin detalle");
    }
}

extern "C" void pvz2_sandbox_toolkit_render(SDL_Window *window, unsigned frame_number,
                                             double fps, double frame_interval_ms,
                                             const char *runtime_status) {
    if (!g_enabled) return;
    g_current_frame = frame_number;
    record_frame_interval(frame_interval_ms);
    if (!g_visible || window == nullptr) return;

    OverlayLayout layout{};
    if (!calculate_layout(window, &layout)) return;

    if (!g_first_render_logged) {
        SDL_GetWindowSize(window, &g_window_width, &g_window_height);
        g_drawable_width = layout.drawable_width;
        g_drawable_height = layout.drawable_height;
        GLint guest_program = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &guest_program);
        const char *gl_version = reinterpret_cast<const char *>(glGetString(GL_VERSION));
        const char *gl_renderer = reinterpret_cast<const char *>(glGetString(GL_RENDERER));
        const char *glsl_version =
            reinterpret_cast<const char *>(glGetString(GL_SHADING_LANGUAGE_VERSION));
        std::snprintf(g_gl_version, sizeof(g_gl_version), "%s",
                      gl_version != nullptr ? gl_version : "N/D");
        std::snprintf(g_gl_renderer, sizeof(g_gl_renderer), "%s",
                      gl_renderer != nullptr ? gl_renderer : "N/D");
        std::snprintf(g_glsl_version, sizeof(g_glsl_version), "%s",
                      glsl_version != nullptr ? glsl_version : "N/D");
        const int keyboard_focus = SDL_GetKeyboardFocus() == window;
        std::printf("pvz2: [sandbox] overlay first rendered frame=%u window=%dx%d "
                    "drawable=%dx%d keyboard_focus=%d guest_program=%d gl=\"%s\" "
                    "renderer=\"%s\"\n",
                    frame_number, g_window_width, g_window_height, layout.drawable_width,
                    layout.drawable_height, keyboard_focus, guest_program, g_gl_version,
                    g_gl_renderer);
        std::fflush(stdout);
        g_first_render_logged = true;
    }
    ++g_overlay_frames;
    SDL_GetWindowSize(window, &g_window_width, &g_window_height);
    g_drawable_width = layout.drawable_width;
    g_drawable_height = layout.drawable_height;

    GLint old_read_fbo = 0, old_draw_fbo = 0, old_array_buffer = 0;
    GLint old_matrix_mode = GL_MODELVIEW;
    GLint old_program = 0, old_vao = 0;
    GLint old_viewport[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &old_read_fbo);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &old_draw_fbo);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &old_array_buffer);
    glGetIntegerv(GL_MATRIX_MODE, &old_matrix_mode);
    glGetIntegerv(GL_CURRENT_PROGRAM, &old_program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &old_vao);
    glGetIntegerv(GL_VIEWPORT, old_viewport);
    g_guest_program = old_program;
    g_read_fbo = old_read_fbo;
    g_draw_fbo = old_draw_fbo;

    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    /* The guest leaves its GLSL program (and sometimes a VAO) bound after
     * composing the frame. Fixed-function quads drawn under that program use
     * the guest shader and can appear as an opaque block. Isolate the overlay
     * from the guest pipeline, then restore every value at the end. */
    glUseProgram(0);
    glBindVertexArray(0);
    /* stb_easy_font and the rectangles use client memory. An inherited VBO
     * would be interpreted as a byte offset instead of a host pointer. */
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, layout.drawable_width, layout.drawable_height);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, layout.drawable_width, layout.drawable_height, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_COLOR_LOGIC_OP);
    glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    glDisable(GL_SAMPLE_COVERAGE);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_EDGE_FLAG_ARRAY);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    g_ui = UiInput{};
    if (g_pending_click) {
        g_ui.click = true;
        g_ui.click_x = g_pending_click_x;
        g_ui.click_y = g_pending_click_y;
        g_pending_click = false;
    }
    if (g_mouse_valid) {
        g_ui.mouse = true;
        g_ui.mouse_x = g_mouse_x;
        g_ui.mouse_y = g_mouse_y;
    }

    draw_panel_frame(layout);
    if (g_visible) {
        draw_current_page(layout, frame_number, fps, frame_interval_ms, runtime_status);
    }

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(static_cast<GLenum>(old_matrix_mode));
    glPopClientAttrib();
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(old_array_buffer));
    glPopAttrib();
    glUseProgram(static_cast<GLuint>(old_program));
    glBindVertexArray(static_cast<GLuint>(old_vao));
    glViewport(old_viewport[0], old_viewport[1], old_viewport[2], old_viewport[3]);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(old_read_fbo));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(old_draw_fbo));
}
