#include "core/snow_hold.hpp"

#include <algorithm>
#include <cmath>

#include "core/outskirts.hpp"
#include "core/water.hpp"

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
    m.stride = w, m.rows = h + 1;  // 3.0.27-beta.53: the land's header under them, none yet
    m.texels.assign(size_t(w) * size_t(h + 1) * 4, 0.0f);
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

void addLand(Map& m, const terrain::Mesh& land, int width, int height) {
    if (m.empty() || m.landWidth > 0 || width <= 0 || height <= 0) return;
    // places in cells from our own map's first corner: the land's quads lie at whole ones
    const float halfW = float(width) * 0.5f, halfH = float(height) * 0.5f;
    const float ourX = m.originX - halfW, ourY = m.originY - halfH;
    const auto eachFace = [&](const auto& tell) {  // its ground's triangles seen from above: no curtain, no soft layer
        for (const terrain::Batch& b : land.batches) {
            if (b.layer != terrain::kGround) continue;
            for (uint32_t i = b.firstIndex; i + 2 < b.firstIndex + b.indexCount; i += 3) {
                const terrain::Vertex* v[3];
                float x[3], y[3];
                for (int k = 0; k < 3; ++k) {
                    v[k] = &land.vertices[b.firstVertex + land.indices[i + uint32_t(k)]];
                    x[k] = v[k]->pos[0] / m.side + halfW, y[k] = v[k]->pos[2] / m.side + halfH;
                }
                const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
                if (std::fabs(area) > 1e-3f) tell(v, x, y, area);
            }
        }
    };
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    eachFace([&](const terrain::Vertex* const*, const float* x, const float* y, float) {
        for (int k = 0; k < 3; ++k) {
            x0 = std::min(x0, x[k]), x1 = std::max(x1, x[k]);
            y0 = std::min(y0, y[k]), y1 = std::max(y1, y[k]);
        }
    });
    if (x1 <= x0 || y1 <= y0) return;
    constexpr float kStep = float(kLandCell), kNear = 1e-3f;
    const int left = int(std::floor(x0 / kStep)), low = int(std::floor(y0 / kStep));
    const int w = int(std::ceil(x1 / kStep)) - left, h = int(std::ceil(y1 / kStep)) - low;
    struct Point {
        float height = kNoGround, hold = 0.0f;
    };
    std::vector<Point> points(size_t(w + 1) * size_t(h + 1));
    const auto pointAt = [&](int i, int j) -> Point& { return points[size_t(j) * size_t(w + 1) + size_t(i)]; };
    // each corner of its cells under the triangle over it (the highest where two meet), its corners' normals between
    eachFace([&](const terrain::Vertex* const* v, const float* x, const float* y, float area) {
        const auto [fx, tx] = std::minmax({x[0], x[1], x[2]});
        const auto [fy, ty] = std::minmax({y[0], y[1], y[2]});
        for (int j = int(std::ceil(fy / kStep - kNear)); j <= int(std::floor(ty / kStep + kNear)); ++j)
            for (int i = int(std::ceil(fx / kStep - kNear)); i <= int(std::floor(tx / kStep + kNear)); ++i) {
                const float px = float(i) * kStep, py = float(j) * kStep;
                float share[3];
                for (int k = 0; k < 3; ++k) {
                    const int a = (k + 1) % 3, b = (k + 2) % 3;
                    share[k] = ((x[a] - px) * (y[b] - py) - (x[b] - px) * (y[a] - py)) / area;
                }
                if (std::min({share[0], share[1], share[2]}) < -kNear) continue;
                float at = 0.0f, n[3] = {0.0f, 0.0f, 0.0f};
                for (int k = 0; k < 3; ++k) {
                    at += share[k] * v[k]->pos[1];
                    for (int c = 0; c < 3; ++c) n[c] += share[k] * v[k]->normal[c];
                }
                Point& p = pointAt(i - left, j - low);
                if (at >= p.height) continue;  // up is -y
                const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                p.height = at;
                p.hold = l > 1e-6f ? std::clamp(-n[1] / l, 0.0f, 1.0f) : 1.0f;
            }
    });
    // the ground's own corners at a point of its grid: each cell of the four round it that has ground
    const auto eachOwn = [&](int gx, int gy, const auto& tell) {
        for (int k = 0; k < 4; ++k) {
            const int cx = gx - (k & 1), cy = gy - (k >> 1);
            if (cx < 0 || cy < 0 || cx >= m.width || cy >= m.height) continue;
            float& t = m.texels[(size_t(cy) * size_t(m.stride) + size_t(cx)) * 4 + size_t(k)];
            const Corner c = unpack(t);
            if (c.height < kNoGround) tell(t, c);
        }
    };
    const int baseX = int(std::lround(ourX)), baseY = int(std::lround(ourY));
    for (int j = 0; j <= h; ++j)
        for (int i = 0; i <= w; ++i) {
            Point& p = pointAt(i, j);
            const bool drawn = p.height < kNoGround;
            const float at = p.height;
            eachOwn((i + left) * kLandCell + baseX, (j + low) * kLandCell + baseY, [&](float&, const Corner& c) {
                if (drawn && std::fabs(c.height - at) > 1.0f) return;  // a step at the edge: each its own
                p.height = drawn ? at : std::min(p.height, c.height);
                p.hold = float(c.low % 128) / 127.0f;
            });
        }
    // along the ground's edge, between two of the land's corners: what the land holds there, both sides one
    for (int gy = 0; gy <= m.height; ++gy)
        for (int gx = 0; gx <= m.width; ++gx) {
            const int px = gx - baseX, py = gy - baseY;
            if (px % kLandCell == 0 && py % kLandCell == 0) continue;
            int own = 0;
            eachOwn(gx, gy, [&](float&, const Corner&) { ++own; });
            if (own == 0 || own == 4) continue;
            const float lx = float(px) / kStep - float(left), ly = float(py) / kStep - float(low);
            const int i = int(std::floor(lx)), j = int(std::floor(ly));
            if (i < 0 || j < 0 || i >= w || j >= h) continue;
            const float fx = lx - float(i), fy = ly - float(j);
            const float weigh[4] = {(1.0f - fx) * (1.0f - fy), fx * (1.0f - fy), (1.0f - fx) * fy, fx * fy};
            float at = 0.0f, hold = 0.0f;
            bool known = true;
            for (int k = 0; k < 4; ++k) {
                if (weigh[k] <= 0.0f) continue;
                const Point& p = pointAt(i + (k & 1), j + (k >> 1));
                known = known && p.height < kNoGround;
                at += p.height * weigh[k], hold += p.hold * weigh[k];
            }
            if (!known) continue;
            eachOwn(gx, gy, [&](float& t, const Corner& c) {
                if (std::fabs(c.height - at) < 3.0f) t = pack(c.height, in127(hold) + (c.low >= 128 ? 128 : 0));
            });
        }
    const int stride = std::max(m.width, w), rows = m.height + 1 + h;
    std::vector<float> texels(size_t(stride) * size_t(rows) * 4, 0.0f);
    for (int y = 0; y < m.height; ++y)
        std::copy_n(&m.texels[size_t(y) * size_t(m.stride) * 4], size_t(m.width) * 4,
                    &texels[size_t(y) * size_t(stride) * 4]);
    m.landWidth = w, m.landHeight = h;
    m.landX = -ourX / kStep - float(left), m.landY = -ourY / kStep - float(low);
    const float header[4] = {float(w), float(h), m.landX, m.landY};
    std::copy_n(header, 4, &texels[size_t(m.height) * size_t(stride) * 4]);
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            float* t = &texels[(size_t(m.height + 1 + j) * size_t(stride) + size_t(i)) * 4];
            bool known = true;
            for (int k = 0; k < 4; ++k) known = known && pointAt(i + (k & 1), j + (k >> 1)).height < kNoGround;
            for (int k = 0; k < 4; ++k) {
                const Point& p = pointAt(i + (k & 1), j + (k >> 1));
                t[k] = known ? pack(p.height, in127(p.hold)) : pack(kNoGround, 0);
            }
        }
    m.stride = stride, m.rows = rows;
    m.texels = std::move(texels);
}

namespace {

// a cell of either grid at (gx, gy) of its cells, its first row `row` of the texture; false: off it
bool cellAt(const Map& m, float gx, float gy, int row, int width, int height, Place& out) {
    const int cx = int(std::floor(gx)), cy = int(std::floor(gy));
    if (cx < 0 || cy < 0 || cx >= width || cy >= height) return false;
    const float fx = gx - float(cx), fy = gy - float(cy);
    const float weigh[4] = {(1.0f - fx) * (1.0f - fy), fx * (1.0f - fy), (1.0f - fx) * fy, fx * fy};
    const float* t = &m.texels[(size_t(row + cy) * size_t(m.stride) + size_t(cx)) * 4];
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

}  // namespace

bool at(const Map& m, float x, float z, Place& out) {
    out = Place{};
    if (m.empty() || m.texels.size() < size_t(m.stride) * size_t(m.rows) * 4) return false;
    const float gx = x / m.side + m.originX, gy = z / m.side + m.originY;
    const bool on = cellAt(m, gx, gy, 0, m.width, m.height, out);
    if (on && out.ground) return true;
    Place land;  // 3.0.27-beta.53
    constexpr float kStep = float(kLandCell);
    if (!cellAt(m, gx / kStep + m.landX, gy / kStep + m.landY, m.height + 1, m.landWidth, m.landHeight, land) ||
        !land.ground)
        return on;
    land.pit = out.pit;
    out = land;
    return true;
}

size_t addWaters(Map& m, const terrain::Mesh& water, size_t firstChunk, const std::vector<float>& frame, int width,
                 int height) {
    if (m.landWidth <= 0 || m.landHeight <= 0 || m.ownWidth > 0 || width <= 0 || height <= 0) return 0;
    const size_t first = size_t(m.rows) * size_t(m.stride);  // their first texel
    m.rows += (m.landHeight + 1) / 2;
    m.texels.reserve(size_t(m.rows) * size_t(m.stride) * 4);  // no more: grown by itself it would hold twice its size
    m.texels.resize(size_t(m.rows) * size_t(m.stride) * 4, kNoWater);
    m.ownWidth = width, m.ownHeight = height;
    constexpr float kNear = 1e-3f, kCell = float(kLandCell);
    size_t told = 0;
    // a triangle of a water, seen from above: its surface at the middles of the land's cells on it and on its edges,
    // row by row
    const auto lay = [&](const float* a, const float* b, const float* c) {
        const float* v[3] = {a, b, c};
        float x[3], y[3];  // in the land's cells from the first one's middle
        for (int k = 0; k < 3; ++k) {
            x[k] = (v[k][0] / m.side + m.originX) / kCell + m.landX - 0.5f;
            y[k] = (v[k][2] / m.side + m.originY) / kCell + m.landY - 0.5f;
        }
        const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
        if (std::fabs(area) < kNear) return;
        const float rise1 = v[1][1] - v[0][1], rise2 = v[2][1] - v[0][1];
        const float byX = (rise1 * (y[2] - y[0]) - rise2 * (y[1] - y[0])) / area;
        const float byY = (rise2 * (x[1] - x[0]) - rise1 * (x[2] - x[0])) / area;
        const auto [low, high] = std::minmax({y[0], y[1], y[2]});
        const int j0 = std::max(0, int(std::ceil(low - kNear)));
        const int j1 = std::min(m.landHeight - 1, int(std::floor(high + kNear)));
        for (int j = j0; j <= j1; ++j) {
            const float at = float(j);
            float from = 1e9f, to = -1e9f;  // where its sides cross the row
            for (int k = 0; k < 3; ++k) {
                const int n = (k + 1) % 3;
                if (std::fabs(y[n] - y[k]) < kNear || at < std::min(y[k], y[n]) - kNear ||
                    at > std::max(y[k], y[n]) + kNear)
                    continue;
                const float side = x[k] + (x[n] - x[k]) * std::clamp((at - y[k]) / (y[n] - y[k]), 0.0f, 1.0f);
                from = std::min(from, side), to = std::max(to, side);
            }
            const int i0 = std::max(0, int(std::ceil(from - kNear)));
            const int i1 = std::min(m.landWidth - 1, int(std::floor(to + kNear)));
            const size_t row = first + size_t(j / 2) * size_t(m.stride);
            for (int i = i0; i <= i1; ++i) {
                float& line = m.texels[(row + size_t(i / 2)) * 4 + size_t((j & 1) * 2 + (i & 1))];
                told += line >= kNoWater;
                const float level = v[0][1] + byX * (float(i) - x[0]) + byY * (at - y[0]);
                line = std::min(line, water::snowWaterLine(true, level));  // up is -y
            }
        }
    };
    for (size_t c = firstChunk; c < water.chunks.size(); ++c) {
        const terrain::Chunk& chunk = water.chunks[c];
        for (uint32_t k = chunk.firstBatch; k < chunk.firstBatch + chunk.batchCount; ++k) {
            const terrain::Batch& b = water.batches[k];
            const terrain::Vertex* v = water.vertices.data() + b.firstVertex;
            for (uint32_t i = b.firstIndex; i + 2 < b.firstIndex + b.indexCount; i += 3)
                lay(v[water.indices[i]].pos, v[water.indices[i + 1]].pos, v[water.indices[i + 2]].pos);
        }
    }
    for (size_t t = 0; t + 9 <= frame.size(); t += 9) lay(&frame[t], &frame[t + 3], &frame[t + 6]);
    return told;
}

float lineAt(const Map& m, float x, float z, float ours) {
    const float gx = x / m.side, gy = z / m.side;  // cells from our own map's middle
    if (m.ownWidth <= 0 ||
        (std::fabs(gx) * 2.0f <= float(m.ownWidth) && std::fabs(gy) * 2.0f <= float(m.ownHeight)))
        return ours;
    // from the land's first cell's middle: the four middles round the place
    const float ax = (gx + m.originX) / float(kLandCell) + m.landX - 0.5f;
    const float ay = (gy + m.originY) / float(kLandCell) + m.landY - 0.5f;
    const int cx = int(std::floor(ax)), cy = int(std::floor(ay));
    float sum = 0.0f, weigh = 0.0f;
    bool wet = false;  // the cell it lies in
    for (int k = 0; k < 4; ++k) {
        const int i = cx + (k & 1), j = cy + (k >> 1);
        if (i < 0 || j < 0 || i >= m.landWidth || j >= m.landHeight) continue;
        const size_t row = size_t(m.height + 1 + m.landHeight + j / 2);
        const float level = m.texels[(row * size_t(m.stride) + size_t(i / 2)) * 4 + size_t((j & 1) * 2 + (i & 1))];
        if (level >= kNoWater) continue;
        const float u = (k & 1) ? ax - float(cx) : 1.0f - (ax - float(cx));
        const float v = (k >> 1) ? ay - float(cy) : 1.0f - (ay - float(cy));
        sum += level * u * v, weigh += u * v;
        wet |= u >= 0.5f && v >= 0.5f;
    }
    return wet ? sum / weigh : kNoWater;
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
