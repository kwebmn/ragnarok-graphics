#include "core/ring_water.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "core/seam_carry.hpp"

namespace uagfx::ringwater {
namespace {

using nearring::Merged;

const float kNone = std::nanf("");

float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// a merged cell's sides: its neighbour's step, the two corners of the side as its own and as the neighbour's
struct Side {
    int dx, dy, own[2], theirs[2];
};
constexpr Side kSides[4] = {{-1, 0, {0, 2}, {1, 3}}, {1, 0, {1, 3}, {0, 2}},
                            {0, -1, {0, 1}, {2, 3}}, {0, 1, {2, 3}, {0, 1}}};

// the owners, a gap's filled cells the nearest piece's (a wave a cell at a time from the pieces' own)
std::vector<int16_t> ownersOf(const Merged& m) {
    const int W = m.g.width, H = m.g.height;
    std::vector<int16_t> owner(m.owner.begin(), m.owner.end());
    std::vector<size_t> queue;
    for (size_t i = 0; i < owner.size(); ++i)
        if (owner[i] >= 0 && m.g.cells[i].top >= 0) queue.push_back(i);
    for (size_t q = 0; q < queue.size(); ++q) {
        const int x = int(queue[q] % size_t(W)), y = int(queue[q] / size_t(W));
        for (const Side& s : kSides) {
            const int nx = x + s.dx, ny = y + s.dy;
            if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
            const size_t o = size_t(ny) * size_t(W) + size_t(nx);
            if (owner[o] != -2 || o >= m.filled.size() || !m.filled[o]) continue;
            owner[o] = owner[queue[q]];
            queue.push_back(o);
        }
    }
    return owner;
}

const Level kDry{std::nanf(""), 0.0f};

}  // namespace

std::vector<uint8_t> wetCells(const Merged& m, const std::vector<Level>& pieces, const Level& ours) {
    std::vector<uint8_t> wet(m.g.cells.size(), 0);
    if (m.owner.size() < wet.size()) return wet;
    for (size_t i = 0; i < wet.size(); ++i) {
        const gnd::Cell& c = m.g.cells[i];
        const int o = m.owner[i];
        if (c.top < 0 || o < -1) continue;
        const Level& l = o == -1 ? ours : size_t(o) < pieces.size() ? pieces[size_t(o)] : kDry;
        if (!std::isfinite(l.y)) continue;
        for (const float v : c.h)
            if (v > l.y - l.waves) wet[i] = 1;  // up is -y: under it
    }
    return wet;
}

Waters over(const Merged& m, const std::vector<uint8_t>& wet, const std::vector<Level>& pieces, const Level& ours) {
    Waters out;
    const int W = m.g.width, H = m.g.height;
    const size_t n = W > 0 && H > 0 ? size_t(W) * size_t(H) : 0;
    if (!n || m.g.cells.size() < n || m.owner.size() < n || wet.size() < n) return out;
    out.surface.assign(n * 4, kNone);
    const std::vector<gnd::Cell>& cells = m.g.cells;
    const std::vector<int16_t> owner = ownersOf(m);
    const auto hasWater = [&](size_t i) { return std::isfinite(out.surface[i * 4]); };
    if (std::isfinite(ours.y))
        for (size_t i = 0; i < n; ++i)
            if (owner[i] == -1 && wet[i])
                for (size_t k = 0; k < 4; ++k) out.surface[i * 4 + k] = ours.y;

    std::vector<size_t> order;  // the highest water first; one with none has its say before them all: dry
    std::vector<uint8_t> done(m.rects.size(), 1);
    for (size_t p = 0; p < m.rects.size(); ++p)
        if (p < pieces.size() && std::isfinite(pieces[p].y)) order.push_back(p), done[p] = 0;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return pieces[a].y < pieces[b].y; });

    std::vector<uint8_t> counted(n, 0);  // the cells looked at for the fallen pools (each its owner's alone)
    for (const size_t p : order) {
        const float level = pieces[p].y;
        // its points: its rectangle's and the widest gap's round it
        const Merged::Rect& r = m.rects[p];
        const int x0 = std::max(r.x0 - nearring::kGapFill, 0), y0 = std::max(r.y0 - nearring::kGapFill, 0);
        const int x1 = std::min(r.x1 + nearring::kGapFill, W), y1 = std::min(r.y1 + nearring::kGapFill, H);
        done[p] = 1;
        if (x1 <= x0 || y1 <= y0) continue;
        const int w = x1 - x0 + 1, h = y1 - y0 + 1;
        const auto pointOf = [&](int x, int y, int k) {  // a merged cell's corner
            return size_t(y + (k >> 1) - y0) * size_t(w) + size_t(x + (k & 1) - x0);
        };
        const auto isIts = [&](size_t i) { return owner[i] == int16_t(p) && cells[i].top >= 0; };
        const auto eachOfIts = [&](const auto& f) {
            for (int y = y0; y < y1; ++y)
                for (int x = x0; x < x1; ++x) {
                    const size_t i = size_t(y) * size_t(W) + size_t(x);
                    if (isIts(i)) f(i, x, y);
                }
        };

        // the surface's change at its seam points: `by` whose word goes first - ours 3, a neighbour's 2, the dry
        // ground's 1; of two alike the higher surface
        std::vector<float> change(size_t(w) * size_t(h), kNone), surface;
        std::vector<uint8_t> rank(change.size(), 0), mine(change.size(), 0);
        const auto seed = [&](size_t point, float surface, uint8_t by) {
            const float c = surface - level;
            if (by > rank[point]) rank[point] = by, change[point] = c;
            else if (by == rank[point]) change[point] = std::min(change[point], c);
        };
        // its cells with a side to another's done already: the ground at its two corners, the lower and the higher of
        // both, that one's surface over them - `f` (its cell, its place, the side, the other's cell)
        struct Seam {
            float low[2], high[2], across[2];
            bool meets;  // the other's water stands over the ground there
        };
        const auto eachSeam = [&](size_t i, int x, int y, const auto& f) {
            for (const Side& s : kSides) {
                const int nx = x + s.dx, ny = y + s.dy;
                if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                const size_t o = size_t(ny) * size_t(W) + size_t(nx);
                if (owner[o] == int16_t(p) || owner[o] < -1 || cells[o].top < 0) continue;
                if (owner[o] >= 0 && !done[size_t(owner[o])]) continue;  // a lower one: it comes up to this one's
                Seam e;
                for (int q = 0; q < 2; ++q) {
                    const float a = cells[i].h[s.own[q]], b = cells[o].h[s.theirs[q]];
                    e.low[q] = std::max(a, b), e.high[q] = std::min(a, b);  // up is -y
                    e.across[q] = out.surface[o * 4 + size_t(s.theirs[q])];
                }
                e.meets = hasWater(o) && (e.low[0] > e.across[0] || e.low[1] > e.across[1]);
                f(s, o, e);
            }
        };
        std::vector<size_t> letIn;  // its cells a water across comes in to
        eachOfIts([&](size_t i, int x, int y) {
            for (int k = 0; k < 4; ++k) mine[pointOf(x, y, k)] = 1;
            eachSeam(i, x, y, [&](const Side& s, size_t o, const Seam& e) {
                if (e.meets) {
                    for (int q = 0; q < 2; ++q) seed(pointOf(x, y, s.own[q]), e.across[q], owner[o] == -1 ? 3 : 2);
                    letIn.push_back(i);
                } else if (wet[i]) {
                    // 3.0.27-beta.48: and by a water ending there with no depth (our river's bed up to its surface at
                    // ein_fild04's edge, Einbroch's water 12 over it)
                    for (int q = 0; q < 2; ++q)
                        if (e.low[q] > level) seed(pointOf(x, y, s.own[q]), std::max(e.high[q], level), 1);
                }
            });
        });

        const auto carryChange = [&] {
            surface.assign(change.size(), level);
            if (std::none_of(change.begin(), change.end(),
                             [](float c) { return std::isfinite(c) && std::fabs(c) > 0.01f; }))
                return;
            const nearring::Carried carried = nearring::carry(change, mine, w, h, nearring::kBorderMost);
            for (size_t o = 0; o < surface.size(); ++o)
                if (std::isfinite(carried.change[o]))
                    surface[o] += carried.change[o] *
                                  (1.0f - smooth(carried.distance[o] / float(nearring::kBorderMost)));
        };
        const auto lay = [&](size_t i, int x, int y) {
            for (int k = 0; k < 4; ++k) out.surface[i * 4 + size_t(k)] = surface[pointOf(x, y, k)];
        };
        const auto under = [&](size_t i, int x, int y, float by) {  // a corner deeper than `by` under the surface
            for (int k = 0; k < 4; ++k)
                if (cells[i].h[k] > surface[pointOf(x, y, k)] + by) return true;
            return false;
        };
        std::vector<size_t> queue;  // its cells with the water over them
        size_t flooded = 0, dried = 0;
        const auto floodTo = [&](size_t i, int x, int y) {
            if (hasWater(i) || !under(i, x, y, kFloodLeast)) return;
            lay(i, x, y);
            ++flooded;
            queue.push_back(i);
        };
        const auto run = [&] {
            for (const size_t i : queue)
                for (size_t k = 0; k < 4; ++k) out.surface[i * 4 + k] = kNone;
            queue.clear();
            flooded = dried = 0;
            eachOfIts([&](size_t i, int x, int y) {
                if (!wet[i]) return;
                if (!under(i, x, y, -pieces[p].waves)) {
                    ++dried;
                    return;
                }
                lay(i, x, y);
                queue.push_back(i);
            });
            for (const size_t i : letIn) floodTo(i, int(i % size_t(W)), int(i / size_t(W)));
            for (size_t q = 0; q < queue.size(); ++q) {
                const size_t i = queue[q];
                const int x = int(i % size_t(W)), y = int(i / size_t(W));
                for (const Side& s : kSides) {
                    const int nx = x + s.dx, ny = y + s.dy;
                    if (nx < x0 || ny < y0 || nx >= x1 || ny >= y1) continue;
                    const size_t o = size_t(ny) * size_t(W) + size_t(nx);
                    if (!isIts(o) || hasWater(o)) continue;
                    bool through = false;
                    for (int e = 0; e < 2; ++e)
                        through = through || std::max(cells[i].h[s.own[e]], cells[o].h[s.theirs[e]]) >
                                                 surface[pointOf(x, y, s.own[e])] + kFloodLeast;
                    if (through) floodTo(o, nx, ny);
                }
            }
        };
        carryChange();
        run();
        // 3.0.27-beta.48 (yuno_fild03 by yuno_fild02, einbech by Einbroch's channel): where it ran over cells the
        // easing laid under it, or stands raised to a water across elsewhere, it may end over a lower dry ground too -
        // known only now: down to that ground as well, and run once more
        std::vector<std::pair<size_t, float>> hangs;
        for (const size_t i : queue) {
            const int x = int(i % size_t(W)), y = int(i / size_t(W));
            eachSeam(i, x, y, [&](const Side& s, size_t, const Seam& e) {
                if (e.meets) return;
                for (int q = 0; q < 2; ++q) {
                    const size_t point = pointOf(x, y, s.own[q]);
                    if (e.low[q] > surface[point] + kFloodLeast)
                        hangs.emplace_back(point, std::max(e.high[q], surface[point]));
                }
            });
        }
        if (!hangs.empty()) {
            for (const auto& [point, down] : hangs) seed(point, down, 1);
            carryChange();
            run();
        }
        std::vector<size_t> pool;
        for (const size_t from : queue) {  // 3.0.27-beta.52: its pieces of water, the fallen ones (kFallen)
            if (counted[from]) continue;
            pool.assign(1, from);
            counted[from] = 1;
            size_t down = 0;
            float steepest = 0.0f;
            bool meets = false;
            for (size_t q = 0; q < pool.size(); ++q) {
                const size_t i = pool[q];
                const float* s = &out.surface[i * 4];
                down += (s[0] + s[1] + s[2] + s[3]) * 0.25f > level + kFallen ? 1 : 0;
                steepest = std::max({steepest, std::fabs(s[1] - s[0]), std::fabs(s[3] - s[2]), std::fabs(s[2] - s[0]),
                                     std::fabs(s[3] - s[1])});
                const int x = int(i % size_t(W)), y = int(i / size_t(W));
                for (const Side& side : kSides) {
                    const int nx = x + side.dx, ny = y + side.dy;
                    if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                    const size_t o = size_t(ny) * size_t(W) + size_t(nx);
                    if (owner[o] != int16_t(p)) {  // another's water there, or a lower one's to come
                        meets = meets || hasWater(o) || (owner[o] >= 0 && !done[size_t(owner[o])] && wet[o]);
                    } else if (hasWater(o) && !counted[o]) {
                        counted[o] = 1;
                        pool.push_back(o);
                    }
                }
            }
            if (meets || down * 2 <= pool.size() || steepest <= kSteepest) continue;
            for (const size_t i : pool) {
                for (size_t k = 0; k < 4; ++k) out.surface[i * 4 + k] = kNone;
                if (!wet[i]) --flooded;
            }
            out.fallen += pool.size();
        }
        out.flooded += flooded, out.dried += dried;
    }
    return out;
}

float surfaceAt(const nearring::Merged& m, const std::vector<float>& surface, int x, int y, int k, int& of) {
    of = -2;
    if (x < 0 || y < 0 || x >= m.g.width || y >= m.g.height) return std::numeric_limits<float>::quiet_NaN();
    const size_t at = size_t(y) * size_t(m.g.width) + size_t(x);
    if (at < m.owner.size()) of = int(m.owner[at]);
    return at * 4 + size_t(k) < surface.size() ? surface[at * 4 + size_t(k)]
                                                : std::numeric_limits<float>::quiet_NaN();
}

terrain::Mesh meshOf(const Merged& m, const gnd::Ground& ours, const std::vector<float>& surface) {
    terrain::Mesh out;
    const int W = m.g.width, H = m.g.height;
    const size_t n = W > 0 && H > 0 ? size_t(W) * size_t(H) : 0;
    if (!n || m.owner.size() < n || surface.size() < n * 4) return out;
    const float zoom = ours.zoom > 0.0f ? ours.zoom : m.g.zoom;
    // each cell left to lay: 1 level (joined with its like), 2 a quad of its own
    std::vector<uint8_t> left(n, 0);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const size_t i = size_t(y) * size_t(W) + size_t(x);
            const float* s = &surface[i * 4];
            if (m.owner[i] == -1 || !std::isfinite(s[0])) continue;
            const bool level = std::max({s[0], s[1], s[2], s[3]}) - std::min({s[0], s[1], s[2], s[3]}) < 0.01f;
            const int ox = x - m.ox, oy = y - m.oy;
            const bool byOurs = ox >= -1 && oy >= -1 && ox <= ours.width && oy <= ours.height;
            left[i] = level && !byOurs ? 1 : 2;
        }
    const auto lineAfter = [](int first, int v, int cells) {  // the next cell past v on a multiple in ours
        const int c = v - first;
        return (c >= 0 ? c / cells : -((cells - 1 - c) / cells)) * cells + cells + first;
    };
    for (int cy0 = 0, cy1 = 0; cy0 < H; cy0 = cy1) {
        cy1 = std::min(lineAfter(m.oy, cy0, nearring::kWaterChunk), H);
        for (int cx0 = 0, cx1 = 0; cx0 < W; cx0 = cx1) {
            cx1 = std::min(lineAfter(m.ox, cx0, nearring::kWaterChunk), W);
            terrain::Chunk ch;
            ch.cellX = cx0, ch.cellY = cy0;
            ch.firstVertex = uint32_t(out.vertices.size());
            ch.firstBatch = uint32_t(out.batches.size());
            terrain::Batch b;
            b.texture = 0;
            b.firstVertex = ch.firstVertex;
            b.firstIndex = uint32_t(out.indices.size());
            const auto quad = [&](int qx0, int qy0, int qx1, int qy1, const float (&s)[4]) {
                const uint32_t first = uint32_t(out.vertices.size()) - b.firstVertex;
                for (int k = 0; k < 4; ++k) {  // (x0, y0), (x1, y0), (x0, y1), (x1, y1) as terrain::water's
                    const int cx = (k & 1 ? qx1 : qx0) - m.ox, cy = (k >> 1 ? qy1 : qy0) - m.oy;
                    terrain::Vertex v{};
                    v.pos[0] = (float(cx) - float(ours.width) * 0.5f) * zoom;
                    v.pos[1] = s[k];
                    v.pos[2] = (float(cy) - float(ours.height) * 0.5f) * zoom;
                    v.plain = v.pos[1];
                    v.normal[1] = -1.0f;
                    v.uv[0] = float(cx) * 0.25f;
                    v.uv[1] = float(cy) * 0.25f;
                    v.color = 0x90FFFFFFu;
                    out.vertices.push_back(v);
                }
                for (uint32_t k : {0u, 1u, 2u, 2u, 1u, 3u}) out.indices.push_back(first + k);
            };
            for (int qy = cy0; qy < cy1; ++qy)
                for (int qx = cx0; qx < cx1; ++qx) {
                    const size_t i = size_t(qy) * size_t(W) + size_t(qx);
                    if (!left[i]) continue;
                    const float* own = &surface[i * 4];
                    if (left[i] == 2) {
                        quad(qx, qy, qx + 1, qy + 1, {own[0], own[1], own[2], own[3]});
                        continue;
                    }
                    const float y = own[0];
                    const auto alike = [&](int x, int row) {
                        const size_t a = size_t(row) * size_t(W) + size_t(x);
                        return left[a] == 1 && std::fabs(surface[a * 4] - y) < 0.01f;
                    };
                    // the widest run, then as many rows of it as are alike, within its block
                    const int bx1 = std::min(cx1, lineAfter(m.ox, qx, nearring::kWaterRun));
                    const int by1 = std::min(cy1, lineAfter(m.oy, qy, nearring::kWaterRun));
                    int ex = qx + 1, ey = qy + 1;
                    while (ex < bx1 && alike(ex, qy)) ++ex;
                    for (bool whole = true; whole && ey < by1;) {
                        for (int x = qx; x < ex && whole; ++x) whole = alike(x, ey);
                        if (whole) ++ey;
                    }
                    for (int row = qy; row < ey; ++row)
                        for (int x = qx; x < ex; ++x) left[size_t(row) * size_t(W) + size_t(x)] = 0;
                    quad(qx, qy, ex, ey, {y, y, y, y});
                }
            b.vertexCount = uint32_t(out.vertices.size()) - b.firstVertex;
            b.indexCount = uint32_t(out.indices.size()) - b.firstIndex;
            if (!b.vertexCount) continue;
            ch.vertexCount = b.vertexCount;
            ch.batchCount = 1;
            for (int a = 0; a < 3; ++a) ch.lo[a] = 1e30f, ch.hi[a] = -1e30f;
            for (uint32_t k = b.firstVertex; k < b.firstVertex + b.vertexCount; ++k)
                for (int a = 0; a < 3; ++a) {
                    ch.lo[a] = std::min(ch.lo[a], out.vertices[k].pos[a]);
                    ch.hi[a] = std::max(ch.hi[a], out.vertices[k].pos[a]);
                }
            out.batches.push_back(b);
            out.chunks.push_back(ch);
        }
    }
    return out;
}

}  // namespace uagfx::ringwater
