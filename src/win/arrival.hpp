#pragma once
#include <cstdint>

// 3.0.29-beta.67 (core/arrival): out of a portal with one's back to it - [camera] portal_behind, by the game's
// reference (its portals, the maps' walkable cells). On the game's thread.
namespace uagfx::win::arrivalwin {

void set(bool on);  // the setting, each frame
// The server's word of a map move (0x0091, 0x0092), before the game reads it: come by a portal, the way the game
// makes its character anew by (0x771928) is the way out; else the login's own again
void packet(uint16_t id, const uint8_t* packet);
// At each build of the game's camera, in any view: true once - the first one after a portal; the turn along the way
// out (degrees, the game's own)
bool takeLook(float& yaw);
// Each frame: the server told the way once the character stands there (it keeps the last step's: a skill that goes by
// the way one faces, the others' screens)
void frame();
// The left button held through the portal does not walk one straight back in, till let go once. The game walks on with
// it to the cell under the cursor: that cell, as the game has found it and before it looks at the button (win/
// pick_hook, its mode; 3.0.29-beta.68 - by where the character is on the screen before: a hidden one is not there)
void picked(uint32_t mode, int x, int y);
// The same for the walk by the keys or the stick, its way along the ground a unit: whether it is left out now
bool watching();
bool stops(bool pushed, double east, double north);

}  // namespace uagfx::win::arrivalwin
