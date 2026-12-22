// The winter's snow held by the ground's own slope (core/snow_hold.hpp, 3.0.27-beta.51 F87).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "core/outskirts.hpp"
#include "core/snow_hold.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

gnd::Ground groundOf(int w, int h, const std::function<float(int x, int y)>& height) {  // the grid's points' heights
    gnd::Ground g;
    g.width = w, g.height = h;
    g.surfaces.push_back({});
    g.cells.resize(size_t(w) * size_t(h));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            gnd::Cell& c = g.cells[size_t(y * w + x)];
            for (int k = 0; k < 4; ++k) c.h[k] = height(x + (k & 1), y + (k >> 1));
            c.top = 0;
        }
    return g;
}

snowhold::Place placeAt(const snowhold::Map& m, float x, float y) {  // a place in the ground's cells, origin 0
    snowhold::Place p;
    CHECK(snowhold::at(m, x * m.side, y * m.side, p));
    return p;
}

}  // namespace

// a corner's height and its byte in one float, exact both ways (the card's 32 bits)
TEST(snow_hold_packs_a_corner_in_one_float) {
    for (const float h : {-812.375f, -40.0f, -0.125f, 0.0f, 0.125f, 63.5f, 999.875f, snowhold::kNoGround})
        for (const int low : {0, 1, 64, 127, 128, 200, 255}) {
            const snowhold::Corner c = snowhold::unpack(snowhold::pack(h, low));
            CHECK_EQ(c.height, h);
            CHECK_EQ(c.low, low);
        }
}

// a flat ground holds it whole, a slope by its steepness: 45 degrees 0.71, over a cell's middle as at its corners
TEST(snow_hold_by_the_slope) {
    const snowhold::Map flat = snowhold::of(groundOf(6, 6, [](int, int) { return -30.0f; }), {}, 0.0f, 0.0f);
    CHECK_EQ(flat.width, 6 + 2 * snowhold::kMargin);
    CHECK_EQ(flat.texels.size(), size_t(flat.width) * size_t(flat.height) * 4);
    for (float y = 0.5f; y < 6.0f; y += 1.0f)
        for (float x = 0.5f; x < 6.0f; x += 1.0f) {
            const snowhold::Place p = placeAt(flat, x, y);
            CHECK(p.ground && p.hold > 0.99f && std::fabs(p.height + 30.0f) < 0.1f && p.range < 0.1f && p.pit == 0.0f);
        }
    const snowhold::Map slope = snowhold::of(groundOf(6, 6, [](int x, int) { return -10.0f * float(x); }), {}, 0, 0);
    for (float x = 0.5f; x < 6.0f; x += 1.0f) {
        const snowhold::Place p = placeAt(slope, x, 3.5f);
        CHECK(std::fabs(p.hold - 0.7071f) < 0.01f && std::fabs(p.height + 10.0f * x) < 0.1f);
        CHECK(std::fabs(p.range - 10.0f) < 0.1f);
    }
}

// the cure itself: cliffs of facets steep and gentle by turns - each its own amount before (0 beside 1) - one smooth
// amount over them: a tenth of a cell on, the hold a few hundredths apart anywhere
TEST(snow_hold_smooth_over_the_facets) {
    const auto rough = [](int x, int y) {
        return -14.0f * float(x) - float(((x * 7 + y * 13) % 5) - 2) * 4.0f - float(((x * 3 + y * 5) % 3) - 1) * 5.0f;
    };
    const snowhold::Map m = snowhold::of(groundOf(16, 16, rough), {}, 0.0f, 0.0f);
    float most = 0.0f, least = 1.0f, greatest = 0.0f;
    for (float y = 1.0f; y < 15.0f; y += 0.1f)
        for (float x = 1.0f; x < 14.9f; x += 0.1f) {
            const float a = placeAt(m, x, y).hold, b = placeAt(m, x + 0.1f, y).hold;
            most = std::max(most, std::fabs(a - b));
            least = std::min(least, a), greatest = std::max(greatest, a);
        }
    CHECK(most < 0.08f);
    CHECK(greatest - least > 0.1f);  // still by the ground's shape
}

// a wall between a plateau and the low ground: each side's own ground alone - the plateau whole to its very edge, the
// low ground whole to the wall's foot
TEST(snow_hold_each_side_of_a_wall_its_own) {
    gnd::Ground g = groundOf(8, 4, [](int, int) { return 0.0f; });
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x)
            for (float& h : g.cells[size_t(y * 8 + x)].h) h = -60.0f;  // the plateau
    const snowhold::Map m = snowhold::of(g, {}, 0.0f, 0.0f);
    for (float x = 0.05f; x < 8.0f; x += 0.1f) CHECK(placeAt(m, x, 2.05f).hold > 0.99f);
    CHECK(std::fabs(placeAt(m, 3.9f, 1.0f).height + 60.0f) < 0.1f && std::fabs(placeAt(m, 4.1f, 1.0f).height) < 0.1f);
}

// the makers' own pits told for the shader (snow there only where they are lit): whole in their cells, fading over
// the cell beside them on the same ground (no teeth along its cells), none across a wall
TEST(snow_hold_tells_the_pits) {
    gnd::Ground g = groundOf(8, 8, [](int, int) { return 0.0f; });
    std::vector<uint8_t> pits(64, 0);
    for (int y = 2; y < 6; ++y)
        for (int x = 2; x < 5; ++x) pits[size_t(y * 8 + x)] = uint8_t(x == 4 ? outskirts::kPitShut : 1);
    for (int y = 0; y < 8; ++y)  // the ground west of it a wall over it
        for (int x = 0; x < 2; ++x)
            for (float& h : g.cells[size_t(y * 8 + x)].h) h = -50.0f;
    const snowhold::Map m = snowhold::of(g, pits, 0.0f, 0.0f);
    CHECK(placeAt(m, 3.5f, 3.5f).pit > 0.99f && placeAt(m, 4.5f, 3.5f).pit > 0.99f);
    CHECK(std::fabs(placeAt(m, 5.5f, 3.5f).pit - 0.5f) < 0.01f);
    CHECK(placeAt(m, 6.5f, 3.5f).pit < 0.01f && placeAt(m, 1.9f, 3.5f).pit < 0.01f);
    CHECK(placeAt(m, 3.5f, 3.5f).hold > 0.99f);
    // the ground its makers painted black by its surfaces' colours alone (ra_fild02's west plain) as a pit's
    g.surfaces.push_back({});
    g.surfaces.back().color = 0xFF000000;
    for (int x = 5; x < 8; ++x) g.cells[size_t(7 * 8 + x)].top = 1;
    CHECK(placeAt(snowhold::of(g, {}, 0.0f, 0.0f), 6.5f, 7.5f).pit > 0.99f);
    // pits of another size: none
    CHECK(snowhold::of(g, std::vector<uint8_t>(7, 1), 0.0f, 0.0f).texels == snowhold::of(g, {}, 0.0f, 0.0f).texels);
}

// no ground (a hole, the land past the edges): none told, none taken for a slope beside it - and how near a pit is
// there, down to none kMargin cells off
TEST(snow_hold_past_the_ground) {
    gnd::Ground g = groundOf(40, 6, [](int, int) { return 0.0f; });
    for (int y = 0; y < 6; ++y)
        for (int x = 10; x < 40; ++x) {
            g.cells[size_t(y * 40 + x)].top = -1;
            for (float& h : g.cells[size_t(y * 40 + x)].h) h = 500.0f;
        }
    std::vector<uint8_t> pits(240, 0);
    for (int y = 0; y < 6; ++y) pits[size_t(y * 40 + 9)] = 1;  // a chasm's way out by them
    const snowhold::Map m = snowhold::of(g, pits, 0.0f, 0.0f);
    CHECK(placeAt(m, 9.5f, 3.0f).ground && placeAt(m, 9.5f, 3.0f).hold > 0.99f);
    CHECK(!placeAt(m, 10.5f, 3.0f).ground);
    float before = 1.01f;
    for (float x = 10.05f; x < 28.0f; x += 0.5f) {
        const float pit = placeAt(m, x, 3.0f).pit;
        CHECK(pit <= before + 0.001f && before - pit < 0.05f + (x < 10.1f ? 0.05f : 0.0f));
        before = pit;
    }
    CHECK(placeAt(m, 10.05f, 3.0f).pit > 0.97f && placeAt(m, 18.0f, 3.0f).pit > 0.4f);
    CHECK(placeAt(m, 27.0f, 3.0f).pit < 0.01f);
    CHECK(placeAt(m, 9.5f, -3.0f).pit > 0.7f);  // past the map's edge too
    snowhold::Place p;
    CHECK(!snowhold::at(m, 0.0f, float(-snowhold::kMargin - 1) * 10.0f, p) && !snowhold::at(m, 0.0f, 230.0f, p));
}

// the world's 0 where it is told: a map in the middle of its ring
TEST(snow_hold_by_the_worlds_places) {
    const gnd::Ground g = groundOf(7, 5, [](int x, int y) { return -3.0f * float(x * y); });
    const snowhold::Map a = snowhold::of(g, {}, 0.0f, 0.0f), b = snowhold::of(g, {}, 3.5f, 2.5f);
    CHECK(a.texels == b.texels);
    snowhold::Place p, q;
    CHECK(snowhold::at(a, 42.0f, 33.0f, p) && snowhold::at(b, 7.0f, 8.0f, q));
    CHECK(std::fabs(p.height - q.height) < 1e-3f && std::fabs(p.hold - q.hold) < 1e-3f);
    CHECK(snowhold::of(gnd::Ground{}, {}, 0.0f, 0.0f).empty());
}

// 3.0.27-beta.52 (F100): the roofs' snow (season_roofs) on what stands over the ground UNDER it. El Mes' cliff past our
// edge, 100 over our edge's cells: ground, no roof - by our edge alone every facet of it was one
TEST(snow_hold_a_neighbours_cliff_no_roof) {
    const auto cliff = [](int x, int) { return x < 4 ? -95.0f : -95.0f - 20.0f * float(x - 4); };
    const snowhold::Map m = snowhold::of(groundOf(12, 6, cliff), {}, 0.0f, 0.0f);
    for (float x = 4.05f; x < 12.0f; x += 0.1f) {  // our cells end at x 4, their edge at -95
        const snowhold::Place p = placeAt(m, x, 3.0f);
        CHECK(snowhold::roofShare(snowhold::standOf(p.height, -95.0f, false, &p).over) == 0.0f);
        CHECK(snowhold::standOf(p.height, -95.0f, false, &p).off < 0.1f);  // the ground it is, whatever its level
        // a house's roof on that cliff: 30 over its own ground
        const snowhold::Stand roof = snowhold::standOf(p.height - 30.0f, -95.0f, false, &p);
        CHECK(snowhold::roofShare(roof.over) == 1.0f && roof.off > 29.9f);
        // and one low in a valley under our edge's level - none by our edge alone
        CHECK(snowhold::roofShare(snowhold::standOf(p.height - 30.0f, p.height - 60.0f, false, &p).over) == 1.0f);
    }
}

// past our cells with no ground known (the land past the ring, its hills over our edge's level): nothing a roof; the
// wind's ripples go on past the edge by its level, as they did
TEST(snow_hold_no_roof_on_land_not_known) {
    const snowhold::Place none;
    for (const snowhold::Place* p : {static_cast<const snowhold::Place*>(nullptr), &none}) {
        CHECK(snowhold::roofShare(snowhold::standOf(-200.0f, -95.0f, false, p).over) == 0.0f);
        CHECK(std::fabs(snowhold::standOf(-97.0f, -95.0f, false, p).off - 2.0f) < 1e-4f);
        CHECK(snowhold::standOf(-200.0f, -95.0f, false, p).off > 100.0f);
        // inside our cells they tell it alone
        CHECK(snowhold::roofShare(snowhold::standOf(-125.0f, -95.0f, true, p).over) == 1.0f);
    }
}

// inside our cells a roof stands over both grounds: neither a bridge's deck (its .gat's ground, the river's bed 40
// under it) nor a lid over the makers' filler (its .gat's 90 under it) is one. What lies on the ground (the paths, the
// drifts) lies on the cells': on the deck, not on the bed under it
TEST(snow_hold_a_roof_over_both_grounds_inside) {
    snowhold::Place bed;
    bed.ground = true, bed.height = 40.0f;
    CHECK(snowhold::roofShare(snowhold::standOf(-1.0f, 0.0f, true, &bed).over) == 0.0f);
    CHECK(snowhold::standOf(-1.0f, 0.0f, true, &bed).off < 1.01f);
    CHECK(snowhold::standOf(40.0f, 0.0f, true, &bed).off > 39.9f);
    CHECK(snowhold::roofShare(snowhold::standOf(-60.0f, 0.0f, true, &bed).over) == 1.0f);
    snowhold::Place lid;
    lid.ground = true, lid.height = -90.0f;
    CHECK(snowhold::roofShare(snowhold::standOf(-90.0f, 0.0f, true, &lid).over) == 0.0f);
    CHECK(snowhold::roofShare(snowhold::standOf(-120.0f, 0.0f, true, &lid).over) == 1.0f);
}

// the shader's own the same rule
TEST(snow_hold_the_shaders_alike) {
    std::ifstream f(std::string(UAGFX_SOURCE_DIR) + "/src/win/gpu/shaders.cpp", std::ios::binary);
    std::stringstream read;
    read << f.rdbuf();
    const std::string s = read.str();
    CHECK(!s.empty());
    for (const char* line : {"float2 standOf(float y, float byCells, bool inside, float drawn)",
                             "float over = inside ? byCells - y : 0.0, off = abs(byCells - y);",
                             "if (drawn < 8000.0) {",
                             "over = inside ? min(over, drawn - y) : drawn - y;",
                             "if (!inside) off = abs(drawn - y);",
                             "smoothstep(10.0, 18.0, stand.x)"}) {
        if (s.find(line) == std::string::npos) std::printf("  not in the shaders: %s\n", line);
        CHECK(s.find(line) != std::string::npos);
    }
}
