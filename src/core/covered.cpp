#include "core/covered.hpp"

#include <cmath>
#include <cstring>

namespace uagfx::covered {

namespace {

struct Polygon {
    double x[8], y[8];  // a triangle, a corner more at most for each side it is cut by
    int n = 0;
};

// What of it lies on the side of the line where `a` x + `b` y <= `c`
Polygon cut(const Polygon& p, double a, double b, double c) {
    Polygon out;
    for (int i = 0; i < p.n; ++i) {
        const int j = (i + 1) % p.n;
        const double from = c - a * p.x[i] - b * p.y[i], to = c - a * p.x[j] - b * p.y[j];
        if (from >= 0) out.x[out.n] = p.x[i], out.y[out.n++] = p.y[i];
        if ((from >= 0) == (to >= 0)) continue;
        const double t = from / (from - to);
        out.x[out.n] = p.x[i] + (p.x[j] - p.x[i]) * t;
        out.y[out.n++] = p.y[i] + (p.y[j] - p.y[i]) * t;
    }
    return out;
}

double area(const Polygon& p) {
    double sum = 0;
    for (int i = 0; i < p.n; ++i) {
        const int j = (i + 1) % p.n;
        sum += p.x[i] * p.y[j] - p.x[j] * p.y[i];
    }
    return std::fabs(sum) / 2;
}

}  // namespace

double pixels(const FrameRecord& r, const DrawCmd& d, int width, int height) {
    const bool strip = d.primitive == d3d7::PT_TRIANGLESTRIP;
    if (!strip && d.primitive != d3d7::PT_TRIANGLELIST) return 0;
    const std::vector<uint8_t>& bytes = r.vertexBytes();
    const size_t stride = FrameRecord::stride(d.fvf);
    const uint32_t count = d.indexCount ? d.indexCount : d.vertexCount;
    double sum = 0;
    for (uint32_t at = 0; at + 3 <= count; at += strip ? 1 : 3) {
        Polygon p;
        for (uint32_t k = at; k < at + 3; ++k) {
            const uint32_t corner = d.indexCount ? r.indices()[d.firstIndex + k] : k;
            if (corner >= d.vertexCount) break;
            float xy[2];
            std::memcpy(xy, bytes.data() + d.vertexOffset + corner * stride, sizeof xy);
            if (!std::isfinite(xy[0]) || !std::isfinite(xy[1])) break;
            p.x[p.n] = xy[0], p.y[p.n++] = xy[1];
        }
        if (p.n < 3) continue;
        sum += area(cut(cut(cut(cut(p, -1, 0, 0), 1, 0, width), 0, -1, 0), 0, 1, height));
    }
    return sum;
}

}  // namespace uagfx::covered
