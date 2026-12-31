// «Навички» as RmlUi lays it out (uikit/skills_live): every row, node and button is found where it is drawn, the tree
// is cut at its view, the window is as tall as its rows, the words have room in each language
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include <RmlUi/Core/ElementUtilities.h>

#include "core/settings/strings.hpp"
#include "core/skill_plan.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/in_sight.hpp"
#include "uikit/skills_live.hpp"

using namespace uagfx;
namespace kw = uagfx::skillwin;
namespace sl = uagfx::uikit::skills;
using kw::Part;
using settings::Lang;
using settings::Text;

namespace {

kw::Texts texts(Lang in = Lang::Uk) {
    const auto say = [in](Text text) { return std::string(settings::tr(in, text)); };
    kw::Texts t;
    t.title = say(Text::SkillsTitle), t.hotkey = "Alt+S";
    t.points = say(Text::SkillsPoints), t.drag = say(Text::SkillsDrag);
    t.passive = say(Text::SkillsPassive), t.enemy = say(Text::SkillsEnemy), t.ground = say(Text::SkillsGround);
    t.sp = say(Text::SkillsSp), t.range = say(Text::SkillsRange), t.needs = say(Text::SkillsNeeds);
    t.unlearned = say(Text::SkillsUnlearned), t.quest = say(Text::SkillsQuest);
    t.use = say(Text::SkillsPadUse), t.raise = say(Text::SkillsPadRaise), t.lower = say(Text::SkillsPadLower);
    t.assign = say(Text::SkillsPadAssign), t.close = say(Text::SkillsPadClose);
    t.list = say(Text::SkillsViewList), t.tree = say(Text::SkillsViewTree), t.plan = say(Text::SkillsPlan);
    t.apply = say(Text::SkillsPlanApply), t.applying = say(Text::SkillsPlanApplying);
    t.reset = say(Text::SkillsPlanReset), t.planned = say(Text::SkillsPlanned), t.path = say(Text::SkillsPath);
    t.levelOf = say(Text::SkillsLevelOf), t.needsHead = say(Text::SkillsNeedsHead);
    t.unlocks = say(Text::SkillsUnlocks), t.spByLevel = say(Text::SkillsSpByLevel);
    t.sideHint = say(Text::SkillsSideHint);
    return t;
}

kw::Skill skill(int id, const std::string& name, int level, int most = 10) {
    kw::Skill k;
    k.id = id, k.name = name, k.most = most, k.type = 1, k.up = true;
    k.level = k.use = level;
    return k;
}

kw::Tab tab(const char* name, int skills) {
    kw::Tab t{name, {}};
    for (int i = 0; i < skills; ++i) t.skills.push_back(skill(100 + i, "Skill " + std::to_string(i), 0));
    return t;
}

kw::Tab chain(int skills) {  // each needs the one before: a row wider than the view
    kw::Tab t = tab("Rogue", skills);
    for (int i = 1; i < skills; ++i) t.skills[size_t(i)].req = {{100 + i - 1, 1}};
    return t;
}

// The window told what it shows, laid out, its boxes taken - as each frame of it in the game
struct Window {
    kw::Data d;
    kw::Show sh;
    kw::Texts t = texts();
    sl::Model m;
    Rml::ElementDocument* doc = nullptr;
    kw::Layout L;

    explicit Window(float scale = 1) : scale(scale) {}
    Window(const Window&) = delete;
    ~Window() { rmlhost::close(doc); }
    void lay() {
        L = kw::layout(scale, d, sh);
        const uikit::Sources from = {[](const panel::Picture*) { return std::string("icon"); },
                                  [](int, float h, float& w) {
                                      w = h;
                                      return std::string("badge");
                                  }};
        sl::fill(m, L, d, sh, t, from);
        if (!doc) {
            std::string error;
            doc = rmlhost::load(sl::rml(), [this](Rml::DataModelConstructor& c) { sl::bind(c, m); }, 100, 80, &error);
            CHECK_EQ(error, std::string());
        }
        rmlhost::update();
        CHECK(sl::refit(doc, L));
    }
    std::vector<panel::Box> boxes(const char* selector) const {  // of what is shown
        std::vector<panel::Box> out;
        const Rml::Vector2f from = doc->GetAbsoluteOffset(Rml::BoxArea::Border);
        for (Rml::Element* e : uikit::shownOf(*doc, selector)) {
            const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border) - from;
            const Rml::Vector2f size = e->GetBox().GetSize(Rml::BoxArea::Border);
            out.push_back({at.x, at.y, size.x, size.y});
        }
        return out;
    }
    kw::Hit at(const panel::Box& b) const { return kw::hitTest(L, b.x + b.w / 2, b.y + b.h / 2); }

private:
    float scale;
};

float right(const panel::Box& b) { return b.x + b.w; }
float bottom(const panel::Box& b) { return b.y + b.h; }

}  // namespace

// 3.0.18-beta.97: the rows, «+», the use level's arrows, the tabs and the head's buttons; the scroll counted
TEST(uikit_skills_a_row_and_its_parts_are_found_where_they_are_drawn) {
    Window w;
    w.d.points = 3;
    w.d.tabs = {tab("Swordman", 10), tab("Novice", 1)};
    kw::Skill& learned = w.d.tabs[0].skills[1];
    learned.level = 3, learned.use = 2;
    w.sh.scroll = 1;
    w.lay();
    CHECK(std::abs(float(w.L.w) - 420) < 2.5f);  // 3.0.24-beta.27: the narrow list
    CHECK_EQ(w.L.first, 1);
    CHECK_EQ(w.L.cells.size(), size_t(8));
    if (w.L.cells.size() != 8) return;
    const kw::Cell &first = w.L.cells[0], &third = w.L.cells[2];
    CHECK(std::abs(w.L.cells[1].box.y - first.box.y - kw::rowStep(1)) < 0.5f);
    CHECK((kw::hitTest(w.L, third.box.x + 100, third.box.y + 20) == kw::Hit{Part::Row, 3}));
    CHECK((w.at(first.plus) == kw::Hit{Part::Plus, 1}));  // a point, the server's leave
    CHECK((w.at(first.less) == kw::Hit{Part::Less, 1} && w.at(first.more) == kw::Hit{Part::More, 1}));
    CHECK(first.icon.w > 30 && first.minus.w == 0 && third.less.w == 0);  // not learned: no level to use it at
    CHECK_EQ(w.L.tabs.size(), size_t(2));
    CHECK((w.at(w.L.tabs[1]) == kw::Hit{Part::Tab, 1}));
    CHECK(w.at(w.L.viewTree).part == Part::ViewTree && w.at(w.L.viewList).part == Part::ViewList);
    CHECK(w.at(w.L.planButton).part == Part::Plan && w.at(w.L.close).part == Part::Close);
    CHECK(w.at(w.L.scroll).part == Part::BarV && w.L.scrollH.w == 0);
    CHECK(kw::hitTest(w.L, w.L.title.x + 60, w.L.title.y + 14).part == Part::Title);
    CHECK(right(first.plus) <= w.L.scroll.x);  // the bar beside the rows
    w.sh.plan = true;
    CHECK(skillplan::up(w.d, 101));
    w.lay();
    CHECK((w.at(w.L.cells[0].minus) == kw::Hit{Part::Minus, 1}));
    CHECK(w.at(w.L.apply).part == Part::Apply && w.at(w.L.reset).part == Part::Reset);
    CHECK(w.L.cells[0].less.w == 0 && right(w.L.cells[0].minus) < w.L.cells[0].plus.x);
}

// 3.0.29-beta.56: a skill that a point may raise but not learned yet had its name in a box 26 pixels wide («un» was
// the use level's class too): three letters of it were seen
TEST(uikit_skills_names_have_the_room_of_their_row) {
    rmlhost::plex(true);
    rmlhost::takeWords();
    Window w;
    w.d.points = 1;
    kw::Skill quest = skill(3, "Increase Weight Limit R", 0, 1), named = skill(2, "Improve Concentration", 0);
    quest.lock = kw::Lock::Quest;
    w.d.tabs = {{"Novice", {skill(1, "Smith Two-handed Sword", 3), named, quest}}};
    w.lay();
    rmlhost::frame();
    rmlhost::plex(false);
    const std::vector<std::string> drawn = rmlhost::takeWords();  // one cut comes with its dots after itself whole
    CHECK(std::find(drawn.begin(), drawn.end(), named.name) != drawn.end());
    for (const std::string& words : drawn) CHECK(words.find("...") == std::string::npos);
    const std::vector<panel::Box> names = w.boxes(".row .nm");
    CHECK_EQ(names.size(), size_t(3));
    if (names.size() != 3) return;
    CHECK(names[1].w > 200 && names[1].w == names[2].w && names[0].w < names[1].w);  // the arrows take of the first
    CHECK(right(names[0]) < w.L.cells[0].less.x);
}

// 3.0.24-beta.50 and .52 meant it so, the document stood eight rows tall: fewer left an empty place, more ran over
// the footer and out of the window
TEST(uikit_skills_the_window_is_as_tall_as_its_rows) {
    for (const float scale : {1.0f, 0.935f, 1.4f}) {
        float eight = 0, tree = 0;
        for (const int rows : {8, 2, 6, 12}) {
            Window w(scale);
            w.d.tabs = {tab("Novice", rows)};
            w.sh.rows = 12;
            w.lay();
            const std::vector<panel::Box> seen = w.boxes(".row"), foot = w.boxes(".foot");
            CHECK(int(seen.size()) == rows && foot.size() == 1);
            CHECK(bottom(seen.back()) <= foot[0].y && bottom(foot[0]) <= float(w.L.h));
            if (rows == 8) eight = float(w.L.h);
            CHECK(std::abs(float(w.L.h) - eight - float(std::max(rows, 4) - 8) * kw::rowStep(scale)) < 3);
            w.sh.tree = true;
            w.lay();
            if (tree == 0) tree = float(w.L.h);
            CHECK_EQ(float(w.L.h), tree);  // the tree's own height, whatever is on it
        }
    }
}

// «Дерево»: a node is found where its view shows it - scrolled, its «+» out of its corner - and not past the view
TEST(uikit_skills_a_node_is_found_where_its_view_shows_it) {
    for (const float scale : {1.0f, 0.7f, 1.4f}) {
        Window w(scale);
        w.d.points = 2;
        w.d.tabs = {chain(9)};
        w.d.tabs[0].skills[0].level = 1;
        w.sh.tree = true;
        w.lay();
        CHECK(std::abs(float(w.L.w) - 1000 * scale) < 2.5f);
        CHECK(w.L.cells.size() == 9 && w.L.maxX > 0);
        if (w.L.cells.size() != 9) continue;
        CHECK((w.at(w.L.cells[1].box) == kw::Hit{Part::Row, 1} && w.at(w.L.cells[1].plus) == kw::Hit{Part::Plus, 1}));
        CHECK(w.L.cells[1].plus.y < w.L.cells[1].box.y && right(w.L.cells[1].plus) > right(w.L.cells[1].box));
        CHECK(w.at(w.L.cells[8].box).part != Part::Row);  // past the view
        CHECK(w.at(w.L.scrollH).part == Part::BarH && w.L.scroll.w == 0);
        const panel::Box before = w.L.cells[8].box;
        w.sh.focus = 8;
        CHECK(kw::inSight(w.sh, w.d, w.L));
        w.lay();
        CHECK(std::abs(before.x - w.L.cells[8].box.x - w.L.scrollX) < 1.1f);
        CHECK((w.at(w.L.cells[8].box) == kw::Hit{Part::Row, 8} && w.at(w.L.cells[0].box).part != Part::Row));
    }
}

// 3.0.18-beta.224 (R-3ZE2X9: the Rogue's tree drawn on past its view, under the side panel): a node past the view's
// right edge is clipped at it - RmlUi clips by overflow only when it counts content overflowing, and the nodes are
// absolute, so the view says «clip: always»
TEST(uikit_skills_tree_clipped_at_its_view) {
    Window w;
    w.d.tabs = {chain(9)};
    w.sh.tree = true;
    w.lay();
    Rml::Element* view = w.doc->QuerySelector(".view");
    const float edge = view->GetAbsoluteLeft() + view->GetClientWidth();
    int past = 0;
    for (Rml::Element* n : uikit::shownOf(*w.doc, ".nd")) {
        if (n->GetAbsoluteLeft() + n->GetOffsetWidth() <= edge + 1) continue;
        ++past;
        Rml::Rectanglei clip;
        CHECK(Rml::ElementUtilities::GetClippingRegion(n, clip));
        CHECK(float(clip.Right()) <= edge + 1);
    }
    CHECK(past > 2);
}

// 3.0.22-beta.36 (the owner 20.11 over the MCP: «Skills» -> «Archer» after «Next» showed two empty job buttons): the
// job choices' row only for a tab with two of them
TEST(uikit_skills_job_choices_go_with_their_tab) {
    Window w;
    w.d.tabs = {tab("Novice", 2), tab("Archer", 3), tab("Next", 1)};
    w.d.tabs[2].choices = {"Hunter", "Dancer"};
    w.sh.tab = 2;
    w.lay();
    CHECK_EQ(w.L.choices.size(), size_t(2));
    if (w.L.choices.size() == 2) CHECK((w.at(w.L.choices[1]) == kw::Hit{Part::Choice, 1}));
    w.sh.tab = 0;
    w.lay();
    CHECK(w.L.choices.empty());
    w.d.tabs.pop_back();  // no new skills there: two tabs, none empty after them
    w.lay();
    CHECK(w.L.tabs.size() == 2 && w.boxes(".tab").size() == 2);
}

// 3.0.29-beta.56: with the controller the narrow list's footer broke its words («Вільних очок:» over «0») and ran out
// of the window. By the interface's own face, in the three languages: a line each, one after another, inside
TEST(uikit_skills_the_footers_words_have_room) {
    rmlhost::plex(true);
    for (const Lang in : {Lang::En, Lang::Uk, Lang::Ru})
        for (const float scale : {1.0f, 0.7f, 1.4f})
            for (int state = 0; state < 10; ++state) {
                Window w(scale);
                w.t = texts(in);
                w.d.points = 48;
                w.d.tabs = {tab("Archer", 10)};
                w.d.tabs[0].skills[0].level = 5;
                w.sh.focus = 0;
                w.sh.tree = state >= 5;
                w.sh.pad = state % 5 == 1 || state % 5 == 3;
                w.sh.plan = state % 5 >= 2, w.sh.applying = state % 5 == 4;
                if (w.sh.plan) w.d.tabs[0].skills[0].target = 9;
                w.lay();
                const std::vector<panel::Box> foot = w.boxes(".foot");
                std::vector<panel::Box> lines[2];  // of two rows, or all in the one
                for (const char* what : {".pts span", ".drag", ".pad span", ".fb"})
                    for (const panel::Box& b : w.boxes(what)) {
                        CHECK(b.x >= 15.5f * scale && right(b) <= float(w.L.w) - 15.5f * scale);
                        CHECK(b.y >= foot[0].y && bottom(b) <= bottom(foot[0]));
                        const bool letters = what[1] != 'f';  // a button is as tall as it is
                        if (letters) CHECK(b.h <= 26 * scale);
                        lines[b.y + b.h / 2 > foot[0].y + foot[0].h * 0.6f].push_back(b);
                    }
                for (std::vector<panel::Box>& row : lines) {
                    std::sort(row.begin(), row.end(), [](const auto& a, const auto& b) { return a.x < b.x; });
                    for (size_t i = 1; i < row.size(); ++i) CHECK(row[i].x >= right(row[i - 1]) + 2 * scale);
                }
            }
    rmlhost::plex(false);
}

// The facts beside the tree: whole lines of the description, as many as there is room for, over the path's line
TEST(uikit_skills_the_facts_end_where_there_is_room) {
    for (const float scale : {1.0f, 0.935f, 1.4f}) {
        Window w(scale);
        w.d.points = 1;
        kw::Skill deep = skill(1, "Bowling Bash", 0);
        deep.req = {{2, 5}, {3, 10}};
        deep.spLevels = {13, 14, 15, 16, 17, 18, 19, 20, 21, 22};
        for (int i = 0; i < 30; ++i) deep.desc.push_back(i % 5 == 1 ? "" : "Line " + std::to_string(i));
        w.d.tabs = {{"Knight", {deep, skill(2, "Pierce", 5), skill(3, "Quicken", 2)}}};
        w.sh.tree = true, w.sh.focus = 0;
        w.lay();
        CHECK(w.m.about && w.boxes(".need").size() == 2 && w.boxes(".sp").size() == 10);
        const std::vector<panel::Box> side = w.boxes(".side"), desc = w.boxes(".desc"), path = w.boxes(".path"),
                                      cells = w.boxes(".sp");
        CHECK(std::abs(cells[4].y - cells[0].y) < 0.5f && cells[5].y > cells[4].y + 5);  // five a row
        CHECK(bottom(desc[0]) <= path[0].y + 0.5f && bottom(path[0]) <= bottom(side[0]) - 5 * scale);
        int whole = 0;
        for (const panel::Box& line : w.boxes(".dl")) {
            if (line.x >= right(desc[0]) - 1) continue;  // in a column past the edge: clipped away
            ++whole;
            CHECK(line.y >= desc[0].y - 0.5f && bottom(line) <= bottom(desc[0]) + 1);
        }
        CHECK(whole >= 6 && whole < 30);
        w.sh.focus = -1;
        w.lay();
        CHECK(!w.m.about && w.boxes(".hint").size() == 1 && w.boxes(".fname").empty() && w.boxes(".path").empty());
    }
}
