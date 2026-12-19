// SPDX-License-Identifier: MIT
/* M0.8.62: verification events for log.log -- see diagnostics/verify.h. */
#include <pvz2native/diagnostics/verify.h>

#include <pvz2native/config.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/diagnostics/sha256.h>

#include <cstdio>
#include <cstring>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#endif

namespace {

constexpr unsigned long long kMaxHashBytes = 16ull * 1024ull * 1024ull;

struct PathInfo {
    bool exists = false;
    bool is_dir = false;
    unsigned long long size = 0;
};

PathInfo path_info(const char *path) {
    PathInfo out;
    if (path == nullptr || path[0] == '\0') return out;
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &data)) return out;
    out.exists = true;
    out.is_dir = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if (!out.is_dir) {
        out.size = (static_cast<unsigned long long>(data.nFileSizeHigh) << 32) |
                   static_cast<unsigned long long>(data.nFileSizeLow);
    }
#else
    struct stat st {};
    if (stat(path, &st) != 0) return out;
    out.exists = true;
    out.is_dir = S_ISDIR(st.st_mode);
    if (!out.is_dir) out.size = static_cast<unsigned long long>(st.st_size);
#endif
    return out;
}

bool sha256_file(const std::string &path, char out[65]) {
    out[0] = '\0';
    FILE *f = std::fopen(path.c_str(), "rb");
    if (f == nullptr) return false;
    pvz2native::diagnostics::Sha256 hash;
    char buf[65536];
    bool ok = true;
    for (;;) {
        const std::size_t n = std::fread(buf, 1, sizeof(buf), f);
        if (n > 0) hash.update(buf, n);
        if (n < sizeof(buf)) {
            if (std::ferror(f)) ok = false;
            break;
        }
    }
    std::fclose(f);
    if (!ok) return false;
    hash.hexdigest(out, 65);
    return true;
}

std::string join_path(const std::string &dir, const char *name) {
    std::string out = dir;
    while (!out.empty() && (out.back() == '/' || out.back() == '\\')) out.pop_back();
    out += '/';
    out += name;
    return out;
}

void inventory(const char *when) {
    const pvz2_config_t *cfg = pvz2_config();
    const std::string dir = cfg != nullptr ? cfg->userdata_dir : "";
    static const char *const kFiles[] = {
        "pp.dat",          "global_save_data", "global_save_data.hash",
        "local_profiles",  "nimble_persistence.json", "worldkeys_state.json",
    };
    int count = 0, missing = 0;
    unsigned long long total_bytes = 0;
    for (const char *name : kFiles) {
        const std::string path = join_path(dir, name);
        const PathInfo info = path_info(path.c_str());
        if (!info.exists || info.is_dir) {
            ++missing;
            pvz2_event_log_printf("VERIFY", "save_file",
                                  "when=%s name=%s present=0 result=MISSING", when, name);
            continue;
        }
        ++count;
        total_bytes += info.size;
        if (info.size > kMaxHashBytes) {
            pvz2_event_log_printf("VERIFY", "save_file",
                                  "when=%s name=%s present=1 bytes=%llu sha256=skipped_big result=OK",
                                  when, name, info.size);
            continue;
        }
        char digest[65];
        if (!sha256_file(path, digest)) {
            pvz2_event_log_printf("VERIFY", "save_file",
                                  "when=%s name=%s present=1 bytes=%llu result=READ_ERROR", when,
                                  name, info.size);
            continue;
        }
        pvz2_event_log_printf("VERIFY", "save_file",
                              "when=%s name=%s present=1 bytes=%llu sha256=%s result=OK", when, name,
                              info.size, digest);
    }
    pvz2_event_log_printf("VERIFY", "saves",
                          "when=%s path=\"%s\" files=%d missing=%d total_bytes=%llu", when,
                          dir.c_str(), count, missing, total_bytes);
}

}  // namespace

extern "C" void pvz2_verify_startup(void) {
    if (!pvz2_event_log_enabled()) return;
    const pvz2_config_t *cfg = pvz2_config();
    if (cfg == nullptr) {
        pvz2_event_log_printf("VERIFY", "startup", "config=missing problems=1 result=ISSUES");
        return;
    }
    const PathInfo so = path_info(cfg->so_path);
    const PathInfo obb = path_info(cfg->obb_path);
    const PathInfo save = path_info(cfg->save_dir);
    const PathInfo ud = path_info(cfg->userdata_dir);
    int problems = 0;
    const char *so_state = "missing";
    if (so.exists && !so.is_dir) {
        so_state = so.size > 0 ? "ok" : "empty";
        if (so.size == 0) ++problems;
    } else {
        ++problems;
    }
    const char *obb_state = "missing";
    if (obb.exists && !obb.is_dir) {
        obb_state = obb.size > 0 ? "ok" : "empty";
        if (obb.size == 0) ++problems;
    } else {
        ++problems;
    }
    const char *save_state = (save.exists && save.is_dir) ? "ok" : "missing";
    if (save_state[0] == 'm') ++problems;
    const char *ud_state = (ud.exists && ud.is_dir) ? "ok" : "missing";
    if (ud_state[0] == 'm') ++problems;
    pvz2_event_log_printf("VERIFY", "startup",
                          "so=%s so_bytes=%llu obb=%s obb_bytes=%llu save_dir=%s userdata_dir=%s "
                          "problems=%d result=%s",
                          so_state, so.exists && !so.is_dir ? so.size : 0ull, obb_state,
                          obb.exists && !obb.is_dir ? obb.size : 0ull, save_state, ud_state,
                          problems, problems == 0 ? "OK" : "ISSUES");
    inventory("start");
}

extern "C" void pvz2_verify_shutdown(void) {
    if (!pvz2_event_log_enabled()) return;
    inventory("end");
}
