#pragma once
#include <windows.h>

#include <cstdint>

#include "core/config_choices.hpp"
#include "core/frame.hpp"
#include "core/window_panel.hpp"

namespace uagfx::gpu {
class Renderer;
}

namespace uagfx::win::buffcolumn {

// 3.0.11-beta.35 (stage 7 of the new interface, the HUD - the buffs first; [interface] buffs = column | row): the
// character's buffs in the driver's own column at the right edge under the minimap (core/buff_panel), the game's own
// icons hidden. uaRO.exe lays its icons out as effects of the player's icon effect (FUN_005d56a0, each one's .tga by
// CSession::IconImage 0x648BC0): its one call there (0x5D5785) answers none while the column shows them, and the game
// lays them out again at once (the icon effect's own message 0x2c, as each status icon packet sends it). The icons
// from the game's list (0x728484), their times from the packets (win/buff_overlay's), their pictures from the game's
// own files. On the game's thread.
bool installBuffIcons();  // the call redirected (it answers as the game's until the column shows); false: another build
// 3.0.11-beta.63: `overflow` - what the column does not hold: under «ще N» or in a second column
// 3.0.29-beta.1 (R-DT7NNB): `eaten` - the food and potions without an icon of the game's, by their own pictures
void frame(HWND game, BuffsLook look, BuffsOverflow overflow, bool eaten, unsigned codePage, double k,
           int targetWidth, int targetHeight);
void draw(FrameRecord& record, gpu::Renderer& renderer);
// The mouse over it is its own: the name in a tip, a click stars a favourite, «назви» opens the names
// 3.0.29-beta.2: a press or a release on one of its icons or buttons - it is drawn over the minimap, so put there by
// the player («Розміщення інтерфейсу») it takes its clicks before the minimap does
bool under(HWND game, UINT m, LPARAM lp);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
// The game's icons hidden for the column: the times on them ([buffs] timers) have none to go on
bool hidingGameIcons();
// 3.0.11-beta.70: its glass's left (the furthest column's) and top in the target while it shows - the tracker stands
// left of it; false: not shown
bool glassBox(int& left, int& top);

// 3.0.11-beta.80 (the party's members' buffs): a status icon's picture at `side` - the game's file for it (its image
// function's five groups), as the column's own (the AI pack's when it has one); null none
const panel::Picture* iconPicture(uint16_t icon, int side);

}  // namespace uagfx::win::buffcolumn
