#include "core/snow_hold.hpp"

#include <algorithm>
#include <cmath>

#include "core/outskirts.hpp"

namespace uagfx::snowhold {
namespace {

// how near a pit's ground each point of the grid is ((w + 1) x (h + 1)): 1 at it, 0 kMargin cells off (the distance by
// steps of 1 and 1.41 cells, two sweeps)
std::vector<float> nearPits(int w, int h, const std::vector<uint8_t>& pitPoint) {
    const int pw = w + 1, ph = h + 1;
    constexpr float kFar = 1e6f, kAside = 1.41421356f;
    std::vector<float> d(pitPoint.size(), kFar);
    bool any = false;
    for (size_t i = 0; i < d.size(); ++i)
        if (pitPoint[i]) d[i] = 0.0f, any = true;
    if (any) {
        const auto from = [&](float& at, int x, int y, float step) {
            if (x >= 0 && y >= 0 && x < pw && y < ph) at = std::min(at, d[size_t(y) * size_t(pw) + size_t(x)] + step);
        };
        for (int y = 0; y < ph; ++y)
            for (int x = 0; x < pw; ++x) {
                float& at = d[size_t(y) * size_t(pw) + size_t(x)];
                from(at, x - 1, y, 1.0f), from(at, x, y - 1, 1.0f);
                from(at, x - 1, y - 1, kAside), from(at, x + 1, y - 1, kAside);
            }
        for (int y = ph - 1; y >= 0; --y)
            for (int x = pw - 1; x >= 0; --x) {
                float& at = d[size_t(y) * size_t(pw) + size_t(x)];
                from(at, x + 1, y, 1.0f), from(at, x, y + 1, 1.0f);
                from(at, x + 1, y + 1, kAside), from(at, x - 1, y + 1, kAside);
            }
    }
    for (float& at : d) at = std::clamp(1.0f - at / float(kMargin), 0.0f, 1.0f);
    return d;
}

int in127(float share) { return int(std::floor(std::clamp(share, 0.0f, 1.0f) * 127.0f + 0.5f)); }

}  // namespace

float pack(float height, int low) {
    const float steps = std::floor(std::clamp(height, -kNoGround, kNoGround) * kSteps + 0.5f);
    return steps * 256.0f + float(std::clamp(low, 0, 255));
}

Corner unpack(float texel) {
    const float steps = std::floor(texel / 256.0f);
    return {steps / kSteps, int(texel - steps * 256.0f)};
}

Map of(const gnd::Ground& g, const std::vector<uint8_t>& pits, float originX, float originY) {
    Map m;
    if (g.width <= 0 || g.height <= 0 || g.cells.size() < size_t(g.width) * size_t(g.height)) return m;
    const int w = g.width + 2 * kMargin, h = g.height + 2 * kMargin;
    m.width = w, m.height = h;
    m.originX = originX + float(kMargin), m.originY = originY + float(kMargin);
    m.side = g.zoom > 0.0f ? g.zoom : 10.0f;
    const bool told = pits.size() == size_t(g.width) * size_t(g.height);
    constexpr size_t kNone = size_t(-1);
    const auto groundAt = [&](int x, int y) {  // the grid's cell's of g, kNone: no ground there
        x -= kMargin, y -= kMargin;
        if (x < 0 || y < 0 || x >= g.width || y >= g.height) return kNone;
        const size_t i = size_t(y) * size_t(g.width) + size_t(x);
        return g.cells[i].top >= 0 ? i : kNone;
    };
    m.texels.assign(size_t(w) * size_t(h) * 4, 0.0f);
    std::vector<uint8_t> pitPoint(size_t(w + 1) * size_t(h + 1), 0);
    // each point of the grid: the up to four cells round it, each one's normal at that corner (by its two edges there)
    // summed over those whose corner stands at the same height - the slope of the ground the corner belongs to; a pit's
    // where one of those cells is
    for (int py = 0; py <= h; ++py)
        for (int px = 0; px <= w; ++px) {
            size_t texel[4];
            float height[4], normal[4][3];
            bool pit[4];
            int n = 0;
            for (int k = 0; k < 4; ++k) {  // the cell whose corner k this point is
                const int x = px - (k & 1), y = py - (k >> 1);
                const size_t i = groundAt(x, y);
                if (i == kNone) continue;
                const float* c = g.cells[i].h;
                const float dx = (k >> 1 ? c[3] - c[2] : c[1] - c[0]) / m.side;
                const float dz = (k & 1 ? c[3] - c[1] : c[2] - c[0]) / m.side;
                const float l = std::sqrt(dx * dx + 1.0f + dz * dz);
                texel[n] = (size_t(y) * size_t(w) + size_t(x)) * 4 + size_t(k);
                height[n] = c[k];
                normal[n][0] = dx / l, normal[n][1] = 1.0f / l, normal[n][2] = dz / l;
                pit[n] = (told && pits[i] != 0) || outskirts::blackCell(g, x - kMargin, y - kMargin);
                if (pit[n]) pitPoint[size_t(py) * size_t(w + 1) + size_t(px)] = 1;
                ++n;
            }
            for (int a = 0; a < n; ++a) {
                float s[3] = {0.0f, 0.0f, 0.0f};
                bool inPit = false;
                for (int b = 0; b < n; ++b) {
                    if (height[b] != height[a]) continue;
                    for (int k = 0; k < 3; ++k) s[k] += normal[b][k];
                    inPit = inPit || pit[b];
                }
                const float l = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);  // each points up: never 0
                m.texels[texel[a]] = pack(height[a], in127(s[1] / l) + (inPit ? 128 : 0));
            }
        }
    const std::vector<float> near = nearPits(w, h, pitPoint);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (groundAt(x, y) != kNone) continue;
            for (int k = 0; k < 4; ++k)
                m.texels[(size_t(y) * size_t(w) + size_t(x)) * 4 + size_t(k)] =
                    pack(kNoGround, in127(near[size_t(y + (k >> 1)) * size_t(w + 1) + size_t(x + (k & 1))]));
        }
    return m;
}

bool at(const Map& m, float x, float z, Place& out) {
    out = Place{};
    if (m.empty() || m.texels.size() < size_t(m.width) * size_t(m.height) * 4) return false;
    const float gx = x / m.side + m.originX, gy = z / m.side + m.originY;
    const int cx = int(std::floor(gx)), cy = int(std::floor(gy));
    if (cx < 0 || cy < 0 || cx >= m.width || cy >= m.height) return false;
    const float fx = gx - float(cx), fy = gy - float(cy);
    const float weigh[4] = {(1.0f - fx) * (1.0f - fy), fx * (1.0f - fy), (1.0f - fx) * fy, fx * fy};
    const float* t = &m.texels[(size_t(cy) * size_t(m.width) + size_t(cx)) * 4];
    float low = kNoGround, high = -kNoGround;
    for (int k = 0; k < 4; ++k) {
        const Corner c = unpack(t[k]);
        out.ground = c.height < kNoGround;
        out.height += c.height * weigh[k];
        out.hold += out.ground ? float(c.low % 128) / 127.0f * weigh[k] : 0.0f;
        out.pit += (out.ground ? (c.low >= 128 ? 1.0f : 0.0f) : float(c.low) / 127.0f) * weigh[k];
        low = std::min(low, c.height), high = std::max(high, c.height);
    }
    out.range = high - low;
    return true;
}

Stand standOf(float y, float byCells, bool inside, const Place* drawn) {
    Stand s{inside ? byCells - y : 0.0f, std::fabs(byCells - y)};
    if (drawn && drawn->ground) {
        const float byDrawn = drawn->height - y;
        s.over = inside ? std::min(s.over, byDrawn) : byDrawn;
        if (!inside) s.off = std::fabs(byDrawn);
    }
    return s;
}

float roofShare(float over) {
    const float t = std::clamp((over - 10.0f) / 8.0f, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace uagfx::snowhold
