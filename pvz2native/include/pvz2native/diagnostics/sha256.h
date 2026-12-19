/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_DIAGNOSTICS_SHA256_H
#define PVZ2NATIVE_DIAGNOSTICS_SHA256_H

#include <cstddef>
#include <cstdint>

namespace pvz2native {
namespace diagnostics {

/* Small self-contained SHA-256 (FIPS 180-4) used by the diagnostics layer:
 * the success-log seal in the log footer and the save-file inventory written
 * as VERIFY events. No external dependency, works on Windows and POSIX. */
class Sha256 {
public:
    Sha256();

    void reset();
    void update(const void *data, std::size_t len);
    /* Writes 64 lowercase hex characters and a terminating NUL into out.
     * Does not change this object (it hashes a copy of the state). */
    void hexdigest(char *out, std::size_t cap) const;

private:
    void transform(const std::uint8_t block[64]);

    std::uint32_t h_[8];
    std::uint64_t total_bits_;
    std::uint8_t buf_[64];
    std::size_t buf_len_;
};

}  // namespace diagnostics
}  // namespace pvz2native

#endif
