// SPDX-License-Identifier: MIT
/* config.ini reader and self-seeder -- see include/pvz2native/config.h.
 *
 * A tiny, dependency-free INI parser: `[section]` headers, `key = value` lines,
 * `;`/`#` comments. Unknown sections and keys are ignored on purpose so a config
 * written for a newer build does not break an older one. Booleans accept 1/0,
 * true/false, yes/no, on/off. The whole file is optional; with no file every
 * switch takes the default recorded in kSettings below.
 *
 * kSettings is the single source of truth. The parser, the built-in defaults and
 * the config.ini written on first run are all generated from that one table,
 * which is the point: they used to be three hand-maintained lists and all three
 * had drifted apart --
 *
 *   - `save_dir` was documented in config.h as a [paths] key and had a
 *     resolve-relative branch in load(), but no parser entry at all, so it was
 *     unsettable and that branch was dead code;
 *   - the seeded file advertised `main.7.com.ea.game.pvz2_na.obb` while the code
 *     defaulted to `main.147.com.ea.game.pvz2_row.obb`, so a player who
 *     uncommented the documented line broke their own boot;
 *   - config.h promised fps_limit defaulted to 120 while it was actually 60;
 *   - `[log] input` was parsed but appeared in no generated file, so the switch
 *     existed and nobody could find it.
 *
 * Adding a switch is now one row.
 */

#include <pvz2native/config.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

/* The single instance. Zero-initialised => every flag off and both paths empty,
 * which is the correct "no config loaded yet" state for anything that reads
 * pvz2_config() before pvz2_config_load() runs. */
pvz2_config_t g_config{};

/* Default resource file names, resolved under <exe_dir>/lib. kSettings quotes
 * these in the seeded file's documentation, so the two cannot disagree. */
constexpr char kDefaultSoName[] = "libPVZ2.so";
constexpr char kDefaultObbName[] = "main.147.com.ea.game.pvz2_row.obb";

enum class Kind {
    kBool,    /* 1/0, true/false, yes/no, on/off; anything else reads as off */
    kUInt,    /* strtoul, base 0 */
    kInt,     /* strtol, base 0 */
    kString,  /* copied verbatim, trimmed */
    kLower,   /* copied lowercased, trimmed */
    kPath,    /* copied verbatim; resolved against the exe folder after parsing */
    kNetwork, /* none/mobile/wifi -> 0/1/2 */
    kFps,     /* like kInt, but a value with no digits keeps the default */
};

struct Setting {
    const char *section;
    const char *key;
    const char *alias; /* accepted spelling that is not advertised, or nullptr */
    Kind kind;
    std::size_t offset;   /* into pvz2_config_t */
    std::size_t capacity; /* char-array fields only */

    /* Comment block written above this key in a seeded config.ini, one line per
     * '\n'. Written with a leading "; ". */
    const char *comment;

    /* The value written into a seeded config.ini AND applied as the built-in
     * default before the file is parsed -- so those two can never disagree.
     *
     * nullptr means the key is written commented out and is NOT given a default
     * here: either the zero-initialised value is already correct (video width and
     * height, where 0 means "derive from mode"), or the default depends on the
     * executable's folder and finish_defaults() computes it (the three paths, and
     * user_locale). */
    const char *seed;

    /* Shown after "; <key> = " when seed is nullptr: an example, not a default. */
    const char *example;
};

/* Sections are emitted into a seeded file in the order they first appear here. */
const Setting kSettings[] = {
    /* The `so` and `obb` examples are generated from kDefaultSoName/kDefaultObbName
     * -- see example_for() -- so the documented name is always the real one. */
    {"paths", "so", nullptr, Kind::kPath, offsetof(pvz2_config_t, so_path), sizeof(g_config.so_path),
     "Where to load the game data from. Leave commented for <exe folder>/lib/<name>.\n"
     "A relative path is resolved against the folder holding the .exe.",
     nullptr, nullptr},
    {"paths", "obb", nullptr, Kind::kPath, offsetof(pvz2_config_t, obb_path),
     sizeof(g_config.obb_path), nullptr, nullptr, nullptr},
    {"paths", "save", nullptr, Kind::kPath, offsetof(pvz2_config_t, save_dir),
     sizeof(g_config.save_dir),
     "Where persisted preferences go (see persist_saves). Default <exe folder>/save.", nullptr,
     "save"},
    {"paths", "userdata", nullptr, Kind::kPath, offsetof(pvz2_config_t, userdata_dir),
     sizeof(g_config.userdata_dir),
     "Where the game's No_Backup files are stored. The launcher sets this separately\n"
     "for every player and game build. Default <exe folder>/userdata.", nullptr, "userdata"},
    {"paths", "cursor", nullptr, Kind::kPath, offsetof(pvz2_config_t, cursor_path),
     sizeof(g_config.cursor_path),
     "Custom mouse cursor image (.svg). Default cursor.svg.", nullptr,
     "cursor.svg"},
    {"paths", "sandbox_data", nullptr, Kind::kPath,
     offsetof(pvz2_config_t, sandbox_data_dir), sizeof(g_config.sandbox_data_dir),
     "Profile-local output for the optional Sandbox Toolkit diagnostics and captures.",
     nullptr, "sandbox-toolkit"},

    {"log", "verbose", nullptr, Kind::kBool, offsetof(pvz2_config_t, verbose), 0,
     "Blow-by-blow boot log: one banner per .init_array entry and lifecycle call.", "0", nullptr},
    {"log", "trace", nullptr, Kind::kBool, offsetof(pvz2_config_t, trace), 0,
     "Per-import-call trace. Extremely loud (~57 MB of stdout per run).", "0", nullptr},
    {"log", "pc_sample", nullptr, Kind::kBool, offsetof(pvz2_config_t, pc_sample), 0,
     "[pc-sample]/[HOT] instruction sampling and hot-frame slicing. This is the\n"
     "source of the \"pc=0x.... lr=0x....\" spam.",
     "0", nullptr},
    {"log", "input", nullptr, Kind::kBool, offsetof(pvz2_config_t, input), 0,
     "Per-event touch/key logging, plus a frame heartbeat with heap and audio\n"
     "health. This is the switch to turn on for a freeze or a dead click: if the\n"
     "heartbeat stops, the engine hung inside onDrawFrame; if it keeps ticking,\n"
     "the event arrived and the engine chose to ignore it.",
     "0", nullptr},
    {"log", "event_log", nullptr, Kind::kBool, offsetof(pvz2_config_t, event_log), 0,
     "M0.8.54 real-time event log in log_<session-id>.log next to the executable.\n"
     "Size-rotated parts use .part-NNN.log and are never overwritten or deleted.\n"
     "One line per event with UTC wall clock in nanoseconds,\n"
     "seconds since open, frame and thread: window/lifecycle events, every input,\n"
     "the game's own log lines, Java/JNI calls, native lifecycle calls, each frame,\n"
     "World Keys and mod actions. On by default; 0 disables it.",
     "1", nullptr},
    {"log", "event_log_mode", nullptr, Kind::kLower, offsetof(pvz2_config_t, event_log_mode),
     sizeof(g_config.event_log_mode),
     "M0.8.55 detail level for log.log:\n"
     "  normal      = sessions, windows, World Keys, saves, store, progress, HTTP, crash\n"
     "  detailed    = + input, Java calls, guest lines, native calls, resources (default)\n"
     "  deep        = + per-call arguments and IMPORT traces (with [log] trace = 1);\n"
     "                prints a warning because it costs more\n"
     "  specialized = World Keys, saves, resources, store, progress and domains such as\n"
     "                MUMMY/PLANTS/ZOMBIES when instrumented; no engine/Java noise",
     "detailed", nullptr},
    {"log", "event_log_categories", nullptr, Kind::kString,
     offsetof(pvz2_config_t, event_log_categories), sizeof(g_config.event_log_categories),
     "Optional comma list of categories to keep in log.log (for example\n"
     "\"WORLDKEYS,SAVE,INPUT\"). Empty = every category allowed by event_log_mode.",
     "", nullptr},
    {"log", "event_log_exclude", nullptr, Kind::kString, offsetof(pvz2_config_t, event_log_exclude),
     sizeof(g_config.event_log_exclude),
     "Optional comma list of categories to drop from log.log (for example\n"
     "\"JAVA,GUEST\"). CRASH is never dropped.", "", nullptr},
    {"log", "event_log_max_mb", nullptr, Kind::kUInt, offsetof(pvz2_config_t, event_log_max_mb), 0,
     "Size limit of the active session log in MiB. When reached, a new\n"
     "log_<session-id>.part-NNN.log segment starts. 0 disables size rotation.\n"
     "Default 64.", "64", nullptr},

    {"runtime", "no_page_table", nullptr, Kind::kBool, offsetof(pvz2_config_t, no_page_table), 0,
     "Route guest memory through the slow callback path (needed by watchpoints).", "0", nullptr},
    {"runtime", "heap_quarantine", nullptr, Kind::kUInt, offsetof(pvz2_config_t, heap_quarantine), 0,
     "Hold the N most-recently-freed heap blocks out of the reuse pool (0 = off).", "0", nullptr},

    {"gl", "debug_clear", nullptr, Kind::kBool, offsetof(pvz2_config_t, gl_debug_clear), 0,
     "Force a loud clear colour instead of the engine's opaque black.", "0", nullptr},
    {"gl", "no_viewport_fix", nullptr, Kind::kBool, offsetof(pvz2_config_t, gl_no_viewport_fix), 0,
     "Disable the zero-size viewport substitution.", "0", nullptr},
    {"gl", "flat_fragment", nullptr, Kind::kBool, offsetof(pvz2_config_t, gl_flat_fragment), 0,
     "Replace every fragment shader body with a constant magenta colour (bisection tool).", "0", nullptr},
    {"gl", "fragment_probe", nullptr, Kind::kUInt, offsetof(pvz2_config_t, gl_fragment_probe), 0,
     "Diagnostic fragment output: 0=original, 1=raw texture, 2=vertex colour, 3=texture times colour, 4=UV gradient,\n"
     "5=local colour without alpha multiplication, 6=local colour with the original alpha multiplication,\n"
     "7=local alpha as grey, 8=explicit RGB times vec3(alpha). Ignored when flat_fragment=1.\n"
     "Use only for rendering diagnosis.", "0", nullptr},
    {"gl", "strict", nullptr, Kind::kBool, offsetof(pvz2_config_t, gl_strict), 0,
     "Query GL state on every suspicious call and report mismatches.", "0", nullptr},

    {"cpu", "accuracy", nullptr, Kind::kLower, offsetof(pvz2_config_t, cpu_accuracy),
     sizeof(g_config.cpu_accuracy),
     "JIT accuracy. safe = exact (default). auto = the floating-point shortcuts\n"
     "yuzu uses for every game (faster; NaN payloads/FMA rounding may differ).",
     "safe", nullptr},
    {"cpu", "ignore_global_monitor", nullptr, Kind::kBool,
     offsetof(pvz2_config_t, cpu_ignore_global_monitor), 0,
     "Skip the global exclusive monitor (faster atomics, but can break code that\n"
     "shares data between threads). Experimental; only with accuracy = auto.", "0", nullptr},
    {"cpu", "fastmem", nullptr, Kind::kBool, offsetof(pvz2_config_t, cpu_fastmem), 0,
     "Let translated ARM loads/stores reach guest memory with one host instruction\n"
     "instead of a page-table lookup (exact, only faster). An access outside guest\n"
     "memory faults once and that block is retranslated the slow way.\n"
     "Turned off automatically while a memory watch is active.", "1", nullptr},
    {"video", "vsync", nullptr, Kind::kBool, offsetof(pvz2_config_t, video_vsync), 0,
     "Wait for vblank while a finite [video] fps_limit is active. On by default.\n"
     "Off keeps the frame cap but presents immediately (lower latency, possible\n"
     "tearing). fps_limit = 0 always disables vsync.", "1", nullptr},
    {"video", "mode", nullptr, Kind::kLower, offsetof(pvz2_config_t, video_mode),
     sizeof(g_config.video_mode),
     "Launch resolution. The window is always resizable and the engine re-fits\n"
     "on resize, so this is only the STARTING size.\n"
     "  mode = auto   -> match the display's aspect at a moderate base height\n"
     "                   (light on the GPU; 4:3/16:10/16:9 each get right shape)\n"
     "  mode = native -> match the display's full resolution (sharpest, heaviest)\n"
     "An explicit width AND height (both > 0) override mode and are used as-is.",
     "auto", nullptr},
    {"video", "width", nullptr, Kind::kInt, offsetof(pvz2_config_t, video_width), 0, nullptr,
     nullptr, "0"},
    {"video", "height", nullptr, Kind::kInt, offsetof(pvz2_config_t, video_height), 0, nullptr,
     nullptr, "0"},
    {"video", "fullscreen", nullptr, Kind::kBool, offsetof(pvz2_config_t, video_fullscreen), 0,
     "Start borderless-fullscreen (F11 toggles it at runtime either way).", "1", nullptr},
    {"video", "maximize_after_boot", nullptr, Kind::kBool,
     offsetof(pvz2_config_t, video_maximize_after_boot), 0,
     "Maximize only after the game surface has booted. The surface stays at the\n"
     "launch width/height (internal render resolution) and is scaled to the\n"
     "window, so a 1280x720 launch on a 1080p display renders 3.3x fewer pixels\n"
     "than a maximized boot. 0 = maximize at creation.", "0", nullptr},
    {"video", "maximized", nullptr, Kind::kBool, offsetof(pvz2_config_t, video_maximized), 0,
     "When not fullscreen, open the window maximized so the game starts at the\n"
     "size it will be played at (its picture size is fixed once it has booted).", "1", nullptr},
    {"video", "fps_limit", "fpslimit", Kind::kFps, offsetof(pvz2_config_t, fps_limit), 0,
     "Frame-rate cap, in FPS. The simulation runs off the wall clock, so a lower\n"
     "cap does not slow the game down -- it only stops the loop from redrawing as\n"
     "fast as the CPU allows and pinning a core. Vsync stays on, so what reaches\n"
     "the screen is whichever is lower, this or the monitor's refresh rate.\n"
     "  0 = no limit at all (vsync off too: tearing, one core saturated).",
     "60", nullptr},

    {"game", "user_locale", nullptr, Kind::kString, offsetof(pvz2_config_t, user_locale),
     sizeof(g_config.user_locale),
     "Locale the engine is told the device uses, as <lang>_<REGION>. Steers\n"
     "currency, store region and which localized text loads; an unavailable\n"
     "language falls back to English. The country code is taken from the part\n"
     "after '_'. Leave commented for en_US.",
     nullptr, "en_US"},
    {"game", "persist_saves", nullptr, Kind::kBool, offsetof(pvz2_config_t, persist_saves), 0,
     "Persist the game's saved settings (age gate, options) to the save folder\n"
     "so they survive a restart. Off makes every launch a clean first run.",
     "1", nullptr},
    {"game", "network", nullptr, Kind::kNetwork, offsetof(pvz2_config_t, network_status), 0,
     "What the game is told about network connectivity: none, mobile or wifi.\n"
     "Leave it at none. The port has no network stack, and telling the engine it\n"
     "is online makes the loading screen wait forever for downloads that can\n"
     "never arrive. The billing/store integration is disabled in this port.",
     "none", nullptr},

    {"mods", "mod_menu", "sandbox_toolkit", Kind::kBool,
     offsetof(pvz2_config_t, mod_menu), 0,
     "Enable the built-in Mod Menu mod (host overlay, F8), enabled per profile\n"
     "from the Launcher's Mods tab. It provides queued huge coins/gems, World Keys\n"
     "(13.5.2), capture, CSV and diagnostics. Other cheats are shown as pending\n"
     "until verified game hooks exist; old key name sandbox_toolkit is an alias.",
     "0", nullptr},
    {"mods", "keysplosion", nullptr, Kind::kBool,
     offsetof(pvz2_config_t, worldkeys_keysplosion), 0,
     "Keysplosion 5.3.1 World Keys reconstruction (host-side, per profile).\n"
     "Off by default (original mode). When on, the first valid victory of\n"
     "Ancient Egypt - Day 8 grants 10 World Keys once; each key opens any one\n"
     "of the ten remaining worlds. The opened worlds' <world>_stargate_start\n"
     "features are added to global_save_data so the map shows them. This is\n"
     "a reconstruction, not original 5.3.1 code.", "0", nullptr},
    {"mods", "resource_overlay", nullptr, Kind::kPath,
     offsetof(pvz2_config_t, resource_overlay_dir), sizeof(g_config.resource_overlay_dir),
     "Optional read-only resource override directory. Files mirror the game's\n"
     "asset paths. Leave commented to use the original OBB only. The directory\n"
     "is resolved relative to the executable when a relative path is supplied.",
     nullptr, "mod-overlays/profile"},
    {"mods", "hotpackage_overlay", nullptr, Kind::kPath,
     offsetof(pvz2_config_t, hotpackage_overlay_dir), sizeof(g_config.hotpackage_overlay_dir),
     "Optional read-only folder served as the game's own hot-package storage\n"
     "(No_Backup/hotpackagestorage, where 13.5.2 reads CDN level and data\n"
     "updates). Files mirror that layout, e.g. levels/egypt7.rton. The game\n"
     "wipes the real folder at startup; files here are never written or deleted.",
     nullptr, "mods/hotpackage"},

    {"mods", "infinite_world", nullptr, Kind::kBool, offsetof(pvz2_config_t, infinite_world), 0,
     "Show the infinite world on the map (13.5.2). It needs the data the Launcher\n"
     "makes in the hotpackage_overlay folder; without them this does nothing.", "1", nullptr},

    {"store", "catalog", nullptr, Kind::kPath,
     offsetof(pvz2_config_t, store_catalog_path), sizeof(g_config.store_catalog_path),
     "Optional profile-local catalog for the original store. Each line assigns\n"
     "one currency and one price: <market_id> = <coins|gems> <price>. Original\n"
     "coin/gem prices are preserved by default; premium/real-money products are\n"
     "never unlocked. When the catalog file is missing, a default catalog is\n"
     "generated from the OBB. Leave empty to use <userdata>/store_catalog.ini.",
     nullptr, "store_catalog.ini"},
};

/* --- small helpers --------------------------------------------------------- */

static inline std::string trim(std::string_view s) {
    auto a = s.find_first_not_of(" \t\r\n\f\v");
    if (a == std::string_view::npos) return "";
    auto b = s.find_last_not_of(" \t\r\n\f\v");
    return std::string(s.substr(a, b - a + 1));
}

static inline std::string lower(std::string_view s) {
    std::string r; r.resize(s.size());
    std::transform(s.begin(), s.end(), r.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return r;
}

int parse_bool(const std::string &v) {
    const std::string t = lower(trim(v));
    if (t == "1" || t == "true" || t == "yes" || t == "on") return 1;
    return 0; /* anything else, including empty/garbage, reads as off */
}

void *field(const Setting &s) { return (char *)&g_config + s.offset; }

/* Writes one already-trimmed value into its config field, per the row's kind. */
void store(const Setting &s, const std::string &raw) {
    switch (s.kind) {
        case Kind::kBool:
            *(int *)field(s) = parse_bool(raw);
            break;
        case Kind::kUInt:
            *(unsigned *)field(s) = (unsigned)std::strtoul(raw.c_str(), nullptr, 0);
            break;
        case Kind::kInt:
            *(int *)field(s) = (int)std::strtol(raw.c_str(), nullptr, 0);
            break;
        case Kind::kString:
        case Kind::kPath: {
            const std::string v = trim(raw);
            if (v.empty()) return; /* an empty value is "unset", not "clear it" */
            std::snprintf((char *)field(s), s.capacity, "%s", v.c_str());
            break;
        }
        case Kind::kLower: {
            const std::string v = lower(trim(raw));
            if (v.empty()) return;
            std::snprintf((char *)field(s), s.capacity, "%s", v.c_str());
            break;
        }
        case Kind::kNetwork: {
            /* Named rather than numeric because the numbers are Android's
             * (AndroidHttpProxy.GetNetworkStatus), not something a player should
             * have to know. An unrecognised word keeps the default. */
            const std::string t = lower(trim(raw));
            if (t == "wifi" || t == "on" || t == "1" || t == "true" || t == "yes")
                *(int *)field(s) = 2;
            else if (t == "mobile" || t == "cell")
                *(int *)field(s) = 1;
            else if (t == "none" || t == "off" || t == "0" || t == "false" || t == "no")
                *(int *)field(s) = 0;
            break;
        }
        case Kind::kFps: {
            const std::string t = trim(raw);
            char *end = nullptr;
            const long v = std::strtol(t.c_str(), &end, 10);
            /* A value with no digits at all (typo, empty) keeps the default rather
             * than reading as 0 and silently uncapping the loop; a real number
             * <= 0 is the documented "no limit". */
            if (end != t.c_str()) *(int *)field(s) = v > 0 ? (int)v : 0;
            break;
        }
    }
}

void apply(const std::string &section, const std::string &key, const std::string &val) {
    for (const Setting &s : kSettings) {
        if (section != s.section) continue;
        if (key != s.key && (s.alias == nullptr || key != s.alias)) continue;
        store(s, val);
        return;
    }
    /* Unknown (section, key) pairs are silently ignored -- see the header. */
}

/* Parses an already-open INI stream into g_config. */
void parse(FILE *f) {
    std::string section;
    char line[1024];
    while (std::fgets(line, sizeof(line), f) != nullptr) {
        std::string s = trim(line);
        if (s.empty() || s[0] == ';' || s[0] == '#') continue;
        if (s.front() == '[' && s.back() == ']') {
            section = lower(trim(s.substr(1, s.size() - 2)));
            continue;
        }
        const std::size_t eq = s.find('=');
        if (eq == std::string::npos) continue;
        apply(section, lower(trim(s.substr(0, eq))), s.substr(eq + 1));
    }
}

/* --- the seeded file ------------------------------------------------------- */

void write_comment(FILE *f, const char *text) {
    fputs("; ", f);
    for (const char *p = text; *p != '\0'; ++p) {
        std::fputc(*p, f);
        if (*p == '\n') fputs("; ", f);
    }
    std::fputc('\n', f);
}

/* The commented-out example value for a row that has no literal default.
 *
 * The two resource paths derive theirs from the same constants the loader falls
 * back to, keyed on the field rather than the key name. They used to be separate
 * string literals in the seeded text, and the advertised .obb name did not match
 * the one the code actually looked for. */
std::string example_for(const Setting &s) {
    if (s.offset == offsetof(pvz2_config_t, so_path)) return std::string("lib/") + kDefaultSoName;
    if (s.offset == offsetof(pvz2_config_t, obb_path)) return std::string("lib/") + kDefaultObbName;
    return s.example != nullptr ? s.example : "";
}

/* Generated from kSettings, so it documents exactly what the parser accepts and
 * exactly the values it defaults to. Best-effort: failure (read-only folder) is
 * fine, since the in-memory defaults are the same ones this file would state. */
void seed_default(const char *ini_path) {
    FILE *f = std::fopen(ini_path, "wb");
    if (f == nullptr) return;

    fputs("; PvZ 2: RE (v0.0.1) configuration.\n"
          ";\n"
          "; Written automatically on first run, with every switch at its default --\n"
          "; deleting the file changes nothing about how the game behaves. Set a value\n"
          "; to change it; booleans accept 1/0, true/false, yes/no, on/off. This is the\n"
          "; single source of truth -- the old PVZ2_* environment variables are gone.\n",
          f);

    const char *current = nullptr;
    for (const Setting &s : kSettings) {
        if (current == nullptr || std::strcmp(current, s.section) != 0) {
            current = s.section;
            std::fprintf(f, "\n[%s]\n", s.section);
        }
        if (s.comment != nullptr) write_comment(f, s.comment);
        if (s.seed != nullptr) {
            std::fprintf(f, "%s = %s\n", s.key, s.seed);
        } else {
            std::fprintf(f, "; %s = %s\n", s.key, example_for(s).c_str());
        }
    }
    std::fclose(f);
}

/* --- path resolution ------------------------------------------------------- */

void set_path(char *dst, std::size_t cap, const std::string &v) {
    std::snprintf(dst, cap, "%s", v.c_str());
}

/* base_dir with a guaranteed trailing separator (SDL_GetBasePath supplies one,
 * but be defensive), or "" when there is no base. */
std::string base_with_sep(const char *base_dir) {
    std::string base = (base_dir != nullptr) ? base_dir : "";
    if (!base.empty() && base.back() != '/' && base.back() != '\\') base.push_back('/');
    return base;
}

/* A drive-qualified ("C:/..."), UNC, or root-relative path is used verbatim;
 * anything else is treated as relative to the executable's folder, so a
 * config.ini can say `so = lib/libPVZ2.so` and still work from any CWD. */
bool is_absolute(const char *p) {
    if (p == nullptr || p[0] == '\0') return false;
    if (p[0] == '/' || p[0] == '\\') return true;
    return std::isalpha((unsigned char)p[0]) && p[1] == ':';
}

/* Gives a path field its final, concrete value: the caller's `fallback` when the
 * file set nothing, otherwise the file's value resolved against the exe folder. */
void finish_path(char *dst, std::size_t cap, const char *base_dir, const std::string &fallback) {
    if (dst[0] == '\0') {
        set_path(dst, cap, fallback);
    } else if (!is_absolute(dst)) {
        set_path(dst, cap, base_with_sep(base_dir) + dst);
    }
}

/* Optional paths must stay empty when omitted. If supplied, use the same
 * executable-relative rule as the required paths above. */
void finish_optional_path(char *dst, std::size_t cap, const char *base_dir) {
    if (dst[0] != '\0' && !is_absolute(dst))
        set_path(dst, cap, base_with_sep(base_dir) + dst);
}

/* The defaults that cannot be literals in kSettings because they depend on where
 * the executable lives. Runs after parsing, so a value from the file wins. */
void finish_defaults(const char *base_dir) {
    const std::string lib = base_with_sep(base_dir) + "lib/";
    finish_path(g_config.so_path, sizeof(g_config.so_path), base_dir, lib + kDefaultSoName);
    finish_path(g_config.obb_path, sizeof(g_config.obb_path), base_dir, lib + kDefaultObbName);
    finish_path(g_config.save_dir, sizeof(g_config.save_dir), base_dir,
                base_with_sep(base_dir) + "save");
    finish_path(g_config.userdata_dir, sizeof(g_config.userdata_dir), base_dir,
                base_with_sep(base_dir) + "userdata");
    finish_path(g_config.sandbox_data_dir, sizeof(g_config.sandbox_data_dir), base_dir,
                base_with_sep(base_dir) + "sandbox-toolkit");
    finish_optional_path(g_config.resource_overlay_dir, sizeof(g_config.resource_overlay_dir),
                         base_dir);
    finish_optional_path(g_config.hotpackage_overlay_dir,
                         sizeof(g_config.hotpackage_overlay_dir), base_dir);
    finish_optional_path(g_config.store_catalog_path, sizeof(g_config.store_catalog_path),
                         base_dir);
    /* A changed game file can bring its own data: a "mod_hotpackage" folder
     * beside the .obb. The two only work together, so that folder wins over the
     * one in config.ini (the launcher only knows the Mummy Memory one, whose
     * levels are also in it). */
    {
        const std::string obb = g_config.obb_path;
        const std::size_t cut = obb.find_last_of("/\\");
        const std::string beside = (cut == std::string::npos ? std::string() : obb.substr(0, cut + 1)) +
                                   "mod_hotpackage";
        const DWORD kind = GetFileAttributesA(beside.c_str());
        if (kind != INVALID_FILE_ATTRIBUTES && (kind & FILE_ATTRIBUTE_DIRECTORY) != 0 &&
            beside != g_config.hotpackage_overlay_dir) {
            if (g_config.hotpackage_overlay_dir[0] != '\0')
                std::printf("pvz2: [config] hotpackage_overlay '%s' not used: the .obb brings its own\n",
                            g_config.hotpackage_overlay_dir);
            set_path(g_config.hotpackage_overlay_dir, sizeof(g_config.hotpackage_overlay_dir), beside);
            std::printf("pvz2: [config] data beside the .obb: %s\n", beside.c_str());
        }
    }

    if (g_config.user_locale[0] == '\0')
        std::snprintf(g_config.user_locale, sizeof(g_config.user_locale), "en_US");
}

}  // namespace

extern "C" void pvz2_config_load(const char *ini_path, const char *base_dir) {
    g_config = pvz2_config_t{}; /* reset to all-zero before (re)reading */

    /* Every non-zero default, taken from the same strings the seeded file shows.
     * This must precede parsing so an explicit entry in the file can still
     * override it, and so a config.ini written by an OLDER build -- which has no
     * line for a newer key at all -- gets the intended default rather than a zero
     * that means something else entirely (fps_limit 0 = uncapped, network 0 =
     * offline, which used to disable the store). */
    for (const Setting &s : kSettings) {
        if (s.seed != nullptr) store(s, s.seed);
    }

    if (ini_path != nullptr) {
        FILE *f = std::fopen(ini_path, "rb");
        if (f == nullptr) { /* first run: write the documented default */
            seed_default(ini_path);
            f = std::fopen(ini_path, "rb");
        }
        if (f != nullptr) {
            parse(f);
            std::fclose(f);
        }
    }

    finish_defaults(base_dir);

#ifdef _WIN32
    /* M0.8.68 low-memory safety: 4 GB-class machines were using a 120 FPS
     * ceiling and the 1.5 GB guest address space under near-total RAM pressure.
     * This only lowers a finite frame cap; it does not change accuracy,
     * Fastmem, saves or the resolution requested by the user. The config file
     * remains unchanged and the source of this automatic limit is printed once. */
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory) &&
        (memory.ullTotalPhys >> 20) <= 4608ull &&
        g_config.fps_limit > 60) {
        g_config.fps_limit = 60;
        std::printf("config: low-memory adaptation: RAM=%llu MiB, FPS limited to 60 (original config stays unchanged)\n",
                    (unsigned long long)(memory.ullTotalPhys >> 20));
    }
#endif
}

extern "C" const pvz2_config_t *pvz2_config(void) { return &g_config; }
