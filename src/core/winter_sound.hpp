#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::winter_sound {

// 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 25; my call: the sounds the driver's
// own, made here): the winter's sounds with the map's own (win/sound_engine's world sounds, [sound] ambience) while the
// snow lies outdoors - [effects] season_wind: the map's songbirds, insects and frogs quiet, its brooks and a lake's
// little waves lower (under ice), a soft wind of its own; season_crunch: the character's steps crunch on the snow.

// A map sound's volume in the depth of winter by its file (data\wav\, the 117 the maps use): the songbirds
// (se_prtbird_*), the insects (bug, grassbug, bee, fly) and the frogs 0; the brooks and the waterfalls above the ground
// 0.4; the little waves on a lake's shore 0.6; the rest (the crows, the gulls, the wind, the bells, the sea) 1
float gainOf(const std::string& file);
// ... with `winter` of it (0 none - 1 the depth: the snow lying, eased)
float gainIn(const std::string& file, float winter);

// The wind: kWindSeconds of mono 16-bit at `rate`, a loop with no click at its seam - low and soft, in slow gusts
constexpr int kWindSeconds = 8;
std::vector<int16_t> windLoop(int rate);

// A step's crunch on the snow: about 0.16 s of mono 16-bit at `rate`, crackling and gone; each seed its own
std::vector<int16_t> crunch(int rate, uint32_t seed);

}  // namespace uagfx::winter_sound
