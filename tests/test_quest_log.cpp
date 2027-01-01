// 3.0.27-beta.92 (the owner 27.12; R-ANHT38): «Квесты» - the site's answer into three lists, a step's words
#include <string>
#include <vector>

#include "core/quest_log.hpp"
#include "core/quest_towns.hpp"
#include "core/settings/strings.hpp"
#include "test.hpp"

using namespace uagfx;
using questlog::Tab;
using settings::Lang;

namespace {

const char* kAnswer = R"({"char":"Another","quests":[
  {"slug":"story-kiel-hyre","value":5,"started":true,"done":false,"step":2,"steps":3,"stuck":false,"repeat":false,
   "after":null,"card":"story-kiel-hyre","title":null,"text":null,
   "npc":{"name":"Cezu","map":"yuno","x":217,"y":114}},
  {"slug":"bazo","value":1,"started":true,"done":false,"step":2,"steps":4,"stuck":false,"repeat":true,"after":null,
   "card":"weapon-lvl4","title":{"ua":"Зброя: Bazo","ru":"Оружие: Bazo","en":"Weapon: Bazo"},
   "text":{"ua":"Принесіть матеріали. Gold ×10.","ru":"Принесите материалы. Gold ×10.","en":"Bring them. Gold ×10."},
   "npc":{"name":"Bazo","map":"umbala","x":117,"y":285}},
  {"slug":"dead-end","value":50,"started":true,"done":false,"step":1,"steps":2,"stuck":true,"card":"gone",
   "npc":{"name":"Nobody","map":"yuno","x":1,"y":2}},
  {"slug":"wings","value":0,"started":false,"done":false,"step":1,"steps":2,"repeat":true,"card":"wings",
   "npc":{"name":"Old dreamer","map":"prt_in","x":156,"y":24}},
  {"slug":"lycan","value":0,"started":false,"done":false,"step":1,"steps":2,"after":"story-kiel-hyre","card":"lycan",
   "npc":{"name":"Sherlock","map":"umbala","x":113,"y":132}},
  {"slug":"story-other","value":108,"started":true,"done":true,"step":30,"steps":30,"npc":null}]})";

refquests::Quest card(const std::string& slug, const std::string& title, const std::vector<std::string>& steps) {
    refquests::Quest q;
    q.slug = slug;
    q.title[refquests::Ru] = q.title[refquests::En] = title;
    q.summary[refquests::Ru] = "О чём это.";
    q.steps[refquests::Ru] = steps;
    return q;
}

std::vector<refquests::Quest> cards() {
    std::vector<refquests::Quest> q = {
        card("story-kiel-hyre", "Киль Хайр",
             {"Возьмитесь за доставку. Подойдите.", "Соберите продукты. Скажите «Да». [Cezu: yuno 217, 114]",
              "Конец."}),
        card("wings", "Flying Angel", {"Начните в Пронтере.", "Дальше."}),
        card("lycan", "Lycan", {"Первый.", "Второй."}),
        card("weapon-lvl4", "Оружие 4-го уровня", {"Не тот."}), card("story-other", "Другой", {"Шаг."})};
    q[1].minLevel = 70;
    return q;
}

std::vector<questlog::Entry> all(Lang l = Lang::Ru) {
    std::vector<questprogress::State> s;
    CHECK(questprogress::parse(kAnswer, s));
    return questlog::entries(s, cards(), l);
}

}  // namespace

TEST(quest_log_a_steps_words) {
    questlog::Words w = questlog::split("Соберите продукты. Скажите «Да». И ещё. [Cezu: yuno 217, 114]");
    CHECK_EQ(w.title, std::string("Соберите продукты"));
    CHECK_EQ(w.text, std::string("Скажите «Да». И ещё."));
    w = questlog::split("Навестите коттедж.");
    CHECK_EQ(w.title, std::string("Навестите коттедж"));
    CHECK(w.text.empty());
    w = questlog::split("");
    CHECK(w.title.empty() && w.text.empty());
    // a bracket inside the words is not the place's
    CHECK_EQ(questlog::split("Take it. See [1] there").text, std::string("See [1] there"));
}

TEST(quest_log_three_lists) {
    const std::vector<questlog::Entry> e = all();
    CHECK_EQ(e.size(), size_t(6));
    CHECK(questlog::of(e, Tab::Now) == (std::vector<int>{0, 1, 2}));
    CHECK(questlog::of(e, Tab::New) == (std::vector<int>{3, 4}));
    CHECK(questlog::of(e, Tab::Done) == (std::vector<int>{5}));
}

TEST(quest_log_a_step_of_the_card) {
    const questlog::Entry k = all()[0];
    CHECK_EQ(k.title, std::string("Киль Хайр"));
    CHECK_EQ(k.over, std::string("Киль Хайр · шаг 2 из 3"));
    CHECK_EQ(k.heading, std::string("Соберите продукты"));
    CHECK_EQ(k.text, std::string("Скажите «Да»."));
    CHECK(k.npc == "Cezu" && k.map == "yuno" && k.x == 217 && k.y == 114 && k.way);
    CHECK_EQ(k.percent, 33);
    CHECK(k.note.empty() && k.card == "story-kiel-hyre");
}

TEST(quest_log_the_sites_own_words) {
    const questlog::Entry b = all()[1];
    CHECK_EQ(b.title, std::string("Оружие: Bazo"));
    CHECK_EQ(b.heading, std::string("Принесите материалы"));
    CHECK_EQ(b.text, std::string("Gold ×10."));
    CHECK_EQ(b.card, std::string("weapon-lvl4"));
    CHECK_EQ(all(Lang::Uk)[1].heading, std::string("Принесіть матеріали"));
    CHECK_EQ(all(Lang::En)[1].title, std::string("Weapon: Bazo"));
}

TEST(quest_log_the_special_cases) {
    const std::vector<questlog::Entry> e = all();
    // the server cannot take it further: no way, whom to ask; its card is not in the reference
    CHECK(!e[2].way && e[2].card.empty() && !e[2].note.empty());
    CHECK_EQ(e[2].title, std::string("dead-end"));
    CHECK_EQ(e[2].note, std::string(settings::tr(Lang::Ru, settings::Text::QuestsStuck)));
    // not begun: what it is about, where it begins, that it can be repeated; the level it is for
    CHECK_EQ(e[3].heading, std::string("Flying Angel"));
    CHECK_EQ(e[3].text, std::string("О чём это."));
    CHECK(e[3].way && e[3].over.find("70") != std::string::npos);
    CHECK(e[3].note.find(settings::tr(Lang::Ru, settings::Text::QuestsBegin)) == 0);
    CHECK(e[3].note.find(settings::tr(Lang::Ru, settings::Text::QuestsAgain)) != std::string::npos);
    // another quest goes first: its name, no way to an NPC with nothing to say
    CHECK(!e[4].way && e[4].note.find("«Киль Хайр»") != std::string::npos);
    // done
    CHECK(!e[5].way && e[5].percent == 100 && e[5].npc.empty());
    CHECK_EQ(e[5].note, std::string(settings::tr(Lang::Ru, settings::Text::QuestsDoneText)));
}

// The site before 27.12 gave no card, no words of its own: the quest's page is its slug
TEST(quest_log_the_old_answer) {
    std::vector<questprogress::State> s;
    CHECK(questprogress::parse(R"({"quests":[{"slug":"wings","step":2,"steps":2,"started":true,"done":false,
        "npc":{"name":"A","map":"yuno","x":1,"y":2}}]})", s));
    const std::vector<questlog::Entry> e = questlog::entries(s, cards(), Lang::Ru);
    CHECK(e.size() == 1 && e[0].card == "wings" && e[0].heading == "Дальше" && e[0].way);
    CHECK(questlog::entries(s, {}, Lang::Ru)[0].title == "wings");  // no reference read yet
}

// 3.0.27-beta.93: «Не начато» by towns, the search
TEST(quest_log_a_maps_town) {
    using questlog::townName;
    using questlog::townOf;
    const auto town = [](const char* map) { return std::string(townName(townOf(map), Lang::En)); };
    CHECK_EQ(town("prontera"), std::string("Prontera"));
    CHECK_EQ(town("prt_in"), std::string("Prontera"));
    CHECK_EQ(town("moc_ruins"), std::string("Morocc"));
    CHECK_EQ(town("moc_para01"), std::string("Eden Group"));
    CHECK_EQ(town("malaya"), std::string("Port Malaya"));
    CHECK_EQ(town("mal_in02"), std::string("Malangdo"));
    CHECK_EQ(town("man_in01"), std::string("New World"));
    CHECK_EQ(town("mjolnir_09"), std::string("Other places"));
    CHECK_EQ(town(""), std::string("Other places"));
}

namespace {
std::vector<questlog::Entry> fresh() {
    std::vector<questlog::Entry> out;
    const char* const k[][4] = {{"wings", "Крылья", "Old dreamer", "prt_in"}, {"lycan", "Ликан", "Sherlock", "umbala"},
                                {"thief", "Профессия Thief", "Guide", "moc_prydb1"},
                                {"book", "Книга", "Boy", "prontera"},
                                {"sword", "Меч", "Kelve", "mjolnir_09"}};
    for (const auto& q : k) {
        questlog::Entry e;
        e.slug = q[0], e.title = q[1], e.npc = q[2], e.map = q[3];
        out.push_back(e);
    }
    out[1].tab = Tab::Done;
    questlog::Entry e = out[1];
    e.tab = Tab::New, e.slug = "utan";
    out.push_back(e);
    return out;
}
std::string told(const std::vector<questlog::Row>& rows) {
    std::string s;
    for (const questlog::Row& r : rows)
        s += r.entry < 0 ? "[" + r.name + (r.open ? " -" : " +") + std::to_string(r.count) + "]" : r.name + ";";
    return s;
}
}  // namespace

TEST(quest_log_the_new_ones_by_towns) {
    questlog::View v;
    CHECK_EQ(told(questlog::rows(fresh(), v, Lang::Ru)),
             std::string("[Моррок +1][Пронтера +2][Умбала +1][Другие места +1]"));
    v.here = questlog::townOf("um_in"), v.open = {questlog::townOf("prontera")};
    CHECK_EQ(told(questlog::rows(fresh(), v, Lang::Ru)),
             std::string("[Умбала +1][Моррок +1][Пронтера -2]Крылья;Книга;[Другие места +1]"));
    v.tab = Tab::Done;  // the others as they were
    CHECK_EQ(told(questlog::rows(fresh(), v, Lang::Ru)), std::string("Ликан;"));
}

TEST(quest_log_the_search) {
    questlog::View v;
    v.find = " кРЫ ";
    CHECK_EQ(told(questlog::rows(fresh(), v, Lang::Ru)), std::string("[Пронтера -1]Крылья;"));
    v.find = "sherl";  // the NPC
    CHECK_EQ(told(questlog::rows(fresh(), v, Lang::Ru)), std::string("[Умбала -1]Ликан;"));
    v.find = "пронт";  // the town
    CHECK_EQ(told(questlog::rows(fresh(), v, Lang::Ru)), std::string("[Пронтера -2]Крылья;Книга;"));
    v.find = "zzz";
    CHECK(questlog::rows(fresh(), v, Lang::Ru).empty());
    v.find = "   ";
    CHECK_EQ(questlog::rows(fresh(), v, Lang::Ru).size(), size_t(4));
}
