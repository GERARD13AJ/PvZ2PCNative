/* This file is part of the dynarmic project.
 * Copyright (c) 2016 MerryMage
 * SPDX-License-Identifier: 0BSD
 */

#include <algorithm>
#include <cstdio>
#include <vector>

#include <mcl/assert.hpp>
#include <mcl/stdint.hpp>

#include "dynarmic/ir/basic_block.h"
#include "dynarmic/ir/microinstruction.h"
#include "dynarmic/ir/opcodes.h"
#include "dynarmic/ir/opt/passes.h"
#include "dynarmic/ir/type.h"

namespace Dynarmic::Optimization {

void VerificationPass(const IR::Block& block) {
    for (const auto& inst : block) {
        for (size_t i = 0; i < inst.NumArgs(); i++) {
            const IR::Type t1 = inst.GetArg(i).GetType();
            const IR::Type t2 = IR::GetArgTypeOf(inst.GetOpcode(), i);
            if (!IR::AreTypesCompatible(t1, t2)) {
                std::puts(IR::DumpBlock(block).c_str());
                ASSERT_FALSE("above block failed validation");
            }
        }
    }

    // PVZ2: the same check as before (each value is used as often as it says), counting over a sorted
    // list instead of a tree that needed an allocation per value.
    thread_local std::vector<IR::Inst*> actual_uses;
    actual_uses.clear();
    for (const auto& inst : block) {
        for (size_t i = 0; i < inst.NumArgs(); i++) {
            const auto arg = inst.GetArg(i);
            if (!arg.IsImmediate()) {
                actual_uses.push_back(arg.GetInst());
            }
        }
    }

    std::sort(actual_uses.begin(), actual_uses.end());
    for (size_t i = 0; i < actual_uses.size();) {
        size_t end = i + 1;
        while (end < actual_uses.size() && actual_uses[end] == actual_uses[i]) {
            end++;
        }
        ASSERT(actual_uses[i]->UseCount() == end - i);
        i = end;
    }
}

}  // namespace Dynarmic::Optimization
