// The homunculus' (Alt+R) and the mercenary's (Ctrl+R) windows' core: 3.0.11-beta.160 and .161, 3.0.16-beta.31 their
// skills; 3.0.29-beta.58 - one for the two
#include <string>

#include "core/companion_card.hpp"
#include "test.hpp"

using namespace uagfx;
namespace cp = uagfx::companion;
using cp::Part;
using cp::Who;

namespace {

cp::Skill skill(const char* name, int level, int use, bool up = false, bool usable = true) {
    cp::Skill k;
    k.name = name, k.level = level, k.use = use, k.up = up, k.usable = usable;
    return k;
}

}  // namespace

// The game's closeness words by its thresholds (FUN_00466be0): 3 / 10 / 100 / 250 / 750 / 910 / 1000, past it
// «unknown»; the attack speed shown as the game shows it ((2000 - its delay) / 10)
TEST(companion_closeness_and_speed) {
    using cp::intimacyState;
    CHECK(intimacyState(0) == 0 && intimacyState(3) == 0 && intimacyState(4) == 1);
    CHECK(intimacyState(10) == 1 && intimacyState(11) == 2 && intimacyState(100) == 2);
    CHECK(intimacyState(101) == 3 && intimacyState(250) == 3 && intimacyState(251) == 4);
    CHECK(intimacyState(750) == 4 && intimacyState(751) == 5 && intimacyState(910) == 5);
    CHECK(intimacyState(911) == 6 && intimacyState(1000) == 6 && intimacyState(1001) == 7);
    CHECK(cp::aspd(1500) == 50 && cp::aspd(400) == 160);
}

// A mercenary's kind as the game's title says it (FUN_00467be0: the messages 0x49D an archer's, 0x49E a swordsman's,
// 0x49F a spearman's) and as the server's scrolls call it (Merc_Sword_Scroll_Lv1: 6037, Merc_Spear_Scroll_Lv1: 6027).
// 3.0.29-beta.83: the last two were the wrong way round - a swordsman hired was told as a spearman
TEST(companion_kind_by_class) {
    using K = cp::Kind;
    CHECK(cp::kindOf(6017) == K::Archer && cp::kindOf(6026) == K::Archer);
    CHECK(cp::kindOf(6027) == K::Spearman && cp::kindOf(6036) == K::Spearman);
    CHECK(cp::kindOf(6037) == K::Swordsman && cp::kindOf(6046) == K::Swordsman);
    CHECK(cp::kindOf(6016) == K::Spearman && cp::kindOf(6047) == K::Spearman);  // the game's word for any other
}

namespace {

// A window of a companion as the frames go, 50 a second; what was told in them: «o» open it, «c» close it
struct Frames {
    cp::Attendance a;
    uint64_t ms = 1000;
    std::string run(bool window, bool there, uint64_t whole) {
        std::string told;
        for (const uint64_t end = ms + whole; ms < end;) told += letter(a.turn({false, window, there}, ms += 20));
        return told;
    }
    // A map's loading: the frames of its picture, the game's map start under way
    std::string loading(bool window, bool there) {
        std::string told;
        for (int i = 0; i < 40; ++i) told += letter(a.turn({true, window, there}, ms += 200));
        return told;
    }
    std::string slow(bool window, bool there) { return letter(a.turn({false, window, there}, ms += 9000)); }
    static std::string letter(cp::Turn t) { return t == cp::Turn::Open ? "o" : t == cp::Turn::Close ? "c" : ""; }
};

}  // namespace

// 3.0.29-beta.79: a mercenary gone from the game's sight - its window waits kBackMs of drawn frames for it, then is
// closed, once; one back before that is waited for anew the next time; a map's loading, a frame seconds long, is no
// waiting
TEST(companion_a_mercenary_gone) {
    Frames f;
    CHECK_EQ(f.run(true, true, 60000), "");
    CHECK_EQ(f.run(true, false, cp::kBackMs - 1000), "");
    CHECK_EQ(f.run(true, true, 20), "");  // back
    CHECK_EQ(f.run(true, false, cp::kBackMs - 1000), "");
    CHECK_EQ(f.loading(true, false), "");
    CHECK_EQ(f.slow(true, false), "");
    CHECK_EQ(f.run(true, false, 500), "");
    CHECK_EQ(f.run(true, false, 500), "c");
    CHECK_EQ(f.run(false, false, 60000), "");
    CHECK_EQ(f.run(false, true, 20), "");
    CHECK_EQ(f.run(true, false, cp::kBackMs + 20), "c");  // another one
}

// 3.0.29-beta.80: its window open as the map changes is open on the next map, as the bag's is. 3.0.29-beta.81 (on
// another map it was not): uaRO.exe has the windows gone and the companion still there while its loading picture is
// drawn - one opened then goes away with the start's end
TEST(companion_its_window_over_a_map_change) {
    Frames f;
    f.run(true, true, 1000);
    f.a.mapChange(true);
    CHECK_EQ(f.run(true, true, 100), "");  // the map before is still drawn
    CHECK_EQ(f.loading(false, true), "");
    CHECK_EQ(f.run(false, false, 300), "");  // not told of yet
    CHECK_EQ(f.run(false, true, 1000), "o");
    CHECK_EQ(f.run(true, true, 1000), "");
    CHECK_EQ(f.run(false, true, 1000), "");  // closed by the player
    f.a.mapChange(false);
    CHECK_EQ(f.loading(false, true), "");
    CHECK_EQ(f.run(false, true, 1000), "");  // it was not open
    f.a.mapChange(true);
    CHECK_EQ(f.loading(false, true), "");
    f.a.mapChange(false);  // thrown on at once: not opened again yet
    CHECK_EQ(f.loading(false, true), "");
    CHECK_EQ(f.run(false, true, 20), "o");
    f.a.mapChange(true);  // this map anew: the windows gone, no picture
    CHECK_EQ(f.run(false, false, 300), "");
    CHECK_EQ(f.run(false, true, 20), "o");
    f.a.mapChange(true);  // the contract over meanwhile: nothing to open, and no later one's window by itself
    CHECK_EQ(f.loading(false, true), "");
    CHECK_EQ(f.run(false, false, cp::kBackMs + 20), "c");
    CHECK_EQ(f.run(false, true, 1000), "");
    f.a.mapChange(true);  // the next map soon after one waited in for long: the wait begins anew
    CHECK_EQ(f.run(false, false, cp::kBackMs - 1000), "");
    f.a.mapChange(false);
    CHECK_EQ(f.run(false, false, 2000), "c");
    CHECK_EQ(f.run(false, true, 1000), "o");
    f.a.mapChange(true);  // a change that took no window away: one closed later stays closed
    CHECK_EQ(f.run(true, true, cp::kBackMs + 20), "");
    CHECK_EQ(f.run(false, true, 1000), "");
}

TEST(companion_buttons_are_the_games) {
    CHECK_EQ(cp::gameButton(Who::Homun, Part::Feed), 0xe0);
    CHECK_EQ(cp::gameButton(Who::Homun, Part::Remove), 0xe1);
    CHECK_EQ(cp::gameButton(Who::Homun, Part::Close), 0x87);
    CHECK_EQ(cp::gameButton(Who::Merc, Part::Remove), 0x11c);
    CHECK_EQ(cp::gameButton(Who::Merc, Part::Close), 0x87);
    CHECK_EQ(cp::gameButton(Who::Merc, Part::Feed), 0);  // it eats nothing
    CHECK_EQ(cp::gameButton(Who::Homun, Part::Skill), 0);
}

TEST(companion_use_level) {
    CHECK_EQ(cp::useOf(0, 5), 5);  // none kept: its level
    CHECK_EQ(cp::useOf(3, 5), 3);
    CHECK_EQ(cp::useOf(7, 5), 5);  // above its level (it fell): its level
    CHECK_EQ(cp::stepped(3, 5, -1), 2);
    CHECK_EQ(cp::stepped(1, 5, -1), 1);
    CHECK_EQ(cp::stepped(5, 5, +1), 5);
    CHECK_EQ(cp::stepped(0, 0, +1), 0);  // not learned: nothing to choose
    CHECK_EQ(cp::levelWords(skill("a", 3, 3)), std::string("3"));
    CHECK_EQ(cp::levelWords(skill("a", 3, 1)), std::string("1/3"));
    CHECK_EQ(cp::levelWords(skill("a", 3, 0, false, false)), std::string("3"));  // told of only: its level
}

TEST(companion_skills_rise_and_step) {
    cp::Info i;
    i.skills = {skill("a", 3, 3, true), skill("b", 1, 1), skill("c", 2, 2, true, false)};
    CHECK(!cp::rises(i, 0));  // no points left
    i.points = 1;
    CHECK(cp::rises(i, 0) && !cp::rises(i, 1) && !cp::rises(i, 3) && !cp::rises(i, -1));
    CHECK(cp::stepsUse(i, 0) && !cp::stepsUse(i, 1) && !cp::stepsUse(i, 2) && !cp::stepsUse(i, -1));
    i.skills.push_back(skill("d", 0, 0, true));  // not learned yet: nothing to use (3.0.29-beta.59)
    CHECK(cp::usable(i, 0) && cp::usable(i, 1) && !cp::usable(i, 2) && !cp::usable(i, 3) && !cp::usable(i, -1));
}

// The controller: a homunculus' meal above its skills' rows; a mercenary has its usable rows alone
TEST(companion_controllers_place) {
    cp::Info h;
    CHECK_EQ(cp::rowFrom(h, -1, +1), -1);  // no skill: the meal
    h.skills = {skill("a", 1, 1), skill("b", 1, 1)};
    CHECK_EQ(cp::rowFrom(h, -1, +1), 0);
    CHECK_EQ(cp::rowFrom(h, 1, +1), 1);
    CHECK_EQ(cp::rowFrom(h, 0, -1), -1);
    CHECK_EQ(cp::rowFrom(h, 5, 0), 1);  // fewer rows than before

    cp::Info m;
    m.who = Who::Merc;
    CHECK_EQ(cp::rowFrom(m, -1, 0), -1);
    m.skills = {skill("a", 1, 1, false, false), skill("b", 1, 1), skill("c", 1, 1, false, false), skill("d", 1, 1)};
    CHECK_EQ(cp::rowFrom(m, -1, 0), 1);   // the first usable
    CHECK_EQ(cp::rowFrom(m, -1, -1), 1);  // whichever way
    CHECK_EQ(cp::rowFrom(m, 1, +1), 3);   // over the one it cannot use
    CHECK_EQ(cp::rowFrom(m, 3, +1), 3);
    CHECK_EQ(cp::rowFrom(m, 3, -1), 1);
    CHECK_EQ(cp::rowFrom(m, 1, -1), 1);
    CHECK_EQ(cp::rowFrom(m, 9, +1), 1);
}

// Everything the window shows is in its keys: what is not counted would stay on the screen as it was
TEST(companion_keys_count_all) {
    const cp::Info was = [] {
        cp::Info i;
        i.skills = {skill("a", 3, 2)};
        return i;
    }();
    const auto differs = [&](void (*change)(cp::Info&)) {
        cp::Info i = was;
        change(i);
        return cp::keyOf(i) != cp::keyOf(was);
    };
    CHECK(differs([](cp::Info& i) { i.who = Who::Merc; }));
    CHECK(differs([](cp::Info& i) { i.name = "Lif"; }));
    CHECK(differs([](cp::Info& i) { i.level = 2; }));
    CHECK(differs([](cp::Info& i) { i.hp = 1; }));
    CHECK(differs([](cp::Info& i) { i.maxHp = 1; }));
    CHECK(differs([](cp::Info& i) { i.sp = 1; }));
    CHECK(differs([](cp::Info& i) { i.maxSp = 1; }));
    CHECK(differs([](cp::Info& i) { i.stats[6] = 1; }));
    CHECK(differs([](cp::Info& i) { i.delay = 1; }));
    CHECK(differs([](cp::Info& i) { i.exp = 1; }));
    CHECK(differs([](cp::Info& i) { i.maxExp = 1; }));
    CHECK(differs([](cp::Info& i) { i.hunger = 1; }));
    CHECK(differs([](cp::Info& i) { i.intimacy = 1; }));
    CHECK(differs([](cp::Info& i) { i.points = 1; }));
    CHECK(differs([](cp::Info& i) { i.kind = cp::Kind::Archer; }));
    CHECK(differs([](cp::Info& i) { i.ends = "1.01"; }));
    CHECK(differs([](cp::Info& i) { i.loyalty = 1; }));
    CHECK(differs([](cp::Info& i) { i.summons = 1; }));
    CHECK(differs([](cp::Info& i) { i.kills = 1; }));
    CHECK(differs([](cp::Info& i) { i.skills.clear(); }));
    CHECK(differs([](cp::Info& i) { i.skills[0].name = "b"; }));
    CHECK(differs([](cp::Info& i) { i.skills[0].level = 4; }));
    CHECK(differs([](cp::Info& i) { i.skills[0].use = 1; }));
    CHECK(differs([](cp::Info& i) { i.skills[0].up = true; }));
    CHECK(differs([](cp::Info& i) { i.skills[0].usable = false; }));
    const cp::Show now;
    const auto looks = [&](void (*change)(cp::Show&)) {
        cp::Show s = now;
        change(s);
        return cp::keyOf(s) != cp::keyOf(now);
    };
    CHECK(looks([](cp::Show& s) { s.over = {Part::Plus, 1}; }));
    CHECK(looks([](cp::Show& s) { s.over.index = 1; }));
    CHECK(looks([](cp::Show& s) { s.pad = true; }));
    CHECK(looks([](cp::Show& s) { s.sony = true; }));
    CHECK(looks([](cp::Show& s) { s.keys = true; }));
    CHECK(looks([](cp::Show& s) { s.row = 0; }));
}

// 3.0.29-beta.58: a window whose document lays out everything - the first part there, its ground, nothing past it
TEST(window_spots_first_there) {
    cp::Layout L;
    L.glass = {0, 0, 100, 100};
    L.spots = {{{Part::Plus, 2}, {10, 10, 10, 10}}, {{Part::Skill, 2}, {0, 0, 50, 30}}};
    const cp::Hit ground{Part::Body, -1};
    CHECK((panel::hitAt(L, 12, 12, ground) == cp::Hit{Part::Plus, 2}));
    CHECK((panel::hitAt(L, 30, 12, ground) == cp::Hit{Part::Skill, 2}));
    CHECK((panel::hitAt(L, 90, 90, ground) == ground));
    CHECK((panel::hitAt(L, 100, 50, ground) == cp::Hit{}));
    CHECK_EQ(panel::spotOf(L, cp::Hit{Part::Skill, 2}).w, 50.0f);
    CHECK_EQ(panel::spotOf(L, cp::Hit{Part::Skill, 1}).w, 0.0f);
}
