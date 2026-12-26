#include <string>

#include "core/settings/strings.hpp"
#include "core/stat_window.hpp"

namespace uagfx::statwin {

Texts textsIn(settings::Lang lang) {
    const auto say = [&](settings::Text x) { return std::string(settings::tr(lang, x)); };
    Texts t;
    t.title = say(settings::Text::StatsTitle);
    t.hotkey = "Alt+A";
    t.free = say(settings::Text::StatsFree);
    const settings::Text cols[5] = {settings::Text::StatsColumnStat, settings::Text::StatsColumnBase,
                                    settings::Text::StatsColumnBonus, settings::Text::StatsColumnTotal,
                                    settings::Text::StatsColumnCost};
    for (int i = 0; i < 5; ++i) t.columns[i] = say(cols[i]);
    t.battle = say(settings::Text::StatsBattle);
    t.cast = say(settings::Text::StatsCast);
    t.maxed = say(settings::Text::StatsMaxed);
    t.cost = say(settings::Text::StatsCost);
    t.shortBy = say(settings::Text::StatsShort);
    t.plusShort = say(settings::Text::StatsPlusShort);  // 3.0.24-beta.50
    t.top = say(settings::Text::StatsTop);
    const settings::Text effects[kStats] = {settings::Text::StatsEffectStr, settings::Text::StatsEffectAgi,
                                            settings::Text::StatsEffectVit, settings::Text::StatsEffectInt,
                                            settings::Text::StatsEffectDex, settings::Text::StatsEffectLuk};
    for (int i = 0; i < kStats; ++i) t.effects[i] = say(effects[i]);
    t.hint = say(settings::Text::StatsHint);
    // 3.0.11-beta.266: stage 2's rows and the panel «Як рахується»
    t.delay = say(settings::Text::StatsRowDelay);
    t.regen = say(settings::Text::StatsRowRegen);
    t.weight = say(settings::Text::StatsRowWeight);
    t.perSecond = say(settings::Text::StatsPerSecond);
    t.how = say(settings::Text::StatsHow);
    t.howNone = say(settings::Text::StatsHowNone);
    t.howSame = say(settings::Text::StatsHowSame);
    t.howMore = say(settings::Text::StatsHowMore);
    t.howWeapon = say(settings::Text::StatsHowWeapon);
    t.howLevel = say(settings::Text::StatsHowLevel);
    t.howAspdWeapon = say(settings::Text::StatsHowAspdWeapon);
    t.howAspdUnknown = say(settings::Text::StatsHowAspdUnknown);
    t.howAspdRated = say(settings::Text::StatsHowAspdRated);  // 3.0.27-beta.84
    t.howHits = say(settings::Text::StatsHowHits);
    t.howAspdGoal = say(settings::Text::StatsHowAspdGoal);
    t.howAspdNever = say(settings::Text::StatsHowAspdNever);
    t.howDef = say(settings::Text::StatsHowDef);
    t.howMdef = say(settings::Text::StatsHowMdef);
    t.howPerfect = say(settings::Text::StatsHowPerfect);
    t.howCast = say(settings::Text::StatsHowCast);
    t.howCastNone = say(settings::Text::StatsHowCastNone);
    t.howDelay = say(settings::Text::StatsHowDelay);
    t.howRegen = say(settings::Text::StatsHowRegen);
    t.howWeight = say(settings::Text::StatsHowWeight);
    t.howJob = say(settings::Text::StatsHowJob);
    t.howNext = say(settings::Text::StatsHowNext);
    const settings::Text uses[kStats] = {settings::Text::StatsUsesStr, settings::Text::StatsUsesAgi,
                                         settings::Text::StatsUsesVit, settings::Text::StatsUsesInt,
                                         settings::Text::StatsUsesDex, settings::Text::StatsUsesLuk};
    for (int i = 0; i < kStats; ++i) t.uses[i] = say(uses[i]);
    t.tabs[0] = say(settings::Text::StatsTabChar);  // 3.0.11-beta.267: stage 3
    t.tabs[1] = say(settings::Text::StatsTabPlan);  // .268
    t.tabs[2] = say(settings::Text::StatsTabRef);
    t.planLevel = say(settings::Text::StatsPlanLevel);
    t.planPoints = say(settings::Text::StatsPlanPoints);
    t.planShort = say(settings::Text::StatsPlanShort);
    t.planResult = say(settings::Text::StatsPlanResult);
    t.planReset = say(settings::Text::StatsPlanReset);
    t.planNote = say(settings::Text::StatsPlanNote);
    t.goals = say(settings::Text::StatsGoals);  // .269
    t.goalAspd = say(settings::Text::StatsGoalAspd);
    t.goalAspdNever = say(settings::Text::StatsGoalAspdNever);
    t.goalAspdNone = say(settings::Text::StatsGoalAspdNone);
    t.goalCast = say(settings::Text::StatsGoalCast);
    t.goalCastDone = say(settings::Text::StatsGoalCastDone);
    t.goalCastNever = say(settings::Text::StatsGoalCastNever);
    t.mobs = say(settings::Text::StatsMobs);  // 3.0.11-beta.296
    t.mobsHit = say(settings::Text::StatsMobsHit);
    t.mobsDodge = say(settings::Text::StatsMobsDodge);
    t.mobsHits = say(settings::Text::StatsMobsHits);
    t.mobsNone = say(settings::Text::StatsMobsNone);
    t.planBuffs = say(settings::Text::StatsPlanBuffs);  // 3.0.11-beta.297
    t.planBuffNow = say(settings::Text::StatsPlanBuffNow);
    t.refClass = say(settings::Text::StatsRefClass);
    t.refAspd = say(settings::Text::StatsRefAspd);
    t.refWeapon = say(settings::Text::StatsRefWeapon);
    t.refDelay = say(settings::Text::StatsRefDelay);
    t.refYourAgi = say(settings::Text::StatsRefYourAgi);
    t.refCost = say(settings::Text::StatsRefCost);
    t.refCostFrom = say(settings::Text::StatsRefCostFrom);
    t.refCostPoints = say(settings::Text::StatsRefCostPoints);
    t.refBonus = say(settings::Text::StatsRefBonus);
    t.refBonusNone = say(settings::Text::StatsRefBonusNone);
    t.refBonusNow = say(settings::Text::StatsRefBonusNow);
    t.decimal = lang == settings::Lang::En ? '.' : ',';
    return t;
}

}  // namespace uagfx::statwin
