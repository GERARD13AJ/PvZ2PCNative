// SPDX-License-Identifier: MIT
/* GluAds Native Bridge and Analytics Factory hooks.
 *
 * These are called during startup to create GluAds and Analytics instances.
 * Missing hooks return null, which breaks the initialization chain that
 * should populate the critical slot at 0x02b9a794. */

#include <pvz2native/config.h>
#include <pvz2native/dex/dex.h>

#include <cstdint>
#include <cstdio>
#include <string>

namespace pvz2native {
namespace dex {

// GluAdsNativeBridge class
constexpr const char *kGluAdsNativeBridgeClass = "csdk/gluads/GluAdsNativeBridge";

void gluads_native_bridge_create_gluads(DexCall &d) {
    std::uint32_t handle = d.c.rt->alloc_fake_handle();
    d.c.log("[gluads_bridge] GluAdsNativeBridge.createGluAds() -> fake handle 0x%08x", handle);
    d.ret(handle);
}

void gluads_native_bridge_initialize(DexCall &d) {
    d.c.log("[gluads_bridge] GluAdsNativeBridge.initialize()");
    d.ret(0);
}

// AnalyticsFactory class
constexpr const char *kAnalyticsFactoryClass = "com/glu/plugins/gluanalytics/AnalyticsFactory";

void analytics_factory_create_analytics(DexCall &d) {
    std::uint32_t handle = d.c.rt->alloc_fake_handle();
    d.c.log("[analytics] AnalyticsFactory.createAnalytics() -> fake handle 0x%08x", handle);
    d.ret(handle);
}

void analytics_factory_initialize(DexCall &d) {
    d.c.log("[analytics] AnalyticsFactory.initialize()");
    d.ret(0);
}

// Registration function
void register_gluads_bridge(HookTable &t) {
    // GluAdsNativeBridge
    t.add(kGluAdsNativeBridgeClass, "createGluAds", gluads_native_bridge_create_gluads);
    t.add(kGluAdsNativeBridgeClass, "initialize", gluads_native_bridge_initialize);

    // AnalyticsFactory
    t.add(kAnalyticsFactoryClass, "createAnalytics", analytics_factory_create_analytics);
    t.add(kAnalyticsFactoryClass, "initialize", analytics_factory_initialize);
}

}  // namespace dex
}  // namespace pvz2native