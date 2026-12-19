/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_MODS_MOD_MENU_RESOURCES_H
#define PVZ2NATIVE_MODS_MOD_MENU_RESOURCES_H

#ifdef __cplusplus
extern "C" {
#endif

/* Built-in Mod Menu mod: "huge spendable balance" for coins and gems.
 *
 * The player asks for the amount inside the Mod Menu; the request is stored in
 * <userdata>/mod_menu_requests.ini and applied by the engine at the next start,
 * BEFORE the game reads pp.dat. Only the two RTON balances ("c" coins, "g"
 * gems) are rewritten, with a backup copy and an atomic replace. This is a
 * one-shot huge spendable amount, not an auto-refilling infinite balance. */
#define PVZ2_MOD_MENU_RESOURCE_AMOUNT 99999999LL

int pvz2_mod_menu_queue_resources(const char *userdata_dir, int set_coins, int set_gems,
                                  long long amount);
int pvz2_mod_menu_cancel_pending(const char *userdata_dir);
/* Returns 1 and fills requested amounts (0 = not requested), 0 if no request,
 * -1 if the request file exists but cannot be read. */
int pvz2_mod_menu_pending_resources(const char *userdata_dir, long long *coins, long long *gems);
/* Returns 0 and fills the real current balances from pp.dat, -1 on failure. */
int pvz2_mod_menu_read_balances(const char *userdata_dir, long long *coins, long long *gems);
/* Applies a queued request when the Mod Menu mod is enabled: 1 = applied,
 * 0 = nothing to do (or mod disabled), -1 = error (logged, request kept). */
int pvz2_mod_menu_apply_pending(int mod_menu_enabled, const char *userdata_dir);

#ifdef __cplusplus
}
#endif

#endif
