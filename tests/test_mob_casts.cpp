// 3.0.27-beta.9 (#293, RO Classic+'s cast bars for all; the owner 16.12 «можно», «приступай»): [interface]
// monster_casts - a monster's or a boss's cast over it as the hero's own: the skill's icon, its words and the seconds
// left in the place of the game's own small gauge
#include <string>

#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/mob_casts.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(mob_casts_keeps_each_casters_last_skill) {
    mobcasts::Casts c;
    CHECK_EQ(c.skillOf(110001u), 0);
    c.begin(110001u, 89, 1000);  // Storm Gust
    c.begin(110002u, 83, 1500);  // Meteor Storm
    CHECK_EQ(c.skillOf(110001u), 89);
    CHECK_EQ(c.skillOf(110002u), 83);
    c.begin(110001u, 85, 2000);  // its next cast names another skill
    CHECK_EQ(c.skillOf(110001u), 85);
    c.forget(110002u);
    CHECK_EQ(c.skillOf(110002u), 0);
    CHECK_EQ(c.size(), size_t(1));
    // a cast's skill kept a minute: one never ended by its gauge (out of sight) let go then
    c.prune(2000 + mobcasts::kKeepMs);
    CHECK_EQ(c.skillOf(110001u), 85);
    c.prune(2001 + mobcasts::kKeepMs);
    CHECK_EQ(c.skillOf(110001u), 0);
    CHECK_EQ(c.size(), size_t(0));
}

TEST(mob_casts_only_the_monsters_classes) {
    CHECK(!mobcasts::monster(0));     // a novice
    CHECK(!mobcasts::monster(1000));  // below the monsters
    CHECK(mobcasts::monster(1001));   // Scorpion
    CHECK(mobcasts::monster(1039));   // Baphomet
    CHECK(mobcasts::monster(3999));
    CHECK(!mobcasts::monster(4001));  // a high novice
    CHECK(!mobcasts::monster(6001));  // a homunculus
}

TEST(mob_casts_words_of_a_monsters_own_skill) {
    // the client's own words first ("Storm Gust" from its table)
    CHECK_EQ(mobcasts::nameOf("Storm Gust", "WZ_STORMGUST"), std::string("Storm Gust"));
    // the client's table has no NPC_ line (its words are the name itself): the server's skill_db's
    CHECK_EQ(mobcasts::nameOf("NPC_DARKBREATH", "NPC_DARKBREATH"), std::string("Dark Breath"));
    CHECK_EQ(mobcasts::nameOf("", "NPC_SUMMONSLAVE"), std::string("Follower Summons"));
    // neither: the name made readable
    CHECK_EQ(mobcasts::nameOf("", "NPC_SOMETHINGNEW"), std::string("Somethingnew"));
    CHECK_EQ(mobcasts::nameOf("XX_TWO_WORDS", "XX_TWO_WORDS"), std::string("Two Words"));
    CHECK_EQ(mobcasts::nameOf("", ""), std::string(""));
}

TEST(mob_casts_switch_off_by_default_at_once_and_classic) {
    CHECK(!parseConfig("").monsterCasts);
    CHECK(parseConfig("[interface]\nmonster_casts = 1\n").monsterCasts);
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[interface]\nmonster_casts = 1\n"));
    CHECK(u.next.monsterCasts);
    CHECK(u.applied.size() == 1 && u.applied[0] == "monster_casts 0 -> 1");
    CHECK(appliesNow("interface.monster_casts"));
    const settings::IniSetting* row = settings::findSetting("interface.monster_casts");
    CHECK(row != nullptr);
    CHECK(row && row->page == settings::Page::Interface && row->control == settings::Control::Check);
    CHECK(!classicLook(parseConfig("[interface]\nmonster_casts = 1\n")).monsterCasts);  // the game's own look
}
