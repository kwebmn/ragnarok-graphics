#pragma once
#include <windows.h>

#include <cstdint>
#include <vector>

#include "core/pad_carry.hpp"
#include "win/placed_window.hpp"

namespace uagfx::win::equipwin {

// 3.0.11-beta.97 (the owner: «доделаем окна интерфейсов и сделаем поддержку в них геймпада»; the concept's
// «Снаряжение»): [interface] equip - «Спорядження» (core/equip_window, uikit/equip_live) in place of the game's
// equipment window while that is open: hidden, closed by its own button. What is worn is win/gear's, the sets
// win/gear_sets'. A thing is put on and taken off by our own packets (win/item_net); one dragged out of a slot is let
// go by the game's own drop. On the game's thread. 3.0.29-beta.55: a placed window (win/placed_part)
PlacedWindow& window();
void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
bool drop(int x, int y, uint32_t drag);  // a drag let go over it (win/world_mouse)
void beforeGameDraw();

// The controller's (pad runtime equipPad): the D-pad or the left stick goes round the slots and the sets' rows (the
// list of what fits while it shows), A, X, Y, B what core/equip_window actOf says, Start closes
enum class PadCommand : uint8_t { Up, Down, Left, Right, Put, Change, Card, Back, Close };
void padCommand(PadCommand c);

// 3.0.11-beta.121 (the concept's stage 5: the controller carries a thing between the windows): its slots as places on
// the target (none while it is not shown); a thing of the bag (its place) put on in a slot. False: not asked for
std::vector<padcarry::Place> slotPlaces();
bool wearThing(int bagIndex, int slot);

}  // namespace uagfx::win::equipwin
