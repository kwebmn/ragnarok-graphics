#pragma once
#include <array>

namespace uagfx::lockmarks {

// 3.0.24-beta.116 (the 3D combat concept https://uaro.kiev.ua/docs/combat-3d/, the owner on the marks: «вроде
// нормально»): where the locked monster's marks stand by its pick box (left, top, right, bottom in the game's pixels)
// `seconds` into the lock - the game's ring cursor (cursors.spr frame 23, 35 x 20) under its feet 1.25 of the box
// wide (40 at least) at its bottom less 2; its gem (frame 6, 14 x 10) doubled, 20 over its head, bobbing 3 at 1.5 Hz.
// Middles and sizes, the game's pixels.
struct Place {
    float ringX = 0, ringY = 0, ringW = 0, ringH = 0;
    float gemX = 0, gemY = 0, gemW = 0, gemH = 0;
};
Place placeOf(const std::array<float, 4>& box, double seconds);

}  // namespace uagfx::lockmarks
