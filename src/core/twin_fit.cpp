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

}  // namespace uagfx::twinfit
