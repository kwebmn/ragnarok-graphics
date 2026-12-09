#pragma once
#include <string>
#include <string_view>
#include <vector>

// 3.0.25-beta.14 (the owner 9.12 «посмотри на листья в пронте по мсп», «1 делай»): the game client's own weather by
// map - its data\etcinfo.txt («weather#prontera.rsw#sakura#»; uaRO.exe reads it once at its start, the very first
// file it reads, and starts the weather at every entry to the map): Prontera's and Payon's archers' village's sakura
// petals all year, under the winter's rime too. With the seasons ([effects] seasons and season_sakura) that sakura is
// shown in its land's spring alone; the server's (a map flag: Amatsu's) and the rest as the game shows them.
namespace uagfx::game_weather {

constexpr unsigned kSakuraEffect = 163;  // EF_SAKURA

// The maps (lower case, no «.rsw») the file gives `kind` (the game's words: «sakura», «snow», «pokjuk»), split as the
// game splits its tables (a '#' ends a token unless it starts with «//» - a note to the line's end)
std::vector<std::string> mapsWith(std::string_view etcinfo, std::string_view kind);

// The game's sakura on `map` hidden: `on` (the seasons and their box), the map one of the client's table's
// (`clientMaps`, mapsWith's), its land one with seasons and not in its blossom that `month` (1-12, as «Пора року»
// gives it: seasons::monthFor) - core/trees seasonOf
bool sakuraHidden(const std::string& map, int month, bool on, const std::vector<std::string>& clientMaps);

}  // namespace uagfx::game_weather
