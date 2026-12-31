#include "core/char_make.hpp"

#include <algorithm>
#include <cmath>

#include "core/ui_style.hpp"

namespace uagfx::charmake {

Move cornerMove(int stat) {
    for (int i = 0; i < 3; ++i) {
        if (kPairs[i].left == stat) return {i, true};
        if (kPairs[i].right == stat) return {i, false};
    }
    return {};
}

int hexRadius(int side) { return int(float(side) * 0.31f); }

namespace {
struct P2 {
    float x, y;
};
float segmentDistance(P2 p, P2 a, P2 b) {
    const float dx = b.x - a.x, dy = b.y - a.y, l = dx * dx + dy * dy;
    float t = l > 0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / l : 0;
    t = std::clamp(t, 0.0f, 1.0f);
    const float ex = a.x + t * dx - p.x, ey = a.y + t * dy - p.y;
    return std::sqrt(ex * ex + ey * ey);
}
// One row of a picture's pixels: how much of each a part covers, and where on the row it has any
struct Row {
    std::vector<float> cover;
    int from = 0, to = 0;
    explicit Row(int side) : cover(size_t(side), 0.0f), from(side) {}
    void clear() {
        for (int x = from; x < to; ++x) cover[size_t(x)] = 0;
        from = int(cover.size()), to = 0;
    }
    bool take(float a, float b, int& x0, int& x1) {  // the pixels a..b touches
        x0 = std::max(0, int(std::max(a, 0.0f))), x1 = std::min(int(cover.size()), int(std::max(b, 0.0f)) + 1);
        if (x0 >= x1) return false;
        from = std::min(from, x0), to = std::max(to, x1);
        return true;
    }
};
// A polygon's (even-odd): along four lines of the row the lengths inside, exact
void fill(const std::vector<P2>& poly, int y, Row& row) {
    constexpr int kLines = 4;
    for (int k = 0; k < kLines; ++k) {
        const float fy = float(y) + (float(k) + 0.5f) / kLines;
        float at[8];
        int n = 0;
        for (size_t i = 0, j = poly.size() - 1; i < poly.size() && n < 8; j = i++)
            if ((poly[i].y > fy) != (poly[j].y > fy))
                at[n++] = (poly[j].x - poly[i].x) * (fy - poly[i].y) / (poly[j].y - poly[i].y) + poly[i].x;
        std::sort(at, at + n);
        for (int i = 0; i + 1 < n; i += 2) {
            int x0 = 0, x1 = 0;
            if (!row.take(at[i], at[i + 1], x0, x1)) continue;
            for (int x = x0; x < x1; ++x) {
                const float in = std::min(at[i + 1], float(x + 1)) - std::max(at[i], float(x));
                if (in > 0) row.cover[size_t(x)] += in / kLines;
            }
        }
    }
}
// A line `half` wide each way with a soft half pixel past it, over what the row has: where lines cross - once
void stroke(P2 a, P2 b, float half, int y, Row& row) {
    const float reach = half + 0.5f, fy = float(y) + 0.5f, dy = b.y - a.y;
    float t0 = 0, t1 = 1;  // the part of the line near this row
    if (std::fabs(dy) > 1e-3f) {
        t0 = (fy - reach - a.y) / dy, t1 = (fy + reach - a.y) / dy;
        if (t0 > t1) std::swap(t0, t1);
        t0 = std::max(t0, 0.0f), t1 = std::min(t1, 1.0f);
        if (t0 > t1) return;
    } else if (std::fabs(fy - a.y) > reach) {
        return;
    }
    const float xa = a.x + (b.x - a.x) * t0, xb = a.x + (b.x - a.x) * t1;
    int x0 = 0, x1 = 0;
    if (!row.take(std::min(xa, xb) - reach - 0.5f, std::max(xa, xb) + reach + 0.5f, x0, x1)) return;
    for (int x = x0; x < x1; ++x)
        row.cover[size_t(x)] = std::max(row.cover[size_t(x)], reach - segmentDistance(P2{float(x) + 0.5f, fy}, a, b));
}
// `top` (straight ARGB, its alpha scaled by `cover`) over the premultiplied pixel
void over(uint32_t& px, uint32_t argb, float cover) {
    const float a = float(argb >> 24) / 255.0f * std::clamp(cover, 0.0f, 1.0f);
    if (a <= 0) return;
    float c[4] = {float(px >> 24), float((px >> 16) & 255), float((px >> 8) & 255), float(px & 255)};
    const float s[4] = {255.0f, float((argb >> 16) & 255), float((argb >> 8) & 255), float(argb & 255)};
    for (int i = 0; i < 4; ++i) c[i] = s[i] * a + c[i] * (1 - a);
    px = uint32_t(c[0] + 0.5f) << 24 | uint32_t(c[1] + 0.5f) << 16 | uint32_t(c[2] + 0.5f) << 8 | uint32_t(c[3] + 0.5f);
}
}  // namespace

panel::Picture hexPicture(const int stats[6], int side) {
    panel::Picture p;
    if (side <= 0) return p;
    p.width = p.height = side;
    p.px.assign(size_t(side) * size_t(side), 0);
    const float c = float(side) / 2, r = float(hexRadius(side)), line = std::max(1.0f, float(side) / 300.0f);
    const auto at = [&](int k, float rr) {
        const float a = -3.14159265f / 2 + float(k) * 3.14159265f / 3;
        return P2{c + rr * std::cos(a), c + rr * std::sin(a)};
    };
    std::vector<P2> outer, shape;
    for (int k = 0; k < 6; ++k) {
        outer.push_back(at(k, r));
        shape.push_back(at(k, r * float(std::clamp(stats[kHexOrder[k]], 0, 9)) / 9.0f));
    }
    std::vector<std::pair<P2, P2>> grid;
    for (const float f : {1.0f, 2.0f / 3, 1.0f / 3})
        for (int k = 0; k < 6; ++k) grid.push_back({at(k, r * f), at(k + 1, r * f)});
    for (int k = 0; k < 3; ++k) grid.push_back({at(k, r), at(k + 3, r)});
    // 3.0.29-beta.44 (the audit, task 5): row by row, each part where it is - until then every pixel asked for its
    // sixteen points in both shapes and its distance to all 21 lines: 100-240 ms on players' computers at each press
    Row row(side);
    const auto put = [&](int y, uint32_t argb) {
        uint32_t* px = p.px.data() + size_t(y) * size_t(side);
        for (int x = row.from; x < row.to; ++x) over(px[x], argb, row.cover[size_t(x)]);
        row.clear();
    };
    for (int y = 0; y < side; ++y) {
        fill(outer, y, row);
        put(y, 0xE00C1019);
        for (const auto& [a, b] : grid) stroke(a, b, line, y, row);
        put(y, 0xFF2E3650);
        fill(shape, y, row);
        put(y, 0x8CD8B46A);
        for (size_t i = 0; i < shape.size(); ++i) stroke(shape[i], shape[(i + 1) % 6], line * 1.5f, y, row);
        put(y, 0xFFD8B46A);
        for (const P2& q : shape) stroke(q, q, line * 3.0f, y, row);
        put(y, 0xFFF1D9A0);
    }
    return p;
}

namespace {

constexpr float kFace = 128;  // at scale 1

}  // namespace

int faceSide(float scale) { return int(std::lround(kFace * (scale > 0 ? scale : 1.0f))); }

int pointButton(int pair, bool toLeft) {
    switch (pair) {
        case 0: return toLeft ? 0x8b : 0x8e;
        case 1: return toLeft ? 0x8c : 0x90;
        case 2: return toLeft ? 0x8d : 0x8f;
        default: return 0;
    }
}

bool canMove(const Fields& f, int pair, bool toLeft) {
    if (pair < 0 || pair > 2) return false;
    const int giver = toLeft ? kPairs[pair].right : kPairs[pair].left;
    return f.stats[giver] >= 2;
}

int hairButton(bool after) { return after ? 0xa0 : 0xa1; }

int colourPresses(bool after) { return after ? 1 : 8; }

int keyRow(int row, bool down) {  // 3.0.18-beta.228
    if (row < -1 || row >= kRows) row = -1;
    if (down) return row >= kRows - 1 ? -1 : row + 1;
    return row <= -1 ? kRows - 1 : row - 1;
}

bool keySides(int row) { return row >= 0 && row < kRows; }

}  // namespace uagfx::charmake
