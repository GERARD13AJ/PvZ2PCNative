// SPDX-License-Identifier: MIT
/* csdk.glucentralservices.util.AndroidPlatform
 *
 * CSDK/Glue utility class for platform-specific operations. Called during
 * startup for private file paths, directory checks, device info, UUIDs,
 * properties, and other platform utilities. Missing hooks here return
 * null/false by default, which breaks startup flows that depend on valid
 * paths or device identity. */

#include <pvz2native/config.h>
#include <pvz2native/dependencies/vfs.h>
#include <pvz2native/dex/dex.h>

#include <pvz2native/dex/hooks/android_platform.h>
#include <pvz2native/dex/hooks/java_util.h>
#include <pvz2native/elf32/elf32_loader.h>
#include <pvz2native/runtime/dynarmic_config.h>
#include <pvz2native/surface.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace pvz2native {
namespace dex {

constexpr const char *kClass = "csdk/glucentralservices/util/AndroidPlatform";

/* Simple persistent properties store for AndroidPlatform. */
struct PropertiesStore {
    std::mutex lock;
    std::map<std::string, std::string> data;

    static PropertiesStore &instance() {
        static PropertiesStore s;
        return s;
    }

    std::string get(const std::string &key) {
        std::lock_guard<std::mutex> lk(lock);
        auto it = data.find(key);
        return it != data.end() ? it->second : "";
    }

    void set(const std::string &key, const std::string &value) {
        std::lock_guard<std::mutex> lk(lock);
        data[key] = value;
    }
};

/* String privateFilePath(String path)
 *
 * Returns the absolute path to a private file for the app.
 * Java returns context.getFilesDir() + path. We return a valid path
 * in the userdata directory so the engine can write files there. */
void private_file_path(DexCall &d) {
    /* M0.8.45: the 13.5.2 Java is `String privateFilePath()` -- NO argument,
     * it returns getFilesDir(). Reading a string argument that was never
     * passed appended stack garbage, which is where the stray "userdata/&N"
     * folder came from (E-R05, open since 2026-12-09). */
    const std::string result = std::string(pvz2_config()->userdata_dir);
    d.c.log("[android_platform] privateFilePath() -> \"%s\"", result.c_str());
    d.ret_string(result);
}

/* boolean checkPrivateDirectoryExists()
 *
 * Returns true if the private directory exists. The engine calls this
 * during startup to verify it can write to private storage. */
void check_private_directory_exists(DexCall &d) {
    std::error_code ec;
    std::filesystem::create_directories(pvz2_config()->userdata_dir, ec);
    bool exists = std::filesystem::exists(pvz2_config()->userdata_dir, ec) && !ec;
    d.c.log("[android_platform] checkPrivateDirectoryExists() -> %s", exists ? "true" : "false");
    d.ret_bool(exists);
}

/* String getApplicationVersion()
 *
 * Returns the application version string. The engine uses this for
 * display and potentially for save versioning. */
void get_application_version(DexCall &d) {
    d.c.log("[android_platform] getApplicationVersion() -> \"13.5.2\"");
    d.ret_string("13.5.2");
}

/* String generateUUID()
 *
 * Returns a UUID string for this installation. Java uses UUID.randomUUID().
 * We return a fixed identifier for consistency. */
void generate_uuid(DexCall &d) {
    d.c.log("[android_platform] generateUUID() -> fixed UUID");
    d.ret_string("6a8d1f2c-3b47-4e59-9c0a-pvz2native01");
}

/* String getApplicationID()
 *
 * Returns the package name / application ID. */
void get_application_id(DexCall &d) {
    d.c.log("[android_platform] getApplicationID() -> com.ea.game.pvz2_row");
    d.ret_string("com.ea.game.pvz2_row");
}

/* M0.8.44: the 13.5.2 Java (classes5.dex) is
 *
 *   String[] readProperties(String file, String[] keys)
 *       SharedPreferences(file): returns [key, value, key, value, ...] for
 *       every requested key that is present (absent keys are skipped).
 *   void writeProperties(String file, String[] keyValuePairs)
 *       SharedPreferences(file).putString(pairs[i], pairs[i+1]).
 *
 * The old hooks treated both arrays as single strings: readProperties
 * returned a string where the engine expects a String[], and writeProperties
 * stored the array's pointer bytes as text (the "pim"/"agegate" garbage in
 * the logs). Entries are keyed by (file, key), in memory for the session. */
std::string prop_key(const std::string &file, const std::string &key) {
    return file + '\x1f' + key;
}

std::uint32_t array_count(DexCall &d, std::uint32_t array) {
    std::uint32_t n = 0;
    if (array == 0) return 0;
    if (!get_array_length(array, &n)) n = d.c.rt->heap.size_of(array) / 4u;
    return n;
}

void read_properties(DexCall &d) {
    const std::string file = d.string_arg(0);
    const std::uint32_t keys = d.arg(1);
    const std::uint32_t n = array_count(d, keys);
    std::vector<std::uint32_t> out;
    for (std::uint32_t i = 0; i < n; ++i) {
        const std::uint32_t k = d.c.read32(keys + i * 4u);
        if (k == 0) continue;
        const std::string key = d.c.cstr(k, 256);
        const std::string value = PropertiesStore::instance().get(prop_key(file, key));
        if (value.empty()) continue;
        out.push_back(d.c.dup_cstr(key));
        out.push_back(d.c.dup_cstr(value));
    }
    const std::uint32_t arr = d.c.rt->heap.alloc(out.empty() ? 4u : (std::uint32_t)out.size() * 4u);
    for (std::size_t i = 0; i < out.size(); ++i) d.c.write32(arr + (std::uint32_t)i * 4u, out[i]);
    set_array_length(arr, (std::uint32_t)out.size());
    d.c.log("[android_platform] readProperties(\"%s\", %u key(s)) -> %u value(s)", file.c_str(),
            (unsigned)n, (unsigned)(out.size() / 2));
    d.ret(arr);
}

void write_properties(DexCall &d) {
    const std::string file = d.string_arg(0);
    const std::uint32_t pairs = d.arg(1);
    const std::uint32_t n = array_count(d, pairs);
    for (std::uint32_t i = 0; i + 1 < n; i += 2) {
        const std::uint32_t k = d.c.read32(pairs + i * 4u);
        const std::uint32_t v = d.c.read32(pairs + (i + 1) * 4u);
        if (k == 0) continue;
        const std::string key = d.c.cstr(k, 256);
        const std::string value = v != 0 ? d.c.cstr(v, 4096) : std::string();
        PropertiesStore::instance().set(prop_key(file, key), value);
        d.c.log("[android_platform] writeProperties(\"%s\"): %s = %s", file.c_str(), key.c_str(),
                value.c_str());
    }
    d.ret(0);
}

/* String readSharedProperty(String key)
 * Java: SharedPreferences "glu-analytics": "" when absent, else "true"/"false".
 * Nothing in this port writes that file, so the answer is "" (never null). */
void read_shared_property(DexCall &d) {
    const std::string key = d.string_arg(0);
    bool v = false;
    if (glu_analytics_pref(key, &v)) {
        d.c.log("[android_platform] readSharedProperty(\"%s\") -> \"%s\"", key.c_str(),
                v ? "true" : "false");
        d.ret_string(v ? "true" : "false");
        return;
    }
    d.c.log("[android_platform] readSharedProperty(\"%s\") -> \"\" (absent)", key.c_str());
    d.ret_string("");
}

/* String getFromStringStore(String key)
 *
 * Reads a value from the string store. */
void get_from_string_store(DexCall &d) {
    std::string key = d.string_arg(0);
    std::string value = PropertiesStore::instance().get(key);
    if (!value.empty()) {
        d.c.log("[android_platform] getFromStringStore(\"%s\") -> \"%s\"", key.c_str(), value.c_str());
        d.ret_string(value);
    } else {
        d.c.log("[android_platform] getFromStringStore(\"%s\") -> null (not found)", key.c_str());
        d.ret(0);
    }
}

/* void setToStringStore(String key, String value)
 *
 * Writes a value to the string store. */
void set_to_string_store(DexCall &d) {
    std::string key = d.string_arg(0);
    std::string value = d.string_arg(1);
    d.c.log("[android_platform] setToStringStore(\"%s\", \"%s\")",
            key.c_str(), value.c_str());
    PropertiesStore::instance().set(key, value);
    d.ret(0);
}

/* Device info. M0.8.44: shapes and values follow the 13.5.2 Java
 * (classes5.dex, csdk.glucentralservices.util.AndroidPlatform):
 *   String getCpuName()      -> Build.SUPPORTED_ABIS[0]
 *   double getRamAmount()    -> totalMem / 1024 / 1024 (MB), a double in r0:r1
 *   int    getCpuCoreCount() -> DeviceUtil.getCpuCount() (4, as sysconf says)
 *   int    getDeviceTier()   -> (fallback ? 256 : 0) | tier; a renderer that is
 *                               not PowerVR/Adreno/Mali/Tegra/Vivante/VideoCore
 *                               takes fallback(1) = 257
 *   String getLanguage()     -> "es-ES"/"pt-BR" style for es and pt, else language
 * The old answers returned strings where the Java returns numbers. */
void get_cpu_name(DexCall &d) { d.ret_string("armeabi-v7a"); }
void get_ram_amount(DexCall &d) {
    const double mb = 8192.0;
    std::uint64_t bits = 0;
    std::memcpy(&bits, &mb, sizeof bits);
    d.ret64(bits);
}
void get_cpu_core_count(DexCall &d) { d.ret(4); }
void get_device_tier(DexCall &d) { d.ret(256u | 1u); }
void get_gpu_device_name(DexCall &d) { d.ret_string("NVIDIA GeForce RTX 3050"); }
void get_gpu_device_vendor(DexCall &d) { d.ret_string("NVIDIA"); }
void get_language(DexCall &d) {
    std::string locale = pvz2_config()->user_locale;
    size_t us = locale.find('_');
    if (us == std::string::npos) {
        d.ret_string("en");
        return;
    }
    const std::string lang = locale.substr(0, us);
    if (lang == "es" || lang == "pt") {
        d.ret_string(lang + "-" + locale.substr(us + 1));
        return;
    }
    d.ret_string(lang);
}

/* --- deferred native callbacks (M0.8.44) ------------------------------------
 *
 * Several AndroidPlatform methods answer LATER, from another Java thread, by
 * calling one of the class's exported natives. Unhooked they did nothing, so
 * the native side waited forever. Each hook below queues the callback the Java
 * would make; pump_glu_timers() runs it between frames on the game thread
 * once it is due. Where the Java answer depends on the network, the answer is
 * the one an OFFLINE device gets (this port has no network). */
struct PendingNative {
    std::chrono::steady_clock::time_point due;
    const char *symbol;
    std::vector<std::uint32_t> args; /* r1.. (r0 is the JNIEnv*) */
};
static std::mutex g_pending_lock;
static std::vector<PendingNative> g_pending;

void queue_native(std::uint64_t delay_ms, const char *symbol, std::vector<std::uint32_t> args) {
    std::lock_guard<std::mutex> lk(g_pending_lock);
    g_pending.push_back({std::chrono::steady_clock::now() + std::chrono::milliseconds(delay_ms),
                         symbol, std::move(args)});
}

/* The i-th jlong argument of a V/A call on ARM32. In a va_list each jlong is
 * 8-byte aligned (the first one was measured behind a 4-byte pad); in a
 * jvalue array every element is 8 bytes. Only valid while every argument
 * before it is also a jlong. */
bool read_jlong_arg(DexCall &d, int index, std::uint64_t *out) {
    if (d.c.regs64 || d.va == 0) return false;
    std::uint32_t at = static_cast<std::uint32_t>(d.va);
    if (d.is_array) {
        at += static_cast<std::uint32_t>(index) * 8u;
    } else {
        at = (at + 7u) & ~7u;
        at += static_cast<std::uint32_t>(index) * 8u;
    }
    *out = static_cast<std::uint64_t>(d.c.read32(at)) |
           (static_cast<std::uint64_t>(d.c.read32(at + 4)) << 32);
    return true;
}

std::uint32_t lo32(std::uint64_t v) { return static_cast<std::uint32_t>(v); }
std::uint32_t hi32(std::uint64_t v) { return static_cast<std::uint32_t>(v >> 32); }

/* void scheduleEvent(long delayMs, long eventId)
 * Java: a java.util.Timer task calls onTimerEvent(eventId) after delayMs. */
void schedule_event(DexCall &d) {
    std::uint64_t delay = 0, id = 0;
    if (!read_jlong_arg(d, 0, &delay) || !read_jlong_arg(d, 1, &id)) {
        d.c.log("[glu] scheduleEvent: arguments not readable on this call form -- event dropped");
        return;
    }
    d.c.log("[glu] scheduleEvent(delay=%llu ms, id=0x%llx)", (unsigned long long)delay,
            (unsigned long long)id);
    queue_native(delay, "Java_csdk_glucentralservices_util_AndroidPlatform_onTimerEvent",
                 {d.thiz, lo32(id), hi32(id)});
}

/* void requestCMPConsentInfo(long nativeCallback, Activity activity)
 * Java: UMP requestConsentInfoUpdate(); with no network its failure listener
 * calls onCMPRegionDetected(cb, false) -> onRequestCMPConsentInfoComplete(cb,
 * false): "no consent form needs to be shown". */
void request_cmp_consent_info(DexCall &d) {
    std::uint64_t cb = 0;
    if (!read_jlong_arg(d, 0, &cb)) {
        d.c.log("[glu] requestCMPConsentInfo: argument not readable -- callback dropped");
        return;
    }
    d.c.log("[glu] requestCMPConsentInfo(cb=0x%llx) -> offline: onRequestCMPConsentInfoComplete(false)",
            (unsigned long long)cb);
    queue_native(0, "Java_csdk_glucentralservices_util_AndroidPlatform_onRequestCMPConsentInfoComplete",
                 {d.thiz, lo32(cb), hi32(cb), 0u});
}

/* void showCMPConsentForm(long nativeCallback, Activity a, boolean showSettings,
 *                         boolean underAge)
 * Java: offline, UMP's update/show fails and processCMPConsentResult(cb, err)
 * calls onShowCMPConsentFormComplete(cb, false, null, null, null, null,
 * "<code>: <message>"). Code 2 is UMP's FormError INTERNET_ERROR; the message
 * text is ours (UMP's exact wording is not known here). */
void show_cmp_consent_form(DexCall &d) {
    std::uint64_t cb = 0;
    if (!read_jlong_arg(d, 0, &cb)) {
        d.c.log("[glu] showCMPConsentForm: argument not readable -- callback dropped");
        return;
    }
    const std::uint32_t err = d.c.dup_cstr("2: offline (no network in this port)");
    d.c.log("[glu] showCMPConsentForm(cb=0x%llx) -> offline: onShowCMPConsentFormComplete(error)",
            (unsigned long long)cb);
    queue_native(0, "Java_csdk_glucentralservices_util_AndroidPlatform_onShowCMPConsentFormComplete",
                 {d.thiz, lo32(cb), hi32(cb), 0u, 0u, 0u, 0u, 0u, err});
}

/* void showConsent(long completeCb, long eventCb, Activity a, String config)
 *
 * Java: ConsentUI shows assets/consentform.html in a WebView dialog (the age
 * gate / privacy form) and reports the form's status JSON through
 * onShowConsentComplete(completeCb, status), then deleteConsentCallbacks(
 * completeCb, eventCb). If the dialog cannot be shown, its catch block reports
 * the exception message the same way. This port has no WebView, so it takes
 * that error path -- the honest answer -- and logs the config JSON so a
 * native form can be built from it later. */
void show_consent(DexCall &d) {
    std::uint64_t complete_cb = 0, event_cb = 0;
    if (!read_jlong_arg(d, 0, &complete_cb) || !read_jlong_arg(d, 1, &event_cb)) {
        d.c.log("[glu] showConsent: arguments not readable -- callback dropped");
        return;
    }
    /* After the two jlongs: Activity, then String (4 bytes each). */
    std::uint32_t at = static_cast<std::uint32_t>(d.va);
    at = d.is_array ? at + 16u : ((at + 7u) & ~7u) + 16u;
    const std::uint32_t config = d.is_array ? d.c.read32(at + 8u) : d.c.read32(at + 4u);
    d.c.log("[glu] showConsent(cb=0x%llx, events=0x%llx) config=%s",
            (unsigned long long)complete_cb, (unsigned long long)event_cb,
            config != 0 ? d.c.cstr(config, 4000).c_str() : "(null)");
    /* TEST ONLY (M0.8.44): PVZ2_TEST_CONSENT_RESULT=<json> answers with the
     * status JSON the form's dismissConsentModal() would send (fields seen in
     * assets/consentform.html: terms, privacy, date_of_birth "YYYY-MM", ads,
     * marketing, settings). Used to check whether the error path is what
     * leaves the privacy map without its keys. Never set by default: the
     * answer is the player's decision. */
    if (const char *test = std::getenv("PVZ2_TEST_CONSENT_RESULT")) {
        d.c.log("[glu] showConsent -> TEST result from PVZ2_TEST_CONSENT_RESULT: %s", test);
        queue_native(0, "Java_csdk_glucentralservices_util_AndroidPlatform_onShowConsentComplete",
                     {d.thiz, lo32(complete_cb), hi32(complete_cb), d.c.dup_cstr(test)});
        queue_native(0, "Java_csdk_glucentralservices_util_AndroidPlatform_deleteConsentCallbacks",
                     {d.thiz, lo32(complete_cb), hi32(complete_cb), lo32(event_cb), hi32(event_cb)});
        return;
    }
    d.c.log("[glu] showConsent -> no WebView in this port: onShowConsentComplete(error)");
    const std::uint32_t err = d.c.dup_cstr("WebView not available in this port");
    queue_native(0, "Java_csdk_glucentralservices_util_AndroidPlatform_onShowConsentComplete",
                 {d.thiz, lo32(complete_cb), hi32(complete_cb), err});
    queue_native(0, "Java_csdk_glucentralservices_util_AndroidPlatform_deleteConsentCallbacks",
                 {d.thiz, lo32(complete_cb), hi32(complete_cb), lo32(event_cb), hi32(event_cb)});
}

/* String getScreenSize(): Java answers min(x,y) + "x" + max(x,y) of the real
 * screen. M0.8.45: from the game's surface instead of a fixed "960x540". */
void get_screen_size(DexCall &d) {
    const std::uint32_t w = pvz2_surface_width(), h = pvz2_surface_height();
    d.ret_string(std::to_string(w < h ? w : h) + "x" + std::to_string(w < h ? h : w));
}
/* ---- M0.8.45: the rest of AndroidPlatform, from the 13.5.2 Java ----------
 * Found by the [jni-census] of every method the engine resolves. Each answer
 * is what the decompiled Java (classes5.dex) does on an OFFLINE device with no
 * WebView and no Play services -- the same rule as the consent flow above. */

/* Reads the Java arguments of a V/A call by signature kinds: 'J'/'D' take 8
 * bytes (8-byte aligned in a va_list), everything else 4; in a jvalue array
 * every element is 8 bytes. ARM32 only. */
bool read_sig_args(DexCall &d, const char *kinds, std::uint64_t *out) {
    if (d.c.regs64 || d.va == 0) return false;
    std::uint32_t at = static_cast<std::uint32_t>(d.va);
    for (int i = 0; kinds[i] != '\0'; ++i) {
        const bool wide = kinds[i] == 'J' || kinds[i] == 'D';
        if (d.is_array) {
            out[i] = static_cast<std::uint64_t>(d.c.read32(at)) |
                     (wide ? static_cast<std::uint64_t>(d.c.read32(at + 4)) << 32 : 0u);
            at += 8u;
        } else if (wide) {
            at = (at + 7u) & ~7u;
            out[i] = static_cast<std::uint64_t>(d.c.read32(at)) |
                     (static_cast<std::uint64_t>(d.c.read32(at + 4)) << 32);
            at += 8u;
        } else {
            out[i] = d.c.read32(at);
            at += 4u;
        }
    }
    return true;
}

/* void sendHTTPRequest(String url, String method, String[] headers, String body,
 *                      long timeoutMs, long callbackId)
 * Java: NetworkUtils.sendRequest on a worker thread, then onHTTPResponse(cb,
 * code, body, headers). With no network every path ends in
 * new NetworkResponse(-1, null, null, exception) -> onHTTPResponse(cb, -1,
 * null, null). */
void send_http_request(DexCall &d) {
    std::uint64_t a[6];
    if (!read_sig_args(d, "LLLLJJ", a)) {
        d.c.log("[glu] sendHTTPRequest: arguments not readable on this call form");
        return;
    }
    d.c.log("[glu] sendHTTPRequest(%s) -> offline: onHTTPResponse(-1, null, null)",
            d.c.cstr(static_cast<std::uint32_t>(a[0]), 256).c_str());
    queue_native(0, "Java_csdk_glucentralservices_util_AndroidPlatform_onHTTPResponse",
                 {d.thiz, lo32(a[5]), hi32(a[5]), 0xFFFFFFFFu, 0u, 0u});
}

/* void downloadFile(String url, String path, long timeoutMs, long callbackId,
 *                   boolean useDownloadManager)
 * Java: downloadIntoFile -> code -1 offline, not 2xx -> onDownloadResponse(cb,
 * -1, ""). (A parent folder that cannot be created answers code 0 first; the
 * VFS creates folders on demand, so that branch is not taken here.) */
void download_file(DexCall &d) {
    std::uint64_t a[5];
    if (!read_sig_args(d, "LLJJZ", a)) {
        d.c.log("[glu] downloadFile: arguments not readable on this call form");
        return;
    }
    d.c.log("[glu] downloadFile(%s) -> offline: onDownloadResponse(-1, \"\")",
            d.c.cstr(static_cast<std::uint32_t>(a[0]), 256).c_str());
    queue_native(0, "Java_csdk_glucentralservices_util_AndroidPlatform_onDownloadResponse",
                 {d.thiz, lo32(a[3]), hi32(a[3]), 0xFFFFFFFFu, d.c.dup_cstr("")});
}

/* void getAgeRange(long callbackId, long minAge, long maxAge)
 * Java: Play "Age Signals", 3 attempts 400 ms apart; without Play services the
 * failure is not an AgeSignalsException, so after the retries the Java answers
 *   onAgeRangeComplete(cb, false, 0, 0, true, null, "android_error_generic")
 * -- "fall back to the age gate", which the player then answers themselves.
 * onAgeRangeComplete(long, boolean, long, long, boolean, String, String):
 * r1 this, r2:r3 cb, stack z, pad, j2(2), j3(2), z2, str, str2. */
void get_age_range(DexCall &d) {
    std::uint64_t cb = 0;
    if (!read_jlong_arg(d, 0, &cb)) {
        d.c.log("[glu] getAgeRange: callback id not readable on this call form");
        return;
    }
    d.c.log("[glu] getAgeRange -> no Play age signals: age gate fallback (android_error_generic)");
    queue_native(800, "Java_csdk_glucentralservices_util_AndroidPlatform_onAgeRangeComplete",
                 {d.thiz, lo32(cb), hi32(cb), 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u,
                  d.c.dup_cstr("android_error_generic")});
}

/* String getAgeRangeSignificantChangeStatus(): the static field, only ever set
 * by a SUCCESSFUL Age Signals check -- offline it stays null. */
void get_age_range_status(DexCall &d) { d.ret(0); }

/* void showWebView(long callbackId, Activity, String url, String title)
 * Java: new WebView(activity).show(...); when that fails it answers
 * onShowWebViewComplete(cb, null, e.getMessage()). No WebView here. */
void show_web_view(DexCall &d) {
    std::uint64_t cb = 0;
    if (!read_jlong_arg(d, 0, &cb)) {
        d.c.log("[glu] showWebView: callback id not readable on this call form");
        return;
    }
    d.c.log("[glu] showWebView -> no WebView in this port: onShowWebViewComplete(error)");
    queue_native(0, "Java_csdk_glucentralservices_util_AndroidPlatform_onShowWebViewComplete",
                 {d.thiz, lo32(cb), hi32(cb), 0u,
                  d.c.dup_cstr("WebView not available in this port")});
}

/* MD5 (RFC 1321), checked against Python's hashlib on 0..4096-byte inputs. */
void md5_digest(const std::vector<std::uint8_t> &in, std::uint8_t out[16]) {
    static const std::uint32_t K[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
        0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
        0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
        0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
        0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
        0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
        0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
    static const int S[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                              5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20,
                              4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                              6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
    std::vector<std::uint8_t> m(in);
    const std::uint64_t bits = static_cast<std::uint64_t>(in.size()) * 8u;
    m.push_back(0x80);
    while (m.size() % 64 != 56) m.push_back(0);
    for (int i = 0; i < 8; ++i) m.push_back(static_cast<std::uint8_t>(bits >> (8 * i)));
    std::uint32_t h[4] = {0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u};
    for (std::size_t off = 0; off < m.size(); off += 64) {
        std::uint32_t w[16];
        for (int i = 0; i < 16; ++i) {
            w[i] = static_cast<std::uint32_t>(m[off + 4 * i]) |
                   (static_cast<std::uint32_t>(m[off + 4 * i + 1]) << 8) |
                   (static_cast<std::uint32_t>(m[off + 4 * i + 2]) << 16) |
                   (static_cast<std::uint32_t>(m[off + 4 * i + 3]) << 24);
        }
        std::uint32_t a = h[0], b = h[1], c = h[2], dd = h[3];
        for (int i = 0; i < 64; ++i) {
            std::uint32_t f;
            int g;
            if (i < 16) { f = (b & c) | (~b & dd); g = i; }
            else if (i < 32) { f = (dd & b) | (~dd & c); g = (5 * i + 1) % 16; }
            else if (i < 48) { f = b ^ c ^ dd; g = (3 * i + 5) % 16; }
            else { f = c ^ (b | ~dd); g = (7 * i) % 16; }
            f = f + a + K[i] + w[g];
            a = dd;
            dd = c;
            c = b;
            b = b + ((f << S[i]) | (f >> (32 - S[i])));
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += dd;
    }
    for (int i = 0; i < 4; ++i) {
        for (int k = 0; k < 4; ++k) out[4 * i + k] = static_cast<std::uint8_t>(h[i] >> (8 * k));
    }
}

/* void md5(ByteBuffer in, ByteBuffer out): digest of in's remaining bytes put
 * into out. Both are direct buffers the engine made with NewDirectByteBuffer,
 * whose object IS its address; position 0 and limit = capacity, as created. */
void md5(DexCall &d) {
    const std::uint32_t in = d.arg(0), out = d.arg(1);
    std::uint32_t len = 0;
    if (in == 0 || out == 0 || !direct_buffer_capacity(in, &len) || !d.c.in_bounds(in, len) ||
        !d.c.in_bounds(out, 16)) {
        d.c.log("[glu] md5: buffers not resolvable (in=0x%08x out=0x%08x) -- digest not written",
                in, out);
        return;
    }
    std::vector<std::uint8_t> data(len);
    for (std::uint32_t i = 0; i < len; ++i) data[i] = d.c.read8(in + i);
    std::uint8_t digest[16];
    md5_digest(data, digest);
    for (int i = 0; i < 16; ++i) d.c.write8(out + static_cast<std::uint32_t>(i), digest[i]);
}

/* String getLocale(): the 13.5.2 Java literally returns "". */
void get_locale(DexCall &d) { d.ret_string(""); }

/* String getETC2IfSupported(): DeviceUtil's GLES probe result, "" when there is
 * none -- which is what this port reports (no Android GLES probe runs here). */
void get_etc2_if_supported(DexCall &d) { d.ret_string(""); }

/* boolean isNewInstall(): !new File(privateFilePath() + "/tags").exists(). */
void is_new_install(DexCall &d) {
    std::error_code ec;
    const std::string tags =
        vfs::translate(d.c.rt, std::string(pvz2_config()->userdata_dir) + "/tags");
    d.ret_bool(!std::filesystem::exists(tags, ec));
}

/* boolean removePrivateData(String): the 13.5.2 loop body is empty; always false. */
void remove_private_data(DexCall &d) { d.ret_bool(false); }

/* String readAssetAsString(String): reads an APK asset; any failure -> null.
 * APK assets are not mounted in this port yet, so it is the failure answer,
 * said in the log. */
void read_asset_as_string(DexCall &d) {
    d.c.log("[glu] readAssetAsString(\"%s\") -> null (APK assets are not mounted in this port)",
            d.string_arg(0).c_str());
    d.ret(0);
}

/* void openURL(String): an ACTION_VIEW intent on a device. Not opened here:
 * launching the user's browser from the game is a decision left to the user
 * (see ESTADO_ACTUAL); the URL is logged. */
void open_url(DexCall &d) {
    d.c.log("[glu] openURL(\"%s\") -- not opened (this port does not launch a browser)",
            d.string_arg(0).c_str());
}

/* void presentToast(String): a Toast on a device; the log here. */
void present_toast(DexCall &d) {
    d.c.log("[glu] toast: %s", d.string_arg(0).c_str());
}

/* void destroy() / void registerApplicationEvent(): timer cancel and activity
 * lifecycle callbacks; neither has a counterpart on a desktop window. */
void platform_noop(DexCall &) {}


void register_android_platform(HookTable &t) {
    t.add(kClass, "privateFilePath", private_file_path);
    t.add(kClass, "checkPrivateDirectoryExists", check_private_directory_exists);
    t.add(kClass, "getApplicationVersion", get_application_version);
    t.add(kClass, "generateUUID", generate_uuid);
    t.add(kClass, "getApplicationID", get_application_id);
    t.add(kClass, "readProperties", read_properties);
    t.add(kClass, "writeProperties", write_properties);
    t.add(kClass, "readSharedProperty", read_shared_property);
    t.add(kClass, "getFromStringStore", get_from_string_store);
    t.add(kClass, "setToStringStore", set_to_string_store);
    t.add(kClass, "getCpuName", get_cpu_name);
    t.add(kClass, "getRamAmount", get_ram_amount);
    t.add(kClass, "getGpuDeviceName", get_gpu_device_name);
    t.add(kClass, "getGpuDeviceVendor", get_gpu_device_vendor);
    t.add(kClass, "getLanguage", get_language);
    t.add(kClass, "getScreenSize", get_screen_size);
    t.add(kClass, "getCpuCoreCount", get_cpu_core_count);
    t.add(kClass, "getDeviceTier", get_device_tier);
    t.add(kClass, "scheduleEvent", schedule_event);
    t.add(kClass, "requestCMPConsentInfo", request_cmp_consent_info);
    t.add(kClass, "showCMPConsentForm", show_cmp_consent_form);
    t.add(kClass, "showConsent", show_consent);
    /* M0.8.45 */
    t.add(kClass, "sendHTTPRequest", send_http_request);
    t.add(kClass, "downloadFile", download_file);
    t.add(kClass, "getAgeRange", get_age_range);
    t.add(kClass, "getAgeRangeSignificantChangeStatus", get_age_range_status);
    t.add(kClass, "showWebView", show_web_view);
    t.add(kClass, "md5", md5);
    t.add(kClass, "getLocale", get_locale);
    t.add(kClass, "getETC2IfSupported", get_etc2_if_supported);
    t.add(kClass, "isNewInstall", is_new_install);
    t.add(kClass, "removePrivateData", remove_private_data);
    t.add(kClass, "readAssetAsString", read_asset_as_string);
    t.add(kClass, "openURL", open_url);
    t.add(kClass, "presentToast", present_toast);
    t.add(kClass, "destroy", platform_noop);
    t.add(kClass, "registerApplicationEvent", platform_noop);
}

void pump_glu_timers(pvz2_elf_image_t *img, GuestRuntime *rt) {
    std::vector<PendingNative> due;
    {
        std::lock_guard<std::mutex> lk(g_pending_lock);
        if (g_pending.empty()) return;
        const auto now = std::chrono::steady_clock::now();
        for (auto it = g_pending.begin(); it != g_pending.end();) {
            if (it->due <= now) {
                due.push_back(std::move(*it));
                it = g_pending.erase(it);
            } else {
                ++it;
            }
        }
    }
    static std::map<std::string, std::uint32_t> cache;
    for (const PendingNative &p : due) {
        auto it = cache.find(p.symbol);
        if (it == cache.end()) it = cache.emplace(p.symbol, pvz2_elf32_find_symbol(img, p.symbol)).first;
        if (it->second == 0) {
            std::printf("pvz2: [glu] %s not found in the image -- callback dropped\n", p.symbol);
            continue;
        }
        std::printf("pvz2: [glu] calling %s\n", p.symbol);
        /* (JNIEnv*, jobject thiz, jlong cb, ...): the jlong is even-register
         * aligned, r2 = low and r3 = high; anything after it goes on the stack. */
        runtime::run_at_offset(img, rt, p.symbol, it->second - img->so_base, p.args, true);
    }
    std::fflush(stdout);
}

}  // namespace dex
}  // namespace pvz2native