/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_DEPENDENCIES_LIBC_INTERNAL_H
#define PVZ2NATIVE_DEPENDENCIES_LIBC_INTERNAL_H

#include <cstdint>
#include <string>
#include <vector>

#include <pvz2native/dependencies/dependency.h>

/* Shared between the libc_* modules only -- not part of the public dependency
 * surface. The printf/scanf grammar is implemented once here and reused by
 * stdio (printf/sprintf/snprintf/fprintf...), by liblog (__android_log_print
 * takes the same format string) and by the scanf family. */

namespace pvz2native {
namespace libc {

/* Where a variadic call's arguments come from.
 *
 * Two shapes exist and they are not interchangeable:
 *  - a direct variadic call (printf, sprintf): arguments follow AAPCS, so the
 *    first four words are r0..r3 and the rest are on the stack past sp.
 *  - a va_list call (vsnprintf, __android_log_vprint): on ARM EABI a va_list is
 *    just a pointer to a contiguous argument block, so everything is read from
 *    guest memory at increasing addresses.
 * Getting this wrong is silent -- the format still "works", it just prints the
 * wrong words -- so the distinction is explicit at every construction site. */
class VaSource {
public:
    /* first_arg is the AAPCS argument index the varargs start at: 1 for
     * printf(fmt, ...), 2 for sprintf(dst, fmt, ...), 3 for snprintf. */
    static VaSource from_registers(GuestCall &c, int first_arg);
    static VaSource from_va_list(GuestCall &c, std::uint64_t va_addr);

    std::uint32_t next_u32();
    std::uint64_t next_u64();  /* 8-byte aligned, per AAPCS */
    double next_double();      /* softfp: a double IS its 64-bit pattern */

private:
    GuestCall *c_ = nullptr;
    bool from_regs_ = false;
    bool aapcs64_va_ = false;
    int arg_index_ = 0;        /* register/stack mode */
    std::uint32_t va_addr_ = 0; /* ARM32 va_list mode */
    /* ARM64 AAPCS64 va_list mode (32-byte struct layout) */
    std::uint64_t stack_ptr_ = 0;
    std::uint64_t gr_top_ = 0;
    std::uint64_t vr_top_ = 0;
    int gr_offs_ = 0;
    int vr_offs_ = 0;
};

/* Runs a guest format string against a source of arguments, returning what
 * printf would have produced. Each conversion is handed to the HOST's snprintf
 * one specifier at a time (the spec text taken verbatim from the guest string,
 * restricted to a safe character set), so field width/precision/flags behave
 * exactly like the real thing without reimplementing them. */
std::string format(GuestCall &c, std::uint32_t fmt_addr, VaSource &args);
/* M0.8.45: same, on a format string already read (wide printf decodes its own). */
std::string format_text(GuestCall &c, const std::string &fmt, VaSource &args);

/* The scanf half: consumes `input` per the guest format string, storing through
 * the pointers `args` yields. Returns the number of fields successfully
 * converted (the scanf return value), or -1 for "input exhausted before the
 * first conversion" (EOF). */
int scan(GuestCall &c, const std::string &input, std::uint32_t fmt_addr, VaSource &args);

/* --- lexicographic comparison over guest memory -------------------------- *
 *
 * One loop each for bytes and wide characters, because the whole comparison
 * family differs only in three flags. It used to be six near-identical copies
 * spread over three files -- strcmp/strncmp in libc_string, wcscmp/wcsncmp in
 * libc_wchar, and strcoll/wcscoll in libc_locale, the last two being verbatim
 * copies of the first two (in the C locale, collation IS byte order, which is
 * exactly why they were copied rather than shared).
 *
 * Both read (a, b) from r0/r1 and write the result to r0, so a handler is a
 * single call.
 *
 * `limit` is the maximum number of elements to compare; kUnbounded for the
 * n-less forms. `stop_at_nul` ends the comparison at a terminator, which is what
 * separates the string family (strcmp, wcscmp) from the memory family (memcmp,
 * wmemcmp). `fold_case` lowercases both sides first, for strcasecmp. */
constexpr std::uint32_t kUnbounded = 0xFFFFFFFFu;

void compare_bytes(GuestCall &c, std::uint32_t limit, bool stop_at_nul, bool fold_case);
void compare_wide(GuestCall &c, std::uint32_t limit, bool stop_at_nul);

/* --- templated string helpers (stride 1 = narrow, stride 4 = wide) ------- *
 *
 * The narrow (char) and wide (wchar_t) string functions are identical except
 * for the element size. These templates factor out the duplication. */
template <std::uint32_t Stride>
std::uint32_t guest_strlen_impl(GuestCall &c, std::uint32_t s) {
    std::uint32_t len = 0;
    while (c.in_bounds(s + len * Stride, Stride)) {
        std::uint32_t ch = (Stride == 1) ? c.read8(s + len) : c.read32(s + len * 4);
        if (ch == 0) break;
        ++len;
    }
    return len;
}

template <std::uint32_t Stride>
void guest_strcpy_impl(GuestCall &c, std::uint32_t dst, std::uint32_t src) {
    for (std::uint32_t i = 0;; ++i) {
        std::uint32_t ch = (Stride == 1) ? c.read8(src + i) : c.read32(src + i * 4);
        if (Stride == 1) c.write8(dst + i, (std::uint8_t)ch);
        else c.write32(dst + i * 4, ch);
        if (ch == 0) break;
    }
    c.set_result(dst);
}

template <std::uint32_t Stride>
void guest_strncpy_impl(GuestCall &c, std::uint32_t dst, std::uint32_t src, std::uint32_t n) {
    bool ended = false;
    for (std::uint32_t i = 0; i < n; ++i) {
        std::uint32_t ch = ended ? 0 : ((Stride == 1) ? c.read8(src + i) : c.read32(src + i * 4));
        if (ch == 0) ended = true;
        if (Stride == 1) c.write8(dst + i, (std::uint8_t)ch);
        else c.write32(dst + i * 4, ch);
    }
    c.set_result(dst);
}

template <std::uint32_t Stride>
void guest_strcat_impl(GuestCall &c, std::uint32_t dst, std::uint32_t src, std::uint32_t max_n) {
    std::uint32_t dlen = guest_strlen_impl<Stride>(c, dst);
    std::uint32_t i = 0;
    for (; i < max_n; ++i) {
        std::uint32_t ch = (Stride == 1) ? c.read8(src + i) : c.read32(src + i * 4);
        if (ch == 0) break;
        if (Stride == 1) c.write8(dst + dlen + i, (std::uint8_t)ch);
        else c.write32(dst + (dlen + i) * 4, ch);
    }
    if (Stride == 1) c.write8(dst + dlen + i, 0);
    else c.write32(dst + (dlen + i) * 4, 0);
    c.set_result(dst);
}

template <std::uint32_t Stride>
void guest_strchr_impl(GuestCall &c, std::uint32_t s, std::uint32_t want) {
    for (std::uint32_t i = 0;; ++i) {
        std::uint32_t ch = (Stride == 1) ? c.read8(s + i) : c.read32(s + i * 4);
        if (ch == want) { c.set_result(s + i * Stride); return; }
        if (ch == 0) break;
    }
    c.set_result(0);
}

template <std::uint32_t Stride>
void guest_strrchr_impl(GuestCall &c, std::uint32_t s, std::uint32_t want) {
    std::uint32_t found = 0;
    for (std::uint32_t i = 0;; ++i) {
        std::uint32_t ch = (Stride == 1) ? c.read8(s + i) : c.read32(s + i * 4);
        if (ch == want) found = s + i * Stride;
        if (ch == 0) break;
    }
    c.set_result(found);
}

template <std::uint32_t Stride>
void guest_strspn_impl(GuestCall &c, std::uint32_t s, std::uint32_t accept) {
    for (std::uint32_t i = 0;; ++i) {
        std::uint32_t ch = (Stride == 1) ? c.read8(s + i) : c.read32(s + i * 4);
        if (ch == 0) { c.set_result(i); return; }
        bool ok = false;
        for (std::uint32_t j = 0;; ++j) {
            std::uint32_t a = (Stride == 1) ? c.read8(accept + j) : c.read32(accept + j * 4);
            if (a == 0) break;
            if (a == ch) { ok = true; break; }
        }
        if (!ok) { c.set_result(i); return; }
    }
}

template <std::uint32_t Stride>
void guest_strcspn_impl(GuestCall &c, std::uint32_t s, std::uint32_t reject) {
    for (std::uint32_t i = 0;; ++i) {
        std::uint32_t ch = (Stride == 1) ? c.read8(s + i) : c.read32(s + i * 4);
        if (ch == 0) { c.set_result(i); return; }
        for (std::uint32_t j = 0;; ++j) {
            std::uint32_t r = (Stride == 1) ? c.read8(reject + j) : c.read32(reject + j * 4);
            if (r == 0) break;
            if (r == ch) { c.set_result(i); return; }
        }
    }
}

template <std::uint32_t Stride>
void guest_wmemcpy_impl(GuestCall &c, std::uint32_t dst, std::uint32_t src, std::uint32_t n) {
    // Use a temporary buffer to handle overlap correctly (memmove semantics)
    std::vector<std::uint32_t> tmp(n);
    for (std::uint32_t i = 0; i < n; ++i) {
        tmp[i] = (Stride == 1) ? c.read8(src + i) : c.read32(src + i * 4);
    }
    for (std::uint32_t i = 0; i < n; ++i) {
        if (Stride == 1) c.write8(dst + i, (std::uint8_t)tmp[i]);
        else c.write32(dst + i * 4, tmp[i]);
    }
    c.set_result(dst);
}

template <std::uint32_t Stride>
void guest_wmemset_impl(GuestCall &c, std::uint32_t dst, std::uint32_t ch, std::uint32_t n) {
    for (std::uint32_t i = 0; i < n; ++i) {
        if (Stride == 1) c.write8(dst + i, (std::uint8_t)ch);
        else c.write32(dst + i * 4, ch);
    }
    c.set_result(dst);
}

}  // namespace libc
}  // namespace pvz2native

#endif
