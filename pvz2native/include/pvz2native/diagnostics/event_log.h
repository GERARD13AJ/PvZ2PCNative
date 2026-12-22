/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_DIAGNOSTICS_EVENT_LOG_H
#define PVZ2NATIVE_DIAGNOSTICS_EVENT_LOG_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Real-time event log (next to the executable).
 *
 * M0.8.54 introduced the format; M0.8.55 keeps it and adds:
 *   - detail modes NORMAL / DETAILED / DEEP / SPECIALIZED and category filters;
 *   - session id, per-event sequence number and correlation ids in details;
 *   - unique per-session names (log_<session-id>.log) and exclusive part files
 *     (log_<session-id>.part-NNN.log) on size rotation; existing logs are never
 *     replaced or deleted;
 *   - a summary footer
 *     with event counts and the measured cost of logging;
 *   - identity comment (engine, exe, runtime, version).
 * M0.8.62 adds self-verification (format 3):
 *   - every footer (final and each rotated part, reason=rotate) carries the
 *     SHA-256 of all bytes written before the footer line (sha256=...), so
 *     tools/log_verify.py can prove the file was not cut or altered;
 *   - category VERIFY records what the engine checked (startup paths, save
 *     file hashes at start/end, age persistence state).
 *
 * One line per event, always with nanosecond time columns:
 *   UTC wall clock (YYYY-MM-DDTHH:MM:SS.nnnnnnnnnZ) | seconds since open |
 *   frame number | host thread id | CATEGORY | event : seq=N [cid=N] details
 *
 * Safe from any thread; all functions do nothing when the log is closed. */

#define PVZ2_EVENT_LOG_FORMAT 3

enum {
    PVZ2_EVENT_LOG_NORMAL = 1,       /* sessions and important events only */
    PVZ2_EVENT_LOG_DETAILED = 2,     /* + input, Java, guest lines, native calls, resources */
    PVZ2_EVENT_LOG_DEEP = 3,         /* + every import trace (with [log] trace = 1), call arguments */
    PVZ2_EVENT_LOG_SPECIALIZED = 4,  /* + World Keys, saves, resources, store, progress; no engine noise */
    PVZ2_EVENT_LOG_DISCOVERY = 5,    /* investigate unknown elements: functions, objects, structures, new systems */
    PVZ2_EVENT_LOG_FORENSIC = 6     /* intensive temporary capture for one operation, failure or hard sequence */
};

/* Options are read by pvz2_event_log_open; call them after loading config.
 * `categories`: comma list of categories to keep (empty = all allowed by mode).
 * `exclude`: comma list of categories to drop (CRASH is always kept).
 * `max_bytes`: rotate to a new session part when the active log reaches this
 *              size; 0 disables size-based rotation. */
void pvz2_event_log_set_options(int mode, const char *categories, const char *exclude,
                                unsigned long long max_bytes);

void pvz2_event_log_open(const char *path);
/* Adds/updates the "# identity:" comment. NULL/empty fields are left blank. */
void pvz2_event_log_identity(const char *engine, const char *exe, const char *version, const char *so);
/* Writes the "# end:" summary (counts, bytes, rotations, measured cost and
 * the SHA-256 seal of everything before that line) once per part. Rotation
 * closes the previous part with reason=rotate before opening the next one. */
void pvz2_event_log_footer(const char *reason);
void pvz2_event_log_close(void);
void pvz2_event_log_flush(void);
int pvz2_event_log_enabled(void);
int pvz2_event_log_mode(void);
void pvz2_event_log_path(char *out, size_t cap);
void pvz2_event_log_snapshot(const char *path);
void pvz2_event_log_set_frame(unsigned frame);
uint32_t pvz2_event_log_session_id(void);

typedef struct pvz2_event_log_stats {
    uint64_t write_errors;
    uint64_t lost_events;
    uint64_t snapshot_errors;
    uint64_t rotations;
} pvz2_event_log_stats;
void pvz2_event_log_get_stats(pvz2_event_log_stats *out);

#if defined(PVZ2_EVENT_LOG_TESTING)
enum {
    PVZ2_EVENT_LOG_TEST_FAIL_OPEN = 1,
    PVZ2_EVENT_LOG_TEST_FAIL_WRITE = 2,
    PVZ2_EVENT_LOG_TEST_FAIL_ROTATION = 3,
    PVZ2_EVENT_LOG_TEST_FAIL_SNAPSHOT = 4,
    PVZ2_EVENT_LOG_TEST_FAIL_CLOSE = 5
};
void pvz2_event_log_test_fail_next(int operation);
#endif

/* Writes one event line. `details` may be empty or NULL. */
void pvz2_event_log_write(const char *category, const char *event, const char *details);
/* Same, with printf-style details (max 1500 bytes; longer text is cut). */
void pvz2_event_log_printf(const char *category, const char *event, const char *fmt, ...);

/* Correlation scope for one thread: begin writes an event and tags it and the
 * following events of this thread with the same cid; end writes its event with
 * the same cid and closes the scope (supports nesting, depth 8). */
uint32_t pvz2_event_log_begin(const char *category, const char *event, const char *fmt, ...);
void pvz2_event_log_end(const char *category, const char *event, const char *fmt, ...);

#ifdef __cplusplus
}
#endif

#endif
