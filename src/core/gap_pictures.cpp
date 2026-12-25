#include "core/gap_pictures.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>

#include "core/as_laid.hpp"
#include "core/horizon_terrain.hpp"

namespace uagfx::gappictures {
namespace {

constexpr float kNone = float(aslaid::kDeep);  // cells off a map's edge where none of it is left
constexpr float kWave = 10.0f, kBend = 4.0f;   // the way between two maps: its waves in cells, how far they swing it
constexpr float kLeast = 1.0f / 255.0f;        // less of a map at a corner: none

// how much of each map shows at the corners: the nearer its edge the more, all of it right by it
class Shares {
public:
    Shares(const nearring::Merged& m, uint32_t seed) : m_(m), past_(*m.past), seed_(seed) {}
    float at(int cx, int cy, int map) {
        const auto [it, first] = known_.try_emplace(size_t(cy) * (size_t(m_.g.width) + 1) + size_t(cx), all_.size());
        if (first) tell(cx, cy);
        return all_[it->second + size_t(map)];
    }

private:
    void tell(int cx, int cy) {
        const size_t from = all_.size();
        float sum = 0.0f, left = 0.0f;
        for (int map = 0; map < past_.maps(); ++map) {
            float off = kNone;  // of the four cells round the corner the nearest to its own
            for (int k = 0; k < 4; ++k) {
                float there = -1.0f;
                past_.at(map, cx - (k & 1), cy - (k >> 1), &there);
                if (there >= 0.0f) off = std::min(off, there);
            }
            const float more = (kNone - off) / std::max(off, 1e-3f);
            const float way = horizon::fbm(float(cx - m_.ox) / kWave, float(cy - m_.oy) / kWave, 3,
                                           seed_ + 7919u * uint32_t(map + 1));
            all_.push_back(more * more * std::exp(kBend * way)), sum += all_.back();
        }
        for (size_t k = from; k < all_.size(); ++k) {
            if (all_[k] < kLeast * sum) all_[k] = 0.0f;
            left += all_[k];
        }
        for (size_t k = from; k < all_.size() && left > 0.0f; ++k) all_[k] /= left;
    }

    const nearring::Merged& m_;
    const aslaid::Past& past_;
    uint32_t seed_ = 0;
    std::unordered_map<size_t, size_t> known_;  // a corner's first in all_
    std::vector<float> all_;
};

struct Layer {  // one map's ground over a cell
    gnd::Surface surface;
    float share[4] = {}, all = 0.0f;
};

}  // namespace

Told paint(nearring::Merged& m, uint32_t seed) {
    Told told;
    if (!m.past) return told;
    gnd::Ground& g = m.g;
    Shares shares(m, seed);
    std::vector<Layer> layers;
    const size_t n = std::min(g.cells.size(), m.filled.size());
    for (size_t i = 0; i < n; ++i) {
        if (!m.filled[i] || g.cells[i].top < 0 || (i < m.pit.size() && m.pit[i])) continue;
        const int x = int(i % size_t(g.width)), y = int(i / size_t(g.width));
        layers.clear();
        for (int map = 0; map < m.past->maps(); ++map) {
            const int32_t laid = m.past->at(map, x, y);
            if (laid < 0) continue;
            Layer l;
            for (int k = 0; k < 4; ++k) l.all += l.share[k] = shares.at(x + (k & 1), y + (k >> 1), map);
            if (l.all <= 0.0f) continue;
            const gnd::Surface& its = g.surfaces[size_t(laid)];
            l.surface = g.surfaces[size_t(g.cells[i].top)];  // the light the cell was given
            l.surface.texture = its.texture;
            std::copy_n(its.u, 4, l.surface.u), std::copy_n(its.v, 4, l.surface.v);
            layers.push_back(l);
        }
        if (layers.empty()) continue;
        // the most of it the cell's own picture, the others one by one over it, so that each shows as much as its share
        std::stable_sort(layers.begin(), layers.end(), [](const Layer& a, const Layer& b) { return a.all > b.all; });
        g.cells[i].top = int32_t(g.surfaces.size()), g.surfaces.push_back(layers[0].surface);
        m.filled[i] = nearring::kGapPainted, ++told.cells;
        float sum[4];
        std::copy_n(layers[0].share, 4, sum);
        for (size_t l = 1; l < layers.size(); ++l) {
            nearring::Merged::Over over;
            over.cell = uint32_t(i), over.surface = layers[l].surface;
            for (int k = 0; k < 4; ++k) {
                sum[k] += layers[l].share[k];
                over.shows[k] = sum[k] > 0.0f ? layers[l].share[k] / sum[k] : 0.0f;
            }
            m.over.push_back(over);
        }
    }
    told.over = m.over.size();
    return told;
}

}  // namespace uagfx::gappictures
