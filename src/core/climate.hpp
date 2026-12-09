#pragma once
#include <string>

namespace uagfx::climate {

// 3.0.25-beta.4 (the owner 9.12 «делай все, все нравится» - the seasons page's climate table): how much winter a
// map's land has. Heavy: deep snow, longer (Rachel's fields, Moscovia); Normal: Prontera's, Geffen's, Juno's and the
// Schwarzwald's; Light: patches that melt fast (Payon, Alberta, Amatsu, Louyang, Gonryun); Rime: a frost and no snow
// lying (Niflheim, Glast Heim); None: the desert, the jungle, the tropics, the islands of the south.
enum class Winter { None, Rime, Light, Normal, Heavy };
Winter of(const std::string& map);

// The snow lying in the month (1-12) by the map's winter, 0-1 (ground_life_ps: under some 0.3 in patches, from 0.7
// the whole ground)
float snowIn(Winter w, int month);

// The crowns in rime (trees::Season::Rime) that month: December to February where the land has a winter, from November
// to March where it is heavy
bool rimeIn(Winter w, int month);
// 3.0.25-beta.5 (item 5: «декабрь — пятнами, январь — весь, февраль — глубже, март — оттепель с лужами»): the thaw -
// how wet the ground is with melting snow in `month` (its puddles, 0-1): a normal winter's March, a light one's March,
// a heavy one's April
float thawIn(Winter w, int month);
// item 18: how short the day is in `month` - 0 the year's usual, 1 the deepest winter's (December, January)
float shortDayIn(Winter w, int month);
// item 12: how much of the land's still water is frozen with `snowLying` on its ground (0-1) - a normal or a heavy
// winter's lakes and rivers once the snow lies whole; a light winter's run on
float iceIn(Winter w, float snowLying);
// 3.0.25-beta.7 (the seasons page's 10): spring's blossom that month - a light winter's lands in March and April, a
// normal one's in April and May, a heavy one's in May; none where the land has no winter or a frost alone
bool bloomIn(Winter w, int month);

}  // namespace uagfx::climate
