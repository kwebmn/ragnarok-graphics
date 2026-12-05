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

enum class Table : uint8_t { None, Names, Descriptions };
// A path of the game's (data\english\idnum2itemdisplaynametable.txt ...), any case: which of the two tables, if any
Table tableOf(const char* path);

// The table's text with a line (names) or a block (descriptions: number#, its lines, #) for each entry whose number
// it has none of - line ends as the text's own; the text as it is when none is missing. `added`: how many
std::string completed(Table t, const std::string& text, size_t* added = nullptr);

}  // namespace uagfx::serveritems
