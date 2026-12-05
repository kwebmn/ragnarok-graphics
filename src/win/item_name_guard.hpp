#pragma once

namespace uagfx::win {

// 3.0.24-beta.136 (R-SRDKYB, the testers' doc of 5.12): the game's copy of an item's shown name (core/item_name_exe)
// takes " " for an item with no name in the client's tables, as the game's other readers do - not a crash. Once, at
// the start; false: not put (another build of uaRO.exe, or no memory for its code)
bool installItemNameGuard();

}  // namespace uagfx::win
