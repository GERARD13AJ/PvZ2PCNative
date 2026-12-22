/* This file is part of the dynarmic project.
 * SPDX-License-Identifier: 0BSD
 */

#pragma once

#include <cstddef>
#include <deque>
#include <optional>
#include <vector>

#include <mcl/stdint.hpp>

namespace Dynarmic::Backend::X64 {

/// Fastmem patch locations, keyed by the host address of the memory access.
///
/// One entry is written per translated guest load/store -- millions of them --
/// and one is read only when an access faults, after which that block is
/// normally retranslated without fastmem. A hash map sized for lookups cost
/// hundreds of megabytes of mostly empty buckets, and kept them after clear().
/// Entries are appended to fixed-size chunks instead; a lookup skips the chunks
/// whose address range cannot hold the key.
template<typename Info>
class FastmemPatchTable {
public:
    void emplace(u64 rip, const Info& info) {
        if (chunks.empty() || chunks.back().entries.size() == CHUNK_ENTRIES) {
            chunks.emplace_back();
            chunks.back().entries.reserve(CHUNK_ENTRIES);
        }
        Chunk& chunk = chunks.back();
        chunk.entries.push_back({rip, info});
        chunk.min = rip < chunk.min ? rip : chunk.min;
        chunk.max = rip > chunk.max ? rip : chunk.max;
        ++count;
    }

    std::optional<Info> find(u64 rip) const {
        for (const Chunk& chunk : chunks) {
            if (rip < chunk.min || rip > chunk.max) {
                continue;
            }
            for (const Entry& entry : chunk.entries) {
                if (entry.rip == rip) {
                    return entry.info;
                }
            }
        }
        return std::nullopt;
    }

    /// Gives the memory back: the code cache was emptied.
    void clear() {
        chunks = {};
        count = 0;
    }

    std::size_t size() const { return count; }

private:
    static constexpr std::size_t CHUNK_ENTRIES = 4096;

    struct Entry {
        u64 rip;
        Info info;
    };
    struct Chunk {
        std::vector<Entry> entries;
        u64 min = ~u64(0);
        u64 max = 0;
    };

    std::deque<Chunk> chunks;
    std::size_t count = 0;
};

}  // namespace Dynarmic::Backend::X64
