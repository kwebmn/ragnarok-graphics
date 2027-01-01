// 3.0.22-beta.26 (docs/superpowers/plans/2026-11-19-guild-window.md, task 5): «Гільдія» by hand in RmlUi as
// «Навички» - laid out on the host with the real theme: its size, every pressable part's box for core guildcard's hit
// test, the lists inside their places, shorter lists without RmlUi's errors
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include <RmlUi/Core/ElementText.h>
#include <RmlUi/Core/ElementUtilities.h>

#include "core/ui_theme.hpp"
#include "rml_host.hpp"
#include "core/settings/strings.hpp"
#include "test.hpp"
#include "uikit/guild_live.hpp"
#include "uikit/hits.hpp"
#include "uikit/ui_check.hpp"

using namespace uagfx;
namespace gc = uagfx::guildcard;
namespace gs = uagfx::guildskills;
namespace gl = uagfx::uikit::guild;

namespace {

gc::Texts texts() {
    gc::Texts t;
    const char* tabs[gc::kTabs] = {"Інформація", "Учасники", "Посади", "Навички", "Вигнані", "Оголошення"};
    for (int i = 0; i < gc::kTabs; ++i) t.tabs[i] = tabs[i];
    const char* groups[4] = {"Замок", "Розвиток гільдії", "Аури майстра", "На війні гільдій"};
    const char* more[4] = {"", "", "— 2 клітинки довкола, поки майстер іде", "— активні, спільна перезарядка 5 хв"};
    for (int i = 0; i < 4; ++i) t.groups[i] = groups[i], t.groupsMore[i] = more[i];
    t.invite = "Запрошення";  // 3.0.27-beta.5: the rights' words (the editor's pills were empty ovals in the game)
    t.noRights = "без прав";  // 3.0.27-beta.6: the chip of a position with no rights (2.81 on the picked row, laptop)
    t.expelRight = "Вигнання";
    t.kinds[0] = "Пасивна";
    t.kinds[1] = "Аура";
    t.kinds[2] = "Активна";
    t.sp = "{1} SP";
    for (int i = 0; i < 14; ++i) {
        t.lines[i] = "+1 STR за рівень своїм поруч з майстром";
        t.about[i] = "Своїм у 15 клітинках від майстра HP і SP відновлюються швидше впродовж 1 хвилини.";
    }
    t.levelOf = "рівень {1} з {2}";
    t.coolRow = "перезарядка, ще {1}";
    t.wait = "ще {1}";
    t.ready = "Готово";
    t.use = "Використати";
    t.raiseTo = "Підняти до {1}";
    t.need = "Потрібно: {1}";
    t.places = settings::tr(settings::Lang::Uk, settings::Text::GuildWPlaces);
    t.whereWar = "Лише на картах війни гільдій: guild_vs1–5 будь-коли, замки — під час облоги.";
    t.whereAura = "Будь-де, коли майстер іде поруч.";
    t.coolShared = "5 хв, спільна для всіх чотирьох активних.";
    t.levelsLabel = "Рівні";
    t.needsLabel = "Потрібно";
    t.coolLabel = "Перезарядка";
    t.whereLabel = "Де діє";
    t.count = "{1} з {2}";
    t.search = "Пошук за ім'ям";
    t.colName = "Ім'я";
    t.colJob = "Клас";
    t.colLevel = "Рів.";
    t.colPosition = "Посада";
    t.colGiven = "Внесок";
    t.colRights = "Права";
    t.colTax = "Податок";
    t.colPeople = "Людей";
    t.whisper = "Написати";
    t.party = "Запросити в групу";
    t.friendly = "У друзі";
    t.leave = "Вийти з гільдії…";
    t.expelAsk = "Вигнати {1}?";
    t.leaveAsk = "Вийти з гільдії «{1}»?";
    t.reasonHint = "Причина — не обов'язково";
    t.expelDo = "Вигнати";
    t.leaveDo = "Вийти";
    t.cancel = "Скасувати";
    t.positionNumber = "Посада {1}";
    t.folded = settings::tr(settings::Lang::Uk, settings::Text::GuildWFolded);
    t.peopleOn = "На посаді {1}";
    t.expel = "Вигнати з гільдії…";
    t.counter = "{1} з {2}";
    t.save = "Зберегти";
    t.cancel = "Скасувати";
    t.edit = "Змінити";
    t.points = "Вільних очок навичок: {1}";
    t.skillHints = "Клацніть — опис праворуч|двічі — використати|перетягніть на панель клавіш";
    return t;
}

// 3.0.27-beta.4: the master (Member0) looks at Member1's card - the guild's `positions` (20 as the server keeps);
// `tweak` changes what the player did (an editor open, the positions unfolded)
gl::Frame frameOf(gc::Tab tab, float scale, int members, bool master = true, int positions = 4,
                  const std::function<void(gc::Show&)>& tweak = nullptr) {
    const gc::Texts t = texts();
    gc::Show sh;
    sh.tab = tab;
    sh.rights = master ? 0xD7 : 0x57;
    sh.skill = 10011;
    sh.me = "Member0";
    sh.member = 1001;
    if (tweak) tweak(sh);
    const std::vector<gs::Sent> sent = {{10000, 1, 0, 0, true}, {10004, 10, 0, 0, false}, {10006, 1, 0, 0, true},
                                        {10010, 1, 4, 1, false}, {10011, 1, 4, 1, true}};
    gl::Frame f;
    f.scale = scale;
    f.name = "Bastion";
    f.sub = "рівень 23 · у грі 9 з 37";
    f.hotkey = "Alt+G";
    f.tab = tab;
    for (int i = 0; i < gc::kTabs; ++i)
        f.tabs.push_back(gl::TabV{t.tabs[i], i == 1 ? "37" : "", i == 3 ? "2" : "", i == int(tab), false, false});
    f.skills = gc::skillsView(gs::rows(sent, 2, master, 192000), sh, t, master);
    gc::Info g;
    g.name = "Bastion";
    g.most = 76;
    g.master = "Member0";
    std::vector<gc::Member> ms;
    guildtabs::Data d;
    for (int i = 0; i < members; ++i) {
        gc::Member m;
        m.name = "Member" + std::to_string(i);
        m.job = "Assassin Cross";
        m.level = 99 - i;
        m.online = i % 3 == 0 || i == 1;  // 3.0.27-beta.6: the card's Member1 in the game (its whisper, party, friend)
        m.character = uint32_t(1000 + i);
        ms.push_back(m);
        guildtabs::Member x;
        x.name = m.name;
        x.character = m.character;
        x.exp = uint32_t(100 * (i + 1));
        x.position = i % 4;
        d.members.push_back(x);
    }
    d.membersSeen = true;
    d.rightsSeen = true;
    d.positions = {{0, "Майстер", true, true, 0}, {1, "Капітан", true, true, 5}, {2, "Воїн", true, false, 10},
                   {3, "Новобранець", false, false, 10}};
    for (int i = 4; i < positions; ++i)
        d.positions.push_back({i, "Вартовий брами " + std::to_string(i), false, false, 3});
    f.info = gc::infoView(g, ms, d, gs::rows(sent, 2, master, 0), sh, t);
    f.members = gc::membersView(g, ms, d, sh, t, master);
    f.positions = gc::positionsView(d, sh, t);
    f.expelled = gc::expelledView(d, sh, t);
    sh.editing = tab == gc::Tab::Notice;
    f.notice = gc::noticeView(d, sh, t, 10, 20);
    f.foot = gc::footOf(sh, t, 2, master, true);
    f.ask = gc::askOf(g, ms, d, sh, t);
    return f;
}

int countOf(const gc::Layout& L, gc::Part part) {
    int n = 0;
    for (const gc::Layout::Spot& b : L.spots) n += b.hit.part == part ? 1 : 0;
    return n;
}

std::string iconOf(const std::string& aegis, int side, float& w) {
    w = float(side);
    return "pic:" + aegis;
}

}  // namespace

// 3.0.28-beta.34: the one walk finds what a search for each part finds - on every tab, the hidden parts left out
TEST(uikit_guild_places_in_one_walk_as_by_a_search_each) {
    static gl::Model m;
    size_t all = 0;
    for (const gc::Tab tab : {gc::Tab::Info, gc::Tab::Members, gc::Tab::Positions, gc::Tab::Skills,
                              gc::Tab::Expelled, gc::Tab::Notice}) {
        gl::fill(m, frameOf(tab, 1, 5), iconOf, [](int) { return std::string("pic:emblem"); }, nullptr);
        std::string error;
        Rml::ElementDocument* d =
            rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
        CHECK_EQ(error, std::string());
        const uagfx::uikit::Places at(d);
        for (const char* part : {"title", "close", "tab", "skill", "plus", "use", "raise", "member", "head", "search",
                                 "action", "position", "edit", "expelled", "field", "save", "cancel", "allmembers",
                                 "mbar", "pickbox", "pick", "askfield", "askyes", "askno", "toggle", "step", "unfold",
                                 "ally", "enemy", "emblem", "emblemfile", "emblemdir", "nosuch"}) {
            const std::vector<uagfx::uikit::Placed> one = uagfx::uikit::placesOf(d, part), walk = at.of(part);
            CHECK_EQ(walk.size(), one.size());
            for (size_t i = 0; i < one.size() && i < walk.size(); ++i) {
                CHECK_EQ(walk[i].index, one[i].index);
                CHECK(walk[i].box.x == one[i].box.x && walk[i].box.y == one[i].box.y);
                CHECK(walk[i].box.w == one[i].box.w && walk[i].box.h == one[i].box.h);
            }
            all += one.size();
        }
    }
    std::printf("  %zu places on the six tabs\n", all);
    CHECK(all > 40);
}

TEST(uikit_guild_skills_tab_laid_out_with_every_part_pressable) {
    static gl::Model m;
    gl::fill(m, frameOf(gc::Tab::Skills, 1, 5), iconOf, [](int) { return std::string("pic:emblem"); }, nullptr);
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
    if (!error.empty()) std::printf("RmlUi: %s", error.c_str());
    CHECK_EQ(error, std::string());
    gc::Layout L;
    CHECK(gl::refit(d, L));
    std::printf("  guild window %d x %d (core %.0f)\n", L.w, L.h, double(gc::kHigh));
    CHECK(std::abs(L.w - 760) <= 2);
    CHECK(std::abs(float(L.h) - gc::kHigh) <= 3);
    CHECK_EQ(countOf(L, gc::Part::Tab), gc::kTabs);
    CHECK_EQ(countOf(L, gc::Part::Skill), 14);
    CHECK(countOf(L, gc::Part::Plus) >= 4);
    CHECK_EQ(countOf(L, gc::Part::Use), 1);
    CHECK_EQ(countOf(L, gc::Part::Raise), 1);
    CHECK_EQ(countOf(L, gc::Part::Close), 1);
    const std::vector<uikit::Placed> area = uikit::placesOf(d, "area"), side = uikit::placesOf(d, "side");
    CHECK(area.size() == 1 && side.size() == 1);
    if (area.size() == 1 && side.size() == 1)
        for (const gc::Layout::Spot& b : L.spots) {  // the lists inside their places, every row whole
            if (b.hit.part == gc::Part::Skill) CHECK(b.box.y + b.box.h <= area[0].box.y + area[0].box.h + 0.5f);
            if (b.hit.part == gc::Part::Use || b.hit.part == gc::Part::Raise)
                CHECK(b.box.x >= side[0].box.x && b.box.x + b.box.w <= side[0].box.x + side[0].box.w + 0.5f);
        }
    for (const gc::Layout::Spot& b : L.spots)
        if (b.hit.part == gc::Part::Plus) {
            const gc::Hit h = panel::hitAt(L, b.box.x + b.box.w / 2, b.box.y + b.box.h / 2, gc::kGround);
            CHECK(h.part == gc::Part::Plus && h.index == b.hit.index);  // over its row, the smaller box wins
        }
    rmlhost::close(d);
}

TEST(uikit_guild_members_tab_its_rows_heads_and_the_card) {
    static gl::Model m;
    gl::fill(m, frameOf(gc::Tab::Members, 1, 37), iconOf, nullptr, nullptr);
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
    CHECK_EQ(error, std::string());
    gc::Layout L;
    CHECK(gl::refit(d, L));
    CHECK_EQ(countOf(L, gc::Part::Member), gc::kMemberRows);
    CHECK_EQ(countOf(L, gc::Part::Head), 4);  // the class is no sort
    CHECK_EQ(countOf(L, gc::Part::Search), 1);
    CHECK_EQ(countOf(L, gc::Part::Action), 4);  // 3.0.27-beta.4: the master's «Вигнати…» too (the position: its box)
    CHECK_EQ(countOf(L, gc::Part::PickBox), 1);
    CHECK_EQ(countOf(L, gc::Part::Pick), 0);  // its list closed
    const std::vector<uikit::Placed> area = uikit::placesOf(d, "area");
    if (area.size() == 1)
        for (const gc::Layout::Spot& b : L.spots)
            if (b.hit.part == gc::Part::Member) CHECK(b.box.y + b.box.h <= area[0].box.y + area[0].box.h + 0.5f);
    rmlhost::close(d);
}

TEST(uikit_guild_info_positions_expelled_and_the_notice_load) {
    for (gc::Tab tab : {gc::Tab::Info, gc::Tab::Positions, gc::Tab::Expelled, gc::Tab::Notice}) {
        static gl::Model m;
        m = gl::Model{};
        gl::fill(m, frameOf(tab, 1, 6), iconOf, [](int) { return std::string("pic:emblem"); }, nullptr);
        std::string error;
        Rml::ElementDocument* d =
            rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
        CHECK_EQ(error, std::string());
        gc::Layout L;
        CHECK(gl::refit(d, L));
        if (tab == gc::Tab::Info) CHECK_EQ(countOf(L, gc::Part::AllMembers), 1);
        if (tab == gc::Tab::Positions) CHECK_EQ(countOf(L, gc::Part::Position), 4);
        if (tab == gc::Tab::Notice) {
            CHECK_EQ(countOf(L, gc::Part::Field), 2);
            CHECK_EQ(countOf(L, gc::Part::Save), 1);
            CHECK_EQ(countOf(L, gc::Part::Cancel), 1);
        }
        rmlhost::close(d);
    }
}

// The lists shorter after a change (another tab, fewer members): RmlUi must not read past them
TEST(uikit_guild_shorter_lists_without_errors) {
    static gl::Model m;
    gl::fill(m, frameOf(gc::Tab::Members, 1, 37), iconOf, nullptr, nullptr);
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
    CHECK_EQ(error, std::string());
    const size_t logBefore = rmlhost::log().size();
    gl::fill(m, frameOf(gc::Tab::Members, 1, 3), iconOf, nullptr, nullptr);
    rmlhost::update();
    gl::fill(m, frameOf(gc::Tab::Skills, 1, 3, false), iconOf, nullptr, nullptr);
    rmlhost::update();
    const std::string added = rmlhost::log().substr(logBefore);
    if (!added.empty()) std::printf("RmlUi said: %s\n", added.c_str());
    CHECK(added.find("out of bounds") == std::string::npos);
    gc::Layout L;
    CHECK(gl::refit(d, L));
    CHECK_EQ(countOf(L, gc::Part::Use), 0);  // a member: no buttons
    rmlhost::close(d);
}

TEST(uikit_guild_its_size_follows_the_scale) {
    static gl::Model m;
    gl::fill(m, frameOf(gc::Tab::Skills, 1.5f, 5), iconOf, nullptr, nullptr);
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 100, 50, &error);
    CHECK_EQ(error, std::string());
    gc::Layout L;
    CHECK(gl::refit(d, L));
    CHECK(std::abs(L.w - 1140) <= 3);
    rmlhost::close(d);
}

// 3.0.22-beta.27: Alt+G with no guild - two cards a row (how to join, how to make one), only its head pressable
TEST(uikit_guild_no_guild_two_cards) {
    static gl::Model m;
    gl::Frame f = frameOf(gc::Tab::Info, 1, 0);
    f.noGuild = true;
    f.name = "Гільдія";
    f.ngHead = "Ви не в гільдії";
    f.ngJoin = "Вступити";
    f.ngJoinText = "Попросіть майстра чи офіцера гільдії запросити вас.";
    f.ngMake = "Створити свою";
    f.ngMakeText = "Потрібен Emperium у речах. У чаті напишіть /guild Назва.";
    gl::fill(m, f, iconOf, nullptr, nullptr);
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
    CHECK_EQ(error, std::string());
    gc::Layout L;
    CHECK(gl::refit(d, L));
    std::printf("  no guild: %d x %d\n", L.w, L.h);
    CHECK(std::abs(L.w - 600) <= 2);
    CHECK(L.h < 400);
    CHECK_EQ(countOf(L, gc::Part::Tab), 0);
    CHECK_EQ(countOf(L, gc::Part::Close), 1);
    rmlhost::close(d);
}

// 3.0.24-beta.36 (the laptop's run, Alt+G): RmlUi warned «Data array index out of bounds», «Could not get value from
// data variable 'members.heads[2].on'» - the markup reads the tables' heads by their places before the first fill; the
// heads are there from the model's making (five and four)
TEST(uikit_guild_heads_there_before_the_first_fill) {
    static gl::Model m;
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
    rmlhost::update();
    CHECK_EQ(error, std::string());
    CHECK_EQ(m.members.heads.size(), size_t(5));
    CHECK_EQ(m.positions.heads.size(), size_t(4));
    gl::fill(m, frameOf(gc::Tab::Skills, 1, 5), iconOf, [](int) { return std::string("pic:emblem"); }, nullptr);
    CHECK_EQ(m.members.heads.size(), size_t(5));  // filled in their places, not added
    CHECK_EQ(m.positions.heads.size(), size_t(4));
    if (d) rmlhost::close(d);
}

// The words RmlUi laid out in lines under `e` (a text it did not lay out has none)
static void laidOut(Rml::Element* e, std::string& out) {
    if (const auto* text = dynamic_cast<Rml::ElementText*>(e))
        for (const Rml::ElementText::Line& line : text->GetLines()) out += line.text;
    for (int c = 0; c < e->GetNumChildren(); ++c) laidOut(e->GetChild(c), out);
}

// 3.0.27-beta.2 (the owner 15.12 «посмотри какие там могут быть просчеты»; seen on TestHD: «Навички» showed no group's
// name, only its grey words after it): the name was bare text in the flex row - RmlUi lays no line for it; each
// group's name laid out
TEST(uikit_guild_skills_groups_show_their_names) {
    static gl::Model m;
    m = gl::Model{};
    gl::fill(m, frameOf(gc::Tab::Skills, 1, 5), iconOf, [](int) { return std::string("pic:emblem"); }, nullptr);
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
    CHECK_EQ(error, std::string());
    gc::Layout L;
    CHECK(gl::refit(d, L));
    Rml::ElementList heads;
    d->GetElementsByClassName(heads, "gwgr");
    const char* names[4] = {"Замок", "Розвиток гільдії", "Аури майстра", "На війні гільдій"};
    size_t shown = 0;
    for (Rml::Element* head : heads) {
        if (!head->IsVisible()) continue;  // a row past its group's first
        std::string words;
        laidOut(head, words);
        std::printf("  group %zu laid out «%s»\n", shown, words.c_str());
        if (shown < 4) CHECK(words.rfind(names[shown], 0) == 0);
        ++shown;
    }
    CHECK_EQ(shown, size_t(4));
    rmlhost::close(d);
}

// 3.0.27-beta.3 (the owner 15.12: «как у чата я имел ввиду чтобы стиль кнопок. прозрачность не надо брать. она
// мешает»): the window's buttons as the chat's classic ones - the main ones its blue button with round ends (0x3D8BFD
// at 0.86), white words and picture; the others a grey pill; the window's ground as it was
namespace {

const Rml::Colourb kChatBlue(0x3D, 0x8B, 0xFD, 219), kGreyPill(255, 255, 255, 31);

std::vector<Rml::Element*> shownOf(Rml::ElementDocument* d, const char* cls) {
    Rml::ElementList all;
    d->GetElementsByClassName(all, cls);
    std::vector<Rml::Element*> out;
    for (Rml::Element* e : all)
        if (e->IsVisible(true)) out.push_back(e);
    return out;
}

bool roundEnded(Rml::Element* e) {  // its corners half its height: a pill (or a circle)
    const float h = e->GetBox().GetSize(Rml::BoxArea::Border).y;
    return h > 0 && e->GetComputedValues().border_top_left_radius() * 2 >= h - 0.5f;
}

std::string actIcon(int act, int side) { return "pic:act" + std::to_string(act) + "x" + std::to_string(side); }

}  // namespace

TEST(uikit_guild_member_actions_as_the_chat_buttons) {
    static gl::Model m;
    m = gl::Model{};
    gl::fill(m, frameOf(gc::Tab::Members, 1, 37), iconOf, nullptr, nullptr, actIcon);
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
    CHECK_EQ(error, std::string());
    gc::Layout L;
    CHECK(gl::refit(d, L));
    CHECK_EQ(countOf(L, gc::Part::Action), 4);  // still each one pressable
    const std::vector<Rml::Element*> acts = shownOf(d, "gwac");
    CHECK_EQ(acts.size(), size_t(4));
    if (acts.size() == 4) {
        CHECK(acts[0]->GetComputedValues().background_color() == kChatBlue);  // «Написати»
        CHECK(acts[1]->GetComputedValues().background_color() == kChatBlue);  // «Запросити в групу»
        CHECK(acts[2]->GetComputedValues().background_color() == kGreyPill);  // «У друзі»
        CHECK(acts[3]->GetComputedValues().background_color() == kGreyPill);  // «Вигнати з гільдії…»: red words
        CHECK(acts[3]->GetComputedValues().color() == Rml::Colourb(0xF0, 0xA5, 0xA5, 255));
        for (Rml::Element* e : acts) CHECK(roundEnded(e));
        for (int i = 0; i < 3; ++i) {  // a picture before the words (the chat's buttons' white pictures)
            Rml::ElementList pics;
            acts[size_t(i)]->GetElementsByTagName(pics, "img");
            CHECK_EQ(pics.size(), size_t(1));
            if (pics.size() == 1) CHECK_EQ(pics[0]->GetAttribute<Rml::String>("src", ""), actIcon(i, 15));
        }
        CHECK(acts[0]->GetComputedValues().color() == Rml::Colourb(255, 255, 255, 255));
    }
    rmlhost::close(d);
}

TEST(uikit_guild_side_buttons_as_the_chat_buttons) {
    static gl::Model m;
    m = gl::Model{};
    gl::fill(m, frameOf(gc::Tab::Skills, 1, 5), iconOf, [](int) { return std::string("pic:emblem"); }, nullptr);
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
    CHECK_EQ(error, std::string());
    const std::vector<Rml::Element*> mains = shownOf(d, "gwmain");  // «Використати»
    CHECK_EQ(mains.size(), size_t(1));
    for (Rml::Element* e : mains) {
        CHECK(e->GetComputedValues().background_color() == kChatBlue);
        CHECK(e->GetComputedValues().color() == Rml::Colourb(255, 255, 255, 255));
        CHECK(roundEnded(e));
    }
    const std::vector<Rml::Element*> plain = shownOf(d, "gwbn");  // and «Підняти до 2» beside it
    CHECK_EQ(plain.size(), size_t(2));
    for (Rml::Element* e : plain) {
        if (e->IsClassSet("gwmain")) continue;
        CHECK(e->GetComputedValues().background_color() == kGreyPill);
        CHECK(roundEnded(e));
    }
    const std::vector<Rml::Element*> pluses = shownOf(d, "gwplus");  // the master's «+» by each skill: the chat's round
    CHECK(!pluses.empty());
    for (Rml::Element* e : pluses) {
        CHECK(e->GetComputedValues().background_color() == kChatBlue);
        CHECK(roundEnded(e));
    }
    rmlhost::close(d);
}

// Their words readable in both looks (the light one turns the greys over; the blue keeps white words)
TEST(uikit_guild_buttons_words_readable_in_both_looks) {
    const auto lum = [](const Rml::Colourb& c) {
        const auto ch = [](float v) { return v <= 0.03928f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); };
        return 0.2126f * ch(c.red / 255.0f) + 0.7152f * ch(c.green / 255.0f) + 0.0722f * ch(c.blue / 255.0f);
    };
    for (const bool light : {false, true}) {
        uitheme::Look look;
        look.tone = light ? uitheme::Tone::Light : uitheme::Tone::Dark;
        const uitheme::Theme theme = uitheme::themeFor(look, uitheme::Group::Windows);
        rmlhost::theme(&theme);
        static gl::Model m;
        m = gl::Model{};
        gl::fill(m, frameOf(gc::Tab::Members, 1, 37), iconOf, nullptr, nullptr, actIcon);
        std::string error;
        Rml::ElementDocument* d =
            rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
        CHECK_EQ(error, std::string());
        for (Rml::Element* e : shownOf(d, "gwac")) {
            // the ground under the words: the window's (its look's), every box's own laid over it
            std::vector<Rml::Element*> chain;
            for (Rml::Element* p = e; p; p = p->GetParentNode()) chain.push_back(p);
            float g[3] = {light ? 0.965f : 0.063f, light ? 0.973f : 0.078f, light ? 0.988f : 0.11f};
            for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
                const Rml::Colourb b = (*it)->GetComputedValues().background_color();
                const float a = b.alpha / 255.0f;
                g[0] += (b.red / 255.0f - g[0]) * a, g[1] += (b.green / 255.0f - g[1]) * a;
                g[2] += (b.blue / 255.0f - g[2]) * a;
            }
            const Rml::Colourb w = e->GetComputedValues().color();
            const Rml::Colourb ground(Rml::byte(g[0] * 255), Rml::byte(g[1] * 255), Rml::byte(g[2] * 255), 255);
            const float l1 = lum(w), l2 = lum(ground);
            const float k = (std::max(l1, l2) + 0.05f) / (std::min(l1, l2) + 0.05f);
            if (k < 3.0f)
                std::fprintf(stderr, "%s: «%s» #%02x%02x%02x on #%02x%02x%02x - %.2f\n", light ? "light" : "dark",
                             e->GetInnerRML().c_str(), w.red, w.green, w.blue, ground.red, ground.green, ground.blue,
                             k);
            CHECK(k >= 3.0f);
        }
        rmlhost::close(d);
        rmlhost::theme(nullptr);
    }
}

// 3.0.27-beta.4 (the owner 15.12: «2. да» - the position in our card, the mock-up's fig. 1 on /docs/guild/): the
// master's position box open - all 19 positions (the server keeps 20, the master's not offered) inside the side
// panel, each pressable by its id; the member's given and actions away meanwhile (the list over them)
TEST(uikit_guild_the_masters_position_list_in_the_card) {
    static gl::Model m;
    m = gl::Model{};
    gl::Frame f = frameOf(gc::Tab::Members, 1, 37, true, 20);
    CHECK(f.members.card.canPick && f.members.card.picks.size() == 19);
    f.members.card.picking = true;
    gl::fill(m, f, iconOf, nullptr, nullptr, actIcon);
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
    CHECK_EQ(error, std::string());
    gc::Layout L;
    CHECK(gl::refit(d, L));
    CHECK_EQ(countOf(L, gc::Part::PickBox), 1);
    CHECK_EQ(countOf(L, gc::Part::Pick), 19);
    CHECK_EQ(countOf(L, gc::Part::Action), 0);
    const std::vector<uikit::Placed> side = uikit::placesOf(d, "side");
    CHECK_EQ(side.size(), size_t(1));
    std::vector<int> ids;
    for (const gc::Layout::Spot& b : L.spots)
        if (b.hit.part == gc::Part::Pick) {
            ids.push_back(b.hit.index);
            if (side.size() == 1) CHECK(b.box.y + b.box.h <= side[0].box.y + side[0].box.h + 0.5f);
            const gc::Hit h = panel::hitAt(L, b.box.x + b.box.w / 2, b.box.y + b.box.h / 2, gc::kGround);
            CHECK(h.part == gc::Part::Pick && h.index == b.hit.index);
        }
    CHECK(ids.size() == 19 && ids.front() == 1 && ids.back() == 19);
    rmlhost::close(d);
}

// The asking line at the window's foot (fig. 3): its words, the reason's field, the red «Вигнати» and the grey
// «Скасувати» - each pressable; the foot's own line and hints away meanwhile
TEST(uikit_guild_asks_at_the_foot) {
    static gl::Model m;
    m = gl::Model{};
    gl::Frame f = frameOf(gc::Tab::Members, 1, 37);
    f.ask.shown = true;
    f.ask.title = "Вигнати Member1?";
    f.ask.placeholder = "Причина — не обов'язково";
    f.ask.yes = "Вигнати";
    f.ask.no = "Скасувати";
    f.ask.caret = true;
    f.ask.field = true;
    gl::fill(m, f, iconOf, nullptr, nullptr, actIcon);
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
    CHECK_EQ(error, std::string());
    gc::Layout L;
    CHECK(gl::refit(d, L));
    CHECK_EQ(countOf(L, gc::Part::AskField), 1);
    CHECK_EQ(countOf(L, gc::Part::AskYes), 1);
    CHECK_EQ(countOf(L, gc::Part::AskNo), 1);
    CHECK(shownOf(d, "gwfl").empty() && shownOf(d, "gwfi").empty());
    const std::vector<Rml::Element*> yes = shownOf(d, "gwyes");
    CHECK_EQ(yes.size(), size_t(1));
    if (yes.size() == 1) {
        const Rml::Colourb red = yes[0]->GetComputedValues().background_color();
        CHECK(red.red > 150 && red.green < 90 && red.blue < 90);
        CHECK(roundEnded(yes[0]));
    }
    const std::vector<Rml::Element*> field = shownOf(d, "gwafd");
    CHECK_EQ(field.size(), size_t(1));
    if (field.size() == 1) CHECK(field[0]->GetBox().GetSize(Rml::BoxArea::Border).x > 200);
    rmlhost::close(d);
}

// 3.0.27-beta.4 (the owner 15.12: our own windows on our own packets): the master's position editor in the side panel
// instead of the game's own window - the name's field, the tax's field between - and +, the two rights as pills (on:
// the chat's blue), «Зберегти» and «Скасувати»; each pressable, all inside the panel
TEST(uikit_guild_the_masters_position_editor_in_the_side) {
    static gl::Model m;
    m = gl::Model{};
    gl::fill(m, frameOf(gc::Tab::Positions, 1, 6, true, 4, [](gc::Show& sh) {
                 sh.position = 2;
                 sh.pos = gc::PositionEdit{2, "Воїн", true, false, 10, 0};
             }),
             iconOf, nullptr, nullptr);
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
    CHECK_EQ(error, std::string());
    gc::Layout L;
    CHECK(gl::refit(d, L));
    CHECK_EQ(countOf(L, gc::Part::Field), 2);
    CHECK_EQ(countOf(L, gc::Part::Toggle), 2);
    CHECK_EQ(countOf(L, gc::Part::Step), 2);
    CHECK_EQ(countOf(L, gc::Part::Save), 1);
    CHECK_EQ(countOf(L, gc::Part::Cancel), 1);
    CHECK_EQ(countOf(L, gc::Part::Edit), 0);
    const std::vector<uikit::Placed> side = uikit::placesOf(d, "side");
    CHECK_EQ(side.size(), size_t(1));
    if (side.size() == 1)
        for (const gc::Layout::Spot& b : L.spots)
            if (b.hit.part == gc::Part::Field || b.hit.part == gc::Part::Toggle || b.hit.part == gc::Part::Step ||
                b.hit.part == gc::Part::Save || b.hit.part == gc::Part::Cancel) {
                CHECK(b.box.x >= side[0].box.x - 0.5f && b.box.x + b.box.w <= side[0].box.x + side[0].box.w + 0.5f);
                CHECK(b.box.y + b.box.h <= side[0].box.y + side[0].box.h + 0.5f);
            }
    const std::vector<Rml::Element*> pills = shownOf(d, "gwtg");
    CHECK_EQ(pills.size(), size_t(2));
    if (pills.size() == 2) {
        CHECK(pills[0]->GetComputedValues().background_color() == kChatBlue);  // «Запрошення» on
        CHECK(pills[1]->GetComputedValues().background_color() == kGreyPill);  // «Вигнання» off
        for (Rml::Element* e : pills) CHECK(roundEnded(e));
    }
    // 3.0.27-beta.5 (the laptop 15.12 17:26: two empty ovals): each pill as wide as its word and its sides - the word
    // a flex item of its own, not a bare text the flex box lays at no width
    const char* words[2] = {"Запрошення", "Вигнання"};
    if (pills.size() == 2)
        for (int i = 0; i < 2; ++i) {
            const Rml::Box& b = pills[i]->GetBox();
            const float sides = b.GetEdge(Rml::BoxArea::Padding, Rml::BoxEdge::Left) +
                                b.GetEdge(Rml::BoxArea::Padding, Rml::BoxEdge::Right);
            const float word = float(Rml::ElementUtilities::GetStringWidth(pills[i], Rml::String(words[i])));
            CHECK(word > 10.0f);
            CHECK(b.GetSize(Rml::BoxArea::Border).x >= sides + word - 1.0f);
        }
    rmlhost::close(d);
}

// All the server's 20 positions unfolded fit the tab's area, each pressable
TEST(uikit_guild_all_twenty_positions_fit_unfolded) {
    static gl::Model m;
    m = gl::Model{};
    gl::fill(m, frameOf(gc::Tab::Positions, 1, 6, true, 20, [](gc::Show& sh) { sh.unfolded = true; }), iconOf,
             nullptr, nullptr);
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
    CHECK_EQ(error, std::string());
    gc::Layout L;
    CHECK(gl::refit(d, L));
    CHECK_EQ(countOf(L, gc::Part::Position), 20);
    CHECK_EQ(countOf(L, gc::Part::Unfold), 0);
    const std::vector<uikit::Placed> area = uikit::placesOf(d, "area");
    if (area.size() == 1)
        for (const gc::Layout::Spot& b : L.spots)
            if (b.hit.part == gc::Part::Position) CHECK(b.box.y + b.box.h <= area[0].box.y + area[0].box.h + 0.5f);
    rmlhost::close(d);
    m = gl::Model{};
    gl::fill(m, frameOf(gc::Tab::Positions, 1, 6, true, 20), iconOf, nullptr, nullptr);
    d = rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
    CHECK_EQ(error, std::string());
    L = {};
    CHECK(gl::refit(d, L));
    CHECK_EQ(countOf(L, gc::Part::Position), 4);
    CHECK_EQ(m.positions.folded, Rml::String("Ще 16 посад без людей"));
    CHECK_EQ(countOf(L, gc::Part::Unfold), 1);  // «Ще 16 посад без людей» pressable
    rmlhost::close(d);
}

// 3.0.27-beta.4: the master's allies and enemies on «Інформація» pressable (each by its guild's id), a member's not
TEST(uikit_guild_the_masters_alliances_pressable) {
    for (const bool master : {true, false}) {
        static gl::Model m;
        m = gl::Model{};
        gl::Frame f = frameOf(gc::Tab::Info, 1, 6, master);
        f.info.alliances = true;
        f.info.allies = {gc::RelationV{7, "Nightfall", false}, gc::RelationV{9, "Dawn", false}};
        f.info.enemies = {gc::RelationV{8, "Red Lotus", true}};
        f.info.canBreak = master;
        gl::fill(m, f, iconOf, nullptr, nullptr);
        std::string error;
        Rml::ElementDocument* d =
            rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
        CHECK_EQ(error, std::string());
        gc::Layout L;
        CHECK(gl::refit(d, L));
        CHECK_EQ(countOf(L, gc::Part::Ally), master ? 2 : 0);
        CHECK_EQ(countOf(L, gc::Part::Enemy), master ? 1 : 0);
        CHECK_EQ(shownOf(d, "gwch").size(), size_t(3));  // each seen either way
        rmlhost::close(d);
    }
}

// 3.0.27-beta.4: the master's «Емблема…» in the head of «Інформація»; its list - each fitting picture's row pressable,
// the others only seen, the folder's row last; the facts hidden meanwhile
TEST(uikit_guild_the_masters_emblem_list) {
    static gl::Model m;
    m = gl::Model{};
    gl::Frame f = frameOf(gc::Tab::Info, 1, 6, true);
    f.info.canEmblem = true;
    f.info.emblemWord = "Емблема…";
    f.info.picking = true;
    f.info.emblems = {gc::EmblemV{0, "lion.bmp", "24×24", "", 24, true, false},
                      gc::EmblemV{1, "big.bmp", "32×32 — потрібно 24×24", "", 24, false, false}};
    f.info.emblemDir = "Відкрити теку emblem";
    f.info.emblemMore = "Ще 3 — прокрутіть коліщатком";
    gl::fill(m, f, iconOf, nullptr, nullptr);
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
    CHECK_EQ(error, std::string());
    gc::Layout L;
    CHECK(gl::refit(d, L));
    CHECK_EQ(countOf(L, gc::Part::Emblem), 1);
    CHECK_EQ(countOf(L, gc::Part::EmblemFile), 1);  // the fitting one only
    CHECK_EQ(countOf(L, gc::Part::EmblemDir), 1);
    CHECK_EQ(shownOf(d, "gwdo").size(), size_t(3));  // two pictures + the folder
    CHECK(shownOf(d, "gwfs").empty());
    CHECK_EQ(shownOf(d, "gwmore").size(), size_t(1));
    rmlhost::close(d);
}

// 3.0.27-beta.5 (the laptop 15.12 17:26: the position editor's pills two empty ovals): RmlUi lays a bare text in a flex
// box at no width - every word of the window in an element of its own wherever its box is a flex one, in each tab and
// state
namespace {

int bareInFlex(Rml::Element* e, std::string& first) {
    int n = 0;
    const bool flex = e->GetComputedValues().display() == Rml::Style::Display::Flex;
    for (int i = 0; i < e->GetNumChildren(); ++i) {
        Rml::Element* c = e->GetChild(i);
        if (auto* t = rmlui_dynamic_cast<Rml::ElementText*>(c)) {
            if (flex && c->IsVisible(true) && t->GetText().find_first_not_of(" \t\r\n") != Rml::String::npos) {
                if (first.empty()) first = t->GetText();
                ++n;
            }
        } else {
            n += bareInFlex(c, first);
        }
    }
    return n;
}

}  // namespace

// Each tab, its asking line, the master's editor (a right on and off), the alliances and the emblem list
std::vector<gl::Frame> everyState() {
    std::vector<gl::Frame> frames;
    frames.push_back(frameOf(gc::Tab::Skills, 1, 5));
    frames.push_back(frameOf(gc::Tab::Members, 1, 37));
    gl::Frame ask = frameOf(gc::Tab::Members, 1, 37);
    ask.ask.shown = true;
    ask.ask.title = "Вигнати Member1?";
    ask.ask.placeholder = "Причина — не обов'язково";
    ask.ask.yes = "Вигнати";
    ask.ask.no = "Скасувати";
    ask.ask.field = true;
    frames.push_back(ask);
    frames.push_back(frameOf(gc::Tab::Positions, 1, 6, true, 4));
    for (const bool invite : {false, true})
        frames.push_back(frameOf(gc::Tab::Positions, 1, 6, true, 4, [invite](gc::Show& sh) {
            sh.position = 2;
            sh.pos = gc::PositionEdit{2, "Воїн", invite, false, 10, 0};
        }));
    // 3.0.27-beta.6 (the laptop 15.12: «без прав» 2.81 on the picked row's gold): a position with no rights picked
    frames.push_back(frameOf(gc::Tab::Positions, 1, 6, true, 4, [](gc::Show& sh) {
        sh.position = 3;
        sh.pos = gc::PositionEdit{3, "Новобранець", false, false, 10, 0};
    }));
    gl::Frame info = frameOf(gc::Tab::Info, 1, 6, true);
    info.info.alliances = true;
    info.info.allies = {gc::RelationV{7, "Nightfall", false}};
    info.info.enemies = {gc::RelationV{8, "Red Lotus", true}};
    info.info.canBreak = true;
    info.info.canEmblem = true;
    info.info.emblemWord = "Емблема…";
    frames.push_back(info);
    gl::Frame pick = info;
    pick.info.picking = true;
    pick.info.emblems = {gc::EmblemV{0, "lion.bmp", "24×24", "", 24, true, false}};
    pick.info.emblemDir = "Відкрити теку emblem";
    pick.info.emblemMore = "Ще 3 — прокрутіть коліщатком";
    frames.push_back(pick);
    frames.push_back(frameOf(gc::Tab::Expelled, 1, 6));
    frames.push_back(frameOf(gc::Tab::Notice, 1, 6));
    return frames;
}

// 3.0.29-beta.58: a press falls on the first of the places there, as the module lists them - in each tab and state
// every place's middle is its own, not that of what it lies over or under
TEST(uikit_guild_each_place_is_pressed_at_its_middle) {
    size_t all = 0;
    for (const gl::Frame& f : everyState()) {
        static gl::Model m;
        m = gl::Model{};
        gl::fill(m, f, iconOf, nullptr, nullptr, actIcon);
        std::string error;
        Rml::ElementDocument* d =
            rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
        CHECK_EQ(error, std::string());
        gc::Layout L;
        CHECK(gl::refit(d, L));
        for (const gc::Layout::Spot& b : L.spots) {
            if (b.hit.part == gc::Part::Title) continue;  // the head's ground: its middle may hold the head's own
            const gc::Hit at = panel::hitAt(L, b.box.x + b.box.w / 2, b.box.y + b.box.h / 2, gc::kGround);
            if (at != b.hit)
                std::printf("  tab %d: the middle of %s %d is %s %d\n", int(f.tab), gl::wordOf(b.hit.part), b.hit.index,
                            gl::wordOf(at.part), at.index);
            CHECK(at == b.hit);
            ++all;
        }
        rmlhost::close(d);
    }
    CHECK(all > 200);
}

// The members' bar: a place to press wider than it is drawn, all of the track; its thumb as much of it as is seen of
// the list, and where; none once all of them are
TEST(uikit_guild_the_members_bar) {
    for (const float s : {1.0f, 1.5f}) {
        static gl::Model m;
        m = gl::Model{};
        gl::fill(m, frameOf(gc::Tab::Members, s, 51, true, 4, [](gc::Show& sh) { sh.first[1] = 34; }), iconOf, nullptr,
                 nullptr);
        std::string error;
        Rml::ElementDocument* d =
            rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
        CHECK_EQ(error, std::string());
        gc::Layout L;
        CHECK(gl::refit(d, L));
        const panel::Box bar = panel::spotOf(L, gc::Hit{gc::Part::MembersBar, -1});
        const std::vector<Rml::Element*> track = shownOf(d, "gwsck"), thumb = shownOf(d, "gwsct");
        CHECK(track.size() == 1 && thumb.size() == 1);
        if (track.size() != 1 || thumb.size() != 1) return;
        const float top = track[0]->GetAbsoluteTop(), high = track[0]->GetClientHeight();
        const float from = thumb[0]->GetAbsoluteTop() - top, size = thumb[0]->GetClientHeight();
        CHECK(bar.w >= 14 * s && track[0]->GetClientWidth() <= 6 * s && std::fabs(bar.h - high) <= 1);
        CHECK(std::fabs(size - high / 3) <= 1.5f && std::fabs(from + size - high) <= 1.5f);  // the last 17 of 51
        rmlhost::close(d);
        gl::fill(m, frameOf(gc::Tab::Members, s, gc::kMemberRows), iconOf, nullptr, nullptr);
        CHECK_EQ(m.members.bar.size, 0.0f);
    }
}

// Ctrl+A in a field: its words lit as chosen - in the one typed into alone
TEST(uikit_guild_a_fields_words_all_chosen) {
    struct Case {
        gc::Tab tab;
        std::function<void(gc::Show&)> typed;
        const char* field;
    };
    const Case cases[] = {
        {gc::Tab::Members, [](gc::Show& s) { s.typing = true, s.search = "mem"; }, "gwse"},
        {gc::Tab::Members, [](gc::Show& s) { s.ask = gc::Ask::Expel, s.asked = 1001, s.reason = "away"; }, "gwafd"},
        {gc::Tab::Positions, [](gc::Show& s) { s.pos = {2, "Guard", true, false, 5, 0}, s.position = 2; }, "gwfd"},
        {gc::Tab::Notice, [](gc::Show& s) { s.editing = true, s.subject = "To all", s.body = "Tonight"; }, "gwfd"},
    };
    for (const Case& c : cases)
        for (const bool all : {false, true}) {
            static gl::Model m;
            m = gl::Model{};
            gl::Frame f = frameOf(c.tab, 1, 20, true, 4, c.typed);
            f.typing = c.tab == gc::Tab::Members && !f.ask.shown, f.all = all;
            gl::fill(m, f, iconOf, nullptr, nullptr);
            std::string error;
            Rml::ElementDocument* d =
                rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& to) { gl::bind(to, m); }, 300, 100, &error);
            CHECK_EQ(error, std::string());
            const std::vector<Rml::Element*> fields = shownOf(d, c.field);
            CHECK(!fields.empty());
            for (size_t i = 0; i < fields.size(); ++i) {
                if (fields[i]->GetTagName() != "ua-field") continue;
                const int anchor = fields[i]->GetAttribute<int>("anchor", -1);
                CHECK_EQ(anchor, all && i == 0 ? 0 : -1);
            }
            CHECK(shownOf(d, "gwchosen").empty());  // the notice's words of many lines: not the one typed into
            rmlhost::close(d);
        }
}

TEST(uikit_guild_no_bare_words_in_flex_boxes) {
    for (const gl::Frame& f : everyState()) {
        static gl::Model m;
        m = gl::Model{};
        gl::fill(m, f, iconOf, nullptr, nullptr, actIcon);
        std::string error;
        Rml::ElementDocument* d =
            rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
        CHECK_EQ(error, std::string());
        std::string first;
        const int n = bareInFlex(d, first);
        if (n) std::printf("  tab %d: %d bare words in flex boxes, the first «%s»\n", int(f.tab), n, first.c_str());
        CHECK_EQ(n, 0);
        rmlhost::close(d);
    }
}


// 3.0.27-beta.5 (the laptop 15.12: «Reincarnated as a S» cut by the rights' column): every box that keeps its words on
// one line and hides what overflows ends them with an ellipsis (a field typed in aside) - in each tab and state
namespace {

int cutWithoutEllipsis(Rml::Element* e, std::string& first) {
    int n = 0;
    const Rml::Style::ComputedValues& v = e->GetComputedValues();
    const bool field = e->IsClassSet("gwfd") || e->IsClassSet("gwafd");  // typed in: its end seen, no ellipsis
    if (!field && e->IsVisible(true) && v.white_space() == Rml::Style::WhiteSpace::Nowrap &&
        v.overflow_x() == Rml::Style::Overflow::Hidden && v.text_overflow() != Rml::Style::TextOverflow::Ellipsis) {
        if (first.empty()) first = e->GetClassNames();
        ++n;
    }
    for (int i = 0; i < e->GetNumChildren(); ++i) n += cutWithoutEllipsis(e->GetChild(i), first);
    return n;
}

}  // namespace

TEST(uikit_guild_cut_words_end_with_an_ellipsis) {
    for (const gl::Frame& f : everyState()) {
        static gl::Model m;
        m = gl::Model{};
        gl::fill(m, f, iconOf, nullptr, nullptr, actIcon);
        std::string error;
        Rml::ElementDocument* d =
            rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
        CHECK_EQ(error, std::string());
        std::string first;
        const int n = cutWithoutEllipsis(d, first);
        if (n)
            std::printf("  tab %d: %d boxes cut without an ellipsis, the first «%s»\n", int(f.tab), n, first.c_str());
        CHECK_EQ(n, 0);
        rmlhost::close(d);
    }
}

// 3.0.27-beta.6 (the laptop's ui check 15.12: «без прав» 2.81 against the window): no word of the window fainter than
// the ui check's least contrast - in both looks, each tab and state (the words cut on purpose, ending with «…», aside)
TEST(uikit_guild_words_readable_in_every_state) {
    for (const bool light : {false, true}) {
        uitheme::Look look;
        look.tone = light ? uitheme::Tone::Light : uitheme::Tone::Dark;
        const uitheme::Theme theme = uitheme::themeFor(look, uitheme::Group::Windows);
        rmlhost::theme(&theme);
        for (const gl::Frame& f : everyState()) {
            static gl::Model m;
            m = gl::Model{};
            gl::fill(m, f, iconOf, nullptr, nullptr, actIcon);
            char ground[16];  // the window's own, as the game lays it (live_part's ground(): opaque by default)
            std::snprintf(ground, sizeof ground, "#%06xff", unsigned(uitheme::colour(theme, 0x10141C)));
            m.ground = ground;
            std::string error;
            Rml::ElementDocument* d =
                rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
            CHECK_EQ(error, std::string());
            int faint = 0;
            for (const uikit::uicheck::Word& w : uikit::uicheck::problems(d))
                if (!w.cut) {
                    std::printf("  %s, tab %d: «%s» %.2f #%06x on #%06x at %.0f,%.0f\n", light ? "light" : "dark",
                                int(f.tab), w.text.c_str(), w.contrast, w.colour, w.ground, w.x, w.y);
                    ++faint;
                }
            CHECK_EQ(faint, 0);
            rmlhost::close(d);
        }
    }
    rmlhost::theme(nullptr);
}

// 3.0.27-beta.7 (the body lower for 17 members' rows, the owner's «делай» 16.12): no word and no pressable part stands
// under the bottom of a box that hides what overflows it (the lists' places, the side, the window) - in any tab or
// state, the longest lists among them
namespace {

int hiddenUnder(Rml::Element* e, float bottom, std::string& first) {
    if (!e->IsVisible(true)) return 0;
    const float end = e->GetAbsoluteOffset(Rml::BoxArea::Border).y + e->GetBox().GetSize(Rml::BoxArea::Border).y;
    bool words = false;
    for (int i = 0; i < e->GetNumChildren(); ++i)
        if (const auto* t = dynamic_cast<const Rml::ElementText*>(e->GetChild(i)))
            words = words || t->GetText().find_first_not_of(" \n\t") != Rml::String::npos;
    int n = 0;
    if ((words || e->HasAttribute("data-hit")) && end > bottom + 0.5f) {
        if (first.empty())
            first = "«" + e->GetClassNames() + "» to " + std::to_string(int(end)) + " of " +
                    std::to_string(int(bottom));
        ++n;
    }
    if (e->IsClassSet("gdw") || e->GetComputedValues().overflow_y() != Rml::Style::Overflow::Visible)
        bottom = std::min(bottom, end);
    for (int i = 0; i < e->GetNumChildren(); ++i) n += hiddenUnder(e->GetChild(i), bottom, first);
    return n;
}

}  // namespace

TEST(uikit_guild_nothing_hidden_under_its_places_bottom) {
    std::vector<gl::Frame> frames = everyState();
    gl::Frame picks = frameOf(gc::Tab::Members, 1, 37, true, 20);  // the card's list of 19 positions
    picks.members.card.picking = true;
    frames.push_back(picks);
    frames.push_back(frameOf(gc::Tab::Positions, 1, 6, true, 20, [](gc::Show& sh) { sh.unfolded = true; }));
    gl::Frame emblems = frameOf(gc::Tab::Info, 1, 6, true);
    emblems.info.canEmblem = true;
    emblems.info.emblemWord = "Емблема…";
    emblems.info.picking = true;
    for (int i = 0; i < gc::kEmblemRows; ++i)
        emblems.info.emblems.push_back(gc::EmblemV{i, "emblem" + std::to_string(i) + ".bmp", "24×24", "", 24, true});
    emblems.info.emblemDir = "Відкрити теку emblem";
    emblems.info.emblemMore = "Ще 3 — прокрутіть коліщатком";
    frames.push_back(emblems);
    gl::Frame expelled = frameOf(gc::Tab::Expelled, 1, 6);
    for (int i = 0; i < gc::kExpelledRows; ++i)
        expelled.expelled.rows.push_back(gc::ExpelledRowV{"Expelled" + std::to_string(i), "за ботів"});
    frames.push_back(expelled);
    for (size_t k = 0; k < frames.size(); ++k) {
        static gl::Model m;
        m = gl::Model{};
        gl::fill(m, frames[k], iconOf, [](int) { return std::string("pic:emblem"); }, nullptr, actIcon);
        std::string error;
        Rml::ElementDocument* d =
            rmlhost::load(gl::rml(), [&](Rml::DataModelConstructor& c) { gl::bind(c, m); }, 300, 100, &error);
        CHECK_EQ(error, std::string());
        gc::Layout L;
        CHECK(gl::refit(d, L));
        std::string first;
        const int n = hiddenUnder(d, 1e9f, first);
        if (n) std::printf("  state %zu (tab %d): %d hidden, the first %s\n", k, int(frames[k].tab), n, first.c_str());
        CHECK_EQ(n, 0);
        rmlhost::close(d);
    }
}
