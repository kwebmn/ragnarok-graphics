// 3.0.11-beta.285 (the owner's feature 13): the gear of the bag against the one worn
#include <array>

#include "core/config.hpp"
#include "core/gear_compare.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(gear_compare_by_the_server_numbers) {
    const gearcompare::Gear* knife = gearcompare::find(1201);  // Knife: ATK 17, 3 slots, weapon level 1
    CHECK(knife != nullptr);
    CHECK_EQ(gearcompare::atkOf(*knife, 0), 17);
    CHECK_EQ(gearcompare::atkOf(*knife, 4), 25);
    CHECK_EQ(gearcompare::atkOf(*knife, 12), 17 + 20 + 2);  // past +10 half as much
    const gearcompare::Gear* shirt = gearcompare::find(2301);  // Cotton Shirt: DEF 1
    CHECK(shirt != nullptr);
    CHECK_EQ(gearcompare::defOf100(*shirt, 3), 310);
    CHECK(gearcompare::find(909) == nullptr);  // Jellopy: not gear
    const gearcompare::Texts t{"instead of {1}: {2}", "nothing worn: {1}", "slots"};
    CHECK_EQ(gearcompare::line(1201, 4, {}, t), std::string("nothing worn: ATK 25"));
    const std::vector<gearcompare::Worn> worn{{2301, 0, "Cotton Shirt"}, {1201, 0, "Knife"}};
    CHECK_EQ(gearcompare::line(1201, 4, worn, t), std::string("instead of Knife: ATK 17 \xE2\x86\x92 25 (+8)"));
    CHECK_EQ(gearcompare::line(909, 0, worn, t), std::string(""));
}

// 3.0.27-beta.13 (RO Classic+ idea 18: «что прибавится, что убавится»): what the thing and its cards give always -
// their scripts' bonuses with no condition (db/item_db*.txt), a forged or a made one's «cards» its maker's
TEST(gear_compare_bonuses_of_the_thing_and_its_cards) {
    using gearcompare::Stat;
    const auto at = [](const gearcompare::Stats& s, Stat st) { return s[size_t(st)]; };
    const std::array<int, 4> none{};
    const gearcompare::Stats ring = gearcompare::bonusesOf(2601, none);  // Ring: STR +2
    CHECK_EQ(at(ring, Stat::Str), 2);
    CHECK_EQ(at(ring, Stat::Luk), 0);
    // Rosary (MDEF 5, LUK 2) with a Poring Card (LUK 2, perfect dodge 1)
    const gearcompare::Stats rosary = gearcompare::bonusesOf(2608, {4001, 0, 0, 0});
    CHECK_EQ(at(rosary, Stat::Luk), 4);
    CHECK_EQ(at(rosary, Stat::Mdef), 5);
    CHECK_EQ(at(rosary, Stat::PerfectDodge), 1);
    const gearcompare::Stats princess = gearcompare::bonusesOf(1240, none);  // Princess Knife: all stats 1
    for (Stat st : {Stat::Str, Stat::Agi, Stat::Vit, Stat::Int, Stat::Dex, Stat::Luk}) CHECK_EQ(at(princess, st), 1);
    CHECK_EQ(at(gearcompare::bonusesOf(2301, {4150, 0, 0, 0}), Stat::Def), 0);  // Goat Card: only under a refine
    CHECK_EQ(at(gearcompare::bonusesOf(1201, {4153, 0, 0, 0}), Stat::Atk), 5);   // Crab Card: ATK 5 always
    CHECK_EQ(at(gearcompare::bonusesOf(1201, {255, 4001, 4001, 0}), Stat::Luk), 0);  // forged: no cards
    CHECK_EQ(at(gearcompare::bonusesOf(1201, {254, 4001, 4001, 0}), Stat::Luk), 0);  // made by a player
    CHECK_EQ(at(gearcompare::bonusesOf(2410, none), Stat::MaxHpRate), 20);  // Sleipnir
    const gearcompare::Stats wing = gearcompare::bonusesOf(1616, none);  // Wing Staff: MATK +15 %, cast -5 %
    CHECK_EQ(at(wing, Stat::MatkRate), 15);
    CHECK_EQ(at(wing, Stat::CastRate), -5);
    CHECK_EQ(at(gearcompare::bonusesOf(909, {4001, 0, 0, 0}), Stat::Luk), 0);  // Jellopy: not gear, no cards
}

// What wearing it instead of the worn one changes: the better in one line, the worse in another - a cast's time less
// is better; the stats in the game's order, none that stay as they are
TEST(gear_compare_bonuses_better_and_worse) {
    gearcompare::BonusTexts t;
    t.better = "better: {1}", t.worse = "worse: {1}";
    t.perfectDodge = "perfect dodge", t.critDamage = "crit damage", t.ranged = "ranged damage", t.cast = "cast time";
    t.heal = "heal", t.hpRegen = "HP regen", t.spRegen = "SP regen";
    const std::string minus = "\xE2\x88\x92";
    const std::vector<gearcompare::Worn> ring{{2601, 0, "Ring", {}}};
    gearcompare::BonusLines l = gearcompare::bonusLines(2608, {4001, 0, 0, 0}, ring, t);
    CHECK_EQ(l.better, std::string("better: LUK +4 \xC2\xB7 MDEF +5 \xC2\xB7 perfect dodge +1"));
    CHECK_EQ(l.worse, "worse: STR " + minus + "2");
    l = gearcompare::bonusLines(2601, {}, {}, t);  // nothing worn there: all its own
    CHECK_EQ(l.better, std::string("better: STR +2"));
    CHECK_EQ(l.worse, std::string(""));
    l = gearcompare::bonusLines(1616, {}, {}, t);
    CHECK_EQ(l.better, "better: MATK +15 % \xC2\xB7 cast time " + minus + "5 %");
    l = gearcompare::bonusLines(1201, {}, {{1616, 0, "Wing Staff", {}}}, t);  // the staff's cast time lost: worse
    CHECK_EQ(l.better, std::string(""));
    CHECK_EQ(l.worse, "worse: MATK " + minus + "15 % \xC2\xB7 cast time +5 %");
    // the worn one's cards count too: Ring [Poring] taken off for Rosary - its LUK 2 of the card goes with it
    l = gearcompare::bonusLines(2608, {}, {{2601, 0, "Ring", {4001, 0, 0, 0}}}, t);
    CHECK_EQ(l.better, std::string("better: MDEF +5"));
    CHECK_EQ(l.worse, "worse: STR " + minus + "2 \xC2\xB7 perfect dodge " + minus + "1");
    // the worn one where it goes: an armour on the body is not the accessory's
    l = gearcompare::bonusLines(2608, {}, {{2301, 0, "Cotton Shirt", {4001, 0, 0, 0}}, {2601, 0, "Ring", {}}}, t);
    CHECK_EQ(l.better, std::string("better: LUK +2 \xC2\xB7 MDEF +5"));
    l = gearcompare::bonusLines(2601, {}, ring, t);  // the same: nothing
    CHECK_EQ(l.better + l.worse, std::string(""));
    l = gearcompare::bonusLines(909, {}, ring, t);  // not gear
    CHECK_EQ(l.better + l.worse, std::string(""));
}

// [interface] gear_bonuses: off by default (the tip as before), its own row in «Interface» → «Main», at once
TEST(gear_compare_bonuses_off_by_default) {
    const Config c = parseConfig("");
    CHECK(!c.gearBonuses);
    CHECK(parseConfig("[interface]\ngear_bonuses = 1\n").gearBonuses);
    CHECK(!classicLook(parseConfig("[interface]\ngear_bonuses = 1\n")).gearBonuses);
    CHECK(appliesNow("interface.gear_bonuses"));
    const settings::IniSetting* row = settings::findSetting("interface.gear_bonuses");
    CHECK(row && row->page == settings::Page::Interface);
    const LiveUpdate u = liveUpdate(c, parseConfig("[interface]\ngear_bonuses = 1\n"));
    CHECK_EQ(u.applied.size(), size_t(1));
}
