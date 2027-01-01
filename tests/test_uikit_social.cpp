#include <cmath>
#include <cstdio>
#include <string>

#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/in_sight.hpp"
#include "uikit/social_live.hpp"

using namespace uagfx;
namespace ul = uagfx::uikit::social;

namespace {
Rml::ElementList byClass(Rml::ElementDocument* d, const char* cls) {
    Rml::ElementList l, shown;  // those shown (a data-for's template and a false data-if's hidden)
    d->GetElementsByClassName(l, cls);
    for (Rml::Element* e : l)
        if (e->IsVisible(true) && !e->HasAttribute("data-for")) shown.push_back(e);
    return shown;
}

// the model as the window has it: the social part's own, the ground its LiveCard's (win/live_card.hpp)
void bindAll(Rml::DataModelConstructor& c, ul::Model& m) {
    static Rml::String ground = "#0d1017";
    ul::bind(c, m);
    c.Bind("ground", &ground);
}
}  // namespace

// 3.0.18-beta.141 (the owner: «все» - the friends and party card handier): its markup bound - a person's card (face
// letter, class, HP bar, where), the menu opened under its row, the friend's field on the friends' tab, the hint
TEST(uikit_social_people_cards_and_menu) {
    static ul::Model m;
    m.tab = 1;
    m.tabs = {"Друзі", "Група"};
    m.header = "CraftParty";
    m.count = "2 / 3 у мережі";
    m.exp = "Досвід: порівну";
    m.settings = "Налаштування";
    m.hint = "Права кнопка по людині - дії";
    ul::RowV a;
    a.name = "Sage", a.letter = "S", a.job = "Sage 85", a.where = "поруч · 4 кл.", a.hp = 64, a.online = true;
    a.q0 = "Шепнути";
    ul::RowV b = a;
    b.name = "Me", b.idx = 1, b.leader = true, b.hp = -1, b.q0 = "Вийти з групи";
    m.rows = {a, b};
    m.menu = {"Шепнути", "Виключити", "Копіювати ім'я"};
    m.menuRow = 0;
    std::string error;
    Rml::ElementDocument* d = rmlhost::load(ul::rml(), [&](Rml::DataModelConstructor& c) { bindAll(c, m); }, 200,
                                            100, &error);
    if (!error.empty()) std::printf("RmlUi: %s", error.c_str());
    CHECK_EQ(error, std::string());
    CHECK(d != nullptr);
    rmlhost::update();
    CHECK_EQ(byClass(d, "prow").size(), size_t(2));
    CHECK_EQ(byClass(d, "hpb").size(), size_t(1));  // the HP bar of the one whose HP is known
    CHECK_EQ(byClass(d, "pmenu").size(), size_t(1));
    CHECK_EQ(byClass(d, "mi").size(), size_t(3));
    const Rml::ElementList rows = byClass(d, "row"), menu = byClass(d, "pmenu");
    CHECK(menu[0]->GetAbsoluteOffset().y > rows[0]->GetAbsoluteOffset().y);  // under the first person, before the next
    CHECK(rows[1]->GetAbsoluteOffset().y > menu[0]->GetAbsoluteOffset().y);
    const Rml::ElementList fill = byClass(d, "hpf"), bar = byClass(d, "hpb");
    CHECK(std::abs(fill[0]->GetBox().GetSize().x - 0.64f * bar[0]->GetBox().GetSize().x) < 1.5f);
    CHECK(byClass(d, "addf").empty());  // the party's tab: no friend's field
    CHECK(rmlhost::log().find("rror") == std::string::npos);
    rmlhost::close(d);
}

// The friends' tab with none: what to do said, the name's field and «Додати» under the list
// 3.0.27-beta.86 (F209): the menu of a person low in the list opened past the list's edge - brought into its sight in
// the first picture it is laid out in, and left alone after that
TEST(uikit_social_a_low_person_s_menu_in_sight) {
    static ul::Model m;
    m = ul::Model{};
    m.tabs = {"Друзі", "Група"};
    m.header = "Друзі";
    for (int i = 0; i < 20; ++i) {
        ul::RowV r;
        r.name = "Friend " + std::to_string(i), r.letter = "F", r.idx = i, r.online = true, r.where = "prontera";
        m.rows.push_back(r);
    }
    m.menu = {"Шепнути", "Запросити в групу", "Видалити з друзів", "Копіювати ім'я"};
    m.menuRow = -1;
    Rml::ElementDocument* d = rmlhost::load(ul::rml(), [&](Rml::DataModelConstructor& c) { bindAll(c, m); }, 200, 100);
    CHECK(d != nullptr);
    if (!d) return;
    rmlhost::update();
    Rml::Element* list = byClass(d, "list")[0];
    uikit::Opened opened;
    const auto picture = [&](int row) {  // as the card's frames: the model told, the document as the last one left it
        m.menuRow = row;
        opened.frame(*d, ".pmenu", m.menuRow);
        rmlhost::update();
    };
    const auto foot = [&](Rml::Element* e) {  // its lower edge under the list's top
        return e->GetAbsoluteOffset(Rml::BoxArea::Border).y + e->GetBox().GetSize(Rml::BoxArea::Border).y -
               list->GetAbsoluteOffset(Rml::BoxArea::Border).y;
    };
    const Rml::ElementList rows = byClass(d, "row");
    int low = 0;  // the last person whole in sight
    while (low + 1 < int(rows.size()) && foot(rows[size_t(low) + 1]) <= list->GetClientHeight()) ++low;
    CHECK(low > 2 && low < 19);
    picture(-1);
    picture(low);
    CHECK(byClass(d, "pmenu").size() == 1 && foot(byClass(d, "pmenu")[0]) > list->GetClientHeight() + 1);
    picture(low);
    CHECK(byClass(d, "pmenu").size() == 1 && foot(byClass(d, "pmenu")[0]) <= list->GetClientHeight() + 1);
    CHECK(list->GetScrollTop() > 0);
    list->SetScrollTop(0);  // the wheel's
    for (int i = 0; i < 3; ++i) picture(low);
    CHECK_EQ(int(std::lround(list->GetScrollTop())), 0);
    picture(low - 1);  // another's: theirs
    picture(low - 1);
    CHECK(byClass(d, "pmenu").size() == 1 && foot(byClass(d, "pmenu")[0]) <= list->GetClientHeight() + 1);
    list->SetScrollTop(0);
    picture(-1);
    picture(-1);
    CHECK_EQ(int(std::lround(list->GetScrollTop())), 0);
    CHECK(rmlhost::log().find("rror") == std::string::npos);
    rmlhost::close(d);
}

TEST(uikit_social_no_friends_says_how) {
    static ul::Model m;
    m.tab = 0;
    m.tabs = {"Друзі", "Група"};
    m.empty = "Друзів поки немає";
    m.nameHint = "Ім'я гравця";
    m.add = "Додати";
    std::string error;
    Rml::ElementDocument* d = rmlhost::load(ul::rml(), [&](Rml::DataModelConstructor& c) { bindAll(c, m); }, 200,
                                            100, &error);
    CHECK_EQ(error, std::string());
    rmlhost::update();
    CHECK_EQ(byClass(d, "addf").size(), size_t(1));
    CHECK_EQ(byClass(d, "hint").size(), size_t(1));
    CHECK_EQ(byClass(d, "ph").size(), size_t(1));  // the field's cue while it is empty
    CHECK(byClass(d, "prow").empty());
    rmlhost::close(d);
}

// 3.0.24-beta.51 (the audit 28.11, C6): «Група» with no party - the name field and «Створити групу» under the hint;
// in a party (or on «Друзі») not there
TEST(uikit_social_no_party_has_a_name_field_and_a_button) {
    static ul::Model m;
    m.tab = 1;
    m.tabs = {"Друзі", "Група"};
    m.empty = "Групи немає";
    m.createOn = true;
    m.partyHint = "Назва групи";
    m.create = "Створити групу";
    std::string error;
    Rml::ElementDocument* d = rmlhost::load(ul::rml(), [&](Rml::DataModelConstructor& c) { bindAll(c, m); }, 200,
                                            100, &error);
    CHECK_EQ(error, std::string());
    rmlhost::update();
    const Rml::ElementList fields = byClass(d, "addf");
    CHECK_EQ(fields.size(), size_t(1));
    bool button = false;
    for (Rml::Element* b : byClass(d, "btn")) button = button || b->GetInnerRML() == "Створити групу";
    CHECK(button);
    rmlhost::close(d);
}

// 3.0.29-beta.60 (the live check of beta.59: a party's name of 26 letters, and the button only emptied the field): each
// name field takes 23 letters, as the server does - Cyrillic ones too
TEST(uikit_social_names_of_23_letters_at_most) {
    const std::string word = "абвгґдеєжзиіїйклмнопрстуфхцчшщьюя";  // 33 letters
    size_t most = 0;
    for (int i = 0; i < 23; ++i) most += (uint8_t(word[most]) & 0x80) ? 2 : 1;
    for (const int which : {0, 1, 2}) {  // a friend's, an invited one's, the party's own
        static ul::Model m;
        m = {};
        m.tab = which == 0 ? 0 : 1;
        m.tabs = {"Друзі", "Група"};
        m.inviteOn = which == 1;
        m.createOn = which == 2;
        std::string error;
        Rml::ElementDocument* d = rmlhost::load(ul::rml(), [&](Rml::DataModelConstructor& c) { bindAll(c, m); }, 200,
                                                100, &error);
        CHECK_EQ(error, std::string());
        rmlhost::update();
        const Rml::ElementList fields = byClass(d, "addf");
        CHECK_EQ(fields.size(), size_t(1));
        Rml::ElementList inputs;
        if (!fields.empty()) fields[0]->GetElementsByTagName(inputs, "input");
        CHECK_EQ(inputs.size(), size_t(1));
        if (!inputs.empty()) {
            inputs[0]->Focus();
            rmlhost::context()->ProcessTextInput(word);
            rmlhost::update();
            const Rml::String& got = which == 0 ? m.addName : which == 1 ? m.inviteName : m.partyName;
            CHECK_EQ(std::string(got), word.substr(0, most));
        }
        rmlhost::close(d);
    }
}
