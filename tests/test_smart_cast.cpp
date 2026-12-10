// 3.0.25-beta.24 (RO Classic+ - the owner 10.12 «1, 3,4,5,6,7,8,9», its 5; «нужно сделать так чтобы эту функцию можно
// было включать и выключать»): [interface] smart_cast - a skill's key casts at once on what is under the cursor; a wait
// the key began, and whom or where it goes
#include "core/smart_cast.hpp"

#include "test.hpp"

using namespace uagfx;
using smartcast::Way;

namespace {
constexpr uint32_t kOwn = 2000001, kMonster = 110001, kPlayer = 2000002;
smartcast::Wait wait(int kind, int skill = 28, int level = 10) { return smartcast::Wait{kind, skill, level}; }
smartcast::Under actor(uint32_t id, int cls) {
    smartcast::Under u;
    u.actor = id;
    u.actorClass = cls;
    return u;
}
}  // namespace

TEST(smart_cast_a_wait_the_key_began) {
    CHECK(smartcast::began(wait(0, 0, 0), wait(2, 5, 10)));   // none before
    CHECK(smartcast::began(wait(2, 5, 10), wait(2, 6, 10)));  // another skill's
    CHECK(smartcast::began(wait(4, 28, 10), wait(4, 28, 5)));  // the same at another level (the bar's other slot)
    CHECK(!smartcast::began(wait(2, 5, 10), wait(2, 5, 10)));  // the same wait went on
    CHECK(!smartcast::began(wait(2, 5, 10), wait(0, 0, 0)));   // ended
    CHECK(!smartcast::began(wait(0, 0, 0), wait(0, 0, 0)));
}

TEST(smart_cast_an_enemy_skill_goes_on_the_monster_or_player_under_the_cursor) {
    smartcast::Choice c = smartcast::choose(wait(2, 5), actor(kMonster, 1002), kOwn, false, false);
    CHECK(c.way == Way::OnActor);
    CHECK_EQ(c.id, kMonster);
    c = smartcast::choose(wait(2, 5), actor(kPlayer, 4), kOwn, false, false);  // a player (a duel, PvP, WoE)
    CHECK(c.way == Way::OnActor);
    CHECK_EQ(c.id, kPlayer);
    CHECK(smartcast::choose(wait(2, 5), actor(kOwn, 4), kOwn, false, false).way == Way::Game);  // never itself
    CHECK(smartcast::choose(wait(2, 5), actor(110002, 100), kOwn, false, false).way == Way::Game);  // an NPC
    CHECK(smartcast::choose(wait(2, 5), actor(110003, 45), kOwn, false, false).way == Way::Game);   // a warp
    CHECK(smartcast::choose(wait(2, 5), smartcast::Under{}, kOwn, false, false).way == Way::Game);  // nothing: aim
}

TEST(smart_cast_a_friend_skill_goes_on_the_person_under_the_cursor_or_waits) {
    smartcast::Choice c = smartcast::choose(wait(4), actor(kPlayer, 8), kOwn, false, false);
    CHECK(c.way == Way::OnActor);
    CHECK_EQ(c.id, kPlayer);
    c = smartcast::choose(wait(4), actor(kOwn, 8), kOwn, false, false);  // the character itself under it
    CHECK(c.way == Way::OnActor);
    CHECK_EQ(c.id, kOwn);
    c = smartcast::choose(wait(4), actor(110004, 6001), kOwn, false, false);  // a homunculus
    CHECK(c.way == Way::OnActor);
    CHECK_EQ(c.id, 110004u);
    // a monster: only with Shift, as the game wants it (Heal on the undead)
    CHECK(smartcast::choose(wait(4), actor(kMonster, 1036), kOwn, false, false).way == Way::Game);
    c = smartcast::choose(wait(4), actor(kMonster, 1036), kOwn, false, true);
    CHECK(c.way == Way::OnActor);
    CHECK_EQ(c.id, kMonster);
    // nothing under it: the game's aim (not the character itself - the 3D view's way)
    CHECK(smartcast::choose(wait(4), smartcast::Under{}, kOwn, false, false).way == Way::Game);
    CHECK(smartcast::choose(wait(4), actor(110002, 100), kOwn, false, false).way == Way::Game);  // an NPC
}

TEST(smart_cast_a_party_row_under_the_cursor_takes_friend_and_place_skills) {
    smartcast::Under u;
    u.member = kPlayer;
    smartcast::Choice c = smartcast::choose(wait(4), u, kOwn, false, false);
    CHECK(c.way == Way::OnMember);
    CHECK_EQ(c.id, kPlayer);
    c = smartcast::choose(wait(1, 70), u, kOwn, false, false);  // Sanctuary on its cell
    CHECK(c.way == Way::OnMember);
    CHECK_EQ(c.id, kPlayer);
    CHECK(smartcast::choose(wait(2, 5), u, kOwn, false, false).way == Way::Game);  // no enemy skill on the party
}

TEST(smart_cast_a_ground_skill_goes_on_the_cell_under_the_cursor) {
    smartcast::Under u;
    u.cell = true;
    u.x = 151;
    u.y = 187;
    smartcast::Choice c = smartcast::choose(wait(1, 89), u, kOwn, false, false);  // Storm Gust
    CHECK(c.way == Way::AtCell);
    CHECK_EQ(c.x, 151);
    CHECK_EQ(c.y, 187);
    CHECK(smartcast::choose(wait(1, 89), smartcast::Under{}, kOwn, false, false).way == Way::Game);  // a window
    CHECK(smartcast::choose(wait(5, 120), u, kOwn, false, false).way == Way::Game);  // a trap's target: the game's
    CHECK(smartcast::choose(wait(3, 1), u, kOwn, false, false).way == Way::Game);
}

TEST(smart_cast_leaves_the_game_its_own_aim) {
    smartcast::Under u = actor(kMonster, 1002);
    CHECK(smartcast::choose(wait(2, 5), u, kOwn, true, false).way == Way::Game);       // Ctrl at the press: by hand
    CHECK(smartcast::choose(wait(2, 8009), u, kOwn, false, false).way == Way::Game);   // the homunculus' own skill
    CHECK(smartcast::choose(wait(2, 8222), u, kOwn, false, false).way == Way::Game);   // the mercenary's
    CHECK(smartcast::choose(wait(2, 10000), u, kOwn, false, false).way == Way::Game);  // a taming item's catch
    CHECK(smartcast::choose(wait(0, 0, 0), u, kOwn, false, false).way == Way::Game);   // no wait
}
