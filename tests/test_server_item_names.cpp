#include <algorithm>
#include <cstddef>
#include <set>
#include <string>
#include <vector>

#include "core/server_item_names.hpp"
#include "test.hpp"

namespace si = uagfx::serveritems;

// 3.0.24-beta.137: the two tables by their names, in any folder and case; others not
TEST(server_item_names_tables_by_name) {
    CHECK(si::tableOf("data\\english\\idnum2itemdisplaynametable.txt") == si::Table::Names);
    // 3.0.24-beta.149: the unidentified descriptions ("num2..." - never the "idnum2..." one) and the slots' counts
    CHECK(si::tableOf("data\\english\\num2itemdesctable.txt") == si::Table::UnidentifiedDescriptions);
    CHECK(si::tableOf("data\\english\\idnum2itemdesctable.txt") == si::Table::Descriptions);
    CHECK(si::tableOf("data\\itemslotcounttable.txt") == si::Table::SlotCounts);
    CHECK(si::tableOf("data\\itemSlotCountTable.txt") == si::Table::SlotCounts);  // as uaRO.exe names it
    // the game's event tables: a name whole
    CHECK(si::tableOf("data\\EventNum2itemDescTable.txt") == si::Table::None);
    CHECK(si::tableOf("data\\EventIdNum2itemDescTable.txt") == si::Table::None);
    CHECK(si::tableOf("DATA\\IDNUM2ITEMDISPLAYNAMETABLE.TXT") == si::Table::Names);
    CHECK(si::tableOf("data\\idnum2itemdesctable.txt") == si::Table::Descriptions);
    CHECK(si::tableOf("idnum2itemdesctable.txt") == si::Table::Descriptions);
    CHECK(si::tableOf("data\\xidnum2itemdisplaynametable.txt") == si::Table::None);
    CHECK(si::tableOf(nullptr) == si::Table::None);
}

// The Dead Branch Box (12999, R-SRDKYB) comes in by its server name; a number the table has stays as it is
TEST(server_item_names_names_added_once) {
    size_t added = 0;
    const std::string table = "//file start\r\n501#Red_Potion#\r\n";
    const std::string out = si::completed(si::Table::Names, table, &added);
    CHECK(added > 3000);
    CHECK(out.rfind(table, 0) == 0);
    CHECK(out.find("12999#Dead_Branch_Box#\r\n") != std::string::npos);
    CHECK(out.find("\n501#") == out.rfind("\n501#"));  // its own line only, not one more
    size_t again = 1;
    CHECK(si::completed(si::Table::Names, out, &again) == out && again == 0);
    const std::string own = "12999#Our_Box#\n";
    CHECK(si::completed(si::Table::Names, own).find("12999#Dead_Branch_Box#") == std::string::npos);
    CHECK(si::completed(si::Table::Names, own).find("\r\n") == std::string::npos);  // its own line ends
}

// A stone's description as a block: number#, its lines (CRLF), #. 3.0.24-beta.149: every other item of the server's
// one made from its item list (tools/server_item_descs.py) - the Dead Branch Box too
TEST(server_item_names_descriptions_blocks) {
    size_t added = 0;
    const std::string out = si::completed(si::Table::Descriptions, "501#\r\nA potion\r\n#\r\n", &added);
    CHECK(added == 3288);
    CHECK(out.find("8000#\r\n^0000FFSTR +1^000000\r\nAn enchantment put into a hidden card cell by the Enchanter "
                   "(cell 1 strength).\r\nFound on: weapons, headgear, accessories.\r\n#\r\n") != std::string::npos);
    CHECK(out.find("12999#\r\nContains ^0000883 Dead Branch^000000.\r\n^ffffff_^000000\r\nWeight: ^7777771^000000"
                   "\r\n#\r\n") != std::string::npos);
}

// 3.0.24-beta.149 (the owner 5.12: «а можно еще описание предметов ... новых», «Сервер + фраза из клиента»): the
// descriptions as the client's own read and as our item card reads them - the class, the attack, the weight, the
// levels, the slots and the jobs from the server's item list (Diva Axe: no effect there), what a script does in the
// client's words, «Has a special effect.» for a part with no words; never another server's text
TEST(server_item_names_descriptions_from_the_server_s_list) {
    const std::string out = si::completed(si::Table::Descriptions, "501#\r\nA potion\r\n#\r\n");
    CHECK(out.find("1320#\r\nWeapon Class: ^777777One-handed Axe^000000\r\nAttack Strength: ^777777180^000000\r\n"
                   "Weight: ^777777180^000000\r\nWeapon Level: ^7777774^000000\r\nRequired Level: ^77777799^000000"
                   "\r\nSlot: ^7777771^000000\r\nJobs: ^777777Novice, Knight, Crusader, Blacksmith, Alchemist and "
                   "Assassin^000000\r\n#\r\n") != std::string::npos);
    CHECK(out.find("11621#\r\nRestores ^000088325 HP^000000.\r\n^ffffff_^000000\r\nWeight: ^7777777^000000\r\n"
                   "#\r\n") != std::string::npos);
    CHECK(out.find("4514#\r\nIncrease damage on Undead monsters by 20%.\r\nItem Class: ^777777Card^000000\r\n"
                   "Compound on: ^777777Weapon^000000\r\nWeight: ^7777771^000000\r\n#\r\n") != std::string::npos);
    CHECK(out.find("4994#\r\nHas a special effect.\r\nItem Class: ^777777Card^000000\r\nCompound on: "
                   "^777777Armor^000000\r\n") != std::string::npos);  // its refine's bonuses: a condition
    const size_t box = out.find("13915#\r\nLends ^000088");
    CHECK(box != std::string::npos && out.find("^000000 for 7 days.\r\n", box) != std::string::npos);
    CHECK_EQ(std::count(out.begin(), out.end(), '#'), std::ptrdiff_t(2 * (1 + 3288)));  // no '#' in a line
}

TEST(server_item_names_the_newer_client_s_words_first) {  // 3.0.24-beta.150: the builder's phrases
    const std::string out = si::completed(si::Table::Descriptions, "501#\r\nA potion\r\n#\r\n");
    CHECK(out.find("6096#\r\nA blue freshwater fish. This is considered food for Leaf Cat pets.\r\n"
                   "Weight: ^7777771^000000\r\n#\r\n") != std::string::npos);
    CHECK(out.find("25233#\r\nNecessity for making dolls and teddy bears. This is considered food for Teddy Bear "
                   "pets.\r\nWeight: ^7777771^000000\r\n#\r\n") != std::string::npos);
    CHECK(out.find("6755#\r\nWeight: ^7777771^000000\r\n#\r\n") != std::string::npos);  // its words garbled: none
}


namespace {
// The game's own split of a table (uaRO.exe FUN_004fe760): a '#' ends a token unless the token starts with "//"; '\r'
// ends a line - in the descriptions' mode (lines) a non-empty one that is no "//" note is a token too; '\n' starts
// the next
std::vector<std::string> gameTokens(const std::string& text, bool lines) {
    std::vector<std::string> out;
    size_t start = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '\n') {
            start = i + 1;
        } else if (c == '\r') {
            const std::string tok = text.substr(start, i - start);
            if (lines && !tok.empty() && tok.compare(0, 2, "//") != 0) out.push_back(tok);
            start = i + 1;
        } else if (c == '#' && text.compare(start, 2, "//") != 0) {
            out.push_back(text.substr(start, i - start));
            start = i + 1;
        }
    }
    return out;
}

bool allDigits(const std::string& s) {
    return !s.empty() && s.find_first_not_of("0123456789") == std::string::npos;
}
}  // namespace

// 3.0.24-beta.142 (5.12: .137-.141 died at the game's start on the owner's PC - «не запускается новая версия»): the
// game takes the names table's tokens in pairs, number and name, until it meets the list's end exactly (FUN_00500420);
// one '#' in a server name (32404 «Engine_pile_bunker____#_!todo_check_english_name») made the count odd, the loop ran
// past the list's end. Every added line: a number, a name, two '#'
TEST(server_item_names_keep_the_game_s_pairs) {
    const std::string table = "//file start\r\n501#Red_Potion#\r\n502#Orange_Potion#\r\n";
    const std::string out = si::completed(si::Table::Names, table);
    const std::vector<std::string> t = gameTokens(out, false);
    CHECK(t.size() % 2 == 0);
    size_t bad = 0;
    for (size_t k = 0; k + 1 < t.size(); k += 2)
        if (!allDigits(t[k])) ++bad;
    CHECK_EQ(int(bad), 0);
    CHECK(out.find("32404#Engine_pile_bunker#\r\n") != std::string::npos);  // the server's note after '#' left out
}

// The descriptions: a token of digits alone is an item's number to the game - only the blocks' first lines are
namespace {
size_t numbersOf(const std::string& text) {
    size_t n = 0;
    for (const std::string& tok : gameTokens(text, true))
        if (allDigits(tok)) ++n;
    return n;
}
}  // namespace

TEST(server_item_names_descriptions_keep_the_game_s_numbers) {
    const std::string table = "501#\r\nA potion.\r\n#\r\n";
    size_t added = 0;
    const std::string out = si::completed(si::Table::Descriptions, table, &added);
    CHECK(added > 0);
    CHECK_EQ(int(numbersOf(out)), int(1 + added));
}

// 3.0.24-beta.145 (the owner 5.12 «сделай по максимуму»: a server's card - the Scaraba Card 4505 - a red «no» sign in
// the bag and in «obtained»): the picture tables and the unidentified names by their names, in any folder and case
TEST(server_item_names_picture_tables_by_name) {
    CHECK(si::tableOf("data\\english\\idnum2itemresnametable.txt") == si::Table::Pictures);
    CHECK(si::tableOf("DATA\\NUM2ITEMRESNAMETABLE.TXT") == si::Table::UnidentifiedPictures);
    CHECK(si::tableOf("data\\num2itemdisplaynametable.txt") == si::Table::UnidentifiedNames);
    CHECK(si::tableOf("data\\num2itemresnametable.txt.bak") == si::Table::None);
    CHECK(si::tableOf("data\\xnum2itemresnametable.txt") == si::Table::None);
}

namespace {
const std::string kCard = "\xc0\xcc\xb8\xa7\xbe\xf8\xb4\xc2\xc4\xab\xb5\xe5";  // every card's picture in the client
const std::string kClaymore = "\xc5\xa9\xb7\xb9\xc0\xcc\xb8\xf0\xbe\xee";
const std::string kBastard = "\xb9\xd9\xbd\xba\xc5\xb8\xb5\xe5\xbc\xd2\xb5\xe5";  // the unidentified two-handed swords'
}  // namespace

// A server's card takes the cards' own picture, as each of the client's cards does; once
TEST(server_item_names_a_servers_card_gets_the_cards_picture) {
    size_t added = 0;
    const std::string table = "4001#" + kCard + "#\r\n";
    const std::string out = si::completed(si::Table::Pictures, table, &added);
    CHECK(added > 500);
    CHECK(out.rfind(table, 0) == 0);
    CHECK(out.find("\r\n4505#" + kCard + "#\r\n") != std::string::npos);
    size_t again = 1;
    CHECK(si::completed(si::Table::Pictures, out, &again) == out && again == 0);
    CHECK(si::completed(si::Table::UnidentifiedPictures, table).find("\n4505#" + kCard + "#\r\n") != std::string::npos);
    CHECK(si::completed(si::Table::UnidentifiedNames, "4001#Card#\n").find("\n4505#Card#\n") != std::string::npos);
}

// An item of a look the client has takes its pictures and its unidentified name: Claymore_C (1190) Claymore's (1163);
// one with no such look (the Taurus Sword 1100) nothing
TEST(server_item_names_a_same_look_item_takes_its_pictures) {
    const std::string start = "1163#" + kClaymore + "#\n";
    CHECK(si::completed(si::Table::Pictures, start).find("\n1190#" + kClaymore + "#\n") != std::string::npos);
    const std::string unidentified = si::completed(si::Table::UnidentifiedPictures, start);
    CHECK(unidentified.find("\n1190#" + kBastard + "#\n") != std::string::npos);
    CHECK(si::completed(si::Table::UnidentifiedNames, start).find("\n1190#Two-Handed_Sword#\n") != std::string::npos);
    CHECK(si::completed(si::Table::Pictures, start).find("\n1100#") == std::string::npos);
}

// The game's pairs kept in the three: every pair a number and a name
TEST(server_item_names_picture_tables_keep_the_game_s_pairs) {
    for (const si::Table t : {si::Table::Pictures, si::Table::UnidentifiedPictures, si::Table::UnidentifiedNames}) {
        const std::vector<std::string> tok = gameTokens(si::completed(t, "//file start\r\n4001#x#\r\n"), false);
        CHECK(tok.size() > 1000 && tok.size() % 2 == 0);
        size_t bad = 0;
        for (size_t k = 0; k + 1 < tok.size(); k += 2)
            if (!allDigits(tok[k]) || tok[k + 1].empty()) ++bad;
        CHECK_EQ(int(bad), 0);
    }
}

namespace {
const std::string kUi = "\xc0\xaf\xc0\xfa\xc0\xce\xc5\xcd\xc6\xe4\xc0\xcc\xbd\xba";  // 유저인터페이스
const std::string kItemDir = "\xbe\xc6\xc0\xcc\xc5\xdb";                         // 아이템
const std::string kShiningAxe = "\xba\xfb\xb3\xaa\xb4\xc2\xbe\xe7\xb3\xaf\xb5\xb5\xb3\xa2";  // 1320's, a newer client's
const std::string kScaraba = "\xbd\xba\xc4\xab\xb6\xf3\xb9\xd9\xc4\xab\xb5\xe5";  // the Scaraba Card's illustration
std::set<std::string> filesOf(const std::string& picture) {
    return {"data\\texture\\" + kUi + "\\item\\" + picture + ".bmp",
            "data\\sprite\\" + kItemDir + "\\" + picture + ".spr",
            "data\\sprite\\" + kItemDir + "\\" + picture + ".act"};
}
}  // namespace

// 3.0.24-beta.147 (the owner's «да» 5.12 to the builder's server-items.grf): a picture from the update (1320's, the
// newer client's) named only where the game has its icon and its sprite on the ground - a player without the GRF (or
// of the other client) keeps the red sign, never a name of no file; with no way to ask, the HD client's own alone
TEST(server_item_names_a_picture_from_the_update_only_where_its_files_are) {
    const std::string table = "4001#" + kCard + "#\n";
    std::set<std::string> there = filesOf(kCard);
    for (const std::string& f : filesOf(kShiningAxe)) there.insert(f);
    std::set<std::string> asked;
    const si::Has has = [&](const std::string& path) {
        asked.insert(path);
        return there.count(path) != 0;
    };
    size_t added = 0, missing = 0;
    const std::string out = si::completed(si::Table::Pictures, table, &added, has, &missing);
    CHECK(out.find("\n1320#" + kShiningAxe + "#\n") != std::string::npos);
    CHECK(out.find("\n4505#" + kCard + "#\n") != std::string::npos);
    for (const std::string& f : filesOf(kShiningAxe)) CHECK(asked.count(f) == 1);
    CHECK(missing > 0);  // the variants' pictures (Claymore's) not in this game's files
    CHECK(out.find("\n1190#") == std::string::npos);
    // its .act missing: no line
    there.erase("data\\sprite\\" + kItemDir + "\\" + kShiningAxe + ".act");
    CHECK(si::completed(si::Table::Pictures, table, nullptr, has).find("\n1320#") == std::string::npos);
    // no way to ask: the HD client's own pictures (the cards', Claymore's) as before, not the update's
    const std::string plain = si::completed(si::Table::Pictures, table);
    CHECK(plain.find("\n4505#" + kCard + "#\n") != std::string::npos);
    CHECK(plain.find("\n1190#" + kClaymore + "#\n") != std::string::npos);
    CHECK(plain.find("\n1320#") == std::string::npos);
}

// The cards' illustrations (right click, Num2CardIllustNameTable.txt): the server's cards' from the update, each only
// where the game has its cardbmp picture
TEST(server_item_names_a_servers_card_gets_its_illustration_where_it_is) {
    CHECK(si::tableOf("data\\Num2CardIllustNameTable.txt") == si::Table::CardIllustrations);
    CHECK(si::tableOf("data\\english\\num2cardillustnametable.txt") == si::Table::CardIllustrations);
    size_t count = 0;
    CHECK(si::illustrations(count) != nullptr && count > 300);
    const std::string table = "4001#sorry#\r\n";
    const std::string bmp = "data\\texture\\" + kUi + "\\cardbmp\\" + kScaraba + ".bmp";
    size_t added = 0, missing = 0;
    const std::string out = si::completed(
        si::Table::CardIllustrations, table, &added, [&](const std::string& p) { return p == bmp; }, &missing);
    CHECK(out.find("\r\n4505#" + kScaraba + "#\r\n") != std::string::npos);
    CHECK_EQ(int(added), 1);
    CHECK_EQ(int(missing), int(count) - 1);
    CHECK(si::completed(si::Table::CardIllustrations, table) == table);  // no way to ask: none
}

// 3.0.24-beta.149: an unidentified weapon's or armor's right click - the client's own words and its weight; the
// slots' counts - «Diva Axe [1]» in the bag, as the client's own items
TEST(server_item_names_unidentified_descriptions_and_slots) {
    size_t added = 0;
    const std::string un = si::completed(si::Table::UnidentifiedDescriptions, "1301#\r\nUnknown\r\n#\r\n", &added);
    CHECK(added == 994);  // the server's new weapons (684) and armor (310)
    CHECK(un.find("1320#\r\nUnknown item\r\nrequiring Appraisal.\r\nCan be identified by\r\nusing a Magnifier.\r\n"
                  "Weight: ^777777180^000000\r\n#\r\n") != std::string::npos);
    CHECK(un.find("11621#") == std::string::npos);  // a potion is never unidentified
    const std::string slots = si::completed(si::Table::SlotCounts, "1301#3#\r\n1320#0#\r\n", &added);
    CHECK(added > 100);
    CHECK(slots.find("1320#1#") == std::string::npos);  // the table's own line stays
    CHECK(si::completed(si::Table::SlotCounts, "1301#3#\r\n").find("\r\n1320#1#\r\n") != std::string::npos);
    const std::vector<std::string> t = gameTokens(slots, false);
    CHECK(t.size() % 2 == 0);
    size_t bad = 0;
    for (size_t k = 0; k < t.size(); ++k)
        if (!allDigits(t[k])) ++bad;
    CHECK_EQ(int(bad), 0);
}
