// 3.0.11-beta.285 (the owner's feature 13): the gear of the bag against the one worn
#include <array>

#include "core/config.hpp"
#include "core/gear_compare.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;
using gearcompare::Thing;

namespace {

const std::string kTo = " \xE2\x86\x92 ", kMinus = "\xE2\x88\x92", kDot = " \xC2\xB7 ";
const gearcompare::Texts kWords{"instead of {1}: {2}", "nothing worn there: {1}", "slots"};

// Where things are worn (uAthena src/map/pc.h)
constexpr uint32_t kHeadLow = 0x001, kRight = 0x02, kRing = 0x08, kBody = 0x10, kLeft = 0x20, kOtherRing = 0x80;
constexpr uint32_t kHeadTop = 0x100, kHeadMid = 0x200, kBothHands = kRight | kLeft, kEitherRing = kRing | kOtherRing;

std::string off(const Thing& it, const std::vector<Thing>& worn) {
    std::string out;
    for (const Thing* w : gearcompare::replaced(it, worn)) out += (out.empty() ? "" : ", ") + w->name;
    return out;
}

}  // namespace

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
    const Thing mine{1201, 4, kRight, "+4 Knife"};
    CHECK_EQ(gearcompare::line(mine, {}, kWords), std::string("nothing worn there: ATK 25"));
    const std::vector<Thing> worn{{2301, 0, kBody, "Cotton Shirt"}, {1201, 0, kRight, "Knife"}};
    CHECK_EQ(gearcompare::line(mine, worn, kWords), "instead of Knife: ATK 17" + kTo + "25 (+8)");
    CHECK_EQ(gearcompare::line({909, 0, 0, "Jellopy"}, worn, kWords), std::string(""));
}

// 3.0.29-beta.55 (seen live 31.12: every tip said «nothing worn there» - the gear worn was looked for in the bag,
// where the game does not keep it): what goes off when a thing of the bag is put on, by the server's rules (uAthena
// src/map/pc.c pc_equipitem) - so the tip names just what a double click takes off
TEST(gear_compare_what_goes_off_as_the_server_has_it) {
    const Thing knife{1201, 0, kRight, "Knife"}, gauche{1207, 0, kLeft, "Main Gauche"}, guard{2101, 0, kLeft, "Guard"};
    const Thing bow{1710, 0, kBothHands, "Cross Bow"}, shirt{2301, 0, kBody, "Cotton Shirt"};
    CHECK_EQ(off(knife, {shirt, knife, guard}), std::string("Knife"));
    CHECK_EQ(off(knife, {shirt, guard}), std::string(""));
    CHECK_EQ(off(bow, {shirt, knife, guard}), std::string("Knife, Guard"));  // a two-hander: both hands
    CHECK_EQ(off(guard, {shirt, bow}), std::string("Cross Bow"));            // a shield: the two-hander goes
    CHECK_EQ(off(knife, {shirt, bow}), std::string("Cross Bow"));

    // an Assassin's one-handed weapon goes into either hand (the server tells both): the right one when it is free,
    // else the left - what is there, a weapon or a shield, goes off
    const Thing either{1201, 7, kBothHands, "+7 Knife"};
    CHECK_EQ(off(either, {shirt}), std::string(""));
    CHECK_EQ(off(either, {gauche}), std::string(""));  // the left hand's alone: into the right
    CHECK_EQ(off(either, {knife}), std::string(""));   // ... the right's alone: into the left
    CHECK_EQ(off(either, {knife, gauche}), std::string("Main Gauche"));
    CHECK_EQ(off(either, {guard, knife}), std::string("Guard"));
    CHECK_EQ(off(either, {bow}), std::string("Cross Bow"));

    // two rings: the second into the free place, a third takes the left one's
    const Thing one{2601, 0, kOtherRing, "Ring"}, two{2602, 0, kRing, "Earring"};
    const Thing rosary{2608, 0, kEitherRing, "Rosary"};
    CHECK_EQ(off(rosary, {}), std::string(""));
    CHECK_EQ(off(rosary, {one}), std::string(""));
    CHECK_EQ(off(rosary, {two}), std::string(""));
    CHECK_EQ(off(rosary, {one, two}), std::string("Earring"));
    CHECK_EQ(off(rosary, {two, one}), std::string("Earring"));

    // a hat of three places and three hats of one
    const uint32_t whole = kHeadLow | kHeadMid | kHeadTop;
    const Thing munak{2264, 0, whole, "Munak Hat"}, wing{2254, 0, kHeadTop, "Angel Wing"};
    const Thing glasses{2203, 0, kHeadMid, "Glasses"}, leaf{2269, 0, kHeadLow, "Romantic Leaf"};
    CHECK_EQ(off(munak, {leaf, knife, wing, glasses}), std::string("Romantic Leaf, Angel Wing, Glasses"));
    CHECK_EQ(off(glasses, {munak}), std::string("Munak Hat"));
    CHECK_EQ(off(glasses, {leaf, wing}), std::string(""));
}

// 3.0.29-beta.55: every thing that goes off is named, what they gave counted together - a two-hander for a knife and a
// shield loses the shield's DEF, a shield for a bow its ATK; the slots when one thing takes another's place
TEST(gear_compare_the_line_counts_all_that_goes_off) {
    const Thing knife{1201, 0, kRight, "Knife"}, guard{2101, 2, kLeft, "+2 Guard"};
    const Thing bow{1710, 6, kBothHands, "+6 Cross Bow"}, buckler{2102, 0, kLeft, "Guard [1]"};
    CHECK_EQ(gearcompare::line(bow, {knife, guard}, kWords),
             "instead of Knife, +2 Guard: ATK 17" + kTo + "83 (+66)" + kDot + "DEF 4" + kTo + "0 (" + kMinus + "4)");
    CHECK_EQ(gearcompare::line(bow, {knife}, kWords), "instead of Knife: ATK 17" + kTo + "83 (+66)" + kDot + "slots 3" +
                                                          kTo + "2");
    CHECK_EQ(gearcompare::line(guard, {bow}, kWords),
             "instead of +6 Cross Bow: DEF 0" + kTo + "4 (+4)" + kDot + "ATK 83" + kTo + "0 (" + kMinus + "83)");
    CHECK_EQ(gearcompare::line(buckler, {guard}, kWords),
             "instead of +2 Guard: DEF 4" + kTo + "3 (" + kMinus + "1)" + kDot + "slots 0" + kTo + "1");
    // no numbers on either side: the thing alone, no «DEF 0 -> 0»
    const Thing ring{2601, 0, kEitherRing, "Ring"};
    CHECK_EQ(gearcompare::line(ring, {}, kWords), std::string("nothing worn there"));
    CHECK_EQ(gearcompare::line(ring, {{2602, 0, kRing, "Earring"}, {2602, 0, kOtherRing, "Earring"}}, kWords),
             std::string("instead of Earring"));
    // one worn the table does not know: its name, no numbers made up for it
    CHECK_EQ(gearcompare::line(knife, {{31999, 0, kRight, "Odd Sword"}}, kWords),
             std::string("instead of Odd Sword: ATK 17"));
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
    using Cards = std::array<int, 4>;
    // both rings' places taken: the left one's goes off (gear_compare_what_goes_off_as_the_server_has_it)
    const auto ring = [](const Cards& cards = {}) { return Thing{2601, 0, kEitherRing, "Ring", cards}; };
    const auto rosary = [](const Cards& cards = {}) { return Thing{2608, 0, kEitherRing, "Rosary", cards}; };
    const auto worn = [](Thing left) {
        left.place = kRing;
        return std::vector<Thing>{{2602, 0, kOtherRing, "Earring"}, left};
    };
    gearcompare::BonusLines l = gearcompare::bonusLines(rosary({4001, 0, 0, 0}), worn(ring()), t);
    CHECK_EQ(l.better, "better: LUK +4" + kDot + "MDEF +5" + kDot + "perfect dodge +1");
    CHECK_EQ(l.worse, "worse: STR " + kMinus + "2");
    l = gearcompare::bonusLines(ring(), {}, t);  // nothing worn there: all its own
    CHECK_EQ(l.better, std::string("better: STR +2"));
    CHECK_EQ(l.worse, std::string(""));
    const Thing staff{1616, 0, kRight, "Wing Staff"}, knife{1201, 0, kRight, "Knife"};
    l = gearcompare::bonusLines(staff, {}, t);
    CHECK_EQ(l.better, "better: MATK +15 %" + kDot + "cast time " + kMinus + "5 %");
    l = gearcompare::bonusLines(knife, {staff}, t);  // the staff's cast time lost: worse
    CHECK_EQ(l.better, std::string(""));
    CHECK_EQ(l.worse, "worse: MATK " + kMinus + "15 %" + kDot + "cast time +5 %");
    // the worn one's cards count too: Ring [Poring] taken off for Rosary - its LUK 2 of the card goes with it
    l = gearcompare::bonusLines(rosary(), worn(ring({4001, 0, 0, 0})), t);
    CHECK_EQ(l.better, std::string("better: MDEF +5"));
    CHECK_EQ(l.worse, "worse: STR " + kMinus + "2" + kDot + "perfect dodge " + kMinus + "1");
    // the worn one where it goes: an armour on the body is not the accessory's
    l = gearcompare::bonusLines(rosary(), {{2301, 0, kBody, "Cotton Shirt", {4001, 0, 0, 0}}}, t);
    CHECK_EQ(l.better, "better: LUK +2" + kDot + "MDEF +5");
    l = gearcompare::bonusLines(ring(), worn(ring()), t);  // the same: nothing
    CHECK_EQ(l.better + l.worse, std::string(""));
    // 3.0.29-beta.55: of all that goes off - a two-hander takes the staff and the shield's card (Poring) away
    const Thing bow{1710, 0, kBothHands, "Cross Bow"}, guard{2102, 0, kLeft, "Guard", {4001, 0, 0, 0}};
    l = gearcompare::bonusLines(bow, {staff, guard}, t);
    CHECK_EQ(l.better, std::string(""));
    CHECK_EQ(l.worse, "worse: LUK " + kMinus + "2" + kDot + "MATK " + kMinus + "15 %" + kDot + "perfect dodge " +
                          kMinus + "1" + kDot + "cast time +5 %");
    l = gearcompare::bonusLines({909, 0, 0, "Jellopy"}, {ring()}, t);  // not gear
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
