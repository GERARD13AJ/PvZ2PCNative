/* This file is part of the dynarmic project.
 * SPDX-License-Identifier: 0BSD
 */

// PVZ2: the memory fallback functions by (ordered, bit size, address register, value register). It was a
// std::map, searched once for every guest load and store that gets translated.

#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <tuple>

#include <mcl/assert.hpp>

namespace Dynarmic::Backend::X64 {

class FallbackTable {
public:
    using Function = void (*)();
    using Key = std::tuple<bool, size_t, int, int>;

    Function& operator[](const Key& key) {
        const auto [ordered, bitsize, vaddr_idx, value_idx] = key;
        size_t size_index = 0;
        while ((size_t{8} << size_index) < bitsize) {
            size_index++;
        }
        ASSERT(size_index < 5 && (size_t{8} << size_index) == bitsize);
        ASSERT(vaddr_idx >= 0 && vaddr_idx < 16 && value_idx >= 0 && value_idx < 16);
        return (*table)[(((ordered ? 5 : 0) + size_index) * 16 + static_cast<size_t>(vaddr_idx)) * 16 + static_cast<size_t>(value_idx)];
    }

private:
    std::unique_ptr<std::array<Function, 2 * 5 * 16 * 16>> table = std::make_unique<std::array<Function, 2 * 5 * 16 * 16>>();
};

}  // namespace Dynarmic::Backend::X64
