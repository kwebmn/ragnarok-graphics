#pragma once
#include <array>
#include <map>
#include <set>
#include <string>

namespace uagfx::hotbar {

// 3.0.11-beta.78 (the owner: «на панели скилов не те скилы появляются, с других аккаунтов, плюс появляются те которых
// на чаре нету»): uaRO.exe keeps its hotkeys bar in the registry by the character's place on the selection screen
// (SITEM<slot><langtype><page x 3 + index>, FUN_004d0500) - not by the account: every account's first character
// shares one bar. The driver keeps each character's own, by its name (unique on a server), in
// uaro-graphics\hotbar-bars.txt: a line a character - its name and its 27 slots as the game's session has them (hex),
// with their levels.
constexpr int kBarSlots = 27;
// 3.0.27-beta.15 (RO Classic+ idea 12: «до 4, всего 40 ячеек ... Ячейки сверх тех, что хранит сервер, — в файле у
// игрока»): the slots' space of the bars - 0-26 the game's, 27-39 the player's own cells (in the driver's file)
constexpr int kGameSlots = kBarSlots, kOwnCells = 13, kAllSlots = kGameSlots + kOwnCells;
struct Bar {
    std::array<std::string, kBarSlots> slots;  // "##AC_DOUBLE" a skill, "501" an item, "" none
    std::array<int, kBarSlots> levels{};
    bool operator==(const Bar& o) const { return slots == o.slots && levels == o.levels; }
    bool operator!=(const Bar& o) const { return !(*this == o); }
};
using Bars = std::map<std::string, Bar>;  // by the character's name (the game's code page)

Bars parseBars(const std::string& text);  // a line it cannot read skipped
std::string barsText(const Bars& bars);
// Its skills the character has not learned (`learned`: their AEGIS names) taken out; how many
int dropUnlearned(Bar& bar, const std::set<std::string>& learned);
// 3.0.11-beta.147 (the owner: a cell's icon dragged to another cell, off the bar to take it away): two slots swapped
// with their levels (to an empty one: moved there); a slot emptied; a slot out of the bar changes nothing
void swapSlots(Bar& bar, int a, int b);
void emptySlot(Bar& bar, int slot);

// 3.0.27-beta.15 (idea 12): the own cells (a bar of their own, [interface] hotbar_own) by the character's name and
// its bar's profile («<name>#<n>», the first the name alone) - their values as the game's slots ("##AL_HEAL" a skill,
// "501" an item, "" none) and a skill's level; uaro-graphics\hotbar-own.txt, a line each, as the bars' file
struct Own {
    std::array<std::string, kOwnCells> slots;
    std::array<int, kOwnCells> levels{};
    bool operator==(const Own& o) const { return slots == o.slots && levels == o.levels; }
    bool operator!=(const Own& o) const { return !(*this == o); }
};
using Owns = std::map<std::string, Own>;
Owns parseOwns(const std::string& text);  // a line it cannot read skipped
std::string ownsText(const Owns& owns);

// Whose own bar stands in the game's (3.0.11-beta.78), as the frames see the game: a character's own bar is put when
// it comes in. 3.0.27-beta.40 (R-K26PHC: several game windows - a sniper back from the character selection came in
// with the priest's skills of the other window): the game reads its F-row again at each entry, from the registry all
// its windows share - forgotten at the login screens, the same character's own bar put again at its next entry
class BarOwner {
public:
    // Once a frame: in the world with the character's name ("" not read yet), or not in it (the login screens). True:
    // the character came in - its own bar to put
    bool cameIn(bool world, const std::string& name);
    const std::string& name() const { return of_; }
    void forget() { of_.clear(); }

private:
    std::string of_;
};

}  // namespace uagfx::hotbar
