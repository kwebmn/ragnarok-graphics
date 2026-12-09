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

}  // namespace uagfx::climate
