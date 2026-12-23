/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_RUNTIME_INTERNAL_H
#define PVZ2NATIVE_RUNTIME_INTERNAL_H

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

#include <dynarmic/interface/A32/config.h>
#include <pvz2native/elf32/elf32_loader.h>
#include <pvz2native/runtime/dynarmic_config.h>
#include <pvz2native/runtime/guest_runtime.h>

namespace pvz2native {
namespace runtime {

using Pvz2PageTable = std::array<std::uint8_t *, Dynarmic::A32::UserConfig::NUM_PAGE_TABLE_ENTRIES>;

extern std::atomic<std::uint32_t> g_slice_override;
extern std::atomic<pvz2_host_pump_fn> g_host_pump;
extern std::vector<ImportHandler> g_import_handlers;
extern pvz2_elf_image_t *g_image;
/* Replaces ARM instructions, between frames on the game thread, and drops what
 * was already translated from them. */
void write_guest_code(std::uint32_t addr, const std::uint32_t *words, int count);
extern GuestRuntime *g_runtime;
extern CallStats g_last_call_stats;
extern std::unique_ptr<Pvz2PageTable> g_page_table;

ImportHandler resolve_import(std::uint32_t idx);

} // namespace runtime
} // namespace pvz2native

#endif
