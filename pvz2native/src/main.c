/* SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <string.h>
#ifdef __linux__
#include <unistd.h>
#include <pthread.h>
#endif
#include <SDL.h>
#include <glad/gl.h>
#include <pvz2native/config.h>
#include <pvz2native/gfx/frame_limiter.h>
#include <pvz2native/gfx/cursor.h>
#include <pvz2native/gfx/gl_requirements.h>
#include <pvz2native/gfx/video_mode.h>
#include <pvz2native/input/input_queue.h>
#include <pvz2native/pvz2_session.h>
#include <pvz2native/surface.h>

/* Set once the window exists, so coordinate mapping and boot-time pump can read it. */
static SDL_Window *g_window = NULL;

/* Input arrives in logical window pixels (SDL_GetWindowSize), but the GL
 * surface and engine render at the drawable size (SDL_GL_GetDrawableSize). On
 * HiDPI / Retina or Wayland scaled displays, these differ, so mouse coordinates
 * must be scaled to drawable coordinates so clicks land on the rendered pixels. */
static int to_render_x(int x) {
    if (!g_window) return x;
    int ww = 0, wh = 0, dw = 0, dh = 0;
    SDL_GetWindowSize(g_window, &ww, &wh);
    SDL_GL_GetDrawableSize(g_window, &dw, &dh);
    return (ww > 0 && dw > 0) ? (int)((int64_t)x * dw / ww) : x;
}
static int to_render_y(int y) {
    if (!g_window) return y;
    int ww = 0, wh = 0, dw = 0, dh = 0;
    SDL_GetWindowSize(g_window, &ww, &wh);
    SDL_GL_GetDrawableSize(g_window, &dw, &dh);
    return (wh > 0 && dh > 0) ? (int)((int64_t)y * dh / wh) : y;
}

/* Turns one SDL event into a guest input event.
 *
 * The engine has exactly one input channel -- UI_ProcessEvents -- so
 * everything funnels through the queue and is serialised there once per frame.
 *
 * Only ENTER and BACKSPACE are sent as key events, because the engine's
 * CharToKeyCode maps every other keycode to 0 and drops it; printable
 * characters have to arrive as SDL_TEXTINPUT text instead. ESCAPE is
 * deliberately NOT mapped to Android's BACK key: it already means "quit" here,
 * and having one key do both would make the window impossible to close once
 * the game starts consuming input. */
static void feed_input_event(const SDL_Event *e) {
    switch (e->type) {
        case SDL_MOUSEBUTTONDOWN:
            if (e->button.button == SDL_BUTTON_LEFT) {
                pvz2_input_push_touch(PVZ2_TOUCH_DOWN, to_render_x(e->button.x), to_render_y(e->button.y));
            }
            break;
        case SDL_MOUSEBUTTONUP:
            if (e->button.button == SDL_BUTTON_LEFT) {
                pvz2_input_push_touch(PVZ2_TOUCH_UP, to_render_x(e->button.x), to_render_y(e->button.y));
            }
            break;
        case SDL_MOUSEMOTION:
            /* A mouse with no button held has no touch equivalent; sending it
             * would look to the engine like a finger dragging across the
             * screen at all times. */
            if (e->motion.state & SDL_BUTTON_LMASK) {
                pvz2_input_push_touch(PVZ2_TOUCH_MOVE, to_render_x(e->motion.x), to_render_y(e->motion.y));
            }
            break;
        case SDL_TEXTINPUT:
            pvz2_input_push_text(e->text.text);
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP: {
            int code = 0;
            if (e->key.keysym.sym == SDLK_RETURN || e->key.keysym.sym == SDLK_KP_ENTER) {
                code = PVZ2_KEY_ENTER;
            } else if (e->key.keysym.sym == SDLK_BACKSPACE) {
                code = PVZ2_KEY_DEL;
            }
            if (code != 0) pvz2_input_push_key(code, e->type == SDL_KEYDOWN ? 1 : 0);
            break;
        }
        default:
            break;
    }
}

/* SDL only delivers SDL_TEXTINPUT while text input is active, so this is what
 * makes typing reach the game -- driven by the engine's own
 * Device_ShowKeyboard/Device_HideKeyboard calls. */
static void sync_text_input(void) {
    int wanted = pvz2_input_keyboard_wanted();
    SDL_bool active = SDL_IsTextInputActive();
    if (wanted && !active) {
        SDL_StartTextInput();
    } else if (!wanted && active) {
        SDL_StopTextInput();
    }
}

static int g_quit_requested = 0;

/* Current borderless-fullscreen state; F11 toggles it. */
static int g_fullscreen = 0;

/* Flipped once pvz2_session_start returns. While 0 the window title shows the
 * boot progress (the boot is minutes of dark window and this is the only sign
 * it is alive); once 1 the title shows the live FPS instead. */
static int g_booted = 0;

/* Re-reads the window's drawable size and re-renders the game at it. Publishing
 * the size is immediate, so THIS frame already fills the window and the touch
 * mapping is right straight away; only re-running onSurfaceChanged is deferred to
 * the frame thread, because it is a guest call.
 *
 * The touch space is deliberately NOT moved -- pvz2_surface_set freezes it at the
 * launch size on its first call, which is the whole reason that rule lives in the
 * surface module instead of here. */
static void update_window_size(void) {
    if (!g_window) return;
    int dw = 0, dh = 0;
    SDL_GL_GetDrawableSize(g_window, &dw, &dh);
    if (dw > 0 && dh > 0) {
        pvz2_surface_set((uint32_t)dw, (uint32_t)dh);
        pvz2_session_request_resize();
    }
}

/* Closing the window has to take effect immediately. The boot runs for many
 * seconds inside a single guest call that cannot be unwound, so setting a flag
 * would leave the window on screen -- ignoring the close -- until the boot
 * finishes. Exiting straight from the event handler is the only way to make the
 * X button respond during startup; the OS reclaims everything. */
static void handle_quit(void) {
    pvz2_cleanup_custom_cursor();
    fflush(stdout);
    exit(0);
}

/* F11 toggles borderless fullscreen. FULLSCREEN_DESKTOP (not real fullscreen)
 * keeps the desktop resolution and just borderlessly fills the screen, which
 * avoids a mode switch and plays well with the compositor scaling. The size
 * change it causes arrives as SDL_WINDOWEVENT_SIZE_CHANGED, so update_window_size
 * re-fits the engine the same way an ordinary resize does -- nothing extra here. */
static void toggle_fullscreen(void) {
    if (!g_window) return;
    g_fullscreen = !g_fullscreen;
    SDL_SetWindowFullscreen(g_window, g_fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

/* The single place an SDL event turns into an action. Both drain sites -- the
 * boot-time host_pump and the steady-state loop -- route through here so quit,
 * F11 and resize behave identically in both, and adding a shortcut is a one-line
 * change in one function rather than two that have to be kept in sync. */
static void handle_sdl_event(const SDL_Event *e) {
    if (e->type == SDL_QUIT ||
        (e->type == SDL_KEYDOWN && e->key.keysym.sym == SDLK_ESCAPE)) {
        handle_quit();
    } else if (e->type == SDL_KEYDOWN && e->key.keysym.sym == SDLK_F11 && e->key.repeat == 0) {
        toggle_fullscreen();
    } else if (e->type == SDL_WINDOWEVENT &&
               (e->window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                e->window.event == SDL_WINDOWEVENT_RESIZED ||
                e->window.event == SDL_WINDOWEVENT_MAXIMIZED ||
                e->window.event == SDL_WINDOWEVENT_RESTORED)) {
        update_window_size();
    }
    /* Also fed to the input queue: F11/ESC map to no guest key, so this is safe,
     * and anything typed or clicked during the boot still reaches the engine. */
    feed_input_event(e);
}

/* Once-per-half-second FPS in the window title, from real presented frames.
 * This replaced the old per-frame "Native_onDrawFrame[N]" status text, which
 * churned a mutex and a SetWindowTitle every frame. Measured off the wall clock,
 * so it is honest about dropped/duplicated frames. */
static void update_fps_title(void) {
    static Uint32 window_start = 0;
    static int frames = 0;
    static int started = 0;
    Uint32 now = SDL_GetTicks();
    if (!started) { window_start = now; started = 1; }
    ++frames;
    Uint32 elapsed = now - window_start;
    if (elapsed >= 500) {
        double fps = (double)frames * 1000.0 / (double)elapsed;
        char title[64];
        SDL_snprintf(title, sizeof(title), "PvZ 2: RE - %.0f FPS", fps);
        if (g_window) SDL_SetWindowTitle(g_window, title);
        frames = 0;
        window_start = now;
    }
}

/* Called from inside long guest calls (see pvz2_session_set_host_pump). The
 * boot sequence runs for minutes in one call, so without draining the message
 * queue the OS marks the window "Not responding" for all of startup. Rate
 * limited because it is invoked on every JIT slice boundary, which during
 * instruction-level tracing is every few dozen ticks. */
static void host_pump(void) {
    static Uint32 last_pump = 0;
    Uint32 now = SDL_GetTicks();
    if (now - last_pump < 100) return;
    last_pump = now;

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        /* The boot runs for seconds inside a single guest call, so events
         * (including a close or an F11) have to be acted on here too, not just
         * in the steady-state loop -- hence the shared handler. */
        handle_sdl_event(&event);
    }
    sync_text_input();

    /* The boot takes minutes behind a dark window; without this there is no way
     * to tell a working startup from a hang. Only while booting: once the game
     * is running the steady-state loop owns the title and shows the FPS instead
     * (host_pump still runs between JIT slices inside a frame, so this guard is
     * what stops it from fighting update_fps_title over the title). Title updates
     * need no GL, so they are safe while the guest owns the context. */
    if (g_window && !g_booted) {
        char status[160];
        char title[224];
        pvz2_session_status(status, sizeof(status));
        SDL_snprintf(title, sizeof(title), "PvZ 2: RE - %s", status);
        SDL_SetWindowTitle(g_window, title);
    }

    /* Deliberately no SDL_GL_SwapWindow here. The guest owns the GL state, so
     * we cannot redraw, and swapping without drawing just flips between the
     * two buffers -- one holding the colour painted before the boot, the other
     * undefined -- which reads on screen as a dark tone that keeps changing.
     * The single clear+swap done before the boot already painted the window;
     * draining the message queue is all that is needed to keep it alive. */
}

#ifdef __linux__
static int g_orig_stdout = -1;
static FILE *g_log_file = NULL;
static int g_pipe_fds[2] = {-1, -1};
static pthread_t g_logger_thread;

static void *logger_thread_func(void *arg) {
    char buf[1024];
    ssize_t n;
    while ((n = read(g_pipe_fds[0], buf, sizeof(buf))) > 0) {
        if (g_orig_stdout >= 0) {
            write(g_orig_stdout, buf, n);
        }
        if (g_log_file) {
            fwrite(buf, 1, n, g_log_file);
            fflush(g_log_file);
        }
    }
    return NULL;
}
#endif

static void init_session_logger(const char *base_path) {
    char log_dir[1024];
    SDL_snprintf(log_dir, sizeof(log_dir), "%slog", base_path ? base_path : "");
#ifdef _WIN32
    _mkdir(log_dir);
#else
    mkdir(log_dir, 0777);
#endif

    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char timestamp[64];
    if (tm_info) {
        strftime(timestamp, sizeof(timestamp), "%Y-%m-%d_%H-%M-%S", tm_info);
    } else {
        SDL_snprintf(timestamp, sizeof(timestamp), "%ld", (long)now);
    }

    char log_path[1024];
    SDL_snprintf(log_path, sizeof(log_path), "%s/pvz2_session_%s.log", log_dir, timestamp);

#ifdef __linux__
    g_orig_stdout = dup(STDOUT_FILENO);
    g_log_file = fopen(log_path, "w");
    if (g_log_file) {
        fprintf(g_log_file, "=== PvZ 2: RE Session Log (%s) ===\n", timestamp);
        fflush(g_log_file);
    }
    if (pipe(g_pipe_fds) == 0) {
        pthread_create(&g_logger_thread, NULL, logger_thread_func, NULL);
        dup2(g_pipe_fds[1], STDOUT_FILENO);
        dup2(g_pipe_fds[1], STDERR_FILENO);
        setvbuf(stdout, NULL, _IOLBF, 0);
        setvbuf(stderr, NULL, _IOLBF, 0);
    }
#else
    freopen(log_path, "w", stdout);
    freopen(log_path, "w", stderr);
#endif
}

/* There are no configuration flags: config.ini next to the executable is the
 * single source of truth, and it documents itself (it is written on first run
 * with every switch at its default). This exists so `--help` says that, rather
 * than the older behaviour of accepting --game/--home and silently ignoring
 * them -- nothing had read those two since the harness moved to config.ini. */
static void print_usage(const char *argv0) {
    printf("%s\n", argv0);
    printf("\n");
    printf("No command-line options. Everything is configured through config.ini\n");
    printf("in the same folder as the executable; it is created on first run with\n");
    printf("every setting at its default and a comment explaining each one.\n");
    printf("\n");
    printf("  [paths] so, obb, save     where the game data lives\n");
    printf("  [video] mode, fps_limit   launch resolution and frame cap\n");
    printf("  [game]  user_locale       which language the engine loads\n");
    printf("  [log]   input, verbose    diagnostics\n");
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
        }
    }

    char *base_path_log = SDL_GetBasePath();
    init_session_logger(base_path_log ? base_path_log : "");
    if (base_path_log) SDL_free(base_path_log);

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        printf("SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    /* Read config.ini from the folder the .exe lives in, and resolve the game
     * data paths relative to it (<exe>/lib/...) unless the file overrides them.
     * SDL_GetBasePath returns that folder with a trailing separator. */
    char *base_path = SDL_GetBasePath();
    char ini_path[1024];
    SDL_snprintf(ini_path, sizeof(ini_path), "%sconfig.ini", base_path ? base_path : "");
    pvz2_config_load(ini_path, base_path ? base_path : "");
    if (base_path) SDL_free(base_path);
    const pvz2_config_t *cfg = pvz2_config();
    printf("so=%s\n", cfg->so_path);
    printf("obb=%s\n", cfg->obb_path);

    /* PvZ2's .so only imports gl* symbols, never egl* -- on real Android the
     * Java-side GLSurfaceView owns EGL context creation and the native side
     * just receives an already-current context in onSurfaceCreated. SDL's
     * GL context here plays that same role. GL2.0 compatibility profile
     * (matches the root CMakeLists' `glad_add_library` config) keeps both the
     * fixed-function pipeline (matrix stack, client-state arrays) GLES1.1
     * code needs and the shader entry points GLES2 code needs. */
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

    /* The launch resolution, resolved from [video] (auto-aspect by default) and
     * the display -- see gfx/video_mode. This first pvz2_surface_set is also what
     * freezes the touch space, and it has to happen before pvz2_session_start so
     * the guest surface starts at the same size. The window stays freely resizable
     * and update_window_size re-fits the engine on any later resize. */
    int launch_w = 0, launch_h = 0, start_fullscreen = 0;
    pvz2_choose_window_size(&launch_w, &launch_h, &start_fullscreen);
    pvz2_surface_set((uint32_t)launch_w, (uint32_t)launch_h);
    printf("video: launching at %dx%d%s\n", launch_w, launch_h,
           start_fullscreen ? " (fullscreen)" : "");
    SDL_Window *window = SDL_CreateWindow("PvZ 2: RE", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                           launch_w, launch_h,
                                           SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (!window) {
        printf("SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_GLContext gl_context = SDL_GL_CreateContext(window);
    if (!gl_context) {
        printf("SDL_GL_CreateContext failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_GL_MakeCurrent(window, gl_context);

    /* Cap the frame rate ([video] fps_limit, vsync + pacing -- see gfx/frame_limiter).
     * The engine advances its simulation from the real wall clock (gettimeofday),
     * not from a frame count, so presenting fewer frames does NOT slow the game
     * down -- it only stops the loop from spinning onDrawFrame thousands of times
     * a second and pinning a core at 100%. That is the single biggest win for a
     * weak CPU like the N2805: it drops the per-second work by roughly the ratio
     * of that uncapped rate to the capped one. */
    pvz2_frame_limit_init();

    int glad_version = gladLoadGL((GLADloadfunc)SDL_GL_GetProcAddress);
    if (glad_version == 0) {
        printf("gladLoadGL failed to load any GL functions\n");
        SDL_GL_DeleteContext(gl_context);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    printf("GL context ready: %s (loaded via glad %d.%d)\n", (const char *)glGetString(GL_VERSION),
           GLAD_VERSION_MAJOR(glad_version), GLAD_VERSION_MINOR(glad_version));

    /* Verify the GPU can actually run the engine (OpenGL 2.0 + framebuffer
     * objects) BEFORE loading the .so. A GPU that falls short is shown a message
     * box naming it and the versions, then the app exits cleanly instead of
     * booting for seconds only to render a silent black window. Running this also
     * latches the GLSL dialect the shader shim will emit (120 vs 130). */
    if (!pvz2_gl_check_requirements(window)) {
        SDL_GL_DeleteContext(gl_context);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    /* Apply the configured fullscreen state now that the window and context
     * exist; the resulting size change is handled like any other resize. */
    if (start_fullscreen) {
        g_fullscreen = 1;
        SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
    }

    /* Resolved from config.ini above: <exe>/lib/libPVZ2.so by default, or the
     * [paths] so override. The matching .obb is resolved the same way and read
     * by the VFS layer from the config. */
    const char *so_path = cfg->so_path;

    /* Paint a defined colour before the (multi-minute) boot so the window
     * shows something deliberate rather than uninitialised backbuffer, then
     * let the boot keep the message queue drained through host_pump. */
    g_window = window;
    pvz2_init_custom_cursor();
    int dw = 0, dh = 0;
    SDL_GL_GetDrawableSize(window, &dw, &dh);
    if (dw > 0 && dh > 0) {
        pvz2_surface_set((uint32_t)dw, (uint32_t)dh);
    }
    glClearColor(0.06f, 0.07f, 0.10f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    SDL_GL_SwapWindow(window);
    SDL_PumpEvents();

    pvz2_session_set_host_pump(host_pump);
    pvz2_session_t *session = pvz2_session_start(so_path);
    /* Nonzero exit when the session never started -- a missing .so, or a build
     * of the game whose addresses we do not have (see src/game/symbols.cpp). */
    int exit_code = session ? 0 : 1;

    /* Boot is done: from here the title shows FPS, not boot progress. */
    g_booted = 1;

    if (session) {
        /* The window's real drawable size (HiDPI can differ from the requested
         * size), handed to the compositor before the first frame. */
        update_window_size();

        /* host_pump may already have seen a close during the boot. */
        int running = !g_quit_requested;
        while (running) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                handle_sdl_event(&event);
            }
            sync_text_input();
            if (!running || g_quit_requested) break;

            /* The guest renders its scene into an offscreen FBO and composites
             * it to the default framebuffer with a degenerate (zero-width)
             * viewport, so it never actually writes the backbuffer. With
             * double buffering, swapping every frame then alternates between
             * two buffers holding different stale content, which reads on
             * screen as flicker. Clearing here gives a stable window until the
             * composite works; the guest binds its own FBO immediately after,
             * so this does not disturb its rendering. */
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glClearColor(0.06f, 0.07f, 0.10f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            /* The guest issues its GL calls into the context made current on
             * this thread, so the frame has to run here, between the pump and
             * the swap -- not on a worker. */
            if (!pvz2_session_frame(session)) break;
            SDL_GL_SwapWindow(window);
            update_fps_title();
            /* After the swap and the title, so the wait is the last thing in the
             * frame and the FPS shown is measured over the paced interval. */
            pvz2_frame_limit_wait();
        }
        pvz2_session_end(session);
    }

    pvz2_cleanup_custom_cursor();
    SDL_GL_DeleteContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return exit_code;
}
