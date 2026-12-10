// 3.0.25-beta.23 (RO Classic+ - the owner 10.12 «1, 3,4,5,6,7,8,9», its 7; «нужно сделать так чтобы эту функцию
// можно было включать и выключать»): the chances as the deployed server (uAthena 9e5090d2, 9.12) counts them - the
// blacksmith's refine (status_refine20_chance + refine2_classic_chance), taming (pet_catch_process2) and Pharmacy
// (skill_produce_mix)
#include "core/chances.hpp"

#include "test.hpp"

using namespace uagfx;

TEST(chances_refine_safe_levels_are_sure) {
    CHECK_EQ(chances::refine(0, 0, 0, 0), 10000);  // armour to +1
    CHECK_EQ(chances::refine(0, 3, 0, 0), 10000);  // armour to +4: its safe level
    CHECK_EQ(chances::refine(1, 6, 0, 0), 10000);  // a level 1 weapon to +7
    CHECK_EQ(chances::refine(2, 5, 0, 0), 10000);  // level 2 to +6
    CHECK_EQ(chances::refine(3, 4, 0, 0), 10000);  // level 3 to +5
    CHECK_EQ(chances::refine(4, 3, 0, 0), 10000);  // level 4 to +4
    CHECK_EQ(chances::refine(1, 6, 99, 99), 10000);  // the stats add nothing to a sure one
}

TEST(chances_refine_falls_evenly_from_the_safe_level_to_twenty) {
    CHECK_EQ(chances::refine(0, 4, 0, 0), 6000);   // armour to +5: the original 60 %
    CHECK_EQ(chances::refine(0, 9, 0, 0), 4334);   // to +10: 6000 - 5000 * 5 / 15
    CHECK_EQ(chances::refine(0, 19, 0, 0), 1000);  // to +20: the original +10 chance
    CHECK_EQ(chances::refine(1, 7, 0, 0), 6000);   // a level 1 weapon to +8
    CHECK_EQ(chances::refine(1, 13, 0, 0), 4000);  // to +14: 6000 - 4000 * 6 / 12
    CHECK_EQ(chances::refine(1, 19, 0, 0), 2000);  // to +20
    CHECK_EQ(chances::refine(4, 12, 0, 0), 3334);  // a level 4 weapon to +13: 6000 - 5000 * 8 / 15
    CHECK_EQ(chances::refine(0, 20, 0, 0), -1);    // +20: no further
    CHECK_EQ(chances::refine(-1, 4, 0, 0), -1);    // not refinable
}

TEST(chances_refine_dex_and_luk_help_above_the_safe_level) {
    CHECK_EQ(chances::refine(0, 4, 13, 14), 6200);    // +1 % per 13 DEX, +1 % per 14 LUK
    CHECK_EQ(chances::refine(0, 4, 99, 1), 6768);     // 9900 / 13 = 761, 100 / 14 = 7: each its own division
    CHECK_EQ(chances::refine(1, 7, 300, 300), 10000);  // at most sure
}

TEST(chances_gear_kinds_from_the_server_tables) {
    CHECK_EQ(chances::gearKind(1201), 1);   // Knife: a level 1 weapon
    CHECK_EQ(chances::gearKind(2301), 0);   // Cotton Shirt: armour
    CHECK_EQ(chances::gearKind(2601), -1);  // Ring: not refinable
    CHECK_EQ(chances::gearKind(1530), -1);  // Mjolnir: not refinable
    CHECK_EQ(chances::gearKind(501), -1);   // Red Potion: not gear
    CHECK_EQ(chances::gearKind(0), -1);
}

TEST(chances_taming_as_the_server_counts_it) {
    CHECK_EQ(chances::captureOf(1002), 2000);  // Poring
    CHECK_EQ(chances::captureOf(1001), 0);     // Scorpion: no pet
    // (capture + (base level - its level) x 30 + LUK x 20) x (200 - HP %) / 100
    CHECK_EQ(chances::taming(2000, 10, 1, 1, 100), 2290);
    CHECK_EQ(chances::taming(2000, 10, 1, 1, 50), 3435);
    CHECK_EQ(chances::taming(500, 1, 0, 99, 100), 1);       // at least 1
    CHECK_EQ(chances::taming(2000, 99, 99, 1, 1), 10000);   // shown at most sure
    CHECK_EQ(chances::taming(0, 10, 1, 1, 100), -1);        // not a pet
}

TEST(chances_pharmacy_as_the_server_counts_it) {
    chances::Maker m;
    m.learning = 10;
    m.pharmacy = 10;
    m.jobLevel = 50;
    m.intel = 50;
    m.dex = 50;
    m.luk = 10;
    // Learning Potion x 100 + Pharmacy x 300 + job level x 20 + INT x 5 + DEX x 10 + LUK x 10 = 5850
    CHECK_EQ(chances::pharmacy(7135, m), 5850);  // Bottle Grenade: as is
    CHECK_EQ(chances::pharmacy(501, m), 7850);   // Red Potion: +20 %
    CHECK_EQ(chances::pharmacy(505, m), 5350);   // Blue Potion: -5 %
    CHECK_EQ(chances::pharmacy(545, m), 4850);   // Condensed Red Potion: -10 %
    CHECK_EQ(chances::pharmacy(970, m), 6850);   // Alcohol: +10 %
    CHECK_EQ(chances::pharmacy(7139, m), 4850);  // Glistening Coat: -10 %
    m.baby = true;
    CHECK_EQ(chances::pharmacy(7135, m), 4680);  // a baby's 80 %
    chances::Maker none;
    CHECK_EQ(chances::pharmacy(545, none), 1);   // at least 1
    m.baby = false;
    m.dex = 300;
    CHECK_EQ(chances::pharmacy(501, m), 10000);  // shown at most sure
}

TEST(chances_percent_words) {
    CHECK_EQ(chances::percent(10000), std::string("100 %"));
    CHECK_EQ(chances::percent(6000), std::string("60 %"));
    CHECK_EQ(chances::percent(6153), std::string("61.53 %"));
    CHECK_EQ(chances::percent(2290), std::string("22.9 %"));
    CHECK_EQ(chances::percent(4334), std::string("43.34 %"));
    CHECK_EQ(chances::percent(1), std::string("0.01 %"));
}

TEST(chances_refine_line_says_the_next_level_and_the_risk) {
    chances::RefineTexts t;
    t.to = "Refine to +{1}: {2}";
    t.breaks = "a failure breaks it";
    t.top = "Refine: +{1}, the highest";
    CHECK_EQ(chances::refineLine(0, 4, 0, 0, t), std::string("Refine to +5: 60 % \xC2\xB7 a failure breaks it"));
    CHECK_EQ(chances::refineLine(0, 2, 0, 0, t), std::string("Refine to +3: 100 %"));
    CHECK_EQ(chances::refineLine(0, 20, 0, 0, t), std::string("Refine: +20, the highest"));
    CHECK_EQ(chances::refineLine(-1, 4, 0, 0, t), std::string());
    t.breaks.clear();  // the short one (the equipment's slots): no risk words
    CHECK_EQ(chances::refineLine(1, 7, 0, 0, t), std::string("Refine to +8: 60 %"));
}
