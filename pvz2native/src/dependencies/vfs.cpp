// SPDX-License-Identifier: MIT
/* Guest path translation -- see vfs.h for why this layer exists at all. */

#include <pvz2native/mods/extra_world.h>
#include <pvz2native/mods/first_mowers.h>
#include <pvz2native/mods/first_music.h>
#include <pvz2native/mods/first_pool.h>
#include <pvz2native/mods/first_boss.h>
#include <pvz2native/mods/first_roof.h>
#include <pvz2native/mods/first_rules.h>
#include <pvz2native/mods/infinite_world.h>
#include <pvz2native/dependencies/vfs.h>

#include <pvz2native/config.h>
#include <pvz2native/runtime/resource_overlay.h>

#include <cstdio>
#include <mutex>
#include <set>

#include <cctype>
#include <fcntl.h>
#include <string>

#if defined(_WIN32)
#include <io.h>
#endif

namespace pvz2native {
namespace vfs {

/* Real on-disk resources (doc section 9.22). The game's own native loader
 * (ResStreamsManager/ResourceManager: sub_2BE120 -> sub_867740/sub_864950)
 * opens "main.rsb" via libc fopen/fread and decodes the outer "1bsr" RSB plus
 * the inner "pgsr"/RTON formats ITSELF -- so none of those formats are
 * reimplemented here. It gets real file I/O over the real .obb, which literally
 * IS a "1bsr" archive (magic confirmed). */
/* Both come from config.ini (see pvz2_config_load): the host path is used
 * verbatim, and the guest path is the same with a leading '/' so
 * ResStreamsManager::LoadRSB takes its verbatim branch (see vfs.h). The guest
 * form is cached on first use -- the config path is fixed for the run. */
const char *obb_host_path() { return pvz2_config()->obb_path; }

const char *obb_guest_path() {
    static const std::string guest = [] {
        std::string path = pvz2_config()->obb_path;
        if (!path.empty() && path[0] == '/') return path;
        return "/" + path;
    }();
    return guest.c_str();
}

std::string translate(GuestRuntime *rt, std::string p) {
    /* SexyAppFramework's VFS tags every resource lookup with a scheme prefix
     * before it reaches libc; on Android the AAssetManager layer consumes it,
     * so the bytes libc sees never carry it. Stripping it here is what unblocked
     * the RSB load: the engine logged "Loading main RSB from the path <obb>"
     * and then asked for "ASSET:<obb>", which no host open could satisfy. */
    if (p.compare(0, kAssetSchemeLen, kAssetScheme) == 0) p.erase(0, kAssetSchemeLen);
    for (char &c : p) if (c == '\\') c = '/';
    /* Undo the leading slash obb_guest_path() carries to look absolute to the
     * engine: "/E:/..." is not a path the host can open. */
    if (p.size() >= 3 && p[0] == '/' && std::isalpha((unsigned char)p[1]) && p[2] == ':') {
        p.erase(0, 1);
    }

    /* Save data lands in a folder the ENGINE names: "No_Backup/" is a string
     * literal inside libPVZ2.so (on iOS/Android it marks data excluded from
     * cloud backup, which means nothing on a PC). Renaming it here rather than
     * patching the .so keeps this independent of the game build -- and this is
     * the layer every path already passes through on its way to libc, so it
     * covers the mkdir that creates it as well as the reads and writes. */
    static const char kEngineDataDir[] = "No_Backup";
    const std::string &host_data_dir = pvz2_config()->userdata_dir;
    const std::size_t data_at = p.find(kEngineDataDir);
    const std::size_t data_len = sizeof(kEngineDataDir) - 1;
    if (!host_data_dir.empty() && data_at != std::string::npos) {
        /* No_Backup is the guest's data-root, not a subdirectory of the host
         * working directory. The common guest spelling is "./No_Backup/file".
         * Replacing only the token used to produce "./C:/.../file", which is
         * still relative on Windows and makes every save open fail. Replace the
         * entire guest root (including an optional "./") with the configured
         * absolute userdata directory, then append only the relative tail. */
        const bool component_start = data_at == 0 || p[data_at - 1] == '/';
        const std::size_t after = data_at + data_len;
        const bool component_end = after == p.size() || p[after] == '/';
        if (component_start && component_end) {
            std::string root = host_data_dir;
            while (!root.empty() && root.back() == '/') {
                root.pop_back();
            }
            std::string tail = p.substr(after);
            while (!tail.empty() && tail.front() == '/') tail.erase(0, 1);
            p = root;
            if (!tail.empty()) p += "/" + tail;
        }
    }

    std::size_t slash = p.find_last_of('/');
    std::string base = (slash == std::string::npos) ? p : p.substr(slash + 1);
    for (char &c : base) c = (char)std::tolower((unsigned char)c);

    if (base == "main.rsb") {
        if (rt != nullptr) rt->rsb_touched = true;
        return std::string(obb_host_path());
    }
    /* The engine may also open the .obb by the full path it got from
     * FrameworkInfo_SysGetMainExpansionFilePath -- that counts as reaching the
     * RSB load too. */
    if (base.size() > 4 && base.compare(base.size() - 4, 4, ".obb") == 0) {
        if (rt != nullptr) rt->rsb_touched = true;
    }
    return p;
}

std::string translate_read(GuestRuntime *rt, const std::string &guest_path) {
    std::string host = translate(rt, guest_path);
    const char *overlay = pvz2_config()->hotpackage_overlay_dir;
    if (overlay[0] == '\0' || guest_path.find("No_Backup") == std::string::npos) return host;
    static const char kHot[] = "hotpackagestorage/";
    const std::size_t at = guest_path.find(kHot);
    if (at == std::string::npos) return host;
    std::string rel = guest_path.substr(at + sizeof(kHot) - 1);
    while (!rel.empty() && rel.front() == '/') rel.erase(0, 1);
    /* The infinite world: another file for each round, and maybe the rules of another level. */
    char other[160] = {}, rules[64] = {};
    const bool changed = pvz2_infinite_world_serve(rel.c_str(), other, sizeof(other), rules, sizeof(rules)) != 0;
    if (rel.size() > 12 && rel.compare(0, 7, "levels/") == 0 && rel.compare(rel.size() - 5, 5, ".rton") == 0) {
        const std::string level = rules[0] != '\0' ? std::string(rules) : rel.substr(7, rel.size() - 12);
        pvz2_extra_world_on_level(level.c_str());
        pvz2_first_music_on_level(level.c_str());
        pvz2_first_mowers_on_level(level.c_str());
        pvz2_first_pool_on_level(level.c_str());
        pvz2_first_roof_on_level(level.c_str());
        pvz2_first_rules_on_level(level.c_str());
        pvz2_first_boss_on_level(level.c_str());
    }
    if (changed) rel = other;
    std::string resolved;
    std::uint64_t size = 0;
    if (!resource_overlay::resolve(overlay, rel, &resolved, &size)) return host;
    static std::mutex lock;
    static std::set<std::string> announced;
    std::lock_guard<std::mutex> lk(lock);
    if (announced.insert(rel).second)
        std::printf("pvz2: [mods] hot-package overlay serves %s (%llu bytes) from %s\n", rel.c_str(),
                    static_cast<unsigned long long>(size), resolved.c_str());
    return resolved;
}

int translate_open_flags(std::uint32_t g) {
    int h = (int)(g & 3); /* O_RDONLY/O_WRONLY/O_RDWR share values 0/1/2 */
#if defined(_WIN32)
    if (g & 0x40)  h |= _O_CREAT;
    if (g & 0x80)  h |= _O_EXCL;
    if (g & 0x200) h |= _O_TRUNC;
    if (g & 0x400) h |= _O_APPEND;
    h |= _O_BINARY;
#else
    if (g & 0x40)  h |= O_CREAT;
    if (g & 0x80)  h |= O_EXCL;
    if (g & 0x200) h |= O_TRUNC;
    if (g & 0x400) h |= O_APPEND;
#endif
    return h;
}

}  // namespace vfs
}  // namespace pvz2native
