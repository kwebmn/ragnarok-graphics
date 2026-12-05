#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

// 3.0.24-beta.137 (the owner 5.12 on the uAthena update: «надо делать» - the server's items the client has no name
// for: «You got (1).», the Dead Branch Box, the Enchanter's 216 stones): when the game reads its item name table
// (idnum2itemdisplaynametable.txt) or its descriptions (idnum2itemdesctable.txt), in any of its folders, a line for
// each of the server's items it lacks - its name from the server's item list, a stone's words from what the server
// sends BornRok (db/client_iteminfo.txt). tools/server_item_names.py makes the list (server_item_names_data.inc).
namespace uagfx::serveritems {

struct Entry {
    uint16_t id;
    const char* name;  // as the table names it: spaces as '_'
    const char* desc;  // its description's lines ('\n' between), "" none
    // 3.0.24-beta.149 (the owner 5.12: «а можно еще описание предметов ... новых»): desc made from the server's item
    // list where the server sends none (tools/server_item_descs.py); a weapon's or armor's unidentified description
    // (num2itemdesctable.txt, "" none) and its slots (itemslotcounttable.txt: «Diva Axe [1]»)
    const char* unknown;
    uint8_t slots;
};
const Entry* entries(size_t& count);

// 3.0.24-beta.145 (the owner 5.12 «сделай по максимуму»: a server's card - the Scaraba Card - a red «no» sign in the
// bag and in «obtained»): a server's item whose look the client has (tools/server_item_looks.py) - a card the
// cards' own picture, Claymore_C Claymore's - its pictures' names (CP949) as the client's tables name them,
// identified and not, and its unidentified name ("" none)
struct Look {
    uint16_t id;
    const char* picture;      // idnum2itemresnametable.txt
    const char* unpicture;    // num2itemresnametable.txt
    const char* unname;       // num2itemdisplaynametable.txt: spaces as '_'
    // 3.0.24-beta.147: which of its pictures the HD client has itself (its icon and its sprite on the ground) - 1 the
    // picture, 2 the unidentified one; the others come with the builder's update (updates\2026-12-05-server-items.grf)
    uint8_t known;
};
const Look* looks(size_t& count);

// 3.0.24-beta.147 (the owner's «да» 5.12 to the builder's server-items.grf): a server's card's illustration - the
// picture its right click shows (Num2CardIllustNameTable.txt; texture\유저인터페이스\cardbmp\<name>.bmp) as the newer
// client names it - 266 of the pictures in the update, 48 the HD client's own
struct Illustration {
    uint16_t id;
    const char* name;  // CP949
};
const Illustration* illustrations(size_t& count);

// 3.0.24-beta.145: and the pictures' tables and the unidentified names (the looks'); .147 the cards' illustrations;
// .149 the unidentified descriptions and the slots' counts
enum class Table : uint8_t {
    None, Names, Descriptions, Pictures, UnidentifiedPictures, UnidentifiedNames, CardIllustrations,
    UnidentifiedDescriptions, SlotCounts
};
// A path of the game's (data\english\idnum2itemdisplaynametable.txt ...), any case: which of the tables, if any
Table tableOf(const char* path);

// 3.0.24-beta.147: whether the game has a file ("data\texture\...", CP949 as the game names it) - its archives,
// updates\'s, its folder
using Has = std::function<bool(const std::string& path)>;

// The table's text with a line (names, pictures) or a block (descriptions: number#, its lines, #) for each entry whose
// number it has none of - line ends as the text's own; the text as it is when none is missing. `added`: how many.
// 3.0.24-beta.147: a picture's line only where `has` finds its files (its icon, its .spr and .act; an illustration
// its cardbmp) - without `has`, the pictures the HD client has itself alone (Look::known), no illustration; `missing`
// how many were left out so
std::string completed(Table t, const std::string& text, size_t* added = nullptr, const Has& has = {},
                      size_t* missing = nullptr);

}  // namespace uagfx::serveritems
