#include "core/edge_walk.hpp"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace uagfx::edgewalk {

bool pastEdge(const float ray[6], int w, int h, float size, float ground, int& x, int& y) {
    if (w <= 0 || h <= 0 || !(size > 0.0f)) return false;
    const double dy = double(ray[4]);
    if (!(std::fabs(dy) > 1e-9)) return false;
    const double t = (double(ground) - double(ray[1])) / dy;  // along the ray down to the feet' height
    if (!(t > 0.0) || !std::isfinite(t)) return false;
    const double px = double(ray[0]) + double(ray[3]) * t, pz = double(ray[2]) + double(ray[5]) * t;
    // the pick's cells: cell x spans (x - w / 2) * size to one size further (an integer half), z likewise with h
    const double fx = std::floor(px / double(size) + double(w / 2)), fz = std::floor(pz / double(size) + double(h / 2));
    if (!std::isfinite(fx) || !std::isfinite(fz)) return false;
    if (fx >= 0.0 && fz >= 0.0 && fx < double(w) && fz < double(h)) return false;  // the game's own pick's
    const double offX = fx < 0.0 ? -fx : fx >= double(w) ? fx - double(w - 1) : 0.0;
    const double offZ = fz < 0.0 ? -fz : fz >= double(h) ? fz - double(h - 1) : 0.0;
    if (offX > double(kMostOff) || offZ > double(kMostOff)) return false;
    x = int(fx);
    y = int(fz);
    return true;
}

void placeOf(int w, int h, float size, int x, int y, float& wx, float& wz) {
    const int cx = std::clamp(x, 0, std::max(w - 1, 0)), cy = std::clamp(y, 0, std::max(h - 1, 0));
    wx = (float(cx - w / 2) + 0.5f) * size;
    wz = (float(cy - h / 2) + 0.5f) * size;
}

Side sideOf(int x, int y, int w, int h) {
    const int east = x - (w - 1), west = -x, north = y - (h - 1), south = -y;
    const int outX = std::max(east, west), outY = std::max(north, south);
    if (outX <= 0 && outY <= 0) return Side::None;
    if (outX >= outY) return east > 0 ? Side::East : Side::West;
    return north > 0 ? Side::North : Side::South;
}

namespace {

int gapOf(const refindex::Warp& v, Side side, int w, int h) {
    switch (side) {
        case Side::West: return v.x;
        case Side::East: return w - 1 - v.x;
        case Side::South: return v.y;
        case Side::North: return h - 1 - v.y;
        default: return INT_MAX;
    }
}

// The edge a warp stands by: the nearest of the four (a corner's warp the one it is nearer)
Side ownSide(const refindex::Warp& v, int w, int h) {
    Side best = Side::None;
    int gap = INT_MAX;
    for (const Side s : {Side::West, Side::East, Side::South, Side::North})
        if (const int g = gapOf(v, s, w, h); g < gap) gap = g, best = s;
    return best;
}

// Whether the warp's landing lies by the next map's edge facing `side` (its size not known: taken)
bool landsByEdge(const refindex::Warp& v, Side side, const SizeOf& sizeOf) {
    int tw = 0, th = 0;
    if (!sizeOf || !sizeOf(v.dest, tw, th) || tw <= 0 || th <= 0) return true;
    const int gap = side == Side::East    ? v.dx
                    : side == Side::West  ? tw - 1 - v.dx
                    : side == Side::North ? v.dy
                                          : th - 1 - v.dy;
    return gap <= kLandingReach;
}

// `beyond`: the cell's own gap to that edge (a cell of the map's own, 3.0.27-beta.17) - the warps farther in alone;
// -1 past the edge: any
std::optional<Exit> bestOn(Side side, const std::vector<refindex::Warp>& warps, const std::string& map, int w, int h,
                           int x, int y, const std::function<bool(int, int)>& reachable, const SizeOf& sizeOf,
                           int beyond = -1) {
    std::optional<Exit> best;
    int bestScore = INT_MAX;
    for (const refindex::Warp& v : warps) {
        if (v.dest.empty() || v.dest == map || v.x < 0 || v.y < 0 || v.x >= w || v.y >= h) continue;
        if (ownSide(v, w, h) != side) continue;
        const int gap = gapOf(v, side, w, h);
        if (gap > kExitReach) continue;  // a door within the map (a cave's), not an exit across the edge
        if (gap <= beyond) continue;     // the cell not past it
        if (!landsByEdge(v, side, sizeOf)) continue;  // a dungeon's door by the edge
        if (reachable && !reachable(v.x, v.y)) continue;
        const int along = side == Side::East || side == Side::West ? std::abs(v.y - y) : std::abs(v.x - x);
        if (const int score = along + gap; score < bestScore) {
            bestScore = score;
            best = Exit{v, side};
        }
    }
    return best;
}

}  // namespace

std::optional<Exit> exitToward(const std::vector<refindex::Warp>& warps, const std::string& map, int w, int h, int x,
                               int y, const std::function<bool(int, int)>& reachable, const SizeOf& sizeOf) {
    const Side side = sideOf(x, y, w, h);
    if (side == Side::None) return std::nullopt;
    if (std::optional<Exit> e = bestOn(side, warps, map, w, h, x, y, reachable, sizeOf)) return e;
    const bool outX = x < 0 || x >= w, outY = y < 0 || y >= h;
    if (!outX || !outY) return std::nullopt;
    const Side other = side == Side::East || side == Side::West ? (y < 0 ? Side::South : Side::North)
                                                                : (x < 0 ? Side::West : Side::East);
    return bestOn(other, warps, map, w, h, x, y, reachable, sizeOf);
}

std::optional<Exit> exitBeyond(const std::vector<refindex::Warp>& warps, const std::string& map, int w, int h, int x,
                               int y, const std::function<bool(int, int)>& reachable, const SizeOf& sizeOf) {
    if (x < 0 || y < 0 || x >= w || y >= h) return std::nullopt;
    std::vector<std::pair<int, Side>> sides = {
        {x, Side::West}, {w - 1 - x, Side::East}, {y, Side::South}, {h - 1 - y, Side::North}};
    std::stable_sort(sides.begin(), sides.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [gap, side] : sides) {
        if (gap >= kExitReach) break;
        if (std::optional<Exit> e = bestOn(side, warps, map, w, h, x, y, reachable, sizeOf, gap)) return e;
    }
    return std::nullopt;
}

bool deepInWall(int x, int y, const std::function<bool(int, int)>& walked) {
    if (!walked) return false;
    for (int dy = -kWallDepth; dy <= kWallDepth; ++dy)
        for (int dx = -kWallDepth; dx <= kWallDepth; ++dx)
            if (walked(x + dx, y + dy)) return false;
    return true;
}

walkpath::Cell onNext(const refindex::Warp& warp, Side side, int w, int h, int x, int y, int tw, int th, bool landing) {
    // the edges touching want the next map's size past its west and south edges: the landing's way when not known
    if (!landing && ((side == Side::West && tw <= 0) || (side == Side::South && th <= 0))) landing = true;
    int nx = warp.dx, ny = warp.dy;
    const bool onOurs = x >= 0 && y >= 0 && x < w && y < h;  // .27-beta.17: the edges touching show our land there
    if (onOurs && !landing) {
        // the landing itself
    } else if (landing || side == Side::None) {
        nx = warp.dx + (x - warp.x);
        ny = warp.dy + (y - warp.y);
    } else if (side == Side::East || side == Side::West) {
        nx = side == Side::East ? x - w : tw + x;
        ny = warp.dy + (y - warp.y);
    } else {
        nx = warp.dx + (x - warp.x);
        ny = side == Side::North ? y - h : th + y;
    }
    if (tw > 0) nx = std::clamp(nx, 0, tw - 1);
    if (th > 0) ny = std::clamp(ny, 0, th - 1);
    return {nx, ny};
}

walkpath::Cell nextAsk(const std::vector<walkpath::Cell>& path) {
    if (path.empty()) return {-1, -1};
    return path[std::min(path.size() - 1, size_t(kStep))];
}

bool askNow(walkpath::Cell asked, walkpath::Cell goal, walkpath::Cell player, bool walking, uint64_t sinceAsk) {
    if (asked.first < 0) return true;
    if (!walking && sinceAsk >= kStillMs) return true;
    const int apart = std::max(std::abs(player.first - asked.first), std::abs(player.second - asked.second));
    return asked != goal && apart <= kAskAgain;
}

bool Progress::stuck(int distance, uint64_t now) {
    if (best < 0 || distance < best) {
        best = distance;
        at = now;
        return false;
    }
    return now - at > kStuckMs;
}

}  // namespace uagfx::edgewalk
