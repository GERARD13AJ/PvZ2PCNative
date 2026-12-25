/* SPDX-License-Identifier: MIT */
/* Frame pacing -- see include/pvz2native/gfx/frame_limiter.h.
 *
 * Split out of main.c for the same reason as video_mode.c: the loop only wants
 * "wait until the next frame is due", and the reasoning behind the wait (why
 * vsync stays on under a finite cap, why the deadline is absolute rather than a
 * per-frame sleep) is worth keeping in one place.
 */

#include <pvz2native/gfx/frame_limiter.h>

#include <pvz2native/config.h>

#include <SDL.h>

#include <stdio.h>

/* Performance-counter ticks one frame is allowed to take; 0 means uncapped. */
static Uint64 g_frame_ticks = 0;
static Uint64 g_perf_freq = 1;

/* Absolute deadline for the next present, in performance-counter ticks. Kept
 * absolute and advanced by exactly one frame each time so that a wait which
 * returns early (SDL_Delay only resolves to a millisecond) is compensated by
 * the next one, and the long-run average lands on the requested rate. 0 until
 * the first wait anchors it. */
static Uint64 g_next_frame = 0;

/* The FPS the player really sees: the cap, or the display's refresh rate when
 * vsync is on and the screen is slower. 0 means no cap. */
int pvz2_frame_limit_effective_fps(int fps, int refresh, int vsync) {
    if (fps <= 0) return 0;
    if (vsync && refresh > 0 && refresh < fps) return refresh;
    return fps;
}

int pvz2_frame_limit_selftest(void) {
    struct { int fps, refresh, vsync, want; } cases[] = {
        {144, 60, 1, 60},    /* a 60 Hz screen with vsync caps a 144 cap (the user's report) */
        {144, 144, 1, 144},  /* a 144 Hz screen reaches 144 */
        {144, 60, 0, 144},   /* without vsync the screen does not cap it */
        {60, 144, 1, 60},    /* a cap below the refresh stays at the cap */
        {144, 165, 1, 144},  /* a faster screen does not raise the cap */
        {144, 0, 1, 144},    /* an unknown refresh does not invent a cap */
        {0, 60, 1, 0},       /* 0 and below mean no cap */
        {-1, 60, 1, 0},
    };
    int failed = 0;
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const int got = pvz2_frame_limit_effective_fps(cases[i].fps, cases[i].refresh, cases[i].vsync);
        const int ok = got == cases[i].want;
        if (!ok) ++failed;
        printf("frame-limit-selftest: %s fps=%d refresh=%d vsync=%d -> %d (want %d)\n",
               ok ? "PASS" : "FAIL", cases[i].fps, cases[i].refresh, cases[i].vsync, got, cases[i].want);
    }
    printf("frame-limit-selftest: %u/%d %s\n", (unsigned)(sizeof(cases) / sizeof(cases[0])) - failed,
           (int)(sizeof(cases) / sizeof(cases[0])), failed ? "FAIL" : "PASS");
    return failed ? 1 : 0;
}

void pvz2_frame_limit_init(void) {
    const int fps = pvz2_config()->fps_limit;

    g_perf_freq = SDL_GetPerformanceFrequency();
    if (g_perf_freq == 0) g_perf_freq = 1;
    g_next_frame = 0;

    SDL_DisplayMode display;
    const int has_display = SDL_GetDesktopDisplayMode(0, &display) == 0 && display.refresh_rate > 0;
    if (has_display) {
        printf("video: display 0 is %dx%d at %d Hz\n", display.w, display.h, display.refresh_rate);
    } else {
        printf("video: display refresh rate not known; the cap alone decides\n");
    }

    if (fps <= 0) {
        /* "Unlimited" has to mean unlimited, so vsync goes too -- leaving it on
         * would cap the loop at the refresh rate and make 0 a synonym for
         * whatever the monitor does. */
        SDL_GL_SetSwapInterval(0);
        g_frame_ticks = 0;
        printf("video: frame limit off (vsync off, presenting as fast as the machine manages)\n");
        return;
    }

    /* Vsync stays ON under a finite cap unless the user turns it off: it is what
     * keeps the presented frame whole (no tearing), and the wait below only has
     * to do anything when the cap is BELOW the refresh rate. So the effective
     * rate is min(cap, refresh). Adaptive vsync first (no stutter when a frame
     * misses vblank), plain vsync if the driver lacks it. */
    const int vsync = pvz2_config()->video_vsync != 0;
    if (!vsync) {
        SDL_GL_SetSwapInterval(0);
    } else if (SDL_GL_SetSwapInterval(-1) != 0) {
        SDL_GL_SetSwapInterval(1);
    }
    g_frame_ticks = g_perf_freq / (Uint64)fps;
    printf("video: frame limit %d FPS (vsync %s, so the display's refresh rate can cap it lower)\n",
           fps, vsync ? "on" : "off");
    if (has_display) {
        const int shown = pvz2_frame_limit_effective_fps(fps, display.refresh_rate, vsync);
        if (shown < fps) {
            printf("video: WARNING: the limit is %d FPS but the display is at %d Hz with vsync on: "
                   "at most %d FPS can be shown. Set the screen to %d Hz in Windows or turn vsync off.\n",
                   fps, display.refresh_rate, shown, fps);
        } else {
            printf("video: with vsync %s this display allows the whole %d FPS\n", vsync ? "on" : "off", shown);
        }
    }
}

void pvz2_frame_limit_wait(void) {
    if (g_frame_ticks == 0) return;

    const Uint64 now = SDL_GetPerformanceCounter();
    if (g_next_frame == 0) { /* first frame: nothing to wait for, just anchor */
        g_next_frame = now + g_frame_ticks;
        return;
    }

    if (now < g_next_frame) {
        /* Sleep, never spin. A busy-wait would burn the CPU this cap exists to
         * save, and sub-millisecond accuracy buys nothing here: the swap already
         * pins the frame to a vblank, and the absolute deadline keeps the
         * average exact even when SDL_Delay returns up to a millisecond early. */
        const Uint32 ms = (Uint32)(((g_next_frame - now) * 1000) / g_perf_freq);
        if (ms > 0) SDL_Delay(ms);
    }

    g_next_frame += g_frame_ticks;

    /* Already past the new deadline: the machine is running slower than the cap,
     * or the loop just came back from a stall (a load screen, a window drag).
     * Re-anchor instead of carrying the missed deadlines forward, which would
     * make the loop sprint through a burst of unpaced frames to "catch up". */
    const Uint64 after = SDL_GetPerformanceCounter();
    if (g_next_frame < after) g_next_frame = after + g_frame_ticks;
}
