/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_CONFIG_H
#define PVZ2NATIVE_CONFIG_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Runtime configuration, read once from config.ini next to the executable.
 *
 * Every debug switch defaults OFF, so a plain build (no config.ini at all) is
 * quiet and fast. The .ini is the ONLY source of truth -- the old PVZ2_*
 * environment variables are no longer consulted. See config.cpp for the parser
 * and pvz2_config_load() for how defaults and path resolution are filled in.
 *
 * C-callable on purpose: main.c (the SDL host loop) is C, and the dependency /
 * runtime shims that read these flags are C++. Both include this one header. */
typedef struct pvz2_config {
    /* [log] -- what the harness prints. */
    int verbose;        /* blow-by-blow boot log: per .init_array entry, per lifecycle call */
    int trace;          /* per-import-call trace (~57MB/run, very loud) */
    int pc_sample;      /* [pc-sample]/[HOT] instruction sampling + hot-frame slicing */
    int input;          /* per-event touch/key logging + a frame heartbeat */
    int event_log;      /* M0.8.54: session-unique real-time log, on by default */
    /* M0.8.55: log.log detail controls. Mode is one of normal, detailed (the
     * M0.8.54 behaviour), deep (adds call arguments and per-import traces when
     * [log] trace = 1; warns about cost) or specialized (World Keys, saves,
     * resources, store, progress; less engine noise), discovery (observe unknown
     * elements, functions, objects, structures) or forensic (intensive temporary
     * capture for one operation, failure or hard sequence). `event_log_categories` is
     * an optional comma whitelist; `event_log_exclude` a comma blacklist
     * (CRASH is always kept). `event_log_max_mb` starts a new unique part at
     * the size limit (0 = no size-based rotation). */
    char event_log_mode[16];
    char event_log_categories[192];
    char event_log_exclude[192];
    unsigned event_log_max_mb;

    /* [runtime] -- how the emulator behaves. */
    int no_page_table;        /* route guest memory through the slow callback path */
    unsigned heap_quarantine; /* hold the N most-recently-freed heap blocks out of reuse */

    /* [gl] -- rendering diagnostics. */
    int gl_debug_clear;     /* force a loud clear colour instead of the engine's black */
    int gl_no_viewport_fix; /* disable the zero-size viewport substitution */
    int gl_flat_fragment;   /* replace every fragment shader body with constant magenta */
    unsigned gl_fragment_probe; /* 0=off, 1=texture, 2=vertex colour, 3=texture*colour, 4=UV, 5=local no-alpha, 6=local alpha, 7=alpha grey, 8=explicit vec3 alpha multiply */
    int gl_strict;          /* query GL state on every suspicious call */

    /* [game] -- what the engine is told about the "device".
     *
     * The Java locale, e.g. "en_US" or "es_AR". Info_SysGetUserLocale returns it
     * verbatim, and Info_SysGetCountryCodeString derives the country from the
     * part after '_'. It steers currency, store region and localized text; a
     * value the .obb has no translation for just falls back to English, so any
     * <lang>_<REGION> string is safe. Empty -> "en_US". */
    char user_locale[32];

    /* [video] -- how the window and the guest surface are sized.
     *
     * mode picks the launch resolution when width/height are left at 0:
     *   "auto"   -- match the primary display's ASPECT at a moderate base height
     *               (kAutoBaseHeight), so proportions are right without the GPU
     *               cost of a full-native surface. The default.
     *   "native" -- match the display's full resolution.
     * An explicit width AND height (both > 0) override mode and are used verbatim.
     * The window is always resizable and the engine re-fits on resize, so this is
     * only the STARTING size. fullscreen starts the window borderless-fullscreen
     * (F11 toggles it at runtime either way). */
    /* M0.8.45: JIT accuracy. "safe" (default) = dynarmic's safe optimizations
     * only. "auto" adds the three floating-point shortcuts yuzu's "Auto" CPU
     * accuracy enables for every game (unfused FMA, standard FPCR ignored for
     * ASIMD, inaccurate NaN payloads). cpu_ignore_global_monitor additionally
     * skips the global exclusive monitor (Eden's Auto has it; it can break
     * multithreaded atomics, so it is separate and off by default). */
    char cpu_accuracy[16];
    int cpu_ignore_global_monitor;
    /* M0.8.46: dynarmic fastmem -- translated loads/stores address guest memory
     * as one host instruction (base + vaddr) instead of a page-table lookup.
     * Needs the guest buffer at the start of a 4 GiB reservation (see
     * pvz2_elf_load); off automatically while a memory watch is requested. */
    int cpu_fastmem;
    char video_mode[16];
    int video_width;
    int video_height;
    int video_fullscreen;
    /* M0.8.45: when not fullscreen, open the window already maximized, so the
     * game boots at the size it will be played at. The game's surface never
     * changes after the boot (a phone never resizes under a running game). */
    int video_maximized;

    /* Present with vsync when the frame cap is finite. On by default. Off lets
     * the frame limiter pace to [video] fps_limit without waiting for vblank;
     * useful on a 30 FPS profile or when the compositor adds latency. A cap of
     * 0 still disables vsync by definition. */
    int video_vsync;

    /* Maximize the window only AFTER the guest surface has booted. The surface
     * is fixed at the launch size, so a small [video] width/height becomes an
     * internal render resolution and the finished frame is scaled to the
     * maximized window. 0 = maximize at creation, as before. */
    int video_maximize_after_boot;

    /* Frame-rate cap, in presented frames per second.
     *
     * The engine advances its simulation from the wall clock (gettimeofday), not
     * from a frame count, so presenting fewer frames does NOT slow the game
     * down -- it only stops the loop from re-running onDrawFrame as fast as the
     * CPU allows and pinning a core at 100%.
     *
     *   > 0 -- pace the loop to at most this many frames per second. Vsync stays
     *          on, so the rate that actually reaches the screen is the LOWER of
     *          this and the display's refresh rate.
     *   0   -- no cap at all: vsync is switched off too and frames are presented
     *          as fast as the machine manages (tearing, one core saturated).
     * Anything negative reads as 0. Default 60 -- stated once, in kSettings in
     * config.cpp, which is also what the generated config.ini is written from. */
    int fps_limit;

    /* What AndroidHttpProxy.GetNetworkStatus() reports to the engine:
     *   0 -- no network        1 -- mobile        2 -- Wi-Fi
     *
     * Defaults to 0 and should stay there: this port has no network stack, and a
     * connected answer makes the boot hang on the loading screen waiting for
     * downloads that can never arrive (measured on 4.5.2, not theorised).
     *
     * It is configurable only for diagnosing builds that require a particular
     * device-network response. No purchase logic is patched and no billing
     * provider is emulated; purchase hooks always report unavailable. */
    int network_status;

    /* Persist the engine's key/value store (its SharedPreferences equivalent) to
     * save_dir, so settings that must survive a restart -- the age gate above
     * all -- actually do. Off makes every launch a clean first run. Default ON. */
    int persist_saves;

    /* [paths] -- keys `so`, `obb`, `save` and `userdata`. Always concrete after
     * load: unset values resolve under the executable's folder. `save` stores
     * launcher/runtime preferences; `userdata` receives the game's No_Backup
     * files and must be isolated per player/build by the launcher. */
    char so_path[512];
    char obb_path[512];
    char save_dir[512];
    char userdata_dir[512];
    char cursor_path[512];
    char sandbox_data_dir[512];
    /* [mods] optional, profile-scoped read-only resource override directory. */
    char resource_overlay_dir[512];
    /* [mods] optional read-only files served as the game's own
     * No_Backup/hotpackagestorage/ content (its CDN hot-package folder). */
    char hotpackage_overlay_dir[512];

    /* [mods] mod_menu (old spelling sandbox_toolkit accepted as alias):
     * enables the built-in Mod Menu mod, a host overlay opened with F8. It
     * offers diagnostics, capture and queued huge coins/gems requests; pending
     * requests are applied to pp.dat at the next launch before the game starts. */
    int mod_menu;

    /* [mods] -- Keysplosion 5.3.1 World Keys reconstruction (host-side). Off
     * by default (original mode). When enabled (13.5.2 only), the engine
     * reads the profile's pp.dat: the first completed Egypt Gargantuar level
     * (event 6 = Day 6 in 13.5.2; Day 8 = egypt8 before the Egypt
     * reorganisation) grants 10 World Keys once, kept in
     * <userdata>/worldkeys_state.json. Each world opened with a key adds its
     * "<world>_stargate_start" feature id to pp.dat "gf", the same feature
     * the game grants with a world key. */
    int worldkeys_keysplosion;

    /* [mods] infinite_world: show the infinite world, when the hot-package folder brings it. */
    int infinite_world;

    /* [store] optional profile-local catalog for the original store. Empty uses
     * <userdata>/store_catalog.ini. When the catalog file is missing (explicit
     * path or default path), the runtime writes a default catalog with the
     * original coin/gem products before applying it. */
    char store_catalog_path[512];
} pvz2_config_t;

/* Base height the "auto" video mode scales the display aspect to. 540 keeps the
 * fragment load close to the original fixed 960x540 while giving 4:3/16:10/16:9
 * displays each their correct proportions. */
#define PVZ2_AUTO_BASE_HEIGHT 540

/* Loads config.ini from `ini_path` (may be NULL or missing -> all defaults).
 * Any path left unset in the file is resolved against `base_dir` (the
 * executable's directory, normally with a trailing separator) as
 * base_dir + "lib/" + default name. Call once, early, before
 * pvz2_session_start. Safe to call again to reload. */
void pvz2_config_load(const char *ini_path, const char *base_dir);

/* The loaded config. Never NULL: before pvz2_config_load runs it returns an
 * all-defaults (all-off, empty paths) instance, so shim code can read it
 * unconditionally without an init check. */
const pvz2_config_t *pvz2_config(void);

#ifdef __cplusplus
}  /* extern "C" */
#endif

#endif
