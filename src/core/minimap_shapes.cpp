#include "core/minimap_shapes.hpp"

#include <algorithm>
#include <cmath>

#include "core/minimap_proto.hpp"

namespace uagfx::minimap::shapes {

void segment(panel::Picture& p, const panel::Box& clip, float x0, float y0, float x1, float y1, float width,
             uint32_t rgb, float a) {
    const float half = width / 2, dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy;
    const int left = std::max(int(clip.x), int(std::floor(std::min(x0, x1) - half - 1)));
    const int right = std::min(int(clip.x + clip.w) - 1, int(std::ceil(std::max(x0, x1) + half + 1)));
    const int top = std::max(int(clip.y), int(std::floor(std::min(y0, y1) - half - 1)));
    const int bottom = std::min(int(clip.y + clip.h) - 1, int(std::ceil(std::max(y0, y1) + half + 1)));
    for (int y = std::max(0, top); y <= std::min(p.height - 1, bottom); ++y)
        for (int x = std::max(0, left); x <= std::min(p.width - 1, right); ++x) {
            const float px = float(x) + 0.5f - x0, py = float(y) + 0.5f - y0;
            const float t = len2 > 0 ? std::clamp((px * dx + py * dy) / len2, 0.0f, 1.0f) : 0.0f;
            const float ex = px - t * dx, ey = py - t * dy;
            const float cover = std::clamp(half + 0.5f - std::sqrt(ex * ex + ey * ey), 0.0f, 1.0f);
            if (cover > 0) panel::over(p.px[size_t(y) * size_t(p.width) + size_t(x)], rgb, cover * a);
        }
}

void ring(panel::Picture& p, float cx, float cy, float r, float width, uint32_t rgb, float a) {
    const float reach = r + width;
    for (int y = std::max(0, int(cy - reach - 1)); y <= std::min(p.height - 1, int(cy + reach + 1)); ++y)
        for (int x = std::max(0, int(cx - reach - 1)); x <= std::min(p.width - 1, int(cx + reach + 1)); ++x) {
            const float d = panel::length(float(x) + 0.5f - cx, float(y) + 0.5f - cy);  // 3.0.11-beta.73: inline
            const float cover = std::clamp(width / 2 + 0.5f - std::fabs(d - r), 0.0f, 1.0f);
            if (cover > 0) panel::over(p.px[size_t(y) * size_t(p.width) + size_t(x)], rgb, cover * a);
        }
}

namespace {

// A triangle's coverage of a pixel's middle: the least of its distances inside its three sides, half a pixel round
// (either way round)
float triangleCover(const float t[6], float px, float py) {
    const float turn = (t[2] - t[0]) * (t[5] - t[1]) - (t[3] - t[1]) * (t[4] - t[0]);
    if (turn == 0) return 0;
    const float sign = turn > 0 ? 1.0f : -1.0f;
    float least = 1e9f;
    for (int i = 0; i < 3; ++i) {
        const float ax = t[2 * i], ay = t[2 * i + 1], bx = t[(2 * i + 2) % 6], by = t[(2 * i + 3) % 6];
        const float ex = bx - ax, ey = by - ay, len = std::sqrt(ex * ex + ey * ey);
        if (len <= 0) return 0;
        least = std::min(least, sign * (ex * (py - ay) - ey * (px - ax)) / len);
    }
    return std::clamp(least + 0.5f, 0.0f, 1.0f);
}

}  // namespace

void triangles(panel::Picture& p, const std::vector<std::array<float, 6>>& tris, uint32_t rgb, float a) {
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (const auto& t : tris)
        for (int i = 0; i < 3; ++i) {
            x0 = std::min(x0, t[size_t(2 * i)]);
            x1 = std::max(x1, t[size_t(2 * i)]);
            y0 = std::min(y0, t[size_t(2 * i + 1)]);
            y1 = std::max(y1, t[size_t(2 * i + 1)]);
        }
    for (int y = std::max(0, int(y0) - 1); y <= std::min(p.height - 1, int(y1) + 1); ++y)
        for (int x = std::max(0, int(x0) - 1); x <= std::min(p.width - 1, int(x1) + 1); ++x) {
            float cover = 0;
            for (const auto& t : tris)
                cover = std::max(cover, triangleCover(t.data(), float(x) + 0.5f, float(y) + 0.5f));
            if (cover > 0) panel::over(p.px[size_t(y) * size_t(p.width) + size_t(x)], rgb, cover * a);
        }
}

void pin(panel::Picture& p, float x, float y, float size) {
    segment(p, panel::Box{0, 0, float(p.width), float(p.height)}, x, y - size * 1.1f, x, y - 1, size * 0.45f,
            kRouteRgb, 1.0f);
    panel::circle(p, x, y - size * 1.75f, size * 0.95f + 1.2f, kBlack, 0.6f);
    panel::circle(p, x, y - size * 1.75f, size * 0.95f, kRouteRgb, 1.0f);
    panel::circle(p, x, y - size * 1.75f, size * 0.34f, kDark, 1.0f);
}

void faceIn(panel::Picture& out, const panel::Picture& pic, float cx, float cy, float r) {
    const int ox = int(std::floor(cx - float(pic.width) / 2)), oy = int(std::floor(cy - float(pic.height) / 2));
    for (int y = 0; y < pic.height; ++y)
        for (int x = 0; x < pic.width; ++x) {
            const int tx = ox + x, ty = oy + y;
            if (tx < 0 || ty < 0 || tx >= out.width || ty >= out.height) continue;
            const float k = std::clamp(r + 0.5f - panel::length(float(tx) + 0.5f - cx, float(ty) + 0.5f - cy), 0.0f,
                                       1.0f);
            const uint32_t c = pic.px[size_t(y) * size_t(pic.width) + size_t(x)];
            if (k <= 0 || !(c >> 24)) continue;
            uint32_t& d = out.px[size_t(ty) * size_t(out.width) + size_t(tx)];
            uint32_t mixed = 0;
            const float keep = 1.0f - float(c >> 24) / 255.0f * k;
            for (int sh = 0; sh <= 24; sh += 8)
                mixed |= uint32_t(std::min(255.0f, float((c >> sh) & 0xFF) * k + float((d >> sh) & 0xFF) * keep)) << sh;
            d = mixed;
        }
}

void guildSign(panel::Picture& out, float x, float y, float r, float s) {
    const float k = r * 1.25f, e = 1.3f * s;
    const auto tri = [&](float grow) {
        return std::vector<std::array<float, 6>>{
            {x, y - k - grow * 1.6f, x + k * 0.95f + grow, y + k * 0.62f + grow, x - k * 0.95f - grow,
             y + k * 0.62f + grow}};
    };
    triangles(out, tri(e), kBlack, 0.75f);
    triangles(out, tri(0), kGuildRing, 1.0f);
}

}  // namespace uagfx::minimap::shapes
