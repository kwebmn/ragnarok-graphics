#pragma once

// 3.0.27-beta.73 (F179: 8-9 ms of the renderer's thread a frame in a town's 3D view, the log's spans of it as wide as
// «the own ground»): with [debug] profile on that thread is looked at about a thousand times a second, as the game's is
// by the driver's own profile (win/profiler) - its registers and its stack's top copied while it is held still, its
// callers found while it runs on (core/callers64) -, and every 10 s the log tells which of our functions had it
// (core/own_time)
namespace uagfx::host::drawlooks {

void set(bool on);  // on the renderer's thread

}  // namespace uagfx::host::drawlooks
