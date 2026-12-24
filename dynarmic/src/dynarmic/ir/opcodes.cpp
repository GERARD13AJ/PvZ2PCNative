/* This file is part of the dynarmic project.
 * Copyright (c) 2016 MerryMage
 * SPDX-License-Identifier: 0BSD
 */

#include "dynarmic/ir/opcodes.h"

#include <array>
#include <initializer_list>
#include <vector>

#include "dynarmic/ir/type.h"

namespace Dynarmic::IR {

// Opcode information

namespace OpcodeInfo {

struct Meta {
    const char* name;
    Type type;
    std::vector<Type> arg_types;
};

constexpr Type Void = Type::Void;
constexpr Type A32Reg = Type::A32Reg;
constexpr Type A32ExtReg = Type::A32ExtReg;
constexpr Type A64Reg = Type::A64Reg;
constexpr Type A64Vec = Type::A64Vec;
constexpr Type Opaque = Type::Opaque;
constexpr Type U1 = Type::U1;
constexpr Type U8 = Type::U8;
constexpr Type U16 = Type::U16;
constexpr Type U32 = Type::U32;
constexpr Type U64 = Type::U64;
constexpr Type U128 = Type::U128;
constexpr Type CoprocInfo = Type::CoprocInfo;
constexpr Type NZCV = Type::NZCVFlags;
constexpr Type Cond = Type::Cond;
constexpr Type Table = Type::Table;
constexpr Type AccType = Type::AccType;

static const std::array opcode_info{
#define OPCODE(name, type, ...) Meta{#name, type, {__VA_ARGS__}},
#define A32OPC(name, type, ...) Meta{#name, type, {__VA_ARGS__}},
#define A64OPC(name, type, ...) Meta{#name, type, {__VA_ARGS__}},
#include "./opcodes.inc"
#undef OPCODE
#undef A32OPC
#undef A64OPC
};

}  // namespace OpcodeInfo

// PVZ2: the same facts laid out flat. The translator asks for them several times per instruction.
namespace OpcodeInfo {

struct FlatMeta {
    Type type = Type::Void;
    size_t num_args = 0;
    std::array<Type, 4> arg_types{};
};

constexpr FlatMeta MakeFlat(Type type, std::initializer_list<Type> arg_types) {
    FlatMeta flat;
    flat.type = type;
    for (const Type arg_type : arg_types) {
        flat.arg_types[flat.num_args++] = arg_type;
    }
    return flat;
}

static constexpr std::array flat_info{
#define OPCODE(name, type, ...) MakeFlat(type, {__VA_ARGS__}),
#define A32OPC(name, type, ...) MakeFlat(type, {__VA_ARGS__}),
#define A64OPC(name, type, ...) MakeFlat(type, {__VA_ARGS__}),
#include "./opcodes.inc"
#undef OPCODE
#undef A32OPC
#undef A64OPC
};

}  // namespace OpcodeInfo

Type GetTypeOf(Opcode op) {
    return OpcodeInfo::flat_info[static_cast<size_t>(op)].type;
}

size_t GetNumArgsOf(Opcode op) {
    return OpcodeInfo::flat_info[static_cast<size_t>(op)].num_args;
}

Type GetArgTypeOf(Opcode op, size_t arg_index) {
    const auto& info = OpcodeInfo::flat_info[static_cast<size_t>(op)];
    return info.arg_types.at(arg_index < info.num_args ? arg_index : info.arg_types.size());
}

std::string GetNameOf(Opcode op) {
    return OpcodeInfo::opcode_info.at(static_cast<size_t>(op)).name;
}

}  // namespace Dynarmic::IR
