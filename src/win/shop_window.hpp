#pragma once
#include <windows.h>

#include <cstdint>

#include "win/placed_window.hpp"

namespace uagfx::win::shopwin {

// 3.0.11-beta.100 (the owner: «доделаем окна интерфейсов и сделаем поддержку в них геймпада»; the concept's
// «Магазин»): [interface] shop - the NPC's shop (core/shop_window, uikit/shop_live) in place of the game's deal
// windows, hidden while it is up: the deal's choice, its «Купити» or «Продати» pressed at once, the shop's list and the
// cart of the bought or of the sold. The wares are the game's own list of the deal; what is bought or sold goes by our
// packet (win/item_net), a deal is closed by the game's own cancel, the other tab asked of the NPC as the choice asks
// for it. The weights and the NPC's name are the reference pack's. On the game's thread.
// 3.0.29-beta.57: a placed window (win/placed_part)
PlacedWindow& window();
void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
// 3.0.11-beta.101: the keys while the chat's line is empty - the arrows (Page Up / Down, Home, End) move the frame,
// left and right or Tab between the list and the cart, Space or + one more, - one fewer (Shift+Space ten), the digits
// the amount, Del takes it back, F1 its description (the game's item card), Enter buys or sells, Esc closes; its
// search's keys
bool key(UINT m, WPARAM wp, LPARAM lp);
void beforeGameDraw();

// The controller's (pad runtime shopPad): up and down the list or the cart, left and right between them, A one more,
// X one fewer (held: on and on, `times` at once), LT takes it back, Y its description, Start buys or sells, LB / RB the
// tabs, B closes the typing, the card or the deal
enum class PadCommand : uint8_t { Up, Down, Left, Right, Plus, Minus, TakeBack, Info, Confirm, TabBack, TabOn, Close };
void padCommand(PadCommand c, int times = 1);

}  // namespace uagfx::win::shopwin
