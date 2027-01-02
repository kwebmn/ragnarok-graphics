#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/window_panel.hpp"

namespace uagfx::targetcard {

// 3.0.11-beta.38 (stage 7 of the new interface, the HUD; the owner: «делай карточку цели»): the monster the
// character fights, in a short card at the screen's top middle, style A (the concept's target16, v19_cave) - its
// picture in a round, its name, «Lv 15», its element as a chip («Undead 1»), a book that opens its card in
// «Довідник»; pointed at - its race and size, its HP and experience, the elements that hurt it most and those that
// heal it. The parts that need no Windows; the words go over it by GDI (win/target_card).

struct Data {
    int mob = 0;
    std::string name;
    int level = 0;
    std::string element;  // «Undead 1»: its element's name (the game's, English) and level
    uint32_t elementRgb = 0x9AA3B5;
    std::string kind;     // «Undead · Medium · Boss»
    std::string numbers;  // «HP 2 772 · Base 1 002 · Job 643»
    std::string weak;     // «Fire 200 %, Holy 200 %» - the most hurting, from 150 %
    std::string heals;    // «Poison, Dark» - those that heal it
    const panel::Picture* picture = nullptr;  // its standing frame fitted into the round; none: a dark round
    // 3.0.11-beta.68 (the concept's «карточка цели со строкой «Ваша панель»»): the hotbar's skills' element
    // multipliers on it («Fire Bolt ×2 · Jupitel Thunder ×1», core/bar_hint); "" none
    std::string bar;
    // 3.0.11-beta.86 (the concept «Контроллер в интерфейсе uaRO», stage 2): played with the controller - the card's
    // end says its buttons (A attacks, the right stick another target), PlayStation's look
    bool pad = false, padSony = false;
    // 3.0.11-beta.95 (the owner: «Полоски HP мобов - всем показывай»): its HP per cent from its name line
    // (core/mob_hp); -1 not known - no bar
    int hp = -1;
    // 3.0.25-beta.22 (RO Classic+ 4): the character's kills of it for all time ([interface] kill_counts); -1 not shown
    int kills = -1;
    // 3.0.25-beta.23 (RO Classic+ 7): a pet-to-be's taming chance now, hundredths of a per cent as the server counts
    // it (core/chances; [interface] taming_chance); -1 not shown
    int taming = -1;
    // 3.0.27-beta.12 (RO Classic+ idea 17): [interface] boss_frame - its distance in cells (-1 not shown) and its rank
    // for the frame (0 none, 1 a boss violet, 2 an MVP gold); [interface] target_of_target - whom it hits («вас», a
    // name; "" not shown)
    int cells = -1;
    int frame = 0;
    std::string whom;
};
struct Texts {
    std::string weak;   // «Слабкий до: {1}»
    std::string heals;  // «Лікують: {1}»
    std::string book;   // the book's tip: «Картка в довіднику»
    std::string bar{};  // 3.0.11-beta.68: «Ваша панель: {1}»
    std::string attack{}, next{};  // 3.0.11-beta.86: «Атака», «Інша ціль»
    std::string kills{};           // 3.0.25-beta.22: «вбито {1}» ("" not said)
    std::string taming{};          // 3.0.25-beta.23: «приручення {1}» ("" not said)
    std::string cells{};           // 3.0.27-beta.12 (idea 17): «за {1} кл.» ("" not said)
    std::string whom{};            // «б'є {1}» ("" not said)
};
// «Lv 12», the kills after it («Lv 12 · вбито 1 234») while they are shown
std::string levelText(const Data& d, const Texts& t);

struct Layout {
    float s = 1;
    int x = 0, y = 0, w = 0, h = 0;  // the picture in the target
    panel::Box card, round, name, level, element, book;
    panel::Box hints;    // 3.0.11-beta.86: the controller's buttons at its end (w 0: none)
    panel::Box details;  // under the card while pointed at (w 0: none)
    panel::Box hp, hpText;  // 3.0.11-beta.95: the HP bar under the name and its per cent (w 0: not known)
};
// Its top middle at (centreX, top) in the target; `details`: pointed at - its lines under it
Layout layout(const Data& d, const Texts& t, int centreX, int top, float scale, bool details);

enum class Part : uint8_t { None, Card, Book };
Part hitTest(const Layout& L, float x, float y);  // the picture's pixels

enum class Align : uint8_t { Left, Right, Center };
struct Words {
    panel::Box box;
    std::string text;  // UTF-8
    uint32_t rgb = 0xECEFF5;
    float px = 12;
    bool bold = false;
    Align align = Align::Left;
};
// 3.0.18-beta.18 (the RML card, win/target_card): the details' lines and their colours (0xRRGGBB), the first bold
std::vector<std::pair<std::string, uint32_t>> detailLines(const Data& d, const Texts& t);

// The elements hurting a monster of `element` at `level` most (from 150 %, the most first, at most `most`) and those
// healing it, by the server's table (refpages::elementDamage): their numbers 0-9
struct Weakness {
    std::vector<std::pair<int, int>> weak;  // element, per cent
    std::vector<int> heals;
};
Weakness weakness(int element, int level, size_t most = 3);

// 3.0.27-beta.12 (RO Classic+ idea 17, «Цель цели»): each monster's last hit and whom it hit (0x008a, 0x01de, 0x0114
// by their source) - whom it hits now: that one within kWhomMs
constexpr uint64_t kWhomMs = 5000;
constexpr size_t kMostHeard = 512;
class Hits {
public:
    void heard(uint32_t source, uint32_t target, uint64_t nowMs);
    uint32_t whom(uint32_t source, uint64_t nowMs) const;  // 0 none
    void forget(uint32_t id);                              // out of sight, or dead
    void clear();                                          // another map
    size_t size() const { return last_.size(); }

private:
    std::unordered_map<uint32_t, std::pair<uint32_t, uint64_t>> last_;  // source: its target, when
};
// 3.0.29-beta.77: whether the character's blow on `struck` makes it the card's (`held` the one there now, `mine` the
// character's own, `fresh` a blow of late). A ground skill strikes everyone round it, time and again: it begins the
// card, and takes it from no monster the character still fights
bool takesCard(bool ground, uint32_t struck, uint32_t held, bool mine, bool fresh);
// The cells between two, as the server counts a reach: the longer of the two sides
int cellsApart(int ax, int ay, int bx, int by);
// 3.0.27-beta.12 («рамка босса»): the one in sight the card shows with no target of its own - an MVP before a boss,
// the nearer first; 0 none (no boss in sight)
struct Seen {
    uint32_t id = 0;
    int rank = 0;  // 0 plain, 1 a boss, 2 an MVP
    int cells = 0;
};
uint32_t bossToShow(const std::vector<Seen>& seen);

}  // namespace uagfx::targetcard
