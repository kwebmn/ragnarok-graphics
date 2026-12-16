#pragma once
#include <windows.h>

#include <cstdint>

namespace uagfx::win::smartcastwin {

// 3.0.25-beta.24 (RO Classic+ 5 - the owner 10.12 «1, 3,4,5,6,7,8,9»: «Умение сразу по тому, кто под курсором, в том
// числе по участнику в панели группы, без второго клика»; «нужно сделать так чтобы эту функцию можно было включать и
// выключать»): [interface] smart_cast. The game's window procedure takes a skill's key itself (F1-F9, the battle
// mode's letters: its bar's message 0x29, the mode's 0x7e) and leaves its mode waiting for the target within that
// call; a wait so begun is cast at once on what is under the cursor (core/smart_cast) the way the game's own click
// casts it - the player's message 0x29 (a target) or 0x41 (a cell), then 0x5A (the level) - and the wait ended (the
// mode's 0x4E, as after every left press). Nothing fit there, Ctrl held, the 3D view on (its crosshair's way): the
// game's own aim. On the game's thread.
void setOn(bool on);
bool on();
// 3.0.27-beta.10 (#291, the owner 16.12 «можно», «приступай»): [interface] heal_lowest - Heal or Potion Pitcher from a
// key with no person under the cursor (a party row, a character) goes at once on the party's most hurt in the skill's
// reach, the character too (core/heal_pick; the party panel's HP and cells); none hurt, Ctrl held, Shift on a
// monster: as before. Works with smart_cast off as well
void setHealLowest(bool on);
void beforeKey(UINT m, WPARAM wp, LPARAM lp);  // just before the game's window procedure gets a message
void afterKey(UINT m, WPARAM wp, LPARAM lp);   // just after it
uint32_t casts();                              // cast so since the start (the key hint's «learned»)
int waitKind();  // the game's wait for a skill's target now: 1 a place, 2 an enemy, 4 a friend (3, 5 too); 0 none

}  // namespace uagfx::win::smartcastwin
