#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <optional>
#include <unordered_map>
#include <vector>

namespace uagfx::view3d {

// 3.0.19-beta.6 (the owner: «давай попробуем, сделай побольше всего ... чтобы сразу получить качественную картинку»;
// concept https://claude.ai/artifact/RadnVxG35hjE9d8HgdqzAy, plan docs/superpowers/plans/2026-11-14-view3d.md): the
// 3D view - the game's own camera (uaRO.exe 0x4faf00) put behind the character or in its eyes, the game then drawing
// the world, its sprites (perspective already: 0x412d60) and its clicks through that camera. World y points down.
enum class Mode : uint8_t { Off, Behind, First };
Mode next(Mode m);  // Ctrl+Shift+V: the game's own -> behind -> first person -> the game's own
// 3.0.21-beta.12 (the owner: «пора кнопку в интерфейс с 3д режимами вставить»): a view's own button on the
// interface pressed while the view is `now` - that view, or the game's own back when it is the view already
Mode pressed(Mode now, Mode button);
const char* nameOf(Mode m);
// 3.0.22-beta.30 (the owner's video session 20.11: «было первое лицо, становится вид из-за спины» after Pause, the
// camera turned elsewhere): Pause holds the 3D view - the view, the free camera, the game's camera fields it wrote
// (its yaw and the yaw's target, the tilt and its target, the distance and its target) and the world it was in;
// Pause over on the same map, the same view asked: back the same (the fields written back), else asked anew
struct Held {
    bool on = false;
    Mode mode = Mode::Off;
    bool free = false;
    uint32_t world = 0;
    float fields[6] = {};
};
Held hold(Mode mode, bool free, uint32_t world, const float fields[6]);
bool resumesHeld(const Held& h, Mode wanted, uint32_t world);
// 3.0.25-beta.12 (the owner 9.12 «сделай» - the MCP check: after the 3D view, where it had looked south, the game's
// own camera stayed turned so, a house over the character): the game's own camera turned back as the 3D view ends.
// `before` its turn as the view began (the game's turn target, degrees) on `beforeMap`; on that map still - that turn
// (north, or the player's own); on another - the turn that map's start put (`started`: camera::mapStartTurn - a
// building's 45, a map's own), none put (outdoors the game keeps the turn it had) - `before`; `before` not a number -
// the start's, else the game's launch turn, north
struct TurnBack {
    enum class Why : uint8_t { Before, MapStart, KeptOutdoors, Launch };
    float yaw = 0.0f;
    Why why = Why::Before;
};
TurnBack turnBack(float before, const std::string& beforeMap, const std::string& mapNow, std::optional<float> started);

constexpr float kGameFov = 15.0f;    // the game's own vertical field of view (degrees)
constexpr float kFirstFov = 70.0f;   // from the eyes
constexpr float kBehindFov = 60.0f;  // over the shoulder
float fovFor(Mode m);
// 3.0.19-beta.10: by the settings ([view3d] fov_first, fov_behind)
float fovFor(Mode m, int first, int behind);

constexpr float kEyeHeight = 13.0f;      // the eyes over the feet (a character is about 16 high)
constexpr float kHeadHeight = 14.0f;     // behind: the point the camera keeps in front of it
constexpr float kBehindDistance = 45.0f;
constexpr float kShoulder = 9.0f;        // behind: to the right of the head, the character left of the centre
// 3.0.19-beta.54 (the owner: «может персонажа по центру поставить в 3д?»): behind and centred - the eye straight back
// and this much over the head: the character in the middle, the crosshair over its head ([view3d] shoulder: the old)
constexpr float kCentreRise = 6.0f;
constexpr float kPitchMost = 80.0f;      // up and down

struct Look {
    float yaw = 0.0f;    // degrees, the game's own (CView +0x20), 0-360
    float pitch = 0.0f;  // degrees, up positive
};
// The mouse's move in pixels: dx turns (sign: which way the game's yaw grows on the screen - turnSign), dy up looks up
void turn(Look& l, float dx, float dy, float degreesPerPixel, float sign);

// The way the game's view matrix looks (its forward column) laid flat: false when it looks straight down or up
bool ahead(const float view[12], float out[3]);
// +1 when the game's yaw growing turns the view to the screen's right (the matrix's right column), else -1
float turnSign(const float view[12], float yawDegrees);

// The eye and the point it looks at: `feet` the character's place, `flat` the way ahead laid flat, `up` the game's up
// (CView +0x88), pitch in degrees (up positive); behind: `distance` back from the head (beta.7: the game's wheel)
void place(Mode m, const float feet[3], const float flat[3], const float up[3], float pitch, float eye[3],
           float target[3], float distance = kBehindDistance, bool shoulder = true);
// 3.0.19-beta.54 (the owner: «и чтобы с шифтом можно было крутить?»): behind, Shift held - the mouse turns the camera
// round the character and its facing waits; let go - the look back where it was before Shift, along the shorter way
// round, over kOrbitBackMs (Shift again on the way: round from there, the same way home)
constexpr uint32_t kOrbitBackMs = 250;
struct Orbit {
    bool on = false, back = false;
    Look home{}, leftAt{};
    uint32_t backSince = 0;
};
// A frame's step (`shift`: held and allowed now; `now` in ms): true while the facing waits - round or on its way
// back, `look` set along the way
bool orbitStep(Orbit& o, Look& look, bool shift, uint32_t now);
// 3.0.19-beta.12 (R-ZQWGVD: behind, the eye went into Morocc's buildings): the game's boxes of things - a model's
// (its +0x130: the half sizes, the centre, three axes - uaRO.exe FUN_004fa0f0; the axes may carry a scale, the half
// sizes in their units), a ground node's (+0x2c the centre, +0x38 the half sizes, the world's axes)
struct Box {
    float centre[3] = {0, 0, 0};
    float axis[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    float half[3] = {0, 0, 0};
};
// Where the way from `from` to `to` goes into the box: its share of the way (0-1]; -1: it does not, or `from` is in it
float entersAt(const Box& b, const float from[3], const float to[3]);
// Whether any of the way is in the box (`from` in it too)
bool crosses(const Box& b, const float from[3], const float to[3]);
// Behind: the free distance back from the head before the first box the way back enters (a step before it,
// kPullNearest at least); a box the head stands in left out
float freeOfBoxes(const float eye[3], const float target[3], float distance, const std::vector<Box>& boxes);

// 3.0.19-beta.7: the game's wheel zoom (CView +0x3c, 230-2040, its start 300) as the distance behind the head;
// 3.0.19-beta.15 (R-YCGGJR): kBehindDistance whatever the zoom the 3D view began at (`atEntry`), the wheel moving it
// by its share from there, kBehindNearest-kBehindFarthest
constexpr float kBehindNearest = 22.0f, kBehindFarthest = 100.0f;
float behindDistanceOf(float gameDistance, float atEntry);

// 3.0.19-beta.10: behind - how far back from the head the eye can be along the view (`eye` and `target` as place
// made them for `distance`): the first point of the way back closer than kPullMargin over the ground (`groundY(x, z)`
// its y there, y down: a wall, a cliff, the ground when looking up) stops it a step before, kPullNearest at least
constexpr float kPullStep = 2.0f, kPullMargin = 2.0f, kPullNearest = 5.0f;
float freeDistance(const float eye[3], const float target[3], float distance,
                   const std::function<float(float x, float z)>& groundY);

// 3.0.19-beta.11 (the concept's decision: Tab locks, the mouse stays free - the camera never turns by itself, only a
// light pull of the crosshair near the target): the monsters' boxes on the game's screen (its pick list, the game's
// pixels) and the point its cursor is put at - on the monster under the crosshair as it is; one within `reach` pixels
// pulled into (its nearest point, a fifth of its size inside); the locked one from `lockedReach`. Under the crosshair
// first (the locked one of those), then the locked one, then the nearest.
struct AimBox {
    uint32_t id = 0;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
struct Aim {
    float x = 0, y = 0;
    uint32_t id = 0;  // the monster aimed at, 0 none
};
Aim aimAt(const std::vector<AimBox>& boxes, float cx, float cy, float reach, uint32_t locked, float lockedReach);
// Tab: the next to lock after `current` - the monsters by how near the crosshair, round; `current` gone: the nearest;
// none on the screen: 0
// 3.0.19-beta.34: `dir` below 0 the one before (the wheel from the eyes turned back)
uint32_t nextLock(const std::vector<AimBox>& boxes, float cx, float cy, uint32_t current, int dir = 1);
// The game's classes it names monsters (as mob_hp's): 1001-3999
bool monsterClass(int cls);
// 3.0.24-beta.115 (the 3D combat concept: Tab «бьющие и потом ближайшие»): Tab's next lock in the world's order (the
// pad's targetOrder: hitting the character first, then nearest) - the one after `current` (dir < 0 before), round
// again; `current` not in it: the first (dir < 0 the last); none: 0
uint32_t tabNext(const std::vector<uint32_t>& order, uint32_t current, int dir);
// The lock after a frame (the locked one dies or goes -> «кто бьет»): kept while `kept` (in the world, within the keep
// reach - on the screen or not); else the nearest of `hitting` (the pad's hittingMe), else none; no lock: none
uint32_t lockAfter(uint32_t locked, bool kept, const std::vector<uint32_t>& hitting);
// 3.0.24-beta.115: the catch zone (the owner: «в кадре») - a round this share of the screen's height about the
// crosshair (46 px at 720 high); the monster whose pick box is nearest in it is the aimed one
constexpr float kCatch = 0.064f;
// A left press on the world while the mouse turns the view (the owner: «если мискликнул ... считать это обычным
// ударом. если монстр не закреплен то идти»): a monster aimed - it is locked and the game's own click (its cursor is
// on it) attacks it; none and the lock kept - the locked one attacked by the keys' way, the press not the game's (no
// walk); else the game's own click (a walk)
enum class Press : uint8_t { Game, LockAndGame, AttackLocked };
Press leftPressOf(uint32_t aimed, uint32_t locked, bool lockKept);
// 3.0.24-beta.117 (the 3D combat concept: skills by themselves, by hand «Ctrl + клавиша умения»): the game's wait for
// a skill's target or place begun within kWaitAfterKeyMs of an F-key's press (the game reads its keys itself - they
// stay its own) - looking with no Ctrl held at the press: the pad's controller casts it (its target rules: the lock,
// the one hitting the character, the ally in the catch zone; a ground skill by its kind) and the game's wait ends;
// else the game's own wait (its click at the crosshair, the right button cancels)
constexpr uint32_t kWaitAfterKeyMs = 500;
enum class WaitWay : uint8_t { Game, Auto };
WaitWay waitWayOf(bool looking, bool ctrlAtPress, uint32_t msSincePress);
// 3.0.24-beta.117 (the 3D combat concept: «за краем экрана к нему ведёт стрелка»): the locked monster off the
// screen - `side` and `ahead` its way from the eye along the view's right and forward laid flat (world units); within
// `halfFovDeg` of ahead none (in the frame, or over or under it); else an arrow kEdgeMargin in from the right edge
// (to the right, behind straight too) or the left one, at the middle's height when just beside, lower the more it is
// behind (90 % of the way down at its back); its way on the screen in degrees (0 up, 90 right, -90 left, +-180 down)
constexpr float kEdgeMargin = 28.0f;
struct Edge {
    float x = 0, y = 0, angle = 0;
};
std::optional<Edge> edgeOf(float side, float ahead, float halfFovDeg, int w, int h);
// 3.0.24-beta.118 (the 3D combat concept, piles «как справа»): monsters standing in one cell (the server's cells)
// drawn apart in the 3D view - evenly round the cell `radius` world units out (a third of a cell: 5 / 3), in their
// ids' order from 45 degrees (so a monster keeps its turn while the pile changes); one alone not in the map. Each
// eased toward its place at kFanSpeed world units a second (a third of a cell in 0.25 s), never past it.
struct Piled {
    uint32_t id = 0;
    int cellX = 0, cellY = 0;
};
struct Offset {
    float dx = 0, dz = 0;
};
constexpr float kFanRadius = 5.0f / 3.0f, kFanSpeed = kFanRadius / 0.25f;
std::unordered_map<uint32_t, Offset> fanOf(const std::vector<Piled>& monsters, float radius);
Offset easeTo(Offset now, Offset want, float seconds);
// 3.0.19-beta.31 (the testers: in the 3D view «на себе неможливо накласти бафи, аля хіл ітд, і неможливо скастувати на
// моба скіл який вимагає кліка по мобу» - the own picture is left out, and the crosshair pulled onto a monster moves
// the game's cursor each frame, which forgets the monster it hovered, uaRO.exe FUN_00562580): whom a skill the game
// waits a target for goes to at a left press. `wait` the game mode's state (+0x3C4: 2 an enemy, 4 a friend),
// `pointed`/`pointedClass` the actor the game's pick finds under the crosshair (0 none), `aimed` the monster the
// crosshair is pulled onto, `own` the character, `shift` held. An enemy's skill: a monster or a player under it, else
// the pulled one; a friend's: a player, a homunculus or a mercenary under it, a monster with Shift (as the game wants
// it), else the character itself. 0: the press is the game's as it came (no wait, a place's or a trap's, none)
uint32_t skillTargetOf(int wait, uint32_t pointed, int pointedClass, uint32_t aimed, uint32_t own, bool shift);
// The homunculus' (8000-8016) and the mercenary's (8200-8237) own skills - the game hands them to those
// (FUN_00562580), never the character's
bool companionSkill(int skill);

// 3.0.19-beta.18 (R-57KBSF «некоторые нпс утоплены в пол»): the game keeps a sprite a few units nearer than its feet
// by its rhw (uaRO.exe FUN_00546c50: n * 0x6D5EF4 + 0x6D5EF8 * scale - ~4.7 units at its own distance 300); from the
// eyes that is a hundredth of a unit and the ground in front of the feet covers them. In the 3D view a character's, a
// monster's, an NPC's sprite vertex: its depth (the game's z of rhw, FUN_00412E30) kSpriteNearer of its distance
// nearer, kSpriteNearerMost at most, never past the near plane; one nearer than that plane or behind the eye as it is
constexpr float kSpriteNearer = 0.04f, kSpriteNearerMost = 8.0f;
float spriteDepth(float z, float rhw);

// 3.0.19-beta.18 (R-57KBSF «вижу свою или голову пеко ... мигает»): the character's own picture left out - from the
// eyes always; behind, under kOwnNear from the head, and once out shown again only past kOwnShownAgain (the eye pulled
// in at a wall and let out by steps no longer turns it on and off); `behind` 0 - not known yet
constexpr float kOwnNear = 12.0f, kOwnShownAgain = 16.0f;
// 3.0.20-beta.70 (the owner's pick 2 of the camera's options): [view3d] near_fade - the world's surfaces dissolve
// from kNearWhole from the eye down to kNearGone, the game's near plane (shaders.cpp nearFade holds the same)
constexpr float kNearGone = 10.0f, kNearWhole = 12.0f;
// 3.0.20-beta.78 (R-SCCWB2 «кудато пропал урон», R-HZD6EP «нету цифр урона ... в 3д режиме, в 2д есть»): the game keeps
// some sprites over everything - the damage digits (숫자.spr, its class 0x69F6DC), Miss, Critical and Lucky (msg.spr,
// 0x69FD90), the target's cursor (cursors.spr, 0x69F188): a render object's +0x8E - by giving them no depth of their
// own: every clip is drawn AT the near plane (uaRO.exe FUN_00546C50), rhw 1 / kOnTopNear less kOnTopBack steps of
// kOnTopStep, a step more for the object's layer (+0x6C) and for each clip of its frame. near_fade took them for
// surfaces at the eye and dissolved every one. Whether a draw (TL vertices, `stride` bytes each, x y z rhw first) is
// such a sprite: each vertex on one of those steps, kOnTopLayers either side of the game's own; a sprite that only
// stands near the camera falls between the steps
constexpr float kOnTopNear = 10.0f, kOnTopStep = 9.0e-6f;  // 0x69F104, 0x6D5EF4
constexpr int kOnTopBack = 20, kOnTopLayers = 20;          // 0x69F174
constexpr double kOnTopOff = 0.05;  // of a step: the game's own rounding is about a thousandth of one
// 3.0.21-beta.12 (R-EV2ABB: «в 3д режиме ... не видна анимация урона»): the step is the game's of this frame - its
// camera's update (uaRO.exe 0x4FAE13) writes 0x6D5EF4 = kOnTopStep x 300 / its distance x sin(tilt) / sin(45), and
// the 3D view's wheel moves that distance (546, 862 in the report: the digits between the 9e-6 steps, dissolved).
// `step`: the game's as it drew them (win/view3d reads it at the camera's build); none or not a step - kOnTopStep
bool overAll(const void* vertices, uint32_t count, size_t stride, float step = kOnTopStep);
// What near_fade dissolves: the world's draws in the 3D view (`wide`) - not the interface's, not a sprite the game
// keeps over everything
constexpr bool nearFades(bool on, bool wide, bool ui, bool keptOverAll) {
    return on && wide && !ui && !keptOverAll;
}
bool ownOut(Mode m, float behind, bool outBefore);

// 3.0.19-beta.37 (the owner: «можнол попробовать» - the concept's photo mode with a free camera, Ctrl+Shift+C): the
// free camera's step - its eye moved along the view (f), its right and the world's up by the keys held (ahead, aside,
// rise: -1, 0, 1) at kFreeSpeed units a second (Shift kFreeFast times) over `seconds`, kept within kFreeReach of the
// character's feet (the server shows what is near it alone). 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 1 - the
// cinema camera for the channel's videos): its reach 250 -> 1200 (a city from above in one flight; the monsters
// and the players only near the character still)
constexpr float kFreeSpeed = 40.0f, kFreeFast = 3.0f, kFreeReach = 1200.0f;
// 3.0.27-beta.46 (TestHD 22.12, Hugel after Rachel with the free camera on: its eye stayed at the last map's place, far
// off the new one's - nothing of the map in sight): whether it starts again from the character - on another map, or
// left more than a tenth past its reach by a character gone off (a wing on the same map)
bool freeEyeLost(bool otherMap, const float eye[3], const float feet[3]);
// 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 1 - the cinema camera): the free camera glides - its speed eases
// toward the keys' (kGlideEase seconds the time constant) so a flight starts and stops gently; scale: [view3d]
// free_speed (1 the usual kFreeSpeed); smooth false: at once, flyStep's way. Kept within kFreeReach of the feet.
struct Glide {
    float v[3] = {0, 0, 0};  // units a second, the world's axes
};
constexpr float kGlideEase = 0.45f;
void glideStep(float eye[3], Glide& g, const float f[3], const float right[3], int ahead, int aside, int rise,
               float seconds, bool fast, float scale, bool smooth, const float feet[3]);
// The look shown eased toward the mouse's (yaw the short way round), kLookEase seconds the time constant
constexpr float kLookEase = 0.18f;
void easeLook(Look& shown, const Look& wanted, float seconds);
// 3.0.24-beta.127 (the owner's own swings measured frame by frame: the picture's step 41, 105, 43 and -35, -153, -71
// pixels, a frame with none mid-swing - the mouse's moves come unevenly into the frames, and the grass's thin blades
// showed it most): the look behind and from the eyes following the mouse's over kLookFollow seconds ([view3d]
// mouse_smooth) - a frame's double step shared with the next, some 9 ms behind at a steady turn
constexpr float kLookFollow = 0.016f;
void followLook(Look& shown, const Look& wanted, float seconds);
// 3.0.24-beta.127 (the owner on .126: «мигает на скале», «трава которая впереди и на скале когда иду»): where the 3D
// grass counts its rings and their thinning from - behind, kGrassFromFeet from the feet toward the eye (the camera
// stands 45 off, and the first ring's finer tufts thinned out 27-54 from the eye, round the character - where one
// looks, the tufts coming and going as the camera swung or the character walked); the eye nearer the feet than
// that, from the eyes and the free camera: the eye
constexpr float kGrassFromFeet = 15.0f;
void grassCentre(Mode mode, bool free, const float feet[3], const float eye[3], float& x, float& z);
// 3.0.22-beta.24: the cinema camera's flight - the points set with Ctrl+Shift+P (the eye and the look) flown through
// on one smooth curve (Catmull-Rom, its ends held) at a steady pace, the start and the end eased (kFlightRamp of the
// time each); the look along the same curve, yaw the short way between two points. The pace: `speed` units a second
// over the ground, a turn in place kFlightDegreeUnits units a degree (a 90 degrees pan some 7 s at the usual speed)
struct Waypoint {
    float eye[3] = {0, 0, 0};
    float yaw = 0.0f, pitch = 0.0f;
};
constexpr int kWaypointsMost = 9;
constexpr float kFlightRamp = 0.2f, kFlightDegreeUnits = 3.0f;
struct FlightPose {
    float eye[3] = {0, 0, 0};
    float yaw = 0.0f, pitch = 0.0f;
    bool done = false;  // at the last point (or no flight: fewer than two points)
};
float flightSeconds(const std::vector<Waypoint>& points, float speed);
FlightPose flightAt(const std::vector<Waypoint>& points, float seconds, float speed);
// The view's forward (the flat way tilted by pitch, degrees) and its right on the screen, as place makes them
void axesOf(const float flat[3], const float up[3], float pitch, float f[3], float right[3]);
void flyStep(float eye[3], const float f[3], const float right[3], int ahead, int aside, int rise, float seconds,
             bool fast, const float feet[3]);
// 3.0.19-beta.41 (item 7 of the owner's «делаем все по порядку»: the free camera flew through the houses): its step
// from `from` to `to` kept kFreeGap off the models' boxes (nearer, the game's near plane - 10 - cuts the wall open),
// axis by axis (the world's x, y, z: along a wall it slides, up a wall and over the roof); out of a box it is in, and
// away from one, it goes
constexpr float kFreeGap = 10.0f;
void keepOffBoxes(const float from[3], float to[3], const std::vector<Box>& boxes);
// 3.0.19-beta.45 (after R-RRGQ5S: a cave's walls are the ground's, not models): its step kept out of the ground rising
// over the eye - its height up first, then x and z each: the ground at the new place (groundY, y down; NaN unknown)
// more than kFreeClimb over the eye stops that axis (along a rock wall it slides); a lower rise it goes over
// (overGround)
constexpr float kFreeClimb = 2.0f;
void keepOverGround(const float from[3], float to[3], const std::function<float(float x, float z)>& groundY);

// 3.0.19-beta.38 (R-S3NQBF: in the 3D view the monsters' HP bars stood in the air over the hills hiding them):
// whether the ground (groundY(x, z) its y there, y down) lets the eye see `to` - the way between sampled every
// kSightStep, kSightEnds off each end (its own ground under it, the eye's); a ground point over the way by more than
// kSightMargin hides it
constexpr float kSightStep = 3.0f, kSightEnds = 4.0f, kSightMargin = 0.5f;
bool groundLetsSee(const float eye[3], const float to[3], const std::function<float(float x, float z)>& groundY);
// 3.0.19-beta.43 (R-RRGQ5S: in pay_dun00 the bars still showed through the cave's walls - the heights were the walk
// map's, uaRO.exe FUN_0042A8C0, a wall's cell there at the floor): the drawn ground's (C3dGround) - a cell's top face's
// height at (x, z) from its four corners (x y z; the game's triangles 0 1 2 and 1 3 2, FUN_004E6800), false off it;
// the cell at (x, z) of `wide` x `high` cells of `zoom` units centred on 0 (its rows from the other end `flipped`)
bool heightOnFace(const float corners[4][3], float x, float z, float& y);
bool cellOf(int wide, int high, float zoom, float x, float z, bool flipped, int& col, int& row);

// 3.0.19-beta.39 (the owner's «делаем все по порядку»: the HP bars hidden behind the map's models too - a house, a
// castle's wall, a tree): whether a model's box stands between the eye and `to` - the way going into its core
// (kHideShare of its half sizes: a tree's crown's rim lets the eye through) from outside it, and neither the eye nor
// `to` inside the box (under a tree's crown, in a house's box: not hidden by it)
constexpr float kHideShare = 0.8f;
// 3.0.23-beta.8 (R-8R7XNK): a box this thin (half of its thinner side) and at least this tall (half) is a wall's
constexpr float kThinWallHalf = 3.0f, kThinWallLeastHalfHigh = 8.0f;
// 3.0.23-beta.10 (R-62VEPQ): a drawn model's triangle met at `share` (0-1] of a way `length` long (-1: none) hides the
// place - not within kSolidNear of it (the place's own side, the wall it leans on)
constexpr float kSolidNear = 1.5f;  // 3.0.23-beta.11: 6 let a wall it stands right behind through
bool solidHides(float share, float length);
bool boxHides(const Box& b, const float eye[3], const float to[3]);

// 3.0.19-beta.39 (the owner's «делаем все по порядку»: from the eyes the character's own effects - Kyrie's barrier,
// Assumptio, a monk's spheres, the shields - stood in the camera, a picture over the view): whether an effect's draw
// (TL vertices, `stride` bytes each, x y z rhw first) is at the eyes - its vertices' mean depth (1 / rhw, world
// units) nearer than kOwnEffectNear for one on the character itself (`own`), than kAnyEffectNear for anyone's; a draw
// with no depth known (no rhw over 0) is not
constexpr float kOwnEffectNear = 14.0f, kAnyEffectNear = 4.0f;
bool effectAtTheEyes(const void* vertices, uint32_t count, size_t stride, bool own);

// 3.0.19-beta.39 (the owner's «делаем все по порядку»: standing, the character turned where the camera looks - the
// others see it too): the game's facing of an actor (+0x38, degrees: 0 south, 90 east, 180 north) and the server's
// direction of it (uaRO.exe's /bangbang, FUN_00567900: ((int)angle + 180) / 45 & 7 - 0 north, 2 west, 6 east, sent
// by the game mode's message 0x98); for the view's flat way (east, north) its nearest of the 8, none while the way is
// within kFaceKeep of `current` (past the half step a margin: the camera turning does not flap it)
constexpr float kFaceKeep = 30.0f;
struct Facing {
    float angle = 0.0f;
    int dir = 0;
};
int serverDir(float angle);
bool faceToward(float east, float north, float current, Facing& out);

// The game's LookAt (0x409540: right = up x forward, then forward x right; 4 x 3 for row vectors, the last row the
// move) and its inverse (0x409860)
void lookAt(const float eye[3], const float at[3], const float up[3], float out[12]);
void inverse(const float m[12], float out[12]);

// The renderers' sky (sky3d_ps): the horizon's colour - a light haze by day, a deep blue at night, a dungeon's dark
// warm grey - and the haze's reach in world units (the far plane outdoors, nearer under a vault)
struct Sky {
    float horizon[3] = {0, 0, 0};
    float reach = 0;
};
// 3.0.19-beta.21 (R-4JGBJS): the haze has the world whole (the horizon's colour) this far past the reach (sky3d_ps) -
// past it the own ground ends (own_ground::mostDepthOf), and the game's own far plane (1500) is not seen as an edge
constexpr float kHazeWholePast = 100.0f;
// 3.0.19-beta.24 (R-T9FPZZ «лучше но еще не то»: from the eyes the game drew all to 1500 ahead - the renderer's
// drawing 14.4 ms a frame, 8.9 of it the game's draws, the game's thread 11.3): [view3d] distance, the 3D view's sight
// - the game culls its world there (its frustum's far, uaRO.exe 0x69C5DC, 1500 its own), the haze is whole there
constexpr int kSightDefault = 1200, kSightLeast = 800, kSightMost = 1500;
// The haze's reach in the 3D view for a sight: whole kHazeWholePast past it at the sight, a nearer sky's kept
float hazeReach(float skyReach, float sight);
// 3.0.27-beta.52 (TestHD 22.12: a line across the far sea, darker over it): how much of the sky's rays (shafts_ps) lies
// before a thing `distance` off in the 3D view - whole to `from`, ever less on to `to`, there as little as the sky's
// own (kRaysSky): the sea past its bed's horizon and the land's end against the painted land have one share on both
// sides. `horizon` where the land's own lies (own_ground::Bend::horizon), or the haze is whole; 0 (the game's own
// view): none of it, the whole at any distance
constexpr float kRaysSky = 0.3f;
struct RaysFade {
    float from = 0.0f, to = 0.0f;  // to 0: none
};
RaysFade raysFade(float horizon);
float raysShare(float distance, const RaysFade& f);
// 3.0.29-beta.18: `overcast` a rain's clouds (weather::overcast, 0-1), `gloomy` theirs over Niflheim, darker
Sky skyOf(float night, bool vault, float overcast = 0.0f, bool gloomy = false);
// 3.0.20-beta.49: the open sky's parts as one number for the shaders (skyAlong): 1 the stars, 2 the moon, 4 the
// dawn's and the dusk's glow ([view3d] stars, moon, dawn)
// 3.0.20-beta.72 (the owner's check list, 5: «горизонт есть, но сделать бы его красивее», then «да, нужны
// подробности чтобы было красивее»): far ranges along the horizon, drawn in the sky itself (skyAlong: three layers
// of crests, each paler into the haze, fixed to the world's ways) - behind the land past the map's edges, which ends
// in the haze at the sight. Their kind by the map: mountains, a desert's dunes, snowy peaks, low islands where the
// sea lies past the edges; none under a roof, on a map its makers hung in the sky, with [view3d] ranges off.
// (shaders.cpp skyRanges; the look tried in /root/uagfx-tools/audit/horizon/ranges_sim.py)
enum class Ranges : uint8_t { None, Mountains, Dunes, Snow, Low };
Ranges rangesFor(bool wanted, bool outdoors, bool hung, bool sea, bool sand, bool snow);
// A map hung in the sky by its makers, by its name - where the ground's file is not read to tell (core/outskirts
// tells by the file: nine tenths of its outer band open)
bool hungMap(const std::string& name);
// (8 is the shaders' own: the sun's halo without its disc; 16 the ranges, their kind less one in the next two bits)
// 3.0.22-beta.11: 128 - the horizon panorama is bound (t1 its colour, t0 the rest; core/horizon), set by the sky
// passes alone (the water's reflection keeps the ranges till it is there: withoutRanges)
constexpr int kPanoramaPart = 128;
// 3.0.27-beta.59 (F135): the water's sky once the panorama stands in the ranges' place - the sea mirrored mountains no
// one sees on its horizon, a dark band along its far end
constexpr int withoutRanges(int parts) { return parts & ~(16 | 3 << 5); }
// 3.0.22-beta.15 (the owner 19.11: «можно» - the sun moving with the time of day, setting behind the panorama's
// ridges; [effects] day_cycle «Сонце рухається за годинником»): the 3D sky's sun at `minute` of the day (0-1439) - at
// 13:00 the map's own light (mapWay, the world's axes, y down: its painted light and the sky agree at noon), rising at
// 6:00 and setting at 20:00 on the horizon a quarter turn either side of it, along one circle under the horizon by
// night, never a leap; minute < 0 (the day cycle off) or no light known: mapWay as it is
void skySun(int minute, const float mapWay[3], float out[3]);
// The way the light comes from: the sun, or (the sun under the horizon) the moon opposite it
void lightWay(const float sun[3], float out[3]);
// 256 - the sun moves by the clock: the shader's moon opposite the sun (skyAlong; till then both at the map's way)
constexpr int kSunMovesPart = 256;
constexpr int kAnimeSkyPart = 1 << 22;  // 3.0.29-beta.6: the anime world's day sky (a float holds it whole)
// 3.0.25-beta.5 (the owner 9.12 «делай все» - the seasons page, item 17): the winter in the sky's parts - its amount in
// 15 steps above every other part: the sky paler, its clouds greyer and more, the dusk pink, the panorama's land white
constexpr int kWinterShift = 9;
int winterPart(float winter);
// 3.0.29-beta.18: a rain's overcast sky, 0-1, in the first star's bits (14-21) without its own (shaders skyOvercast)
int overcastPart(float overcast);
// 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 5; [effects] holiday_star): the first star
// of the Holy Supper - kFirstStarPart over the winter's bits, its place round the horizon in 256 steps from
// kFirstStarShift up (the shader's skyAlong puts it 14 degrees high): 20 degrees on from where the sun sets - by the
// clock (dayCycle) the sun's way at 20:00, with the sun still the way the map's light comes from; none known (or
// straight from above): step 0. Under 2^24 - whole in the shader's float
constexpr int kFirstStarPart = 8192, kFirstStarShift = 14;
int firstStarPart(bool dayCycle, const float mapWay[3]);
constexpr int skyParts(bool stars, bool moon, bool dawn, Ranges ranges = Ranges::None, bool sunMoves = false) {
    return (stars ? 1 : 0) | (moon ? 2 : 0) | (dawn ? 4 : 0) |
           (ranges != Ranges::None ? 16 | (int(ranges) - 1) << 5 : 0) | (sunMoves ? kSunMovesPart : 0);
}

}  // namespace uagfx::view3d
