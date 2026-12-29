#pragma once

namespace uagfx::win {

// 3.0.22-beta.42: the game's address space in a log line, every 30 s. 3.0.28-beta.40: looked through on a thread of its
// own (8-9 ms on the owner's PC, within a frame of the game's till then); `now`: here - the game ends
void tellAddressSpace(bool now);

}  // namespace uagfx::win
