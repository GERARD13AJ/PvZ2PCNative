// SPDX-License-Identifier: MIT
#ifndef PVZ2NATIVE_DIAGNOSTICS_CRASH_HANDLER_H
#define PVZ2NATIVE_DIAGNOSTICS_CRASH_HANDLER_H

#ifdef _WIN32
#include <stdint.h>
#include <stddef.h>
#include <pvz2native/runtime/guest_trace.h>

#define PVZ2_CRASH_DUMP_PATH_CAPACITY 260

typedef struct pvz2_crash_dump_metadata {
    uint32_t version;
    uint32_t session_id;
    uint32_t exception_code;
    uint32_t thread_id;
    uintptr_t exception_address;
    char event_log_path[PVZ2_CRASH_DUMP_PATH_CAPACITY];
    pvz2_guest_trace_crash_state world_keys;
} pvz2_crash_dump_metadata;

#ifdef __cplusplus
extern "C" {
#endif

void pvz2_install_crash_handler(void);
void pvz2_crash_set_event_log_path(const char *path, uint32_t session_id);
void pvz2_crash_set_fastmem_window(const void *base, size_t size);
int pvz2_crash_write_test_dump(const char *path);

#ifdef __cplusplus
}
#endif
#endif

#endif
