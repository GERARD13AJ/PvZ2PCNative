// SPDX-License-Identifier: MIT
/* java.util collections and java.lang boxes (M0.8.44).
 *
 * The 13.5.2 native code builds and reads real Java objects through JNI:
 * analytics events are HashMaps of boxed Longs and Booleans, and
 * GluAnalytics.getCustomProperties() hands back a Map<String, Object> that the
 * native side walks and copies into its own std::map. With every one of these
 * methods unhooked the engine received null everywhere; the privacy map then
 * lacked "usageSharing"/"internalTargetedAds" and std::map::at threw an
 * uncaught std::out_of_range one frame after the consent flow.
 *
 * Objects are host-side records keyed by their jobject (an 8-byte guest heap
 * block from GuestRuntime::new_object, tagged with its class so GetObjectClass
 * names it). Keys compare like Java's equals(): strings (our jstrings are
 * untagged UTF-8 pointers) by content, boxes by value, anything else by
 * identity. Iteration order is insertion order (a HashMap promises none).
 * Methods that are not modelled stay unhooked, so the JNI census still names
 * them. */

#include <pvz2native/dex/hooks/java_util.h>

#include <pvz2native/runtime/guest_runtime.h>

#include <cstdint>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace pvz2native {
namespace dex {
namespace {

enum class Kind { Map, Collection, Iterator, Entry, Boolean, Long, Integer, Double, Float };

struct JObj {
    Kind kind = Kind::Map;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> kv; /* Map */
    std::vector<std::uint32_t> items;                       /* Collection, Iterator */
    std::size_t pos = 0;                                    /* Iterator */
    std::uint32_t key = 0, value = 0;                       /* Entry */
    std::int64_t i = 0;                                     /* Boolean/Long/Integer */
    double d = 0.0;                                         /* Double/Float */
};

/* Lock order: g_lock may be held while GuestRuntime takes its own locks
 * (class_name_of_object); never the other way round. */
std::mutex g_lock;
std::unordered_map<std::uint32_t, JObj> g_objs;
std::uint32_t g_true = 0, g_false = 0;

std::mutex g_prefs_lock;
std::map<std::string, bool> g_analytics_prefs;

std::uint32_t make(GuestCall &c, const char *cls, JObj o) {
    const std::uint32_t h = c.rt->new_object(c.rt->find_or_alloc_class(cls));
    std::lock_guard<std::mutex> lk(g_lock);
    g_objs[h] = std::move(o);
    return h;
}

JObj *find_locked(std::uint32_t h) {
    auto it = g_objs.find(h);
    return it == g_objs.end() ? nullptr : &it->second;
}

bool is_jstring(GuestCall &c, std::uint32_t h) {
    return h != 0 && c.rt->class_name_of_object(h).empty() && g_objs.find(h) == g_objs.end();
}

/* Java equals() for the keys this code sees. Call with g_lock held. */
bool same_locked(GuestCall &c, std::uint32_t a, std::uint32_t b) {
    if (a == b) return true;
    if (a == 0 || b == 0) return false;
    if (is_jstring(c, a) && is_jstring(c, b)) return c.cstr(a, 1024) == c.cstr(b, 1024);
    const JObj *x = find_locked(a), *y = find_locked(b);
    if (x == nullptr || y == nullptr || x->kind != y->kind) return false;
    switch (x->kind) {
        case Kind::Boolean:
        case Kind::Long:
        case Kind::Integer: return x->i == y->i;
        case Kind::Double:
        case Kind::Float: return x->d == y->d;
        default: return false;
    }
}

/* A wide (long/double) argument when it is the first vararg: 8-byte aligned
 * in a va_list, or the first 8-byte jvalue slot. */
std::uint64_t wide_arg0(DexCall &d) {
    if (d.va == 0 || d.c.regs64) return 0;
    std::uint32_t at = static_cast<std::uint32_t>(d.va);
    if (!d.is_array) at = (at + 7u) & ~7u;
    return static_cast<std::uint64_t>(d.c.read32(at)) |
           (static_cast<std::uint64_t>(d.c.read32(at + 4)) << 32);
}

double wide_arg0_double(DexCall &d) {
    const std::uint64_t bits = wide_arg0(d);
    double v = 0.0;
    std::memcpy(&v, &bits, sizeof v);
    return v;
}

/* --- Map / HashMap ---------------------------------------------------------- */

void map_init(DexCall &d) {
    std::lock_guard<std::mutex> lk(g_lock);
    g_objs[d.thiz] = JObj{};
}

JObj *map_locked(DexCall &d) {
    JObj *m = find_locked(d.thiz);
    if (m == nullptr) { /* a Map we never saw constructed: start it empty */
        m = &g_objs[d.thiz];
        m->kind = Kind::Map;
    }
    return m->kind == Kind::Map ? m : nullptr;
}

void map_put(DexCall &d) {
    const std::uint32_t k = d.arg(0), v = d.arg(1);
    std::lock_guard<std::mutex> lk(g_lock);
    JObj *m = map_locked(d);
    if (m == nullptr) return;
    for (auto &p : m->kv) {
        if (same_locked(d.c, p.first, k)) {
            const std::uint32_t old = p.second;
            p.second = v;
            d.ret(old);
            return;
        }
    }
    m->kv.emplace_back(k, v);
    d.ret(0);
}

void map_get(DexCall &d) {
    const std::uint32_t k = d.arg(0);
    std::lock_guard<std::mutex> lk(g_lock);
    JObj *m = map_locked(d);
    if (m == nullptr) return;
    for (const auto &p : m->kv) {
        if (same_locked(d.c, p.first, k)) {
            d.ret(p.second);
            return;
        }
    }
    d.ret(0);
}

void map_contains_key(DexCall &d) {
    const std::uint32_t k = d.arg(0);
    std::lock_guard<std::mutex> lk(g_lock);
    JObj *m = map_locked(d);
    bool found = false;
    if (m != nullptr)
        for (const auto &p : m->kv) found = found || same_locked(d.c, p.first, k);
    d.ret_bool(found);
}

void map_remove(DexCall &d) {
    const std::uint32_t k = d.arg(0);
    std::lock_guard<std::mutex> lk(g_lock);
    JObj *m = map_locked(d);
    if (m == nullptr) return;
    for (auto it = m->kv.begin(); it != m->kv.end(); ++it) {
        if (same_locked(d.c, it->first, k)) {
            const std::uint32_t old = it->second;
            m->kv.erase(it);
            d.ret(old);
            return;
        }
    }
    d.ret(0);
}

void map_size(DexCall &d) {
    std::lock_guard<std::mutex> lk(g_lock);
    JObj *m = map_locked(d);
    d.ret(m ? static_cast<std::uint32_t>(m->kv.size()) : 0u);
}

void map_is_empty(DexCall &d) {
    std::lock_guard<std::mutex> lk(g_lock);
    JObj *m = map_locked(d);
    d.ret_bool(m == nullptr || m->kv.empty());
}

void map_clear(DexCall &d) {
    std::lock_guard<std::mutex> lk(g_lock);
    if (JObj *m = map_locked(d)) m->kv.clear();
}

std::vector<std::pair<std::uint32_t, std::uint32_t>> map_snapshot(DexCall &d) {
    std::lock_guard<std::mutex> lk(g_lock);
    JObj *m = map_locked(d);
    return m ? m->kv : std::vector<std::pair<std::uint32_t, std::uint32_t>>{};
}

/* entrySet/keySet/values return snapshots, which is all a native walk needs. */
void map_entry_set(DexCall &d) {
    JObj set;
    set.kind = Kind::Collection;
    for (const auto &p : map_snapshot(d)) {
        JObj e;
        e.kind = Kind::Entry;
        e.key = p.first;
        e.value = p.second;
        set.items.push_back(make(d.c, "java/util/Map$Entry", std::move(e)));
    }
    d.ret(make(d.c, "java/util/HashSet", std::move(set)));
}

void map_key_set(DexCall &d) {
    JObj set;
    set.kind = Kind::Collection;
    for (const auto &p : map_snapshot(d)) set.items.push_back(p.first);
    d.ret(make(d.c, "java/util/HashSet", std::move(set)));
}

void map_values(DexCall &d) {
    JObj col;
    col.kind = Kind::Collection;
    for (const auto &p : map_snapshot(d)) col.items.push_back(p.second);
    d.ret(make(d.c, "java/util/ArrayList", std::move(col)));
}

/* --- Collection / Set / List ---------------------------------------------- */

void col_init(DexCall &d) {
    std::lock_guard<std::mutex> lk(g_lock);
    JObj o;
    o.kind = Kind::Collection;
    g_objs[d.thiz] = std::move(o);
}

JObj *col_locked(DexCall &d) {
    JObj *o = find_locked(d.thiz);
    if (o == nullptr) {
        o = &g_objs[d.thiz];
        o->kind = Kind::Collection;
    }
    return o->kind == Kind::Collection ? o : nullptr;
}

void col_size(DexCall &d) {
    std::lock_guard<std::mutex> lk(g_lock);
    JObj *o = col_locked(d);
    d.ret(o ? static_cast<std::uint32_t>(o->items.size()) : 0u);
}

void col_is_empty(DexCall &d) {
    std::lock_guard<std::mutex> lk(g_lock);
    JObj *o = col_locked(d);
    d.ret_bool(o == nullptr || o->items.empty());
}

void col_add(DexCall &d) {
    const std::uint32_t v = d.arg(0);
    std::lock_guard<std::mutex> lk(g_lock);
    if (JObj *o = col_locked(d)) o->items.push_back(v);
    d.ret_bool(true);
}

void col_get(DexCall &d) {
    const std::uint32_t i = d.arg(0);
    std::lock_guard<std::mutex> lk(g_lock);
    JObj *o = col_locked(d);
    d.ret(o && i < o->items.size() ? o->items[i] : 0u);
}

void col_contains(DexCall &d) {
    const std::uint32_t v = d.arg(0);
    std::lock_guard<std::mutex> lk(g_lock);
    JObj *o = col_locked(d);
    bool found = false;
    if (o != nullptr)
        for (std::uint32_t x : o->items) found = found || same_locked(d.c, x, v);
    d.ret_bool(found);
}

void col_iterator(DexCall &d) {
    JObj it;
    it.kind = Kind::Iterator;
    {
        std::lock_guard<std::mutex> lk(g_lock);
        if (JObj *o = col_locked(d)) it.items = o->items;
    }
    d.ret(make(d.c, "java/util/Iterator", std::move(it)));
}

void col_to_array(DexCall &d) {
    std::vector<std::uint32_t> items;
    {
        std::lock_guard<std::mutex> lk(g_lock);
        if (JObj *o = col_locked(d)) items = o->items;
    }
    const std::uint32_t bytes = items.empty() ? 4u : static_cast<std::uint32_t>(items.size()) * 4u;
    const std::uint32_t arr = d.c.rt->heap.alloc(bytes);
    if (arr == 0) return;
    for (std::size_t i = 0; i < items.size(); ++i) d.c.write32(arr + static_cast<std::uint32_t>(i) * 4u, items[i]);
    set_array_length(arr, static_cast<std::uint32_t>(items.size()));
    d.ret(arr);
}

/* --- Iterator / Map.Entry ------------------------------------------------- */

void it_has_next(DexCall &d) {
    std::lock_guard<std::mutex> lk(g_lock);
    JObj *o = find_locked(d.thiz);
    d.ret_bool(o != nullptr && o->kind == Kind::Iterator && o->pos < o->items.size());
}

void it_next(DexCall &d) {
    std::lock_guard<std::mutex> lk(g_lock);
    JObj *o = find_locked(d.thiz);
    if (o == nullptr || o->kind != Kind::Iterator || o->pos >= o->items.size()) {
        d.ret(0); /* Java would throw NoSuchElementException */
        return;
    }
    d.ret(o->items[o->pos++]);
}

void entry_get_key(DexCall &d) {
    std::lock_guard<std::mutex> lk(g_lock);
    JObj *o = find_locked(d.thiz);
    d.ret(o && o->kind == Kind::Entry ? o->key : 0u);
}

void entry_get_value(DexCall &d) {
    std::lock_guard<std::mutex> lk(g_lock);
    JObj *o = find_locked(d.thiz);
    d.ret(o && o->kind == Kind::Entry ? o->value : 0u);
}

/* --- boxes ----------------------------------------------------------------- */

std::uint32_t box_int(GuestCall &c, const char *cls, Kind kind, std::int64_t v) {
    JObj o;
    o.kind = kind;
    o.i = v;
    return make(c, cls, std::move(o));
}

std::uint32_t box_double(GuestCall &c, const char *cls, Kind kind, double v) {
    JObj o;
    o.kind = kind;
    o.d = v;
    return make(c, cls, std::move(o));
}

void boolean_value_of(DexCall &d) { d.ret(java_boolean_box(d.c, d.arg(0) != 0)); }

void long_value_of(DexCall &d) {
    d.ret(box_int(d.c, "java/lang/Long", Kind::Long, static_cast<std::int64_t>(wide_arg0(d))));
}

void integer_value_of(DexCall &d) {
    d.ret(box_int(d.c, "java/lang/Integer", Kind::Integer, static_cast<std::int32_t>(d.arg(0))));
}

void double_value_of(DexCall &d) {
    d.ret(box_double(d.c, "java/lang/Double", Kind::Double, wide_arg0_double(d)));
}

/* A float vararg is promoted to double in a va_list; a jvalue holds a float. */
void float_value_of(DexCall &d) {
    double v = 0.0;
    if (d.is_array && d.va != 0) {
        const std::uint32_t bits = d.c.read32(static_cast<std::uint32_t>(d.va));
        float f = 0.0f;
        std::memcpy(&f, &bits, 4);
        v = f;
    } else {
        v = wide_arg0_double(d);
    }
    d.ret(box_double(d.c, "java/lang/Float", Kind::Float, v));
}

/* xxxValue() on any box: the stored value converted the way Java's Number does. */
bool read_box(std::uint32_t h, JObj *out) {
    std::lock_guard<std::mutex> lk(g_lock);
    const JObj *o = find_locked(h);
    if (o == nullptr) return false;
    *out = *o;
    return true;
}

std::int64_t as_long(const JObj &o) {
    return (o.kind == Kind::Double || o.kind == Kind::Float) ? static_cast<std::int64_t>(o.d) : o.i;
}

double as_double(const JObj &o) {
    return (o.kind == Kind::Double || o.kind == Kind::Float) ? o.d : static_cast<double>(o.i);
}

void boolean_boolean_value(DexCall &d) {
    JObj o;
    d.ret_bool(read_box(d.thiz, &o) && o.i != 0);
}

void number_int_value(DexCall &d) {
    JObj o;
    d.ret(read_box(d.thiz, &o) ? static_cast<std::uint32_t>(as_long(o)) : 0u);
}

void number_long_value(DexCall &d) {
    JObj o;
    d.ret64(read_box(d.thiz, &o) ? static_cast<std::uint64_t>(as_long(o)) : 0u);
}

void number_double_value(DexCall &d) {
    JObj o;
    const double v = read_box(d.thiz, &o) ? as_double(o) : 0.0;
    std::uint64_t bits = 0;
    std::memcpy(&bits, &v, 8);
    d.ret64(bits);
}

void number_float_value(DexCall &d) {
    JObj o;
    const float v = read_box(d.thiz, &o) ? static_cast<float>(as_double(o)) : 0.0f;
    std::uint32_t bits = 0;
    std::memcpy(&bits, &v, 4);
    d.ret(bits);
}

/* --- GluAnalytics custom properties --------------------------------------
 *
 * GluAnalytics (classes2.dex): getCustomProperties() returns a HashMap with
 * BOTH keys, each read from its SharedPreferences with default true;
 * setCustomProperties(map) stores whichever of the two keys the map has. */
constexpr const char *kUsageSharing = "usageSharing";
constexpr const char *kInternalTargetedAds = "internalTargetedAds";

bool analytics_pref(const char *key) {
    bool v = true;
    glu_analytics_pref(key, &v);
    return v;
}

void analytics_get_custom_properties(DexCall &d) {
    const std::uint32_t map = make(d.c, "java/util/HashMap", JObj{});
    const bool usage = analytics_pref(kUsageSharing);
    const bool ads = analytics_pref(kInternalTargetedAds);
    /* Boxes and strings first: java_boolean_box takes g_lock itself. */
    const std::uint32_t usage_box = java_boolean_box(d.c, usage);
    const std::uint32_t ads_box = java_boolean_box(d.c, ads);
    const std::uint32_t usage_key = d.c.dup_cstr(kUsageSharing);
    const std::uint32_t ads_key = d.c.dup_cstr(kInternalTargetedAds);
    {
        std::lock_guard<std::mutex> lk(g_lock);
        JObj &m = g_objs[map];
        m.kv.emplace_back(usage_key, usage_box);
        m.kv.emplace_back(ads_key, ads_box);
    }
    d.c.log("[analytics] getCustomProperties() -> {usageSharing=%d, internalTargetedAds=%d}",
            usage ? 1 : 0, ads ? 1 : 0);
    d.ret(map);
}

void analytics_set_custom_properties(DexCall &d) {
    const std::uint32_t map = d.arg(0);
    std::vector<std::pair<std::uint32_t, std::uint32_t>> kv;
    {
        std::lock_guard<std::mutex> lk(g_lock);
        if (const JObj *m = find_locked(map)) kv = m->kv;
    }
    for (const auto &p : kv) {
        if (p.first == 0) continue;
        const std::string key = d.c.cstr(p.first, 256);
        if (key != kUsageSharing && key != kInternalTargetedAds) continue;
        JObj box;
        const bool v = read_box(p.second, &box) ? box.i != 0 : true; /* ConfigUtil default */
        {
            std::lock_guard<std::mutex> lk(g_prefs_lock);
            g_analytics_prefs[key] = v;
        }
        d.c.log("[analytics] setCustomProperties: %s = %d", key.c_str(), v ? 1 : 0);
    }
}

}  // namespace

std::uint32_t java_boolean_box(GuestCall &c, bool value) {
    std::uint32_t &slot = value ? g_true : g_false;
    {
        std::lock_guard<std::mutex> lk(g_lock);
        if (slot != 0) return slot;
    }
    JObj o;
    o.kind = Kind::Boolean;
    o.i = value ? 1 : 0;
    const std::uint32_t h = make(c, "java/lang/Boolean", std::move(o));
    std::lock_guard<std::mutex> lk(g_lock);
    if (slot == 0) slot = h;
    return slot;
}

bool glu_analytics_pref(const std::string &key, bool *value) {
    std::lock_guard<std::mutex> lk(g_prefs_lock);
    auto it = g_analytics_prefs.find(key);
    if (it == g_analytics_prefs.end()) return false;
    *value = it->second;
    return true;
}

void register_java_util(HookTable &t) {
    for (const char *cls : {"java/util/HashMap", "java/util/Map", "java/util/AbstractMap",
                            "java/util/LinkedHashMap", "java/util/TreeMap"}) {
        t.add(cls, "<init>", map_init);
        t.add(cls, "put", map_put);
        t.add(cls, "get", map_get);
        t.add(cls, "containsKey", map_contains_key);
        t.add(cls, "remove", map_remove);
        t.add(cls, "size", map_size);
        t.add(cls, "isEmpty", map_is_empty);
        t.add(cls, "clear", map_clear);
        t.add(cls, "entrySet", map_entry_set);
        t.add(cls, "keySet", map_key_set);
        t.add(cls, "values", map_values);
    }
    for (const char *cls : {"java/util/Set", "java/util/HashSet", "java/util/Collection",
                            "java/util/List", "java/util/ArrayList", "java/util/AbstractCollection"}) {
        t.add(cls, "<init>", col_init);
        t.add(cls, "size", col_size);
        t.add(cls, "isEmpty", col_is_empty);
        t.add(cls, "add", col_add);
        t.add(cls, "get", col_get);
        t.add(cls, "contains", col_contains);
        t.add(cls, "iterator", col_iterator);
        t.add(cls, "toArray", col_to_array);
    }
    t.add("java/util/Iterator", "hasNext", it_has_next);
    t.add("java/util/Iterator", "next", it_next);
    t.add("java/util/Map$Entry", "getKey", entry_get_key);
    t.add("java/util/Map$Entry", "getValue", entry_get_value);

    t.add("java/lang/Boolean", "valueOf", boolean_value_of);
    t.add("java/lang/Boolean", "booleanValue", boolean_boolean_value);
    t.add("java/lang/Long", "valueOf", long_value_of);
    t.add("java/lang/Integer", "valueOf", integer_value_of);
    t.add("java/lang/Double", "valueOf", double_value_of);
    t.add("java/lang/Float", "valueOf", float_value_of);
    for (const char *cls : {"java/lang/Long", "java/lang/Integer", "java/lang/Double",
                            "java/lang/Float", "java/lang/Number"}) {
        t.add(cls, "intValue", number_int_value);
        t.add(cls, "longValue", number_long_value);
        t.add(cls, "doubleValue", number_double_value);
        t.add(cls, "floatValue", number_float_value);
    }

    /* The analytics object is an untagged handle, so GetObjectClass names it
     * java/lang/Object -- which is the class these method ids are resolved on. */
    t.add("java/lang/Object", "getCustomProperties", analytics_get_custom_properties);
    t.add("java/lang/Object", "setCustomProperties", analytics_set_custom_properties);
    t.add("com/glu/plugins/gluanalytics/GluAnalytics", "getCustomProperties",
          analytics_get_custom_properties);
    t.add("com/glu/plugins/gluanalytics/GluAnalytics", "setCustomProperties",
          analytics_set_custom_properties);
}

}  // namespace dex
}  // namespace pvz2native
