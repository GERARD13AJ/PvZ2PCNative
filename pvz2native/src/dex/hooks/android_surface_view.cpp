// SPDX-License-Identifier: MIT
/* com.popcap.SexyAppFramework.AndroidSurfaceView
 *
 * The GLSurfaceView the engine renders into. Everything it asks this class is
 * about the drawing surface itself: how big it is, what GL level it has, which
 * framebuffer object represents the screen.
 */

#include <pvz2native/dex/dex.h>

#include <pvz2native/surface.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace pvz2native {
namespace dex {
namespace {

constexpr const char *kClass = "com/popcap/SexyAppFramework/AndroidSurfaceView";

/* boolean Graphics_IsOpenGLES20() -- the host context is a desktop GL
 * compatibility profile, which exposes everything GLES2 needs (and the GLES1
 * fixed-function calls the engine also makes). */
void is_opengl_es20(DexCall &d) { d.ret_bool(true); }

/* boolean Graphics_CanSetGLViewScaleFactor() */
void can_set_scale_factor(DexCall &d) { d.ret_bool(true); }

/* void Graphics_GetScreenSizeInPixels(int[] outWidthHeight)
 * void Graphics_GetScreenSizeInPoints(int[] outWidthHeight)
 *
 * The real Java fills the array from mOrigAppWidth/mOrigAppHeight. THIS is
 * where LawnApp's mOrigScreenWidth/mOrigScreenHeight ultimately come from, and
 * every geometric quantity derives from them: SetWidthHeight computes
 * mWidth = height * (origW / origH), and ReinitForSurfaceChange re-reads
 * mWidth/mHeight for landscape orientations. A bad pair collapses the viewport
 * -- the symptom was glViewport(0, 0, 0, 1280).
 *
 * The array is the first vararg, so it has to be read THROUGH the va_list:
 * writing to r3 directly scribbled over the argument block and left the real
 * array untouched. */
void get_screen_size(DexCall &d) {
    std::uint32_t out = d.arg(0);
    if (out == 0 || !d.c.in_bounds(out, 8)) return;
    d.c.write32(out + 0, pvz2_surface_width());
    d.c.write32(out + 4, pvz2_surface_height());
}

/* int Graphics_GetGLViewSysFBO() -- 0 is the default framebuffer, which is
 * exactly what the host window presents. Hooked explicitly so the answer is
 * stated rather than inherited from the unhooked default. */
void get_sys_fbo(DexCall &d) { d.ret(0); }

/* float Graphics_GetGLViewScaleFactor() / void Graphics_SetGLViewScaleFactor(float)
 *
 * M0.8.44: the 13.5.2 Java keeps a field, initialised to 0.5f in both
 * constructors, that Set writes and Get returns. Unhooked, Get answered 0 and
 * Set was dropped. A float return travels in r0 (softfp JNI), so the raw bits
 * are returned. */
std::uint32_t g_view_scale_bits = 0x3F000000u; /* 0.5f */

void get_scale_factor(DexCall &d) {
    /* Diagnostic: PVZ2_GLVIEW_SCALE_GET=<float> overrides the answer (e.g. 0
     * reproduces the old unhooked behaviour) to test what the engine does with it. */
    if (const char *forced = std::getenv("PVZ2_GLVIEW_SCALE_GET")) {
        const float v = static_cast<float>(std::atof(forced));
        std::uint32_t bits = 0;
        std::memcpy(&bits, &v, 4);
        d.ret(bits);
        return;
    }
    d.ret(g_view_scale_bits);
}

void set_scale_factor(DexCall &d) {
    if (d.c.regs64 || d.va == 0) {
        d.c.log("[surface] Graphics_SetGLViewScaleFactor: argument not readable on this "
                "call form -- value ignored");
        return;
    }
    float value = 0.0f;
    if (d.is_array) {
        /* Call*MethodA: jvalue array, the float sits in the first 4 bytes. */
        const std::uint32_t bits = d.c.read32(static_cast<std::uint32_t>(d.va));
        std::memcpy(&value, &bits, 4);
    } else {
        /* Call*MethodV on ARM32: a float vararg is promoted to double and
         * 8-byte aligned in the argument block. */
        const std::uint32_t at = (static_cast<std::uint32_t>(d.va) + 7u) & ~7u;
        const std::uint64_t bits = static_cast<std::uint64_t>(d.c.read32(at)) |
                                   (static_cast<std::uint64_t>(d.c.read32(at + 4)) << 32);
        double dv = 0.0;
        std::memcpy(&dv, &bits, 8);
        value = static_cast<float>(dv);
    }
    std::memcpy(&g_view_scale_bits, &value, 4);
    d.c.log("[surface] Graphics_SetGLViewScaleFactor(%g)", static_cast<double>(value));
}

/* M0.8.45 -- from the 13.5.2 AndroidSurfaceView.java:
 * float Graphics_GetPointSizeInPixels() returns DisplayMetrics.density. This
 * port reports the screen in points == pixels (get_screen_size answers both),
 * so the consistent density is 1.0. Unhooked it answered 0.0 -- a divisor. */
void get_point_size_in_pixels(DexCall &d) {
    const float density = 1.0f;
    std::uint32_t bits = 0;
    std::memcpy(&bits, &density, 4);
    d.ret(bits);
}

/* void Graphics_GetSafeRect(int[] out): four insets (left, right, top, bottom)
 * -- a desktop window has no notch or cutout, so all four are 0. */
void get_safe_rect(DexCall &d) {
    const std::uint32_t out = d.arg(0);
    if (out == 0 || !d.c.in_bounds(out, 16)) return;
    for (std::uint32_t i = 0; i < 4; ++i) d.c.write32(out + i * 4, 0);
}

/* void Graphics_SetFramerate(int): the frame pacing here is [video] fps_limit. */
void set_framerate(DexCall &d) {
    static bool said = false;
    if (!said) {
        said = true;
        d.c.log("[surface] Graphics_SetFramerate(%d) -- pacing is [video] fps_limit here",
                (int)d.arg(0));
    }
}

}  // namespace

void register_android_surface_view(HookTable &t) {
    t.add(kClass, "Graphics_GetPointSizeInPixels", get_point_size_in_pixels); /* M0.8.45 */
    t.add(kClass, "Graphics_GetSafeRect", get_safe_rect);                     /* M0.8.45 */
    t.add(kClass, "Graphics_SetFramerate", set_framerate);                    /* M0.8.45 */
    t.add(kClass, "Graphics_IsOpenGLES20", is_opengl_es20);
    t.add(kClass, "Graphics_CanSetGLViewScaleFactor", can_set_scale_factor);
    t.add(kClass, "Graphics_GetScreenSizeInPixels", get_screen_size);
    t.add(kClass, "Graphics_GetScreenSizeInPoints", get_screen_size);
    t.add(kClass, "Graphics_GetGLViewSysFBO", get_sys_fbo);
    t.add(kClass, "Graphics_GetGLViewScaleFactor", get_scale_factor);
    t.add(kClass, "Graphics_SetGLViewScaleFactor", set_scale_factor);
}

}  // namespace dex
}  // namespace pvz2native
