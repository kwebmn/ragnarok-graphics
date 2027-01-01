#include "core/arrival.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace uagfx::arrival {
namespace {

// the eight ways in turn, clockwise from north
constexpr Way kWays[8] = {{0, 1}, {1, 1}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0}, {-1, 1}};

int eighthOf(float east, float north) {
    const int k = int(std::lround(std::atan2(east, north) / 0.78539816f));
    return (k + 8) % 8;
}

float degreesOf(float east, float north) {
    const float a = std::atan2(east, north) * 57.29577951f;
    return a < 0.0f ? a + 360.0f : a;
}

}  // namespace

const refindex::Move* portalAt(const Trip& trip, const std::vector<refindex::Move>& left,
                               const std::vector<refindex::Move>& there) {
    bool byPortal = false, byWord = false;
    for (const refindex::Move& m : left)
        if (m.to == trip.to && std::abs(m.dx - trip.x) <= kLands && std::abs(m.dy - trip.y) <= kLands)
            (m.portal ? byPortal : byWord) = true;
    if (!byPortal && !byWord) return nullptr;
    const refindex::Move* best = nullptr;
    bool bestBack = false;
    int bestFar = kNear * kNear + 1;
    for (const refindex::Move& m : there) {
        const int dx = m.x - trip.x, dy = m.y - trip.y, far = dx * dx + dy * dy;
        const bool back = m.to == trip.from;
        if (!m.portal || far == 0 || far > kNear * kNear || (!back && !byPortal)) continue;
        if (best && (back != bestBack ? bestBack : far >= bestFar)) continue;
        best = &m, bestBack = back, bestFar = far;
    }
    return best;
}

Way wayOut(const Trip& trip, const refindex::Move& portal, const std::function<bool(int x, int y)>& walks) {
    const int straight = eighthOf(float(trip.x - portal.x), float(trip.y - portal.y));
    const auto freeOn = [&](int k) {
        int cells = 0;
        while (cells < kAhead && walks(trip.x + kWays[k].east * (cells + 1), trip.y + kWays[k].north * (cells + 1)))
            ++cells;
        return cells;
    };
    int best = straight, bestFree = freeOn(straight);
    if (straight % 2 != 0)
        for (const int k : {straight - 1, (straight + 1) % 8})
            if (const int cells = freeOn(k); cells >= bestFree + kLonger) best = k, bestFree = cells;
    for (int turn = 1; turn <= 2 && bestFree < kFree; ++turn)
        for (const int k : {(straight + turn) % 8, (straight + 8 - turn) % 8})
            if (const int cells = freeOn(k); cells > bestFree) best = k, bestFree = cells;
    return kWays[best];
}

float lookOf(Way w) { return degreesOf(float(w.east), float(w.north)); }

float facingOf(Way w) { return degreesOf(float(w.east), float(-w.north)); }

void Held::came(const Trip& trip, const refindex::Move& portal) {
    const double east = portal.x - trip.x, north = portal.y - trip.y, far = std::hypot(east, north);
    on_ = far > 0;
    if (!on_) return;
    x_ = trip.x, y_ = trip.y;
    east_ = east / far, north_ = north / far;
}

bool Held::stops(bool pushed, double east, double north, int x, int y) {
    if (!on_) return false;
    if (!pushed || std::max(std::abs(x - x_), std::abs(y - y_)) >= kGone) return on_ = false;
    return east * east_ + north * north_ > 0.5;  // within 60 degrees of it
}

bool Held::stopsAt(bool pushed, int toX, int toY, int x, int y) {
    const double east = toX - x, north = toY - y, far = std::max(1e-9, std::hypot(east, north));
    return stops(pushed, east / far, north / far, x, y);
}

}  // namespace uagfx::arrival
