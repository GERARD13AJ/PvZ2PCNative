// SPDX-License-Identifier: MIT
/* libc.so -- <wchar.h> and <wctype.h>.
 *
 * On bionic/armeabi-v7a a wchar_t is **4 bytes**. The host toolchain (MinGW)
 * uses 2, so nothing here may ever delegate to the host's wcs* functions: every
 * routine below works in explicit 32-bit units read from guest memory.
 *
 * This is not a theoretical concern. The engine's resource lookup is built on
 * std::wstring, whose copy path goes through wmemcpy; while wmem* were missing
 * the dispatcher left r0 untouched and every wide string the engine assembled
 * came out as uninitialised garbage, which is what made the RSB name lookup for
 * "properties\resources.rton" miss and end in "Unable to read resource file".
 */

#include <pvz2native/dependencies/dependency.h>

#include <cctype>
#include <cstdlib>
#include <string>

#include <pvz2native/dependencies/libc_internal.h>

namespace pvz2native {
namespace {

/* Reads a guest wide string into a narrow host one. Only ever used for values
 * that are ASCII by construction (numeric literals, resource keys); anything
 * outside becomes '?' so a surprise is visible rather than silent. */
std::string narrow(GuestCall &c, std::uint32_t s, std::size_t max = 256) {
    std::string out;
    for (std::size_t i = 0; i < max; ++i) {
        std::uint32_t ch = c.read32(s + (std::uint32_t)i * 4);
        if (ch == 0) break;
        out.push_back(ch < 128 ? (char)ch : '?');
    }
    return out;
}

/* ------------------------------------------------------- wide C strings */

void c_wcslen(GuestCall &c) { c.set_result(libc::guest_strlen_impl<4>(c, c.arg(0))); }

/* The comparison loop itself is shared -- see libc/compare_wide. */
void c_wcscmp(GuestCall &c) { libc::compare_wide(c, libc::kUnbounded, true); }
void c_wcsncmp(GuestCall &c) { libc::compare_wide(c, c.arg(2), true); }

void c_wcschr(GuestCall &c) { libc::guest_strchr_impl<4>(c, c.arg(0), c.arg(1)); }

void c_wcsrchr(GuestCall &c) { libc::guest_strrchr_impl<4>(c, c.arg(0), c.arg(1)); }

void c_wcscpy(GuestCall &c) { libc::guest_strcpy_impl<4>(c, c.arg(0), c.arg(1)); }

void c_wcsncpy(GuestCall &c) { libc::guest_strncpy_impl<4>(c, c.arg(0), c.arg(1), c.arg(2)); }

void c_wcscat(GuestCall &c) { libc::guest_strcat_impl<4>(c, c.arg(0), c.arg(1), 0xFFFFFFFFu); }

void c_wcsspn(GuestCall &c) { libc::guest_strspn_impl<4>(c, c.arg(0), c.arg(1)); }

void c_wcscspn(GuestCall &c) { libc::guest_strcspn_impl<4>(c, c.arg(0), c.arg(1)); }

void c_wcsstr(GuestCall &c) {
    std::uint32_t hay = c.arg(0), needle = c.arg(1);
    if (c.read32(needle) == 0) { c.set_result(hay); return; }
    for (std::uint32_t i = 0; c.read32(hay + i * 4) != 0; ++i) {
        std::uint32_t j = 0;
        for (;; ++j) {
            std::uint32_t n = c.read32(needle + j * 4);
            if (n == 0) { c.set_result(hay + i * 4); return; }
            if (c.read32(hay + (i + j) * 4) != n) break;
        }
    }
    c.set_result(0);
}

void c_wcstol(GuestCall &c) {
    std::uint32_t s = c.arg(0), endptr = c.arg(1);
    std::string text = narrow(c, s, 128);
    char *end = nullptr;
    long v = std::strtol(text.c_str(), &end, (int)c.arg(2));
    if (endptr != 0) {
        std::uint32_t consumed = end ? (std::uint32_t)(end - text.c_str()) : 0;
        c.write32(endptr, s + consumed * 4); /* wide: advance in 4-byte units */
    }
    c.set_result((std::uint32_t)v);
}

/* ------------------------------------------------- wide memory primitives
 *
 * Unlike the wcs* family these take a COUNT of wchars and never stop at a
 * null -- std::wstring's copy/assign path is built on wmemcpy. */

void c_wmemcpy(GuestCall &c) { libc::guest_wmemcpy_impl<4>(c, c.arg(0), c.arg(1), c.arg(2)); }

void c_wmemmove(GuestCall &c) { libc::guest_wmemcpy_impl<4>(c, c.arg(0), c.arg(1), c.arg(2)); }

void c_wmemset(GuestCall &c) { libc::guest_wmemset_impl<4>(c, c.arg(0), c.arg(1), c.arg(2)); }

/* Same loop as wcsncmp but without the NUL stop: wmemcmp compares n elements
 * whatever they are. */
void c_wmemcmp(GuestCall &c) { libc::compare_wide(c, c.arg(2), false); }

void c_wmemchr(GuestCall &c) {
    std::uint32_t s = c.arg(0), want = c.arg(1), n = c.arg(2);
    for (std::uint32_t i = 0; i < n; ++i) {
        if (c.read32(s + i * 4) == want) { c.set_result(s + i * 4); return; }
    }
    c.set_result(0);
}

/* --------------------------------------------------- multibyte conversion
 *
 * The guest runs in the C locale, where the multibyte encoding is a plain
 * byte-per-character map. Only ASCII resource names actually flow through. */

void c_wcstombs(GuestCall &c) {
    std::uint32_t dst = c.arg(0), src = c.arg(1), n = c.arg(2), i = 0;
    for (; i < n; ++i) {
        std::uint32_t ch = c.read32(src + i * 4);
        if (dst != 0) c.write8(dst + i, (std::uint8_t)(ch < 256 ? ch : '?'));
        if (ch == 0) break;
    }
    c.set_result(i);
}

void c_mbstowcs(GuestCall &c) {
    std::uint32_t dst = c.arg(0), src = c.arg(1), n = c.arg(2), i = 0;
    for (; i < n; ++i) {
        std::uint8_t b = c.read8(src + i);
        if (dst != 0) c.write32(dst + i * 4, b);
        if (b == 0) break;
    }
    c.set_result(i);
}

void c_mbsrtowcs(GuestCall &c) {
    std::uint32_t dst = (std::uint32_t)c.arg(0);
    std::uint64_t psrc = c.arg(1);
    std::uint32_t len = (std::uint32_t)c.arg(2);
    if (psrc == 0) {
        c.set_result(0);
        return;
    }
    std::uint64_t s = c.regs64 ? c.read64(psrc) : (std::uint64_t)c.read32(psrc);
    if (s == 0) {
        c.set_result(0);
        return;
    }
    std::uint32_t i = 0;
    for (; i < len; ++i) {
        std::uint8_t b = c.read8(s + i);
        if (dst != 0) c.write32(dst + i * 4, b);
        if (b == 0) {
            if (c.regs64) c.write64(psrc, 0);
            else c.write32(psrc, 0);
            break;
        }
    }
    if (i == len) {
        if (c.regs64) c.write64(psrc, s + i);
        else c.write32(psrc, (std::uint32_t)(s + i));
    }
    c.set_result(i);
}

void c_wcrtomb(GuestCall &c) {
    std::uint32_t dst = c.arg(0), wc = c.arg(1);
    if (dst != 0) c.write8(dst, (std::uint8_t)(wc < 256 ? wc : '?'));
    c.set_result(1);
}

void c_mbrtowc(GuestCall &c) {
    std::uint32_t pwc = c.arg(0), s = c.arg(1), n = c.arg(2);
    if (s == 0 || n == 0) { c.set_result(0); return; }
    std::uint8_t b = c.read8(s);
    if (pwc != 0) c.write32(pwc, b);
    c.set_result(b == 0 ? 0u : 1u);
}

/* size_t mbrlen(const char *s, size_t n, mbstate_t *ps) -- bytes in the next
 * multibyte character. Single-byte throughout, to agree with c_mbrtowc above;
 * answering anything else here would make the two disagree about where the next
 * character starts. 0 for the terminator, as specified. */
void c_mbrlen(GuestCall &c) {
    const std::uint32_t s = c.arg(0), n = c.arg(1);
    if (s == 0 || n == 0) { c.set_result(0); return; }
    c.set_result(c.read8(s) == 0 ? 0u : 1u);
}

void c_btowc(GuestCall &c) {
    /* int -> wint_t: EOF stays WEOF, single bytes map identity. */
    c.set_result(c.arg(0) == 0xFFFFFFFFu ? 0xFFFFFFFFu : (c.arg(0) & 0xFFu));
}

void c_wctob(GuestCall &c) {
    c.set_result(c.arg(0) <= 0xFFu ? c.arg(0) : 0xFFFFFFFFu); /* non-representable -> EOF */
}

/* -------------------------------------------------------------- <wctype.h>
 *
 * Classification is ASCII-only, which is exact for everything the engine
 * classifies (resource paths, config keys, numeric text). */

int ascii(std::uint32_t wc) { return wc < 128 ? (int)wc : -1; }

void c_towlower(GuestCall &c) {
    std::uint32_t ch = c.arg(0);
    c.set_result((ch >= 'A' && ch <= 'Z') ? ch + 0x20 : ch);
}

void c_towupper(GuestCall &c) {
    std::uint32_t ch = c.arg(0);
    c.set_result((ch >= 'a' && ch <= 'z') ? ch - 0x20 : ch);
}

/* Android Bionic implements iswspace_l as an alias of iswspace and uses
 * ICU's UCHAR_WHITE_SPACE property for non-ASCII code points when ICU is
 * available. The locale_t argument is therefore intentionally ignored, just
 * as in Bionic (which supports the C/POSIX locale only). This explicit Unicode
 * White_Space table avoids the Windows host locale and 16-bit wchar_t ABI. */
bool bionic_unicode_white_space(std::uint32_t wc) {
    return (wc >= 0x0009u && wc <= 0x000Du) ||
           wc == 0x0020u || wc == 0x0085u || wc == 0x00A0u ||
           wc == 0x1680u ||
           (wc >= 0x2000u && wc <= 0x200Au) ||
           wc == 0x2028u || wc == 0x2029u ||
           wc == 0x202Fu || wc == 0x205Fu || wc == 0x3000u;
}

void c_iswspace(GuestCall &c) {
    c.set_result(bionic_unicode_white_space(c.arg(0)) ? 1u : 0u);
}

void c_iswalnum(GuestCall &c) {
    int ch = ascii(c.arg(0));
    c.set_result(ch >= 0 && std::isalnum(ch) ? 1u : 0u);
}

void c_iswalpha(GuestCall &c) {
    int ch = ascii(c.arg(0));
    c.set_result(ch >= 0 && std::isalpha(ch) ? 1u : 0u);
}

void c_iswdigit(GuestCall &c) {
    int ch = ascii(c.arg(0));
    c.set_result(ch >= 0 && std::isdigit(ch) ? 1u : 0u);
}

void c_iswlower(GuestCall &c) {
    int ch = ascii(c.arg(0));
    c.set_result(ch >= 0 && std::islower(ch) ? 1u : 0u);
}

void c_iswupper(GuestCall &c) {
    int ch = ascii(c.arg(0));
    c.set_result(ch >= 0 && std::isupper(ch) ? 1u : 0u);
}

void c_iswpunct(GuestCall &c) {
    int ch = ascii(c.arg(0));
    c.set_result(ch >= 0 && std::ispunct(ch) ? 1u : 0u);
}

void c_iswcntrl(GuestCall &c) {
    int ch = ascii(c.arg(0));
    c.set_result(ch >= 0 && std::iscntrl(ch) ? 1u : 0u);
}

void c_iswprint(GuestCall &c) {
    int ch = ascii(c.arg(0));
    c.set_result(ch >= 0 && std::isprint(ch) ? 1u : 0u);
}

void c_iswxdigit(GuestCall &c) {
    int ch = ascii(c.arg(0));
    c.set_result(ch >= 0 && std::isxdigit(ch) ? 1u : 0u);
}

void c_iswblank(GuestCall &c) {
    const std::uint32_t wc = c.arg(0);
    c.set_result((wc == ' ' || wc == '\\t') ? 1u : 0u);
}

void c_iswgraph(GuestCall &c) {
    int ch = ascii(c.arg(0));
    c.set_result(ch >= 0 && std::isgraph(ch) ? 1u : 0u);
}

/* wctype() hands back an opaque class id that only iswctype() consumes, so the
 * two just have to agree on the numbering. */
const char *const kClassNames[] = {"alnum", "alpha", "blank", "cntrl", "digit",  "graph",
                                   "lower", "print", "punct", "space", "upper", "xdigit"};
constexpr std::uint32_t kClassCount = sizeof(kClassNames) / sizeof(kClassNames[0]);

void c_wctype(GuestCall &c) {
    std::string want = c.cstr(c.arg(0), 32);
    for (std::uint32_t i = 0; i < kClassCount; ++i) {
        if (want == kClassNames[i]) { c.set_result(i + 1); return; }
    }
    c.set_result(0);
}

void c_iswctype(GuestCall &c) {
    int ch = ascii(c.arg(0));
    bool r = false;
    if (ch >= 0) {
        switch (c.arg(1)) {
            case 1:  r = std::isalnum(ch); break;
            case 2:  r = std::isalpha(ch); break;
            case 3:  r = ch == ' ' || ch == '\t'; break;
            case 4:  r = std::iscntrl(ch); break;
            case 5:  r = std::isdigit(ch); break;
            case 6:  r = std::isgraph(ch); break;
            case 7:  r = std::islower(ch); break;
            case 8:  r = std::isprint(ch); break;
            case 9:  r = std::ispunct(ch); break;
            case 10: r = std::isspace(ch); break;
            case 11: r = std::isupper(ch); break;
            case 12: r = std::isxdigit(ch); break;
            default: break;
        }
    }
    c.set_result(r ? 1u : 0u);
}

/* ---- M0.8.45: the rest of the wide conversions libc++ links -------------
 * Same model as c_wcstol: the number is ASCII, parsed by the host, and the end
 * pointer advances in 4-byte units. */
template <typename F>
void wcsto_number(GuestCall &c, F parse) {
    const std::uint32_t s = c.arg(0), endptr = c.arg(1);
    const std::string text = narrow(c, s, 128);
    char *end = nullptr;
    parse(text.c_str(), &end);
    if (endptr != 0) {
        const std::uint32_t consumed = end ? (std::uint32_t)(end - text.c_str()) : 0;
        c.write32(endptr, s + consumed * 4);
    }
}

void c_wcstod(GuestCall &c) {
    double v = 0;
    wcsto_number(c, [&](const char *t, char **e) { v = std::strtod(t, e); });
    c.set_resultd(v);
}
void c_wcstof(GuestCall &c) {
    float v = 0;
    wcsto_number(c, [&](const char *t, char **e) { v = std::strtof(t, e); });
    c.set_resultf(v);
}
void c_wcstoll(GuestCall &c) {
    long long v = 0;
    const int base = (int)c.arg(2);
    wcsto_number(c, [&](const char *t, char **e) { v = std::strtoll(t, e, base); });
    c.set_result64((std::uint64_t)v);
}
void c_wcstoull(GuestCall &c) {
    unsigned long long v = 0;
    const int base = (int)c.arg(2);
    wcsto_number(c, [&](const char *t, char **e) { v = std::strtoull(t, e, base); });
    c.set_result64((std::uint64_t)v);
}
void c_wcstoul(GuestCall &c) {
    unsigned long long v = 0;
    const int base = (int)c.arg(2);
    wcsto_number(c, [&](const char *t, char **e) { v = std::strtoull(t, e, base); });
    c.set_result(v > 0xFFFFFFFFull ? 0xFFFFFFFFu : (std::uint32_t)v); /* ULONG_MAX on ARM32 */
}

/* size_t mbsnrtowcs(wchar_t *dst, const char **src, size_t nms, size_t len,
 * mbstate_t *) -- c_mbsrtowcs with a source byte limit. Single-byte, like the
 * rest of this file. */
void c_mbsnrtowcs(GuestCall &c) {
    const std::uint32_t dst = c.arg(0), psrc = c.arg(1), nms = c.arg(2), len = c.arg(3);
    if (psrc == 0) { c.set_result(0); return; }
    const std::uint32_t s = c.read32(psrc);
    if (s == 0) { c.set_result(0); return; }
    std::uint32_t i = 0;
    for (; i < nms && (dst == 0 || i < len); ++i) {
        const std::uint8_t b = c.read8(s + i);
        if (b == 0) {
            if (dst != 0) { c.write32(dst + i * 4, 0); c.write32(psrc, 0); }
            c.set_result(i);
            return;
        }
        if (dst != 0) c.write32(dst + i * 4, b);
    }
    if (dst != 0) c.write32(psrc, s + i);
    c.set_result(i);
}

/* size_t wcsnrtombs(char *dst, const wchar_t **src, size_t nwc, size_t len,
 * mbstate_t *) -- the reverse, '?' for what one byte cannot hold (as
 * c_wcstombs does). */
void c_wcsnrtombs(GuestCall &c) {
    const std::uint32_t dst = c.arg(0), psrc = c.arg(1), nwc = c.arg(2), len = c.arg(3);
    if (psrc == 0) { c.set_result(0); return; }
    const std::uint32_t s = c.read32(psrc);
    if (s == 0) { c.set_result(0); return; }
    std::uint32_t i = 0;
    for (; i < nwc && (dst == 0 || i < len); ++i) {
        const std::uint32_t ch = c.read32(s + i * 4);
        if (ch == 0) {
            if (dst != 0) { c.write8(dst + i, 0); c.write32(psrc, 0); }
            c.set_result(i);
            return;
        }
        if (dst != 0) c.write8(dst + i, (std::uint8_t)(ch < 256 ? ch : '?'));
    }
    if (dst != 0) c.write32(psrc, s + i * 4);
    c.set_result(i);
}

}  // namespace

void register_libc_wchar(ImportTable &t) {
    /* M0.8.45 */
    t.add("wcstod", c_wcstod);
    t.add("wcstof", c_wcstof);
    t.add("wcstold", c_wcstod); /* long double == double on ARM32 */
    t.add("wcstoll", c_wcstoll);
    t.add("wcstoull", c_wcstoull);
    t.add("wcstoul", c_wcstoul);
    t.add("mbsnrtowcs", c_mbsnrtowcs);
    t.add("wcsnrtombs", c_wcsnrtombs);
    t.add("wcslen", c_wcslen);
    t.add("wcscmp", c_wcscmp);
    t.add("wcsncmp", c_wcsncmp);
    t.add("wcschr", c_wcschr);
    t.add("wcsrchr", c_wcsrchr);
    t.add("wcscpy", c_wcscpy);
    t.add("wcsncpy", c_wcsncpy);
    t.add("wcscat", c_wcscat);
    t.add("wcsspn", c_wcsspn);
    t.add("wcscspn", c_wcscspn);
    t.add("wcsstr", c_wcsstr);
    t.add("wcstol", c_wcstol);

    t.add("wmemcpy", c_wmemcpy);
    t.add("wmemmove", c_wmemcpy);
    t.add("wmemset", c_wmemset);
    t.add("wmemcmp", c_wmemcmp);
    t.add("wmemchr", c_wmemchr);

    t.add("wcstombs", c_wcstombs);
    t.add("mbstowcs", c_mbstowcs);
    t.add("mbsrtowcs", c_mbsrtowcs);
    t.add("wcrtomb", c_wcrtomb);
    t.add("mbrtowc", c_mbrtowc);
    t.add("btowc", c_btowc);
    t.add("wctob", c_wctob);

    /* The game and libc++ locale facets use the C/POSIX locale. Bionic's
     * locale-suffixed wide-character entry points therefore share the same
     * classification/case-folding implementation; the trailing locale_t
     * argument is intentionally ignored. Keep both the base and _l names
     * registered so a locale-specific import never falls through unresolved. */
    t.add("towlower", c_towlower);
    t.add("towlower_l", c_towlower);
    t.add("towupper", c_towupper);
    t.add("towupper_l", c_towupper);

    t.add("iswspace", c_iswspace);
    t.add("iswspace_l", c_iswspace);
    t.add("iswalnum", c_iswalnum);
    t.add("iswalnum_l", c_iswalnum);
    t.add("iswalpha", c_iswalpha);
    t.add("iswalpha_l", c_iswalpha);
    t.add("iswdigit", c_iswdigit);
    t.add("iswdigit_l", c_iswdigit);
    t.add("iswblank", c_iswblank);
    t.add("iswblank_l", c_iswblank);
    t.add("iswgraph", c_iswgraph);
    t.add("iswgraph_l", c_iswgraph);
    t.add("iswlower", c_iswlower);
    t.add("iswlower_l", c_iswlower);
    t.add("iswupper", c_iswupper);
    t.add("iswupper_l", c_iswupper);
    t.add("iswpunct", c_iswpunct);
    t.add("iswpunct_l", c_iswpunct);
    t.add("iswcntrl", c_iswcntrl);
    t.add("iswcntrl_l", c_iswcntrl);
    t.add("iswprint", c_iswprint);
    t.add("iswprint_l", c_iswprint);
    t.add("iswxdigit", c_iswxdigit);
    t.add("iswxdigit_l", c_iswxdigit);
    t.add("wctype", c_wctype);
    t.add("wctype_l", c_wctype);
    t.add("iswctype", c_iswctype);
    t.add("iswctype_l", c_iswctype);
    t.add("mbrlen", c_mbrlen);
}

}  // namespace pvz2native
