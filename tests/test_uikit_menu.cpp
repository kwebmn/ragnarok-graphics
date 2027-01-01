// 3.0.29-beta.58 (the audit 31.12, task 16): the game's menu and its two death screens as RmlUi lays them out
// (uikit/menu_live) - where the painted card had its buttons, their words whole in each language, «Клавіші» within the
// screen
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "core/settings/strings.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/in_sight.hpp"
#include "uikit/menu_live.hpp"
#include "uikit/model.hpp"
#include "uikit/ui_check.hpp"

using namespace uagfx;
namespace mw = uagfx::menuwin;
namespace ml = uagfx::uikit::menu;
namespace uicheck = uagfx::uikit::uicheck;
using mw::Kind;
using settings::Lang;
using settings::Text;

namespace {

constexpr Lang kLangs[] = {Lang::Uk, Lang::Ru, Lang::En};

struct Card {
    ml::Shown shown;
    ml::Model m;
    Rml::String ground = "#10141cf0";
    Rml::ElementDocument* doc = nullptr;
    std::vector<int> pressed;
    Lang lang = Lang::Uk;
    float scale = 1;
    int screen = 1080;

    explicit Card(Kind kind, bool keys = false) {
        shown.kind = kind, shown.keys = keys;
        shown.focus = keys ? 0 : mw::firstFocus(kind);
        shown.enter = "Enter", shown.esc = "Esc";
    }
    Card(const Card&) = delete;
    ~Card() { rmlhost::close(doc); }
    void lay() {
        m = ml::modelOf(shown, [this](Text t) { return std::string(settings::tr(lang, t)); }, scale, screen);
        if (!doc) {
            std::string error;
            doc = rmlhost::load(ml::rml(), [this](Rml::DataModelConstructor& c) {
                c.Bind("ground", &ground);
                ml::bind(c, m);
                uikit::on(c, "menu_press", [this](int i) { pressed.push_back(i); });
            }, 100, 20, &error);
            CHECK_EQ(error, std::string());
            doc->SetDpScale(scale);
        }
        rmlhost::update();
    }
    std::vector<panel::Box> boxes(const char* selector) const {
        std::vector<panel::Box> out;
        for (Rml::Element* e : uikit::shownOf(*doc, selector)) {
            const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border);
            const Rml::Vector2f size = e->GetBox().GetSize(Rml::BoxArea::Border);
            const Rml::Vector2f own = doc->GetAbsoluteOffset(Rml::BoxArea::Border);
            out.push_back({at.x - own.x, at.y - own.y, size.x, size.y});
        }
        return out;
    }
    std::vector<std::string> words(const char* selector) const {
        std::vector<std::string> out;
        for (Rml::Element* e : uikit::shownOf(*doc, selector)) out.push_back(e->GetInnerRML());
        return out;
    }
    panel::Box glass() const {
        const Rml::Vector2f size = doc->GetBox().GetSize(Rml::BoxArea::Border);
        return {0, 0, size.x, size.y};
    }
};

bool near(float a, float b) { return std::abs(a - b) <= 1.0f; }

}  // namespace

// The card as it was painted: 320 wide, the title's 28 and 10 under it, buttons 38 high and 8 apart, 16 in; the ways
// out and «Повернутися» 10 more apart
TEST(uikit_menu_stands_as_it_was_painted) {
    for (const Kind kind : {Kind::Alive, Kind::Dead, Kind::DeadToken}) {
        Card c(kind);
        c.lay();
        const std::vector<mw::Action> all = mw::actions(kind);
        const std::vector<panel::Box> buttons = c.boxes(".mnb");
        CHECK_EQ(buttons.size(), all.size());
        float y = 16 + 28 + 10;
        for (size_t i = 0; i < buttons.size() && i < all.size(); ++i) {
            if (i > 0) y += 8 + (mw::groupStart(kind, all[i]) ? 10.0f : 0.0f);
            CHECK(near(buttons[i].x, 16) && near(buttons[i].w, 288) && near(buttons[i].y, y) && near(buttons[i].h, 38));
            y += 38;
        }
        CHECK(near(c.glass().w, 320) && near(c.glass().h, y + 16));
        const Text title = kind == Kind::Alive ? Text::MenuTitle : Text::MenuDead;
        CHECK_EQ(c.words(".mnt")[0], std::string(settings::tr(Lang::Uk, title)));
        CHECK_EQ(c.boxes(".mnb.first").size(), size_t(kind == Kind::Alive ? 0 : 1));  // the death's way on in gold
        CHECK(c.boxes(".mnh").empty() && c.boxes(".mnk").empty());
    }
}

// What presses it: Enter beside the one the arrows stand on, Esc beside the last; each answers by its number, and the
// arrows' frame moves none of the words
TEST(uikit_menu_keys_and_presses) {
    Card c(Kind::Alive);
    c.lay();
    CHECK((c.words(".mnbk") == std::vector<std::string>{"Esc"}));  // «Повернутися до гри»'s own alone
    const std::vector<panel::Box> before = c.boxes(".mnbw");
    c.shown.focus = 2;
    c.lay();
    CHECK((c.words(".mnbk") == std::vector<std::string>{"Enter", "Esc"}));
    CHECK_EQ(c.boxes(".mnb.on").size(), size_t(1));
    const std::vector<panel::Box> after = c.boxes(".mnbw");
    for (size_t i = 0; i < before.size() && i < after.size(); ++i)
        CHECK(before[i].x == after[i].x && before[i].y == after[i].y);
    const std::vector<Rml::Element*> buttons = uikit::shownOf(*c.doc, ".mnb");
    for (Rml::Element* b : buttons) b->Click();
    std::vector<int> each(buttons.size());
    for (size_t i = 0; i < each.size(); ++i) each[i] = int(i);
    CHECK(c.pressed == each);
}

// No word cut, in any language, with the keyboard's keys and with the controller's buttons, wherever the arrows stand
TEST(uikit_menu_words_have_room) {
    rmlhost::plex(true);
    for (const Kind kind : {Kind::Alive, Kind::Dead, Kind::DeadToken})
        for (const Lang lang : kLangs)
            for (int i = 0; i < int(mw::actions(kind).size()); ++i) {
                Card c(kind);
                c.lang = lang, c.shown.focus = i;
                c.lay();
                for (const uicheck::Word& w : uicheck::words(c.doc, {0.45f, 0.45f, 0.45f})) {
                    if (w.cut) std::printf("cut: %s\n", w.text.c_str());
                    CHECK(!w.cut);
                }
                for (const panel::Box& b : c.boxes(".mnb")) CHECK(near(b.h, 38));
            }
    rmlhost::plex(false);
}

// The death's last hits over its buttons: the card wider, the last one bold; a long one goes on in a second line, its
// numbers not lost
TEST(uikit_menu_the_deaths_last_hits) {
    rmlhost::plex(true);
    Card c(Kind::Dead);
    c.shown.hitsTitle = "Останні удари · 2207 шкоди";
    c.shown.hits = {"Snowier · удар · 291 · 0,0 с до того", "Ice Titan · удар · 205 · 0,4 с до того"};
    c.lay();
    CHECK(near(c.glass().w, 420));
    CHECK_EQ(c.words(".mnhr").size(), size_t(2));
    CHECK_EQ(c.boxes(".mnhr.last").size(), size_t(1));
    const std::vector<panel::Box> box = c.boxes(".mnh"), buttons = c.boxes(".mnb");
    CHECK(box.size() == 1 && near(box[0].y, 54) && near(box[0].h, 24 + 2 * 19 + 8));  // as it was painted
    CHECK(box.size() == 1 && near(buttons[0].y, 54 + 70 + 10));
    c.shown.hits[1] = "Bloody Knight · #1234 Brandish Spear та ще кілька слів · 12 205 · 10,4 с до того";
    c.lay();
    const std::vector<panel::Box> rows = c.boxes(".mnhr");
    CHECK(rows.size() == 2 && near(rows[1].h, 2 * 19));
    for (const uicheck::Word& w : uicheck::words(c.doc, {0.45f, 0.45f, 0.45f})) CHECK(!w.cut);
    c.shown.hits.clear();
    c.lay();
    CHECK(c.boxes(".mnh").empty() && near(c.glass().w, 320));
    rmlhost::plex(false);
}

// «Клавіші»: the keys in a column of their own, what they do beside it, no word cut; on a screen too low for them the
// list scrolls and «Назад» stays on the screen
TEST(uikit_menu_the_keys) {
    rmlhost::plex(true);
    for (const Lang lang : kLangs) {
        Card c(Kind::Alive, true);
        c.lang = lang;
        c.shown.lines = mw::keyLines(settings::tr(lang, Text::MainKeysList));
        c.lay();
        CHECK(near(c.glass().w, 560));
        CHECK_EQ(c.words(".mnkr").size(), c.shown.lines.size());
        CHECK_EQ(c.words(".mnb").size(), size_t(1));
        CHECK(c.glass().h > 400);  // the whole list on a screen tall enough
        const std::vector<panel::Box> keys = c.boxes(".mnkk"), what = c.boxes(".mnkw");
        CHECK(!keys.empty() && !what.empty());
        for (const panel::Box& k : keys) CHECK(near(k.w, 180) && near(k.x, 16));
        for (const panel::Box& w : what) CHECK(w.x + w.w <= 560 - 16 + 1);
        for (const uicheck::Word& w : uicheck::words(c.doc, {0.45f, 0.45f, 0.45f})) CHECK(!w.cut);
        c.screen = 400;  // the whole window on a screen 400 high
        c.lay();
        CHECK(c.glass().h <= 400 && c.glass().h > 380);
        Rml::Element* list = c.doc->GetElementById("keys");
        CHECK(list && list->GetScrollHeight() > list->GetClientHeight() + 50);
        const std::vector<panel::Box> back = c.boxes(".mnb");
        CHECK(back.size() == 1 && back[0].y + back[0].h <= 400 - 8);
    }
    rmlhost::plex(false);
}
