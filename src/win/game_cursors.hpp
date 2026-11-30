#pragma once
#include <vector>

#include "core/spr.hpp"

namespace uagfx::win::gamecursors {

// 3.0.24-beta.116 (the 3D combat concept https://uaro.kiev.ua/docs/combat-3d/, the looks): the pictures of the game's
// own data\sprite\cursors.spr (core/spr) - 6 the falling gem, 18 the dot, 23 the ring under a target - read once as
// the game finds its files (win/updates_hook readGameFile). The game's thread only; nullptr: not read (another
// uaRO.exe build, no such file, not a sprite)
const std::vector<spr::Image>* frames();

}  // namespace uagfx::win::gamecursors
