// SPDX-License-Identifier: MIT
/* com.popcap.SexyAppFramework.SexyAppFrameworkActivity
 *
 * The Activity itself. The engine only asks it one thing that matters, but it
 * is the single most important call in the whole boot.
 */

#include <pvz2native/dependencies/vfs.h>
#include <pvz2native/dex/dex.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace pvz2native {
namespace dex {
namespace {

constexpr const char *kClass = "com/popcap/SexyAppFramework/SexyAppFrameworkActivity";
constexpr const char *kClassPvZ2 = "com/popcap/PvZ2/PvZ2GameActivity";

/* static String FrameworkInfo_SysGetMainExpansionFilePath()
 *
 * The engine asks Java for the .obb path and then opens it with plain libc --
 * THIS is how the RSB reaches memory (doc 9.23). The real Java
 * (SexyAppFrameworkActivity.java:289) resolves it through the APK-expansion
 * downloader database to /storage/.../Android/obb/<pkg>/main.7.<pkg>.obb.
 *
 * Note the leading slash: ResStreamsManager::LoadRSB only uses a path verbatim
 * when it starts with '/', and otherwise treats it as a relative resource name
 * to be routed through the Java asset API. obb_guest_path() preserves that;
 * vfs::translate() strips the slash again on the way to the host. */
void main_expansion_file_path(DexCall &d) {
    d.ret_string(vfs::obb_guest_path());
}

void ret_true(DexCall &d) { d.ret_bool(true); }
void ret_false(DexCall &d) { d.ret_bool(false); }

/* com.popcap.SexyAppFramework.AndroidNotification
 *
 * One of the eight objects Native_GameAppInitialize receives (symbols.cpp,
 * kGameAppInitArgs1352[6]). During Native_applicationWillFinishLaunching the
 * engine builds a JavaMethod for `AndroidNotification.<init>()V` and calls it
 * through a virtual slot; with the class absent from the hook table the method
 * stays "Uninitialized Java Method" and the call site at ELF 0x021a560c does
 *   ldr r0,[r7]; ldr r1,[r0,#0x34]; mov r0,r7; blx r1
 * with r1 == 0, which is the NULL CALL that ends WillFinishLaunching before
 * LawnApp is built (sp 0x15fffe50 instead of 0x16000000, 108 words deep).
 *
 * Both methods are void; a desktop port has no notification shade, so the
 * correct answer is the Java default -- do nothing -- rather than a fake object.
 * This is a bridge parity fix, not a fabricated global: the class exists in the
 * real Java layer (SexyAppFrameworkActivity.CreateGameApp does
 * `new AndroidNotification()` before calling Native_GameAppInitialize). */
constexpr const char *kNotification = "com/popcap/SexyAppFramework/AndroidNotification";
void notification_noop(DexCall &) {}

/* ---- M0.8.45: SexyAppFrameworkActivity methods from the [jni-census] ------
 * Answers from the 13.5.2 SexyAppFrameworkActivity.java. */

/* long Diag_GetMemoryTotal/Available/Used(): ActivityManager.MemoryInfo and
 * Debug.MemoryInfo on a device. The memory that matters to the game here is
 * its own guest heap, so that is what is reported: total = heap size,
 * used = in use, available = free minus Android's usual low-memory threshold
 * (64 MiB here). Unhooked they answered 0 -- "no memory at all". */
constexpr std::uint64_t kLowMemoryThreshold = 64ull * 1024 * 1024;
void diag_memory_total(DexCall &d) {
    std::uint64_t in_use = 0, peak = 0, total = 0;
    d.c.rt->heap.usage(in_use, peak, total);
    d.ret64(total);
}
void diag_memory_used(DexCall &d) {
    std::uint64_t in_use = 0, peak = 0, total = 0;
    d.c.rt->heap.usage(in_use, peak, total);
    d.ret64(in_use);
}
void diag_memory_available(DexCall &d) {
    std::uint64_t in_use = 0, peak = 0, total = 0;
    d.c.rt->heap.usage(in_use, peak, total);
    const std::uint64_t free_bytes = total > in_use ? total - in_use : 0;
    d.ret64(free_bytes > kLowMemoryThreshold ? free_bytes - kLowMemoryThreshold : 0);
}

/* void Device_ExitToHome() / Device_KillApplication(): both end in finish(),
 * which closes the game for the player. Here that is closing the window. */
void kill_application(DexCall &d) {
    d.c.log("[activity] the game asked to close (finish()) -- exiting");
    std::fflush(nullptr);
    std::_Exit(0);
}

/* boolean Device_IsTablet(): screenLayout >= LARGE. This port presents the
 * game as a phone ("like on a phone" is the target), so false. */
void is_tablet(DexCall &d) { d.ret_bool(false); }

/* String Info_SysGetIntentExtraDataString(String): reads the launch intent's
 * "data.fields" bundle; a normal launch has none, so null. */
void intent_extra_string(DexCall &d) { d.ret(0); }

/* Nothing to do on a desktop: UI_DidRecieveFocus removes the splash screen,
 * Start/StopTracing are systrace sections, Increment/PutMetrics feed EA's
 * metrics, Device_ForceRotateToOrientation rotates a phone. */
void activity_noop(DexCall &) {}

/* static boolean getHasCrashReport(): no crash reporter runs here. */
void has_crash_report(DexCall &d) { d.ret_bool(false); }

/* AndroidNotification.getTimezone() -> AndroidUtil.getTimezone():
 *   raw = TimeZone.getDefault().getRawOffset() / 1000 (no DST)
 *   sign "+" or "-", |raw|; h = Math.round(raw / 3600f);
 *   String.format("UTC%s%02d:%02d", sign, h, (raw - h * 3600) / 60) */
void notification_timezone(DexCall &d) {
    long raw = 0;
#if defined(_WIN32)
    TIME_ZONE_INFORMATION tz{};
    GetTimeZoneInformation(&tz);
    raw = -static_cast<long>(tz.Bias) * 60; /* Bias: UTC = local + Bias (minutes) */
#endif
    const char *sign = "+";
    if (raw < 0) { raw = -raw; sign = "-"; }
    const long h = static_cast<long>(std::floor(static_cast<float>(raw) / 3600.0f + 0.5f));
    char buf[32];
    std::snprintf(buf, sizeof(buf), "UTC%s%02ld:%02ld", sign, h, (raw - h * 3600) / 60);
    d.ret_string(buf);
}

}  // namespace

void register_framework_activity(HookTable &t) {
    /* M0.8.45 */
    for (const char *cls : {kClass, kClassPvZ2}) {
        t.add(cls, "Diag_GetMemoryTotal", diag_memory_total);
        t.add(cls, "Diag_GetMemoryUsed", diag_memory_used);
        t.add(cls, "Diag_GetMemoryAvailable", diag_memory_available);
        t.add(cls, "Device_ExitToHome", kill_application);
        t.add(cls, "Device_KillApplication", kill_application);
        t.add(cls, "Device_IsTablet", is_tablet);
        t.add(cls, "Device_ForceRotateToOrientation", activity_noop);
        t.add(cls, "Info_SysGetIntentExtraDataString", intent_extra_string);
        t.add(cls, "UI_DidRecieveFocus", activity_noop);
        t.add(cls, "StartTracing", activity_noop);
        t.add(cls, "StopTracing", activity_noop);
        t.add(cls, "IncrementMetrics", activity_noop);
        t.add(cls, "PutMetrics", activity_noop);
        t.add(cls, "getHasCrashReport", has_crash_report);
    }
    t.add(kNotification, "getTimezone", notification_timezone);
    t.add(kNotification, "<init>", notification_noop);
    t.add(kNotification, "deleteNotificationChannel", notification_noop);

    t.add(kClass, "FrameworkInfo_SysGetMainExpansionFilePath", main_expansion_file_path);
    t.add(kClassPvZ2, "FrameworkInfo_SysGetMainExpansionFilePath", main_expansion_file_path);

    t.add(kClass, "expansionFileDelivered", ret_true);
    t.add(kClassPvZ2, "expansionFileDelivered", ret_true);

    t.add(kClass, "isGooglePlayExpansionEnabled", ret_true);
    t.add(kClassPvZ2, "isGooglePlayExpansionEnabled", ret_true);

    t.add(kClass, "needsToUpdateDB", ret_false);
    t.add(kClassPvZ2, "needsToUpdateDB", ret_false);

    t.add(kClass, "fetchExpansionFile", ret_true);
    t.add(kClassPvZ2, "fetchExpansionFile", ret_true);

    t.add(kClass, "needToDownloadExpansionFile", ret_false);
    t.add(kClassPvZ2, "needToDownloadExpansionFile", ret_false);
}

}  // namespace dex
}  // namespace pvz2native
