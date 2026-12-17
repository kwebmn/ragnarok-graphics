#pragma once
#include <cstdint>

namespace uagfx::win {

// 0.89: the cell of the ground under the mouse (uaRO.exe 0x564A20, each frame) found by walking the mouse's ray cell
// by cell (core/ground_pick.hpp) instead of testing every cell of every piece of the map it passes over. On each map
// both answers are compared first, and then now and then (pick::Trust); after three disagreements the game's own is
// used from then on. 3.0.2-beta.13: a map's first picks (the game still setting it up) find no cell, neither asked.
// installPickHook(false) ([debug] fast_pick = 0) leaves the game's own; false, with a log line, when the exe is
// another build.
bool installPickHook(bool on);
// 3.0.2-beta.13, a map's loading measured: the picks so far, those checked against the game's own, and the game's own
// time on them (ms)
void pickCounts(unsigned& picks, unsigned& checked, double& theirsMs);
// 3.0.11-beta.144 (the concept «маг, прист и хант на геймпаде», answer 9): the cell the game found under the mouse a
// moment ago (within 150 ms - it looks every frame while the mouse is over the world); false: none (the hook not in:
// [debug] fast_pick = 0, another build)
bool lastPick(int& x, int& y);
// 3.0.27-beta.16 (RO Classic+ idea 22, win/edge_walk): the mouse's ray when the game found no cell under it a moment
// ago (within 150 ms, none found since - past the map's edge), the walk map's cells across and down, a cell's side and
// the walk map itself (uaRO.exe's ground: its height by 0x42A8C0); kept only while wanted (wantMisses)
struct PickMiss {
    float ray[6] = {};
    int w = 0, h = 0;
    float size = 0.0f;
    uint32_t ground = 0;
};
void wantMisses(bool on);
bool lastMiss(PickMiss& out);

}  // namespace uagfx::win
