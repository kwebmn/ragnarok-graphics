#pragma once

namespace uagfx::win {

// 3.0.26-beta.24 (the owner 14.12: the Blessing Master's Assumptio - its icon, no glow): Assumptio's glow kept as its
// status comes after the skill's cast, and never put on twice (core/assumptio_exe.hpp). Guards at the cast's and the
// map start's putting on of the glow and at the status's taking it off; they follow [effects] fix_assumptio_glow by a
// byte of the driver's (assumptioGlowFrame). False: not this build of uaRO.exe.
bool installAssumptioGlowFix();
// Each frame: the guards on or as the game's; a log line when they kept a glow or left a second one out
void assumptioGlowFrame(bool on);

}  // namespace uagfx::win
