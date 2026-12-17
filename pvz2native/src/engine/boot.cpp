// SPDX-License-Identifier: MIT
/* Load-time bring-up: what Android's linker and runtime do before the app's
 * own Java code gets a turn, plus EA's framework startup. */

#include <pvz2native/engine/engine.h>

#include <cstdio>

#include <pvz2native/game/symbols.h>
#include <pvz2native/runtime/dynarmic_config.h>

namespace pvz2native {
namespace engine {

namespace rt_ = pvz2native::runtime;

bool boot_native_library(pvz2_elf_image_t *img, GuestRuntime *rt) {
    if (!rt_::run_native_load_sequence(img, rt)) {
        std::printf("pvz2: [engine] native module initialisation did not complete; aborting game startup\n");
        return false;
    }
    return true;
}

void run_eaframework_startup(pvz2_elf_image_t *img, GuestRuntime *rt) {
    /* EAIO's startup needs a live jstring for its documents path. It goes in the
     * scratch area, which runtime/guest_memmap.h keeps clear of the trampoline and
     * JNI-table regions. */
    const std::uint32_t documents_path =
        rt_::make_fake_jstring(img, rt_::memmap::kScratchAddr, "/pvz2native/documents");

    rt_::run_export(img, rt, "Java_com_ea_EAThread_EAThread_Init");
    rt_::run_export(img, rt, "Java_com_ea_EAIO_EAIO_StartupNativeImpl", documents_path);
    rt_::run_export(img, rt, "Java_com_ea_EAIO_EAIO_Shutdown");
}

}  // namespace engine
}  // namespace pvz2native
