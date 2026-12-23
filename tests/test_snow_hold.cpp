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
#include "core/terrain.hpp"
#include "core/water.hpp"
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
    CHECK_EQ(flat.texels.size(), size_t(flat.stride) * size_t(flat.rows) * 4);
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

// 3.0.27-beta.53 (F104, TestHD 22.12, hu_fild01's north on .52: the snow on the slopes past the edge in hard
// rectangular steps - the hold ended with the ground's cells, the land past them snowed facet by facet): the land past
// the edges (outskirts::build's mesh) holds the snow by its own smooth slopes
namespace {

// the land past the east edge of a map 8 x 8 cells, `across` x 8 of its cells in quads `q` a side at the heights given,
// its corners' normals smooth; a curtain hung along the edge and a soft layer over the first quad, as the land's own
terrain::Mesh landPast(int across, int q, const std::function<float(int x, int y)>& height) {
    terrain::Mesh m;
    const auto corner = [&](int x, int y) {
        terrain::Vertex v{};
        v.pos[0] = (float(x) - 4.0f) * 10.0f, v.pos[1] = height(x, y), v.pos[2] = (float(y) - 4.0f) * 10.0f;
        const float dx = (height(x + 1, y) - height(x - 1, y)) / 20.0f;
        const float dz = (height(x, y + 1) - height(x, y - 1)) / 20.0f;
        const float l = std::sqrt(dx * dx + 1.0f + dz * dz);
        v.normal[0] = dx / l, v.normal[1] = -1.0f / l, v.normal[2] = dz / l;
        return v;
    };
    const auto quad = [&](const terrain::Vertex (&v)[4], uint8_t layer) {
        terrain::Batch b;
        b.layer = layer;
        b.firstVertex = uint32_t(m.vertices.size()), b.vertexCount = 4;
        b.firstIndex = uint32_t(m.indices.size()), b.indexCount = 6;
        m.vertices.insert(m.vertices.end(), v, v + 4);
        for (const uint32_t k : {0u, 1u, 2u, 2u, 1u, 3u}) m.indices.push_back(k);
        m.batches.push_back(b);
    };
    for (int y = 0; y < 8; y += q)
        for (int x = 8; x < 8 + across; x += q)
            quad({corner(x, y), corner(x + q, y), corner(x, y + q), corner(x + q, y + q)}, terrain::kGround);
    terrain::Vertex low[2] = {corner(8, 0), corner(8, 8)};
    for (terrain::Vertex& v : low) v.pos[1] += 60.0f;
    quad({corner(8, 0), low[0], corner(8, 8), low[1]}, terrain::kGround);
    terrain::Vertex over[4] = {corner(8, 0), corner(8 + q, 0), corner(8, q), corner(8 + q, q)};
    for (terrain::Vertex& v : over) v.pos[1] -= 500.0f;
    quad(over, terrain::kSoft);
    return m;
}

}  // namespace

TEST(snow_hold_on_the_land_past_the_edge) {
    // flat to cell 10, a slope of 45 degrees down to 20, flat again
    const auto height = [](int x, int) { return 10.0f * float(std::clamp(x - 10, 0, 10)); };
    for (const int q : {1, 2, 4}) {
        snowhold::Map m = snowhold::of(groundOf(8, 8, height), {}, 4.0f, 4.0f);
        const snowhold::Map alone = m;
        snowhold::addLand(m, landPast(24, q, height), 8, 8);
        CHECK_EQ(m.width, alone.width);
        CHECK_EQ(m.texels.size(), size_t(m.stride) * size_t(m.rows) * 4);
        snowhold::Place p, before;
        CHECK(snowhold::at(m, 0.0f, 0.0f, before) && before.ground && before.hold > 0.99f);  // the ground's own
        for (float x = 4.0f; x < 32.0f; x += 0.25f)
            for (const float y : {0.3f, 3.7f, 7.9f}) {
                const float wx = (x - 4.0f) * 10.0f, wz = (y - 4.0f) * 10.0f;
                CHECK(snowhold::at(m, wx, wz, p) && p.ground);
                const float along = std::clamp(x - 10.0f, 0.0f, 10.0f) * 10.0f;
                CHECK(std::fabs(p.height - along) < (q == 4 ? 10.1f : 2.6f));
                if (x > 14.0f && x < 16.0f) CHECK(std::fabs(p.hold - 0.707f) < 0.02f);
                if (x < 8.0f || x > 24.0f) CHECK(p.hold > 0.99f);
            }
        for (float x = 7.0f; x < 30.0f; x += 0.25f) {  // no step of it anywhere, over the edge neither
            snowhold::at(m, (x - 4.0f) * 10.0f, 3.0f, p);
            if (x > 7.0f) CHECK(std::fabs(p.hold - before.hold) < 0.08f);
            before = p;
        }
        CHECK(!snowhold::at(m, 285.0f, 0.0f, p) || !p.ground);  // past the land: none
        CHECK(!snowhold::at(m, -200.0f, 0.0f, p) || !p.ground);
        CHECK(!snowhold::at(alone, 200.0f, 0.0f, p) || !p.ground);
    }
}

// the land past a chasm's way out begins in its black: how near the pit is, kept with the land's own hold
TEST(snow_hold_the_land_by_a_pit) {
    const auto height = [](int, int) { return 40.0f; };
    std::vector<uint8_t> pits(64, 0);
    for (int y = 0; y < 8; ++y) pits[size_t(y * 8 + 7)] = 1;
    snowhold::Map m = snowhold::of(groundOf(8, 8, height), pits, 4.0f, 4.0f);
    snowhold::addLand(m, landPast(32, 2, height), 8, 8);
    snowhold::Place p;
    CHECK(snowhold::at(m, 41.0f, 0.0f, p) && p.ground && p.hold > 0.99f && p.pit > 0.95f);
    CHECK(snowhold::at(m, 120.0f, 0.0f, p) && p.ground && p.pit > 0.4f && p.pit < 0.6f);
    CHECK(snowhold::at(m, 230.0f, 0.0f, p) && p.ground && p.pit < 0.01f);
}

// the real land round a map (outskirts::build): known all over it, a point of its quads where the hold says it lies;
// an odd map's too (its middle, the world's 0, at half a cell)
TEST(snow_hold_all_over_the_land) {
    for (const auto& [w, h] : {std::pair{20, 16}, {21, 13}}) {
        gnd::Ground g = groundOf(w, h, [](int x, int y) { return 4.0f * float((x * 7 + y * 5) % 9); });
        g.zoom = 10.0f;
        g.textures = {"a.bmp"};
        g.lightmaps.push_back({});
        g.surfaces[0].texture = 0, g.surfaces[0].lightmap = 0;
        for (int k = 0; k < 4; ++k) g.surfaces[0].u[k] = float(k & 1), g.surfaces[0].v[k] = float(k >> 1);
        outskirts::Options o;
        o.ring = 64;
        const terrain::Mesh land = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
        CHECK(!land.vertices.empty());
        snowhold::Map m = snowhold::of(g, {}, float(w) * 0.5f, float(h) * 0.5f);
        snowhold::addLand(m, land, w, h);
        size_t unknown = 0, off = 0, places = 0;
        for (float y = -50.5f; y < float(h) + 50.0f; y += 3.7f)
            for (float x = -50.5f; x < float(w) + 50.0f; x += 3.7f) {
                snowhold::Place p;
                if (std::hypot(std::max({-x, x - float(w), 0.0f}), std::max({-y, y - float(h), 0.0f})) > 50.0f)
                    continue;  // past the ring's corners none is drawn
                ++places;
                if (!snowhold::at(m, (x - float(w) * 0.5f) * 10.0f, (y - float(h) * 0.5f) * 10.0f, p) || !p.ground)
                    ++unknown;
            }
        for (const terrain::Batch& b : land.batches) {
            if (b.layer != terrain::kGround) continue;
            for (uint32_t v = b.firstVertex; v < b.firstVertex + b.vertexCount; ++v) {
                const terrain::Vertex& at = land.vertices[v];
                snowhold::Place p;
                if (std::fabs(at.normal[1]) < 0.2f || !snowhold::at(m, at.pos[0] * 0.9999f, at.pos[2] * 0.9999f, p))
                    continue;
                off += p.ground && at.pos[1] < p.height - 3.0f - 0.5f * p.range ? 1 : 0;  // over the ground told
            }
        }
        CHECK(places > 500);
        CHECK_EQ(unknown, size_t(0));
        CHECK(off * 50 < land.vertices.size());
    }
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

// 3.0.27-beta.58 (F125; Einbroch's and Rachel's surroundings bare in the winter, the beds of the lakes round Geffen
// white): the snow stops at the water that lies at a place, our own map's one line on our own map alone
namespace {

// a quad of water as the neighbours' and the next maps' are laid, a chunk its own: from the cell x0, y0 to x1, y1 of
// a map w x h (the world's 0 its middle), its surface at its corners
void layWater(terrain::Mesh& m, int w, int h, float x0, float y0, float x1, float y1,
              const std::function<float(float x, float y)>& level) {
    terrain::Chunk c{};
    c.firstVertex = uint32_t(m.vertices.size()), c.vertexCount = 4;
    c.firstBatch = uint32_t(m.batches.size()), c.batchCount = 1;
    terrain::Batch b;
    b.firstVertex = c.firstVertex, b.vertexCount = 4;
    b.firstIndex = uint32_t(m.indices.size()), b.indexCount = 6;
    for (int k = 0; k < 4; ++k) {
        const float x = (k & 1) ? x1 : x0, y = (k >> 1) ? y1 : y0;
        terrain::Vertex v{};
        v.pos[0] = (x - float(w) * 0.5f) * 10.0f, v.pos[1] = level(x, y), v.pos[2] = (y - float(h) * 0.5f) * 10.0f;
        m.vertices.push_back(v);
    }
    for (const uint32_t k : {0u, 1u, 2u, 2u, 1u, 3u}) m.indices.push_back(k);
    m.batches.push_back(b);
    m.chunks.push_back(c);
}

// how much of the snow the shader leaves on ground at the height y, x cells from our 8 x 8 map's west edge
float snowAt(const snowhold::Map& m, float x, float y, float ours) {
    return water::snowOverWater(y, snowhold::lineAt(m, (x - 4.0f) * 10.0f, 3.0f, ours));
}

}  // namespace

// our lake 20 under our land; past our east edge a dry plain 40 lower than that lake, then a neighbour's lake 50 over
// ours, its bed 25 under it
TEST(snow_line_by_the_water_at_each_place) {
    const auto height = [](int x, int) { return x <= 8 ? 0.0f : x <= 20 ? 60.0f : -5.0f; };
    snowhold::Map m = snowhold::of(groundOf(8, 8, [](int, int) { return 0.0f; }), {}, 4.0f, 4.0f);
    snowhold::addLand(m, landPast(24, 2, height), 8, 8);
    const snowhold::Map before = m;
    terrain::Mesh water;
    const float ours = water::snowWaterLine(true, 20.0f);
    layWater(water, 8, 8, 0.0f, 0.0f, 8.0f, 8.0f, [](float, float) { return 20.0f; });  // ours: the first chunk
    layWater(water, 8, 8, 22.0f, 0.0f, 32.0f, 8.0f, [](float, float) { return -30.0f; });
    CHECK_EQ(snowhold::addWaters(m, water, 1, {}, 8, 8), size_t(5 * 4));
    for (float x = 10.1f; x < 20.0f; x += 0.3f) CHECK_EQ(snowAt(m, x, 60.0f, ours), 1.0f);  // the plain white
    for (float x = 22.1f; x < 32.0f; x += 0.3f) {
        CHECK_EQ(snowAt(m, x, -5.0f, ours), 0.0f);    // no snow on the bed
        CHECK_EQ(snowAt(m, x, -31.0f, ours), 1.0f);   // a rock out of the water: whole a unit over it
        CHECK(std::fabs(snowAt(m, x, -30.45f, ours) - 0.5f) < 0.01f);  // soft between, as at our own lake
    }
    for (float x = 0.0f; x <= 8.0f; x += 0.25f)  // our own map to its very edges by its own line
        CHECK_EQ(snowhold::lineAt(m, (x - 4.0f) * 10.0f, 40.0f, ours), ours);
    CHECK(snowhold::lineAt(m, 40.01f, 0.0f, ours) >= snowhold::kNoWater);
    CHECK(snowhold::lineAt(m, 5000.0f, 0.0f, ours) >= snowhold::kNoWater);  // off the land
    // the ground's hold and the land's as they were, the waters under them, no memory held past them (a 32-bit game)
    CHECK_EQ(m.texels.size(), size_t(m.stride) * size_t(m.rows) * 4);
    CHECK_EQ(m.texels.capacity(), m.texels.size());
    CHECK(m.stride == before.stride && m.rows == before.rows + (before.landHeight + 1) / 2);
    CHECK(std::equal(before.texels.begin(), before.texels.end(), m.texels.begin()));
}

// a shore: the line by height across it as sharp as at our own water, nothing of the water's cells in it
TEST(snow_line_a_shore_by_height) {
    const auto height = [](int x, int) { return -18.0f + 5.0f * float(x - 8); };  // under the level from 15.6 on
    snowhold::Map m = snowhold::of(groundOf(8, 8, [](int, int) { return -18.0f; }), {}, 4.0f, 4.0f);
    snowhold::addLand(m, landPast(24, 1, height), 8, 8);
    terrain::Mesh water;
    layWater(water, 8, 8, 15.0f, 0.0f, 32.0f, 8.0f, [](float, float) { return 20.0f; });
    snowhold::addWaters(m, water, 0, {}, 8, 8);
    const float ours = water::snowWaterLine(true, 200.0f);
    for (float x = 8.05f; x < 32.0f; x += 0.05f) {
        const float y = -18.0f + 5.0f * (x - 8.0f);
        CHECK(std::fabs(snowAt(m, x, y, ours) - water::snowOverWater(y, water::snowWaterLine(true, 20.0f))) < 1e-3f);
    }
}

// a sloped water (two maps' joined; Prontera's sea to Izlude's: the snow in steps of two cells along the shore while
// a cell had one level) followed as it lies, along and across; past its end none, its last cells its own
TEST(snow_line_a_slope_as_it_lies) {
    snowhold::Map m = snowhold::of(groundOf(8, 8, [](int, int) { return 0.0f; }), {}, 4.0f, 4.0f);
    snowhold::addLand(m, landPast(32, 2, [](int, int) { return 90.0f; }), 8, 8);
    terrain::Mesh water;
    const auto slope = [](float x, float y) { return 10.0f + 2.0f * (x - 20.0f) - 0.75f * y; };
    layWater(water, 8, 8, 8.0f, 0.0f, 13.0f, 8.0f, [](float, float) { return 30.0f; });
    for (int y = 0; y < 8; ++y)
        for (int x = 20; x < 30; ++x)
            layWater(water, 8, 8, float(x), float(y), float(x + 1), float(y + 1), slope);
    snowhold::addWaters(m, water, 0, {}, 8, 8);
    const float ours = water::snowWaterLine(true, -50.0f);
    const auto line = [&](float x, float y) {
        return snowhold::lineAt(m, (x - 4.0f) * 10.0f, (y - 4.0f) * 10.0f, ours);
    };
    for (float y = 0.05f; y < 8.0f; y += 0.35f) {
        for (const float x : {8.1f, 10.0f, 11.9f}) CHECK(std::fabs(line(x, y) - 30.05f) < 1e-3f);
        for (float x = 20.05f; x < 30.0f; x += 0.15f) {
            const float off = std::fabs(line(x, y) - 0.05f - slope(x, y));
            const bool within = x > 21.0f && x < 29.0f && y > 1.0f && y < 7.0f;  // between its cells' middles
            CHECK(off < (within ? 1e-3f : 2.76f));  // by its edges what it falls over half a cell of the land's
        }
        for (float x = 30.1f; x < 40.0f; x += 0.2f) CHECK(line(x, y) >= snowhold::kNoWater);
    }
}

// the real land round a map, an odd one's too, waters and a sloped sea's frame laid over it: each of the land's cells
// by the highest water at its middle (a corner of its four of the ground's), eased between those with water
TEST(snow_line_all_over_the_land) {
    for (const auto& [w, h] : {std::pair{20, 16}, {21, 13}}) {
        gnd::Ground g = groundOf(w, h, [](int x, int y) { return 4.0f * float((x * 7 + y * 5) % 9); });
        g.zoom = 10.0f;
        g.textures = {"a.bmp"};
        g.lightmaps.push_back({});
        g.surfaces[0].texture = 0, g.surfaces[0].lightmap = 0;
        for (int k = 0; k < 4; ++k) g.surfaces[0].u[k] = float(k & 1), g.surfaces[0].v[k] = float(k >> 1);
        outskirts::Options o;
        o.ring = 64;
        snowhold::Map m = snowhold::of(g, {}, float(w) * 0.5f, float(h) * 0.5f);
        snowhold::addLand(m, outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o), w, h);
        const auto tilted = [](float x, float y) { return 40.0f + 0.25f * x - 0.125f * y; };
        struct Pool {
            float x0, y0, x1, y1, level;
        };
        const Pool pools[] = {{-31, -17, -5, 9, 12.5f},     {-12, -30, 40, -11, 70.0f},
                              {float(w), 2, float(w + 9), 7, 3.0f}, {-44, -40, -43, -39, -8.0f},
                              {25, 25, 51, 48, 33.0f},      {float(w + 3), 5, float(w + 20), 30, 6.0f}};
        terrain::Mesh water;
        for (const Pool& p : pools)
            layWater(water, w, h, p.x0, p.y0, p.x1, p.y1, [&p](float, float) { return p.level; });
        // the sea's frame: two triangles over the west side, sloped
        const float sx0 = -60.0f, sx1 = -20.0f, sy0 = -50.0f, sy1 = 50.0f;
        std::vector<float> frame;
        for (const int k : {0, 1, 2, 2, 1, 3}) {
            const float x = (k & 1) ? sx1 : sx0, y = (k >> 1) ? sy1 : sy0;
            frame.push_back((x - float(w) * 0.5f) * 10.0f), frame.push_back(tilted(x, y));
            frame.push_back((y - float(h) * 0.5f) * 10.0f);
        }
        const size_t told = snowhold::addWaters(m, water, 0, frame, w, h);
        const auto waterAt = [&](int cx, int cy) {  // the land's cell of the ground's 2 cx, 2 cy: at its middle
            const float px = float(cx * 2 + 1), py = float(cy * 2 + 1);
            float top = snowhold::kNoWater;
            for (const Pool& p : pools)
                if (px >= p.x0 && px <= p.x1 && py >= p.y0 && py <= p.y1) top = std::min(top, p.level);
            if (px >= sx0 && px <= sx1 && py >= sy0 && py <= sy1) top = std::min(top, tilted(px, py));
            return top;
        };
        const auto down = [](int v) { return v >= 0 ? v / 2 : -((1 - v) / 2); };
        const float ours = water::snowWaterLine(true, 555.0f);
        size_t wrong = 0, wet = 0;
        for (int y = -60; y < h + 60; ++y)
            for (int x = -60; x < w + 60; ++x) {
                const bool own = x >= 0 && y >= 0 && x < w && y < h;
                const int cx = down(x), cy = down(y);
                const float top = waterAt(cx, cy);
                // a ground's cell's middle: a quarter of the land's from its middle, toward the ones beside it
                const int bx = cx + ((x & 1) ? 1 : -1), by = cy + ((y & 1) ? 1 : -1);
                const std::pair<float, float> near[4] = {
                    {top, 9.0f}, {waterAt(bx, cy), 3.0f}, {waterAt(cx, by), 3.0f}, {waterAt(bx, by), 1.0f}};
                float sum = 0.0f, weigh = 0.0f;
                for (const auto& [level, part] : near)
                    if (level < snowhold::kNoWater) sum += level * part, weigh += part;
                const float want = own ? ours : top < snowhold::kNoWater ? sum / weigh + 0.05f : top;
                const float is = snowhold::lineAt(m, (float(x) + 0.5f - float(w) * 0.5f) * 10.0f,
                                                  (float(y) + 0.5f - float(h) * 0.5f) * 10.0f, ours);
                wrong += std::fabs(is - want) > 2e-3f;
                wet += !(x & 1) && !(y & 1) && top < snowhold::kNoWater;
            }
        CHECK_EQ(wrong, size_t(0));
        CHECK_EQ(told, wet);
    }
}

// where none are told - no land past our map (Direct3D 11, the game's own ground), or its waters not looked at - the
// one line everywhere, as before; told and none there: none past our map
TEST(snow_line_while_none_are_told) {
    snowhold::Map m = snowhold::of(groundOf(8, 8, [](int, int) { return 0.0f; }), {}, 4.0f, 4.0f);
    terrain::Mesh water;
    layWater(water, 8, 8, 8.0f, 0.0f, 13.0f, 8.0f, [](float, float) { return 30.0f; });
    const snowhold::Map bare = m;
    CHECK_EQ(snowhold::addWaters(m, water, 0, {}, 8, 8), size_t(0));
    CHECK(m.texels == bare.texels && m.rows == bare.rows && m.ownWidth == 0);
    for (const float x : {0.0f, 45.0f, 100.0f, 900.0f}) CHECK_EQ(snowhold::lineAt(m, x, 0.0f, 20.05f), 20.05f);
    snowhold::addLand(m, landPast(16, 2, [](int, int) { return 60.0f; }), 8, 8);
    CHECK_EQ(snowhold::lineAt(m, 100.0f, 0.0f, 20.05f), 20.05f);
    CHECK_EQ(snowhold::addWaters(m, terrain::Mesh{}, 0, {}, 8, 8), size_t(0));
    CHECK_EQ(snowAt(m, 14.0f, 60.0f, 20.05f), 1.0f);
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
                             "smoothstep(10.0, 18.0, stand.x)",
                             // 3.0.27-beta.53: the land's cells, their header in the row under the ground's
                             "float4 land = tex0.Load(int3(0, cells.y, 0));", "at = at * 0.5 + land.zw;",
                             "tex0.Load(int3(cell.x, cells.y + 1 + cell.y, 0))",
                             // 3.0.27-beta.58: the line by the water at the place (lineAt), its rows under the land's
                             "if (uiMode == 0u || all(abs(at) * 2.0 <= own)) return sourceRect.y;",
                             "float4 land = tex0.Load(int3(0, down, 0));",
                             "at = (at + float2(alphaTest, fogEnable) * 0.5) * 0.5 + land.zw - 0.5;",
                             "tex0.Load(int3(cell.x >> 1, down + 1 + int(land.y) + (cell.y >> 1), 0))",
                             "float2 two = (cell.y & 1) != 0 ? lines.zw : lines.xy;",
                             "float level = off ? 1e9 : (cell.x & 1) != 0 ? two.y : two.x;",
                             "float share = level < 1e8 ? part.x * part.y : 0.0;",
                             "if (level < 1e8 && all(part >= 0.5)) wet = 1.0;",
                             "return wet > 0.0 ? sum / weigh : 1e9;",
                             "cover *= 1.0 - saturate(levelY - snowLine(w.xz) + 1.0);"}) {
        if (s.find(line) == std::string::npos) std::printf("  not in the shaders: %s\n", line);
        CHECK(s.find(line) != std::string::npos);
    }
}
