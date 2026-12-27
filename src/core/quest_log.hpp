#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/quest_progress.hpp"
#include "core/reference_quests.hpp"
#include "core/settings/strings.hpp"

namespace uagfx::questlog {

// 3.0.27-beta.92 (the owner 27.12: «также можем диалог с квестами в клиенте сделать?», the mock-up approved; R-ANHT38:
// where am I in my quests): «Квесты» - the quests the site follows for the character (core/quest_progress) in three
// lists, what to do now and whom to go to. The words of a step: the site's own, else its quest's card's (the
// reference's core/reference_quests). No Windows here (win/quests_window draws it).
enum class Tab : uint8_t { Now, New, Done };
constexpr int kTabs = 3;

// «Соберите продукты. Девочке скажите … [Cezu: yuno 217, 114]»: the step's name, what to do, the place cut off
struct Words {
    std::string title, text;
};
Words split(const std::string& step);

struct Entry {
    Tab tab = Tab::New;
    std::string slug, card, title;  // card: the quest's page in the reference, "" none there
    int step = 0, steps = 0, percent = 0;  // percent: of the steps behind
    std::string over;           // «Киль Хайр · шаг 4 из 30»
    std::string heading, text;  // the step's name and what to do; a quest not begun: its name, what it is about
    std::string note;           // a special case's words: where it begins, what goes first, that it goes no further
    std::string npc, map;       // whom to go to; "" none
    int x = -1, y = -1;
    bool way = false;           // the way there can be shown
};
// In the site's order
std::vector<Entry> entries(const std::vector<questprogress::State>& states,
                           const std::vector<refquests::Quest>& quests, settings::Lang l);
std::vector<int> of(const std::vector<Entry>& all, Tab tab);  // the places of a tab's in `all`

// 3.0.27-beta.93 (the owner 27.12: «давай» - a search and groups by towns): the rows of a tab's list. «Не начато» goes
// by the towns the quests begin in, the character's own first, then by name; a town folded shows its name and how many.
// The words sought (any case; a quest's name, its slug, its NPC, its town) open the towns and leave what has them.
struct Row {
    int entry = -1;  // its place in `all`; -1: a town's
    int town = -1, count = 0;
    bool open = false;
    std::string name;
};
struct View {
    Tab tab = Tab::New;
    std::string find;
    std::vector<int> open;  // the towns unfolded
    int here = -1;          // the character's town
};
std::vector<Row> rows(const std::vector<Entry>& all, const View& view, settings::Lang l);

}  // namespace uagfx::questlog
