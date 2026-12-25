#include "core/ring_boxes.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "core/garlands.hpp"

namespace uagfx::ringstands {

namespace {

// what may lean, by its shape as the map turns it: no higher than kLow of its length - a slab, rails - or a deck with
// its rails (kDeckLevel of its plan in level faces), as what is named for going on from piece to piece up a slope (a
// wall's corner is as wide as long); no wider than kThin of its length - a wall, a fence, a rope bridge - along itself
// alone. None higher than kTall of its length: a wall's tower, a lamp with its arms
constexpr float kLow = 0.35f, kWide = 40.0f;  // as wide as a house: no wall
constexpr float kDeckLow = 0.5f, kDeckHigh = 40.0f, kDeckLevel = 0.7f, kTall = 1.9f;
const std::string kGoesOn[] = {"\xBA\xAE", "\xB4\xE3", "\xBF\xEF\xC5\xB8\xB8\xAE",                   // 벽, 담, 울타리
                               "\xB3\xAD\xB0\xA3", "\xB7\xB9\xC0\xCF", "\xB0\xE8\xB4\xDC"};  // 난간, 레일, 계단

}  // namespace

bool goesOn(const std::string& file) {
    for (size_t i = 0; i < file.size();) {  // at a letter's start alone: cp949, two bytes from 0x81 on
        for (const std::string& word : kGoesOn)
            if (file.compare(i, word.size(), word) == 0) return true;
        i += static_cast<unsigned char>(file[i]) >= 0x81 ? 2 : 1;
    }
    return false;
}

std::string_view kindOf(std::string_view file) {
    if (const size_t folder = file.find_last_of('\\'); folder != file.npos) file.remove_prefix(folder + 1);
    file = file.substr(0, file.find_last_of('.'));
    while (!file.empty() && file.back() >= '0' && file.back() <= '9') file.remove_suffix(1);
    while (!file.empty() && (file.back() == '_' || file.back() == '-')) file.remove_suffix(1);
    return file;
}

bool underAt(const nearring::Merged& m, const Place& p, float x, float z, Under& out, bool ours) {
    const float fx = x / p.zoom + float(p.width) * 0.5f, fy = z / p.zoom + float(p.height) * 0.5f;
    const int cx = int(std::floor(fx)), cy = int(std::floor(fy));
    const int gx = p.x0 + cx, gy = p.y0 + cy;
    if (cx < 0 || cy < 0 || cx >= p.width || cy >= p.height) return false;
    if (gx < 0 || gy < 0 || gx >= m.g.width || gy >= m.g.height) return false;
    const size_t at = size_t(gy) * size_t(m.g.width) + size_t(gx);
    if ((m.owner[at] != p.index && !(ours && m.owner[at] == -1)) || m.g.cells[at].top < 0) return false;
    const std::array<float, 4>& was = (*p.makers)[size_t(cy) * size_t(p.width) + size_t(cx)];
    const float u = fx - float(cx), v = fy - float(cy);
    const float w[4] = {(1.0f - u) * (1.0f - v), u * (1.0f - v), (1.0f - u) * v, u * v};
    const bool waters = p.surface && p.surface->size() >= at * 4 + 4;
    float ring = 0.0f, surface = 0.0f;
    out.makers = 0.0f;
    for (size_t k = 0; k < 4; ++k) {
        out.makers += w[k] * was[k], ring += w[k] * m.g.cells[at].h[k];
        surface += waters ? w[k] * (*p.surface)[at * 4 + k] : 0.0f;
    }
    out.change = ring - p.lift - out.makers;
    out.covered = waters && surface < ring;  // up is -y; NaN: no water
    out.wet = p.water < out.makers && out.covered;
    if (out.wet) out.water = p.water, out.waterChange = surface - p.lift - p.water;
    return true;
}

float ringAt(const nearring::Merged& m, const Place& p, float x, float z) {
    const float fx = x / p.zoom + float(p.width) * 0.5f + float(p.x0);
    const float fy = z / p.zoom + float(p.height) * 0.5f + float(p.y0);
    const int cx = int(std::floor(fx)), cy = int(std::floor(fy));
    if (cx < 0 || cy < 0 || cx >= m.g.width || cy >= m.g.height) return std::numeric_limits<float>::infinity();
    const gnd::Cell& c = m.g.cells[size_t(cy) * size_t(m.g.width) + size_t(cx)];
    if (c.top < 0) return std::numeric_limits<float>::infinity();
    return within(c.h, fx - float(cx), fy - float(cy)) - p.lift;
}

Box boxOf(const rsw::Model& at, const rsm::Model& file) {
    float o[3] = {0, 0, 0}, way[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};  // rsw::placeInMap once an axis
    rsw::placeInMap(at, o);
    for (auto& w : way) {
        rsw::placeInMap(at, w);
        for (int k = 0; k < 3; ++k) w[k] -= o[k];
    }
    Box b;
    b.at[0] = at.pos[0], b.at[1] = at.pos[2];
    for (const int k : {0, 2, 1}) {  // the first of its axes that lies on the plan
        const float plan = std::hypot(way[k][0], way[k][2]);
        if (plan <= std::fabs(way[k][1])) continue;
        b.way[0] = way[k][0] / plan, b.way[1] = way[k][2] / plan;
        break;
    }
    std::vector<std::array<float, 3>> corners;  // of its faces in turn
    corners.reserve(file.faces.size() * 3);
    for (const rsm::Face& face : file.faces)
        for (const auto& c : face.pos) {
            std::array<float, 3> p;
            for (size_t k = 0; k < 3; ++k) {
                p[k] = o[k] + c[0] * way[0][k] + c[1] * way[1][k] + c[2] * way[2][k];
                b.lo[k] = std::min(b.lo[k], p[k]), b.hi[k] = std::max(b.hi[k], p[k]);
            }
            corners.push_back(p);
        }
    const auto over = [&](float(&plan)[4], const std::array<float, 3>& p) {
        const float dx = p[0] - b.at[0], dz = p[2] - b.at[1];
        const float along = dx * b.way[0] + dz * b.way[1], across = dz * b.way[0] - dx * b.way[1];
        plan[0] = std::min(plan[0], along), plan[1] = std::min(plan[1], across);
        plan[2] = std::max(plan[2], along), plan[3] = std::max(plan[3], across);
    };
    for (const std::array<float, 3>& c : corners) over(b.all, c);
    if (b.all[3] - b.all[1] > b.all[2] - b.all[0]) {  // the other way is its length
        const float x = b.way[0], a0 = b.all[0], a1 = b.all[2];
        b.way[0] = -b.way[1], b.way[1] = x;
        b.all[0] = b.all[1], b.all[2] = b.all[3], b.all[1] = -a1, b.all[3] = -a0;
    }
    for (const std::array<float, 3>& c : corners)
        if (c[1] >= b.hi[1] - kFootUp) over(b.foot, c);
    const float length = b.all[2] - b.all[0], width = b.all[3] - b.all[1], height = b.hi[1] - b.lo[1];
    b.half[0] = std::max(length * 0.5f, 0.5f), b.half[1] = std::max(width * 0.5f, 0.5f);
    b.leaves = garlands::leafModel(at.file);
    if (b.leaves || height > kTall * length) return b;
    const bool thin = width <= kThin * length;
    bool level = height <= kLow * length || goesOn(at.file);
    if (!level && height <= std::min(kDeckLow * length, kDeckHigh)) {
        float flat = 0.0f;
        for (size_t k = 0; k + 3 <= corners.size(); k += 3) {
            const std::array<float, 3>&p = corners[k], &q = corners[k + 1], &r = corners[k + 2];
            const float u[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]}, v[3] = {r[0] - p[0], r[1] - p[1], r[2] - p[2]};
            const float up = u[2] * v[0] - u[0] * v[2];
            const float side = std::hypot(u[1] * v[2] - u[2] * v[1], u[0] * v[1] - u[1] * v[0]);
            if (side < 0.3f * std::fabs(up)) flat += 0.5f * std::fabs(up);
        }
        level = flat >= kDeckLevel * length * width;
    }
    if (level) b.leans = thin ? 1 : 2;
    if (!level && thin && width < kWide) b.leans = 1;
    return b;
}

bool under(const Box& a, const Box& b) {
    const auto plan = [](const Box& c) { return (c.hi[0] - c.lo[0]) * (c.hi[2] - c.lo[2]); };
    const float wide = std::min(a.hi[0], b.hi[0]) - std::max(a.lo[0], b.lo[0]);
    const float deep = std::min(a.hi[2], b.hi[2]) - std::max(a.lo[2], b.lo[2]);
    return wide > 0.0f && deep > 0.0f && wide * deep >= kBroad * std::min(plan(a), plan(b));
}

std::vector<Touch> touchingOf(const std::vector<Box>& boxes, const std::vector<uint8_t>& told) {
    std::vector<Touch> out;
    std::vector<uint32_t> order;
    for (size_t k = 0; k < boxes.size(); ++k)
        if (told[k]) order.push_back(uint32_t(k));
    std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return boxes[a].lo[0] < boxes[b].lo[0]; });
    for (size_t a = 0; a < order.size(); ++a) {
        const Box& p = boxes[order[a]];
        for (size_t b = a + 1; b < order.size() && boxes[order[b]].lo[0] <= p.hi[0] + kTouch; ++b) {
            const Box& q = boxes[order[b]];
            if (p.lo[2] > q.hi[2] + kTouch || q.lo[2] > p.hi[2] + kTouch) continue;
            const float gap = std::max(p.lo[1] - q.hi[1], q.lo[1] - p.hi[1]);  // one over the other: rails on a post
            if (gap > kTouch && (gap > kOn || p.leaves || q.leaves || !under(p, q))) continue;
            out.push_back({{order[a], order[b]},
                           {std::max(p.lo[0], q.lo[0]), std::max(p.lo[2], q.lo[2])},
                           {std::min(p.hi[0], q.hi[0]), std::min(p.hi[2], q.hi[2])}});
        }
    }
    return out;
}

}  // namespace uagfx::ringstands
