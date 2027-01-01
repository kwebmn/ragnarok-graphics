// The homunculus' and the mercenary's windows as RmlUi lays them out (uikit/companion_live): each button and each
// skill's row is found where it is drawn, the words have room in each language, the controller's buttons stand in for
// the link below
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include <RmlUi/Core/ElementUtilities.h>

#include "core/merc_packet.hpp"
#include "core/settings/strings.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/companion_live.hpp"
#include "uikit/in_sight.hpp"
#include "uikit/ui_check.hpp"

using namespace uagfx;
namespace cp = uagfx::companion;
namespace cl = uagfx::uikit::companion;
namespace uicheck = uagfx::uikit::uicheck;
using cp::Hit;
using cp::Part;
using cp::Who;
using settings::Lang;
using settings::Text;

namespace {

constexpr Lang kLangs[] = {Lang::Uk, Lang::Ru, Lang::En};

cp::Texts texts(Who who, Lang in = Lang::Uk) {
    const auto say = [in](Text text) { return std::string(settings::tr(in, text)); };
    cp::Texts t;
    const bool homun = who == Who::Homun;
    t.title = say(homun ? Text::HomunTitle : Text::MercSpearman), t.level = say(Text::PetLevel);
    t.remove = say(homun ? Text::HomunDelete : Text::MercDismiss);
    t.skillsHead = say(homun ? Text::HomunSkillsHead : Text::HomunSkills), t.skillLevel = say(Text::MercLevelShort);
    t.feed = say(Text::PetFeed), t.hunger = say(Text::PetHunger), t.closeness = say(Text::PetIntimacy);
    t.close = say(Text::HomunClose1);
    t.facts[0] = say(Text::MercEnds), t.facts[1] = say(Text::MercLoyalty), t.facts[2] = say(Text::MercSummons);
    t.facts[3] = say(Text::MercKills);
    t.use = say(Text::SkillsPadUse), t.raise = say(Text::SkillsPadRaise), t.shut = say(Text::SkillsPadClose);
    return t;
}

cp::Skill skill(const std::string& name, int level, int use, bool up = false, bool usable = true) {
    cp::Skill k;
    k.name = name, k.level = level, k.use = use, k.up = up, k.usable = usable;
    return k;
}

cp::Info homunculus() {
    cp::Info i;
    i.name = "Lif", i.level = 12, i.hp = 50, i.maxHp = 100, i.sp = 5, i.maxSp = 20;
    i.exp = 1234567, i.maxExp = 2000000, i.hunger = 75, i.intimacy = 11, i.points = 2, i.delay = 1500;
    i.skills = {skill("Healing Touch", 3, 2, true), skill("Avoid", 1, 1)};
    return i;
}

cp::Info mercenary() {
    cp::Info i;
    i.who = Who::Merc, i.kind = cp::Kind::Spearman;
    i.name = "Mina", i.level = 5, i.hp = 300, i.maxHp = 1200, i.sp = 5, i.maxSp = 20;
    i.ends = "01.01 12:30", i.loyalty = 12, i.summons = 3, i.kills = 48;
    i.skills = {skill("Pierce", 2, 2), skill("Provoke", 3, 3, true, false)};
    return i;
}

struct Window {
    cp::Info i;
    cp::Show sh;
    cp::Texts t;
    cl::Model m;
    Rml::ElementDocument* doc = nullptr;
    cp::Layout L;

    explicit Window(cp::Info of, float scale = 1, Lang in = Lang::Uk)
        : i(std::move(of)), t(texts(i.who, in)), scale(scale) {}
    Window(const Window&) = delete;
    ~Window() { rmlhost::close(doc); }
    void lay() {
        const uikit::Sources from = {[](const panel::Picture*) { return std::string("icon"); },
                                     [](int, float h, float& w) {
                                         w = h;
                                         return std::string("badge");
                                     }};
        cl::fill(m, i, sh, t, scale, from);
        if (!doc) {
            std::string error;
            doc = rmlhost::load(cl::rml(), [this](Rml::DataModelConstructor& c) { cl::bind(c, m); }, 100, 80, &error);
            CHECK_EQ(error, std::string());
        }
        rmlhost::update();
        CHECK(cl::refit(doc, L));
    }
    std::vector<std::string> words(const char* selector) const {
        std::vector<std::string> out;
        for (Rml::Element* e : uikit::shownOf(*doc, selector)) out.push_back(e->GetInnerRML());
        return out;
    }
    panel::Box box(Part part, int index = -1) const { return panel::spotOf(L, Hit{part, index}); }
    Hit at(const panel::Box& b) const {
        return panel::hitAt(L, b.x + b.w / 2, b.y + b.h / 2, Hit{Part::Body, -1});
    }

private:
    float scale;
};

bool near(float a, float b, float within = 1) { return std::abs(a - b) <= within; }

}  // namespace

// 3.0.18-beta.98: ×, «Нагодувати», a skill's «+», ‹ ›, its row and «Видалити»
TEST(uikit_homunculus_each_part_is_found_where_it_is_drawn) {
    Window w(homunculus());
    w.lay();
    CHECK(near(float(w.L.w), 320, 2.5f));
    for (const Hit hit : {Hit{Part::Close}, Hit{Part::Title}, Hit{Part::Feed}, Hit{Part::Remove}, Hit{Part::Plus, 0},
                          Hit{Part::Less, 0}, Hit{Part::More, 0}})
        CHECK(w.at(panel::spotOf(w.L, hit)) == hit);
    const panel::Box row = w.box(Part::Skill, 1);
    CHECK((panel::hitAt(w.L, row.x + 20, row.y + row.h / 2, Hit{Part::Body, -1}) == Hit{Part::Skill, 1}));
    CHECK(w.box(Part::Plus, 1).w == 0);                                   // cannot rise: no «+» to press
    CHECK(w.box(Part::Less, 1).w == 0 && w.box(Part::More, 1).w == 0);    // its first level: none to choose
    CHECK(row.y > w.box(Part::Skill, 0).y && w.box(Part::Remove).y > row.y);
    CHECK(w.box(Part::Less, 0).x < w.box(Part::More, 0).x && w.box(Part::More, 0).x < w.box(Part::Plus, 0).x);
    CHECK_EQ(w.words(".slv")[0], settings::fmt(w.t.skillLevel, {"2/3"}));
    CHECK_EQ(w.words(".shd")[0], settings::fmt(w.t.skillsHead, {"2"}));
    CHECK_EQ(w.words(".bl").size(), size_t(4));
    CHECK_EQ(w.words(".fv.love").size(), size_t(1));
    CHECK_EQ(w.words(".cst").size(), size_t(8));
}

// The mercenary's: four facts, neither a meal nor «+»; a skill only told of by the server has no use level to choose
TEST(uikit_mercenary_each_part_is_found_where_it_is_drawn) {
    Window w(mercenary());
    w.lay();
    for (const Hit hit :
         {Hit{Part::Close}, Hit{Part::Title}, Hit{Part::Remove}, Hit{Part::Less, 0}, Hit{Part::More, 0}})
        CHECK(w.at(panel::spotOf(w.L, hit)) == hit);
    CHECK(w.box(Part::Feed).w == 0 && w.box(Part::Plus, 0).w == 0 && w.box(Part::Plus, 1).w == 0);
    CHECK(w.box(Part::Less, 1).w == 0 && w.box(Part::Skill, 1).w > 200);
    CHECK_EQ(w.words(".f").size(), size_t(4));
    CHECK_EQ(w.words(".fv.gold")[0], w.i.ends);
    CHECK_EQ(w.words(".bl").size(), size_t(2));
    CHECK_EQ(w.words(".shd")[0], w.t.skillsHead);
}

// A list that became shorter leaves no row of the one before; none at all: a dash
TEST(uikit_companion_skills_come_and_go) {
    Window w(homunculus());
    w.lay();
    const int two = w.L.h;
    w.i.skills.pop_back();
    w.lay();
    CHECK_EQ(w.words(".sk").size(), size_t(1));
    const int one = w.L.h;
    CHECK(one < two);
    w.i.skills.clear();
    w.lay();
    CHECK(w.words(".sk").empty() && w.box(Part::Skill, 0).w == 0);
    CHECK_EQ(w.words(".dash").size(), size_t(1));
    CHECK_EQ(w.L.h, one);
    w.i = homunculus();
    w.lay();
    CHECK_EQ(w.L.h, two);
}

// What is pointed at is lit, the part of a row apart from the row; under the controller its own place alone
TEST(uikit_companion_lit_places) {
    Window w(homunculus());
    w.sh.over = {Part::More, 0};
    w.lay();
    CHECK(w.words(".ar.hot").size() == 1 && w.words(".sk.hot").empty());
    w.sh.over = {Part::Skill, 1};
    w.lay();
    CHECK(w.words(".ar.hot").empty() && w.words(".sk.hot").size() == 1 && w.words(".sk.pad").empty());
    w.sh.over = {Part::Feed, -1};
    w.lay();
    CHECK(w.words(".feed.hot").size() == 1 && w.words(".feed.focus").empty());
    w.sh.over = {}, w.sh.pad = true;
    w.lay();
    CHECK(w.words(".feed.focus").size() == 1 && w.words(".sk.pad").empty());
    w.sh.row = 1;
    w.lay();
    CHECK(w.words(".feed.focus").empty() && w.words(".sk.pad").size() == 1);
}

// 3.0.29-beta.58: the controller's buttons where «Видалити» is for the mouse - the window as high with them
TEST(uikit_companion_controllers_buttons) {
    for (const cp::Info& who : {homunculus(), mercenary()}) {
        Window w(who);
        w.lay();
        const int high = w.L.h;
        CHECK(w.words(".pb").empty());
        w.sh.pad = true, w.sh.row = 0;
        w.lay();
        CHECK_EQ(w.L.h, high);
        CHECK(w.box(Part::Remove).w == 0);
        const std::vector<std::string> buttons = w.words(".pb span");
        const bool homun = who.who == Who::Homun;
        CHECK_EQ(buttons.size(), size_t(homun ? 3 : 2));
        CHECK_EQ(buttons.front(), w.t.use);
        CHECK_EQ(buttons.back(), w.t.shut);
        if (!homun) continue;
        CHECK_EQ(buttons[1], w.t.raise);
        w.sh.row = 1;  // cannot rise
        w.lay();
        CHECK_EQ(w.words(".pb span").size(), size_t(2));
        w.i.skills[1].level = 0;  // 3.0.29-beta.59: not learned - nothing to use, only the way out
        w.lay();
        CHECK((w.words(".pb span") == std::vector<std::string>{w.t.shut}));
        w.sh.row = -1;
        w.lay();
        CHECK_EQ(w.words(".pb span").front(), w.t.feed);
    }
}

// In the interface's own letters: every word whole, in three languages and two sizes, the longest skills' names too
TEST(uikit_companion_words_have_room) {
    rmlhost::plex(true);
    std::vector<std::string> names[2];
    for (int id = 8001; id <= 8016; ++id) names[0].push_back(cp::skillName(id));
    for (int id = 8201; id <= 8240; ++id)
        if (const std::string name = mercpacket::skillName(id); !name.empty()) names[1].push_back(name);
    CHECK(names[1].size() > 20);
    for (const Lang in : kLangs)
        for (const float scale : {1.0f, 1.5f})
            for (const cp::Info& who : {homunculus(), mercenary()}) {
                Window w(who, scale, in);
                w.i.skills.clear();
                for (const std::string& name : names[int(who.who)]) w.i.skills.push_back(skill(name, 10, 9, true));
                for (const bool pad : {false, true}) {
                    w.sh.pad = pad, w.sh.row = pad ? 0 : -1;
                    w.lay();
                    for (Rml::Element* e : uikit::shownOf(
                             *w.doc, ".skn, .cn, .clv, .title, .shd, .k, .v, .fv, .rm, .pb span")) {
                        const float has = e->GetBox().GetSize(Rml::BoxArea::Content).x;
                        const float needs = float(Rml::ElementUtilities::GetStringWidth(e, e->GetInnerRML()));
                        if (needs > has + 1)
                            std::printf("cut: %s (%.0f of %.0f)\n", e->GetInnerRML().c_str(), double(has),
                                        double(needs));
                        CHECK(needs <= has + 1);
                    }
                    const float middle = float(w.L.w) / 2, edge = 16 * scale;
                    for (Rml::Element* e : uikit::shownOf(*w.doc, ".pb")) {
                        const float x = e->GetAbsoluteOffset(Rml::BoxArea::Border).x -
                                        w.doc->GetAbsoluteOffset(Rml::BoxArea::Border).x;
                        const float wide = e->GetBox().GetSize(Rml::BoxArea::Border).x;
                        CHECK(x >= edge - 1 && x + wide <= 2 * middle - edge + 1);
                    }
                    for (const uicheck::Word& word : uicheck::words(w.doc, {0.4f, 0.4f, 0.4f})) CHECK(!word.cut);
                }
            }
    rmlhost::plex(false);
}
