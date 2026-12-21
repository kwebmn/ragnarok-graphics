#include "core/seam_carry.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace uagfx::nearring {

Carried carry(const std::vector<float>& given, const std::vector<uint8_t>& mine, int w, int h, int cells) {
    Carried out;
    const size_t n = w > 0 && h > 0 ? size_t(w) * size_t(h) : 0;
    if (!n || cells <= 0 || given.size() < n || mine.size() < n) return out;
    const float none = std::nanf(""), kDiag = 1.41421356f, kFar = 1e9f;
    out.change.assign(n, none), out.distance.assign(n, kFar), out.nearest.assign(n, -1);
    // the distance to its nearest point given over `mine`'s (chamfer 1 and 1.414, two passes), that point
    std::vector<float>& d = out.distance;
    std::vector<int32_t>& src = out.nearest;
    bool any = false;
    for (size_t o = 0; o < n; ++o)
        if (std::isfinite(given[o])) d[o] = 0.0f, src[o] = int32_t(o), any = true;
    if (!any) return out;
    const auto step = [&](size_t o, int x, int y, float by) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        const size_t q = size_t(y) * size_t(w) + size_t(x);
        if (!mine[q] || !(d[q] + by < d[o])) return;
        d[o] = d[q] + by, src[o] = src[q];
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t o = size_t(y) * size_t(w) + size_t(x);
            if (!mine[o]) continue;
            step(o, x - 1, y, 1.0f), step(o, x, y - 1, 1.0f), step(o, x - 1, y - 1, kDiag),
                step(o, x + 1, y - 1, kDiag);
        }
    for (int y = h - 1; y >= 0; --y)
        for (int x = w - 1; x >= 0; --x) {
            const size_t o = size_t(y) * size_t(w) + size_t(x);
            if (!mine[o]) continue;
            step(o, x + 1, y, 1.0f), step(o, x, y + 1, 1.0f), step(o, x + 1, y + 1, kDiag),
                step(o, x - 1, y + 1, kDiag);
        }
    const float reach = float(cells), reach2 = reach * reach;
    constexpr float kAlike = 0.25f;
    // buckets of half the reach: those a point's reach touches, 5 x 5 (a third fewer looked at than 3 x 3 of it)
    const int B = std::max(cells / 2, 1), span = (cells + B - 1) / B, bw = w / B + 1, bh = h / B + 1;
    std::vector<std::vector<int32_t>> bucket(size_t(bw) * size_t(bh));
    std::vector<float> least(size_t(bw) * size_t(bh), std::numeric_limits<float>::infinity());
    std::vector<float> most(size_t(bw) * size_t(bh), -std::numeric_limits<float>::infinity());
    for (size_t o = 0; o < n; ++o)
        if (std::isfinite(given[o])) {
            const size_t b = size_t(int(o / size_t(w)) / B) * size_t(bw) + size_t(int(o % size_t(w)) / B);
            bucket[b].push_back(int32_t(o));
            least[b] = std::min(least[b], given[o]), most[b] = std::max(most[b], given[o]);
        }
    for (size_t o = 0; o < n; ++o) {
        if (src[o] < 0 || !(d[o] < reach)) continue;
        out.change[o] = given[size_t(src[o])];
        if (std::isfinite(given[o])) continue;
        const int x = int(o % size_t(w)), y = int(o / size_t(w)), bx = x / B, by = y / B;
        const int qx0 = std::max(bx - span, 0), qx1 = std::min(bx + span, bw - 1);
        const int qy0 = std::max(by - span, 0), qy1 = std::min(by + span, bh - 1);
        float lo = std::numeric_limits<float>::infinity(), hi = -std::numeric_limits<float>::infinity();
        for (int qy = qy0; qy <= qy1; ++qy)
            for (int qx = qx0; qx <= qx1; ++qx) {
                const size_t b = size_t(qy) * size_t(bw) + size_t(qx);
                lo = std::min(lo, least[b]), hi = std::max(hi, most[b]);
            }
        if (!(hi - lo > kAlike)) continue;
        float weights = 0.0f, sum = 0.0f;
        for (int qy = qy0; qy <= qy1; ++qy)
            for (int qx = qx0; qx <= qx1; ++qx)
                for (const int32_t s : bucket[size_t(qy) * size_t(bw) + size_t(qx)]) {
                    const float dx = float(int(size_t(s) % size_t(w)) - x);
                    const float dy = float(int(size_t(s) / size_t(w)) - y);
                    const float q = dx * dx + dy * dy;
                    if (!(q < reach2)) continue;
                    const float fade = 1.0f - q / reach2;
                    const float weight = fade * fade / (q + 0.5f);
                    weights += weight, sum += weight * given[size_t(s)];
                }
        if (weights > 0.0f) out.change[o] = sum / weights;
    }
    return out;
}

}  // namespace uagfx::nearring
