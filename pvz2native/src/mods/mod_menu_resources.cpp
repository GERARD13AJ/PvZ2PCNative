// SPDX-License-Identifier: MIT
/* Mod Menu resources: queue and apply a "huge spendable balance" of coins and
 * gems in the game's own pp.dat. See include/pvz2native/mods/mod_menu_resources.h.
 *
 * pp.dat is RTON. Both balances are varints under the short keys "c" (coins)
 * and "g" (gems), written by the game as:
 *
 *     0x90 0x01 <key> 0x24 <varint>
 *
 * (or tag 0x21 for zero, 0x22/0x23 for small integers). The rewrite is
 * limited to those two values; the original save is backed up first and the
 * replacement is atomic. This code never touches store, billing, OBB or game
 * code. A request is applied before the game session starts so the game reads
 * the new balance from its own save. */

#include <pvz2native/mods/mod_menu_resources.h>

#include <pvz2native/diagnostics/event_log.h>

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace {

using Bytes = std::vector<unsigned char>;

constexpr long long kMaximumAmount = 2000000000LL;
constexpr unsigned char kTagZero = 0x21;
constexpr unsigned char kTagInt8 = 0x22;
constexpr unsigned char kTagInt16 = 0x23;
constexpr unsigned char kTagVarint = 0x24;

std::string join_path(const std::string &dir, const char *name) {
    std::string base = dir;
    while (!base.empty() && (base.back() == '/' || base.back() == '\\')) base.pop_back();
    return base + "/" + name;
}

bool read_file(const std::string &path, Bytes *out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    in.seekg(0, std::ios::end);
    const std::streamoff size = in.tellg();
    if (size < 0 || size > 64 * 1024 * 1024) return false;
    in.seekg(0, std::ios::beg);
    out->resize(static_cast<std::size_t>(size));
    if (size > 0 && !in.read(reinterpret_cast<char *>(out->data()), size)) return false;
    return true;
}

bool write_file(const std::string &path, const Bytes &data) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    if (!data.empty())
        out.write(reinterpret_cast<const char *>(data.data()),
                  static_cast<std::streamsize>(data.size()));
    out.flush();
    return static_cast<bool>(out);
}

bool replace_file(const std::string &temp, const std::string &target) {
#if defined(_WIN32)
    return MoveFileExA(temp.c_str(), target.c_str(),
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return std::rename(temp.c_str(), target.c_str()) == 0;
#endif
}

/* Finds the unique RTON key definition 0x90 0x01 <key>. Returns false when it
 * is missing or duplicated: the save shape is not what this patcher knows. */
bool find_key(const Bytes &data, unsigned char key, std::size_t *value_offset) {
    std::size_t found = 0;
    std::size_t offset = 0;
    int matches = 0;
    for (std::size_t i = 0; i + 3 <= data.size(); ++i) {
        if (data[i] == 0x90 && data[i + 1] == 0x01 && data[i + 2] == key) {
            ++matches;
            found = i + 3;
        }
    }
    if (matches != 1 || found >= data.size()) return false;
    *value_offset = found;
    return true;
}

bool read_value(const Bytes &data, std::size_t offset, long long *value, std::size_t *end) {
    if (offset >= data.size()) return false;
    const unsigned char tag = data[offset];
    switch (tag) {
        case kTagZero:
            *value = 0;
            *end = offset + 1;
            return true;
        case kTagInt8:
            if (offset + 2 > data.size()) return false;
            *value = static_cast<signed char>(data[offset + 1]);
            *end = offset + 2;
            return true;
        case kTagInt16: {
            if (offset + 3 > data.size()) return false;
            const std::int16_t v = static_cast<std::int16_t>(
                static_cast<std::uint16_t>(data[offset + 1]) |
                (static_cast<std::uint16_t>(data[offset + 2]) << 8));
            *value = v;
            *end = offset + 3;
            return true;
        }
        case kTagVarint: {
            std::uint64_t result = 0;
            int shift = 0;
            std::size_t i = offset + 1;
            while (i < data.size() && shift < 63) {
                const unsigned char b = data[i++];
                result |= static_cast<std::uint64_t>(b & 0x7F) << shift;
                if ((b & 0x80) == 0) {
                    if (result > static_cast<std::uint64_t>(INT64_MAX)) return false;
                    *value = static_cast<long long>(result);
                    *end = i;
                    return true;
                }
                shift += 7;
            }
            return false;
        }
        default:
            return false;
    }
}

Bytes encode_value(long long value) {
    Bytes out;
    if (value == 0) {
        out.push_back(kTagZero);
        return out;
    }
    out.push_back(kTagVarint);
    std::uint64_t v = static_cast<std::uint64_t>(value);
    while (v != 0) {
        unsigned char b = static_cast<unsigned char>(v & 0x7F);
        v >>= 7;
        if (v != 0) b |= 0x80;
        out.push_back(b);
    }
    return out;
}

struct BalanceSpan {
    std::size_t offset = 0;
    std::size_t end = 0;
    long long value = 0;
};

bool locate_balance(const Bytes &data, unsigned char key, BalanceSpan *span) {
    std::size_t offset = 0;
    if (!find_key(data, key, &offset)) return false;
    std::size_t end = 0;
    long long value = 0;
    if (!read_value(data, offset, &value, &end)) return false;
    span->offset = offset;
    span->end = end;
    span->value = value;
    return true;
}

bool parse_balances(const Bytes &data, long long *coins, long long *gems) {
    BalanceSpan coin_span, gem_span;
    if (!locate_balance(data, 'c', &coin_span)) return false;
    if (!locate_balance(data, 'g', &gem_span)) return false;
    if (coin_span.value < 0 || gem_span.value < 0) return false;
    *coins = coin_span.value;
    *gems = gem_span.value;
    return true;
}

std::string backup_path_once(const std::string &pp_path) {
    char stamp[32] = "unknown";
    const std::time_t now = std::time(nullptr);
    const std::tm *tm_info = std::localtime(&now);
    if (tm_info != nullptr) std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", tm_info);
    std::error_code ec;
    for (unsigned suffix = 0; suffix < 1000; ++suffix) {
        std::string candidate = pp_path + ".bak-modmenu-" + stamp;
        if (suffix != 0) candidate += "-" + std::to_string(suffix);
        if (!std::filesystem::exists(candidate, ec)) return candidate;
    }
    return std::string();
}

/* Replaces c and/or g in one in-memory pass (later offset first). Values that
 * are not requested keep their current value. */
Bytes patch_balances(const Bytes &data, const BalanceSpan &coins, const BalanceSpan &gems,
                     bool set_coins, long long new_coins, bool set_gems, long long new_gems) {
    struct Replacement {
        std::size_t offset;
        std::size_t end;
        Bytes bytes;
    };
    std::vector<Replacement> replacements;
    if (set_coins) replacements.push_back({coins.offset, coins.end, encode_value(new_coins)});
    if (set_gems) replacements.push_back({gems.offset, gems.end, encode_value(new_gems)});
    std::sort(replacements.begin(), replacements.end(),
              [](const Replacement &a, const Replacement &b) { return a.offset > b.offset; });
    Bytes out = data;
    for (const Replacement &r : replacements) {
        out.erase(out.begin() + static_cast<std::ptrdiff_t>(r.offset),
                  out.begin() + static_cast<std::ptrdiff_t>(r.end));
        out.insert(out.begin() + static_cast<std::ptrdiff_t>(r.offset), r.bytes.begin(), r.bytes.end());
    }
    return out;
}

struct Request {
    bool valid = false;
    bool has_coins = false;
    bool has_gems = false;
    long long coins = 0;
    long long gems = 0;
};

bool parse_amount(const std::string &text, long long *out) {
    if (text.empty() || text.size() > 12) return false;
    long long value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + (c - '0');
        if (value > kMaximumAmount) return false;
    }
    if (value <= 0) return false;
    *out = value;
    return true;
}

std::string trim(const std::string &value) {
    std::size_t b = 0;
    std::size_t e = value.size();
    while (b < e && (value[b] == ' ' || value[b] == '\t' || value[b] == '\r' || value[b] == '\n')) ++b;
    while (e > b && (value[e - 1] == ' ' || value[e - 1] == '\t' || value[e - 1] == '\r' || value[e - 1] == '\n')) --e;
    return value.substr(b, e - b);
}

/* Returns 0 = missing/empty, 1 = valid request parsed, -1 = unreadable or malformed. */
int load_request(const std::string &path, Request *out) {
    *out = Request{};
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) return 0;
    std::ifstream in(path);
    if (!in) return -1;
    std::string line;
    bool saw_error = false;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[') continue;
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) {
            saw_error = true;
            continue;
        }
        const std::string key = trim(line.substr(0, eq));
        const std::string value = trim(line.substr(eq + 1));
        long long amount = 0;
        if (key == "set_coins" || key == "set_gems") {
            if (!parse_amount(value, &amount)) {
                saw_error = true;
                continue;
            }
            if (key == "set_coins") {
                out->has_coins = true;
                out->coins = amount;
            } else {
                out->has_gems = true;
                out->gems = amount;
            }
        } else {
            saw_error = true;
        }
    }
    out->valid = out->has_coins || out->has_gems;
    if (saw_error) return -1;
    return out->valid ? 1 : 0;
}

bool save_request(const std::string &path, const Request &request) {
    if (!request.has_coins && !request.has_gems) return false;
    std::string text = "; PvZ 2 PC Native - Mod Menu pending resources\r\n"
                       "; Applied at the next launch before the game reads pp.dat.\r\n"
                       "[resources]\r\n";
    if (request.has_coins) text += "set_coins=" + std::to_string(request.coins) + "\r\n";
    if (request.has_gems) text += "set_gems=" + std::to_string(request.gems) + "\r\n";
    const std::string temp = path + ".tmp";
    Bytes bytes(text.begin(), text.end());
    if (!write_file(temp, bytes)) return false;
    if (!replace_file(temp, path)) {
        std::remove(temp.c_str());
        return false;
    }
    return true;
}

}  // namespace

extern "C" int pvz2_mod_menu_queue_resources(const char *userdata_dir, int set_coins, int set_gems,
                                             long long amount) {
    if (userdata_dir == nullptr || userdata_dir[0] == '\0') return -1;
    if ((!set_coins && !set_gems) || amount <= 0 || amount > kMaximumAmount) return -1;
    const std::string path = join_path(userdata_dir, "mod_menu_requests.ini");
    Request request;
    const int loaded = load_request(path, &request);
    if (loaded < 0) request = Request{};
    if (set_coins) {
        request.has_coins = true;
        request.coins = amount;
    }
    if (set_gems) {
        request.has_gems = true;
        request.gems = amount;
    }
    if (!save_request(path, request)) return -1;
    std::printf("pvz2: [mod_menu] queued resources: coins=%s gems=%s (amount=%lld, applies at next launch)\n",
                request.has_coins ? std::to_string(request.coins).c_str() : "-",
                request.has_gems ? std::to_string(request.gems).c_str() : "-", amount);
    std::fflush(stdout);
    return 0;
}

extern "C" int pvz2_mod_menu_cancel_pending(const char *userdata_dir) {
    if (userdata_dir == nullptr || userdata_dir[0] == '\0') return -1;
    const std::string path = join_path(userdata_dir, "mod_menu_requests.ini");
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) return 0;
    return std::remove(path.c_str()) == 0 ? 0 : -1;
}

extern "C" int pvz2_mod_menu_pending_resources(const char *userdata_dir, long long *coins,
                                               long long *gems) {
    if (coins != nullptr) *coins = 0;
    if (gems != nullptr) *gems = 0;
    if (userdata_dir == nullptr || userdata_dir[0] == '\0') return 0;
    const std::string path = join_path(userdata_dir, "mod_menu_requests.ini");
    Request request;
    const int loaded = load_request(path, &request);
    if (loaded <= 0) return loaded;
    if (coins != nullptr && request.has_coins) *coins = request.coins;
    if (gems != nullptr && request.has_gems) *gems = request.gems;
    return 1;
}

extern "C" int pvz2_mod_menu_read_balances(const char *userdata_dir, long long *coins,
                                           long long *gems) {
    if (userdata_dir == nullptr || userdata_dir[0] == '\0' || coins == nullptr || gems == nullptr)
        return -1;
    Bytes data;
    if (!read_file(join_path(userdata_dir, "pp.dat"), &data)) return -1;
    return parse_balances(data, coins, gems) ? 0 : -1;
}

extern "C" int pvz2_mod_menu_apply_pending(int mod_menu_enabled, const char *userdata_dir) {
    if (userdata_dir == nullptr || userdata_dir[0] == '\0') return 0;
    const std::string request_path = join_path(userdata_dir, "mod_menu_requests.ini");
    std::error_code exists_ec;
    if (!std::filesystem::exists(request_path, exists_ec)) return 0;
    if (mod_menu_enabled == 0) {
        std::printf("pvz2: [mod_menu] pending resource request awaits enabling the Mod Menu mod\n");
        std::fflush(stdout);
        return 0;
    }

    Request request;
    const int loaded = load_request(request_path, &request);
    if (loaded == 0) return 0;
    if (loaded < 0) {
        std::printf("pvz2: [mod_menu] ERROR: mod_menu_requests.ini is malformed; pp.dat left untouched\n");
        std::fflush(stdout);
        return -1;
    }

    const std::string pp_path = join_path(userdata_dir, "pp.dat");
    Bytes data;
    if (!read_file(pp_path, &data)) {
        std::printf("pvz2: [mod_menu] ERROR: cannot read %s; request kept for a later launch\n",
                    pp_path.c_str());
        std::fflush(stdout);
        return -1;
    }
    BalanceSpan coins, gems;
    if (!locate_balance(data, 'c', &coins) || !locate_balance(data, 'g', &gems) ||
        coins.value < 0 || gems.value < 0) {
        std::printf("pvz2: [mod_menu] ERROR: pp.dat has no usable coins/gems balances; request kept\n");
        std::fflush(stdout);
        return -1;
    }

    const long long new_coins = request.has_coins ? request.coins : coins.value;
    const long long new_gems = request.has_gems ? request.gems : gems.value;
    if (new_coins < 0 || new_coins > kMaximumAmount || new_gems < 0 || new_gems > kMaximumAmount) {
        std::printf("pvz2: [mod_menu] ERROR: requested balance out of range; request kept\n");
        std::fflush(stdout);
        return -1;
    }

    Bytes patched = patch_balances(data, coins, gems, request.has_coins, new_coins,
                                   request.has_gems, new_gems);
    long long verify_coins = -1, verify_gems = -1;
    if (!parse_balances(patched, &verify_coins, &verify_gems) ||
        verify_coins != new_coins || verify_gems != new_gems) {
        std::printf("pvz2: [mod_menu] ERROR: patched pp.dat did not verify in memory; save left untouched\n");
        std::fflush(stdout);
        return -1;
    }

    const std::string backup = backup_path_once(pp_path);
    if (backup.empty()) {
        std::printf("pvz2: [mod_menu] ERROR: could not choose a backup name; save left untouched\n");
        std::fflush(stdout);
        return -1;
    }
    std::error_code copy_ec;
    if (!std::filesystem::copy_file(pp_path, backup, std::filesystem::copy_options::none, copy_ec)) {
        std::printf("pvz2: [mod_menu] ERROR: could not back up pp.dat; save left untouched\n");
        std::fflush(stdout);
        return -1;
    }

    const std::string temp = pp_path + ".tmp-modmenu";
    if (!write_file(temp, patched)) {
        std::remove(temp.c_str());
        std::printf("pvz2: [mod_menu] ERROR: cannot write temporary pp.dat; request kept\n");
        std::fflush(stdout);
        return -1;
    }
    if (!replace_file(temp, pp_path)) {
        std::remove(temp.c_str());
        std::printf("pvz2: [mod_menu] ERROR: cannot replace pp.dat; request kept\n");
        std::fflush(stdout);
        return -1;
    }

    Bytes check;
    long long disk_coins = -1, disk_gems = -1;
    if (!read_file(pp_path, &check) || !parse_balances(check, &disk_coins, &disk_gems) ||
        disk_coins != new_coins || disk_gems != new_gems) {
        std::error_code restore_ec;
        std::filesystem::copy_file(backup, pp_path, std::filesystem::copy_options::overwrite_existing,
                                   restore_ec);
        std::printf("pvz2: [mod_menu] ERROR: patched pp.dat did not verify on disk; restored backup\n");
        std::fflush(stdout);
        return -1;
    }

    std::remove(request_path.c_str());
    std::printf("pvz2: [mod_menu] applied pending resources: coins=%lld gems=%lld backup=%s\n",
                disk_coins, disk_gems, backup.c_str());
    std::fflush(stdout);
    pvz2_event_log_printf("SAVE", "write_pp",
                          "path=\"%s\" source=\"mod_menu\" old_coins=%lld old_gems=%lld "
                          "coins=%lld gems=%lld backup=\"%s\" result=OK",
                          pp_path.c_str(), coins.value, gems.value, disk_coins, disk_gems,
                          backup.c_str());
    return 1;
}
