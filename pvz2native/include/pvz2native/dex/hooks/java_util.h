// SPDX-License-Identifier: MIT
#ifndef PVZ2NATIVE_DEX_HOOKS_JAVA_UTIL_H
#define PVZ2NATIVE_DEX_HOOKS_JAVA_UTIL_H

#include <pvz2native/dex/dex.h>

#include <cstdint>
#include <string>

namespace pvz2native {
namespace dex {

/* M0.8.44: java.util collections and java.lang boxes as far as native code
 * reaches them through JNI (HashMap, Set, Iterator, Map.Entry, ArrayList,
 * Boolean/Long/Integer/Double/Float), plus GluAnalytics' custom properties. */
void register_java_util(HookTable &t);

/* The canonical Boolean.TRUE / Boolean.FALSE objects (GetStaticObjectField). */
std::uint32_t java_boolean_box(GuestCall &c, bool value);

/* GluAnalytics' "glu-analytics" boolean preferences (usageSharing,
 * internalTargetedAds). False when the key was never written. */
bool glu_analytics_pref(const std::string &key, bool *value);

}  // namespace dex
}  // namespace pvz2native

#endif
