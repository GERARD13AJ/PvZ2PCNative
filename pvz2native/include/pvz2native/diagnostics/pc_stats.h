/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_DIAGNOSTICS_PC_STATS_H
#define PVZ2NATIVE_DIAGNOSTICS_PC_STATS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* M0.8.58: state of the PC for the event log (category PERF).
 *
 * Writes "key=value" pairs describing the machine since the previous call:
 *   cpu_sys      whole-PC CPU use, % of all cores (GetSystemTimes)
 *   cpu_proc     this process, % of all cores; threads, hottest thread % of one core
 *   ram_used/ram_total (MiB), ram_load %; proc_ws / proc_private (MiB)
 *   gpu_*        NVIDIA only, read from the driver's own nvml.dll when present:
 *                utilization %, memory controller %, temperature C, VRAM used/total MiB,
 *                graphics/memory clock MHz, power W, fan %
 * Fields that cannot be measured are written as "unavailable" (for example
 * gpu=unavailable(no nvml.dll)); nothing is estimated. CPU temperature is not
 * readable without admin rights and is not reported. Windows only; elsewhere
 * writes "pc=unsupported". Not thread-safe: call from one thread. */
void pvz2_pc_stats_line(char *out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif
