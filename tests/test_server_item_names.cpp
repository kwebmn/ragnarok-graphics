#include <string>
#include <vector>

#include "core/server_item_names.hpp"
#include "test.hpp"

namespace si = uagfx::serveritems;

// 3.0.24-beta.137: the two tables by their names, in any folder and case; others not
TEST(server_item_names_tables_by_name) {
    CHECK(si::tableOf("data\\english\\idnum2itemdisplaynametable.txt") == si::Table::Names);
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

// A stone's description as a block: number#, its lines (CRLF), #
TEST(server_item_names_descriptions_blocks) {
    size_t added = 0;
    const std::string out = si::completed(si::Table::Descriptions, "501#\r\nA potion\r\n#\r\n", &added);
    CHECK(added == 216);
    CHECK(out.find("8000#\r\n^0000FFSTR +1^000000\r\nAn enchantment put into a hidden card cell by the Enchanter "
                   "(cell 1 strength).\r\nFound on: weapons, headgear, accessories.\r\n#\r\n") != std::string::npos);
    CHECK(out.find("12999#") == std::string::npos);  // a name alone brings no description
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
