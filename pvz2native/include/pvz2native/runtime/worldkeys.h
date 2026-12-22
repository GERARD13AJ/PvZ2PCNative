/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_RUNTIME_WORLDKEYS_H
#define PVZ2NATIVE_RUNTIME_WORLDKEYS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Keysplosion 5.3.1 World Keys (host-side), built on the game's own systems.
 *
 * The first completed Egypt Gargantuar level (5.3.1's "Day 8"; Day 6 =
 * egypt6 = pp.dat "wmed" world 2 event 6 in 13.5.2) grants 10 World Keys. Each key opens one of the ten worlds after Egypt,
 * in any order, by adding that world's "<world>_stargate_start" feature id to
 * pp.dat "gf" -- the same feature the game grants with a world key. See
 * worldkeys.cpp for the evidence. Gated by [mods] keysplosion = 1 (default off,
 * original game); 13.5.2 only. Per-save state: <userdata>/worldkeys_state.json. */

/* Runs the host-side self-test on a disposable work directory. If
 * <workdir>/userdata/pp.dat exists, the profile flow (detect + patch)
 * runs on that disposable copy too. Prints PASS/FAIL lines. Returns 0 on
 * success, 1 on failure. Independent from config.ini. */
int pvz2_worldkeys_selftest(const char *workdir);

/* Session hooks called by session.cpp. */
int pvz2_worldkeys_session_begin(const char *userdata_dir);
void pvz2_worldkeys_frame_tick(int frame_index);
void pvz2_worldkeys_session_end(void);

/* Host API, also used by tests and the in-game overlay (Mod Menu). */
int pvz2_worldkeys_level_victory(const char *level_id);
int pvz2_worldkeys_open_world(const char *world_id);
/* Outcome of the last opened world inside the running game: 1 = the game has
 * it already, -1 = it opens on the next start, 0 = still pending. */
int pvz2_worldkeys_live_result(void);
int pvz2_worldkeys_keys_held(void);
int pvz2_worldkeys_is_unlocked(const char *world_id);
/* What the world map should show now (see mods/worldkeys_map.h). */
enum {
    PVZ2_WORLDKEYS_MAP_NONE = 0,
    PVZ2_WORLDKEYS_MAP_COUNTER, /* a map with the coin bar is in front */
    PVZ2_WORLDKEYS_MAP_USE_KEY  /* a locked world's preview window is open and there is a key */
};
int pvz2_worldkeys_map_view(int *keys);
/* How much the game's own white fade covers the screen now, 0 to 1. */
float pvz2_worldkeys_map_fade(void);
/* Spends one key on the centred world once its preview window has closed. */
void pvz2_worldkeys_map_use_key(void);
/* 1 while the module is active for this session (enabled + supported version). */
int pvz2_worldkeys_available(void);
/* 1 once the Keysplosion reward (10 keys) was granted in this save. */
int pvz2_worldkeys_claimed(void);

#ifdef __cplusplus
}
#endif

#endif /* PVZ2NATIVE_RUNTIME_WORLDKEYS_H */
