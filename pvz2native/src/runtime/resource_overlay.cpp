// SPDX-License-Identifier: MIT
#include <pvz2native/runtime/resource_overlay.h>

#include <pvz2native/runtime/rsb_index.h>

#include <algorithm>
#include <cctype>
#include <cwchar>
#include <filesystem>
#include <limits>
#include <system_error>
#include <utility>

namespace pvz2native::resource_overlay {
namespace {

std::string ascii_lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

bool is_reserved_windows_name(const std::string &component) {
    std::string base = component.substr(0, component.find('.'));
    base = ascii_lower(std::move(base));
    if (base == "con" || base == "prn" || base == "aux" || base == "nul") return true;
    if (base.size() == 4 && (base.compare(0, 3, "com") == 0 ||
                            base.compare(0, 3, "lpt") == 0) &&
        base[3] >= '1' && base[3] <= '9') return true;
    return false;
}

bool safe_component(const std::string &part) {
    if (part.empty() || part == "." || part == ".." ||
        part.back() == '.' || part.back() == ' ' || is_reserved_windows_name(part))
        return false;

    for (unsigned char c : part) {
        if (c < 0x20 || c == ':' || c == '<' || c == '>' || c == '"' ||
            c == '|' || c == '?' || c == '*')
            return false;
    }
    return true;
}

bool safe_relative_path(const std::string &guest_path, std::string *relative) {
    std::string path = guest_path;
    if (path.compare(0, kAssetSchemeLen, kAssetScheme) == 0)
        path.erase(0, kAssetSchemeLen);
    std::replace(path.begin(), path.end(), '\\', '/');
    if (path.empty() || path.front() == '/' || path.back() == '/') return false;

    std::string candidate;
    std::size_t begin = 0;
    while (begin <= path.size()) {
        const std::size_t slash = path.find('/', begin);
        const std::size_t end = slash == std::string::npos ? path.size() : slash;
        const std::string part = path.substr(begin, end - begin);
        if (!safe_component(part)) return false;

        if (candidate.empty()) {
            if (ascii_lower(part) == "no_backup") return false;
            candidate = part;
        } else {
            candidate.push_back('/');
            candidate += part;
        }

        if (slash == std::string::npos) break;
        begin = slash + 1;
    }

    const std::string normalized_candidate = ascii_lower(candidate);
    const std::size_t last_slash = normalized_candidate.find_last_of('/');
    const std::string basename = normalized_candidate.substr(last_slash == std::string::npos
        ? 0 : last_slash + 1);
    if (normalized_candidate == "overlay-manifest.json" || basename == "main.rsb" ||
        (basename.size() >= 4 && basename.compare(basename.size() - 4, 4, ".obb") == 0))
        return false;
    *relative = std::move(candidate);
    return true;
}

bool path_component_equal(const std::filesystem::path &left,
                          const std::filesystem::path &right) {
#if defined(_WIN32)
    return _wcsicmp(left.c_str(), right.c_str()) == 0;
#else
    return left == right;
#endif
}

bool is_beneath(const std::filesystem::path &root,
                const std::filesystem::path &candidate) {
    auto root_part = root.begin();
    auto candidate_part = candidate.begin();
    for (; root_part != root.end(); ++root_part, ++candidate_part) {
        if (candidate_part == candidate.end() ||
            !path_component_equal(*root_part, *candidate_part))
            return false;
    }
    return candidate_part != candidate.end();
}

}  // namespace

bool resolve(const std::string &root, const std::string &guest_path,
             std::string *host_path, std::uint64_t *size) {
    if (root.empty() || host_path == nullptr || size == nullptr) return false;

    std::string relative;
    if (!safe_relative_path(guest_path, &relative)) return false;

    std::error_code ec;
    const std::filesystem::path canonical_root = std::filesystem::canonical(
        std::filesystem::u8path(root), ec);
    if (ec || !std::filesystem::is_directory(canonical_root, ec) || ec) return false;

    const std::filesystem::path requested =
        canonical_root / std::filesystem::u8path(relative);
    const std::filesystem::path canonical_file = std::filesystem::canonical(requested, ec);
    if (ec || !is_beneath(canonical_root, canonical_file) ||
        !std::filesystem::is_regular_file(canonical_file, ec) || ec)
        return false;

    const std::uintmax_t file_size = std::filesystem::file_size(canonical_file, ec);
    if (ec || file_size > static_cast<std::uintmax_t>(std::numeric_limits<std::int64_t>::max()))
        return false;

    *host_path = canonical_file.string();
    *size = static_cast<std::uint64_t>(file_size);
    return true;
}

}  // namespace pvz2native::resource_overlay
