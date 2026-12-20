#include "core/twin_fit.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <unordered_map>
#include <utility>

namespace uagfx::twinfit {

namespace {

float medianOf(std::vector<float> v) {
    if (v.empty()) return 0.0f;
    const auto mid = v.begin() + std::ptrdiff_t(v.size() / 2);
    std::nth_element(v.begin(), mid, v.end());
    return *mid;
}

}  // namespace

Fit fit(const std::vector<Model>& field, const std::vector<Model>& town, float townX, float townZ) {
    Fit out;
    std::unordered_map<std::string, std::vector<size_t>> byKey;
    for (size_t i = 0; i < town.size(); ++i) byKey[town[i].key].push_back(i);
    // each pair of one file's within kReach: the field's offset from the town's where the town is placed now
    const auto pairs = [&](const auto& with) {
        for (size_t a = 0; a < field.size(); ++a) {
            const auto it = byKey.find(field[a].key);
            if (it == byKey.end()) continue;
            for (const size_t b : it->second) {
                const float ox = field[a].x - (town[b].x + townX), oz = field[a].z - (town[b].z + townZ);
                if (std::fabs(ox) <= kReach && std::fabs(oz) <= kReach) with(a, b, ox, oz);
            }
        }
    };
    // their votes by kBin squares; the best a 3x3 of them with the most (the first of equals)
    std::map<std::pair<int, int>, int> votes;
    pairs([&](size_t, size_t, float ox, float oz) {
        ++votes[{int(std::lround(ox / kBin)), int(std::lround(oz / kBin))}];
    });
    if (votes.empty()) return out;
    std::pair<int, int> best{0, 0};
    int most = 0;
    for (const auto& [at, n] : votes) {
        int sum = 0;
        for (int i = -1; i <= 1; ++i)
            for (int j = -1; j <= 1; ++j) {
                const auto v = votes.find({at.first + i, at.second + j});
                if (v != votes.end()) sum += v->second;
            }
        if (sum > most) most = sum, best = at;
    }
    // the twins there: each of the field's models once, with its town's of the file nearest the best offset
    const float bx = float(best.first) * kBin, bz = float(best.second) * kBin;
    std::vector<float> off(field.size(), -1.0f), ox(field.size()), oz(field.size()), oy(field.size());
    pairs([&](size_t a, size_t b, float x, float z) {
        const float d = std::max(std::fabs(x - bx), std::fabs(z - bz));
        if (d > kNear || (off[a] >= 0.0f && off[a] <= d)) return;
        off[a] = d, ox[a] = x, oz[a] = z, oy[a] = field[a].y - town[b].y;
    });
    std::vector<float> xs, zs, ys;
    std::set<std::string> files;
    for (size_t a = 0; a < field.size(); ++a) {
        if (off[a] < 0.0f) continue;
        xs.push_back(ox[a]), zs.push_back(oz[a]), ys.push_back(oy[a]);
        files.insert(field[a].key);
    }
    out.twins = xs.size(), out.files = files.size();
    if (xs.empty()) return out;
    out.dx = medianOf(xs), out.dz = medianOf(zs), out.dy = medianOf(ys);
    for (const float y : ys) out.level += std::fabs(y - out.dy) <= kLevel ? 1 : 0;
    const float reach = out.files >= kFiles ? kMost : out.files >= kFewFiles ? kMostFew : -1.0f;
    out.found = out.twins >= kTwins && float(out.level) >= kLevelShare * float(out.twins) &&
                std::fabs(out.dx) <= reach && std::fabs(out.dz) <= reach;
    return out;
}

namespace {

// two turns apart (degrees), a whole round aside
float turnApart(float a, float b) {
    const float d = std::fmod(std::fabs(a - b), 360.0f);
    return std::min(d, 360.0f - d);
}

bool turnedAlike(const Model& a, const Model& b) {
    for (int k = 0; k < 3; ++k)
        if (!(turnApart(a.turn[k], b.turn[k]) <= kBridgeTurn)) return false;
    return true;
}

constexpr size_t kBridgePairs = 2000;  // more pairs than this (a field's water full of one prop): no guessing

}  // namespace

Fit bridgeFit(const std::vector<Model>& field, const std::vector<Model>& town, float townX, float townZ) {
    Fit out;
    // each pair of twins within kReach: the field's offset from the town's where the town is placed now
    struct Pair {
        size_t a, b;
        float x, z;
    };
    std::vector<Pair> pairs;
    for (size_t a = 0; a < field.size(); ++a)
        for (size_t b = 0; b < town.size(); ++b) {
            if (field[a].key != town[b].key || !turnedAlike(field[a], town[b])) continue;
            const float ox = field[a].x - (town[b].x + townX), oz = field[a].z - (town[b].z + townZ);
            if (std::fabs(ox) <= kReach && std::fabs(oz) <= kReach) pairs.push_back({a, b, ox, oz});
            if (pairs.size() > kBridgePairs) return out;
        }
    const auto apart = [](const Pair& p, float x, float z) { return std::max(std::fabs(p.x - x), std::fabs(p.z - z)); };
    // each pair's offset: the field's models with a twin within kBridgeNear of it; the best the first with the most
    std::vector<size_t> count(pairs.size(), 0);
    size_t best = 0;
    for (size_t i = 0; i < pairs.size(); ++i) {
        std::set<size_t> models;
        for (const Pair& q : pairs)
            if (apart(q, pairs[i].x, pairs[i].z) <= kBridgeNear) models.insert(q.a);
        count[i] = models.size();
        if (count[i] > count[best]) best = i;
    }
    if (pairs.empty()) return out;
    const float bx = pairs[best].x, bz = pairs[best].z;
    // as many at another offset (not the same twins): a guess
    bool guess = false;
    for (size_t i = 0; i < pairs.size(); ++i)
        guess = guess || (count[i] >= count[best] && apart(pairs[i], bx, bz) > 2.0f * kBridgeNear);
    // the twins there: each of the field's models once, with its town's twin nearest the best offset
    std::vector<float> off(field.size(), -1.0f), ox(field.size()), oz(field.size()), oy(field.size());
    for (const Pair& p : pairs) {
        const float d = apart(p, bx, bz);
        if (d > kBridgeNear || (off[p.a] >= 0.0f && off[p.a] <= d)) continue;
        off[p.a] = d, ox[p.a] = p.x, oz[p.a] = p.z, oy[p.a] = field[p.a].y - town[p.b].y;
    }
    std::vector<float> xs, zs, ys;
    std::set<std::string> files;
    for (size_t a = 0; a < field.size(); ++a) {
        if (off[a] < 0.0f) continue;
        xs.push_back(ox[a]), zs.push_back(oz[a]), ys.push_back(oy[a]);
        files.insert(field[a].key);
    }
    out.twins = xs.size(), out.files = files.size();
    out.dx = medianOf(xs), out.dz = medianOf(zs), out.dy = medianOf(ys);
    for (const float y : ys) out.level += std::fabs(y - out.dy) <= kLevel ? 1 : 0;
    out.found = !guess && out.twins >= kBridgeTwins && out.level == out.twins;
    return out;
}

bool overWater(const gnd::Ground& g, float level, float x, float z) {
    if (g.width <= 0 || g.height <= 0 || !(g.zoom > 0.0f) || g.cells.size() < size_t(g.width) * size_t(g.height))
        return false;
    const float cx = std::floor(x / g.zoom + float(g.width) * 0.5f);
    const float cz = std::floor(z / g.zoom + float(g.height) * 0.5f);
    if (!(cx >= 0.0f && cz >= 0.0f && cx < float(g.width) && cz < float(g.height))) return false;  // NaN too
    const gnd::Cell& c = g.cells[size_t(cz) * size_t(g.width) + size_t(cx)];
    return c.top >= 0 && (c.h[0] + c.h[1] + c.h[2] + c.h[3]) * 0.25f > level;  // +y down: under the water's level
}

}  // namespace uagfx::twinfit
