#include "core/hills.hpp"

#include <algorithm>
#include <cmath>

#include "core/round.hpp"

namespace uagfx::hills {

// 3.0.5-beta.9: roundAway in place of std::round and std::lround - the same answers without the library's call (built
// each frame, a few each of the ground's corners: lroundf the busiest place of a 610M laptop's game thread, R-VMPQKX)
float pack(float nx, float nz) {
    const float a = 1.0f + roundAwayF((std::clamp(nx, -1.0f, 1.0f) * 0.5f + 0.5f) * 2046.0f);
    const float b = roundAwayF((std::clamp(nz, -1.0f, 1.0f) * 0.5f + 0.5f) * 4095.0f);
    return a * 4096.0f + b;
}

Grid build(const std::vector<seams::Triangle>& ground) {
    Grid g;
    const float side = seams::cellSide(ground);
    if (side < 0.5f || ground.empty()) return g;
    const float px = ground[0].v[0].pos[0] - std::floor(ground[0].v[0].pos[0] / side) * side;
    const float pz = ground[0].v[0].pos[2] - std::floor(ground[0].v[0].pos[2] / side) * side;
    struct Sum {
        double x = 0, y = 0, z = 0;
    };
    // 3.0.28-beta.17: the faces' corners gone over once for their bounds, then summed straight into the grid - a map by
    // key held a dozen lookups a cell each picture, 2.4-3.5 % of the renderer's thread; the same sums, the same order
    struct Face {
        float nx, ny, nz;
        int ix[3], iz[3];
    };
    static thread_local std::vector<Face> kept;
    kept.clear();
    kept.reserve(ground.size());
    int x0 = 1 << 30, x1 = -(1 << 30), z0 = 1 << 30, z1 = -(1 << 30);
    double mx = 0, mz = 0;
    for (const seams::Triangle& t : ground) {
        const float ax = t.v[1].pos[0] - t.v[0].pos[0], ay = t.v[1].pos[1] - t.v[0].pos[1],
                    az = t.v[1].pos[2] - t.v[0].pos[2];
        const float bx = t.v[2].pos[0] - t.v[0].pos[0], by = t.v[2].pos[1] - t.v[0].pos[1],
                    bz = t.v[2].pos[2] - t.v[0].pos[2];
        Face f{};
        f.nx = ay * bz - az * by, f.ny = az * bx - ax * bz, f.nz = ax * by - ay * bx;
        const float len = std::sqrt(f.nx * f.nx + f.ny * f.ny + f.nz * f.nz);
        if (len < 1e-6f || std::fabs(f.ny) < 0.5f * len) continue;        // a wall of a cliff, or nothing
        if (f.ny > 0.0f) f.nx = -f.nx, f.ny = -f.ny, f.nz = -f.nz;        // upwards (-y); its length its area's twice
        for (int k = 0; k < 3; ++k) {
            const float* at = t.v[k].pos;
            const int ix = int(roundAway((at[0] - px) / side)), iz = int(roundAway((at[2] - pz) / side));
            f.ix[k] = ix, f.iz[k] = iz;
            x0 = std::min(x0, ix);
            x1 = std::max(x1, ix);
            z0 = std::min(z0, iz);
            z1 = std::max(z1, iz);
            mx += ix;
            mz += iz;
        }
        kept.push_back(f);
    }
    if (kept.empty()) return g;
    // at most kMostSide a side, about the corners' middle
    const double faces = double(kept.size() * 3);
    const int cx = int(roundAway(mx / faces)), cz = int(roundAway(mz / faces));
    x0 = std::max(x0, cx - kMostSide / 2);
    z0 = std::max(z0, cz - kMostSide / 2);
    x1 = std::min(x1, x0 + kMostSide - 1);
    z1 = std::min(z1, z0 + kMostSide - 1);
    g.side = side;
    g.width = x1 - x0 + 1;
    g.height = z1 - z0 + 1;
    g.originX = px + float(x0) * side;
    g.originZ = pz + float(z0) * side;
    std::vector<Sum> raw(size_t(g.width) * size_t(g.height));
    std::vector<uint8_t> have(raw.size(), 0);
    for (const Face& f : kept)
        for (int k = 0; k < 3; ++k) {
            const int ix = f.ix[k] - x0, iz = f.iz[k] - z0;
            if (ix < 0 || iz < 0 || ix >= g.width || iz >= g.height) continue;
            Sum& s = raw[size_t(iz) * size_t(g.width) + size_t(ix)];
            s.x += f.nx;
            s.y += f.ny;
            s.z += f.nz;
        }
    for (size_t at = 0; at < raw.size(); ++at) {
        Sum& s = raw[at];
        const double l = std::sqrt(s.x * s.x + s.y * s.y + s.z * s.z);
        if (l < 1e-9) continue;
        s = Sum{s.x / l, s.y / l, s.z / l};
        have[at] = 1;
    }
    // once over the neighbours (the corner itself counting twice): the hills' light rounder still
    g.packed.assign(raw.size(), 0.0f);
    for (int iz = 0; iz < g.height; ++iz)
        for (int ix = 0; ix < g.width; ++ix) {
            const size_t at = size_t(iz) * size_t(g.width) + size_t(ix);
            if (!have[at]) continue;
            Sum s{raw[at].x, raw[at].y, raw[at].z};
            for (int dz = -1; dz <= 1; ++dz)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int qx = ix + dx, qz = iz + dz;
                    if (qx < 0 || qz < 0 || qx >= g.width || qz >= g.height) continue;
                    const size_t q = size_t(qz) * size_t(g.width) + size_t(qx);
                    if (!have[q]) continue;
                    s.x += raw[q].x;
                    s.y += raw[q].y;
                    s.z += raw[q].z;
                }
            const double l = std::sqrt(s.x * s.x + s.y * s.y + s.z * s.z);
            g.packed[at] = pack(float(s.x / l), float(s.z / l));
        }
    return g;
}

}  // namespace uagfx::hills
