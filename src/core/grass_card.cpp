#include "core/grass_card.hpp"

#include <algorithm>
#include <cmath>

namespace uagfx::grass_card {

namespace {

constexpr int kVariant = kHeight;  // a variant's width: square
constexpr int kBlades = 38;  // 3.0.24-beta.112 (the owner: «можно гуще»): 28 before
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
    float tipX() const { return root + lean + bend; }
};

// 3.0.27-beta.80 (F194): a variant's heads - its petals' reach in pixels (a card's 256 are 1.3-1.9 units across, the
// character is 7 tall: 0.15-0.21 of a unit wide), how far down from the top the blade that bears it ends, its petals
struct Bloom {
    float reach, down;
    int petals;
};
constexpr Bloom kBlooms[2][kHeads] = {{{17.0f, 0.0f, 5}, {13.6f, 0.24f, 5}}, {{15.3f, 0.0f, 7}, {11.9f, 0.13f, 7}}};
constexpr float kFlat = 0.8f;    // a head's height by its width: seen a little from above
constexpr float kHeart = 0.30f;  // its heart's share of the petals' reach
struct Head {
    float x = 0, y = 0, reach = 0;
    int petals = 0;
};

// at the tip of the blade that ends nearest to where it should, clear of the edges
Head headOn(const std::vector<Blade>& blades, const Bloom& bloom) {
    Head best;
    float off = 1e9f;
    for (const Blade& b : blades) {
        const float x = b.tipX(), d = std::fabs(b.top - bloom.down);
        if (d >= off || x < kMargin + bloom.reach || x > float(kVariant) - kMargin - bloom.reach) continue;
        off = d;
        best = {x, std::max(b.top * float(kHeight) + 0.3f * bloom.reach, bloom.reach * kFlat + 3.0f), bloom.reach,
                bloom.petals};
    }
    return best;
}

// a head into its layer and its heart into the hearts' - round petals, drawn in between them
void paint(const Head& h, float turn, int x0, std::vector<float>& head, std::vector<float>& heart) {
    for (int y = int(h.y - h.reach - 1); y <= int(h.y + h.reach + 1); ++y)
        for (int x = int(h.x - h.reach - 1); x <= int(h.x + h.reach + 1); ++x) {
            if (y < 0 || y >= kHeight || x < 0 || x >= kVariant) continue;
            const float dx = float(x) + 0.5f - h.x, dy = (float(y) + 0.5f - h.y) / kFlat;
            const float d = std::hypot(dx, dy), way = std::atan2(dy, dx) + turn;
            const float petal = std::pow(std::fabs(std::cos(way * float(h.petals) * 0.5f)), 0.6f);
            const float a = std::clamp(h.reach * (0.7f + 0.3f * petal) + 0.5f - d, 0.0f, 1.0f);
            if (a <= 0.0f) continue;
            const float middle = std::clamp(h.reach * kHeart + 0.5f - d, 0.0f, 1.0f);
            const float tint = 0.25f * std::clamp(1.0f - d / (h.reach * 0.75f), 0.0f, 1.0f);  // on the petals round it
            const size_t i = size_t(y) * kWidth + size_t(x0 + x);
            head[i] = std::max(head[i], a);
            heart[i] = std::max(heart[i], a * std::max(middle, tint));
        }
}

}  // namespace

std::vector<Level> make() {
    std::vector<float> cover(size_t(kWidth) * kHeight, 0.0f), shade(cover.size(), 0.0f);
    std::vector<float> head(cover.size(), 0.0f), heart(cover.size(), 0.0f);  // 3.0.27-beta.80: the heads' own layer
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
            const float tip = b.tipX();
            if (tip < kMargin + 2.0f) b.lean += kMargin + 2.0f - tip;
            if (tip > kVariant - kMargin - 2.0f) b.lean -= tip - (kVariant - kMargin - 2.0f);
        }
        const int x0 = v * kVariant;
        for (const Blade& b : blades) {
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
                    cover[i] = cover[i] + a * (1.0f - cover[i]);
                }
            }
        }
        for (const Bloom& bloom : kBlooms[v]) paint(headOn(blades, bloom), n.next() * 6.2831853f, x0, head, heart);
    }
    std::vector<Level> levels;
    Level first;
    first.width = kWidth;
    first.height = kHeight;
    first.rgba.resize(cover.size() * 4);
    for (size_t i = 0; i < cover.size(); ++i) {
        first.rgba[i * 4 + 0] = uint8_t(std::lround(std::clamp(head[i], 0.0f, 1.0f) * 255.0f));
        first.rgba[i * 4 + 1] = uint8_t(std::lround(std::clamp(shade[i], 0.0f, 1.0f) * 255.0f));
        first.rgba[i * 4 + 2] = uint8_t(std::lround(std::clamp(heart[i], 0.0f, 1.0f) * 255.0f));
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
                int sumA = 0, sumR = 0, sumGA = 0, sumB = 0, count = 0;
                for (int dy = 0; dy < 2; ++dy)
                    for (int dx = 0; dx < 2; ++dx) {
                        const int sx = std::min(p.width - 1, x * 2 + dx), sy = std::min(p.height - 1, y * 2 + dy);
                        const uint8_t* s = &p.rgba[(size_t(sy) * size_t(p.width) + size_t(sx)) * 4];
                        sumA += s[3];
                        sumR += s[0];
                        sumGA += s[1] * s[3];
                        sumB += s[2];
                        ++count;
                    }
                uint8_t* d = &q.rgba[(size_t(y) * size_t(q.width) + size_t(x)) * 4];
                d[0] = uint8_t((sumR + count / 2) / count);
                if (sumA > 0) d[1] = uint8_t((sumGA + sumA / 2) / sumA);
                d[2] = uint8_t((sumB + count / 2) / count);
                d[3] = uint8_t((sumA + count / 2) / count);
            }
        levels.push_back(std::move(q));
    }
    return levels;
}

}  // namespace uagfx::grass_card
