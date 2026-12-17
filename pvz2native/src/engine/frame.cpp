// SPDX-License-Identifier: MIT
/* One frame of the game.
 *
 * Native_onDrawFrame is the whole steady state: it drains the AndroidAppEvent
 * list, ticks LawnApp::Update and draws. The host, not this layer, owns the
 * loop -- SDL has to pump its message queue and swap buffers between frames,
 * which is impossible while one call runs the boot and hundreds of frames to
 * completion (the window would never pump and Windows would mark it
 * "Not responding"). */

#include <pvz2native/engine/engine.h>

#include <cstdio>

#include <pvz2native/config.h>
#include <pvz2native/dex/hooks/android_platform.h>
#include <pvz2native/game/symbols.h>
#include <pvz2native/runtime/dynarmic_config.h>
#include <pvz2native/runtime/guest_runtime.h>

namespace pvz2native {
namespace engine {

void draw_frame(pvz2_elf_image_t *img, GuestRuntime *rt, int index) {
    char label[64];

    /* Deliver queued lifecycle events BEFORE drawing, when the version has a
     * separate native for it -- see GameSymbols::native.pump_message_queue.
     * The lifecycle natives only ENQUEUE (applicationDidBecomeActive builds a
     * message and hands it to a mutex-guarded ring buffer), so without this the
     * engine never learns it is in the foreground and every frame draws
     * nothing. Java calls both per frame; the order matters, because a frame
     * should act on the events that preceded it. */
    if (sym().native.pump_message_queue != 0) {
        std::snprintf(label, sizeof(label), "PumpMessageQueue[%d]", index);
        runtime::run_at_offset(img, rt, label, sym().native.pump_message_queue, {}, true);
    }

    /* M0.8.44: what AndroidHttpProxy's receiver does on a device -- push the
     * connectivity state on registration and then once a second. Frame 0 and
     * every 60th frame (the loop is paced at 60 fps). The value is the same
     * [game] network setting GetNetworkStatus reports (0 = none by default).
     * The native ignores thiz, so the proxy's class handle stands in for it. */
    if (sym().native.set_network_status != 0 && index % 60 == 0) {
        static bool announced = false;
        const std::uint32_t status = static_cast<std::uint32_t>(pvz2_config()->network_status);
        if (!announced) {
            announced = true;
            std::printf("pvz2: [net] pushing Native_SetCurrentNetworkStatus(%u) every 60 frames\n",
                        static_cast<unsigned>(status));
        }
        const std::uint32_t thiz =
            rt->find_or_alloc_class("com/popcap/SexyAppFramework/AndroidHttpProxy");
        std::snprintf(label, sizeof(label), "SetCurrentNetworkStatus[%d]", index);
        runtime::run_at_offset(img, rt, label, sym().native.set_network_status, {thiz, status},
                               true);
    }

    /* M0.8.44: GluCentralServices timers (AndroidPlatform.scheduleEvent). */
    if (!img->is_64bit) dex::pump_glu_timers(img, rt);

    std::snprintf(label, sizeof(label), "Native_onDrawFrame[%d]", index);
    runtime::run_at_offset(img, rt, label, sym().native.on_draw_frame, {}, true);
}

}  // namespace engine
}  // namespace pvz2native
