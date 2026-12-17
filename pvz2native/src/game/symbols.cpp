// SPDX-License-Identifier: MIT
/* The per-version address tables, and the detection that picks one.
 *
 * Adding a release means adding one entry to kVersions below and nothing else:
 * no file outside this one holds an address into libPVZ2.so. To fill an entry,
 * decompile JNI_OnLoad and read its JNINativeMethod tables for the `native`
 * offsets, then take the two fingerprints with any hex viewer.
 *
 * Name every field you set (.native = {...}) and leave the rest out rather than
 * writing a 0 placeholder -- see GameSymbols for why a positional entry here is
 * a silent hazard. What an entry does NOT mention is unmapped, which is exactly
 * what 0 means to every reader of the table.
 */

#include <pvz2native/game/symbols.h>

#include <cstddef>
#include <cstdio>
#include <cstring>

namespace pvz2native {

const char *const kGameAppClass = "com/popcap/SexyAppFramework/AndroidGameApp";

namespace {

/* Every other field value-initialises to 0/nullptr, which is exactly what
 * "nothing is mapped" means -- and stays true when a field is added. */
const GameSymbols kUnknown{.version = "unknown"};

/* Element count of a class-name array, so no entry below has to spell out the
 * sizeof/sizeof and risk dividing by the wrong array. */
template <std::size_t N>
constexpr std::uint32_t kCount(const char *const (&)[N]) {
    return (std::uint32_t)N;
}

/* Native_GameAppInitialize's declared objects for 1.6.10 and 4.5.2, which share
 * the same eight-object signature -- the third being an AndroidFacebookDriver
 * that 9.6.1 no longer has. */
const char *const kGameAppInitArgsLegacy[] = {
    "com/popcap/SexyAppFramework/AndroidSurfaceView",
    "com/popcap/SexyAppFramework/AndroidHttpProxy",
    "com/popcap/SexyAppFramework/AndroidFacebookDriver",
    "com/popcap/SexyAppFramework/cloud/Cloud",
    "com/popcap/SexyAppFramework/GooglePlay/GooglePlayConnect",
    "com/popcap/SexyAppFramework/GooglePlay/GooglePlayAchievements",
    "com/popcap/SexyAppFramework/GooglePlay/GooglePlayLeaderboard",
    "com/popcap/SexyAppFramework/AndroidNotification",
};

/* Native_GameAppInitialize's declared objects for PvZ2 9.6.1, read off the JNI
 * signature in its JNINativeMethod entry:
 *   (Lcom/popcap/SexyAppFramework/AndroidSurfaceView;
 *    Lcom/popcap/SexyAppFramework/AndroidHttpProxy;
 *    Lcom/popcap/SexyAppFramework/cloud/Cloud;
 *    Lcom/popcap/SexyAppFramework/GooglePlay/GooglePlayConnect;
 *    Lcom/popcap/SexyAppFramework/GooglePlay/GooglePlayAchievements;
 *    Lcom/popcap/SexyAppFramework/GooglePlay/GooglePlayLeaderboard;
 *    Lcom/popcap/SexyAppFramework/AndroidNotification;)Z
 * Seven, not the eight of 1.6/4.5.2 -- AndroidFacebookDriver is gone. */
const char *const kGameAppInitArgs961[] = {
    "com/popcap/SexyAppFramework/AndroidSurfaceView",
    "com/popcap/SexyAppFramework/AndroidHttpProxy",
    "com/popcap/SexyAppFramework/cloud/Cloud",
    "com/popcap/SexyAppFramework/GooglePlay/GooglePlayConnect",
    "com/popcap/SexyAppFramework/GooglePlay/GooglePlayAchievements",
    "com/popcap/SexyAppFramework/GooglePlay/GooglePlayLeaderboard",
    "com/popcap/SexyAppFramework/AndroidNotification",
};

/* ROW 13.5.2: exact Native_GameAppInitialize signature from the JNINativeMethod
 * table at ELF file offset 0x2996a94. It declares eight object parameters; the
 * final one is SexyAppFrameworkActivity. Its thiz class is also
 * SexyAppFrameworkActivity (JNI registration owner), not AndroidGameApp. */
const char *const kGameAppInitArgs1352[] = {
    "com/popcap/SexyAppFramework/AndroidSurfaceView",
    "com/popcap/SexyAppFramework/AndroidHttpProxy",
    "com/popcap/SexyAppFramework/cloud/Cloud",
    "com/popcap/SexyAppFramework/GooglePlay/GooglePlayConnect",
    "com/popcap/SexyAppFramework/GooglePlay/GooglePlayAchievements",
    "com/popcap/SexyAppFramework/GooglePlay/GooglePlayLeaderboard",
    "com/popcap/SexyAppFramework/AndroidNotification",
    "com/popcap/SexyAppFramework/SexyAppFrameworkActivity",
};

const GameSymbols kVersions[] = {
    /* --- 1.6.10 (2013, armeabi-v7a) ------------------------------------- */
    {
        .version = "1.6.10",
        .native = {
            .game_app_initialize                = 0x9eaf98,
            .application_will_finish_launching  = 0x9ebfb8,
            .application_did_finish_launching   = 0x9ec0d8,
            .application_will_become_foreground = 0x9ec0f4,
            .application_did_become_active      = 0x9ec100,
            .on_surface_created                 = 0x9f1878,
            .on_surface_changed                 = 0x9f1914,
            .on_draw_frame                      = 0x9f1944,
            /* No PumpMessageQueue: onDrawFrame drains the queue itself. */
        },
        .surface_changed_pad = 2,
        .global = {
            .app        = 0xd55650, /* dword_D55650 -- LawnApp          */
            .app_driver = 0xdc8fd4, /* dword_DC8FD4 -- AndroidAppDriver */
        },
        .fn = {
            .string_ctor = 0xb75560, /* std::string(const char*, allocator) */
        },
        /* jni_native.http_transaction_error: 1.6 reaches the menu, left untouched.
         * patch: not mapped -- nothing is rewritten, so its store behaves exactly
         * as it always has.
         * probe: frame-gate offsets not located for 1.6. */
        .input = {
            .driver        = 68,
            .scaler        = 696,
            .touch_begin   = 192,
            .touch_end     = 196,
            .touch_stride  = 48,
            .multitouch    = 220,
            .touch_active  = 221,
            .scaler_fields = 176,
            .vt_touch_down = 432,
            .vt_touch_up   = 436,
            .vt_touch_move = 440,
        },
        .fingerprint_draw_frame    = 0xE59F0014E92D4800ull, /* PUSH {R11,LR}; LDR R0,=...        */
        .fingerprint_game_app_init = 0xE24DD094E92D4FF0ull, /* PUSH {R4-R11,LR}; SUB SP,SP,#0x94 */
        .game_app_init_args      = kGameAppInitArgsLegacy,
        .game_app_init_arg_count = kCount(kGameAppInitArgsLegacy),
    },

    /* --- 4.5.2 (2016, armeabi-v7a, 18MB) ---------------------------------
     *
     * Same ARM32 binary shape as 1.6 and the same eight natives with the same
     * JNI signatures, so nothing in runtime/ or engine/ needed to change to
     * reach it -- which was the whole point of splitting this table out.
     *
     * Only three natives are registered from JNI_OnLoad here (GameAppInitialize,
     * GameAppTeardown, getGooglePlayAPIKey); the rest live in two more
     * JNINativeMethod arrays at 0x10A6054 (lifecycle, 11 entries) and 0x10A610C
     * (surface, 3 entries), reached by following a data xref from each method
     * NAME string. That is the reliable way to find them in a stripped build --
     * do not try to recognise the functions themselves.
     *
     * Globals and the diagnostic field offsets are NOT mapped yet: they drive
     * only diagnostics/, which checks for 0 and stays quiet, so the boot does
     * not depend on them. */
    {
        .version = "4.5.2",
        .native = {
            .game_app_initialize                = 0xcc033c,
            .application_will_finish_launching  = 0xcc131c,
            .application_did_finish_launching   = 0xcc1420,
            .application_will_become_foreground = 0xcc142c,
            .application_did_become_active      = 0xcc1430,
            .on_surface_created                 = 0xcc7cf0,
            .on_surface_changed                 = 0xcc7d8c,
            .on_draw_frame                      = 0xcc7e60,
            .pump_message_queue                 = 0xcc7cd0,
        },
        .surface_changed_pad = 1, /* body reads r2/r3 -- plain static native */
        .global = {
            /* LawnApp is not located yet; the driver is the pointer
             * onSurfaceCreated and onDrawFrame dereference (1.6's dword_DC8FD4). */
            .app_driver = 0x117a734,
        },
        .jni_native = {
            /* HttpTransactionError: enqueues a failure via sub_CB9F80. */
            .http_transaction_error = 0xcded8c,
        },
        /* probe: the frame-gate field offsets are 9.6.1's; reading a 4.5.2 driver
         * at them printed plausible garbage, which is worse than printing
         * nothing. input: not mapped either. */
        .fingerprint_draw_frame    = 0xE59F1010E59F0010ull, /* LDR R0,[PC,#0x10]; LDR R1,[PC,#0x10] */
        .fingerprint_game_app_init = 0xE24DD084E92D4FF0ull, /* PUSH {R4-R11,LR}; SUB SP,SP,#0x84    */
        .game_app_init_args      = kGameAppInitArgsLegacy,
        .game_app_init_arg_count = kCount(kGameAppInitArgsLegacy),
    },

    /* --- 9.6.1 (PvZ2 Reflourished 1.3.1, armeabi-v7a, 30MB) ---------------
     *
     * The last Reflourished release that ships an armeabi-v7a build at all --
     * 1.4.2 is arm64-only, which this emulator cannot run. Both APKs are
     * versionCode 675, so main.675.com.ea.game.pvz2_rfl.obb pairs with either.
     *
     * First build with real DT_NEEDED dependencies: libc++_shared.so and
     * libNimble.so supply 119 of its 514 imports, so the loader maps them beside
     * libPVZ2.so rather than shimming them (see pvz2_elf_load).
     *
     * The natives were located by decoding the JNINativeMethod arrays whole. A
     * 12-byte table of pointers is self-similar under a 4-byte shift, so a
     * pattern scan reports every array three times with three different
     * apparent field orders and three different sets of function addresses --
     * the correct one is the one whose START ADDRESS is referenced by the code
     * that passes it to RegisterNatives. Three arrays, all {name, sig, fn},
     * separated by NULL words:
     *   0x1d0e960 (3) GameAppInitialize, GameAppTeardown, getGooglePlayAPIKey
     *   0x1d0e988 (1) createNativeApplicationLifecycleObserver
     *   0x1d0e998 (15) the lifecycle family
     *   0x1d0ea80 (6) the surface family + PumpMessageQueue
     *   0x1d10138 (5) the HTTP callbacks
     * Several lifecycle natives are one-instruction thunks -- 0x1277934 and
     * 0x1277938 are a bare `BX LR` -- which is why they sit 4 bytes apart and
     * looks like a misread but is not. */
    {
        .version = "9.6.1",
        .native = {
            .game_app_initialize                = 0x12768c4,
            .application_will_finish_launching  = 0x1277854,
            .application_did_finish_launching   = 0x1277938, /* a bare BX LR */
            .application_will_become_foreground = 0x1277944,
            .application_did_become_active      = 0x1277948,
            .on_surface_created                 = 0x127cc34,
            .on_surface_changed                 = 0x127ccd0,
            .on_draw_frame                      = 0x127cdcc,
            .pump_message_queue                 = 0x127cc24,
            .create_lifecycle_observer          = 0x1277000,
            .notify_surface_change              = 0x1277ad4, /* -> driver+326 */
            .notify_app_running                 = 0x1277ac0, /* -> driver+325 */
            .notify_focus_change                = 0x1277aac, /* -> driver+324 */
        },
        .surface_changed_pad = 1, /* body does MOV R5,R2 / MOV R4,R3 -- plain
                                   * static native, confirmed by disassembly,
                                   * as does Native_onOrientationChanged which
                                   * forwards r2/r3 straight into r0/r1 */
        .global = {
            /* LawnApp: the pointer sub_FC2A74 (the body of
             * Native_applicationWillFinishLaunching) `operator new`s and stores
             * before running the framework. Worth having beyond diagnostics:
             * the AndroidAppDriver lives at *(app + 8) -- SexyAppBase's
             * constructor puts it there (0x10d144c: BL ctor; STR r0,[r4,#8]) --
             * so this global reaches the driver even while the driver's OWN
             * global is still unpublished. */
            .app = 0x1d92a94,
            /* AndroidAppDriver: onDrawFrame and all three Native_Notify* natives
             * reach it through this one GOT slot (LDR r0,=off; LDR r0,[pc,r0]). */
            .app_driver = 0x1d9ce44,
        },
        .jni_native = {
            /* HttpTransactionError, 4th of the 5-entry HTTP array. */
            .http_transaction_error = 0x129eb68,
        },
        /* patch: not mapped -- the purchase-broker rewrites are 4.5.2 addresses
         * and mean nothing here. The store simply behaves as the engine's own
         * offline path dictates until they are found for this build. */
        .probe = {
            /* Byte flags read off onDrawFrame's body (0x12853e0) and
             * HandleApplicationDidBecomeActive (0x1281914). */
            .gate_skip_frame = 316,
            .gate_focus      = 324,
            .gate_running    = 325,
            .gate_surface    = 326,
            /* SexyAppBase's ctor: BL <driver ctor>; STR r0,[r4,#8] at 0x10d144c. */
            .app_driver_field = 8,
            /* From the {offset_to_top, typeinfo} header preceding it, typeinfo
             * RTTI name "N4Sexy16AndroidAppDriverE". */
            .driver_vtable = 0x1d0eb90,
            .publish_slot  = 0x1d0ecdc,
            .publish_thunk = 0x128277c, /* stores `this` into the driver global */
            /* Sexy::AndroidAsyncIOFileDriver, created and stored by SexyAppBase's
             * constructor ~20 lines before it builds the app driver. Named from
             * the RTTI its vtable (0x1d0fddc) points at. */
            .file_driver = 0x1d96db0,
        },
        /* input: not mapped for this build. */
        .fingerprint_draw_frame    = 0xE79F0000E59F0004ull, /* LDR R0,[PC,#4]; LDR R0,[PC,R0]     */
        .fingerprint_game_app_init = 0xE28DB01CE92D4FF0ull, /* PUSH {R4-R11,LR}; ADD R11,SP,#0x1C */
        .game_app_init_args      = kGameAppInitArgs961,
        .game_app_init_arg_count = kCount(kGameAppInitArgs961),
    },

    /* --- Reflourished 1.4.2 (versionCode 675, AArch64 / ELF64) ------------
     *
     * The 64-bit ARM64 build of PvZ 2 Reflourished 1.4.2. Uses AArch64
     * instructions and ELF64 format. Natives discovered via JNINativeMethod
     * stack construction in JNI_OnLoad (0x01664250). */
    {
        .version = "1.4.2-arm64",
        .arch = ElfArch::ARM64,
        .native = {
            .game_app_initialize                = 0x016649fc,
            .application_will_finish_launching  = 0x01665768,
            .application_did_finish_launching   = 0x016658a4,
            .application_will_become_foreground = 0x016658b0,
            .application_did_become_active      = 0x016658b4,
            .on_surface_created                 = 0x0166be60,
            .on_surface_changed                 = 0x0166bf4c,
            .on_draw_frame                      = 0x0166c038,
            .pump_message_queue                 = 0x0166be54,
            .create_lifecycle_observer          = 0x01664e5c,
            .notify_surface_change              = 0x01665b18,
            .notify_app_running                 = 0x01665b08,
            .notify_focus_change                = 0x01665af8,
        },
        .surface_changed_pad = 1, /* JNI static methods take (JNIEnv*, jclass) before width/height */
        .fingerprint_draw_frame    = 0xf9472900900079c8ull,
        .fingerprint_game_app_init = 0xa9186ffcd10783ffull,
        .game_app_init_args      = kGameAppInitArgs961,
        .game_app_init_arg_count = kCount(kGameAppInitArgs961),
    },

    /* --- 8.8.1 ROW (versionCode 563, armeabi-v7a / ARM32) ----------------
     *
     * The last international build with generic World Keys. Read off the
     * user's own APK (lib/armeabi-v7a/libPVZ2.so, sha256 390997e3...16d1,
     * 29215476 bytes) by following the method-NAME strings to their
     * JNINativeMethod triples, exactly as for 9.6.1:
     *   0x1b69fe8 (3)  GameAppInitialize, GameAppTeardown, getGooglePlayAPIKey
     *   0x1b6a010 (15) the lifecycle family + Notify*
     *   0x1b6a108 (4)  the surface family + PumpMessageQueue
     *   0x1b6babc      HttpTransactionError(J)V
     * GameAppInitialize carries 9.6.1's seven-object signature, character for
     * character. onDrawFrame and the three Native_Notify* thunks all load the
     * AndroidAppDriver from the same global (LDR r0,=off; LDR r0,[pc,r0]):
     * 0x11b09e0+8+0xa4bd84 = 0x11abd50+8+0xa50a14 = 0x1bfc76c. The gate bytes
     * are 9.6.1's: the frame body (0x11b8e60) tests +0x13c and the Notify
     * targets (0x11b67c4/cc/d4) store +0x144/+0x145/+0x146. onSurfaceChanged
     * opens with MOV R5,R2 / MOV R4,R3, so one pad word as in 9.6.1.
     * The LawnApp global and the purchase patches are NOT mapped. */
    {
        .version = "8.8.1-row-arm32",
        .native = {
            .game_app_initialize                = 0x11aabc8,
            .application_will_finish_launching  = 0x11abaf0,
            .application_did_finish_launching   = 0x11abbd4,
            .application_will_become_foreground = 0x11abbe0,
            .application_did_become_active      = 0x11abbe4, /* B 0x11b5cfc */
            .on_surface_created                 = 0x11b0844,
            .on_surface_changed                 = 0x11b08e0,
            .on_draw_frame                      = 0x11b09dc,
            .pump_message_queue                 = 0x11b0834,
            .create_lifecycle_observer          = 0x11ab304,
            .notify_surface_change              = 0x11abd70, /* -> driver+0x146 */
            .notify_app_running                 = 0x11abd5c, /* -> driver+0x145 */
            .notify_focus_change                = 0x11abd48, /* -> driver+0x144 */
        },
        .surface_changed_pad = 1,
        .global = {
            .app_driver = 0x1bfc76c,
        },
        .jni_native = {
            .http_transaction_error = 0x11d8238,
        },
        .probe = {
            .gate_skip_frame = 0x13C,
            .gate_focus      = 0x144,
            .gate_running    = 0x145,
            .gate_surface    = 0x146,
        },
        .fingerprint_draw_frame    = 0xE79F0000E59F0004ull, /* LDR R0,[PC,#4]; LDR R0,[PC,R0]     */
        .fingerprint_game_app_init = 0xE28DB01CE92D4FF0ull, /* PUSH {R4-R11,LR}; ADD R11,SP,#0x1C */
        .game_app_init_args      = kGameAppInitArgs961,
        .game_app_init_arg_count = kCount(kGameAppInitArgs961),
        /* From the APK's own binary AndroidManifest.xml. */
        .app_version_code = 563,
        .app_version_name = "8.8.1",
    },

    /* --- 13.5.2 ROW (armeabi-v7a / ARM32) -------------------------------
     *
     * This entry is derived from the exact installed libPVZ2.so:
     * - GameAppInitialize is the RegisterNatives entry at .data.rel.ro
     *   file offset 0x2996a94, signature with eight object parameters.
     * - The surface and frame natives are the three adjacent entries at
     *   .data.rel.ro 0x2996b68, 0x2996b74 and 0x2996b80.
     * - The first 8 bytes at both entrypoints are recorded below and checked
     *   again by game_symbols_detect() before any version-specific call.
     * No guessed offsets from older releases are reused. */
    {
        .version = "13.5.2-row-arm32",
        .native = {
            .game_app_initialize                = 0x21612dc,
            .application_will_finish_launching  = 0x216096c,
            .application_did_finish_launching   = 0x216097c,
            .application_will_become_foreground = 0x21609a8,
            .application_did_become_active      = 0x21609b8,
            .on_surface_created                 = 0x2167874,
            .on_surface_changed                 = 0x2167ab0,
            .on_draw_frame                      = 0x2167bbc,
            .create_lifecycle_observer          = 0x21612cc,
            /* No Native_PumpMessageQueue, NotifySurfaceChange,
             * NotifyAppRunning or NotifyFocusChange name is present in the
             * exact binary's Native_* method strings. */
            .set_network_status                 = 0x21aec5c,
        },
        .surface_changed_pad = 1,
        .global = {
            /* NOT the LawnApp. 0x02a9a764 is a static-initialisation GUARD
             * byte, proven by disassembling libPVZ2.so .init_array[1176]
             * (Thumb entry 0x02334d08):
             *
             *   ldr  r0,[pc]; add r0,pc          -> 0x02a9a764
             *   ldrb r1,[r0]; lsls r1,r1,#31; it ne; bxne lr   (already done?)
             *   ldr  r1,[pc]; add r1,pc          -> 0x02a9a758
             *   strd r2,r2,[r1]; str r2,[r1,#8]   (zero 12 bytes at 0x02a9a758)
             *   movs r1,#1; str r1,[r0]           (guard = 1)
             *
             * So 0x02a9a758 is a 12-byte static object (.bss) and 0x02a9a764 is
             * its `static bool initialised` flag. Reading *(guard+8) therefore
             * printed guest low memory as if it were a LawnApp field. Mapped as
             * 0 -- "not mapped for this version" -- so the probe says nothing
             * rather than something plausible and wrong.
             * TODO(evidence): locate the real LawnApp store from the ARM-mode
             * body that Native_applicationWillFinishLaunching (0x0216096c, an ARM
             * thunk) tail-branches to, 0x01c82470. */
            .app = 0,

            /* AndroidAppDriver global (published by AndroidAppDriver::SexyAppRun).
             * Needed by the frame-gate probe to read gate bytes directly.
             * The AndroidAppDriver global is at ELF VA 0x02a9a798
             * (runtime 0x02b9a798). */
            .app_driver = 0x02a9a798,
        },
        .jni_native = {
            /* From the exact AndroidHttpTransaction JNINativeMethod table:
             * HttpTransactionError(J)V -> ARM32 function at file/VA 0x021B0640.
             * Its R_ARM_RELATIVE relocation and disassembly were checked in
             * ROW 13.5.2's own libPVZ2.so. The handler enqueues the native
             * failure event; this lets offline requests fail through the
             * game's normal message queue instead of hanging indefinitely. */
            .http_transaction_error = 0x021B0640,
        },
        .probe = {
            /* Frame-gate byte offsets in AndroidAppDriver (from onDrawFrame
             * and HandleApplicationDidBecomeActive disassembly).
             * These are ARM32 byte offsets within the AndroidAppDriver object.
             * Found by analyzing onDrawFrame and HandleApplicationDidBecomeActive
             * in the 13.5.2 ELF at VA 0x02167bbc and 0x021609b8. */
            .gate_skip_frame = 0x13C,   /* byte 316 - skip frame flag */
            .gate_focus      = 0x144,   /* byte 324 - focus flag */
            .gate_running    = 0x145,   /* byte 325 - running flag */
            .gate_surface    = 0x146,   /* byte 326 - surface flag */
            /* SexyAppBase's constructor stores AndroidAppDriver at
             * *(app + app_driver_field). In 13.5.2, the driver is at offset 0x8
             * from the LawnApp (SexyAppBase) object, same as 9.6.1. */
            .app_driver_field = 8,
            /* AndroidAppDriver vtable base (from {offset_to_top, typeinfo}
             * header with RTTI name "N4Sexy16AndroidAppDriverE").
             * Located at ELF VA 0x0299acf0 in .data.rel.ro. */
            .driver_vtable = 0x0299acf0,
            /* Vtable slot index for the thunk that publishes `this` into the
             * driver global (SexyAppRun). In 13.5.2, the publish thunk is at
             * slot 6 (offset 0x18 from vtable base). */
            .publish_slot = 0x18,
            /* The publish thunk itself (stores `this` into the driver global).
             * Located at ELF VA 0x02161234 (ARM32 function in .text). */
            .publish_thunk = 0x02161234,
            /* Sexy::AndroidAsyncIOFileDriver global, created by SexyAppBase's
             * constructor ~20 lines before the app driver. Named from its
             * RTTI vtable. The global pointer is at ELF VA 0x02a9a794
             * (runtime 0x02b9a794). Its vtable is at 0x0299c530. */
            .file_driver = 0x02a9a794,
        },
        .input = {
            /* Touch diagnostic field offsets in AndroidAppDriver / touch scaler.
             * TODO: locate from ELF. */
            .driver        = 0,
            .scaler        = 0,
            .touch_begin   = 0,
            .touch_end     = 0,
            .touch_stride  = 0,
            .multitouch    = 0,
            .touch_active  = 0,
            .scaler_fields = 0,
            .vt_touch_down = 0,
            .vt_touch_up   = 0,
            .vt_touch_move = 0,
        },
        .fingerprint_draw_frame    = 0xE79F0000E59F0024ull,
        .fingerprint_game_app_init = 0xE28DB01CE92D4FF0ull,
        .game_app_init_args      = kGameAppInitArgs1352,
        .game_app_init_arg_count = kCount(kGameAppInitArgs1352),
        .game_app_class = "com/popcap/SexyAppFramework/SexyAppFrameworkActivity",
        /* From the package's own manifest (XAPK manifest.json:
         * version_code 1064, version_name 13.5.2). */
        .app_version_code = 1064,
        .app_version_name = "13.5.2",
    },
};

const GameSymbols *g_active = &kUnknown;

/* Reads the 8 bytes at a .so offset as a little-endian u64, or 0 if the offset
 * lies outside the loaded image. */
std::uint64_t fingerprint_at(const pvz2_elf_image_t *img, std::uint32_t offset) {
    const std::uint64_t addr = (std::uint64_t)img->so_base + offset;
    if (offset == 0 || addr + 8 > img->mem_size) return 0;
    std::uint64_t v = 0;
    std::memcpy(&v, &img->mem[addr], 8);
    return v;
}

bool matches(const pvz2_elf_image_t *img, const GameSymbols &v) {
    if ((img->is_64bit != 0) != (v.arch == ElfArch::ARM64)) return false;
    return fingerprint_at(img, v.native.on_draw_frame) == v.fingerprint_draw_frame &&
           fingerprint_at(img, v.native.game_app_initialize) == v.fingerprint_game_app_init;
}

}  // namespace

const GameSymbols &sym() { return *g_active; }

bool game_symbols_detect(const pvz2_elf_image_t *img) {
    if (img == nullptr) return false;

    for (const GameSymbols &v : kVersions) {
        if (!matches(img, v)) continue;
        g_active = &v;
        std::printf("pvz2: [version] libPVZ2.so identified as %s (onDrawFrame at 0x%x, verified)\n",
                    v.version, v.native.on_draw_frame);
        return true;
    }

    /* Not a version we know. Say exactly what was expected and what is
     * actually there, because that difference is the whole of the work needed
     * to add the build -- and booting on a guess would call whatever function
     * happens to live at another release's offsets. */
    std::printf("pvz2: [version] this libPVZ2.so matches no known build (%u MB image, %u imports)\n",
                (unsigned)(img->so_span >> 20), img->trampoline_count);
    for (const GameSymbols &v : kVersions) {
        std::printf("pvz2: [version]   tried %-8s: onDrawFrame 0x%x expected %016llx, found %016llx\n",
                    v.version, v.native.on_draw_frame,
                    (unsigned long long)v.fingerprint_draw_frame,
                    (unsigned long long)fingerprint_at(img, v.native.on_draw_frame));
    }
    std::printf("pvz2: [version] add an entry to kVersions in src/game/symbols.cpp to support it\n");
    return false;
}

}  // namespace pvz2native
