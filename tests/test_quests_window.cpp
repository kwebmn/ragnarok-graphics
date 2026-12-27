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
    int percent = 0;
};

struct Model {
    Rml::String title, empty, over, heading, body, note, npc, place, way, more, lag, ground = "#0f131bf2";
    std::vector<Rml::String> tabs;
    std::vector<Quest> quests;
    int tab = 0, at = 0;
};

Rml::ElementDocument* load(Model& s, std::string& error) {
    return rmlhost::load(markup(), [&s](Rml::DataModelConstructor& m) {
        if (auto q = m.RegisterStruct<Quest>()) {
            q.RegisterMember("name", &Quest::name);
            q.RegisterMember("step", &Quest::step);
            q.RegisterMember("percent", &Quest::percent);
        }
        m.RegisterArray<std::vector<Rml::String>>();
        m.RegisterArray<std::vector<Quest>>();
        m.Bind("title", &s.title);
        m.Bind("tabs", &s.tabs);
        m.Bind("tab", &s.tab);
        m.Bind("quests", &s.quests);
        m.Bind("at", &s.at);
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
