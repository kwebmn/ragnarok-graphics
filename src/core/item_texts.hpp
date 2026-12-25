#pragma once
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

// 3.0.27-beta.65 (R-PSGMNH, a tester on Sleipnir: «не правильно в гри описание предмета» - its weight 350 for the
// server's 35, Max HP/SP +10% for +20%; the site and BornRok right): the HD client's descriptions are of 2007-2010,
// 1218 of the server's items are not so here. The right words, item by item by the server's scripts, are the team's
// (BornRok's table; tools/item_texts.py makes the lists); core/server_item_names lays them into the game's tables
namespace uagfx::itemtexts {

// An item in a table of descriptions as the game splits it (uaRO.exe FUN_004fe760, its reader 0x500fb1): a '#' or a
// line's end ends a token, one of digits alone is an item's number, those after it are its lines; a line that starts
// with "//" is a note. (The game skips a line that ends without its CR - three in the HD client's; here it is a line)
struct Block {
    int id = 0;
    std::vector<std::string_view> lines;  // in the text it was read from
};
std::vector<Block> blocksOf(std::string_view text);

// A block's letters, FNV-1a, without the spaces: the same words however cut into lines (as tools/item_texts.py's mark)
uint32_t markOf(const std::vector<std::string_view>& lines);

struct Text {
    uint16_t id;
    const char* words;  // the lines, '\n' between, the game's ^RRGGBB colours in them
};
struct Wrong {
    uint16_t id;
    uint32_t mark;  // of the client's own block that is not so on the server
};

// The lists of one table, by the number; a text whose number has no Wrong is one the HD client has none for
struct Lists {
    const Text* texts;
    size_t textCount;
    const Wrong* wrongs;
    size_t wrongCount;

    const char* wordsOf(int id) const;        // null: none
    bool wrong(int id, uint32_t mark) const;  // the client's own words known to be wrong
};
const Lists& described();     // idnum2itemdesctable.txt
const Lists& unidentified();  // num2itemdesctable.txt: weapons and armor

// itemslotcounttable.txt
struct Slots {
    uint16_t id;
    int8_t was;  // the HD client's count, -1: it has no line for the item
    uint8_t slots;
};
const Slots* slotCounts(size_t& count);
const Slots* slotsOf(int id);  // null: none

}  // namespace uagfx::itemtexts
