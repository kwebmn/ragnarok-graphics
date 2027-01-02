// 3.0.11-beta.95 (the owner: «Полоски HP мобов - всем показывай»; the concept «Контроллер в интерфейсе uaRO»,
// «Полоски HP монстров»): who shows an HP bar over its head (core/mob_hp) - the target, the wounded for a while after
// their last change, every one known or none; a percent gone out of sight is forgotten (no bar rather than a stale
// one); green, red below a quarter; the target's wider
#include <cmath>
#include <vector>

#include "core/mob_hp.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(mob_hp_who_shows_a_bar) {
    mobhp::Table t;
    t.seen(1, 100, 0);
    t.seen(2, 57, 1000);
    t.seen(3, 20, 1000);
    CHECK(t.shown(MobHp::Off, 1, 1500).empty());
    std::vector<mobhp::Shown> v = t.shown(MobHp::Target, 1, 1500);
    CHECK(v.size() == 1 && v[0].id == 1 && v[0].hp == 100 && v[0].target);
    v = t.shown(MobHp::Wounded, 1, 1500);  // the target (whole) first, then the wounded
    CHECK(v.size() == 3 && v[0].id == 1 && v[0].target && !v[1].target && !v[2].target);
    CHECK(t.shown(MobHp::Wounded, 0, 1000 + mobhp::kWoundedMs).empty());  // their last change 8 s ago: no more
    CHECK_EQ(t.shown(MobHp::All, 0, 60000).size(), 3u);  // every one known, whole or not
}

TEST(mob_hp_a_whole_monster_and_an_unknown_target_show_none) {
    mobhp::Table t;
    t.seen(4, 100, 0);
    CHECK(t.shown(MobHp::Wounded, 0, 100).empty());  // whole and not the target
    CHECK(t.shown(MobHp::Target, 9, 100).empty());   // the target's HP not known: no bar rather than a wrong one
    t.seen(4, 70, 200);
    t.seen(4, 100, 300);  // healed whole
    CHECK(t.shown(MobHp::Wounded, 0, 400).empty());
}

TEST(mob_hp_forgotten_out_of_sight_and_on_a_new_map) {
    mobhp::Table t;
    t.seen(5, 40, 0);
    t.gone(5);  // 0x0080: out of sight or dead - its percent may go stale meanwhile
    CHECK_EQ(t.hp(5), -1);
    CHECK(t.shown(MobHp::All, 5, 10).empty());
    t.seen(6, 30, 0);
    t.clear();
    CHECK_EQ(t.hp(6), -1);
}

TEST(mob_hp_bars_colour_place_and_words) {
    const uint32_t low = mobhp::fillColour(24), fine = mobhp::fillColour(80);
    CHECK(low != mobhp::fillColour(25));
    CHECK(((low >> 16) & 0xFF) > ((low >> 8) & 0xFF));    // red below a quarter
    CHECK(((fine >> 8) & 0xFF) > ((fine >> 16) & 0xFF));  // green
    const float box[4] = {900, 400, 960, 480};  // a sprite's box in the game's pixels: left, top, right, bottom
    const mobhp::Bar b = mobhp::barOver(box, false, 1080), t = mobhp::barOver(box, true, 1080);
    CHECK(b.y + b.h < box[1] && std::fabs(b.x + b.w / 2 - 930) < 0.5f);  // over its head, centred
    CHECK(t.w > b.w && t.h >= b.h);  // the target's wider
    CHECK(mobhp::barOver(box, false, 540).w < b.w);  // with the game's size
    CHECK(mobhp::percentText(57) == "57%");
}

// 3.0.11-beta.99 (the owner: «hp для мобов должно быть доступно и в обычном режиме»): whose bar is the target's (wider,
// with its per cent) - with the controller its target, else the one the character fights; with the mouse the monster
// under the cursor while its per cent is known, else the one the character fights (not only while the target's card
// shows it)
TEST(mob_hp_the_target_with_the_mouse_and_with_the_controller) {
    mobhp::Table t;
    t.seen(7, 100, 0);  // under the cursor, whole
    t.seen(9, 40, 0);   // the one the character fights
    CHECK_EQ(mobhp::pointed(t, true, 5, 7, 9), 5u);   // the controller's target
    CHECK_EQ(mobhp::pointed(t, true, 0, 7, 9), 9u);   // the controller with none: the one fought
    CHECK_EQ(mobhp::pointed(t, false, 5, 7, 9), 7u);  // the mouse: the one under the cursor
    CHECK_EQ(mobhp::pointed(t, false, 0, 8, 9), 9u);  // its per cent not known yet: the one fought
    CHECK_EQ(mobhp::pointed(t, false, 0, 0, 9), 9u);
    CHECK_EQ(mobhp::pointed(t, false, 0, 0, 0), 0u);
    const std::vector<mobhp::Shown> v = t.shown(MobHp::Target, mobhp::pointed(t, false, 0, 7, 9), 100);
    CHECK(v.size() == 1 && v[0].id == 7 && v[0].hp == 100 && v[0].target);  // whole, under the cursor: its bar
}

// 3.0.11-beta.100 (the owner: «а можно чтобы над мобами всегда хп висело?»): «Усі» asks the server for each monster on
// the screen whose per cent it does not know (the game's own name request) - a few a second, the same one again only
// after a while, never one known
TEST(mob_hp_asks_the_server_for_the_monsters_not_known) {
    mobhp::Table t;
    t.seen(2, 80, 0);
    mobhp::Asker a;
    std::vector<uint32_t> due = a.due({1, 2, 3}, t, 5000);
    CHECK(due.size() == 2 && due[0] == 1 && due[1] == 3);  // in the screen's order, the known one left out
    CHECK(a.due({1, 2, 3}, t, 6500).empty());              // asked a moment ago
    t.seen(1, 100, 6600);                                  // its answer came
    due = a.due({1, 2, 3}, t, 5000 + mobhp::kAskAgainMs);
    CHECK(due.size() == 1 && due[0] == 3);  // no answer for it: again after a while
    std::vector<uint32_t> many;
    for (uint32_t id = 100; id < 120; ++id) many.push_back(id);
    mobhp::Asker b;
    CHECK_EQ(b.due(many, t, 40000).size(), size_t(mobhp::kAsksPerSecond));  // a few a second
    CHECK(b.due(many, t, 40500).empty());
    due = b.due(many, t, 41000);
    CHECK(due.size() == size_t(mobhp::kAsksPerSecond) && due[0] == 100 + mobhp::kAsksPerSecond);  // the next ones
    a.forget(3);  // gone out of sight: asked again as soon as it is back
    due = a.due({3}, t, 21000);
    CHECK(due.size() == 1 && due[0] == 3);
}


// 3.0.11-beta.148 (the owner: «хп над мобом дергается когда тот ходит», «когда моба атакую, хп дергается туда сюда»):
// the bar over the monster's feet (its place in the world on the screen), at its tallest frame's height of late - not
// on each frame's box: a walk's or a hit's frames of 60 and 54 pixels keep it still; a taller one raises it at once;
// a lower height (a zoom out) taken only after 1.5 s without the old one, gliding there
TEST(mob_hp_bar_steady_over_the_feet) {
    mobhp::Tall t;
    uint32_t ms = 1000;
    mobhp::keepTall(t, 60, ms);
    CHECK(std::fabs(t.px - 60) < 1e-3f);
    for (int i = 0; i < 10; ++i) {  // a walk: its frames 54 and 60 pixels tall in turn, 100 ms each
        ms += 100;
        mobhp::keepTall(t, i % 2 ? 60.0f : 54.0f, ms);
        CHECK(std::fabs(t.px - 60) < 1e-3f);
    }
    mobhp::keepTall(t, 66, ms += 100);  // a taller frame (a hit's)
    CHECK(std::fabs(t.px - 66) < 1e-3f);
    for (int i = 0; i < 14; ++i) mobhp::keepTall(t, 40, ms += 100);  // zoomed out: 1.4 s still held
    CHECK(std::fabs(t.px - 66) < 1e-3f);
    for (int i = 0; i < 20; ++i) mobhp::keepTall(t, 40, ms += 100);  // then glides down to it
    CHECK(t.px < 41 && t.px >= 40);
    const mobhp::Bar a = mobhp::barOverFeet(500, 400, 60, false, 1080);
    const mobhp::Bar b = mobhp::barOverFeet(500, 400, 60, true, 1080);
    CHECK(std::fabs(a.x + a.w / 2 - 500) < 1e-3f && a.y + a.h < 400 - 60);  // across the feet, over the head
    CHECK(std::fabs(b.x + b.w / 2 - 500) < 1e-3f && b.w > a.w);
    const float box[4] = {470, 340, 530, 400};  // the same as over its box when the box is centred on the feet
    const mobhp::Bar c = mobhp::barOver(box, false, 1080);
    CHECK(std::fabs(c.x - a.x) < 1e-3f && std::fabs(c.y - a.y) < 1e-3f);
}

// 3.0.13-beta.3 (the owner's pick 10 of «50 идей»): [interface] boss_bars - an MVP's bar wider and gold, a mini-boss's
// wider and violet, about the same middle and bottom; red below a quarter for all
TEST(mob_hp_boss_bars_wider_and_coloured) {
    CHECK(mobhp::rankOf(false, true) == mobhp::Rank::Normal);
    CHECK(mobhp::rankOf(true, false) == mobhp::Rank::MiniBoss);
    CHECK(mobhp::rankOf(true, true) == mobhp::Rank::Mvp);
    const float box[4] = {100, 200, 140, 260};
    const mobhp::Bar plain = mobhp::barOver(box, false, 1080);
    const mobhp::Bar mvp = mobhp::ranked(plain, mobhp::Rank::Mvp), mini = mobhp::ranked(plain, mobhp::Rank::MiniBoss);
    CHECK(mvp.w > mini.w && mini.w > plain.w && mvp.h > plain.h);
    CHECK(std::abs((mvp.x + mvp.w / 2) - (plain.x + plain.w / 2)) < 0.01f);
    CHECK(std::abs((mvp.y + mvp.h) - (plain.y + plain.h)) < 0.01f);
    CHECK(mobhp::ranked(plain, mobhp::Rank::Normal).w == plain.w);
    CHECK(mobhp::fillColour(80, mobhp::Rank::Mvp) == 0xFFF2C14Eu);
    CHECK(mobhp::fillColour(80, mobhp::Rank::MiniBoss) == 0xFFB07CFFu);
    CHECK(mobhp::fillColour(20, mobhp::Rank::Mvp) == mobhp::fillColour(20));
    CHECK(mobhp::fillColour(80, mobhp::Rank::Normal) == mobhp::fillColour(80));
}

// 3.0.13-beta.13 (the owner's pick 44 of «50 идей»): who hits us - each for kHoldMs after its last swing, gone at once
TEST(mob_hp_hitters_held_a_while) {
    mobhp::Hitters h;
    h.hit(1, 1000);
    h.hit(2, 3000);
    CHECK(h.hitting(1, 6000) && h.count(6000) == 2);
    CHECK(!h.hitting(1, 7001) && h.count(7001) == 1);  // the first forgotten
    h.gone(2);
    CHECK(h.count(7002) == 0);
}

// 3.0.20-beta.84 (R-7WTVBF): [interface] far_bars - a monster's bar smaller with the camera far out, its bottom middle
// kept (the gap over the head as it was)
TEST(mob_hp_a_bar_smaller_with_a_far_camera) {
    mobhp::Bar b;
    b.x = 100.0f;
    b.y = 50.0f;
    b.w = 40.0f;
    b.h = 4.0f;
    const mobhp::Bar s = mobhp::scaled(b, 0.5f);
    CHECK_EQ(s.w, 20.0f);
    CHECK_EQ(s.h, 2.0f);
    CHECK_EQ(s.x, 110.0f);  // its middle at 120 still
    CHECK_EQ(s.y, 52.0f);   // its bottom at 54 still
    const mobhp::Bar same = mobhp::scaled(b, 1.0f);
    CHECK_EQ(same.w, 40.0f);
    CHECK_EQ(same.y, 50.0f);
}

// 3.0.29-beta.76: drawn in the look of [interface] hp_bars a little larger than the plain one, the gap to the head (or
// the feet) the same
TEST(mob_hp_a_drawn_bar_larger_in_the_same_place) {
    const float box[4] = {900, 400, 960, 480};
    for (const int high : {617, 1080, 1234})
        for (const bool target : {false, true}) {
            const mobhp::Bar plain = mobhp::barOver(box, target, high), drawn = mobhp::barOver(box, target, high, true);
            CHECK(drawn.w > 1.1f * plain.w && drawn.w < 1.3f * plain.w && drawn.h > 1.2f * plain.h);
            CHECK(std::fabs(drawn.x + drawn.w / 2 - 930) < 0.01f);
            CHECK(std::fabs(drawn.y + drawn.h - plain.y - plain.h) < 0.01f);
            const mobhp::Bar feet = mobhp::barOverFeet(930, 480, 80, target, high, true);
            CHECK(std::fabs(feet.x - drawn.x) < 0.01f && std::fabs(feet.y - drawn.y) < 0.01f && feet.w == drawn.w);
            const mobhp::Bar under = mobhp::barUnderFeet(930, 480, target, high, true);
            CHECK(std::fabs(under.y - mobhp::barUnderFeet(930, 480, target, high).y) < 0.01f && under.y > 480);
        }
    CHECK(mobhp::barOver(box, true, 1080, true).w > 1.3f * mobhp::barOver(box, false, 1080, true).w);
}

// 3.0.22-beta.45 (R-UBVJCX «полоски хп очень высоко над мобами», the third time - a poring's bar a man's height over
// it): in the 3D view under the feet, as the hero's own bar - no height to guess
TEST(mob_hp_bar_under_feet) {
    const mobhp::Bar a = mobhp::barUnderFeet(500, 400, false, 1080);
    const mobhp::Bar b = mobhp::barUnderFeet(500, 400, true, 1080);
    CHECK(std::fabs(a.x + a.w / 2 - 500) < 1e-3f && a.y > 400 && a.y < 400 + 12);  // just under the feet
    CHECK(std::fabs(b.x + b.w / 2 - 500) < 1e-3f && b.w > a.w);
    CHECK(mobhp::barUnderFeet(500, 400, false, 540).w < a.w);  // with the game's size
}
