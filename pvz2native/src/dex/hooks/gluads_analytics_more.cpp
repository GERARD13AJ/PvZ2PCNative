// SPDX-License-Identifier: MIT
/* Missing GluAds methods and additional GluAnalytics hooks.
 *
 * These are called during startup and every frame. Missing hooks
 * return null/false by default, which can break initialization flows. */

#include <pvz2native/config.h>
#include <pvz2native/dex/dex.h>

#include <cstdint>
#include <cstdio>
#include <string>

namespace pvz2native {
namespace dex {

// Registration function - only register methods that are NOT already in glue_csdk.cpp
void register_gluads_analytics_more(HookTable &t) {
    // GluCredits
    constexpr const char *kGluCreditsClass = "com/ea/games/gamesframework/glue/credits/GluCredits";
    t.add(kGluCreditsClass, "show", [](DexCall &d) {
        d.c.log("[glucredits] GluCredits.show()");
        d.ret(0);
    });

    // GluFeedback
    constexpr const char *kGluFeedbackClass = "com/ea/games/gamesframework/glue/feedback/GluFeedback";
    t.add(kGluFeedbackClass, "show", [](DexCall &d) {
        d.c.log("[glufeedback] GluFeedback.show()");
        d.ret(0);
    });

    // GluMatch
    constexpr const char *kGluMatchClass = "com/ea/games/gamesframework/glue/match/GluMatch";
    t.add(kGluMatchClass, "initialize", [](DexCall &d) {
        d.c.log("[glumat] GluMatch.initialize()");
        d.ret(0);
    });

    // GluLeaderboard
    constexpr const char *kGluLeaderboardClass = "com/ea/games/gamesframework/glue/leaderboard/GluLeaderboard";
    t.add(kGluLeaderboardClass, "initialize", [](DexCall &d) {
        d.c.log("[gluleaderboard] GluLeaderboard.initialize()");
        d.ret(0);
    });

    // GluAchievement
    constexpr const char *kGluAchievementClass = "com/ea/games/gamesframework/glue/achievement/GluAchievement";
    t.add(kGluAchievementClass, "initialize", [](DexCall &d) {
        d.c.log("[gluchievement] GluAchievement.initialize()");
        d.ret(0);
    });

    // GluSocial
    constexpr const char *kGluSocialClass = "com/ea/games/gamesframework/glue/social/GluSocial";
    t.add(kGluSocialClass, "initialize", [](DexCall &d) {
        d.c.log("[glusocial] GluSocial.initialize()");
        d.ret(0);
    });
}

}  // namespace dex
}  // namespace pvz2native