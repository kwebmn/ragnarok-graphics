// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 3): the real horizon's strip drawn on the CPU
// in today's two layers - its rows by the rise, the seam at u 0/1, the nearer wins, the threads give the same bytes,
// both layers premultiplied by the coverage
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "core/horizon.hpp"
#include "core/real_horizon.hpp"
#include "core/real_horizon_mesh.hpp"
#include "core/real_horizon_raster.hpp"
#include "core/real_horizon_texture.hpp"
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
    finish(s);
    CHECK(at(s.land, 1, rowOf(0.05f))[3] == 255);
    CHECK(at(s.land, 1, rowOf(0.2f))[3] == 0);
    CHECK(at(s.land, 1, rowOf(0.12f))[3] == 0);
    CHECK(at(s.land, kW / 2, rowOf(0.05f))[3] == 0);  // the other side of the circle
}

TEST(real_horizon_raster_seam) {
    Strip s;
    begin(s, kW, kH);
    draw(s, wall(1000.0f, 0.0f, 0.12f, 200.0f, 0.5f, 0.5f, 0.5f), 0.0f, 2.6e-5f);  // u 0.98 .. 0.02
    finish(s);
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
    finish(s);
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
    finish(a);
    finish(b);
    CHECK(a.land == b.land);
    CHECK(a.light == b.light);
}

TEST(real_horizon_raster_premultiplied) {
    Strip s;
    begin(s, kW, kH);
    draw(s, wall(1000.0f, 0.0f, 0.05f, 100.0f, 0.5f, 0.5f, 0.5f), 0.0f, 2.6e-5f);
    finish(s);
    const int row = rowOf(0.05f);
    CHECK(at(s.land, 1, row)[3] == 255);
    const uint8_t* empty = at(s.land, kW / 2, row);
    CHECK(empty[0] == 0 && empty[1] == 0 && empty[2] == 0 && empty[3] == 0);
    const uint8_t* emptyLight = at(s.light, kW / 2, row);
    CHECK(emptyLight[0] == 0 && emptyLight[1] == 0 && emptyLight[2] == 0 && emptyLight[3] == 0);
    const uint8_t* lit = at(s.light, 1, row);
    CHECK(litPart(float(lit[2]) / 255.0f) > 0.99f && seaPart(float(lit[2]) / 255.0f) < 0.01f);  // in the sun, a land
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
    finish(s);
    CHECK(at(s.land, kW / 3, rowOf(-0.01f))[3] == 255);
    CHECK(at(s.land, kW / 3, rowOf(0.05f))[3] == 0);
}

// 3.0.24-beta.70 (R-WHF87X, the owner from Prontera: «в дали за излудом ... не залито цветом»; Q3's rule in the
// strip): the land under the gaps with a sea's holes - a quad whose middle is a hole by a sea's map is the sea, at the
// water's height in the water's colour; the rest the land as before
TEST(real_horizon_land_ring_with_sea_holes) {
    const float green[3] = {0.1f, 0.4f, 0.1f};
    const auto eastIsSea = [](float x, float) { return x > 0.0f ? 1.0f : 0.0f; };
    const FarMesh ring = landRing(40.0f, green, 150.0f, 3000.0f, eastIsSea, 38.0f);
    size_t sea = 0, land = 0;
    for (const FarVertex& v : ring.v) {
        const bool atSea = std::fabs(v.pos[1] - 38.0f) < 1e-4f;
        CHECK(atSea || std::fabs(v.pos[1] - 40.0f) < 1e-4f);
        if (atSea) {
            ++sea;
            CHECK(v.albedo[2] > v.albedo[1] && v.albedo[1] > v.albedo[0]);  // the water's blue
        } else {
            ++land;
            CHECK(v.albedo[1] == 0.4f);
        }
    }
    CHECK(sea > 0 && land > 0);
    const FarMesh plain = landRing(40.0f, green, 150.0f, 3000.0f);  // no rule: all land, as before
    for (const FarVertex& v : plain.v) CHECK(std::fabs(v.pos[1] - 40.0f) < 1e-4f);
}

// 3.0.27-beta.52 (Nameless Island's north, TestHD 22.12: the painted coast by Veins an olive band in the island's own
// colour, cut off straight beside Niflheim's brown): the land under the gaps in the colours of the maps by it - by a
// map its own, between two a mix of theirs
TEST(real_horizon_land_ring_in_the_maps_colours) {
    const std::vector<MapLand> maps = {{-200.0f, -200.0f, 200.0f, 200.0f, {0.1f, 0.4f, 0.1f}},
                                       {4000.0f, -1000.0f, 6000.0f, 1000.0f, {0.5f, 0.2f, 0.1f}}};
    const auto near = [&](float x, float z, const float want[3]) {
        float got[3];
        landBetween(maps, x, z, got);
        return std::fabs(got[0] - want[0]) < 0.02f && std::fabs(got[1] - want[1]) < 0.02f &&
               std::fabs(got[2] - want[2]) < 0.02f;
    };
    CHECK(near(0.0f, 0.0f, maps[0].albedo) && near(-900.0f, 300.0f, maps[0].albedo));
    CHECK(near(5000.0f, 0.0f, maps[1].albedo) && near(6500.0f, 0.0f, maps[1].albedo));
    float half[3];
    landBetween(maps, 2100.0f, 0.0f, half);  // as far from both
    CHECK(half[0] > 0.2f && half[0] < 0.4f && half[1] > 0.25f && half[1] < 0.35f);
    float none[3] = {0.3f, 0.3f, 0.3f};
    landBetween({}, 0.0f, 0.0f, none);
    CHECK(none[0] == 0.3f && none[2] == 0.3f);  // no maps: as it was
    const float green[3] = {0.1f, 0.4f, 0.1f}, blue[3] = {0.0f, 0.1f, 0.2f};
    const auto westIsSea = [](float x, float) { return x < 0.0f ? 1.0f : 0.0f; };
    const FarMesh ring =
        landRing(40.0f, green, 150.0f, 3000.0f, westIsSea, 38.0f, blue,
                 [&maps](float x, float z, float rgb[3]) { landBetween(maps, x, z, rgb); });
    size_t brown = 0, own = 0;
    for (const FarVertex& v : ring.v) {
        if (std::fabs(v.pos[1] - 38.0f) < 1e-4f) {
            CHECK(v.albedo[2] == 0.2f);  // the sea in its own
            continue;
        }
        float want[3];
        landBetween(maps, v.pos[0], v.pos[2], want);
        CHECK(std::fabs(v.albedo[0] - want[0]) < 1e-6f);
        (v.albedo[0] > 0.4f ? brown : own) += 1;
    }
    CHECK(brown > 0 && own > 0);
}

// 3.0.27-beta.51: the sea's texels marked in the light layer for the sky's shader to show them as the drawn sea; the
// strip turned into the game's world, a mark still. 3.0.27-beta.58: the mark in the shadow's part (seaPart), the sea
// level as any flat ground
TEST(real_horizon_raster_the_seas_mark) {
    const float green[3] = {0.1f, 0.4f, 0.1f}, blue[3] = {0.0f, 0.1f, 0.2f};
    const auto eastIsSea = [](float x, float) { return x > 0.0f ? 1.0f : 0.0f; };
    Strip s;
    begin(s, kW, kH);
    draw(s, landRing(40.0f, green, 150.0f, 3000.0f, eastIsSea, 38.0f, blue), 0.0f, 0.0f);
    finish(s);
    const int row = rowOf(-0.02f);
    const auto third = [&](int x) { return float(at(s.light, x, row)[2]) / 255.0f; };
    CHECK_EQ(int(at(s.land, 2, row)[2]), 51);  // the sea in the colour given
    CHECK(seaPart(third(2)) == 1.0f);
    CHECK(seaPart(third(kW / 2)) < 0.01f && litPart(third(kW / 2)) > 0.99f);  // the land, all of the sun on it
    mirror(s, -1, 1);
    CHECK(seaPart(third(kW / 2 - 3)) == 1.0f);
    CHECK(seaPart(third(2)) < 0.01f && litPart(third(2)) > 0.99f);
}

// 3.0.27-beta.58 (yuno_fild01 looking north east, 23.12: dark dashes all along the painted coasts, (97, 90, 84)
// between a sea of (119, 137, 153) and a land of (141, 124, 105)): the card reads between the strip's texels. The sea
// was marked by a normal no land has, (1, 1): halfway to a level land's (0, 0) a steep slope in the shade. Halfway
// over a coast it is half a sea, level, the land's part of it in the land's own light
TEST(real_horizon_raster_halfway_over_a_coast) {
    const float green[3] = {0.1f, 0.4f, 0.1f}, blue[3] = {0.0f, 0.1f, 0.2f};
    const auto eastIsSea = [](float x, float) { return x > 0.0f ? 1.0f : 0.0f; };
    Strip s;
    begin(s, kW, kH);
    draw(s, landRing(40.0f, green, 150.0f, 3000.0f, eastIsSea, 38.0f, blue), 0.0f, 0.0f);
    finish(s);
    int coasts = 0;
    for (int y = rowOf(-0.02f); y < rowOf(-0.045f); ++y)
        for (int x = 0; x + 1 < kW; ++x) {
            const bool sea = at(s.land, x, y)[1] < 60, next = at(s.land, x + 1, y)[1] < 60;  // the land green
            if (sea == next) continue;
            ++coasts;
            float t[3];
            for (int k = 0; k < 3; ++k)
                t[k] = (float(at(s.light, x, y)[k]) + float(at(s.light, x + 1, y)[k])) / 510.0f;
            CHECK(std::fabs(t[0] * 2.0f - 1.0f) < 0.01f && std::fabs(t[1] * 2.0f - 1.0f) < 0.01f);
            CHECK(std::fabs(seaPart(t[2]) - 0.5f) < 0.01f && litPart(t[2]) > 0.99f);
        }
    CHECK(coasts > 4);
    // the sky's shader takes them so
    std::ifstream f(std::string(UAGFX_SOURCE_DIR) + "/src/win/gpu/shaders.cpp", std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    const size_t from = text.find("float3 skyPanorama("), to = text.find("float3 skyAlong(");
    CHECK(from != std::string::npos && to != std::string::npos && from < to);
    if (from >= to) return;
    const std::string panorama = text.substr(from, to - from);
    CHECK(panorama.find("float sea = saturate(detail.b * 2.0 - 1.0);") != std::string::npos);  // seaPart
    CHECK(panorama.find("float lit = saturate(detail.b * 2.0);") != std::string::npos);        // litPart
}

// 3.0.27-beta.52: the air begins where the land drawn in 3D ends - none of it over that (the owner: «дымка - надо
// убрать»), so none jumps in where the painted land goes on from it
TEST(real_horizon_raster_the_air_from_the_drawn_lands_end) {
    const float green[3] = {0.1f, 0.4f, 0.1f};
    const auto hazeAt = [&](float from, float rise) {
        Strip s;
        begin(s, kW, kH);
        s.hazeFrom = from;
        draw(s, landRing(40.0f, green, 150.0f, 20000.0f), 0.0f, 5e-5f);
        finish(s);
        const int row = rowOf(rise);
        const float d = s.depth[size_t(row) * size_t(kW) + size_t(kW / 4)];
        return std::pair<float, float>(d, float(at(s.light, kW / 4, row)[3]) / 255.0f);
    };
    const auto near = hazeAt(2700.0f, -0.02f), far = hazeAt(2700.0f, -0.0045f), before = hazeAt(0.0f, -0.0045f);
    CHECK(near.first < 2700.0f && near.second == 0.0f);
    CHECK(far.first > 5000.0f);
    CHECK(std::fabs(before.second - (1.0f - std::exp(-before.first * 5e-5f))) < 0.03f);
    CHECK(far.second < before.second - 0.05f);
    CHECK(std::fabs(far.second - (1.0f - std::exp(-(far.first - 2700.0f) * 5e-5f))) < 0.03f);
}

// 3.0.27-beta.47 (louyang's strip: black slits along the sea, its shore in blocks of 40 texels): the land goes on under
// the sea, so that no bare sky shows between their levels; the shore in steps of a degree at most
TEST(real_horizon_land_ring_goes_on_under_the_sea) {
    const float green[3] = {0.1f, 0.4f, 0.1f};
    const auto beyond = [](float x, float z) { return x > 4000.0f || z * z > 9e6f ? 1.0f : 0.0f; };
    const FarMesh ring = landRing(40.0f, green, 150.0f, 3000.0f, beyond, 38.0f);
    size_t land = 0;
    for (const FarVertex& v : ring.v) land += std::fabs(v.pos[1] - 40.0f) < 1e-4f ? 1 : 0;
    CHECK_EQ(land, landRing(40.0f, green, 150.0f, 3000.0f).v.size());  // all of it
    for (size_t q = 0; q + 3 < ring.v.size(); q += 4) {
        const float *a = ring.v[q].pos, *b = ring.v[q + 1].pos, *c = ring.v[q + 2].pos;
        if (std::fabs(a[1] - 38.0f) > 1e-4f) continue;
        const float r = std::hypot(a[0], a[2]), wide = std::hypot(b[0] - a[0], b[2] - a[2]);
        CHECK(wide < 0.0176f * r && std::hypot(c[0], c[2]) < 1.08f * r);
    }
    Strip s;
    begin(s, kW, kH);
    draw(s, ring, 0.0f, 0.0f);
    finish(s);
    for (int x = 0; x < kW; ++x)  // down to where this ring begins, 750 off and 40 lower
        for (int y = rowOf(-0.01f); y < rowOf(horizon::kRiseLow); ++y) CHECK_EQ(int(at(s.land, x, y)[3]), 255);
}

// 3.0.24-beta.58 (task 5): the strip turned into the game's world when its axes point against the files' (map::Axes)
// - x the other way: east comes west, a normal's x the other way; z: north comes south
TEST(real_horizon_raster_mirror) {
    Strip s;
    begin(s, kW, kH);
    draw(s, wall(1000.0f, 0.0f, 0.05f, 100.0f, 1.0f, 0.0f, 0.0f), 0.0f, 2.6e-5f);  // east, facing the eye (-x)
    draw(s, wall(1000.0f, 1.5707963f, 0.05f, 100.0f, 0.0f, 0.0f, 1.0f), 0.0f, 2.6e-5f);  // north, facing -z
    finish(s);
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

// 3.0.24-beta.59 (R-3G7PXB: Prontera's walls striped light and dark): a thin wall's two faces at one distance - the
// face turned to the eye is drawn whichever comes first; the one turned away only where nothing faces the eye
TEST(real_horizon_raster_front_wins) {
    FarMesh out = wall(1000.0f, 0.0f, 0.05f, 100.0f, 1.0f, 0.0f, 0.0f);  // its corners turn away from the eye: red
    FarMesh in = out;  // the same place, its corners turned toward the eye: blue
    std::swap(in.i[1], in.i[2]);
    std::swap(in.i[3], in.i[5]);
    for (FarVertex& v : in.v) v.albedo[0] = 0.0f, v.albedo[2] = 1.0f;
    for (int order = 0; order < 2; ++order) {
        Strip s;
        begin(s, kW, kH);
        draw(s, order ? out : in, 0.0f, 2.6e-5f);
        draw(s, order ? in : out, 0.0f, 2.6e-5f);
        finish(s);
        const uint8_t* c = at(s.land, 1, rowOf(0.05f));
        CHECK(c[2] > 200 && c[0] < 20);  // blue: the face toward the eye
    }
}

// a textured wall: its picture's colours where it is kept, nothing where it is see-through (a leaf's gaps)
TEST(real_horizon_raster_textured) {
    std::vector<uint32_t> argb(16 * 16);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) argb[size_t(y) * 16 + size_t(x)] = y < 8 ? 0xFF20C020u : 0xFFFF00FFu;
    std::vector<FarTexture> table(1);
    CHECK(farTextureOf(argb, 16, 16, false, table[0]));
    FarMesh m = wall(1000.0f, 0.0f, 0.1f, 200.0f, 1.0f, 1.0f, 1.0f);
    // v runs down the wall: its top half (v 0..0.5) green, its lower half see-through
    m.v[0].uv[0] = 0.0f, m.v[0].uv[1] = 1.0f;
    m.v[1].uv[0] = 1.0f, m.v[1].uv[1] = 1.0f;
    m.v[2].uv[0] = 0.0f, m.v[2].uv[1] = 0.0f;
    m.v[3].uv[0] = 1.0f, m.v[3].uv[1] = 0.0f;
    m.tex = {0, 0};
    m.flags = {kTwoSided, kTwoSided};
    Strip s;
    begin(s, kW, kH);
    draw(s, m, 0.0f, 2.6e-5f, nullptr, &table);
    finish(s);
    const uint8_t* high = at(s.land, 1, rowOf(0.15f));
    CHECK(high[3] == 255 && high[1] > 2 * high[0] && high[1] > 100);  // green, linear
    CHECK_EQ(int(at(s.land, 1, rowOf(0.03f))[3]), 0);  // see-through
}

// a slanting edge: the texels it crosses partly covered (the silhouette smooth), premultiplied by it
TEST(real_horizon_raster_soft_edges) {
    FarMesh m;
    const float p[3][3] = {{1000.0f, 0.0f, -20.0f}, {1000.0f, 0.0f, 60.0f}, {1000.0f, -150.0f, -20.0f}};
    for (const auto& q : p) {
        FarVertex v{};
        for (int k = 0; k < 3; ++k) v.pos[k] = q[k];
        v.albedo[0] = v.albedo[1] = v.albedo[2] = 1.0f;
        v.normal[0] = -1.0f;
        v.shadow = 1.0f;
        m.v.push_back(v);
    }
    m.i = {0, 1, 2};
    Strip s;
    begin(s, kW, kH);
    draw(s, m, 0.0f, 2.6e-5f);
    finish(s);
    int partial = 0, whole = 0;
    for (size_t k = 0; k < size_t(kW) * kH; ++k) {
        const uint8_t a = s.land[k * 4 + 3];
        partial += a > 0 && a < 255 ? 1 : 0;
        whole += a == 255 ? 1 : 0;
        CHECK(s.land[k * 4] <= a);  // premultiplied
    }
    CHECK(partial > 5 && whole > 20);
}

// 3.0.24-beta.60 (R-56R8F6: stripes under Izlude): the strip's lowest row made one colour - its own mean - since the
// sky pass goes on with it under the strip (a varied row drew a curtain of stripes down there)
// 3.0.27-beta.59: the last of the rows over kRiseLow, and all under it that same colour - what lies nearer than it
// shows is not known without the land drawn in 3D past the map
TEST(real_horizon_raster_even_low_rows) {
    Strip s;
    begin(s, 8, 14);  // twelve rows over kRiseLow, two under it
    for (int y = 11; y < 14; ++y)
        for (int x = 0; x < 8; ++x) {
            uint8_t* land = &s.land[(size_t(y) * 8 + size_t(x)) * 4];
            uint8_t* light = &s.light[(size_t(y) * 8 + size_t(x)) * 4];
            land[0] = x < 4 ? 200 : 0, land[1] = uint8_t(20 * (y - 11)), land[2] = x < 4 ? 0 : 200, land[3] = 255;
            light[0] = light[1] = 128, light[2] = 255, light[3] = x < 4 ? 10 : 30;
        }
    s.land[(size_t(10) * 8) * 4] = 77;  // a row above: as it is
    evenLowRows(s);
    for (int y = 11; y < 14; ++y)
        for (int x = 0; x < 8; ++x) {
            const uint8_t* land = &s.land[(size_t(y) * 8 + size_t(x)) * 4];
            CHECK(land[0] == 100 && land[1] == 0 && land[2] == 100 && land[3] == 255);
            CHECK(s.light[(size_t(y) * 8 + size_t(x)) * 4 + 3] == 20);
        }
    CHECK(s.land[(size_t(10) * 8) * 4] == 77);
}

// 3.0.27-beta.58 (moc_fild12's south west from a height: the sky pass goes on with the lowest row under the strip -
// an upright edge between the sea and the land from there down to the drawn land): the lowest rows softened along
TEST(real_horizon_raster_soft_last_rows) {
    Strip s;
    s.w = 4096, s.h = 64;
    s.land.assign(size_t(s.w) * size_t(s.h) * 4, 255);
    s.light.assign(s.land.size(), 128);
    for (int y = 0; y < s.h; ++y)
        for (int x = 0; x < s.w; ++x) {
            const bool sea = x >= 1000 && x < 3000;
            const size_t at = (size_t(y) * size_t(s.w) + size_t(x)) * 4;
            s.land[at] = sea ? 10 : 110;
            s.light[at + 2] = sea ? 255 : 128;  // the sea's mark
        }
    softLastRows(s);
    const auto most = [&s](const std::vector<uint8_t>& t, int y, int k) {
        int out = 0;
        for (int x = 0; x < s.w; ++x) {
            const size_t row = size_t(y) * size_t(s.w);
            out = std::max(out, std::abs(int(t[(row + size_t(x)) * 4 + size_t(k)]) -
                                         int(t[(row + size_t((x + 1) % s.w)) * 4 + size_t(k)])));
        }
        return out;
    };
    CHECK(most(s.land, s.h - 1, 0) <= 10 && most(s.light, s.h - 1, 2) <= 13);
    CHECK_EQ(most(s.land, s.h - 24, 0), 100);  // further up as it was
    const auto at = [&s](int x, int y) { return int(s.land[(size_t(y) * size_t(s.w) + size_t(x)) * 4]); };
    CHECK(std::abs(at(1000, s.h - 1) - 60) <= 6 && at(960, s.h - 1) == 110 && at(1040, s.h - 1) == 10);
    CHECK(at(0, s.h - 1) == 110 && at(4095, s.h - 1) == 110);  // the round closed
}
