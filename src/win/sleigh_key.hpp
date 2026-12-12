#pragma once
#include <windows.h>

#include <cstdint>

namespace uagfx::win::sleighkey {

// 3.0.25-beta.48 (the owner 12.12 «2 делай» - a key to call Santa's sleigh for the Christmas video): Ctrl+Shift+S in
// the game window - the sleigh's next pass begins now (core/sleigh summon: a shift of its clock, the 64-bit
// renderer's and the bells' alike); the game sees neither the key nor its letter
bool key(UINT m, WPARAM wp, LPARAM lp);
// Each frame (the context, before the effects go to the renderer): whether the sleigh can fly now (its box, the
// seasons, the holiday's days, the night, the 3D view outdoors, Direct3D 12); the clock's shift in ms (a press since
// the last frame: anew)
int frame(bool ready);
bool ready();          // the last frame's word - the key hints, the MCP
uint32_t presses();    // so far - the key hints' «learned»

}  // namespace uagfx::win::sleighkey
