/* This file is part of the dynarmic project.
 * Copyright (c) 2016 MerryMage
 * SPDX-License-Identifier: 0BSD
 */

#include "dynarmic/common/memory_pool.h"

#include <cstdlib>
#include <utility>

namespace Dynarmic::Common {

namespace {
// PVZ2: every translated block asks for one slab of several hundred KiB and gives it back a moment later.
// Each thread keeps the last one instead of returning it to the system and faulting its pages in again.
struct SpareSlab {
    char* slab = nullptr;
    size_t bytes = 0;
    SpareSlab() = default;
    SpareSlab(const SpareSlab&) = delete;
    SpareSlab& operator=(const SpareSlab&) = delete;
    ~SpareSlab() { std::free(slab); }
};
thread_local SpareSlab spare_slab;

char* TakeSlab(size_t bytes) {
    if (spare_slab.slab != nullptr && spare_slab.bytes == bytes) {
        return std::exchange(spare_slab.slab, nullptr);
    }
    return static_cast<char*>(std::malloc(bytes));
}

void GiveSlab(char* slab, size_t bytes) {
    if (spare_slab.slab == nullptr) {
        spare_slab.slab = slab;
        spare_slab.bytes = bytes;
        return;
    }
    std::free(slab);
}
}  // namespace

Pool::Pool(size_t object_size, size_t initial_pool_size)
        : object_size(object_size), slab_size(initial_pool_size) {
    AllocateNewSlab();
}

Pool::~Pool() {
    GiveSlab(current_slab, object_size * slab_size);

    for (char* slab : slabs) {
        std::free(slab);
    }
}

void* Pool::Alloc() {
    if (remaining == 0) {
        slabs.push_back(current_slab);
        AllocateNewSlab();
    }

    void* ret = static_cast<void*>(current_ptr);
    current_ptr += object_size;
    remaining--;

    return ret;
}

void Pool::AllocateNewSlab() {
    current_slab = TakeSlab(object_size * slab_size);
    current_ptr = current_slab;
    remaining = slab_size;
}

}  // namespace Dynarmic::Common
