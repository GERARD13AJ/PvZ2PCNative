// SPDX-License-Identifier: MIT
/* GluAds, Analytics, StartTracing/StopTracing and other CSDK/Glue utilities.
 *
 * These are called frequently during startup and every frame. Missing hooks
 * return null/false by default, which can break initialization flows that
 * depend on valid service handles or tracing state. */

#include <pvz2native/config.h>
#include <pvz2native/dex/dex.h>

#include <cstdint>
#include <cstdio>
#include <string>

namespace pvz2native {
namespace dex {

// GluAds class
constexpr const char *kGluAdsClass = "com/ea/games/gamesframework/glue/ads/GluAds";

void gluads_is_ad_supported(DexCall &d) {
    d.c.log("[glue] GluAds.isAdSupported() -> false");
    d.ret_bool(false);
}

void gluads_preload_ad(DexCall &d) {
    d.c.log("[glue] GluAds.preloadAd()");
    d.ret(0);
}

void gluads_show_ad(DexCall &d) {
    d.c.log("[glue] GluAds.showAd()");
    d.ret(0);
}

void gluads_is_ad_ready(DexCall &d) {
    d.c.log("[glue] GluAds.isAdReady() -> false");
    d.ret_bool(false);
}

void gluads_initialize(DexCall &d) {
    d.c.log("[glue] GluAds.initialize()");
    d.ret(0);
}

void gluads_set_test_mode(DexCall &d) {
    d.c.log("[glue] GluAds.setTestMode()");
    d.ret(0);
}

// Analytics class
constexpr const char *kAnalyticsClass = "com/ea/games/gamesframework/glue/analytics/Analytics";

void analytics_initialize(DexCall &d) {
    d.c.log("[glue] Analytics.initialize()");
    d.ret(0);
}

void analytics_track_event(DexCall &d) {
    d.c.log("[glue] Analytics.trackEvent()");
    d.ret(0);
}

void analytics_set_user_id(DexCall &d) {
    d.c.log("[glue] Analytics.setUserId()");
    d.ret(0);
}

void analytics_flush(DexCall &d) {
    d.c.log("[glue] Analytics.flush()");
    d.ret(0);
}

// StartTracing/StopTracing - called very frequently (every frame)
constexpr const char *kTracingClass = "com/ea/games/gamesframework/glue/tracing/Tracing";

void start_tracing(DexCall &d) {
    std::string name = d.string_arg(0);
    d.c.log("[glue] StartTracing(\"%s\")", name.c_str());
    d.ret(0);
}

void stop_tracing(DexCall &d) {
    std::string name = d.string_arg(0);
    d.c.log("[glue] StopTracing(\"%s\")", name.c_str());
    d.ret(0);
}

// GluCredits
constexpr const char *kGluCreditsClass = "com/ea/games/gamesframework/glue/credits/GluCredits";

void glucredits_initialize(DexCall &d) {
    d.c.log("[glue] GluCredits.initialize()");
    d.ret(0);
}

void glucredits_show(DexCall &d) {
    d.c.log("[glue] GluCredits.show()");
    d.ret(0);
}

// GluFeedback
constexpr const char *kGluFeedbackClass = "com/ea/games/gamesframework/glue/feedback/GluFeedback";

void glufeedback_initialize(DexCall &d) {
    d.c.log("[glue] GluFeedback.initialize()");
    d.ret(0);
}

void glufeedback_show(DexCall &d) {
    d.c.log("[glue] GluFeedback.show()");
    d.ret(0);
}

// GluMatch
constexpr const char *kGluMatchClass = "com/ea/games/gamesframework/glue/match/GluMatch";

void glumat_initialize(DexCall &d) {
    d.c.log("[glue] GluMatch.initialize()");
    d.ret(0);
}

// GluLeaderboard
constexpr const char *kGluLeaderboardClass = "com/ea/games/gamesframework/glue/leaderboard/GluLeaderboard";

void gluleaderboard_initialize(DexCall &d) {
    d.c.log("[glue] GluLeaderboard.initialize()");
    d.ret(0);
}

// GluAchievement
constexpr const char *kGluAchievementClass = "com/ea/games/gamesframework/glue/achievement/GluAchievement";

void gluchievement_initialize(DexCall &d) {
    d.c.log("[glue] GluAchievement.initialize()");
    d.ret(0);
}

// GluSocial
constexpr const char *kGluSocialClass = "com/ea/games/gamesframework/glue/social/GluSocial";

void glusocial_initialize(DexCall &d) {
    d.c.log("[glue] GluSocial.initialize()");
    d.ret(0);
}

// Registration function
void register_glue_csdk(HookTable &t) {
    // GluAds
    t.add(kGluAdsClass, "isAdSupported", gluads_is_ad_supported);
    t.add(kGluAdsClass, "preloadAd", gluads_preload_ad);
    t.add(kGluAdsClass, "showAd", gluads_show_ad);
    t.add(kGluAdsClass, "isAdReady", gluads_is_ad_ready);
    t.add(kGluAdsClass, "initialize", gluads_initialize);
    t.add(kGluAdsClass, "setTestMode", gluads_set_test_mode);

    // Analytics
    t.add(kAnalyticsClass, "initialize", analytics_initialize);
    t.add(kAnalyticsClass, "trackEvent", analytics_track_event);
    t.add(kAnalyticsClass, "setUserId", analytics_set_user_id);
    t.add(kAnalyticsClass, "flush", analytics_flush);

    // Tracing (StartTracing/StopTracing - called every frame!)
    t.add(kTracingClass, "StartTracing", start_tracing);
    t.add(kTracingClass, "StopTracing", stop_tracing);

    // GluCredits
    t.add(kGluCreditsClass, "initialize", glucredits_initialize);
    t.add(kGluCreditsClass, "show", glucredits_show);

    // GluFeedback
    t.add(kGluFeedbackClass, "initialize", glufeedback_initialize);
    t.add(kGluFeedbackClass, "show", glufeedback_show);

    // GluMatch
    t.add(kGluMatchClass, "initialize", glumat_initialize);

    // GluLeaderboard
    t.add(kGluLeaderboardClass, "initialize", gluleaderboard_initialize);

    // GluAchievement
    t.add(kGluAchievementClass, "initialize", gluchievement_initialize);

    // GluSocial
    t.add(kGluSocialClass, "initialize", glusocial_initialize);
}

}  // namespace dex
}  // namespace pvz2native