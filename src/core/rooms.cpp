#include "core/rooms.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/outskirts.hpp"

namespace uagfx::rooms {

Map build(const gnd::Ground& g) {
    Map m;
    const int w = std::max(g.width, 0), h = std::max(g.height, 0);
    const size_t cells = size_t(w) * size_t(h);
    if (cells == 0 || g.cells.size() < cells) return m;
    m.width = w, m.height = h;
    m.zoom = g.zoom;
    m.room.assign(cells, 0);
    std::vector<uint8_t> isFloor(cells, 0);
    for (size_t i = 0; i < cells; ++i) {
        const gnd::Cell& c = g.cells[i];
        if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) continue;
        const int texture = g.surfaces[size_t(c.top)].texture;
        isFloor[i] = texture >= 0 && size_t(texture) < g.textures.size() &&
                     !outskirts::fillerTexture(g.textures[size_t(texture)]);
    }
    // the floors joined side to side
    struct Found {
        std::vector<uint32_t> cells;
    };
    std::vector<Found> found;
    std::vector<uint8_t> seen(cells, 0);
    std::vector<uint32_t> stack;
    for (size_t first = 0; first < cells; ++first) {
        if (!isFloor[first] || seen[first]) continue;
        Found f;
        stack.assign(1, uint32_t(first));
        seen[first] = 1;
        while (!stack.empty()) {
            const uint32_t k = stack.back();
            stack.pop_back();
            f.cells.push_back(k);
            const int x = int(k % uint32_t(w)), y = int(k / uint32_t(w));
            const int beside[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (const auto& d : beside) {
                const int nx = x + d[0], ny = y + d[1];
                if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                const size_t j = size_t(ny) * size_t(w) + size_t(nx);
                if (!isFloor[j] || seen[j]) continue;
                seen[j] = 1;
                stack.push_back(uint32_t(j));
            }
        }
        if (int(f.cells.size()) >= kLeastCells) found.push_back(std::move(f));
    }
    std::stable_sort(found.begin(), found.end(),
                     [](const Found& a, const Found& b) { return a.cells.size() > b.cells.size(); });
    if (found.size() > size_t(kMost)) found.resize(size_t(kMost));
    m.count = int(found.size());
    m.floor.assign(found.size() + 1, 0.0f);
    for (size_t r = 0; r < found.size(); ++r) {
        std::vector<float> ups;
        ups.reserve(found[r].cells.size());
        for (const uint32_t k : found[r].cells) {
            m.room[k] = uint8_t(r + 1);
            const float* c = g.cells[k].h;
            ups.push_back(-(c[0] + c[1] + c[2] + c[3]) * 0.25f);
        }
        std::nth_element(ups.begin(), ups.begin() + std::ptrdiff_t(ups.size() / 2), ups.end());
        m.floor[r + 1] = ups[ups.size() / 2];
    }
    // widened: a cell beside a room's takes its number (of two rooms' the larger one's - the lower number)
    m.widened = m.room;
    for (int pass = 0; pass < kWiden; ++pass) {
        const std::vector<uint8_t> was = m.widened;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const size_t i = size_t(y) * size_t(w) + size_t(x);
                if (was[i]) continue;
                uint8_t best = 0;
                const int beside[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (const auto& d : beside) {
                    const int nx = x + d[0], ny = y + d[1];
                    if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                    const uint8_t id = was[size_t(ny) * size_t(w) + size_t(nx)];
                    if (id && (!best || id < best)) best = id;
                }
                m.widened[i] = best;
            }
    }
    return m;
}

Map of(int width, int height, float zoom, const std::vector<uint16_t>& regions) {
    Map m;
    const size_t cells = size_t(std::max(width, 0)) * size_t(std::max(height, 0));
    if (cells == 0 || regions.size() != cells) return m;
    m.width = width, m.height = height;
    m.zoom = zoom;
    m.room.resize(cells);
    for (size_t i = 0; i < cells; ++i) m.room[i] = numberOf(regions[i]);
    // all of them outwards at once, a cell a round, the lower number first: as far from two it is the lower one's
    std::vector<std::vector<uint32_t>> byNumber(size_t(kMost) + 1);
    for (size_t i = 0; i < cells; ++i)
        if (m.room[i]) byNumber[m.room[i]].push_back(uint32_t(i)), m.count = std::max(m.count, int(m.room[i]));
    std::vector<uint32_t> out;
    out.reserve(cells);
    for (const std::vector<uint32_t>& mine : byNumber) out.insert(out.end(), mine.begin(), mine.end());
    m.widened = m.room;
    for (size_t at = 0; at < out.size(); ++at) {
        const int x = int(out[at] % uint32_t(width)), y = int(out[at] / uint32_t(width));
        const int beside[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (const auto& d : beside) {
            const int nx = x + d[0], ny = y + d[1];
            if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;
            const size_t j = size_t(ny) * size_t(width) + size_t(nx);
            if (m.widened[j]) continue;
            m.widened[j] = m.widened[out[at]];
            out.push_back(uint32_t(j));
        }
    }
    return m;
}

int roomAt(const Map& m, float x, float z) {
    if (m.width <= 0 || m.height <= 0 || !(m.zoom > 0.0f) || m.widened.size() < size_t(m.width) * size_t(m.height))
        return 0;
    const float cx = std::floor(x / m.zoom + float(m.width) * 0.5f);
    const float cz = std::floor(z / m.zoom + float(m.height) * 0.5f);
    if (!(cx >= 0.0f && cz >= 0.0f && cx < float(m.width) && cz < float(m.height))) return 0;
    return m.widened[size_t(cz) * size_t(m.width) + size_t(cx)];
}

int roomSeen(const Map& m, const float viewToWorld[12], float targetZ, int axisX, int axisZ) {
    const float z = targetZ > 0.0f ? targetZ : 0.0f;
    return roomAt(m, (z * viewToWorld[6] + viewToWorld[9]) * float(axisX),
                  (z * viewToWorld[8] + viewToWorld[11]) * float(axisZ));
}

int roomOfDraw(const Map& m, const uint8_t* vertices, size_t stride, uint32_t count, const float viewToWorld[12],
               float f0, float f1, float cx, float cy, int axisX, int axisZ) {
    if (!vertices || !count || stride < 16 || !(f0 > 0.0f) || !(f1 > 0.0f)) return 0;
    const uint32_t looked = std::min<uint32_t>(count, 4);
    const float* v = viewToWorld;
    float wx = 0.0f, wz = 0.0f;
    for (uint32_t k = 0; k < looked; ++k) {
        float c[4];
        std::memcpy(c, vertices + size_t(k) * stride, sizeof c);
        if (!(c[3] > 1e-6f)) return 0;
        const float depth = 1.0f / c[3];
        const float x = (c[0] - cx) * depth / f0, y = (c[1] - cy) * depth / f1;
        wx += v[9] + x * v[0] + y * v[3] + depth * v[6];
        wz += v[11] + x * v[2] + y * v[5] + depth * v[8];
    }
    return roomAt(m, wx / float(looked) * float(axisX), wz / float(looked) * float(axisZ));
}

}  // namespace uagfx::rooms
