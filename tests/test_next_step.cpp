#include "core/next_step.hpp"

#include "core/reference_index.hpp"
#include "core/reference_route.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::nextstep;
using settings::Text;

namespace {

Now fresh() {  // as the server makes one: the knife and the cotton shirt worn
    Now n;
    n.map = "new_zone01";
    n.x = 53, n.y = 111;
    n.worn = {2, 3};
    return n;
}

Card of(const Kept& k, const Now& n, const std::string& field = "", bool met = false) { return card(k, n, field, met); }

}  // namespace

TEST(next_step_the_way_outlives_a_change_of_map) {
    const Goal castle{"new_zone02", -1, -1}, bridge{"new_zone01", 148, 112}, none{};
    // the map is another already, the character looked at stands on the one before: neither lost nor led anew
    CHECK(wayTurn(bridge, bridge, "new_zone01", "izlude", false) == WayTurn::Wait);
    CHECK(wayTurn(castle, bridge, "new_zone01", "new_zone02", true) == WayTurn::Wait);
    CHECK(wayTurn(bridge, bridge, "new_zone01", "", false) == WayTurn::Wait);  // between two maps
    CHECK(wayTurn(bridge, none, "new_zone01", "new_zone01", false) == WayTurn::Make);
    CHECK(wayTurn(castle, bridge, "new_zone02", "new_zone02", true) == WayTurn::Make);
    CHECK(wayTurn(bridge, bridge, "new_zone01", "new_zone01", true) == WayTurn::Keep);
    CHECK(wayTurn(bridge, bridge, "new_zone01", "new_zone01", false) == WayTurn::Lost);  // the player took it away
}

TEST(next_step_asks_a_novice_below_ten_once_a_computer) {
    File f;
    Now n = fresh();
    CHECK(asks(f, n));
    n.baseLevel = 10;
    CHECK(!asks(f, n));  // an old one's Novice is no newcomer
    n.baseLevel = 5, n.job = 3;
    CHECK(!asks(f, n));
    f.asked = true;
    CHECK(!asks(f, fresh()));
}

TEST(next_step_leads_whom_it_led_and_no_old_character) {
    Now n = fresh();
    CHECK(leads(nullptr, n));
    n.baseLevel = 30;
    CHECK(!leads(nullptr, n));
    Kept k;
    CHECK(leads(&k, n));  // led from the start, grown past ten with no profession yet
    n.job = 3;
    CHECK(leads(&k, n));  // where to level now
    CHECK(!leads(nullptr, n));
    k.finished = true;
    CHECK(!leads(&k, n));
}

TEST(next_step_goes_from_the_bridge_to_the_guild) {
    Now n = fresh();
    Kept k = begin(n);
    CHECK(current(k, n) == Step::Enter);
    n.map = "new_zone02", n.x = 100, n.y = 9;
    CHECK(current(k, n) == Step::Fight);
    // the lessons' experience is no monster
    Now after = n;
    after.baseExp = 155, after.baseLevel = 4;
    CHECK(!observe(k, n, after));
    n = after;
    CHECK(current(k, n) == Step::Fight);
    // the helper's gift in the bag, the field
    after.map = "new_zone03", after.wearable = 2;
    observe(k, n, after);
    n = after;
    CHECK(current(k, n) == Step::Fight);
    after.baseExp += 3;
    CHECK(observe(k, n, after));
    n = after;
    CHECK(k.fought);
    CHECK(current(k, n) == Step::Wear);
    after.worn = {2, 3, 5}, after.wearable = 1;
    CHECK(observe(k, n, after));
    n = after;
    CHECK(current(k, n) == Step::JobLevel);  // no points yet
    after.baseLevel = 5, after.baseExp = 0, after.statusPoints = 6;
    observe(k, n, after);
    n = after;
    CHECK(current(k, n) == Step::Points);
    after.statusPoints = 4;
    CHECK(observe(k, n, after));
    n = after;
    CHECK(current(k, n) == Step::JobLevel);  // some kept: no nagging
    after.jobLevel = 2, after.skillPoints = 1;
    observe(k, n, after);
    n = after;
    CHECK(current(k, n) == Step::Basic);
    after.skillPoints = 0, after.basicSkill = 1;
    CHECK(observe(k, n, after));
    n = after;
    CHECK(current(k, n) == Step::JobLevel);
    after.jobLevel = 10, after.skillPoints = 0, after.basicSkill = 9;
    observe(k, n, after);
    n = after;
    CHECK(current(k, n) == Step::Choose);
    k.chosen = 2;
    CHECK(current(k, n) == Step::Guild);
    after.job = 3;
    observe(k, n, after);
    n = after;
    CHECK(current(k, n) == Step::Level);
    k.finished = true;
    CHECK(current(k, n) == Step::None);
}

TEST(next_step_comes_back_to_points_that_pile_up) {
    Now n = fresh();
    n.map = "prontera", n.baseLevel = 6;
    Kept k = begin(n);
    k.wore = k.spent = k.learnt = true;
    CHECK(k.fought);  // level 6 met for the first time
    n.statusPoints = 9, n.skillPoints = 2;
    CHECK(current(k, n) == Step::JobLevel);
    n.statusPoints = 10;
    CHECK(current(k, n) == Step::Points);
    n.statusPoints = 0, n.skillPoints = 3;
    CHECK(current(k, n) == Step::Basic);
    // the guild takes no one below Basic Skill 9: the last points at job 10 count each
    n.jobLevel = 10, n.skillPoints = 1, n.basicSkill = 8;
    CHECK(current(k, n) == Step::Basic);
    n.skillPoints = 0, n.basicSkill = 9;
    CHECK(current(k, n) == Step::Choose);
}

TEST(next_step_another_character_is_not_compared) {
    // a change of map or of nothing but the place keeps nothing
    Now a = fresh(), b = a;
    b.x = 60;
    Kept k = begin(a);
    CHECK(!observe(k, a, b));
    CHECK(!k.fought && !k.wore && !k.spent && !k.learnt);
    b = a;
    b.map = "prontera", b.baseExp = 50;  // the experience came with the map: a talk's, not a monster's
    CHECK(!observe(k, a, b));
}

// 3.0.29-beta.55: the gear worn is told from now on (it was looked for in the bag, where the game keeps none: the step
// ended by nothing the player put on). A swap counts, the login's list coming in and a thing taken off do not
TEST(next_step_a_thing_put_on_is_seen) {
    const Now worn = fresh();
    const auto after = [&worn](std::vector<int> now, std::vector<int> before) {
        Now a = worn, b = worn;
        a.worn = std::move(before), b.worn = std::move(now);
        Kept k = begin(a);
        const bool told = observe(k, a, b);
        CHECK_EQ(told, k.wore);
        return k.wore;
    };
    CHECK(after({2, 3, 7}, {2, 3}));
    CHECK(after({7, 3}, {2, 3}));   // the gift in the knife's place, the knife back in the bag
    CHECK(!after({2, 3}, {2, 3}));
    CHECK(!after({3}, {2, 3}));     // taken off
    CHECK(!after({2, 3}, {}));      // the list just come at the login, no more than a new one wears
    CHECK(!after({}, {2, 3}));
    Now dressed = worn;             // met for the first time with more on than a new one has
    dressed.worn = {2, 3, 7};
    CHECK(begin(dressed).wore && !begin(worn).wore);
    Now naked = worn;               // ... or met before the login's list came
    naked.worn.clear();
    Kept k = begin(naked);
    CHECK(!k.wore && observe(k, naked, dressed) && k.wore);
}

TEST(next_step_the_card_leads_through_the_training) {
    Kept k;
    Now n = fresh();
    Card c = of(k, n);
    CHECK(c.step == Step::Enter && c.act == Act::Way);
    CHECK(c.goal.map == "new_zone01" && c.goal.x == 148 && c.goal.y == 112);
    n.map = "new_zone02", n.x = 100, n.y = 9;
    c = of(k, n);
    CHECK(c.step == Step::Fight && c.title == Text::NextTrainTitle && c.body == Text::NextTrainBody);
    CHECK(c.goal.x == 100 && c.goal.y == 29);
    n.x = 100, n.y = 70;
    c = of(k, n);
    CHECK(c.body == Text::NextLessonBody && c.goal.x == 99 && c.goal.y == 105);
    n.x = 28, n.y = 178;
    c = of(k, n);
    CHECK(c.body == Text::NextPracticeBody && c.goal.x == 17 && c.goal.y == 182);
    c = of(k, n, "", true);
    CHECK(c.body == Text::NextFieldBody && c.goal.x == 38 && c.goal.y == 182);
    n.map = "new_zone03", n.x = 96, n.y = 21;
    c = of(k, n);
    CHECK(c.title == Text::NextFightTitle && c.act == Act::None);  // they walk about here
    n.map = "prt_fild08";
    c = of(k, n, "prt_fild08");
    CHECK(c.act == Act::None);
    n.map = "prontera";
    c = of(k, n, "prt_fild08");
    CHECK(c.act == Act::Way && c.goal.map == "prt_fild08" && c.goal.x < 0);
    c = of(k, n);
    CHECK(c.act == Act::None && c.goal.map.empty());  // no pack: no button that does nothing
}

TEST(next_step_the_card_leads_out_of_the_training) {
    Kept k;
    k.fought = k.wore = true;
    k.chosen = 2;
    Now n = fresh();
    n.jobLevel = 10, n.basicSkill = 9;
    n.map = "new_zone03";
    Card c = of(k, n);
    CHECK(c.step == Step::Guild && c.body == Text::NextOutKeyman);
    CHECK(c.goal.x == 96 && c.goal.y == 174);
    n.map = "new_zone04";
    c = of(k, n);
    CHECK(c.body == Text::NextOutFinal && c.goal.x == 100 && c.goal.y == 29);
    n.map = "new_zone02", n.x = 100, n.y = 9;
    c = of(k, n);
    CHECK(c.body == Text::NextOutReception && c.goal.y == 29);
    n.x = 28, n.y = 178;
    CHECK(of(k, n, "", true).body == Text::NextFieldBody);
    n.map = "prontera";
    c = of(k, n);
    CHECK(c.title == kGuilds[2].talk && c.goal.map == "payon_in02" && c.goal.x < 0);
    n.map = "payon_in02";
    c = of(k, n);
    CHECK(c.goal.x == 64 && c.goal.y == 71);
}

TEST(next_step_the_other_cards) {
    Kept k;
    k.fought = true;
    Now n = fresh();
    n.map = "new_zone03";
    n.wearable = 1;
    CHECK(of(k, n).act == Act::Bag);
    k.wore = true;
    n.statusPoints = 6;
    Card c = of(k, n);
    CHECK(c.act == Act::Stats && c.titleArg == "6");
    n.statusPoints = 0, n.skillPoints = 1;
    CHECK(of(k, n).act == Act::Skills);
    n.skillPoints = 0, n.jobLevel = 6;
    c = of(k, n);
    CHECK(c.step == Step::JobLevel && c.bodyArg == "6" && c.act == Act::None);
    CHECK(c.done[0] && c.done[1] && c.done[2] && !c.done[5]);
    n.jobLevel = 10, n.basicSkill = 9;
    CHECK(of(k, n).act == Act::Choose);
    n.job = 5;
    k.chosen = 2;  // another guild took them: done all the same
    c = of(k, n, "gef_fild07");
    CHECK(c.step == Step::Level && c.goal.map == "gef_fild07" && c.act == Act::Way);
    for (const bool d : c.done) CHECK(d);
}

TEST(next_step_the_file_keeps_each_character) {
    File f;
    f.asked = true;
    Kept k;
    k.fought = k.spent = true;
    k.chosen = 4;
    f.chars[keyOf("\xC0 b")] = k;
    CHECK_EQ(keyOf("\xC0 b"), std::string("c02062"));
    const File g = parse(text(f));
    CHECK(g.asked && g.chars.size() == 1);
    const Kept& r = g.chars.at("c02062");
    CHECK(r.fought && !r.wore && r.spent && !r.learnt && !r.finished && r.chosen == 4);
    // a spoilt file: what can be read
    const File bad = parse("asked 1\r\nchar\nchar zz 1 0 0 0 0 99\nnonsense\nchar 41 1 0 0 0 0 99\r\n");
    CHECK(bad.asked && bad.chars.size() == 1 && bad.chars.at("41").chosen == -1);
}

TEST(next_step_a_thing_no_novice_wears_holds_nothing_back) {
    Now n = fresh();
    n.map = "new_zone03", n.wearable = 1, n.baseLevel = 4;
    Kept k;
    k.fought = true;
    CHECK(current(k, n) == Step::Wear);
    n.statusPoints = 6;
    CHECK(current(k, n) == Step::Points);
    n.statusPoints = 0, n.skillPoints = 1;
    CHECK(current(k, n) == Step::Basic);
    n.skillPoints = 0;
    CHECK(current(k, n) == Step::Wear);
    n.baseLevel = 7;
    CHECK(current(k, n) == Step::JobLevel);
}

TEST(next_step_pays_for_a_much_shorter_way_alone) {
    refindex::Index ix;
    const auto way = [&](const std::string& a, const std::string& b, int price) {
        refindex::Move m;
        m.x = m.y = 1, m.dx = m.dy = 1, m.to = b, m.price = price, m.paid = price >= 0;
        if (price >= 0) m.how = refindex::How::Kafra;
        ix.maps[a].moves.push_back(m);
        ix.maps[b];
    };
    way("a", "b", -1), way("b", "c", -1), way("c", "d", -1), way("d", "e", -1);
    way("a", "e", 500), way("a", "c", 100);
    ix.graph = refroute::prepare(ix);
    CHECK(!onFoot(ix, "a", 1, 1, "e", 500));  // four moves or one
    CHECK(onFoot(ix, "a", 1, 1, "e", 499));   // not enough for it
    CHECK(onFoot(ix, "a", 1, 1, "c", 900));   // two moves or one: not worth it
    CHECK(onFoot(ix, "a", 1, 1, "nowhere", 900));
}

TEST(next_step_a_field_that_fits_the_level) {
    refindex::Index ix;
    const auto mob = [&](int id, int lv, bool boss = false) {
        ix.mobs[id].lv = lv, ix.mobs[id].boss = boss, ix.mobs[id].name = "m";
    };
    mob(1, 2), mob(2, 9), mob(3, 60), mob(4, 10, true);
    const auto spawn = [&](const std::string& map, int id, int count) {
        refindex::MobOnMap m;
        m.id = id, m.count = count;
        ix.maps[map].mobs.push_back(m);
    };
    const auto way = [&](const std::string& a, const std::string& b) {
        refindex::Move m;
        m.x = m.y = 1, m.dx = m.dy = 1, m.to = b;
        ix.maps[a].moves.push_back(m);
    };
    ix.maps["town"].flags = {"nightenabled", "nopenalty"};
    ix.maps["easy"].flags = {"nightenabled", "nomemo"};
    spawn("town", 1, 500);
    way("town", "easy"), way("easy", "fit"), way("easy", "mixed"), way("easy", "bossy");
    spawn("easy", 1, 80);
    spawn("fit", 2, 60);
    spawn("mixed", 2, 200), spawn("mixed", 3, 20);
    spawn("bossy", 2, 200), spawn("bossy", 4, 1);
    spawn("nowhere", 2, 900);  // no way to it
    ix.graph = refroute::prepare(ix);
    CHECK_EQ(field(ix, "town", 1, 1, 1), std::string("easy"));
    CHECK_EQ(field(ix, "town", 1, 1, 9), std::string("fit"));
    CHECK_EQ(field(ix, "fit", 1, 1, 9), std::string("fit"));  // there already
    CHECK_EQ(field(refindex::Index{}, "town", 1, 1, 9), std::string());
}
