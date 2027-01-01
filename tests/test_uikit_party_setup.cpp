// 3.0.29-beta.58 (the audit 31.12, task 16): the party's settings as RmlUi lays them out (uikit/party_setup_live) -
// where the painted card had them, each choice told by the game's row, the words whole in each language
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "core/settings/strings.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/in_sight.hpp"
#include "uikit/model.hpp"
#include "uikit/party_setup_live.hpp"
#include "uikit/ui_check.hpp"

using namespace uagfx;
namespace ps = uagfx::partysetup;
namespace pl = uagfx::uikit::partysetup;
namespace uicheck = uagfx::uikit::uicheck;
using settings::Lang;
using settings::Text;

namespace {

struct Card {
    ps::Show sh;
    pl::Model m;
    Rml::String ground = "#10141cf0";
    Rml::ElementDocument* doc = nullptr;
    std::vector<std::pair<int, int>> chosen;
    int ok = 0, cancel = 0;
    Lang lang = Lang::Uk;
    std::string okKey, cancelKey = "Esc";

    Card() = default;
    Card(const Card&) = delete;
    ~Card() { rmlhost::close(doc); }
    void lay() {
        m = pl::modelOf(sh, [this](Text t) { return std::string(settings::tr(lang, t)); }, okKey, cancelKey);
        if (!doc) {
            std::string error;
            doc = rmlhost::load(pl::rml(), [this](Rml::DataModelConstructor& c) {
                c.Bind("ground", &ground);
                pl::bind(c, m);
                uikit::on(c, "party_choose", [this](int row, int choice) { chosen.push_back({row, choice}); });
                uikit::on(c, "party_ok", [this] { ++ok; });
                uikit::on(c, "party_cancel", [this] { ++cancel; });
            }, 100, 20, &error);
            CHECK_EQ(error, std::string());
        }
        rmlhost::update();
    }
    std::vector<panel::Box> boxes(const char* selector) const {
        std::vector<panel::Box> out;
        const Rml::Vector2f own = doc->GetAbsoluteOffset(Rml::BoxArea::Border);
        for (Rml::Element* e : uikit::shownOf(*doc, selector)) {
            const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border);
            const Rml::Vector2f size = e->GetBox().GetSize(Rml::BoxArea::Border);
            out.push_back({at.x - own.x, at.y - own.y, size.x, size.y});
        }
        return out;
    }
    std::vector<std::string> words(const char* selector) const {
        std::vector<std::string> out;
        for (Rml::Element* e : uikit::shownOf(*doc, selector)) out.push_back(e->GetInnerRML());
        return out;
    }
    void click(const char* selector) const {
        for (Rml::Element* e : uikit::shownOf(*doc, selector)) e->Click();
    }
};

bool near(float a, float b) { return std::abs(a - b) <= 1.0f; }

}  // namespace

// The card as it was painted: 420 wide, 18 in; a row's name 20, its two choices 34 high and 10 apart
TEST(uikit_party_setup_stands_as_it_was_painted) {
    Card c;
    c.sh.values[0] = 1;
    c.lay();
    const Rml::Vector2f size = c.doc->GetBox().GetSize(Rml::BoxArea::Border);
    CHECK(near(size.x, 420));
    const std::vector<panel::Box> names = c.boxes(".pstn"), choices = c.boxes(".psto"), buttons = c.boxes(".btn");
    CHECK(names.size() == 3 && choices.size() == 6 && buttons.size() == 2);
    for (size_t r = 0; r < 3 && choices.size() == 6; ++r) {
        const float y = 18 + 32 + 4 + float(r) * (20 + 2 + 34 + 10);
        CHECK(near(names[r].y, y) && near(names[r].x, 18));
        for (size_t i = 0; i < 2; ++i) {
            const panel::Box& b = choices[2 * r + i];
            CHECK(near(b.y, y + 22) && near(b.h, 34) && near(b.w, 187) && near(b.x, 18 + float(i) * 197));
        }
    }
    CHECK(near(buttons[0].h, 38) && near(buttons[0].w, 187) && near(buttons[1].x, 18 + 197));
    CHECK_EQ(c.boxes(".psto.on").size(), size_t(3));  // each row's own
    CHECK(c.boxes(".psto.on")[0].x > 200 && c.boxes(".psto.on")[1].x < 200);
    CHECK(c.boxes(".pstw").empty() && c.boxes(".fixed").empty() && c.boxes(".lit").empty());
}

// A choice is told by the game's row, whichever rows are shown; OK and cancel
TEST(uikit_party_setup_presses) {
    Card c;
    c.sh.present[0] = false;  // a party being made: the game makes no experience row
    c.lay();
    c.click(".psto");
    CHECK((c.chosen == std::vector<std::pair<int, int>>{{1, 0}, {1, 1}, {2, 0}, {2, 1}}));
    c.click(".btn.main");
    CHECK(c.ok == 1 && c.cancel == 0);
    c.click(".btn.two");
    CHECK(c.ok == 1 && c.cancel == 1);
    c.chosen.clear();
    c.sh.present[0] = true, c.sh.thingsFixed = true;  // a party already
    c.lay();
    c.click(".psto");
    CHECK((c.chosen == std::vector<std::pair<int, int>>{{0, 0}, {0, 1}}));
    CHECK_EQ(c.words(".pstw").size(), size_t(1));
    CHECK(c.boxes(".fixed").empty());
    c.sh.canChange = false;  // not its leader
    c.lay();
    CHECK_EQ(c.boxes(".fixed").size(), size_t(1));
    CHECK_EQ(c.words(".pstw")[0], std::string(settings::tr(Lang::Uk, Text::PartyLeaderOnly)));
}

// The controller's row: a brighter frame, nothing moved by it
TEST(uikit_party_setup_the_controllers_row) {
    Card c;
    c.lay();
    const std::vector<panel::Box> before = c.boxes(".psto");
    c.sh.focus = ps::stepped(c.sh, 1);
    c.lay();
    CHECK_EQ(c.boxes(".lit").size(), size_t(1));
    const std::vector<panel::Box> after = c.boxes(".psto");
    CHECK_EQ(before.size(), after.size());
    for (size_t i = 0; i < before.size() && i < after.size(); ++i)
        CHECK(before[i].x == after[i].x && before[i].y == after[i].y && before[i].h == after[i].h);
}

TEST(uikit_party_setup_words_have_room) {
    rmlhost::plex(true);
    for (const Lang lang : {Lang::Uk, Lang::Ru, Lang::En})
        for (int as = 0; as < 3; ++as) {
            Card c;
            c.lang = lang;
            c.sh.thingsFixed = as > 0, c.sh.canChange = as < 2;
            c.sh.values[0] = c.sh.values[1] = c.sh.values[2] = as % 2;
            c.okKey = "Enter";
            c.lay();
            for (const uicheck::Word& w : uicheck::words(c.doc, {0.45f, 0.45f, 0.45f})) {
                if (w.cut) std::printf("cut: %s\n", w.text.c_str());
                CHECK(!w.cut);
            }
            for (const panel::Box& b : c.boxes(".btn")) CHECK(near(b.h, 38));
        }
    rmlhost::plex(false);
}
