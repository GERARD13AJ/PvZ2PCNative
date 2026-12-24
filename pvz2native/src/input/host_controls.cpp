/* SPDX-License-Identifier: MIT */
#include <pvz2native/input/host_controls.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/input/input_queue.h>
#include <pvz2native/mods/sandbox_toolkit.h>

namespace {

/* ---- wheel -> finger drag ------------------------------------------------ */

/* Sizes are for a 540-line screen and scale with it. */
constexpr float kNotch = 80.0f;    /* finger travel per wheel notch */
constexpr float kMaxStep = 46.0f;  /* finger travel per frame */
constexpr float kMinStep = 8.0f;
constexpr float kMargin = 0.13f;   /* part of the screen kept free at each edge */
constexpr float kRoom = 0.35f;     /* where the finger starts at most, from the edge it goes to */
constexpr int kRestTicks = 3;      /* finger held still before it lifts: no throw */

class WheelDrag {
public:
    void add(float x, float y, float dx, float dy) {
        if (!down_ && !waiting()) { anchor_x_ = x; anchor_y_ = y; }
        /* A turn the other way answers at once. */
        if (dx * left_x_ < 0) left_x_ = 0;
        if (dy * left_y_ < 0) left_y_ = 0;
        left_x_ += dx;
        left_y_ += dy;
    }
    void stop(Pvz2TouchSink sink) {
        left_x_ = left_y_ = 0;
        if (down_) lift(sink);
    }
    bool down() const { return down_; }
    void tick(int w, int h, Pvz2TouchSink sink) {
        if (w <= 0 || h <= 0 || (!down_ && !waiting())) return;
        const float unit = h / 540.0f;
        if (!down_) {
            x_ = std::clamp(anchor_x_, w * kMargin, w * (1 - kMargin));
            y_ = std::clamp(anchor_y_, h * kMargin, h * (1 - kMargin));
            /* Room for the way it goes, and no farther from the pointer than that: what is
             * under it is what scrolls, and a list may fill only half the screen. */
            if (left_y_ < 0) y_ = std::max(y_, h * kRoom);
            if (left_y_ > 0) y_ = std::min(y_, h * (1 - kRoom));
            if (left_x_ < 0) x_ = std::max(x_, w * kRoom);
            if (left_x_ > 0) x_ = std::min(x_, w * (1 - kRoom));
            down_ = true;
            rest_ = 0;
            sink(PVZ2_TOUCH_DOWN, (int)x_, (int)y_);
            return;
        }
        if (!waiting()) {
            if (++rest_ >= kRestTicks) lift(sink);
            return;
        }
        rest_ = 0;
        const float was_x = left_x_, was_y = left_y_;
        const float nx = x_ + take(left_x_, unit), ny = y_ + take(left_y_, unit);
        if (nx < w * 0.04f || nx > w * 0.96f || ny < h * kMargin || ny > h * (1 - kMargin)) {
            left_x_ = was_x; /* that step is still to be done */
            left_y_ = was_y;
            lift(sink); /* out of room: the next tick puts the finger back */
            return;
        }
        x_ = nx;
        y_ = ny;
        sink(PVZ2_TOUCH_MOVE, (int)x_, (int)y_);
    }

private:
    bool waiting() const { return std::fabs(left_x_) > 0.01f || std::fabs(left_y_) > 0.01f; }
    static float take(float &notches, float unit) {
        const float left = notches * kNotch * unit;
        if (left == 0) return 0;
        float step = std::clamp(std::fabs(left) * 0.35f, kMinStep * unit, kMaxStep * unit);
        step = std::min(step, std::fabs(left));
        const float move = left < 0 ? -step : step;
        notches = std::fabs(left) - step < 0.5f ? 0 : (left - move) / (kNotch * unit);
        return move;
    }
    void lift(Pvz2TouchSink sink) {
        down_ = false;
        sink(PVZ2_TOUCH_UP, (int)x_, (int)y_);
    }
    float anchor_x_ = 0, anchor_y_ = 0, x_ = 0, y_ = 0, left_x_ = 0, left_y_ = 0;
    bool down_ = false;
    int rest_ = 0;
};

WheelDrag g_wheel;
bool g_scroll_blocked = false;

/* ---- pointer: keys and gamepad -> mouse ---------------------------------- */

constexpr float kDeadZone = 0.22f;
constexpr float kScreensPerSecond = 0.85f; /* pointer speed, window heights */

SDL_GameController *g_pad = nullptr;
bool g_move_cursor = true;
bool g_pointer_valid = false;
bool g_click = false;
float g_x = 0, g_y = 0; /* window pixels */
float g_held_for = 0;
int g_test_scancode = 0, g_test_frames = 0;
bool g_test_focus = false;

float axis(SDL_GameControllerAxis which) {
    if (g_pad == nullptr) return 0;
    const float v = SDL_GameControllerGetAxis(g_pad, which) / 32767.0f;
    const float a = std::fabs(v);
    if (a < kDeadZone) return 0;
    const float t = std::min(1.0f, (a - kDeadZone) / (1 - kDeadZone));
    return v < 0 ? -t * t : t * t;
}
bool button(SDL_GameControllerButton which) {
    return g_pad != nullptr && SDL_GameControllerGetButton(g_pad, which) != 0;
}

void open_pad(int index) {
    if (g_pad != nullptr || !SDL_IsGameController(index)) return;
    g_pad = SDL_GameControllerOpen(index);
    const char *name = g_pad != nullptr ? SDL_GameControllerName(g_pad) : nullptr;
    pvz2_event_log_printf("INPUT", "gamepad_open", "index=%d name=\"%s\" result=%s", index,
                          name != nullptr ? name : "?", g_pad != nullptr ? "OK" : SDL_GetError());
    std::printf("pvz2: [input] gamepad %s: %s\n", g_pad != nullptr ? "ready" : "failed",
                name != nullptr ? name : SDL_GetError());
    std::fflush(stdout);
}

void send_mouse(SDL_Window *window, Uint32 type) {
    SDL_Event e;
    SDL_zero(e);
    e.type = type;
    if (type == SDL_MOUSEMOTION) {
        e.motion.windowID = SDL_GetWindowID(window);
        e.motion.which = PVZ2_CONTROLS_MOUSE_ID;
        e.motion.state = g_click ? SDL_BUTTON_LMASK : 0;
        e.motion.x = (int)g_x;
        e.motion.y = (int)g_y;
    } else {
        e.button.windowID = SDL_GetWindowID(window);
        e.button.which = PVZ2_CONTROLS_MOUSE_ID;
        e.button.button = SDL_BUTTON_LEFT;
        e.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
        e.button.clicks = 1;
        e.button.x = (int)g_x;
        e.button.y = (int)g_y;
    }
    SDL_PushEvent(&e);
}

void send_key(SDL_Window *window, SDL_Keycode key) {
    for (const Uint32 type : {(Uint32)SDL_KEYDOWN, (Uint32)SDL_KEYUP}) {
        SDL_Event e;
        SDL_zero(e);
        e.type = type;
        e.key.windowID = SDL_GetWindowID(window);
        e.key.state = type == SDL_KEYDOWN ? SDL_PRESSED : SDL_RELEASED;
        e.key.keysym.sym = key;
        e.key.keysym.scancode = SDL_GetScancodeFromKey(key);
        SDL_PushEvent(&e);
    }
}

bool g_back_was = false, g_panel_was = false;

} // namespace

extern "C" void pvz2_controls_init(int move_cursor) {
    g_move_cursor = move_cursor != 0;
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
        std::printf("pvz2: [input] gamepads unavailable: %s\n", SDL_GetError());
        pvz2_event_log_printf("INPUT", "gamepad_init", "result=FAILED reason=\"%s\"", SDL_GetError());
        return;
    }
    pvz2_event_log_printf("INPUT", "gamepad_init", "result=OK connected=%d", SDL_NumJoysticks());
    for (int i = 0; i < SDL_NumJoysticks(); ++i) open_pad(i);
}

extern "C" int pvz2_controls_handle_event(const SDL_Event *e) {
    switch (e->type) {
        case SDL_CONTROLLERDEVICEADDED:
            open_pad(e->cdevice.which);
            return 1;
        case SDL_CONTROLLERDEVICEREMOVED:
            if (g_pad != nullptr &&
                SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(g_pad)) == e->cdevice.which) {
                SDL_GameControllerClose(g_pad);
                g_pad = nullptr;
                pvz2_event_log_write("INPUT", "gamepad_closed", "unplugged");
                for (int i = 0; i < SDL_NumJoysticks(); ++i) open_pad(i);
            }
            return 1;
        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP:
            pvz2_event_log_printf("INPUT", e->type == SDL_CONTROLLERBUTTONDOWN ? "pad_down" : "pad_up",
                                  "button=\"%s\"",
                                  SDL_GameControllerGetStringForButton(
                                      (SDL_GameControllerButton)e->cbutton.button));
            return 1;
        case SDL_MOUSEMOTION:
            if (e->motion.which != PVZ2_CONTROLS_MOUSE_ID && !g_click) {
                g_x = (float)e->motion.x;
                g_y = (float)e->motion.y;
                g_pointer_valid = true;
            }
            return 0;
        default:
            return 0;
    }
}

extern "C" void pvz2_controls_wheel(int x, int y, float dx, float dy) {
    if (!g_scroll_blocked) g_wheel.add((float)x, (float)y, dx, dy);
}

extern "C" void pvz2_controls_block_scroll(int blocked) { g_scroll_blocked = blocked != 0; }

extern "C" void pvz2_controls_test_key(int scancode, int frames) {
    g_test_scancode = scancode;
    g_test_frames = frames;
}

extern "C" void pvz2_controls_tick(SDL_Window *window, float dt, int game_w, int game_h,
                                   Pvz2TouchSink sink) {
    if (window == nullptr) return;
    dt = std::clamp(dt, 0.0f, 0.05f);
    int ww = 0, wh = 0;
    SDL_GetWindowSize(window, &ww, &wh);
    if (ww <= 0 || wh <= 0) return;

    const Uint8 *keys = SDL_GetKeyboardState(nullptr);
    /* While the game asks for text the keys write; without focus nothing is held. */
    const bool focus = g_test_focus || SDL_GetKeyboardFocus() == window;
    /* The F8 panel has its own keys; the gamepad still moves the pointer in it. */
    const bool typing = SDL_IsTextInputActive() == SDL_TRUE || pvz2_sandbox_toolkit_visible();
    const auto held = [&](SDL_Scancode s) {
        if (g_test_frames > 0) return (int)s == g_test_scancode;
        return g_move_cursor && focus && !typing && keys[s] != 0;
    };
    const auto pad = [&](SDL_GameControllerButton b) { return focus && button(b); };

    float mx = focus ? axis(SDL_CONTROLLER_AXIS_LEFTX) : 0, my = focus ? axis(SDL_CONTROLLER_AXIS_LEFTY) : 0;
    if (held(SDL_SCANCODE_LEFT) || held(SDL_SCANCODE_A) || pad(SDL_CONTROLLER_BUTTON_DPAD_LEFT)) mx -= 1;
    if (held(SDL_SCANCODE_RIGHT) || held(SDL_SCANCODE_D) || pad(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) mx += 1;
    if (held(SDL_SCANCODE_UP) || held(SDL_SCANCODE_W) || pad(SDL_CONTROLLER_BUTTON_DPAD_UP)) my -= 1;
    if (held(SDL_SCANCODE_DOWN) || held(SDL_SCANCODE_S) || pad(SDL_CONTROLLER_BUTTON_DPAD_DOWN)) my += 1;
    const float length = std::sqrt(mx * mx + my * my);
    if (length > 1) { mx /= length; my /= length; }

    /* Slow at first, for small steps; full speed after a third of a second. */
    g_held_for = length > 0 ? g_held_for + dt : 0;
    float speed = wh * kScreensPerSecond * std::min(1.0f, 0.35f + g_held_for * 2.0f);
    if (held(SDL_SCANCODE_LSHIFT) || pad(SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) speed *= 0.4f;
    if (pad(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) speed *= 1.8f;

    const bool click = held(SDL_SCANCODE_SPACE) || held(SDL_SCANCODE_RETURN) ||
                       held(SDL_SCANCODE_KP_ENTER) || pad(SDL_CONTROLLER_BUTTON_A);
    if ((length > 0 || click) && !g_pointer_valid) {
        g_x = ww * 0.5f;
        g_y = wh * 0.5f;
        g_pointer_valid = true;
    }
    if (length > 0) {
        g_x = std::clamp(g_x + mx * speed * dt, 0.0f, ww - 1.0f);
        g_y = std::clamp(g_y + my * speed * dt, 0.0f, wh - 1.0f);
        if (g_move_cursor) SDL_WarpMouseInWindow(window, (int)g_x, (int)g_y);
        send_mouse(window, SDL_MOUSEMOTION);
    }
    if (click != g_click) {
        g_click = click;
        if (click) g_wheel.stop(sink);
        send_mouse(window, click ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP);
    }

    const bool back = pad(SDL_CONTROLLER_BUTTON_B) || pad(SDL_CONTROLLER_BUTTON_START);
    if (back && !g_back_was) send_key(window, SDLK_ESCAPE);
    g_back_was = back;
    const bool panel = pad(SDL_CONTROLLER_BUTTON_BACK);
    if (panel && !g_panel_was) send_key(window, SDLK_F8);
    g_panel_was = panel;

    /* Right stick, Page Up / Page Down: a steady scroll. */
    float sx = focus ? -axis(SDL_CONTROLLER_AXIS_RIGHTX) : 0, sy = focus ? -axis(SDL_CONTROLLER_AXIS_RIGHTY) : 0;
    if (held(SDL_SCANCODE_PAGEUP)) sy += 1;
    if (held(SDL_SCANCODE_PAGEDOWN)) sy -= 1;
    if ((sx != 0 || sy != 0) && !g_click && !g_scroll_blocked) {
        const float x = g_pointer_valid ? g_x * game_w / ww : game_w * 0.5f;
        const float y = g_pointer_valid ? g_y * game_h / wh : game_h * 0.5f;
        g_wheel.add(x, y, sx * dt * 9.0f, sy * dt * 9.0f);
    }
    /* One finger: a held mouse button wins over the wheel. */
    if (g_scroll_blocked || (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0) g_wheel.stop(sink);
    g_wheel.tick(game_w, game_h, sink);
    if (g_test_frames > 0) --g_test_frames;
}

/* ---- self-test ----------------------------------------------------------- */

namespace {
struct Touch { int phase, x, y; };
std::vector<Touch> g_seen;
void record(int phase, int x, int y) { g_seen.push_back({phase, x, y}); }
} // namespace

extern "C" int pvz2_controls_selftest(void) {
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char *what) {
        ++checks;
        if (!ok) ++failures;
        std::printf("controls-selftest: %s %s\n", ok ? "ok  " : "FAIL", what);
    };
    const auto run = [&](float x, float y, float dx, float dy, int ticks) {
        g_seen.clear();
        WheelDrag drag;
        drag.add(x, y, dx, dy);
        for (int i = 0; i < ticks; ++i) drag.tick(960, 540, record);
        return drag.down();
    };
    /* Distance dragged with the finger down, and whether every gesture closes. */
    const auto travel = [&](bool vertical) {
        int sum = 0;
        for (std::size_t i = 1; i < g_seen.size(); ++i)
            if (g_seen[i].phase == PVZ2_TOUCH_MOVE)
                sum += vertical ? g_seen[i].y - g_seen[i - 1].y : g_seen[i].x - g_seen[i - 1].x;
        return sum;
    };
    bool down = run(480, 300, 0, -1, 40);
    check(!down && g_seen.size() > 3 && g_seen.front().phase == PVZ2_TOUCH_DOWN &&
              g_seen.back().phase == PVZ2_TOUCH_UP, "one notch is one closed gesture");
    check(std::abs(travel(true) + 80) <= 2, "one notch down moves the finger 80 up");
    down = run(480, 10, 0, -12, 300);
    int in = 0, out = 0;
    bool inside = true;
    for (const Touch &t : g_seen) {
        in += t.phase == PVZ2_TOUCH_DOWN;
        out += t.phase == PVZ2_TOUCH_UP;
        inside = inside && t.y >= 70 && t.y <= 470 && t.x >= 0 && t.x < 960;
    }
    check(!down && in == out && in > 1, "a long turn lifts and starts again");
    check(inside, "never touches the edge bars");
    check(travel(true) < -700, "a long turn keeps going");
    run(480, 300, 2, 0, 60);
    check(std::abs(travel(false) - 160) <= 3 && travel(true) == 0, "sideways stays sideways");
    {
        g_seen.clear();
        WheelDrag drag;
        drag.add(480, 300, 0, -5);
        for (int i = 0; i < 4; ++i) drag.tick(960, 540, record);
        drag.stop(record);
        const std::size_t n = g_seen.size();
        for (int i = 0; i < 9; ++i) drag.tick(960, 540, record);
        check(!drag.down() && g_seen.back().phase == PVZ2_TOUCH_UP && g_seen.size() == n,
              "a click ends the wheel's gesture");
    }
    /* A release waits for the next batch when a move goes in this one. */
    std::vector<std::uint8_t> batch;
    while (pvz2native::input::drain(batch, 4096) != 0) {}
    pvz2_input_push_touch(PVZ2_TOUCH_DOWN, 10, 10);
    pvz2_input_push_touch(PVZ2_TOUCH_MOVE, 10, 90);
    pvz2_input_push_touch(PVZ2_TOUCH_UP, 10, 90);
    check(pvz2native::input::drain(batch, 4096) == 2, "move and release are not sent together");
    check(pvz2native::input::drain(batch, 4096) == 0, "nor in the same frame's second batch");
    pvz2_input_next_frame();
    check(pvz2native::input::drain(batch, 4096) == 1, "the release goes in the next frame");
    pvz2_input_push_touch(PVZ2_TOUCH_DOWN, 10, 10);
    pvz2_input_push_touch(PVZ2_TOUCH_UP, 10, 10);
    check(pvz2native::input::drain(batch, 4096) == 2, "a plain tap is not delayed");
    /* A made-up gamepad: SDL reports it like a plugged one. */
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_Window *window = nullptr;
    int index = -1;
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) == 0) {
        window = SDL_CreateWindow("controls-selftest", 0, 0, 960, 540, SDL_WINDOW_HIDDEN);
        index = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX,
                                          SDL_CONTROLLER_BUTTON_MAX, 0);
    }
    check(window != nullptr && index >= 0, "a virtual gamepad can be made");
    if (window != nullptr && index >= 0) {
        if (g_pad != nullptr) SDL_GameControllerClose(g_pad);
        g_pad = nullptr;
        g_move_cursor = false;
        g_test_focus = true;
        open_pad(index);
        SDL_Joystick *stick = g_pad != nullptr ? SDL_GameControllerGetJoystick(g_pad) : nullptr;
        check(stick != nullptr, "the gamepad opens");
        int motions = 0, last_x = 0, last_y = 0, downs = 0, ups = 0, backs = 0;
        const auto frames = [&](int n) {
            for (int i = 0; i < n; ++i) {
                SDL_GameControllerUpdate();
                pvz2_controls_tick(window, 1 / 60.0f, 960, 540, record);
                SDL_Event e;
                while (SDL_PollEvent(&e)) {
                    if (e.type == SDL_MOUSEMOTION && e.motion.which == PVZ2_CONTROLS_MOUSE_ID) {
                        ++motions; last_x = e.motion.x; last_y = e.motion.y;
                    }
                    downs += e.type == SDL_MOUSEBUTTONDOWN && e.button.which == PVZ2_CONTROLS_MOUSE_ID;
                    ups += e.type == SDL_MOUSEBUTTONUP && e.button.which == PVZ2_CONTROLS_MOUSE_ID;
                    backs += e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE;
                }
            }
        };
        if (stick != nullptr) {
            SDL_JoystickSetVirtualAxis(stick, SDL_CONTROLLER_AXIS_LEFTX, 32767);
            frames(20);
            SDL_JoystickSetVirtualAxis(stick, SDL_CONTROLLER_AXIS_LEFTX, 0);
            frames(2);
            const int stopped = motions;
            frames(5);
            check(motions > 10 && last_x > 520 && last_y == 270, "the left stick moves the pointer right");
            check(motions == stopped, "a released stick stops it");
            SDL_JoystickSetVirtualButton(stick, SDL_CONTROLLER_BUTTON_A, 1);
            frames(3);
            SDL_JoystickSetVirtualButton(stick, SDL_CONTROLLER_BUTTON_A, 0);
            frames(3);
            check(downs == 1 && ups == 1, "A is one click");
            SDL_JoystickSetVirtualButton(stick, SDL_CONTROLLER_BUTTON_B, 1);
            frames(5);
            SDL_JoystickSetVirtualButton(stick, SDL_CONTROLLER_BUTTON_B, 0);
            frames(3);
            check(backs == 1, "B is one Back");
            g_seen.clear();
            SDL_JoystickSetVirtualAxis(stick, SDL_CONTROLLER_AXIS_RIGHTY, 32767);
            frames(12);
            SDL_JoystickSetVirtualAxis(stick, SDL_CONTROLLER_AXIS_RIGHTY, 0);
            frames(20);
            check(g_seen.size() > 4 && g_seen.front().phase == PVZ2_TOUCH_DOWN &&
                      g_seen.back().phase == PVZ2_TOUCH_UP && travel(true) < -40,
                  "the right stick scrolls down");
            /* In a level: a gesture under way closes, and no new one begins. */
            SDL_JoystickSetVirtualAxis(stick, SDL_CONTROLLER_AXIS_RIGHTY, 32767);
            frames(6);
            pvz2_controls_block_scroll(1);
            frames(1);
            check(g_seen.back().phase == PVZ2_TOUCH_UP, "entering a level lifts the finger");
            g_seen.clear();
            pvz2_controls_wheel(480, 300, 0, -3);
            frames(20);
            check(g_seen.empty(), "in a level the wheel and the right stick touch nothing");
            SDL_JoystickSetVirtualAxis(stick, SDL_CONTROLLER_AXIS_RIGHTY, 0);
            frames(2);
            pvz2_controls_block_scroll(0);
            pvz2_controls_wheel(480, 300, 0, -1);
            frames(40);
            check(g_seen.size() > 3 && g_seen.back().phase == PVZ2_TOUCH_UP, "out of it they work again");
            /* The plant chooser: its list is the lower half of the screen. */
            for (const int at : {290, 400, 500}) {
                g_seen.clear();
                pvz2_controls_wheel(480, at, 0, 2);
                frames(60);
                check(!g_seen.empty() && g_seen.front().y >= 280 && g_seen.front().y <= at && travel(true) > 60,
                      "the wheel scrolls a list in the lower half up");
            }
        }
    }
    std::printf("controls-selftest: %s (%d checks, %d failures)\n", failures == 0 ? "PASS" : "FAIL",
                checks, failures);
    std::fflush(stdout);
    return failures == 0 ? 0 : 1;
}
