#pragma once

#include "core/climate.hpp"
#include <cstdint>
#include <string>

namespace uagfx::weather {

// 0.39, the driver's own weather (win/gpu/weather.cpp) - the server sends none (its maps have no weather flags but a
// festival's fireworks): snow over Lutie, leaves falling in Payon's woods, sand in the wind about Morroc, a fine rain
// over Niflheim and Einbroch. Under the open sky only.
enum class Kind : uint8_t { None, Snow, Rain, Leaves, Sand };

Kind of(const std::string& map);

// 2.6.22, [effects] weather_kind (by the Clock and the Season): the weather all that goes by it takes - the map's own
// (auto, the table above), clear skies, or one of the four of the player's choice under every open sky; never under a
// roof (in the order of the file's words).
enum Choice { kWeatherAuto, kWeatherClear, kWeatherRain, kWeatherSnow, kWeatherLeaves, kWeatherSand, kWeathers };
Kind chosen(int choice, const std::string& map);

// 2.7.40: whether a draw of the game's effect `effectId` is not drawn - its own snow (162: uaRO.exe's EF_SNOW, which a
// map's snow sets going) where ours falls (`sky` the weather drawn, `shown` «Опади» on): two snows fell over Lutie
bool hidesGameEffect(Kind sky, bool shown, int effectId);

// 3.0.5-beta.19 (the user: «делай» - the pollen 2.37 ms of a Radeon 610M's frame for a full-screen pass): weather_vs's
// cells, a quad each over its particle - each layer's cells across and all of them over a picture of width x height
// game pixels: the kind's (shaders.cpp weatherLayer: 1 snow ... 5 pollen, 6 dust) cell side times the layer's depth,
// two more each way for the layer's shift; none for a picture of no size
// 3.0.22-beta.23 (the owner 19.11 «возьми» - another server's «Sandstorm»): [effects] sandstorm - over the sand in the
// wind (Morroc's, or the player's own choice of it) a storm now and then: one in each kStormEvery, at the same moment
// on every computer by the clock, rising over kStormRise, whole kStormHold, gone over kStormRise - the air thick with
// sand, the sight cut short. How much of a storm at `unixSeconds` (the wall clock, 0-1, smooth)
constexpr int kStormEvery = 40 * 60, kStormRise = 10, kStormHold = 30;  // seconds
float stormAt(double unixSeconds);
// 3.0.29-beta.18 (the survey 30.12, 1: rain out of a blue sky over Einbroch, Niflheim and Payon): how much of an
// overcast sky the weather brings, 0-1 (`wanted`: [effects] overcast, the weather drawn here); and where it hangs dark
float overcast(bool wanted, Kind sky);
bool gloomy(const std::string& map);
// 3.0.25-beta.5 (the owner 9.12 «делай все, все нравится» - the seasons page, item 15): a snowfall now and then where
// the land's winter lays snow ([effects] season_snowfall): one in each kSnowEvery, at the same moment on every
// computer by the clock, rising over kSnowRise, whole kSnowHold - twenty minutes in all. How much of it at
// `unixSeconds` (0-1)
constexpr int kSnowEvery = 2 * 60 * 60, kSnowRise = 60, kSnowHold = 18 * 60;
float snowfallAt(double unixSeconds);
double snowfallStart(double unixSeconds);  // when the snowfall of the span `unixSeconds` is in starts
double untilSnowfall(double unixSeconds);  // seconds to the next snowfall's start - 0 while one falls (the log's)
// item 16 ([effects] season_blizzard): a blizzard now and then where the snow falls on a heavy winter's land (Lutie,
// Rachel, Moscovia, the ice cave) - the snow thick on the wind, the sight short; its own moment, not the sandstorm's
constexpr int kBlizzardEvery = 30 * 60, kBlizzardRise = 15, kBlizzardHold = 60;
float blizzardAt(double unixSeconds);
// item 15: «зимой вместо дождя — снег» - the weather `k` of `map` in `month`: its rain a snow and its falling leaves
// none (the crowns in rime) while its land's winter lays snow (core/climate)
Kind seasonal(Kind k, const std::string& map, int month);
// The map's weather as the renderers keep it: the chosen (chosen) - with the seasons' snowfall on (`seasonal`) and the
// weather the map's own, the season's (seasonal)
Kind drawnKind(int choice, const std::string& map, int month, bool seasonal);
// The weather drawn this moment: the map's (`mapKind`, None: none) or, with none, the schedule's snow where the land's
// winter lays snow now (`snowLies`; the box `snowfall`) - how much of it (the map's own whole), and of a blizzard on a
// heavy winter's land (`heavy`; the box `blizzard`) while snow falls
struct Now {
    Kind kind = Kind::None;
    float amount = 1.0f;
    float blizzard = 0.0f;
};
// 3.0.25-beta.15: `flurry` the light snow between the snowfalls (flurryFor; 0: its box off) - the larger of it and
// the schedule's snowfall; the blizzard by the schedule's snowfall alone (the map's own snow whole)
Now now(Kind mapKind, bool snowfall, bool blizzard, bool snowLies, bool heavy, double unixSeconds,
        float flurry = 0.0f);
// 3.0.25-beta.15 (the owner 10.12, the winter page's 5 «сразу»: «Лёгкий снег идёт всегда»): a light snow between the
// scheduled snowfalls where the land's winter lays snow ([effects] season_flurries) - kFlurry of the snowfall's flakes,
// always over a normal or a heavy winter's land; over a light one's (Payon, Alberta) now and then - one in each
// kFlurryEvery, rising over kFlurryRise, whole kFlurryHold, the same moment on every computer; none over a frost's
// (Niflheim) or where there is no winter. How much of it at `unixSeconds` (0-kFlurry)
constexpr float kFlurry = 0.3f;
constexpr int kFlurryEvery = 30 * 60, kFlurryRise = 90, kFlurryHold = 6 * 60;
float flurryFor(climate::Winter land, double unixSeconds);
struct QuadCells {
    uint32_t across[3] = {0, 0, 0};
    uint32_t count[3] = {0, 0, 0};
};
QuadCells quadCells(int kind, float width, float height);

}  // namespace uagfx::weather
