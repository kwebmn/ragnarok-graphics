#pragma once

namespace uagfx::win {

// 3.0.29-beta.70 (R-2KR9SK): a shield uaRO.exe has no look for is given the one of its four it is like
// (core/shield_look) where the game asks for it - a character come into sight, a shield put on. False: not this build
bool installShieldLooks();
void shieldLooksFrame(bool on);  // each frame: [effects] fix_shields

}  // namespace uagfx::win
