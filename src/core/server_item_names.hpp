#pragma once
#include <cstddef>
#include <cstdint>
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
};
const Look* looks(size_t& count);

// 3.0.24-beta.145: and the pictures' tables and the unidentified names (the looks')
enum class Table : uint8_t { None, Names, Descriptions, Pictures, UnidentifiedPictures, UnidentifiedNames };
// A path of the game's (data\english\idnum2itemdisplaynametable.txt ...), any case: which of the tables, if any
Table tableOf(const char* path);

// The table's text with a line (names, pictures) or a block (descriptions: number#, its lines, #) for each entry whose
// number it has none of - line ends as the text's own; the text as it is when none is missing. `added`: how many
std::string completed(Table t, const std::string& text, size_t* added = nullptr);

}  // namespace uagfx::serveritems
