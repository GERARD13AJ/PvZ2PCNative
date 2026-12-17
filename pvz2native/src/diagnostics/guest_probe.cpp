// SPDX-License-Identifier: MIT
/* Reading a guest global, and handing the guest a std::string -- see
 * diagnostics.h. */

#include <pvz2native/diagnostics/diagnostics.h>

#include <cstdio>
#include <cstring>

#include <pvz2native/game/symbols.h>
#include <pvz2native/runtime/dynarmic_config.h>

namespace pvz2native {
namespace diagnostics {

void dump_dword(pvz2_elf_image_t *img, const char *label, std::uint32_t offset) {
    std::uint32_t value = 0;
    std::memcpy(&value, &img->mem[img->so_base + offset], 4);
    std::printf("pvz2: [dbg] %s (offset 0x%x) = 0x%08x\n", label, offset, value);
}

namespace {

std::uint32_t rd32(pvz2_elf_image_t *img, std::uint32_t addr) {
    std::uint32_t v = 0;
    if (addr != 0 && (std::uint64_t)addr + 4 <= img->mem_size) std::memcpy(&v, &img->mem[addr], 4);
    return v;
}

std::uint8_t rd8(pvz2_elf_image_t *img, std::uint32_t addr) {
    return (addr != 0 && addr < img->mem_size) ? img->mem[addr] : 0;
}

/* Everything this probe needs to know about the loaded build comes from
 * sym().probe -- see GameSymbols. It used to be a block of 9.6.1 literals right
 * here, which was both a .so address outside game/ and an active misreport: 4.5.2
 * has a non-zero app_driver global, so the probe ran on it and printed 9.6.1's
 * field offsets against a 4.5.2 object. Plausible numbers, all meaningless. */

}  // namespace

void dump_frame_gate(pvz2_elf_image_t *img, const char *when) {
    if (img == nullptr) return;

    /* ROW 13.5.2 candidate: the first-frame NULL call at ELF VA 0x0233426e
     * loads this object from [r10 + 0x1c]. At the call, r10=0x02b9a778 and
     * so_base=0x00100000, so the guest-relative pointer slot is 0x2a9a794.
     * Print only; do not alter guest state. Kept diagnostic-only until its
     * identity/lifecycle is confirmed against the 13.5.2 constructor. */
    if (sym().version == "13.5.2-row-arm32") {
        constexpr std::uint32_t kFirstFrameObjectCandidate = 0x2a9a794;
        const auto slot_address =
            static_cast<std::uint32_t>(img->so_base + kFirstFrameObjectCandidate);
        const std::uint32_t candidate = rd32(img, slot_address);
        std::printf("pvz2: [gate-candidate] %-22s slot=[0x%08x]=0x%08x\n",
                    when, slot_address, candidate);

        /* Did the initializer at ELF VA 0x023328bc ever RUN? The +0x1c slot above
         * cannot answer that: that function is the only writer of the field, and
         * one of its two paths stores 0 there (0x02332cb2), so 0 means either
         * "never ran" or "took the zero path".
         *
         * +0x20 is written 0x10 exactly once, at 0x023329fc, and no store in the
         * function -- on either path -- writes 0 to it. So +0x20==0 means the
         * function never reached 0x023329fc, and +0x10 proves it ran. +0x44 is
         * the same kind of fingerprint with a code pointer (0x0233410b).
         * Read-only: printed, never written. */
        constexpr std::uint32_t kFirstFrameObject = 0x2a9a778;
        const std::uint32_t base = img->so_base + kFirstFrameObject;
        std::uint32_t obj[18];
        for (unsigned i = 0; i < 18; ++i) obj[i] = rd32(img, base + i * 4);
        for (unsigned i = 0; i < 18; i += 6) {
            std::printf("pvz2: [gate-candidate] %-22s 0x%08x +0x%02x:", when, base, i * 4);
            for (unsigned j = i; j < i + 6 && j < 18; ++j) std::printf(" %08x", obj[j]);
            std::printf("\n");
        }
        std::printf("pvz2: [gate-candidate] %-22s +0x20=%08x (%s)  +0x44=%08x (expect 0233410b)\n",
                    when, obj[8],
                    obj[8] == 0x10 ? "0x023328bc RAN: it reached 0x023329fc"
                     : obj[8] == 0 ? "0x023328bc NEVER reached 0x023329fc"
                                   : "unexpected value",
                    obj[17]);
    }

    const std::uint32_t driver_global = sym().global.app_driver;
    if (driver_global == 0) return; /* AndroidAppDriver global not mapped for this build */

    const std::uint32_t driver = rd32(img, img->so_base + driver_global);

    /* Said loudly, because a NULL driver makes the byte columns LIE in a way
     * that looks like success: `driver + 326` degenerates to absolute address
     * 326, so a write and a read both land in guest low memory and agree with
     * each other. The engine does the same thing -- it dereferences NULL, walks
     * a vtable of zeros and BLXes to address 0, where zeroed memory decodes as
     * ANDEQ r0,r0,r0 (a NOP) until it reaches the trampoline table at 0x1000 and
     * halts. That is what a frame costing a fixed ~1052 ticks with zero imports
     * actually is: not a short-circuit branch, an executed void. */
    if (driver == 0) {
        std::printf("pvz2: [gate] %-22s driver=[0x%08x] is NULL -- nothing has published the "
                    "AndroidAppDriver; the byte columns below read absolute low memory, NOT the "
                    "object\n", when, img->so_base + driver_global);
    }
    /* The byte columns only when this build's offsets are actually known. An
     * unmapped build would read driver+0 and print four bytes of the vptr as if
     * they were the gate flags. */
    const auto &p = sym().probe;
    if (p.gate_skip_frame != 0) {
        std::printf("pvz2: [gate] %-22s driver=[0x%08x]=0x%08x  skip_frame(+%u)=%u  "
                    "surface(+%u)=%u running(+%u)=%u focus(+%u)=%u\n",
                    when, img->so_base + driver_global, driver,
                    p.gate_skip_frame, rd8(img, driver + p.gate_skip_frame),
                    p.gate_surface, rd8(img, driver + p.gate_surface),
                    p.gate_running, rd8(img, driver + p.gate_running),
                    p.gate_focus, rd8(img, driver + p.gate_focus));
    } else {
        std::printf("pvz2: [gate] %-22s driver=[0x%08x]=0x%08x  (gate offsets not mapped for %s)\n",
                    when, img->so_base + driver_global, driver, sym().version);
    }

    /* The app, and the driver hanging off it. These two split the failure in
     * half at a glance:
     *   app == 0        -- the framework constructor never finished, so nothing
     *                      downstream of it ran either;
     *   app != 0, drv 0 -- SexyAppBase's constructor died before building the
     *                      driver;
     *   both != 0, but the driver GLOBAL above still 0 -- the object exists and
     *                      simply was never published, i.e. AndroidAppDriver::
     *                      SexyAppRun (which ends in that store) was not reached. */
    /* How far SexyAppBase's constructor got, which is the question a NULL driver
     * global cannot answer on its own -- see GameSymbols::probe::file_driver for
     * how to read the pair. Printed before the app line because when the answer
     * is "it died in the base chain" the app object does not exist yet either. */
    if (p.file_driver != 0) {
        const std::uint32_t fdrv = rd32(img, img->so_base + p.file_driver);
        std::printf("pvz2: [gate] %-22s file_driver=[0x%08x]=0x%08x  (%s)\n", when,
                    img->so_base + p.file_driver, fdrv,
                    fdrv != 0 ? "non-NULL (may be HOST-INJECTED, see [lifecycle]; not proof the ctor reached it)"
                              : "NOT created -- the ctor died at or above it, and the "
                                "resources.xml probe that runs next will deref this NULL");
        if (fdrv != 0 && static_cast<std::uint64_t>(fdrv) + 32u <= img->mem_size) {
            std::uint32_t words[8]{};
            std::memcpy(words, &img->mem[fdrv], sizeof(words));
            std::printf("pvz2: [file-driver] %-22s object=0x%08x words:", when, fdrv);
            for (unsigned i = 0; i < 8; ++i) std::printf(" %08x", words[i]);
            std::printf("\n");
            const std::uint32_t vptr = words[0];
            const std::uint32_t slot5 = vptr != 0 ? rd32(img, vptr + 0x14u) : 0;
            std::printf("pvz2: [file-driver] %-22s vptr=0x%08x vtable[+0x14]=0x%08x\n",
                        when, vptr, slot5);
        }
    }

    const std::uint32_t app_global = sym().global.app;
    if (app_global == 0 || p.app_driver_field == 0) return;
    const std::uint32_t app = rd32(img, img->so_base + app_global);
    const std::uint32_t dispatch_obj = rd32(img, app + p.app_driver_field);
    std::printf("pvz2: [gate] %-22s app=[0x%08x]=0x%08x  *(app+%u)=0x%08x  (%s the driver global)\n",
                when, img->so_base + app_global, app, p.app_driver_field, dispatch_obj,
                dispatch_obj == driver ? "SAME as" : "DIFFERENT from");

    if (dispatch_obj == 0 || p.driver_vtable == 0) return;

    /* Is that object really an AndroidAppDriver, and is the vtable base right?
     * Checked against the live vptr, because the base was derived by reading
     * .data.rel.ro by hand and a plausible-but-wrong base would silently
     * misidentify every slot. */
    const std::uint32_t vptr = rd32(img, dispatch_obj);
    const std::uint32_t expected_vtable = img->so_base + p.driver_vtable;
    const std::uint32_t slot_off = p.publish_slot - p.driver_vtable;
    const std::uint32_t slot_value = rd32(img, vptr + slot_off);
    const std::uint32_t expected_thunk = img->so_base + p.publish_thunk;
    std::printf("pvz2: [gate] %-22s vptr=0x%08x (expected AndroidAppDriver vtable 0x%08x, %s); "
                "slot +%u = 0x%08x (publish thunk 0x%08x, %s)\n",
                when, vptr, expected_vtable, vptr == expected_vtable ? "MATCH" : "mismatch",
                slot_off, slot_value, expected_thunk,
                slot_value == expected_thunk ? "MATCH" : "mismatch");
}

std::uint32_t make_guest_string(pvz2_elf_image_t *img, GuestRuntime *rt, const char *text) {
    const std::uint32_t ctor = sym().fn.string_ctor;
    if (ctor == 0) return 0;

    const std::uint32_t len = (std::uint32_t)std::strlen(text) + 1;
    const std::uint32_t cstr = rt->heap.alloc(len);
    const std::uint32_t dest = rt->heap.alloc(8);  /* the string object itself */
    const std::uint32_t alloc = rt->heap.alloc(8); /* dummy allocator argument */
    if (cstr == 0 || dest == 0 || alloc == 0) return 0;
    std::memcpy(&img->mem[cstr], text, len);
    runtime::call_guest_quiet(img, rt, ctor, dest, cstr, alloc);
    return dest;
}

}  // namespace diagnostics
}  // namespace pvz2native
