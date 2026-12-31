// 3.0.29-beta.53 (the audit 31.12, task 16): «Планування» stepped row by row - the mouse's - and +, its ‹ › and chips
// and the controller go over the same rows (core/stat_window); the plan after a level or a point spent
#include <set>
#include <vector>

#include "core/stat_math.hpp"
#include "core/stat_window.hpp"
#include "test.hpp"

using namespace uagfx;
using statwin::Part;

namespace {

statwin::Data archer() {
    statwin::Data d;
    const int base[6] = {1, 60, 20, 1, 50, 9};
    for (int i = 0; i < 6; ++i) d.base[i] = base[i];
    d.job = 3;
    d.baseLevel = 50;
    d.jobLevel = 40;
    d.aspd = 160;
    return d;
}

constexpr int kGoalRow = statwin::kStats + 1, kFirstBuff = statwin::kStats + 2;

}  // namespace

TEST(stat_plan_each_row_has_its_part) {
    std::set<int> rows;
    for (int row = 0; row < statwin::kPlanRows; ++row) {
        const statwin::Hit h = statwin::planPartOf(row);
        CHECK_EQ(statwin::planRowOf(h.part, h.index), row);
        rows.insert(int(h.part) * 100 + h.index);
    }
    CHECK_EQ(int(rows.size()), statwin::kPlanRows);
    CHECK_EQ(statwin::planRowOf(Part::PlanLevel, 0), 0);  // either arrow of the level is its row
    CHECK_EQ(statwin::planRowOf(Part::PlanMinus, 4), 5);
    CHECK_EQ(statwin::planRowOf(Part::Goal, 0), kGoalRow);
    CHECK_EQ(statwin::planRowOf(Part::PlanBuff, 0), kFirstBuff);
    for (const Part other : {Part::None, Part::Close, Part::Row, Part::PlanReset, Part::Title})
        CHECK_EQ(statwin::planRowOf(other, 0), -1);
}

TEST(stat_plan_steps_keep_between_the_characters_own_and_the_most) {
    const statwin::Data d = archer();
    statwin::Show sh;
    sh.plan = statwin::planFrom(d);
    statwin::planStep(d, sh, 0, 10);
    CHECK_EQ(sh.plan.level, 60);
    statwin::planStep(d, sh, 0, 100);
    CHECK_EQ(sh.plan.level, 99);
    statwin::planStep(d, sh, 0, -100);
    CHECK_EQ(sh.plan.level, 50);
    statwin::planStep(d, sh, 2, 10);  // AGI
    CHECK_EQ(sh.plan.base[1], 70);
    statwin::planStep(d, sh, 2, 100);
    CHECK_EQ(sh.plan.base[1], statmath::kMaxStat);
    statwin::planStep(d, sh, 2, -100);
    CHECK_EQ(sh.plan.base[1], 60);
    statwin::Data baby = d;
    baby.job = 4026;  // a baby archer's stats end sooner
    CHECK(statmath::baby(baby.job));
    statwin::planStep(baby, sh, 2, 100);
    CHECK_EQ(sh.plan.base[1], statmath::kMaxBabyStat);
}

TEST(stat_plan_steps_the_goal_and_the_buffs) {
    const statwin::Data d = archer();
    statwin::Show sh;
    sh.plan = statwin::planFrom(d);
    statwin::planStep(d, sh, kGoalRow, 1);  // from what it shows without one: five more than now
    CHECK_EQ(sh.aspdGoal, 166);
    statwin::planStep(d, sh, kGoalRow, -100);
    CHECK_EQ(sh.aspdGoal, 160);
    statwin::planStep(d, sh, kGoalRow, 100);
    CHECK_EQ(sh.aspdGoal, 190);
    const int blessing = kFirstBuff + statwin::kBuffBlessing;
    statwin::planStep(d, sh, blessing, 1);
    CHECK_EQ(sh.plan.buffs[statwin::kBuffBlessing], 1);
    statwin::planStep(d, sh, blessing, 1);  // on or off, whichever way
    CHECK_EQ(sh.plan.buffs[statwin::kBuffBlessing], 0);
    const statwin::Plan was = sh.plan;
    for (const int none : {-1, statwin::kPlanRows}) statwin::planStep(d, sh, none, 1);
    CHECK(was.level == sh.plan.level && was.base[0] == sh.plan.base[0]);
}

// The controller goes past the chips that are not there (a class skill the character has not)
TEST(stat_plan_the_controller_over_what_is_offered) {
    statwin::Data d = archer();
    const int concentration = kFirstBuff + statwin::kBuffConcentration;
    CHECK(!statwin::planBuffOffered(d, statwin::kBuffConcentration));
    CHECK_EQ(statwin::planRowBeside(d, 0, 1), 1);
    CHECK_EQ(statwin::planRowBeside(d, 1, -1), 0);
    CHECK_EQ(statwin::planRowBeside(d, kGoalRow, 1), kFirstBuff + statwin::kBuffBlessing);
    d.learned[statwin::kBuffConcentration] = 5;
    CHECK_EQ(statwin::planRowBeside(d, kGoalRow, 1), concentration);
    const int last = statwin::planRowBeside(d, 0, -1);  // round the ends
    CHECK(last > kGoalRow && statwin::planBuffOffered(d, last - kFirstBuff));
    CHECK_EQ(statwin::planRowBeside(d, last, 1), 0);
}

// A level gained or a point spent: what is planned above the character's own stays, the buffs chosen too; a plan of
// a lower level than the character's begins anew
TEST(stat_plan_goes_on_after_a_point_spent) {
    statwin::Data d = archer();
    statwin::Plan p = statwin::planFrom(d);
    p.level = 70;
    p.base[1] = 80;
    p.base[4] = 52;
    p.buffs[statwin::kBuffBlessing] = 1;
    p.buffs[statwin::kBuffAgility] = 0;
    d.base[4] = 55;  // DEX raised past what was planned
    const statwin::Plan now = statwin::planAfter(d, p);
    CHECK(now.level == 70 && now.base[1] == 80 && now.base[4] == 55 && now.base[0] == 1);
    CHECK(now.buffs[statwin::kBuffBlessing] == 1 && now.buffs[statwin::kBuffAgility] == 0);
    CHECK_EQ(now.buffs[statwin::kBuffAdrenaline], -1);
    d.baseLevel = 71;
    const statwin::Plan anew = statwin::planAfter(d, p);
    CHECK(anew.level == 71 && anew.base[1] == 60 && anew.buffs[statwin::kBuffBlessing] == -1);
    CHECK_EQ(statwin::planAfter(d, statwin::Plan{}).level, 71);
}

// «Довідка»'s ‹ and ›: the server's classes one after another, round the ends
TEST(stat_reference_class_beside) {
    const std::vector<int> jobs = statmath::jobs();
    CHECK(jobs.size() > 20);
    CHECK_EQ(statwin::classBeside(jobs[3], 1), jobs[4]);
    CHECK_EQ(statwin::classBeside(jobs[3], -1), jobs[2]);
    CHECK_EQ(statwin::classBeside(jobs.front(), -1), jobs.back());
    CHECK_EQ(statwin::classBeside(jobs.back(), 1), jobs.front());
    CHECK_EQ(statwin::classBeside(-7, 1), jobs[1]);  // not one of them: from the first
}

// What is under the mouse, or in the controller's frame, is lit alone
TEST(stat_window_points_at_one_part) {
    statwin::Show sh;
    statwin::point(sh, {Part::Row, 2});
    CHECK(sh.hoverRow == 2 && sh.hoverPlus == -1);
    statwin::point(sh, {Part::Plus, 3});
    CHECK(sh.hoverRow == -1 && sh.hoverPlus == 3);
    statwin::point(sh, {Part::Battle, 1});
    CHECK(sh.hoverBattle == 1 && sh.hoverPlus == -1);
    statwin::point(sh, {Part::Tab, 2});
    CHECK(sh.hoverTab == 2 && sh.hoverBattle == -1);
    statwin::point(sh, {Part::Arrow, 1});
    CHECK(sh.hoverArrow == 1 && sh.hoverTab == -1);
    statwin::point(sh, {Part::Close, -1});
    CHECK(sh.hoverClose && sh.hoverArrow == -1);
    for (const Part plan : {Part::PlanMinus, Part::PlanPlus, Part::PlanLevel, Part::PlanReset, Part::Goal,
                            Part::PlanBuff}) {
        statwin::point(sh, {plan, 1});
        CHECK(sh.hoverPlan == int(plan) && sh.hoverPlanIndex == 1 && !sh.hoverClose);
    }
    sh.selected = 4, sh.pinnedBattle = 2, sh.lastItem = 1;
    statwin::point(sh, {});
    CHECK(sh.hoverPlan == -1 && sh.hoverPlanIndex == -1 && sh.selected == 4 && sh.pinnedBattle == 2);
}

// «Як рахується» goes on telling of what was pointed at last; just opened - of the first stat a point can raise. The
// plan's chips are lit as the plan counts them
TEST(stat_window_goes_on_telling_of_the_last) {
    statwin::Data d = archer();
    d.free = 5;
    const int need[6] = {2, 8, 4, 2, 7, 2};
    for (int i = 0; i < 6; ++i) d.need[i] = need[i];
    d.buffNow[statwin::kBuffBlessing] = true;
    statwin::Show sh;
    sh.plan = statwin::planFrom(d);
    statwin::follow(d, sh);
    CHECK_EQ(sh.lastItem, statwin::firstToTell(d));
    CHECK(sh.buffOn[statwin::kBuffBlessing] && !sh.buffOn[statwin::kBuffAgility]);
    statwin::point(sh, {Part::Battle, 3});
    statwin::follow(d, sh);
    statwin::point(sh, {});
    sh.plan.buffs[statwin::kBuffBlessing] = 0;
    statwin::follow(d, sh);
    CHECK_EQ(sh.lastItem, statwin::kBattle + 3);
    CHECK_EQ(statwin::explainedItem(sh), statwin::kBattle + 3);
    CHECK(!sh.buffOn[statwin::kBuffBlessing]);
}
