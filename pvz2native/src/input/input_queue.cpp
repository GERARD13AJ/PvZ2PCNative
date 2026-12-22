// SPDX-License-Identifier: MIT
/* The host-to-guest input queue -- see include/pvz2native/input/input_queue.h.
 *
 * Record layouts were read out of the engine's own dispatch handlers
 * (off_CCFA10, seven entries). Each handler advances the cursor by its own
 * record size, so the sizes below are not a convention we chose -- they are
 * what the engine will step over, and getting one wrong desynchronises every
 * later record in the same frame.
 */

#include <pvz2native/input/input_queue.h>
#include <pvz2native/diagnostics/event_log.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>

namespace {

/* Milliseconds since the epoch, on the SAME clock the engine sees through
 * gettimeofday (libc_time.cpp's now_ns uses system_clock too). It matters that
 * the two agree: the engine timestamps nothing itself -- it stores the value we
 * put in the touch record and compares it against its own gettimeofday-derived
 * clock, so a different epoch would make every gesture look impossibly old. */
double now_ms() {
    return (double)std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

struct Event {
    enum class Kind { Touch, Key, Text, Back } kind;
    int a = 0, b = 0, c = 0;    /* touch: phase,x,y  |  key: keycode,down */
    std::uint32_t id = 0;       /* touch id; see g_next_touch_id */
    double time_ms = 0.0;       /* when it happened, not when it was drained */
    std::string text;
};

/* Touch ids must NEVER be zero.
 *
 * The engine's gesture recognizer keeps the id of the touch it captured in a
 * slot it leaves ZEROED when it has captured nothing, and its touch-up handler
 * (sub_1C9FEC) decides whether the gesture is its own with a bare
 *     if (incoming_id == captured_id) { ...; return 1; }
 * A hardcoded id of 0 therefore matched "nothing captured" on every single
 * release, so the recognizer swallowed EVERY touch-up and returned "handled" --
 * the real UI path (sub_9C7428 -> sub_9DAB60) never ran. That one function is
 * both what delivers MouseUp to the captured widget and what clears the hover
 * (it ends in sub_9D9F80(screen, -1, -1)), which is exactly why a clicked
 * button stayed lit forever and never fired.
 *
 * A monotonic counter per touch sequence also matches what the field really is:
 * a unique touch handle, not Android's pointer index (which does start at 0). */
std::atomic<std::uint32_t> g_next_touch_id{1};
std::atomic<std::uint32_t> g_active_touch_id{1};

/* M0.8.44: the 13.5.2 Java (AndroidUIEventManager.UITouchEvent) writes
     ident = MotionEvent pointer id + 1
 * so the one pointer a mouse has is ALWAYS 1 -- never 0 (which the comment
 * above is about) and never a growing counter. Reflourished-Darwin documents a
 * minigame that ignored taps while ids counted up (GAME-NOTES, "Touch IDs").
 * g_next_touch_id/g_active_touch_id are kept for the code that reads them. */
std::uint32_t touch_id_for(int phase) {
    (void)phase;
    g_active_touch_id.store(1, std::memory_order_relaxed);
    return 1;
}

std::mutex g_lock;
std::deque<Event> g_queue;
std::atomic<int> g_keyboard_wanted{0};

/* A runaway producer must not grow this without bound; input older than this
 * is worthless anyway. */
constexpr std::size_t kMaxQueued = 256;

/* The last MOVE the game took, for the release rule in drain(); under g_lock. */
constexpr double kReleaseWaitMs = 250.0;
unsigned g_frame = 0, g_moved_frame = 0;
bool g_moved = false, g_release_held = false;
double g_moved_ms = 0;

void push(Event ev) {
    /* M0.8.44: the 13.5.2 Java stamps touches with GetTimeStamp() =
     * System.nanoTime() / 1e9 -- SECONDS on a monotonic clock. This port's
     * clock_gettime answers every clock id from the system clock, so the value
     * is seconds on that same base: the engine compares like with like. (The
     * field keeps its old name; it now holds seconds.) */
    ev.time_ms = now_ms() / 1000.0; /* stamped on arrival, not on drain */
    std::lock_guard<std::mutex> lk(g_lock);
    /* M0.8.45: consecutive MOVEs of the same pointer that the engine has not
     * read yet collapse into the newest one -- Android batches move samples
     * into one ACTION_MOVE the same way. A mouse fires a motion event on every
     * pump while a frame can take a second at boot, and the engine reads at
     * most 21 touch records per UI_ProcessEvents; without this a drag could
     * pile up past kMaxQueued and push the DOWN that started it out of the
     * queue, so the seed packet was never picked up. DOWN and UP are never
     * merged. */
    if (ev.kind == Event::Kind::Touch && ev.a == PVZ2_TOUCH_MOVE && !g_queue.empty()) {
        Event &back = g_queue.back();
        if (back.kind == Event::Kind::Touch && back.a == PVZ2_TOUCH_MOVE && back.id == ev.id) {
            back.b = ev.b;
            back.c = ev.c;
            back.time_ms = ev.time_ms;
            return;
        }
    }
    if (g_queue.size() >= kMaxQueued) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            std::printf("pvz2: [input] queue full (%zu events) -- oldest event dropped\n",
                        g_queue.size());
            std::fflush(stdout);
        }
        g_queue.pop_front();
    }
    g_queue.push_back(std::move(ev));
}

void put32(std::vector<std::uint8_t> &out, std::uint32_t v) {
    out.push_back((std::uint8_t)(v & 0xFF));
    out.push_back((std::uint8_t)((v >> 8) & 0xFF));
    out.push_back((std::uint8_t)((v >> 16) & 0xFF));
    out.push_back((std::uint8_t)((v >> 24) & 0xFF));
}

/* Size the engine will advance the cursor by for this event. */
std::size_t record_size(const Event &ev) {
    switch (ev.kind) {
        case Event::Kind::Touch: return 48;
        case Event::Kind::Key: return 32;
        case Event::Kind::Back: return 16;
        case Event::Kind::Text: {
            const std::size_t n = ev.text.size();
            return 12 + n + ((4 - n % 4) % 4); /* padded so the next record stays aligned */
        }
    }
    return 0;
}

void encode(std::vector<std::uint8_t> &out, const Event &ev) {
    const std::size_t start = out.size();
    switch (ev.kind) {
        case Event::Kind::Touch:
            /* sub_9F0298: reads +4, +8, +12, +16, +20, +24, a double at +28 and
             * the phase at +36, then steps 48. The two coordinate pairs are
             * both fed through the screen-to-app rescale, so they carry the
             * same position; the engine keeps one as the transformed point and
             * one as the raw one. */
            put32(out, 0);           /* +0  type */
            put32(out, ev.id);       /* +4  touch id -- never 0, see g_next_touch_id */
            put32(out, (std::uint32_t)ev.b); /* +8  x */
            put32(out, (std::uint32_t)ev.c); /* +12 y */
            /* M0.8.44: +16/+20 are the pointer's PREVIOUS position and +24
             * the tap count, which the 13.5.2 Java always writes as 1. */
            {
                static int last_x = 0, last_y = 0;
                if (ev.a == PVZ2_TOUCH_DOWN) { last_x = ev.b; last_y = ev.c; }
                put32(out, (std::uint32_t)last_x); /* +16 previous x */
                put32(out, (std::uint32_t)last_y); /* +20 previous y */
                last_x = ev.b;
                last_y = ev.c;
            }
            put32(out, 1);           /* +24 tap count */
            /* +28 is a DOUBLE (sub_9F0298 reads it as one), in milliseconds on
             * the engine's own gettimeofday clock. It used to be hardcoded to
             * zero, which makes every gesture look as if it began at the epoch
             * -- anything deriving a duration or a velocity from it gets an
             * absurd answer. */
            {
                std::uint64_t bits;
                std::memcpy(&bits, &ev.time_ms, 8);
                put32(out, (std::uint32_t)(bits & 0xFFFFFFFFu)); /* +28 low  */
                put32(out, (std::uint32_t)(bits >> 32));         /* +32 high */
            }
            put32(out, (std::uint32_t)ev.a); /* +36 phase */
            put32(out, 0);           /* +40 */
            put32(out, 0);           /* +44 */
            break;

        case Event::Kind::Key:
            /* M0.8.44: the 13.5.2 Java (AndroidUIEventManager.UIKeyEvent) writes
             *   +0 type 1, +4 keycode, +8 getUnicodeChar(), +12 getAction()
             *   (0 down, 1 up), +16 timestamp (double, seconds), +24 repeat
             *   count, +28 0xDEADBEEF -- 32 bytes.
             * The engine only dispatches action 0 (the old note "+12 must stay
             * 0"); the old encoder put the down flag at +8 and 0 at +12, which
             * turned every key RELEASE into a second press. */
            {
                const std::uint32_t unicode = ev.a == PVZ2_KEY_ENTER ? 10u : 0u;
                std::uint64_t bits;
                std::memcpy(&bits, &ev.time_ms, 8);
                put32(out, 1);                       /* +0  type */
                put32(out, (std::uint32_t)ev.a);     /* +4  Android keycode */
                put32(out, unicode);                 /* +8  unicode char */
                put32(out, ev.b ? 0u : 1u);          /* +12 action: 0 down, 1 up */
                put32(out, (std::uint32_t)(bits & 0xFFFFFFFFu)); /* +16 timestamp */
                put32(out, (std::uint32_t)(bits >> 32));
                put32(out, 0);                       /* +24 repeat count */
                put32(out, 0xDEADBEEFu);             /* +28 */
            }
            break;

        case Event::Kind::Back:
            /* M0.8.45: AndroidUIEventManager.UIBackButtonEvent.Serialize (13.5.2):
             * putInt(5) then three putInt(0xDEADBEEF) -- 16 bytes. */
            put32(out, 5);
            put32(out, 0xDEADBEEFu);
            put32(out, 0xDEADBEEFu);
            put32(out, 0xDEADBEEFu);
            break;

        case Event::Kind::Text: {
            /* sub_9F0688 -> sub_9EBD40: id at +4, byte length at +8, then the
             * raw bytes, and the cursor advances by 12 + len rounded up to 4.
             * The string is built byte by byte, so it is NOT NUL-terminated
             * and the length is authoritative. */
            const std::size_t n = ev.text.size();
            put32(out, 6);                     /* +0  type */
            put32(out, 0);                     /* +4  id */
            put32(out, (std::uint32_t)n);      /* +8  length */
            out.insert(out.end(), ev.text.begin(), ev.text.end());
            for (std::size_t pad = (4 - n % 4) % 4; pad != 0; --pad) out.push_back(0);
            break;
        }
    }
    /* If this ever trips, the engine and this encoder disagree about how far to
     * step, and every following record in the frame is misread. */
    (void)start;
}

}  // namespace

extern "C" {

void pvz2_input_push_touch(int phase, int x, int y) {
    Event ev;
    ev.kind = Event::Kind::Touch;
    ev.a = phase;
    ev.b = x;
    ev.c = y;
    /* Allocated here, not at drain time, so a DOWN/MOVE/UP sequence keeps one
     * id even when the frames that deliver them are far apart. */
    ev.id = touch_id_for(phase);
    push(std::move(ev));
}

void pvz2_input_next_frame(void) {
    std::lock_guard<std::mutex> lk(g_lock);
    ++g_frame;
}

void pvz2_input_push_key(int android_keycode, int down) {
    Event ev;
    ev.kind = Event::Kind::Key;
    ev.a = android_keycode;
    ev.b = down;
    push(std::move(ev));
}

void pvz2_input_push_back_button(void) {
    Event ev;
    ev.kind = Event::Kind::Back;
    push(std::move(ev));
}

void pvz2_input_push_text(const char *utf8) {
    if (utf8 == nullptr || *utf8 == '\0') return;
    Event ev;
    ev.kind = Event::Kind::Text;
    ev.text = utf8;
    push(std::move(ev));
}

int pvz2_input_keyboard_wanted(void) { return g_keyboard_wanted.load(std::memory_order_relaxed); }

void pvz2_input_set_keyboard_wanted(int wanted) {
    g_keyboard_wanted.store(wanted, std::memory_order_relaxed);
}

}  // extern "C"

namespace pvz2native {
namespace input {

std::size_t drain(std::vector<std::uint8_t> &out, std::size_t capacity) {
    out.clear();
    std::size_t count = 0;
    std::lock_guard<std::mutex> lk(g_lock);
    while (!g_queue.empty()) {
        const Event &ev = g_queue.front();
        const std::size_t need = record_size(ev);
        if (need == 0) { g_queue.pop_front(); continue; }
        if (out.size() + need > capacity) break; /* leave it queued for next frame */
        /* A release never goes in the same frame as a move. A mouse gives both
         * within microseconds; with no time between them the game's scroll lists
         * lose their position when the glide ends and jump back to the top (the
         * almanac, reported 2026-12-23). One frame later they glide and stay. The
         * game asks for events twice a frame, so the frame is what counts; the
         * time limit is for the boot, where no frame is counted. */
        if (ev.kind == Event::Kind::Touch) {
            if (ev.a == PVZ2_TOUCH_UP && g_moved && g_moved_frame == g_frame &&
                now_ms() - g_moved_ms < kReleaseWaitMs) {
                g_release_held = true;
                break;
            }
            if (ev.a == PVZ2_TOUCH_UP && g_release_held) g_queue.front().time_ms = now_ms() / 1000.0;
            if (ev.a != PVZ2_TOUCH_MOVE) g_moved = g_release_held = false;
            if (ev.a == PVZ2_TOUCH_MOVE) {
                g_moved = true;
                g_moved_frame = g_frame;
                g_moved_ms = now_ms();
            }
        }
        if (ev.kind == Event::Kind::Touch) {
            const char *phase = ev.a == PVZ2_TOUCH_DOWN ? "down" : ev.a == PVZ2_TOUCH_UP ? "up" : "move";
            pvz2_event_log_printf("INPUT", "deliver", "type=touch phase=%s x=%d y=%d id=%u", phase, ev.b,
                                  ev.c, ev.id);
        } else if (ev.kind == Event::Kind::Key) {
            pvz2_event_log_printf("INPUT", "deliver", "type=key code=%d down=%d", ev.a, ev.b);
        } else if (ev.kind == Event::Kind::Back) {
            pvz2_event_log_write("INPUT", "deliver", "type=back");
        } else {
            pvz2_event_log_printf("INPUT", "deliver", "type=text text=\"%s\"", ev.text.c_str());
        }
        encode(out, ev);
        g_queue.pop_front();
        ++count;
    }
    return count;
}

}  // namespace input
}  // namespace pvz2native
