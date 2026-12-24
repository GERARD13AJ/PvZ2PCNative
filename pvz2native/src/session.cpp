// SPDX-License-Identifier: MIT
/* The session: everything the guest needs to stay alive between frames, and
 * nothing else.
 *
 * It exists because the HOST drives the frame loop. SDL has to pump its message
 * queue and swap buffers around every Native_onDrawFrame, which is impossible
 * while one call runs the entire boot and hundreds of frames to completion --
 * the window would never pump, Windows would mark it "Not responding", and
 * nothing would ever be presented.
 *
 * This file orchestrates and delegates. The four layers below it each answer a
 * different question, and keeping them apart is what makes supporting another
 * release of the game an additive change:
 *
 *   runtime/     how to run ARM code            (no game addresses at all)
 *   game/        where things are in this build (the per-version table)
 *   engine/      what to call, and in what order
 *   diagnostics/ how to ask the running guest a question
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include <pvz2native/audio/audio_output.h>
#include <pvz2native/config.h>
#include <pvz2native/dependencies/dependency.h>
#include <pvz2native/dex/dex.h>
#include <pvz2native/diagnostics/diagnostics.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/diagnostics/pc_stats.h>
#include <pvz2native/engine/engine.h>
#include <pvz2native/game/patches.h>
#include <pvz2native/game/symbols.h>
#include <pvz2native/pvz2_session.h>
#include <pvz2native/runtime/dynarmic_config.h>
#include <pvz2native/runtime/guest_runtime.h>
#include <pvz2native/runtime/guest_trace.h>
#include <pvz2native/runtime/worldkeys.h>
#include <pvz2native/diagnostics/screen_watch.h>
#include <pvz2native/mods/extra_world.h>
#include <pvz2native/mods/first_boss.h>
#include <pvz2native/mods/first_music.h>
#include <pvz2native/mods/first_food.h>
#include <pvz2native/mods/infinite_world.h>
#include <pvz2native/mods/first_rules.h>
#include <pvz2native/mods/level_tools.h>
#include <pvz2native/mods/minigames.h>
#include <pvz2native/mods/player_tools.h>
#include <pvz2native/surface.h>

extern "C" {
#include <pvz2native/elf/elf_loader.h>
}

namespace {

namespace rt_ = pvz2native::runtime;
namespace engine = pvz2native::engine;
namespace diag = pvz2native::diagnostics;
namespace dex = pvz2native::dex;

/* Which frame to sample once the app has settled. The frames right after boot
 * are not representative -- the engine is still in its first-render setup -- so
 * a useful trace has to be taken well into steady state. */
constexpr int kSteadyStateSampleFrame = 300;

/* How many frames to trace instruction-by-instruction under [log] pc_sample,
 * and how few ticks to allow per JIT slice while doing it.
 *
 * This is the tool for one specific and otherwise opaque situation: a frame
 * that costs a fixed number of ticks and makes NO imports and NO JNI calls. It
 * is running real guest code and touching nothing we can see, so no shim log
 * can say where it goes -- but a small slice makes run_jit_sliced() print the
 * PC every few instructions, and the addresses can be read straight off in a
 * disassembler. Without it the only alternative is guessing at branches from
 * static disassembly, which is exactly how this kind of hunt goes wrong. */
constexpr int kPcSampleFrames = 2;
constexpr std::uint32_t kPcSampleSliceTicks = 24;

/* M0.8.33 diagnostic: watch the first word of the fake JNIEnv. A valid
 * ARM32 JNIEnv at kJniEnvPtrAddr must contain kJniTableAddr there. If guest
 * code overwrites it, note_watch() records the exact PC/LR/registers. This is
 * opt-in and does not alter guest memory. */
void maybe_watch_jni_env(pvz2_elf_image_t *img) {
    const char *enabled = std::getenv("PVZ2_WATCH_JNI_ENV");
    if (enabled == nullptr || std::strcmp(enabled, "1") != 0) return;
    if (img == nullptr || img->mem == nullptr ||
        static_cast<std::uint64_t>(dex::kJniTableAddr) + 25u * 4u > img->mem_size ||
        static_cast<std::uint64_t>(dex::kJniEnvPtrAddr) + 4u > img->mem_size) {
        std::printf("pvz2: [jni-env-watch] cannot inspect fake JNIEnv: guest memory unavailable\n");
        return;
    }
    std::uint32_t env_table = 0;
    std::uint32_t same_object_stub = 0;
    std::memcpy(&env_table, &img->mem[dex::kJniEnvPtrAddr], sizeof(env_table));
    std::memcpy(&same_object_stub, &img->mem[dex::kJniTableAddr + 24u * 4u],
                sizeof(same_object_stub));
    std::printf("pvz2: [jni-env-watch] initial env[0x%08x]=0x%08x (expected table 0x%08x); "
                "table[24 IsSameObject]=0x%08x\n",
                dex::kJniEnvPtrAddr, env_table, dex::kJniTableAddr, same_object_stub);
    rt_::watch_arm(dex::kJniEnvPtrAddr, dex::kJniEnvPtrAddr + 4u, 128u);
    std::printf("pvz2: [jni-env-watch] write watch armed for [0x%08x,0x%08x)\n",
                dex::kJniEnvPtrAddr, dex::kJniEnvPtrAddr + 4u);
    std::fflush(stdout);
}

/* M0.8.34 diagnostic: watch the file-driver object after its constructor and
 * before application lifecycle calls. This replaces the one-range watch only
 * when explicitly requested; normal launches are unchanged. */
void maybe_watch_file_driver(pvz2_elf_image_t *img) {
    const char *enabled = std::getenv("PVZ2_WATCH_FILE_DRIVER");
    if (enabled == nullptr || std::strcmp(enabled, "1") != 0) return;
    if (img == nullptr || img->mem == nullptr) return;
    const auto &probe = pvz2native::sym().probe;
    if (probe.file_driver == 0) {
        std::printf("pvz2: [file-driver-watch] no file_driver offset for %s\n",
                    pvz2native::sym().version);
        return;
    }
    const std::uint32_t slot = img->so_base + probe.file_driver;
    if (static_cast<std::uint64_t>(slot) + 4u > img->mem_size) return;
    std::uint32_t object = 0;
    std::memcpy(&object, &img->mem[slot], sizeof(object));
    constexpr std::uint32_t kSearchMemberOffset = 0x84u;
    constexpr std::uint32_t kSearchMemberEndOffset = 0x88u;
    const std::uint64_t object_end =
        static_cast<std::uint64_t>(object) + kSearchMemberEndOffset;
    if (object == 0 || object_end > img->mem_size ||
        object_end > 0xffffffffull) {
        std::printf("pvz2: [file-driver-watch] global[0x%08x]=0x%08x; "
                    "object does not contain member +0x84\n", slot, object);
        return;
    }
    std::uint32_t vptr = 0;
    std::memcpy(&vptr, &img->mem[object], sizeof(vptr));
    std::uint32_t slot5 = 0;
    if (vptr != 0 && static_cast<std::uint64_t>(vptr) + 0x18u <= img->mem_size)
        std::memcpy(&slot5, &img->mem[vptr + 0x14u], sizeof(slot5));
    const std::uint32_t member_addr = object + kSearchMemberOffset;
    std::uint32_t member_value = 0;
    std::memcpy(&member_value, &img->mem[member_addr], sizeof(member_value));
    std::printf("pvz2: [file-driver-watch] global[0x%08x]=0x%08x "
                "vptr=0x%08x vtable[+0x14]=0x%08x member[+0x84]=0x%08x\n",
                slot, object, vptr, slot5, member_value);
    rt_::watch_arm(member_addr, member_addr + 4u, 128u);
    std::printf("pvz2: [file-driver-watch] write watch armed for member "
                "[0x%08x,0x%08x)\n", member_addr, member_addr + 4u);
    std::fflush(stdout);
}

}  // namespace

struct pvz2_session {
    pvz2_elf_image_t img{};
    pvz2native::GuestRuntime rt;
    int frames_run = 0;
    int trace_frames_left = 0;  /* frames still to trace call-by-call */
    int sample_frames_left = 0; /* frames still to trace instruction-by-instruction */
};

extern "C" void pvz2_session_set_host_pump(pvz2_host_pump_fn fn) { rt_::set_host_pump(fn); }

/* "The surface changed size, tell the engine" -- a flag, not a size. It cannot be
 * acted on from the SDL event handler: re-running onSurfaceChanged is a guest
 * call and must happen on the thread that owns the JIT and GL context, between
 * frames. The new size needs no queue of its own because the host has already
 * published it through pvz2_surface_set; this only says "it moved". That also
 * coalesces for free -- a drag firing every frame costs one onSurfaceChanged per
 * frame at the latest size, never a backlog at stale ones. */
namespace {
std::atomic<bool> g_resize_pending{false};
}  // namespace

extern "C" void pvz2_session_request_resize(void) {
    g_resize_pending.store(true, std::memory_order_release);
}

extern "C" void pvz2_session_status(char *out, size_t n) { rt_::copy_status(out, n); }

extern "C" pvz2_session_t *pvz2_session_start(const char *so_path) {
    auto *s = new pvz2_session();
    /* M0.8.45: lets the loader bind unresolved WEAK imports to 0 like bionic
     * (see pvz2_elf_set_host_import_query). */
    pvz2_elf_set_host_import_query([](const char *name) -> int {
        return pvz2native::import_table().find(name) != nullptr ? 1 : 0;
    });
    if (pvz2_elf_load_any(so_path, rt_::kAddressSpaceSize, &s->img) != 0) {
        std::printf("pvz2: failed to load '%s'\n", so_path);
        delete s;
        return nullptr;
    }

    /* Diagnostic-only preflight: execute the original modules' constructors
     * and JNI_OnLoad before version identification, then print the JNINativeMethod
     * registrations captured by our fake JNIEnv. This mode intentionally stops
     * before any version-specific lifecycle offset is called. It is enabled only
     * by PVZ2_JNI_PROBE=1 and does not change normal launch behaviour. */
    const char *jni_probe = std::getenv("PVZ2_JNI_PROBE");
    if (jni_probe != nullptr && std::strcmp(jni_probe, "1") == 0) {
        rt_::build_page_table(&s->img);
        rt_::build_import_handler_cache(&s->img);
        pvz2native::initialize_data_imports(&s->img, &s->rt);
        dex::install(&s->img);
        maybe_watch_jni_env(&s->img);

        s->rt.img = &s->img;
        const rt_::HeapLayout heap = rt_::heap_layout_for(&s->img);
        if (heap.size == 0) {
            pvz2_elf_free_any(&s->img);
            delete s;
            return nullptr;
        }
        s->rt.heap.init(heap.base, heap.size);
        s->rt.zlib.set_heap(&s->rt.heap);
        rt_::set_session_image(&s->img, &s->rt);

        std::printf("pvz2: [jni-probe] running constructors and JNI_OnLoad only; "
                    "game lifecycle will NOT be started\n");
        const bool boot_ok = engine::boot_native_library(&s->img, &s->rt);
        const bool version_ok = boot_ok && pvz2native::game_symbols_detect(&s->img);
        if (boot_ok) {
            dex::dump_registered_native_methods(s->img.so_base, s->img.so_span);
        } else {
            std::printf("pvz2: [jni-probe] stopped because constructors/JNI_OnLoad did not complete\n");
        }
        if (version_ok) {
            std::printf("pvz2: [jni-probe] exact version fingerprint verified as %s\n",
                        pvz2native::sym().version);
            std::printf("pvz2: [jni-probe] finished safely before GameAppInitialize/lifecycle\n");
        } else {
            std::printf("pvz2: [jni-probe] version fingerprint did NOT match a supported table\n");
        }
        /* Constructors may create process-lifetime pthreads with
         * PTHREAD_CREATE_DETACHED. The shim now honours that attribute, so
         * those workers are deliberately not joinable and can still reference
         * this GuestRuntime. A preflight probe has no game lifecycle with which
         * to ask their owners to stop; do not free guest memory underneath
         * them. Shut down the host audio device, flush diagnostics, and end the
         * isolated probe process. Normal sessions continue through the regular
         * lifecycle and pvz2_session_end() path below. */
        pvz2native::audio::shutdown();
        std::fflush(nullptr);
        std::_Exit(version_ok ? EXIT_SUCCESS : EXIT_FAILURE);
    }

    /* Before anything else runs: every offset the engine layer is about to use
     * belongs to a specific build, and calling another release's addresses
     * would land in the middle of an unrelated function with no diagnosable
     * symptom. Refusing to start is the only honest outcome. */
    if (!pvz2native::game_symbols_detect(&s->img)) {
        pvz2_elf_free_any(&s->img);
        delete s;
        return nullptr;
    }

    pvz2_event_log_printf("SESSION", "version", "version=%s so_base=0x%08x so_span=0x%x",
                          pvz2native::sym().version, s->img.so_base, s->img.so_span);
    /* M0.8.55: complete the identity comment now that the game version is known. */
    pvz2_event_log_identity(nullptr, nullptr, pvz2native::sym().version, nullptr);
    /* M0.8.56/60: World Keys entry hooks for 8.8.1 (all log modes, capped per hook). */
    const int trace_log_mode = pvz2_event_log_mode();
    /* M0.8.57: also GAME action hooks (any mode) and PVZ2_TRACE_PROBE probes. */
    pvz2_guest_trace_configure(pvz2native::sym().version, pvz2_event_log_enabled(),
                               trace_log_mode);

    /* Rewrites of the guest's own code, now that the build is known and while
     * nothing has executed yet -- dynarmic caches translated blocks, so a later
     * write would not be seen by anything already run. See game/patches.h. */
    pvz2native::game_apply_patches(&s->img);

    /* Must precede the first Jit: UserConfig captures the page table pointer at
     * construction, and the Jits are long-lived now. */
    rt_::build_page_table(&s->img);

    /* Imported STT_OBJECT symbols got real guest memory from the loader; fill
     * them in before any guest code runs (the ctype tables in particular). */
    rt_::build_import_handler_cache(&s->img);
    pvz2native::initialize_data_imports(&s->img, &s->rt);

    dex::install(&s->img);

    s->rt.img = &s->img;
    const rt_::HeapLayout heap = rt_::heap_layout_for(&s->img);
    if (heap.size == 0) {
        pvz2_elf_free_any(&s->img);
        delete s;
        return nullptr;
    }
    s->rt.heap.init(heap.base, heap.size);
    s->rt.zlib.set_heap(&s->rt.heap);
    /* Lets make_guest_callback() and call_guest_between_frames() reach this
     * session -- the OpenSL layer mints trampolines through both. */
    rt_::set_session_image(&s->img, &s->rt);

    /* M0.8.15: write-watch the ROW 13.5.2 global context consumed by the first
     * frame's virtual file/resource calls. ELF VA 0x02a9a778 is in the module's
     * BSS; the loaded guest address is img.so_base + 0x02a9a778 (0x02b9a778
     * for the current load). Watching the whole 0x60-byte context reveals
     * whether a constructor/lifecycle call creates it, leaves it zero, or
     * later overwrites it. Diagnostic-only; no guest bytes are changed. */
    /* M0.8.45: opt-in (PVZ2_WATCH_RESOURCE_CONTEXT=1). Armed by default it kept
     * a whole page of hot engine globals off the JIT's direct page table for
     * the entire session -- every access to them took the callback path. The
     * investigation it served (boot, M0.8.15-M0.8.42) is over. */
    if (pvz2native::sym().version == "13.5.2-row-arm32" &&
        std::getenv("PVZ2_WATCH_RESOURCE_CONTEXT") != nullptr) {
        constexpr std::uint32_t kResourceContextElfVa = 0x02a9a778;
        const std::uint32_t context = static_cast<std::uint32_t>(
            s->img.so_base + kResourceContextElfVa);
        rt_::watch_arm(context, context + 0x60, 128);
        std::printf("pvz2: [watch] armed ROW 13.5.2 resource context [0x%08x,0x%08x)\n",
                    context, context + 0x60);
    }
    /* watch_arm() tracks one range at a time. The resource-context watch is
     * the default; opt-in JNI/file-driver watches replace it for focused runs. */
    maybe_watch_jni_env(&s->img);

    /* Keysplosion 5.3.1 World Keys: off by default ([mods] keysplosion).
     * Runs before the guest reads its save: grants the 10 keys once Egypt
     * Day 8 is completed and writes the worlds opened with keys into pp.dat
     * (the game's own unlocked-features list). See runtime/worldkeys.cpp. */
    pvz2_worldkeys_session_begin(pvz2_config()->userdata_dir);

    /* Load-time bring-up, then the registered-native lifecycle, in the exact
     * order the real Android runtime uses -- see engine/. */
    if (!engine::boot_native_library(&s->img, &s->rt)) {
        rt_::release_main_ctx();
        rt_::set_session_image(nullptr, nullptr);
        pvz2_elf_free_any(&s->img);
        delete s;
        return nullptr;
    }
    engine::run_eaframework_startup(&s->img, &s->rt);
    engine::run_game_app_initialize(&s->img, &s->rt);
    engine::run_async_io_driver_init(&s->img, &s->rt);
    maybe_watch_file_driver(&s->img);
    engine::run_application_launch(&s->img, &s->rt);
    engine::run_surface_lifecycle(&s->img, &s->rt);

    return s;
}

extern "C" int pvz2_session_frame(pvz2_session_t *s) {
    if (s == nullptr) return 0;
    pvz2_event_log_set_frame(s->frames_run + 1);

    /* A pending window resize, applied here on the frame thread: re-run
     * onSurfaceChanged so the engine re-lays-out and renders AT that resolution
     * rather than upscaling a fixed one. Done before the frame so this frame
     * already draws at the new size.
     *
     * The size itself is already current -- the host set it through
     * pvz2_surface_set the moment the resize arrived, and every layer reads that
     * one store. Only telling the ENGINE has to wait for the frame thread. */
    if (g_resize_pending.exchange(false, std::memory_order_acquire)) {
        engine::run_surface_changed(&s->img, &s->rt, pvz2_surface_width(),
                                    pvz2_surface_height());
    }

    /* Instruction-level trace of a settled frame -- see kPcSampleFrames. The
     * slice override has to be armed BEFORE the call and cleared after, because
     * it is what makes jit.Run() return often enough to sample at all. */
    /* PVZ2_PC_SAMPLE_FRAME / PVZ2_PC_SAMPLE_COUNT move and widen the window. */
    static const int pc_sample_frame = std::getenv("PVZ2_PC_SAMPLE_FRAME")
                                           ? std::atoi(std::getenv("PVZ2_PC_SAMPLE_FRAME"))
                                           : kSteadyStateSampleFrame;
    static const int pc_sample_count = std::getenv("PVZ2_PC_SAMPLE_COUNT")
                                           ? std::atoi(std::getenv("PVZ2_PC_SAMPLE_COUNT"))
                                           : kPcSampleFrames;
    if (pvz2_config()->pc_sample && s->frames_run == pc_sample_frame) {
        s->sample_frames_left = pc_sample_count > 0 ? pc_sample_count : kPcSampleFrames;
        std::printf("pvz2: ==== tracing frames %d..%d instruction-by-instruction ====\n",
                    s->frames_run, s->frames_run + s->sample_frames_left - 1);
    }
    if (s->sample_frames_left > 0) {
        rt_::set_slice_override(kPcSampleSliceTicks);
    }

    /* M0.8.44: PVZ2_TRACE_FRAME / PVZ2_TRACE_COUNT move and widen the sample
     * (default: frame kSteadyStateSampleFrame, 2 frames). */
    static const int trace_frame = std::getenv("PVZ2_TRACE_FRAME")
                                       ? std::atoi(std::getenv("PVZ2_TRACE_FRAME"))
                                       : kSteadyStateSampleFrame;
    static const int trace_count = std::getenv("PVZ2_TRACE_COUNT")
                                       ? std::atoi(std::getenv("PVZ2_TRACE_COUNT"))
                                       : 2;
    if (pvz2_config()->trace && s->frames_run == trace_frame) {
        s->trace_frames_left = trace_count > 0 ? trace_count : 2;
        pvz2native::trace::set(true);
        std::printf("pvz2: ==== steady-state sample: tracing frames %d..%d ====\n", s->frames_run,
                    s->frames_run + s->trace_frames_left - 1);
    }
    if (s->trace_frames_left > 0 && --s->trace_frames_left == 0) {
        pvz2native::trace::set(false);
        std::printf("pvz2: ==== end steady-state sample ====\n");
        std::fflush(stdout);
    }

    pvz2_worldkeys_frame_tick(s->frames_run);
    pvz2_screen_watch_tick(s->frames_run);
    pvz2_level_tools_tick();
    pvz2_player_tools_tick();
    pvz2_minigames_tick();
    pvz2_extra_world_tick();
    pvz2_first_boss_tick();
    pvz2_first_rules_tick();
    pvz2_first_food_tick();
    pvz2_infinite_world_tick();
    pvz2_first_music_tick();
    engine::draw_frame(&s->img, &s->rt, s->frames_run);
    ++s->frames_run;

    /* The lifecycle only ENQUEUES applicationDidBecomeActive; the handler that
     * consults the gate bytes runs inside the first PumpMessageQueue. So the
     * state that matters is the one AFTER a frame, not after the lifecycle. */
    if (s->frames_run == 2) {
        diag::dump_frame_gate(&s->img, "after first frames");
    }

    if (s->sample_frames_left > 0 && --s->sample_frames_left == 0) {
        rt_::set_slice_override(0);
        std::printf("pvz2: ==== end instruction trace ====\n");
        std::fflush(stdout);
    }

    /* Fallback path only. Buffer-queue completions are normally delivered by a
     * guest thread of their own (see bq_pump_thread in libopensles.cpp), because
     * doing it here made the audio engine's progress depend on onDrawFrame
     * returning -- and onDrawFrame calls AK::SoundEngine::UnloadBank, which
     * blocks until the audio engine has finished the bank's last voice. This
     * call does nothing once that thread is running. */
    pvz2native::audio_pump_callbacks();

    /* M0.8.45: [perf] -- one line every 10 s of steady state. Splits a slow
     * game into "the guest frame itself is expensive" (onDrawFrame ms, and how
     * many ARM instructions it ran -> effective MIPS of the JIT) and "the frame
     * is cheap but the loop is not" (fps well below 1000/avg ms means the time
     * goes to presenting, the host pump or waiting). Always on: it is a handful
     * of additions per frame and a line every ten seconds. */
    {
        using clock = std::chrono::steady_clock;
        static clock::time_point window_start = clock::now();
        static clock::time_point previous_call{};
        static int frames = 0, over_16 = 0, over_33 = 0, pauses = 0;
        static double sum_ms = 0.0, max_ms = 0.0;
        static unsigned long long sum_ticks = 0, sum_imports = 0;
        static std::vector<double> frame_ms;
        frame_ms.reserve(2048);

        const clock::time_point call_time = clock::now();
        double interval_ms = 0.0;
        if (previous_call.time_since_epoch().count() != 0)
            interval_ms = std::chrono::duration<double, std::milli>(call_time - previous_call).count();
        previous_call = call_time;

        const rt_::CallStats &f = rt_::last_call_stats();
        ++frames;
        sum_ms += f.ms;
        if (f.ms > max_ms) max_ms = f.ms;
        sum_ticks += f.ticks;
        sum_imports += f.import_calls;
        if (interval_ms > 0.0 && interval_ms < 5000.0) {
            frame_ms.push_back(interval_ms);
            if (interval_ms > 1000.0 / 60.0) ++over_16;
            if (interval_ms > 33.3) ++over_33;
            if (interval_ms > 100.0) ++pauses;
        }
        const double secs = std::chrono::duration<double>(clock::now() - window_start).count();
        if (secs >= 10.0) {
            const double avg = sum_ms / frames;
            auto percentile = [](const std::vector<double> &values, double p) {
                if (values.empty()) return 0.0;
                std::vector<double> sorted = values;
                std::sort(sorted.begin(), sorted.end());
                const std::size_t index = static_cast<std::size_t>((p / 100.0) * (sorted.size() - 1));
                return sorted[index];
            };
            std::printf("pvz2: [perf] %.1fs: %d frames (%.1f fps) | onDrawFrame avg %.2f ms, max "
                        "%.1f ms | frame P50 %.2f / P95 %.2f / P99 %.2f ms | %d over 16.7, "
                        "%d over 33.3, %d over 100 ms | %.2f M ARM instr/frame (%.0f MIPS) | %llu "
                        "imports/frame\n",
                        secs, frames, frames / secs, avg, max_ms,
                        percentile(frame_ms, 50.0), percentile(frame_ms, 95.0), percentile(frame_ms, 99.0),
                        over_16, over_33, pauses,
                        (double)sum_ticks / frames / 1e6,
                        sum_ms > 0.0 ? (double)sum_ticks / sum_ms / 1e3 : 0.0,
                        sum_imports / (unsigned long long)frames);
            std::fflush(stdout);
            /* M0.8.58: the same numbers plus the state of the PC in log.log. */
            if (pvz2_event_log_enabled()) {
                char pc[640];
                pvz2_pc_stats_line(pc, sizeof(pc));
                pvz2_event_log_printf(
                    "PERF", "window",
                    "secs=%.1f fps=%.1f frame_p50=%.2fms frame_p95=%.2fms frame_p99=%.2fms "
                    "over16=%d over33=%d over100=%d guest_avg=%.2fms guest_max=%.1fms mips=%.0f %s",
                    secs, frames / secs, percentile(frame_ms, 50.0), percentile(frame_ms, 95.0),
                    percentile(frame_ms, 99.0), over_16, over_33, pauses, avg, max_ms,
                    sum_ms > 0.0 ? (double)sum_ticks / sum_ms / 1e3 : 0.0, pc);
            }
            window_start = clock::now();
            frames = over_16 = over_33 = pauses = 0;
            sum_ms = max_ms = 0.0;
            sum_ticks = sum_imports = 0;
            frame_ms.clear();
        }
    }

    /* [log] input=1 heartbeat, and the point of it: if this stops right after a
     * click, the engine hung INSIDE onDrawFrame handling that click, and the
     * button frozen mid-press is simply the last frame ever drawn. If it keeps
     * ticking, the engine is alive and the event reached it but did not act.
     * Those two have completely different fixes, and nothing else in the log
     * tells them apart. */
    if (pvz2_config()->input && s->frames_run % 600 == 0) {
        /* What that frame COST, not just that it happened. A heartbeat alone
         * cannot tell "the engine is running and drawing nothing" from "the
         * engine bails out at the top of onDrawFrame" -- both tick forever over
         * a black window, and they are unrelated bugs. A frame worth a handful
         * of imports and no ticks is the second. */
        const rt_::CallStats &f = rt_::last_call_stats();
        std::printf("pvz2: [input] heartbeat -- frame %d  (last frame: %u imports, %u jni, "
                    "%llu ticks, %.2f ms)\n",
                    s->frames_run, f.import_calls, f.jni_calls, (unsigned long long)f.ticks, f.ms);

        /* Heap use and audio health over time. The point is the TREND across
         * heartbeats: the "freezes after ~5 minutes, audio loops a noise" report
         * is either the guest heap climbing to exhaustion (in-use approaching
         * total, then the guest aborts and everything stops -- the audio loop is
         * just a dead process's last DMA buffer repeating), or the audio queue
         * genuinely starving (underruns climbing while the game keeps running).
         * If this line simply STOPS printing at the freeze, the whole guest hung;
         * if it keeps printing with underruns climbing, only the audio died. */
        std::uint64_t heap_in_use = 0, heap_peak = 0, heap_total = 0;
        s->rt.heap.usage(heap_in_use, heap_peak, heap_total);
        std::uint64_t underruns = 0, enqueue_fails = 0;
        pvz2native::audio::diag(underruns, enqueue_fails);
        std::printf("pvz2: [health] heap %llu/%llu MB (peak %llu) | audio queued %u underruns %llu "
                    "enqueue-fails %llu\n",
                    (unsigned long long)(heap_in_use >> 20), (unsigned long long)(heap_total >> 20),
                    (unsigned long long)(heap_peak >> 20), pvz2native::audio::queued_count(),
                    (unsigned long long)underruns, (unsigned long long)enqueue_fails);

        diag::dump_touch_scaler(&s->img);
        /* And WHICH Java calls those were. The heartbeat says the engine is
         * alive; this says what it is asking for, which is the only way to tell
         * "waiting on an answer we do not give" from "stuck in its own code".
         * Throttles itself to one report every few seconds. */
        dex::report_call_census();
    }
    return 1;
}

extern "C" void pvz2_session_suspend_for_exit(pvz2_session_t *s) {
    if (s == nullptr || s->img.is_64bit) return;
    pvz2_event_log_write("SESSION", "suspend_for_exit", "telling the game to save (background)");
    for (const char *name : {"Native_applicationWillResignActive",
                             "Native_applicationDidEnterBackground"}) {
        const std::uint64_t addr = dex::find_native_method_by_name(name);
        if (addr == 0 || addr < s->img.so_base) {
            std::printf("pvz2: [exit] %s not registered -- skipped\n", name);
            continue;
        }
        rt_::run_at_offset(&s->img, &s->rt, name, addr - s->img.so_base, {0});
    }
    /* Both only queue an AndroidAppEvent; onDrawFrame dispatches it. */
    for (int i = 0; i < 2; ++i) pvz2_session_frame(s);
    std::printf("pvz2: [exit] game told it is going to the background (saves) -- closing\n");
    std::fflush(stdout);
}

extern "C" void pvz2_session_end(pvz2_session_t *s) {
    if (s == nullptr) return;
    pvz2_worldkeys_session_end();
    /* Stop the audio device first: its callback reads host buffers owned by the
     * audio layer, and this is also what releases the guest thread parked in
     * wait_for_completion() so it can unwind before its Jit goes away. */
    pvz2native::audio::shutdown();
    /* Any guest thread that outlived the call that spawned it holds raw
     * pointers to both img and rt, so it must be joined before either dies. */
    rt_::join_leftover_guest_threads(&s->rt);
    /* The shared main-thread Jit points at rt->monitor and its Env points at
     * img, so it has to go before either -- see GuestThreadCtx. */
    rt_::release_main_ctx();
    pvz2_elf_free_any(&s->img);
    rt_::set_session_image(nullptr, nullptr);
    delete s;
}
