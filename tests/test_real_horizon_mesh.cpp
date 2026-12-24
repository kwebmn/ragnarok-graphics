// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 2): a neighbour's far triangles - its
// ground a quad a cell in its textures' average colours, its models kept by the landmark rule, its water, its place,
// its level (the sea rule) and the landmarks raised by distance
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "core/airships.hpp"
#include "core/gnd.hpp"
#include "core/horizon_terrain.hpp"
#include "core/real_horizon.hpp"
#include "core/real_horizon_mesh.hpp"
#include "core/rsm.hpp"
#include "core/rsw.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::realhz;

namespace {

// a w x h flat ground at height y, one texture, lightmap brightness 200; cell (vx, vy) void (no top) when vx >= 0
gnd::Ground flat(int w, int h, float y, int vx = -1, int vy = -1) {
    gnd::Ground g;
    g.width = w, g.height = h, g.zoom = 10.0f;
    g.textures = {"grass.bmp"};
    gnd::Lightmap lm;
    for (uint8_t& b : lm.brightness) b = 200;
    for (uint8_t& c : lm.rgb) c = 0;
    g.lightmaps.push_back(lm);
    gnd::Surface s;
    s.texture = 0;
    s.lightmap = 0;
    g.surfaces.push_back(s);
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            gnd::Cell c;
            for (float& v : c.h) v = y;
            c.top = (i == vx && j == vy) ? -1 : 0;
            g.cells.push_back(c);
        }
    return g;
}

// its mean alone (no table of textures: drawn in that colour)
bool green(const std::string& name, int& index, float rgb[3]) {
    if (name != "grass.bmp") return false;
    index = -1;
    rgb[0] = 0.1f, rgb[1] = 0.5f, rgb[2] = 0.1f;
    return true;
}

// in the table at 3
bool tabled(const std::string& name, int& index, float rgb[3]) {
    if (!green(name, index, rgb)) return false;
    index = 3;
    return true;
}

}  // namespace

TEST(real_horizon_mesh_ground) {
    const FarMesh m = groundOf(flat(4, 4, 0.0f, 1, 2), green);
    CHECK_EQ(m.v.size(), size_t(15 * 4));
    CHECK_EQ(m.i.size(), size_t(30 * 3));
    for (const FarVertex& v : m.v) {
        CHECK(std::fabs(v.normal[1] + 1.0f) < 1e-4f);  // up is -y
        CHECK(std::fabs(v.albedo[1] - 0.5f) < 1e-4f);
        CHECK(std::fabs(v.shadow - 200.0f / 255.0f) < 1e-3f);
    }
    // the cells' places: the ground's middle at 0, a cell 10 units
    float lo = 1e9f, hi = -1e9f;
    for (const FarVertex& v : m.v) lo = std::min(lo, v.pos[0]), hi = std::max(hi, v.pos[0]);
    CHECK(std::fabs(lo + 20.0f) < 1e-4f && std::fabs(hi - 20.0f) < 1e-4f);
}

TEST(real_horizon_mesh_keep) {
    size_t seen = 0;
    CHECK(keepModel(10.0f, 10.0f, 0.0f, true, seen));     // a town: all
    CHECK(keepModel(120.0f, 10.0f, 0.0f, false, seen));   // a field's tall one
    CHECK(keepModel(10.0f, 150.0f, 0.0f, false, seen));   // a field's wide one
    int kept = 0;
    for (int k = 0; k < 16; ++k) kept += keepModel(10.0f, 10.0f, 0.0f, false, seen) ? 1 : 0;
    CHECK_EQ(kept, 2);  // every 8th small one
}

// 3.0.27-beta.50 (TestHD 22.12, from yuno_fild11 over the sea: rusty panels full of holes standing in the water -
// ein_fild10's pier, its six pillars tall enough, its deck, rails and stairs of small pieces one in eight; a field's
// trees with one in eight of the bushes their crowns are made of): a small one standing over its ground is a part of
// something - kept, and none of the count of the others
TEST(real_horizon_mesh_keep_what_stands_over_the_ground) {
    size_t seen = 0;
    int kept = 0;
    for (int k = 0; k < 16; ++k) kept += keepModel(1.0f, 40.0f, 41.0f, false, seen) ? 1 : 0;  // the pier's plates
    CHECK_EQ(kept, 16);
    CHECK_EQ(seen, size_t(0));
    kept = 0;
    for (int k = 0; k < 16; ++k) kept += keepModel(10.0f, 10.0f, 3.0f, false, seen) ? 1 : 0;  // a bush on a slope
    for (int k = 0; k < 16; ++k) kept += keepModel(10.0f, 10.0f, -20.0f, false, seen) ? 1 : 0;  // sunk in the ground
    for (int k = 0; k < 16; ++k) kept += keepModel(10.0f, 10.0f, std::nanf(""), false, seen) ? 1 : 0;  // off its map
    CHECK_EQ(kept, 6);
}

// 3.0.27-beta.51 (TestHD 22.12, from yuno_fild11 west: ein_fild10's trees, their crowns of bushes in the air - the
// raised kept since .50, the trunks under them one in eight; over the 151 fields 7261 small ones hold up what is over
// them - trunks, a mine's props, a bridge's pillars): what a kept raised one stands on is kept with it
TEST(real_horizon_mesh_keep_what_holds_the_raised_up) {
    std::vector<Stood> models;
    const auto put = [&](float x, float z, float y, float height, float width, float over) {
        models.push_back({x, y, z, height, width, over});
        return models.size() - 1;
    };
    for (int k = 0; k < 8; ++k) put(1000.0f + 50.0f * float(k), 0.0f, 0.0f, 10.0f, 10.0f, 0.0f);  // the count's turns
    std::vector<size_t> held, not_held, raised;
    for (int k = 0; k < 7; ++k) {  // up is -y: a tree each, its crown 40 wide at 30 over the ground
        const float x = 200.0f * float(k);
        held.push_back(put(x + 3.0f, 500.0f, 0.0f, 32.0f, 6.0f, 0.0f));  // its trunk, into the crown
        raised.push_back(put(x, 500.0f, -30.0f, 16.0f, 40.0f, 30.0f));
    }
    for (int k = 0; k < 7; ++k) {
        const float x = 200.0f * float(k);
        not_held.push_back(put(x - 5.0f, 505.0f, 0.0f, 8.0f, 8.0f, 0.0f));    // the grass under it
        not_held.push_back(put(x + 60.0f, 500.0f, 0.0f, 32.0f, 6.0f, 0.0f));  // a bare trunk beside it
    }
    const size_t deck = put(-900.0f, 0.0f, -40.0f, 5.0f, 160.0f, 40.0f);  // a big one raised: a bridge's deck
    held.push_back(put(-840.0f, 0.0f, 0.0f, 37.0f, 8.0f, 0.0f));          // its leg, 3 short of it
    const size_t off = put(-840.0f, 5.0f, 0.0f, 37.0f, 8.0f, std::nanf(""));  // off its map: not known, by its place
    const std::vector<uint8_t> kept = keptModels(models, false);
    CHECK_EQ(kept.size(), models.size());
    for (const size_t k : held) CHECK_EQ(int(kept[k]), 1);
    for (const size_t k : raised) CHECK_EQ(int(kept[k]), 1);
    CHECK_EQ(int(kept[deck]), 1);
    CHECK_EQ(int(kept[off]), 1);
    size_t seen = 0;  // all the others by their turn, as before
    for (size_t k = 0; k < models.size(); ++k) {
        const Stood& m = models[k];
        const bool turn = keepModel(m.height, m.width, m.over, false, seen);
        const bool holds = std::find(held.begin(), held.end(), k) != held.end() || k == off;
        CHECK_EQ(int(kept[k]), turn || holds ? 1 : 0);
    }
    size_t others = 0;
    for (const size_t k : not_held) others += kept[k];
    CHECK(others <= 3);  // 14 of them, one in eight
    const std::vector<uint8_t> all = keptModels(models, true);
    CHECK_EQ(size_t(std::count(all.begin(), all.end(), uint8_t(1))), models.size());  // a town: all
    CHECK(keptModels({}, false).empty());
}

TEST(real_horizon_mesh_water) {
    gnd::Ground g = flat(5, 1, 0.0f);
    for (int i = 1; i <= 3; ++i)
        for (float& v : g.cells[size_t(i)].h) v = 30.0f;  // under the water at 20 (up is -y)
    const FarMesh w = waterOf(g, 20.0f, false);
    CHECK_EQ(w.v.size(), size_t(4));  // one run, one quad
    CHECK_EQ(w.i.size(), size_t(6));
    for (const FarVertex& v : w.v) CHECK(std::fabs(v.pos[1] - 20.0f) < 1e-4f);
    CHECK(waterOf(flat(5, 1, 0.0f), 20.0f, false).v.empty());
}

// 3.0.27-beta.51 (TestHD 22.12 from over Nameless Island, Alberta: a bright teal band between the sea and the sky): the
// far water in its map's own water's colour, its triangles marked as water; that colour by the water's picture - lit by
// the day and shown as the sky's pass does, the deep water's own (half its picture: water_ps)
TEST(real_horizon_mesh_water_in_its_own_colour) {
    const float own[3] = {0.02f, 0.05f, 0.07f};
    const FarMesh w = waterOf(flat(3, 1, 30.0f), 20.0f, false, nullptr, own);
    CHECK(!w.v.empty() && w.flags.size() * 3 == w.i.size());
    for (const FarVertex& v : w.v)
        for (int k = 0; k < 3; ++k) CHECK_EQ(v.albedo[k], own[k]);
    for (const uint8_t f : w.flags) CHECK((f & kSea) != 0 && (f & kTwoSided) != 0);
    for (const uint8_t f : groundOf(flat(3, 1, 30.0f), green).flags) CHECK((f & kSea) == 0);
    const horizon::LightSet day = horizon::lightAt(0.0f, 0.7f);
    // the game's water000, water100, water200, water300: their pictures' means
    for (const std::array<float, 3>& mean : {std::array<float, 3>{24, 111, 151}, std::array<float, 3>{5, 75, 97},
                                             std::array<float, 3>{50, 151, 157}, std::array<float, 3>{45, 63, 95}}) {
        float linear[3], body[3];
        for (int k = 0; k < 3; ++k) linear[k] = mean[size_t(k)] / 255.0f * (mean[size_t(k)] / 255.0f);
        waterBody(linear, body);
        const horizon::Rgb lit = horizon::toDisplay({body[0] * (day.ambient.r + day.sun.r * 0.88f),
                                                     body[1] * (day.ambient.g + day.sun.g * 0.88f),
                                                     body[2] * (day.ambient.b + day.sun.b * 0.88f)});
        CHECK(std::fabs(lit.r - 0.505f * mean[0] / 255.0f) < 0.04f);
        CHECK(std::fabs(lit.g - 0.505f * mean[1] / 255.0f) < 0.04f);
        CHECK(std::fabs(lit.b - 0.505f * mean[2] / 255.0f) < 0.04f);
    }
}

// 3.0.27-beta.47: a river in high land ends where its bed comes down by the map's edge (core/real_horizon_edges) - its
// water would hang in the air over the slope
TEST(real_horizon_mesh_water_where_the_ground_comes_down) {
    const gnd::Ground g = flat(6, 1, 30.0f);
    std::vector<float> drops(7 * 2, 0.0f);
    drops[0] = drops[7] = 90.0f, drops[1] = drops[8] = 40.0f, drops[2] = drops[9] = 2.0f;
    const FarMesh w = waterOf(g, 20.0f, false, &drops);
    CHECK_EQ(w.v.size(), size_t(4));
    float west = 1e9f;
    for (const FarVertex& v : w.v) west = std::min(west, v.pos[0]);
    CHECK(std::fabs(west + 10.0f) < 1e-4f);  // from the third cell on: its ground down by 2 at most
}

// 3.0.24-beta.60 (R-56R8F6: Izlude's island a plateau): the landmarks' raise stretches their models up from the ground
// under each one, by the instance's distance from the eye; the ground itself stays as it is
TEST(real_horizon_mesh_raise_models) {
    FarMesh m;
    for (float y : {-20.0f, 5.0f}) {  // a top 20 up, a foundation 5 under the ground at 0
        FarVertex v{};
        v.pos[0] = 1000.0f * kUnitsPerCell, v.pos[1] = y;
        m.v.push_back(v);
    }
    FarVertex nearTop{};
    nearTop.pos[0] = 100.0f * kUnitsPerCell, nearTop.pos[1] = -20.0f;
    m.v.push_back(nearTop);
    m.parts = {{0, 2, 0.0f, 1000.0f * kUnitsPerCell, 0.0f}, {2, 1, 0.0f, 100.0f * kUnitsPerCell, 0.0f}};
    raiseModels(m, 4.0f);
    CHECK(std::fabs(m.v[0].pos[1] + 80.0f) < 1e-3f);  // 1000 cells: x4 from its ground
    CHECK(std::fabs(m.v[1].pos[1] - 5.0f) < 1e-4f);   // under the ground: as it is
    CHECK(std::fabs(m.v[2].pos[1] + 20.0f) < 1e-4f);  // 100 cells: none
    raiseModels(m, 1.0f);  // off
    CHECK(std::fabs(m.v[0].pos[1] + 80.0f) < 1e-3f);
}

// 3.0.27-beta.54 (from Geffen's west shore, TestHD 22.12: pieces of a watchtower and of hanging bridges in the sky, no
// two together): each instance was stretched from the ground right under its own middle, so in 36 of the sheet's 40
// towns what touches was torn apart - a storey out over a cliff's edge, a bridge's middle over its gorge, a pillar
// through its deck. Now what holds together goes up together: every corner by its place alone
namespace {

// a box of a model: its middle's place, half its width along x and z, its top and its foot (up is -y); its corners in
// eighths of its width too, as a real model's
void boxOf(FarMesh& m, float x, float z, float hx, float hz, float top, float foot) {
    const uint32_t first = uint32_t(m.v.size());
    for (int k = 0; k < 9; ++k)
        for (const float y : {top, foot})
            for (const float side : {-hz, hz}) {
                FarVertex v{};
                v.pos[0] = x + hx * (float(k) / 4.0f - 1.0f), v.pos[1] = y, v.pos[2] = z + side;
                m.v.push_back(v);
            }
    m.parts.push_back({first, uint32_t(m.v.size()) - first, foot, x, z});
}

// 20 x 4 cells at 0, the columns [from, to) `down` under them
gnd::Ground sunk(int from, int to, float down) {
    gnd::Ground g = flat(20, 4, 0.0f);
    for (int j = 0; j < 4; ++j)
        for (int i = from; i < to; ++i)
            for (float& h : g.cells[size_t(j) * 20 + size_t(i)].h) h = down;
    return g;
}

// the raise at its whole, four times: as far away as that (the places kept beside for the checks)
void raisedFar(FarMesh& m, const gnd::Ground& g, float water = kNoWater) {
    footModels(m, g, water);
    constexpr float kFar = 1000.0f * kUnitsPerCell;
    for (FarVertex& v : m.v) v.pos[0] += kFar;
    for (FarPart& p : m.parts) p.x += kFar;
    raiseModels(m, 4.0f);
    for (FarVertex& v : m.v) v.pos[0] -= kFar;
}

// a part's corner nearest a place, of its top (or its foot): its height
float heightBy(const FarMesh& m, size_t part, float x, bool top) {
    const FarPart& p = m.parts[part];
    float best = 1e9f, y = 0.0f;
    for (uint32_t q = p.first; q < p.first + p.count; ++q) {
        if ((((q - p.first) / 2) % 2 == 0) != top) continue;
        const float off = std::fabs(m.v[q].pos[0] - x);
        if (off < best) best = off, y = m.v[q].pos[1];
    }
    return y;
}

}  // namespace

TEST(real_horizon_mesh_foot_tower) {  // a tower at a cliff's edge, its upper storey out over the low ground
    const gnd::Ground g = sunk(10, 20, 100.0f);
    FarMesh m;
    boxOf(m, -20.0f, 0.0f, 18.0f, 15.0f, -40.0f, 0.0f);   // stands on the high ground
    boxOf(m, 12.0f, 0.0f, 20.0f, 15.0f, -90.0f, -40.0f);  // its middle over the low one, 140 over it
    boxOf(m, 80.0f, 0.0f, 10.0f, 10.0f, 60.0f, 100.0f);   // a house below, by itself
    raisedFar(m, g);
    CHECK(std::fabs(heightBy(m, 0, -20.0f, false)) < 1e-2f);            // its foot where it stood
    CHECK(std::fabs(heightBy(m, 0, -20.0f, true) + 160.0f) < 1e-2f);    // 40 tall: 160
    CHECK(std::fabs(heightBy(m, 1, -8.0f, false) + 160.0f) < 1.0f);     // the storey on it
    CHECK(std::fabs(heightBy(m, 1, 32.0f, false) + 160.0f) < 1.0f);     // level
    CHECK(std::fabs(heightBy(m, 1, 12.0f, true) + 360.0f) < 1.0f);
    CHECK(std::fabs(heightBy(m, 2, 80.0f, false) - 100.0f) < 1e-2f);    // the house from its own ground
    CHECK(std::fabs(heightBy(m, 2, 80.0f, true) + 60.0f) < 1e-2f);
}

TEST(real_horizon_mesh_foot_bridge) {  // a bridge over a gorge 100 deep, a pillar under it from the gorge's floor
    const gnd::Ground g = sunk(5, 15, 100.0f);
    FarMesh m;
    boxOf(m, -45.0f, 0.0f, 20.0f, 10.0f, -6.0f, 0.0f);  // from the west's edge
    boxOf(m, -8.0f, 0.0f, 19.0f, 10.0f, -4.0f, 3.0f);   // sagging a little, nothing but the gorge under it
    boxOf(m, 28.0f, 0.0f, 19.0f, 10.0f, -4.0f, 3.0f);
    boxOf(m, 62.0f, 0.0f, 17.0f, 10.0f, -6.0f, 0.0f);  // to the east's
    boxOf(m, 10.0f, 0.0f, 4.0f, 4.0f, 4.0f, 100.0f);   // the pillar, its top at the deck's foot
    raisedFar(m, g);
    for (size_t k : {0u, 1u, 2u, 3u})
        for (const float x : {-60.0f, -45.0f, -26.0f, -8.0f, 10.0f, 28.0f, 46.0f, 62.0f})
            if (std::fabs(x - m.parts[k].x + 1000.0f * kUnitsPerCell) < 19.0f)
                CHECK(std::fabs(heightBy(m, k, x, false)) < 12.0f);  // the deck where it was
    CHECK(heightBy(m, 4, 10.0f, true) > -12.0f);                    // the pillar's top at it, not 300 over it
    CHECK(std::fabs(heightBy(m, 4, 10.0f, false) - 100.0f) < 1e-2f);
}

// a roof's three rows, one on another, on a house by a cliff's foot; a crown on its trunk
TEST(real_horizon_mesh_foot_roof) {
    const gnd::Ground g = sunk(10, 20, 30.0f);
    FarMesh m;
    boxOf(m, 25.0f, 0.0f, 15.0f, 15.0f, -10.0f, 30.0f);   // the house on the low ground, 40 tall
    boxOf(m, 12.0f, 0.0f, 25.0f, 17.0f, -20.0f, -10.0f);  // the roof, out over the high ground
    boxOf(m, -3.0f, 0.0f, 12.0f, 10.0f, -30.0f, -20.0f);  // its middle over the high ground
    boxOf(m, -3.0f, 0.0f, 6.0f, 6.0f, -40.0f, -30.0f);
    boxOf(m, 80.0f, 0.0f, 2.0f, 2.0f, 0.0f, 30.0f);     // a trunk
    boxOf(m, 80.0f, 0.0f, 14.0f, 14.0f, -40.0f, 0.0f);  // its crown, too broad for the trunk to be a wall
    raisedFar(m, g);
    CHECK(std::fabs(heightBy(m, 0, 25.0f, true) + 130.0f) < 1e-2f);  // 40 tall from 30: 160
    for (size_t k : {1u, 2u, 3u}) {  // each row's foot at the top of the one under it, and level
        const float x = m.parts[k].x - 1000.0f * kUnitsPerCell;
        CHECK(std::fabs(heightBy(m, k, x, false) - heightBy(m, k - 1, x, true)) < 1e-2f);
        CHECK(std::fabs(heightBy(m, k, -100.0f, true) - heightBy(m, k, 100.0f, true)) < 1e-2f);
    }
    CHECK(std::fabs(heightBy(m, 5, 80.0f, false) - heightBy(m, 4, 80.0f, true)) < 1e-2f);
}

TEST(real_horizon_mesh_foot_cliff) {  // a cliff's side, a model between two terraces: no higher than the upper
    const gnd::Ground g = sunk(10, 20, 60.0f);
    FarMesh m;
    boxOf(m, 5.0f, 0.0f, 20.0f, 15.0f, 0.0f, 62.0f);     // its middle over the low ground, its top level with the high
    boxOf(m, 5.0f, 0.0f, 20.0f, 15.0f, -2.0f, 50.0f);    // one that hangs, 10 over the low ground
    boxOf(m, 60.0f, 0.0f, 15.0f, 15.0f, 20.0f, 60.0f);   // a house on the low ground alone
    raisedFar(m, g);
    CHECK(std::fabs(heightBy(m, 0, 5.0f, true)) < 1e-2f);
    CHECK(heightBy(m, 1, 5.0f, true) > -8.5f);
    CHECK(std::fabs(heightBy(m, 2, 60.0f, true) + 100.0f) < 1e-2f);
}

TEST(real_horizon_mesh_foot_air) {  // an airship: nothing holds it - moved up, its shape its own
    const gnd::Ground g = flat(20, 4, 0.0f);
    FarMesh m;
    boxOf(m, 0.0f, 0.0f, 50.0f, 15.0f, -60.0f, -30.0f);
    boxOf(m, 80.0f, 0.0f, 10.0f, 10.0f, -20.0f, 0.0f);
    raisedFar(m, g);
    CHECK(std::fabs(heightBy(m, 0, 0.0f, false) + 120.0f) < 1e-2f);  // its foot 30 up: four times as high
    CHECK(std::fabs(heightBy(m, 0, 0.0f, true) + 150.0f) < 1e-2f);   // 30 tall as before
    CHECK(std::fabs(heightBy(m, 1, 80.0f, true) + 80.0f) < 1e-2f);   // the house beside it stretched
}

TEST(real_horizon_mesh_foot_island) {  // rocks and a castle hanging in the air, joined to a cliff by their upper row
    const gnd::Ground g = sunk(10, 20, 100.0f);
    FarMesh m;
    boxOf(m, 60.0f, 0.0f, 15.0f, 15.0f, 20.0f, 50.0f);    // the lowest rock, nothing by it
    boxOf(m, 60.0f, 0.0f, 20.0f, 15.0f, -10.0f, 20.0f);   // the row on it
    boxOf(m, 60.0f, 0.0f, 10.0f, 10.0f, -60.0f, -10.0f);  // the castle
    boxOf(m, -4.0f, 0.0f, 16.0f, 15.0f, -10.0f, 20.0f);   // a rock out of the cliff
    boxOf(m, 27.0f, 0.0f, 14.0f, 15.0f, -10.0f, 20.0f);   // the one between
    raisedFar(m, g);
    const float row = heightBy(m, 1, 60.0f, true);
    CHECK(std::fabs(heightBy(m, 4, 27.0f, true) - row) < 1e-2f);
    CHECK(std::fabs(heightBy(m, 3, -4.0f, true) - row) < 1e-2f);
    CHECK(std::fabs(heightBy(m, 1, 60.0f, false) - heightBy(m, 0, 60.0f, true)) < 1e-2f);
    CHECK(std::fabs(heightBy(m, 2, 60.0f, false) - row) < 1e-2f);
    CHECK(std::fabs(heightBy(m, 2, 60.0f, true) - (row - 200.0f)) < 1e-2f);  // the castle 50 tall: four times
}

TEST(real_horizon_mesh_foot_cloud) {  // two rows of rock with nothing near them: moved up together, as they are
    const gnd::Ground g = flat(20, 4, 0.0f);
    FarMesh m;
    boxOf(m, 0.0f, 0.0f, 15.0f, 15.0f, -60.0f, -30.0f);
    boxOf(m, 0.0f, 0.0f, 20.0f, 15.0f, -90.0f, -60.0f);
    raisedFar(m, g);
    CHECK(std::fabs(heightBy(m, 0, 0.0f, false) + 120.0f) < 1e-2f);
    CHECK(std::fabs(heightBy(m, 1, 0.0f, false) + 150.0f) < 1e-2f);
    CHECK(std::fabs(heightBy(m, 1, 0.0f, true) + 180.0f) < 1e-2f);
}

TEST(real_horizon_mesh_foot_water) {  // what floats on the sea or stands in it: from the water, not from its bed
    const gnd::Ground g = flat(20, 4, 60.0f);
    FarMesh m;
    boxOf(m, -40.0f, 0.0f, 20.0f, 8.0f, -20.0f, 14.0f);  // a ship, 4 of it under the water
    boxOf(m, 30.0f, 0.0f, 3.0f, 3.0f, -20.0f, 60.0f);    // a pier's pillar
    boxOf(m, 30.0f, 0.0f, 20.0f, 10.0f, -24.0f, -20.0f);  // its deck, 30 over the water
    raisedFar(m, g, 10.0f);
    CHECK(std::fabs(heightBy(m, 0, -40.0f, false) - 14.0f) < 1e-2f);  // not 184 up in the air
    CHECK(std::fabs(heightBy(m, 0, -40.0f, true) + 110.0f) < 1e-2f);
    CHECK(std::fabs(heightBy(m, 2, 30.0f, false) + 110.0f) < 1e-2f);
    CHECK(std::fabs(heightBy(m, 1, 30.0f, true) + 110.0f) < 1e-2f);
    CHECK(std::fabs(heightBy(m, 1, 30.0f, false) - 60.0f) < 1e-2f);
}

TEST(real_horizon_mesh_foot_airship) {  // one moored: up with its mast's top, its shape its own
    const gnd::Ground g = flat(20, 4, 0.0f);
    FarMesh m;
    boxOf(m, 0.0f, 0.0f, 10.0f, 10.0f, -40.0f, 0.0f);      // the mast's tower
    boxOf(m, 40.0f, 0.0f, 32.0f, 12.0f, -70.0f, -30.0f);   // the ship at its top
    boxOf(m, -60.0f, 0.0f, 32.0f, 12.0f, -45.0f, -5.0f);   // one down on the ground
    m.parts[1].up = m.parts[2].up = 0.0f;
    raisedFar(m, g);
    CHECK(std::fabs(heightBy(m, 0, 0.0f, true) + 160.0f) < 1e-2f);
    CHECK(std::fabs(heightBy(m, 1, 40.0f, false) + 120.0f) < 1e-2f);  // 30 up: four times as high
    CHECK(std::fabs(heightBy(m, 1, 40.0f, true) + 160.0f) < 1e-2f);   // 40 tall as before
    CHECK(std::fabs(heightBy(m, 2, -60.0f, false) + 20.0f) < 1e-2f);
    CHECK(std::fabs(heightBy(m, 2, -60.0f, true) + 60.0f) < 1e-2f);
}

// the ground's height at a place (its cell's corners between them) - an instance's foot
TEST(real_horizon_mesh_ground_at) {
    gnd::Ground g = flat(2, 1, 0.0f);
    g.cells[1].h[1] = g.cells[1].h[3] = -10.0f;  // the second cell rising to 10 at its far side
    CHECK(std::fabs(groundAt(g, -5.0f, 0.0f)) < 1e-4f);           // the first cell's middle
    CHECK(std::fabs(groundAt(g, 5.0f, 0.0f) + 5.0f) < 1e-4f);     // halfway up the second
    CHECK(std::isnan(groundAt(g, 50.0f, 0.0f)));                   // off the ground
}

// a sea map's water over its cells with no ground too (the game's sea has no floor under it): its islands' cliffs go
// down into it, not into the void
TEST(real_horizon_mesh_sea_water) {
    gnd::Ground g = flat(4, 1, 0.0f);
    g.cells[1].top = g.cells[2].top = -1;  // no ground: the open sea
    CHECK(waterOf(g, 20.0f, false).v.empty());
    const FarMesh w = waterOf(g, 20.0f, true);
    CHECK_EQ(w.v.size(), size_t(4));  // one run over the two
}

TEST(real_horizon_mesh_place_and_level) {
    FarMesh m = groundOf(flat(2, 2, 0.0f), green);
    place(m, 100.0f, -50.0f, 7.0f);
    CHECK(std::fabs(m.v[0].pos[0] - (-10.0f + 100.0f)) < 1e-4f);
    CHECK(std::fabs(m.v[0].pos[1] - 7.0f) < 1e-4f);
    // the sea rule: half its ground under its water - levelled by the water
    gnd::Ground sea = flat(4, 1, 0.0f);
    for (int i = 2; i < 4; ++i)
        for (float& v : sea.cells[size_t(i)].h) v = 50.0f;
    const FarMesh seaGround = groundOf(sea, green);
    CHECK(seaMap(seaGround, 20.0f));
    CHECK(!seaMap(groundOf(flat(4, 1, 0.0f), green), 20.0f));
    CHECK(std::fabs(liftOf(seaGround, 3.0f, true, 47.0f, 20.0f) - 27.0f) < 1e-4f);
    CHECK(std::fabs(liftOf(groundOf(flat(2, 2, -6.0f), green), 3.0f, false, 0, 0) - 9.0f) < 1e-4f);
    CHECK(std::fabs(medianHeight(groundOf(flat(2, 2, 3.0f), green)) - 3.0f) < 1e-4f);
}

// 3.0.27-beta.47 (alb2trea's strip: the sea a band seven degrees up over the horizon): the level one stands at on a map
// - its ground's median; where most of its ground lies under its water, the median of what stands over it
TEST(real_horizon_mesh_standing_level) {
    gnd::Ground g = flat(20, 1, 80.0f);  // a sea's bed ...
    for (int i = 0; i < 5; ++i)
        for (float& v : g.cells[size_t(2 * i)].h) v = -10.0f - float(i);  // ... and an island
    for (int i = 1; i < 20; i += 2) g.cells[size_t(i)].top = -1;           // (apart: no walls between them)
    const FarMesh m = groundOf(g, green);
    CHECK(std::fabs(standingLevel(m, 45.0f) + 12.0f) < 1e-4f);     // the island's
    CHECK(std::fabs(standingLevel(m, 200.0f) - 80.0f) < 1e-4f);    // the water far under it all: the median
    CHECK(std::fabs(standingLevel(m, -100.0f) + 100.0f) < 1e-4f);  // nothing over the water: at it
}

// 3.0.24-beta.58 (task 5): a far map's black cells at its edges (the «outside» the game shows no one) are not land -
// the mock-up's rule: a texture this dark on average is left out
TEST(real_horizon_mesh_void_cells) {
    gnd::Ground g = flat(2, 1, 0.0f);
    g.textures.push_back("black.bmp");
    gnd::Surface dark;
    dark.texture = 1;
    dark.lightmap = 0;
    g.surfaces.push_back(dark);
    g.cells[1].top = 1;
    const auto avg = [](const std::string& name, int& index, float rgb[3]) {
        if (name != "black.bmp") return green(name, index, rgb);
        index = 7;
        rgb[0] = rgb[1] = rgb[2] = 0.0004f;
        return true;
    };
    CHECK_EQ(groundOf(g, avg).v.size(), size_t(4));  // the grass cell alone
}

// 3.0.24-beta.59 (the owner on beta.58: «смотрится квадратно»): the far ground drawn with its pictures - a cell's
// triangles name its texture, its corners carry the surface's UVs, the colour is the surface's tint alone
TEST(real_horizon_mesh_ground_textured) {
    gnd::Ground g = flat(1, 1, 0.0f);
    gnd::Surface& s = g.surfaces[0];
    const float us[4] = {0.0f, 0.25f, 0.0f, 0.25f}, vs[4] = {0.5f, 0.5f, 0.75f, 0.75f};
    for (int k = 0; k < 4; ++k) s.u[k] = us[k], s.v[k] = vs[k];
    s.color = 0xFFFFFFFFu;
    const FarMesh m = groundOf(g, tabled);
    CHECK_EQ(m.i.size(), size_t(6));
    CHECK(m.tex.size() == 2 && m.tex[0] == 3 && m.tex[1] == 3);
    CHECK(m.flags.size() == 2 && m.flags[0] == 0);  // one-sided: seen from above
    CHECK(m.v.size() == 4 && std::fabs(m.v[3].uv[0] - 0.25f) < 1e-6f && std::fabs(m.v[3].uv[1] - 0.75f) < 1e-6f);
    CHECK(std::fabs(m.v[0].albedo[1] - 1.0f) < 1e-4f);  // the tint: the picture gives the colour
}

// a ridge between two cells: their shared corners' normals the mean of both slopes (no crease), the outer ones each
// cell's own; a step past kCrease keeps its edge
TEST(real_horizon_mesh_ground_smooth) {
    gnd::Ground g = flat(2, 1, 0.0f);
    gnd::Cell& a = g.cells[0];
    gnd::Cell& b = g.cells[1];
    a.h[1] = a.h[3] = -10.0f;  // up toward the middle (up is -y)
    b.h[0] = b.h[2] = -10.0f;
    const FarMesh m = groundOf(g, green);
    CHECK_EQ(m.v.size(), size_t(8));
    CHECK(std::fabs(m.v[1].normal[0]) < 1e-4f);  // cell a's x1 corner: the ridge's top, level
    CHECK(m.v[0].normal[0] < -0.3f);              // cell a's x0 corner: its own slope (facing -x)
    CHECK(m.v[5].normal[0] > 0.3f);               // cell b's x1 corner: facing +x
}

// the shadow at each corner from the cell's lightmap there (dark on its left half, lit on the right)
TEST(real_horizon_mesh_ground_shadow_corners) {
    gnd::Ground g = flat(1, 1, 0.0f);
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) g.lightmaps[0].brightness[y * 8 + x] = x < 4 ? 0 : 255;
    const FarMesh m = groundOf(g, green);
    CHECK(m.v[0].shadow < 0.01f && m.v[2].shadow < 0.01f);  // x0
    CHECK(m.v[1].shadow > 0.99f && m.v[3].shadow > 0.99f);  // x1
}

// 3.0.27-beta.46: by the lightmap's whole number - its low 16 bits took another's
TEST(real_horizon_mesh_ground_shadow_past_65535) {
    gnd::Ground g = flat(1, 1, 0.0f);
    g.lightmaps.resize(65536 + 2, g.lightmaps[0]);
    for (uint8_t& b : g.lightmaps[65536 + 1].brightness) b = 100;
    g.surfaces[0].lightmap = 65536 + 1;
    for (const FarVertex& v : groundOf(g, green).v) CHECK(std::fabs(v.shadow - 100.0f / 255.0f) < 1e-3f);
}

// a cliff: the cell's front wall down to the next row's cell, both sides alike
TEST(real_horizon_mesh_ground_walls) {
    gnd::Ground g = flat(1, 2, 0.0f);
    for (float& h : g.cells[0].h) h = -40.0f;  // the first row 40 up
    g.cells[0].front = 0;
    const FarMesh m = groundOf(g, green);
    CHECK_EQ(m.i.size(), size_t(18));  // two tops and the wall
    CHECK(m.flags.size() == 6 && m.flags[4] == kTwoSided && m.flags[5] == kTwoSided);
    float lo = 1e9f, hi = -1e9f;
    for (size_t k = 8; k < 12; ++k) lo = std::min(lo, m.v[k].pos[1]), hi = std::max(hi, m.v[k].pos[1]);
    CHECK(std::fabs(lo + 40.0f) < 1e-4f && std::fabs(hi) < 1e-4f);
}

// 3.0.27-beta.47 (Lighthalzen's terraces seen from the north: sky-coloured holes at their ends): a step between two
// cells with no wall - left out where the game's own camera never sees it - closed in the picture of the first one's
// top; none towards a cell with no top, a cell in the void, nor where the makers have one
TEST(real_horizon_mesh_ground_closed_steps) {
    gnd::Ground g = flat(3, 2, 0.0f);
    g.textures.push_back("rock.bmp");
    gnd::Surface rock = g.surfaces[0];
    rock.texture = 1;
    g.surfaces.push_back(rock);
    for (float& h : g.cells[0].h) h = -40.0f;  // 40 up: a step to the right, one to the far row
    for (float& h : g.cells[2].h) h = 25.0f;   // 25 down, the makers' own wall to it
    g.cells[1].right = 1;
    g.cells[5].top = -1;                        // no top by it: no wall
    const auto tex = [](const std::string& name, int& index, float rgb[3]) {
        index = name == "rock.bmp" ? 4 : 3;
        rgb[0] = rgb[1] = rgb[2] = 0.3f;
        return true;
    };
    const FarMesh m = groundOf(g, tex);
    CHECK_EQ(m.i.size(), size_t((5 + 3) * 6));
    int grass = 0, stone = 0;
    for (size_t t = 10; t < m.tex.size(); ++t) {
        ++(m.tex[t] == 4 ? stone : grass);
        CHECK_EQ(int(m.flags[t]), int(kTwoSided));
    }
    CHECK(grass == 4 && stone == 2);
}

// the models: a face its texture's triangle, its UVs, a two-sided face (a leaf) flagged; a mirrored instance's faces
// turned back so their normals still face out
TEST(real_horizon_mesh_models) {
    rsm::Model file;
    file.textures = {"grass.bmp", "leaf.tga"};
    rsm::Face roof;  // level, its corners turning so its normal faces up (-y)
    const float r[3][3] = {{0, -10, 0}, {10, -10, 0}, {0, -10, 10}};
    for (int k = 0; k < 3; ++k)
        for (int a = 0; a < 3; ++a) roof.pos[k][a] = r[k][a];
    roof.uv[1][0] = 1.0f;
    roof.texture = 0;
    rsm::Face leaf = roof;
    leaf.texture = 1;
    leaf.twoSided = true;
    file.faces = {roof, leaf};
    const auto tex = [](const std::string& name, int& index, float rgb[3]) {
        rgb[0] = rgb[1] = rgb[2] = 0.5f;
        index = name == "grass.bmp" ? 3 : 4;
        return true;
    };
    rsw::Model at;
    const FarMesh m = modelsOf({at}, {&file}, tex);
    CHECK_EQ(m.i.size(), size_t(6));
    CHECK(m.tex.size() == 2 && m.tex[0] == 3 && m.tex[1] == 4);
    CHECK(m.flags.size() == 2 && m.flags[0] == 0 && m.flags[1] == kTwoSided);
    const auto up = [](const FarMesh& mesh) {
        const float* p0 = mesh.v[mesh.i[0]].pos;
        const float* p1 = mesh.v[mesh.i[1]].pos;
        const float* p2 = mesh.v[mesh.i[2]].pos;
        const float a[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]};
        const float b[3] = {p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]};
        return a[2] * b[0] - a[0] * b[2];  // the y of a x b
    };
    const float ny = up(m);
    rsw::Model mirrored;
    mirrored.scale[0] = -1.0f;
    const FarMesh mm = modelsOf({mirrored}, {&file}, tex);
    CHECK((ny < 0) == (up(mm) < 0));  // the same way after the mirror
    CHECK(std::fabs(m.v[m.i[1]].uv[0] - 1.0f) < 1e-6f);
    CHECK(modelsOf({at}, {nullptr}, tex).i.empty());
    rsw::Model ship;  // 3.0.27-beta.54: a moored airship keeps its shape in the raise
    ship.file = airships::kModel;
    const FarMesh two = modelsOf({at, ship}, {&file, &file}, tex);
    CHECK(two.parts.size() == 2 && two.parts[0].up < 0.0f && two.parts[1].up == 0.0f);
}

// 3.0.24-beta.59 (the offline strip of prt_fild08: a black wedge in Prontera): a model's face in a picture as dark as
// the ground's void (black.bmp - a door's or an arch's dark inside) left out, as the mock-up left it
TEST(real_horizon_mesh_models_void) {
    rsm::Model file;
    file.textures = {"black.bmp", "wall.bmp"};
    rsm::Face face;
    const float r[3][3] = {{0, -10, 0}, {10, -10, 0}, {0, -10, 10}};
    for (int k = 0; k < 3; ++k)
        for (int a = 0; a < 3; ++a) face.pos[k][a] = r[k][a];
    face.texture = 0;
    rsm::Face wall = face;
    wall.texture = 1;
    file.faces = {face, wall};
    const auto tex = [](const std::string& name, int& index, float rgb[3]) {
        const float v = name == "black.bmp" ? 0.0004f : 0.4f;
        rgb[0] = rgb[1] = rgb[2] = v;
        index = name == "black.bmp" ? 0 : 1;
        return true;
    };
    const FarMesh m = modelsOf({rsw::Model{}}, {&file}, tex);
    CHECK(m.tex.size() == 1 && m.tex[0] == 1);
}

// 3.0.24-beta.59 (the offline strip of gef_fild07: black bands at Geffen's walls): a cell's wall in a picture as dark
// as the void (the map's black border) left out, as its tops are
TEST(real_horizon_mesh_ground_void_walls) {
    gnd::Ground g = flat(1, 2, 0.0f);
    for (float& h : g.cells[0].h) h = -40.0f;
    g.textures.push_back("black.bmp");
    gnd::Surface dark;
    dark.texture = 1;
    dark.lightmap = 0;
    g.surfaces.push_back(dark);
    g.cells[0].front = 1;
    const auto tex = [](const std::string& name, int& index, float rgb[3]) {
        if (name != "black.bmp") return green(name, index, rgb);
        index = 7;
        rgb[0] = rgb[1] = rgb[2] = 0.0004f;
        return true;
    };
    CHECK_EQ(groundOf(g, tex).i.size(), size_t(12));  // the two tops alone
}

// 3.0.24-beta.82 (the desktop check 29.11, morocc looking west: a long black slab on the horizon - cmd_fild05's edges
// in its ordinary pictures blackened by their surfaces' colour #000000, the makers' «outside»): a top or a wall whose
// surface's colour is that dark left out as the void's are
TEST(real_horizon_mesh_ground_black_tint) {
    gnd::Ground g = flat(2, 2, 0.0f);
    for (float& h : g.cells[0].h) h = -40.0f;
    gnd::Surface blackened;
    blackened.texture = 0;  // grass.bmp, its picture as it is
    blackened.lightmap = 0;
    blackened.color = 0xFF000000u;
    g.surfaces.push_back(blackened);
    g.cells[3].top = 1;    // a blackened top
    g.cells[0].front = 1;  // a blackened wall down from cell 0 to cell 2
    g.cells[0].right = 0;  // a wall in the ordinary surface: kept
    const FarMesh m = groundOf(g, green);
    CHECK_EQ(m.i.size(), size_t(3 * 6 + 6));  // three tops and the ordinary wall
    for (const FarVertex& v : m.v) CHECK(v.albedo[0] + v.albedo[1] + v.albedo[2] > 0.01f);
}

// 3.0.27-beta.58: a place over the land drawn in 3D - a box round the eye - out from the eye to where that ends
TEST(real_horizon_mesh_to_the_drawn_lands_end) {
    float x = 100.0f, z = -50.0f;
    toDrawnEnd(4200.0f, 3700.0f, x, z);
    CHECK(std::fabs(x - 4200.0f) < 0.1f && std::fabs(z + 2100.0f) < 0.1f);  // the same way, on its east side
    x = -10.0f, z = 100.0f;
    toDrawnEnd(4200.0f, 3700.0f, x, z);
    CHECK(std::fabs(x + 370.0f) < 0.1f && std::fabs(z - 3700.0f) < 0.1f);
    x = 4300.0f, z = 12.0f;  // past it: where it is
    toDrawnEnd(4200.0f, 3700.0f, x, z);
    CHECK(x == 4300.0f && z == 12.0f);
    x = 0.0f, z = 0.0f;  // under the eye: no way out
    toDrawnEnd(4200.0f, 3700.0f, x, z);
    CHECK(x == 0.0f && z == 0.0f);
}

// 3.0.27-beta.58: the strip is one round, painted from over the map's middle, and seen so from all over the map: what
// lies a third of the round off from there may stand twenty degrees on from the map's corner. So the sea where the 3D
// ends is widened by as much each way (over the land there it is the sea beyond it; land over the sea is not) - but a
// run of it no wider than a river's mouth is none
TEST(real_horizon_mesh_the_sea_seen_from_all_over_the_map) {
    std::vector<uint8_t> end(1024, 0);
    std::fill(end.begin() + 200, end.begin() + 300, uint8_t(1));  // 35 degrees of sea
    std::fill(end.begin() + 600, end.begin() + 605, uint8_t(1));  // a mouth
    std::fill(end.begin(), end.begin() + 20, uint8_t(1));         // another round the first way
    std::fill(end.begin() + 1010, end.end(), uint8_t(1));
    // a field 2000 across, the 3D's end 3200 off its edges: asin(1414 / 4200) - 19.7 degrees, 56 ways
    const std::vector<float> seen = seaSeen(end, 1000.0f, 1000.0f, 3200.0f);
    CHECK_EQ(int(seen.size()), 1024);
    if (seen.size() != 1024) return;
    CHECK(seen[200] == 0.0f && seen[299] == 0.0f && seen[250] == 0.0f);
    CHECK(seen[200 - 50] <= 1.0f && seen[299 + 50] <= 1.0f && std::fabs(seen[200 - 28] - 0.5f) < 0.02f);
    CHECK(seen[200 - 62] > 1.0f && seen[299 + 62] > 1.0f);
    CHECK(seen[600] > 1.0f && seen[602] > 1.0f && seen[590] > 1.0f);
    CHECK(seen[0] == 0.0f && seen[19 + 50] <= 1.0f && seen[1010 - 50] <= 1.0f);
    CHECK(seen[19 + 62] > 1.0f && seen[1010 - 62] > 1.0f);
    // 3.0.27-beta.59: on past that widening as many times it as they are off (the rows under kRiseLow); a run no wider
    // than half of it widened by as much less (ve_fild05: a mouth of 12 ways made the sea of the whole south east)
    CHECK(std::fabs(seen[299 + 112] - 2.0f) < 0.03f && std::fabs(seen[299 + 140] - 2.5f) < 0.03f);
    std::vector<uint8_t> narrow(1024, 0);
    std::fill(narrow.begin() + 500, narrow.begin() + 514, uint8_t(1));  // half as wide as half of the 56
    const std::vector<float> bay = seaSeen(narrow, 1000.0f, 1000.0f, 3200.0f);
    CHECK(bay[507] == 0.0f && std::fabs(bay[500 - 14] - 0.5f) < 0.02f && std::fabs(bay[513 + 28] - 1.0f) < 0.02f);
    CHECK(seaSeen({}, 1000.0f, 1000.0f, 3200.0f).empty());
    const std::vector<float> all = seaSeen(std::vector<uint8_t>(1024, 1), 1000.0f, 1000.0f, 3200.0f);
    CHECK_EQ(int(std::count(all.begin(), all.end(), 0.0f)), 1024);
}
