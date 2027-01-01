#include "core/cave_shell.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>

#include "core/horizon_terrain.hpp"

namespace uagfx::caveshell {

using namespace shellmesh;
using horizon::hash2;

namespace {

constexpr float kWallMost = 48.0f;  // a slope this much over the floor beside it is wall enough
constexpr int kFar = 20;            // small cells past the walked ones a cave reaches, where no slope ends it
constexpr float kSteep = 6.0f;      // between a cell's corners: a slope
constexpr float kDrop = 10.0f;      // the blackness this much under the floor is a chasm, not the slopes' top
constexpr float kLit = 0.5f;        // of the rock's usual brightness: darker is the painted blackness

float noiseAt(float x, float y, uint32_t seed) { return 0.5f + 0.5f * horizon::noised(x, y, seed).v; }  // 0 to 1

// how bright a cell's picture is in each of its small cells: the darkest of its nine parts, and their mean
struct Lit {
    float least[kFine * kFine], mean[kFine * kFine];
};
Lit litOf(const gnd::Surface& s, const Pixels& p) {
    Lit out{};
    for (int j = 0; j < kFine; ++j)
        for (int i = 0; i < kFine; ++i) {
            float least = 1.0f, all = 0.0f;
            for (int part = 0; part < 9; ++part) {
                float sum = 0.0f;
                constexpr int kIn = 4;
                for (int k = 0; k < kIn * kIn; ++k) {
                    const float fx = (float(i) + (float(part % 3) + (float(k % kIn) + 0.5f) / kIn) / 3.0f) / kFine;
                    const float fy = (float(j) + (float(part / 3) + (float(k / kIn) + 0.5f) / kIn) / 3.0f) / kFine;
                    const auto mixed = [&](const float c[4]) {
                        return (c[0] * (1 - fx) + c[1] * fx) * (1 - fy) + (c[2] * (1 - fx) + c[3] * fx) * fy;
                    };
                    const float u = mixed(s.u), v = mixed(s.v);
                    const int x = std::clamp(int((u - std::floor(u)) * float(p.width)), 0, p.width - 1);
                    const int y = std::clamp(int((v - std::floor(v)) * float(p.height)), 0, p.height - 1);
                    const uint32_t c = p.argb[size_t(y) * size_t(p.width) + size_t(x)];
                    const float rgb[3] = {float((c >> 16) & 255u), float((c >> 8) & 255u), float(c & 255u)};
                    sum += lumaOf(rgb) / 255.0f;
                }
                sum /= float(kIn * kIn);
                least = std::min(least, sum), all += sum / 9.0f;
            }
            out.least[j * kFine + i] = least, out.mean[j * kFine + i] = all;
        }
    return out;
}

// a cell's height at a place of it, up positive
float upAt(const gnd::Cell& c, float fx, float fy) {
    return -((c.h[0] * (1 - fx) + c.h[1] * fx) * (1 - fy) + (c.h[2] * (1 - fx) + c.h[3] * fx) * fy);
}
float steepOf(const gnd::Cell& c) {
    const auto [lo, hi] = std::minmax_element(c.h, c.h + 4);
    return *hi - *lo;
}

}  // namespace

Plan plan(const gnd::Ground& g, const std::vector<uint8_t>& walk, const PictureOf& pictureOf) {
    Plan p;
    const int w = g.width, h = g.height;
    if (w <= 0 || h <= 0 || g.cells.size() < size_t(w) * size_t(h)) return p;
    p.width = w, p.height = h;
    p.across = w * kFine, p.down = h * kFine;
    const size_t cells = size_t(w) * size_t(h), small = size_t(p.across) * size_t(p.down);
    const bool told = walk.size() == cells;
    // ---- how bright its ground is
    std::map<std::array<int, 9>, Lit> known;
    std::vector<const Lit*> lit(cells, nullptr);
    for (size_t i = 0; i < cells; ++i) {
        const int t = g.cells[i].top;
        if (!picturedBy(g, t)) continue;
        const gnd::Surface& s = g.surfaces[size_t(t)];
        std::array<int, 9> key{s.texture};
        for (int e = 0; e < 4; ++e)
            key[size_t(e) + 1] = int(std::lround(s.u[e] * 512)), key[size_t(e) + 5] = int(std::lround(s.v[e] * 512));
        const auto [it, fresh] = known.try_emplace(key);
        if (fresh) {
            Pixels px;
            if (pictureOf(s.texture, px) && px.argb && px.width > 0 && px.height > 0) {
                it->second = litOf(s, px);
            } else {
                std::fill(it->second.least, it->second.least + kFine * kFine, 1.0f);
                std::fill(it->second.mean, it->second.mean + kFine * kFine, 1.0f);
            }
        }
        lit[i] = &it->second;
    }
    std::vector<float> lumas;
    std::map<int, int> wears;
    for (size_t i = 0; i < cells; ++i) {
        if (!lit[i] || (told && walk[i]) || steepOf(g.cells[i]) < kSteep) continue;
        ++wears[g.surfaces[size_t(g.cells[i].top)].texture];
        for (const float m : lit[i]->mean)
            if (m >= 0.08f) lumas.push_back(m);
    }
    if (!lumas.empty()) {
        std::nth_element(lumas.begin(), lumas.begin() + ptrdiff_t(lumas.size() / 2), lumas.end());
        p.rock = lumas[lumas.size() / 2];
    }
    for (const auto& [t, n] : wears) p.slopes.push_back(t), (void)n;
    std::sort(p.slopes.begin(), p.slopes.end(), [&](int a, int b) { return wears[a] > wears[b]; });
    // ---- from the cells one walks on outwards: up the lit slopes, over the chasms
    struct At {
        float floor;
        int steps;
    };
    std::vector<At> at(small, {0.0f, -1});
    std::vector<int> ring;
    p.in.assign(small, 0);
    const auto upOfSmall = [&](int x, int y) {
        const gnd::Cell& c = g.cells[size_t(y / kFine) * size_t(w) + size_t(x / kFine)];
        return upAt(c, (float(x % kFine) + 0.5f) / kFine, (float(y % kFine) + 0.5f) / kFine);
    };
    const auto litAt = [&](int x, int y) {
        const Lit* l = lit[size_t(y / kFine) * size_t(w) + size_t(x / kFine)];
        return l && l->least[(y % kFine) * kFine + x % kFine] >= p.rock * kLit;
    };
    for (int y = 0; y < p.down; ++y)
        for (int x = 0; x < p.across; ++x) {
            const size_t cell = size_t(y / kFine) * size_t(w) + size_t(x / kFine);
            const bool floor = told ? walk[cell] != 0 : lit[cell] && steepOf(g.cells[cell]) < kSteep && litAt(x, y);
            if (!floor) continue;
            const size_t i = size_t(y) * size_t(p.across) + size_t(x);
            at[i] = {upOfSmall(x, y), 0};
            p.in[i] = 1;
            ring.push_back(int(i));
        }
    for (size_t k = 0; k < ring.size(); ++k) {
        const int i = ring[k], x = i % p.across, y = i / p.across;
        if (at[size_t(i)].steps >= kFar) continue;
        for (const Side& s : kSides) {
            const int nx = x + s.dx, ny = y + s.dy;
            if (nx < 0 || ny < 0 || nx >= p.across || ny >= p.down) continue;
            const size_t j = size_t(ny) * size_t(p.across) + size_t(nx);
            if (at[j].steps >= 0) continue;
            const float up = upOfSmall(nx, ny), floor = at[size_t(i)].floor;
            const bool takes = litAt(nx, ny) ? up <= floor + kWallMost : up < floor - kDrop;
            if (!takes) continue;
            at[j] = {floor, at[size_t(i)].steps + 1};
            p.in[j] = 1;
            ring.push_back(int(j));
        }
    }
    if (ring.empty()) return Plan{};
    // a dark speck within is no end of it
    std::vector<int> seen(small, 0);
    int label = 0;
    for (size_t i = 0; i < small; ++i) {
        if (p.in[i] || seen[i]) continue;
        ++label;
        std::vector<int> mine{int(i)};
        seen[i] = label;
        float floor = 0.0f;
        int beside = 0;
        for (size_t k = 0; k < mine.size(); ++k) {
            const int x = mine[k] % p.across, y = mine[k] / p.across;
            for (const Side& s : kSides) {
                const int nx = x + s.dx, ny = y + s.dy;
                if (nx < 0 || ny < 0 || nx >= p.across || ny >= p.down) continue;
                const size_t j = size_t(ny) * size_t(p.across) + size_t(nx);
                if (p.in[j]) floor += at[j].floor, ++beside;
                else if (!seen[j]) seen[j] = label, mine.push_back(int(j));
            }
        }
        if (mine.size() > 6 || !beside) continue;
        for (const int k : mine) p.in[size_t(k)] = 1, at[size_t(k)] = {floor / float(beside), 1};
    }
    // ---- its corners: the ground there, and the floor near
    const int cw = p.across + 1, ch = p.down + 1;
    const size_t corners = size_t(cw) * size_t(ch);
    p.corner.assign(corners, 0);
    p.ground.assign(corners, 0.0f);
    p.floor.assign(corners, 0.0f);
    for (int y = 0; y < ch; ++y)
        for (int x = 0; x < cw; ++x) {
            int n = 0;
            float high = -1e9f, floor = 0.0f;
            for (const int dy : {-1, 0})
                for (const int dx : {-1, 0}) {
                    const int sx = x + dx, sy = y + dy;
                    if (sx < 0 || sy < 0 || sx >= p.across || sy >= p.down) continue;
                    const gnd::Cell& c = g.cells[size_t(sy / kFine) * size_t(w) + size_t(sx / kFine)];
                    const size_t i = size_t(sy) * size_t(p.across) + size_t(sx);
                    if (c.top >= 0 || p.in[i])
                        high = std::max(high, upAt(c, float(sx % kFine - dx) / kFine, float(sy % kFine - dy) / kFine));
                    if (p.in[i]) ++n, floor += at[i].floor;
                }
            if (!n) continue;
            const size_t k = size_t(y) * size_t(cw) + size_t(x);
            p.corner[k] = n == 4 ? 2 : 1;
            p.floor[k] = floor / float(n);
            p.ground[k] = std::min(high, p.floor[k] + kWallMost);
        }
    // how far within: by how much of the sixteen small cells round a corner is the cave's - a staircase evened out
    p.inside.assign(corners, 0.0f);
    constexpr float kBy[4] = {0.125f, 0.375f, 0.375f, 0.125f};
    for (int y = 0; y < ch; ++y)
        for (int x = 0; x < cw; ++x) {
            float sum = 0.0f;
            for (int dy = -2; dy < 2; ++dy)
                for (int dx = -2; dx < 2; ++dx) {
                    const int sx = x + dx, sy = y + dy;
                    if (sx < 0 || sy < 0 || sx >= p.across || sy >= p.down) continue;
                    if (p.in[size_t(sy) * size_t(p.across) + size_t(sx)]) sum += kBy[dx + 2] * kBy[dy + 2];
                }
            p.inside[size_t(y) * size_t(cw) + size_t(x)] = (sum - 0.5f) * 2.67f * g.zoom / kFine;
        }
    // past the edge: the lowest ground of the edge beside it
    for (int y = 0; y < ch; ++y)
        for (int x = 0; x < cw; ++x) {
            const size_t k = size_t(y) * size_t(cw) + size_t(x);
            if (p.corner[k]) continue;
            float low = 1e9f, floor = 0.0f;
            int n = 0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = x + dx, ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= cw || ny >= ch) continue;
                    const size_t i = size_t(ny) * size_t(cw) + size_t(nx);
                    if (p.corner[i] == 1) low = std::min(low, p.ground[i]), floor += p.floor[i], ++n;
                }
            if (!n) continue;
            p.corner[k] = 3, p.ground[k] = low, p.floor[k] = floor / float(n);
        }
    // ---- its cells, and their light
    p.of.assign(cells, 0);
    for (size_t i = 0; i < small; ++i)
        if (p.in[i]) p.of[(i / size_t(p.across) / kFine) * size_t(w) + (i % size_t(p.across)) / kFine] = 1;
    findLight(g, p, true);
    return p;
}

void raise(Plan& p, float zoom, const std::vector<Thing>& things) {
    if (p.corner.empty()) return;
    const int cw = p.across + 1, ch = p.down + 1;
    const size_t corners = p.corner.size();
    const float step = zoom / kFine;
    constexpr float kUnder = 8.0f;      // past its edge the roof goes on so far under the ground
    constexpr float kHead = 34.0f;      // over the floor, away from the slopes
    constexpr float kHigh = 74.0f;
    constexpr float kBend = 13.0f;      // units it takes to turn from a slope to its height
    // how far each corner is from the roof's edge
    std::vector<float> away(corners, 1e9f);
    for (size_t i = 0; i < corners; ++i)
        if (p.corner[i] != 2) away[i] = 0.0f;
    const auto pass = [&](int y0, int y1, int dy, int x0, int x1, int dx) {
        for (int y = y0; y != y1; y += dy)
            for (int x = x0; x != x1; x += dx) {
                float& a = away[size_t(y) * size_t(cw) + size_t(x)];
                const auto near = [&](int ax, int ay, float d) {
                    if (ax >= 0 && ay >= 0 && ax < cw && ay < ch)
                        a = std::min(a, away[size_t(ay) * size_t(cw) + size_t(ax)] + d);
                };
                near(x - dx, y, step), near(x, y - dy, step), near(x - dx, y - dy, step * 1.4142f);
                near(x + dx, y - dy, step * 1.4142f);
            }
    };
    pass(0, ch, 1, 0, cw, 1);
    pass(ch - 1, -1, -1, cw - 1, -1, -1);
    // what it would be by the floor and the width alone
    std::vector<float> wish(corners, 0.0f);
    std::vector<uint8_t> held(corners, 0);
    p.roof.assign(corners, 0.0f);
    for (int y = 0; y < ch; ++y)
        for (int x = 0; x < cw; ++x) {
            const size_t i = size_t(y) * size_t(cw) + size_t(x);
            if (!p.corner[i]) continue;
            const float wx = (float(x) * step), wy = (float(y) * step);
            const float folds = (noiseAt(wx / 46.0f, wy / 46.0f, 1) - 0.5f) * 15.0f +
                                (noiseAt(wx / 19.0f, wy / 19.0f, 2) - 0.5f) * 8.0f;
            const float tip = noiseAt(wx / 27.0f, wy / 27.0f, 3);
            const float hang = tip > 0.72f ? (tip - 0.72f) * 40.0f : 0.0f;  // a lump that hangs lower
            const float room = std::min(1.0f, away[i] / 30.0f);
            wish[i] = p.floor[i] + std::min(kHead + 0.45f * away[i], kHigh) + (folds - hang) * room;
            // on its edge it crosses the ground: over it a step within, under it a step past
            p.roof[i] = p.corner[i] == 2   ? wish[i]
                        : p.corner[i] == 1 ? p.ground[i] - 1.5f + std::clamp(1.7f * p.inside[i], -6.5f, 5.0f)
                                           : p.ground[i] - kUnder;
            held[i] = p.corner[i] != 2;
        }
    // the things that stand in it
    const float halfW = 0.5f * float(p.width) * zoom, halfH = 0.5f * float(p.height) * zoom;
    constexpr float kFlare = 1.1f;  // how steep the roof comes down to a pillar
    constexpr float kSink = 5.0f;   // its head's black rim within the rock
    for (const Thing& t : things) {
        const float reach = t.holds ? t.radius + 50.0f : t.radius + 6.0f;
        const int x0 = std::max(0, int(std::ceil((t.x + halfW - reach) / step)));
        const int x1 = std::min(cw - 1, int(std::floor((t.x + halfW + reach) / step)));
        const int y0 = std::max(0, int(std::ceil((t.z + halfH - reach) / step)));
        const int y1 = std::min(ch - 1, int(std::floor((t.z + halfH + reach) / step)));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const size_t i = size_t(y) * size_t(cw) + size_t(x);
                if (p.corner[i] != 2) continue;
                if (t.holds) {
                    if (t.top < p.floor[i] + 20.0f) continue;
                    const float dx = float(x) * step - halfW - t.x, dz = float(y) * step - halfH - t.z;
                    const float off = std::sqrt(dx * dx + dz * dz) - t.radius - 1.0f;
                    const float flare = t.top - kSink + kFlare * std::max(0.0f, off);
                    if (flare >= wish[i]) continue;
                    wish[i] = flare;
                    if (off <= 0.0f) p.roof[i] = flare, held[i] = 1;
                } else if (t.top + 4.0f > wish[i]) {
                    wish[i] = std::min(t.top + 4.0f, p.floor[i] + 120.0f);
                }
            }
    }
    // a skin drawn over them all
    const float stiff = (step / kBend) * (step / kBend);
    for (int round = 0; round < 60; ++round)
        for (int odd = 0; odd < 2; ++odd)
            for (int y = 1; y + 1 < ch; ++y)
                for (int x = 1 + ((y + odd) & 1); x + 1 < cw; x += 2) {
                    const size_t i = size_t(y) * size_t(cw) + size_t(x);
                    if (p.corner[i] != 2 || held[i]) continue;
                    const float round4 =
                        p.roof[i - 1] + p.roof[i + 1] + p.roof[i - size_t(cw)] + p.roof[i + size_t(cw)];
                    p.roof[i] = (round4 + 4.0f * stiff * wish[i]) / (4.0f + 4.0f * stiff);
                }
}

// ---- its rock

namespace {

struct Sheet {  // a picture of the slopes at the quilt's grain
    int w = 0, h = 0;
    std::vector<float> rgb;
    // sums from its first corner, (w + 1) * (h + 1): the texels that are rock and nothing of the floor's; the lit ones
    std::array<std::vector<int>, 2> good;
    bool whole(int x, int y, int size, int kind) const {
        const std::vector<int>& of = good[size_t(kind)];
        const size_t across = size_t(w) + 1;
        const size_t a = size_t(y) * across + size_t(x), b = size_t(y + size) * across + size_t(x);
        return float(of[b + size_t(size)] - of[b] - of[a + size_t(size)] + of[a]) >= 0.97f * float(size) * float(size);
    }
};

// the picture's broad light and dark taken away, most of it: side by side over a whole roof they would be stripes and
// a pattern. A box's mean, round the picture's ends, twice over. And its relief at most kRelief strong: what is right
// on a slope's foot flickers over the whole upper half of the picture
void evenOut(std::vector<float>& rgb, int side, int reach) {
    std::vector<float> broad(rgb), to(rgb.size());
    const auto at = [&](std::vector<float>& v, int x, int y, int q, bool down) -> float& {
        return v[(size_t(down ? x : y) * size_t(side) + size_t(down ? y : x)) * 3 + size_t(q)];
    };
    const float by = 1.0f / float(2 * reach + 1);
    for (int pass = 0; pass < 4; ++pass) {
        const bool down = (pass & 1) != 0;
        for (int y = 0; y < side; ++y)
            for (int q = 0; q < 3; ++q) {
                float sum = 0.0f;
                for (int x = -reach; x <= reach; ++x) sum += at(broad, (x + side) % side, y, q, down);
                for (int x = 0; x < side; ++x) {
                    at(to, x, y, q, down) = sum * by;
                    sum += at(broad, (x + reach + 1) % side, y, q, down) -
                           at(broad, (x - reach + side) % side, y, q, down);
                }
            }
        broad.swap(to);
    }
    double mean[3] = {0, 0, 0};
    for (size_t i = 0; i < rgb.size(); ++i) mean[i % 3] += double(rgb[i]);
    for (double& m : mean) m /= double(rgb.size() / 3);
    double spread = 0.0;
    const float usual[3] = {float(mean[0]), float(mean[1]), float(mean[2])};
    const float grey = lumaOf(usual);
    for (size_t i = 0; i < rgb.size(); i += 3) {
        for (size_t q = 0; q < 3; ++q) rgb[i + q] += 0.8f * (usual[q] - broad[i + q]);
        const float off = lumaOf(&rgb[i]) - grey;
        spread += double(off) * double(off);
    }
    constexpr float kRelief = 0.27f;  // of its brightness
    const float is = float(std::sqrt(spread / double(rgb.size() / 3)));
    const float keep = is > kRelief * grey ? kRelief * grey / is : 1.0f;
    for (size_t i = 0; i < rgb.size(); ++i) rgb[i] = std::max(0.0f, usual[i % 3] + (rgb[i] - usual[i % 3]) * keep);
}

}  // namespace

Rock rockOf(const gnd::Ground& g, const Plan& p, const PictureOf& pictureOf) {
    Rock out;
    if (!p.known() || p.slopes.empty()) return out;
    // the parts of each picture the slopes show well over the floor, the floor's own colour
    struct Shown {
        std::vector<std::array<float, 4>> parts;  // u0 v0 u1 v1
        float cells = 4.0f;                        // it lies over
        std::vector<std::array<float, 4>> upper;  // those high up the slopes: nothing of the floor in them
    };
    std::map<int, Shown> shown;
    std::map<int, int> floors, onSlopes;
    constexpr size_t kPictures = 4;
    const auto gather = [&](float way) {  // of the slopes up from the floor; of those down from it
        floors.clear(), onSlopes.clear();
        for (int y = 0; y < p.height; ++y)
            for (int x = 0; x < p.width; ++x) {
                const gnd::Cell& c = g.cells[size_t(y) * size_t(p.width) + size_t(x)];
                if (!p.at(x, y) || !picturedBy(g, c.top)) continue;
                const gnd::Surface& s = g.surfaces[size_t(c.top)];
                const size_t corner = size_t(y * kFine + 1) * size_t(p.across + 1) + size_t(x * kFine + 1);
                const float over = (upOf(c) - p.floor[corner]) * way;
                if (steepOf(c) < kSteep) {
                    if (std::fabs(over) < 4.0f) ++floors[s.texture];
                    continue;
                }
                if (over < 9.0f) continue;
                const auto rank = std::find(p.slopes.begin(), p.slopes.end(), s.texture) - p.slopes.begin();
                if (size_t(rank) >= kPictures) continue;
                ++onSlopes[s.texture];
                Shown& sh = shown[s.texture];
                const auto [u0, u1] = std::minmax_element(s.u, s.u + 4);
                const auto [v0, v1] = std::minmax_element(s.v, s.v + 4);
                const std::array<float, 4> part{*u0, *v0, *u1, *v1};
                sh.cells = 1.0f / std::max(part[2] - part[0], 1.0f / 16.0f);
                bool has = false;
                for (const auto& k : sh.parts) {
                    float off = 0.0f;
                    for (size_t e = 0; e < 4; ++e) off += std::fabs(k[e] - part[e]);
                    has = has || off < 1.0f / 64.0f;
                }
                if (!has) sh.parts.push_back(part);
                if (over > 17.0f && std::find(sh.upper.begin(), sh.upper.end(), part) == sh.upper.end())
                    sh.upper.push_back(part);
            }
    };
    gather(1.0f);
    if (shown.empty()) gather(-1.0f);  // an island over a chasm
    // what lies on the floors as well is no rock - unless the slopes wear nothing else
    std::map<int, Shown> alone;
    for (const auto& [t, s] : shown)
        if (floors[t] < onSlopes[t]) alone.emplace(t, s);
    if (!alone.empty()) shown.swap(alone);
    if (shown.empty()) return out;
    constexpr float kGrain = 12.0f;  // texels a unit at most
    float grain = 0.0f;
    for (const auto& [t, s] : shown) {
        Pixels px;
        if (pictureOf(t, px)) grain = std::max(grain, float(px.width) / (s.cells * g.zoom));
    }
    if (grain <= 0.0f) return out;
    grain = std::min(grain, kGrain);
    // the floor's own colour: what most of it is laid with
    double floorRgb[3] = {0, 0, 0};
    bool floorKnown = false;
    {
        int most = 0, texture = -1;
        for (const auto& [t, k] : floors)
            if (k > most) most = k, texture = t;
        Pixels px;
        if (texture >= 0 && pictureOf(texture, px) && px.width > 0 && px.height > 0) {
            const Like like = likeOf(smallOf(px, 0.0f, 0.0f, 1.0f, 1.0f));
            for (int q = 0; q < 3; ++q) floorRgb[q] = double(like.mean[q]);
            floorKnown = true;
        }
    }
    std::vector<Sheet> sheets;
    for (const auto& [t, s] : shown) {
        Pixels px;
        if (!pictureOf(t, px) || px.width <= 0 || px.height <= 0) continue;
        Sheet sh;
        sh.w = std::max(8, int(std::lround(s.cells * g.zoom * grain)));
        sh.h = std::max(8, int(std::lround(float(sh.w) * float(px.height) / float(px.width))));
        sh.rgb.assign(size_t(sh.w) * size_t(sh.h) * 3, 0.0f);
        std::vector<float> luma(size_t(sh.w) * size_t(sh.h));
        for (int y = 0; y < sh.h; ++y)
            for (int x = 0; x < sh.w; ++x) {
                const int x0 = x * px.width / sh.w, x1 = std::max(x0 + 1, (x + 1) * px.width / sh.w);
                const int y0 = y * px.height / sh.h, y1 = std::max(y0 + 1, (y + 1) * px.height / sh.h);
                float sum[3] = {0, 0, 0};
                for (int a = y0; a < y1; ++a)
                    for (int b = x0; b < x1; ++b) {
                        const uint32_t c = px.argb[size_t(a) * size_t(px.width) + size_t(b)];
                        sum[0] += float((c >> 16) & 255u), sum[1] += float((c >> 8) & 255u), sum[2] += float(c & 255u);
                    }
                float* to = &sh.rgb[(size_t(y) * size_t(sh.w) + size_t(x)) * 3];
                for (int q = 0; q < 3; ++q) to[q] = sum[q] / float((x1 - x0) * (y1 - y0) * 255);
                luma[size_t(y) * size_t(sh.w) + size_t(x)] = lumaOf(to);
            }
        // evened over two units: a crack is rock, the soft edge of the blackness is none, nor what has the floor's
        // colour
        std::vector<std::array<double, 4>> sums((size_t(sh.w) + 1) * (size_t(sh.h) + 1), {0.0, 0.0, 0.0, 0.0});
        for (int y = 0; y < sh.h; ++y)
            for (int x = 0; x < sh.w; ++x) {
                const size_t row = size_t(sh.w) + 1, a = size_t(y + 1) * row + size_t(x) + 1;
                const size_t i = size_t(y) * size_t(sh.w) + size_t(x);
                for (size_t q = 0; q < 4; ++q)
                    sums[a][q] = double(q < 3 ? sh.rgb[i * 3 + q] : luma[i]) + sums[a - 1][q] + sums[a - row][q] -
                                 sums[a - row - 1][q];
            }
        const int reach = std::max(1, int(grain));
        const auto within = [&](const std::vector<std::array<float, 4>>& parts, int x, int y) {
            const float u = (float(x) + 0.5f) / float(sh.w), v = (float(y) + 0.5f) / float(sh.h);
            for (const auto& part : parts)
                if (u >= part[0] && u < part[2] && v >= part[1] && v < part[3]) return true;
            return false;
        };
        double high[3] = {0, 0, 0};
        int highs = 0;
        for (int y = 0; y < sh.h; ++y)
            for (int x = 0; x < sh.w; ++x) {
                const size_t i = size_t(y) * size_t(sh.w) + size_t(x);
                if (luma[i] < p.rock * 0.7f || !within(s.upper, x, y)) continue;
                for (size_t q = 0; q < 3; ++q) high[q] += double(sh.rgb[i * 3 + q]);
                ++highs;
            }
        // colours by their brightness and their hues, a hue weighing more
        const auto apart = [](const double a[3], const double b[3]) {
            const double l = 0.333 * (a[0] + a[1] + a[2] - b[0] - b[1] - b[2]);
            const double rg = a[0] - a[1] - b[0] + b[1], gb = a[1] - a[2] - b[1] + b[2];
            return std::sqrt(l * l + 4.0 * (rg * rg + gb * gb));
        };
        for (double& c : high) c /= double(std::max(highs, 1));
        const bool tells = highs > 200 && floorKnown && apart(high, floorRgb) > 0.07;
        for (std::vector<int>& good : sh.good) good.assign((size_t(sh.w) + 1) * (size_t(sh.h) + 1), 0);
        for (int y = 0; y < sh.h; ++y)
            for (int x = 0; x < sh.w; ++x) {
                const int x0 = std::max(0, x - reach), x1 = std::min(sh.w, x + reach + 1);
                const int y0 = std::max(0, y - reach), y1 = std::min(sh.h, y + reach + 1);
                const size_t row = size_t(sh.w) + 1;
                double even[4];
                for (size_t q = 0; q < 4; ++q)
                    even[q] = (sums[size_t(y1) * row + size_t(x1)][q] - sums[size_t(y1) * row + size_t(x0)][q] -
                               sums[size_t(y0) * row + size_t(x1)][q] + sums[size_t(y0) * row + size_t(x0)][q]) /
                              double((x1 - x0) * (y1 - y0));
                const bool lit = even[3] >= double(p.rock) * 0.8 && within(s.parts, x, y);
                const bool rock = lit && (!tells || apart(even, high) < 0.8 * apart(even, floorRgb));
                const size_t a = size_t(y + 1) * row + size_t(x) + 1;
                for (int k = 0; k < 2; ++k) {
                    std::vector<int>& good = sh.good[size_t(k)];
                    good[a] = int(k ? lit : rock) + good[a - 1] + good[a - row] - good[a - row - 1];
                }
            }
        sheets.push_back(std::move(sh));
    }
    // the largest pieces that are rock all over
    struct Spot {
        int sheet, x, y;
    };
    std::vector<Spot> spots;
    int block = 0;
    // first of nothing like the floor; a cave whose floor and slopes are one rock has no such pieces
    struct Try {
        float units;
        int kind;
    };
    for (const Try& by : {Try{15.0f, 0}, Try{12.0f, 0}, Try{9.5f, 0}, Try{7.5f, 0}, Try{15.0f, 1}, Try{12.0f, 1},
                          Try{9.5f, 1}, Try{7.5f, 1}, Try{6.0f, 0}, Try{6.0f, 1}}) {
        block = std::max(12, int(by.units * grain));
        spots.clear();
        const int hop = std::max(1, block / 12);
        for (int k = 0; k < int(sheets.size()); ++k)
            for (int y = 0; y + block <= sheets[size_t(k)].h; y += hop)
                for (int x = 0; x + block <= sheets[size_t(k)].w; x += hop)
                    if (sheets[size_t(k)].whole(x, y, block, by.kind)) spots.push_back({k, x, y});
        if (spots.size() >= 30) break;
    }
    if (spots.empty()) return out;
    // laid side by side, each the one of some that goes best with those beside it, cut where the two are most alike
    const int lap = std::max(4, block / 4), hop = block - lap;
    const int many = std::clamp(int(std::lround(512.0f / float(hop))), 3, 12);
    const int side = many * hop;
    std::vector<float> made(size_t(side) * size_t(side) * 3, 0.0f);
    std::vector<uint8_t> laid(size_t(side) * size_t(side), 0);
    std::vector<float> differs(size_t(block) * size_t(block));
    uint32_t draw = 1;
    std::vector<int> used(spots.size(), 0);
    const auto texelOf = [&](const Spot& s, int x, int y) {
        const Sheet& sh = sheets[size_t(s.sheet)];
        return &sh.rgb[(size_t(s.y + y) * size_t(sh.w) + size_t(s.x + x)) * 3];
    };
    for (int by = 0; by < many; ++by)
        for (int bx = 0; bx < many; ++bx) {
            const auto placeOf = [&](int x, int y) {
                return size_t((by * hop + y) % side) * size_t(side) + size_t((bx * hop + x) % side);
            };
            double best = 1e30;
            size_t chosen = 0;
            for (int k = 0; k < 64; ++k) {
                const size_t which = hash2(int(draw), k, 7) % spots.size();
                const Spot& s = spots[which];
                double sum = 0.0;
                int n = 0;
                for (int y = 0; y < block; y += 3)
                    for (int x = 0; x < block; x += 3) {
                        if (x >= lap && x < hop && y >= lap && y < hop) continue;
                        const size_t i = placeOf(x, y);
                        if (!laid[i]) continue;
                        const float* t = texelOf(s, x, y);
                        for (int q = 0; q < 3; ++q) {
                            const double off = double(t[q] - made[i * 3 + size_t(q)]);
                            sum += off * off;
                        }
                        ++n;
                    }
                // one laid already, or what lies close by it, again would show
                int again = used[which];
                for (size_t o = 0; o < spots.size(); ++o)
                    if (used[o] && spots[o].sheet == s.sheet && std::abs(spots[o].x - s.x) < block / 2 &&
                        std::abs(spots[o].y - s.y) < block / 2)
                        again += used[o];
                const double cost = (n ? sum / n + 1e-3 : 1e-3 * double(1 + (hash2(int(draw), k, 9) & 15u))) *
                                    (1.0 + 0.35 * double(again));
                if (cost < best) best = cost, chosen = which;
            }
            ++draw, ++used[chosen];
            const Spot spot = spots[chosen];
            bool left = laid[placeOf(0, block / 2)] != 0, top = laid[placeOf(block / 2, 0)] != 0;
            bool right = laid[placeOf(block - 1, block / 2)] != 0, foot = laid[placeOf(block / 2, block - 1)] != 0;
            for (int y = 0; y < block; ++y)
                for (int x = 0; x < block; ++x) {
                    const size_t i = placeOf(x, y);
                    float d = 0.0f;
                    if (laid[i]) {
                        const float* t = texelOf(spot, x, y);
                        for (int q = 0; q < 3; ++q) {
                            const float off = t[q] - made[i * 3 + size_t(q)];
                            d += off * off;
                        }
                    }
                    differs[size_t(y) * size_t(block) + size_t(x)] = d;
                }
            // the cut along one of its edges: for each step along it, how far in
            const auto cutOf = [&](bool on, bool across, bool end) {
                std::vector<int> cut(size_t(block), 0);
                if (!on) return cut;
                const auto at = [&](int along, int in) {
                    const int k = end ? block - 1 - in : in;
                    return double(across ? differs[size_t(k) * size_t(block) + size_t(along)]
                                         : differs[size_t(along) * size_t(block) + size_t(k)]);
                };
                std::vector<double> sum(size_t(block) * size_t(lap));
                std::vector<int> from(size_t(block) * size_t(lap));
                for (int a = 0; a < block; ++a)
                    for (int k = 0; k < lap; ++k) {
                        double least = 0.0;
                        int by2 = k;
                        if (a) {
                            least = 1e30;
                            for (int d = -1; d <= 1; ++d)
                                if (k + d >= 0 && k + d < lap)
                                    if (const double s = sum[size_t(a - 1) * size_t(lap) + size_t(k + d)]; s < least)
                                        least = s, by2 = k + d;
                        }
                        sum[size_t(a) * size_t(lap) + size_t(k)] = least + at(a, k);
                        from[size_t(a) * size_t(lap) + size_t(k)] = by2;
                    }
                int k = int(std::min_element(sum.end() - lap, sum.end()) - (sum.end() - lap));
                for (int a = block - 1; a >= 0; --a) cut[size_t(a)] = k, k = from[size_t(a) * size_t(lap) + size_t(k)];
                return cut;
            };
            const std::vector<int> cutLeft = cutOf(left, false, false), cutTop = cutOf(top, true, false);
            const std::vector<int> cutRight = cutOf(right, false, true), cutFoot = cutOf(foot, true, true);
            const float soft = std::max(1.0f, grain * 0.25f);
            for (int y = 0; y < block; ++y)
                for (int x = 0; x < block; ++x) {
                    const size_t i = placeOf(x, y);
                    float in = 1.0f;
                    if (laid[i]) {
                        float d = 1e9f;  // how far past the nearest cut
                        if (left) d = std::min(d, float(x - cutLeft[size_t(y)]));
                        if (top) d = std::min(d, float(y - cutTop[size_t(x)]));
                        if (right) d = std::min(d, float(block - 1 - x - cutRight[size_t(y)]));
                        if (foot) d = std::min(d, float(block - 1 - y - cutFoot[size_t(x)]));
                        in = std::clamp(0.5f + d / (2.0f * soft), 0.0f, 1.0f);
                    }
                    const float* t = texelOf(spot, x, y);
                    for (int q = 0; q < 3; ++q) made[i * 3 + size_t(q)] += (t[q] - made[i * 3 + size_t(q)]) * in;
                    laid[i] = 1;
                }
        }
    evenOut(made, side, block / 3);
    out.side = side;
    out.units = float(side) / grain;
    double sum[3] = {0, 0, 0};
    for (size_t i = 0; i < made.size(); ++i) sum[i % 3] += double(made[i]);
    for (int q = 0; q < 3; ++q) out.mean[q] = float(sum[q] / double(made.size() / 3));
    out.gain = std::clamp(0.5f / std::max(lumaOf(out.mean), 0.05f), 1.0f, 1.8f);
    for (float& c : out.mean) c *= out.gain;
    for (float& c : made) c *= out.gain;
    out.argb.resize(size_t(side) * size_t(side));
    for (size_t i = 0; i < out.argb.size(); ++i) {
        uint32_t c = 0xFF000000u;
        for (int q = 0; q < 3; ++q)
            c |= uint32_t(std::clamp(int(made[i * 3 + size_t(q)] * 255.0f + 0.5f), 0, 255)) << (16 - 8 * q);
        out.argb[i] = c;
    }
    return out;
}

// ---- its faces

terrain::Mesh build(const gnd::Ground& g, const Plan& p, const Rock& rock, int texture, const Lights& lights) {
    if (p.roof.empty() || texture < 0 || rock.units <= 0.0f) return {};
    const float units = rock.units;
    Maker m(g, p, lights);
    const int cw = p.across + 1;
    const float step = 1.0f / kFine;
    const auto roofAt = [&](int x, int y, float other) {
        if (x < 0 || y < 0 || x > p.across || y > p.down) return other;
        const size_t i = size_t(y) * size_t(cw) + size_t(x);
        return p.corner[i] ? p.roof[i] : other;
    };
    const auto normalAt = [&](int x, int y, float n[3], float& hollow) {
        const float own = p.roof[size_t(y) * size_t(cw) + size_t(x)];
        const float e = roofAt(x + 1, y, own), w = roofAt(x - 1, y, own);
        const float s = roofAt(x, y + 1, own), t = roofAt(x, y - 1, own);
        const float far = 2.0f * g.zoom * step;
        // the roof's under side: y grows down, so it looks along +y
        n[0] = (e - w) / far, n[1] = 1.0f, n[2] = (s - t) / far;
        const float l = std::sqrt(n[0] * n[0] + 1.0f + n[2] * n[2]);
        for (int q = 0; q < 3; ++q) n[q] /= l;
        hollow = own - (e + w + s + t) / 4.0f;
    };
    std::map<std::array<int, 4>, uint32_t> made;  // chunk, corner, way of laying
    for (int y = 0; y < p.down; ++y)
        for (int x = 0; x < p.across; ++x) {
            bool all = true, near = false;
            for (int e = 0; e < 4; ++e) {
                const uint8_t kind = p.corner[size_t(y + (e >> 1)) * size_t(cw) + size_t(x + (e & 1))];
                all = all && kind, near = near || kind == 1 || kind == 2;
            }
            if (!all || !near) continue;
            float n[3] = {0, 0, 0};
            for (int e = 0; e < 4; ++e) {
                float one[3], hollow;
                normalAt(x + (e & 1), y + (e >> 1), one, hollow);
                for (int q = 0; q < 3; ++q) n[q] += one[q] / 4.0f;
            }
            const float flat = std::fabs(n[1]), side = std::max(std::fabs(n[0]), std::fabs(n[2]));
            const int way = flat >= side * 0.7f ? 0 : std::fabs(n[0]) > std::fabs(n[2]) ? 1 : 2;
            const int cx = x / kFine, cy = y / kFine;
            uint32_t at[4];
            for (int e = 0; e < 4; ++e) {
                const int kx = x + (e & 1), ky = y + (e >> 1);
                const auto [it, fresh] =
                    made.try_emplace({m.chunkOf(cx, cy), ky * cw + kx, way, 0}, 0u);
                if (fresh) {
                    float pos[3] = {m.placeX(float(kx) * step), -roofAt(kx, ky, 0.0f), m.placeZ(float(ky) * step)};
                    float one[3], hollow, rgb[3];
                    normalAt(kx, ky, one, hollow);
                    float glow[3], sunny[3];
                    m.lightOver(float(kx) * step, float(ky) * step, rgb, glow);
                    m.sunAt(float(kx) * step, float(ky) * step, sunny);
                    // as the slopes are lit: their picture in the ground's light, and the makers' added one over it
                    for (int q = 0; q < 3; ++q)
                        rgb[q] = rgb[q] * sunny[q] / rock.gain + glow[q] / std::max(rock.mean[q], 0.15f);
                    const float over = -pos[1] - p.floor[size_t(ky) * size_t(cw) + size_t(kx)];
                    const float bounce = 0.52f + 0.48f * one[1];            // the floor's light comes from under it
                    // a hollow is darker, a lump lighter
                    const float deep = std::clamp(1.0f - 0.05f * hollow, 0.72f, 1.18f);
                    const float dim = 1.0f / (1.0f + std::max(0.0f, over - 26.0f) / 95.0f);
                    const float patchy = 0.84f + 0.28f * noiseAt(pos[0] / 34.0f + 91.0f, pos[2] / 34.0f + 57.0f, 5);
                    for (float& c : rgb) c *= 0.85f * bounce * deep * dim * patchy;
                    // laid a little crooked: side by side the same picture over a whole roof would be rows
                    const float bend[2] = {14.0f * noiseAt(pos[0] / 62.0f + 11.0f, pos[2] / 62.0f + 23.0f, 6),
                                           14.0f * noiseAt(pos[0] / 62.0f + 37.0f, pos[2] / 62.0f + 71.0f, 7)};
                    const float uv[2] = {((way == 1 ? pos[2] : pos[0]) + bend[0]) / units,
                                         ((way == 0 ? pos[2] : pos[1]) + bend[1]) / units};
                    it->second = m.vertex(texture, cx, cy, pos, one, uv, rgb);
                }
                at[e] = it->second;
            }
            // cut along the diagonal whose ends are nearer in height
            const float a = std::fabs(roofAt(x, y, 0) - roofAt(x + 1, y + 1, 0));
            const float b = std::fabs(roofAt(x + 1, y, 0) - roofAt(x, y + 1, 0));
            if (a < b)
                m.triangle(texture, cx, cy, at[0], at[1], at[3]), m.triangle(texture, cx, cy, at[0], at[3], at[2]);
            else m.triangle(texture, cx, cy, at[0], at[1], at[2]), m.triangle(texture, cx, cy, at[1], at[3], at[2]);
        }
    return m.mesh();
}

}  // namespace uagfx::caveshell
