#include <string>

#include "core/server_item_names.hpp"
#include "test.hpp"

namespace si = uagfx::serveritems;

// 3.0.24-beta.137: the two tables by their names, in any folder and case; others not
TEST(server_item_names_tables_by_name) {
    CHECK(si::tableOf("data\\english\\idnum2itemdisplaynametable.txt") == si::Table::Names);
    CHECK(si::tableOf("DATA\\IDNUM2ITEMDISPLAYNAMETABLE.TXT") == si::Table::Names);
    CHECK(si::tableOf("data\\idnum2itemdesctable.txt") == si::Table::Descriptions);
    CHECK(si::tableOf("idnum2itemdesctable.txt") == si::Table::Descriptions);
    CHECK(si::tableOf("data\\num2itemdisplaynametable.txt") == si::Table::None);  // the unidentified names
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
