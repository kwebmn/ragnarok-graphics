#include <algorithm>
#include <cstddef>
#include <set>
#include <string>
#include <vector>

#include "core/item_texts.hpp"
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
// has one too, the Dead Branch Box
TEST(server_item_names_descriptions_blocks) {
    size_t added = 0;
    const std::string out = si::completed(si::Table::Descriptions, "501#\r\nA potion\r\n#\r\n", &added);
    CHECK_EQ(added, uagfx::itemtexts::described().textCount);
    CHECK(out.find("8000#\r\n^0000FFSTR +1^000000\r\nAn enchantment put into a hidden card cell by the Enchanter "
                   "(cell 1 strength).\r\nFound on: weapons, headgear, accessories.\r\n#\r\n") != std::string::npos);
    CHECK(out.find("12999#\r\nA box containing 3 Dead Branches. It is radiating some dangerous energy.\r\nItem Class: "
                   "^777777Consumable^000000\r\nWeight: ^7777771^000000\r\n#\r\n") != std::string::npos);
}

// 3.0.24-beta.149 (the owner 5.12: «а можно еще описание предметов ... новых»): the class, the attack, the weight, the
// levels and the jobs by the server's item list, what a script does in words; .27-beta.65: the team's table's (it had
// «Has a special effect.» here for the refine's bonuses of 4994)
TEST(server_item_names_descriptions_from_the_server_s_list) {
    const std::string out = si::completed(si::Table::Descriptions, "501#\r\nA potion\r\n#\r\n");
    CHECK(out.find("1320#\r\nWeapon Class: ^777777One-Handed Axe^000000\r\nAttack Strength: ^777777180^000000\r\n"
                   "Weight: ^777777180^000000\r\nWeapon Level: ^7777774^000000\r\nRequired Level: ^77777799^000000"
                   "\r\nJobs: ^777777Novice, Knight, Blacksmith, Assassin,\r\nCrusader, Alchemist^000000\r\n#\r\n") !=
          std::string::npos);
    CHECK(out.find("11621#\r\nRestores 325 HP.\r\nItem Class: ^777777Consumable^000000\r\nWeight: ^7777777^000000"
                   "\r\n#\r\n") != std::string::npos);
    CHECK(out.find("4514#\r\nIncreases damage to Undead monsters by 20%.\r\nItem Class: ^777777Card^000000\r\n"
                   "Location: ^777777Weapon^000000\r\nWeight: ^7777771^000000\r\n#\r\n") != std::string::npos);
    CHECK(out.find("4994#\r\nWhen refined to +7 or higher: STR +5.\r\nWhen refined to +10 or higher:\r\nIncreases "
                   "damage to all monsters by 5%.\r\nItem Class: ^777777Card^000000\r\n") != std::string::npos);
    CHECK(out.find("13915#\r\nGives a Love Angel Magic Powder for 7 days.\r\n") != std::string::npos);
    CHECK_EQ(size_t(std::count(out.begin(), out.end(), '#')),
             2 * (1 + uagfx::itemtexts::described().textCount));  // no '#' in a line
}

TEST(server_item_names_the_newer_client_s_words_first) {  // 3.0.24-beta.150: the builder's phrases
    const std::string out = si::completed(si::Table::Descriptions, "501#\r\nA potion\r\n#\r\n");
    const std::string kind = "\r\nItem Class: ^777777Miscellaneous^000000\r\nWeight: ^7777771^000000\r\n#\r\n";
    CHECK(out.find("6096#\r\nA blue freshwater fish. This is considered food for Leaf Cat pets." + kind) !=
          std::string::npos);
    CHECK(out.find("25233#\r\nNecessity for making dolls and teddy bears. This is considered food for Teddy Bear "
                   "pets." + kind) != std::string::npos);
    CHECK(out.find("6755#" + kind) != std::string::npos);  // its words garbled: none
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
    CHECK_EQ(added, uagfx::itemtexts::unidentified().textCount - 1);  // all but 1301, the table's own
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

namespace {
// The HD client's own blocks: Sleipnir (its weight 350, +10%); 2329, whose last line ends by the '#' itself, no line of
// its own for it; 4720, whose first line stands in its number's
const std::string kSleipnirHead = "2410#\r\n";
const std::string kSleipnirWords =
    "Named after Odin's trusty steed, these shoes also\r\nmimic Sleipnir's powers. Increase Movement Speed.\r\nSP "
    "Recovery +15%\r\nMax HP/SP +10%\r\nMDEF +10\r\nWeapon Class: ^777777Shoes^000000\r\nDefense: ^7777775^000000"
    "\r\nWeight: ^777777350^000000\r\nRequired Level: ^77777794^000000\r\nJobs: ^777777All^000000";
const std::string kSleipnirRight =
    "Named after Odin's trusty steed, these shoes also mimic Sleipnir's powers. Increase Movement Speed.\r\nSP "
    "Recovery +15%\r\nMax HP/SP +20%\r\nMDEF +10\r\nItem Class: ^777777Shoes^000000\r\nDefense: ^7777775^000000"
    "\r\nWeight: ^77777735^000000\r\nRequired Level: ^77777794^000000\r\nJobs: ^777777All^000000";
}  // namespace

// 3.0.27-beta.65 (R-PSGMNH: «не правильно в гри описание предмета»): the client's own words that are not so on the
// server give way to the right ones, in their place; every other byte of the table stays
TEST(server_item_names_the_client_s_wrong_words_put_right) {
    const std::string before = "//file start\r\n501#\r\nA potion\r\n#\r\n";
    const std::string after = "\r\n#\r\n\r\n// a note\r\n2411#\r\nGreaves of a kind\r\n#\r\n";
    size_t added = 0, righted = 0;
    const std::string out = si::completed(si::Table::Descriptions, before + kSleipnirHead + kSleipnirWords + after,
                                          &added, {}, nullptr, &righted);
    CHECK_EQ(righted, size_t(1));
    CHECK(added > 3000);
    const std::string head = before + kSleipnirHead + kSleipnirRight + after;
    CHECK_EQ(out.substr(0, head.size()), head);
    // once: the right words are nothing to put right
    CHECK(si::completed(si::Table::Descriptions, out, &added, {}, nullptr, &righted) == out);
    CHECK(added == 0 && righted == 0);
}

// Words other than the ones known to be wrong stay - a table the admin has corrected since, another language's
TEST(server_item_names_other_words_of_the_table_stay) {
    std::string corrected = kSleipnirWords;
    corrected.replace(corrected.find("350"), 3, "36");
    size_t righted = 1;
    const std::string table = kSleipnirHead + corrected + "\r\n#\r\n";
    const std::string out = si::completed(si::Table::Descriptions, table, nullptr, {}, nullptr, &righted);
    CHECK_EQ(righted, size_t(0));
    CHECK_EQ(out.substr(0, table.size()), table);
    CHECK(out.find("\n2410#", table.size()) == std::string::npos);  // nor added a second time
    // the same words under another item's number
    const std::string other = "2411#\r\n" + kSleipnirWords + "\r\n#\r\n";
    CHECK_EQ(si::completed(si::Table::Descriptions, other).substr(0, other.size()), other);
}

// The blocks as the game splits them: a last line that ends by the '#' itself keeps it, the item after it is there; a
// first line in the number's own; an item that stands twice is put right twice
TEST(server_item_names_odd_blocks_put_right_too) {
    const std::string wood =
        "2329#\r\nA simple set of armor\r\ncarved out of solid wood. Item Class: ^777777Armor^000000\r\nDefense "
        "Rate: ^7777774^000000\r\nWeight: ^777777100^000000\r\nJobs: ^777777Swordman and\r\nMerchant Classes^000000"
        "#\r\n2330#\r\nSkintight, form\r\nfitting clothing\r\n#\r\n4720#DEX+1\r\n^ffffff_^000000\r\n#\r\n";
    size_t righted = 0;
    const std::string out = si::completed(si::Table::Descriptions, wood + kSleipnirHead + kSleipnirWords + "\r\n#\r\n" +
                                              kSleipnirHead + kSleipnirWords + "\r\n#\r\n",
                                          nullptr, {}, nullptr, &righted);
    CHECK_EQ(righted, size_t(4));
    const char* const right = uagfx::itemtexts::described().wordsOf(2329);
    CHECK(right != nullptr);
    if (!right) return;
    std::string words;
    for (const char c : std::string(right)) words += c == '\n' ? std::string("\r\n") : std::string(1, c);
    const std::string head = "2329#\r\n" + words +
                             "#\r\n2330#\r\nSkintight, form\r\nfitting clothing\r\n#\r\n4720#DEX +1\r\nItem Class: "
                             "^777777Card^000000\r\nLocation: ^777777Armor^000000\r\nWeight: ^7777771^000000\r\n#\r\n" +
                             kSleipnirHead + kSleipnirRight + "\r\n#\r\n" + kSleipnirHead + kSleipnirRight +
                             "\r\n#\r\n";
    CHECK_EQ(out.substr(0, head.size()), head);
}

// An unidentified weapon's weight (an Axe's 120, 80 on the server) and the slots' counts (a Scimitar's three, none on
// the server); a count the table has corrected stays
TEST(server_item_names_unidentified_weights_and_slots_put_right) {
    const std::string axe = "1301#\r\nUnknown item\r\nrequiring Appraisal.\r\nCan be identified by\r\nusing a "
                            "Magnifier.\r\nWeight: ^777777120^000000\r\n#\r\n";
    size_t added = 0, righted = 0;
    const std::string un =
        si::completed(si::Table::UnidentifiedDescriptions, axe, &added, {}, nullptr, &righted);
    CHECK_EQ(righted, size_t(1));
    std::string right = axe;
    right.replace(right.find("120^"), 3, "80");
    CHECK_EQ(un.substr(0, right.size()), right);
    const std::string slots = si::completed(si::Table::SlotCounts, "1101#3#\r\n1115#3#\r\n2276#0#\r\n", &added, {},
                                            nullptr, &righted);
    CHECK_EQ(righted, size_t(2));
    CHECK_EQ(slots.substr(0, 27), std::string("1101#3#\r\n1115#0#\r\n2276#1#\r\n"));
    CHECK(added > 500);
    CHECK_EQ(si::completed(si::Table::SlotCounts, "1115#2#\r\n", nullptr, {}, nullptr, &righted).substr(0, 9),
             std::string("1115#2#\r\n"));
    CHECK_EQ(righted, size_t(0));
}
