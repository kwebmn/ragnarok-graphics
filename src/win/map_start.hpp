#pragma once

namespace uagfx::win {

// 3.0.2-beta.15 (beta.13 and 14: some map loads slow again and unmeasured - the game's new camera keeps the old one's
// matrix in memory it gets back, and the driver took the loading picture for the world): the game mode's map start
// (CGameMode's vtable 0x69F388, slot 1: 0x559030 - the map's files, its models, the loading picture) hooked, so the
// driver knows when a map is being loaded whatever its camera holds. False, with a log line, in another build.
// 3.0.11-beta.184 (R-ANMTEJ): its exit too (slot 3: 0x559B60); both tell win/game_camera (cameraBeforeMapStart...).
bool installMapStartHook();
bool mapStarting();     // the game's map start runs now
unsigned mapStarts();  // how many times it began so far
// 3.0.27-beta.75: when the game last began to leave a map and to start one (QueryPerformanceCounter's milliseconds; 0
// not yet) - what lies between the old map's last frame and the loading picture
struct MapTimes {
    double left = 0.0, began = 0.0;
};
MapTimes mapTimes();  // (the game's thread's)
// 3.0.26-beta.7 (R-B3F24Y; «чат активується при вінгі або телепорті від нпц»): a map move told by the server (the
// packet tap: 0x0091 a teleport, a wing, a warp; 0x0092 another map server's) - on the same map no start follows (the
// game darkens the screen, the new place drawn)
void noteMapMove();
unsigned arrivals();             // the map's starts and moves so far
unsigned long long arrivedAt();  // when the last start ended or a move came (GetTickCount64; 0 none yet)

}  // namespace uagfx::win
