#pragma once
#include <cstdint>
#include <string>

#include "core/living.hpp"
#include "core/trees.hpp"

namespace uagfx::seasons {

// 1.20, the year on the whole map (effects.seasons; ground_life_ps): by the computer's calendar - winter's snow on
// what faces up (roofs, rocks' tops, crowns, the ground), autumn's drier grass, spring's greener ground. The snowy
// maps (Lutie and the like) keep snow on their roofs all year; the desert, the jungle, the tropics, caves and the sea
// have none of it. Each 0-1. 2.4: autumn's leaves on the ground are gone - specks a few pixels across over every
// paved square.
struct Look {
    float snow = 0.0f;
    float dry = 0.0f;   // the green ground towards straw
    float lush = 0.0f;  // the green ground greener
    float wet = 0.0f;   // 3.0.25-beta.5 (item 5): the thaw's wet ground, its puddles (climate::thawIn)
};

Look of(const std::string& map, int month, bool outdoors, const living::Place& place);

// 2.6.22, [effects] season (by the Clock): the year all that goes by it takes - the computer's calendar, or a season
// of the player's choice that stays, at the month in its middle (in the order of the file's words).
enum Choice { kSeasonAuto, kSeasonSpring, kSeasonSummer, kSeasonAutumn, kSeasonWinter, kSeasons };
int monthFor(int choice, int localMonth);  // localMonth: the computer's, 1-12

// 2.7.5: the place as its year has it - no butterflies, dragonflies nor fireflies while snow lies;
// 2.7.6: no flowers in the grass either
living::Place withYear(living::Place place, const Look& year);
// 3.0.25-beta.13 (the owner 9.12 «а чего сакура в пронте постоянно летает даже зимой?»): what falls from the crowns
// ([effects] leaf_fall) as the crowns are shown (trees::shown) - nothing from the winter's rime (leaves -1), sakura
// petals from the spring's blossom (2), the rest as the place has it
living::Place withTrees(living::Place place, trees::Season shown);
// 3.0.25-beta.9: the pollen in the air - none while the snow lies (`snowShown`: the seasons' snow on the ground drawn,
// [effects] seasons and season_snow)
bool pollenIn(const Look& year, bool snowShown);

// 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 3 - the city whitening in sight for the channel's videos): the year
// changing on the same map (the «Пора року» chosen anew, a new month) shown little by little - each of snow, dry and
// lush goes toward its new value by a whole step in fadeSeconds (0: at once); a new map takes its year at once
Look ease(const Look& shown, const Look& target, float seconds, float fadeSeconds);
bool same(const Look& a, const Look& b);

// 3.0.25-beta.5 (item 5: «во время снегопада слой растёт, потом медленно тает»): the snow the scheduled snowfall
// (weather::snowfallAt) lays - growing while it falls to kFallen, melting over kMeltSeconds after; 0 between
constexpr float kFallen = 0.25f;
constexpr double kMeltSeconds = 60.0 * 60.0;
float fallenAt(double unixSeconds);
// the year's look with that fallen snow on it - where its winter lays snow at all
Look withFallen(Look l, float fallen);
// 3.0.25-beta.7 (the seasons page's 11: «трава суше»): the bright autumn's grass drier - September to November where
// the land has an autumn and no snow lies yet
Look withBrightAutumn(Look l, int month);
// 3.0.25-beta.7 (the seasons page's 28): how white the map's picture is drawn (minimap::wintry) - the snow lying that
// month; none where the picture is painted snowy already (Lutie, the ice caves: living::Place's snow)
float pictureSnow(const std::string& map, int month);

// item 19: winter's cool look over the whole picture as the snow lies (0-1) - a little bluer and paler, soft: the
// night's pass multiplies the colours by the tint and their saturation by the saturation
struct Cool {
    float tint[3] = {1.0f, 1.0f, 1.0f};
    float saturation = 1.0f;
};
Cool coolOf(float snowLying, float room = 1.0f);  // 3.0.25-beta.16: room, winterRoomOf
// 3.0.25-beta.15 (the owner 10.12, the winter page's 6 «сразу»): Lutie's winter light over the whole picture - the
// shades a little lilac, the light a little brighter and cooler (night_ps, [effects] season_light) - how much of it
// by the snow lying (0-1, whole from 0.6 of it)
float winterLightOf(float snowLying, float room = 1.0f);
// 3.0.25-beta.16 (the desktop check of .15 10.12: Geffen's snow bluer than Lutie's own - the region's violet, the
// winter's cool look and its lilac light one over another): how much of the winter's colours a region's own look (its
// tint, region_look::Look) leaves room for - 1 in a warm or plain region, none from a tenth bluer than red (Lutie)
float winterRoomOf(const float tint[3]);

// 3.0.29-beta.65 (the owner 1.01 «мне кажется что снег слишком белый»; of the page's three tones «В для аниме-мира и А
// для обычного вида»), [effects] season_snow_tone: the snow's colour - by the world's look (in warm light in the anime
// world, soft in the usual one), one of the three, or the white of before
enum SnowTone { kToneByLook = 0, kToneSoft = 1, kToneBluish = 2, kToneWarm = 3, kToneWhite = 4 };
// as the shaders take it (snowColour): 0 the white, 1-3 the tones; + kToneForAnime where the anime world's light falls
// on it after - its colours then such as come out of it right
constexpr uint32_t kToneForAnime = 4;
uint32_t snowTone(int choice, bool anime);

}  // namespace uagfx::seasons
