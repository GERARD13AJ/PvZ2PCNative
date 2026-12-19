/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_DIAGNOSTICS_VERIFY_H
#define PVZ2NATIVE_DIAGNOSTICS_VERIFY_H

#ifdef __cplusplus
extern "C" {
#endif

/* M0.8.62: verification events in log.log (category VERIFY).
 *
 * pvz2_verify_startup() is called once after the event log is open:
 *   - VERIFY startup : the configured files/directories exist and are usable;
 *   - VERIFY saves / VERIFY save_file : size and SHA-256 of the save files in
 *     userdata (pp.dat, global_save_data, local_profiles,
 *     nimble_persistence.json, worldkeys_state.json, global_save_data.hash)
 *     before the game reads or writes anything, so a log shows the starting
 *     save state.
 * pvz2_verify_shutdown() is called on the clean exit path before the log
 * footer: the same inventory with when=end, so start and end can be compared
 * (a changed save, an unchanged save, or a missing file is plain to see).
 *
 * All functions do nothing when the event log is disabled. */
void pvz2_verify_startup(void);
void pvz2_verify_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif
