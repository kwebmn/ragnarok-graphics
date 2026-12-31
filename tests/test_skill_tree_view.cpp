// 3.0.11-beta.224 (the skills concept, stage 2: «Дерево»): a tab of «Навички» as a tree (core/skill_tree_view) -
// columns by the depth of the requirements on the tab, links
// with the levels they need; what the path to a closed skill costs; its scrolling, and where the controller goes in it
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/skill_plan.hpp"
#include "core/skill_tree.hpp"
#include "core/skill_tree_view.hpp"
#include "core/skill_window.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

skillwin::Skill skill(int id, const char* name, int level, int most, std::vector<std::pair<int, int>> req = {}) {
    skillwin::Skill k;
    k.id = id;
    k.name = name;
    k.level = level;
    k.use = level;
    k.most = most;
    k.req = std::move(req);
    k.up = level < most;
    if (level == 0 && !k.req.empty()) k.lock = skillwin::Lock::Needs;
    return k;
}

// A Knight: Swordsman's Two-Handed 10, Bash 10, Magnum Break 3; Knight's own - Spear Mastery 1, Pierce (Spear Mastery
// 1), Spear Stab (Pierce 5), Twohand Quicken 10 (Two-Handed 1), Bowling Bash (Bash 10, Magnum 3, Two-Handed 5,
// Twohand Quicken 10)
skillwin::Data knight() {
    skillwin::Data d;
    d.points = 4;
    d.tabs.push_back({"Swordsman",
                      {skill(3, "Two-Handed Sword Mastery", 10, 10), skill(5, "Bash", 10, 10),
                       skill(7, "Magnum Break", 3, 10, {{5, 5}})}});
    skillwin::Skill pierce = skill(56, "Pierce", 0, 10, {{55, 1}});
    pierce.lock = skillwin::Lock::None;  // sent: open
    d.tabs.push_back({"Knight",
                      {skill(55, "Spear Mastery", 1, 10), pierce, skill(58, "Spear Stab", 0, 10, {{56, 5}}),
                       skill(60, "Twohand Quicken", 10, 10, {{3, 1}}),
                       skill(62, "Bowling Bash", 0, 10, {{5, 10}, {7, 3}, {3, 5}, {60, 10}})}});
    d.tabs[1].skills[4].lock = skillwin::Lock::None;  // all its requirements met: sent
    return d;
}

// A tab of a chain of nine, wider than the view, one row high
skillwin::Data chain() {
    skillwin::Data d;
    d.points = 1;
    skillwin::Tab tab{"Monk", {}};
    tab.skills.push_back(skill(1000, "First", 1, 10));
    for (int i = 1; i < 9; ++i) tab.skills.push_back(skill(1000 + i, "Next", 0, 5, {{1000 + i - 1, 1}}));
    d.tabs.push_back(tab);
    return d;
}

// The window's layout as the document places it: the view at (20, 100), its nodes scrolled in it, its bars around
skillwin::Layout placed(const skillwin::Data& d, const skillwin::Show& sh) {
    skillwin::Layout L = skillwin::layout(1, d, sh);
    L.w = 1000, L.h = 520, L.glass = {0, 0, 1000, 520}, L.title = {0, 0, 1000, 46};
    L.view.x = 20, L.view.y = 100;
    L.scroll = {700, 102, 5, 354}, L.scrollH = {22, 462, 672, 5};
    for (const skilltreeview::Node& n : L.plan.nodes) {
        const panel::Box& b = n.box;
        const float x = L.view.x + b.x - L.scrollX, y = L.view.y + b.y - L.scrollY;
        const panel::Box plus{x + b.w - 12, y - 5, 18, 18};
        L.cells.push_back({n.index, {x, y, b.w, b.h}, {x + 3, y + 4, 32, 32}, plus, {}, {}, {}});
    }
    return L;
}

}  // namespace

TEST(skill_tree_view_columns_and_links) {
    const skillwin::Data d = knight();
    const skilltreeview::Plan p = skilltreeview::arrange(d, 1, 1.0f);
    CHECK(p.nodes.size() == 5);
    const auto col = [&](int index) { return p.nodes[size_t(index)].col; };
    CHECK(col(0) == 0 && col(1) == 1 && col(2) == 2 && col(3) == 0 && col(4) == 1);  // Bowling Bash after Quicken
    CHECK(p.nodes[1].row == p.nodes[0].row && p.nodes[2].row == p.nodes[1].row);    // a chain on one row
    // 3.0.11-beta.229: the jobs before's requirements only in the side panel; links on the tab only
    int toBowling = 0;
    for (const skilltreeview::Link& l : p.links)
        if (l.to == 4) {
            ++toBowling;
            CHECK(l.from == 3 && l.met);  // Twohand Quicken 10
            const skilltreeview::Route r = skilltreeview::route(p, l, 1.0f);
            CHECK(r.n == 4 && r.x[0] == p.nodes[3].box.x + p.nodes[3].box.w && r.x[3] == p.nodes[4].box.x);
            CHECK(r.x[1] > r.x[0] && r.x[1] < r.x[3] && r.x[1] == r.x[2]);  // down the gutter between the columns
        }
    CHECK(toBowling == 1);
    CHECK(p.w > p.nodes[2].box.x + p.nodes[2].box.w);
    // twice the scale: twice the boxes
    const skilltreeview::Plan big = skilltreeview::arrange(d, 1, 2.0f);
    CHECK(std::abs(big.nodes[2].box.x - 2 * p.nodes[2].box.x) < 0.01f);
}

TEST(skill_tree_view_the_path_and_the_chain) {
    const skillwin::Data d = knight();
    CHECK_EQ(skilltreeview::levelOf(d, 60), 10);
    CHECK_EQ(skilltreeview::pathCost(d, 58), 6);   // Spear Stab: Pierce 0 -> 5, and itself 1
    CHECK_EQ(skilltreeview::pathCost(d, 62), 1);   // Bowling Bash: itself only
    CHECK_EQ(skilltreeview::pathCost(d, 55), 0);   // learned
    const std::set<int> c = skilltreeview::chain(d, 62);
    CHECK(c.count(5) && c.count(7) && c.count(3) && c.count(60) && !c.count(55));
}

TEST(skill_tree_view_scrolls_and_keeps_a_skill_in_sight) {
    const skillwin::Data d = chain();
    skillwin::Show sh;
    sh.tree = true, sh.focus = 8;
    skillwin::Layout L = placed(d, sh);
    CHECK(L.maxX > 0 && L.maxY == 0 && L.scrollX == 0);
    const skillwin::Hit first{skillwin::Part::Row, 0};
    CHECK(skillwin::hitTest(L, L.cells[0].box.x + 60, L.cells[0].box.y + 20) == first);
    CHECK(skillwin::inSight(sh, d, L) && sh.treeX > 0);
    L = placed(d, sh);
    const panel::Box& last = L.cells[8].box;
    CHECK(last.x + last.w <= L.view.x + L.view.w + 0.5f && !skillwin::inSight(sh, d, L));
    // the first one, scrolled out to the left: nothing there to press, though it lies on the window
    CHECK(L.cells[0].box.x + 60 < L.view.x);
    CHECK(skillwin::hitTest(L, L.view.x - 5, L.cells[0].box.y + 20).part == skillwin::Part::Body);
    CHECK_EQ(skillwin::iconBox(L, 8).w, 32.0f);
    CHECK_EQ(skillwin::iconBox(L, 9).w, 0.0f);  // no such skill
    skillwin::scrollTree(sh, L, -100000, 0);
    CHECK_EQ(sh.treeX, 0.0f);
    // 3.0.29-beta.56: moved twice between two frames - both moves count; kept past its end, it goes back from there
    skillwin::scrollTree(sh, L, 10, 0);
    skillwin::scrollTree(sh, L, 15, 0);
    CHECK_EQ(sh.treeX, 25.0f);
    sh.treeX = 100000;
    skillwin::scrollTree(sh, L, -5, 0);
    CHECK_EQ(sh.treeX, L.maxX - 5);
}

// 3.0.18-beta.224 (R-3ZE2X9 «у рога плагіазм не відображається, скіли виходять за рамку»: the Rogue's tree wider than
// its view, Plagiarism («Intimidate» by the client's names) in its sixth column, the wheel moving nothing): a tree with
// no room to scroll up and down scrolls sideways by the plain wheel; Shift still sideways, a tall one up and down
TEST(skill_tree_view_the_wheel_scrolls_sideways_when_it_cannot_go_down) {
    skillwin::Data d = chain();
    skillwin::Show sh;
    sh.tree = true;
    skillwin::wheel(sh, d, placed(d, sh), false, false);
    CHECK(sh.treeX > 0 && sh.treeY == 0);  // sideways: the hidden columns come in
    const float x = sh.treeX;
    skillwin::wheel(sh, d, placed(d, sh), true, true);  // Shift: sideways back
    CHECK(sh.treeX < x);
    for (int i = 0; i < 12; ++i) d.tabs[0].skills.push_back(skill(2000 + i, "Alone", 0, 5));  // a row each: tall
    sh.treeX = 0;
    CHECK(placed(d, sh).maxY > 0);
    skillwin::wheel(sh, d, placed(d, sh), false, false);
    CHECK(sh.treeX == 0 && sh.treeY > 0);
}

// 3.0.11-beta.225 (the skills concept, stage 3: «План»): levels planned without asking the server - a requirement
// counts by its planned level, taking a level off takes off what needed it, the points the plan leaves; «Застосувати»
// asks the raises the server lets now, one by one; the plan's buttons in the window
TEST(skill_plan_levels_points_and_requirements) {
    skillwin::Data d = knight();
    d.tabs[1].skills[2].lock = skillwin::Lock::Needs;  // Spear Stab: Pierce 5 needed
    CHECK(!skillplan::canPlan(d, d.tabs[1].skills[2]));
    for (int i = 0; i < 4; ++i) CHECK(skillplan::up(d, 56));  // Pierce 0 -> 4 of the 4 free points
    CHECK(!skillplan::up(d, 56) && skillplan::left(d) == 0 && skillplan::cost(d) == 4);
    d.points = 10;
    CHECK(skillplan::up(d, 56) && skillplan::planLevel(d, 56) == 5);
    CHECK(skillplan::up(d, 58) && skillplan::up(d, 58) && skillplan::cost(d) == 7);  // Spear Stab by the planned Pierce
    CHECK(skillplan::down(d, 56) && skillplan::planLevel(d, 58) == 0 && skillplan::cost(d) == 4);  // and it went
    CHECK(!skillplan::down(d, 58));
    skillwin::Skill quest;
    quest.id = 1001;
    quest.most = 1;
    quest.lock = skillwin::Lock::Quest;
    d.tabs[1].skills.push_back(quest);
    CHECK(!skillplan::up(d, 1001));
    // kept as targets, back onto the skills; a level learned since drops out of the plan
    const skillplan::Targets t = skillplan::taken(d);
    CHECK(t.size() == 1 && t.at(56) == 4);
    d.tabs[1].skills[1].target = 0;
    d.tabs[1].skills[1].level = 4;
    skillplan::put(d, t);
    CHECK(skillplan::extra(d.tabs[1].skills[1]) == 0 && skillplan::cost(d) == 0);
}

TEST(skill_plan_applies_what_the_server_lets_raise) {
    skillwin::Data d = knight();
    d.tabs[1].skills[2].lock = skillwin::Lock::Needs;
    CHECK(skillplan::up(d, 56) && skillplan::up(d, 62));
    CHECK_EQ(skillplan::nextToApply(d), 56);  // Pierce first (the server's order)
    d.tabs[1].skills[1].level = 1;            // learned
    CHECK_EQ(skillplan::nextToApply(d), 62);
    d.tabs[1].skills[4].up = false;  // the server does not let it
    CHECK_EQ(skillplan::nextToApply(d), -1);
    d.tabs[1].skills[4].up = true;
    d.points = 0;
    CHECK_EQ(skillplan::nextToApply(d), -1);
}

// «Застосувати»: a raise asked, the next once it is learned; a skill not learned in 1.5 s asked once more, then the
// plan stops at it
TEST(skill_plan_applies_a_raise_at_a_time) {
    using End = skillplan::Applying::End;
    skillwin::Data d = knight();
    skillwin::Skill &pierce = d.tabs[1].skills[1], &bowling = d.tabs[1].skills[4];
    CHECK(skillplan::up(d, 56) && skillplan::up(d, 56) && skillplan::up(d, 62));
    std::vector<int> asked;
    const auto ask = [&](int skill) { asked.push_back(skill); };
    skillplan::Applying applying;
    CHECK(applying.turn(d, 0, ask) == End::None && asked.empty());  // not begun
    applying.begin();
    CHECK(applying.turn(d, 100, ask) == End::None && asked == std::vector<int>({56}));
    CHECK(applying.turn(d, 900, ask) == End::None && asked.size() == 1);  // awaited
    pierce.level = 1, d.points = 3;
    applying.turn(d, 1000, ask);
    pierce.level = 2, d.points = 2;
    applying.turn(d, 1100, ask);
    CHECK(asked == std::vector<int>({56, 56, 62}));
    CHECK(applying.turn(d, 2599, ask) == End::None && asked.size() == 3);
    CHECK(applying.turn(d, 2600, ask) == End::None && asked.size() == 4);  // no answer: once more
    CHECK(applying.on() && applying.turn(d, 4100, ask) == End::NoAnswer);
    CHECK(!applying.on() && applying.skill() == 62 && applying.turn(d, 9000, ask) == End::None);
    applying.begin();
    bowling.level = 1, d.points = 1;  // learned after all
    CHECK(applying.turn(d, 9100, ask) == End::Done && asked.size() == 4);
    CHECK(skillplan::up(d, 56));
    pierce.up = false;  // the server's word: not now
    applying.begin();
    CHECK(applying.turn(d, 9200, ask) == End::NotYet && applying.skill() == 56 && asked.size() == 4);
}

TEST(skill_plan_kept_as_lines) {
    const skillplan::Targets t = {{56, 4}, {1001, 1}};
    CHECK_EQ(skillplan::textOf(t), std::string("56 4\n1001 1\n"));
    CHECK(skillplan::targetsOf("56 4\r\n1001 1\n") == t);
    CHECK(skillplan::targetsOf("56 4\n0 3\n7 -2\nwords 5\n1001 1").size() == 1);  // to the first line not of numbers
    CHECK(skillplan::targetsOf("").empty());
}

// 3.0.11-beta.226 (the skills concept, stage 4: «Наступна»): the jobs a character may change to next, and the tab of
// the next job's new skills - two jobs as buttons over it, one shown
TEST(skill_next_jobs_and_their_tab) {
    CHECK(skilltree::nextJobs(1, true) == std::vector<int>({7, 14}));      // Swordman: Knight, Crusader
    CHECK(skilltree::nextJobs(3, true) == std::vector<int>({11, 19}));     // a man: Hunter, Bard
    CHECK(skilltree::nextJobs(3, false) == std::vector<int>({11, 20}));    // a woman: Hunter, Dancer
    CHECK(skilltree::nextJobs(7, true) == std::vector<int>({4008}));       // Knight: Lord Knight
    CHECK(skilltree::nextJobs(4046, true) == std::vector<int>({4047, 4049}));
    CHECK(skilltree::nextJobs(0, true).empty() && skilltree::nextJobs(4008, true).empty());
    for (int j : {7, 14, 4008, 4047, 4049, 4030, 4043})  // every next job has its tree
        CHECK(!skilltree::skills(j).empty());
    skillwin::Data d = knight();
    skillwin::Tab next;
    next.name = "Наступна";
    next.choices = {"Knight", "Crusader"};
    next.chosen = 1;
    skillwin::Skill shield = skill(250, "Smite", 0, 5, {{3, 1}});
    shield.lock = skillwin::Lock::NextJob;
    next.skills.push_back(shield);
    d.tabs.push_back(next);
    CHECK(!skillwin::plusOn(d, shield, false) && skillplan::canPlan(d, shield));  // before the change: planned only
}

// 3.0.11-beta.227 (the skills concept, stage 5: the controller in «Дерево»): the D-pad goes to the nearest skill the
// way it points, staying put at the tree's edge
TEST(skill_tree_view_the_d_pad_goes_the_way_it_points) {
    const skillwin::Data d = knight();
    skillwin::Show sh;
    sh.tab = 1;
    sh.tree = true;
    const skillwin::Layout L = skillwin::layout(1, d, sh);
    // Spear Mastery (0) - Pierce (1) - Spear Stab (2) on one row; Twohand Quicken (3) under Spear Mastery, Bowling
    // Bash (4) right of it
    CHECK_EQ(skillwin::treeStep(L, 0, 1, 0), 1);
    CHECK_EQ(skillwin::treeStep(L, 1, 1, 0), 2);
    CHECK_EQ(skillwin::treeStep(L, 2, 1, 0), 2);  // the edge
    CHECK_EQ(skillwin::treeStep(L, 0, 0, 1), 3);
    CHECK_EQ(skillwin::treeStep(L, 3, 1, 0), 4);
    CHECK_EQ(skillwin::treeStep(L, 4, -1, 0), 3);
    CHECK_EQ(skillwin::treeStep(L, 3, 0, -1), 0);
}

// 3.0.11-beta.229 (R-EQDQWH: «дерево в котором невозможно разобраться»): a link past the next column runs along the
// gap over its skill's row, never under the skills between
TEST(skill_tree_view_a_far_link_runs_through_the_gaps) {
    skillwin::Data d;
    d.points = 1;
    skillwin::Tab tab{"Knight", {}};
    tab.skills.push_back(skill(63, "Peco Peco Ride", 1, 1));
    tab.skills.push_back(skill(55, "Spear Mastery", 1, 10));
    tab.skills.push_back(skill(56, "Pierce", 1, 10, {{55, 1}}));
    tab.skills.push_back(skill(58, "Spear Stab", 3, 10, {{56, 1}}));
    tab.skills.push_back(skill(57, "Brandish Spear", 0, 10, {{63, 1}, {58, 3}}));
    d.tabs.push_back(tab);
    const skilltreeview::Plan p = skilltreeview::arrange(d, 0, 1.0f);
    const skilltreeview::Node& ride = p.nodes[0];
    const skilltreeview::Node& brandish = p.nodes[4];
    CHECK(brandish.col == 3 && ride.col == 0);
    for (const skilltreeview::Link& l : p.links) {
        if (l.from != 0 || l.to != 4) continue;
        const skilltreeview::Route r = skilltreeview::route(p, l, 1.0f);
        CHECK(r.n == 6 && r.y[2] == r.y[3] && r.y[2] < brandish.box.y && r.y[2] > brandish.box.y - 10);
        for (const skilltreeview::Node& n : p.nodes)  // the lane along the gap crosses no skill
            CHECK(!(r.y[2] > n.box.y && r.y[2] < n.box.y + n.box.h && n.box.x < r.x[3] && n.box.x + n.box.w > r.x[2]));
    }
}

// 3.0.11-beta.245 (R-YCYYXU: «скрол не крутится внизу»): the tree's scroll bars taken by the mouse
TEST(skill_tree_view_scroll_bars_by_the_mouse) {
    const skillwin::Data d = chain();
    skillwin::Show sh;
    sh.tree = true;
    const skillwin::Layout L = placed(d, sh);
    CHECK(skillwin::hitTest(L, L.scrollH.x + L.scrollH.w / 2, L.scrollH.y + 1).part == skillwin::Part::BarH);
    CHECK(skillwin::hitTest(L, L.scroll.x + 1, L.scroll.y + 5).part == skillwin::Part::BarV);
    skillwin::barTo(sh, d, L, true, L.scrollH.x + L.scrollH.w, L.scrollH.y);  // the far end: all the way
    CHECK(std::abs(sh.treeX - L.maxX) < 0.5f);
    skillwin::barTo(sh, d, L, true, L.scrollH.x, L.scrollH.y);
    CHECK_EQ(sh.treeX, 0.0f);
    skillwin::barTo(sh, d, L, false, L.scroll.x, L.scroll.y + L.scroll.h);  // one row high: nowhere to go
    CHECK_EQ(sh.treeY, 0.0f);
    const scrollbar::Thumb thumb = skillwin::thumbOf(L, d, true);
    CHECK(thumb.at == 0 && std::abs(thumb.size - L.view.w / L.plan.w) < 1e-4f);
    CHECK_EQ(skillwin::thumbOf(L, d, false).size, 0.0f);
}
