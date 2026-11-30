#pragma once

namespace uagfx::win::lockmarkswin {

// 3.0.24-beta.116 (the 3D combat concept https://uaro.kiev.ua/docs/combat-3d/, the owner on the marks: «вроде
// нормально»): the locked monster's marks over the world, under the game's windows (uaUI, Layer::World) - the game's
// gem bobbing over its head (core/lock_marks), red as the crosshair over it (3.0.24-beta.120, «кружек под мобом
// смотрится плохо»: its ring on the ground now, win/ground_marks); while
// the 3D view holds a lock that is on the screen and that the ground and the models let see (view3dwin::lockedBox).
// `k` the game's pixels to the screen's. On the game's thread.
void frame(double k);

}  // namespace uagfx::win::lockmarkswin
