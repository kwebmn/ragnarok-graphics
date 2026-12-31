// «Навички» without its document (core/skill_window): what a skill's line says, what may be done with it, the list as
// tall as it is, its scrolling, the facts for a skill's card, the controller's hints
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/skill_plan.hpp"
#include "core/skill_window.hpp"
#include "test.hpp"

using namespace uagfx;
using skillwin::Part;

namespace {

skillwin::Texts texts() {
    skillwin::Texts t;
    t.points = "Вільних очок: {1}";
    t.passive = "Пасивна";
    t.enemy = "На ворога";
    t.ground = "На землю";
    t.sp = "SP {1}";
    t.range = "дальність {1}";
    t.needs = "Потрібно: {1}";
    t.unlearned = "Не вивчено";
    t.quest = "Квест — очками не вчиться";
    t.wedding = "Лише для подружжя";
    t.soulLink = "Лише під Soul Link";
    t.earlier = "Спершу витратьте очки {1}";
    t.afterChange = "Після зміни професії";
    t.use = "Застосувати";
    t.raise = "+1 рівень";
    t.lower = "−1 рівень";
    t.assign = "Взяти";
    t.close = "Закрити";
    t.apply = "Застосувати план";
    t.applying = "Застосовується…";
    t.planned = "у плані: {1}";
    t.levelOf = "Рівень {1} з {2}";
    t.needsHead = "Потрібно";
    t.unlocks = "Відкриває";
    t.spByLevel = "SP за рівнями";
    return t;
}

skillwin::Skill skill(int id, const char* name, int type, int level, int most, bool up, int range = 1) {
    skillwin::Skill k;
    k.id = id;
    k.name = name;
    k.type = type;
    k.level = k.use = level;
    k.most = most;
    k.up = up;
    k.sp = type ? 15 : 0;
    k.range = range;
    return k;
}

skillwin::Tab tabOf(const char* name, int skills) {
    skillwin::Tab t{name, {}};
    for (int i = 0; i < skills; ++i) t.skills.push_back(skill(200 + i, "A skill", 1, 1, 10, true));
    return t;
}

skillwin::Data knight() {
    skillwin::Data d;
    d.points = 1;
    d.tabs.push_back({"Novice", {skill(1, "Basic Skill", 0, 9, 9, false), skill(142, "First Aid", 4, 1, 1, false)}});
    skillwin::Skill magnum = skill(7, "Magnum Break", 2, 0, 10, false);
    magnum.needs = "Bash 5";
    magnum.req = {{5, 5}, {6, 6}};  // Bash 5 (at 10: met), Provoke 6 (at 5: not)
    d.tabs.push_back(
        {"Swordman", {skill(5, "Bash", 1, 10, 10, false), skill(6, "Provoke", 1, 5, 10, true, 9), magnum}});
    d.tabs.push_back(tabOf("Knight", 12));
    return d;
}

std::string hints(const skillwin::Data& d, const skillwin::Show& sh) {  // «A words · Y words»
    static const skillwin::Texts t = texts();
    std::string out;
    for (const skillwin::PadHint& h : skillwin::padHints(d, sh, t)) {
        const char* names[] = {"A", "B", "X", "Y"};
        out += out.empty() ? "" : " | ";
        out += (h.button == padglyph::Button::Start ? "Start" : names[int(h.button)]) + std::string(" ") + *h.words;
    }
    return out;
}

}  // namespace

TEST(skill_window_info_lines) {
    const skillwin::Texts t = texts();
    const skillwin::Data d = knight();
    CHECK_EQ(skillwin::info(d.tabs[0].skills[0], t), t.passive);
    CHECK_EQ(skillwin::info(d.tabs[1].skills[0], t), std::string("На ворога \xC2\xB7 SP 15"));
    CHECK_EQ(skillwin::info(d.tabs[1].skills[1], t),
             std::string("На ворога \xC2\xB7 SP 15 \xC2\xB7 дальність 9"));
    CHECK_EQ(skillwin::info(d.tabs[1].skills[2], t), std::string("Потрібно: Bash 5"));
    CHECK_EQ(skillwin::info(skill(8, "Endure", 4, 0, 10, false), t), t.unlearned);
}

// 3.0.11-beta.223 (the skills concept, stage 1: «Ще закриті»): why each is closed, and never a «+»
TEST(skill_window_closed_skills) {
    using skillwin::Lock;
    const skillwin::Texts t = texts();
    skillwin::Skill k = skill(62, "Bowling Bash", 1, 0, 10, true);
    k.needs = "Twohand Quicken 10", k.lockJob = "Swordsman";
    const std::pair<Lock, std::string> why[] = {{Lock::Needs, "Потрібно: Twohand Quicken 10"},
                                                {Lock::Quest, t.quest},
                                                {Lock::Wedding, t.wedding},
                                                {Lock::SoulLink, t.soulLink},
                                                {Lock::Earlier, "Спершу витратьте очки Swordsman"},
                                                {Lock::NextJob, t.afterChange}};
    for (const auto& [lock, words] : why) {
        k.lock = lock;
        CHECK_EQ(skillwin::info(k, t), words);
        CHECK(!skillwin::canRaise(k, 5));
    }
}

TEST(skill_window_raise_and_use) {
    const skillwin::Data d = knight();
    const skillwin::Skill &bash = d.tabs[1].skills[0], &provoke = d.tabs[1].skills[1], &basic = d.tabs[0].skills[0];
    CHECK(skillwin::canRaise(provoke, 1) && !skillwin::canRaise(provoke, 0));  // a free point, the server lets
    CHECK(!skillwin::canRaise(bash, 1));                                     // the server does not
    CHECK(skillwin::usable(bash) && !skillwin::usable(basic) && !skillwin::usable(d.tabs[1].skills[2]));
    CHECK(skillwin::skillAt(d, 1, 2) == &d.tabs[1].skills[2]);
    CHECK(skillwin::skillAt(d, 1, 3) == nullptr && skillwin::skillAt(d, 1, -1) == nullptr);
    CHECK(skillwin::skillAt({}, 0, 0) == nullptr && skillwin::tabOf({}, 0) == nullptr);
    CHECK(skillwin::tabOf(d, 9) == &d.tabs[2]);  // a tab gone since: the last one
}

TEST(skill_window_level_and_points_with_a_plan) {
    skillwin::Data d = knight();
    const skillwin::Texts t = texts();
    d.points = 4;
    CHECK_EQ(skillwin::levelText(d.tabs[1].skills[1]), std::string("5/10"));
    CHECK_EQ(skillwin::pointsText(d, t), std::string("Вільних очок: 4"));
    CHECK(skillwin::plannedText(d, t).empty());
    d.tabs[1].skills[1].target = 7;  // two levels more
    CHECK_EQ(skillwin::levelText(d.tabs[1].skills[1]), std::string("7/10"));
    CHECK_EQ(skillwin::pointsText(d, t), std::string("Вільних очок: 2"));
    CHECK_EQ(skillwin::plannedText(d, t), std::string("у плані: 2"));
}

// 3.0.24-beta.50 (the audit 28.11, item 3: a novice's two skills in a list eight rows tall): the list as tall as its
// biggest tab - every tab the same height, no jump between them; .52: its corner's rows the most, no empty ones
TEST(skill_window_list_as_tall_as_its_biggest_tab) {
    using skillwin::kLeastRows;
    skillwin::Data d;
    const auto shown = [&d](int rows, int tab, bool tree = false) {
        skillwin::Show sh;
        sh.rows = rows, sh.tab = tab, sh.tree = tree;
        return skillwin::layout(1, d, sh).shown;
    };
    d.tabs = {tabOf("Novice", 2)};
    CHECK_EQ(shown(8, 0), kLeastRows);
    CHECK_EQ(shown(8, 0, true), skillwin::kRows);  // the tree keeps its eight
    d.tabs.push_back(tabOf("Acolyte", 6));
    CHECK(shown(8, 0) == 6 && shown(8, 1) == 6 && shown(12, 1) == 6);
    d.tabs.push_back(tabOf("Priest", 12));
    CHECK(shown(8, 0) == 8 && shown(12, 0) == 12 && shown(5, 2) == 5 && shown(1, 2) == kLeastRows);
    CHECK_EQ(skillwin::rowStep(1.5f), 69.0f);  // a row's height: the corner's step
}

TEST(skill_window_scrolls_its_list) {
    skillwin::Data d = knight();
    skillwin::Show sh;
    sh.tab = 2;  // twelve, eight seen
    const auto first = [&] { return skillwin::layout(1, d, sh).first; };
    CHECK_EQ(first(), 0);
    sh.scroll = 10;  // past the end: the last eight
    CHECK_EQ(first(), 4);
    sh.scroll = 0;
    skillwin::wheel(sh, d, skillwin::layout(1, d, sh), false, false);
    CHECK_EQ(sh.scroll, 3);
    skillwin::wheel(sh, d, skillwin::layout(1, d, sh), false, false);
    CHECK_EQ(sh.scroll, 4);
    skillwin::wheel(sh, d, skillwin::layout(1, d, sh), true, true);  // Shift says nothing to a list
    CHECK_EQ(sh.scroll, 1);
    // 3.0.29-beta.56: two notches between two frames - both count
    d.tabs[2] = tabOf("Lord Knight", 30);
    sh.scroll = 0;
    const skillwin::Layout drawn = skillwin::layout(1, d, sh);
    skillwin::wheel(sh, d, drawn, false, false);
    skillwin::wheel(sh, d, drawn, false, false);
    CHECK_EQ(sh.scroll, 6);
    skillwin::wheel(sh, d, drawn, true, false);
    CHECK_EQ(sh.scroll, 3);
    sh.scroll = 500;  // past the end, the list shorter than when it was kept: back from the last rows
    skillwin::wheel(sh, d, drawn, true, false);
    CHECK_EQ(sh.scroll, 30 - 8 - 3);
}

TEST(skill_window_scrolls_to_the_skill_in_focus) {
    const skillwin::Data d = knight();
    skillwin::Show sh;
    sh.tab = 2;
    // up to it, down to it, not at all when it is seen
    const auto to = [&](int from, int focus) {
        sh.scroll = from, sh.focus = focus;
        const bool moved = skillwin::inSight(sh, d, skillwin::layout(1, d, sh));
        CHECK_EQ(moved, sh.scroll != from);
        return sh.scroll;
    };
    CHECK(to(0, 11) == 4 && to(4, 2) == 2 && to(4, 5) == 4);
}

// 3.0.11-beta.245 (R-YCYYXU: «скрол не крутится внизу»): the bar taken by the mouse. 3.0.29-beta.56: by the rows shown
// (it reckoned with eight whatever the corner says)
TEST(skill_window_the_lists_bar_by_the_mouse) {
    skillwin::Data d;
    d.tabs.push_back(tabOf("Knight", 20));
    skillwin::Show sh;
    sh.rows = 5;
    skillwin::Layout L = skillwin::layout(1, d, sh);
    L.scroll = {400, 100, 5, 200};  // as the document places it
    const scrollbar::Thumb top = skillwin::thumbOf(L, d, false);
    CHECK(top.at == 0 && std::abs(top.size - 0.25f) < 1e-4f);  // five of twenty
    skillwin::barTo(sh, d, L, false, 402, 300);
    CHECK_EQ(sh.scroll, 15);
    skillwin::barTo(sh, d, L, false, 402, 200);  // its middle
    CHECK(sh.scroll == 7 || sh.scroll == 8);
    L = skillwin::layout(1, d, sh);
    CHECK(skillwin::thumbOf(L, d, false).at > 0.3f);
    skillwin::barTo(sh, d, L, false, 402, 200);  // no bar placed: nothing
    CHECK(sh.scroll == 7 || sh.scroll == 8);
    d.tabs[0].skills.resize(5);  // all seen: no thumb
    CHECK_EQ(skillwin::thumbOf(skillwin::layout(1, d, sh), d, false).size, 0.0f);
}

// A right click's card: its level, what it needs with each one met or how far, what it opens, SP by level
TEST(skill_window_card_facts) {
    skillwin::Data d = knight();
    const skillwin::Texts t = texts();
    d.tabs[1].skills[2].level = 3;
    d.tabs[1].skills[2].spLevels = {30, 31};
    const std::vector<std::string> want = {"Рівень 3 з 10", "Потрібно:", "Bash 5 \xE2\x9C\x93", "Provoke 6 (5/6)",
                                           "SP за рівнями: 1: 30 \xC2\xB7 2: 31"};
    CHECK(skillwin::cardFacts(d, t, 7) == want);
    const std::vector<std::string> bash = skillwin::cardFacts(d, t, 5);
    CHECK(!bash.empty() && bash.back() == "Відкриває: Magnum Break");
    CHECK(skillwin::cardFacts(d, t, 9999).empty());
}

// 3.0.29-beta.56: only what a button does; the plan's too - its hints were not shown there at all
TEST(skill_window_the_controllers_hints) {
    skillwin::Data d = knight();
    skillwin::Show sh;
    sh.pad = true, sh.tab = 1;
    CHECK_EQ(hints(d, sh), std::string("B Закрити"));  // nothing in focus
    sh.focus = 0;                                      // Bash: learned to its most
    CHECK_EQ(hints(d, sh), std::string("A Застосувати | X Взяти | B Закрити"));
    sh.focus = 1;  // Provoke: a point raises it
    CHECK_EQ(hints(d, sh), std::string("A Застосувати | Y +1 рівень | X Взяти | B Закрити"));
    sh.focus = 2;  // Magnum Break: not learned
    CHECK_EQ(hints(d, sh), std::string("B Закрити"));
    sh.focus = 1, sh.plan = true;
    CHECK_EQ(hints(d, sh), std::string("Y +1 рівень | B Закрити"));
    CHECK(skillplan::up(d, 6));  // the one free point
    CHECK_EQ(hints(d, sh), std::string("X −1 рівень | Start Застосувати план | B Закрити"));
    sh.applying = true;
    CHECK_EQ(hints(d, sh), std::string("X −1 рівень | Start Застосовується… | B Закрити"));
}

// The skill whose facts the tree shows: the one pointed at - by its «−» too - else the one in focus
TEST(skill_window_the_skill_lit) {
    skillwin::Show sh;
    CHECK_EQ(skillwin::litOf(sh), -1);
    sh.focus = 4;
    CHECK_EQ(skillwin::litOf(sh), 4);
    for (const Part p : {Part::Row, Part::Plus, Part::Minus}) {
        sh.hover = {p, 2};
        CHECK_EQ(skillwin::litOf(sh), 2);
    }
    sh.hover = {Part::Tab, 1};
    CHECK_EQ(skillwin::litOf(sh), 4);
}
