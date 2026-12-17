#include "win/edge_walk.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/edge_walk.hpp"
#include "core/reference_index.hpp"
#include "core/settings/strings.hpp"
#include "core/walk_grid.hpp"
#include "core/walk_path.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/log.hpp"
#include "win/pick_hook.hpp"
#include "win/real_ddraw.hpp"
#include "win/reference_load.hpp"
#include "win/uaui.hpp"
#include "win/world_mouse.hpp"
#include "pad/win/runtime.hpp"

namespace uagfx::win::edgewalkwin {
namespace {

constexpr uint32_t kWindowMgr = 0x727ED8, kPush = 0x4DB310;  // the chat's line (win/console_hint.cpp)
constexpr int kLineColour = 0xFFD8A0;                         // a light blue (BGR)
constexpr uint32_t kGroundHeight = 0x42A8C0;  // thiscall (ground, x, z): its height there, y down (win/view3d.cpp)
constexpr ULONGLONG kTickMs = 200;           // the walk looked at this often
constexpr ULONGLONG kSettleMs = 1500;        // the next map's world taken as settled this long after its name came
constexpr ULONGLONG kAcrossMs = 15000;       // the next map's character not known this long: given up
constexpr ULONGLONG kOverWarpMs = 5000;      // on the warp's cell this long with no new map: given up
constexpr ULONGLONG kNoExitEvery = 3000;     // «no exit there» told at most this often
constexpr int kSpotReach = 15;               // the spot on the next map: the walked cell nearest it this near
using PushFn = int(__attribute__((thiscall)) *)(uint32_t manager, int msg, const char* text, int colour, int more);
using HeightFn = float(__attribute__((thiscall)) *)(uint32_t ground, float x, float z);

enum class Stage : uint8_t { Off, ToExit, Across, OnNext };
const char* const kStages[] = {"off", "to the exit", "over the warp", "on the next map"};
const char* const kSides[] = {"no", "west", "east", "south", "north"};

struct State {
    bool on = false, landing = true;
    unsigned codePage = 1251;
    Stage stage = Stage::Off;
    std::string map, next;                       // where it walks now; to the exit: the warp's map
    walkpath::Cell goal{-1, -1}, after{-1, -1};  // the cell walked to; to the exit: the spot on the next map
    walkpath::Cells cells;                       // the map's walked cells (none known: straight on)
    walkpath::Field field;
    walkpath::Cell asked{-1, -1};
    ULONGLONG askedAt = 0, tickAt = 0, stageAt = 0, noExitAt = 0, onWarpSince = 0;
    edgewalk::Progress progress;
    int told = 0, asks = 0;
};
State g;

void say(settings::Text t, const std::vector<std::string>& args = {}) {
    const std::string line = settings::fmt(settings::tr(language(), t), args);
    const std::string text = narrowed(widened(line, CP_UTF8), g.codePage);
    reinterpret_cast<PushFn>(uintptr_t(kPush))(kWindowMgr, 1, text.c_str(), kLineColour, 0);
}

// The map's walk grid of the reference (uaro-graphics\walkable.bin); none: not known
const walkgrid::Grid* gridOf(const refindex::Index* index, const std::string& map) {
    if (!index || !index->walk) return nullptr;
    const auto it = index->walk->find(map);
    return it == index->walk->end() ? nullptr : &it->second;
}

void stop(const char* why) {
    if (g.stage == Stage::Off) return;
    LOG_INFO("edge walk: ended %s on %s, its goal (%d, %d) - %s; %d walk asks", kStages[int(g.stage)], g.map.c_str(),
             g.goal.first, g.goal.second, why, g.asks);
    g.stage = Stage::Off;
    g.cells = {};
    g.field = {};
}

// Walking to `goal` on `map` from now on: its cells and their distances to it
void aim(const std::string& map, walkpath::Cell goal, Stage stage) {
    const std::shared_ptr<const refindex::Index> index = reference::index();
    const walkgrid::Grid* grid = gridOf(index.get(), map);
    g.cells = grid ? walkpath::cellsOf(*grid) : walkpath::Cells{};
    g.field = g.cells.w > 0 ? walkpath::fieldTo(g.cells, goal) : walkpath::Field{};
    g.map = map;
    g.goal = goal;
    g.stage = stage;
    g.asked = {-1, -1};
    g.askedAt = 0;
    g.stageAt = GetTickCount64();
    g.onWarpSince = 0;
    g.progress = {};
}

// The cell past the map's edge the click points at: the ray cut at the ground's height by the eye (the map's cell
// nearest it), then again at the map's edge's by the cut
bool clickedPast(const PickMiss& m, int& x, int& y) {
    if (!std::isfinite(m.ray[0]) || !std::isfinite(m.ray[2]) || !(m.size > 0.0f)) return false;
    const auto height = [&m](float wx, float wz) {
        return reinterpret_cast<HeightFn>(uintptr_t(kGroundHeight))(m.ground, wx, wz);
    };
    const double ex = std::clamp(std::floor(double(m.ray[0]) / m.size + double(m.w / 2)), -1e6, 1e6);
    const double ez = std::clamp(std::floor(double(m.ray[2]) / m.size + double(m.h / 2)), -1e6, 1e6);
    float wx = 0.0f, wz = 0.0f;
    edgewalk::placeOf(m.w, m.h, m.size, int(ex), int(ez), wx, wz);
    if (!edgewalk::pastEdge(m.ray, m.w, m.h, m.size, height(wx, wz), x, y)) return false;
    edgewalk::placeOf(m.w, m.h, m.size, x, y, wx, wz);
    int x2 = 0, y2 = 0;
    if (edgewalk::pastEdge(m.ray, m.w, m.h, m.size, height(wx, wz), x2, y2)) x = x2, y = y2;
    return true;
}

// 3.0.27-beta.17 (the owner's check on gef_fild07 17.12: Geffen the ring draws past the exit stands on the field's
// own cells - its painted copy - and the game's pick finds one there): a click on a cell of the map's own deep in the
// walls (core edgewalk::deepInWall) - the land past the walked cells; the map's cells across and down
bool onLandPast(int x, int y, int& w, int& h) {
    const std::string map = readGameMap();
    const std::shared_ptr<const refindex::Index> index = reference::index();
    const walkgrid::Grid* grid = map.empty() ? nullptr : gridOf(index.get(), map);
    if (!grid || grid->w <= 0 || grid->h <= 0) return false;
    w = grid->w, h = grid->h;
    return edgewalk::deepInWall(x, y, [grid](int cx, int cy) { return grid->at(cx, cy) != walkgrid::kWall; });
}

// The walk begun by a click at the cell (x, y) of a map w x h - past its edge, or (`ours`) on the land past its walked
// cells by an exit
void start(int w, int h, int x, int y, bool ours) {
    const std::string map = readGameMap();
    const std::shared_ptr<const refindex::Index> index = reference::index();
    if (map.empty() || !index) {
        if (g.told++ < 20) LOG_INFO("edge walk: a click past the edge - %s", index ? "no map" : "no reference yet");
        return;
    }
    const auto hints = index->maps.find(map);
    const walkgrid::Grid* grid = gridOf(index.get(), map);
    int px = -1, py = -1;
    bool walking = false;
    unsigned cellMs = 0;
    const bool self = uapad::runtime::serverSelf(px, py, walking, cellMs);
    // the character's part of the map: its warps alone (another floor's, another room's are not walked to)
    const uint8_t part = grid && self ? walkgrid::partOf(*grid, px, py) : walkgrid::kWall;
    std::function<bool(int, int)> reachable;
    if (part != walkgrid::kWall)
        reachable = [grid, part](int wx, int wy) { return walkgrid::partOf(*grid, wx, wy) == part; };
    // the next maps' sizes: a warp's landing by the facing edge (a dungeon's door by the edge is no way across it)
    const edgewalk::SizeOf sizeOf = [&index](const std::string& next, int& tw, int& th) {
        const walkgrid::Grid* g = gridOf(index.get(), next);
        if (!g) return false;
        tw = g->w, th = g->h;
        return true;
    };
    const std::optional<edgewalk::Exit> exit =
        hints == index->maps.end() ? std::nullopt
        : ours ? edgewalk::exitBeyond(hints->second.warps, map, w, h, x, y, reachable, sizeOf)
               : edgewalk::exitToward(hints->second.warps, map, w, h, x, y, reachable, sizeOf);
    const edgewalk::Side side = exit ? exit->side : edgewalk::sideOf(x, y, w, h);
    if (!exit && ours) {  // the game's own click on its cell: its own walk
        stop("a click on the map");
        if (g.told++ < 20)
            LOG_INFO("edge walk: %s - a click on the land past the walked cells at (%d, %d): no exit short of it",
                     map.c_str(), x, y);
        return;
    }
    if (!exit) {
        stop("a click past the edge where no exit is");
        const ULONGLONG now = GetTickCount64();
        if (now - g.noExitAt > kNoExitEvery) {
            g.noExitAt = now;
            say(settings::Text::EdgeWalkNoExit);
        }
        if (g.told++ < 20)
            LOG_INFO("edge walk: %s - a click past the %s edge at (%d, %d): no exit to another map there%s",
                     map.c_str(), kSides[int(side)], x, y,
                     part != walkgrid::kWall ? " from the character's part of it" : "");
        return;
    }
    const walkgrid::Grid* nextGrid = gridOf(index.get(), exit->warp.dest);
    stop("a new click past the edge");
    g.after = edgewalk::onNext(exit->warp, exit->side, w, h, x, y, nextGrid ? nextGrid->w : 0,
                               nextGrid ? nextGrid->h : 0, g.landing);
    g.next = exit->warp.dest;
    g.asks = 0;
    aim(map, {exit->warp.x, exit->warp.y}, Stage::ToExit);
    // the edges touching show our own land short of the edge: over the exit alone
    say(ours && !g.landing ? settings::Text::EdgeWalkToExit : settings::Text::EdgeWalkTo, {exit->warp.dest});
    if (g.told++ < 40)
        LOG_INFO("edge walk: %s - a click %s %s at (%d, %d): to the warp at (%d, %d) to %s, then on to (%d, %d) there "
                 "(%s); the map's cells %s", map.c_str(), ours ? "on the land by the" : "past the", kSides[int(side)],
                 x, y, exit->warp.x, exit->warp.y, exit->warp.dest.c_str(), g.after.first, g.after.second,
                 g.landing ? "the landing on the warp" : "the edges touching", g.cells.w > 0 ? "known" : "not known");
}

// The cells straight from `from` to `to` (no map's cells known)
std::vector<walkpath::Cell> straightOn(walkpath::Cell from, walkpath::Cell to) {
    const int dx = to.first - from.first, dy = to.second - from.second, n = std::max(std::abs(dx), std::abs(dy));
    std::vector<walkpath::Cell> out;
    for (int i = 0; i <= n; ++i)
        out.push_back({from.first + int(std::lround(double(dx) * i / std::max(n, 1))),
                       from.second + int(std::lround(double(dy) * i / std::max(n, 1)))});
    return out;
}

// On the next map: its spot - the walked cell nearest it - walked to
void across(const std::string& map, int px, int py) {
    const std::shared_ptr<const refindex::Index> index = reference::index();
    const walkgrid::Grid* grid = gridOf(index.get(), map);
    if (!grid) {
        stop("over the warp - the next map's cells not known");
        return;
    }
    const walkpath::Cell spot = walkpath::nearestWalked(walkpath::cellsOf(*grid), g.after, kSpotReach);
    if (spot.first < 0) {
        stop("over the warp - no walked cell near the spot");
        return;
    }
    if (std::max(std::abs(spot.first - px), std::abs(spot.second - py)) <= 1) {
        stop("over the warp, on the spot already");
        return;
    }
    aim(map, spot, Stage::OnNext);
    LOG_INFO("edge walk: over the warp - on %s at (%d, %d), on to (%d, %d)", map.c_str(), px, py, spot.first,
             spot.second);
}

void step(ULONGLONG now) {
    int px = 0, py = 0;
    bool walking = false;
    unsigned cellMs = 0;
    int sx = 0, sy = 0;
    if (uapad::runtime::walkTarget(sx, sy)) {
        stop("the controller walks");
        return;
    }
    if (!uapad::runtime::serverSelf(px, py, walking, cellMs)) return;
    const walkpath::Cell player{px, py};
    const std::vector<walkpath::Cell> path =
        g.cells.w > 0 ? walkpath::pathFrom(g.field, g.cells, player) : straightOn(player, g.goal);
    if (path.empty()) {
        stop("no way to it over the map's cells");
        say(settings::Text::EdgeWalkStopped);
        return;
    }
    const int left = int(path.size()) - 1;
    if (left <= 0) {
        if (g.stage == Stage::OnNext) {
            stop("there");
            return;
        }
        if (!g.onWarpSince) g.onWarpSince = now;  // on the warp: the server's to move the character on
        if (now - g.onWarpSince > kOverWarpMs) {
            stop("on the warp's cell with no new map");
            say(settings::Text::EdgeWalkStopped);
        }
        return;
    }
    if (g.progress.stuck(left, now)) {
        stop("no nearer to it a while");
        say(settings::Text::EdgeWalkStopped);
        return;
    }
    if (!edgewalk::askNow(g.asked, path.back(), player, walking, now - g.askedAt)) return;
    const walkpath::Cell leg = edgewalk::nextAsk(path);
    if (!uapad::runtime::walkTo(leg.first, leg.second, "the edge walk")) {
        stop("no map server connection");
        return;
    }
    g.asked = leg;
    g.askedAt = now;
    ++g.asks;
}

}  // namespace

void setOn(bool on, bool landing, unsigned codePage) {
    if (on != g.on) {
        LOG_INFO("edge walk: %s", on ? "a click past the map's edge walks on to the next map ([interface] edge_walk)"
                                     : "off");
        wantMisses(on);
        if (!on) stop("switched off");
    }
    g.on = on;
    g.landing = landing;
    g.codePage = codePage;
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& answer) {
    (void)wp;
    (void)answer;
    if (!g.on || m != WM_LBUTTONDOWN || !inGameWorld() || !cursorOverWorld() || uaui::over(game, m, lp)) return false;
    PickMiss miss;
    int x = 0, y = 0, w = 0, h = 0;
    if (pointedActor()) {
        stop("a click on someone");
    } else if (lastMiss(miss) && clickedPast(miss, x, y)) {
        start(miss.w, miss.h, x, y, false);
    } else if (lastPick(x, y) && onLandPast(x, y, w, h)) {
        start(w, h, x, y, true);  // .27-beta.17: the land past the walked cells (the game walks to the nearest one)
    } else {
        stop("a click on the map");
    }
    return false;  // the game's as well: past the edge its pick found no cell - nothing of its own
}

void frame() {
    if (!g.on || g.stage == Stage::Off) return;
    const ULONGLONG now = GetTickCount64();
    if (now - g.tickAt < kTickMs) return;
    g.tickAt = now;
    const std::string map = readGameMap();
    if (map.empty()) return;  // between maps
    if (g.stage == Stage::ToExit && map == g.next) {
        g.stage = Stage::Across;
        g.stageAt = now;
        return;
    }
    if (g.stage == Stage::Across) {
        int px = 0, py = 0;
        bool walking = false;
        unsigned cellMs = 0;
        if (map != g.next) {
            stop("another map past the warp");
        } else if (now - g.stageAt > kAcrossMs) {
            stop("the next map's character not known");
        } else if (now - g.stageAt >= kSettleMs && uapad::runtime::serverSelf(px, py, walking, cellMs)) {
            across(map, px, py);
        }
        return;
    }
    if (map != g.map) {
        stop("another map");
        return;
    }
    step(now);
}

}  // namespace uagfx::win::edgewalkwin
