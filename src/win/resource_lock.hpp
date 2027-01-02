#pragma once

namespace uagfx::win::resourcelock {

// 3.0.24-beta.151 (malangdo, R-5DXTJP, R-VWW92M): the game's five functions that change or read its resource cache
// with no lock (core/res_lock) take the game's own lock (g_resMgr +0x40) while a map's model loader is there.
// 3.0.29-beta.82 (R-HDHEGY): inside a DirectDraw call the driver's own lock is given up for the wait - Get's too. The
// waits told in the log («resources: ... waited»).
void install();

// 3.0.28-beta.41: the game's thread at its frame's end - a loader held back since the frame's first wait goes on
void frameEnd();

}  // namespace uagfx::win::resourcelock
