#pragma once
#include <windows.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/char_status.hpp"

namespace uagfx::win {

// Part 3 (DLSS): the view matrix of the frame being drawn, read from uaRO.exe's memory (core/game_camera.hpp). False
// when the exe is not the build those addresses belong to, when the game shows no world (the login, the character
// list), while its map start runs (3.0.27-beta.75: the old map's then, win/map_start) or when the matrix is no
// camera's; reading never crashes the game.
bool readGameCamera(float view[12]);
// 1.4.2: the view-space depth of the point the camera looks at - the character; false outside the game.
bool readCameraTargetDepth(float& z);
// 3.0.13-beta.17: the game's camera (world -> view) and the point it looks at - the character - in the world
bool readCameraAndTarget(float view[12], float at[3]);
// 3.0.20-beta.84 (R-7WTVBF): the camera's distance as the game zooms it (CView kViewDistance: 230 the closest, 300
// at a launch, the driver's 1400 the furthest); false outside the game
bool readCameraDistance(float& distance);

// AI textures (0.12): the map the game shows ("prontera"), from the same game mode as the camera; "" when there is no
// world (the login, the character list) or the exe is another build.
std::string readGameMap();
// 3.0.11-beta.1 (the new interface's minimap prototype): the player's cell by the game's own minimap formula
// (core/minimap_proto cellOf) and the map's cells; false outside a world or in another build
bool readPlayerCell(int& x, int& y, int& width, int& height);
// 3.0.11-beta.31: the player's place in the game's world (x, its height y - up along -y -, z) and the map's cells
// (their count across and down, a cell's world size)
bool readPlayerWorld(float at[3], int& width, int& height, int& cellSize);
// 3.0.11-beta.71 (the owner: «туда куда чар смотрит»): which way the character faces - its object's + 0x38, degrees
// (FUN_00544da0 turns it toward a point, the packet 0x9c sets it; minimap::facingOf); false: no character
bool readPlayerFacing(float& degrees);
// 3.0.11-beta.87 (the concept «Контроллер в интерфейсе uaRO», stage 3): an actor's place in the game's world by its id
// (the world's actors' list + 0x18, an actor's id + 0x208, its place + 4; the character itself by its own); false: not
// in sight, another build
bool readActorWorld(uint32_t id, float at[3]);
// 3.0.11-beta.123: the unit's object (its world place at +4: x, height, z), the character's the world's player; 0 none
uint32_t actorAddress(uint32_t id);
// 3.0.11-beta.272 (R-EP778D): uaRO.exe's own object - its vtable in the exe's read-only data - and its own code (a
// function a vtable names); a pointer that is neither is freed or another's memory: never called through
constexpr uint32_t kGameTextFrom = 0x401000, kGameTextTo = 0x694230, kGameRdataFrom = 0x695000,
                   kGameRdataTo = 0x6B7000;  // uaRO.exe's .text and .rdata
bool gameObject(uint32_t object);
bool gameCode(uint32_t function);
// Its sprite's box on the screen the game keeps to pick actors with the mouse (0x74B5F0 + 0x28, FUN_004f9890: a
// record's left, top +0, +4, right, bottom +0xC, +0x10, its id +0x18) - left, top, right, bottom in the game's pixels
bool readActorBox(uint32_t id, float box[4]);
// 3.0.11-beta.95: every actor's box there at once (the monsters' HP bars) - its id to left, top, right, bottom;
// 3.0.11-beta.100: `classes` - each one's class too (the record's +0x1C, FUN_0054aee0's: 1001-3999 a monster)
void readActorBoxes(std::unordered_map<uint32_t, std::array<float, 4>>& out,
                    std::unordered_map<uint32_t, int>* classes = nullptr);
// 3.0.11-beta.148: every actor's place in the world at once (the world's actors' list, as readActorWorld's) - its id
// to x, height, z; the character itself not among them
void readActorPlaces(std::unordered_map<uint32_t, std::array<float, 3>>& out);
// 3.0.20-beta.85 (R-H3S9MY): the world's actors with their addresses - each one's address, id and place (+4), the
// character's first (the world's player, not in the list)
struct ActorAt {
    uint32_t actor = 0, id = 0;
    float at[3] = {};
};
void readActors(std::vector<ActorAt>& out);
// 3.0.11-beta.249 (R-GKXJT6, a monster shown standing while the server walked it): how many of the world's actors
// carry the id, and whether `actor` is one of them
int actorsOfId(uint32_t id, uint32_t actor, bool& listed);
// The game's own minimap: it is drawn while its UI window 14 exists (UIWindowMgr+0x7C); hidden and made again as
// Ctrl+Tab does (UI command 0x99: DeleteWindow / MakeWindow of window 14, the latter only where the map has one) -
// false when not done (another build, nothing to do). On the game's thread.
bool gameMinimapShown();
bool hideGameMinimap();
bool showGameMinimap();
// 2.3, uaRO Studio's pick: the game's own cursor in its pixels; false in another build of the exe.
bool readGameCursor(int& x, int& y);
// 3.0.27-beta.88 (F214): a press of ours that is not the mouse's - the pad's A on a window's framed control: while it
// lives the game's cursor is told to stand there (on the thread that made it). The parts ask the cursor, not the
// message, where a press fell, and A clicked what lay under the resting mouse
struct PressPlace {
    PressPlace(int x, int y);
    ~PressPlace();
    PressPlace(const PressPlace&) = delete;
    PressPlace& operator=(const PressPlace&) = delete;
};
bool madePress();  // 3.0.29-beta.60: one is made right now (on this thread) - not the mouse's own press
// 3.0.18-beta.130 (the owner: «в окне статов наводка на статах не двигается с
// джойстика только с мышки, посмотри остальные моменты»): the cursor the
// parts' hover follows - none while the controller plays (the cursor hidden: its last place kept a row lit over the
// controller's choice and its tip shown); the mouse's own use brings it back
bool readHoverCursor(int& x, int& y);
// 3.0.11-beta.43 (the owner on «Речі»: «крестик не закрывает ... не открывает карточку»): a mouse message's point in
// the target as the parts take their clicks - where the game's own cursor stands (what the player sees, and what the
// parts' hover follows), else the message's own (the wheel's from the screen); `fromGame` which one; false none
bool pointerInTarget(HWND game, UINT m, LPARAM lp, double k, int targetWidth, int targetHeight, float& tx, float& ty,
                     bool* fromGame = nullptr);
// 3.0.2-beta.12: uaRO.exe is the build these addresses (and the profile's steps, core/sample_profile.hpp) belong to
bool knownGameBuild();
// 3.0.4-beta.5 (the user's idea 5): a building map's camera held as free as outdoors - the game mode's outdoor flag
// (core/game_camera.hpp kModeOutdoor) kept at 1 while `wanted`; set back to the game's 0 when not wanted any more on
// the same map. True while it holds a building map's. 3.0.11-beta.184 (R-ANMTEJ): a map counts as a building only by
// the flag the game's own map start left (win/map_start: before it the flag is the new mode's 0 for every map), and the
// flag goes back to 0 before the map's exit - the game then keeps a building's camera in the buildings' slot, not over
// the outdoors' zoom (each building visited brought the camera close in outdoors).
bool keepCameraFree(bool wanted);
// 3.0.11-beta.184 (R-ANMTEJ): win/map_start's calls around the game mode's map start and its exit - the camera as left
// last time into the game's slots (once, before the first map: [camera] remember); the map's own outdoor flag known
// (a building's camera freed, its zoom from the buildings' slot as the game's 300 at most would not keep it); a held
// building's flag back to 0, a map with its own camera (data\viewpointtable.txt) leaving the slots as they were; the
// slots as the game left them written to uaro-graphics\camera.txt
void cameraBeforeMapStart();
void cameraAfterMapStart(uint32_t mode);
void cameraBeforeMapExit(uint32_t mode);
void cameraAfterMapExit(uint32_t mode);
// [camera] remember, each frame: the camera's zoom and tilt written when they change (looked at every 2 s)
void rememberCamera(bool wanted);
// 3.0.13-beta.5: [camera] tilt - how near the horizon Shift tilts the camera (camera::tiltRoom); the game's two sites
// pointed at the driver's number once, the number set each frame
void tiltCamera(const std::string& token);
// 3.0.4-beta.17 (the user chose «Ограничить отдаление», R-35N5QN): the game's outdoors zoom limit (camera::kZoomMost,
// 2040) held at camera::kZoomLimit while `wanted` - past its far plane, 1500, the game draws neither the character nor
// the monsters -, its own put back when not; a camera already further out drawn in at once
void limitZoom(bool wanted);
// 3.0.4-beta.20 (R-UBT67Q «отчет с водой у горизонта»): the game's quadtree boxes raised to its water's top while
// `wanted` (the own ground on; core/game_camera.hpp raiseToWater) - the game then draws its water up to its far plane,
// the own far water on from there; its own boxes back when not wanted any more on the same map
void raiseWaterBoxes(bool wanted);
// 3.0.4-beta.6: the game shows its world (not the login or the character list); false in another build of the exe
bool inGameWorld();
// 3.0.11-beta.35: the game mode's object while it shows its world; 0 at the login and the character list, or in
// another build of the exe
uint32_t readGameMode();
// 3.0.5-beta.6 (the graphics test, core/graphics_test.hpp): the camera's turn and distance - the targets the game eases
// toward; false outside its world or in another build of the exe
bool readCameraPose(float& yaw, float& distance);
// written as the targets, and with `exact` as the shown ones too (no easing: the same path on every computer); the turn
// alone under the 3D view (3.0.29-beta.68: how far behind it stands is its own)
bool writeCameraPose(float yaw, float distance, bool exact);
// 3.0.18-beta.225 (the keyboard concept's Ctrl+Home): the camera eased back to the game's own at its start - the map's
// own turn (3.0.29-beta.68: a house's 45 too), tilted -45, 300 away (uaRO.exe's every launch), the next map's as well
bool resetCameraPose();
// the map's camera: outdoors or a building (as the game holds it now), its own limits (core::graphics_test zoomRange)
bool readCameraLimits(bool& outdoor, bool& ownLimits, int& limitFrom, int& limitSpan);
// 3.0.25-beta.12: the turn the game's start of the map now put (core camera::mapStartTurn) - by the flags its start
// left ([camera] indoor holds a building's outdoor flag at 1 since); none: not in its world
std::optional<float> readMapStartTurn();
bool inBuilding();  // 3.0.29-beta.68: the map now is one of the game's (data\indoorrswtable.txt), by the same flags
// 3.0.29-beta.68 (1.01: the usual camera at -45 after the 3D view, the player's own was -28): the player's own tilt and
// zoom on this map while the 3D view holds the game's camera (`view`: its CView) - kept as it begins and on each new
// map in it, given back as it ends; the map's exit puts them into the game's slots, [camera] remember into camera.txt
void keepOwnCamera(uint32_t view);
void giveOwnCameraBack(uint32_t view);
// The game's memory read without a fault where nothing is mapped
bool readGame(uint32_t address, void* out, size_t size);
// 3.0.18-beta.161 (the owner: «делай 1 и 2»): the reads of the game's memory on its thread counted - each present
// tells the thread and a frame shown; the log's line every 30 s («game memory: N reads a frame (X ms) - the most
// from ddraw+0x...»), the tally then started again
void readTallyFrame(uint32_t gameThread);
// 3.0.18-beta.168: a present begins - the world's actors' and the pick list's indexes (3.0.18-beta.166) are read again
// at their next ask; at its very start, so a minimised game (whose presents end early) still moves them on
void actorIndexFrame();
std::string takeReadTally();
void warmReadTally();  // 3.0.28-beta.40: what it needs read ahead, on a thread of its own
// 3.0.3-beta.2: the name of the character in the game (core/char_name), as the game spells it; "" at the login and the
// character select, or in another build of the exe (GetCharName's bytes are checked once)
std::string readOwnName();
// 3.0.3-beta.5: that character's levels, experience, HP, SP and weight (core/char_status); false at the login and the
// character select, or in another build of the exe (the instructions that put them there are checked once)
bool readOwnStatus(charstatus::Status& s);

}  // namespace uagfx::win
