// SPDX-License-Identifier: MIT
/* M0.8.56: version-table entry hooks for World Keys research (8.8.1).
 *
 * Evidence for every address is in REGISTROS DE PROJECTO/REGISTRO_TECNICO_SISTEMAS.md
 * and IMPLEMENTATION_LOG.md (M0.8.54, M0.8.55, M0.8.56). Addresses are ELF VAs
 * of libPVZ2.so 8.8.1 (versionCode 563); the table is ignored for any other
 * build. Names are logical labels used by log_compare.py; addresses that are
 * instruction sites inside a function say so (suffix _ref/_label) instead of
 * pretending to be a function start. */
#include <pvz2native/runtime/guest_trace.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include <pvz2native/diagnostics/event_log.h>

namespace {

enum TraceCategory : unsigned char { CAT_WORLDKEYS = 0, CAT_TRACE = 1 };

struct TraceHook {
    unsigned elf_va;
    const char *name;
    TraceCategory category;
};

/* 8.8.1-row-arm32 only. See the evidence table in REGISTRO_TECNICO_SISTEMAS.md:
 * - WorldMap_WorldKeyBank: RTTI typeinfo 0x1aca9bc, vtable 0x1aca8d0, slots
 *   0x31da10/0x31db70/0x31dcbc/0x31dd24 and trailing entries 0x31dd68,
 *   0x31e224, 0x31e404, 0x31f530, 0x31f564; 0x31d99c is the target of slot 0.
 * - UIWorldMapWorldKeyBank label construction: text 0x19c0770 referenced at
 *   0xf6a650 and 0xf6a8f8.
 * - UseKeyButton label construction: text 0x199a2e0 referenced at 0x9165c0
 *   and 0x916640.
 * - CollectableWorldKey: vtable 0x1b44db0, ctor 0xc55fa4, slot 1 0xc55ff8,
 *   feature-id function 0xc56000 (features 26 and 79), dtor 0xc56024.
 * - GrantWorldKeysSubsystem: vtable 0x1ac43b0 entries 0x26be50, 0x26be78 and
 *   following slots 0x26bea0, 0x26bf90, 0x26c0d8, 0x26c368.
 * - ReceivedWorldKey stat registration at 0x4c9cac; NumWorldKeys references at
 *   0xbe564c, 0xbe6f0c, 0xbe83a8.
 * The boot marker Native_onDrawFrame (0x11b09dc) is category TRACE and is only
 * visible in deep mode; it proves the hook path works at boot. */
const TraceHook kHooks881[] = {
    {0x11b09dc, "Native_onDrawFrame_entry", CAT_TRACE},
    {0x31d99c, "WorldMap_WorldKeyBank_31d99c", CAT_WORLDKEYS},
    {0x31da10, "WorldMap_WorldKeyBank_vt0", CAT_WORLDKEYS},
    {0x31db70, "WorldMap_WorldKeyBank_vt1", CAT_WORLDKEYS},
    {0x31dcbc, "WorldMap_WorldKeyBank_dtor", CAT_WORLDKEYS},
    {0x31dd24, "WorldMap_WorldKeyBank_delete", CAT_WORLDKEYS},
    {0x31dd68, "WorldMap_WorldKeyBank_31dd68", CAT_WORLDKEYS},
    {0x31e224, "WorldMap_WorldKeyBank_31e224", CAT_WORLDKEYS},
    {0x31e404, "WorldMap_WorldKeyBank_31e404", CAT_WORLDKEYS},
    {0x31f530, "WorldMap_WorldKeyBank_31f530", CAT_WORLDKEYS},
    {0x31f564, "WorldMap_WorldKeyBank_31f564", CAT_WORLDKEYS},
    {0xf6a650, "UIWorldMapWorldKeyBank_label_a", CAT_WORLDKEYS},
    {0xf6a8f8, "UIWorldMapWorldKeyBank_label_b", CAT_WORLDKEYS},
    {0x9165c0, "UI_UseKeyButton_label_a", CAT_WORLDKEYS},
    {0x916640, "UI_UseKeyButton_label_b", CAT_WORLDKEYS},
    {0xc55fa4, "CollectableWorldKey_ctor", CAT_WORLDKEYS},
    {0xc55ff8, "CollectableWorldKey_slot1", CAT_WORLDKEYS},
    {0xc56000, "CollectableWorldKey_features", CAT_WORLDKEYS},
    {0xc56024, "CollectableWorldKey_dtor", CAT_WORLDKEYS},
    {0x26be50, "GrantWorldKeysSubsystem_vt0", CAT_WORLDKEYS},
    {0x26be78, "GrantWorldKeysSubsystem_vt1", CAT_WORLDKEYS},
    {0x26bea0, "GrantWorldKeysSubsystem_26bea0", CAT_WORLDKEYS},
    {0x26bf90, "GrantWorldKeysSubsystem_26bf90", CAT_WORLDKEYS},
    {0x26c0d8, "GrantWorldKeysSubsystem_26c0d8", CAT_WORLDKEYS},
    {0x26c368, "GrantWorldKeysSubsystem_26c368", CAT_WORLDKEYS},
    {0x4c9cac, "Stats_ReceivedWorldKey_ref", CAT_WORLDKEYS},
    {0xbe564c, "Stats_NumWorldKeys_ref_a", CAT_WORLDKEYS},
    {0xbe6f0c, "Stats_NumWorldKeys_ref_b", CAT_WORLDKEYS},
    {0xbe83a8, "Stats_NumWorldKeys_ref_c", CAT_WORLDKEYS},
    {0x534ea0, "WorldKeys_count_entry", CAT_WORLDKEYS},
    {0x534ebc, "WorldKeys_count_items", CAT_WORLDKEYS},
    {0x534ee0, "WorldKeys_count_item", CAT_WORLDKEYS},
    {0x534ee8, "WorldKeys_count_item_near", CAT_WORLDKEYS},
    {0x534f10, "WorldKeys_count_value", CAT_WORLDKEYS},
    {0x534f38, "WorldKeys_count_summary", CAT_WORLDKEYS},
    {0x534f44, "WorldKeys_count_feature79", CAT_WORLDKEYS},
    {0x534f4c, "WorldKeys_count_return", CAT_WORLDKEYS},
    {0x52f1c0, "WorldKeys_calc_entry", CAT_WORLDKEYS},
    {0xdb3c84, "WorldKeys_feature79_check", CAT_WORLDKEYS},
};
constexpr unsigned kHookCount = sizeof(kHooks881) / sizeof(kHooks881[0]);
constexpr unsigned kPerHookLimit = 120;

/* --- M0.8.57: game action hooks (category GAME) ----------------------------
 *
 * Each entry is a function of the original game whose argument names the real
 * action. `text_reg` is the register holding that text (see texts[] in
 * pvz2_guest_trace_event). Evidence for every address is in
 * REGISTROS DE PROJECTO/REGISTRO_TECNICO_SISTEMAS.md (section "Log de juego").
 * A build without a table simply has no GAME events. */
/* M0.8.60: text_reg -2 = first decoded text of r0..r3. Mode UNIQUE logs each
 * distinct text+class once per session (resources, data objects, strings that
 * repeat every frame); FOLD logs every call, folding identical neighbours. */
enum HookMode : unsigned char { MODE_FOLD = 0, MODE_UNIQUE = 1 };
constexpr int kRegSound = -1;
constexpr int kRegAny = -2;
struct GameHook {
    unsigned elf_va;
    const char *event; /* event name in log.log, e.g. "sound" */
    int text_reg;      /* 0..3, kRegSound or kRegAny */
    bool object;       /* log the RTTI class of the object in r0 */
    HookMode mode;
};
struct GameTable {
    const char *version_tag; /* substring of sym().version */
    const GameHook *hooks;
    unsigned count;
};
/* Sound requests carry the original event name (Play_Plant, Play_SeedLift,
 * Play_UI_Game_Zombie_Alert, ...), so they describe what really happens in the
 * game. Found from the code that loads "Play_..." strings and confirmed by
 * PVZ2_TRACE_PROBE runs in a real level (T-M0.8.57):
 *   8.8.1: 0x68a600 = audio manager play-by-name (after 0x26091c gets the
 *          manager); 0xc416f8 = object plays a sound (std::string in r1).
 *   13.5.2: 0xd83960 and 0x186abf0, same roles. */
const GameHook kGame881[] = {
    {0x68a600, "sound", kRegSound, false, MODE_FOLD},
    {0xc416f8, "object_sound", kRegSound, true, MODE_FOLD},
};
const GameHook kGame1352[] = {
    {0xd83960, "sound", kRegSound, false, MODE_FOLD},
    {0x186abf0, "object_sound", kRegSound, true, MODE_FOLD},
    /* Mummy Memory (2026-12-17, REGISTRO_TECNICO_SISTEMAS.md section 4): module
     * vtable[7], Zombie vtable[61] and the touch-init function. Names are ours;
     * UNIQUE logs which object class reaches each one, once. */
    {0x953ff8, "mummy_module_vt7", kRegAny, true, MODE_UNIQUE},
    {0xeb375c, "mummy_zombie_vt61", kRegAny, true, MODE_UNIQUE},
    {0xeb7938, "mummy_touch_init", kRegAny, true, MODE_UNIQUE},
};
const GameTable kGameTables[] = {
    {"8.8.1", kGame881, sizeof(kGame881) / sizeof(kGame881[0])},
    {"13.5.2", kGame1352, sizeof(kGame1352) / sizeof(kGame1352[0])},
};

bool looks_like_sound_event(const char *t) {
    static const char *const kPrefixes[] = {"Play_", "Stop_", "Set_", "Pause_", "Resume_",
                                            "Mute_", "Unmute_"};
    for (const char *p : kPrefixes)
        if (std::strncmp(t, p, std::strlen(p)) == 0) return true;
    return false;
}

const char *pick_text(const GameHook &h, const char *const *texts) {
    if (texts == nullptr) return nullptr;
    if (h.text_reg >= 0 && h.text_reg < 4) return texts[h.text_reg];
    for (int i = 0; i < 4; ++i) {
        if (texts[i] == nullptr) continue;
        if (h.text_reg == kRegAny || looks_like_sound_event(texts[i])) return texts[i];
    }
    return nullptr;
}

/* M0.8.60: active GAME hooks = built-in table for this build + lines from
 * trace_hooks.txt (next to pvz2native.exe, or the file named by
 * PVZ2_TRACE_HOOKS). Line format, '#' starts a comment:
 *   <version> <hex va> <event> <reg: 0-3|any|sound> <fold|unique> [object]
 * e.g. "8.8.1 0x68a600 sound sound fold". Lets new functions of the original
 * game be logged without rebuilding. Malformed lines are reported, not guessed. */
std::vector<GameHook> g_game_hooks;
std::vector<std::unique_ptr<std::string>> g_game_names;

std::string exe_directory() {
#ifdef _WIN32
    char buf[1024];
    const unsigned long n = GetModuleFileNameA(nullptr, buf, sizeof(buf));
    if (n == 0 || n >= sizeof(buf)) return std::string();
    std::string s(buf, n);
    const std::size_t slash = s.find_last_of("\\/");
    return slash == std::string::npos ? std::string() : s.substr(0, slash + 1);
#else
    return std::string();
#endif
}

void load_hook_file(const char *version) {
    std::string path;
    if (const char *env = std::getenv("PVZ2_TRACE_HOOKS")) path = env;
    else path = exe_directory() + "trace_hooks.txt";
    FILE *f = std::fopen(path.c_str(), "r");
    if (f == nullptr) return;
    char line[512];
    unsigned lineno = 0, added = 0, bad = 0;
    while (std::fgets(line, sizeof(line), f) != nullptr) {
        ++lineno;
        if (char *hash = std::strchr(line, '#')) *hash = '\0';
        char ver[64], va[32], ev[64], reg[16], mode[16], obj[16];
        obj[0] = '\0';
        const int n = std::sscanf(line, "%63s %31s %63s %15s %15s %15s", ver, va, ev, reg, mode, obj);
        if (n <= 0) continue;
        if (n < 5) {
            ++bad;
            pvz2_event_log_printf("SESSION", "trace_hooks_bad_line", "file=\"%s\" line=%u",
                                  path.c_str(), lineno);
            continue;
        }
        if (version == nullptr || std::strstr(version, ver) == nullptr) continue;
        char *end = nullptr;
        const unsigned long v = std::strtoul(va, &end, 16);
        int r = 0;
        if (std::strcmp(reg, "any") == 0) r = kRegAny;
        else if (std::strcmp(reg, "sound") == 0) r = kRegSound;
        else if (reg[0] >= '0' && reg[0] <= '3' && reg[1] == '\0') r = reg[0] - '0';
        else r = 99;
        const bool unique = std::strcmp(mode, "unique") == 0;
        if (v == 0 || end == va || r == 99 || (!unique && std::strcmp(mode, "fold") != 0)) {
            ++bad;
            pvz2_event_log_printf("SESSION", "trace_hooks_bad_line", "file=\"%s\" line=%u",
                                  path.c_str(), lineno);
            continue;
        }
        g_game_names.emplace_back(new std::string(ev));
        g_game_hooks.push_back({static_cast<unsigned>(v) & ~1u, g_game_names.back()->c_str(), r,
                                std::strcmp(obj, "object") == 0,
                                unique ? MODE_UNIQUE : MODE_FOLD});
        ++added;
    }
    std::fclose(f);
    pvz2_event_log_printf("SESSION", "trace_hooks_file", "file=\"%s\" added=%u bad=%u",
                          path.c_str(), added, bad);
}

/* UNIQUE mode memory: one set of seen keys, bounded so a runaway hook cannot
 * grow without limit; when full, further new keys are counted, not logged. */
constexpr std::size_t kUniqueCap = 60000;
std::unordered_set<std::string> g_unique_seen;
unsigned g_unique_dropped = 0;

enum : unsigned { TABLE_WK = 0, TABLE_GAME = 1, TABLE_PROBE = 2 };
constexpr unsigned kIdShift = 12; /* id = table << 12 | index */

std::atomic<int> g_enabled{0};
std::atomic<int> g_wk_enabled{0};
std::atomic<unsigned> g_counts[kHookCount];
std::atomic<unsigned> g_total_counts[kHookCount];
std::atomic<unsigned> g_traced_counts[kHookCount];
std::atomic<unsigned> g_deduped_counts[kHookCount];
std::atomic<unsigned> g_limit_dropped_counts[kHookCount];
std::uint32_t g_wk_last[kHookCount];
bool g_wk_seen[kHookCount];
std::vector<unsigned> g_probes;
std::unique_ptr<std::atomic<unsigned>[]> g_probe_counts;
unsigned g_probe_limit = 400;

/* Repeat folding for GAME events: the same event+text in a row becomes one
 * line with times=N when it changes (sounds can fire many times per second). */
std::mutex g_game_lock;
std::string g_game_last;
unsigned g_game_repeat = 0;

void flush_game_repeat_locked() {
    if (g_game_repeat > 0) {
        pvz2_event_log_printf("GAME", "repeat", "times=%u", g_game_repeat);
        g_game_repeat = 0;
    }
}

unsigned find_in(const unsigned va, const GameHook *hooks, unsigned count) {
    for (unsigned i = 0; i < count; ++i)
        if (hooks[i].elf_va == va) return i;
    return count;
}

void append_regs(char *details, std::size_t cap, int &off, unsigned pc, unsigned lr,
                 const unsigned *regs, int nregs) {
    off += std::snprintf(details + off, cap - (size_t)off,
                         " pc=0x%08x lr=0x%08x r0=0x%08x r1=0x%08x r2=0x%08x r3=0x%08x", pc, lr,
                         regs[0], nregs > 1 ? regs[1] : 0u, nregs > 2 ? regs[2] : 0u,
                         nregs > 3 ? regs[3] : 0u);
}

void append_texts(char *details, std::size_t cap, int &off, const char *const *texts) {
    if (texts == nullptr) return;
    for (int i = 0; i < 4 && off > 0 && off < (int)cap - 16; ++i)
        if (texts[i] != nullptr)
            off += std::snprintf(details + off, cap - (size_t)off, " t%d=\"%s\"", i, texts[i]);
    if (texts[4] != nullptr && off > 0 && off < (int)cap - 16)
        off += std::snprintf(details + off, cap - (size_t)off, " class0=%s", texts[4]);
}

}  // namespace

extern "C" void pvz2_guest_trace_configure(const char *version, int log_enabled, int log_mode) {
    const bool is881 = version != nullptr && std::strstr(version, "8.8.1") != nullptr;
    /* M0.8.60: World Keys hooks in every log mode (each hook logs at most
     * kPerHookLimit times), so normal play records key activity too. */
    (void)log_mode;
    const bool wk = log_enabled && is881;
    g_wk_enabled.store(wk ? 1 : 0, std::memory_order_relaxed);
    for (unsigned i = 0; i < kHookCount; ++i) {
        g_counts[i].store(0, std::memory_order_relaxed);
        g_total_counts[i].store(0, std::memory_order_relaxed);
        g_traced_counts[i].store(0, std::memory_order_relaxed);
        g_deduped_counts[i].store(0, std::memory_order_relaxed);
        g_limit_dropped_counts[i].store(0, std::memory_order_relaxed);
        g_wk_last[i] = 0;
        g_wk_seen[i] = false;
    }

    g_game_hooks.clear();
    g_game_names.clear();
    g_unique_seen.clear();
    g_unique_dropped = 0;
    if (log_enabled && version != nullptr) {
        for (const GameTable &t : kGameTables)
            if (t.count > 0 && std::strstr(version, t.version_tag) != nullptr)
                g_game_hooks.assign(t.hooks, t.hooks + t.count);
        load_hook_file(version);
        if (g_game_hooks.size() >= (1u << kIdShift)) g_game_hooks.resize((1u << kIdShift) - 1);
    }

    g_probes.clear();
    const char *probe = std::getenv("PVZ2_TRACE_PROBE");
    if (log_enabled && probe != nullptr) {
        const char *p = probe;
        while (*p != '\0' && g_probes.size() < 128) {
            char *end = nullptr;
            const unsigned long v = std::strtoul(p, &end, 16);
            if (end == p) {
                ++p;
                continue;
            }
            if (v != 0) g_probes.push_back(static_cast<unsigned>(v) & ~1u);
            p = end;
        }
        if (const char *lim = std::getenv("PVZ2_TRACE_PROBE_LIMIT"))
            g_probe_limit = static_cast<unsigned>(std::strtoul(lim, nullptr, 10));
        g_probe_counts.reset(new std::atomic<unsigned>[g_probes.size() + 1]);
        for (std::size_t i = 0; i <= g_probes.size(); ++i) g_probe_counts[i] = 0;
    }

    const bool any = wk || !g_game_hooks.empty() || !g_probes.empty();
    g_enabled.store(any ? 1 : 0, std::memory_order_relaxed);
    std::printf("pvz2: [trace] hooks: world_keys=%u game=%zu probes=%zu\n", wk ? kHookCount : 0u,
                g_game_hooks.size(), g_probes.size());
    std::fflush(stdout);
    pvz2_event_log_printf("SESSION", "trace_hooks", "world_keys=%u game=%zu probes=%zu",
                          wk ? kHookCount : 0u, g_game_hooks.size(),
                          g_probes.size());
}

extern "C" int pvz2_guest_trace_enabled(void) { return g_enabled.load(std::memory_order_relaxed); }

extern "C" void pvz2_guest_trace_crash_snapshot(pvz2_guest_trace_crash_state *out) {
    if (out == nullptr) return;
    std::memset(out, 0, sizeof(*out));
    out->version = 1;
    out->total_hooks = kHookCount;
    out->captured_hooks = kHookCount < PVZ2_GUEST_TRACE_CRASH_HOOK_CAPACITY
                              ? kHookCount
                              : PVZ2_GUEST_TRACE_CRASH_HOOK_CAPACITY;
    for (unsigned i = 0; i < out->captured_hooks; ++i) {
        const char *name = kHooks881[i].name;
        std::size_t length = 0;
        while (length + 1 < PVZ2_GUEST_TRACE_CRASH_HOOK_NAME_SIZE && name[length] != '\0')
            ++length;
        std::memcpy(out->names[i], name, length);
        out->total[i] = g_total_counts[i].load(std::memory_order_relaxed);
        out->traced[i] = g_traced_counts[i].load(std::memory_order_relaxed);
        out->deduped[i] = g_deduped_counts[i].load(std::memory_order_relaxed);
        out->limit_dropped[i] = g_limit_dropped_counts[i].load(std::memory_order_relaxed);
    }
}

extern "C" void pvz2_guest_trace_summary(void) {
    if (!g_wk_enabled.load(std::memory_order_relaxed)) return;
    pvz2_event_log_printf("WORLDKEYS", "hook_summary_begin", "hooks=%u trace_limit=%u",
                          kHookCount, kPerHookLimit);
    for (unsigned i = 0; i < kHookCount; ++i) {
        const unsigned total = g_total_counts[i].load(std::memory_order_relaxed);
        const unsigned traced = g_traced_counts[i].load(std::memory_order_relaxed);
        const unsigned deduped = g_deduped_counts[i].load(std::memory_order_relaxed);
        const unsigned limit_dropped = g_limit_dropped_counts[i].load(std::memory_order_relaxed);
        pvz2_event_log_printf("WORLDKEYS", "hook_count",
                              "hook=%s total=%u traced=%u deduped=%u limit_dropped=%u",
                              kHooks881[i].name, total, traced, deduped, limit_dropped);
    }
    pvz2_event_log_write("WORLDKEYS", "hook_summary_end", "");
}

extern "C" int pvz2_guest_trace_lookup(unsigned elf_va, unsigned *out_id) {
    if (!g_enabled.load(std::memory_order_relaxed)) return 0;
    const unsigned va = elf_va & ~1u;
    if (g_wk_enabled.load(std::memory_order_relaxed)) {
        for (unsigned i = 0; i < kHookCount; ++i)
            if (kHooks881[i].elf_va == va) {
                if (out_id != nullptr) *out_id = (TABLE_WK << kIdShift) | i;
                return 1;
            }
    }
    if (!g_game_hooks.empty()) {
        const unsigned i = find_in(va, g_game_hooks.data(), static_cast<unsigned>(g_game_hooks.size()));
        if (i < g_game_hooks.size()) {
            if (out_id != nullptr) *out_id = (TABLE_GAME << kIdShift) | i;
            return 1;
        }
    }
    for (unsigned i = 0; i < g_probes.size(); ++i)
        if (g_probes[i] == va) {
            if (out_id != nullptr) *out_id = (TABLE_PROBE << kIdShift) | i;
            return 1;
        }
    return 0;
}

extern "C" void pvz2_guest_trace_event(unsigned id, unsigned so_base, unsigned lr,
                                       const unsigned *regs, int nregs, const unsigned *m0,
                                       int nm0, const unsigned *m4, int nm4,
                                       const char *const *texts) {
    if (!g_enabled.load(std::memory_order_relaxed)) return;
    const unsigned table = id >> kIdShift;
    const unsigned index = id & ((1u << kIdShift) - 1u);
    char details[900];
    int off = 0;

    if (table == TABLE_GAME) {
        if (index >= g_game_hooks.size()) return;
        const GameHook &h = g_game_hooks[index];
        const char *text = pick_text(h, texts);
        const char *klass = h.object && texts != nullptr ? texts[4] : nullptr;
        const std::string key = std::string(h.event) + "\x1f" + (text != nullptr ? text : "") +
                                "\x1f" + (klass != nullptr ? klass : "");
        std::lock_guard<std::mutex> lk(g_game_lock);
        if (h.mode == MODE_UNIQUE) {
            if (text == nullptr && klass == nullptr) return;
            if (g_unique_seen.count(key) != 0) return;
            if (g_unique_seen.size() >= kUniqueCap) {
                if (++g_unique_dropped == 1)
                    pvz2_event_log_printf("GAME", "unique_cap", "cap=%zu", kUniqueCap);
                return;
            }
            g_unique_seen.insert(key);
            flush_game_repeat_locked();
            g_game_last.clear();
            if (text != nullptr && klass != nullptr)
                pvz2_event_log_printf("GAME", h.event, "name=\"%s\" object=%s first=1 caller=0x%x",
                                      text, klass, lr - so_base);
            else if (text != nullptr)
                pvz2_event_log_printf("GAME", h.event, "name=\"%s\" first=1 caller=0x%x", text,
                                      lr - so_base);
            else
                pvz2_event_log_printf("GAME", h.event, "object=%s first=1 caller=0x%x", klass,
                                      lr - so_base);
            return;
        }
        if (key == g_game_last) {
            ++g_game_repeat;
            return;
        }
        flush_game_repeat_locked();
        g_game_last = key;
        if (text == nullptr && klass == nullptr) return; /* nothing reliable to record */
        if (text == nullptr)
            pvz2_event_log_printf("GAME", h.event, "object=%s obj=0x%08x caller=0x%x", klass,
                                  regs[0], lr - so_base);
        else if (klass != nullptr)
            pvz2_event_log_printf("GAME", h.event, "name=\"%s\" object=%s obj=0x%08x caller=0x%x",
                                  text, klass, regs[0], lr - so_base);
        else
            pvz2_event_log_printf("GAME", h.event, "name=\"%s\" caller=0x%x", text, lr - so_base);
        return;
    }

    if (table == TABLE_PROBE) {
        if (index >= g_probes.size()) return;
        const unsigned n = g_probe_counts[index].fetch_add(1, std::memory_order_relaxed) + 1;
        if (n > g_probe_limit) {
            if (n == g_probe_limit + 1)
                pvz2_event_log_printf("PROBE", "limit", "va=0x%x limit=%u", g_probes[index],
                                      g_probe_limit);
            return;
        }
        off = std::snprintf(details, sizeof(details), "va=0x%x n=%u caller=0x%x", g_probes[index],
                            n, lr - so_base);
        append_regs(details, sizeof(details), off, so_base + g_probes[index], lr, regs, nregs);
        append_texts(details, sizeof(details), off, texts);
        pvz2_event_log_printf("PROBE", "hit", "%s", details);
        return;
    }

    if (index >= kHookCount) return;
    const TraceHook &h = kHooks881[index];
    const unsigned pc = so_base + h.elf_va;
    const char *category = h.category == CAT_TRACE ? "TRACE" : "WORLDKEYS";
    g_total_counts[index].fetch_add(1, std::memory_order_relaxed);
    /* M0.8.60: World Keys hooks run every frame on the map; a call whose r0..r6
     * and r0 window equal the previous call of the same hook is skipped, so the
     * limit is spent on changes (e.g. a new key count), not on repeats. */
    {
        std::uint32_t sig = 2166136261u;
        auto mix = [&sig](unsigned v) { sig = (sig ^ v) * 16777619u; };
        for (int i = 0; i < nregs && i < 7; ++i) mix(regs[i]);
        for (int i = 0; i < nm0; ++i) mix(m0[i]);
        std::lock_guard<std::mutex> lk(g_game_lock);
        if (g_wk_last[index] == sig && g_wk_seen[index]) {
            g_deduped_counts[index].fetch_add(1, std::memory_order_relaxed);
            return;
        }
        g_wk_last[index] = sig;
        g_wk_seen[index] = true;
    }
    const unsigned n = g_counts[index].fetch_add(1, std::memory_order_relaxed) + 1;
    if (n > kPerHookLimit) {
        g_limit_dropped_counts[index].fetch_add(1, std::memory_order_relaxed);
        if (n == kPerHookLimit + 1) {
            pvz2_event_log_printf(category, "trace_limit", "hook=%s limit=%u", h.name,
                                  kPerHookLimit);
        }
        return;
    }
    g_traced_counts[index].fetch_add(1, std::memory_order_relaxed);
    off = std::snprintf(details, sizeof(details), "trace=1");
    append_regs(details, sizeof(details), off, pc, lr, regs, nregs);
    off += std::snprintf(details + off, sizeof(details) - (size_t)off,
                         " r4=0x%08x r5=0x%08x r6=0x%08x", nregs > 4 ? regs[4] : 0u,
                         nregs > 5 ? regs[5] : 0u, nregs > 6 ? regs[6] : 0u);
    if (nm0 > 0 && off > 0 && off < (int)sizeof(details)) {
        off += std::snprintf(details + off, sizeof(details) - (size_t)off, " m0=");
        for (int i = 0; i < nm0 && off > 0 && off < (int)sizeof(details) - 12; ++i)
            off += std::snprintf(details + off, sizeof(details) - (size_t)off, "%s%08x",
                                 i == 0 ? "" : ",", m0[i]);
    }
    if (nm4 > 0 && off > 0 && off < (int)sizeof(details)) {
        off += std::snprintf(details + off, sizeof(details) - (size_t)off, " m4=");
        for (int i = 0; i < nm4 && off > 0 && off < (int)sizeof(details) - 12; ++i)
            off += std::snprintf(details + off, sizeof(details) - (size_t)off, "%s%08x",
                                 i == 0 ? "" : ",", m4[i]);
    }
    append_texts(details, sizeof(details), off, texts);
    pvz2_event_log_printf(category, h.name, "%s", details);
}
