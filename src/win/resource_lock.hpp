#pragma once

namespace uagfx::win::resourcelock {

// 3.0.24-beta.151 (malangdo, R-5DXTJP, R-VWW92M): the game's five functions that change or read its resource cache
// with no lock (core/res_lock) take the game's own lock (g_resMgr +0x40) while a map's model loader is there - never
// waiting for it inside a DirectDraw call. The waits told in the log («resources: ... waited»).
void install();

}  // namespace uagfx::win::resourcelock
