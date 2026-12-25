/* SPDX-License-Identifier: MIT */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
/* Declared here instead of <windows.h> to avoid macro clashes with SDL.h. */
__declspec(dllimport) void __stdcall RaiseException(unsigned long code, unsigned long flags,
                                                    unsigned long nargs, const void *args);
#endif
#ifdef __linux__
#include <unistd.h>
#include <pthread.h>
#endif
#include <SDL.h>
#include <glad/gl.h>
#include <pvz2native/config.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/diagnostics/verify.h>
#include <pvz2native/runtime/guest_trace.h>
#include <pvz2native/runtime/worldkeys.h>
#include <pvz2native/gfx/frame_limiter.h>
#include <pvz2native/gfx/cursor.h>
#include <pvz2native/gfx/gl_requirements.h>
#include <pvz2native/gfx/video_mode.h>
#include <pvz2native/input/input_queue.h>
#include <pvz2native/input/host_controls.h>
#include <pvz2native/mods/sandbox_toolkit.h>
#include <pvz2native/mods/level_tools.h>
#include <pvz2native/mods/worldkeys_map.h>
#include <pvz2native/mods/mod_menu_resources.h>
#include <pvz2native/pvz2_session.h>
#include <pvz2native/surface.h>

/* M0.8.43: only for the PVZ2_SNAPSHOT_FRAMES diagnostic (PNG of the window). */
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

/* Set once the window exists, so coordinate mapping and boot-time pump can read it. */
static SDL_Window *g_window = NULL;

/* Input arrives in logical window pixels (SDL_GetWindowSize), but the GL
 * surface and engine render at the drawable size (SDL_GL_GetDrawableSize). On
 * HiDPI / Retina or Wayland scaled displays, these differ, so mouse coordinates
 * must be scaled to drawable coordinates so clicks land on the rendered pixels. */
/* M0.8.44: the game's surface is FIXED at the size it launched with -- a phone
 * never resizes the GLSurfaceView under a running game, and 13.5.2 re-lays out
 * (zoomed, cropped scene) when onSurfaceChanged reports a new size. When the
 * window differs, present_scaled() stretches the finished frame into a
 * centered, aspect-preserving rectangle, and touches are mapped back through
 * the same rectangle into game coordinates. */
static int g_game_w = 0, g_game_h = 0;
/* Defined further down (C tentative definition); read by feed_input_event. */
static int g_booted;

/* The letterbox rectangle (drawable pixels, origin top-left == bottom-left
 * because it is centered) that the game's frame fills inside a dw x dh window. */
static void letterbox(int dw, int dh, int *ox, int *oy, int *vw, int *vh) {
    *ox = 0; *oy = 0; *vw = dw; *vh = dh;
    if (g_game_w <= 0 || g_game_h <= 0 || dw <= 0 || dh <= 0) return;
    if ((int64_t)dw * g_game_h >= (int64_t)dh * g_game_w) {
        *vh = dh;
        *vw = (int)((int64_t)dh * g_game_w / g_game_h);
    } else {
        *vw = dw;
        *vh = (int)((int64_t)dw * g_game_h / g_game_w);
    }
    *ox = (dw - *vw) / 2;
    *oy = (dh - *vh) / 2;
}

/* Input arrives in logical window pixels (SDL_GetWindowSize); the drawable can
 * differ on HiDPI displays, and the frame sits in a letterbox inside it. */
static int to_render_x(int x) {
    if (!g_window) return x;
    int ww = 0, wh = 0, dw = 0, dh = 0, ox, oy, vw, vh;
    SDL_GetWindowSize(g_window, &ww, &wh);
    SDL_GL_GetDrawableSize(g_window, &dw, &dh);
    if (ww <= 0 || dw <= 0) return x;
    const int px = (int)((int64_t)x * dw / ww);
    letterbox(dw, dh, &ox, &oy, &vw, &vh);
    if (g_game_w <= 0 || vw <= 0) return px;
    return (int)((int64_t)(px - ox) * g_game_w / vw);
}
static int to_render_y(int y) {
    if (!g_window) return y;
    int ww = 0, wh = 0, dw = 0, dh = 0, ox, oy, vw, vh;
    SDL_GetWindowSize(g_window, &ww, &wh);
    SDL_GL_GetDrawableSize(g_window, &dw, &dh);
    if (wh <= 0 || dh <= 0) return y;
    const int py = (int)((int64_t)y * dh / wh);
    letterbox(dw, dh, &ox, &oy, &vw, &vh);
    if (g_game_h <= 0 || vh <= 0) return py;
    return (int)((int64_t)(py - oy) * g_game_h / vh);
}

/* The wheel at game position (x,y). The maps go sideways, everything else up
 * and down; Shift turns it. */
static void wheel_at(int x, int y, float dx, float dy) {
    int keys = 0;
    if (!g_booted) return;
    if (dx == 0 && ((SDL_GetModState() & KMOD_SHIFT) != 0 ||
                    pvz2_worldkeys_map_view(&keys) == PVZ2_WORLDKEYS_MAP_COUNTER)) {
        dx = dy;
        dy = 0;
    }
    pvz2_controls_wheel(x, y, dx, dy);
}

/* Every touch goes through here: the World Keys button on the map takes its own. */
static void push_game_touch(int action, int x, int y) {
    if (g_game_w > 0 && pvz2_worldkeys_map_touch(action, x, y, g_game_w, g_game_h)) return;
    pvz2_input_push_touch(action, x, y);
}

/* M0.8.45: a test window that ignores the real mouse (PVZ2_IGNORE_HOST_INPUT)
 * says so in its title -- otherwise someone trying to play it just sees seed
 * packets that cannot be picked up and takes it for a game bug. */
static const char *test_title_suffix(void) {
    static int ignore = -1;
    if (ignore < 0) ignore = getenv("PVZ2_IGNORE_HOST_INPUT") != NULL;
    /* UTF-8 spelled out: MSVC reads this file in the ANSI code page. */
    return ignore ? " [PRUEBA: rat\xc3\xb3n desactivado]" : "";
}

/* Interactive form of PVZ2_TEST_DRAG: with PVZ2_TEST_TOUCH_FILE=<path>, that file
 * is polled; when it appears its lines "x1,y1,x2,y2,steps" (game coordinates) are
 * played one after another and the file is removed, so a tester can look at a
 * snapshot before choosing the next touch. Off unless the variable is set. */
static void test_touch_file_tick(void) {
    static const char *path = NULL;
    static int parsed = 0, count = 0, current = 0, k = 0;
    static int d[16][5], same_frame_up[16], wheel_dy[16];
    if (!parsed) {
        parsed = 1;
        path = getenv("PVZ2_TEST_TOUCH_FILE");
    }
    if (path == NULL || path[0] == '\0') return;
    if (current >= count) {
        static unsigned poll = 0;
        if (++poll % 6 != 0) return;
        FILE *f = fopen(path, "r");
        if (f == NULL) return;
        count = 0;
        while (count < 16 && fscanf(f, "%d,%d,%d,%d,%d", &d[count][0], &d[count][1], &d[count][2],
                                    &d[count][3], &d[count][4]) == 5) {
            /* Negative steps: UP in the same frame as the last MOVE, as a real
             * mouse does it. */
            wheel_dy[count] = d[count][4];
            same_frame_up[count] = d[count][4] < 0;
            if (d[count][4] < 0) d[count][4] = -d[count][4];
            if (d[count][4] < 1) d[count][4] = 1;
            ++count;
        }
        fclose(f);
        remove(path);
        current = 0;
        k = 0;
        if (count == 0) return;
    }
    const int *t = d[current];
    /* "-1,scancode,frames,0,0" holds a key; "-2,x,y,dx,dy" turns the wheel. */
    /* "-3,1,on,tool,0" one of the level tools; "-3,2,0,0,0" skip the level. */
    if (t[0] == -1 || t[0] == -2 || t[0] == -3) {
        if (k == 0 && t[0] == -3 && t[1] == 1) pvz2_level_tools_set(t[3], t[2]);
        if (k == 0 && t[0] == -3 && t[1] == 2) pvz2_level_tools_skip_level();
        if (k == 0 && t[0] == -1) pvz2_controls_test_key(t[1], t[2]);
        if (k == 0 && t[0] == -2) wheel_at(t[1], t[2], (float)t[3], (float)wheel_dy[current]);
        if (++k > (t[0] == -1 ? t[2] + 6 : 30)) { ++current; k = 0; }
        return;
    }
    if (k == 0) {
        push_game_touch(PVZ2_TOUCH_DOWN, t[0], t[1]);
    } else if (k <= t[4]) {
        push_game_touch(PVZ2_TOUCH_MOVE, t[0] + (t[2] - t[0]) * k / t[4],
                              t[1] + (t[3] - t[1]) * k / t[4]);
        if (k == t[4] && same_frame_up[current]) {
            push_game_touch(PVZ2_TOUCH_UP, t[2], t[3]);
            ++k;
        }
    } else if (k == t[4] + 1) {
        push_game_touch(PVZ2_TOUCH_UP, t[2], t[3]);
        pvz2_event_log_printf("INPUT", "test_touch_file", "(%d,%d)->(%d,%d)", t[0], t[1], t[2], t[3]);
    } else if (k > t[4] + 12) {
        ++current;
        k = -1;
    }
    ++k;
}

/* M0.8.44 test tool: PVZ2_TEST_DRAG="frame,x1,y1,x2,y2[,steps]" queues one
 * touch drag in GAME coordinates -- DOWN at `frame`, one MOVE per frame, UP
 * after the last -- straight into the input queue, so a test can play without
 * the host mouse (synthetic window messages are overridden by the real cursor).
 * Several drags can be separated with ';'. Off unless the variable is set. */
static void test_drag_tick(void) {
    static int parsed = 0, count = 0;
    static int f0[8], x1[8], y1[8], x2[8], y2[8], steps[8];
    static unsigned frame = 0;
    ++frame;
    if (!parsed) {
        parsed = 1;
        const char *spec = getenv("PVZ2_TEST_DRAG");
        while (spec != NULL && *spec != '\0' && count < 8) {
            int st = 10, n = 0;
            if (sscanf(spec, "%d,%d,%d,%d,%d,%d%n", &f0[count], &x1[count], &y1[count],
                       &x2[count], &y2[count], &st, &n) < 5) break;
            steps[count] = st > 0 ? st : 10;
            ++count;
            spec = strchr(spec, ';');
            if (spec != NULL) ++spec;
        }
    }
    for (int i = 0; i < count; ++i) {
        const int k = (int)frame - f0[i];
        if (k < 0 || k > steps[i] + 1) continue;
        if (k == 0) {
            push_game_touch(PVZ2_TOUCH_DOWN, x1[i], y1[i]);
            pvz2_event_log_printf("INPUT", "test_drag_down", "x=%d y=%d steps=%d", x1[i], y1[i], steps[i]);
        } else if (k <= steps[i]) {
            push_game_touch(PVZ2_TOUCH_MOVE, x1[i] + (x2[i] - x1[i]) * k / steps[i],
                                  y1[i] + (y2[i] - y1[i]) * k / steps[i]);
        } else {
            push_game_touch(PVZ2_TOUCH_UP, x2[i], y2[i]);
            printf("pvz2: [test-drag] (%d,%d)->(%d,%d) done at frame %u\n", x1[i], y1[i], x2[i],
                   y2[i], frame);
            fflush(stdout);
            pvz2_event_log_printf("INPUT", "test_drag_up", "(%d,%d)->(%d,%d) stepping-frame=%u", x1[i], y1[i],
                                  x2[i], y2[i], frame);
        }
    }
}

/* M0.8.44: present the game's own finished frame.
 *
 * 13.5.2 composes the whole frame (scene + HUD + text) in an offscreen
 * texture (1365x768 for a 960x540 surface) and then draws ONE quad into the
 * window. That last quad comes out the wrong size here -- zoomed (1365x768
 * shown 1:1 inside 960x540) or shrunk -- while the texture itself is complete
 * and correct (verified with PVZ2_SNAPSHOT_FBO=1). And because the game hit-
 * tests touches against its real layout, the zoomed picture also made taps
 * land off target. So when the frame had exactly one window draw, the host
 * copies the texture that draw sampled into the window itself: scaled to fit
 * (same 16:9 aspect as the surface, so no bars at the launch size) and
 * flipped (render-to-texture is stored top-down). Returns 0 when it did not
 * present, so the caller falls back to present_scaled(). PVZ2_PRESENT_GUEST=1
 * keeps the game's own quad, for comparison. */
extern int pvz2_gl_take_present_texture(unsigned *texture);

static int present_game_texture(SDL_Window *window) {
    unsigned tex = 0;
    const int draws = pvz2_gl_take_present_texture(&tex);
    static int keep_guest = -1;
    if (keep_guest < 0) keep_guest = getenv("PVZ2_PRESENT_GUEST") != NULL;
    if (keep_guest || draws != 1 || tex == 0) return 0;

    GLint read_fbo = 0, draw_fbo = 0, tex_binding = 0, tw = 0, th = 0;
    GLfloat clear[4] = {0, 0, 0, 0};
    GLboolean mask[4] = {1, 1, 1, 1};
    const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read_fbo);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw_fbo);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex_binding);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, clear);
    glGetBooleanv(GL_COLOR_WRITEMASK, mask);

    glBindTexture(GL_TEXTURE_2D, (GLuint)tex);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &tw);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &th);
    glBindTexture(GL_TEXTURE_2D, (GLuint)tex_binding);

    int presented = 0;
    static GLuint src_fbo = 0;
    if (tw > 0 && th > 0) {
        if (src_fbo == 0) glGenFramebuffers(1, &src_fbo);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, src_fbo);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, (GLuint)tex, 0);
        if (glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
            int dw = 0, dh = 0, ox, oy, vw, vh;
            SDL_GL_GetDrawableSize(window, &dw, &dh);
            letterbox(dw, dh, &ox, &oy, &vw, &vh);
            if (scissor) glDisable(GL_SCISSOR_TEST);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
            if (vw != dw || vh != dh) {
                glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT);
            }
            /* destination rows swapped: the texture is stored top-down */
            glBlitFramebuffer(0, 0, tw, th, ox, oy + vh, ox + vw, oy, GL_COLOR_BUFFER_BIT, GL_LINEAR);
            presented = 1;
        }
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)read_fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)draw_fbo);
    glClearColor(clear[0], clear[1], clear[2], clear[3]);
    glColorMask(mask[0], mask[1], mask[2], mask[3]);
    if (scissor) glEnable(GL_SCISSOR_TEST);
    /* Announced again whenever the texture or its size changes (M0.8.45), so a
     * re-layout by the game shows up in the log. */
    static unsigned last_tex = 0;
    static GLint last_tw = 0, last_th = 0;
    if (tex != last_tex || tw != last_tw || th != last_th) {
        last_tex = tex;
        last_tw = tw;
        last_th = th;
        printf("pvz2: [present] showing the game's frame texture %u (%dx%d) %s (game surface %dx%d)\n",
               tex, tw, th, presented ? "scaled to the window" : "-- NOT complete, using the game's quad",
               g_game_w, g_game_h);
        fflush(stdout);
    }
    return presented;
}

/* Stretches the game's frame (the g_game_w x g_game_h block at the bottom-left
 * of the default framebuffer, where the game's viewport put it) into the
 * letterbox of the current window. Uses a host-owned FBO as the intermediate
 * (a framebuffer cannot blit onto an overlapping region of itself) and
 * restores every piece of GL state it touches, because the guest owns GL. */
static void present_scaled(SDL_Window *window) {
    int dw = 0, dh = 0, ox, oy, vw, vh;
    SDL_GL_GetDrawableSize(window, &dw, &dh);
    if (g_game_w <= 0 || g_game_h <= 0 || (dw == g_game_w && dh == g_game_h)) return;
    static GLuint fbo = 0, rb = 0;
    static int fbo_w = 0, fbo_h = 0;

    GLint read_fbo = 0, draw_fbo = 0, rb_binding = 0;
    GLfloat clear[4] = {0, 0, 0, 0};
    GLboolean mask[4] = {1, 1, 1, 1};
    const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read_fbo);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw_fbo);
    glGetIntegerv(GL_RENDERBUFFER_BINDING, &rb_binding);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, clear);
    glGetBooleanv(GL_COLOR_WRITEMASK, mask);

    if (fbo == 0 || fbo_w != g_game_w || fbo_h != g_game_h) {
        if (fbo == 0) { glGenFramebuffers(1, &fbo); glGenRenderbuffers(1, &rb); }
        glBindRenderbuffer(GL_RENDERBUFFER, rb);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, g_game_w, g_game_h);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb);
        fbo_w = g_game_w;
        fbo_h = g_game_h;
    }
    if (scissor) glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    /* 1) the frame, out of the default framebuffer */
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
    glBlitFramebuffer(0, 0, g_game_w, g_game_h, 0, 0, g_game_w, g_game_h,
                      GL_COLOR_BUFFER_BIT, GL_NEAREST);
    /* 2) black bars, then the frame back in, scaled */
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    letterbox(dw, dh, &ox, &oy, &vw, &vh);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    glBlitFramebuffer(0, 0, g_game_w, g_game_h, ox, oy, ox + vw, oy + vh,
                      GL_COLOR_BUFFER_BIT, GL_LINEAR);

    glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)read_fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)draw_fbo);
    glBindRenderbuffer(GL_RENDERBUFFER, (GLuint)rb_binding);
    glClearColor(clear[0], clear[1], clear[2], clear[3]);
    glColorMask(mask[0], mask[1], mask[2], mask[3]);
    if (scissor) glEnable(GL_SCISSOR_TEST);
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
    /* Test switch: PVZ2_IGNORE_HOST_INPUT=1 keeps the real mouse/keyboard out
     * of the game, so an automated run is not mixed with someone's clicks. */
    static int ignore = -1;
    if (ignore < 0) ignore = getenv("PVZ2_IGNORE_HOST_INPUT") != NULL;
    if (ignore) {
        /* What the test's own keys made still counts. */
        const int ours = (e->type == SDL_MOUSEMOTION && e->motion.which == PVZ2_CONTROLS_MOUSE_ID) ||
                         ((e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEBUTTONUP) &&
                          e->button.which == PVZ2_CONTROLS_MOUSE_ID);
        if (!ours) return;
    }
    switch (e->type) {
        case SDL_MOUSEWHEEL: {
            int mx = 0, my = 0;
            SDL_GetMouseState(&mx, &my);
            wheel_at(to_render_x(mx), to_render_y(my), (float)e->wheel.x, (float)e->wheel.y);
            break;
        }
        case SDL_MOUSEBUTTONDOWN:
            if (e->button.button == SDL_BUTTON_LEFT) {
                const int gx = to_render_x(e->button.x), gy = to_render_y(e->button.y);
                push_game_touch(PVZ2_TOUCH_DOWN, gx, gy);
                pvz2_event_log_printf("INPUT", "touch_down", "window=%d,%d game=%d,%d", e->button.x,
                                      e->button.y, gx, gy);
            } else if (e->button.button == SDL_BUTTON_RIGHT && pvz2_level_tools_get(PVZ2_TOOL_ENDLESS_POWERS)) {
                pvz2_level_tools_end_power();
            }
            break;
        case SDL_MOUSEBUTTONUP:
            if (e->button.button == SDL_BUTTON_LEFT) {
                const int gx = to_render_x(e->button.x), gy = to_render_y(e->button.y);
                push_game_touch(PVZ2_TOUCH_UP, gx, gy);
                pvz2_event_log_printf("INPUT", "touch_up", "window=%d,%d game=%d,%d", e->button.x,
                                      e->button.y, gx, gy);
            }
            break;
        case SDL_MOUSEMOTION:
            /* A mouse with no button held has no touch equivalent; sending it
             * would look to the engine like a finger dragging across the
             * screen at all times. */
            if (e->motion.state & SDL_BUTTON_LMASK) {
                const int gx = to_render_x(e->motion.x), gy = to_render_y(e->motion.y);
                push_game_touch(PVZ2_TOUCH_MOVE, gx, gy);
                pvz2_event_log_printf("INPUT", "touch_move", "window=%d,%d game=%d,%d", e->motion.x,
                                      e->motion.y, gx, gy);
            }
            break;
        case SDL_TEXTINPUT:
            pvz2_input_push_text(e->text.text);
            pvz2_event_log_printf("INPUT", "text_push", "text=\"%s\"", e->text.text);
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP: {
            int code = 0;
            if (e->key.keysym.sym == SDLK_RETURN || e->key.keysym.sym == SDLK_KP_ENTER) {
                /* Only while writing: otherwise Enter is the pointer's click. */
                if (SDL_IsTextInputActive()) code = PVZ2_KEY_ENTER;
            } else if (e->key.keysym.sym == SDLK_BACKSPACE) {
                code = PVZ2_KEY_DEL;
            }
            if (code != 0) {
                pvz2_input_push_key(code, e->type == SDL_KEYDOWN ? 1 : 0);
                pvz2_event_log_printf("INPUT", "key_push", "key=%d down=%d", code,
                                      e->type == SDL_KEYDOWN ? 1 : 0);
            }
            /* M0.8.45: Esc -> Android BACK (pause menu / previous screen), once
             * per press, and only once the game is running. */
            if (e->type == SDL_KEYDOWN && e->key.keysym.sym == SDLK_ESCAPE &&
                e->key.repeat == 0 && g_booted) {
                pvz2_input_push_back_button();
                pvz2_event_log_write("INPUT", "back_push", "Esc -> Android BACK");
            }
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
static double g_current_fps = 0.0;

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
    if (dw > 0 && dh > 0 && g_game_w <= 0) {
        pvz2_surface_set((uint32_t)dw, (uint32_t)dh);
        pvz2_session_request_resize();
    }
    /* M0.8.45: the surface NEVER changes after the boot either -- a phone never
     * resizes the GLSurfaceView under a running game. M0.8.44 told the game
     * about every window resize; 13.5.2 then ran ReinitForSurfaceChange and,
     * measured in run M0845/raton (maximized to 1920x1009), from that moment
     * touches stopped landing where things are drawn: a real click exactly on
     * a falling sun did not collect it, and the player could not progress.
     * At the boot size every hit lands (plant by drag and by tap, sun pickup).
     * So the frame is scaled into the window (letterbox) and touches are mapped
     * back through the same rectangle; to avoid bars, the window opens at the
     * size it will be played at ([video] maximized/fullscreen) and a restored
     * window is given the game's aspect (see keep_game_aspect). The old live
     * re-layout stays available for experiments as PVZ2_LIVE_RESIZE=1. */
    else if (dw > 0 && dh > 0 && g_booted && getenv("PVZ2_LIVE_RESIZE") != NULL &&
             (dw != g_game_w || dh != g_game_h)) {
        pvz2_surface_set((uint32_t)dw, (uint32_t)dh);
        g_game_w = dw;
        g_game_h = dh;
        pvz2_session_request_resize();
    }
}

/* M0.8.45: when the window comes back from maximized/fullscreen to a normal
 * window, give it the game's aspect ratio (same width, matching height), so the
 * scaled frame fills it with no black bars. Only on RESTORED: resizing a window
 * by dragging its edge is left alone (bars there are the honest result), since
 * fighting the user's drag would make the window jump. */
static void keep_game_aspect(void) {
    if (!g_window || g_fullscreen || g_game_w <= 0 || g_game_h <= 0) return;
    if (SDL_GetWindowFlags(g_window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN_DESKTOP)) return;
    int ww = 0, wh = 0;
    SDL_GetWindowSize(g_window, &ww, &wh);
    if (ww <= 0 || wh <= 0) return;
    const int want_h = (int)((int64_t)ww * g_game_h / g_game_w);
    if (want_h > 0 && (want_h - wh > 1 || wh - want_h > 1)) {
        SDL_SetWindowSize(g_window, ww, want_h);
    }
}

/* Closing the window has to take effect immediately. The boot runs for many
 * seconds inside a single guest call that cannot be unwound, so setting a flag
 * would leave the window on screen -- ignoring the close -- until the boot
 * finishes. Exiting straight from the event handler is the only way to make the
 * X button respond during startup; the OS reclaims everything. */
/* M0.8.45: after the boot a close is only REQUESTED here; the main loop then
 * lets the game save (pvz2_session_suspend_for_exit) and leaves through
 * quick_exit_now(). During the boot it still exits at once.
 *
 * Never exit(): it runs static destructors while guest worker threads are
 * still executing (audio, network), and one of them -- dynarmic's spin-lock
 * code buffer -- turned non-executable under those threads: the EXECUTE access
 * violation behind both "it crashed when I pressed Esc" reports. fflush(NULL)
 * first writes out every open stream, the game's own save files included. */
static void quick_exit_now(void) {
    /* M0.8.62: save-file hashes after the game's last save (VERIFY when=end). */
    pvz2_verify_shutdown();
    pvz2_guest_trace_summary();
    /* M0.8.55: footer with counters and measured logging cost before the flush. */
    pvz2_event_log_footer("exit");
    pvz2_event_log_flush();
    fflush(NULL);
    _Exit(0);
}

static void handle_quit(void) {
    pvz2_event_log_printf("WINDOW", "quit_requested", "booted=%d", g_booted);
    if (g_booted) {
        g_quit_requested = 1;
        return;
    }
    pvz2_cleanup_custom_cursor();
    quick_exit_now();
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

/* M0.8.54: every SDL event goes into log.log before anything acts on it. */
static const char *window_event_name(Uint32 ev) {
    switch (ev) {
        case SDL_WINDOWEVENT_SHOWN: return "shown";
        case SDL_WINDOWEVENT_HIDDEN: return "hidden";
        case SDL_WINDOWEVENT_EXPOSED: return "exposed";
        case SDL_WINDOWEVENT_MOVED: return "moved";
        case SDL_WINDOWEVENT_RESIZED: return "resized";
        case SDL_WINDOWEVENT_SIZE_CHANGED: return "size_changed";
        case SDL_WINDOWEVENT_MINIMIZED: return "minimized";
        case SDL_WINDOWEVENT_MAXIMIZED: return "maximized";
        case SDL_WINDOWEVENT_RESTORED: return "restored";
        case SDL_WINDOWEVENT_ENTER: return "enter";
        case SDL_WINDOWEVENT_LEAVE: return "leave";
        case SDL_WINDOWEVENT_FOCUS_GAINED: return "focus_gained";
        case SDL_WINDOWEVENT_FOCUS_LOST: return "focus_lost";
        case SDL_WINDOWEVENT_CLOSE: return "close";
        case SDL_WINDOWEVENT_TAKE_FOCUS: return "take_focus";
        default: return "other";
    }
}

static void log_sdl_event(const SDL_Event *e) {
    if (!pvz2_event_log_enabled()) return;
    switch (e->type) {
        case SDL_QUIT:
            pvz2_event_log_write("WINDOW", "quit", "");
            break;
        case SDL_WINDOWEVENT:
            pvz2_event_log_printf("WINDOW", window_event_name(e->window.event),
                                  "window=%u data1=%d data2=%d", (unsigned)e->window.windowID,
                                  e->window.data1, e->window.data2);
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP: {
            const char *name = SDL_GetKeyName(e->key.keysym.sym);
            pvz2_event_log_printf("INPUT", e->type == SDL_KEYDOWN ? "key_down" : "key_up",
                                  "key=\"%s\" sym=0x%08x scancode=%d repeat=%u mod=0x%04x window=%u",
                                  name != NULL ? name : "?", (unsigned)e->key.keysym.sym,
                                  (int)e->key.keysym.scancode, (unsigned)e->key.repeat,
                                  (unsigned)e->key.keysym.mod, (unsigned)e->key.windowID);
            break;
        }
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            pvz2_event_log_printf("INPUT", e->type == SDL_MOUSEBUTTONDOWN ? "mouse_down" : "mouse_up",
                                  "button=%u x=%d y=%d clicks=%u window=%u", (unsigned)e->button.button,
                                  e->button.x, e->button.y, (unsigned)e->button.clicks,
                                  (unsigned)e->button.windowID);
            break;
        case SDL_MOUSEMOTION:
            if ((e->motion.state & SDL_BUTTON_LMASK) != 0) {
                pvz2_event_log_printf("INPUT", "mouse_drag", "x=%d y=%d dx=%d dy=%d state=0x%04x",
                                      e->motion.x, e->motion.y, e->motion.xrel, e->motion.yrel,
                                      (unsigned)e->motion.state);
            }
            break;
        case SDL_MOUSEWHEEL:
            pvz2_event_log_printf("INPUT", "mouse_wheel", "x=%d y=%d", e->wheel.x, e->wheel.y);
            break;
        case SDL_TEXTINPUT:
            pvz2_event_log_printf("INPUT", "text", "text=\"%s\"", e->text.text);
            break;
        default:
            break;
    }
}

/* The single place an SDL event turns into an action. Both drain sites -- the
 * boot-time host_pump and the steady-state loop -- route through here so quit,
 * F11 and resize behave identically in both, and adding a shortcut is a one-line
 * change in one function rather than two that have to be kept in sync. */
static void handle_sdl_event(const SDL_Event *e) {
    log_sdl_event(e);
    if (pvz2_controls_handle_event(e)) return;
    if (e->type == SDL_WINDOWEVENT &&
        (e->window.event == SDL_WINDOWEVENT_FOCUS_GAINED ||
         e->window.event == SDL_WINDOWEVENT_FOCUS_LOST)) {
        const char *focus = e->window.event == SDL_WINDOWEVENT_FOCUS_GAINED ? "gained" : "lost";
        const int keyboard_focus = g_window != NULL && SDL_GetKeyboardFocus() == g_window;
        printf("pvz2: [sandbox] window focus %s event_window=%u app_window=%u keyboard_focus=%d\n",
               focus, (unsigned)e->window.windowID,
               g_window != NULL ? (unsigned)SDL_GetWindowID(g_window) : 0u,
               keyboard_focus);
        fflush(stdout);
    }
    /* M0.8.45: only the window's close button quits. Esc is Android's BACK
     * button now (feed_input_event): the game opens its pause menu, as on a
     * phone -- it used to close the whole game, unsaved, mid-level. */
    if (e->type == SDL_QUIT) {
        handle_quit();
    } else if (e->type == SDL_KEYDOWN && e->key.keysym.sym == SDLK_F11 && e->key.repeat == 0) {
        toggle_fullscreen();
    } else if (e->type == SDL_KEYDOWN && e->key.keysym.sym == SDLK_F8) {
        const int keyboard_focus = g_window != NULL && SDL_GetKeyboardFocus() == g_window;
        printf("pvz2: [sandbox] SDL F8 keydown repeat=%u event_window=%u app_window=%u keyboard_focus=%d\n",
               (unsigned)e->key.repeat, (unsigned)e->key.windowID,
               g_window != NULL ? (unsigned)SDL_GetWindowID(g_window) : 0u,
               keyboard_focus);
        const int handled = pvz2_sandbox_toolkit_handle_event(e);
        printf("pvz2: [sandbox] F8 handler handled=%d\n", handled);
        fflush(stdout);
        if (handled) return;
    } else if (pvz2_sandbox_toolkit_handle_event(e)) {
        /* The sandbox panel owns this input while visible; do not send it to
         * UI_ProcessEvents or let a click plant/pick up something underneath. */
        return;
    } else if (e->type == SDL_WINDOWEVENT &&
               (e->window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                e->window.event == SDL_WINDOWEVENT_RESIZED ||
                e->window.event == SDL_WINDOWEVENT_MAXIMIZED ||
                e->window.event == SDL_WINDOWEVENT_RESTORED)) {
        if (e->window.event == SDL_WINDOWEVENT_RESTORED) keep_game_aspect();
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
        g_current_fps = fps;
        char title[128];
        SDL_snprintf(title, sizeof(title), "PvZ 2: RE - %.0f FPS%s", fps, test_title_suffix());
        if (g_window) SDL_SetWindowTitle(g_window, title);
        frames = 0;
        window_start = now;
    }
}

/* One-shot GL probe for the host-owned default framebuffer. It records
 * the window buffer after our clear and again after the guest frame, without
 * changing draw/read buffer state or any rasterisation state. Enabled only by
 * the explicit [gl] diagnostic switches and limited to the first two frames. */
static void probe_host_backbuffer(const char *stage, int width, int height) {
    GLint fbo = 0, draw_buffer = 0, read_buffer = 0, viewport[4] = {0, 0, 0, 0};
    GLfloat clear[4] = {0, 0, 0, 0};
    GLboolean mask[4] = {0, 0, 0, 0};
    GLubyte pixel[4] = {0, 0, 0, 0};

    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
    glGetIntegerv(GL_DRAW_BUFFER, &draw_buffer);
    glGetIntegerv(GL_READ_BUFFER, &read_buffer);
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, clear);
    glGetBooleanv(GL_COLOR_WRITEMASK, mask);

    if (width > 0 && height > 0) {
        glReadPixels(width / 2, height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    }

    printf("[host-gl] %s fbo=%d draw=0x%04x read=0x%04x viewport=%d,%d %dx%d "
           "clear=%.3f,%.3f,%.3f,%.3f mask=%d%d%d%d center=%u,%u,%u,%u\n",
           stage, fbo, (unsigned)draw_buffer, (unsigned)read_buffer,
           viewport[0], viewport[1], viewport[2], viewport[3],
           clear[0], clear[1], clear[2], clear[3],
           mask[0], mask[1], mask[2], mask[3],
           (unsigned)pixel[0], (unsigned)pixel[1], (unsigned)pixel[2], (unsigned)pixel[3]);
    fflush(stdout);
}

/* M0.8.43 diagnostic: save the window's back buffer as a PNG on the frames
 * listed in PVZ2_SNAPSHOT_FRAMES (e.g. "600,1800,3600"), into the working
 * directory. Screen grabbers (CopyFromScreen, PrintWindow) return black for
 * this GL window, so this is the only reliable picture of what the game drew.
 * Read-only: the read binding, read buffer and pack alignment are restored. */
static void maybe_snapshot_backbuffer(SDL_Window *window, unsigned frame, int sandbox_capture,
                                      const char *sandbox_data_dir) {
    const char *list = getenv("PVZ2_SNAPSHOT_FRAMES");
    int wanted = sandbox_capture != 0;
    /* M0.8.46: PVZ2_SNAPSHOT_ON_REQUEST=1 -- save the frame whenever a file
     * named snapshot.request appears in the working directory (checked every
     * 30 frames, then deleted). Reads the GL back buffer, so it works while the
     * display is off and window captures only return stale or black images. */
    static int snapshot_request_disabled = 0;
    static unsigned snapshot_poll = 0; /* scripted tests look more often */
    if (snapshot_poll == 0)
        snapshot_poll = getenv("PVZ2_TEST_TOUCH_FILE") != NULL ? 3 : 30;
    if (!snapshot_request_disabled && frame % snapshot_poll == 0) {
        FILE *req = fopen("snapshot.request", "rb");
        if (req != NULL) {
            fclose(req);
            /* Only if the request is consumed: an undeletable file would
             * otherwise write a full-window PNG every 30 frames (review). */
            if (remove("snapshot.request") == 0) {
                wanted = 1;
            } else {
                printf("pvz2: [snapshot] cannot delete snapshot.request (errno %d); "
                       "snapshot-on-request disabled\n", errno);
                fflush(stdout);
                snapshot_request_disabled = 1;
            }
        }
    }
    if (!wanted && (list == NULL || list[0] == '\0')) return;
    for (const char *p = list; !wanted && p != NULL && *p != '\0';) {
        char *end = NULL;
        unsigned long n = strtoul(p, &end, 10);
        if (end == p) break;
        if (n == frame) { wanted = 1; break; }
        p = (*end == ',') ? end + 1 : end;
    }
    if (!wanted) return;

    int w = 0, h = 0;
    SDL_GL_GetDrawableSize(window, &w, &h);
    if (w <= 0 || h <= 0) {
        if (sandbox_capture) pvz2_sandbox_toolkit_capture_result(0, "drawable size unavailable");
        return;
    }
    unsigned char *px = (unsigned char *)malloc((size_t)w * (size_t)h * 4u);
    if (px == NULL) {
        if (sandbox_capture) pvz2_sandbox_toolkit_capture_result(0, "pixel buffer allocation failed");
        return;
    }

    GLint read_fbo = 0, read_buffer = 0, pack = 4;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read_fbo);
    glGetIntegerv(GL_READ_BUFFER, &read_buffer);
    glGetIntegerv(GL_PACK_ALIGNMENT, &pack);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glReadBuffer(GL_BACK);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glPixelStorei(GL_PACK_ALIGNMENT, pack);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)read_fbo);
    if (read_fbo != 0) glReadBuffer((GLenum)read_buffer);

    char path[1024];
    if (sandbox_capture && sandbox_data_dir != NULL && sandbox_data_dir[0] != '\0') {
        time_t now = time(NULL);
        struct tm *tm_info = localtime(&now);
        char timestamp[32] = "unknown-time";
        if (tm_info != NULL) strftime(timestamp, sizeof(timestamp), "%Y%m%d_%H%M%S", tm_info);
        SDL_snprintf(path, sizeof(path), "%s/sandbox_capture_%s_%u_%u.png", sandbox_data_dir,
                     timestamp, (unsigned)SDL_GetTicks(), frame);
    } else {
        SDL_snprintf(path, sizeof(path), "snapshot_frame_%u.png", frame);
    }
    stbi_flip_vertically_on_write(1);
    /* The PNG is written on the frame thread: at stb's default level each one
     * froze the game for ~0.2 s. A fixed filter and a low level are far cheaper
     * and only make the file bigger. */
    stbi_write_png_compression_level = 1;
    stbi_write_force_png_filter = 0;
    /* PVZ2_SNAPSHOT_FBO_ONLY=1: scripted tests skip the window picture (it is
     * black while the window is minimised) and keep only the FBO one. */
    const char *fbo_env = sandbox_capture ? NULL : getenv("PVZ2_SNAPSHOT_FBO");
    const int fbo_only = fbo_env != NULL && getenv("PVZ2_SNAPSHOT_FBO_ONLY") != NULL;
    const int ok = fbo_only ? 1 : stbi_write_png(path, w, h, 4, px, w * 4);
    free(px);
    if (sandbox_capture) pvz2_sandbox_toolkit_capture_result(ok, ok ? path : "PNG write failed");
    if (!fbo_only)
        printf("pvz2: [snapshot] frame %u %dx%d -> %s (%s)\n", frame, w, h, path, ok ? "ok" : "FAILED");
    if (!fbo_only) pvz2_event_log_printf("SNAPSHOT", "png", "frame=%u %dx%d path=\"%s\" ok=%d", frame, w, h, path, ok);

    /* PVZ2_SNAPSHOT_FBO=<name>: also save that guest framebuffer object's
     * colour texture (its full size), e.g. 1 = the game's 1365x768 frame. */
    if (fbo_env != NULL) {
        const GLuint fbo = (GLuint)strtoul(fbo_env, NULL, 10);
        GLint type = 0, name = 0, tex_binding = 0, fw = 0, fh = 0;
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read_fbo);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex_binding);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
        glGetFramebufferAttachmentParameteriv(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                                              GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &type);
        glGetFramebufferAttachmentParameteriv(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                                              GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &name);
        if (type == GL_TEXTURE) {
            glBindTexture(GL_TEXTURE_2D, (GLuint)name);
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &fw);
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &fh);
            glBindTexture(GL_TEXTURE_2D, (GLuint)tex_binding);
        }
        if (fw > 0 && fh > 0) {
            unsigned char *fp = (unsigned char *)malloc((size_t)fw * (size_t)fh * 4u);
            if (fp != NULL) {
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                glReadPixels(0, 0, fw, fh, GL_RGBA, GL_UNSIGNED_BYTE, fp);
                glPixelStorei(GL_PACK_ALIGNMENT, pack);
                SDL_snprintf(path, sizeof(path), "snapshot_frame_%u_fbo%u.png", frame, (unsigned)fbo);
                const int ok2 = stbi_write_png(path, fw, fh, 4, fp, fw * 4);
                free(fp);
                printf("pvz2: [snapshot] fbo %u %dx%d -> %s (%s)\n", (unsigned)fbo, fw, fh, path,
                       ok2 ? "ok" : "FAILED");
            }
        } else {
            printf("pvz2: [snapshot] fbo %u has no readable colour texture\n", (unsigned)fbo);
        }
        glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)read_fbo);
    }
    fflush(stdout);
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
        SDL_snprintf(title, sizeof(title), "PvZ 2: RE - %s%s", status, test_title_suffix());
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
    /* Windows builds use a GUI subsystem and may not have valid CRT console
     * streams. The WPF launcher redirects stdout/stderr to a per-session file;
     * do not freopen nonexistent descriptors here. */
    (void)log_path;
#endif
}

/* The default config.ini lives beside the executable. A launcher may pass a
 * separate file so each player/build can have isolated paths and settings. */
static void print_usage(const char *argv0) {
    printf("%s\n", argv0);
    printf("\n");
    printf("Options:\n");
    printf("  --config <path>  use a specific config.ini (default: next to this executable)\n");
    printf("  --worldkeys-selftest <dir>  run the Keysplosion host self-test on a disposable dir\n");
    printf("  --controls-selftest       run the wheel/pointer host self-test and exit\n");
    printf("  --video-selftest          run the frame limit host self-test and exit\n");
    printf("  --crash-dump-test <path>  write a controlled test minidump and exit\n");
    printf("  --help, -h       show this help\n");
    printf("\n");
    printf("Config paths include [paths] so, obb, save and userdata.\n");
    printf("The launcher uses separate save/userdata paths for each player and build.\n");
    printf("[video] mode/fps_limit configure the window; [game] user_locale sets language.\n");
}

static char g_worldkeys_selftest[1024];
static char **g_sign_picture = NULL;
static char g_crash_dump_test[1024];

static int parse_command_line(int argc, char **argv, char *config_path, size_t capacity) {
    int config_seen = 0;
    config_path[0] = '\0';
    g_worldkeys_selftest[0] = '\0';
    g_crash_dump_test[0] = '\0';
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) return 1;
        if (strcmp(argv[i], "--crash-dump-test") == 0) {
            if (g_crash_dump_test[0] != '\0' || i + 1 >= argc || argv[i + 1][0] == '\0') {
                fprintf(stderr, "ERROR: --crash-dump-test requires one output path.\n");
                return -1;
            }
            const char *value = argv[++i];
            if (strlen(value) >= sizeof(g_crash_dump_test)) {
                fprintf(stderr, "ERROR: crash dump test path is too long.\n");
                return -1;
            }
            memcpy(g_crash_dump_test, value, strlen(value) + 1);
            continue;
        }
        if (strcmp(argv[i], "--controls-selftest") == 0) exit(pvz2_controls_selftest());
        if (strcmp(argv[i], "--video-selftest") == 0) exit(pvz2_frame_limit_selftest());
        if (strcmp(argv[i], "--worldkeys-selftest") == 0) {
            if (g_worldkeys_selftest[0] != '\0' || i + 1 >= argc || argv[i + 1][0] == '\0') {
                fprintf(stderr, "ERROR: --worldkeys-selftest requires one disposable directory.\n");
                return -1;
            }
            const char *value = argv[++i];
            if (strlen(value) >= sizeof(g_worldkeys_selftest)) {
                fprintf(stderr, "ERROR: selftest path is too long.\n");
                return -1;
            }
            memcpy(g_worldkeys_selftest, value, strlen(value) + 1);
            continue;
        }
        if (strcmp(argv[i], "--sign-picture") == 0 && i + 3 < argc) { /* <title> <text> <png>: after --config */
            g_sign_picture = &argv[i + 1];
            i += 3;
            continue;
        }
        if (strcmp(argv[i], "--config") == 0) {
            if (config_seen || i + 1 >= argc || argv[i + 1][0] == '\0') {
                fprintf(stderr, "ERROR: --config requires one path and may only be used once.\n");
                return -1;
            }
            const char *value = argv[++i];
            if (strlen(value) >= capacity) {
                fprintf(stderr, "ERROR: config path is too long (maximum %zu bytes).\n", capacity - 1);
                return -1;
            }
            memcpy(config_path, value, strlen(value) + 1);
            config_seen = 1;
            continue;
        }
        fprintf(stderr, "ERROR: unknown argument: %s\n", argv[i]);
        return -1;
    }
    return 0;
}

extern void pvz2_install_crash_handler(void); /* diagnostics/crash_handler.cpp */
extern int pvz2_crash_write_test_dump(const char *path); /* diagnostics/crash_handler.cpp */
#ifdef _WIN32
extern void pvz2_crash_set_event_log_path(const char *path, unsigned int session_id);
#endif
extern void pvz2_mem_scan(unsigned value); /* runtime/dynarmic_config.cpp */
extern void pvz2_mem_watch(unsigned lo, unsigned hi, unsigned budget); /* runtime/dynarmic_config.cpp */
extern void pvz2_start_sample_profiler(void); /* diagnostics/sample_profiler.cpp */
extern void pvz2_sample_frame_boundary(void); /* diagnostics/sample_profiler.cpp */

/* M0.8.55: event_log_mode names from config.ini -> event_log.h constants. */
static int event_log_mode_from_name(const char *name) {
    if (name == NULL) return PVZ2_EVENT_LOG_DETAILED;
    if (strcmp(name, "normal") == 0) return PVZ2_EVENT_LOG_NORMAL;
    if (strcmp(name, "deep") == 0) return PVZ2_EVENT_LOG_DEEP;
    if (strcmp(name, "specialized") == 0) return PVZ2_EVENT_LOG_SPECIALIZED;
    if (strcmp(name, "discovery") == 0) return PVZ2_EVENT_LOG_DISCOVERY;
    if (strcmp(name, "forensic") == 0) return PVZ2_EVENT_LOG_FORENSIC;
    return PVZ2_EVENT_LOG_DETAILED;
}

int main(int argc, char **argv) {
    /* M0.8.45: record the cause of any host crash before the process dies. */
    pvz2_install_crash_handler();
    pvz2_start_sample_profiler(); /* M0.8.45: only with PVZ2_SAMPLE_PROFILE=1 */
    char config_override[1024];
    const int command_status = parse_command_line(argc, argv, config_override, sizeof(config_override));
    if (command_status == 1) {
        print_usage(argv[0]);
        return 0;
    }
    if (command_status != 0) {
        print_usage(argv[0]);
        return 2;
    }
    if (g_crash_dump_test[0] != '\0') {
        const int ok = pvz2_crash_write_test_dump(g_crash_dump_test);
        printf("crash-dump-test: %s %s\n", g_crash_dump_test, ok ? "PASS" : "FAIL");
        return ok ? 0 : 1;
    }
    if (g_worldkeys_selftest[0] != '\0') {
        return pvz2_worldkeys_selftest(g_worldkeys_selftest) == 0 ? 0 : 1;
    }

    char *base_path_log = SDL_GetBasePath();
    init_session_logger(base_path_log ? base_path_log : "");
    if (base_path_log) SDL_free(base_path_log);

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        printf("SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    /* An explicit config lets the launcher isolate every player's paths. The
     * executable directory remains the base for any relative paths in the INI. */
    char *base_path = SDL_GetBasePath();
    char ini_path[1024];
    if (config_override[0] != '\0') {
        SDL_snprintf(ini_path, sizeof(ini_path), "%s", config_override);
    } else {
        SDL_snprintf(ini_path, sizeof(ini_path), "%sconfig.ini", base_path ? base_path : "");
    }
    pvz2_config_load(ini_path, base_path ? base_path : "");
    if (g_sign_picture != NULL) return pvz2_sign_picture(g_sign_picture[0], g_sign_picture[1], g_sign_picture[2]) ? 0 : 1;
        if (base_path) SDL_free(base_path);
    const pvz2_config_t *cfg = pvz2_config();

    /* M0.8.54: real-time per-session event log next to the executable.
     * M0.8.55: mode, category filters, size rotation, identity comment. */
    if (cfg->event_log) {
        const int log_mode = event_log_mode_from_name(cfg->event_log_mode);
        const unsigned long long max_bytes =
            (unsigned long long)cfg->event_log_max_mb * 1024ull * 1024ull;
        pvz2_event_log_set_options(log_mode, cfg->event_log_categories, cfg->event_log_exclude,
                                   max_bytes);
        char *log_base = SDL_GetBasePath();
        char event_log_path[1024];
        char exe_path[1024];
        SDL_snprintf(event_log_path, sizeof(event_log_path), "%slog.log",
                     log_base != NULL ? log_base : "");
        SDL_snprintf(exe_path, sizeof(exe_path), "%spvz2native.exe", log_base != NULL ? log_base : "");
        if (log_base != NULL) SDL_free(log_base);
        pvz2_event_log_open(event_log_path);
#ifdef _WIN32
        char active_event_log_path[1024];
        pvz2_event_log_path(active_event_log_path, sizeof(active_event_log_path));
        pvz2_crash_set_event_log_path(active_event_log_path, pvz2_event_log_session_id());
#endif
        pvz2_event_log_identity("M0.9.9 (build m0909)", exe_path, NULL, cfg->so_path);
        if (log_mode == PVZ2_EVENT_LOG_DEEP)
            printf("log: event_log_mode=deep -- more events and arguments are recorded; "
                   "this can cost performance\n");
        pvz2_event_log_printf("SESSION", "open",
                              "so=\"%s\" obb=\"%s\" save=\"%s\" userdata=\"%s\" "
                              "video_mode=%s video=%dx%d fullscreen=%d maximized=%d fps_limit=%d "
                              "keysplosion=%d mod_menu=%d store_catalog=\"%s\" "
                              "event_log_mode=%s event_log_max_mb=%u",
                              cfg->so_path, cfg->obb_path, cfg->save_dir, cfg->userdata_dir,
                              cfg->video_mode, cfg->video_width, cfg->video_height, cfg->video_fullscreen,
                              cfg->video_maximized, cfg->fps_limit, cfg->worldkeys_keysplosion,
                              cfg->mod_menu, cfg->store_catalog_path,
                              cfg->event_log_mode, cfg->event_log_max_mb);
        /* M0.8.62: VERIFY startup + save-file inventory before the game runs. */
        pvz2_verify_startup();
#ifdef _WIN32
        /* Diagnostics test hook: PVZ2_TEST_CRASH=1 raises an access violation so
         * the crash handler and the log footer (reason=crash) can be tested. */
        if (getenv("PVZ2_TEST_CRASH") != NULL) {
            pvz2_event_log_printf("CRASH", "test_trigger", "requested_by=PVZ2_TEST_CRASH");
            pvz2_event_log_flush();
            RaiseException(0xC0000005ul, 0, 0, NULL);
        }
#endif
    }

    /* M0.8.64: the Mod Menu mod may have queued a huge coins/gems request from
     * its panel. Apply it to pp.dat now, before the game opens its save. */
    pvz2_mod_menu_apply_pending(cfg->mod_menu, cfg->userdata_dir);

    printf("so=%s\n", cfg->so_path);
    printf("obb=%s\n", cfg->obb_path);
    pvz2_sandbox_toolkit_init(cfg->mod_menu, cfg->sandbox_data_dir);
    pvz2_sandbox_toolkit_set_userdata(cfg->userdata_dir);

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
    /* M0.8.45: [video] maximized -- when not fullscreen, the window opens
     * maximized, so the drawable size read below (which becomes the game's
     * fixed surface) is already the size the game will be played at. */
    const int start_maximized = !start_fullscreen && pvz2_config()->video_maximized;
    SDL_Window *window = SDL_CreateWindow("PvZ 2: RE", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                           launch_w, launch_h,
                                           SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE |
                                               (start_maximized ? SDL_WINDOW_MAXIMIZED : 0));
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
        /* M0.8.44: this is the game's surface for the whole session. */
        g_game_w = dw;
        g_game_h = dh;
    }
    glClearColor(0.06f, 0.07f, 0.10f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    SDL_GL_SwapWindow(window);
    SDL_PumpEvents();
    pvz2_sample_frame_boundary(); /* M0.8.46: the boot then reports as one long "frame" */

    pvz2_session_set_host_pump(host_pump);
    pvz2_event_log_printf("SESSION", "boot", "surface=%dx%d window=%dx%d so_path=\"%s\"",
                          g_game_w, g_game_h, dw, dh, so_path);
    pvz2_session_t *session = pvz2_session_start(so_path);
    /* Nonzero exit when the session never started -- a missing .so, or a build
     * of the game whose addresses we do not have (see src/game/symbols.cpp). */
    int exit_code = session ? 0 : 1;
    pvz2_event_log_printf("SESSION", "started", "ok=%d exit_code=%d", session != NULL ? 1 : 0, exit_code);

    /* Boot is done: from here the title shows FPS, not boot progress. */
    g_booted = 1;
    pvz2_controls_init(getenv("PVZ2_IGNORE_HOST_INPUT") == NULL);

    /* M0.8.44: one more onSurfaceChanged at the SAME fixed size, which is what
     * the window's post-boot SIZE_CHANGED used to trigger before the surface
     * was frozen. Without it 13.5.2 draws its 1365x768 frame 1:1 into the
     * 960x540 surface (the "zoomed / cropped" level, measured in runs t/zoomA);
     * with it the frame is scaled to fit, as in run o. Android also commonly
     * delivers surfaceChanged more than once after surfaceCreated. */
    pvz2_session_request_resize();

    if (session) {
        /* The window's real drawable size (HiDPI can differ from the requested
         * size), handed to the compositor before the first frame. */
        update_window_size();

        /* M0.8.47: low-end profiles boot a small surface and only then fill the
         * window. The surface is fixed already, so the game keeps rendering at
         * the launch resolution and the host scales the finished frame. */
        if (!start_fullscreen && cfg->video_maximize_after_boot && !cfg->video_maximized) {
            SDL_MaximizeWindow(window);
            printf("video: maximized after boot; internal surface stays %dx%d\n", g_game_w, g_game_h);
        }

        /* host_pump may already have seen a close during the boot. */
        int running = !g_quit_requested;
        unsigned snapshot_frame = 0;
        Uint64 previous_frame_start = 0;
        const Uint64 frame_clock_frequency = SDL_GetPerformanceFrequency();
        while (running) {
            const Uint64 frame_start = SDL_GetPerformanceCounter();
            double frame_interval_ms = 0.0;
            if (previous_frame_start != 0 && frame_clock_frequency != 0 &&
                frame_start >= previous_frame_start) {
                frame_interval_ms = (double)(frame_start - previous_frame_start) * 1000.0 /
                                    (double)frame_clock_frequency;
            }
            previous_frame_start = frame_start;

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

            /* M0.8.7 diagnostic: sample the default framebuffer around the
             * guest frame. This is observational only; it does not reset GL
             * state or change the selected read/draw buffer. */
            static unsigned gl_probe_frames = 0;
            const int gl_probe_this_frame =
                (cfg->gl_debug_clear || cfg->gl_flat_fragment) && gl_probe_frames < 2;
            int probe_w = 0, probe_h = 0;
            if (gl_probe_this_frame) {
                SDL_GL_GetDrawableSize(window, &probe_w, &probe_h);
                probe_host_backbuffer("after-host-clear", probe_w, probe_h);
            }

            /* The guest issues its GL calls into the context made current on
             * this thread, so the frame has to run here, between the pump and
             * the swap -- not on a worker. */
            if (!pvz2_session_frame(session)) break;
            if (gl_probe_this_frame) {
                probe_host_backbuffer("after-guest-frame", probe_w, probe_h);
                ++gl_probe_frames;
            }
            if (!present_game_texture(window)) present_scaled(window);
            {
                int dw = 0, dh = 0, ox, oy, vw, vh;
                SDL_GL_GetDrawableSize(window, &dw, &dh);
                letterbox(dw, dh, &ox, &oy, &vw, &vh);
                pvz2_worldkeys_map_render(dw, dh, ox, oy, vw, vh);
            }
            pvz2_input_next_frame();
            test_drag_tick();
            test_touch_file_tick();
            pvz2_controls_block_scroll(pvz2_level_tools_on_lawn());
            pvz2_controls_tick(window, (float)(frame_interval_ms / 1000.0), g_game_w, g_game_h, push_game_touch);
            ++snapshot_frame;
            char sandbox_status[160];
            pvz2_session_status(sandbox_status, sizeof(sandbox_status));
            pvz2_sandbox_toolkit_render(window, snapshot_frame, g_current_fps,
                                        frame_interval_ms, sandbox_status);
            maybe_snapshot_backbuffer(window, snapshot_frame,
                                      pvz2_sandbox_toolkit_consume_capture_request(),
                                      cfg->sandbox_data_dir);
            /* M0.8.66: runtime memory scan triggered by "scan.request" file. */
            if (snapshot_frame % 30 == 0) {
                FILE *scan_req = fopen("scan.request", "rb");
                if (scan_req != NULL) {
                    fclose(scan_req);
                    if (remove("scan.request") == 0) {
                        FILE *vf = fopen("scan_value.txt", "rb");
                        unsigned val = 0;
                        if (vf != NULL) {
                            char buf[64] = {0};
                            if (fgets(buf, sizeof(buf), vf) != NULL) {
                                if (buf[0] == '0' && (buf[1] == 'x' || buf[1] == 'X'))
                                    val = (unsigned)strtoul(buf, NULL, 16);
                                else
                                    val = (unsigned)strtoul(buf, NULL, 10);
                            }
                            fclose(vf);
                        }
                        pvz2_mem_scan(val);
                    }
                }
            }
            if (snapshot_frame % 30 == 0) {
                FILE *watch_req = fopen("watch.request", "rb");
                if (watch_req != NULL) {
                    fclose(watch_req);
                    if (remove("watch.request") == 0) {
                        FILE *wf = fopen("watch_range.txt", "rb");
                        unsigned lo = 0, hi = 0, budget = 128;
                        if (wf != NULL) {
                            char buf[128] = {0};
                            if (fgets(buf, sizeof(buf), wf) != NULL) {
                                sscanf(buf, "%x %x %u", &lo, &hi, &budget);
                            }
                            fclose(wf);
                        }
                        if (hi > lo) pvz2_mem_watch(lo, hi, budget);
                    }
                }
            }
            SDL_GL_SwapWindow(window);
            pvz2_sample_frame_boundary(); /* M0.8.46: [hitch] reports (PVZ2_SAMPLE_PROFILE only) */
            update_fps_title();
            /* After the swap and the title, so the wait is the last thing in the
             * frame and the FPS shown is measured over the paced interval. */
            pvz2_frame_limit_wait();
        }
        /* M0.8.45: let the game save as on Android's onPause, then leave
         * without running destructors (see quick_exit_now). The old
         * pvz2_session_end() + return path ran them too. */
        if (g_quit_requested) pvz2_session_suspend_for_exit(session);
        pvz2_event_log_printf("SESSION", "exit", "quit_requested=%d frames=%u", g_quit_requested,
                              snapshot_frame);
        pvz2_cleanup_custom_cursor();
        quick_exit_now();
    }

    pvz2_cleanup_custom_cursor();
    SDL_GL_DeleteContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return exit_code;
}
