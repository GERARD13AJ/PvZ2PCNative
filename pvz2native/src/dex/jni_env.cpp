// SPDX-License-Identifier: MIT
/* The fake JNIEnv and JavaVM: everything that is JNI itself rather than a
 * particular Java class. The per-class behaviour lives in hooks/.
 *
 * The object model is the one simplification the whole layer rests on: a
 * "jobject" (jstring, jclass, jbyteArray, ...) IS the raw guest address of its
 * payload, and every reference-management call is an identity passthrough over
 * that address. Real traces confirm the engine treats them that way -- it calls
 * NewGlobalRef() directly on a jstring address we fabricated, stores it, and
 * hands it back later.
 *
 * Class and method identity is NOT faked, though: FindClass returns a stable
 * per-name handle and GetMethodID a stable per-(class, method) handle, both from
 * GuestRuntime's tables. That is what lets CallXxxMethod resolve which real Java
 * method the engine is invoking instead of returning 0 for all of them.
 */

#include <pvz2native/dex/dex.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/dex/hooks/android_platform.h>
#include <pvz2native/dex/hooks/glue_csdk.h>
#include <pvz2native/dex/hooks/gluads_bridge.h>
#include <pvz2native/dex/hooks/gluads_analytics_more.h>
#include <pvz2native/dex/hooks/java_util.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace pvz2native {
namespace dex {
namespace {

/* JNINativeInterface_ slot order, straight from the real jni.h (OpenJDK, which
 * only ever appends to this table -- so indices up through GetObjectRefType
 * (232) match what 2013-era Android/ART actually exposes; anything after that
 * this binary could never have been compiled against). */
const char *const kSlotNames[] = {
    "reserved0", "reserved1", "reserved2", "reserved3", "GetVersion",
    "DefineClass", "FindClass", "FromReflectedMethod", "FromReflectedField",
    "ToReflectedMethod", "GetSuperclass", "IsAssignableFrom", "ToReflectedField",
    "Throw", "ThrowNew", "ExceptionOccurred", "ExceptionDescribe", "ExceptionClear",
    "FatalError", "PushLocalFrame", "PopLocalFrame", "NewGlobalRef", "DeleteGlobalRef",
    "DeleteLocalRef", "IsSameObject", "NewLocalRef", "EnsureLocalCapacity", "AllocObject",
    "NewObject", "NewObjectV", "NewObjectA", "GetObjectClass", "IsInstanceOf",
    "GetMethodID", "CallObjectMethod", "CallObjectMethodV", "CallObjectMethodA",
    "CallBooleanMethod", "CallBooleanMethodV", "CallBooleanMethodA", "CallByteMethod",
    "CallByteMethodV", "CallByteMethodA", "CallCharMethod", "CallCharMethodV",
    "CallCharMethodA", "CallShortMethod", "CallShortMethodV", "CallShortMethodA",
    "CallIntMethod", "CallIntMethodV", "CallIntMethodA", "CallLongMethod",
    "CallLongMethodV", "CallLongMethodA", "CallFloatMethod", "CallFloatMethodV",
    "CallFloatMethodA", "CallDoubleMethod", "CallDoubleMethodV", "CallDoubleMethodA",
    "CallVoidMethod", "CallVoidMethodV", "CallVoidMethodA", "CallNonvirtualObjectMethod",
    "CallNonvirtualObjectMethodV", "CallNonvirtualObjectMethodA", "CallNonvirtualBooleanMethod",
    "CallNonvirtualBooleanMethodV", "CallNonvirtualBooleanMethodA", "CallNonvirtualByteMethod",
    "CallNonvirtualByteMethodV", "CallNonvirtualByteMethodA", "CallNonvirtualCharMethod",
    "CallNonvirtualCharMethodV", "CallNonvirtualCharMethodA", "CallNonvirtualShortMethod",
    "CallNonvirtualShortMethodV", "CallNonvirtualShortMethodA", "CallNonvirtualIntMethod",
    "CallNonvirtualIntMethodV", "CallNonvirtualIntMethodA", "CallNonvirtualLongMethod",
    "CallNonvirtualLongMethodV", "CallNonvirtualLongMethodA", "CallNonvirtualFloatMethod",
    "CallNonvirtualFloatMethodV", "CallNonvirtualFloatMethodA", "CallNonvirtualDoubleMethod",
    "CallNonvirtualDoubleMethodV", "CallNonvirtualDoubleMethodA", "CallNonvirtualVoidMethod",
    "CallNonvirtualVoidMethodV", "CallNonvirtualVoidMethodA", "GetFieldID", "GetObjectField",
    "GetBooleanField", "GetByteField", "GetCharField", "GetShortField", "GetIntField",
    "GetLongField", "GetFloatField", "GetDoubleField", "SetObjectField", "SetBooleanField",
    "SetByteField", "SetCharField", "SetShortField", "SetIntField", "SetLongField",
    "SetFloatField", "SetDoubleField", "GetStaticMethodID", "CallStaticObjectMethod",
    "CallStaticObjectMethodV", "CallStaticObjectMethodA", "CallStaticBooleanMethod",
    "CallStaticBooleanMethodV", "CallStaticBooleanMethodA", "CallStaticByteMethod",
    "CallStaticByteMethodV", "CallStaticByteMethodA", "CallStaticCharMethod",
    "CallStaticCharMethodV", "CallStaticCharMethodA", "CallStaticShortMethod",
    "CallStaticShortMethodV", "CallStaticShortMethodA", "CallStaticIntMethod",
    "CallStaticIntMethodV", "CallStaticIntMethodA", "CallStaticLongMethod",
    "CallStaticLongMethodV", "CallStaticLongMethodA", "CallStaticFloatMethod",
    "CallStaticFloatMethodV", "CallStaticFloatMethodA", "CallStaticDoubleMethod",
    "CallStaticDoubleMethodV", "CallStaticDoubleMethodA", "CallStaticVoidMethod",
    "CallStaticVoidMethodV", "CallStaticVoidMethodA", "GetStaticFieldID",
    "GetStaticObjectField", "GetStaticBooleanField", "GetStaticByteField",
    "GetStaticCharField", "GetStaticShortField", "GetStaticIntField", "GetStaticLongField",
    "GetStaticFloatField", "GetStaticDoubleField", "SetStaticObjectField",
    "SetStaticBooleanField", "SetStaticByteField", "SetStaticCharField",
    "SetStaticShortField", "SetStaticIntField", "SetStaticLongField", "SetStaticFloatField",
    "SetStaticDoubleField", "NewString", "GetStringLength", "GetStringChars",
    "ReleaseStringChars", "NewStringUTF", "GetStringUTFLength", "GetStringUTFChars",
    "ReleaseStringUTFChars", "GetArrayLength", "NewObjectArray", "GetObjectArrayElement",
    "SetObjectArrayElement", "NewBooleanArray", "NewByteArray", "NewCharArray",
    "NewShortArray", "NewIntArray", "NewLongArray", "NewFloatArray", "NewDoubleArray",
    "GetBooleanArrayElements", "GetByteArrayElements", "GetCharArrayElements",
    "GetShortArrayElements", "GetIntArrayElements", "GetLongArrayElements",
    "GetFloatArrayElements", "GetDoubleArrayElements", "ReleaseBooleanArrayElements",
    "ReleaseByteArrayElements", "ReleaseCharArrayElements", "ReleaseShortArrayElements",
    "ReleaseIntArrayElements", "ReleaseLongArrayElements", "ReleaseFloatArrayElements",
    "ReleaseDoubleArrayElements", "GetBooleanArrayRegion", "GetByteArrayRegion",
    "GetCharArrayRegion", "GetShortArrayRegion", "GetIntArrayRegion", "GetLongArrayRegion",
    "GetFloatArrayRegion", "GetDoubleArrayRegion", "SetBooleanArrayRegion",
    "SetByteArrayRegion", "SetCharArrayRegion", "SetShortArrayRegion", "SetIntArrayRegion",
    "SetLongArrayRegion", "SetFloatArrayRegion", "SetDoubleArrayRegion", "RegisterNatives",
    "UnregisterNatives", "MonitorEnter", "MonitorExit", "GetJavaVM", "GetStringRegion",
    "GetStringUTFRegion", "GetPrimitiveArrayCritical", "ReleasePrimitiveArrayCritical",
    "GetStringCritical", "ReleaseStringCritical", "NewWeakGlobalRef", "DeleteWeakGlobalRef",
    "ExceptionCheck", "NewDirectByteBuffer", "GetDirectBufferAddress",
    "GetDirectBufferCapacity", "GetObjectRefType",
    /* Everything below postdates 2013 Android/ART; kept only so the table size
     * comfortably covers the real one -- this binary cannot call these. */
    "GetModule", "IsVirtualThread", "GetStringUTFLengthAsLong",
};
constexpr std::uint32_t kSlotCount = sizeof(kSlotNames) / sizeof(kSlotNames[0]);
/* The layout in guest_memmap.h reserves room for kJniTableSlots entries in both
 * the table and the stub block. Appending past that would silently overwrite the
 * next region rather than fail. */
static_assert(kSlotCount <= runtime::memmap::kJniTableSlots,
              "the JNI slot table outgrew the space reserved for it in guest_memmap.h");

/* (class, method) -> guest address of the engine native RegisterNatives bound.
 * Written during JNI_OnLoad, read when a hook calls a native back. */
std::mutex g_natives_lock;
std::map<std::pair<std::string, std::string>, std::uint64_t> g_native_methods;

/* Element counts for object arrays a hook builds and hands back to the engine.
 *
 * GetArrayLength answers heap.size_of(), which is the allocation in BYTES. That
 * is correct for a byte array (one byte per element) but not for an object array
 * (four bytes each): a hook that fabricates a jobject[] of n entries would have
 * the engine iterate 4n times and read 3n words of garbage past the end. So an
 * array registered here reports its real element count; everything else keeps
 * the byte-size answer, which is what the existing byte-array users rely on. */
std::mutex g_arraylen_lock;
std::map<std::uint64_t, std::uint32_t> g_array_lengths;

/* --------------------------------------------------------------- census */

struct CensusRow {
    std::uint64_t calls = 0;
    std::uint64_t reported = 0; /* value of `calls` at the last report */
    char ret_kind = 'v';
    bool hooked = false;
};

std::mutex g_census_lock;
std::map<std::pair<std::string, std::string>, CensusRow> g_census;
/* Calls whose method id resolves to nothing. Not a "method we failed to hook"
 * but a handle we never issued, which is a different and worse problem: the
 * engine is calling through a jmethodID that did not come from GetMethodID. */
std::uint64_t g_unresolved = 0;
std::uint64_t g_unresolved_reported = 0;

void census_record(const std::string &class_name, const std::string &method_name, char ret_kind,
                   bool hooked) {
    std::lock_guard<std::mutex> lk(g_census_lock);
    CensusRow &row = g_census[std::make_pair(class_name, method_name)];
    ++row.calls;
    row.ret_kind = ret_kind;
    row.hooked = hooked;
}

/* M0.8.45: the DECLARED census. The engine resolves most jmethodIDs with
 * GetMethodID/GetStaticMethodID long before it calls them (often at boot), so
 * logging, once each, every resolved method that has no hook lists the Java
 * this port still has to answer -- all of it up front, instead of discovering
 * each one when a session finally reaches the code that calls it. */
void note_method_declared(GuestCall &c, std::uint32_t cls, std::uint32_t name_addr,
                          std::uint32_t sig_addr, bool is_static) {
    const std::string cn = c.rt->class_name_of_handle(cls);
    const std::string mn = c.cstr(name_addr, 256);
    const std::string sig = c.cstr(sig_addr, 512);
    static std::mutex lock;
    static std::map<std::string, bool> seen;
    {
        std::lock_guard<std::mutex> lk(lock);
        if (!seen.emplace(cn + "." + mn + sig, true).second) return;
    }
    if (hook_table().find(cn, mn) != nullptr) return;
    const std::size_t close = sig.find(')');
    const char r = close != std::string::npos && close + 1 < sig.size() ? sig[close + 1] : '?';
    const char *answer = r == 'V' ? "nothing" : r == 'Z' ? "false" : r == 'J' ? "0L"
                       : (r == 'L' || r == '[') ? "null" : r == 'D' || r == 'F' ? "0.0" : "0";
    c.log("[jni-census] %s %s.%s%s has no hook -- a call would answer %s",
          is_static ? "static" : "method", cn.c_str(), mn.c_str(), sig.c_str(), answer);
}

/* What an unhooked method of each return kind hands back, spelled out -- the
 * whole question when a stall is suspected is whether that value is one the
 * engine can proceed from. */
const char *unhooked_answer(char ret_kind) {
    switch (ret_kind) {
        case 'o': return "null";
        case 'b': return "false";
        case 'l': return "0L";
        case 'v': return "nothing";
        default: return "0";
    }
}

/* --------------------------------------------------------- CallXxxMethod */

/* Resolves the (class, method) the engine is invoking and runs its hook. */
void dispatch_call(GuestCall &c, std::uint32_t thiz, char ret_kind, std::uint64_t va,
                   bool is_va_list = false, bool is_array = false) {
    std::uint32_t method_id = c.arg(2);
    std::string class_name, method_name;

    DexCall call{c, class_name, method_name};
    call.ret_kind = ret_kind;
    call.thiz = thiz;
    call.va = va;
    call.is_va_list = is_va_list;
    call.is_array = is_array;

    if (c.rt->lookup_method(method_id, class_name, method_name)) {
        MethodHook hook = hook_table().find(class_name, method_name);
        census_record(class_name, method_name, ret_kind, hook != nullptr);
        /* The game polls this twice a frame; NATIVE frames counts it. */
        if (pvz2_event_log_enabled() &&
            (pvz2_event_log_mode() == PVZ2_EVENT_LOG_DEEP || method_name != "UI_ProcessEvents")) {
            pvz2_event_log_printf("JAVA", method_name.c_str(), "class=%s hooked=%d ret=%c",
                                  class_name.c_str(), hook != nullptr ? 1 : 0, ret_kind);
        }
        if (hook) {
            hook(call);
        } else if (ret_kind == 'o') {
            /* An unhooked OBJECT-returning method hands the engine null, and
             * some call sites feed that straight into std::string(const char *),
             * which aborts the guest with
             *   "basic_string::_S_construct null not valid".
             * A null return is legitimate for plenty of methods, so this is not
             * an error -- but it is the only place the offending method can be
             * named, and object-returning defaults are rare enough that saying
             * so unconditionally costs nothing. Capped so a per-frame caller
             * cannot flood the log. */
            static std::atomic<int> reported{0};
            if (reported.fetch_add(1, std::memory_order_relaxed) < 40) {
                c.log("[dex] %s.%s -> NULL (unhooked, returns an object)", class_name.c_str(),
                      method_name.c_str());
            }
        } else if (trace::enabled()) {
            /* Not an error: most callbacks legitimately want the Java default
             * (0 / false / null), which is what an unhooked method returns. */
            c.log("[dex] %s.%s -> default (%c)", class_name.c_str(), method_name.c_str(), ret_kind);
        } else {
            /* PVZ2_TRACE_UNHOOKED=1: name each unhooked method the first time it
             * is actually called, so a wait on a callback that never comes can be
             * traced to the Java call that would have produced it. */
            static const bool trace_unhooked = std::getenv("PVZ2_TRACE_UNHOOKED") != nullptr;
            if (trace_unhooked) {
                static std::mutex seen_lock;
                static std::map<std::string, int> seen;
                std::lock_guard<std::mutex> lk(seen_lock);
                if (seen[class_name + "." + method_name]++ == 0)
                    c.log("[dex] first call to unhooked %s.%s (%c)", class_name.c_str(),
                          method_name.c_str(), ret_kind);
            }
        }
    } else {
        std::lock_guard<std::mutex> lk(g_census_lock);
        ++g_unresolved;
        pvz2_event_log_printf("JAVA", "unresolved", "method_id=0x%08x ret=%c", method_id, ret_kind);
    }

    if (ret_kind == 'l') {
        c.set_result64(call.result64);
    } else if (ret_kind != 'v') {
        c.set_result(call.result);
    }
}

/* -------------------------------------------------------------- the env */

bool name_is(const char *name, const char *want) { return std::strcmp(name, want) == 0; }

bool starts_with(const char *name, const char *prefix) {
    return std::strncmp(name, prefix, std::strlen(prefix)) == 0;
}

bool ends_with(const char *name, const char *suffix) {
    std::size_t n = std::strlen(name), s = std::strlen(suffix);
    return n >= s && std::strcmp(name + n - s, suffix) == 0;
}

/* M0.8.43: JNI field ids. Only fields with a known, documented answer get a
 * value; everything else is logged by the caller and still reads as 0/NULL. */
struct FieldInfo {
    std::string cls, name, sig;
};
std::mutex g_fields_lock;
std::map<std::uint32_t, FieldInfo> g_fields;

std::uint32_t static_field_value(GuestCall &c, const FieldInfo &f) {
    /* M0.8.44: Build.VERSION.SDK_INT matches the "14" that Diag_GetOSVersion
     * reports (Android 14 = API 34). */
    if (f.cls == "android/os/Build$VERSION" && f.name == "SDK_INT" && f.sig == "I") return 34;
    if (f.cls == "java/lang/Boolean" && (f.name == "TRUE" || f.name == "FALSE"))
        return java_boolean_box(c, f.name == "TRUE");
    /* Nimble's Persistence$Storage enum (DOCUMENT/CACHE/TEMP): one stable
     * non-null handle per constant; hooks/nimble.cpp only needs it to exist. */
    if (f.cls == "com/ea/nimble/Persistence$Storage") {
        static std::mutex enum_lock;
        static std::map<std::string, std::uint32_t> enums;
        std::lock_guard<std::mutex> lk(enum_lock);
        auto it = enums.find(f.name);
        if (it == enums.end()) it = enums.emplace(f.name, c.rt->alloc_fake_handle()).first;
        return it->second;
    }
    if (f.sig != "Ljava/lang/String;") return 0;
    /* Same identity the Java-side hooks report (see hardware_model in
     * hooks/android_game_app.cpp). One guest copy per field for the process:
     * callers may keep the jstring. */
    static std::mutex lock;
    static std::map<std::string, std::uint32_t> cache;
    const char *value = nullptr;
    if (f.cls == "android/os/Build") {
        if (f.name == "MANUFACTURER" || f.name == "BRAND") value = "PvZ2PC";
        else if (f.name == "MODEL" || f.name == "DEVICE" || f.name == "PRODUCT") value = "PvZ 2: RE PC";
    } else if (f.cls == "android/os/Build$VERSION" && f.name == "RELEASE") {
        value = "14";
    } else if (f.cls == "android/content/Context" && f.name == "AUDIO_SERVICE") {
        value = "audio"; /* the Android SDK constant */
    } else if (f.cls == "com/ea/nimble/Error" && f.name == "ERROR_DOMAIN") {
        value = "NimbleError"; /* com.ea.nimble.Error in the 13.5.2 APK */
    }
    if (value == nullptr) return 0;
    const std::string key = f.cls + "." + f.name;
    std::lock_guard<std::mutex> lk(lock);
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    const std::uint32_t s = c.dup_cstr(value);
    cache[key] = s;
    return s;
}

void handle_jni(GuestCall &c, std::uint32_t slot) {
    std::uint32_t regs_local[16];
    if (c.regs64) {
        for (int i = 0; i < 16; ++i) regs_local[i] = c.arg(i);
    } else {
        for (int i = 0; i < 16; ++i) regs_local[i] = c.regs[i];
    }
    std::uint32_t *regs = regs_local;
    const char *name = slot < kSlotCount ? kSlotNames[slot] : "<beyond-known-table>";

    if (trace::enabled()) {
        c.log("JNI -> %s (slot %u) (env=0x%08x, r1=0x%08x, r2=0x%08x, r3=0x%08x)", name, slot,
              regs[0], regs[1], regs[2], regs[3]);
    }

    if (name_is(name, "GetVersion")) {
        regs[0] = 0x00010006; /* JNI_VERSION_1_6 */
    } else if (name_is(name, "GetJavaVM")) {
        if (c.regs64) {
            c.write64(c.arg(1), kJavaVmPtrAddr);
        } else {
            c.write32(regs[1], kJavaVmPtrAddr);
        }
        regs[0] = 0; /* JNI_OK */
    }
    /* --- strings ---
     *
     * Our jstring IS the UTF-8 byte pointer, so NewStringUTF and
     * GetStringUTFChars are both the identity. Aliasing the caller's buffer
     * rather than copying is safe because the engine's pattern is always
     * NewStringUTF -> Call...Method -> DeleteLocalRef with the source alive
     * throughout; copying would leak, since DeleteLocalRef is a no-op here. */
    else if (name_is(name, "NewStringUTF") || name_is(name, "NewString")) {
        if (std::getenv("PVZ2_TRACE_JNI_STRINGS") != nullptr) {
            const std::string value = c.cstr(regs[1], 256);
            if (value.find("AndroidProxy") != std::string::npos ||
                value.find("SexyAppFramework") != std::string::npos) {
                std::printf("pvz2: [jni-string] %s ptr=0x%08x lr=0x%08x pc=0x%08x value=%s\n",
                            name, static_cast<std::uint32_t>(regs[1]),
                            static_cast<std::uint32_t>(regs[14]),
                            static_cast<std::uint32_t>(regs[15]), value.c_str());
            }
        }
        regs[0] = regs[1];
    } else if (name_is(name, "GetStringUTFChars") || name_is(name, "GetStringChars")) {
        if (regs[2] != 0) c.write32(regs[2], 0); /* *isCopy = JNI_FALSE */
        regs[0] = regs[1];
    } else if (name_is(name, "ReleaseStringUTFChars") || name_is(name, "ReleaseStringChars") ||
               name_is(name, "ReleaseStringCritical")) {
        regs[0] = 0; /* nothing to release: we never copied */
    } else if (name_is(name, "GetStringLength") || name_is(name, "GetStringUTFLength")) {
        regs[0] = (std::uint32_t)c.cstr(regs[1], 4096).size();
    } else if (name_is(name, "GetStringUTFRegion") || name_is(name, "GetStringRegion")) {
        /* (str, start, len, buf) */
        std::uint32_t start = regs[2], len = regs[3], buf = c.arg(4);
        for (std::uint32_t i = 0; i < len; ++i) c.write8(buf + i, c.read8(regs[1] + start + i));
        regs[0] = 0;
    }
    /* --- classes and members --- */
    else if (name_is(name, "FindClass")) {
        const std::string class_name = c.cstr(regs[1], 256);
        if (std::getenv("PVZ2_TRACE_JNI_STRINGS") != nullptr &&
            (class_name.find("AndroidProxy") != std::string::npos ||
             class_name.find("SexyAppFramework") != std::string::npos)) {
            std::printf("pvz2: [jni-string] FindClass ptr=0x%08x lr=0x%08x pc=0x%08x value=%s\n",
                        static_cast<std::uint32_t>(regs[1]),
                        static_cast<std::uint32_t>(regs[14]),
                        static_cast<std::uint32_t>(regs[15]), class_name.c_str());
        }
        regs[0] = c.rt->find_or_alloc_class(class_name);
    } else if (name_is(name, "GetObjectClass")) {
        std::string cn = c.rt->class_name_of_object(regs[1]);
        /* An untagged object gets a generic identity, not a specific bridge
         * class -- guessing one would send its method calls to the wrong hook. */
        if (cn.empty()) cn = "java/lang/Object";
        regs[0] = c.rt->find_or_alloc_class(cn);
    } else if (name_is(name, "GetSuperclass")) {
        regs[0] = c.rt->alloc_fake_handle(); /* nothing dispatches on superclass identity */
    } else if (name_is(name, "IsInstanceOf") || name_is(name, "IsAssignableFrom")) {
        regs[0] = 1;
    } else if (name_is(name, "GetMethodID") || name_is(name, "GetStaticMethodID")) {
        regs[0] = c.rt->find_or_alloc_method(regs[1], c.cstr(regs[2], 256));
        note_method_declared(c, regs[1], regs[2], regs[3], name_is(name, "GetStaticMethodID"));
    } else if (name_is(name, "GetFieldID") || name_is(name, "GetStaticFieldID")) {
        /* M0.8.43: remember which field each id names, so the Get*Field slots
         * can answer for the fields we know and log the ones we do not. */
        /* M0.8.44: one id per (class, name, signature), like a real VM --
         * allocating per call drained the shared fake-handle pool. */
        FieldInfo f{c.rt->class_name_of_handle(regs[1]), c.cstr(regs[2], 256), c.cstr(regs[3], 256)};
        const std::string key = f.cls + '\x1f' + f.name + '\x1f' + f.sig;
        std::lock_guard<std::mutex> lk(g_fields_lock);
        static std::map<std::string, std::uint32_t> ids;
        auto it = ids.find(key);
        if (it == ids.end()) {
            const std::uint32_t h = c.rt->alloc_fake_handle();
            it = ids.emplace(key, h).first;
            g_fields[h] = std::move(f);
        }
        regs[0] = it->second;
    } else if (starts_with(name, "GetStatic") && ends_with(name, "Field")) {
        /* (env, jclass, jfieldID). Wwise's Android sink reads
         * android.os.Build.MANUFACTURER and MODEL during AK::SoundEngine::Init
         * and fails the whole init (AK_Fail) when either comes back NULL --
         * which is what the old catch-all returned, silently. */
        FieldInfo f;
        {
            std::lock_guard<std::mutex> lk(g_fields_lock);
            auto it = g_fields.find(regs[2]);
            if (it != g_fields.end()) f = it->second;
        }
        const std::uint32_t known = static_field_value(c, f);
        if (known == 0) {
            c.log("[jni] UNKNOWN static field %s.%s (%s) via %s -> 0/NULL", f.cls.c_str(),
                  f.name.c_str(), f.sig.c_str(), name);
        }
        regs[0] = known;
    }
    /* --- construction ---
     *
     * These used to fall through to the catch-all default and return 0, so
     * EVERY Java object the engine constructed came back null. The engine
     * stores that null and only complains much later, at use:
     *   "JavaMethod: no jobject to call <Class>.<method>"
     * which is how GooglePlayPurchaseDriver.Refresh() silently did nothing.
     *
     * The constructor itself is dispatched through the normal hook table (the
     * method id in r2 names it), so a hook on "<init>" can capture the
     * arguments -- the native-side handle these bridge classes are built with
     * is passed that way and is needed to call their callbacks back. */
    else if (name_is(name, "NewObject") || name_is(name, "NewObjectV") ||
             name_is(name, "NewObjectA") || name_is(name, "AllocObject")) {
        const std::uint32_t obj = c.rt->new_object(regs[1]);
        if (!name_is(name, "AllocObject")) { /* AllocObject deliberately skips <init> */
            bool is_v = ends_with(name, "V");
            bool is_a = ends_with(name, "A");
            std::uint64_t va = (is_v || is_a) ? (c.regs64 ? c.arg64(3) : regs[3]) : 0;
            dispatch_call(c, obj, 'v', va, is_v, is_a);
        }
        regs[0] = obj;
    }
    /* --- reference management: identity over the raw pointer --- */
    else if (name_is(name, "NewGlobalRef") || name_is(name, "NewLocalRef") ||
             name_is(name, "NewWeakGlobalRef")) {
        regs[0] = regs[1];
    } else if (name_is(name, "DeleteGlobalRef") || name_is(name, "DeleteLocalRef") ||
               name_is(name, "DeleteWeakGlobalRef") || name_is(name, "PushLocalFrame") ||
               name_is(name, "PopLocalFrame") || name_is(name, "EnsureLocalCapacity")) {
        regs[0] = 0;
    } else if (name_is(name, "IsSameObject")) {
        regs[0] = (regs[1] == regs[2]) ? 1u : 0u;
    } else if (name_is(name, "MonitorEnter") || name_is(name, "MonitorExit")) {
        /* Java monitors on our objects would guard nothing: the engine's own
         * pthread mutexes already protect everything shared. */
        regs[0] = 0;
    }
    /* --- arrays: the array object IS its element buffer ---
     *
     * M0.8.44: Java zero-fills a new array (NewObjectArray fills every slot
     * with initialElement), and GetArrayLength must answer ELEMENTS. The heap
     * does neither -- it hands back uninitialised memory and size_of() counts
     * (possibly rounded) bytes -- so each array is cleared here and its element
     * count recorded. */
    else if (starts_with(name, "New") && ends_with(name, "Array") && !name_is(name, "NewArray")) {
        std::uint32_t elem = 4;
        if (name_is(name, "NewByteArray") || name_is(name, "NewBooleanArray")) elem = 1;
        else if (name_is(name, "NewCharArray") || name_is(name, "NewShortArray")) elem = 2;
        else if (name_is(name, "NewLongArray") || name_is(name, "NewDoubleArray")) elem = 8;
        const std::uint32_t count = regs[1];
        const std::uint32_t bytes = count * elem;
        const std::uint32_t addr = c.rt->heap.alloc(bytes != 0 ? bytes : 4u);
        if (addr != 0 && c.in_bounds(addr, bytes != 0 ? bytes : 4u)) {
            std::memset(&c.img->mem[addr], 0, bytes != 0 ? bytes : 4u);
            if (name_is(name, "NewObjectArray") && regs[3] != 0) {
                for (std::uint32_t i = 0; i < count; ++i) c.write32(addr + i * 4u, regs[3]);
            }
            set_array_length(addr, count);
        }
        regs[0] = addr;
    } else if (name_is(name, "GetArrayLength")) {
        std::lock_guard<std::mutex> lk(g_arraylen_lock);
        auto it = g_array_lengths.find(regs[1]);
        regs[0] = (it != g_array_lengths.end()) ? it->second : c.rt->heap.size_of(regs[1]);
    } else if ((starts_with(name, "Get") && ends_with(name, "ArrayElements")) ||
               name_is(name, "GetPrimitiveArrayCritical") || name_is(name, "GetStringCritical")) {
        if (regs[2] != 0) c.write32(regs[2], 0); /* *isCopy = JNI_FALSE */
        regs[0] = regs[1];                       /* the array object already IS the buffer */
    } else if (starts_with(name, "Release")) {
        regs[0] = 0; /* every Release* form: nothing was ever copied */
    } else if (name_is(name, "SetByteArrayRegion") || name_is(name, "SetBooleanArrayRegion")) {
        /* (array, start, len, buf) -- buf is the 5th JNI argument, so it spills
         * onto the guest stack past r3. */
        std::uint32_t array = regs[1], start = regs[2], len = regs[3], buf = c.arg(4);
        for (std::uint32_t i = 0; i < len; ++i) c.write8(array + start + i, c.read8(buf + i));
        regs[0] = 0;
    } else if (name_is(name, "GetByteArrayRegion") || name_is(name, "GetBooleanArrayRegion")) {
        std::uint32_t array = regs[1], start = regs[2], len = regs[3], buf = c.arg(4);
        for (std::uint32_t i = 0; i < len; ++i) c.write8(buf + i, c.read8(array + start + i));
        regs[0] = 0;
    } else if (name_is(name, "GetObjectArrayElement")) {
        regs[0] = c.read32(regs[1] + regs[2] * 4);
    } else if (name_is(name, "SetObjectArrayElement")) {
        c.write32(regs[1] + regs[2] * 4, regs[3]);
        regs[0] = 0;
    }
    /* --- exceptions: nothing throws here --- */
    else if (name_is(name, "ExceptionCheck") || name_is(name, "ExceptionOccurred") ||
             name_is(name, "ExceptionClear") || name_is(name, "ExceptionDescribe") ||
             name_is(name, "Throw") || name_is(name, "ThrowNew")) {
        regs[0] = 0;
    }
    /* --- direct byte buffers ---
     *
     * Our object model already says "the object IS its payload address", so
     * wrapping and unwrapping are both the identity. Unimplemented, this
     * returned garbage and UI_ProcessEvents could not find its buffer. */
    else if (name_is(name, "NewDirectByteBuffer")) {
        /* M0.8.45: NewDirectByteBuffer(env, address, jlong capacity) -- the
         * capacity (r2:r3) is recorded, so GetDirectBufferCapacity and the
         * Java-side readers (Glu md5) know the buffer's real length instead of
         * guessing from the heap block around it. */
        note_direct_buffer(regs[1], regs[3] != 0 ? 0xFFFFFFFFu : regs[2]);
        regs[0] = regs[1];
    } else if (name_is(name, "GetDirectBufferAddress")) {
        regs[0] = regs[1];
    } else if (name_is(name, "GetDirectBufferCapacity")) {
        std::uint32_t cap = 0;
        if (!direct_buffer_capacity(regs[1], &cap)) cap = c.rt->heap.size_of(regs[1]);
        regs[0] = cap;
        regs[1] = 0; /* jlong result: r0:r1 (r1 used to keep whatever was there) */
    }
    /* --- registered natives ---
     *
     * RegisterNatives(clazz, JNINativeMethod methods[], nMethods). Each
     * JNINativeMethod is three pointers -- name, signature, fnPtr -- so 12 bytes
     * apart. Recording (class, name) -> fnPtr is what lets a hook call one of the
     * engine's own natives back (the purchase driver's FirePaymentComplete); left
     * unhooked this returned JNI_OK and silently threw the addresses away. */
    else if (name_is(name, "RegisterNatives")) {
        const std::string cn = c.rt->class_name_of_handle(regs[1]);
        const std::uint32_t methods = regs[2];
        const std::uint32_t count = regs[3];
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::uint32_t entry = methods + i * 12;
            const std::uint32_t name_ptr = c.read32(entry + 0);
            const std::uint32_t fn_ptr = c.read32(entry + 8);
            if (name_ptr == 0 || fn_ptr == 0) continue;
            register_native_method(cn, c.cstr(name_ptr, 256), fn_ptr);
        }
        regs[0] = 0; /* JNI_OK */
    }
    /* --- calls into Java ---
     *
     * The V/A variants pass the arguments through a va_list in r3 (on AAPCS
     * that is just a pointer to the argument block), which is where a method
     * like Resources_GetAssetFileInfo reads them from. The plain variant
     * spreads them across r3 + the stack instead. */
    else if (starts_with(name, "Call")) {
        /* Decode the slot name rather than list all 60 Call* variants: strip
         * "Call", then the "Static"/"Nonvirtual" qualifier, and what remains
         * starts with the Java return type. */
        const char *tail = name + 4;
        if (starts_with(tail, "Static")) tail += 6;
        if (starts_with(tail, "Nonvirtual")) tail += 10;

        char kind = 'v';
        if (starts_with(tail, "Boolean")) kind = 'b';
        else if (starts_with(tail, "Object")) kind = 'o';
        else if (starts_with(tail, "Long")) kind = 'l';
        /* M0.8.44: under ARM32 softfp a jdouble comes back in r0:r1, exactly
         * like a jlong (hooks return its bits with ret64). AArch64 returns it
         * in d0, which this path does not model, so it keeps the old kind. */
        else if (starts_with(tail, "Double") && !c.regs64) kind = 'l';
        else if (starts_with(tail, "Void")) kind = 'v';
        else kind = 'i'; /* Int/Short/Byte/Char/Float all come back in r0 */

        /* The V and A suffixes are what say the arguments arrive as a list. */
        bool is_v = ends_with(name, "V");
        bool is_a = ends_with(name, "A");
        std::uint64_t va = (is_v || is_a) ? (c.regs64 ? c.arg64(3) : regs[3]) : 0;
        dispatch_call(c, c.arg(1), kind, va, is_v, is_a);
        return;
    } else {
        regs[0] = 0; /* every remaining slot: the JNI default */
    }
    c.set_result(regs_local[0]);
}

/* ------------------------------------------------------------- the JavaVM */

void handle_javavm(GuestCall &c, std::uint32_t slot) {
    /* M0.8.33 diagnostic: record the exact JavaVM outEnv pointer. A bad
     * outEnv alias can overwrite the first word of our fake JNIEnv. */
    static std::atomic<unsigned> env_reports{0};
    const bool trace_env = slot == 4 || slot == 6 || slot == 7;
    const std::uint64_t out_env = c.regs64 ? c.arg64(1) : c.arg(1);
    const std::uint64_t out_size = c.regs64 ? 8u : 4u;
    const std::uint64_t before = trace_env && c.in_bounds(out_env, static_cast<std::uint32_t>(out_size))
                                     ? (c.regs64 ? c.read64(out_env) : c.read32(out_env))
                                     : 0xFFFFFFFFFFFFFFFFull;
    const unsigned report_index = trace_env ? env_reports.fetch_add(1, std::memory_order_relaxed) : 32u;
    const bool report = trace_env && report_index < 32u;
    if (report) {
        std::printf("pvz2: [jni-env-watch] JavaVM slot=%u vm=0x%08x outEnv=0x%llx arg2=0x%08x before=0x%llx\n",
                    slot, c.arg(0), static_cast<unsigned long long>(out_env), c.arg(2),
                    static_cast<unsigned long long>(before));
    }

    /* JNIInvokeInterface layout: 0-2 reserved, 3 DestroyJavaVM,
     * 4 AttachCurrentThread, 5 DetachCurrentThread, 6 GetEnv,
     * 7 AttachCurrentThreadAsDaemon.
     *
     * GetEnv/AttachCurrentThread* all take (JavaVM*, void** outEnv, ...) and
     * MUST actually write our fake JNIEnv* into *outEnv. Callers that re-derive
     * env through GetEnv() -- real engine code does this off the main thread and
     * from C++ singletons, not just at JNI_OnLoad -- otherwise get NULL and
     * dispatch through it. That exact gap made sub_9EB684's GetEnv() hand
     * sub_9EB77C a null env, which then called IsSameObject through it and
     * landed on garbage: the "exception 0 at pc=0x6090" during
     * applicationWillFinishLaunching. */
    if (slot == 4 || slot == 6 || slot == 7) {
        if (c.regs64) {
            c.write64(c.arg(1), kJniEnvPtrAddr);
        } else {
            c.write32(c.arg(1), kJniEnvPtrAddr);
        }
    }
    c.set_result(0); /* JNI_OK for all of them */
    if (report) {
        const std::uint64_t after = c.in_bounds(out_env, static_cast<std::uint32_t>(out_size))
                                        ? (c.regs64 ? c.read64(out_env) : c.read32(out_env))
                                        : 0xFFFFFFFFFFFFFFFFull;
        std::printf("pvz2: [jni-env-watch] JavaVM slot=%u wrote JNIEnv*=0x%08x after=0x%llx\n",
                    slot, kJniEnvPtrAddr, static_cast<unsigned long long>(after));
        std::fflush(stdout);
    }
}

}  // namespace

/* ------------------------------------------------------------- interface */

std::uint32_t jni_slot_count() { return kSlotCount; }

const char *jni_slot_name(std::uint32_t slot) {
    return slot < kSlotCount ? kSlotNames[slot] : "<beyond-known-table>";
}

void register_native_method(const std::string &class_name, const std::string &method,
                            std::uint64_t fn_addr) {
    std::lock_guard<std::mutex> lk(g_natives_lock);
    g_native_methods[std::make_pair(class_name, method)] = fn_addr;
}
std::uint64_t find_native_method(const std::string &class_name, const std::string &method) {
    std::lock_guard<std::mutex> lk(g_natives_lock);
    auto it = g_native_methods.find(std::make_pair(class_name, method));
    return it == g_native_methods.end() ? 0 : it->second;
}

std::uint64_t find_native_method_by_name(const std::string &method) {
    std::lock_guard<std::mutex> lk(g_natives_lock);
    for (const auto &entry : g_native_methods) {
        if (entry.first.second == method) return entry.second;
    }
    return 0;
}

void dump_registered_native_methods(std::uint64_t main_image_base,
                                    std::uint64_t main_image_span) {
    std::lock_guard<std::mutex> lk(g_natives_lock);
    std::printf("pvz2: [jni-probe] %zu registered native method(s)\n",
                g_native_methods.size());
    for (const auto &entry : g_native_methods) {
        const std::uint64_t address = entry.second;
        if (address >= main_image_base &&
            address - main_image_base < main_image_span) {
            std::printf("pvz2: [jni-probe] %s.%s -> libPVZ2+0x%llx (guest 0x%08llx)\n",
                        entry.first.first.c_str(), entry.first.second.c_str(),
                        (unsigned long long)(address - main_image_base),
                        (unsigned long long)address);
        } else {
            std::printf("pvz2: [jni-probe] %s.%s -> guest 0x%08llx (outside libPVZ2)\n",
                        entry.first.first.c_str(), entry.first.second.c_str(),
                        (unsigned long long)address);
        }
    }
    std::fflush(stdout);
}

void set_array_length(std::uint64_t array, std::uint32_t count) {
    std::lock_guard<std::mutex> lk(g_arraylen_lock);
    g_array_lengths[array] = count;
}

bool get_array_length(std::uint64_t array, std::uint32_t *count) {
    std::lock_guard<std::mutex> lk(g_arraylen_lock);
    auto it = g_array_lengths.find(array);
    if (it == g_array_lengths.end()) return false;
    *count = it->second;
    return true;
}

std::uint32_t DexCall::arg(int i) const {
    if (c.regs64) {
        if (is_array) {
            /* Call*MethodA: const jvalue* array, 8 bytes per element on 64-bit */
            return (std::uint32_t)c.read64(va + (std::uint64_t)i * 8);
        } else if (is_va_list && va != 0) {
            /* Call*MethodV: AArch64 AAPCS64 va_list struct:
             * struct { void *__stack; void *__gr_top; void *__vr_top; int __gr_offs; int __vr_offs; }
             * For JNI methods, the first 3 fixed arguments (env, thiz, methodID) occupy x0..x2.
             * Vararg arguments start at register x3 (index 0 -> x3, index 1 -> x4... index 4 -> x7).
             * Arguments 0..4 are in the register save area at (__gr_top - 40 + i * 8).
             * Arguments 5+ are on the stack at (__stack + (i - 5) * 8). */
            std::uint64_t stack_ptr = c.read64(va + 0);
            std::uint64_t gr_top = c.read64(va + 8);
            if (i < 5) {
                return (std::uint32_t)c.read64(gr_top - 40 + (std::uint64_t)i * 8);
            } else {
                return (std::uint32_t)c.read64(stack_ptr + (std::uint64_t)(i - 5) * 8);
            }
        } else {
            /* Plain Call*Method (no V/A): varargs start at x3 (i=0 -> x3 ... i=4 -> x7, i>=5 -> stack) */
            if (i < 5) {
                return (std::uint32_t)c.arg64(i + 3);
            } else {
                return (std::uint32_t)c.read64(c.sp64() + (std::uint64_t)(i - 5) * 8);
            }
        }
    }
    if (va == 0) {
        /* The plain CallXxxMethod variant on ARM32 */
        c.log("[dex] %s.%s wants argument %d but was called without a va_list",
              class_name.c_str(), method_name.c_str(), i);
        return 0;
    }
    return c.read32(va + (std::uint32_t)i * 4);
}

std::string DexCall::string_arg(int i) const {
    std::uint32_t p = arg(i);
    return p == 0 ? std::string() : c.cstr(p, 1024);
}

void DexCall::ret_string(const std::string &s) {
    /* Each value manufactured while answering a call needs its own address that
     * stays live for the process: the engine keeps these (it calls NewGlobalRef
     * on them), so a shared scratch buffer would alias. */
    result = c.dup_cstr(s);
}

void report_call_census() {
    /* Wall time, not frames: the question is "has anything happened lately",
     * and at three thousand frames a second a frame count is not that. */
    using clock = std::chrono::steady_clock;
    constexpr auto kPeriod = std::chrono::seconds(5);
    constexpr std::size_t kMaxLines = 128; /* M0.8.16: full startup census, not only top 8 */

    static clock::time_point last = clock::now();
    const clock::time_point now = clock::now();
    if (now - last < kPeriod) return;
    const double secs = std::chrono::duration<double>(now - last).count();
    last = now;

    struct Line {
        std::uint64_t delta;
        std::uint64_t total;
        std::string text;
        bool hooked;
        char ret_kind;
    };
    std::vector<Line> lines;
    std::uint64_t unresolved_delta = 0;
    {
        std::lock_guard<std::mutex> lk(g_census_lock);
        for (auto &kv : g_census) {
            CensusRow &row = kv.second;
            if (row.calls == row.reported) continue;
            lines.push_back({row.calls - row.reported, row.calls,
                             kv.first.first + "." + kv.first.second, row.hooked, row.ret_kind});
            row.reported = row.calls;
        }
        unresolved_delta = g_unresolved - g_unresolved_reported;
        g_unresolved_reported = g_unresolved;
    }

    if (lines.empty() && unresolved_delta == 0) {
        /* The useful negative result: the engine has not asked Java for
         * anything in five seconds. Whatever it is waiting on, it is not us --
         * so look at guest threads and locks, not at the hook table. */
        std::printf("pvz2: [jni] no Java calls in the last %.0fs -- the engine is not waiting on "
                    "this layer\n", secs);
        return;
    }

    std::sort(lines.begin(), lines.end(),
              [](const Line &a, const Line &b) { return a.delta > b.delta; });

    std::printf("pvz2: [jni] %zu method(s) called in the last %.0fs:\n", lines.size(), secs);
    for (std::size_t i = 0; i < lines.size() && i < kMaxLines; ++i) {
        const Line &l = lines[i];
        char note[64] = "";
        if (!l.hooked) {
            std::snprintf(note, sizeof(note), "  UNHOOKED -> %s", unhooked_answer(l.ret_kind));
        }
        std::printf("pvz2: [jni]   %-58s x%-7llu (total %llu)%s\n", l.text.c_str(),
                    (unsigned long long)l.delta, (unsigned long long)l.total, note);
    }
    if (lines.size() > kMaxLines) {
        std::printf("pvz2: [jni]   ... and %zu more\n", lines.size() - kMaxLines);
    }
    if (unresolved_delta != 0) {
        std::printf("pvz2: [jni]   %llu call(s) through a jmethodID we never issued\n",
                    (unsigned long long)unresolved_delta);
    }
    std::fflush(stdout);
}

namespace {
std::mutex g_direct_lock;
std::map<std::uint32_t, std::uint32_t> g_direct_caps;
}  // namespace

void note_direct_buffer(std::uint32_t addr, std::uint32_t capacity) {
    std::lock_guard<std::mutex> lk(g_direct_lock);
    g_direct_caps[addr] = capacity;
}

bool direct_buffer_capacity(std::uint32_t addr, std::uint32_t *capacity) {
    std::lock_guard<std::mutex> lk(g_direct_lock);
    auto it = g_direct_caps.find(addr);
    if (it == g_direct_caps.end()) return false;
    *capacity = it->second;
    return true;
}

const HookTable &hook_table() {
    static const HookTable table = [] {
        HookTable t;
        register_android_game_app(t);
        register_android_surface_view(t);
        register_android_http(t);
        register_framework_activity(t);
        register_google_play(t);
        register_facebook(t);
        register_purchase_driver(t);
        register_nimble(t);
        register_android_platform(t);
        register_glue_csdk(t);
        register_gluads_bridge(t);
        register_gluads_analytics_more(t);
        register_java_util(t);
        return t;
    }();
    return table;
}

void install(pvz2_elf_image_t *img) {
    auto write32 = [&](std::uint32_t addr, std::uint32_t value) {
        std::memcpy(&img->mem[addr], &value, 4);
    };
    auto write64 = [&](std::uint32_t addr, std::uint64_t value) {
        std::memcpy(&img->mem[addr], &value, 8);
    };

    if (img->is_64bit) {
        /* AArch64: SVC #imm16 (0xd4000001 | ((swi & 0xffff) << 5)) and RET (0xd65f03c0).
         * Function table has 8-byte pointers. */
        for (std::uint32_t i = 0; i < kSlotCount; ++i) {
            std::uint32_t stub = kJniStubsAddr + i * 8;
            std::uint32_t swi = kJniSvcBase + i;
            write32(stub + 0, 0xd4000001u | ((swi & 0xffffu) << 5)); /* AArch64 SVC #swi */
            write32(stub + 4, 0xd65f03c0u);                          /* AArch64 RET      */
            write64(kJniTableAddr + i * 8, stub);
        }
        write64(kJniEnvPtrAddr, kJniTableAddr);

        for (std::uint32_t i = 0; i < kJavaVmSlots; ++i) {
            std::uint32_t stub = kJavaVmStubsAddr + i * 8;
            std::uint32_t swi = kJavaVmSvcBase + i;
            write32(stub + 0, 0xd4000001u | ((swi & 0xffffu) << 5));
            write32(stub + 4, 0xd65f03c0u);
            write64(kJavaVmTableAddr + i * 8, stub);
        }
        write64(kJavaVmPtrAddr, kJavaVmTableAddr);
    } else {
        /* ARM32: SVC #imm24 and BX LR. Function table has 4-byte pointers. */
        for (std::uint32_t i = 0; i < kSlotCount; ++i) {
            std::uint32_t stub = kJniStubsAddr + i * 8;
            write32(stub + 0, 0xEF000000u | (kJniSvcBase + i)); /* SVC #imm24 */
            write32(stub + 4, 0xE12FFF1Eu);                     /* BX LR      */
            write32(kJniTableAddr + i * 4, stub);
        }
        write32(kJniEnvPtrAddr, kJniTableAddr);

        for (std::uint32_t i = 0; i < kJavaVmSlots; ++i) {
            std::uint32_t stub = kJavaVmStubsAddr + i * 8;
            write32(stub + 0, 0xEF000000u | (kJavaVmSvcBase + i));
            write32(stub + 4, 0xE12FFF1Eu);
            write32(kJavaVmTableAddr + i * 4, stub);
        }
        write32(kJavaVmPtrAddr, kJavaVmTableAddr);
    }

    std::printf("pvz2: [dex] JNIEnv at 0x%08x (%u slots), JavaVM at 0x%08x, %zu method hooks (%s)\n",
                kJniEnvPtrAddr, kSlotCount, kJavaVmPtrAddr, hook_table().size(),
                img->is_64bit ? "64-bit" : "32-bit");
}

bool owns_svc(std::uint32_t swi) {
    return (swi >= kJniSvcBase && swi < kJniSvcBase + kSlotCount) ||
           (swi >= kJavaVmSvcBase && swi < kJavaVmSvcBase + kJavaVmSlots);
}

void dispatch_svc(GuestCall &c, std::uint32_t swi) {
    if (swi >= kJavaVmSvcBase && swi < kJavaVmSvcBase + kJavaVmSlots) {
        handle_javavm(c, swi - kJavaVmSvcBase);
        return;
    }
    handle_jni(c, swi - kJniSvcBase);
}

}  // namespace dex
}  // namespace pvz2native
