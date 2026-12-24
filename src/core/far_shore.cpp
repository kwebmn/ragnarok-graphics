#include "core/far_shore.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace uagfx::farshore {
namespace {

constexpr int kC = outskirts::kChunkCells;
constexpr float kNone = std::numeric_limits<float>::lowest();

int chunkOf(int v) { return v >= 0 ? v / kC : -((kC - 1 - v) / kC); }

struct Box {
    int x0, y0, x1, y1;
    bool operator==(const Box& o) const { return x0 == o.x0 && y0 == o.y0 && x1 == o.x1 && y1 == o.y1; }
};
// a triangle of the world by its corners' places in cells from (fromX, fromY) of our grid; the box of cells it is in
struct Flat {
    float x[3], y[3], area;
    Box in;
    Flat(const float* a, const float* b, const float* c, const gnd::Ground& ours, int fromX, int fromY) {
        const float* p[3] = {a, b, c};
        for (int k = 0; k < 3; ++k) {
            x[k] = p[k][0] / ours.zoom + 0.5f * float(ours.width) - float(fromX);
            y[k] = p[k][2] / ours.zoom + 0.5f * float(ours.height) - float(fromY);
        }
        area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
        const auto first = [](const float* v) { return int(std::floor(std::min({v[0], v[1], v[2]}) + 1e-3f)); };
        const auto past = [](const float* v) { return int(std::ceil(std::max({v[0], v[1], v[2]}) - 1e-3f)); };
        in = {first(x), first(y), past(x), past(y)};
    }
    bool upright() const { return std::fabs(area) < 1e-3f; }  // a skirt's, a curtain's
    // the shares of the first two corners in a place on it (the third's the rest); false: not on it
    bool sharesAt(float px, float py, float& u, float& v) const {
        u = ((x[1] - px) * (y[2] - py) - (x[2] - px) * (y[1] - py)) / area;
        v = ((x[2] - px) * (y[0] - py) - (x[0] - px) * (y[2] - py)) / area;
        return u >= -1e-3f && v >= -1e-3f && 1.0f - u - v >= -1e-3f;
    }
};

// a sheet's height at a corner of its map
float heightAt(const Sheet& s, int i, int j) {
    return s.top.empty() ? s.level : s.top[size_t(j) * size_t(s.width + 1) + size_t(i)];
}

// The land as it is drawn under the sheets, a chunk at a time when first asked for
class Drawn {
public:
    Drawn(const gnd::Ground& ours, const terrain::Mesh& land, size_t firstChunk, const std::vector<float>& frame,
          int ring)
        : ours_(ours), land_(land), ring_(ring), x0_(chunkOf(-ring)), y0_(chunkOf(-ring)),
          w_(chunkOf(ours.width + ring) + 1 - x0_), h_(chunkOf(ours.height + ring) + 1 - y0_),
          chunks_(size_t(w_) * size_t(h_)) {
        for (size_t i = 0; i + 9 <= frame.size(); i += 9) {  // two triangles a box
            const Flat t(&frame[i], &frame[i + 3], &frame[i + 6], ours, 0, 0);
            if (frame_.empty() || !(frame_.back() == t.in)) frame_.push_back(t.in);
        }
        for (size_t k = firstChunk; k < land.chunks.size(); ++k)
            if (Chunk* c = chunkAt(land.chunks[k].cellX, land.chunks[k].cellY)) c->of = &land.chunks[k];
    }
    // how deep the land drawn on a cell lies under the water of `s` there at its deepest corner (the sheet's level, or
    // the corner's own height where it runs out), `quad` the width of the quads there; kNone: no land, or the sea's
    // frame over it
    float under(const Sheet& s, int x, int y, int& quad) {
        Chunk* c = chunkAt(x, y);
        if (!c || !c->of) return kNone;
        if (c->on.empty()) make(*c);
        quad = c->quad;
        const int i = x - c->of->cellX, j = y - c->of->cellY;
        if (!c->on[size_t(j) * size_t(kC) + size_t(i)]) return kNone;
        float most = kNone;
        for (int k = 0; k < 4; ++k) {
            const float h = c->corners[size_t(j + (k >> 1)) * size_t(kSide) + size_t(i + (k & 1))];
            most = std::max(most, h - heightAt(s, x + (k & 1) - s.x0, y + (k >> 1) - s.y0));
        }
        return most;
    }

private:
    static constexpr int kSide = kC + 1;
    struct Chunk {
        const terrain::Chunk* of = nullptr;
        int quad = 0;
        std::vector<float> corners;  // kSide x kSide, their heights
        std::vector<uint8_t> on;     // kC x kC: the land drawn on it, no frame over it
    };
    Chunk* chunkAt(int x, int y) {
        const int i = chunkOf(x) - x0_, j = chunkOf(y) - y0_;
        return i < 0 || j < 0 || i >= w_ || j >= h_ ? nullptr : &chunks_[size_t(j) * size_t(w_) + size_t(i)];
    }
    void make(Chunk& c) {
        const terrain::Chunk& of = *c.of;
        c.quad = outskirts::quadStepOf(ours_.width, ours_.height, ring_, of.cellX, of.cellY);
        // a cell of a quad lies on one of its triangles or is cut along its own diagonal: its deepest place is one of
        // its corners (the water's own points on a quad's sides lie at the level, not under it)
        std::vector<float>& corners = c.corners;
        std::vector<uint8_t>& on = c.on;
        corners.assign(size_t(kSide) * size_t(kSide), kNone);
        on.assign(size_t(kC) * size_t(kC), 0);
        const auto mark = [&on](const Box& b, int fromX, int fromY, uint8_t as) {  // its cells within the chunk
            for (int y = std::max(b.y0 - fromY, 0); y < std::min(b.y1 - fromY, kC); ++y)
                for (int x = std::max(b.x0 - fromX, 0); x < std::min(b.x1 - fromX, kC); ++x)
                    on[size_t(y) * size_t(kC) + size_t(x)] = as;
        };
        for (uint32_t k = of.firstBatch; k < of.firstBatch + of.batchCount; ++k) {
            const terrain::Batch& b = land_.batches[k];
            if (b.layer != terrain::kGround) continue;
            for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
                const auto pos = [&](uint32_t n) {
                    return land_.vertices[size_t(b.firstVertex) + size_t(land_.indices[i + n])].pos;
                };
                const float *p0 = pos(0), *p1 = pos(1), *p2 = pos(2);
                const Flat t(p0, p1, p2, ours_, of.cellX, of.cellY);
                if (t.upright()) continue;
                mark(t.in, 0, 0, 1);  // a quad's triangles fill it: their boxes together are its cells
                for (int y = std::max(t.in.y0, 0); y <= std::min(t.in.y1, kC); ++y)
                    for (int x = std::max(t.in.x0, 0); x <= std::min(t.in.x1, kC); ++x) {
                        float u = 0, v = 0;
                        if (!t.sharesAt(float(x), float(y), u, v)) continue;
                        corners[size_t(y) * size_t(kSide) + size_t(x)] =
                            u * p0[1] + v * p1[1] + (1.0f - u - v) * p2[1];
                    }
            }
        }
        for (const Box& b : frame_) mark(b, of.cellX, of.cellY, 0);
    }

    const gnd::Ground& ours_;
    const terrain::Mesh& land_;
    std::vector<Box> frame_;            // the sea's, its boxes
    const int ring_, x0_, y0_, w_, h_;  // the first chunk's place, how many
    std::vector<Chunk> chunks_;
};

}  // namespace

size_t cut(std::vector<Sheet>& sheets, const gnd::Ground& ours, const terrain::Mesh& land, size_t firstChunk,
           int ring) {
    if (ours.zoom <= 0.0f) return 0;
    const std::vector<float> noFrame;  // Drawn keeps it by reference
    Drawn drawn(ours, land, firstChunk, noFrame, ring);
    size_t taken = 0;
    for (Sheet& s : sheets) {
        if (s.width <= 0 || s.height <= 0 || s.wet.size() != size_t(s.width) * size_t(s.height)) continue;
        for (int y = 0; y < s.height; ++y)
            for (int x = 0; x < s.width; ++x) {
                uint8_t& wet = s.wet[size_t(y) * size_t(s.width) + size_t(x)];
                int quad = 0;
                if (!wet || drawn.under(s, s.x0 + x, s.y0 + y, quad) != kNone) continue;
                wet = 0, ++taken;
            }
    }
    return taken;
}

size_t runOut(std::vector<Sheet>& sheets, const outskirts::Runs& runs) {
    size_t changed = 0;
    for (Sheet& s : sheets) {
        s.top.clear();
        if (runs.top.empty() || s.width <= 0 || s.height <= 0) continue;
        std::vector<float> top;
        top.reserve((size_t(s.width) + 1) * (size_t(s.height) + 1));
        size_t moved = 0;
        for (int y = 0; y <= s.height; ++y)
            for (int x = 0; x <= s.width; ++x) {
                top.push_back(runs.at(s.x0 + x, s.y0 + y, s.level));
                moved += std::fabs(top.back() - s.level) > 0.01f ? 1 : 0;
            }
        if (moved) s.top = std::move(top);
        changed += moved;
    }
    return changed;
}

size_t grow(std::vector<Sheet>& sheets, const gnd::Ground& ours, const terrain::Mesh& land, size_t firstChunk,
            const std::vector<float>& frame, int ring, const std::function<bool(int x, int y)>& sunk) {
    if (ours.zoom <= 0.0f || sheets.size() > size_t(std::numeric_limits<int16_t>::max())) return 0;
    // the box of our grid the sheets have within the land's reach
    int x0 = ours.width + ring, y0 = ours.height + ring, x1 = -ring, y1 = -ring;
    for (const Sheet& s : sheets) {
        if (s.width <= 0 || s.height <= 0 || s.wet.size() != size_t(s.width) * size_t(s.height)) return 0;
        x0 = std::min(x0, std::max(s.x0, -ring)), y0 = std::min(y0, std::max(s.y0, -ring));
        x1 = std::max(x1, std::min(s.x0 + s.width, ours.width + ring));
        y1 = std::max(y1, std::min(s.y0 + s.height, ours.height + ring));
    }
    if (x0 >= x1 || y0 >= y1) return 0;
    const int w = x1 - x0, h = y1 - y0;
    const auto at = [x0, y0, w](int x, int y) { return size_t(y - y0) * size_t(w) + size_t(x - x0); };
    std::vector<int16_t> whose(size_t(w) * size_t(h), -1);  // the sheet over a cell, of two the higher
    std::vector<size_t> now, next;
    for (size_t k = 0; k < sheets.size(); ++k) {
        const Sheet& s = sheets[k];
        for (int y = std::max(y0, s.y0); y < std::min(y1, s.y0 + s.height); ++y)
            for (int x = std::max(x0, s.x0); x < std::min(x1, s.x0 + s.width); ++x) {
                if (!s.wet[size_t(y - s.y0) * size_t(s.width) + size_t(x - s.x0)]) continue;
                int16_t& on = whose[at(x, y)];
                if (on < 0) now.push_back(at(x, y));
                if (on < 0 || s.level < sheets[size_t(on)].level) on = int16_t(k);  // up is -y
            }
    }
    Drawn drawn(ours, land, firstChunk, frame, ring);
    size_t grown = 0;
    for (int step = 1; !now.empty() && step <= outskirts::kQuadMost; ++step) {
        next.clear();
        for (const size_t from : now) {
            const int16_t k = whose[from];
            Sheet& s = sheets[size_t(k)];
            const int cx = int(from % size_t(w)) + x0, cy = int(from / size_t(w)) + y0;
            if (cx > x0 && cy > y0 && cx + 1 < x1 && cy + 1 < y1 && whose[from - 1] >= 0 && whose[from + 1] >= 0 &&
                whose[from - size_t(w)] >= 0 && whose[from + size_t(w)] >= 0)
                continue;  // within the water: a corner's cell beside it is one of these four's
            for (int y = std::max({cy - 1, y0, s.y0}); y < std::min({cy + 2, y1, s.y0 + s.height}); ++y)
                for (int x = std::max({cx - 1, x0, s.x0}); x < std::min({cx + 2, x1, s.x0 + s.width}); ++x) {
                    int16_t& on = whose[at(x, y)];
                    int quad = 0;
                    if (on >= 0 || drawn.under(s, x, y, quad) <= kUnder) continue;
                    if (step > quad && !(sunk && sunk(x, y))) continue;
                    on = k;
                    s.wet[size_t(y - s.y0) * size_t(s.width) + size_t(x - s.x0)] = 1;
                    next.push_back(at(x, y));
                    ++grown;
                }
        }
        now.swap(next);
    }
    return grown;
}

}  // namespace uagfx::farshore
