// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 3): the real horizon's strip drawn on the CPU
// in today's two layers - its rows by the rise, the seam at u 0/1, the nearer wins, the threads give the same bytes,
// both layers premultiplied by the coverage
#include <cmath>
#include <vector>

#include "core/horizon.hpp"
#include "core/real_horizon.hpp"
#include "core/real_horizon_mesh.hpp"
#include "core/real_horizon_raster.hpp"
#include "real_horizon_pool.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::realhz;

namespace {

constexpr int kW = 512, kH = 64;

// an upright quad facing the eye (at the origin, y 0) at distance `d` along azimuth `az` (radians from +x toward +z),
// `half` radians wide, from the eye's height up to `up` units (y = -up)
FarMesh wall(float d, float az, float half, float up, float r, float g, float b) {
    FarMesh m;
    const float a0 = az - half, a1 = az + half;
    const float p[4][3] = {{d * std::cos(a0), 0.0f, d * std::sin(a0)}, {d * std::cos(a1), 0.0f, d * std::sin(a1)},
                           {d * std::cos(a0), -up, d * std::sin(a0)}, {d * std::cos(a1), -up, d * std::sin(a1)}};
    for (int k = 0; k < 4; ++k) {
        FarVertex v{};
        for (int q = 0; q < 3; ++q) v.pos[q] = p[k][q];
        v.albedo[0] = r, v.albedo[1] = g, v.albedo[2] = b;
        v.normal[0] = -std::cos(az), v.normal[1] = 0, v.normal[2] = -std::sin(az);
        v.shadow = 1.0f;
        m.v.push_back(v);
    }
    m.i = {0, 1, 2, 1, 3, 2};
    return m;
}

int rowOf(float rise) { return int(horizon::rowOfRise(rise) * float(kH)); }
const uint8_t* at(const std::vector<uint8_t>& layer, int x, int y) { return &layer[(size_t(y) * kW + size_t(x)) * 4]; }

}  // namespace

TEST(real_horizon_raster_rows) {
    Strip s;
    begin(s, kW, kH);
    draw(s, wall(1000.0f, 0.0f, 0.05f, 100.5f, 0.5f, 0.5f, 0.5f), 0.0f, 2.6e-5f);  // its top at rise ~0.0995
    CHECK(at(s.land, 1, rowOf(0.05f))[3] == 255);
    CHECK(at(s.land, 1, rowOf(0.2f))[3] == 0);
    CHECK(at(s.land, 1, rowOf(0.12f))[3] == 0);
    CHECK(at(s.land, kW / 2, rowOf(0.05f))[3] == 0);  // the other side of the circle
}

TEST(real_horizon_raster_seam) {
    Strip s;
    begin(s, kW, kH);
    draw(s, wall(1000.0f, 0.0f, 0.12f, 200.0f, 0.5f, 0.5f, 0.5f), 0.0f, 2.6e-5f);  // u 0.98 .. 0.02
    const int row = rowOf(0.05f);
    CHECK(at(s.land, 0, row)[3] == 255);
    CHECK(at(s.land, kW - 1, row)[3] == 255);
    CHECK(at(s.land, kW / 2, row)[3] == 0);
    CHECK(at(s.land, kW / 4, row)[3] == 0);
}

TEST(real_horizon_raster_depth) {
    Strip s;
    begin(s, kW, kH);
    draw(s, wall(2000.0f, 1.0f, 0.1f, 300.0f, 1.0f, 0.0f, 0.0f), 0.0f, 2.6e-5f);  // far: red
    draw(s, wall(1000.0f, 1.0f, 0.1f, 100.0f, 0.0f, 0.0f, 1.0f), 0.0f, 2.6e-5f);  // near: blue
    const int x = int(horizon::uOf(std::cos(1.0f), std::sin(1.0f)) * kW);
    const uint8_t* low = at(s.land, x, rowOf(0.02f));
    CHECK(low[2] > 200 && low[0] < 20);  // the near blue in front
    const uint8_t* high = at(s.land, x, rowOf(0.12f));
    CHECK(high[0] > 200 && high[2] < 20);  // over the near one's top: the far red
    CHECK(at(s.light, x, rowOf(0.12f))[3] > at(s.light, x, rowOf(0.02f))[3]);  // farther: more haze
}

TEST(real_horizon_raster_threads) {
    FarMesh m = wall(1000.0f, 0.0f, 0.12f, 200.0f, 0.3f, 0.6f, 0.2f);
    append(m, wall(1500.0f, 2.0f, 0.3f, 250.0f, 0.6f, 0.4f, 0.2f));
    append(m, wall(1800.0f, 4.0f, 0.2f, 120.0f, 0.2f, 0.4f, 0.6f));
    Strip a, b;
    begin(a, kW, kH);
    begin(b, kW, kH);
    draw(a, m, 0.0f, 2.6e-5f);
    draw(b, m, 0.0f, 2.6e-5f, hostPool(4));
    CHECK(a.land == b.land);
    CHECK(a.light == b.light);
}

TEST(real_horizon_raster_premultiplied) {
    Strip s;
    begin(s, kW, kH);
    draw(s, wall(1000.0f, 0.0f, 0.05f, 100.0f, 0.5f, 0.5f, 0.5f), 0.0f, 2.6e-5f);
    const int row = rowOf(0.05f);
    CHECK(at(s.land, 1, row)[3] == 255);
    const uint8_t* empty = at(s.land, kW / 2, row);
    CHECK(empty[0] == 0 && empty[1] == 0 && empty[2] == 0 && empty[3] == 0);
    const uint8_t* emptyLight = at(s.light, kW / 2, row);
    CHECK(emptyLight[0] == 0 && emptyLight[1] == 0 && emptyLight[2] == 0 && emptyLight[3] == 0);
    const uint8_t* lit = at(s.light, 1, row);
    CHECK(lit[2] == 255);  // the shadow: lit
    CHECK(lit[0] < 10);    // the normal toward the eye: x -1 -> 0
}

TEST(real_horizon_land_ring) {
    const float green[3] = {0.1f, 0.4f, 0.1f};
    const FarMesh ring = landRing(40.0f, green, 150.0f, 3000.0f);
    CHECK(!ring.v.empty());
    for (const FarVertex& v : ring.v) {
        CHECK(std::fabs(v.pos[1] - 40.0f) < 1e-4f);
        const float r = std::sqrt(v.pos[0] * v.pos[0] + v.pos[2] * v.pos[2]);
        CHECK(r > 149.0f * kUnitsPerCell && r < 3001.0f * kUnitsPerCell);
    }
    Strip s;  // drawn: the land under the horizon's rows, below the eye
    begin(s, kW, kH);
    draw(s, ring, 0.0f, 2.6e-5f, hostPool(2));
    CHECK(at(s.land, kW / 3, rowOf(-0.01f))[3] == 255);
    CHECK(at(s.land, kW / 3, rowOf(0.05f))[3] == 0);
}

// 3.0.24-beta.58 (task 5): the strip turned into the game's world when its axes point against the files' (map::Axes)
// - x the other way: east comes west, a normal's x the other way; z: north comes south
TEST(real_horizon_raster_mirror) {
    Strip s;
    begin(s, kW, kH);
    draw(s, wall(1000.0f, 0.0f, 0.05f, 100.0f, 1.0f, 0.0f, 0.0f), 0.0f, 2.6e-5f);  // east, facing the eye (-x)
    draw(s, wall(1000.0f, 1.5707963f, 0.05f, 100.0f, 0.0f, 0.0f, 1.0f), 0.0f, 2.6e-5f);  // north, facing -z
    const int row = rowOf(0.05f);
    Strip x = s;
    mirror(x, -1, 1);
    CHECK(at(x.land, kW / 2, row)[0] > 200);  // the red wall west
    CHECK_EQ(int(at(x.land, 1, row)[3]), 0);
    CHECK(at(x.light, kW / 2, row)[0] > 245);  // its normal +x now
    CHECK(at(x.land, kW / 4, row)[2] > 200);  // north stays
    Strip z = s;
    mirror(z, 1, -1);
    CHECK(at(z.land, 3 * kW / 4, row)[2] > 200);  // the blue wall south
    CHECK(at(z.light, 3 * kW / 4, row)[1] > 245);  // its normal +z now
    CHECK(at(z.land, 1, row)[0] > 200);  // east stays
    Strip both = s;
    mirror(both, -1, -1);
    CHECK(at(both.land, kW / 2 + 1, row)[0] > 200);
    CHECK(at(both.land, 3 * kW / 4, row)[2] > 200);
    Strip same = s;
    mirror(same, 1, 1);
    CHECK(same.land == s.land && same.light == s.light);
}
