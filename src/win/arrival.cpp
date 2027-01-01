#include "win/arrival.hpp"

#include <windows.h>

#include <cmath>
#include <cstring>
#include <utility>

#include "core/ai/texture_cache.hpp"
#include "core/arrival.hpp"
#include "core/bytes.hpp"
#include "core/view3d.hpp"
#include "core/walk_path.hpp"
#include "pad/core/logic/stick_walk.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/game_mode.hpp"
#include "win/log.hpp"
#include "win/map_start.hpp"
#include "win/reference_load.hpp"

namespace uagfx::win::arrivalwin {
namespace {

// uaRO.exe: the way its character is made by on every map and every move within one (FUN_005b71a0 at kReads: its turn
// = the way * 45 + 180), the server's 0-7; written by the login's 0x0073 alone (FUN_0062db80)
constexpr uint32_t kWay = 0x771928, kReads = 0x5B722B;
constexpr uint8_t kReadsCode[] = {0xA1, 0x28, 0x19, 0x77, 0x00, 0x8D, 0x44, 0x80, 0x14};
// It walks on while the left button is held, each 0.6 s to the cell under the cursor (FUN_005664d0), as long as the
// mode's kHeldWalks is 1 - which a map begins with (FUN_0055a5b0) and letting go sets again. kLastWalk: the mode's
// too, when it asked last; kLeft: its mouse's left button's state, 2 held (kSwapped: the next one is the left)
constexpr uint32_t kHeldWalks = 0xF0, kLastWalk = 0xD0, kLeft = 0x6EE718, kSwapped = 0x6EE72C;
constexpr uint32_t kOwnAccount = 0x771F7C;
constexpr int kTurnMsg = 0x98;             // the mode's message /bangbang tells the server the way by
constexpr ULONGLONG kTellAfterMs = 300;    // standing there so long
constexpr ULONGLONG kLookWithinMs = 200;   // the camera built there by then (no walk waits for it longer)
constexpr ULONGLONG kSeenWithinMs = 1000;  // the character's box on the screen known by then
constexpr int kMapAt = 2, kCellAt = 18, kMapSize = 16;  // 0x0091, 0x0092: «prontera.gat», x, y

struct State {
    bool on = false;
    bool look = false, tell = false;  // the last portal's way out - still to be given to the camera, to the server
    arrival::Way way;
    bool within = false;  // within one map: no start of a map follows
    unsigned starts = 0;  // the maps' starts as it came
    int x = 0, y = 0;     // where one comes out
    int put = -1;         // ours at kWay; -1: the login's stands there
    uint32_t own = 0;     // the login's
    arrival::Held keys, mouse;
    int told = 0, notByPortal = 0, stopsTold = 0;
    bool stopping = false, mouseTold = false;  // the log told of the keys', of the button's
    bool mouseStopped = false;  // kHeldWalks is 0 by us
};
State g;

bool knownHere() {
    static const bool known = [] {
        uint8_t have[sizeof kReadsCode] = {};
        const bool same = readGame(kReads, have, sizeof have) && std::memcmp(have, kReadsCode, sizeof have) == 0;
        if (!same) LOG_INFO("portals: the character's start is not where this build has it - turned as the game does");
        return same;
    }();
    return known;
}

bool there() { return !mapStarting() && (g.within || mapStarts() != g.starts); }

bool leftHeld() { return read32(kLeft + (read32(kSwapped) ? 4 : 0)) == 2; }

void walksOn(uint32_t mode, bool on) {
    write32(mode + kHeldWalks, on ? 1 : 0);
    g.mouseStopped = !on;
}

void tellStop(const char* what) {
    if (g.stopsTold++ < 10)
        LOG_INFO("portals: the walk held through the portal (%s) leads back into it - left out till let go", what);
}

// The way from the character to the cell under the cursor, by where both are on the screen; false: not drawn yet
bool wayOfCursor(uapad::stickwalk::Way& way) {
    float box[4] = {}, view[12] = {};
    int cx = 0, cy = 0;
    if (!readActorBox(read32(kOwnAccount), box) || !readGameCursor(cx, cy) || !readGameCamera(view)) return false;
    const double len = std::hypot(double(view[2]), double(view[8]));
    if (!(len > 1e-3)) return false;
    way = uapad::stickwalk::wayOf(cx - (box[0] + box[2]) / 2.0, box[3] - cy,
                                  std::make_pair(view[2] / len, view[8] / len));
    return true;
}

void holdMouse() {
    if (!g.mouse.watching() || !there()) return;
    const uint32_t mode = gamemode::now();
    if (!mode) return;
    const bool held = leftHeld();
    uapad::stickwalk::Way way;
    if (held && !wayOfCursor(way)) {
        if (GetTickCount64() - arrivedAt() < kSeenWithinMs) return;
        g.mouse.forget();
        if (g.mouseStopped) walksOn(mode, true);
        return;
    }
    int x = g.x, y = g.y, w = 0, h = 0;
    readPlayerCell(x, y, w, h);
    const bool stop = g.mouse.stops(held, way.east, way.north, x, y);
    if (stop != g.mouseStopped) walksOn(mode, !stop);
    if (stop && !g.mouseTold) tellStop("the left button");
    g.mouseTold = stop;
}

// The way out of the portal this move came by; none: a command, a wing, no reference, the setting off
arrival::Way wayOf(const arrival::Trip& trip) {
    const auto index = g.on ? reference::index() : nullptr;
    if (!index || trip.from.empty()) return {};
    const auto from = index->maps.find(trip.from), to = index->maps.find(trip.to);
    if (from == index->maps.end() || to == index->maps.end()) return {};
    const refindex::Move* portal = arrival::portalAt(trip, from->second.moves, to->second.moves);
    if (!portal) {
        if (g.notByPortal++ < 6)
            LOG_INFO("portals: %s -> %s %d,%d - by no portal the reference knows, or none near: turned as the game "
                     "does", trip.from.c_str(), trip.to.c_str(), trip.x, trip.y);
        return {};
    }
    walkpath::Cells cells;
    if (index->walk)
        if (const auto it = index->walk->find(trip.to); it != index->walk->end()) cells = walkpath::cellsOf(it->second);
    const arrival::Way way =
        arrival::wayOut(trip, *portal, [&](int x, int y) { return cells.w == 0 || cells.at(x, y); });
    g.keys.came(trip, *portal);
    g.mouse.came(trip, *portal);
    if (g.told++ < 40)
        LOG_INFO("portals: %s -> %s %d,%d - the way back at %d,%d (to %s): the character's back to it, %.0f degrees "
                 "from north", trip.from.c_str(), trip.to.c_str(), trip.x, trip.y, portal->x, portal->y,
                 portal->to.c_str(), double(arrival::lookOf(way)));
    return way;
}

}  // namespace

void set(bool on) { g.on = on; }

void packet(uint16_t id, const uint8_t* packet) {
    if (id != 0x0091 && id != 0x0092) return;
    g.look = g.tell = g.stopping = g.mouseStopped = g.mouseTold = false;
    g.keys.forget();
    g.mouse.forget();
    if (!knownHere()) return;
    const uint32_t standing = read32(kWay);
    if (g.put < 0 || standing != uint32_t(g.put)) g.own = standing;  // the login's, or a new login's since
    char name[kMapSize + 1] = {};
    std::memcpy(name, packet + kMapAt, kMapSize);
    const arrival::Trip trip{readGameMap(), ai::mapName(name, kMapSize), int(int16_t(bytes::rd16(packet + kCellAt))),
                             int(int16_t(bytes::rd16(packet + kCellAt + 2)))};
    g.way = wayOf(trip);
    g.put = g.way.known() ? view3d::serverDir(arrival::facingOf(g.way)) : -1;
    const uint32_t wanted = g.put >= 0 ? uint32_t(g.put) : g.own;
    if (wanted != standing) write32(kWay, wanted);
    if (g.put < 0) return;
    g.look = g.tell = true;
    g.within = trip.from == trip.to;
    if (const uint32_t mode = (g.within && leftHeld()) ? gamemode::standing() : 0)
        write32(mode + kLastWalk, GetTickCount());  // no step before frame() has looked where it leads
    g.starts = mapStarts();
    g.x = trip.x;
    g.y = trip.y;
}

bool takeLook(float& yaw) {
    if (!g.look || !there()) return false;
    g.look = false;
    yaw = arrival::lookOf(g.way);
    return true;
}

void mapStarted(uint32_t mode) {
    if (g.mouse.watching() && leftHeld()) walksOn(mode, false);  // till frame() has looked where it leads
}

void frame() {
    holdMouse();
    if (!g.tell || !there() || !inGameWorld()) return;
    int x = 0, y = 0, w = 0, h = 0;
    float facing = 0.0f;
    if (!readPlayerCell(x, y, w, h) || !readPlayerFacing(facing)) return;  // not made yet
    if (x == g.x && y == g.y && view3d::serverDir(facing) == g.put && GetTickCount64() - arrivedAt() < kTellAfterMs)
        return;
    g.tell = false;
    if (x != g.x || y != g.y || view3d::serverDir(facing) != g.put) return;  // on its way already: its steps tell it
    gamemode::tell(kTurnMsg, g.put);
}

bool watching() { return g.keys.watching(); }

bool stops(bool pushed, double east, double north) {
    if (!g.keys.watching()) return false;
    if (mapStarting()) return pushed;  // the server hears nobody yet
    if (!there()) return false;
    if (g.look && pushed && GetTickCount64() - arrivedAt() < kLookWithinMs) return true;  // the old map's look still
    int x = g.x, y = g.y, w = 0, h = 0;
    readPlayerCell(x, y, w, h);  // not made yet: where it comes out
    const bool stop = g.keys.stops(pushed, east, north, x, y);
    if (stop && !g.stopping) tellStop("the keys or the stick");
    g.stopping = stop;
    return stop;
}

}  // namespace uagfx::win::arrivalwin
