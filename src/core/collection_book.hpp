#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "core/window_panel.hpp"

namespace uagfx::refindex {
struct Index;
}

namespace uagfx::collection {

// 3.0.25-beta.22 (RO Classic+ - the owner 10.12 «1, 3,4,5,6,7,8,9», its 4 and 3; «нужно сделать так чтобы эту функцию
// можно было включать и выключать»): what the player did and gathered, kept on the computer as RO Classic+'s client
// keeps it - the parts that need no Windows

// 4: each character's kills of each monster for all time ([interface] kill_counts; a kill as «Полювання» counts one:
// a monster the character hit dies within 15 s) - uaro-graphics\kills.txt, a line a character: «<its name, spaces as
// %20> <monster>:<count>,...»
class Kills {
public:
    void kill(const std::string& character, int mob);
    int count(const std::string& character, int mob) const;
    long long total(const std::string& character) const;
    std::vector<std::pair<int, int>> of(const std::string& character) const;  // the most first, then by number
    std::string text() const;
    static Kills parse(const std::string& text);

private:
    std::map<std::string, std::map<int, int>> counts_;
};

// 3: the things each account ever held - in a bag, a cart, the storage, a card in a thing's slot ([interface]
// collection) - uaro-graphics\collection.txt, a line an account: «<account> <item>,<item>,...»
class Book {
public:
    bool note(const std::string& account, const std::vector<int>& items);  // true: one new at least
    bool has(const std::string& account, int item) const;
    std::string text() const;
    static Book parse(const std::string& text);

private:
    std::map<std::string, std::set<int>> held_;
};

// «Колекція»'s pages: the cards (every card one can get on the server - the reference's things of kind 6 - by name,
// the ones held marked), the pets (every pet of the reference by its monster's name, held: its egg), the character's
// kills (the most first)
struct Line {
    int id = 0;        // the card's item, the pet's egg, the monster
    std::string name;  // the card's, the pet's monster's, the monster's («#1234» one the reference has not)
    bool have = false;
    int count = 0;  // the kills' page: how many
};
struct Shown {
    std::vector<Line> lines;
    int have = 0;  // the held ones; the kills' page: the kinds of monsters killed
    int of = 0;    // all there are; the kills' page: the kills in all
};
Shown cards(const refindex::Index& ix, const Book& book, const std::string& account);
Shown pets(const refindex::Index& ix, const Book& book, const std::string& account);
Shown kills(const refindex::Index& ix, const Kills& kills, const std::string& character);

// The cards in a thing's slots (ITEM_INFO + 0x1C, four numbers): the reference's cards alone - a forged thing's first
// is 0xFF, a named one's 0xFE, an egg's 0xFF00 (their other numbers its maker or its pet, not cards)
std::vector<int> slotCards(const int cards[4], const refindex::Index& ix);

// «Колекція»'s card - its title and ✕, three tabs, kRows rows, ▲ ▼ under them (the pad's way to scroll; the wheel
// too); in the game's picture's pixels, its middle at the picture's, `scale` times 360 wide
constexpr int kRows = 14;
struct Layout {
    int x = 0, y = 0, w = 0, h = 0;
    float s = 1;
    panel::Box close, tabs[3], up, down;
    float listTop = 0, rowH = 0;
};
Layout layout(int targetWidth, int targetHeight, float scale);
enum class Part { None, Close, Tab, Row, Up, Down };
struct Hit {
    Part part = Part::None;
    int index = -1;  // the tab; the row on the screen
};
Hit hitTest(const Layout& L, float lx, float ly);  // the card's own pixels
int scrolled(int top, int steps, int lines);      // the first line shown after `steps` more, kept within the list

}  // namespace uagfx::collection
