// 3.0.27-beta.86 (F209): the talk with an NPC as the client's own markup lays it out (read from src/win/npc_talk.cpp) -
// a page longer than the room over the hotbar scrolls in its window, the answer chosen in a long list is in sight
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "core/npc_talk.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/in_sight.hpp"

using namespace uagfx;

namespace {

std::string markup(const std::string& name) {
    std::ifstream in(std::string(UAGFX_SOURCE_DIR) + "/src/win/npc_talk.cpp");
    std::stringstream all;
    all << in.rdbuf();
    const std::string t = all.str(), head = name + " = R\"RML(";
    const size_t at = t.find(head), end = t.find(")RML\"", at);
    if (at == std::string::npos || end == std::string::npos) return "";
    return t.substr(at + head.size(), end - at - head.size());
}

struct Run {
    Rml::String text, colour = "#eef2f8";
};
struct Line {
    std::vector<Run> runs;
};
struct Option {
    std::vector<Run> runs;
    bool last = false;
};

struct Talk {
    std::vector<Line> lines;
    std::vector<Option> options;
    Rml::String name = "Guide", place = "prontera", button = "Next", keys = "Enter", last = "last time",
                most = "9999dp", ground = "#10141cf0";
    int selected = 0;
    Rml::ElementDocument* d = nullptr;

    void load(const std::string& window) {
        std::string error;
        d = rmlhost::load(markup(window), [&](Rml::DataModelConstructor& m) {
            if (auto v = m.RegisterStruct<Run>())
                v.RegisterMember("text", &Run::text), v.RegisterMember("colour", &Run::colour);
            m.RegisterArray<std::vector<Run>>();
            if (auto v = m.RegisterStruct<Line>()) v.RegisterMember("runs", &Line::runs);
            if (auto v = m.RegisterStruct<Option>())
                v.RegisterMember("runs", &Option::runs), v.RegisterMember("last", &Option::last);
            m.RegisterArray<std::vector<Line>>();
            m.RegisterArray<std::vector<Option>>();
            m.Bind("lines", &lines);
            m.Bind("options", &options);
            m.Bind("name", &name);
            m.Bind("place", &place);
            m.Bind("button", &button);
            m.Bind("keys", &keys);
            m.Bind("last_time", &last);
            m.Bind("selected", &selected);
            m.Bind("ground", &ground);
            m.Bind("talk_most", &most);
            for (const char* e : {"np_close", "np_button", "np_choose"})
                m.BindEventCallback(e, [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {});
        }, 0, 0, &error);
        CHECK_EQ(error, std::string());
        CHECK(d != nullptr);
        rmlhost::update();
    }
    ~Talk() {
        if (d) rmlhost::close(d, true);
    }
    void say(int n) {
        lines.assign(size_t(n), Line{});
        for (int i = 0; i < n; ++i) lines[size_t(i)].runs = {Run{"Line " + std::to_string(i)}};
        if (d) rmlhost::update();
    }
    float height() const { return d->GetBox().GetSize(Rml::BoxArea::Border).y; }
    float foot(const char* selector) const {  // where an element ends, from the window's top
        Rml::ElementList found;
        d->QuerySelectorAll(found, selector);
        return found.empty() ? 1e9f
                             : found[0]->GetAbsoluteOffset(Rml::BoxArea::Border).y +
                                   found[0]->GetBox().GetSize(Rml::BoxArea::Border).y -
                                   d->GetAbsoluteOffset(Rml::BoxArea::Border).y;
    }
};

}  // namespace

TEST(uikit_npc_a_long_page_scrolls_in_its_window) {
    rmlhost::context(1280, 720);
    for (const int picture : {600, 720, 1000}) {  // the picture's height in dp; the talk's foot 200 over its edge
        const int foot = picture - 200;
        Talk t;
        t.say(3);
        t.load("kLive");
        if (!t.d) return;
        const float three = t.height();
        t.most = std::to_string(npctalk::mostTalk(foot, 1.0f)) + "dp";
        t.say(3);
        CHECK_EQ(t.height(), three);  // a short page as it was
        Rml::Element* talk = t.d->GetElementById("talk");
        CHECK(talk != nullptr);
        if (!talk) return;
        CHECK(!uikit::scrollBy(*talk, 20));
        t.say(60);
        CHECK(t.height() <= float(foot) - 8);
        CHECK(t.height() >= float(foot) - 40);  // and no lower than the room there is
        CHECK(t.foot(".btn") < t.height() - 8);
        CHECK(t.foot(".foot") < t.height());
        CHECK(talk->GetScrollHeight() > talk->GetClientHeight() + 200);
        CHECK_EQ(int(talk->GetScrollTop()), 0);  // from its first words
        CHECK(uikit::scrollBy(*talk, 60));
        CHECK_EQ(int(std::lround(talk->GetScrollTop())), 60);
        CHECK(uikit::scrollBy(*talk, 100000));
        const float lowest = talk->GetScrollHeight() - talk->GetClientHeight();
        CHECK_EQ(int(std::lround(talk->GetScrollTop())), int(std::lround(lowest)));
        CHECK(uikit::scrollBy(*talk, 20));  // at its end: the key is the page's still
        CHECK(uikit::scrollBy(*talk, -100000));
        CHECK_EQ(int(talk->GetScrollTop()), 0);
    }
    CHECK(npctalk::mostTalk(100, 1.0f) >= 80);  // a tiny picture: some rows all the same
    CHECK_EQ(npctalk::mostTalk(1040, 2.0f), npctalk::mostTalk(520, 1.0f));
}

// 3.0.12-beta.3 (a player's screenshot: a line of the server's with spaces before its first word stood indented): such
// a line begins at the talk's edge, its first run a coloured one or not
TEST(uikit_npc_a_line_without_its_leading_spaces) {
    rmlhost::context(1280, 720);
    Talk t;
    t.lines = {Line{{Run{"Glory"}}}, Line{{Run{"   Glory"}}}, Line{{Run{"  Red", "#ff8080"}, Run{" words"}}}};
    t.load("kLive");
    if (!t.d) return;
    Rml::ElementList spans;
    t.d->QuerySelectorAll(spans, ".tline span");
    std::vector<Rml::Element*> runs;
    for (Rml::Element* e : spans)
        if (e->IsVisible(true) && !e->HasAttribute("data-for")) runs.push_back(e);
    CHECK_EQ(runs.size(), size_t(4));
    if (runs.size() != 4) return;
    CHECK_EQ(runs[1]->GetBox().GetSize().x, runs[0]->GetBox().GetSize().x);  // as wide as the word alone
    for (size_t i = 1; i < 3; ++i) CHECK_EQ(runs[i]->GetAbsoluteOffset().x, runs[0]->GetAbsoluteOffset().x);
}

TEST(uikit_npc_the_chosen_answer_in_sight) {
    rmlhost::context(1280, 720);
    Talk t;
    for (int i = 0; i < 13; ++i) t.options.push_back(Option{{Run{"Answer " + std::to_string(i)}}, false});
    t.load("kMenuLive");
    if (!t.d) return;
    uikit::Follower follower;
    const auto inSight = [&](int row) {
        follower.frame(*t.d, ".opt", row, "menu");
        const std::vector<padnav::Target> rows = uikit::targetsOf(*t.d, ".opt");
        CHECK_EQ(int(rows.size()), 13);
        if (rows.size() != 13) return false;
        const float top = t.d->GetAbsoluteOffset(Rml::BoxArea::Border).y;
        Rml::Element* list = uikit::shownOf(*t.d, ".opts")[0];
        const float from = list->GetAbsoluteOffset(Rml::BoxArea::Padding).y - top, to = from + list->GetClientHeight();
        const panel::Box& b = rows[size_t(row)].box;
        return b.y >= from - 0.6f && b.y + b.h <= to + 0.6f;
    };
    CHECK(!uikit::targetsOf(*t.d, ".opt")[12].seen);  // thirteen are more than the list shows
    for (int i = 0; i < 13; ++i) CHECK(inSight(i));
    for (int i = 12; i >= 0; --i) CHECK(inSight(i));
}
