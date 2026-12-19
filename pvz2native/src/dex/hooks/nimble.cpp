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
#include <pvz2native/config.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/elf32/elf32_loader.h>

#include <fstream>
#include <sstream>

#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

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

/* --- Nimble Persistence (8.8.1) -------------------------------------------
 *
 * Nimble stores small key/value data through Java's
 * com.ea.nimble.PersistenceService / Persistence. 8.8.1 keeps the player's
 * birthdate there (NimbleCppAgeComplianceImpl::setBirthdate), so without it
 * the age gate came back on every launch. This is a plain local store: one
 * JSON file per save folder, <userdata>/nimble_persistence.json, holding
 * {component: {key: value}} strings. Nothing leaves the PC. */
std::mutex g_persist_lock;
std::map<std::string, std::map<std::string, std::string>> g_persist; /* component -> key -> value */
std::map<std::uint32_t, std::string> g_persist_handles;               /* jobject -> component */
bool g_persist_loaded = false;

std::string persist_path() {
    std::string dir = pvz2_config()->userdata_dir;
    while (!dir.empty() && (dir.back() == '/' || dir.back() == '\\')) dir.pop_back();
    return dir + "/nimble_persistence.json";
}

std::string json_escape(const std::string &v) {
    std::string out;
    for (unsigned char ch : v) {
        if (ch == '"' || ch == '\\') {
            out += '\\';
            out += static_cast<char>(ch);
        } else if (ch < 0x20) {
            char buf[8];
            std::snprintf(buf, sizeof buf, "\\u%04x", ch);
            out += buf;
        } else {
            out += static_cast<char>(ch);
        }
    }
    return out;
}

/* Reads only the format persist_save_locked() writes: nested objects of strings. */
bool read_json_string(const std::string &s, std::size_t &i, std::string &out) {
    while (i < s.size() && s[i] != '"') ++i;
    if (i >= s.size()) return false;
    ++i;
    out.clear();
    while (i < s.size() && s[i] != '"') {
        if (s[i] == '\\' && i + 1 < s.size()) {
            ++i;
            if (s[i] == 'u' && i + 4 < s.size()) {
                out += static_cast<char>(std::stoi(s.substr(i + 1, 4), nullptr, 16));
                i += 4;
            } else {
                out += s[i];
            }
        } else {
            out += s[i];
        }
        ++i;
    }
    ++i;
    return true;
}

void persist_load_locked() {
    if (g_persist_loaded) return;
    g_persist_loaded = true;
    std::ifstream in(persist_path(), std::ios::binary);
    if (!in) {
        /* M0.8.62: new account (no persistence file yet) -> the game must ask
         * for the age once and save it in this file. */
        pvz2_event_log_printf("VERIFY", "age_persist",
                              "file=\"%s\" components=0 has_birthdate=0 result=ASK_ONCE",
                              persist_path().c_str());
        return;
    }
    std::stringstream ss;
    ss << in.rdbuf();
    const std::string s = ss.str();
    std::size_t i = 0;
    std::string comp, key, value;
    int depth = 0;
    while (i < s.size()) {
        const char ch = s[i];
        if (ch == '{') {
            ++depth;
            ++i;
        } else if (ch == '}') {
            --depth;
            ++i;
        } else if (ch == '"') {
            if (depth == 1) {
                if (!read_json_string(s, i, comp)) break;
            } else if (depth == 2) {
                if (!read_json_string(s, i, key)) break;
                while (i < s.size() && s[i] != ':') ++i;
                ++i;
                if (!read_json_string(s, i, value)) break;
                g_persist[comp][key] = value;
            } else {
                ++i;
            }
        } else {
            ++i;
        }
    }
    /* M0.8.62: leave the age state in log.log so a session proves whether this
     * account already remembered its birthdate or still has to ask once. The
     * date itself is never logged. */
    int age_birthdate = 0;
    auto age = g_persist.find("com.ea.nimble.cpp.agecomplianceservice");
    if (age != g_persist.end()) {
        auto b = age->second.find("birthdate");
        if (b != age->second.end() && !b->second.empty()) age_birthdate = 1;
    }
    pvz2_event_log_printf("VERIFY", "age_persist",
                          "file=\"%s\" components=%zu has_birthdate=%d result=%s",
                          persist_path().c_str(), g_persist.size(), age_birthdate,
                          age_birthdate ? "REMEMBERED" : "ASK_ONCE");
}

void persist_save_locked() {
    std::ofstream out(persist_path(), std::ios::binary | std::ios::trunc);
    if (!out) return;
    out << "{\n";
    bool first_comp = true;
    for (const auto &[comp, kv] : g_persist) {
        out << (first_comp ? "" : ",\n") << "  \"" << json_escape(comp) << "\": {";
        first_comp = false;
        bool first = true;
        for (const auto &[k, v] : kv) {
            out << (first ? "\n" : ",\n") << "    \"" << json_escape(k) << "\": \"" << json_escape(v)
                << "\"";
            first = false;
        }
        out << "\n  }";
    }
    out << "\n}\n";
    out.flush();
    int age_birthdate = 0;
    auto age = g_persist.find("com.ea.nimble.cpp.agecomplianceservice");
    if (age != g_persist.end()) {
        auto b = age->second.find("birthdate");
        if (b != age->second.end() && !b->second.empty()) age_birthdate = 1;
    }
    pvz2_event_log_printf("SAVE", "write_nimble",
                          "path=\"%s\" components=%zu age_birthdate=%d result=%s",
                          persist_path().c_str(), g_persist.size(), age_birthdate,
                          out ? "OK" : "FAIL");
}

std::uint32_t persistence_for(DexCall &d, const std::string &component) {
    std::lock_guard<std::mutex> lk(g_persist_lock);
    persist_load_locked();
    for (const auto &[h, comp] : g_persist_handles)
        if (comp == component) return h;
    const std::uint32_t h = d.c.rt->alloc_fake_handle();
    g_persist_handles[h] = component;
    d.c.log("[nimble] persistence \"%s\" -> %s", component.c_str(), persist_path().c_str());
    return h;
}

std::string component_of(std::uint32_t thiz) {
    std::lock_guard<std::mutex> lk(g_persist_lock);
    auto it = g_persist_handles.find(thiz);
    return it == g_persist_handles.end() ? std::string() : it->second;
}

void persistence_for_component(DexCall &d) { d.ret(persistence_for(d, d.string_arg(0))); }
void app_persistence(DexCall &d) { d.ret(persistence_for(d, "app")); }
void persistence_service_component(DexCall &d) { d.ret(persistence_for(d, "#service")); }

void persist_set_value(DexCall &d) {
    const std::string comp = component_of(d.thiz), key = d.string_arg(0), value = d.string_arg(1);
    {
        std::lock_guard<std::mutex> lk(g_persist_lock);
        persist_load_locked();
        g_persist[comp][key] = value;
        persist_save_locked();
    }
    if (key == "birthdate")
        pvz2_event_log_printf("VERIFY", "age_saved",
                              "component=\"%s\" value=stored result=OK", comp.c_str());
    d.c.log("[nimble] persistence %s.setValue(\"%s\")", comp.c_str(), key.c_str());
    d.ret(0);
}

void persist_get_string(DexCall &d) {
    const std::string comp = component_of(d.thiz), key = d.string_arg(0);
    std::string value;
    bool found = false;
    {
        std::lock_guard<std::mutex> lk(g_persist_lock);
        persist_load_locked();
        auto c = g_persist.find(comp);
        if (c != g_persist.end()) {
            auto v = c->second.find(key);
            if (v != c->second.end()) {
                value = v->second;
                found = true;
            }
        }
    }
    if (found)
        d.ret_string(value);
    else
        d.ret(0); /* Java answers null for a missing key */
}

void persist_has_key(DexCall &d) {
    const std::string comp = component_of(d.thiz), key = d.string_arg(0);
    std::lock_guard<std::mutex> lk(g_persist_lock);
    persist_load_locked();
    auto c = g_persist.find(comp);
    d.ret_bool(c != g_persist.end() && c->second.count(key) != 0);
}

void persist_get_bool(DexCall &d) {
    const std::string comp = component_of(d.thiz), key = d.string_arg(0);
    std::lock_guard<std::mutex> lk(g_persist_lock);
    persist_load_locked();
    auto c = g_persist.find(comp);
    bool v = false;
    if (c != g_persist.end()) {
        auto it = c->second.find(key);
        v = it != c->second.end() && (it->second == "true" || it->second == "1");
    }
    d.ret_bool(v);
}

void persist_clean(DexCall &d) {
    const std::string comp = component_of(d.thiz);
    std::lock_guard<std::mutex> lk(g_persist_lock);
    persist_load_locked();
    g_persist.erase(comp);
    persist_save_locked();
    d.ret(0);
}

void persist_identifier(DexCall &d) { d.ret_string(component_of(d.thiz)); }

/* --- Nimble C++ components (8.8.1) ----------------------------------------
 *
 * Nimble's C++ components (age compliance, network, ...) register themselves
 * with Java through NimbleCppComponentRegistrar.register(id). On Android,
 * Nimble's Java core then drives each one through the exported natives
 * NimbleCppComponent_setup / restore / resume, and those ask Java for the
 * component name with the static NimbleCppComponentRegistrar.getComponentId(
 * component). restore() is where a component reloads its persisted state --
 * the age service reads the stored birthdate there -- so without this the
 * age gate came back on every launch. The components are run, in that order,
 * just before componentIndependentSetupFinished is delivered, which is the
 * order Nimble's Java side uses. */
std::mutex g_component_lock;
std::vector<std::string> g_component_ids;
std::map<std::uint32_t, std::string> g_component_handles; /* fake Java component -> id */
bool g_components_started = false;

void component_register(DexCall &d) {
    const std::string id = d.string_arg(0);
    std::lock_guard<std::mutex> lk(g_component_lock);
    g_component_ids.push_back(id);
    d.c.log("[nimble] component registered: %s", id.c_str());
    d.ret(0);
}

void component_get_id(DexCall &d) {
    std::string id;
    {
        std::lock_guard<std::mutex> lk(g_component_lock);
        auto it = g_component_handles.find(d.arg(0));
        if (it != g_component_handles.end()) id = it->second;
    }
    d.ret_string(id);
}

void start_components(DexCall &d) {
    std::vector<std::pair<std::uint32_t, std::string>> todo;
    {
        std::lock_guard<std::mutex> lk(g_component_lock);
        if (g_components_started) return;
        g_components_started = true;
        for (const std::string &id : g_component_ids) {
            const std::uint32_t h = d.c.rt->alloc_fake_handle();
            g_component_handles[h] = id;
            todo.emplace_back(h, id);
        }
    }
    static const char *const kSteps[] = {"setup", "restore", "resume"};
    for (const char *step : kSteps) {
        const std::string symbol =
            std::string("Java_com_ea_nimble_bridge_NimbleCppComponentRegistrar_00024NimbleCppComponent_") +
            step;
        const std::uint32_t fn = pvz2_elf32_find_symbol(d.c.img, symbol.c_str());
        if (fn == 0) {
            d.c.log("[nimble] %s not in the image -- components not %s", symbol.c_str(), step);
            continue;
        }
        for (const auto &[h, id] : todo) {
            d.c.log("[nimble] component %s: %s", id.c_str(), step);
            const std::uint32_t args[2] = {kJniEnvPtrAddr, h};
            d.c.call_guest(fn, args, 2);
        }
    }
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
    if (known && name == kComponentSetupFinished) {
        start_components(d);
        deliver_notification(d, receiver, id, name);
    }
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
    constexpr const char *kRegistrar = "com/ea/nimble/bridge/NimbleCppComponentRegistrar";
    t.add(kRegistrar, "register", component_register);
    t.add(kRegistrar, "getComponentId", component_get_id);

    constexpr const char *kPersistService = "com/ea/nimble/PersistenceService";
    constexpr const char *kPersistIService = "com/ea/nimble/IPersistenceService";
    constexpr const char *kPersistence = "com/ea/nimble/Persistence";
    t.add(kPersistService, "getPersistenceForNimbleComponent", persistence_for_component);
    t.add(kPersistService, "getAppPersistence", app_persistence);
    t.add(kPersistService, "getComponent", persistence_service_component);
    t.add(kPersistIService, "getPersistenceForNimbleComponent", persistence_for_component);
    t.add(kPersistIService, "getAppPersistence", app_persistence);
    t.add(kPersistence, "setValue", persist_set_value);
    t.add(kPersistence, "getStringValue", persist_get_string);
    t.add(kPersistence, "getBoolValue", persist_get_bool);
    t.add(kPersistence, "hasKey", persist_has_key);
    t.add(kPersistence, "clean", persist_clean);
    t.add(kPersistence, "getIdentifier", persist_identifier);
    t.add(kPersistence, "synchronize", ignored);
    t.add(kPersistence, "setEncryption", ignored);
    t.add(kPersistence, "setBackUp", ignored);
    t.add(kPersistence, "getEncryption", not_available);
    t.add(kPersistence, "getBackUp", not_available);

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
