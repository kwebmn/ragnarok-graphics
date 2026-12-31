#include <string>
#include <vector>

#include "core/buff_timers.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.4-beta.6 (the user's idea 4): the player's buffs counted down - times from the server's own data
namespace {
constexpr uint16_t kBlessing = 34, kBlessingIcon = 10, kPotionIcon = 37;
}

TEST(buff_timers_the_table_from_the_server) {
    CHECK_EQ(buffs::duration(kBlessingIcon, kBlessing, 7), 180000u);  // 40 s + 20 s a level
    CHECK_EQ(buffs::duration(kBlessingIcon, 0, 0), 240000u);          // not known: its longest
    CHECK_EQ(buffs::duration(kPotionIcon, 0, 0), 1800000u);           // a potion's half hour
    CHECK_EQ(buffs::duration(60000, 0, 0), 0u);                       // none
}

TEST(buff_timers_by_the_level_cast) {
    buffs::Timers t;
    t.cast(kBlessing, 7, 1000);
    t.icon(kBlessingIcon, true, 1200);
    CHECK_EQ(t.left(kBlessingIcon, 1200), 180000u);
    CHECK_EQ(t.left(kBlessingIcon, 51200), 130000u);
    CHECK_EQ(t.left(kBlessingIcon, 300000), 0u);  // past its end
}

TEST(buff_timers_without_a_cast_the_longest) {
    buffs::Timers t;
    t.icon(kPotionIcon, true, 0);
    CHECK_EQ(t.left(kPotionIcon, 0), 1800000u);
    t.cast(kBlessing, 10, 100000);  // long ago by the time its icon comes
    t.icon(kBlessingIcon, true, 110000);
    CHECK_EQ(t.left(kBlessingIcon, 110000), 240000u);
}

TEST(buff_timers_a_map_change_keeps_the_time) {
    buffs::Timers t;
    t.cast(kBlessing, 5, 0);
    t.icon(kBlessingIcon, true, 0);  // 140 s
    t.icon(kBlessingIcon, true, 30000);  // sent again on the next map
    CHECK_EQ(t.left(kBlessingIcon, 30000), 110000u);
    t.cast(kBlessing, 10, 60000);  // cast again: anew
    t.icon(kBlessingIcon, true, 60100);
    CHECK_EQ(t.left(kBlessingIcon, 60100), 240000u);
    t.icon(kBlessingIcon, false, 70000);  // put out
    CHECK_EQ(t.left(kBlessingIcon, 70000), 0u);
}

TEST(buff_timers_what_an_icon_shows) {
    CHECK_EQ(buffs::label(45000), std::string("45"));
    CHECK_EQ(buffs::label(272000), std::string("4:32"));
    CHECK_EQ(buffs::label(599000), std::string("9:59"));
    CHECK_EQ(buffs::label(1740000), std::string("29m"));
    CHECK_EQ(buffs::label(300), std::string("1"));  // the last second still shows
    CHECK_EQ(buffs::label(0), std::string(""));
}

TEST(buff_timers_a_cast_told_after_its_icon) {
    // 3.0.4-beta.36 (R-C8NYXS «когда каст обновляю отсчет не сбрасывается»): uAthena puts the icon on before it tells
    // the cast - clif_skill_nodamage(src, bl, skill, lv, sc_start(...)) runs sc_start, its argument, first. A recast's
    // icon came while the old time ran («sent again: its time goes on»), its cast after it: never anew; and a first
    // cast's level never counted
    constexpr uint16_t kIncreaseAgi = 29;
    buffs::Timers t;
    t.icon(kBlessingIcon, true, 1000);  // the icon, then its cast at level 7
    t.cast(kBlessing, 7, 1004);
    CHECK_EQ(t.left(kBlessingIcon, 1004), 180000u - 4u);  // the level's, from the icon's moment
    t.icon(kBlessingIcon, true, 61000);  // cast again a minute on: the icon...
    t.cast(kBlessing, 10, 61003);        // ...and its cast
    CHECK_EQ(t.left(kBlessingIcon, 61003), 240000u - 3u);  // anew
    t.icon(kBlessingIcon, true, 121000);  // a map change: the icon again, no cast - its time goes on
    CHECK_EQ(t.left(kBlessingIcon, 121000), 180000u);
    t.cast(kIncreaseAgi, 10, 121500);  // another skill's cast: not this icon's
    CHECK_EQ(t.left(kBlessingIcon, 121500), 179500u);
    t.cast(kBlessing, 10, 200000);  // a cast that put no icon on (a lower level refused): the time goes on
    CHECK_EQ(t.left(kBlessingIcon, 200000), 101000u);
    t.icon(kBlessingIcon, true, 300000);  // another character now: the last one's icons and casts gone
    t.clear();
    t.cast(kBlessing, 10, 300001);
    CHECK_EQ(t.left(kBlessingIcon, 300001), 0u);
}

// 3.0.7-beta.6 (the user's notification 5): a buff about to end told once, by its name from the server's data
TEST(buff_timers_their_names) {
    CHECK_EQ(std::string(buffs::name(kBlessingIcon)), std::string("Blessing"));
    CHECK(std::string(buffs::name(kPotionIcon)).size() > 0);  // an item's: the item's name
    CHECK_EQ(std::string(buffs::name(60000)), std::string(""));
}

TEST(buff_timers_one_about_to_end_told_once) {
    buffs::Timers t;
    buffs::Ending e;
    t.cast(kBlessing, 1, 1000);  // 60 s
    t.icon(kBlessingIcon, true, 1000);
    CHECK(e.due(t, 40000, 10000).empty());  // 21 s left
    const std::vector<uint16_t> now = e.due(t, 51500, 10000);  // 9.5 s left
    CHECK(now.size() == 1 && now[0] == kBlessingIcon);
    CHECK(e.due(t, 52000, 10000).empty());  // told
    t.cast(kBlessing, 1, 55000);  // cast again: a new end, told again in its time
    t.icon(kBlessingIcon, true, 55000);
    CHECK(e.due(t, 60000, 10000).empty());
    CHECK(e.due(t, 106000, 10000).size() == 1);
    CHECK(e.due(t, 200000, 10000).empty());  // ended
}

TEST(buff_timers_a_short_one_not_told) {
    buffs::Timers t;
    buffs::Ending e;
    t.cast(kBlessing, 1, 0);
    t.icon(kBlessingIcon, true, 0);
    CHECK(e.due(t, 55000, 40000).empty());  // 60 s long, asked 40 s before: no more than half of it - not told
    t.icon(5, true, 0);  // Cloaking: 9 s at most - never a whole half minute
    CHECK(e.due(t, 1000, 10000).empty());
}

// 3.0.11-beta.81 (the party's «пора перекастовать»): which skill gives which icon - a buff one's own cast
TEST(buff_timers_skill_gives_icon) {
    CHECK(buffs::gives(kBlessing, kBlessingIcon));
    CHECK(!buffs::gives(kBlessing, kPotionIcon));
    CHECK(!buffs::gives(0, kBlessingIcon));
}

// 3.0.11-beta.139 (the owner: «пишет что 60% но хп воостанавливается»): an icon on now, timed or not - the server's own
// overweight states (SI_WEIGHT50 35: no natural regen - uaRO's natural_heal_weight_rate 70 %; SI_WEIGHT90 36)
TEST(buff_timers_an_icon_on_now) {
    buffs::Timers t;
    CHECK(!t.on(35));
    t.icon(35, true, 1000);
    CHECK(t.on(35) && !t.on(36));
    t.icon(35, false, 2000);
    t.icon(36, true, 2000);
    CHECK(!t.on(35) && t.on(36));
}

// 3.0.18-beta.150 (the owner: on a merchant «павертраст заканчивается, а он там бесконечен»): the buffs the server
// keeps on by itself (status_change_timer re-arms them: Maximize Power and Cloaking while the SP lasts, Play Dead,
// Running ... till cancelled) have no time - no countdown, nothing «ending»; Power-Thrust keeps its own
TEST(buff_timers_server_kept_buffs_have_no_end) {
    CHECK_EQ(buffs::duration(26, 114, 5), 0u);   // Maximize Power: its cast_db 1-5 s is the SP drain's
    CHECK_EQ(buffs::duration(5, 135, 10), 0u);   // Cloaking
    CHECK_EQ(buffs::duration(29, 143, 1), 0u);   // Play Dead
    CHECK_EQ(buffs::duration(25, 113, 5), 100000u);  // Power-Thrust: 100 s at level 5
}

// 3.0.29-beta.1 (R-DT7NNB «Не відображається, що я його з'їв»): the food eaten. A stat food's icon came with the
// longest time of all its foods (89 minutes for 20) and «Examination 1» for a name; Halohalo's status has no icon at
// all - the server tells nothing but the item used
namespace {
constexpr uint16_t kStrIcon = 241, kHalohalo = 12247, kFeast = 14608, kFriedLegs = 12041, kTongue = 12202;
constexpr uint16_t kRainbowCake = 12124, kFireResist = 12118, kColdResist = 12119, kDispell = 289;
}

TEST(buff_food_the_time_and_words_of_the_item_eaten) {
    buffs::Timers t;
    t.used(kFriedLegs, 1000);
    t.icon(kStrIcon, true, 1010);
    CHECK_EQ(t.left(kStrIcon, 1010), 1200000u);
    CHECK_EQ(t.words(kStrIcon), std::string("STR +1"));
    t.icon(kStrIcon, true, 60000);  // sent again on the next map: its time goes on
    CHECK_EQ(t.left(kStrIcon, 60000), 1141010u);
    t.used(kTongue, 100000);
    t.icon(kStrIcon, true, 100010);
    CHECK_EQ(t.left(kStrIcon, 100010), 1800000u);
    CHECK_EQ(t.words(kStrIcon), std::string("STR +10"));
    t.icon(kStrIcon, false, 200000);
    CHECK_EQ(t.words(kStrIcon), std::string(""));
}

TEST(buff_food_not_known_no_time_made_up) {
    buffs::Timers t;
    t.icon(kStrIcon, true, 0);  // the game entered with it on: which food is not told
    CHECK(t.on(kStrIcon));
    CHECK_EQ(t.left(kStrIcon, 0), 0u);
    CHECK_EQ(std::string(buffs::name(kStrIcon)), std::string("STR food"));
}

TEST(buff_food_without_an_icon_shown_by_the_item) {
    buffs::Timers t;
    t.used(kHalohalo, 1000);
    CHECK_EQ(t.eaten(1000).size(), size_t(1));
    if (t.eaten(1000).empty()) return;
    const uint16_t id = t.eaten(1000)[0];
    CHECK_EQ(buffs::itemOf(id), kHalohalo);
    CHECK_EQ(buffs::itemOf(kStrIcon), 0);
    CHECK_EQ(t.left(id, 1000), 600000u);
    CHECK_EQ(t.words(id), std::string("All stats +3"));
    CHECK_EQ(std::string(buffs::name(id)), std::string("Halo-Halo"));
    t.used(kHalohalo, 301000);  // another: anew
    CHECK_EQ(t.left(id, 301000), 600000u);
    CHECK(t.eaten(901000).empty());  // over
}

TEST(buff_food_the_stronger_stays) {
    buffs::Timers t;
    t.used(kFeast, 0);  // +6 for an hour
    t.used(kHalohalo, 1000);  // +3: the server keeps the +6
    CHECK_EQ(t.eaten(1000).size(), size_t(1));
    CHECK_EQ(buffs::itemOf(t.eaten(1000)[0]), kFeast);
    buffs::Timers u;
    u.used(kHalohalo, 0);
    u.used(kFeast, 1000);
    CHECK_EQ(u.eaten(1000).size(), size_t(1));
    CHECK_EQ(buffs::itemOf(u.eaten(1000)[0]), kFeast);
    u = buffs::Timers{};
    u.used(kFireResist, 0);  // the armour's element: the last one drunk
    u.used(kColdResist, 1000);
    CHECK_EQ(u.eaten(1000).size(), size_t(1));
    CHECK_EQ(buffs::itemOf(u.eaten(1000)[0]), kColdResist);
}

TEST(buff_food_ends_with_death_and_dispell) {
    buffs::Timers t;
    t.used(kHalohalo, 0);
    t.died();
    CHECK(t.eaten(1).empty());
    t.used(kHalohalo, 1000);
    t.used(kRainbowCake, 1000);  // ATK, MATK food: Dispell leaves it
    t.icon(kBlessingIcon, true, 1000);
    t.cast(kDispell, 5, 2000);
    CHECK_EQ(t.eaten(2000).size(), size_t(2));  // told before its chance: nothing ended yet
    t.icon(kBlessingIcon, false, 2010);         // it worked
    CHECK_EQ(t.eaten(2010).size(), size_t(1));
    CHECK_EQ(buffs::itemOf(t.eaten(2010)[0]), kRainbowCake);
    t.clear();
    CHECK(t.eaten(2011).empty());
}

TEST(buff_food_others_items_show_nothing) {
    buffs::Timers t;
    t.used(501, 0);  // a Red Potion
    CHECK(t.eaten(0).empty());
    CHECK(t.running().empty());
}

TEST(buff_food_about_to_end_told_once) {
    buffs::Timers t;
    buffs::Ending e;
    t.used(kHalohalo, 0);
    CHECK(e.due(t, 580000, 10000).empty());
    CHECK_EQ(e.due(t, 595000, 10000).size(), size_t(1));
    CHECK(e.due(t, 596000, 10000).empty());
}

// 3.0.29-beta.44 (the audit, task 5): the words were made of every icon in every frame to see whether any had changed
TEST(buff_timers_a_number_for_each_word_shown) {
    std::string was = buffs::label(1);
    uint32_t number = buffs::shown(1);
    for (uint32_t ms = 1; ms < 2 * 3600 * 1000; ms += 250) {
        const std::string now = buffs::label(ms);
        const uint32_t n = buffs::shown(ms);
        if ((now != was) != (n != number)) {
            CHECK_EQ(now, was);  // the word and its number change together
            return;
        }
        CHECK(n != 0);
        was = now, number = n;
    }
    CHECK_EQ(buffs::shown(0), 0u);
    CHECK_EQ(buffs::shown(uint32_t(-1)), uint32_t(-1) / 60000 * 60);  // the longest: no wrap
}
