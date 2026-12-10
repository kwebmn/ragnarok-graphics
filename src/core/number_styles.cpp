#include "core/number_styles.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/full_colour.hpp"

namespace uagfx::numberstyle {

namespace {

constexpr float kDiagonal = 1.41421356f;
constexpr int kEdgeR = 10, kEdgeG = 10, kEdgeB = 14;  // the edge: near the game's own black rim

int channel(uint32_t c, int shift) { return int((c >> shift) & 0xFF); }

}  // namespace

Frame frameOf(int w, int h) {
    if (w >= 5 && w <= 12 && h >= 9 && h <= 15) return Frame::Digit;
    if (w == 70 && h == 60) return Frame::Star;
    return Frame::Other;
}

Kind kindOf(uint32_t diffuse) {
    const int r = channel(diffuse, 16), g = channel(diffuse, 8), b = channel(diffuse, 0);
    if (r >= 200 && g >= 200 && b >= 200) return Kind::Dealt;
    if (r >= 150 && g <= 110 && b <= 110) return Kind::Taken;
    if (g >= 150 && r <= 140 && b <= 140) return Kind::Heal;
    return Kind::Other;
}

bool goldOf(Kind k, bool crit, Pair& out) {
    switch (k) {
        case Kind::Dealt:  // gold; a critical hit's yellow over its red star
            out = crit ? Pair{0xFFFFC0u, 0xFFC81Eu} : Pair{0xFFE48Au, 0xE08A10u};
            return true;
        case Kind::Taken:
            out = Pair{0xFF7060u, 0xC80000u};
            return true;
        case Kind::Heal:
            out = Pair{0xA0FF90u, 0x18B020u};
            return true;
        case Kind::Other:
            break;
    }
    return false;
}

std::vector<uint32_t> edged(const uint32_t* argb, int w, int h, int pad, float width) {
    if (!argb || w <= 0 || h <= 0 || pad < 0) return {};
    const int W = w + 2 * pad, H = h + 2 * pad;
    const auto index = [W](int x, int y) { return size_t(y) * size_t(W) + size_t(x); };
    // each texel's distance to the glyph (alpha half or more): a forward and a backward chamfer pass
    constexpr float kFar = 1e9f;
    std::vector<float> d(size_t(W) * size_t(H), kFar);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if ((argb[size_t(y) * size_t(w) + size_t(x)] >> 24) >= 128) d[index(x + pad, y + pad)] = 0;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            float& v = d[index(x, y)];
            if (x > 0) v = std::min(v, d[index(x - 1, y)] + 1);
            if (y > 0) {
                v = std::min(v, d[index(x, y - 1)] + 1);
                if (x > 0) v = std::min(v, d[index(x - 1, y - 1)] + kDiagonal);
                if (x + 1 < W) v = std::min(v, d[index(x + 1, y - 1)] + kDiagonal);
            }
        }
    for (int y = H - 1; y >= 0; --y)
        for (int x = W - 1; x >= 0; --x) {
            float& v = d[index(x, y)];
            if (x + 1 < W) v = std::min(v, d[index(x + 1, y)] + 1);
            if (y + 1 < H) {
                v = std::min(v, d[index(x, y + 1)] + 1);
                if (x + 1 < W) v = std::min(v, d[index(x + 1, y + 1)] + kDiagonal);
                if (x > 0) v = std::min(v, d[index(x - 1, y + 1)] + kDiagonal);
            }
        }
    // the glyph over its edge
    std::vector<uint32_t> out(size_t(W) * size_t(H), 0);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const int gx = x - pad, gy = y - pad;
            const uint32_t glyph =
                gx >= 0 && gy >= 0 && gx < w && gy < h ? argb[size_t(gy) * size_t(w) + size_t(gx)] : 0u;
            const float ga = float(glyph >> 24) / 255.0f;
            const float ea = std::clamp(width + 0.5f - d[index(x, y)], 0.0f, 1.0f);
            if (ga >= 1.0f || ea <= 0.0f) {
                out[index(x, y)] = glyph;
                continue;
            }
            const float a = ga + ea * (1.0f - ga);
            const auto mix = [&](int shift, int edge) {
                const float c = (float(channel(glyph, shift)) * ga + float(edge) * ea * (1.0f - ga)) / a;
                return uint32_t(std::clamp(int(std::lround(c)), 0, 255));
            };
            out[index(x, y)] = uint32_t(std::lround(a * 255.0f)) << 24 | mix(16, kEdgeR) << 16 | mix(8, kEdgeG) << 8 |
                               mix(0, kEdgeB);
        }
    return out;
}

sharpframes::Copy edgedCopy(const uint32_t* argb, int w, int h, int& pad) {
    pad = 0;
    sharpframes::Copy c;
    const sharpframes::Copy base = sharpframes::makeCopy(argb, w, h);
    if (base.levels.empty() || base.width % w != 0) return c;
    const int scale = base.width / w;  // 16 a digit, 4 a larger frame
    const float width = kEdge * float(scale);
    const int step = std::max(1, scale / 2);  // 2 pad a multiple of the scale: each level halves evenly
    pad = (int(std::ceil(width)) + 1 + step - 1) / step * step;
    c.width = base.width + 2 * pad;
    c.height = base.height + 2 * pad;
    c.levels.push_back(edged(base.levels[0].data(), base.width, base.height, pad, width));
    int lw = c.width, lh = c.height;
    const int roomW = w + 2 * pad / scale, roomH = h + 2 * pad / scale;  // the frame's size and its room
    while (lw > roomW || lh > roomH) {
        std::vector<uint32_t> next;
        int nw = 0, nh = 0;
        full_colour::halve(c.levels.back(), lw, lh, next, nw, nh);  // weighted by alpha: no dark rims
        if (next.empty() || (nw == lw && nh == lh)) break;
        c.levels.push_back(std::move(next));
        lw = nw;
        lh = nh;
    }
    return c;
}

Box boxOf(const uint8_t* vertices, uint32_t count, uint32_t stride) {
    if (!vertices || !count) return Box{};
    Box b{1e9f, 1e9f, -1e9f, -1e9f};
    for (uint32_t i = 0; i < count; ++i) {
        float xy[2];
        std::memcpy(xy, vertices + size_t(i) * stride, sizeof xy);
        b.x0 = std::min(b.x0, xy[0]), b.x1 = std::max(b.x1, xy[0]);
        b.y0 = std::min(b.y0, xy[1]), b.y1 = std::max(b.y1, xy[1]);
    }
    return b;
}

void scaleAbout(uint8_t* vertices, uint32_t count, uint32_t stride, float cx, float cy, float f) {
    if (!vertices) return;
    for (uint32_t i = 0; i < count; ++i) {
        float xy[2];
        uint8_t* at = vertices + size_t(i) * stride;
        std::memcpy(xy, at, sizeof xy);
        xy[0] = cx + (xy[0] - cx) * f;
        xy[1] = cy + (xy[1] - cy) * f;
        std::memcpy(at, xy, sizeof xy);
    }
}

void grow(uint8_t* vertices, uint32_t count, uint32_t stride, float fx, float fy) {
    if (!vertices || !count) return;
    const Box b = boxOf(vertices, count, stride);
    const float cx = (b.x0 + b.x1) * 0.5f, cy = (b.y0 + b.y1) * 0.5f;
    for (uint32_t i = 0; i < count; ++i) {
        float xy[2];
        uint8_t* at = vertices + size_t(i) * stride;
        std::memcpy(xy, at, sizeof xy);
        xy[0] = cx + (xy[0] - cx) * fx;
        xy[1] = cy + (xy[1] - cy) * fy;
        std::memcpy(at, xy, sizeof xy);
    }
}

void paint(uint8_t* vertices, uint32_t count, uint32_t stride, const Pair& p) {
    if (!vertices || !count) return;
    const Box b = boxOf(vertices, count, stride);
    const float middle = (b.y0 + b.y1) * 0.5f;
    for (uint32_t i = 0; i < count; ++i) {
        uint8_t* at = vertices + size_t(i) * stride;
        float xy[2];
        uint32_t colour = 0;
        std::memcpy(xy, at, sizeof xy);
        std::memcpy(&colour, at + 16, sizeof colour);
        colour = (colour & 0xFF000000u) | ((xy[1] < middle ? p.top : p.bottom) & 0x00FFFFFFu);
        std::memcpy(at + 16, &colour, sizeof colour);
    }
}

void Stars::add(const Box& b, uint64_t ms) {
    seen_[next_] = Seen{b, ms, true};
    next_ = (next_ + 1) % seen_.size();
}

bool Stars::find(float x, float y, uint64_t ms, Box& star) const {
    for (const Seen& s : seen_) {
        if (!s.used || ms < s.ms || ms - s.ms > kStarMs) continue;
        const float gx = (s.b.x1 - s.b.x0) * 0.1f, gy = (s.b.y1 - s.b.y0) * 0.1f;
        if (x >= s.b.x0 - gx && x <= s.b.x1 + gx && y >= s.b.y0 - gy && y <= s.b.y1 + gy) {
            star = s.b;
            return true;
        }
    }
    return false;
}

bool Stars::holds(float x, float y, uint64_t ms) const {
    Box b;
    return find(x, y, ms, b);
}

}  // namespace uagfx::numberstyle
