#pragma once
#include <windows.h>

namespace uagfx::win::edgewalkwin {

// 3.0.27-beta.16 (RO Classic+ idea 22: «щелчок за краем — к выходу, потом дальше в ту же точку»; the owner 16.12:
// «идеи хорошие, можно сделать все»): [interface] edge_walk - a left click past the map's edge (the game's pick found
// no cell: win/pick_hook lastMiss; on the neighbouring maps the near ring draws there, or on the black) walks the
// character to the warp on that side (core/edge_walk exitToward), a leg of edgewalk::kStep cells at a time by the
// pad's walk requests (the server's path search goes 32 steps at most), and once over it on to the same spot on the
// next map (edgewalk::onNext by [view3d] seams_by_portals' rule, `landing`). A click on the world, the controller's
// walking, another map than the warp's or no nearer for a while stop it. On the game's thread.
void setOn(bool on, bool landing, unsigned codePage);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& answer);
void frame();

}  // namespace uagfx::win::edgewalkwin
