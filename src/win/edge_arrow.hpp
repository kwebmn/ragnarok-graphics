#pragma once

namespace uagfx::win::edgearrowwin {

// 3.0.24-beta.117 (the 3D combat concept https://uaro.kiev.ua/docs/combat-3d/: «за краем экрана к нему ведёт
// стрелка»): the 3D view's locked monster off the screen - a red arrow at the left or right edge pointing its way
// (core view3d::edgeOf) with the game's gem beside it; uaUI over the world. `k` the game's pixels to the screen's. On
// the game's thread.
void frame(double k);

}  // namespace uagfx::win::edgearrowwin
