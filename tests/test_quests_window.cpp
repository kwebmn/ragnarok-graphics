// 3.0.27-beta.92: «Квесты» as it is laid out, in the three languages: the longest step's words scroll in their own
// box, the NPC and the buttons stay inside; a list of many quests scrolls; why it is empty has room
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "core/settings/strings.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/in_sight.hpp"

using namespace uagfx;
using settings::Lang;
using settings::Text;

namespace {

std::string markup() {
    std::ifstream in(std::string(UAGFX_SOURCE_DIR) + "/src/win/quests_window.cpp");
    std::stringstream all;
    all << in.rdbuf();
    const std::string text = all.str(), open = "R\"RML(";
    const size_t at = text.find(open);
    return at == std::string::npos ? "" : text.substr(at + open.size(), text.find(")RML\"", at) - at - open.size());
}

struct Quest {
    Rml::String name, step;
    int percent = 0, count = 0;
    bool town = false, open = false;
};

struct Model {
    Rml::String title, empty, over, heading, body, note, npc, place, way, more, lag, ground = "#0f131bf2";
    std::vector<Rml::String> tabs;
    std::vector<Quest> quests;
    Rml::String query, hint, none;
    bool finds = false;
    int tab = 0, at = 0;
};

Rml::ElementDocument* load(Model& s, std::string& error) {
    return rmlhost::load(markup(), [&s](Rml::DataModelConstructor& m) {
        if (auto q = m.RegisterStruct<Quest>()) {
            q.RegisterMember("name", &Quest::name);
            q.RegisterMember("step", &Quest::step);
            q.RegisterMember("percent", &Quest::percent);
            q.RegisterMember("count", &Quest::count);
            q.RegisterMember("town", &Quest::town);
            q.RegisterMember("open", &Quest::open);
        }
        m.RegisterArray<std::vector<Rml::String>>();
        m.RegisterArray<std::vector<Quest>>();
        m.Bind("title", &s.title);
        m.Bind("tabs", &s.tabs);
        m.Bind("tab", &s.tab);
        m.Bind("quests", &s.quests);
        m.Bind("at", &s.at);
        m.Bind("query", &s.query);
        m.Bind("hint", &s.hint);
        m.Bind("none", &s.none);
        m.Bind("finds", &s.finds);
        m.Bind("empty", &s.empty);
        m.Bind("over", &s.over);
        m.Bind("heading", &s.heading);
        m.Bind("body", &s.body);
        m.Bind("note", &s.note);
        m.Bind("npc", &s.npc);
        m.Bind("place", &s.place);
        m.Bind("way", &s.way);
        m.Bind("more", &s.more);
        m.Bind("lag", &s.lag);
        m.Bind("ground", &s.ground);
    }, 0, 0, &error);
}

Rml::Vector2f sizeOf(Rml::Element& e) { return e.GetBox().GetSize(Rml::BoxArea::Border); }

bool inside(Rml::Element& root, Rml::Element& e) {
    const Rml::Vector2f at = e.GetAbsoluteOffset(Rml::BoxArea::Border) - root.GetAbsoluteOffset(Rml::BoxArea::Border);
    const Rml::Vector2f size = sizeOf(e), all = sizeOf(root);
    return at.x >= 0 && at.y >= 0 && at.x + size.x <= all.x + 0.5f && at.y + size.y <= all.y + 0.5f;
}

}  // namespace

TEST(quests_window_a_long_step_leaves_the_buttons_in) {
    for (const Lang l : {Lang::En, Lang::Uk, Lang::Ru}) {
        rmlhost::context(1280, 720);
        Model s;
        s.title = settings::tr(l, Text::CharOwnQuests);
        for (const Text t : {Text::QuestsNow, Text::QuestsNew, Text::QuestsDone})
            s.tabs.push_back(settings::fmt(settings::tr(l, t), {"31"}));
        for (int i = 0; i < 31; ++i) s.quests.push_back({"Книга заклинаний волшебника", "шаг 12 из 30", 36});
        s.over = "Книга заклинаний волшебника · шаг 12 из 30";
        s.heading = "Соберите продукты для девочки у северных ворот города и вернитесь";
        for (int i = 0; i < 25; ++i) s.body += "Скажите девочке «Я пришёл ради Elly», она отправит вас дальше. ";
        s.note = settings::tr(l, Text::QuestsStuck);
        s.npc = "Cezu", s.place = "Юно, 217, 114";
        s.way = settings::tr(l, Text::QuestsWayOff), s.more = settings::tr(l, Text::QuestsMore);
        s.lag = settings::tr(l, Text::QuestsLag);
        std::string error;
        Rml::ElementDocument* d = load(s, error);
        if (!error.empty()) std::printf("  %s\n", error.c_str());
        CHECK_EQ(error, std::string());
        if (!d) return;
        rmlhost::update();
        CHECK(sizeOf(*d).x >= 700 && sizeOf(*d).x <= 716 && sizeOf(*d).y < 390);
        CHECK_EQ(int(uikit::shownOf(*d, ".qtab").size()), 3);
        for (const char* what : {".qtab", ".btn", ".who", ".x", ".lag"})
            for (Rml::Element* e : uikit::shownOf(*d, what)) {
                if (!inside(*d, *e)) std::printf("  outside: %s\n", what);
                CHECK(inside(*d, *e));
            }
        for (Rml::Element* e : uikit::shownOf(*d, ".btn")) CHECK(sizeOf(*e).y < 34);  // one line
        Rml::Element* words = d->QuerySelector(".words");
        Rml::Element* list = d->QuerySelector(".qlist");
        Rml::Element* who = d->QuerySelector(".who");
        CHECK(words && list && who);
        if (words && list && who) {
            CHECK(words->GetScrollHeight() > words->GetClientHeight() + 1);  // reads on by the wheel
            CHECK(list->GetScrollHeight() > list->GetClientHeight() + 1);
            CHECK(words->GetClientHeight() >= 80);
            CHECK(words->GetAbsoluteOffset(Rml::BoxArea::Border).y + sizeOf(*words).y <=
                  who->GetAbsoluteOffset(Rml::BoxArea::Border).y);
        }
        rmlhost::close(d);
    }
}

TEST(quests_window_says_why_it_is_empty) {
    for (const Lang l : {Lang::En, Lang::Uk, Lang::Ru})
        for (const Text t : {Text::QuestsSignIn, Text::QuestsNotYours, Text::QuestsFailed, Text::QuestsNoneNow}) {
            rmlhost::context(1280, 720);
            Model s;
            s.title = settings::tr(l, Text::CharOwnQuests);
            s.empty = settings::tr(l, t);
            std::string error;
            Rml::ElementDocument* d = load(s, error);
            CHECK_EQ(error, std::string());
            if (!d) return;
            rmlhost::update();
            Rml::Element* e = d->QuerySelector(".empty");
            CHECK(e && e->GetScrollHeight() <= e->GetClientHeight() + 1);
            CHECK(uikit::shownOf(*d, ".btn").empty() && uikit::shownOf(*d, ".quest").empty());
            rmlhost::close(d);
        }
}

// 3.0.27-beta.93: «Не начато» by towns and the search over them
TEST(quests_window_towns_and_the_search) {
    for (const Lang l : {Lang::En, Lang::Uk, Lang::Ru}) {
        rmlhost::context(1280, 720);
        Model s;
        s.title = settings::tr(l, Text::CharOwnQuests);
        s.finds = true;
        s.hint = settings::tr(l, Text::QuestsFind);
        for (int i = 0; i < 30; ++i) {
            Quest town;
            town.name = "Безымянный остров", town.count = 12, town.town = true, town.open = i == 0;
            s.quests.push_back(town);
            Quest q;
            q.name = "Книга заклинаний волшебника";
            if (i == 0) s.quests.push_back(q);
        }
        s.at = 1;
        s.heading = "Книга", s.more = "Подробнее";
        std::string error;
        Rml::ElementDocument* d = load(s, error);
        CHECK_EQ(error, std::string());
        if (!d) return;
        rmlhost::update();
        Rml::Element* input = d->QuerySelector(".qfind input");
        Rml::Element* hint = d->QuerySelector(".qfind .ph");
        Rml::Element* list = d->QuerySelector(".qlist");
        Rml::Element* cols = d->QuerySelector(".cols");
        CHECK(input && hint && list && cols);
        if (!input || !hint || !list || !cols) return;
        CHECK(inside(*d, *input));
        CHECK(sizeOf(*hint).y <= 31 && sizeOf(*hint).x < sizeOf(*input).x);
        CHECK(list->GetScrollHeight() > list->GetClientHeight() + 1);
        const auto top = [](Rml::Element* e) { return e->GetAbsoluteOffset(Rml::BoxArea::Border).y; };
        CHECK(top(list) >= top(input) + sizeOf(*input).y);
        CHECK(top(list) + sizeOf(*list).y <= top(cols) + sizeOf(*cols).y + 0.5f);
        const auto rows = uikit::shownOf(*d, ".quest");
        CHECK_EQ(int(rows.size()), 31);
        if (rows.size() == 31) {
            CHECK(sizeOf(*rows[0]).y < 30);  // a town: one line, its count beside the name
            CHECK(rows[0]->IsClassSet("open") && !rows[2]->IsClassSet("open") && !rows[1]->IsClassSet("town"));
        }
        CHECK_EQ(int(uikit::shownOf(*d, ".n").size()), 30);
        // 3.0.27-beta.94: a press on the hint's own words is the field's (they lie over it)
        const Rml::Vector2f at = hint->GetAbsoluteOffset(Rml::BoxArea::Border) + sizeOf(*hint) * 0.5f;
        d->GetContext()->ProcessMouseMove(int(at.x), int(at.y), 0);
        d->GetContext()->ProcessMouseButtonDown(0, 0);
        d->GetContext()->ProcessMouseButtonUp(0, 0);
        CHECK(d->GetContext()->GetFocusElement() == input);
        d->GetContext()->ProcessTextInput("кни");
        rmlhost::update();
        CHECK_EQ(s.query, Rml::String("кни"));
        CHECK(uikit::shownOf(*d, ".ph").empty());
        rmlhost::close(d);
    }
}
