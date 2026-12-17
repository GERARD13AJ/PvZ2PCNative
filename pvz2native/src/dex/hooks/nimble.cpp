// SPDX-License-Identifier: MIT
/* com.ea.nimble.{Nimble, Utility, bridge.BaseNativeCallback, ...}
 *
 * EA Nimble framework hooks. Nimble is EA's mobile framework for telemetry,
 * analytics, push notifications, and ads, used in Reflourished (6.7.5+) and
 * modern EA mobile builds.
 *
 * In offline PC modding, none of Nimble's online telemetry or ads exist or are
 * desired. However, without explicit hooks, CppBridge and Nimble's Java-side
 * initialization queries fail and spam fatal-level logs:
 *   "CppBridge: Can't find class com.ea.nimble.bridge.BaseNativeCallback"
 *   "CppBridge: Can't find class com.ea.nimble.Utility"
 *
 * This occurs because:
 * 1) CppBridge and reflection code check class availability using Class.forName
 *    or ClassLoader.loadClass, which were unhooked and returned null (0).
 * 2) Methods that return String objects must return empty strings ("") rather
 *    than null to prevent std::string(const char*) constructor aborts in C++.
 * 3) Availability queries like isNimbleAvailable() should return false so the
 *    engine proceeds cleanly offline.
 */

#include <pvz2native/dex/dex.h>

namespace pvz2native {
namespace dex {
namespace {

constexpr const char *kJavaClass = "java/lang/Class";
constexpr const char *kJavaClassLoader = "java/lang/ClassLoader";
constexpr const char *kNimbleUtility = "com/ea/nimble/Utility";
constexpr const char *kNimbleBaseCallback = "com/ea/nimble/bridge/BaseNativeCallback";
constexpr const char *kNimbleNimble = "com/ea/nimble/Nimble";
constexpr const char *kNimbleAppEnv = "com/ea/nimble/ApplicationEnvironment";
constexpr const char *kNimbleSynergyEnv = "com/ea/nimble/SynergyEnvironment";
constexpr const char *kNimbleLog = "com/ea/nimble/Log";
constexpr const char *kNimbleILog = "com/ea/nimble/ILog";
constexpr const char *kNimbleIdentity = "com/ea/nimble/Identity";

void not_available(DexCall &d) { d.ret_bool(false); }
void ignored(DexCall &d) { d.ret(0); }
void empty_string(DexCall &d) { d.ret_string(""); }

void class_for_name(DexCall &d) {
    std::string name = d.string_arg(0);
    for (char &c : name) {
        if (c == '.') c = '/';
    }
    d.ret(d.c.rt->find_or_alloc_class(name));
}

void load_class(DexCall &d) {
    std::string name = d.string_arg(0);
    for (char &c : name) {
        if (c == '.') c = '/';
    }
    d.ret(d.c.rt->find_or_alloc_class(name));
}

void get_class_loader(DexCall &d) {
    d.ret(d.c.rt->alloc_fake_handle());
}

/* Log.getComponent() returns ILog, whose real implementation is LogImpl.
 * Keep one process-wide fake ILog object and implement the interface methods
 * explicitly so offline diagnostics never dispatch through a null object or
 * rely on accidental JNI defaults. */
void log_get_component(DexCall &d) {
    const std::uint32_t interface_class = d.c.rt->find_or_alloc_class(kNimbleILog);
    d.ret(d.c.rt->get_or_create_nimble_log(interface_class));
}

void log_silent_threshold(DexCall &d) { d.ret(700); }

}  // namespace

void register_nimble(HookTable &t) {
    /* Reflection / ClassLoader hooks so CppBridge can resolve classes */
    t.add(kJavaClass, "forName", class_for_name);
    t.add(kJavaClass, "getClassLoader", get_class_loader);
    t.add(kJavaClass, "getName", empty_string);
    t.add(kJavaClassLoader, "loadClass", load_class);
    t.add(kJavaClassLoader, "getSystemClassLoader", get_class_loader);

    /* Nimble Utility */
    t.add(kNimbleUtility, "isNimbleAvailable", not_available);
    t.add(kNimbleUtility, "getAppVersion", empty_string);
    t.add(kNimbleUtility, "getDeviceString", empty_string);
    t.add(kNimbleUtility, "getOsVersion", empty_string);
    t.add(kNimbleUtility, "getSDKVersion", empty_string);

    /* Nimble BaseNativeCallback */
    t.add(kNimbleBaseCallback, "isAvailable", not_available);

    /* Nimble Core */
    t.add(kNimbleNimble, "getComponent", ignored);
    t.add(kNimbleNimble, "getApplicationEnvironment", ignored);
    t.add(kNimbleNimble, "getSynergyEnvironment", ignored);

    /* Nimble ApplicationEnvironment */
    t.add(kNimbleAppEnv, "getApplicationLanguageCode", empty_string);
    t.add(kNimbleAppEnv, "getCarrier", empty_string);
    t.add(kNimbleAppEnv, "getEAHardwareId", empty_string);
    t.add(kNimbleAppEnv, "getMACAddress", empty_string);
    t.add(kNimbleAppEnv, "isDeviceRooted", not_available);

    /* Nimble SynergyEnvironment */
    t.add(kNimbleSynergyEnv, "getSynergyId", empty_string);
    t.add(kNimbleSynergyEnv, "getEaDeviceId", empty_string);

    /* Nimble Log / ILog / Identity. getComponent is static on Log but returns
     * an ILog object; its methods belong to ILog, not to the Log utility class. */
    t.add(kNimbleLog, "getComponent", log_get_component);
    t.add(kNimbleILog, "getLogFilePath", empty_string);
    t.add(kNimbleILog, "getThresholdLevel", log_silent_threshold);
    t.add(kNimbleILog, "setLogCallback", ignored);
    t.add(kNimbleILog, "setThresholdLevel", ignored);
    t.add(kNimbleILog, "writeWithSource", ignored);
    t.add(kNimbleILog, "writeWithTitle", ignored);
    t.add(kNimbleIdentity, "getAuthenticator", ignored);
}

}  // namespace dex
}  // namespace pvz2native
