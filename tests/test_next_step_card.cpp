// 3.0.27-beta.89: «Что дальше», the card and its window as they are laid out, in the three languages: every
// step's words on the card, nothing cut, the card no taller than the room under the minimap; the six
// professions in two rows
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "core/next_step.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/in_sight.hpp"

using namespace uagfx;
using settings::Lang;
using settings::Text;

namespace {

// As the source has it, its bindings in place (client_markups takes them out)
std::string markup(const std::string& mark) {
    std::ifstream in(std::string(UAGFX_SOURCE_DIR) + "/src/win/next_step.cpp");
    std::stringstream all;
    all << in.rdbuf();
    const std::string text = all.str(), open = "R\"RML(", end = ")RML\"";
    for (size_t at = text.find(open); at != std::string::npos; at = text.find(open, at + 1)) {
        const std::string rml = text.substr(at + open.size(), text.find(end, at) - at - open.size());
        if (rml.find(mark) != std::string::npos) return rml;
    }
    return std::string();
}

struct Shown {
    Rml::String head, of = "8 / 8", title, body, button, hide, ground = "#0f131bf2";
    bool counted = true;
    std::vector<Rml::String> segments = std::vector<Rml::String>(8, "left");
};

// The least and the greatest edge of an element inside the document
bool inside(Rml::Element& root, Rml::Element& e) {
    const Rml::Vector2f at = e.GetAbsoluteOffset(Rml::BoxArea::Border) - root.GetAbsoluteOffset(Rml::BoxArea::Border);
    const Rml::Vector2f size = e.GetBox().GetSize(Rml::BoxArea::Border);
    const Rml::Vector2f all = root.GetBox().GetSize(Rml::BoxArea::Border);
    return at.x >= 0 && at.y >= 0 && at.x + size.x <= all.x + 0.5f && at.y + size.y <= all.y + 0.5f;
}

struct Job {
    Rml::String name, line, town, pic;
};

}  // namespace

TEST(next_step_card_holds_every_steps_words) {
    using namespace nextstep;
    const std::string rml = markup("class=\"nsc\"");
    CHECK(!rml.empty());
    std::vector<std::pair<Text, Text>> cards = {
        {Text::NextEnterTitle, Text::NextEnterBody},     {Text::NextTrainTitle, Text::NextTrainBody},
        {Text::NextTrainTitle, Text::NextLessonBody},    {Text::NextTrainTitle, Text::NextPracticeBody},
        {Text::NextTrainTitle, Text::NextFieldBody},     {Text::NextFightTitle, Text::NextFightBody},
        {Text::NextWearTitle, Text::NextWearBody},       {Text::NextPointsTitle, Text::NextPointsBody},
        {Text::NextBasicTitle, Text::NextBasicBody},     {Text::NextJobTitle, Text::NextJobAway},
        {Text::NextChooseTitle, Text::NextChooseBody},   {Text::NextLevelTitle, Text::NextLevelBody},
        {kGuilds[4].talk, Text::NextGuildBody},          {kGuilds[4].talk, Text::NextOutFinal}};
    const Text buttons[] = {Text::NextWay,        Text::NextFightWay,  Text::NextWearOpen, Text::NextPointsOpen,
                            Text::NextBasicOpen, Text::NextJobWay,    Text::NextChooseOpen};
    for (const Lang l : {Lang::En, Lang::Uk, Lang::Ru}) {
        rmlhost::context(1280, 720);
        Shown c;
        c.head = settings::tr(l, Text::NextHead);
        c.hide = settings::tr(l, Text::NextHide);
        std::string error;
        Rml::ElementDocument* d = rmlhost::load(rml, [&c](Rml::DataModelConstructor& m) {
            m.RegisterArray<std::vector<Rml::String>>();
            m.Bind("head", &c.head);
            m.Bind("of", &c.of);
            m.Bind("title", &c.title);
            m.Bind("body", &c.body);
            m.Bind("button", &c.button);
            m.Bind("hide", &c.hide);
            m.Bind("ground", &c.ground);
            m.Bind("counted", &c.counted);
            m.Bind("segments", &c.segments);
        }, 0, 0, &error);
        if (!error.empty()) std::printf("  %s\n", error.c_str());
        CHECK_EQ(error, std::string());
        if (!d) return;
        for (const auto& [title, body] : cards) {
            c.title = settings::fmt(settings::tr(l, title), {"12"});
            c.body = settings::fmt(settings::tr(l, body), {"Prontera Field 08"});
            c.button = settings::tr(l, Text::NextWay);
            rmlhost::update();
            const int h = int(d->GetBox().GetSize(Rml::BoxArea::Border).y);
            if (h > 215) std::printf("  %d high: %s\n", h, c.body.c_str());
            CHECK(h > 60 && h <= 215);
            CHECK_EQ(int(uikit::shownOf(*d, ".p div").size()), 8);
        }
        for (const Text b : buttons) {  // the longest pair on one line, inside the card
            c.button = settings::tr(l, b);
            rmlhost::update();
            const auto shown = uikit::shownOf(*d, ".btn");
            CHECK_EQ(int(shown.size()), 2);
            for (Rml::Element* e : shown) {
                const bool one = e->GetBox().GetSize(Rml::BoxArea::Border).y < 30;
                if (!one || !inside(*d, *e)) std::printf("  a button too long: %s\n", c.button.c_str());
                CHECK(one && inside(*d, *e));
            }
        }
        rmlhost::close(d);
    }
}

TEST(next_step_window_shows_six_professions) {
    using namespace nextstep;
    const std::string rml = markup("class=\"lw nsw\"");
    CHECK(!rml.empty());
    for (const Lang l : {Lang::En, Lang::Uk, Lang::Ru}) {
        rmlhost::context(1280, 720);
        bool choice = true;
        int at = 0;
        Rml::String head = settings::tr(l, Text::NextHead), title = settings::tr(l, Text::NextChooseAsk),
                    body = settings::tr(l, Text::NextChooseLead), note = settings::tr(l, Text::NextChooseNote),
                    yes = settings::tr(l, kGuilds[0].become), no = settings::tr(l, Text::NextLater), ground = "#10141c";
        std::vector<Job> jobs;
        for (const Guild& g : kGuilds)
            jobs.push_back({settings::tr(l, g.name), settings::tr(l, g.line), settings::tr(l, g.town), "x.png"});
        std::string error;
        Rml::ElementDocument* d = rmlhost::load(rml, [&](Rml::DataModelConstructor& m) {
            if (auto j = m.RegisterStruct<Job>()) {
                j.RegisterMember("name", &Job::name);
                j.RegisterMember("line", &Job::line);
                j.RegisterMember("town", &Job::town);
                j.RegisterMember("pic", &Job::pic);
            }
            m.RegisterArray<std::vector<Job>>();
            m.Bind("jobs", &jobs);
            m.Bind("at", &at);
            m.Bind("choice", &choice);
            m.Bind("head", &head);
            m.Bind("title", &title);
            m.Bind("body", &body);
            m.Bind("note", &note);
            m.Bind("yes", &yes);
            m.Bind("no", &no);
            m.Bind("ground", &ground);
        }, 0, 0, &error);
        if (!error.empty()) std::printf("  %s\n", error.c_str());
        CHECK_EQ(error, std::string());
        if (!d) return;
        rmlhost::update();
        const auto shown = uikit::shownOf(*d, ".job");
        CHECK_EQ(int(shown.size()), 6);
        if (shown.size() == 6) {
            CHECK(shown[0]->GetAbsoluteTop() == shown[2]->GetAbsoluteTop());  // three to a row
            CHECK(shown[3]->GetAbsoluteTop() > shown[0]->GetAbsoluteTop() + 90);
            CHECK(shown[0]->IsClassSet("on") && !shown[1]->IsClassSet("on"));
            for (Rml::Element* e : shown) {
                CHECK(inside(*d, *e));
                Rml::ElementList words;
                e->GetElementsByClassName(words, "words");
                CHECK_EQ(int(words.size()), 1);
                if (words.size() == 1) CHECK(inside(*e, *words[0]));
            }
        }
        CHECK(d->GetBox().GetSize(Rml::BoxArea::Border).y < 480);
        choice = false;  // the first question: neither the six nor their note
        rmlhost::update();
        CHECK(uikit::shownOf(*d, ".job").empty());
        CHECK_EQ(int(uikit::shownOf(*d, ".btn").size()), 2);
        CHECK(d->GetBox().GetSize(Rml::BoxArea::Border).x < 420);
        rmlhost::close(d);
    }
}
