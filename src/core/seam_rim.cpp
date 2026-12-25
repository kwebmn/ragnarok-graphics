#include "core/seam_rim.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <utility>

#include "core/land_rim.hpp"

namespace uagfx::seamrim {

terrain::Mesh over(const nearring::Merged& m, const gnd::Ground& ring, const terrain::Atlas& atlas, const Options& o) {
    terrain::Mesh out;
    const int w = m.g.width, h = m.g.height;
    const size_t n = w > 0 && h > 0 ? size_t(w) * size_t(h) : 0;
    if (!n || m.g.cells.size() < n || ring.cells.size() < n || ring.width != w || m.owner.size() < n) return out;
    const auto at = [w](int x, int y) { return size_t(y) * size_t(w) + size_t(x); };
    const auto in = [w, h](int x, int y) { return x >= 0 && y >= 0 && x < w && y < h; };
    // whose cell each is - a lower one's goes on over a higher's: ours, the neighbours' in their order, a gap's filled
    constexpr int16_t kNone = -1, kGap = INT16_MAX;
    std::vector<int16_t> rank(n, kNone);
    const auto dry = [&o](size_t i) {
        if (!o.surface || o.surface->size() < i * 4 + 4) return true;
        for (size_t k = 0; k < 4; ++k)
            if (std::isfinite((*o.surface)[i * 4 + k])) return false;
        return true;
    };
    for (size_t i = 0; i < n; ++i) {
        const int owner = m.owner[i];
        const bool filled = i < m.filled.size() && m.filled[i] != 0;
        if (filled && m.filled[i] == nearring::kGapPainted) continue;  // the maps' ground goes on into it already
        if (m.g.cells[i].top >= 0 && dry(i))
            rank[i] = filled ? kGap : owner == -1 ? int16_t(0) : owner >= 0 ? int16_t(owner + 1) : kNone;
    }
    // the ground goes on from a cell over its side to the next one: no step between the two
    const auto joined = [&](size_t a, size_t b, bool east) {  // b east of a, or north of it
        const gnd::Cell &p = m.g.cells[a], &q = m.g.cells[b];
        return std::fabs(p.h[east ? 1 : 2] - q.h[0]) <= kStepMost && std::fabs(p.h[3] - q.h[east ? 2 : 1]) <= kStepMost;
    };
    const landrim::Rim::Opens opens = [&](int x, int y, int nx, int ny) {
        const size_t a = at(std::min(x, nx), std::min(y, ny)), b = at(std::max(x, nx), std::max(y, ny));
        return joined(a, b, x != nx);
    };
    // the squares with a seam near, by whose cells it is laid over: the lowest first
    std::set<std::pair<int, int>> squares;  // the rank, the square's number
    const int across = (w + kSquare - 1) / kSquare;
    const auto near = [&](int x, int y, int16_t whose) {
        const int x0 = std::max(x - landrim::kReach, 0) / kSquare, x1 = std::min(x + landrim::kReach, w - 1) / kSquare;
        const int y0 = std::max(y - landrim::kReach, 0) / kSquare, y1 = std::min(y + landrim::kReach, h - 1) / kSquare;
        for (int sy = y0; sy <= y1; ++sy)
            for (int sx = x0; sx <= x1; ++sx) squares.insert({whose, sy * across + sx});
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int16_t mine = rank[at(x, y)];
            if (mine == kNone) continue;
            for (const bool east : {true, false}) {
                const int nx = x + (east ? 1 : 0), ny = y + (east ? 0 : 1);
                if (!in(nx, ny)) continue;
                const int16_t next = rank[at(nx, ny)];
                if (next == kNone || next == mine || !joined(at(x, y), at(nx, ny), east)) continue;
                near(mine > next ? x : nx, mine > next ? y : ny, std::max(mine, next));
            }
        }
    if (squares.empty() && m.over.empty()) return out;
    // one picture under several numbers (the maps' own lists): the first of its name
    std::vector<int> one(m.g.textures.size());
    std::map<std::string, int> names;
    for (size_t t = 0; t < m.g.textures.size(); ++t) one[t] = names.emplace(m.g.textures[t], int(t)).first->second;
    const auto alike = [&one](int a, int b) {
        if (a == b) return true;
        return a >= 0 && b >= 0 && size_t(a) < one.size() && size_t(b) < one.size() &&
               one[size_t(a)] == one[size_t(b)];
    };
    static const std::vector<uint8_t> kNoneTaken;
    const landrim::Shown drawn = nearring::shownOf(m, o.ourTaken ? *o.ourTaken : kNoneTaken);
    const landrim::Rim::Laid laid = nearring::laidOf(m);
    const float half[2] = {float(w) / 2.0f, float(h) / 2.0f};
    using Parts = std::map<int, std::pair<std::vector<terrain::Vertex>, std::vector<uint32_t>>>;  // by the picture
    // a picture over the cell (x, y) of the ring, `shows` of it at its corners, in the light of the ground there
    const auto lay = [&](Parts& parts, int x, int y, int picture, const float u[4], const float uv[4],
                         const float shows[4]) {
        const gnd::Cell& c = ring.cells[at(x, y)];
        if (c.top < 0 || size_t(c.top) >= ring.surfaces.size()) return;
        const int light = int(ring.surfaces[size_t(c.top)].lightmap);
        auto& [vertices, indices] = parts[picture];
        const uint32_t first = uint32_t(vertices.size());
        for (int k = 0; k < 4; ++k) {
            terrain::Vertex v{};
            v.pos[0] = (float(x + (k & 1)) - half[0]) * ring.zoom;
            v.pos[1] = v.plain = c.h[k];
            v.pos[2] = (float(y + (k >> 1)) - half[1]) * ring.zoom;
            v.normal[1] = -1.0f;
            v.uv[0] = u[k], v.uv[1] = uv[k];
            terrain::lightmapUv(atlas, light, float(k & 1), float(k >> 1), v.lm);
            v.color = (o.colour ? o.colour(x, y, k) & 0xFFFFFFu : 0xFFFFFFu) |
                      uint32_t(shows[k] * 255.0f + 0.5f) << 24;
            vertices.push_back(v);
        }
        for (const uint32_t k : {0u, 1u, 2u, 1u, 3u, 2u}) indices.push_back(first + k);  // as terrain::build's
    };
    const auto chunk = [&out](int ox, int oy, const Parts& parts) {
        if (parts.empty()) return;
        terrain::Chunk ch;
        ch.cellX = ox, ch.cellY = oy;
        ch.firstVertex = uint32_t(out.vertices.size()), ch.firstBatch = uint32_t(out.batches.size());
        for (int k = 0; k < 3; ++k) ch.lo[k] = 1e30f, ch.hi[k] = -1e30f;
        for (const auto& [picture, part] : parts) {
            const auto& [vertices, indices] = part;
            terrain::Batch b;
            b.texture = picture, b.layer = terrain::kRim;
            b.firstVertex = uint32_t(out.vertices.size()), b.vertexCount = uint32_t(vertices.size());
            b.firstIndex = uint32_t(out.indices.size()), b.indexCount = uint32_t(indices.size());
            for (const terrain::Vertex& v : vertices)
                for (int k = 0; k < 3; ++k)
                    ch.lo[k] = std::min(ch.lo[k], v.pos[k]), ch.hi[k] = std::max(ch.hi[k], v.pos[k]);
            out.vertices.insert(out.vertices.end(), vertices.begin(), vertices.end());
            out.indices.insert(out.indices.end(), indices.begin(), indices.end());
            out.batches.push_back(b);
        }
        ch.vertexCount = uint32_t(out.vertices.size()) - ch.firstVertex;
        ch.batchCount = uint32_t(out.batches.size()) - ch.firstBatch;
        out.chunks.push_back(ch);
    };
    // what one sees on a cell goes on from it: where more of another's shows over it already, that (a map's narrow
    // tongue between two others, ra_fild08's south: its makers' green border would cross ours over it to the third)
    std::map<size_t, landrim::Cell> seen;
    for (const auto& [whose, square] : squares) {
        const int ox = square % across * kSquare, oy = square / across * kSquare;
        const landrim::Shown lower = [&, whose = whose](int x, int y, landrim::Cell& cell) {
            if (!in(x, y)) return false;
            const int16_t r = rank[at(x, y)];
            if (r == kNone || r >= whose || !drawn(x - m.ox, y - m.oy, cell)) return false;
            if (const auto it = r > 0 ? seen.find(at(x, y)) : seen.end(); it != seen.end()) cell = it->second;
            return true;
        };
        const auto land = [&, whose = whose](int x, int y) {
            landrim::Cell cell;
            return in(x, y) && rank[at(x, y)] == whose && drawn(x - m.ox, y - m.oy, cell);
        };
        // 3.0.27-beta.64 (F157): as its makers would have laid it there - but for another's that shows over it
        const landrim::Rim::Laid goesOn = [&](int x, int y, int ex, int ey, landrim::Cell& cell) {
            return laid && !seen.count(at(ex, ey)) && laid(x - m.ox, y - m.oy, ex - m.ox, ey - m.oy, cell);
        };
        const landrim::Rim rim(lower, land, ox, oy, kSquare, opens, goesOn);
        Parts parts;
        for (const landrim::Rim::Quad& q : rim.quads) {
            const gnd::Cell& c = ring.cells[at(q.x, q.y)];
            if (c.top < 0 || size_t(c.top) >= ring.surfaces.size() ||
                alike(q.cell.texture, ring.surfaces[size_t(c.top)].texture))
                continue;
            float shows[4], all = 0.0f;
            for (int k = 0; k < 4; ++k) all += shows[k] = rim.shows(q.x + (k & 1), q.y + (k >> 1));
            if (all > 2.0f) seen[at(q.x, q.y)] = q.cell;
            lay(parts, q.x, q.y, q.cell.texture, q.cell.u, q.cell.v, shows);
        }
        chunk(ox, oy, parts);
    }
    // 3.0.27-beta.64 (core/gap_pictures): in a gap the one map's ground over the other's, a cell's lowest first
    std::vector<std::map<int, Parts>> levels;  // by the square, a level's before the next one's
    for (size_t k = 0, level = 0; k < m.over.size(); ++k) {
        const nearring::Merged::Over& each = m.over[k];
        level = k && m.over[k - 1].cell == each.cell ? level + 1 : 0;
        if (levels.size() <= level) levels.resize(level + 1);
        const int x = int(each.cell % uint32_t(w)), y = int(each.cell / uint32_t(w));
        lay(levels[level][y / kSquare * across + x / kSquare], x, y, each.surface.texture, each.surface.u,
            each.surface.v, each.shows);
    }
    for (const std::map<int, Parts>& level : levels)
        for (const auto& [square, parts] : level) chunk(square % across * kSquare, square / across * kSquare, parts);
    return out;
}

}  // namespace uagfx::seamrim
