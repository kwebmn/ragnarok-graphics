#pragma once

// 3.0.27-beta.9 (#290, RO Classic+'s gpuprio.c; the owner 16.12 «можно», «приступай»): [renderer] gpu_priority - this
// process (the 64-bit renderer, no window of its own) asks the card's scheduler for HIGH while the game is in front
// (D3DKMTSetProcessSchedulingPriorityClass; ABOVE_NORMAL where Windows refuses HIGH), NORMAL behind other windows
// (core/gpu_priority). Off: never asked - Windows' own. On the renderer's own thread, at each present.
namespace uagfx::host::gpuprio {

void frame(bool on, bool foreground);

}  // namespace uagfx::host::gpuprio
