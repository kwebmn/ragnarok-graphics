#include "core/grass_card.hpp"

#include <algorithm>
#include <cmath>

namespace uagfx::grass_card {

namespace {

constexpr int kVariant = kHeight;  // a variant's width: square
constexpr int kBlades = 38, kHeads = 3;  // 3.0.24-beta.112 (the owner: «можно гуще»): 28 before
constexpr float kMargin = 12.0f;  // pixels by the edges and the seam with no blade

// the picture's own numbers, 0-1 (not <random>'s: the same on every compiler)
struct Numbers {
    uint32_t state;
    float next() {
        state = state * 1664525u + 1013904223u;
        return float(state >> 8) / 16777216.0f;
    }
};

struct Blade {
    float root = 0, lean = 0, bend = 0, top = 0, half = 0, tone = 0;
};

}  // namespace

std::vector<Level> make() {
    std::vector<float> cover(size_t(kWidth) * kHeight, 0.0f), shade(cover.size(), 0.0f), head(cover.size(), 0.0f);
    for (int v = 0; v < 2; ++v) {
        Numbers n{0x9e3779b9u + uint32_t(v) * 7919u};
        std::vector<Blade> blades(kBlades);
        for (Blade& b : blades) {
            b.root = kMargin + 8.0f + (kVariant - 2.0f * kMargin - 16.0f) * n.next();
            b.top = 0.03f + 0.42f * n.next() * n.next();  // its tip from the top, a share of the height
            b.lean = (n.next() - 0.5f) * 0.34f * kVariant;
            b.bend = (n.next() - 0.5f) * 0.10f * kVariant;
            b.half = 2.4f + 2.2f * n.next();  // half its width at the root, pixels (the mock-up's: 0.01-0.02 a side)
            b.tone = 0.80f + 0.30f * n.next();
            // its tip inside the margins: the lean shortened
            const float tip = b.root + b.lean + b.bend;
            if (tip < kMargin + 2.0f) b.lean += kMargin + 2.0f - tip;
            if (tip > kVariant - kMargin - 2.0f) b.lean -= tip - (kVariant - kMargin - 2.0f);
        }
        // the tallest three carry a flower's head
        std::vector<int> order(kBlades);
        for (int k = 0; k < kBlades; ++k) order[size_t(k)] = k;
        std::sort(order.begin(), order.end(),
                  [&](int a, int b) { return blades[size_t(a)].top < blades[size_t(b)].top; });
        const int x0 = v * kVariant;
        for (int k = 0; k < kBlades; ++k) {
            const Blade& b = blades[size_t(k)];
            for (int y = 0; y < kHeight; ++y) {
                const float fy = (float(y) + 0.5f) / float(kHeight);  // 0 the top, 1 the bottom
                if (fy < b.top) continue;
                const float f = (1.0f - fy) / (1.0f - b.top);  // 0 at its root, 1 at its tip
                const float middle = b.root + b.lean * f + b.bend * f * f;
                const float half = b.half * (1.0f - f) + 0.35f;
                const int xa = std::max(0, int(std::floor(middle - half - 1.0f)));
                const int xb = std::min(kVariant - 1, int(std::ceil(middle + half + 1.0f)));
                for (int x = xa; x <= xb; ++x) {
                    const float d = std::fabs(float(x) + 0.5f - middle) - half;
                    const float a = std::clamp(0.5f - d, 0.0f, 1.0f);
                    if (a <= 0.0f) continue;
                    const size_t i = size_t(y) * kWidth + size_t(x0 + x);
                    const float s = std::min(1.0f, b.tone * (0.45f + 0.75f * std::pow(f, 0.8f)));
                    shade[i] = shade[i] * (1.0f - a) + s * a;  // a later blade over an earlier one
                    head[i] *= 1.0f - a;
                    cover[i] = cover[i] + a * (1.0f - cover[i]);
                }
            }
        }
        for (int h = 0; h < kHeads; ++h) {  // a round head at each of the three tallest tips
            const Blade& b = blades[size_t(order[size_t(h)])];
            const float cx = b.root + b.lean + b.bend, cy = b.top * kHeight + 2.5f, r = 3.2f;
            for (int y = int(cy - r - 1); y <= int(cy + r + 1); ++y)
                for (int x = int(cx - r - 1); x <= int(cx + r + 1); ++x) {
                    if (y < 0 || y >= kHeight || x < 0 || x >= kVariant) continue;
                    const float d = std::hypot(float(x) + 0.5f - cx, float(y) + 0.5f - cy);
                    const float a = std::clamp(r + 0.5f - d, 0.0f, 1.0f);
                    if (a <= 0.0f) continue;
                    const size_t i = size_t(y) * kWidth + size_t(x0 + x);
                    head[i] = head[i] * (1.0f - a) + a;
                    shade[i] = shade[i] * (1.0f - a) + a;
                    cover[i] = cover[i] + a * (1.0f - cover[i]);
                }
        }
    }
    std::vector<Level> levels;
    Level first;
    first.width = kWidth;
    first.height = kHeight;
    first.rgba.resize(cover.size() * 4);
    for (size_t i = 0; i < cover.size(); ++i) {
        first.rgba[i * 4 + 0] = uint8_t(std::lround(std::clamp(head[i], 0.0f, 1.0f) * 255.0f));
        first.rgba[i * 4 + 1] = uint8_t(std::lround(std::clamp(shade[i], 0.0f, 1.0f) * 255.0f));
        first.rgba[i * 4 + 2] = 0;
        first.rgba[i * 4 + 3] = uint8_t(std::lround(std::clamp(cover[i], 0.0f, 1.0f) * 255.0f));
    }
    levels.push_back(std::move(first));
    while (levels.back().width > 1 || levels.back().height > 1) {
        const Level& p = levels.back();
        Level q;
        q.width = std::max(1, p.width / 2);
        q.height = std::max(1, p.height / 2);
        q.rgba.assign(size_t(q.width) * size_t(q.height) * 4, 0);
        for (int y = 0; y < q.height; ++y)
            for (int x = 0; x < q.width; ++x) {
                int sumA = 0, sumRA = 0, sumGA = 0, count = 0;
                for (int dy = 0; dy < 2; ++dy)
                    for (int dx = 0; dx < 2; ++dx) {
                        const int sx = std::min(p.width - 1, x * 2 + dx), sy = std::min(p.height - 1, y * 2 + dy);
                        const uint8_t* s = &p.rgba[(size_t(sy) * size_t(p.width) + size_t(sx)) * 4];
                        sumA += s[3];
                        sumRA += s[0] * s[3];
                        sumGA += s[1] * s[3];
                        ++count;
                    }
                uint8_t* d = &q.rgba[(size_t(y) * size_t(q.width) + size_t(x)) * 4];
                d[3] = uint8_t((sumA + count / 2) / count);
                if (sumA > 0) {
                    d[0] = uint8_t((sumRA + sumA / 2) / sumA);
                    d[1] = uint8_t((sumGA + sumA / 2) / sumA);
                }
            }
        levels.push_back(std::move(q));
    }
    return levels;
}

}  // namespace uagfx::grass_card
