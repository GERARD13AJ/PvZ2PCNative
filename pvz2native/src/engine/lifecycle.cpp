// SPDX-License-Identifier: MIT
/* The RegisterNatives-only lifecycle natives, in the order AndroidGameApp.java
 * drives them. None of these appear in the dynamic symbol table -- JNI_OnLoad
 * registers them at runtime -- which is why they are reached by offset. */

#include <pvz2native/engine/engine.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <pvz2native/diagnostics/diagnostics.h>
#include <pvz2native/game/symbols.h>
#include <pvz2native/runtime/dynarmic_config.h>
#include <pvz2native/surface.h>

namespace pvz2native {
namespace engine {

namespace rt_ = pvz2native::runtime;

/* Read-only allocation-history probe for the factory-created file driver.
 * It verifies that the object remains live across the application lifecycle. */
static void dump_file_driver_heap_state(pvz2_elf_image_t *img, GuestRuntime *rt,
                                         const char *when) {
    if (img == nullptr || img->mem == nullptr || rt == nullptr) return;
    const auto &p = sym().probe;
    if (p.file_driver == 0) return;
    const std::uint64_t global64 = img->so_base + p.file_driver;
    if (global64 + 4u > img->mem_size || global64 > 0xffffffffull) return;
    const std::uint32_t global = static_cast<std::uint32_t>(global64);
    std::uint32_t object = 0;
    std::memcpy(&object, &img->mem[global], sizeof(object));
    if (object == 0) {
        std::printf("pvz2: [file-driver-heap] %-24s global=0x%08x object=NULL\n",
                    when, global);
        return;
    }
    const std::uint32_t size = rt->heap.size_of(object);
    const std::string history = rt->heap.history(object);
    std::printf("pvz2: [file-driver-heap] %-24s global=0x%08x object=0x%08x live_size=%u\n",
                when, global, object, size);
    if (!history.empty()) std::printf("%s", history.c_str());
}

/* Native_GameAppInitialize.
 *
 * It is declared in AndroidGameApp.java as an INSTANCE native, so JNI hands it
 * (JNIEnv*, jobject thiz, arg0..arg7) -- NINE values, not eight. Passing only
 * the eight declared arguments shifted every object down one register: the
 * engine took our "surfaceView" as `thiz` and our "httpProxy" as the surface
 * view, so Graphics_GetScreenSizeInPixels was invoked on the wrong fake object
 * and left LawnApp's mOrigScreenWidth/Height reading uninitialised array
 * memory. thiz goes first.
 *
 * The class names are ground-truthed against the native method declaration in
 * classesdex/com/popcap/SexyAppFramework/AndroidGameApp.java and tagged with
 * tag_object_class(), so GetObjectClass/GetMethodID/CallXxxMethod on these
 * objects resolve to real (class, method) pairs instead of opaque handles. */
void run_game_app_initialize(pvz2_elf_image_t *img, GuestRuntime *rt) {
    /* Which objects this build declares is per-version data, so it lives in the
     * version table with every other per-version fact -- see GameSymbols. This
     * file used to keep the 1.6/4.5.2 list of eight as a local fallback, which
     * both duplicated the 9.6.1 list it differs from by one entry and broke
     * symbols.cpp's rule that adding a release touches nothing outside it. */
    const char *const *arg_classes = sym().game_app_init_args;
    const std::uint32_t arg_count = sym().game_app_init_arg_count;

    /* Refusing loudly, not silently. GameAppInitialize is the call that gives the
     * engine its surface view and http proxy; running it with the wrong number of
     * objects shifts every one down a register and corrupts the screen size
     * instead of failing, which is precisely the bug this list exists to prevent.
     * A version table entry without a list is a mistake in that entry. */
    if (arg_classes == nullptr || arg_count == 0) {
        std::printf("pvz2: [engine] %s has no game_app_init_args -- refusing to call "
                    "Native_GameAppInitialize with a guessed signature\n",
                    sym().version);
        return;
    }
    if (arg_count + 1 > rt_::memmap::kFakeObjMax) {
        std::printf("pvz2: [engine] %s declares %u objects, more than the %u the memory map "
                    "reserves -- raise kFakeObjMax in runtime/guest_memmap.h\n",
                    sym().version, arg_count, rt_::memmap::kFakeObjMax);
        return;
    }

    /* thiz first, then the declared objects. Each gets its own scratch block and
     * is tagged with the class it stands for, so GetObjectClass/GetMethodID on it
     * resolve to a real (class, method) pair instead of an opaque handle. */
    const char *thiz_class = sym().game_app_class != nullptr
                                 ? sym().game_app_class
                                 : kGameAppClass;
    std::vector<std::uint32_t> args;
    args.reserve(arg_count + 1);
    for (std::uint32_t i = 0; i <= arg_count; ++i) {
        const std::uint32_t addr = rt_::memmap::kFakeObjBase + i * rt_::memmap::kFakeObjStride;
        const char *cls = (i == 0) ? thiz_class : arg_classes[i - 1];
        /* The label is only for logging; the last path component reads well. */
        const char *slash = std::strrchr(cls, '/');
        rt_::make_fake_jstring(img, addr, slash ? slash + 1 : cls);
        rt->tag_object_class(addr, cls);
        args.push_back(addr);
    }
    rt_::run_at_offset(img, rt, "Native_GameAppInitialize", sym().native.game_app_initialize, args);

    /* It returns jboolean, and the owning Java Activity refuses to start
     * when that is false -- this port used to discard it and carry on.
     *
     * What false means, read off the body: it registers the natives, then caches
     * ~50 jmethodIDs in one short-circuiting chain (Config_*, Device_*, UI_*,
     * Resources_*, Info_Sys*, Play_*), and gives up at the FIRST link that comes
     * back 0, leaving every later slot in that cache zeroed. Nothing announces
     * it. The engine then calls through those zeroed IDs much later and from
     * somewhere else entirely -- AndroidAsyncIOFileDriver::Init asks for
     * Resources_GetUserDataFolder while SexyAppBase is still constructing -- so
     * the symptom surfaces with no trace of this call in it.
     *
     * Not fatal here on purpose: which links matter differs per build, and
     * refusing to boot on a build that merely lacks one would be worse than the
     * silence it replaces. */
    if (rt_::last_call_stats().result == 0) {
        std::printf("pvz2: [engine] Native_GameAppInitialize returned FALSE -- it abandoned its "
                    "jmethodID cache part-way, so some Java calls the engine makes later will go "
                    "through a zeroed id. Booting anyway; expect a failure far from here\n");
    }
}

/* Native_applicationWillFinishLaunching builds argv[] and runs the whole
 * SexyAppFramework constructor, which `operator new`s the LawnApp into the
 * global at sym().global.app. Its r1 (thiz) is never dereferenced, so 0 is
 * safe; a null startUrl in r2 is handled gracefully (argv becomes
 * {"Game", NULL}).
 *
 * Then, in real Java call order: onActivityStart ->
 * Native_applicationDidFinishLaunching (a nullsub, kept for fidelity),
 * onActivityResume -> Native_applicationWillBecomeForeground. The latter does
 * NOT do the work itself: it allocates an AndroidAppEvent and appends it to a
 * global std::list, which is drained and dispatched at the top of every
 * onDrawFrame. */
void run_application_launch(pvz2_elf_image_t *img, GuestRuntime *rt) {
    diagnostics::dump_frame_gate(img, "before WillFinishLaunching");
    dump_file_driver_heap_state(img, rt, "before WillFinishLaunching");
    rt_::run_at_offset(img, rt, "Native_applicationWillFinishLaunching",
                       sym().native.application_will_finish_launching, {0, 0});
    diagnostics::dump_frame_gate(img, "after WillFinishLaunching");
    dump_file_driver_heap_state(img, rt, "after WillFinishLaunching");

    /* Native_createNativeApplicationLifecycleObserver -- new in 9.6.1, 0
     * elsewhere. It runs HERE, after the framework constructor, and not right
     * after GameAppInitialize where it was first tried: the AndroidAppDriver
     * does not exist until WillFinishLaunching has built it, so anything that
     * attaches or publishes that object has nothing to work with earlier. */
    if (sym().native.create_lifecycle_observer != 0) {
        rt_::run_at_offset(img, rt, "Native_createNativeApplicationLifecycleObserver",
                           sym().native.create_lifecycle_observer, {0});
        diagnostics::dump_frame_gate(img, "after LifecycleObserver");
        dump_file_driver_heap_state(img, rt, "after LifecycleObserver");
    }

    rt_::run_at_offset(img, rt, "Native_applicationDidFinishLaunching",
                       sym().native.application_did_finish_launching, {0});
    rt_::run_at_offset(img, rt, "Native_applicationWillBecomeForeground",
                       sym().native.application_will_become_foreground, {0});
    diagnostics::dump_frame_gate(img, "after WillBecomeForeground");
    dump_file_driver_heap_state(img, rt, "after WillBecomeForeground");
}

/* onWindowFocusChanged(true) -> Native_applicationDidBecomeActive bookends the
 * surface setup.
 *
 * onSurfaceChanged reads its size from its THIRD and FOURTH arguments, because
 * as a JNI static method the first two are (JNIEnv*, jclass). Passing
 * {width, height} put them in r0/r1, so the engine read r2/r3 and got stack
 * garbage -- hence the "mOrigScreenWidth = 17533344" and "Resize: 334x1536" in
 * the logs. The size also feeds the projection matrix, so a bogus width poisons
 * rendering as well. */
void run_surface_changed(pvz2_elf_image_t *img, GuestRuntime *rt, std::uint32_t width,
                         std::uint32_t height) {
    /* The dummy words the JNI preamble eats before (width, height) differ per
     * build -- see GameSymbols::surface_changed_pad. per_frame=true keeps it
     * from logging a banner, which matters because a window drag fires this
     * every frame. */
    std::vector<std::uint32_t> size_args(sym().surface_changed_pad, 0u);
    size_args.push_back(width);
    size_args.push_back(height);
    rt_::run_at_offset(img, rt, "Native_onSurfaceChanged", sym().native.on_surface_changed,
                       size_args, true);
}

/* Construct the object stored in the legacy file_driver global before
 * application launch. ROW 13.5.2 RTTI identifies the factory result as
 * Sexy::AndroidFileSearch (base Sexy::IFileSearch), not
 * Sexy::AndroidAsyncIOFileDriver.
 *
 * Static ELF analysis distinguishes three routines:
 * - 0x021a2ef8: complete destructor; it resets the vptr and destroys members.
 * - 0x021a2f58: deleting destructor; M0.8.36 observed libc.free(this).
 * - 0x021a2fe8: AndroidFileSearch factory/constructor. It allocates 0x88 bytes,
 *   initializes the secondary base at +0x70, installs both vptrs and returns.
 *
 * The legacy file_driver global (0x02a9a794) is populated only after that
 * factory returns a live object. This publication does not prove that every
 * internal AndroidFileSearch member has been configured. */
void run_async_io_driver_init(pvz2_elf_image_t *img, GuestRuntime *rt) {
    /* M0.8.42: this is a HOST-SIDE injection -- the real Android boot never
     * calls the factory from outside. PVZ2_HOST_FILE_DRIVER=0 disables it so a
     * baseline run shows where the guest stops on its own. */
    /* M0.8.45: OFF by default. Every playable result since M0.8.43 came from
     * runs with the injection disabled -- the game builds its own file driver --
     * and the launcher never set the variable, so its sessions still had the
     * old injection on. PVZ2_HOST_FILE_DRIVER=1 brings it back for experiments. */
    const char *host_driver = std::getenv("PVZ2_HOST_FILE_DRIVER");
    if (host_driver == nullptr || std::strcmp(host_driver, "1") != 0) {
        std::printf("pvz2: [lifecycle] host file_driver injection off (default; "
                    "PVZ2_HOST_FILE_DRIVER=1 enables it): global left to the guest\n");
        return;
    }
    const auto &p = sym().probe;
    if (p.file_driver == 0 || img == nullptr || img->mem == nullptr || rt == nullptr) {
        std::printf("pvz2: [lifecycle] file_driver initialization skipped: missing image/runtime/profile address\n");
        return;
    }

    const std::uint64_t global64 = img->so_base + p.file_driver;
    if (global64 + 4u > img->mem_size) {
        std::printf("pvz2: [lifecycle] ERROR: file_driver global outside guest memory: 0x%llx\n",
                    static_cast<unsigned long long>(global64));
        return;
    }
    const std::uint32_t global = static_cast<std::uint32_t>(global64);
    std::uint32_t existing = 0;
    std::memcpy(&existing, &img->mem[global], sizeof(existing));
    std::printf("pvz2: [lifecycle] Before factory: file_driver=0x%08x\n", existing);
    if (existing != 0) {
        std::printf("pvz2: [lifecycle] Existing file_driver retained; no duplicate construction\n");
        return;
    }

    std::printf("pvz2: [lifecycle] Calling Sexy::AndroidFileSearch factory at ELF 0x021a2fe8\n");
    const std::uint32_t object = rt_::call_guest_quiet(img, rt, 0x021a2fe8);
    const auto &stats = rt_::last_call_stats();
    std::printf("pvz2: [lifecycle] Factory result=0x%08x heap_size=%u imports=%u jni=%u ticks=%llu\n",
                object, object != 0 ? rt->heap.size_of(object) : 0u,
                stats.import_calls, stats.jni_calls,
                static_cast<unsigned long long>(stats.ticks));
    if (object == 0) {
        std::printf("pvz2: [lifecycle] ERROR: factory returned NULL; file_driver remains unset\n");
        return;
    }

    rt->heap.set_trace_addr(object);
    std::memcpy(&img->mem[global], &object, sizeof(object));
    std::printf("pvz2: [lifecycle] HOST-INJECTED: published factory-created object 0x%08x to "
                "global 0x%08x (not written by the guest)\n",
                object, global);
    dump_file_driver_heap_state(img, rt, "after factory publish");

    std::uint32_t verified = 0;
    std::memcpy(&verified, &img->mem[global], sizeof(verified));
    std::printf("pvz2: [lifecycle] Verified file_driver=0x%08x\n", verified);
}

/* The three `(Z)V` state natives 9.6.1 added -- see GameSymbols::native for what
 * goes silently wrong without them. Static natives, so run_at_offset's implicit
 * JNIEnv* lands in r0, the jclass placeholder in r1, and the jboolean in r2:
 * that is the shape the bodies confirm, each doing `MOV R1, R2` before tailing
 * into its one-line setter.
 *
 * They must precede applicationDidBecomeActive, because it is the handler for
 * THAT message which reads all three and decides whether to start drawing. */
void notify_app_state(pvz2_elf_image_t *img, GuestRuntime *rt) {
    struct { std::uint64_t offset; const char *name; } kNotifies[] = {
        {sym().native.notify_surface_change, "Native_NotifySurfaceChange"},
        {sym().native.notify_app_running,    "Native_NotifyAppRunning"},
        {sym().native.notify_focus_change,   "Native_NotifyFocusChange"},
    };
    for (const auto &n : kNotifies) {
        if (n.offset == 0) continue; /* 1.6 and 4.5.2 have no such native */
        rt_::run_at_offset(img, rt, n.name, n.offset, {0 /* jclass */, 1 /* JNI_TRUE */});
    }
}

void run_surface_lifecycle(pvz2_elf_image_t *img, GuestRuntime *rt) {
    rt_::run_at_offset(img, rt, "Native_onSurfaceCreated", sym().native.on_surface_created, {});
    diagnostics::dump_frame_gate(img, "after SurfaceCreated");
    dump_file_driver_heap_state(img, rt, "after SurfaceCreated");
    run_surface_changed(img, rt, pvz2_surface_width(), pvz2_surface_height());
    /* Surface is live, the app is running and the window has focus -- assert all
     * three BEFORE the message that consults them is enqueued. */
    diagnostics::dump_frame_gate(img, "before Notify*");
    dump_file_driver_heap_state(img, rt, "before Notify*");
    notify_app_state(img, rt);
    diagnostics::dump_frame_gate(img, "after Notify*");
    dump_file_driver_heap_state(img, rt, "after Notify*");

    rt_::run_at_offset(img, rt, "Native_applicationDidBecomeActive",
                       sym().native.application_did_become_active, {0});
    diagnostics::dump_frame_gate(img, "after DidBecomeActive");
    dump_file_driver_heap_state(img, rt, "after DidBecomeActive");
}

}  // namespace engine
}  // namespace pvz2native
