#include <string>
#include <vector>

#include "core/game_weather.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {
// data\etcinfo.txt as uaro.grf has it 9.12 (CRLF): the client's own weather by map
const std::string kEtcinfo =
    "loadingscreen#\r\n10#\r\nevent#\r\n0#\r\n"
    "weather#prontera.rsw#sakura#\r\n"
    "weather#pay_arche.rsw#sakura#\r\n"
    "//weather#prontera.rsw#snow#\r\n"
    "//weather#izlude.rsw#snow#\r\n"
    "//weather#alberta.rsw#snow#\r\n"
    "//file end\r\n";
}  // namespace

// 3.0.25-beta.14 (the owner 9.12 «посмотри на листья в пронте по мсп»): the petals over Prontera all year are the
// game's own EF_SAKURA, started by the client's data\etcinfo.txt - its maps read as the game splits the file
TEST(game_weather_reads_the_client_s_own_table) {
    const std::vector<std::string> sakura = game_weather::mapsWith(kEtcinfo, "sakura");
    CHECK(sakura == (std::vector<std::string>{"prontera", "pay_arche"}));
    CHECK(game_weather::mapsWith(kEtcinfo, "snow").empty());  // its «//» lines left out, as the game leaves them
    std::string lf = kEtcinfo;  // a file saved with \n alone
    for (size_t i; (i = lf.find('\r')) != std::string::npos;) lf.erase(i, 1);
    CHECK(game_weather::mapsWith(lf, "sakura") == sakura);
    // the map's name as any case; the words as the game compares them, byte by byte (FUN_004f3330, FUN_0061aa90)
    CHECK(game_weather::mapsWith("weather#Prontera.RSW#sakura#\r\n", "sakura") ==
          (std::vector<std::string>{"prontera"}));
    CHECK(game_weather::mapsWith("weather#prontera.rsw#SAKURA#\r\n", "sakura").empty());
    CHECK(game_weather::mapsWith("Weather#prontera.rsw#sakura#\r\n", "sakura").empty());
    CHECK(game_weather::mapsWith("event#\r\nweather#\r\nweather#prontera.rsw#sakura#\r\n", "sakura").empty());
    CHECK(game_weather::mapsWith("", "sakura").empty());
    CHECK(game_weather::mapsWith("weather#prontera.rsw#", "sakura").empty());  // cut short
    CHECK(game_weather::kSakuraEffect == 163u);
}

// The game's sakura shown in its land's spring blossom alone (core/trees seasonOf: Prontera's normal winter April and
// May, Payon's light March and April), with the seasons and their box on; another map's (Amatsu's, by the server's map
// flag) and a land with no seasons as the game shows them
TEST(game_weather_sakura_only_in_its_land_s_spring) {
    const std::vector<std::string> table{"prontera", "pay_arche"};
    CHECK(game_weather::sakuraHidden("prontera", 1, true, table));    // winter
    CHECK(game_weather::sakuraHidden("prontera", 12, true, table));
    CHECK(game_weather::sakuraHidden("prontera", 3, true, table));    // the thaw, no blossom yet
    CHECK(!game_weather::sakuraHidden("prontera", 4, true, table));   // the blossom
    CHECK(!game_weather::sakuraHidden("prontera", 5, true, table));
    CHECK(game_weather::sakuraHidden("prontera", 7, true, table));    // summer
    CHECK(game_weather::sakuraHidden("prontera", 10, true, table));   // autumn
    CHECK(!game_weather::sakuraHidden("pay_arche", 3, true, table));  // Payon's earlier spring
    CHECK(game_weather::sakuraHidden("pay_arche", 5, true, table));
    CHECK(!game_weather::sakuraHidden("Prontera", 4, true, table));
    CHECK(game_weather::sakuraHidden("Prontera", 1, true, table));    // the name as any case
    CHECK(!game_weather::sakuraHidden("prontera", 1, false, table));  // the seasons or the box off: as the game
    CHECK(!game_weather::sakuraHidden("amatsu", 1, true, table));     // not the client's table's
    CHECK(!game_weather::sakuraHidden("prontera", 1, true, {}));      // the table not read
    CHECK(!game_weather::sakuraHidden("", 1, true, table));
    const std::vector<std::string> warm{"jawaii", "morocc"};  // lands with no seasons
    CHECK(!game_weather::sakuraHidden("jawaii", 1, true, warm));
    CHECK(!game_weather::sakuraHidden("morocc", 7, true, warm));
}
