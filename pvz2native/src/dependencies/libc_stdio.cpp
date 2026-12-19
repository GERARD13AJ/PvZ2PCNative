// SPDX-License-Identifier: MIT
/* libc.so -- <stdio.h>, plus the printf/scanf grammar shared with liblog.
 *
 * Guest FILE* values are opaque tokens (see kFileTokenBase), never real guest
 * memory: the engine only ever hands them back to stdio, so there is nothing to
 * gain from emulating bionic's struct __sFILE. The exception is __sF, the array
 * behind stdin/stdout/stderr, whose ELEMENT ADDRESSES the guest computes
 * itself -- those three are pre-registered as tokens in libc_locale.cpp so a
 * write to stdout lands on the host's stdout instead of vanishing.
 *
 * The formatting engine here is the real thing rather than a stub. It was one:
 * the whole printf family returned an empty string and reported itself, on the
 * theory that the engine logs through __android_log_* anyway -- but that call
 * takes the same format string, so every guest log line arrived with its
 * arguments missing.
 */

#include <pvz2native/dependencies/libc_internal.h>

#include <pvz2native/dependencies/vfs.h>
#include <pvz2native/diagnostics/event_log.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include <filesystem>

namespace pvz2native {
namespace libc {

/* ------------------------------------------------------------- VaSource */

VaSource VaSource::from_registers(GuestCall &c, int first_arg) {
    VaSource v;
    v.c_ = &c;
    v.from_regs_ = true;
    v.arg_index_ = first_arg;
    return v;
}

VaSource VaSource::from_va_list(GuestCall &c, std::uint64_t va_addr) {
    VaSource v;
    v.c_ = &c;
    v.from_regs_ = false;
    if (c.regs64 != nullptr) {
        v.aapcs64_va_ = true;
        v.stack_ptr_ = c.read64(va_addr + 0);
        v.gr_top_    = c.read64(va_addr + 8);
        v.vr_top_    = c.read64(va_addr + 16);
        v.gr_offs_   = (int)(std::int32_t)c.read32(va_addr + 24);
        v.vr_offs_   = (int)(std::int32_t)c.read32(va_addr + 28);
    } else {
        v.aapcs64_va_ = false;
        v.va_addr_   = (std::uint32_t)va_addr;
    }
    return v;
}

std::uint32_t VaSource::next_u32() {
    if (from_regs_) {
        if (c_->regs64) return (std::uint32_t)c_->arg64(arg_index_++);
        return c_->arg(arg_index_++);
    }
    if (aapcs64_va_) {
        return (std::uint32_t)next_u64();
    }
    std::uint32_t v = c_->read32(va_addr_);
    va_addr_ += 4;
    return v;
}

std::uint64_t VaSource::next_u64() {
    if (from_regs_) {
        if (c_->regs64) return c_->arg64(arg_index_++);
        /* AAPCS 8-byte alignment: a 64-bit value never starts in an odd
         * register, and once the registers run out it is 8-byte aligned on the
         * stack too. arg() already indexes both halves uniformly. */
        arg_index_ = (arg_index_ + 1) & ~1;
        std::uint32_t lo = c_->arg(arg_index_);
        std::uint32_t hi = c_->arg(arg_index_ + 1);
        arg_index_ += 2;
        return (std::uint64_t)lo | ((std::uint64_t)hi << 32);
    }
    if (aapcs64_va_) {
        std::uint64_t result;
        if (gr_offs_ < 0) {
            result = c_->read64(gr_top_ + gr_offs_);
            gr_offs_ += 8;
        } else {
            result = c_->read64(stack_ptr_);
            stack_ptr_ += 8;
        }
        return result;
    }
    va_addr_ = (va_addr_ + 7) & ~7u;
    std::uint64_t lo = c_->read32(va_addr_);
    std::uint64_t hi = c_->read32(va_addr_ + 4);
    va_addr_ += 8;
    return lo | (hi << 32);
}

double VaSource::next_double() {
    if (from_regs_ && c_->regs64) {
        return c_->argd(arg_index_++);
    }
    if (aapcs64_va_) {
        std::uint64_t bits;
        if (vr_offs_ < 0) {
            bits = c_->read64(vr_top_ + vr_offs_);
            vr_offs_ += 16;
        } else {
            bits = c_->read64(stack_ptr_);
            stack_ptr_ += 8;
        }
        double d;
        std::memcpy(&d, &bits, 8);
        return d;
    }
    /* softfp: a double in a variadic call is just its 64-bit pattern in core
     * registers -- no VFP involved, so the bits are taken verbatim. */
    std::uint64_t bits = next_u64();
    double d;
    std::memcpy(&d, &bits, 8);
    return d;
}

/* --------------------------------------------------------------- format */

namespace {

/* Characters allowed between '%' and the conversion, so a corrupt format
 * string can't make us build an arbitrary host spec. */
bool is_spec_char(char ch) {
    return std::strchr("-+ #0123456789.*hlLqjzt'", ch) != nullptr;
}

/* Reads the guest's wide string (4-byte wchar_t) as narrow text. */
std::string wide_to_narrow(GuestCall &c, std::uint32_t addr, std::size_t max = 1024) {
    std::string out;
    for (std::size_t i = 0; i < max; ++i) {
        std::uint32_t ch = c.read32(addr + (std::uint32_t)i * 4);
        if (ch == 0) break;
        out.push_back(ch < 128 ? (char)ch : '?');
    }
    return out;
}

}  // namespace

std::string format(GuestCall &c, std::uint32_t fmt_addr, VaSource &args) {
    return format_text(c, c.cstr(fmt_addr, 4096), args);
}

/* M0.8.45: the formatter on an already-read format, so wide printf can hand
 * it a format it decoded itself. */
std::string format_text(GuestCall &c, const std::string &fmt, VaSource &args) {
    std::string out;
    char buf[512];

    for (std::size_t i = 0; i < fmt.size(); ++i) {
        if (fmt[i] != '%') { out.push_back(fmt[i]); continue; }
        if (i + 1 < fmt.size() && fmt[i + 1] == '%') { out.push_back('%'); ++i; continue; }

        /* Collect the spec verbatim, so width/precision/flags keep working
         * without reimplementing them: the host's snprintf gets the same text. */
        std::string flags;
        std::size_t j = i + 1;
        bool has_long_long = false;
        while (j < fmt.size() && is_spec_char(fmt[j])) {
            char ch = fmt[j];
            if (ch == 'l' && j + 1 < fmt.size() && fmt[j + 1] == 'l') has_long_long = true;
            if (ch == 'q' || ch == 'j') has_long_long = true;
            /* '*' takes its value from the argument list, so substitute it now. */
            if (ch == '*') {
                std::snprintf(buf, sizeof(buf), "%d", (int)args.next_u32());
                flags += buf;
            } else if (ch != 'l' && ch != 'h' && ch != 'L' && ch != 'q' && ch != 'j' &&
                       ch != 'z' && ch != 't' && ch != '\'') {
                flags.push_back(ch); /* length modifiers are re-added per conversion */
            }
            ++j;
        }
        if (j >= fmt.size()) { out.push_back('%'); out += flags; break; }

        char conv = fmt[j];
        i = j;

        switch (conv) {
            case 'd': case 'i': {
                if (has_long_long) {
                    std::snprintf(buf, sizeof(buf), ("%" + flags + "lld").c_str(), (long long)args.next_u64());
                } else {
                    std::snprintf(buf, sizeof(buf), ("%" + flags + "d").c_str(), (int)args.next_u32());
                }
                out += buf;
                break;
            }
            case 'u': case 'o': case 'x': case 'X': {
                std::string conv_s(1, conv);
                if (has_long_long) {
                    std::snprintf(buf, sizeof(buf), ("%" + flags + "ll" + conv_s).c_str(),
                                  (unsigned long long)args.next_u64());
                } else {
                    std::snprintf(buf, sizeof(buf), ("%" + flags + conv_s).c_str(),
                                  (unsigned)args.next_u32());
                }
                out += buf;
                break;
            }
            case 'c': {
                std::snprintf(buf, sizeof(buf), ("%" + flags + "c").c_str(), (int)args.next_u32());
                out += buf;
                break;
            }
            case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': case 'a': case 'A': {
                /* A float argument is promoted to double by the variadic call,
                 * so every one of these consumes 8 bytes. */
                std::snprintf(buf, sizeof(buf), ("%" + flags + conv).c_str(), args.next_double());
                out += buf;
                break;
            }
            case 's': {
                std::uint32_t p = args.next_u32();
                std::string s = (p == 0) ? std::string("(null)") : c.cstr(p, 4096);
                if (flags.empty()) {
                    out += s;
                } else {
                    std::vector<char> wide(s.size() + 256);
                    std::snprintf(wide.data(), wide.size(), ("%" + flags + "s").c_str(), s.c_str());
                    out += wide.data();
                }
                break;
            }
            case 'S': {
                std::uint32_t p = args.next_u32();
                out += (p == 0) ? std::string("(null)") : wide_to_narrow(c, p);
                break;
            }
            case 'p': {
                std::snprintf(buf, sizeof(buf), "0x%08x", args.next_u32());
                out += buf;
                break;
            }
            case 'n': {
                /* Writes the character count so far through a guest pointer. */
                std::uint32_t p = args.next_u32();
                if (p != 0) c.write32(p, (std::uint32_t)out.size());
                break;
            }
            default:
                /* Unknown conversion: emit it literally rather than consume an
                 * argument we cannot interpret (which would desync everything
                 * after it). */
                out.push_back('%');
                out += flags;
                out.push_back(conv);
                break;
        }
    }
    return out;
}

/* ----------------------------------------------------------------- scan */

int scan(GuestCall &c, const std::string &input, std::uint32_t fmt_addr, VaSource &args) {
    std::string fmt = c.cstr(fmt_addr, 1024);
    std::size_t in = 0;
    int converted = 0;
    bool hit_eof_first = input.empty();

    auto skip_space = [&] {
        while (in < input.size() && std::isspace((unsigned char)input[in])) ++in;
    };

    for (std::size_t i = 0; i < fmt.size(); ++i) {
        char f = fmt[i];

        if (std::isspace((unsigned char)f)) { skip_space(); continue; }

        if (f != '%') {
            if (in < input.size() && input[in] == f) ++in;
            else break; /* literal mismatch ends the scan */
            continue;
        }

        if (i + 1 < fmt.size() && fmt[i + 1] == '%') {
            skip_space();
            if (in < input.size() && input[in] == '%') ++in;
            else break;
            ++i;
            continue;
        }

        /* %[*][width][length]conv */
        bool suppress = false;
        std::size_t width = 0;
        std::size_t j = i + 1;
        if (j < fmt.size() && fmt[j] == '*') { suppress = true; ++j; }
        while (j < fmt.size() && std::isdigit((unsigned char)fmt[j])) {
            width = width * 10 + (std::size_t)(fmt[j] - '0');
            ++j;
        }
        bool is_long_long = false;
        while (j < fmt.size() && std::strchr("hlLqjzt", fmt[j]) != nullptr) {
            if (fmt[j] == 'l' && j + 1 < fmt.size() && fmt[j + 1] == 'l') is_long_long = true;
            if (fmt[j] == 'q' || fmt[j] == 'j' || fmt[j] == 'L') is_long_long = true;
            ++j;
        }
        if (j >= fmt.size()) break;
        char conv = fmt[j];
        i = j;

        if (conv != 'c' && conv != '[' && conv != 'n') skip_space();
        if (in >= input.size() && conv != 'n') break;

        std::size_t limit = width ? std::min(input.size(), in + width) : input.size();

        switch (conv) {
            case 'd': case 'i': case 'u': case 'o': case 'x': case 'X': {
                std::string tok = input.substr(in, limit - in);
                const char *start = tok.c_str();
                char *end = nullptr;
                int base = (conv == 'x' || conv == 'X') ? 16 : (conv == 'o' ? 8 : (conv == 'i' ? 0 : 10));
                long long v = std::strtoll(start, &end, base);
                if (end == start) goto done; /* nothing matched: the scan stops here */
                in += (std::size_t)(end - start);
                if (!suppress) {
                    std::uint32_t p = args.next_u32();
                    if (p != 0) {
                        c.write32(p, (std::uint32_t)v);
                        if (is_long_long) c.write32(p + 4, (std::uint32_t)((std::uint64_t)v >> 32));
                    }
                    ++converted;
                }
                break;
            }
            case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': {
                std::string tok = input.substr(in, limit - in);
                const char *start = tok.c_str();
                char *end = nullptr;
                double v = std::strtod(start, &end);
                if (end == start) goto done;
                in += (std::size_t)(end - start);
                if (!suppress) {
                    std::uint32_t p = args.next_u32();
                    if (p != 0) {
                        if (is_long_long) { /* %lf: a double */
                            std::uint64_t bits;
                            std::memcpy(&bits, &v, 8);
                            c.write32(p, (std::uint32_t)bits);
                            c.write32(p + 4, (std::uint32_t)(bits >> 32));
                        } else {
                            float fv = (float)v;
                            std::uint32_t bits;
                            std::memcpy(&bits, &fv, 4);
                            c.write32(p, bits);
                        }
                    }
                    ++converted;
                }
                break;
            }
            case 's': {
                std::size_t start = in;
                while (in < limit && !std::isspace((unsigned char)input[in])) ++in;
                if (in == start) goto done;
                if (!suppress) {
                    std::uint32_t p = args.next_u32();
                    c.put_cstr(p, input.substr(start, in - start));
                    ++converted;
                }
                break;
            }
            case 'c': {
                std::size_t n = width ? width : 1;
                if (in + n > input.size()) goto done;
                if (!suppress) {
                    std::uint32_t p = args.next_u32();
                    for (std::size_t k = 0; k < n; ++k) c.write8(p + (std::uint32_t)k, (std::uint8_t)input[in + k]);
                    ++converted;
                }
                in += n;
                break;
            }
            case '[': {
                /* %[abc] / %[^abc]: a scanset, terminated by the first ']' that
                 * is not the very first character. */
                std::size_t k = i + 1;
                bool negate = false;
                if (k < fmt.size() && fmt[k] == '^') { negate = true; ++k; }
                std::string set;
                if (k < fmt.size() && fmt[k] == ']') { set.push_back(']'); ++k; }
                while (k < fmt.size() && fmt[k] != ']') { set.push_back(fmt[k]); ++k; }
                i = k; /* land on ']' */
                std::size_t start = in;
                while (in < limit) {
                    bool in_set = set.find(input[in]) != std::string::npos;
                    if (in_set == negate) break;
                    ++in;
                }
                if (in == start) goto done;
                if (!suppress) {
                    std::uint32_t p = args.next_u32();
                    c.put_cstr(p, input.substr(start, in - start));
                    ++converted;
                }
                break;
            }
            case 'n': {
                if (!suppress) {
                    std::uint32_t p = args.next_u32();
                    if (p != 0) c.write32(p, (std::uint32_t)in);
                }
                break; /* %n is not counted as a conversion */
            }
            default:
                goto done;
        }
    }

done:
    if (converted == 0 && hit_eof_first) return -1; /* EOF */
    return converted;
}

}  // namespace libc

namespace {

using libc::VaSource;

/* --------------------------------------------------------- file streams */

/* M0.8.55: SAVE/RESOURCE observation for log.log.
 * Only the files a player's progress lives in are tracked as SAVE; other
 * No_Backup reads are logged as RESOURCE. The guest path is remembered per
 * FILE* so writes and close can be reported with the file name. */
namespace {

std::mutex g_save_track_lock;
std::unordered_map<std::FILE *, std::string> g_save_files;

std::string lower_copy(const std::string &in) {
    std::string out = in;
    for (char &ch : out) ch = (char)std::tolower((unsigned char)ch);
    return out;
}

bool is_save_path(const std::string &guest_path) {
    const std::string p = lower_copy(guest_path);
    static const char *const kNames[] = {"pp.dat", "global_save_data", "local_profiles",
                                         "nimble_persistence.json", "worldkeys_state.json",
                                         "draper_", "/loot", "activequests"};
    for (const char *name : kNames)
        if (p.find(name) != std::string::npos) return true;
    return false;
}

void track_save_file(std::FILE *f, const std::string &guest_path) {
    if (f == nullptr) return;
    std::lock_guard<std::mutex> lk(g_save_track_lock);
    g_save_files[f] = guest_path;
}

std::string tracked_save_path(std::FILE *f) {
    if (f == nullptr) return std::string();
    std::lock_guard<std::mutex> lk(g_save_track_lock);
    auto it = g_save_files.find(f);
    return it == g_save_files.end() ? std::string() : it->second;
}

void untrack_save_file(std::FILE *f) {
    if (f == nullptr) return;
    std::lock_guard<std::mutex> lk(g_save_track_lock);
    g_save_files.erase(f);
}

}  // namespace

void c_fopen(GuestCall &c) {
    std::string gpath = c.cstr(c.arg(0), 1024);
    std::string mode = c.cstr(c.arg(1), 16);
    const bool read_only = !mode.empty() && mode[0] == 'r' && mode.find('+') == std::string::npos;
    std::string hpath = read_only ? vfs::translate_read(c.rt, gpath) : vfs::translate(c.rt, gpath);
    if (mode.find('b') == std::string::npos) mode.push_back('b'); /* force binary on Windows */

    /* PVZ2_TRACE_FS_PROBES: who writes a save file (fp chain of return addresses). */
    static const bool trace_writes = std::getenv("PVZ2_TRACE_FS_PROBES") != nullptr;
    if (trace_writes && !read_only && !c.regs64 && gpath.find("No_Backup") != std::string::npos) {
        std::string chain;
        std::uint32_t fp = c.regs[11];
        for (int i = 0; i < 10 && fp >= 0x1000 && fp < 0xF0000000u; ++i) {
            char buf[16];
            std::snprintf(buf, sizeof buf, " %08x", c.read32(fp + 4));
            chain += buf;
            const std::uint32_t next = c.read32(fp);
            if (next <= fp) break;
            fp = next;
        }
        c.log("[fs-probe] fopen-write(\"%s\") lr=0x%08x chain:%s", gpath.c_str(), c.lr(),
              chain.c_str());
    }

    /* Create parent directories if they don't exist (mirrors android_game_app.cpp
     * create_directories for save_dir/prefs.dat). Needed for userdata_dir/No_Backup
     * paths like ./No_Backup/snapshot2.dat.tmp which fail when the directory
     * hasn't been created yet. */
    if (mode.find('w') != std::string::npos || mode.find('a') != std::string::npos) {
        std::filesystem::path p(hpath);
        if (p.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(p.parent_path(), ec);
            /* Ignore ec: if directory exists or race, fopen will fail/succeed naturally. */
        }
    }

    std::FILE *f = std::fopen(hpath.c_str(), mode.c_str());
    std::uint32_t token = 0;
    if (f != nullptr) {
        std::lock_guard<std::mutex> lk(c.rt->files_lock);
        token = c.rt->next_file_token++;
        c.rt->host_files[token] = f;
    } else {
        c.set_errno(2 /* ENOENT */);
    }
    c.log("fopen(\"%s\" [%s], \"%s\") -> %s (token=0x%08x)", gpath.c_str(), hpath.c_str(),
          mode.c_str(), f ? "OK" : "FAIL", token);
    /* M0.8.55: persistencia y recursos observables en log.log. */
    if (pvz2_event_log_enabled()) {
        const bool save = is_save_path(gpath);
        const bool writing = !read_only;
        if (save) {
            pvz2_event_log_printf("SAVE", writing ? "open_write" : "open_read",
                                  "path=\"%s\" mode=\"%s\" result=%s token=0x%08x host=\"%s\"",
                                  gpath.c_str(), mode.c_str(), f ? "OK" : "FAIL", token,
                                  hpath.c_str());
            if (f != nullptr && writing) track_save_file(f, gpath);
        } else if (gpath.find("No_Backup") != std::string::npos) {
            pvz2_event_log_printf("RESOURCE", "open",
                                  "path=\"%s\" mode=\"%s\" result=%s token=0x%08x",
                                  gpath.c_str(), mode.c_str(), f ? "OK" : "FAIL", token);
        }
    }
    c.set_result(token);
}

void c_fclose(GuestCall &c) {
    std::FILE *f = c.file(c.arg(0));
    if (f != nullptr) {
        const std::string save_path = tracked_save_path(f);
        const int rc = std::fclose(f);
        if (!save_path.empty()) {
            untrack_save_file(f);
            pvz2_event_log_printf("SAVE", "close", "path=\"%s\" result=%s",
                                  save_path.c_str(), rc == 0 ? "OK" : "FAIL");
        }
        std::lock_guard<std::mutex> lk(c.rt->files_lock);
        c.rt->host_files.erase(c.arg(0));
    }
    c.set_result(f ? 0u : (std::uint32_t)-1);
}

void c_fread(GuestCall &c) {
    std::uint32_t dst = c.arg(0), size = c.arg(1), nmemb = c.arg(2);
    std::FILE *f = c.file(c.arg(3));
    std::uint64_t total = (std::uint64_t)size * nmemb;
    std::uint32_t items = 0;
    if (f != nullptr && size != 0 && total != 0 && c.in_bounds(dst, (std::uint32_t)total)) {
        /* Straight into guest memory: it is one flat host buffer. */
        std::size_t got = std::fread(&c.img->mem[dst], 1, (std::size_t)total, f);
        items = (std::uint32_t)(got / size);
    }
    c.set_result(items);
}

void c_fwrite(GuestCall &c) {
    std::uint32_t src = c.arg(0), size = c.arg(1), nmemb = c.arg(2);
    std::FILE *f = c.file(c.arg(3));
    std::uint64_t total = (std::uint64_t)size * nmemb;
    std::uint32_t items = 0;
    if (f != nullptr && size != 0 && total != 0 && c.in_bounds(src, (std::uint32_t)total)) {
        std::size_t put = std::fwrite(&c.img->mem[src], 1, (std::size_t)total, f);
        items = (std::uint32_t)(put / size);
        const std::string save_path = tracked_save_path(f);
        if (!save_path.empty()) {
            pvz2_event_log_printf("SAVE", "write",
                                  "path=\"%s\" bytes=%zu requested=%llu result=%s",
                                  save_path.c_str(), put, (unsigned long long)total,
                                  put == (std::size_t)total ? "OK" : "SHORT");
        }
    }
    c.set_result(items);
}

void c_fseek(GuestCall &c) {
    std::FILE *f = c.file(c.arg(0));
    c.set_result(f && std::fseek(f, (long)(std::int32_t)c.arg(1), (int)c.arg(2)) == 0
                     ? 0u
                     : (std::uint32_t)-1);
}

void c_ftell(GuestCall &c) {
    std::FILE *f = c.file(c.arg(0));
    c.set_result(f ? (std::uint32_t)std::ftell(f) : (std::uint32_t)-1);
}

void c_rewind(GuestCall &c) {
    std::FILE *f = c.file(c.arg(0));
    if (f) std::rewind(f);
}

void c_fsetpos(GuestCall &c) {
    std::FILE *f = c.file(c.arg(0));
    long pos = (long)c.read32(c.arg(1));
    c.set_result(f && std::fseek(f, pos, SEEK_SET) == 0 ? 0u : (std::uint32_t)-1);
}

void c_fgetpos(GuestCall &c) {
    std::FILE *f = c.file(c.arg(0));
    if (f != nullptr && c.arg(1) != 0) c.write32(c.arg(1), (std::uint32_t)std::ftell(f));
    c.set_result(f ? 0u : (std::uint32_t)-1);
}

void c_feof(GuestCall &c) {
    std::FILE *f = c.file(c.arg(0));
    c.set_result(f ? (std::uint32_t)std::feof(f) : 0u);
}

void c_ferror(GuestCall &c) {
    std::FILE *f = c.file(c.arg(0));
    c.set_result(f ? (std::uint32_t)std::ferror(f) : 0u);
}

void c_fflush(GuestCall &c) {
    std::FILE *f = c.file(c.arg(0));
    if (f) std::fflush(f);
    c.set_result(0);
}

void c_setvbuf(GuestCall &c) { c.set_result(0); } /* buffering is a host concern */

void c_fgetc(GuestCall &c) {
    std::FILE *f = c.file(c.arg(0));
    c.set_result(f ? (std::uint32_t)std::fgetc(f) : (std::uint32_t)-1);
}

void c_fputc(GuestCall &c) {
    std::FILE *f = c.file(c.arg(1));
    int ch = (int)c.arg(0);
    if (f) std::fputc(ch, f);
    c.set_result((std::uint32_t)ch);
}

void c_fputs(GuestCall &c) {
    std::FILE *f = c.file(c.arg(1));
    std::string s = c.cstr(c.arg(0));
    if (f) std::fwrite(s.data(), 1, s.size(), f);
    c.set_result((std::uint32_t)s.size());
}

void c_puts(GuestCall &c) {
    c.log("[guest stdout] %s", c.cstr(c.arg(0)).c_str());
    c.set_result(1);
}

/* int putchar(int c) -- fputc to stdout, which this port routes to the log like
 * puts does. Buffered by line so a character-at-a-time writer does not produce
 * one log line per character, which is what made the guest's own diagnostics
 * unreadable. */
void c_putchar(GuestCall &c) {
    static std::string line;
    const int ch = (int)(c.arg(0) & 0xFF);
    if (ch == '\n') {
        c.log("[guest stdout] %s", line.c_str());
        line.clear();
    } else {
        line.push_back((char)ch);
        if (line.size() >= 512) { /* never let a writer with no newline grow without bound */
            c.log("[guest stdout] %s", line.c_str());
            line.clear();
        }
    }
    c.set_result((std::uint32_t)ch);
}

void c_fgets(GuestCall &c) {
    std::uint32_t dst = c.arg(0), size = c.arg(1);
    std::FILE *f = c.file(c.arg(2));
    if (f == nullptr || dst == 0 || size == 0) { c.set_result(0); return; }
    std::vector<char> buf(size);
    if (std::fgets(buf.data(), (int)size, f) == nullptr) { c.set_result(0); return; }
    c.put_cstr(dst, std::string(buf.data()));
    c.set_result(dst);
}

void c_ungetc(GuestCall &c) {
    std::FILE *f = c.file(c.arg(1));
    c.set_result(f ? (std::uint32_t)std::ungetc((int)c.arg(0), f) : (std::uint32_t)-1);
}

void c_fdopen(GuestCall &c) {
    /* The fd is already one of our tokens; wrap the same host fd in a stream. */
    int fd = c.fd(c.arg(0));
    std::string mode = c.cstr(c.arg(1), 16);
    if (fd < 0) { c.set_result(0); return; }
    if (mode.find('b') == std::string::npos) mode.push_back('b');
#if defined(_WIN32)
    std::FILE *f = _fdopen(fd, mode.c_str());
#else
    std::FILE *f = fdopen(fd, mode.c_str());
#endif
    std::uint32_t token = 0;
    if (f != nullptr) {
        std::lock_guard<std::mutex> lk(c.rt->files_lock);
        token = c.rt->next_file_token++;
        c.rt->host_files[token] = f;
    }
    c.set_result(token);
}

/* Wide streams: the engine never actually reads or writes one (it uses
 * std::wstring in memory and narrows on the way out), so orientation is
 * reported as unset and the character accessors report end-of-file. */
void c_fwide(GuestCall &c) { c.set_result(0); }
void c_getwc(GuestCall &c) { c.set_result((std::uint32_t)-1); }
void c_putwc(GuestCall &c) { c.set_result(c.arg(0)); }
void c_ungetwc(GuestCall &c) { c.set_result((std::uint32_t)-1); }

/* -------------------------------------------------------- formatted out */

void store(GuestCall &c, std::uint32_t dst, const std::string &s, std::uint32_t cap, bool bounded) {
    if (dst == 0) return;
    std::uint32_t n = bounded ? (cap > 0 ? std::min<std::uint32_t>((std::uint32_t)s.size(), cap - 1) : 0)
                              : (std::uint32_t)s.size();
    for (std::uint32_t i = 0; i < n; ++i) c.write8(dst + i, (std::uint8_t)s[i]);
    if (!bounded || cap > 0) c.write8(dst + n, 0);
}

void c_sprintf(GuestCall &c) {
    VaSource args = VaSource::from_registers(c, 2);
    std::string s = libc::format(c, c.arg(1), args);
    store(c, c.arg(0), s, 0, false);
    c.set_result((std::uint32_t)s.size());
}

void c_snprintf(GuestCall &c) {
    VaSource args = VaSource::from_registers(c, 3);
    std::string s = libc::format(c, c.arg(2), args);
    store(c, c.arg(0), s, c.arg(1), true);
    c.set_result((std::uint32_t)s.size()); /* the length it WOULD have needed */
}

void c_vsprintf(GuestCall &c) {
    VaSource args = VaSource::from_va_list(c, c.regs64 ? c.arg64(2) : c.arg(2));
    std::string s = libc::format(c, c.arg(1), args);
    store(c, c.arg(0), s, 0, false);
    c.set_result((std::uint32_t)s.size());
}

void c_vsnprintf(GuestCall &c) {
    VaSource args = VaSource::from_va_list(c, c.regs64 ? c.arg64(3) : c.arg(3));
    std::string s = libc::format(c, c.arg(2), args);
    store(c, c.arg(0), s, c.arg(1), true);
    c.set_result((std::uint32_t)s.size());
}

/* Bionic's fortified ABI:
 * __vsnprintf_chk(dst, maxlen, flag, object_size, format, va_list).
 * The locale-independent formatter is shared with vsnprintf, but the format
 * and va_list are arguments 5 and 6 rather than 3 and 4. */
void c_vsnprintf_chk(GuestCall &c) {
    const std::uint32_t maxlen = c.arg(1);
    const std::uint32_t object_size = c.arg(3);
    if (object_size != 0xFFFFFFFFu && maxlen > object_size) {
        c.log("[fortify] __vsnprintf_chk rejected maxlen=%u for object_size=%u",
              maxlen, object_size);
        c.halt("__vsnprintf_chk buffer overflow");
        c.set_result(static_cast<std::uint32_t>(-1));
        return;
    }

    VaSource args = VaSource::from_va_list(c, c.regs64 ? c.arg64(5) : c.arg(5));
    std::string s = libc::format(c, c.arg(4), args);
    store(c, c.arg(0), s, maxlen, true);
    c.set_result((std::uint32_t)s.size());
}

/* vswprintf writes 4-byte wchar_t units, not bytes. */
/* Bionic fortified ABI: __vsprintf_chk(dst, flags, object_size, format, va_list).
 * When the compiler knows the destination size, enforce it exactly. If it
 * reports SIZE_MAX (unknown), we still require the entire write to fit inside
 * mapped guest memory; we never silently truncate this sprintf-family call. */
void c_vsprintf_chk(GuestCall &c) {
    const std::uint32_t dst = c.arg(0);
    const std::uint32_t object_size = c.arg(2);
    const std::uint32_t va_addr = c.arg(4);
    if (dst == 0) {
        c.set_result(static_cast<std::uint32_t>(-1));
        return;
    }

    VaSource args = VaSource::from_va_list(c, va_addr);
    const std::string s = libc::format(c, c.arg(3), args);

    if (object_size != 0xFFFFFFFFu) {
        if (s.size() >= static_cast<std::size_t>(object_size)) {
            c.log("[fortify] __vsprintf_chk rejected %zu output bytes for object_size=%u",
                  s.size(), object_size);
            c.halt("__vsprintf_chk buffer overflow");
            c.set_result(static_cast<std::uint32_t>(-1));
            return;
        }
        if (!c.in_bounds(dst, object_size)) {
            c.log("[fortify] __vsprintf_chk destination range 0x%08x + %u is outside guest memory",
                  dst, object_size);
            c.halt("__vsprintf_chk destination outside guest memory");
            c.set_result(static_cast<std::uint32_t>(-1));
            return;
        }
        store(c, dst, s, object_size, true);
    } else {
        if (s.size() >= 0xFFFFFFFFull ||
            !c.in_bounds(dst, static_cast<std::uint32_t>(s.size()) + 1u)) {
            c.log("[fortify] __vsprintf_chk output does not fit mapped guest memory (dst=0x%08x, bytes=%zu)",
                  dst, s.size());
            c.halt("__vsprintf_chk destination outside guest memory");
            c.set_result(static_cast<std::uint32_t>(-1));
            return;
        }
        store(c, dst, s, 0, false);
    }

    c.set_result(static_cast<std::uint32_t>(s.size()));
}

/* vswprintf writes 4-byte wchar_t units, not bytes. */
/* M0.8.45: wide printf. A bionic wchar_t is 4 bytes, so the format has to be
 * read in 32-bit units -- read as a narrow string, L"%d" ends at its first zero
 * byte and only "%" is left, which broke std::to_wstring. Code points become
 * UTF-8 for the shared formatter and back to code points on output. Returns
 * like FreeBSD/bionic vswprintf: the count, or -1 with EOVERFLOW (buffer
 * holds the truncated, terminated text) when it does not fit. */
std::string wide_to_utf8(GuestCall &c, std::uint32_t s, std::size_t max = 4096) {
    std::string out;
    for (std::size_t i = 0; i < max; ++i) {
        const std::uint32_t ch = c.read32(s + (std::uint32_t)i * 4);
        if (ch == 0) break;
        if (ch < 0x80) {
            out.push_back((char)ch);
        } else if (ch < 0x800) {
            out.push_back((char)(0xC0 | (ch >> 6)));
            out.push_back((char)(0x80 | (ch & 0x3F)));
        } else if (ch < 0x10000) {
            out.push_back((char)(0xE0 | (ch >> 12)));
            out.push_back((char)(0x80 | ((ch >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (ch & 0x3F)));
        } else {
            out.push_back((char)(0xF0 | ((ch >> 18) & 0x07)));
            out.push_back((char)(0x80 | ((ch >> 12) & 0x3F)));
            out.push_back((char)(0x80 | ((ch >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (ch & 0x3F)));
        }
    }
    return out;
}

std::vector<std::uint32_t> utf8_to_code_points(const std::string &s) {
    std::vector<std::uint32_t> out;
    for (std::size_t i = 0; i < s.size();) {
        const std::uint8_t b = (std::uint8_t)s[i];
        int extra = b < 0x80 ? 0 : (b >> 5) == 6 ? 1 : (b >> 4) == 14 ? 2 : (b >> 3) == 30 ? 3 : -1;
        if (extra < 0 || (extra > 0 && i + (std::size_t)extra >= s.size())) {
            out.push_back(b); /* not valid UTF-8: keep the byte as Latin-1 */
            ++i;
            continue;
        }
        std::uint32_t cp = extra == 0 ? b : (std::uint32_t)(b & (0x3F >> extra));
        for (int k = 1; k <= extra; ++k) cp = (cp << 6) | ((std::uint8_t)s[i + k] & 0x3Fu);
        out.push_back(cp);
        i += (std::size_t)extra + 1;
    }
    return out;
}

void wide_printf_to(GuestCall &c, std::uint32_t dst, std::uint32_t cap, std::uint32_t fmt,
                    VaSource &args) {
    const std::vector<std::uint32_t> text =
        utf8_to_code_points(libc::format_text(c, wide_to_utf8(c, fmt), args));
    const std::uint32_t count = (std::uint32_t)text.size();
    if (dst != 0 && cap > 0) {
        const std::uint32_t n = std::min<std::uint32_t>(count, cap - 1);
        for (std::uint32_t i = 0; i < n; ++i) c.write32(dst + i * 4, text[i]);
        c.write32(dst + n * 4, 0);
    }
    if (count >= cap) {
        c.set_errno(75 /* EOVERFLOW */);
        c.set_result((std::uint32_t)-1);
        return;
    }
    c.set_result(count);
}

void c_vswprintf(GuestCall &c) {
    VaSource args = VaSource::from_va_list(c, c.regs64 ? c.arg64(3) : c.arg(3));
    wide_printf_to(c, c.arg(0), c.arg(1), c.arg(2), args);
}

void c_printf(GuestCall &c) {
    VaSource args = VaSource::from_registers(c, 1);
    std::string s = libc::format(c, c.arg(0), args);
    c.log("[guest stdout] %s", s.c_str());
    c.set_result((std::uint32_t)s.size());
}

void c_fprintf(GuestCall &c) {
    std::FILE *f = c.file(c.arg(0));
    VaSource args = VaSource::from_registers(c, 2);
    std::string s = libc::format(c, c.arg(1), args);
    if (f != nullptr) std::fwrite(s.data(), 1, s.size(), f);
    else c.log("[guest stdout] %s", s.c_str()); /* an unmapped stream is almost always stderr */
    c.set_result((std::uint32_t)s.size());
}

void c_vfprintf(GuestCall &c) {
    std::FILE *f = c.file(c.arg(0));
    VaSource args = VaSource::from_va_list(c, c.regs64 ? c.arg64(2) : c.arg(2));
    std::string s = libc::format(c, c.arg(1), args);
    if (f != nullptr) std::fwrite(s.data(), 1, s.size(), f);
    else c.log("[guest stdout] %s", s.c_str());
    c.set_result((std::uint32_t)s.size());
}

/* --------------------------------------------------------- formatted in */

/* Reads the whole remaining stream content is not an option, so fscanf works on
 * a bounded look-ahead and then rewinds by however much it did not consume --
 * which is exactly what a real implementation does internally with ungetc. */
std::string peek_stream(std::FILE *f, long &start_pos, std::size_t max = 1024) {
    start_pos = std::ftell(f);
    std::vector<char> buf(max);
    std::size_t got = std::fread(buf.data(), 1, max, f);
    return std::string(buf.data(), got);
}

void c_sscanf(GuestCall &c) {
    VaSource args = VaSource::from_registers(c, 2);
    c.set_result((std::uint32_t)libc::scan(c, c.cstr(c.arg(0), 4096), c.arg(1), args));
}

/* int vsscanf(const char *s, const char *fmt, va_list ap) -- sscanf with the
 * arguments already packed into a va_list rather than still in registers. */
void c_vsscanf(GuestCall &c) {
    VaSource args = VaSource::from_va_list(c, c.regs64 ? c.arg64(2) : c.arg(2));
    c.set_result((std::uint32_t)libc::scan(c, c.cstr(c.arg(0), 4096), c.arg(1), args));
}

/* int vasprintf(char **strp, const char *fmt, va_list ap)
 *
 * Formats into a buffer it allocates itself and stores in *strp. The guest
 * frees that pointer with free(), so it has to come from the guest heap
 * (dup_cstr) -- a host allocation would be freed by the guest allocator and
 * corrupt it. Returns -1 without touching *strp when the heap is exhausted,
 * which is exactly what the real one does on ENOMEM. */
void c_vasprintf(GuestCall &c) {
    VaSource args = VaSource::from_va_list(c, c.regs64 ? c.arg64(2) : c.arg(2));
    const std::string s = libc::format(c, c.arg(1), args);
    const std::uint32_t buf = c.dup_cstr(s);
    if (buf == 0) {
        c.set_result((std::uint32_t)-1);
        return;
    }
    if (c.arg(0) != 0) c.write32(c.arg(0), buf);
    c.set_result((std::uint32_t)s.size());
}

void c_fscanf(GuestCall &c) {
    std::FILE *f = c.file(c.arg(0));
    if (f == nullptr) { c.set_result((std::uint32_t)-1); return; }
    long start = 0;
    std::string text = peek_stream(f, start);
    VaSource args = VaSource::from_registers(c, 2);
    int n = libc::scan(c, text, c.arg(1), args);
    std::fseek(f, start, SEEK_SET); /* conservative: re-read rather than over-consume */
    c.set_result((std::uint32_t)n);
}

/* swscanf's input is a wide string; narrow it and reuse the same engine. */
void c_swscanf(GuestCall &c) {
    std::string input;
    for (std::uint32_t i = 0; i < 4096; ++i) {
        std::uint32_t ch = c.read32(c.arg(0) + i * 4);
        if (ch == 0) break;
        input.push_back(ch < 128 ? (char)ch : '?');
    }
    VaSource args = VaSource::from_registers(c, 2);
    /* The format string is wide too: copy it into a narrow scratch buffer the
     * scanner can read with cstr(). */
    std::string narrow_fmt;
    for (std::uint32_t i = 0; i < 1024; ++i) {
        std::uint32_t ch = c.read32(c.arg(1) + i * 4);
        if (ch == 0) break;
        narrow_fmt.push_back(ch < 128 ? (char)ch : '?');
    }
    std::uint32_t scratch = c.dup_cstr(narrow_fmt);
    int n = libc::scan(c, input, scratch, args);
    if (scratch != 0) c.rt->heap.free_ptr(scratch, c.lr(), "libc_stdio.scratch");
    c.set_result((std::uint32_t)n);
}

/* ---- M0.8.45 ---------------------------------------------------------- */

/* int fileno(FILE *): the guest fd token for the stream's host descriptor --
 * the existing token if that descriptor already has one, else a new one. */
void c_fileno(GuestCall &c) {
    std::FILE *f = c.file(c.arg(0));
    if (f == nullptr) {
        c.set_errno(9 /* EBADF */);
        c.set_result((std::uint32_t)-1);
        return;
    }
#if defined(_WIN32)
    const int host_fd = _fileno(f);
#else
    const int host_fd = ::fileno(f);
#endif
    std::lock_guard<std::mutex> lk(c.rt->files_lock);
    for (const auto &kv : c.rt->host_fds) {
        if (kv.second == host_fd) { c.set_result(kv.first); return; }
    }
    const std::uint32_t token = c.rt->next_fd_token++;
    c.rt->host_fds[token] = host_fd;
    c.set_result(token);
}

/* int swprintf(wchar_t *, size_t, const wchar_t *fmt, ...): same as
 * vswprintf with the variadic arguments from r3 and the stack. */
void c_swprintf(GuestCall &c) {
    VaSource args = VaSource::from_registers(c, 3);
    wide_printf_to(c, c.arg(0), c.arg(1), c.arg(2), args);
}

}  // namespace

void register_libc_stdio(ImportTable &t) {
    /* M0.8.45 */
    t.add("fileno", c_fileno);
    t.add("swprintf", c_swprintf);
    t.add("fopen", c_fopen);
    t.add("fclose", c_fclose);
    t.add("fread", c_fread);
    t.add("fwrite", c_fwrite);
    t.add("__fwrite_chk", c_fwrite);     /* M0.8.43: fortify, extra size arg unused */
    t.add("fseek", c_fseek);
    t.add("fseeko", c_fseek);            /* M0.8.43: off_t is 32-bit on armeabi-v7a */
    t.add("ftell", c_ftell);
    t.add("ftello", c_ftell);            /* M0.8.43: off_t is 32-bit on armeabi-v7a */
    t.add("rewind", c_rewind);
    t.add("fsetpos", c_fsetpos);
    t.add("fgetpos", c_fgetpos);
    t.add("feof", c_feof);
    t.add("ferror", c_ferror);
    t.add("clearerr", [](GuestCall &c) { if (std::FILE *f = c.file(c.arg(0))) std::clearerr(f); });
    t.add("fflush", c_fflush);
    t.add("setvbuf", c_setvbuf);
    t.add("setbuf", c_setvbuf);
    t.add("fdopen", c_fdopen);

    t.add("fgetc", c_fgetc);
    t.add("getc", c_fgetc);
    t.add("fputc", c_fputc);
    t.add("putc", c_fputc);
    t.add("fputs", c_fputs);
    t.add("puts", c_puts);
    t.add("putchar", c_putchar);
    t.add("fgets", c_fgets);
    t.add("ungetc", c_ungetc);

    t.add("fwide", c_fwide);
    t.add("getwc", c_getwc);
    t.add("putwc", c_putwc);
    t.add("fputwc", c_putwc); /* same function, spelled two ways */
    t.add("ungetwc", c_ungetwc);

    t.add("sprintf", c_sprintf);
    t.add("snprintf", c_snprintf);
    t.add("vsprintf", c_vsprintf);
    t.add("vsnprintf", c_vsnprintf);
    t.add("__vsnprintf_chk", c_vsnprintf_chk);
    t.add("__vsprintf_chk", c_vsprintf_chk);
    t.add("vswprintf", c_vswprintf);
    t.add("printf", c_printf);
    t.add("fprintf", c_fprintf);
    t.add("vfprintf", c_vfprintf);

    t.add("sscanf", c_sscanf);
    t.add("vsscanf", c_vsscanf);
    t.add("vasprintf", c_vasprintf);
    t.add("fscanf", c_fscanf);
    t.add("swscanf", c_swscanf);
}

}  // namespace pvz2native
