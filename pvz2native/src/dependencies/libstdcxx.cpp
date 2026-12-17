// SPDX-License-Identifier: MIT
/* libstdc++.so / libgcc -- the ARM C++ runtime support the engine imports.
 *
 * Only the unwinder entry point needs real behaviour. libPVZ2.so is built with
 * exceptions, and when one is thrown the personality routine asks
 * __gnu_Unwind_Find_exidx for the ARM exception index table covering the
 * throwing PC. Returning 0 (the old silent stub) means "no unwind information
 * here", which turns every throw into an immediate terminate -- and since the
 * engine catches its own exceptions for things like missing resources, that
 * failure would look like an unexplained abort far from its cause.
 *
 * The table is a real segment of the loaded image: PT_ARM_EXIDX, which the ELF
 * loader now records (26962 entries in this build).
 */

#include <pvz2native/dependencies/dependency.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace pvz2native {
namespace {

/* const uint32_t *__gnu_Unwind_Find_exidx(uint32_t pc, int *pcount)
 *
 * Returns the base of the exidx table covering `pc` and writes its entry count.
 * Entries are 8 bytes.
 *
 * The pc argument is load-bearing as soon as more than one module is mapped:
 * with libc++_shared.so present, a throw in the engine unwinds through libc++
 * frames and back, and each frame's personality routine asks about its OWN pc.
 * Answering with the main image's table for a libc++ pc finds no entry for that
 * address, which the unwinder reports as a missing handler -- i.e. terminate,
 * far from the throw. Older builds map one module and every pc lands in it, so
 * this reduces to exactly the previous behaviour. */
void unwind_find_exidx(GuestCall &c) {
    const std::uint32_t pc = c.arg(0);
    const std::uint32_t pcount = c.arg(1);
    /* M0.8.44 diagnostic: PVZ2_TRACE_UNWIND=1 prints every pc the unwinder
     * asks about -- the throw site first, then each caller -- so an uncaught
     * exception can be traced to the code that threw it. */
    static const bool trace_unwind = std::getenv("PVZ2_TRACE_UNWIND") != nullptr;
    if (trace_unwind) {
        const pvz2_elf_module_t *tm = pvz2_elf_module_for_pc(c.img, pc);
        c.log("[unwind] pc=0x%08x %s+0x%x lr=0x%08x", pc, tm ? tm->name : "?",
              tm ? pc - tm->base : 0u, c.lr());
    }

    const pvz2_elf_module_t *m = pvz2_elf_module_for_pc(c.img, pc);
    if (m == nullptr || m->exidx_size == 0) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            std::printf("pvz2: [libstdc++] no PT_ARM_EXIDX covering pc=0x%08x (%s) -- "
                        "C++ throws from there cannot unwind\n",
                        pc, m ? m->name : "outside every module");
        }
        if (pcount != 0) c.write32(pcount, 0);
        c.set_result(0);
        return;
    }
    if (pcount != 0) c.write32(pcount, m->exidx_size / 8);
    c.set_result(m->base + m->exidx_vaddr);
}

/* int __cxa_thread_atexit_impl(void (*dtor)(void*), void *obj, void *dso_handle)
 *
 * Registers a destructor for a `thread_local` object with a non-trivial one --
 * libc++_shared.so emits a call to this for every such variable it defines, so
 * 9.6.1 reaches it where 1.6 and 4.5.2 never did.
 *
 * Accepted and dropped, matching what __cxa_atexit already does for static
 * destructors (libc_stdlib.cpp). Running them would mean re-entering guest code
 * from thread teardown, after that thread's Jit is gone -- and the process is
 * ending anyway. Returning non-zero would make libc++'s wrapper call
 * std::terminate on a perfectly healthy thread. */
void cxa_thread_atexit(GuestCall &c) { c.set_result(0); }

/* M0.8.48: ARM32 operator new(unsigned int), imported as _Znwj.
 * Uses the same guest allocator and allocation observer as libc malloc.
 * The runtime does not yet implement guest std::bad_alloc propagation, so an
 * out-of-memory condition halts explicitly instead of returning an invalid
 * null result from the throwing form of operator new.
 */
void cxx_operator_new(GuestCall &c) {
    const std::uint32_t size = c.arg(0);
    const std::uint32_t addr = c.rt->heap.alloc(size, c.lr());
    if (addr == 0) {
        c.log("[libstdc++] operator new(%u) failed; std::bad_alloc propagation is not implemented", size);
        c.set_result(0);
        c.halt("C++ operator new allocation failed");
        return;
    }
    c.on_alloc(addr, size);
    c.set_result(addr);
}

/* M0.8.54: ARM32 sized deallocation, operator delete(void*, unsigned int).
 * The size argument is part of the ABI entry point, but GuestHeap keeps the
 * authoritative rounded allocation size in its host-side bookkeeping. As with
 * unsized free, null and unknown pointers are safely ignored by free_ptr(). */
void cxx_operator_delete_sized(GuestCall &c) {
    const std::uint32_t address = c.arg(0);
    c.rt->heap.free_ptr(address, c.lr(), "libstdc++.operator delete sized");
}
/* M0.8.49 diagnostic only: inspect libc++ basic_string<wchar_t> arguments.
 * This deliberately does not mutate the guest object. It logs both common
 * libc++ string-layout interpretations, then stops the guest at this call.
 */
/* M0.8.50: std::__ndk1::basic_string<wchar_t>::assign(const wchar_t*)
 *
 * The target is little-endian ARM32. The observed empty object is 12 bytes,
 * and the symbol namespace is __ndk1. This implements the standard libc++
 * ABI-v1 layout: short { size<<1, padding, wchar_t data[2] } and long
 * { capacity|1, size, data pointer }. Long capacity includes the NUL slot.
 * NDK libc++ rounds allocations to its 16-byte string alignment.
 *
 * Host wchar_t must NOT be used here (Windows uses 16-bit wchar_t); the guest
 * representation is copied as 32-bit code units.
 */
void cxx_wstring_assign(GuestCall &c) {
    const std::uint32_t self = c.arg(0);
    const std::uint32_t source = c.arg(1);
    constexpr std::uint32_t kMaxWideChars = 1024u * 1024u;

    if (self == 0 || (self & 3u) != 0 || !c.in_bounds(self, 12)) {
        c.log("[libc++] [wstring] invalid basic_string<wchar_t> object 0x%08x", self);
        c.halt("libc++ wstring assign: invalid destination object");
        return;
    }
    if (source == 0 || (source & 3u) != 0) {
        c.log("[libc++] [wstring] invalid wchar_t source pointer 0x%08x", source);
        c.halt("libc++ wstring assign: invalid source pointer");
        return;
    }

    /* traits_type::length(source), with an explicit guest-memory boundary. */
    std::uint32_t length = 0;
    bool terminated = false;
    for (; length < kMaxWideChars; ++length) {
        const std::uint64_t at = (std::uint64_t)source + (std::uint64_t)length * 4u;
        if (!c.in_bounds(at, 4)) break;
        if (c.read32(at) == 0) {
            terminated = true;
            break;
        }
    }
    if (!terminated) {
        c.log("[libc++] [wstring] source 0x%08x has no NUL within the readable limit (scanned %u wchar32 units)",
              source, length);
        c.halt("libc++ wstring assign: unterminated or out-of-bounds source");
        return;
    }

    /* Decode the current object using libc++'s standard ABI-v1 discriminator. */
    const std::uint32_t word0 = c.read32(self);
    const bool wasLong = (word0 & 1u) != 0;
    std::uint32_t oldPointer = 0;
    std::uint32_t oldSize = 0;
    std::uint32_t oldCapacity = 0;

    if (wasLong) {
        oldCapacity = word0 & ~1u;
        oldSize = c.read32((std::uint64_t)self + 4u);
        oldPointer = c.read32((std::uint64_t)self + 8u);
        if (oldPointer == 0 || (oldPointer & 3u) != 0 || oldCapacity == 0 ||
            oldSize >= oldCapacity || !c.in_bounds(oldPointer, 4)) {
            c.log("[libc++] [wstring] invalid existing long representation: cap=%u size=%u data=0x%08x",
                  oldCapacity, oldSize, oldPointer);
            c.halt("libc++ wstring assign: invalid existing long representation");
            return;
        }
    } else {
        oldSize = (word0 & 0xFFu) >> 1;
        if (oldSize > 1u) {
            c.log("[libc++] [wstring] short representation size %u exceeds wchar32 SSO capacity 1", oldSize);
            c.halt("libc++ wstring assign: unexpected short representation");
            return;
        }
    }

    c.log("[libc++] [wstring] assign: source length=%u wchar32, destination=%s (old size=%u)",
          length, wasLong ? "LONG" : "SHORT", oldSize);

    /* wchar32 SSO has two code units including the terminator: max size 1. */
    if (length < 2u) {
        const std::uint32_t firstChar = length == 1u ? c.read32(source) : 0u;
        if (wasLong) {
            c.rt->heap.free_ptr(oldPointer, c.lr(), "libstdc++.wstring.assign");
        }
        c.write32(self, length << 1);  /* ABI-v1 short size; low bit remains clear. */
        c.write32((std::uint64_t)self + 4u, firstChar);
        c.write32((std::uint64_t)self + 8u, 0u);
        c.set_result(self);            /* basic_string& */
        return;
    }

    /* libc++ __recommend(length): align (length + 1) code units to 16 bytes. */
    const std::uint64_t capacityElements64 =
        ((std::uint64_t)length + 1u + 3u) & ~std::uint64_t(3u);
    const std::uint64_t allocationBytes64 = capacityElements64 * 4u;
    if (capacityElements64 > 0x7FFFFFFEu || allocationBytes64 > 0xFFFFFFFFu) {
        c.log("[libc++] [wstring] requested string is too large: length=%u", length);
        c.halt("libc++ wstring assign: requested string exceeds ARM32 limits");
        return;
    }

    const std::uint32_t allocationBytes = (std::uint32_t)allocationBytes64;
    const std::uint32_t newPointer = c.rt->heap.alloc(allocationBytes, c.lr());
    if (newPointer == 0 || !c.in_bounds(newPointer, allocationBytes)) {
        c.log("[libc++] [wstring] guest heap allocation failed: %u bytes for %u wchar32 units",
              allocationBytes, length + 1u);
        c.halt("libc++ wstring assign: guest heap exhausted");
        return;
    }

    c.on_alloc(newPointer, allocationBytes);
    for (std::uint32_t i = 0; i < length; ++i) {
        c.write32((std::uint64_t)newPointer + (std::uint64_t)i * 4u,
                  c.read32((std::uint64_t)source + (std::uint64_t)i * 4u));
    }
    c.write32((std::uint64_t)newPointer + (std::uint64_t)length * 4u, 0u);

    /* Copy first, then release the old allocation (source may alias old data). */
    if (wasLong) {
        c.rt->heap.free_ptr(oldPointer, c.lr(), "libstdc++.wstring.assign");
    }

    const std::uint32_t capacityElements = (std::uint32_t)capacityElements64;
    c.write32(self, capacityElements | 1u);  /* long flag + capacity including NUL */
    c.write32((std::uint64_t)self + 4u, length);
    c.write32((std::uint64_t)self + 8u, newPointer);
    c.log("[libc++] [wstring] assigned LONG string: size=%u capacity=%u data=0x%08x",
          length, capacityElements - 1u, newPointer);
    c.set_result(self);                    /* basic_string& */
}

/* M0.8.51: std::__ndk1::basic_string<char>::assign(const char*)
 * Android NDK libc++ ABI-v1, little-endian ARM32.
 * For char, the short representation is { size<<1, data[11] } (data at +1,
 * maximum short size 10). The long representation is { capacity|1, size, ptr };
 * capacity includes the trailing NUL allocation slot. __recommend() aligns
 * allocations to 16 bytes, as in the Android NDK libc++ implementation.
 */
void cxx_string_assign(GuestCall &c) {
    const std::uint32_t self = c.arg(0);
    const std::uint32_t source = c.arg(1);
    constexpr std::uint32_t kShortMinCapacity = 11u;
    constexpr std::uint32_t kMaxStringBytes = 64u * 1024u * 1024u;

    if (self == 0 || (self & 3u) != 0 || !c.in_bounds(self, 12)) {
        c.log("[libc++] [string] invalid basic_string<char> object 0x%08x", self);
        c.halt("libc++ string assign: invalid destination object");
        return;
    }
    if (source == 0 || !c.in_bounds(source, 1)) {
        c.log("[libc++] [string] invalid char source pointer 0x%08x", source);
        c.halt("libc++ string assign: invalid source pointer");
        return;
    }

    /* traits_type::length(source), bounded to guest memory and a conservative cap. */
    std::uint32_t length = 0;
    bool terminated = false;
    for (; length < kMaxStringBytes; ++length) {
        const std::uint64_t at = static_cast<std::uint64_t>(source) + length;
        if (!c.in_bounds(at, 1)) break;
        if (c.read8(at) == 0) {
            terminated = true;
            break;
        }
    }
    if (!terminated) {
        c.log("[libc++] [string] source 0x%08x has no NUL within the readable limit (scanned %u bytes)",
              source, length);
        c.halt("libc++ string assign: unterminated or out-of-bounds source");
        return;
    }

    const std::uint32_t word0 = c.read32(self);
    const bool wasLong = (word0 & 1u) != 0;
    std::uint32_t oldPointer = 0;
    std::uint32_t oldSize = 0;
    std::uint32_t oldCapacity = 0;

    if (wasLong) {
        oldCapacity = word0 & ~1u;
        oldSize = c.read32(static_cast<std::uint64_t>(self) + 4u);
        oldPointer = c.read32(static_cast<std::uint64_t>(self) + 8u);
        if (oldPointer == 0 || oldCapacity == 0 || oldSize >= oldCapacity ||
            !c.in_bounds(oldPointer, oldCapacity)) {
            c.log("[libc++] [string] invalid existing long representation: cap=%u size=%u data=0x%08x",
                  oldCapacity, oldSize, oldPointer);
            c.halt("libc++ string assign: invalid existing long representation");
            return;
        }
    } else {
        oldSize = (word0 & 0xFFu) >> 1;
        if (oldSize >= kShortMinCapacity) {
            c.log("[libc++] [string] short representation size %u exceeds SSO capacity 10", oldSize);
            c.halt("libc++ string assign: unexpected short representation");
            return;
        }
    }

    const void *src = c.ptr(source, length + 1u);
    if (src == nullptr) {
        c.log("[libc++] [string] source range is outside guest memory: ptr=0x%08x size=%u",
              source, length + 1u);
        c.halt("libc++ string assign: invalid source range");
        return;
    }

    c.log("[libc++] [string] assign: source length=%u bytes, destination=%s (old size=%u)",
          length, wasLong ? "LONG" : "SHORT", oldSize);

    /* NDK libc++ uses SSO when size < __min_cap (11 for 32-bit char strings). */
    if (length < kShortMinCapacity) {
        void *dst = c.ptr(static_cast<std::uint64_t>(self) + 1u, length + 1u);
        if (dst == nullptr) {
            c.log("[libc++] [string] short destination range is outside guest memory");
            c.halt("libc++ string assign: invalid short destination");
            return;
        }
        /* Move before changing the tag or freeing old storage; source may alias it. */
        std::memmove(dst, src, length + 1u);
        c.write8(self, static_cast<std::uint8_t>(length << 1));
        if (wasLong) {
            c.rt->heap.free_ptr(oldPointer, c.lr(), "libstdc++.string.assign");
        }
        c.log("[libc++] [string] assigned SHORT string: size=%u capacity=%u data=0x%08x",
              length, kShortMinCapacity - 1u, self + 1u);
        c.set_result(self); /* basic_string& */
        return;
    }

    /* NDK r16 libc++ __recommend(): round (length+1) to a 16-byte boundary. */
    const std::uint64_t allocationBytes64 =
        (static_cast<std::uint64_t>(length) + 1u + 15u) & ~std::uint64_t(15u);
    if (allocationBytes64 > 0x7FFFFFFEu || allocationBytes64 > 0xFFFFFFFFu) {
        c.log("[libc++] [string] requested string is too large: length=%u", length);
        c.halt("libc++ string assign: requested string exceeds ARM32 limits");
        return;
    }

    const std::uint32_t allocationBytes = static_cast<std::uint32_t>(allocationBytes64);
    const std::uint32_t newPointer = c.rt->heap.alloc(allocationBytes, c.lr());
    if (newPointer == 0 || !c.in_bounds(newPointer, allocationBytes)) {
        c.log("[libc++] [string] guest heap allocation failed: %u bytes for %u chars",
              allocationBytes, length + 1u);
        c.halt("libc++ string assign: guest heap exhausted");
        return;
    }

    c.on_alloc(newPointer, allocationBytes);
    void *dst = c.ptr(newPointer, length + 1u);
    if (dst == nullptr) {
        c.rt->heap.free_ptr(newPointer, c.lr(), "libstdc++.string.assign.failed-copy");
        c.log("[libc++] [string] new allocation is outside guest memory");
        c.halt("libc++ string assign: invalid new allocation");
        return;
    }
    std::memmove(dst, src, length + 1u);

    /* Copy first, then release the old allocation (source may alias old data). */
    c.write32(self, allocationBytes | 1u);
    c.write32(static_cast<std::uint64_t>(self) + 4u, length);
    c.write32(static_cast<std::uint64_t>(self) + 8u, newPointer);
    if (wasLong) {
        c.rt->heap.free_ptr(oldPointer, c.lr(), "libstdc++.string.assign");
    }

    c.log("[libc++] [string] assigned LONG string: size=%u capacity=%u data=0x%08x",
          length, allocationBytes - 1u, newPointer);
    c.set_result(self); /* basic_string& */
}

/* M0.8.52: std::__ndk1::basic_string<char>::operator=(const basic_string&).
 * ABI-v1, little-endian ARM32, matching the layout used by cxx_string_assign.
 * Handles self-assignment, short/long source and destination, embedded NULs,
 * capacity reuse, and source data that aliases the destination allocation.
 */
void cxx_string_copy_assign(GuestCall &c) {
    const std::uint32_t self = c.arg(0);
    const std::uint32_t sourceObject = c.arg(1);
    constexpr std::uint32_t kShortCapacity = 11u; /* 10 chars + NUL */
    constexpr std::uint32_t kMaxStringBytes = 64u * 1024u * 1024u;

    if (self == 0 || sourceObject == 0 || (self & 3u) != 0 ||
        (sourceObject & 3u) != 0 || !c.in_bounds(self, 12) ||
        !c.in_bounds(sourceObject, 12)) {
        c.log("[libc++] [string] copy-assign received an invalid object: dst=0x%08x src=0x%08x",
              self, sourceObject);
        c.halt("libc++ string copy-assign: invalid object");
        return;
    }

    if (self == sourceObject) {
        c.log("[libc++] [string] copy-assign: self-assignment ignored (0x%08x)", self);
        c.set_result(self);
        return;
    }

    /* Decode the source object. Long capacity is the allocated byte count,
     * including the trailing NUL slot, matching the current assign handler. */
    const std::uint32_t sourceWord0 = c.read32(sourceObject);
    const bool sourceIsLong = (sourceWord0 & 1u) != 0;
    std::uint32_t sourceSize = 0;
    std::uint32_t sourceCapacity = 0;
    std::uint32_t sourceData = 0;

    if (sourceIsLong) {
        sourceCapacity = sourceWord0 & ~1u;
        sourceSize = c.read32(static_cast<std::uint64_t>(sourceObject) + 4u);
        sourceData = c.read32(static_cast<std::uint64_t>(sourceObject) + 8u);
        if (sourceData == 0 || sourceCapacity == 0 || sourceSize >= sourceCapacity ||
            !c.in_bounds(sourceData, sourceSize + 1u)) {
            c.log("[libc++] [string] copy-assign: invalid LONG source: size=%u cap=%u data=0x%08x",
                  sourceSize, sourceCapacity, sourceData);
            c.halt("libc++ string copy-assign: invalid long source");
            return;
        }
    } else {
        sourceSize = (sourceWord0 & 0xFFu) >> 1;
        sourceData = sourceObject + 1u;
        if (sourceSize >= kShortCapacity || !c.in_bounds(sourceData, sourceSize + 1u)) {
            c.log("[libc++] [string] copy-assign: invalid SHORT source size=%u", sourceSize);
            c.halt("libc++ string copy-assign: invalid short source");
            return;
        }
    }

    if (sourceSize > kMaxStringBytes || c.read8(static_cast<std::uint64_t>(sourceData) + sourceSize) != 0) {
        c.log("[libc++] [string] copy-assign: invalid source terminator or excessive size=%u", sourceSize);
        c.halt("libc++ string copy-assign: invalid source contents");
        return;
    }

    /* Decode the destination before changing it, so an old allocation can be
     * released only after the new contents have been safely copied. */
    const std::uint32_t destWord0 = c.read32(self);
    const bool destIsLong = (destWord0 & 1u) != 0;
    std::uint32_t destSize = 0;
    std::uint32_t destCapacity = 0;
    std::uint32_t destData = 0;

    if (destIsLong) {
        destCapacity = destWord0 & ~1u;
        destSize = c.read32(static_cast<std::uint64_t>(self) + 4u);
        destData = c.read32(static_cast<std::uint64_t>(self) + 8u);
        if (destData == 0 || destCapacity == 0 || destSize >= destCapacity ||
            !c.in_bounds(destData, destCapacity)) {
            c.log("[libc++] [string] copy-assign: invalid LONG destination: size=%u cap=%u data=0x%08x",
                  destSize, destCapacity, destData);
            c.halt("libc++ string copy-assign: invalid long destination");
            return;
        }
    } else {
        destSize = (destWord0 & 0xFFu) >> 1;
        if (destSize >= kShortCapacity) {
            c.log("[libc++] [string] copy-assign: invalid SHORT destination size=%u", destSize);
            c.halt("libc++ string copy-assign: invalid short destination");
            return;
        }
    }

    const void *sourceBytes = c.ptr(sourceData, sourceSize + 1u);
    if (sourceBytes == nullptr) {
        c.log("[libc++] [string] copy-assign: source range is outside guest memory");
        c.halt("libc++ string copy-assign: invalid source range");
        return;
    }

    const std::uint64_t sourceBegin = sourceData;
    const std::uint64_t sourceEnd = sourceBegin + static_cast<std::uint64_t>(sourceSize) + 1u;
    const std::uint64_t destBegin = destData;
    const std::uint64_t destEnd = destBegin + static_cast<std::uint64_t>(destCapacity);
    const bool sourceAliasesDestAllocation = destIsLong && sourceBegin < destEnd && destBegin < sourceEnd;

    c.log("[libc++] [string] copy-assign: source size=%u (%s), destination=%s size=%u capacity=%u",
          sourceSize, sourceIsLong ? "LONG" : "SHORT", destIsLong ? "LONG" : "SHORT",
          destSize, destCapacity);

    /* Short-string optimization: data begins at byte +1; the first byte stores
     * size<<1. memmove preserves correctness even when ranges overlap. */
    if (sourceSize < kShortCapacity) {
        void *shortDestination = c.ptr(static_cast<std::uint64_t>(self) + 1u, sourceSize + 1u);
        if (shortDestination == nullptr) {
            c.log("[libc++] [string] copy-assign: SHORT destination is out of bounds");
            c.halt("libc++ string copy-assign: invalid short destination range");
            return;
        }
        std::memmove(shortDestination, sourceBytes, sourceSize + 1u);
        c.write8(self, static_cast<std::uint8_t>(sourceSize << 1));
        if (destIsLong && !sourceAliasesDestAllocation) {
            c.rt->heap.free_ptr(destData, c.lr(), "libstdc++.string.copy-assign");
        }
        c.log("[libc++] [string] copy-assigned SHORT string: size=%u data=0x%08x",
              sourceSize, self + 1u);
        c.set_result(self);
        return;
    }

    /* Reuse a sufficiently large destination allocation. This is safe with
     * overlapping source/destination ranges because memmove is used. */
    if (destIsLong && destCapacity >= sourceSize + 1u &&
        (!sourceAliasesDestAllocation || sourceData == destData)) {
        void *longDestination = c.ptr(destData, sourceSize + 1u);
        if (longDestination == nullptr) {
            c.log("[libc++] [string] copy-assign: reusable LONG destination is out of bounds");
            c.halt("libc++ string copy-assign: invalid reusable destination");
            return;
        }
        std::memmove(longDestination, sourceBytes, sourceSize + 1u);
        c.write32(static_cast<std::uint64_t>(self) + 4u, sourceSize);
        c.log("[libc++] [string] copy-assigned LONG string in-place: size=%u capacity=%u data=0x%08x",
              sourceSize, destCapacity - 1u, destData);
        c.set_result(self);
        return;
    }

    const std::uint64_t allocationBytes64 =
        (static_cast<std::uint64_t>(sourceSize) + 1u + 15u) & ~std::uint64_t(15u);
    if (allocationBytes64 == 0 || allocationBytes64 > 0x7FFFFFF0u) {
        c.log("[libc++] [string] copy-assign: requested size is too large: %u", sourceSize);
        c.halt("libc++ string copy-assign: size exceeds ARM32 limits");
        return;
    }

    const std::uint32_t allocationBytes = static_cast<std::uint32_t>(allocationBytes64);
    const std::uint32_t newData = c.rt->heap.alloc(allocationBytes, c.lr());
    if (newData == 0 || !c.in_bounds(newData, allocationBytes)) {
        c.log("[libc++] [string] copy-assign: guest heap allocation failed (%u bytes)", allocationBytes);
        c.halt("libc++ string copy-assign: guest heap exhausted");
        return;
    }
    c.on_alloc(newData, allocationBytes);

    void *newDestination = c.ptr(newData, sourceSize + 1u);
    if (newDestination == nullptr) {
        c.rt->heap.free_ptr(newData, c.lr(), "libstdc++.string.copy-assign.failed");
        c.log("[libc++] [string] copy-assign: new allocation is outside guest memory");
        c.halt("libc++ string copy-assign: invalid new allocation");
        return;
    }
    std::memmove(newDestination, sourceBytes, sourceSize + 1u);

    c.write32(self, allocationBytes | 1u);
    c.write32(static_cast<std::uint64_t>(self) + 4u, sourceSize);
    c.write32(static_cast<std::uint64_t>(self) + 8u, newData);

    if (destIsLong && !sourceAliasesDestAllocation) {
        c.rt->heap.free_ptr(destData, c.lr(), "libstdc++.string.copy-assign");
    } else if (destIsLong && sourceAliasesDestAllocation) {
        c.log("[libc++] [string] copy-assign: retained old allocation because source aliases it");
    }

    c.log("[libc++] [string] copy-assigned LONG string: size=%u capacity=%u data=0x%08x",
          sourceSize, allocationBytes - 1u, newData);
    c.set_result(self);
}

/* M0.8.53: std::__ndk1::basic_string<wchar_t>::append(const wchar_t*, size_t).
 * ARM32 libc++ ABI-v1. The count is explicit: embedded NUL code units are copied.
 * Short wchar32 strings hold one code unit; long capacity includes the NUL slot.
 */
void cxx_wstring_append(GuestCall &c) {
    const std::uint32_t self = c.arg(0);
    const std::uint32_t source = c.arg(1);
    const std::uint32_t count = c.arg(2);
    constexpr std::uint32_t kMaxWideChars = 1024u * 1024u;

    if (self == 0 || (self & 3u) != 0 || !c.in_bounds(self, 12)) {
        c.log("[libc++] [wstring] append: invalid destination object 0x%08x", self);
        c.halt("libc++ wstring append: invalid destination object");
        return;
    }

    const std::uint32_t word0 = c.read32(self);
    const bool wasLong = (word0 & 1u) != 0;
    std::uint32_t oldPointer = 0;
    std::uint32_t oldSize = 0;
    std::uint32_t oldCapacity = 0;
    std::uint32_t oldData = self + 4u;

    if (wasLong) {
        oldCapacity = word0 & ~1u;
        oldSize = c.read32(static_cast<std::uint64_t>(self) + 4u);
        oldPointer = c.read32(static_cast<std::uint64_t>(self) + 8u);
        const std::uint64_t oldBytes = static_cast<std::uint64_t>(oldCapacity) * 4u;
        if (oldPointer == 0 || (oldPointer & 3u) != 0 || oldCapacity == 0 ||
            oldSize >= oldCapacity || oldBytes > 0xFFFFFFFFu ||
            !c.in_bounds(oldPointer, static_cast<std::uint32_t>(oldBytes))) {
            c.log("[libc++] [wstring] append: invalid existing LONG string cap=%u size=%u data=0x%08x",
                  oldCapacity, oldSize, oldPointer);
            c.halt("libc++ wstring append: invalid existing long representation");
            return;
        }
        oldData = oldPointer;
    } else {
        oldSize = (word0 & 0xFFu) >> 1;
        if (oldSize > 1u) {
            c.log("[libc++] [wstring] append: invalid SHORT size=%u (max 1)", oldSize);
            c.halt("libc++ wstring append: invalid short representation");
            return;
        }
    }

    if (count == 0) {
        c.set_result(self);
        return;
    }
    if (source == 0 || (source & 3u) != 0 || count > kMaxWideChars) {
        c.log("[libc++] [wstring] append: invalid source=0x%08x count=%u", source, count);
        c.halt("libc++ wstring append: invalid source or count");
        return;
    }

    const std::uint64_t sourceBytes64 = static_cast<std::uint64_t>(count) * 4u;
    const std::uint64_t newSize64 = static_cast<std::uint64_t>(oldSize) + count;
    if (sourceBytes64 > 0xFFFFFFFFu || newSize64 > kMaxWideChars ||
        newSize64 >= 0x7FFFFFFEu) {
        c.log("[libc++] [wstring] append: size overflow old=%u add=%u", oldSize, count);
        c.halt("libc++ wstring append: size overflow");
        return;
    }
    const std::uint32_t sourceBytes = static_cast<std::uint32_t>(sourceBytes64);
    const std::uint32_t newSize = static_cast<std::uint32_t>(newSize64);
    const void *src = c.ptr(source, sourceBytes);
    if (src == nullptr) {
        c.log("[libc++] [wstring] append: source range outside guest memory ptr=0x%08x bytes=%u",
              source, sourceBytes);
        c.halt("libc++ wstring append: invalid source range");
        return;
    }

    c.log("[libc++] [wstring] append: adding %u wchar32 units to %s string (old=%u new=%u)",
          count, wasLong ? "LONG" : "SHORT", oldSize, newSize);

    /* The only short wchar32 payload holds one character plus its terminator. */
    if (!wasLong && newSize <= 1u) {
        const std::uint32_t value = c.read32(source);
        c.write32(self, newSize << 1);
        c.write32(static_cast<std::uint64_t>(self) + 4u, value);
        c.write32(static_cast<std::uint64_t>(self) + 8u, 0u);
        c.set_result(self);
        return;
    }

    /* Reuse a LONG allocation when it still has room for the new terminator. */
    if (wasLong && newSize < oldCapacity) {
        void *dst = c.ptr(static_cast<std::uint64_t>(oldPointer) +
                          static_cast<std::uint64_t>(oldSize) * 4u, sourceBytes + 4u);
        if (dst == nullptr) {
            c.log("[libc++] [wstring] append: destination tail outside guest allocation");
            c.halt("libc++ wstring append: invalid destination tail");
            return;
        }
        std::memmove(dst, src, sourceBytes);
        c.write32(static_cast<std::uint64_t>(oldPointer) +
                  static_cast<std::uint64_t>(newSize) * 4u, 0u);
        c.write32(static_cast<std::uint64_t>(self) + 4u, newSize);
        c.log("[libc++] [wstring] appended in place: size=%u capacity=%u data=0x%08x",
              newSize, oldCapacity - 1u, oldPointer);
        c.set_result(self);
        return;
    }

    /* __recommend(): round the (newSize + NUL) wchar32 storage to 16 bytes. */
    const std::uint64_t capacityElements64 =
        (newSize64 + 1u + 3u) & ~std::uint64_t(3u);
    const std::uint64_t allocationBytes64 = capacityElements64 * 4u;
    if (capacityElements64 > 0x7FFFFFFEu || allocationBytes64 > 0xFFFFFFFFu) {
        c.log("[libc++] [wstring] append: allocation size overflow for new size=%u", newSize);
        c.halt("libc++ wstring append: allocation size overflow");
        return;
    }

    const std::uint32_t allocationBytes = static_cast<std::uint32_t>(allocationBytes64);
    const std::uint32_t newPointer = c.rt->heap.alloc(allocationBytes, c.lr());
    if (newPointer == 0 || !c.in_bounds(newPointer, allocationBytes)) {
        c.log("[libc++] [wstring] append: guest heap allocation failed (%u bytes)", allocationBytes);
        c.halt("libc++ wstring append: guest heap exhausted");
        return;
    }
    c.on_alloc(newPointer, allocationBytes);

    void *newData = c.ptr(newPointer, allocationBytes);
    const void *oldDataPtr = oldSize != 0
        ? c.ptr(oldData, oldSize * 4u)
        : nullptr;
    if (newData == nullptr || (oldSize != 0 && oldDataPtr == nullptr)) {
        c.rt->heap.free_ptr(newPointer, c.lr(), "libstdc++.wstring.append.failed-copy");
        c.log("[libc++] [wstring] append: guest copy range invalid");
        c.halt("libc++ wstring append: invalid copy range");
        return;
    }

    if (oldSize != 0) std::memmove(newData, oldDataPtr, oldSize * 4u);
    std::memmove(static_cast<std::uint8_t *>(newData) +
                 static_cast<std::uint64_t>(oldSize) * 4u, src, sourceBytes);
    c.write32(static_cast<std::uint64_t>(newPointer) +
              static_cast<std::uint64_t>(newSize) * 4u, 0u);

    /* All source bytes have been copied before old storage is released. */
    if (wasLong) {
        c.rt->heap.free_ptr(oldPointer, c.lr(), "libstdc++.wstring.append");
    }

    const std::uint32_t capacityElements = static_cast<std::uint32_t>(capacityElements64);
    c.write32(self, capacityElements | 1u);
    c.write32(static_cast<std::uint64_t>(self) + 4u, newSize);
    c.write32(static_cast<std::uint64_t>(self) + 8u, newPointer);
    c.log("[libc++] [wstring] appended with allocation: size=%u capacity=%u data=0x%08x",
          newSize, capacityElements - 1u, newPointer);
    c.set_result(self);
}

}  // namespace

void register_libstdcxx(ImportTable &t) {
    t.add("__cxa_thread_atexit_impl", cxa_thread_atexit);
    t.add("_Znwj", cxx_operator_new);
    t.add("_ZdlPvj", cxx_operator_delete_sized);
    t.add("_ZNSt6__ndk112basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEE6assignEPKw", cxx_wstring_assign);
    t.add("_ZNSt6__ndk112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6assignEPKc", cxx_string_assign);
    t.add("_ZNSt6__ndk112basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEE6appendEPKwj", cxx_wstring_append);
    t.add("_ZNSt6__ndk112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEaSERKS5_", cxx_string_copy_assign);
    t.add("__gnu_Unwind_Find_exidx", unwind_find_exidx);
    /* The same function under bionic's own name -- identical contract
     * (pc, int *pcount) -> table base. 1.6 imports the __gnu_ spelling and
     * 4.5.2 this one, and without it every C++ `throw` in 4.5.2 would fail to
     * find an unwind table and terminate instead of reaching its handler. */
    t.add("dl_unwind_find_exidx", unwind_find_exidx);
}

}  // namespace pvz2native
