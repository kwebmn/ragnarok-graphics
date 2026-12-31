#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "core/live_picture.hpp"
#include "core/uaui_mesh.hpp"
#include "core/window_panel.hpp"

// The card's drawing for the tests: a triangle list over a picture - a pixel by its middle, the top left rule, the
// texture between its four nearest pixels (its edge's kept), its colour times the corners', premultiplied over
namespace soft_raster {

inline uint32_t sample(const uagfx::LivePicture& t, float u, float v) {
    const float x = u * float(t.width) - 0.5f, y = v * float(t.height) - 0.5f;
    const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
    const float fx = x - float(x0), fy = y - float(y0);
    const auto at = [&](int px, int py) {
        px = std::clamp(px, 0, t.width - 1), py = std::clamp(py, 0, t.height - 1);
        return t.px[size_t(py) * size_t(t.width) + size_t(px)];
    };
    const uint32_t c[4] = {at(x0, y0), at(x0 + 1, y0), at(x0, y0 + 1), at(x0 + 1, y0 + 1)};
    uint32_t out = 0;
    for (int sh = 0; sh <= 24; sh += 8) {
        const auto ch = [&](int i) { return float((c[i] >> sh) & 0xFF); };
        const float top = ch(0) + (ch(1) - ch(0)) * fx, low = ch(2) + (ch(3) - ch(2)) * fx;
        out |= uint32_t(std::clamp(top + (low - top) * fy, 0.0f, 255.0f) + 0.5f) << sh;
    }
    return out;
}

inline void draw(uagfx::panel::Picture& out, const std::vector<uagfx::uaui::Point>& points,
                 const std::vector<int>& indices, const uagfx::LivePicture* texture) {
    using uagfx::uaui::Point;
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const Point* p[3] = {&points[size_t(indices[i])], &points[size_t(indices[i + 1])],
                             &points[size_t(indices[i + 2])]};
        int64_t x[3], y[3];  // 1/256 of a pixel, as the card's
        for (int k = 0; k < 3; ++k) x[k] = std::llround(p[k]->x * 256.0f), y[k] = std::llround(p[k]->y * 256.0f);
        int64_t area = (x[1] - x[0]) * (y[2] - y[0]) - (y[1] - y[0]) * (x[2] - x[0]);
        if (!area) continue;
        if (area < 0) std::swap(p[1], p[2]), std::swap(x[1], x[2]), std::swap(y[1], y[2]), area = -area;
        const auto least = [](const int64_t* v) { return std::min({v[0], v[1], v[2]}); };
        const auto most = [](const int64_t* v) { return std::max({v[0], v[1], v[2]}); };
        const int left = std::max<int>(0, int(least(x) >> 8)), right = std::min<int>(out.width - 1, int(most(x) >> 8));
        const int top = std::max<int>(0, int(least(y) >> 8)), low = std::min<int>(out.height - 1, int(most(y) >> 8));
        for (int py = top; py <= low; ++py)
            for (int px = left; px <= right; ++px) {
                const int64_t cx = int64_t(px) * 256 + 128, cy = int64_t(py) * 256 + 128;
                float share[3];
                bool in = true;
                for (int k = 0; k < 3 && in; ++k) {
                    const int a = (k + 1) % 3, b = (k + 2) % 3;
                    const int64_t dx = x[b] - x[a], dy = y[b] - y[a];
                    const int64_t e = dx * (cy - y[a]) - dy * (cx - x[a]);
                    in = e > 0 || (e == 0 && (dy < 0 || (dy == 0 && dx > 0)));  // clockwise on the screen: left, top
                    share[k] = float(double(e) / double(area));
                }
                if (!in) continue;
                const uint32_t t =
                    texture ? sample(*texture, p[0]->u * share[0] + p[1]->u * share[1] + p[2]->u * share[2],
                                     p[0]->v * share[0] + p[1]->v * share[1] + p[2]->v * share[2])
                            : ~0u;
                uint32_t& to = out.px[size_t(py) * size_t(out.width) + size_t(px)];
                float src[4];
                for (int c = 0; c < 4; ++c) {
                    float colour = 0;
                    for (int k = 0; k < 3; ++k) colour += float((p[k]->argb >> (8 * c)) & 0xFF) * share[k];
                    src[c] = colour * float((t >> (8 * c)) & 0xFF) / 255.0f;
                }
                uint32_t made = 0;
                for (int c = 0; c < 4; ++c) {
                    const float under = float((to >> (8 * c)) & 0xFF);
                    const float over = src[c] + under * (1 - src[3] / 255.0f);
                    made |= uint32_t(std::clamp(over, 0.0f, 255.0f) + 0.5f) << (8 * c);
                }
                to = made;
            }
    }
}

}  // namespace soft_raster
