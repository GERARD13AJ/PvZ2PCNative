// SPDX-License-Identifier: MIT
/* com.popcap.SexyAppFramework.SexyAppFrameworkActivity
 *
 * The Activity itself. The engine only asks it one thing that matters, but it
 * is the single most important call in the whole boot.
 */

#include <pvz2native/dependencies/vfs.h>
#include <pvz2native/dex/dex.h>

namespace pvz2native {
namespace dex {
namespace {

constexpr const char *kClass = "com/popcap/SexyAppFramework/SexyAppFrameworkActivity";
constexpr const char *kClassPvZ2 = "com/popcap/PvZ2/PvZ2GameActivity";

/* static String FrameworkInfo_SysGetMainExpansionFilePath()
 *
 * The engine asks Java for the .obb path and then opens it with plain libc --
 * THIS is how the RSB reaches memory (doc 9.23). The real Java
 * (SexyAppFrameworkActivity.java:289) resolves it through the APK-expansion
 * downloader database to /storage/.../Android/obb/<pkg>/main.7.<pkg>.obb.
 *
 * Note the leading slash: ResStreamsManager::LoadRSB only uses a path verbatim
 * when it starts with '/', and otherwise treats it as a relative resource name
 * to be routed through the Java asset API. obb_guest_path() preserves that;
 * vfs::translate() strips the slash again on the way to the host. */
void main_expansion_file_path(DexCall &d) {
    d.ret_string(vfs::obb_guest_path());
}

void ret_true(DexCall &d) { d.ret_bool(true); }
void ret_false(DexCall &d) { d.ret_bool(false); }

}  // namespace

void register_framework_activity(HookTable &t) {
    t.add(kClass, "FrameworkInfo_SysGetMainExpansionFilePath", main_expansion_file_path);
    t.add(kClassPvZ2, "FrameworkInfo_SysGetMainExpansionFilePath", main_expansion_file_path);

    t.add(kClass, "expansionFileDelivered", ret_true);
    t.add(kClassPvZ2, "expansionFileDelivered", ret_true);

    t.add(kClass, "isGooglePlayExpansionEnabled", ret_true);
    t.add(kClassPvZ2, "isGooglePlayExpansionEnabled", ret_true);

    t.add(kClass, "needsToUpdateDB", ret_false);
    t.add(kClassPvZ2, "needsToUpdateDB", ret_false);

    t.add(kClass, "fetchExpansionFile", ret_true);
    t.add(kClassPvZ2, "fetchExpansionFile", ret_true);

    t.add(kClass, "needToDownloadExpansionFile", ret_false);
    t.add(kClassPvZ2, "needToDownloadExpansionFile", ret_false);
}

}  // namespace dex
}  // namespace pvz2native
