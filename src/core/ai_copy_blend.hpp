#pragma once
#include <algorithm>
#include <cstdint>

#include "core/d3d7.hpp"
#include "core/sprite_exe.hpp"

namespace uagfx::aicopy {

// 3.0.11-beta.197 (the tester: «візуальний баг ассумптіо + енжел вінгс на топ голові» - a white square round the
// head): an HD copy keeps its edge's colour under its see-through texels (its filtering takes no other colour in),
// where the game's own picture is black; a blended draw adding it with the source's factor one leaves its alpha unused
// - its colour then times its alpha (the shaders' alphaTest bit 23), as the game's own picture would add
inline bool colourTimesAlpha(bool aiCopy, bool blend, uint32_t srcBlend) {
    return aiCopy && blend && srcBlend == d3d7::BLEND_ONE;
}

// 3.0.19-beta.5 (R-P75FMG: «знову асумптіо квадратом навколо персонажа»): under Assumptio the game draws the
// character's body and head a second time, a little larger and pulsing, added as light (uaRO.exe 0x545b40: the actor's
// flag 8 at +0xD4, set by effect 375; its quad through 0x547e20 in mode 5 - source alpha, destination one). An actor's
// frame (a player's, a monster's, an NPC's: core/sprite_exe.hpp Source) added as light in the world takes the game's
// own picture, made for adding (black where see-through); the frame drawn as usual keeps its HD copy, and so does a
// skill's sprite (its own rules)
inline bool gameOwnWhenAdded(uint8_t source, bool ui, bool blend, uint32_t dstBlend) {
    using S = sprite_exe::Source;
    const bool actor = source == uint8_t(S::Player) || source == uint8_t(S::Monster) || source == uint8_t(S::Npc);
    return actor && !ui && blend && dstBlend == d3d7::BLEND_ONE;
}

// 3.0.26-beta.19 (the owner 14.12: «у снайпера под асумтио на картах со снегом не видно асумтио»; the desktop check
// 14.12 on prt_fild08 - the halo plain on the grass, gone on the winter's snow: light added to white stays white): such
// a frame where the winter's snow lies ([effects] season_halo) is laid over in colour - source alpha over its
// inverse, as much of it as its light is bright (haloOnSnow; the shaders' alphaTest bit 30); gold (3.0.26-beta.22
// alone light blue)
inline bool tintOnSnow(bool wanted, bool snowLies, uint8_t source, bool ui, bool blend, uint32_t dstBlend) {
    return wanted && snowLies && gameOwnWhenAdded(source, ui, blend, dstBlend);
}

// gold; 3.0.26-beta.22 alone light blue (the owner 14.12: «можно не золотым а голубым»), 3.0.26-beta.23 gold again
// (the owner, the blue seen: «хотя давай золотой на снегу», «синий не очень»)
constexpr float kHaloTint[3] = {1.0f, 0.82f, 0.38f};
constexpr float kHaloCover = 0.95f;  // the colour's cover a little under the light's brightness

struct Halo {
    float rgb[3];
    float a;
};

// What bit 30 lays (shaders.cpp shade() does the same): `light` the light the game would add - its picture's colour
// times its alpha; none where it adds none, so its see-through texels and its pulse stay
inline Halo haloOnSnow(const float light[3]) {
    const float lum = 0.2126f * light[0] + 0.7152f * light[1] + 0.0722f * light[2];
    return Halo{{kHaloTint[0], kHaloTint[1], kHaloTint[2]}, std::clamp(lum * kHaloCover, 0.0f, 1.0f)};
}

}  // namespace uagfx::aicopy
