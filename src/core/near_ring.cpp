#include "core/near_ring.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>

namespace uagfx::nearring {
namespace {

std::string keyOf(const gnd::Lightmap& l) {
    std::string k(reinterpret_cast<const char*>(l.brightness), sizeof l.brightness);
    k.append(reinterpret_cast<const char*>(l.rgb), sizeof l.rgb);
    return k;
}

float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

Merged merge(const gnd::Ground& ours, const std::vector<Piece>& pieces) {
    Merged m;
    const int w = ours.width, h = ours.height;
    // each piece's first cell in our grid: its middle at ours plus its offset (the game's cells, two a ground cell)
    std::vector<int> px(pieces.size()), py(pieces.size());
    int minX = 0, minY = 0, maxX = w, maxY = h;
    for (size_t p = 0; p < pieces.size(); ++p) {
        const gnd::Ground& g = *pieces[p].g;
        px[p] = int(std::lround(float(w) * 0.5f + pieces[p].dx * 0.5f - float(g.width) * 0.5f));
        py[p] = int(std::lround(float(h) * 0.5f + pieces[p].dz * 0.5f - float(g.height) * 0.5f));
        minX = std::min(minX, px[p]), minY = std::min(minY, py[p]);
        maxX = std::max(maxX, px[p] + g.width), maxY = std::max(maxY, py[p] + g.height);
    }
    m.ox = -minX, m.oy = -minY;
    gnd::Ground& out = m.g;
    out.width = maxX - minX, out.height = maxY - minY, out.zoom = ours.zoom;
    gnd::Cell empty;
    for (float& v : empty.h) v = 0.0f;
    empty.top = empty.front = empty.right = -1;
    out.cells.assign(size_t(out.width) * size_t(out.height), empty);
    m.near.assign(out.cells.size(), 0);
    std::vector<uint8_t> taken(out.cells.size(), 0);
    // ours as they are: its textures, lightmaps and surfaces first, their indices kept
    out.textures = ours.textures;
    out.lightmaps = ours.lightmaps;
    out.surfaces = ours.surfaces;
    std::unordered_map<std::string, int> textureAt, lightmapAt;
    for (size_t t = 0; t < ours.textures.size(); ++t) textureAt.emplace(ours.textures[t], int(t));
    for (size_t l = 0; l < ours.lightmaps.size(); ++l) lightmapAt.emplace(keyOf(ours.lightmaps[l]), int(l));
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const size_t at = size_t(j + m.oy) * size_t(out.width) + size_t(i + m.ox);
            out.cells[at] = ours.cells[size_t(j) * size_t(w) + size_t(i)];
            taken[at] = 1;
        }
    for (size_t p = 0; p < pieces.size(); ++p) {
        const gnd::Ground& g = *pieces[p].g;
        std::vector<int> texture(g.textures.size()), lightmap(g.lightmaps.size());
        for (size_t t = 0; t < g.textures.size(); ++t) {
            const auto it = textureAt.emplace(g.textures[t], int(out.textures.size()));
            if (it.second) out.textures.push_back(g.textures[t]);
            texture[t] = it.first->second;
        }
        for (size_t l = 0; l < g.lightmaps.size(); ++l) {
            const auto it = lightmapAt.emplace(keyOf(g.lightmaps[l]), int(out.lightmaps.size()));
            if (it.second) out.lightmaps.push_back(g.lightmaps[l]);
            lightmap[l] = it.first->second;
        }
        const int surfaceBase = int(out.surfaces.size());
        for (gnd::Surface s : g.surfaces) {
            if (s.texture >= 0 && size_t(s.texture) < texture.size()) s.texture = int16_t(texture[size_t(s.texture)]);
            if (s.lightmap < lightmap.size()) s.lightmap = uint16_t(std::min(lightmap[s.lightmap], 0xFFFF));
            out.surfaces.push_back(s);
        }
        const auto rebased = [&](int32_t s) { return s >= 0 ? s + surfaceBase : -1; };
        for (int j = 0; j < g.height; ++j)
            for (int i = 0; i < g.width; ++i) {
                const gnd::Cell& c = g.cells[size_t(j) * size_t(g.width) + size_t(i)];
                if (c.top < 0) continue;
                const size_t at = size_t(py[p] + m.oy + j) * size_t(out.width) + size_t(px[p] + m.ox + i);
                if (taken[at]) continue;  // ours, or a neighbour's before it
                gnd::Cell n = c;
                for (float& v : n.h) v += pieces[p].lift;
                n.top = rebased(c.top), n.front = rebased(c.front), n.right = rebased(c.right);
                out.cells[at] = n;
                taken[at] = 1;
                m.near[at] = 1;
            }
    }
    return m;
}

void stitch(Merged& m, int cells) {
    gnd::Ground& g = m.g;
    const int w0 = m.ox, h0 = m.oy;  // our place in the merged grid: cells [w0, w1) x [h0, h1)
    int w1 = w0, h1 = h0;
    for (int j = 0; j < g.height; ++j)
        for (int i = 0; i < g.width; ++i) {
            const size_t at = size_t(j) * size_t(g.width) + size_t(i);
            if (!m.near[at] && g.cells[at].top >= 0) w1 = std::max(w1, i + 1), h1 = std::max(h1, j + 1);
        }
    if (w1 <= w0 || h1 <= h0 || cells <= 0) return;
    // our height at a grid point of our border: the mean of our cells' corners there
    const auto ourAt = [&](int gx, int gy) {
        float sum = 0;
        int n = 0;
        for (int dy = -1; dy <= 0; ++dy)
            for (int dx = -1; dx <= 0; ++dx) {
                const int ci = gx + dx, cj = gy + dy;
                if (ci < w0 || cj < h0 || ci >= w1 || cj >= h1) continue;
                const size_t at = size_t(cj) * size_t(g.width) + size_t(ci);
                if (m.near[at] || g.cells[at].top < 0) continue;
                sum += g.cells[at].h[(dx == -1 ? 1 : 0) | (dy == -1 ? 2 : 0)];
                ++n;
            }
        return n ? sum / float(n) : std::nanf("");
    };
    for (int j = 0; j < g.height; ++j)
        for (int i = 0; i < g.width; ++i) {
            const size_t at = size_t(j) * size_t(g.width) + size_t(i);
            if (!m.near[at]) continue;
            gnd::Cell& c = g.cells[at];
            for (int k = 0; k < 4; ++k) {
                const int gx = i + (k & 1), gy = j + (k >> 1);
                const int ex = std::clamp(gx, w0, w1), ey = std::clamp(gy, h0, h1);
                const int d = std::max(std::abs(gx - ex), std::abs(gy - ey));
                if (d >= cells) continue;
                const float edge = ourAt(ex, ey);
                if (std::isnan(edge)) continue;
                c.h[k] = edge + (c.h[k] - edge) * smooth(float(d) / float(cells));
            }
        }
}

gnd::Ground ringOnly(const Merged& m) {
    gnd::Ground g = m.g;
    for (size_t at = 0; at < g.cells.size(); ++at)
        if (!m.near[at]) g.cells[at].top = g.cells[at].front = g.cells[at].right = -1;
    return g;
}

void moveToOurs(terrain::Mesh& mesh, const Merged& m, const gnd::Ground& ours) {
    const float sx = -(float(m.ox) + float(ours.width) * 0.5f - float(m.g.width) * 0.5f) * m.g.zoom;
    const float sz = -(float(m.oy) + float(ours.height) * 0.5f - float(m.g.height) * 0.5f) * m.g.zoom;
    for (terrain::Vertex& v : mesh.vertices) v.pos[0] += sx, v.pos[2] += sz;
    for (terrain::Chunk& c : mesh.chunks) c.lo[0] += sx, c.hi[0] += sx, c.lo[2] += sz, c.hi[2] += sz;
}

}  // namespace uagfx::nearring
