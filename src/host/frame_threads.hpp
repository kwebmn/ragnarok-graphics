#pragma once
#include <windows.h>

// 3.0.28-beta.48: with [debug] profile, a long frame's line of who had the processor in it (core/thread_shares) - this
// program's threads by where they began, the game's program, the whole computer, and how long a fixed piece of work
// took the renderer's thread; the same of an ordinary frame every 5 s, to compare with
namespace uagfx::host::framethreads {

void set(bool on, HANDLE game);
void frame();  // the renderer's thread, after each present

}  // namespace uagfx::host::framethreads
