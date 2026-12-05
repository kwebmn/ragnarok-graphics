#include <string>

#include "core/res_names.hpp"
#include "test.hpp"

namespace rn = uagfx::resnames;

namespace {
// What the client's data\resnametable.txt holds (CRLF, "//" notes; the minimaps' names under data\texture\, in CP949:
// "유저인터페이스" = C0 AF C0 FA C0 CE C5 CD C6 E4 C0 CC BD BA)
const std::string kUi = "\xC0\xAF\xC0\xFA\xC0\xCE\xC5\xCD\xC6\xE4\xC0\xCC\xBD\xBA";
std::string table() {
    return "// the client's own clones\r\n"
           "06guild_01.gnd#guild_vs2.gnd#\r\n"
           "06guild_01.gat#guild_vs2.gat#\r\n"
           "06guild_01.rsw#guild_vs2.rsw#\r\n"
           "LHZ_Airport.rsw#airport.rsw#\r\n" +
           kUi + "\\map\\gld_dun01_2.bmp#" + kUi + "\\map\\gld_dun01.bmp#\r\n"
                 "broken line without a second name\r\n"
                 "#starts.rsw#\r\n";
}
}  // namespace

// 3.0.24-beta.140 (the client build session 5.12: the 23 maps are the client's aliases, not missing): uaRO.exe loads
// the second name for the first - the driver's own readers ask the same table
TEST(res_names_maps_by_the_game_s_aliases) {
    rn::Table t;
    t.parse(table());
    CHECK_EQ(int(t.size()), 5);
    CHECK(t.real("data\\06guild_01.rsw") == "data\\guild_vs2.rsw");
    CHECK(t.real("data\\06guild_01.gnd") == "data\\guild_vs2.gnd");
    CHECK(t.real("data\\06GUILD_01.GAT") == "data\\guild_vs2.gat");  // any case, as the game's look-up
    CHECK(t.real("data\\lhz_airport.rsw") == "data\\airport.rsw");
    CHECK(t.real("data\\guild_vs2.rsw").empty());  // not an alias: the name itself
    CHECK(t.real("data\\06guild_01.bmp").empty());
    CHECK(t.real("06guild_01.rsw").empty());  // the driver's names start with data\ alone
    CHECK(t.real("").empty());
}

// A minimap picture by its name under data\texture\ (the table names it so)
TEST(res_names_pictures_under_texture) {
    rn::Table t;
    t.parse(table());
    CHECK(t.real("data\\texture\\" + kUi + "\\map\\gld_dun01_2.bmp") ==
          "data\\texture\\" + kUi + "\\map\\gld_dun01.bmp");
    CHECK(t.real("data\\texture\\" + kUi + "\\map\\gld_dun01.bmp").empty());
}

// Notes, broken lines and an empty first name are skipped; nothing read - nothing changes
TEST(res_names_skips_what_it_cannot_read) {
    rn::Table empty;
    empty.parse("");
    CHECK_EQ(int(empty.size()), 0);
    CHECK(empty.real("data\\06guild_01.rsw").empty());
    rn::Table t;
    t.parse(table());
    CHECK(t.real("data\\starts.rsw").empty());
    CHECK(t.real("data\\broken line without a second name").empty());
}
