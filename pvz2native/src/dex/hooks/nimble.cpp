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
#include <pvz2native/elf32/elf32_loader.h>

#include <cstdint>
#include <map>
#include <mutex>
#include <string>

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

/* --- Nimble notifications (8.8.1) -------------------------------------------
 *
 * Nimble's C++ NotificationCenter registers each listener with Java: it builds
 * a com.ea.nimble.bridge.BaseNativeCallback(int id) and passes it, with the
 * notification name, to Utility.registerReceiver. Java then delivers a
 * notification by calling the exported native
 * Java_com_ea_nimble_bridge_BaseNativeCallback_nativeCallback(env, thiz, id,
 * Object[] {name, data}); the C++ BridgeNotificationCallback reads params[0] as
 * the name and skips a null params[1].
 *
 * Only one notification is answered: componentIndependentSetupFinished, which
 * Nimble's Java side posts once its own local component setup has run -- it
 * needs no network. 8.8.1's NimbleLifecycleDriverImpl sets its "ready" flag on
 * it, and NimbleAgeVerificationService::setAge does nothing until that flag is
 * set, which is what left the game waiting after the age gate. */
constexpr const char *kComponentSetupFinished =
    "nimble.notification.componentIndependentSetupFinished";
constexpr const char *kNativeCallbackSymbol =
    "Java_com_ea_nimble_bridge_BaseNativeCallback_nativeCallback";

std::mutex g_callback_lock;
std::map<std::uint32_t, std::uint32_t> g_callback_ids; /* jobject -> callback id */

void base_callback_ctor(DexCall &d) {
    std::lock_guard<std::mutex> lk(g_callback_lock);
    g_callback_ids[d.thiz] = d.arg(0);
    d.ret(0);
}

void deliver_notification(DexCall &d, std::uint32_t receiver, std::uint32_t id,
                          const std::string &name) {
    const std::uint32_t fn = pvz2_elf32_find_symbol(d.c.img, kNativeCallbackSymbol);
    if (fn == 0) {
        d.c.log("[nimble] %s not in the image -- %s not delivered", kNativeCallbackSymbol,
                name.c_str());
        return;
    }
    const std::uint32_t params = d.c.rt->heap.alloc(8);
    if (params == 0) return;
    d.c.write32(params, d.c.dup_cstr(name));
    d.c.write32(params + 4, 0); /* no data: the bridge skips a null map */
    set_array_length(params, 2);
    d.c.log("[nimble] delivering %s to callback id=%u", name.c_str(), id);
    const std::uint32_t args[4] = {kJniEnvPtrAddr, receiver, id, params};
    d.c.call_guest(fn, args, 4);
}

void register_receiver(DexCall &d) {
    const std::string name = d.string_arg(0);
    const std::uint32_t receiver = d.arg(1);
    std::uint32_t id = 0;
    bool known = false;
    {
        std::lock_guard<std::mutex> lk(g_callback_lock);
        auto it = g_callback_ids.find(receiver);
        if (it != g_callback_ids.end()) {
            id = it->second;
            known = true;
        }
    }
    d.c.log("[nimble] registerReceiver(\"%s\") callback id=%s%u", name.c_str(),
            known ? "" : "unknown/", id);
    if (known && name == kComponentSetupFinished) deliver_notification(d, receiver, id, name);
    d.ret(0);
}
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
    t.add(kNimbleBaseCallback, "<init>", base_callback_ctor);
    t.add(kNimbleUtility, "registerReceiver", register_receiver);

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
