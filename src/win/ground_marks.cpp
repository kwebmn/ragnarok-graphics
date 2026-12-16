#include "win/key_walk.hpp"
#include "win/ground_marks.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "core/d3d7.hpp"
#include "core/effect_exe.hpp"
#include "core/game_camera.hpp"
#include "core/ground_way.hpp"
#include "core/server_spot.hpp"
#include "core/skill_area.hpp"
#include "pad/win/runtime.hpp"
#include "win/game_camera.hpp"
#include "win/game_files.hpp"
#include "win/ground_units.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/mob_hp.hpp"
#include "win/party_marks.hpp"
#include "win/pick_hook.hpp"
#include "win/target_card.hpp"
#include "win/view3d.hpp"

namespace uagfx::win::groundmarks {
namespace {

// a cell is 5 world units: the ring 4.2 out (a medium monster's feet), its colour 0.9 wide over a dark 1.7
constexpr float kRadius = 4.2f, kWidth = 0.9f, kEdge = 1.7f, kLift = 0.4f, kBias = 1.5f;
constexpr int kSides = 40;
constexpr float kTimerWidth = 0.7f;  // 3.0.16-beta.21: a time ring's
constexpr uint32_t kGold = 0xF5E6CB8A, kShade = 0x70000000, kWhite = 0xC8FFFFFF, kGreen = 0xF05BD36C;
constexpr uint32_t kLockRed = 0xF0F05C48;  // 3.0.24-beta.120: the 3D view's lock (the crosshair's red)
// 3.0.11-beta.88: the walk without the mouse's arrow - faint white over a dark edge, a small gold ring at its end
constexpr float kArrowWidth = 1.0f, kArrowHead = 3.2f, kArrowHeadWidth = 3.0f;
constexpr uint32_t kArrowWhite = 0x96FFFFFF, kArrowShade = 0x50000000, kArrowGold = 0xC8E6CB8A;
// 3.0.11-beta.103: the look's arrow - faded in and out (ms), the chevrons' run
constexpr float kFadeInMs = 120, kFadeOutMs = 200;
constexpr double kFlashMs = 450, kFlashHoldMs = 150;  // 3.0.11-beta.142: a cast's cells - whole, then fading
constexpr double kRunMs = 600;
constexpr uint32_t kMouseFill = 0x2EFFFFFF, kMouseLine = 0xA0FFFFFF;  // 3.0.16-beta.7: the cell under the mouse
constexpr uint32_t kWallFill = 0x38E04848, kWallLine = 0xC0F05A5A;  // 3.0.25-beta.3: there, where one cannot walk
constexpr uint32_t kSpotFill = 0x308FD3FF, kSpotLine = 0x908FD3FF, kSpotRing = 0xD08FD3FF;  // 3.0.27-beta.11

struct Walk {
    WalkLook look = WalkLook::Chevrons;
    bool mark = false;           // 3.0.11-beta.105: the mark at its end
    bool has = false;            // an arrow drawn or fading out
    groundway::WalkGlide glide;  // 3.0.11-beta.104: along the way, gliding with the feet (core/ground_way glide)
    bool cut = false;
    float alpha = 0, phase = 0;
    double lastMs = 0;   // 3.0.11-beta.104: the performance counter (GetTickCount64 steps 15.6 ms - the run jerked)
    bool told = false;   // its look told the log
    // 3.0.11-beta.104: each walk's smoothness for the log (cells a frame): the arrow's end against the feet, the feet
    int frames = 0, walls = 0, walksTold = 0, walks = 0;
    float endMax = 0, endSum = 0, feetMax = 0, lenMin = 0, lenMax = 0;
    float endX = 0, endZ = 0, feetX = 0, feetZ = 0;
};

double clockMs() {
    static LARGE_INTEGER frequency{};
    if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
    LARGE_INTEGER count{};
    QueryPerformanceCounter(&count);
    return double(count.QuadPart) * 1000.0 / double(frequency.QuadPart);
}

// One frame of a walk measured: how far the arrow's end moved against the feet, how far the feet moved (cells)
void measure(Walk& w, const float me[3], float cs) {
    const float ex = std::cos(w.glide.angle) * w.glide.len / cs, ez = std::sin(w.glide.angle) * w.glide.len / cs;
    const float fx = me[0] / cs, fz = me[2] / cs, len = w.glide.len / cs;
    if (w.frames > 0) {
        const float end = std::hypot(ex - w.endX, ez - w.endZ);
        w.endMax = std::max(w.endMax, end);
        w.endSum += end;
        w.feetMax = std::max(w.feetMax, std::hypot(fx - w.feetX, fz - w.feetZ));
        w.lenMin = std::min(w.lenMin, len);
        w.lenMax = std::max(w.lenMax, len);
    } else {
        w.lenMin = w.lenMax = len;
    }
    w.walls += w.cut ? 1 : 0;
    ++w.frames;
    w.endX = ex, w.endZ = ez, w.feetX = fx, w.feetZ = fz;
}

// A walk over: its smoothness told (the first 6, then every 25th)
void tellWalk(Walk& w) {
    ++w.walks;
    if (w.frames > 1 && (w.walksTold < 6 || w.walks % 25 == 0)) {
        ++w.walksTold;
        LOG_INFO("walk arrow: a walk of %d frames - its end moved against the feet at most %.3f cells a frame (%.4f on "
                 "average), the feet at most %.2f; its length %.1f-%.1f cells, a wall in %d frames",
                 w.frames, double(w.endMax), double(w.endSum / float(w.frames - 1)), double(w.feetMax),
                 double(w.lenMin), double(w.lenMax), w.walls);
    }
    w.frames = w.walls = 0;
    w.endMax = w.endSum = w.feetMax = 0;
}

// 3.0.11-beta.142: a ground skill's cells flashed after its cast
struct Flash {
    std::vector<std::pair<int, int>> cells;
    uint32_t fill = 0, line = 0;
    double atMs = 0;
};

// A skill's colour on the ground: fire; ice, water and mud; holy and the shields; wind, lightning and earth; traps
void colours(uint16_t skill, uint32_t& fill, uint32_t& line) {
    uint32_t rgb = 0xFFFFFF;
    switch (skill) {
        case 18: case 80: case 83: case 285: rgb = 0xFF8A3D; break;           // Fire Wall, Pillar, Meteor, Volcano
        case 87: case 89: case 92: case 286: rgb = 0x6CC7E8; break;           // Ice Wall, Storm Gust, Quagmire, Deluge
        case 12: case 25: case 70: case 79: case 288: rgb = 0xE6CB8A; break;  // Safety Wall, Pneuma, Sanctuary, Magnus
        case 21: case 85: case 91: case 287: rgb = 0xB7A6FF; break;           // Thunder Storm, LoV, Heaven's Drive
        default:
            if (skillarea::kindOf(skill) == skillarea::Kind::Trap) rgb = 0x7FD3C3;
            break;
    }
    fill = 0x50000000u | rgb;
    line = 0xE6000000u | rgb;
}

// 3.0.11-beta.144: the game waiting for a ground skill's place - the skill and its level; false none
bool gameAims(uint16_t& skill, int& lv) {
    constexpr uint32_t kModeClass = 0x69F388, kWaitState = 0x3C4, kWaitSkill = 0x3C8, kWaitLevel = 0x3D0;
    const uint32_t mode = readGameMode();
    uint32_t cls = 0, state = 0, id = 0, level = 0;
    if (!mode || !readGame(mode, &cls, 4) || cls != kModeClass) return false;
    if (!readGame(mode + kWaitState, &state, 4) || (state != 1 && state != 5)) return false;
    if (!readGame(mode + kWaitSkill, &id, 4) || !readGame(mode + kWaitLevel, &level, 4) || id == 0 || id > 0xFFFF)
        return false;
    skill = uint16_t(id);
    lv = int(level);
    return true;
}

// 3.0.11-beta.146: the game waiting for any skill's target (+0x3C4 1 to 5), its mode when it is
uint32_t gameWaiting(uint32_t& skill) {
    constexpr uint32_t kModeClass = 0x69F388, kWaitState = 0x3C4, kWaitSkill = 0x3C8;
    const uint32_t mode = readGameMode();
    uint32_t cls = 0, state = 0;
    if (!mode || !readGame(mode, &cls, 4) || cls != kModeClass) return 0;
    if (!readGame(mode + kWaitState, &state, 4) || state < 1 || state > 5) return 0;
    if (!readGame(mode + kWaitSkill, &skill, 4)) skill = 0;
    return mode;
}

// 3.0.25-beta.3 (Reddit 9.12, a player: «convey the areas you cannot walk better than the original game»; the owner
// «бери все»): whether a left click on the ground under the mouse would be the game's walk - the mode's cursor its
// arrow (no monster, NPC, item or warp under it: cursors.act's action +0x38 0), nothing dragged (+0x32C) and its
// +0x270 clear (set with its time by FUN_00551900, cleared 5 s on at 0x566EF0) - the game's ground handler
// FUN_005664d0 shows no cell of its own while either is set
bool clickWouldWalk() {
    constexpr uint32_t kModeClass = 0x69F388, kCursorAction = 0x38, kNoCell = 0x270, kDrag = 0x32C;
    const uint32_t mode = readGameMode();
    uint32_t cls = 0, action = 1, noCell = 1, drag = 1;
    return mode && readGame(mode, &cls, 4) && cls == kModeClass && readGame(mode + kCursorAction, &action, 4) &&
           action == 0 && readGame(mode + kNoCell, &noCell, 4) && noCell == 0 && readGame(mode + kDrag, &drag, 4) &&
           drag == 0;
}

struct State {
    TargetRing ring = TargetRing::Pad;
    bool cellsOn = true;  // 3.0.11-beta.142: [interface] skill_cells
    bool mouseCellOn = false;  // 3.0.16-beta.7: [interface] mouse_cell
    bool wallCellOn = false;   // 3.0.25-beta.3: [interface] wall_cell
    int wallTold = 0;          // its first red cells told the log
    bool timersOn = false;     // 3.0.16-beta.21: [interface] ground_timers
    bool spotOn = false;       // 3.0.27-beta.11 (idea 20): [interface] server_position
    serverspot::Watch spot;    // its split: shown, told
    int spotTold = 0;          // the long splits told the log
    int mouseTold = 0;
    uint32_t coloursSeen[4] = {};
    int cancelsTold = 0;  // 3.0.11-beta.146
    std::vector<Flash> flashes;
    int castsTold = 0;
    uint16_t aimTold = 0;  // 3.0.11-beta.144: the game's aim last told the log
    int aimsTold = 0;
    bool drawn = false;
    std::vector<groundway::Vertex> verts, flat;
    uint32_t told = 0;  // the target last told the log
    int tells = 0;
    bool arrowTold = false;
    // 3.0.11-beta.102: the map's .gat heights for the stick's arrow on the ground, and which way round they run
    std::string heightsMap;
    groundway::Heights heights;
    bool heightsRead = false;
    float sign = 0;
    std::unique_ptr<gamefiles::Reader> files;
    Walk walk;  // 3.0.11-beta.103
};

State& state() {
    static State s;
    return s;
}

DrawSetup setup(bool depth) {  // blended, untextured, its colour its own; the rings tested against the world's depth
    DrawSetup s;
    s.zEnable = depth;
    s.zWrite = false;
    s.zFunc = d3d7::CMP_LESSEQUAL;
    s.cull = d3d7::CULL_NONE;
    s.blend = true;
    s.srcBlend = d3d7::BLEND_SRCALPHA;
    s.dstBlend = d3d7::BLEND_INVSRCALPHA;
    s.stage[0].colorOp = s.stage[0].alphaOp = d3d7::TOP_SELECTARG1;
    s.stage[0].colorArg1 = s.stage[0].alphaArg1 = d3d7::TA_DIFFUSE;
    s.stage[1].colorOp = s.stage[1].alphaOp = d3d7::TOP_DISABLE;
    return s;
}

void put(FrameRecord& record, const std::vector<groundway::Vertex>& verts, bool depth) {
    if (verts.empty()) return;
    DrawCmd cmd;
    cmd.state = record.addState(setup(depth));
    cmd.primitive = d3d7::PT_TRIANGLELIST;
    cmd.fvf = d3d7::FVF_TL1;
    cmd.effect = uint8_t(effect_exe::Kind::None);
    record.draw(cmd, verts.data(), uint32_t(verts.size()), nullptr, 0);
}

// The map's heights where the player stands, told which way round against its own height (none: not read, or they do
// not fit it - the flat arrow then)
const groundway::Heights* heightsHere(State& s, const float me[3], int mapW, int mapH, int cellSize, float& sign) {
    const std::string map = readGameMap();
    if (map.empty()) return nullptr;
    if (map != s.heightsMap) {
        s.heightsMap = map;
        s.heightsRead = false;
        s.sign = 0;
        s.heights = groundway::Heights{};
        if (!s.files) s.files = std::make_unique<gamefiles::Reader>(gameDir());
        std::vector<uint8_t> bytes;
        if (s.files->read("data\\" + map + ".gat", bytes) &&
            groundway::parseGat(std::string(bytes.begin(), bytes.end()), s.heights))
            s.heightsRead = true;
        LOG_INFO("walk arrow: %s's heights %s", map.c_str(), s.heightsRead ? "read - the arrow on the ground" : "none");
    }
    if (!s.heightsRead || s.heights.w != mapW || s.heights.h != mapH || cellSize <= 0) return nullptr;
    if (s.sign == 0) {
        float h = 0;
        if (!s.heights.at(me[0] / float(cellSize) + float(mapW / 2), me[2] / float(cellSize) + float(mapH / 2), h))
            return nullptr;
        s.sign = std::fabs(me[1] - h) <= 3.0f ? 1.0f : std::fabs(me[1] + h) <= 3.0f ? -1.0f : 0.0f;
        if (s.sign == 0) {
            s.heightsRead = false;  // they do not fit the player's own height: the flat arrow on this map
            LOG_INFO("walk arrow: %s's heights do not fit the player's own - the flat arrow", map.c_str());
            return nullptr;
        }
    }
    sign = s.sign;
    return &s.heights;
}

}  // namespace

void look(TargetRing ring) {
    State& s = state();
    if (ring == s.ring) return;
    s.ring = ring;
    LOG_INFO("target ring: %s", targetRingToken(ring));
}

void walkLook(WalkLook look, bool mark) {
    Walk& w = state().walk;
    if (look == w.look && mark == w.mark) return;
    w.look = look;
    w.mark = mark;
    w.told = false;
    LOG_INFO("walk arrow: the look %s, %s", walkLookToken(look),
             mark ? "a mark at its end where it goes" : "no mark at its end");
}

void skillCells(bool on) {
    State& s = state();
    if (on == s.cellsOn) return;
    s.cellsOn = on;
    if (!on) s.flashes.clear();
    LOG_INFO("skill cells: [interface] skill_cells = %d", on ? 1 : 0);
}

void skillCast(uint16_t skill, int lv, int x, int y) {
    groundunitswin::asked(skill, lv);  // 3.0.16-beta.21: its time ring's level
    State& s = state();
    int px = 0, py = 0, w = 0, h = 0;
    if (!s.cellsOn || !readPlayerCell(px, py, w, h)) return;
    const std::vector<skillarea::Cell> cells =
        skillarea::cells(skill, lv, skillarea::Cell{px, py}, skillarea::Cell{x, y});
    if (cells.empty()) return;
    Flash f;
    for (const skillarea::Cell& c : cells) f.cells.emplace_back(c.x, c.y);
    colours(skill, f.fill, f.line);
    f.atMs = clockMs();
    if (s.castsTold++ < 20)
        LOG_INFO("skill cells: skill %u lv %d at %d, %d cast from %d, %d - %zu cells flashed", unsigned(skill), lv, x,
                 y, px, py, f.cells.size());
    if (s.flashes.size() >= 8) s.flashes.erase(s.flashes.begin());
    s.flashes.push_back(std::move(f));
}

void groundTimers(bool on) {
    State& s = state();
    if (s.timersOn == on) return;
    s.timersOn = on;
    LOG_INFO("ground timers: [interface] ground_timers = %d", on ? 1 : 0);
}

void serverSpot(bool on) {
    State& s = state();
    if (s.spotOn == on) return;
    s.spotOn = on;
    s.spot = serverspot::Watch{};
    LOG_INFO("server position: [interface] server_position = %d - %s", on ? 1 : 0,
             on ? "the server's cell on the ground when the character stands away from it" : "not shown");
}

void mouseCell(bool on) {
    State& s = state();
    if (on == s.mouseCellOn) return;
    s.mouseCellOn = on;
    LOG_INFO("mouse cell: [interface] mouse_cell = %d - %s", on ? 1 : 0,
             on ? "the cell under the mouse in the new look" : "the game's own");
}

void wallCell(bool on) {
    State& s = state();
    if (on == s.wallCellOn) return;
    s.wallCellOn = on;
    s.wallTold = 0;
    LOG_INFO("wall cell: [interface] wall_cell = %d - %s", on ? 1 : 0,
             on ? "a red cell under the mouse where the character cannot walk" : "none there, as the game");
}

bool cancelGameAim(const char* why) {
    constexpr uint32_t kModeMsgSlot = 0x14, kModeMsg = 0x5707D0, kEndWait = 0x4E;
    using ModeMsgFn = int(__attribute__((thiscall)) *)(uint32_t mode, int msg, int a, int b, int c);
    uint32_t skill = 0, vtable = 0, fn = 0;
    const uint32_t mode = gameWaiting(skill);
    if (!mode || !readGame(mode, &vtable, 4) || !readGame(vtable + kModeMsgSlot, &fn, 4) || fn != kModeMsg)
        return false;
    reinterpret_cast<ModeMsgFn>(uintptr_t(fn))(mode, kEndWait, 0, 0, 0);
    State& s = state();
    if (s.cancelsTold++ < 20)
        LOG_INFO("skill cells: the game's own wait for skill %u's target ended (its message 0x4e) - %s", skill, why);
    return true;
}

void newFrame() { state().drawn = false; }

void draw(FrameRecord& record, int width, int height) {
    State& s = state();
    if (s.drawn || width <= 0 || height <= 0) return;
    s.drawn = true;
    uint32_t target = 0, next = 0, mate = 0;
    int toX = 0, toY = 0;
    const bool padNow = uapad::runtime::look().shown;
    // 3.0.11-beta.88: the stick without the mouse; 3.0.18-beta.207: or the arrows
    const bool walking = (padNow || keywalk::walking()) && uapad::runtime::walkTarget(toX, toY);
    Walk& w = s.walk;  // 3.0.11-beta.103: faded in while it walks, out after
    float wayEast = 0, wayNorth = 0;
    bool cut = false;
    int lead = 0;
    if (walking) uapad::runtime::walkWay(wayEast, wayNorth, cut, lead);
    const double now = clockMs();
    const float dt = w.lastMs > 0 ? float(std::min(now - w.lastMs, 100.0)) : 0.0f;
    w.lastMs = now;
    w.alpha = walking ? std::min(1.0f, w.alpha + dt / kFadeInMs) : std::max(0.0f, w.alpha - dt / kFadeOutMs);
    if (!walking && w.alpha <= 0 && w.has) {
        w.has = false;
        w.glide = groundway::WalkGlide{};
        tellWalk(w);
    }
    // 3.0.19-beta.16 (R-M2CRPG: from the eyes the arrow lay right under them, a big white one over the view): not in
    // the 3D view
    const bool arrowShown = w.look != WalkLook::Off && (walking || w.has) && !view3dwin::active();
    if (padNow && s.ring != TargetRing::Off) {
        target = uapad::runtime::target();
        next = uapad::runtime::preview();
        mate = uapad::runtime::choosing();
    }
    // 3.0.27-beta.11 (RO Classic+ idea 10): the friend the walk mode's G chose - the green notched ring
    if (!mate && s.ring != TargetRing::Off) mate = uapad::runtime::friendTarget();
    const bool mouse = !target && s.ring == TargetRing::Always;
    if (mouse) target = targetpanel::fighting();  // 3.0.11-beta.99: the card on or not
    const double nowFlash = clockMs();  // 3.0.11-beta.142: a ground skill's cells after its cast
    s.flashes.erase(std::remove_if(s.flashes.begin(), s.flashes.end(),
                                   [&](const Flash& f) { return nowFlash - f.atMs > kFlashMs; }),
                    s.flashes.end());
    // 3.0.11-beta.144: the game waiting for a ground skill's place - its cells on the cell under the mouse
    uint16_t aimSkill = 0;
    int aimLv = 0, aimX = 0, aimY = 0;
    // 3.0.11-beta.145: the pad's aim first (a ground skill's button held), the game's with the mouse after
    const bool padAim = s.cellsOn && uapad::runtime::aimCells(aimSkill, aimLv, aimX, aimY);
    // 3.0.11-beta.146: the mouse's only while the pad is not the one played with (its cursor hidden then)
    const bool aiming = padAim || (s.cellsOn && !padNow && gameAims(aimSkill, aimLv) && lastPick(aimX, aimY));
    if (aiming && aimSkill != s.aimTold && s.aimsTold < 20) {
        ++s.aimsTold;
        LOG_INFO("skill cells: %s skill %u lv %d - its cells at %d, %d", padAim ? "the pad aims" : "the game waits for",
                 unsigned(aimSkill), aimLv, aimX, aimY);
    }
    s.aimTold = aiming ? aimSkill : 0;
    // 3.0.16-beta.7: the cell under the mouse - where the game would draw its own (its flag 0), the pick's cell (the
    // game's own 0x76E778 / 0x76E77C without the pick's hook)
    int cellX = 0, cellY = 0;
    bool mouseCellShown = false;
    if (s.mouseCellOn && !padNow && !aiming) {
        constexpr uint32_t kCellX = 0x76E778, kCellY = 0x76E77C, kCellFlag = 0x76E780, kCellColour = 0x76E784;
        uint32_t flag = 1, gx = 0, gy = 0, colour = 0;
        if (readGame(kCellFlag, &flag, 4) && flag == 0 && readGame(kCellX, &gx, 4) && readGame(kCellY, &gy, 4)) {
            readGame(kCellColour, &colour, 4);
            int px = 0, py = 0;
            const bool picked = lastPick(px, py);
            cellX = picked ? px : int(gx);
            cellY = picked ? py : int(gy);
            mouseCellShown = true;
            bool seen = false;  // the game's colours of the cell, the first four told
            for (uint32_t& c : s.coloursSeen)
                if (c == colour || (!c && !seen)) {
                    if (!c && s.mouseTold < 12) {
                        c = colour;
                        ++s.mouseTold;
                        LOG_INFO("mouse cell: at %d, %d (the game's %u, %u%s) - the game's colour 0x%08X", cellX,
                                 cellY, gx, gy, picked ? ", the pick's" : "", colour);
                    }
                    seen = true;
                    break;
                }
        }
    }
    // 3.0.25-beta.3: the cell under the mouse where a click would walk - red when the character cannot walk there (the
    // .gat's type, looked at with the heights below)
    int wallX = 0, wallY = 0;
    const bool wallAsked = s.wallCellOn && !padNow && !aiming && lastPick(wallX, wallY) && clickWouldWalk();
    // 3.0.16-beta.21: the own walls', Pneuma's, Sanctuary's and traps' time rings
    std::vector<groundtimers::Ring> timeRings;
    if (s.timersOn) timeRings = groundunitswin::rings();
    const std::vector<partymarks::Shown> partyMarks = partymarkswin::here();  // 3.0.27-beta.10 (#292)
    // 3.0.27-beta.11 (RO Classic+ idea 20): the server's cell, when the screen's character stands away from it
    int spotX = 0, spotY = 0;
    bool spotShown = false;
    if (s.spotOn) {
        int sx = 0, sy = 0, sw = 0, sh = 0;
        bool walking = false;
        unsigned cellMs = 0;
        if (readPlayerCell(sx, sy, sw, sh) && uapad::runtime::serverSelf(spotX, spotY, walking, cellMs)) {
            spotShown = s.spot.frame(sx, sy, spotX, spotY, walking, cellMs, GetTickCount64());
            int cells = 0;
            uint64_t ms = 0;
            if (s.spot.tell(cells, ms) && s.spotTold < 20) {
                ++s.spotTold;
                LOG_INFO("server position: the character stands at %d, %d, the server has it at %d, %d - up to %d "
                         "cells apart for %llu ms",
                         sx, sy, spotX, spotY, cells, static_cast<unsigned long long>(ms));
            }
        }
    }
    if (!target && !next && !mate && !arrowShown && s.flashes.empty() && !aiming && !mouseCellShown &&
        timeRings.empty() && !wallAsked && partyMarks.empty() && !spotShown)
        return;
    float view[12];
    if (!readGameCamera(view)) return;
    const camera::Projection p = camera::projectionFor(width, height);
    s.verts.clear();
    s.flat.clear();
    float me[3];
    int mapW = 0, mapH = 0, cellSize = 0;
    if (arrowShown && readPlayerWorld(me, mapW, mapH, cellSize)) {  // 3.0.11-beta.88: the way the stick walks
        const float cs = float(cellSize), y = me[1] - kLift;
        if (walking) {  // 3.0.11-beta.104: along the march's way, gliding with the feet (not to the asked cell)
            float cx = 0, cz = 0;
            groundway::cellToWorld(toX, toY, mapW, mapH, cellSize, cx, cz);
            groundway::WalkAim aim;
            aim.x0 = me[0];
            aim.z0 = me[2];
            aim.wayX = wayEast;
            aim.wayZ = wayNorth;
            aim.cellX = cx;
            aim.cellZ = cz;
            aim.cut = cut;
            aim.lead = float(lead) * cs;
            groundway::glide(w.glide, aim, dt);
            w.cut = cut;
            w.has = true;
            w.phase = float(std::fmod(now / kRunMs, 1.0));
            measure(w, me, cs);
        }
        float sign = 0;  // 3.0.11-beta.102: on the ground's heights, the flat arrow without them
        const groundway::Heights* heights = heightsHere(s, me, mapW, mapH, cellSize, sign);
        groundway::WalkArrow arrow;
        arrow.x0 = me[0];
        arrow.z0 = me[2];
        arrow.wayX = std::cos(w.glide.angle);
        arrow.wayZ = std::sin(w.glide.angle);
        arrow.len = w.glide.len;
        arrow.blocked = w.cut;
        arrow.phase = w.phase;
        arrow.alpha = w.alpha;
        arrow.mark = w.mark;
        std::vector<groundway::Tri> tris;
        if (heights) tris = groundway::walkShape(w.look, arrow, *heights, cellSize, sign, kLift);
        const float len = w.glide.len, tx = me[0] + arrow.wayX * len, tz = me[2] + arrow.wayZ * len;
        if (!tris.empty()) {
            groundway::placeTris(tris, view, p, kBias, s.verts);
        } else if (!heights && walking && len > 3.0f) {
            const float x0 = me[0] + arrow.wayX * 2.2f, z0 = me[2] + arrow.wayZ * 2.2f;
            groundway::arrow(x0, z0, tx, tz, y, kArrowWidth + 0.8f, kArrowHead + 0.6f, kArrowHeadWidth + 0.8f, view, p,
                             kArrowShade, kBias, s.verts);
            groundway::arrow(x0, z0, tx, tz, y, kArrowWidth, kArrowHead, kArrowHeadWidth, view, p, kArrowWhite,
                             kBias + 0.2f, s.verts);
            if (w.mark) groundway::ring(tx, y, tz, 1.4f, 0.45f, 20, false, view, p, kArrowGold, kBias + 0.2f, s.verts);
        }
        if (!s.arrowTold && walking) {
            s.arrowTold = true;
            LOG_INFO("walk arrow: from the world's %.1f, %.1f along %.2f, %.2f, %d cells ahead (the cell %d, %d asked)",
                     me[0], me[2], wayEast, wayNorth, lead, toX, toY);
        }
        if (!w.told && !tris.empty() && w.alpha >= 1.0f) {
            w.told = true;
            LOG_INFO("walk arrow: %s - %zu triangles on the ground, the way %.0f deg from east%s%s",
                     walkLookToken(w.look), tris.size(), double(w.glide.angle) * 57.29578,
                     w.mark ? "" : ", no mark at its end", w.cut ? ", a wall past its end" : "");
        }
    }
    float feet[3];
    int fw = 0, fh = 0, fcs = 0;
    if ((!s.flashes.empty() || aiming || mouseCellShown || !timeRings.empty() || wallAsked || !partyMarks.empty() ||
         spotShown) &&
        readPlayerWorld(feet, fw, fh, fcs)) {  // .142: heights
        float sign = 0;
        const groundway::Heights* heights = heightsHere(s, feet, fw, fh, fcs, sign);
        if (heights && mouseCellShown)  // 3.0.16-beta.7: a soft light square, a thin edge
            groundway::placeTris(groundway::cellsShape({{cellX, cellY}}, kMouseFill, kMouseLine, 1.0f, *heights, fcs,
                                                       sign, kLift),
                                 view, p, kBias, s.verts);
        if (heights && wallAsked && !heights->walkable(wallX, wallY)) {  // 3.0.25-beta.3: a soft red square
            const size_t before = s.verts.size();
            groundway::placeTris(groundway::cellsShape({{wallX, wallY}}, kWallFill, kWallLine, 1.0f, *heights, fcs,
                                                       sign, kLift),
                                 view, p, kBias, s.verts);
            if (s.wallTold < 8 && s.verts.size() > before) {
                ++s.wallTold;
                LOG_INFO("wall cell: %d, %d - the character cannot walk there (the .gat's type %u): red", wallX, wallY,
                         unsigned(heights->types[size_t(wallY) * size_t(heights->w) + size_t(wallX)]));
            }
        }
        int px = 0, py = 0, pw = 0, ph = 0;
        if (heights && aiming && readPlayerCell(px, py, pw, ph)) {  // 3.0.11-beta.144: the mouse's aim, whole
            std::vector<std::pair<int, int>> cells;
            for (const skillarea::Cell& c :
                 skillarea::cells(aimSkill, aimLv, skillarea::Cell{px, py}, skillarea::Cell{aimX, aimY}))
                cells.emplace_back(c.x, c.y);
            uint32_t fill = 0, line = 0;
            colours(aimSkill, fill, line);
            groundway::placeTris(groundway::cellsShape(cells, fill, line, 0.85f, *heights, fcs, sign, kLift), view, p,
                                 kBias, s.verts);
        }
        if (heights && fcs > 0) {  // 3.0.16-beta.21: each one's time as a ring running down from the north
            const uint64_t nowTicks = GetTickCount64();
            for (const groundtimers::Ring& r : timeRings) {
                float hgt = 0;
                if (!heights->at(r.x, r.y, hgt)) continue;
                const float cs = float(fcs), wx = (r.x - float(fw / 2)) * cs, wz = (r.y - float(fh / 2)) * cs;
                const float y = sign * hgt - kLift, radius = r.radius * cs;
                uint32_t fill = 0, line = 0;
                colours(r.skill, fill, line);
                const float left = r.left(nowTicks);
                const uint64_t msLeft = r.endMs > nowTicks ? r.endMs - nowTicks : 0;
                // the last 3 s: it pulses
                const float pulse = msLeft < 3000 ? 0.55f + 0.45f * std::cos(float(msLeft) * 0.0105f) : 1.0f;
                const uint32_t rgb = line & 0x00FFFFFFu;
                groundway::ring(wx, y, wz, radius, kEdge, kSides, false, view, p, 0x50000000u, kBias, s.verts);
                groundway::ring(wx, y, wz, radius, kTimerWidth, kSides, false, view, p, 0x38000000u | rgb,
                                kBias + 0.1f, s.verts);
                const uint32_t bright = uint32_t(float(0xE6) * pulse) << 24 | rgb;
                groundway::arc(wx, y, wz, radius, kTimerWidth, kSides, left, 1.5707963f, view, p, bright,
                               kBias + 0.2f, s.verts);
            }
        }
        if (heights && fcs > 0)  // 3.0.27-beta.10 (#292): the party's marks - a ring, its first 0.7 s a ring going out
            for (const partymarks::Shown& pm : partyMarks) {
                float hgt = 0;
                const float mx = float(pm.mark.x) + 0.5f, my = float(pm.mark.y) + 0.5f;  // the cell's middle
                if (!heights->at(mx, my, hgt)) continue;
                const float cs = float(fcs), wx = (mx - float(fw / 2)) * cs, wz = (my - float(fh / 2)) * cs;
                const float y = sign * hgt - kLift;
                const float fade = pm.age > 0.8f ? (1.0f - pm.age) / 0.2f : 1.0f;
                const uint32_t rgb = partymarkswin::rgbOf(pm.mark.kind);
                groundway::ring(wx, y, wz, 1.1f * cs, kEdge, kSides, false, view, p, uint32_t(80.0f * fade) << 24,
                                kBias, s.verts);
                groundway::ring(wx, y, wz, 1.1f * cs, kTimerWidth, kSides, false, view, p,
                                (uint32_t(230.0f * fade) << 24) | rgb, kBias + 0.2f, s.verts);
                const float ping = pm.age * float(partymarks::kShowMs) / 700.0f;
                if (ping < 1.0f)
                    groundway::ring(wx, y, wz, (0.6f + 2.4f * ping) * cs, kTimerWidth, kSides, false, view, p,
                                    (uint32_t(192.0f * (1.0f - ping)) << 24) | rgb, kBias + 0.3f, s.verts);
            }
        if (heights && fcs > 0 && spotShown) {  // 3.0.27-beta.11 (idea 20): a soft cell and a dashed ring there
            float hgt = 0;
            const float mx = float(spotX) + 0.5f, my = float(spotY) + 0.5f;  // the cell's middle
            if (heights->at(mx, my, hgt)) {
                const float cs = float(fcs), wx = (mx - float(fw / 2)) * cs, wz = (my - float(fh / 2)) * cs;
                const float y = sign * hgt - kLift;
                groundway::placeTris(groundway::cellsShape({{spotX, spotY}}, kSpotFill, kSpotLine, 1.0f, *heights, fcs,
                                                           sign, kLift),
                                     view, p, kBias, s.verts);
                groundway::ring(wx, y, wz, 0.95f * cs, kEdge, kSides, true, view, p, 0x50000000u, kBias, s.verts);
                groundway::ring(wx, y, wz, 0.95f * cs, kTimerWidth, kSides, true, view, p, kSpotRing, kBias + 0.2f,
                                s.verts);
            }
        }
        if (heights)
            for (const Flash& f : s.flashes) {
                const double age = nowFlash - f.atMs;
                const float a =
                    age < kFlashHoldMs ? 1.0f : float(1.0 - (age - kFlashHoldMs) / (kFlashMs - kFlashHoldMs));
                groundway::placeTris(groundway::cellsShape(f.cells, f.fill, f.line, a, *heights, fcs, sign, kLift),
                                     view, p, kBias, s.verts);
            }
    }
    float at[3] = {0, 0, 0};
    const auto ringAt = [&](uint32_t id, uint32_t argb, bool dashed, bool notched) {
        if (!id || !readActorWorld(id, at)) return false;
        const float y = at[1] - kLift;  // up along -y
        groundway::ring(at[0], y, at[2], kRadius, kEdge, kSides, dashed, view, p, kShade, kBias, s.verts);
        groundway::ring(at[0], y, at[2], kRadius, kWidth, kSides, dashed, view, p, argb, kBias + 0.2f, s.verts);
        if (notched) groundway::notches(at[0], y, at[2], kRadius, kWidth, view, p, argb, kBias + 0.2f, s.verts);
        return true;
    };
    // 3.0.24-beta.120 (the owner on .116's game ring cursor drawn over the sprite: «кружек под мобом смотрится
    // плохо»): the 3D view's locked monster - a red ring on the ground as the pad's target's, against the world's
    // depth, at its fan's place in a pile; the pad's gold one not under it too
    const uint32_t lock = view3dwin::lockedNow();
    if (lock && readActorWorld(lock, at)) {
        float dx = 0, dz = 0;
        view3dwin::fanOffset(lock, dx, dz);
        const float y = at[1] - kLift;
        groundway::ring(at[0] + dx, y, at[2] + dz, kRadius, kEdge, kSides, false, view, p, kShade, kBias, s.verts);
        groundway::ring(at[0] + dx, y, at[2] + dz, kRadius, kWidth, kSides, false, view, p, kLockRed, kBias + 0.2f,
                        s.verts);
        // 3.0.24-beta.121 (the owner: «там теперь красная стрелка вниз, она огромная» - the game's gem doubled): a
        // small red chevron over its head, as the pad's target's gold one
        float lockBox[4];
        if (readActorBox(lock, lockBox)) {
            const float cw = std::max(12.0f, float(height) * 0.016f), ch = cw * 0.7f;
            float tip = lockBox[1] - cw * 0.3f, bar = 0;
            if (mobhpwin::targetBarTop(lock, lockBox, height, bar)) tip = std::min(tip, bar - 3);
            const float mid = (lockBox[0] + lockBox[2]) / 2;
            groundway::chevron(mid, tip + 2, cw + 6, ch + 4, 0x90000000u, s.flat);
            groundway::chevron(mid, tip, cw, ch, kLockRed, s.flat);
        }
    }
    const bool ringed = target != lock && ringAt(target, kGold, false, false);
    const float where[3] = {at[0], at[1], at[2]};
    ringAt(next, kWhite, true, false);
    ringAt(mate, kGreen, false, true);
    float box[4];
    const bool boxed = ringed && readActorBox(target, box);
    if (boxed) {  // the chevron over its head: the dark under, the gold over
        const float w = std::max(12.0f, float(height) * 0.016f), h = w * 0.7f;
        float tip = box[1] - w * 0.3f, bar = 0;
        if (mobhpwin::targetBarTop(target, box, height, bar)) tip = std::min(tip, bar - 3);  // 3.0.11-beta.95: over it
        const float cx = (box[0] + box[2]) / 2;
        groundway::chevron(cx, tip + 2, w + 6, h + 4, 0x90000000u, s.flat);
        groundway::chevron(cx, tip, w, h, kGold, s.flat);
    }
    put(record, s.verts, true);
    put(record, s.flat, false);
    if (target && target != s.told && s.tells < 30) {
        s.told = target;
        ++s.tells;
        if (ringed)
            LOG_INFO("target ring: under %u (%s) at the world's %.1f, %.1f, %.1f%s", target,
                     mouse ? "the mouse's fight" : "the pad's target", where[0], where[1], where[2],
                     boxed ? ", the chevron over its sprite" : ", its sprite's box not found");
        else
            LOG_INFO("target ring: %u not found among the game's actors", target);
    }
}

}  // namespace uagfx::win::groundmarks
