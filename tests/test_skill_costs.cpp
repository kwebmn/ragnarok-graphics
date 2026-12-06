// 3.0.11-beta.45: the server's SP prices by level (core/skill_costs, tools/skill_costs.py)
#include "core/skill_costs.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(skill_costs_by_level) {
    CHECK(skillcost::sp(5, 1) == 8 && skillcost::sp(5, 5) == 8 && skillcost::sp(5, 6) == 15);  // SM_BASH
    CHECK(skillcost::sp(5, 10) == 15);
    CHECK(skillcost::sp(6, 1) == 4 && skillcost::sp(6, 10) == 13);  // SM_PROVOKE
    CHECK(skillcost::sp(8, 1) == 10 && skillcost::sp(8, 10) == 10);  // SM_ENDURE: one value for all its levels
    CHECK(skillcost::sp(5, 0) == -1 && skillcost::sp(1, 1) == -1 && skillcost::sp(65000, 1) == -1);
}

// 3.0.24-beta.160 (a player: «the Merchant's Item Appraisal skill is inexplicably unusable»): the live server's prices
// since uAthena ef036d2b (22.11) - Item Appraisal and Prepare Potion free, Twilight Alchemy 1-3 one SP (the bar showed
// 10, 5 and 200)
TEST(skill_costs_as_the_live_server) {
    CHECK(skillcost::sp(40, 1) == 0);   // MC_IDENTIFY
    CHECK(skillcost::sp(228, 1) == 0);  // AM_PHARMACY
    CHECK(skillcost::sp(496, 1) == 1 && skillcost::sp(497, 1) == 1 && skillcost::sp(498, 1) == 1);  // AM_TWILIGHT1-3
}
