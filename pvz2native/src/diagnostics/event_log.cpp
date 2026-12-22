// SPDX-License-Identifier: MIT
/* Real-time event log -- see include/pvz2native/diagnostics/event_log.h.
 *
 * A unique, exclusively-created log file is written next to the executable
 * for each session. Size rotation creates additional exclusive part files.
 * Lines are buffered (256 KiB) and flushed at least every 200 ms or every 256
 * lines; CRASH, ERROR and SESSION events flush immediately. This limits the
 * stdio-buffer loss window without making every event synchronously durable.
 *
 * Format columns are unchanged since M0.8.54. M0.8.55 adds seq=/cid= at the
 * start of the details field, comment lines with session/identity info, and a
 * "# end:" footer with counters and the measured cost of the logger. */

#include <pvz2native/diagnostics/event_log.h>

#include <pvz2native/diagnostics/sha256.h>

#include <atomic>
#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <mutex>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/stat.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#endif

namespace {

void flush_repeat_locked();

constexpr int kMaxLine = 1900;
constexpr int kMaxClean = 1420;
constexpr int kListMax = 32;
constexpr int kListName = 24;

struct CategoryList {
    char name[kListMax][kListName];
    int count = 0;
};

std::mutex g_lock;
FILE *g_file = nullptr;
std::atomic<bool> g_open{false};
std::atomic<bool> g_open_failed{false};
std::atomic<unsigned> g_frame{0};
std::atomic<int> g_mode{PVZ2_EVENT_LOG_DETAILED};
CategoryList g_only;
CategoryList g_exclude;
unsigned long long g_max_bytes = 64ull << 20;
std::uint64_t g_mono_start_ns = 0;
std::uint64_t g_last_flush_ns = 0;
std::uint64_t g_start_wall_ns = 0;
std::uint64_t g_file_bytes = 0;
unsigned long long g_lines_since_flush = 0;
unsigned long long g_events = 0;       /* also the seq counter */
unsigned long long g_filtered = 0;
unsigned long long g_bytes_total = 0;
unsigned long long g_rotations = 0;
unsigned long long g_rotation_index = 0;
unsigned long long g_write_errors = 0;
unsigned long long g_lost_events = 0;
unsigned long long g_snapshot_errors = 0;
unsigned long long g_pending_events = 0;
std::uint64_t g_cost_ns = 0;           /* time spent inside the logger */
std::uint32_t g_next_cid = 0;
std::uint32_t g_session_id = 0;
bool g_footer_written = false;
bool g_rotating = false;
std::string g_base_path;
std::string g_path;
std::string g_jsonl_path;
FILE *g_jsonl = nullptr;
char g_jsonl_io_buffer[262144];
/* Dedup state: consecutive identical events are collapsed. */
std::string g_last_sig;
unsigned long long g_repeat_count = 0;
/* M0.8.62: SHA-256 of every byte written to the current file before its
 * footer. Reset whenever a new file/header starts (open or rotation). */
pvz2native::diagnostics::Sha256 g_hash;
std::string g_identity_engine;
std::string g_identity_exe;
std::string g_identity_version;
std::string g_identity_so;
char g_io_buffer[262144];
std::deque<std::string> g_recent;
constexpr std::size_t kRecentLimit = 512;
#if defined(PVZ2_EVENT_LOG_TESTING)
std::atomic<int> g_test_failure{0};
#endif

thread_local std::uint32_t t_cid = 0;
thread_local std::uint32_t t_cid_stack[8];
thread_local int t_cid_depth = 0;

std::uint64_t mono_ns() {
#ifdef _WIN32
    static const std::uint64_t freq = [] {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return (std::uint64_t)f.QuadPart;
    }();
    LARGE_INTEGER c{};
    QueryPerformanceCounter(&c);
    if (freq == 0) return 0;
    const std::uint64_t ticks = (std::uint64_t)c.QuadPart;
    return (ticks / freq) * 1000000000ull + ((ticks % freq) * 1000000000ull) / freq;
#else
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (std::uint64_t)ts.tv_sec * 1000000000ull + (std::uint64_t)ts.tv_nsec;
#endif
}

std::uint64_t realtime_ns() {
#ifdef _WIN32
    FILETIME ft{};
    GetSystemTimePreciseAsFileTime(&ft);
    ULARGE_INTEGER u{};
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    constexpr std::uint64_t kEpochDelta100ns = 116444736000000000ull;
    if (u.QuadPart <= kEpochDelta100ns) return 0;
    return (u.QuadPart - kEpochDelta100ns) * 100ull;
#else
    struct timespec ts{};
    clock_gettime(CLOCK_REALTIME, &ts);
    return (std::uint64_t)ts.tv_sec * 1000000000ull + (std::uint64_t)ts.tv_nsec;
#endif
}

FILE *open_exclusive(const std::string &path) {
#ifdef _WIN32
    int fd = -1;
    const errno_t open_error =
        _sopen_s(&fd, path.c_str(), _O_BINARY | _O_CREAT | _O_EXCL | _O_WRONLY,
                 _SH_DENYNO, _S_IREAD | _S_IWRITE);
    if (open_error != 0) {
        errno = open_error;
        return nullptr;
    }
    FILE *f = _fdopen(fd, "wb");
    if (f == nullptr) _close(fd);
#else
    const int fd = open(path.c_str(), O_CREAT | O_EXCL | O_WRONLY, 0666);
    if (fd < 0) return nullptr;
    FILE *f = fdopen(fd, "wb");
    if (f == nullptr) close(fd);
#endif
    return f;
}

bool injected_failure(int point) {
#if defined(PVZ2_EVENT_LOG_TESTING)
    int expected = point;
    return g_test_failure.compare_exchange_strong(expected, 0, std::memory_order_relaxed);
#else
    (void)point;
    return false;
#endif
}

unsigned long current_tid() {
#ifdef _WIN32
    return (unsigned long)GetCurrentThreadId();
#else
    return (unsigned long)syscall(SYS_gettid);
#endif
}

unsigned long current_pid() {
#ifdef _WIN32
    return (unsigned long)GetCurrentProcessId();
#else
    return (unsigned long)getpid();
#endif
}

bool ieq(const char *a, const char *b) {
    if (a == nullptr || b == nullptr) return false;
    while (*a != '\0' && *b != '\0') {
        char ca = *a++, cb = *b++;
        if (ca >= 'a' && ca <= 'z') ca = (char)(ca - 'a' + 'A');
        if (cb >= 'a' && cb <= 'z') cb = (char)(cb - 'a' + 'A');
        if (ca != cb) return false;
    }
    return *a == '\0' && *b == '\0';
}

void sanitize(char *s) {
    for (; *s != '\0'; ++s) {
        const unsigned char c = (unsigned char)*s;
        if (c == '\n' || c == '\r' || c == '\t' || c < 0x20) *s = ' ';
    }
}

void format_wall(std::uint64_t ns, char *out, std::size_t cap) {
    const std::time_t secs = (std::time_t)(ns / 1000000000ull);
    const unsigned long frac = (unsigned long)(ns % 1000000000ull);
    struct tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &secs);
#else
    gmtime_r(&secs, &tm);
#endif
    char base[32];
    if (std::strftime(base, sizeof(base), "%Y-%m-%dT%H:%M:%S", &tm) == 0) {
        std::snprintf(base, sizeof(base), "%lld", (long long)secs);
    }
    std::snprintf(out, cap, "%s.%09luZ", base, frac);
}

std::string jsonl_path_for(const std::string &log_path) {
    std::string p = log_path;
    const std::size_t slash = p.find_last_of("/\\");
    const std::size_t dot = p.find_last_of('.');
    if (dot != std::string::npos && (slash == std::string::npos || dot > slash))
        p.replace(dot, std::string::npos, ".jsonl");
    else
        p += ".jsonl";
    return p;
}

std::string escape_json(const char *s) {
    std::string out;
    if (s == nullptr) return out;
    for (const char *p = s; *p != '\0'; ++p) {
        const unsigned char c = (unsigned char)*p;
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", (unsigned)c);
                    out += buf;
                } else {
                    out.push_back((char)c);
                }
                break;
        }
    }
    return out;
}

std::string session_path_for(const std::string &path, std::uint32_t session_id) {
    std::string stem = path;
    const std::size_t slash = stem.find_last_of("/\\");
    const std::size_t dot = stem.find_last_of('.');
    std::string extension;
    if (dot != std::string::npos && (slash == std::string::npos || dot > slash)) {
        extension = stem.substr(dot);
        stem.resize(dot);
    }
    char suffix[24];
    std::snprintf(suffix, sizeof(suffix), "_%08x", static_cast<unsigned>(session_id));
    stem += suffix;
    stem += extension;
    return stem;
}

std::string segment_path_for(const std::string &base_path, unsigned long long index) {
    std::string stem = base_path;
    const std::size_t slash = stem.find_last_of("/\\");
    const std::size_t dot = stem.find_last_of('.');
    std::string extension = ".log";
    if (dot != std::string::npos && (slash == std::string::npos || dot > slash)) {
        extension = stem.substr(dot);
        stem.resize(dot);
    }
    char tail[64];
    std::snprintf(tail, sizeof(tail), ".part-%03llu%s",
                  static_cast<unsigned long long>(index), extension.c_str());
    stem += tail;
    return stem;
}

std::uint32_t make_session_id_seed(std::uint64_t wall, std::uint64_t mono,
                                   std::uint32_t pid) {
    std::uint32_t sid = static_cast<std::uint32_t>(wall >> 12) ^
                        static_cast<std::uint32_t>(wall) ^ (pid << 16) ^
                        static_cast<std::uint32_t>(mono);
    return sid != 0 ? sid : (0x5E551000u | (pid & 0xFFFu));
}

bool open_session_file_locked(const char *requested_path, std::uint32_t seed) {
    for (unsigned attempt = 0; attempt < 4096; ++attempt) {
        const std::uint32_t sid = seed + attempt * 0x9E3779B9u;
        if (sid == 0) continue;
        std::string candidate = session_path_for(requested_path, sid);
        FILE *f = open_exclusive(candidate);
        if (f == nullptr) {
            if (errno == EEXIST) continue;
            return false;
        }
        g_session_id = sid;
        g_base_path = candidate;
        g_path = candidate;
        g_file = f;
        g_jsonl_path = jsonl_path_for(candidate);
        g_jsonl = open_exclusive(g_jsonl_path);
        if (g_jsonl != nullptr)
            std::setvbuf(g_jsonl, g_jsonl_io_buffer, _IOFBF, sizeof(g_jsonl_io_buffer));
        return true;
    }
    errno = EEXIST;
    return false;
}

const char *mode_name(int mode) {
    switch (mode) {
        case PVZ2_EVENT_LOG_NORMAL: return "normal";
        case PVZ2_EVENT_LOG_DEEP: return "deep";
        case PVZ2_EVENT_LOG_SPECIALIZED: return "specialized";
        case PVZ2_EVENT_LOG_DISCOVERY: return "discovery";
        case PVZ2_EVENT_LOG_FORENSIC: return "forensic";
        default: return "detailed";
    }
}

void parse_list(CategoryList *dst, const char *text) {
    dst->count = 0;
    if (text == nullptr) return;
    const char *p = text;
    while (*p != '\0' && dst->count < kListMax) {
        while (*p == ',' || *p == ';' || *p == ' ' || *p == '\t') ++p;
        const char *begin = p;
        while (*p != '\0' && *p != ',' && *p != ';' && *p != ' ' && *p != '\t') ++p;
        const std::size_t len = (std::size_t)(p - begin);
        if (len == 0) continue;
        const std::size_t n = len < (std::size_t)kListName - 1 ? len : (std::size_t)kListName - 1;
        for (std::size_t i = 0; i < n; ++i) {
            char c = begin[i];
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            dst->name[dst->count][i] = c;
        }
        dst->name[dst->count][n] = '\0';
        ++dst->count;
    }
}

bool list_contains(const CategoryList &list, const char *cat) {
    for (int i = 0; i < list.count; ++i)
        if (ieq(list.name[i], cat)) return true;
    return false;
}

/* Level 1: important host/system events (normal mode).
 * Level 2: high-volume observation (detailed mode).
 * Level 3: per-import traces and very deep data (deep mode). */
int category_level(const char *cat) {
    static const char *const kLevel1[] = {"SESSION", "WINDOW", "WORLDKEYS", "SAVE", "STORE",
                                          "PROGRESS", "SCREEN", "HTTP", "SNAPSHOT", "MOD",
                                          "CRASH", "ERROR", "GAME", "PROBE", "PERF", "VERIFY",
                                          /* M0.8.59: few lines, and what the player does */
                                          "INPUT", "GUEST"};
    static const char *const kLevel3[] = {"IMPORT", "TRACE"};
    for (const char *name : kLevel1)
        if (ieq(name, cat)) return 1;
    for (const char *name : kLevel3)
        if (ieq(name, cat)) return 3;
    return 2; /* INPUT JAVA GUEST NATIVE FRAME RESOURCE and unknown categories */
}

const char *json_severity(const char *cat, const char *event) {
    if (cat == nullptr) return "info";
    if (ieq(cat, "CRASH")) return "fatal";
    if (ieq(cat, "ERROR")) return "error";
    const char *e = event != nullptr ? event : "";
    if (std::strstr(e, "warn") != nullptr || std::strstr(e, "Warn") != nullptr) return "warning";
    return "info";
}

bool is_domain_category(const char *cat) {
    static const char *const kDomain[] = {"WORLDKEYS", "SAVE", "RESOURCE", "STORE", "PROGRESS",
                                          "SCREEN", "MUMMY", "PLANTS", "ZOMBIES", "ANIM",
                                          "ANIMATION", "GAME", "PERF", "VERIFY"};
    for (const char *name : kDomain)
        if (ieq(name, cat)) return true;
    return false;
}

bool category_allowed_locked(const char *cat) {
    if (ieq(cat, "CRASH")) return true; /* never lose the crash record */
    if (ieq(cat, "LOG")) return true;     /* dedup summaries are always recorded */
    if (g_only.count > 0 && !list_contains(g_only, cat)) return false;
    if (list_contains(g_exclude, cat)) return false;
    const int level = category_level(cat);
    const int mode = g_mode.load(std::memory_order_relaxed);
    if (mode == PVZ2_EVENT_LOG_DEEP) return true;
    if (mode == PVZ2_EVENT_LOG_DISCOVERY) return true; /* observe unknown elements too */
    if (mode == PVZ2_EVENT_LOG_FORENSIC) return true;  /* intensive capture; never drop */
    if (mode == PVZ2_EVENT_LOG_SPECIALIZED)
        return level <= 1 || (level == 2 && (is_domain_category(cat) || ieq(cat, "RESOURCE")));
    if (mode == PVZ2_EVENT_LOG_NORMAL) return level <= 1;
    return level <= 2; /* DETAILED */
}

void append_header(std::string *out, bool rotated, const char *reason) {
    out->append("# PvZ2 PC Native event log (log.log)\n"
                "# columns: UTC wall clock (ns) | seconds since open | frame | thread id | CATEGORY | event : details\n"
                "# categories: SESSION WINDOW INPUT NATIVE JAVA GUEST IMPORT FRAME WORLDKEYS HTTP SNAPSHOT MOD CRASH SAVE RESOURCE STORE PROGRESS SCREEN ERROR MUMMY PLANTS ZOMBIES ANIM ANIMATION GAME PROBE PERF VERIFY\n");
    char stamp[48];
    format_wall(g_start_wall_ns, stamp, sizeof(stamp));
    char line[512];
    std::snprintf(line, sizeof(line),
                  "# session: id=%08x format=%d mode=%s max_bytes=%llu started=%s pid=%lu%s%s\n",
                  (unsigned)g_session_id, PVZ2_EVENT_LOG_FORMAT, mode_name(g_mode.load()),
                  g_max_bytes, stamp, current_pid(), rotated ? " rotated=" : "",
                  rotated ? (reason != nullptr ? reason : "size") : "");
    out->append(line);
    std::snprintf(line, sizeof(line), "# options: only=%d exclude=%d\n", g_only.count, g_exclude.count);
    out->append(line);
    if (!g_identity_engine.empty() || !g_identity_exe.empty() || !g_identity_version.empty() ||
        !g_identity_so.empty()) {
        char id[1024];
        std::snprintf(id, sizeof(id), "# identity: engine=\"%s\" exe=\"%s\" version=\"%s\" so=\"%s\"",
                      g_identity_engine.c_str(), g_identity_exe.c_str(), g_identity_version.c_str(),
                      g_identity_so.c_str());
        sanitize(id); /* the trailing newline is appended after sanitizing */
        out->append(id);
        out->append("\n");
    }
    out->append("# details: every event starts with seq=<n> and, inside a correlation scope, cid=<n>\n");
}

bool write_header_locked(bool rotated, const char *reason) {
    if (g_file == nullptr) return false;
    std::string header;
    header.reserve(1400);
    append_header(&header, rotated, reason);
    g_hash.reset(); /* M0.8.62: the seal covers this file from its header */
    const std::size_t n = std::fwrite(header.data(), 1, header.size(), g_file);
    if (n > 0) g_hash.update(header.data(), n);
    g_file_bytes += n;
    g_footer_written = false;
    if (n != header.size()) ++g_write_errors;
    if (g_jsonl != nullptr) {
        char stamp[48];
        format_wall(g_start_wall_ns, stamp, sizeof(stamp));
        std::string jline;
        jline += "{\"schema_version\":1,\"event_id\":\"session:open\",\"ts_utc\":\"";
        jline += escape_json(stamp);
        jline += "\",\"mono_s\":0.0,\"seq\":0,\"session_id\":\"";
        char sid[16];
        std::snprintf(sid, sizeof(sid), "%08x", (unsigned)g_session_id);
        jline += sid;
        jline += "\",\"thread_id\":null,\"frame\":0,\"category\":\"SESSION\",\"event\":\"session_open\",\"severity\":\"info\",\"game_version\":null,\"adapter_id\":null,\"compatibility\":null,\"details\":\"\",\"fields\":{\"engine\":\"";
        jline += escape_json(g_identity_engine.c_str());
        jline += "\",\"exe\":\"";
        jline += escape_json(g_identity_exe.c_str());
        jline += "\",\"version\":\"";
        jline += escape_json(g_identity_version.c_str());
        jline += "\",\"so\":\"";
        jline += escape_json(g_identity_so.c_str());
        jline += "\",\"format\":";
        jline += std::to_string(PVZ2_EVENT_LOG_FORMAT);
        jline += ",\"mode\":\"";
        jline += mode_name(g_mode.load(std::memory_order_relaxed));
        jline += "\",\"max_bytes\":";
        jline += std::to_string(g_max_bytes);
        jline += "},\"unknown\":{}}\n";
        const std::size_t w = std::fwrite(jline.data(), 1, jline.size(), g_jsonl);
        if (w != jline.size()) ++g_write_errors;
    }
    return n == header.size();
}

void footer_locked(const char *reason);

bool flush_file_locked(FILE *file, bool account_pending_events) {
    if (file == nullptr) return true;
    if (file == g_file && g_jsonl != nullptr) std::fflush(g_jsonl);
    if (std::fflush(file) == 0) {
        if (account_pending_events) g_pending_events = 0;
        return true;
    }
    ++g_write_errors;
    if (account_pending_events && g_pending_events != 0) {
        g_lost_events += g_pending_events;
        g_pending_events = 0;
    }
    std::clearerr(file);
    return false;
}

bool rotate_locked(const char *reason) {
    if (g_file == nullptr) return false;
    FILE *next = nullptr;
    std::string next_path;
    for (unsigned attempt = 0; attempt < 4096; ++attempt) {
        const unsigned long long index = g_rotation_index + 1;
        next_path = segment_path_for(g_base_path, index);
        if (injected_failure(3)) {
            errno = EIO;
            break;
        }
        next = open_exclusive(next_path);
        if (next != nullptr) {
            g_rotation_index = index;
            break;
        }
        if (errno != EEXIST) break;
        g_rotation_index = index;
    }
    if (next == nullptr) {
        ++g_write_errors;
        return false;
    }

    /* Reserve the next file before sealing the current one. A failed rotation
     * therefore leaves the active log writable and never replaces an older part. */
    g_rotating = true;
    footer_locked(reason != nullptr ? reason : "size");
    flush_file_locked(g_file, true);
    if (std::fclose(g_file) != 0) ++g_write_errors;
    if (g_jsonl != nullptr) {
        std::fflush(g_jsonl);
        if (std::fclose(g_jsonl) != 0) ++g_write_errors;
        g_jsonl = nullptr;
    }
    g_file = next;
    g_path = next_path;
    g_jsonl_path = jsonl_path_for(next_path);
    g_jsonl = open_exclusive(g_jsonl_path);
    if (g_jsonl != nullptr)
        std::setvbuf(g_jsonl, g_jsonl_io_buffer, _IOFBF, sizeof(g_jsonl_io_buffer));
    g_rotating = false;
    std::setvbuf(g_file, g_io_buffer, _IOFBF, sizeof(g_io_buffer));
    g_file_bytes = 0;
    ++g_rotations;
    if (!write_header_locked(true, reason)) {
        flush_file_locked(g_file, false);
        return false;
    }
    flush_file_locked(g_file, false);
    return true;
}

void footer_locked(const char *reason) {
    if (g_file == nullptr || g_footer_written) return;
    const bool was_rotating = g_rotating;
    g_rotating = true;
    flush_repeat_locked();
    const std::uint64_t now = mono_ns();
    const std::uint64_t elapsed = now >= g_mono_start_ns ? now - g_mono_start_ns : 0;
    const double elapsed_s = (double)elapsed / 1e9;
    const double cost_ms = (double)g_cost_ns / 1e6;
    const double cost_pct = (elapsed > 0) ? ((double)g_cost_ns * 100.0) / (double)elapsed : 0.0;
    char digest[65];
    g_hash.hexdigest(digest, sizeof(digest)); /* hash of everything before this line */
    char line[640];
    const int n = std::snprintf(
        line, sizeof(line),
        "# end: reason=%s session=%08x elapsed_s=%.6f events=%llu filtered=%llu bytes=%llu "
        "rotations=%llu write_errors=%llu lost_events=%llu snapshot_errors=%llu "
        "cost_ms=%.3f cost_pct=%.4f sha256=%s\n",
        reason != nullptr ? reason : "exit", (unsigned)g_session_id, elapsed_s, g_events, g_filtered,
        g_bytes_total, g_rotations, g_write_errors, g_lost_events, g_snapshot_errors, cost_ms,
        cost_pct, digest);
    if (n > 0) {
        const std::size_t len = (std::size_t)n < sizeof(line) ? (std::size_t)n : sizeof(line) - 1;
        const std::size_t wrote = std::fwrite(line, 1, len, g_file);
        if (wrote != len) ++g_write_errors;
        g_file_bytes += wrote;
    }
    if (g_jsonl != nullptr) {
        char jfoot[1024];
        const int jn = std::snprintf(jfoot, sizeof(jfoot),
            "{\"schema_version\":1,\"event_id\":\"session:end\",\"ts_utc\":\"\",\"mono_s\":%.6f,\"seq\":%llu,\"session_id\":\"%08x\",\"thread_id\":null,\"frame\":%u,\"category\":\"SESSION\",\"event\":\"session_end\",\"severity\":\"info\",\"details\":\"reason=%s\",\"fields\":{\"events\":%llu,\"filtered\":%llu,\"bytes\":%llu,\"rotations\":%llu,\"write_errors\":%llu,\"lost_events\":%llu},\"unknown\":{}}\n",
            (double)(now >= g_mono_start_ns ? now - g_mono_start_ns : 0) / 1e9,
            (unsigned long long)g_events, (unsigned)g_session_id,
            g_frame.load(std::memory_order_relaxed),
            reason != nullptr ? reason : "exit",
            (unsigned long long)g_events, (unsigned long long)g_filtered,
            (unsigned long long)g_bytes_total, (unsigned long long)g_rotations,
            (unsigned long long)g_write_errors, (unsigned long long)g_lost_events);
        if (jn > 0) {
            const std::size_t jlen = (std::size_t)jn < sizeof(jfoot) ? (std::size_t)jn : sizeof(jfoot) - 1;
            std::fwrite(jfoot, 1, jlen, g_jsonl);
        }
    }
    flush_file_locked(g_file, true);
    g_lines_since_flush = 0;
    g_last_flush_ns = now;
    g_footer_written = true;
    g_rotating = was_rotating;
}

void write_raw_locked(const char *category, const char *event, const char *details) {
    if (g_file == nullptr) return;
    const std::uint64_t t0 = mono_ns();
    char cat[40], ev[80];
    std::snprintf(cat, sizeof(cat), "%s", category != nullptr ? category : "EVENT");
    std::snprintf(ev, sizeof(ev), "%s", event != nullptr ? event : "event");
    sanitize(cat);
    sanitize(ev);
    const std::uint64_t seq = ++g_events;
    const std::uint64_t wall = realtime_ns();
    const std::uint64_t elapsed = t0 >= g_mono_start_ns ? t0 - g_mono_start_ns : 0;
    char stamp[48];
    format_wall(wall, stamp, sizeof(stamp));

    char clean[kMaxClean];
    std::snprintf(clean, sizeof(clean), "%s", details != nullptr ? details : "");
    sanitize(clean);

    char pref[96];
    const std::uint32_t cid = t_cid;
    if (cid != 0) {
        std::snprintf(pref, sizeof(pref), "seq=%llu cid=%u ", (unsigned long long)seq, (unsigned)cid);
    } else {
        std::snprintf(pref, sizeof(pref), "seq=%llu ", (unsigned long long)seq);
    }

    char line[kMaxLine];
    const int n = std::snprintf(line, sizeof(line), "%s +%llu.%09llus f=%u t=%lu %s %s : %s%s\n",
                                stamp, (unsigned long long)(elapsed / 1000000000ull),
                                (unsigned long long)(elapsed % 1000000000ull),
                                g_frame.load(std::memory_order_relaxed), current_tid(), cat, ev, pref,
                                clean);
    if (n <= 0) return;
    std::size_t len = (std::size_t)n < sizeof(line) ? (std::size_t)n : sizeof(line) - 1;

    g_recent.push_back(std::string(line, len));
    if (g_recent.size() > kRecentLimit) g_recent.pop_front();
    if (!g_rotating && g_max_bytes > 0 && g_file_bytes > 0 &&
        g_file_bytes + len > g_max_bytes)
        rotate_locked("size");
    if (g_file == nullptr) {
        ++g_lost_events;
        return;
    }
    const std::size_t wrote = injected_failure(2) ? 0 : std::fwrite(line, 1, len, g_file);
    if (wrote > 0) g_hash.update(line, wrote);
    if (wrote != len) {
        ++g_write_errors;
        ++g_lost_events;
    } else {
        ++g_pending_events;
    }
    g_file_bytes += len;
    g_bytes_total += len;
    ++g_lines_since_flush;

    if (g_jsonl != nullptr) {
        std::string jline;
        jline += "{\"schema_version\":1,\"event_id\":\"seq:";
        jline += std::to_string((unsigned long long)seq);
        jline += "\",\"ts_utc\":\"";
        jline += escape_json(stamp);
        jline += "\",\"mono_s\":";
        char monobuf[32];
        std::snprintf(monobuf, sizeof(monobuf), "%.9f", (double)elapsed / 1e9);
        jline += monobuf;
        jline += ",\"seq\":";
        jline += std::to_string((unsigned long long)seq);
        jline += ",\"session_id\":\"";
        char sid[16];
        std::snprintf(sid, sizeof(sid), "%08x", (unsigned)g_session_id);
        jline += sid;
        jline += "\",\"thread_id\":";
        jline += std::to_string((unsigned long)current_tid());
        jline += ",\"frame\":";
        jline += std::to_string((unsigned)g_frame.load(std::memory_order_relaxed));
        jline += ",\"category\":\"";
        jline += escape_json(cat);
        jline += "\",\"event\":\"";
        jline += escape_json(ev);
        jline += "\",\"severity\":\"";
        jline += json_severity(cat, ev);
        jline += "\",\"details\":\"";
        jline += escape_json(clean);
        jline += "\",\"fields\":{},\"unknown\":{\"cid\":";
        if (cid != 0) jline += std::to_string((unsigned)cid);
        else jline += "null";
        jline += "}}\n";
        std::fwrite(jline.data(), 1, jline.size(), g_jsonl);
    }

    const std::uint64_t now = mono_ns();
    if (ieq(cat, "CRASH") || ieq(cat, "ERROR") || ieq(cat, "SESSION") ||
        g_lines_since_flush >= 256 || now - g_last_flush_ns >= 200000000ull) {
        flush_file_locked(g_file, true);
        g_lines_since_flush = 0;
        g_last_flush_ns = now;
    }
    g_cost_ns += now >= t0 ? now - t0 : 0;
}

void flush_repeat_locked() {
    if (g_repeat_count > 0) {
        char summary[256];
        std::snprintf(summary, sizeof(summary), "previous event repeated %llu times", g_repeat_count);
        write_raw_locked("LOG", "repeat", summary);
        g_repeat_count = 0;
    }
    g_last_sig.clear();
}

void write_event_locked(const char *category, const char *event, const char *details) {
    char cat[40], ev[80];
    std::snprintf(cat, sizeof(cat), "%s", category != nullptr ? category : "EVENT");
    std::snprintf(ev, sizeof(ev), "%s", event != nullptr ? event : "event");
    sanitize(cat);
    sanitize(ev);

    char clean[kMaxClean];
    std::snprintf(clean, sizeof(clean), "%s", details != nullptr ? details : "");
    sanitize(clean);

    if (!category_allowed_locked(cat)) {
        ++g_filtered;
        return;
    }

    const int mode = g_mode.load(std::memory_order_relaxed);
    const bool dedup = (mode != PVZ2_EVENT_LOG_FORENSIC) && !ieq(cat, "CRASH");

    if (!dedup) {
        flush_repeat_locked();
        write_raw_locked(category, event, details);
        return;
    }

    std::string sig = std::string(cat) + "\x1f" + ev + "\x1f" + clean;
    if (!g_last_sig.empty() && sig == g_last_sig) {
        ++g_repeat_count;
        /* Every 4096th repeat, show it is still going without printing each one. */
        if ((g_repeat_count & 0xFFF) == 0) {
            char flood[256];
            std::snprintf(flood, sizeof(flood), "last event still repeating (%llu times): %s/%s",
                          g_repeat_count, cat, ev);
            write_raw_locked("LOG", "repeat_flood", flood);
        }
        return;
    }

    if (g_repeat_count > 0) {
        char summary[256];
        std::snprintf(summary, sizeof(summary), "previous event repeated %llu times", g_repeat_count);
        write_raw_locked("LOG", "repeat", summary);
        g_repeat_count = 0;
    }
    g_last_sig = sig;
    write_raw_locked(category, event, details);
}

void write_printf_locked(const char *category, const char *event, const char *fmt, va_list ap) {
    char details[1536];
    details[0] = '\0';
    if (fmt != nullptr) std::vsnprintf(details, sizeof(details), fmt, ap);
    details[sizeof(details) - 1] = '\0';
    write_event_locked(category, event, details);
}

}  // namespace

extern "C" void pvz2_event_log_set_options(int mode, const char *categories, const char *exclude,
                                           unsigned long long max_bytes) {
    std::lock_guard<std::mutex> lk(g_lock);
    if (mode < PVZ2_EVENT_LOG_NORMAL || mode > PVZ2_EVENT_LOG_FORENSIC)
        mode = PVZ2_EVENT_LOG_DETAILED;
    g_mode.store(mode, std::memory_order_relaxed);
    parse_list(&g_only, categories);
    parse_list(&g_exclude, exclude);
    g_max_bytes = max_bytes;
}

extern "C" void pvz2_event_log_open(const char *path) {
    std::lock_guard<std::mutex> lk(g_lock);
    if (g_file != nullptr) {
        footer_locked("reopen");
        flush_file_locked(g_file, true);
        if (std::fclose(g_file) != 0) ++g_write_errors;
        g_file = nullptr;
    }
    if (g_jsonl != nullptr) {
        std::fflush(g_jsonl);
        if (std::fclose(g_jsonl) != 0) ++g_write_errors;
        g_jsonl = nullptr;
    }
    g_open.store(false, std::memory_order_relaxed);
    g_open_failed.store(false, std::memory_order_relaxed);
    g_base_path.clear();
    g_path.clear();
    g_jsonl_path.clear();
    g_rotation_index = 0;
    g_rotating = false;
    g_start_wall_ns = realtime_ns();
    g_mono_start_ns = mono_ns();
    g_last_flush_ns = g_mono_start_ns;
    const std::uint32_t pid = (std::uint32_t)current_pid();
    const std::uint32_t sid = make_session_id_seed(g_start_wall_ns, g_mono_start_ns, pid);
    g_file_bytes = 0;
    g_lines_since_flush = 0;
    g_events = 0;
    g_filtered = 0;
    g_bytes_total = 0;
    g_rotations = 0;
    g_rotation_index = 0;
    g_write_errors = 0;
    g_lost_events = 0;
    g_snapshot_errors = 0;
    g_pending_events = 0;
    g_cost_ns = 0;
    g_next_cid = 0;
    g_footer_written = false;
    g_last_sig.clear();
    g_repeat_count = 0;
    g_recent.clear();

    if (path == nullptr || path[0] == '\0' ||
        injected_failure(1) || !open_session_file_locked(path, sid)) {
        ++g_write_errors;
        g_open_failed.store(true, std::memory_order_relaxed);
        return;
    }
    std::setvbuf(g_file, g_io_buffer, _IOFBF, sizeof(g_io_buffer));
    if (!write_header_locked(false, nullptr) || !flush_file_locked(g_file, false)) {
        if (std::fclose(g_file) != 0) ++g_write_errors;
        g_file = nullptr;
        if (g_jsonl != nullptr) {
            std::fflush(g_jsonl);
            if (std::fclose(g_jsonl) != 0) ++g_write_errors;
            g_jsonl = nullptr;
        }
        g_open_failed.store(true, std::memory_order_relaxed);
        return;
    }
    g_open.store(true);
}

extern "C" void pvz2_event_log_identity(const char *engine, const char *exe, const char *version,
                                        const char *so) {
    std::lock_guard<std::mutex> lk(g_lock);
    if (engine != nullptr) g_identity_engine = engine;
    if (exe != nullptr) g_identity_exe = exe;
    if (version != nullptr) g_identity_version = version;
    if (so != nullptr) g_identity_so = so;
    if (g_file == nullptr) return;
    char stamp[48];
    format_wall(realtime_ns(), stamp, sizeof(stamp));
    char line[1200];
    std::snprintf(line, sizeof(line),
                  "# identity: at=%s engine=\"%s\" exe=\"%s\" version=\"%s\" so=\"%s\"", stamp,
                  g_identity_engine.c_str(), g_identity_exe.c_str(), g_identity_version.c_str(),
                  g_identity_so.c_str());
    sanitize(line); /* keep the comment on one line; newline is added below */
    std::string out(line);
    out.push_back('\n');
    const std::size_t wrote = std::fwrite(out.data(), 1, out.size(), g_file);
    if (wrote > 0) g_hash.update(out.data(), wrote);
    g_file_bytes += wrote;
    if (wrote != out.size()) ++g_write_errors;
    if (g_jsonl != nullptr) {
        std::string jline = "{\"schema_version\":1,\"event_id\":\"identity\",\"ts_utc\":\"";
        jline += escape_json(stamp);
        jline += "\",\"mono_s\":0.0,\"seq\":0,\"session_id\":\"";
        char sid[16];
        std::snprintf(sid, sizeof(sid), "%08x", (unsigned)g_session_id);
        jline += sid;
        jline += "\",\"thread_id\":null,\"frame\":0,\"category\":\"SESSION\",\"event\":\"identity\",\"severity\":\"info\",\"details\":\"\",\"fields\":{\"engine\":\"";
        jline += escape_json(g_identity_engine.c_str());
        jline += "\",\"exe\":\"";
        jline += escape_json(g_identity_exe.c_str());
        jline += "\",\"version\":\"";
        jline += escape_json(g_identity_version.c_str());
        jline += "\",\"so\":\"";
        jline += escape_json(g_identity_so.c_str());
        jline += "\"},\"unknown\":{}}\n";
        std::fwrite(jline.data(), 1, jline.size(), g_jsonl);
    }
    flush_file_locked(g_file, false);
}

extern "C" void pvz2_event_log_footer(const char *reason) {
    std::lock_guard<std::mutex> lk(g_lock);
    if (!g_open.load(std::memory_order_relaxed)) return;
    footer_locked(reason != nullptr ? reason : "exit");
}

extern "C" void pvz2_event_log_close(void) {
    std::lock_guard<std::mutex> lk(g_lock);
    if (g_file != nullptr) {
        footer_locked("close");
        flush_file_locked(g_file, true);
        if (injected_failure(5)) {
            ++g_write_errors;
            if (g_pending_events != 0) {
                g_lost_events += g_pending_events;
                g_pending_events = 0;
            }
        }
        if (std::fclose(g_file) != 0) ++g_write_errors;
        g_file = nullptr;
    }
    if (g_jsonl != nullptr) {
        std::fflush(g_jsonl);
        if (std::fclose(g_jsonl) != 0) ++g_write_errors;
        g_jsonl = nullptr;
    }
    g_open.store(false);
    g_open_failed.store(false);
}

extern "C" void pvz2_event_log_flush(void) {
    std::lock_guard<std::mutex> lk(g_lock);
    if (g_file != nullptr) {
        flush_file_locked(g_file, true);
        g_lines_since_flush = 0;
        g_last_flush_ns = mono_ns();
    }
}

extern "C" int pvz2_event_log_enabled(void) {
    return g_open.load(std::memory_order_relaxed) ? 1 : 0;
}

extern "C" int pvz2_event_log_mode(void) {
    return g_mode.load(std::memory_order_relaxed);
}

extern "C" void pvz2_event_log_get_stats(pvz2_event_log_stats *out) {
    if (out == nullptr) return;
    std::lock_guard<std::mutex> lk(g_lock);
    out->write_errors = g_write_errors;
    out->lost_events = g_lost_events;
    out->snapshot_errors = g_snapshot_errors;
    out->rotations = g_rotations;
}

#if defined(PVZ2_EVENT_LOG_TESTING)
extern "C" void pvz2_event_log_test_fail_next(int operation) {
    g_test_failure.store(operation, std::memory_order_relaxed);
}
#endif

extern "C" void pvz2_event_log_path(char *out, size_t cap) {
    if (out == nullptr || cap == 0) return;
    out[0] = '\0';
    std::lock_guard<std::mutex> lk(g_lock);
    if (!g_path.empty())
        std::snprintf(out, cap, "%s", g_path.c_str());
}

extern "C" void pvz2_event_log_snapshot(const char *path) {
    std::lock_guard<std::mutex> lk(g_lock);
    if (path == nullptr || path[0] == '\0' || injected_failure(4)) {
        ++g_snapshot_errors;
        return;
    }
    FILE *f = open_exclusive(path);
    if (f == nullptr) {
        ++g_snapshot_errors;
        return;
    }
    char header[256];
    std::snprintf(header, sizeof(header),
                  "# PvZ2 PC Native recent-event snapshot\n"
                  "# session=%08x events=%zu\n",
                  (unsigned)g_session_id, g_recent.size());
    bool ok = std::fwrite(header, 1, std::strlen(header), f) == std::strlen(header);
    for (const std::string &line : g_recent)
        if (std::fwrite(line.data(), 1, line.size(), f) != line.size()) ok = false;
    if (std::fflush(f) != 0) ok = false;
    if (std::fclose(f) != 0) ok = false;
    if (!ok) ++g_snapshot_errors;
}

extern "C" void pvz2_event_log_set_frame(unsigned frame) {
    g_frame.store(frame, std::memory_order_relaxed);
}

extern "C" uint32_t pvz2_event_log_session_id(void) {
    std::lock_guard<std::mutex> lk(g_lock);
    return g_session_id;
}

extern "C" void pvz2_event_log_write(const char *category, const char *event, const char *details) {
    if (!g_open.load(std::memory_order_relaxed)) {
        if (g_open_failed.load(std::memory_order_relaxed)) {
            std::lock_guard<std::mutex> lk(g_lock);
            ++g_lost_events;
        }
        return;
    }
    std::lock_guard<std::mutex> lk(g_lock);
    if (!g_open.load(std::memory_order_relaxed)) return;
    write_event_locked(category, event, details);
}

extern "C" void pvz2_event_log_printf(const char *category, const char *event, const char *fmt, ...) {
    if (!g_open.load(std::memory_order_relaxed)) {
        if (g_open_failed.load(std::memory_order_relaxed)) {
            std::lock_guard<std::mutex> lk(g_lock);
            ++g_lost_events;
        }
        return;
    }
    char details[1536];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(details, sizeof(details), fmt != nullptr ? fmt : "", ap);
    va_end(ap);
    details[sizeof(details) - 1] = '\0';
    std::lock_guard<std::mutex> lk(g_lock);
    if (!g_open.load(std::memory_order_relaxed)) return;
    write_event_locked(category, event, details);
}

extern "C" uint32_t pvz2_event_log_begin(const char *category, const char *event, const char *fmt, ...) {
    if (!g_open.load(std::memory_order_relaxed)) return 0;
    char details[1536];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(details, sizeof(details), fmt != nullptr ? fmt : "", ap);
    va_end(ap);
    details[sizeof(details) - 1] = '\0';
    std::lock_guard<std::mutex> lk(g_lock);
    if (!g_open.load(std::memory_order_relaxed)) return 0;
    if (t_cid == 0) {
        g_next_cid++;
        if (g_next_cid == 0) g_next_cid = 1;
        t_cid = g_next_cid;
    }
    if (t_cid_depth < 8) t_cid_stack[t_cid_depth] = t_cid;
    if (t_cid_depth < 9) ++t_cid_depth;
    write_event_locked(category, event, details);
    return t_cid;
}

extern "C" void pvz2_event_log_end(const char *category, const char *event, const char *fmt, ...) {
    if (!g_open.load(std::memory_order_relaxed)) return;
    char details[1536];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(details, sizeof(details), fmt != nullptr ? fmt : "", ap);
    va_end(ap);
    details[sizeof(details) - 1] = '\0';
    std::lock_guard<std::mutex> lk(g_lock);
    if (!g_open.load(std::memory_order_relaxed)) return;
    write_event_locked(category, event, details);
    if (t_cid_depth > 0) --t_cid_depth;
    t_cid = (t_cid_depth > 0) ? t_cid_stack[t_cid_depth - 1] : 0;
}
