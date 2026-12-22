#include "core/real_horizon.hpp"

#include <algorithm>
#include <cmath>

#include "core/outdoors.hpp"

namespace uagfx::realhz {
namespace {

float midX(const worldmap::Tile& t) { return float(t.l) + float(t.w) * 0.5f; }
float midY(const worldmap::Tile& t) { return float(t.t) + float(t.h) * 0.5f; }

}  // namespace

std::vector<Neighbour> neighbours(const worldmap::Sheet& s, const std::string& map, int steps) {
    std::vector<Neighbour> out;
    const worldmap::Tile* ours = nullptr;
    for (const worldmap::Tile& t : s.world)
        if (t.map == map) ours = &t;
    if (!ours) return out;
    const float reach = float(steps) * kStepPx + 10.0f, scale = kCellsPerStep / kStepPx;
    for (const worldmap::Tile& t : s.world) {
        if (&t == ours || t.map == map) continue;
        const float px = midX(t) - midX(*ours), py = midY(t) - midY(*ours);
        if (std::max(std::fabs(px), std::fabs(py)) > reach) continue;
        out.push_back(Neighbour{t.map, px * scale, -py * scale});  // the sheet's y down: north is -y
    }
    return out;
}

bool landmark(const std::string& map) { return !fieldMap(map); }

bool keepsAll(const std::string& map) { return landmark(map) || map.find("fild") == std::string::npos; }

float raiseOf(float cells, float k) {
    if (!(k > 1.0f)) return 1.0f;
    const float t = std::clamp((cells - kRaiseNear) / (kRaiseFull - kRaiseNear), 0.0f, 1.0f);
    return 1.0f + (k - 1.0f) * t * t * (3.0f - 2.0f * t);
}

}  // namespace uagfx::realhz
