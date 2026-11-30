#include "core/real_horizon_texture.hpp"

#include "core/full_colour.hpp"

#include <algorithm>
#include <cmath>

namespace uagfx::realhz {
namespace {

// A level in linear light, premultiplied by the alpha (0..1), for the averages
struct Linear {
    int side = 0;
    std::vector<float> rgba;  // r a, g a, b a, a
};

uint8_t shown(float linear) { return uint8_t(std::lround(std::sqrt(std::clamp(linear, 0.0f, 1.0f)) * 255.0f)); }

void store(const Linear& l, std::vector<uint8_t>& out) {
    out.assign(size_t(l.side) * size_t(l.side) * 4, 0);
    for (size_t i = 0; i < size_t(l.side) * size_t(l.side); ++i) {
        const float a = l.rgba[i * 4 + 3];
        for (int k = 0; k < 3; ++k) out[i * 4 + size_t(k)] = a > 1e-6f ? shown(l.rgba[i * 4 + size_t(k)] / a) : 0;
        out[i * 4 + 3] = uint8_t(std::lround(std::clamp(a, 0.0f, 1.0f) * 255.0f));
    }
}

}  // namespace

bool farTextureOf(const std::vector<uint32_t>& argb, int w, int h, bool alpha, FarTexture& out) {
    out = FarTexture{};
    if (w <= 0 || h <= 0 || argb.size() < size_t(w) * size_t(h)) return false;
    Linear top;
    top.side = kTexSide;
    top.rgba.assign(size_t(kTexSide) * kTexSide * 4, 0.0f);
    double mean[3] = {0, 0, 0}, kept = 0;
    for (int ty = 0; ty < kTexSide; ++ty)
        for (int tx = 0; tx < kTexSide; ++tx) {
            // the source texels under this one (one at least: a small picture's nearest)
            const int x0 = tx * w / kTexSide, x1 = std::max(x0 + 1, (tx + 1) * w / kTexSide);
            const int y0 = ty * h / kTexSide, y1 = std::max(y0 + 1, (ty + 1) * h / kTexSide);
            float sum[4] = {0, 0, 0, 0};
            int n = 0;
            for (int y = y0; y < y1; ++y)
                for (int x = x0; x < x1; ++x, ++n) {
                    const uint32_t p = argb[size_t(y) * size_t(w) + size_t(x)];
                    // 3.0.24-beta.102: the game's key, all but magenta too (full_colour::magentaKey)
                    const float a = alpha ? float(p >> 24) / 255.0f : (full_colour::magentaKey(p) ? 0.0f : 1.0f);
                    for (int k = 0; k < 3; ++k) {
                        const float c = float((p >> (16 - 8 * k)) & 255u) / 255.0f;
                        sum[k] += c * c * a;
                    }
                    sum[3] += a;
                }
            float* t = &top.rgba[(size_t(ty) * kTexSide + size_t(tx)) * 4];
            for (int k = 0; k < 4; ++k) t[k] = sum[k] / float(n);
            for (int k = 0; k < 3; ++k) mean[k] += sum[k];
            kept += sum[3];
            out.cut = out.cut || t[3] < 0.5f;
        }
    if (kept > 0)
        for (int k = 0; k < 3; ++k) out.mean[k] = float(mean[k] / kept);
    std::vector<Linear> chain{top};
    while (chain.back().side > 1) {
        const Linear& a = chain.back();
        Linear b;
        b.side = a.side / 2;
        b.rgba.assign(size_t(b.side) * size_t(b.side) * 4, 0.0f);
        for (int y = 0; y < b.side; ++y)
            for (int x = 0; x < b.side; ++x)
                for (int k = 0; k < 4; ++k) {
                    float s = 0;
                    for (int dy = 0; dy < 2; ++dy)
                        for (int dx = 0; dx < 2; ++dx)
                            s += a.rgba[(size_t(2 * y + dy) * size_t(a.side) + size_t(2 * x + dx)) * 4 + size_t(k)];
                    b.rgba[(size_t(y) * size_t(b.side) + size_t(x)) * 4 + size_t(k)] = s * 0.25f;
                }
        chain.push_back(std::move(b));
    }
    out.levels.resize(chain.size());
    for (size_t l = 0; l < chain.size(); ++l) store(chain[l], out.levels[l]);
    return true;
}

void sample(const FarTexture& t, int level, float u, float v, float rgba[4]) {
    if (t.levels.empty()) {
        rgba[0] = t.mean[0], rgba[1] = t.mean[1], rgba[2] = t.mean[2], rgba[3] = 1.0f;
        return;
    }
    level = std::clamp(level, 0, int(t.levels.size()) - 1);
    const int side = kTexSide >> level;
    u -= std::floor(u);
    v -= std::floor(v);
    const int x = std::min(side - 1, int(u * float(side))), y = std::min(side - 1, int(v * float(side)));
    const uint8_t* p = &t.levels[size_t(level)][(size_t(y) * size_t(side) + size_t(x)) * 4];
    for (int k = 0; k < 3; ++k) {
        const float c = float(p[k]) / 255.0f;
        rgba[k] = c * c;
    }
    rgba[3] = float(p[3]) / 255.0f;
}

}  // namespace uagfx::realhz
