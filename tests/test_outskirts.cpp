// 3.0.20-beta.30 (the owner's «6,7,8,9», 6 - «Горизонт за краем карты в 3D-режиме»: past a map's edge nothing, the
// world an island in the sky): the land round a map past its ground's edges - the edge's heights going over into hills
// and mountains to the horizon, the edge's texture, a lightmap cell of the map's mean light, each chunk's skirt
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include <algorithm>

#include "core/far_tiles.hpp"
#include "core/ground_colours.hpp"
#include "core/land_light.hpp"
#include "core/land_pictures.hpp"
#include "core/near_ring.hpp"
#include "core/land_rim.hpp"
#include "core/outskirts.hpp"
#include "several_threads.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// 3.0.24-beta.78: the sea's frame's area (its triangles' x and z) and the ring's round a map of g's size
float frameArea(const std::vector<float>& frame) {
    double sum = 0.0;
    for (size_t k = 0; k + 8 < frame.size(); k += 9) {
        const double ax = frame[k], az = frame[k + 2], bx = frame[k + 3], bz = frame[k + 5];
        const double cx = frame[k + 6], cz = frame[k + 8];
        sum += std::fabs((bx - ax) * (cz - az) - (bz - az) * (cx - ax)) * 0.5;
    }
    return float(sum);
}
float ringArea(const gnd::Ground& g, int ring) {
    const double w = double(g.width) * g.zoom, h = double(g.height) * g.zoom, r = double(ring) * g.zoom;
    return float((w + 2.0 * r) * (h + 2.0 * r) - w * h);
}

}  // namespace

namespace {

// 16 x 16 cells, a zoom of 10: the west half texture 0, the east half 1 (a quarter of a texture a cell); flat at -20
// (up along -y) but its west edge's column at -30; the lightmaps two - brightness 100 and 200
gnd::Ground groundOf() {
    gnd::Ground g;
    g.width = g.height = 16;
    g.zoom = 10.0f;
    g.textures = {"a.bmp", "b.bmp"};
    for (int k = 0; k < 2; ++k) {
        gnd::Lightmap l{};
        for (int i = 0; i < 64; ++i) l.brightness[i] = uint8_t(k == 0 ? 100 : 200);
        for (int i = 0; i < 192; ++i) l.rgb[i] = uint8_t(k == 0 ? 10 : 30);
        g.lightmaps.push_back(l);
    }
    for (int t = 0; t < 2; ++t) {
        gnd::Surface s;
        s.u[0] = 0.0f, s.u[1] = 0.25f, s.u[2] = 0.0f, s.u[3] = 0.25f;
        s.v[0] = 0.0f, s.v[1] = 0.0f, s.v[2] = 0.25f, s.v[3] = 0.25f;
        s.texture = int16_t(t);
        s.lightmap = uint16_t(t);
        g.surfaces.push_back(s);
    }
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            gnd::Cell c;
            for (float& h : c.h) h = x == 0 ? -30.0f : -20.0f;
            c.top = x < 8 ? 0 : 1;
            g.cells.push_back(c);
        }
    return g;
}

// the same, `cells` a side
gnd::Ground wideGroundOf(int cells) {
    gnd::Ground g = groundOf();
    g.width = g.height = cells;
    const gnd::Cell west = g.cells[1], east = g.cells[15];
    g.cells.clear();
    for (int y = 0; y < cells; ++y)
        for (int x = 0; x < cells; ++x) g.cells.push_back(x < cells / 2 ? west : east);
    return g;
}

// the painted light a vertex lies in, as the card samples it: 0-255
float lightOf(const terrain::Atlas& a, const terrain::Vertex& v) {
    const float x = v.lm[0] * float(a.width) - 0.5f, y = v.lm[1] * float(a.height) - 0.5f;
    const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
    float sum = 0.0f;
    for (int k = 0; k < 4; ++k) {
        const int i = std::clamp(x0 + (k & 1), 0, a.width - 1), j = std::clamp(y0 + (k >> 1), 0, a.height - 1);
        const float part = ((k & 1) ? x - float(x0) : 1.0f - x + float(x0)) *
                           ((k >> 1) ? y - float(y0) : 1.0f - y + float(y0));
        sum += part * float(a.argb[size_t(j) * size_t(a.width) + size_t(i)] >> 24);
    }
    return sum;
}
float cellX(const terrain::Vertex& v, const gnd::Ground& g) { return v.pos[0] / g.zoom + float(g.width) / 2.0f; }
float cellY(const terrain::Vertex& v, const gnd::Ground& g) { return v.pos[2] / g.zoom + float(g.height) / 2.0f; }

bool inside(const terrain::Vertex& v, const gnd::Ground& g) {  // strictly inside the map's ground
    const float cx = v.pos[0] / g.zoom + float(g.width) / 2.0f, cy = v.pos[2] / g.zoom + float(g.height) / 2.0f;
    return cx > 0.01f && cx < float(g.width) - 0.01f && cy > 0.01f && cy < float(g.height) - 0.01f;
}

}  // namespace

TEST(outskirts_the_land_round_a_map_past_its_edges) {
    const gnd::Ground g = groundOf();
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.patches = false;  // 3.0.27-beta.67: a picture in one piece, what is told here (test_land_patches: in patches)
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    CHECK(!m.vertices.empty() && !m.chunks.empty());
    CHECK(m.vertices.size() < 150000);  // far off its quads larger
    int outside = 0;
    std::set<int> textures;
    for (const terrain::Vertex& v : m.vertices) outside += inside(v, g) ? 0 : 1;
    CHECK(outside == int(m.vertices.size()));  // none on the map's own ground
    for (const terrain::Batch& b : m.batches) {
        textures.insert(b.texture);
        CHECK((b.layer == terrain::kGround || terrain::soft(b.layer)) && b.indexCount % 3 == 0);
    }
    CHECK(textures == (std::set<int>{0, 1}));  // the edges' own
    for (const terrain::Chunk& c : m.chunks)  // each chunk's box round its vertices
        for (uint32_t i = c.firstVertex; i < c.firstVertex + c.vertexCount; ++i)
            for (int k = 0; k < 3; ++k)
                CHECK(m.vertices[i].pos[k] >= c.lo[k] - 1e-3f && m.vertices[i].pos[k] <= c.hi[k] + 1e-3f);
    // reaching ring cells off each way
    float most = 0.0f;
    for (const terrain::Vertex& v : m.vertices) most = std::max(most, std::fabs(v.pos[0]) / g.zoom);
    CHECK(most >= float(o.ring) && most <= float(o.ring + 8 + 32));
}

TEST(outskirts_heights_from_the_edge_to_the_mountains) {
    const gnd::Ground g = groundOf();
    outskirts::Options o;
    // at the edge itself the map's corners: its west column's -30, the north edge's -20 east of it
    CHECK(std::fabs(outskirts::heightAt(g, o, -0.0f, 8.0f) - -30.0f) < 0.01f);
    CHECK(std::fabs(outskirts::heightAt(g, o, 12.0f, -0.0f) - -20.0f) < 0.01f);
    // a few cells off still near the edge's; far off mountains (up along -y)
    CHECK(std::fabs(outskirts::heightAt(g, o, 12.0f, -2.0f) - -20.0f) < 8.0f);
    float highest = 0.0f;
    for (int k = 0; k < 40; ++k)
        highest = std::min(highest, outskirts::heightAt(g, o, 8.0f + float(k) * 7.0f, -240.0f));
    CHECK(highest < -150.0f);
    // the same place the same height, whatever the build
    CHECK(outskirts::heightAt(g, o, -50.0f, 30.0f) == outskirts::heightAt(g, o, -50.0f, 30.0f));
}

// 3.0.27-beta.62 (F150; TestHD 24.12, um_fild03 looking north east: past its edge a square in another light): in the
// light of the ground nearest to each place, not in the mean of the whole map's
TEST(outskirts_in_the_light_of_the_ground_beside_them) {
    gnd::Ground g = wideGroundOf(64);  // its west half painted in 100, its east half in 200
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, outskirts::Options{});
    int west = 0, east = 0, off = 0;
    float least = 255.0f, most = 0.0f;
    for (const terrain::Batch& b : m.batches) {
        if (b.layer == terrain::kRim) continue;  // the ground's own cells going on over it, in their own light
        for (uint32_t i = b.firstVertex; i < b.firstVertex + b.vertexCount; ++i) {
            const terrain::Vertex& v = m.vertices[i];
            const float x = cellX(v, g), y = cellY(v, g), light = lightOf(atlas, v);
            least = std::min(least, light), most = std::max(most, light);
            if (y < 8.0f || y > 56.0f) continue;
            if (x <= 0.0f && x > -4.0f) ++west, off += std::fabs(light - 100.0f) < 3.0f ? 0 : 1;
            if (x >= 64.0f && x < 68.0f) ++east, off += std::fabs(light - 200.0f) < 3.0f ? 0 : 1;
        }
    }
    CHECK(west > 20 && east > 20 && least > 99.0f && most < 201.0f);
    CHECK_EQ(off, 0);
    // with a field given: by that one
    for (gnd::Surface& s : g.surfaces) s.lightmap = 0;
    const float dry = std::numeric_limits<float>::quiet_NaN();
    const landlight::Field dark = landlight::fieldOf(g, {}, dry, outskirts::kRing);
    outskirts::Options o;
    o.landLight = &dark;
    const terrain::Mesh given = outskirts::build(g, atlas, terrain::Sun{}, o);
    for (const terrain::Batch& b : given.batches)
        for (uint32_t i = b.firstVertex; b.layer != terrain::kRim && i < b.firstVertex + b.vertexCount; ++i)
            CHECK(std::fabs(lightOf(atlas, given.vertices[i]) - 100.0f) < 1.0f);
}

// and in its colour, from the edge's own within a few cells to the mean of the ground there
TEST(outskirts_in_the_colour_of_the_ground_beside_them) {
    gnd::Ground g = wideGroundOf(64);
    g.surfaces[0].color = 0xFF806040u, g.surfaces[1].color = 0xFFE0E0E0u;
    const terrain::Sun plain{{0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}};
    outskirts::Options o;
    o.ring = 32;
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), plain, o);
    int west = 0, east = 0, off = 0;
    for (const terrain::Batch& b : m.batches) {
        if (b.layer == terrain::kRim) continue;
        for (uint32_t i = b.firstVertex; i < b.firstVertex + b.vertexCount; ++i) {
            const terrain::Vertex& v = m.vertices[i];
            const float x = cellX(v, g), y = cellY(v, g);
            if (y < 8.0f || y > 56.0f) continue;
            const int red = int((v.color >> 16) & 0xFFu), blue = int(v.color & 0xFFu);
            if (x < -4.0f && x > -8.0f)
                ++west, off += std::abs(red - 0x80) <= 4 && std::abs(blue - 0x40) <= 4 ? 0 : 1;
            if (x > 68.0f && x < 72.0f)
                ++east, off += std::abs(red - 0xE0) <= 4 && std::abs(blue - 0xE0) <= 4 ? 0 : 1;
        }
    }
    CHECK(west > 10 && east > 10);
    CHECK_EQ(off, 0);
}

// a next map's own picture there in that map's own light, no part of ours'
TEST(outskirts_a_next_maps_picture_in_its_own_light) {
    const gnd::Ground g = groundOf();
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.ring = 64;
    o.farTexture = 7;
    o.farGround = [](int x, int, outskirts::FarPoint& out) {
        if (x < 40) return false;
        out.height = -20.0f, out.light = 1.0f, out.bright = 0.25f;
        out.share = std::min(float(x - 40) / 8.0f, 1.0f);
        std::fill_n(out.albedo, 3, 0.5f);
        return true;
    };
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    int theirs = 0, off = 0;
    for (const terrain::Batch& b : m.batches)
        for (uint32_t i = b.firstVertex; b.texture == 7 && i < b.firstVertex + b.vertexCount; ++i)
            if (cellX(m.vertices[i], g) > 48.0f)
                ++theirs, off += std::fabs(lightOf(atlas, m.vertices[i]) - 63.75f) < 1.0f ? 0 : 1;
    CHECK(theirs > 20);
    CHECK_EQ(off, 0);
}

// a lightmap cell of the map's mean light after its own - what lies under its water is lit as the map is on the whole
TEST(outskirts_beds_lit_by_the_maps_mean_light) {
    const gnd::Ground g = groundOf();
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    const int mean = terrain::meanLightCell(g);
    CHECK(mean == 2);
    float uv[2];
    terrain::lightmapUv(atlas, mean, 0.5f, 0.5f, uv);
    const int x = int(uv[0] * float(atlas.width)), y = int(uv[1] * float(atlas.height));
    const uint32_t texel = atlas.argb[size_t(y) * size_t(atlas.width) + size_t(x)];
    CHECK((texel >> 24) == 150u && ((texel >> 16) & 0xFFu) == 20u);  // west half 100, east 200; 10 and 30
    outskirts::Options o;
    o.water = true, o.waterLevel = -25.0f;  // all but its west edge's column under it
    o.coasts = false;
    int beds = 0, off = 0;
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    for (const terrain::Vertex& v : m.vertices)
        if (v.pos[1] > -20.0f && cellX(v, g) > 24.0f)
            ++beds, off += std::fabs(lightOf(atlas, v) - 150.0f) < 1.0f ? 0 : 1;
    CHECK(beds > 20);
    CHECK_EQ(off, 0);
}

// 3.0.20-beta.31 (6 and 7: the sea past a map's wet edge): where the edge lies under the map's water its bed - flat
// under the water's level, no hills or mountains - and the sea's frame round the map at the level (the map's own water
// inside it), as far as the outskirts: four quads; none for a map whose edges are all dry
TEST(outskirts_a_sea_bed_and_the_seas_frame_past_a_wet_edge) {
    gnd::Ground g = groundOf();
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 8; ++x)
            for (float& h : g.cells[size_t(y) * 16 + size_t(x)].h) h = 10.0f;  // the west half under the water
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 0.0f;
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    int westNear = 0, westDry = 0, eastNear = 0;
    for (const terrain::Vertex& v : m.vertices) {
        const float cx = v.pos[0] / g.zoom + 8.0f, cy = v.pos[2] / g.zoom + 8.0f;
        if (cy > 2.0f && cy < 14.0f && cx < -1.0f && cx > -200.0f) {
            ++westNear;
            westDry += v.pos[1] <= o.waterLevel ? 1 : 0;  // up along -y: at or over the water
        }
        if (cy > 2.0f && cy < 14.0f && cx > 17.0f && cx < 26.0f) ++eastNear;
    }
    CHECK(westNear > 0 && westDry == 0 && eastNear > 0);  // the west's bed all under the water
    const std::vector<float> frame = outskirts::seaFrame(g, o);
    // the four quads round the map (3.0.24-beta.78: in tiles) - their whole area, x y z a corner
    CHECK(std::fabs(frameArea(frame) - ringArea(g, o.ring)) < 1.0f);
    for (size_t i = 1; i < frame.size(); i += 3) CHECK(frame[i] == o.waterLevel);
    float most = 0.0f;
    for (size_t i = 0; i < frame.size(); i += 3) most = std::max(most, std::fabs(frame[i]) / g.zoom);
    CHECK(most >= float(o.ring));
    const gnd::Ground dry = groundOf();
    CHECK(outskirts::seaFrame(dry, o).empty());  // its edges all over the water
    outskirts::Options none;
    CHECK(outskirts::seaFrame(g, none).empty());  // no water on the map
}

// 3.0.20-beta.31: a map whose edge is wet only where a river or a lake leaves it (prt_fild08 0.17 of its edge's cells,
// pay_fild01 0.13) is no sea's: no water past it, its land all dry - a quarter of the edge at least makes a sea map
// (alberta 0.29, comodo 0.38, izlude 0.91)
TEST(outskirts_a_river_at_the_edge_is_no_sea) {
    gnd::Ground g = groundOf();
    for (int y = 4; y < 12; ++y)  // a river's mouth: three columns of the west edge's middle under the water
        for (int x = 0; x < 3; ++x)
            for (float& h : g.cells[size_t(y) * 16 + size_t(x)].h) h = 10.0f;
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 0.0f;
    CHECK(outskirts::seaFrame(g, o).empty());
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    int under = 0;
    for (const terrain::Vertex& v : m.vertices) {
        const float cx = v.pos[0] / g.zoom + 8.0f;
        if (cx < -12.0f && v.pos[1] > o.waterLevel) ++under;  // well off the edge: never under the water
    }
    CHECK(under == 0);
}

// 3.0.27-beta.46 (TestHD 22.12 over Hugel: a straight dark ditch from its north edge to the horizon, a notch in the
// skyline there - a river three cells wide at the edge of a sea's map, a quarter of its corners' windows under the
// water: the bed's share straight out for ever; hugel, mid_camp, cmd_fild02, prt_gld, ma_fild02, lou_fild01,
// spl_fild03): a run of the edge's corners with eight half wet or fewer is a river's end, dry past it as on a map that
// is no sea's; the sea's own sides and a wide mouth their bed as before
TEST(outskirts_a_river_by_a_sea_is_no_strait) {
    gnd::Ground g;
    g.width = g.height = 64;
    g.zoom = 10.0f;
    gnd::Lightmap l{};
    for (uint8_t& b : l.brightness) b = 200;
    g.lightmaps.push_back(l);
    gnd::Surface s;
    g.textures = {"a.bmp"};
    s.texture = 0, s.lightmap = 0;
    g.surfaces.push_back(s);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            gnd::Cell c;
            const bool river = y > 40 && x >= 10 && x < 13;  // three cells wide to the north edge
            const bool mouth = y > 40 && x >= 32 && x < 52;  // twenty: a strait
            for (float& h : c.h) h = y < 16 || river || mouth ? 10.0f : -20.0f;  // the south a sea's side
            c.top = 0;
            g.cells.push_back(c);
        }
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 0.0f;
    o.relief = false;
    CHECK(!outskirts::seaFrame(g, o).empty());                                         // a sea's map
    const std::vector<float> north = outskirts::heightsOf(g, o, 0, 64 + 40, 63, 64 + 40);  // a row 40 cells off
    CHECK(north.size() == 64);
    if (north.size() != 64) return;
    for (int x = 4; x < 20; ++x) CHECK(std::fabs(north[size_t(x)] - north[2]) < 1.0f);  // no ditch
    CHECK(north[2] < o.waterLevel - 5.0f);
    CHECK(north[42] >= o.waterLevel + 14.9f);  // the wide mouth: the sea's bed
    CHECK(outskirts::heightsOf(g, o, 32, -40, 32, -40)[0] >= o.waterLevel + 14.9f);  // the sea's side
    // by the edge the river's bed yet: its water's end no bank across it
    CHECK(outskirts::heightsOf(g, o, 11, 64, 11, 64)[0] > o.waterLevel);
}

namespace {

// groundOf with its outermost `rings` rows and columns of cells without a top (as most of the game's maps: one to
// three rings of nothing round the ground), and one cell in the middle too - a hole the ground closes round
gnd::Ground ringedOf(int rings) {
    gnd::Ground g = groundOf();
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
            if (x < rings || y < rings || x >= 16 - rings || y >= 16 - rings)
                g.cells[size_t(y) * 16 + size_t(x)].top = -1;
    g.cells[8 * 16 + 8].top = -1;
    return g;
}

// the cells (their first corners, cells' units) the mesh's triangles cover within the map's own rectangle
std::set<std::pair<int, int>> coveredIn(const terrain::Mesh& m, const gnd::Ground& g) {
    std::set<std::pair<int, int>> cells;
    for (const terrain::Batch& b : m.batches)
        for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
            float cx = 0.0f, cy = 0.0f, p[3][2];
            for (uint32_t k = 0; k < 3; ++k) {
                const terrain::Vertex& v = m.vertices[b.firstVertex + m.indices[i + k]];
                p[k][0] = v.pos[0] / g.zoom, p[k][1] = v.pos[2] / g.zoom;
                cx += p[k][0] / 3.0f, cy += p[k][1] / 3.0f;
            }
            // not a skirt's or a curtain's (upright: no size seen from above)
            const float size = (p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[1][1] - p[0][1]) * (p[2][0] - p[0][0]);
            if (std::fabs(size) < 1e-4f) continue;
            const int x = int(std::floor(cx + float(g.width) / 2.0f)), y = int(std::floor(cy + float(g.height) / 2.0f));
            if (x >= 0 && y >= 0 && x < g.width && y < g.height) cells.insert({x, y});
        }
    return cells;
}

}  // namespace

// 3.0.20-beta.42 (the audit of the horizon): most of the game's maps keep one to three rings of cells without a top
// round their ground (prontera three, prt_fild08 two, geffen one) - beta.30's land began at the map's rectangle, and
// between the ground and it lay a trench of nothing ten to thirty units wide (the sky seen in it from near the edge).
// The land begins where the ground ends: the open cells reached from outside are its own, a hole the ground closes
// round is not; at the ground's edge its heights are the ground's own corners'
TEST(outskirts_begin_where_the_ground_ends_not_at_the_maps_rectangle) {
    const gnd::Ground g = ringedOf(2);
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    const std::set<std::pair<int, int>> in = coveredIn(m, g);
    int rings = 0, ground = 0;
    for (const auto& c : in) {
        const bool ring = c.first < 2 || c.second < 2 || c.first >= 14 || c.second >= 14;
        rings += ring ? 1 : 0, ground += ring ? 0 : 1;
    }
    CHECK(rings == 16 * 16 - 12 * 12);  // every open cell of the two rings
    CHECK(ground == 0);                 // none of the ground's own, nor the hole in its middle (8, 8)
    // at the ground's edge the ground's own corner heights: its west side's corners (x = 2) -20 (the west column's
    // -30 cells are open now), and no step up or down to the land's first vertices there
    CHECK(std::fabs(outskirts::heightAt(g, o, 2.0f, 8.0f) - -20.0f) < 0.01f);
    CHECK(std::fabs(outskirts::heightAt(g, o, 8.0f, 14.0f) - -20.0f) < 0.01f);
    CHECK(std::fabs(outskirts::heightAt(g, o, 1.0f, 8.0f) - -20.0f) < 4.0f);  // a cell on: near it yet
    float most = 0.0f;  // and still off to the horizon
    for (const terrain::Vertex& v : m.vertices) most = std::max(most, std::fabs(v.pos[0]) / g.zoom);
    CHECK(most >= float(o.ring));
}

namespace {

// 16 x 16 cells of one picture, each its own surface in #C0C0C0: flat at -20 but its three east columns, rising to
// the east - and one cell of its east edge painted by its makers
gnd::Ground slopedOf() {
    gnd::Ground g = groundOf();
    g.surfaces.clear();
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            gnd::Surface s;
            s.texture = 0;
            s.color = x == 15 && y == 5 ? 0xFF804020u : 0xFFC0C0C0u;
            gnd::Cell& c = g.cells[size_t(y) * 16 + size_t(x)];
            c.top = int32_t(g.surfaces.size());
            for (int k = 0; k < 4; ++k) c.h[k] = -20.0f - 5.0f * float(std::max(0, x + (k & 1) - 13));
            g.surfaces.push_back(s);
        }
    return g;
}

terrain::Sun sunLow() {  // from the west, its light another in each channel
    const float diffuse[3] = {0.6f, 0.5f, 0.4f}, ambient[3] = {0.2f, 0.2f, 0.3f};
    terrain::Sun s;
    s.way[0] = 0.6f, s.way[1] = 0.8f, s.way[2] = 0.0f;
    std::copy(diffuse, diffuse + 3, s.diffuse);
    std::copy(ambient, ambient + 3, s.ambient);
    return s;
}

int channelOf(uint32_t c, int k) { return int((c >> (16 - 8 * k)) & 0xFFu); }

}  // namespace

// 3.0.27-beta.47 (TestHD 22.12, cmd_fild08's and Hugel's edges: a band of another light along our own edge - the
// corner's colour as the game lights it, times the land's own slope's light once more; before: 3.0.20-beta.42 the
// corner's in the vertices' `blend`, the renderer's to multiply): the land's vertices in full colours - by our ground
// the very colour it ends in (groundcolours::Corners::land), past it that corner's tint going over to the map's mean
// within kTintFade cells, in the light of the land's own slope, every channel its own
TEST(outskirts_begin_in_the_grounds_own_light) {
    const gnd::Ground g = slopedOf();
    const terrain::Sun sun = sunLow();
    outskirts::Options o;
    o.patches = false;  // 3.0.27-beta.67: a picture in one piece, what is told here (test_land_patches: in patches)
    o.relief = false;
    const groundcolours::Corners own =
        groundcolours::cornersOf(g, sun, outskirts::fillerCellsOf(g, o), std::nanf(""));
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), sun, o);
    CHECK(own.land.size() == 17 * 17);
    if (own.land.size() != 17 * 17) return;
    std::set<std::pair<int, int>> rim;
    int flat = 0, off = 0;
    const float into[3] = {0.0f, 1.0f, 0.0f};
    const uint32_t far = terrain::lit(own.mean, sun, into);
    for (const terrain::Vertex& v : m.vertices) {
        const int i = int(std::lround(v.pos[0] / g.zoom + 8.0f)), j = int(std::lround(v.pos[2] / g.zoom + 8.0f));
        const float d = std::hypot(float(std::max({0, i - 16, -i})), float(std::max({0, j - 16, -j})));
        CHECK_EQ(v.color >> 24, 0xFFu);
        if (d == 0.0f) {
            rim.insert({i, j});
            CHECK_EQ(v.color, own.land[size_t(j) * 17 + size_t(i)]);
        } else if (d >= 61.0f) {  // settled: flat
            ++flat;
            for (int k = 0; k < 3; ++k) CHECK(std::abs(channelOf(v.color, k) - channelOf(far, k)) <= 1);
        }
        if (j == 5 && i > 16 && i < 20) {  // off the painted cell: its red share less and less, the mean's grey by 4
            ++off;
            const float red = float(channelOf(v.color, 0)) / float(channelOf(v.color, 2));
            const float light[3] = {-v.normal[0], -v.normal[1], -v.normal[2]};
            float rgb[3];
            terrain::lightOf(sun, light, rgb);
            const uint32_t tint = groundcolours::easedTint(0xFF804020u, own.mean, float(i - 16));
            const float want = float(channelOf(tint, 0)) * rgb[0] / (float(channelOf(tint, 2)) * rgb[2]);
            CHECK(std::fabs(red - want) < 0.1f);
        }
    }
    CHECK_EQ(rim.size(), size_t(64));  // every corner of the outline
    CHECK(flat > 0 && off >= 3);
    // the table given: the same
    o.light = &own;
    const terrain::Mesh given = outskirts::build(g, terrain::lightmapAtlas(g), sun, o);
    CHECK(given.vertices.size() == m.vertices.size());
    for (size_t k = 0; k < m.vertices.size() && k < given.vertices.size(); ++k)
        CHECK_EQ(given.vertices[k].color, m.vertices[k].color);
}

// and by the near ring's edge in the ring's (Options::ringColour: its corner's tint and its very colour, told by the
// corner's place and the land's height there; none near that height: the land's own)
TEST(outskirts_begin_in_the_rings_own_light) {
    const gnd::Ground g = slopedOf();
    const terrain::Sun sun = sunLow();
    outskirts::Options o;
    o.patches = false;  // 3.0.27-beta.67: a picture in one piece, what is told here (test_land_patches: in patches)
    o.relief = false;
    o.covered = [](int x, int y) { return x >= -12 && x < 0 && y >= 0 && y < 16; };  // a neighbour to the west
    o.ringHeight = [](int, int) { return -20.0f; };
    int asked = 0;
    o.ringColour = [&asked](int x, int y, float height, outskirts::RingCorner& out) {
        ++asked;
        CHECK(x >= -12 && x <= 0 && y >= 0 && y <= 16);  // its corners alone
        CHECK(std::fabs(height + 20.0f) < 1.0f);
        if (y == 16) return false;  // its north edge: water, say
        out.tint = 0xFF208060u, out.colour = 0xFF103020u;
        return true;
    };
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), sun, o);
    CHECK(asked > 0);
    int west = 0, south = 0, north = 0, near = 0, far = 0;
    for (const terrain::Vertex& v : m.vertices) {
        const int i = int(std::lround(v.pos[0] / g.zoom + 8.0f)), j = int(std::lround(v.pos[2] / g.zoom + 8.0f));
        const float green = float(channelOf(v.color, 1)) / float(channelOf(v.color, 0));
        const float grey = (0.2f + 0.5f * 0.8f) / (0.2f + 0.6f * 0.8f);  // of the map's mean, flat
        const bool ringsWest = i == -12 && j > 0 && j < 16, ringsSouth = j == 0 && i > -12 && i < 0;
        west += ringsWest ? 1 : 0, south += ringsSouth ? 1 : 0;
        if (ringsWest || ringsSouth) CHECK_EQ(v.color, 0xFF103020u);
        const bool watery = j == 16 && i > -8 && i < -4, past = i == -17 && j == 8;
        north += watery ? 1 : 0, far += past ? 1 : 0;
        if (watery || past) CHECK(std::fabs(green - grey) < 0.05f);
        if (i == -14 && j == 8) {  // half the way over
            ++near;
            CHECK(green > 1.3f * grey && green < 4.0f * grey);
        }
    }
    CHECK(west > 0 && south > 0 && north > 0 && near > 0 && far > 0);
}

// 3.0.27-beta.48 (ra_fild07's ring from above: our chasm's black goes over into the land within 16 cells, the next
// map's of the same canyon within four - a break where the two meet; the census of 180 rings: 34 such edges of 30
// corners or more): a neighbour's chasm by the ring's edge - ten corners in a row told black at the least - as ours; a
// few black corners as before
TEST(outskirts_past_a_neighbours_chasm) {
    const gnd::Ground g = slopedOf();
    const terrain::Sun sun = sunLow();
    // the land's by its corners, the neighbour's edge black in these rows
    const auto lightsWith = [&](int from, int to) {
        outskirts::Options o;
        o.relief = false;
        o.covered = [](int x, int y) { return x >= -12 && x < 0 && y >= 0 && y < 16; };
        o.ringHeight = [](int, int) { return -20.0f; };
        o.ringColour = [from, to](int x, int y, float, outskirts::RingCorner& out) {
            out.tint = out.colour = x == -12 && y >= from && y <= to ? 0xFF000000u : 0xFFC0C0C0u;
            return true;
        };
        std::map<std::pair<int, int>, int> lights;
        for (const terrain::Vertex& v : outskirts::build(g, terrain::lightmapAtlas(g), sun, o).vertices)
            if (!terrain::isWall(v))
                lights[{int(std::lround(v.pos[0] / g.zoom + 8.0f)), int(std::lround(v.pos[2] / g.zoom + 8.0f))}] =
                    channelOf(v.color, 1);
        return lights;
    };
    std::map<std::pair<int, int>, int> chasm = lightsWith(2, 14), few = lightsWith(7, 9), none = lightsWith(99, 99);
    const auto at = [](int off) { return std::make_pair(-12 - off, 8); };
    CHECK(none.count(at(0)) && none.count(at(8)) && none.count(at(16)));
    CHECK(chasm[at(0)] == 0 && few[at(0)] == 0 && none[at(0)] > 60);
    int before = 0;
    for (int off = 2; off <= outskirts::kPitFade; off += 2) {
        CHECK(chasm[at(off)] >= before);
        before = chasm[at(off)];
    }
    CHECK(chasm[at(4)] < none[at(4)] / 2 && chasm[at(8)] < none[at(8)] * 3 / 4);
    CHECK_EQ(chasm[at(16)], none[at(16)]);
    CHECK_EQ(few[at(6)], none[at(6)]);
    CHECK_EQ((chasm[{4, -6}]), (none[{4, -6}]));  // by our own edge
}

// cmd_fild07's west edge (the census of 22.12: its last cells under the water healed - the ring draws them - in full
// light, the land past them from its first corner at two fifths): by a corner of the ring's own the land begins in its
// colour at our very edge too; and a river's bed as light as its makers have it goes over into the land's dark one
// within kTintFade cells, not in one
TEST(outskirts_begin_in_the_rings_own_light_under_the_water) {
    gnd::Ground g = slopedOf();
    for (gnd::Cell& c : g.cells)
        for (float& h : c.h) h = 0.0f;
    outskirts::Options o;
    o.relief = false, o.water = true, o.waterLevel = -20.0f;  // all of it 20 under
    // a neighbour to the west, our first two columns healed
    o.covered = [](int x, int y) { return x >= -12 && x < 2 && y >= 0 && y < 16; };
    o.ringHeight = [](int, int) { return 0.0f; };
    o.ringColour = [](int, int, float, outskirts::RingCorner& out) {
        out.tint = 0xFFFFFFFFu, out.colour = 0xFFF0F0F0u;
        return true;
    };
    terrain::Sun plain;
    std::fill(plain.ambient, plain.ambient + 3, 1.0f), std::fill(plain.diffuse, plain.diffuse + 3, 0.0f);
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), plain, o);
    int edge = 0;
    float past[6] = {-1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f};
    for (const terrain::Vertex& v : m.vertices) {
        const int i = int(std::lround(v.pos[0] / g.zoom + 8.0f)), j = int(std::lround(v.pos[2] / g.zoom + 8.0f));
        if (j == 0 && (i == 0 || i == 1)) {
            ++edge;
            CHECK_EQ(v.color, 0xFFF0F0F0u);
        }
        if (i == -6 && j <= 0 && j > -6) past[-j] = float(channelOf(v.color, 1));
    }
    CHECK(edge > 0);
    CHECK_EQ(past[0], 240.0f);
    int seen = 0;
    float before = 255.0f;
    for (int k = 1; k < 6; ++k) {
        if (past[k] < 0.0f) continue;  // no corner of the land's there
        ++seen;
        CHECK(past[k] <= before + 0.5f);
        before = past[k];
        if (k >= 4) CHECK(past[k] < 150.0f);  // its own dark bed
        if (k <= 2) CHECK(past[k] > 150.0f);  // half the way
    }
    CHECK(seen >= 3);
}

// 3.0.27-beta.59 (F144; moc_fild08 looking south east, pay_fild02 south west: a black slope up out of the water): the
// makers' near black colours of a neighbour's river bed are none of the dry land's beside it - that begins in the
// colours of the ring's corners with no water by them alone
TEST(outskirts_dry_land_not_in_a_river_beds_colours) {
    const gnd::Ground g = slopedOf();
    outskirts::Options o;
    o.relief = false;
    o.covered = [](int x, int y) { return x >= -12 && x < 0 && y >= 0 && y < 16; };  // to the west: a river from y 8 on
    o.ringHeight = [](int, int) { return -20.0f; };
    o.ringBed = [](int, int y) { return y < 8 ? std::nanf("") : 10.0f; };
    o.ringColour = [](int, int y, float, outskirts::RingCorner& out) {
        out.tint = out.colour = y < 8 ? 0xFF208060u : 0xFF202020u;
        return true;
    };
    terrain::Sun plain;
    std::fill(plain.ambient, plain.ambient + 3, 1.0f), std::fill(plain.diffuse, plain.diffuse + 3, 0.0f);
    std::map<std::pair<int, int>, uint32_t> is;
    for (const terrain::Vertex& v : outskirts::build(g, terrain::lightmapAtlas(g), plain, o).vertices)
        if (!terrain::isWall(v))
            is[{int(std::lround(v.pos[0] / g.zoom + 8.0f)), int(std::lround(v.pos[2] / g.zoom + 8.0f))}] = v.color;
    for (int off = 1; off < 6; ++off) {  // by the river, and round its corner
        CHECK(channelOf(is[{-12 - off, 13}], 0) == 192 && channelOf(is[{-12 - off, 13}], 1) == 192);
        CHECK(channelOf(is[{-12 - off, 9}], 1) > 120);
    }
    CHECK_EQ(is[std::make_pair(-12, 4)], 0xFF208060u);  // by its bank as before: from the very corner's
    CHECK(std::abs(channelOf(is[{-14, 4}], 0) - 112) <= 2 && std::abs(channelOf(is[{-14, 4}], 1) - 160) <= 2);
}

// and it is lit as it is seen: a drop of the bed under the water beside it no steeper than the land goes on to it
TEST(outskirts_dry_land_not_lit_by_a_drop_under_the_water) {
    const gnd::Ground g = groundOf();
    outskirts::Options o;
    o.relief = false;
    o.farGround = [](int, int y, outskirts::FarPoint& p) {  // flat 4 over the water as far as y 100, 46 under it on
        p.height = y <= 100 ? -4.0f : 46.0f;
        p.share = 1.0f, p.water = 0.0f;
        return true;
    };
    float flat = 0.0f, last = 255.0f, line = 255.0f;
    size_t seen = 0;
    for (const terrain::Vertex& v : outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o).vertices) {
        const float y = v.pos[2] / g.zoom + 8.0f, light = float(v.color & 0xFFu);
        if (terrain::isWall(v) || v.pos[1] > 0.0f || y < 80.0f) continue;
        if (y < 97.0f) flat = std::max(flat, light);
        if (y > 97.0f && v.pos[1] == -4.0f) ++seen, last = std::min(last, light);
        if (v.pos[1] == 0.0f) ++seen, line = std::min(line, light);
    }
    CHECK(seen > 100 && flat > 100.0f);
    CHECK(last > 0.8f * flat && line > 0.8f * flat);
}

// 3.0.27-beta.47: the smooth hills' light (own_ground::reliefLight) goes on over the land - its vertices carry the
// normals it is worked out of: by our edge the ground's own corners' (Options::normals, own_ground::cornerNormals), by
// the ring's its corner's (RingCorner::normal), else the land's own slope's; the game's light on it as it was
TEST(outskirts_carry_the_normals_of_the_hills_light) {
    const gnd::Ground g = slopedOf();
    const terrain::Sun sun = sunLow();
    outskirts::Options o;
    o.relief = false;
    o.covered = [](int x, int y) { return x >= -12 && x < 0 && y >= 0 && y < 16; };  // a neighbour to the west
    o.ringHeight = [](int, int) { return -20.0f; };
    o.ringColour = [](int, int, float, outskirts::RingCorner& out) {
        out.tint = out.colour = 0xFF808080u;
        out.normal[0] = 0.6f, out.normal[1] = -0.8f, out.normal[2] = 0.0f;
        return true;
    };
    const terrain::Mesh plain = outskirts::build(g, terrain::lightmapAtlas(g), sun, o);
    std::vector<float> ours(17 * 17 * 3, 0.0f);
    for (size_t k = 0; k < ours.size(); k += 3) ours[k + 1] = -0.6f, ours[k + 2] = 0.8f;
    o.normals = &ours;
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), sun, o);
    CHECK_EQ(m.vertices.size(), plain.vertices.size());
    int own = 0, ring = 0, land = 0;
    for (size_t q = 0; q < m.vertices.size() && q < plain.vertices.size(); ++q) {
        const terrain::Vertex& v = m.vertices[q];
        CHECK_EQ(v.color, plain.vertices[q].color);
        const int i = int(std::lround(v.pos[0] / g.zoom + 8.0f)), j = int(std::lround(v.pos[2] / g.zoom + 8.0f));
        if (i == 16 && j > 0 && j < 16) {
            ++own;
            CHECK(v.normal[0] == 0.0f && v.normal[1] == -0.6f && v.normal[2] == 0.8f);
            CHECK(plain.vertices[q].normal[2] != 0.8f);  // none told: the land's own slope's
        } else if (i == -12 && j > 0 && j < 16) {
            ++ring;
            CHECK(v.normal[0] == 0.6f && v.normal[1] == -0.8f && v.normal[2] == 0.0f);
        } else if (i > 16 || i < -12) {
            ++land;
            for (int k = 0; k < 3; ++k) CHECK_EQ(v.normal[k], plain.vertices[q].normal[k]);
            const float len = std::hypot(v.normal[0], v.normal[1], v.normal[2]);
            CHECK(std::fabs(len - 1.0f) < 1e-3f && v.normal[1] < 0.0f);
        }
    }
    CHECK(own > 0 && ring > 0 && land > 0);
}

// 3.0.20-beta.42: a map its makers hung in the sky (yuno, gonryun: nine tenths and more of its outer band of cells
// open) keeps the sky round it - no land, no sea
TEST(outskirts_none_round_a_map_hung_in_the_sky) {
    gnd::Ground g = groundOf();
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
            if (x < 6 || y < 6 || x >= 10 || y >= 10) g.cells[size_t(y) * 16 + size_t(x)].top = -1;  // an island
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.water = true;
    o.waterLevel = -100.0f;  // all of it under the water: still none
    CHECK(outskirts::build(g, atlas, terrain::Sun{}, o).vertices.empty());
    CHECK(outskirts::seaFrame(g, o).empty());
}

// 3.0.20-beta.42: the sea of a seaside map covers the open cells within the map's rectangle too (izlude's outer ring
// and half the next) - beta.31's frame began at the rectangle, a strip without water between the map's and the sea
TEST(outskirts_the_sea_covers_the_open_cells_within_the_map) {
    gnd::Ground g = ringedOf(1);
    g.cells[8 * 16 + 8].top = 0;  // no hole
    for (gnd::Cell& c : g.cells)
        for (float& h : c.h) h = 10.0f;  // all under the water
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 0.0f;
    const std::vector<float> frame = outskirts::seaFrame(g, o);
    CHECK(frame.size() > 4 * 6 * 3 && frame.size() % 9 == 0);
    // the ring's cells' middles each under a triangle of it, the ground's own cells' not
    const auto under = [&](float px, float pz) {
        for (size_t t = 0; t + 9 <= frame.size(); t += 9) {
            const float ax = frame[t], az = frame[t + 2], bx = frame[t + 3], bz = frame[t + 5], cx = frame[t + 6],
                        cz = frame[t + 8];
            const float d0 = (bx - ax) * (pz - az) - (bz - az) * (px - ax);
            const float d1 = (cx - bx) * (pz - bz) - (cz - bz) * (px - bx);
            const float d2 = (ax - cx) * (pz - cz) - (az - cz) * (px - cx);
            if ((d0 >= 0 && d1 >= 0 && d2 >= 0) || (d0 <= 0 && d1 <= 0 && d2 <= 0)) return true;
        }
        return false;
    };
    int ring = 0, ground = 0;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            const bool covered = under((float(x) + 0.5f - 8.0f) * g.zoom, (float(y) + 0.5f - 8.0f) * g.zoom);
            const bool open = x < 1 || y < 1 || x >= 15 || y >= 15;
            ring += open && covered ? 1 : 0, ground += !open && covered ? 1 : 0;
        }
    CHECK(ring == 16 * 16 - 14 * 14 && ground == 0);
    for (size_t i = 1; i < frame.size(); i += 3) CHECK(frame[i] == o.waterLevel);
}

// 3.0.20-beta.43 (the audit of the horizon): the land's base hangs smooth between the ground's edge and the edge's
// mean far off - every corner of it the mean of its four neighbours (a sheet stretched over the ground's edge: a narrow
// step of the edge dies out within its own width). Beta.30's took each corner's height from its nearest corner of the
// edge alone: a wall or a moat meeting the map's edge ran straight out for sixty cells (two straight banks out of
// Prontera's south gate)
TEST(outskirts_base_hangs_smooth_from_the_grounds_edge) {
    gnd::Ground g = groundOf();
    for (int y = 6; y < 9; ++y)  // a narrow bank at the west edge: three cells 40 over the rest
        for (int x = 0; x < 2; ++x)
            for (float& h : g.cells[size_t(y) * 16 + size_t(x)].h) h = -70.0f;
    outskirts::Options o;
    o.relief = false;  // the base alone: no hills, no mountains
    // at the edge the ground's own corners yet
    CHECK(std::fabs(outskirts::heightAt(g, o, 0.0f, 7.0f) - -70.0f) < 0.01f);
    const std::vector<float> h = outskirts::heightsOf(g, o, -40, -12, 0, 28);  // corners x -40..0, y -12..28
    const int w = 41;
    const auto at = [&](int x, int y) { return h[size_t(y + 12) * size_t(w) + size_t(x + 40)]; };
    float worst = 0.0f;
    for (int y = -11; y < 28; ++y)
        for (int x = -30; x < -1; ++x)  // the sheet itself (its last cells, from 36 off, ease onto the mean)
            worst = std::max(worst, std::fabs(at(x, y) - 0.25f * (at(x - 1, y) + at(x + 1, y) + at(x, y - 1) +
                                                                  at(x, y + 1))));
    CHECK(worst < 0.05f);
    // the bank dies out within a few cells: twelve cells off its line the land where it would be without it
    const float there = at(-12, 7), beside = at(-12, 20);
    CHECK(std::fabs(there - beside) < 4.0f);  // 40 at the edge
    CHECK(at(-1, 7) < at(-1, 20) - 15.0f);    // by the edge the bank still stands (up along -y)
}

// 3.0.20-beta.48 (the audit's question 3; the owner's «делай 1-9», 6): the makers' filler - cells with a top of
// BACKSIDE.BMP or BLACK.BMP round the ground, at the editor's height 0 whatever the ground beside them (on
// mjolnir_01 112 under it, on umbala 49; level with it in geffen, morocc, aldebaran): a black ring between the ground
// and the land past it. The land takes them as open cells - those the outside reaches and those the ground closes
// round alike (a filler cell is left out of the 3D view's draws wherever it lies); its heights from the real
// ground's corners
TEST(outskirts_the_makers_filler_is_the_lands_own) {
    CHECK(outskirts::fillerTexture("BACKSIDE.BMP") && outskirts::fillerTexture("backside.bmp"));
    CHECK(outskirts::fillerTexture("BLACK.BMP") && outskirts::fillerTexture("folder\\Black.bmp"));
    CHECK(outskirts::fillerTexture("inside\\sgid2-side2.bmp"));  // 3.0.29-beta.18: Prontera's own black one
    CHECK(!outskirts::fillerTexture("a.bmp") && !outskirts::fillerTexture("black_stone.bmp"));
    CHECK(!outskirts::fillerTexture("") && !outskirts::fillerTexture("backside2.bmp"));
    CHECK(outskirts::fillerTexture("folder/BackSide.BMP") && outskirts::fillerTexture("a\\b\\backside.bmp"));
    CHECK(!outskirts::fillerTexture("nblack.bmp") && !outskirts::fillerTexture("folder\\xbackside.bmp"));
    CHECK(!outskirts::fillerTexture("black.bmp\\a.bmp") && !outskirts::fillerTexture("lack.bmp"));
    gnd::Ground g = groundOf();
    g.textures.push_back("BACKSIDE.BMP");
    gnd::Surface filler = g.surfaces[0];
    filler.texture = 2;
    g.surfaces.push_back(filler);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
            if (x == 0 || y == 0 || x == 15 || y == 15 || (x == 8 && y == 8)) {
                gnd::Cell& c = g.cells[size_t(y) * 16 + size_t(x)];
                c.top = 2;
                for (float& h : c.h) h = 30.0f;  // fifty under the ground beside it (up along -y)
            }
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    const std::set<std::pair<int, int>> in = coveredIn(m, g);
    int ring = 0, ground = 0;
    for (const auto& c : in) {
        const bool edge = c.first == 0 || c.second == 0 || c.first == 15 || c.second == 15;
        ring += edge ? 1 : 0, ground += edge ? 0 : 1;
    }
    CHECK(ring == 60);                         // every filler cell of the ring
    CHECK(ground == 1 && in.count({8, 8}));    // and the one the ground closes round; none of the ground's own
    // the land's heights from the real ground's corners (-20), not the filler's 30
    CHECK(std::fabs(outskirts::heightAt(g, o, 1.0f, 8.0f) - -20.0f) < 0.01f);
    CHECK(std::fabs(outskirts::heightAt(g, o, 0.0f, 8.0f) - -20.0f) < 4.0f);
    CHECK(std::fabs(outskirts::heightAt(g, o, 8.5f, 8.5f) - -20.0f) < 0.5f);  // over the closed one: level with it
    // the land's picture never the filler's
    for (const terrain::Batch& b : m.batches) CHECK(b.texture != 2);
    // a map with a ring of filler is none hung in the sky for it
    CHECK(!m.vertices.empty());
    CHECK(outskirts::fillerCell(g, o, 0, 5) && outskirts::fillerCell(g, o, 8, 8) && !outskirts::fillerCell(g, o, 5, 5));
    CHECK(!outskirts::fillerCell(g, o, -1, 5) && !outskirts::fillerCell(g, o, 16, 5));
    // a filler's cell under the map's water is the map's own sea bed (alberta: 6427 cells of BLACK.BMP under its
    // sea) - left as it is, the land beginning past it
    outskirts::Options wet;
    wet.water = true;
    wet.waterLevel = 10.0f;  // the filler's cells at 30 lie twenty under it (up along -y)
    CHECK(!outskirts::fillerCell(g, wet, 0, 5) && !outskirts::fillerCell(g, wet, 8, 8));
    const std::set<std::pair<int, int>> none = coveredIn(outskirts::build(g, atlas, terrain::Sun{}, wet), g);
    CHECK(none.empty());
    wet.waterLevel = 40.0f;  // the water under them: dry
    CHECK(outskirts::fillerCell(g, wet, 0, 5));
}

namespace {

// 60 x 60 of land at -20 with a patch of BLACK.BMP from (20, 20) to (39, 39), `deep` under it, the ground round it
// painted black `rim` cells wide
gnd::Ground pitted(float deep, int rim) {
    gnd::Ground g = groundOf();
    g.width = g.height = 60;
    g.cells.assign(size_t(60 * 60), g.cells[5]);
    g.textures.push_back("BLACK.BMP");
    gnd::Surface filler = g.surfaces[0], black = g.surfaces[0];
    filler.texture = 2;
    black.color = 0xFF000000u;
    g.surfaces.push_back(filler);  // 2
    g.surfaces.push_back(black);   // 3
    for (int y = 0; y < 60; ++y)
        for (int x = 0; x < 60; ++x) {
            gnd::Cell& c = g.cells[size_t(y * 60 + x)];
            const int off = std::max({20 - x, x - 39, 20 - y, y - 39});
            if (off <= 0) {
                c.top = 2;
                for (float& h : c.h) h += deep;
            } else if (off <= rim) {
                c.top = 3;
            }
        }
    return g;
}

// 80 x 80, the filler on [x0, x1] x [y0, y1] and a way of `wide` rows from it to the west edge, black ground round
// them, the makers' frame a cell wide round it all
gnd::Ground chasm(int x0, int x1, int y0, int y1, int wide) {
    gnd::Ground g = pitted(76.0f, 1);
    const gnd::Cell filler = g.cells[size_t(30 * 60 + 30)], black = g.cells[size_t(19 * 60 + 30)], land = g.cells[0];
    g.width = g.height = 80;
    g.cells.assign(size_t(80 * 80), land);
    const auto in = [&](int x, int y) {
        return (x >= x0 && x <= x1 && y >= y0 && y <= y1) || (x < x0 && y >= y0 + 4 && y < y0 + 4 + wide);
    };
    for (int y = 0; y < 80; ++y)
        for (int x = 0; x < 80; ++x) {
            gnd::Cell& c = g.cells[size_t(y * 80 + x)];
            if (in(x, y) || x == 0 || y == 0 || x == 79 || y == 79) c = filler;
            else if (in(x - 1, y) || in(x + 1, y) || in(x, y - 1) || in(x, y + 1)) c = black;
        }
    return g;
}

}  // namespace

// 3.0.27-beta.48 (nif_fild02's chasm on .47: a light patch of land in the middle of it): a pit of the makers' own -
// their filler closed round by the ground, that ground black beside it and well over it - is no hole for the land to
// fill: left as the file has it, black as in the game. The census of the outdoor maps: one such (nif_fild02, 3886
// cells, 98 % black beside it, 76 under the ground round it)
TEST(outskirts_the_makers_own_pits) {
    const outskirts::Options o;
    const gnd::Ground g = pitted(76.0f, 3);
    const std::vector<uint8_t> pits = outskirts::pitsOf(g, o);
    CHECK_EQ(pits.size(), size_t(60 * 60));
    if (pits.size() != size_t(60 * 60)) return;
    size_t cells = 0;
    for (const uint8_t p : pits) cells += p ? 1 : 0;
    CHECK(cells == 400 && pits[size_t(20 * 60 + 20)] && pits[size_t(39 * 60 + 39)]);
    CHECK(outskirts::pitsOf(pitted(76.0f, 0), o).empty());   // the ground beside it lit: a hole in the land
    CHECK(outskirts::pitsOf(pitted(5.0f, 3), o).empty());    // not deep
    CHECK(outskirts::pitsOf(pitted(-40.0f, 3), o).empty());  // a rock's top (tur_dun03)
    gnd::Ground open = g;  // open to the outside through its own filler
    for (int x = 0; x < 20; ++x) open.cells[size_t(30 * 60 + x)] = open.cells[size_t(30 * 60 + 25)];
    CHECK(outskirts::pitsOf(open, o).empty());
    for (int x = 0; x < 20; ++x) open.cells[size_t(30 * 60 + x)].top = -1;  // through cells with no ground
    CHECK(outskirts::pitsOf(open, o).empty());
    outskirts::Options wet;
    wet.water = true;
    wet.waterLevel = 0.0f;  // its cells at 56 under the water: a sea's bed
    CHECK(outskirts::pitsOf(g, wet).empty());

    // the land's rules with it told
    outskirts::Options with;
    with.pits = &pits;
    CHECK(outskirts::fillerCell(g, o, 30, 30) && !outskirts::fillerCell(g, with, 30, 30));
    CHECK(!outskirts::blackRimOf(g, o).empty() && outskirts::blackRimOf(g, with).empty());
    CHECK_EQ(outskirts::fillerCellsOf(g, with)[size_t(30 * 60 + 30)], 0);
    gnd::Ground split = g;
    CHECK(outskirts::splitFiller(split, with).empty() && split.cells[size_t(30 * 60 + 30)].top == 2);
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    CHECK_EQ(coveredIn(outskirts::build(g, atlas, terrain::Sun{}, o), g).size(), size_t(400));
    CHECK(coveredIn(outskirts::build(g, atlas, terrain::Sun{}, with), g).empty());
    // by the map's edge too: no dark filler of a frame
    gnd::Ground low = g;
    low.surfaces[2].color = 0xFF000000u;
    std::vector<uint8_t> all(size_t(60 * 60), 0);
    for (int x = 2; x < 30; ++x) low.cells[size_t(3 * 60 + x)].top = 2, all[size_t(3 * 60 + x)] = 1;
    with.pits = &all;
    CHECK_EQ(outskirts::fillerCellsOf(low, with)[size_t(3 * 60 + 10)], 0);
}

// 3.0.27-beta.48 (nif_fild02's south chasm, 6124 cells deep black in the game and a light floor of land in it on ours:
// it opens to the map's edge by a mouth 21 cells wide and through it into the makers' frame, a cell wide round the map;
// the same: hu_fild01's ravine, ra_fild10's canyon with a river of sand down its middle, yuno_fild04's): a big one open
// by a narrow mouth is their pit too, its way out to the edge with it - not the frame, not their black by the edge
TEST(outskirts_a_chasm_open_by_a_narrow_mouth) {
    const outskirts::Options o;
    const auto countOf = [](const std::vector<uint8_t>& pits) { return std::count(pits.begin(), pits.end(), 1); };
    const gnd::Ground g = chasm(20, 59, 20, 59, 6);
    const std::vector<uint8_t> pits = outskirts::pitsOf(g, o);
    CHECK_EQ(countOf(pits), 40 * 40 + 6 * 20);
    if (pits.size() != size_t(80 * 80)) return;
    CHECK(pits[size_t(30 * 80 + 30)] && pits[size_t(26 * 80 + 10)]);
    CHECK(pits[size_t(26 * 80 + 1)] && pits[size_t(26 * 80 + 0)]);   // out to the edge
    CHECK(!pits[size_t(40 * 80 + 0)] && !pits[size_t(0 * 80 + 40)]);  // the frame
    CHECK(outskirts::pitsOf(chasm(20, 39, 20, 39, 3), o).empty());    // a small one: a hole of the edge's black
    CHECK(outskirts::pitsOf(chasm(1, 40, 1, 50, 0), o).empty());      // their black in the map's corner
    CHECK_EQ(countOf(outskirts::pitsOf(chasm(20, 39, 20, 39, 0), o)), 400);  // closed: any size
    // yuno_fild04's north: the way out's last cell an ordinary picture painted black - theirs too, no border of the
    // map's (a light line of the island's stone over the black, its lids)
    gnd::Ground painted = g;
    painted.cells[size_t(26 * 80)].top = 3;
    painted.cells[size_t(28 * 80)].top = painted.cells[size_t(28 * 80 + 1)].top = 3;  // both rows of the frame
    const std::vector<uint8_t> all = outskirts::pitsOf(painted, o);
    CHECK_EQ(countOf(all), 40 * 40 + 6 * 20);
    outskirts::Options with;
    with.pits = &all;
    CHECK_EQ(outskirts::fillerCellsOf(painted, with)[size_t(26 * 80)], 0);
    CHECK_EQ(outskirts::fillerCellsOf(painted, with)[size_t(40 * 80)], 1);  // the frame's
    CHECK(!nearring::healFiller(painted, with, nullptr) || painted.cells[size_t(26 * 80)].top == 3);
    CHECK(painted.cells[size_t(28 * 80)].top == 3 && painted.cells[size_t(28 * 80 + 1)].top == 3);
    CHECK(painted.cells[size_t(40 * 80)].top != 2);  // the frame's lidded
}

namespace {

// 80 x 80 of lit ground, the filler on [x0, x1] x [y0, y1] and a way of `wide` rows from it to the west edge, its cells
// going down from the ground's own height at their sides, 19 a cell to 76
gnd::Ground gorge(int x0, int x1, int y0, int y1, int wide) {
    gnd::Ground g = chasm(x0, x1, y0, y1, wide);
    const gnd::Cell land = pitted(76.0f, 0).cells[0];
    const float level = land.h[0];
    const auto in = [&](int x, int y) {
        return (x >= x0 && x <= x1 && y >= y0 && y <= y1) || (x < x0 && y >= y0 + 4 && y < y0 + 4 + wide);
    };
    std::vector<int> deep(size_t(81 * 81), 0);  // a corner's cells in from the ground: 4 at the most
    for (int y = 0; y <= 80; ++y)
        for (int x = 0; x <= 80; ++x) {
            int d = 4;
            for (int by = -4; by < 4; ++by)
                for (int bx = -4; bx < 4; ++bx)
                    if (x + bx >= 0 && !in(x + bx, y + by))
                        d = std::min(d, std::max(bx < 0 ? -bx - 1 : bx, by < 0 ? -by - 1 : by));
            deep[size_t(y * 81 + x)] = d;
        }
    for (int y = 0; y < 80; ++y)
        for (int x = 0; x < 80; ++x) {
            gnd::Cell& c = g.cells[size_t(y * 80 + x)];
            const bool frame = x == 0 || y == 0 || x == 79 || y == 79;
            if (!in(x, y) && !frame) c = land;
            if (in(x, y))
                for (int k = 0; k < 4; ++k)
                    c.h[k] = level + 19.0f * float(deep[size_t((y + (k >> 1)) * 81 + x + (k & 1))]);
        }
    return g;
}

}  // namespace

// 3.0.27-beta.50 (F82's pictures from above: yuno_fild07's gorge, 4361 cells of the makers' filler 84 under its cliffs
// and black in the game, lidded since the lids' first day - its sides lit, no wider than two lids' reach): one whose
// sides go on from the ground beside them at its own heights was shaped by the makers' hands - their pit whatever its
// ground's paint; their forgotten filler stands off its ground by a step. The census of the 731 maps: three more of
// kPitShaped cells - that gorge, its west end on ein_fild06 (328 cells, 81 deep) and a pit of yuno_fild04 (192, 43)
TEST(outskirts_a_gorge_in_lit_ground) {
    const outskirts::Options o;
    const auto countOf = [](const std::vector<uint8_t>& pits) { return std::count(pits.begin(), pits.end(), 1); };
    CHECK_EQ(countOf(outskirts::pitsOf(gorge(20, 59, 30, 41, 0), o)), 40 * 12);  // closed round
    const std::vector<uint8_t> open = outskirts::pitsOf(gorge(20, 59, 30, 41, 4), o);
    CHECK_EQ(countOf(open), 40 * 12 + 4 * 20);
    if (open.size() == size_t(80 * 80)) CHECK(open[size_t(35 * 80 + 0)] && !open[size_t(50 * 80 + 0)]);
    CHECK(outskirts::pitsOf(chasm(20, 59, 30, 41, 0), o).size() == size_t(80 * 80));  // stepped, its rim black: as ever
    gnd::Ground stepped = gorge(20, 59, 30, 41, 0);  // the same floor straight down from the lit ground: forgotten
    for (int y = 30; y <= 41; ++y)
        for (int x = 20; x <= 59; ++x)
            for (float& h : stepped.cells[size_t(y * 80 + x)].h) h = stepped.cells[0].h[0] + 76.0f;
    CHECK(outskirts::pitsOf(stepped, o).empty());
    CHECK(outskirts::pitsOf(gorge(20, 28, 30, 38, 0), o).empty());  // a small one: 81 cells
}

// 3.0.27-beta.50 (TestHD 22.12, lhz_fild03's south and hu_fild01's north: the chasm ended by the map's edge in a black
// slab standing free, a hard black strip along its top - the makers' frame, 133 and 70 over its floor, shut its way
// out, as nothing was seen past it): those cells told apart (kPitShut) and laid at the floor's height past them - the
// near ring's lids -, the land's where no ring is drawn. The census: walls on 7 maps' chasms, slots down to the frame
// on 6
TEST(outskirts_a_chasms_way_out_opened) {
    outskirts::Options o;
    const gnd::Ground open = chasm(20, 59, 20, 59, 6);  // its way out: the rows 24 .. 29
    const auto at = [](int x, int y) { return size_t(y * 80 + x); };
    const auto shut = [](const std::vector<uint8_t>& p) {
        return size_t(std::count(p.begin(), p.end(), outskirts::kPitShut));
    };
    const float floor = open.cells[at(10, 26)].h[0], level = open.cells[at(10, 40)].h[0];
    CHECK_EQ(shut(outskirts::pitsOf(open, o)), size_t(0));  // its floor out to the edge as it is
    gnd::Ground g = open;
    for (int y = 24; y < 27; ++y)  // two cells at the ground's level across it; a ridge over them; a slot past one
        for (int k = 0; k < 4; ++k) {
            g.cells[at(1, y)].h[k] = level;
            g.cells[at(0, y)].h[k] = y == 25 ? level - 40.0f : y == 26 ? floor + 60.0f : level;
        }
    for (int y = 27; y < 30; ++y)  // its floor up to the edge gently: 8 a cell
        for (int x = 0; x < 6; ++x)
            for (int k = 0; k < 4; ++k) g.cells[at(x, y)].h[k] = floor - 8.0f * float(6 - x - (k & 1));
    g.cells[at(1, 25)].right = 0, g.cells[at(1, 26)].front = 0;  // its slab's side, in a cliff's picture; and across it
    g.cells[at(3, 25)].right = 0;                                 // the floor's own
    const std::vector<uint8_t> pits = outskirts::pitsOf(g, o);
    CHECK_EQ(shut(pits), size_t(6));
    if (pits.size() != g.cells.size()) return;
    for (int y = 24; y < 30; ++y)
        for (int x = 0; x < 3; ++x) CHECK_EQ(int(pits[at(x, y)]), x < 2 && y < 27 ? int(outskirts::kPitShut) : 1);
    const gnd::Ground was = g;
    std::vector<uint8_t> laid(g.cells.size(), 0);
    CHECK_EQ(outskirts::openWays(g, pits, &laid), size_t(6));
    for (size_t i = 0; i < g.cells.size(); ++i) {
        const float* h = g.cells[i].h;
        const bool way = pits[i] == outskirts::kPitShut;
        CHECK_EQ(int(laid[i]), int(way));
        CHECK(way ? std::count(h, h + 4, floor) == 4 : std::equal(h, h + 4, was.cells[i].h));
        CHECK(way ? g.cells[i].right < 0 && g.cells[i].front < 0 : g.cells[i].right == was.cells[i].right);
    }
    CHECK_EQ(outskirts::openWays(g, {}), size_t(0));  // no pits told

    // the file's own ground with no ring: those cells the land's, in it the floor's height out from the floor; their
    // tops and every wall by them left out with the filler's, the floor's own kept
    o.pits = &pits;
    const std::vector<uint8_t> taken = outskirts::fillerCellsOf(was, o);
    CHECK(taken[at(0, 25)] == 1 && taken[at(1, 25)] == 1 && taken[at(2, 25)] == 0 && taken[at(1, 28)] == 0);
    CHECK(std::fabs(outskirts::heightAt(was, o, 2.0f, 25.0f) - floor) < 0.01f);
    gnd::Ground file = was;
    const std::vector<uint8_t> own = outskirts::splitFiller(file, o);
    const auto split = [&](int32_t s) { return s >= 0 && own[size_t(file.surfaces[size_t(s)].texture)] == 1; };
    CHECK(split(file.cells[at(0, 25)].top) && split(file.cells[at(1, 25)].top) && !split(file.cells[at(2, 25)].top));
    CHECK(split(file.cells[at(1, 25)].right) && split(file.cells[at(1, 26)].front));
    CHECK(!split(file.cells[at(3, 25)].right) && !split(file.cells[at(1, 28)].top));
}

// at a corner of the map two ways out by each other: the corner itself too, by any of the four; corner by corner the
// floor's slope along the edge kept
TEST(outskirts_a_chasms_ways_out_opened_at_a_corner) {
    const auto plane = [](int i, int j) { return 76.0f + 0.5f * float(i) + 0.25f * float(j); };
    for (int turn = 0; turn < 4; ++turn) {
        gnd::Ground g = pitted(76.0f, 0);
        const gnd::Cell filler = g.cells[size_t(30 * 60 + 30)], land = g.cells[0];
        g.width = g.height = 120;
        g.cells.assign(size_t(120 * 120), land);
        const auto at = [&](int x, int y) {
            return size_t((turn & 2 ? 119 - y : y) * 120 + (turn & 1 ? 119 - x : x));
        };
        const auto in = [](int x, int y) { return x < 70 && y < 80; };
        for (int y = 0; y < 80; ++y)
            for (int x = 0; x < 70; ++x) {
                gnd::Cell& c = g.cells[at(x, y)];
                c = filler;
                for (int k = 0; k < 4 && x > 1 && y > 1; ++k)
                    c.h[k ^ turn] = land.h[0] + plane(x + (k & 1), y + (k >> 1));
                for (int k = 0; k < 4 && (x < 2 || y < 2); ++k) c.h[k] = land.h[0];
            }
        const std::vector<uint8_t> pits = outskirts::pitsOf(g, outskirts::Options{});
        CHECK_EQ(std::count(pits.begin(), pits.end(), outskirts::kPitShut), 2 * 80 + 2 * 70 - 4);
        if (pits.size() != g.cells.size()) return;
        CHECK_EQ(outskirts::openWays(g, pits), size_t(2 * 80 + 2 * 70 - 4));
        for (int y = 0; y < 80; ++y)
            for (int x = 0; x < 70; ++x)
                for (int k = 0; k < 4 && in(x, y); ++k) {
                    const float to = land.h[0] + plane(std::max(x + (k & 1), 2), std::max(y + (k >> 1), 2));
                    CHECK(std::fabs(g.cells[at(x, y)].h[k ^ turn] - to) < 0.001f);
                }
    }
}

namespace {

// 80 x 80 of grass at `ground(x)`, a frame of BACKSIDE.BMP a cell wide round it at 0; x0..x1 by y0..y1 of it painted
// black by its surface's colour, at `floor`
template <class Ground>
gnd::Ground paintedBlack(int x0, int x1, int y0, int y1, float floor, Ground ground) {
    gnd::Ground g;
    g.width = g.height = 80;
    g.zoom = 10.0f;
    g.textures = {"grass.bmp", "BACKSIDE.BMP"};
    g.lightmaps.resize(1);
    gnd::Surface s;
    s.texture = 0, s.color = 0xFFFFFFFFu;
    g.surfaces.push_back(s);  // 0: the grass
    s.color = 0xFF000000u;
    g.surfaces.push_back(s);  // 1: the grass painted black
    s.texture = 1, s.color = 0xFFFFFFFFu;
    g.surfaces.push_back(s);  // 2: the frame's
    g.cells.resize(80 * 80);
    for (int y = 0; y < 80; ++y)
        for (int x = 0; x < 80; ++x) {
            gnd::Cell& c = g.cells[size_t(y * 80 + x)];
            const bool frame = x == 0 || y == 0 || x == 79 || y == 79;
            const bool black = !frame && x >= x0 && x <= x1 && y >= y0 && y <= y1;
            for (int k = 0; k < 4; ++k) c.h[k] = frame ? 0.0f : black ? floor : ground(x + (k & 1));
            c.top = frame ? 2 : black ? 1 : 0;
        }
    return g;
}

}  // namespace

// 3.0.27-beta.49 (ein_fild01's two chasms by its north edge and ra_fild11's by its corner from above, painted black by
// their surfaces' colours, no filler: cut straight by a light strip a few cells wide along the edge - the makers' black
// border healed over their mouths): such a chasm's way out to the edge the pits'
TEST(outskirts_a_chasm_painted_black_out_to_the_edge) {
    const outskirts::Options o;
    const auto level = [](int) { return -40.0f; };
    const auto countOf = [](const std::vector<uint8_t>& pits) { return std::count(pits.begin(), pits.end(), 1); };
    const gnd::Ground g = paintedBlack(30, 49, 50, 79, 0.0f, level);  // 40 under the ground, out by the north
    const std::vector<uint8_t> pits = outskirts::pitsOf(g, o);
    CHECK_EQ(countOf(pits), 20 * 6);  // the frame's cells there with it; the chasm itself ground as any
    if (pits.size() != size_t(80 * 80)) return;
    CHECK(pits[size_t(74 * 80 + 40)] && pits[size_t(76 * 80 + 30)] && pits[size_t(79 * 80 + 49)]);
    CHECK(!pits[size_t(79 * 80 + 29)] && !pits[size_t(60 * 80 + 40)]);
    outskirts::Options with;
    with.pits = &pits;
    gnd::Ground healed = g;
    nearring::healFiller(healed, with, nullptr);
    CHECK_EQ(healed.cells[size_t(76 * 80 + 40)].top, 1);  // black to the edge
    CHECK_EQ(healed.cells[size_t(79 * 80 + 10)].top, 0);  // the frame beside it lidded
    CHECK(outskirts::pitsOf(paintedBlack(30, 49, 50, 79, -35.0f, level), o).empty());  // 5 deep: a shade
    CHECK(outskirts::pitsOf(paintedBlack(30, 39, 64, 79, 0.0f, level), o).empty());    // a small one: the edge's black
    CHECK(outskirts::pitsOf(paintedBlack(30, 49, 30, 49, 0.0f, level), o).empty());    // closed round: no way out
    // in the map's corner (ra_fild11's north-west): the corner of the border with it
    const std::vector<uint8_t> corner = outskirts::pitsOf(paintedBlack(0, 29, 50, 79, 0.0f, level), o);
    CHECK(corner.size() == size_t(80 * 80) && corner[size_t(78 * 80 + 1)] && corner[size_t(79 * 80 + 0)]);
    gnd::Ground same = g;
    CHECK(outskirts::outsideOf(same, with).empty());  // no outside of the map's
    // by the feet of the mountains, open by most of its round (ra_fild02's whole west and north, 40 cells wide): one
    // with its southern neighbour's black filler cell to cell - a chasm too
    gnd::Ground foot = paintedBlack(0, 39, 0, 79, 0.0f, [](int x) { return -3.0f * float(std::max(0, x - 40)); });
    CHECK_EQ(countOf(outskirts::pitsOf(foot, o)), (68 + 34 + 34) * 6 + 2 * 36);
    CHECK(outskirts::outsideOf(foot, o).empty() && foot.surfaces.size() == size_t(3));
}

// 3.0.27-beta.49 (ve_fild03's north from above: a black half circle on a mountain's top, cut off in a straight line
// where the land begins): one open to the edge by most of its round and no deeper than the ground beside it is the
// map's outside - its makers' black, with its fade into the ground, taken off it: its own picture, its own heights
TEST(outskirts_a_black_plain_round_the_map_loses_its_paint) {
    outskirts::Options o;
    const auto level = [](int) { return 0.0f; };
    gnd::Ground g = paintedBlack(0, 39, 0, 79, 0.0f, level);
    const auto black = [](int x, int y) { return x < 40 || (x < 42 && y >= 60 && y < 70); };  // with a step in it
    for (int k = 0; k < 3; ++k) {  // the fade: a quarter, a half and three quarters of the light
        gnd::Surface s = g.surfaces[0];
        s.color = 0xFF000000u | uint32_t(0x3F + 0x40 * k) * 0x010101u;
        g.surfaces.push_back(s);
    }
    size_t painted = 0;
    for (int y = 1; y < 79; ++y)
        for (int x = 1; x < 48; ++x) {
            int far = 4;  // the steps from the black, the corners' among them, as the makers' brush laid it
            for (int d = 0; d < 4 && far == 4; ++d)
                for (int k = 0; k < (2 * d + 1) * (2 * d + 1); ++k)
                    if (black(x + k % (2 * d + 1) - d, y + k / (2 * d + 1) - d)) far = d;
            if (far < 4) g.cells[size_t(y * 80 + x)].top = far ? 2 + far : 1, ++painted;
        }
    for (int y = 20; y < 30; ++y) g.cells[size_t(y * 80 + 60)].top = 4;  // a shade of the ground's own
    for (int y = 10; y < 15; ++y) {  // a level run in the fade: a half, a half, a half, three quarters
        g.cells[size_t(y * 80 + 42)].top = g.cells[size_t(y * 80 + 43)].top = 4;
        g.cells[size_t(y * 80 + 44)].top = 5;
        painted += 2;
    }
    gnd::Surface shade = g.surfaces[0];
    shade.color = 0xFFDFDFDFu;
    g.surfaces.push_back(shade);
    for (int y = 30; y < 35; ++y) {  // no fade there: the lit ground, a shaded line of it first, to the black
        g.cells[size_t(y * 80 + 40)].top = 6;
        g.cells[size_t(y * 80 + 41)].top = g.cells[size_t(y * 80 + 42)].top = 0;
        painted -= 3;
    }
    CHECK(outskirts::pitsOf(g, o).empty());
    const size_t surfaces = g.surfaces.size();
    const gnd::Ground was = g;
    const std::vector<int32_t> lit = outskirts::outsideOf(g, o);
    CHECK_EQ(lit.size(), size_t(80 * 80));
    if (lit.size() != size_t(80 * 80)) return;
    CHECK_EQ(size_t(std::count_if(lit.begin(), lit.end(), [](int32_t s) { return s >= 0; })), painted);
    CHECK(lit[size_t(40 * 80 + 1)] >= int32_t(surfaces) && lit[size_t(40 * 80 + 42)] >= int32_t(surfaces));
    CHECK(lit[size_t(40 * 80 + 43)] < 0 && lit[size_t(25 * 80 + 60)] < 0 && lit[size_t(40 * 80)] < 0);
    CHECK(lit[size_t(12 * 80 + 43)] >= 0 && lit[size_t(12 * 80 + 44)] >= 0 && lit[size_t(32 * 80 + 40)] < 0);
    CHECK(g.cells[size_t(40 * 80 + 20)].top == 1 && g.textures.size() == was.textures.size());  // the file's as it is
    if (lit[size_t(40 * 80 + 20)] < 0) return;
    const gnd::Surface& off = g.surfaces[size_t(lit[size_t(40 * 80 + 20)])];
    CHECK(off.color == 0xFFFFFFFFu && off.texture == 0);

    o.outside = &lit;  // the lids: those cells first, whatever their way from the ground
    const std::vector<uint8_t> told = outskirts::fillerCellsOf(g, o);  // its colour none for the corners by it
    CHECK(told[size_t(40 * 80 + 20)] == 1 && told[size_t(40 * 80 + 42)] == 1 && told[size_t(40 * 80 + 43)] == 0);
    gnd::Ground healed = g;
    std::vector<uint8_t> mask;
    nearring::healFiller(healed, o, &mask);
    CHECK_EQ(healed.cells[size_t(40 * 80 + 3)].top, lit[size_t(40 * 80 + 3)]);
    CHECK(healed.cells[size_t(40 * 80 + 3)].h[0] == 0.0f && mask[size_t(40 * 80 + 3)] && mask[size_t(40 * 80 + 41)]);
    CHECK(!mask[size_t(40 * 80 + 43)]);
    CHECK_EQ(healed.cells[size_t(40 * 80)].top, lit[size_t(40 * 80 + 1)]);  // the frame lidded with it

    // over the ground round it (mora's rocks), under the water (a sea's bed): as the makers have them
    gnd::Ground rocks = paintedBlack(0, 39, 0, 79, -100.0f, level), sea = paintedBlack(0, 39, 0, 79, 0.0f, level);
    outskirts::Options wet, dry;
    wet.water = true, wet.waterLevel = -20.0f;
    CHECK(outskirts::outsideOf(rocks, dry).empty() && rocks.surfaces.size() == size_t(3));
    CHECK(outskirts::outsideOf(sea, wet).empty());
}

// 3.0.27-beta.48 (the canyon by Juno from above: one chasm of the makers' over four maps - the black parts of
// yuno_fild03|04|05|06 meet cell to cell -, yuno_fild04's alone taken for one: the rest open to the map's edge by half
// their sides or in lit land, lidded 24 cells in and past them a light patch of land closed round in the black;
// ra_fild07's west the same by ra_fild03's): a deep patch the lids don't close is their chasm whatever the paint beside
// it and however wide its mouth, the corner of their frame between two ways out with it - not the frame's own run of
// four cells at the most with ground behind (yuno_fild05's south: three)
TEST(outskirts_a_chasm_the_lids_dont_close) {
    const outskirts::Options o;
    // 120 x 120 of lit land, the filler `deep` under it in the south-west corner on [0, x1] x [0, y1] and three rows
    // deep all along the south edge
    const auto corner = [](int x1, int y1, float deep) {
        gnd::Ground g = pitted(deep, 0);
        const gnd::Cell filler = g.cells[size_t(30 * 60 + 30)], land = g.cells[0];
        g.width = g.height = 120;
        g.cells.assign(size_t(120 * 120), land);
        for (int y = 0; y < 120; ++y)
            for (int x = 0; x < 120; ++x)
                if ((x <= x1 && y <= y1) || y < 3) g.cells[size_t(y * 120 + x)] = filler;
        return g;
    };
    const std::vector<uint8_t> pits = outskirts::pitsOf(corner(69, 79, 76.0f), o);
    CHECK_EQ(std::count(pits.begin(), pits.end(), 1), 70 * 80);
    if (pits.size() != size_t(120 * 120)) return;
    CHECK(pits[size_t(79 * 120 + 69)] && pits[size_t(40 * 120)] && pits[size_t(30)]);
    CHECK(pits[0] && pits[size_t(1 * 120 + 1)]);  // the frame's corner between the two ways out
    CHECK(!pits[size_t(2 * 120 + 70)] && !pits[size_t(1 * 120 + 90)] && !pits[size_t(119)]);  // the frame's own
    CHECK(outskirts::pitsOf(corner(39, 49, 76.0f), o).empty());   // the lids close it but for a few cells
    CHECK(outskirts::pitsOf(corner(69, 79, 5.0f), o).empty());    // not deep
    CHECK(outskirts::pitsOf(corner(69, 79, -40.0f), o).empty());  // over the ground
}

// 3.0.27-beta.48 (ra_fild10's north, 125 cells of black cut off in a straight line at the map's edge, sand past it):
// the land past a chasm's mouth begins in its black and goes over to its own colour within kPitFade cells; the land by
// the ground's edge beside the mouth in that ground's colour as ever
TEST(outskirts_the_land_past_a_chasms_mouth) {
    const gnd::Ground g = chasm(20, 59, 20, 59, 30);  // its way out: the rows 24 .. 53
    outskirts::Options o;
    o.relief = false;
    const std::vector<uint8_t> pits = outskirts::pitsOf(g, o);
    CHECK(!pits.empty() && pits[size_t(40 * 80)]);
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    o.pits = &pits;
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    const auto at = [&](int x, int y) {  // the land's light at a corner, -1 none of it there
        for (const terrain::Vertex& v : m.vertices)
            if (!terrain::isWall(v) && std::lround(v.pos[0] / g.zoom + 40.0f) == x &&
                std::lround(v.pos[2] / g.zoom + 40.0f) == y)
                return int(v.color & 0xFFu);
        return -1;
    };
    const int land = at(-40, 40);
    CHECK(land > 60);
    CHECK_EQ(at(0, 40), 0);
    int before = 0;
    for (int off = 1; off <= outskirts::kPitFade; ++off) {
        const int now = at(-off, 40);
        CHECK(now >= before && now - before <= land / 4);
        before = now;
    }
    CHECK(before >= land * 9 / 10);
    CHECK(at(-2, 40) < land / 4);
    for (int y = 60; y < 78; y += 4) CHECK(at(1, y) >= land * 9 / 10);  // the ground's edge beside it, a frame in
}

// 3.0.27-beta.48 (tur_dun01, the turtles' island, under the open sky at last: its makers' frame two cells round it, the
// dry one 43 over the sea and a bank of its picture down to the bed 65 under - its ground's edge that bank's top, so no
// sea past it, the land there a pit 56 under the water with a ridge out of it all round the map): the bank the filler's
// too, the bed past it the ground's edge
TEST(outskirts_the_fillers_bank_down_into_the_sea) {
    gnd::Ground g = groundOf();
    g.textures.push_back("tex\\BACKSIDE.BMP");
    gnd::Surface black = g.surfaces[0];
    black.texture = 2;
    g.surfaces.push_back(black);
    const int32_t filler = int32_t(g.surfaces.size()) - 1;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            gnd::Cell& c = g.cells[size_t(y * 16 + x)];
            c.front = c.right = -1;
            if (std::min({x, y, 15 - x, 15 - y}) < 5) c.top = filler;  // the bed of its picture too
            for (int k = 0; k < 4; ++k) {
                const int cx = x + (k & 1), cy = y + (k >> 1);
                c.h[k] = std::min({cx, cy, 16 - cx, 16 - cy}) < 2 ? -108.0f : 0.0f;
            }
        }
    outskirts::Options o;
    o.ring = 64;
    o.water = true;
    o.waterLevel = -65.0f;
    CHECK(outskirts::fillerCell(g, o, 0, 7) && outskirts::fillerCell(g, o, 1, 7));
    CHECK(outskirts::fillerCell(g, o, 14, 7));
    CHECK(outskirts::fillerCell(g, o, 7, 1));
    CHECK(outskirts::fillerCell(g, o, 7, 14));
    CHECK(outskirts::fillerCell(g, o, 1, 1) && outskirts::fillerCell(g, o, 14, 14));
    CHECK(!outskirts::fillerCell(g, o, 2, 7) && !outskirts::fillerCell(g, o, 4, 4));
    CHECK(!outskirts::seaFrame(g, o).empty());
    for (const float off : {-1.0f, -2.0f, -4.0f, -8.0f, -20.0f, -40.0f}) {
        CHECK_EQ(outskirts::heightAt(g, o, off, 7.0f), 0.0f);  // the bed as deep as it is by its edge
        CHECK_EQ(outskirts::heightAt(g, o, 7.0f, 16.0f - off), 0.0f);
    }
    // the ring's own lids there tell the land the water's surface (nearring::ringHeightAt): no ridge up to it
    o.covered = [](int x, int y) {
        return x >= 0 && y >= 0 && x < 16 && y < 16 && std::min({x, y, 15 - x, 15 - y}) < 2;
    };
    o.ringHeight = [](int, int) { return -65.0f; };
    o.ringBed = [](int, int) { return 0.0f; };  // (3.0.27-beta.58: and its bed, nearring::ringBedAt)
    for (const float off : {-1.0f, -2.0f, -4.0f, -8.0f}) CHECK_EQ(outskirts::heightAt(g, o, off, 7.0f), 0.0f);
    // a bank of it that comes down to no dry one of it is the ground's (a shore painted in it, a rock in the sea)
    gnd::Ground shore = g;
    shore.cells[size_t(3 * 16 + 8)].h[0] = shore.cells[size_t(3 * 16 + 8)].h[2] = -100.0f;
    CHECK(!outskirts::fillerCell(shore, o, 8, 3));
    for (int y = 0; y < 16; ++y) shore.cells[size_t(y * 16)].top = 0;
    CHECK(!outskirts::fillerCell(shore, o, 1, 7) && outskirts::fillerCell(shore, o, 14, 7));
}

// 3.0.20-beta.48: the filler's cells the land takes get textures of their own - each filler's picture again at the
// list's end, their tops' surfaces copied - so that the renderer can leave their batches out of the 3D view's draws
// (the land lies there) and still draw them in the top view; a wet one keeps the map's own
TEST(outskirts_the_fillers_dry_cells_get_a_texture_of_their_own) {
    gnd::Ground g = groundOf();
    g.textures.push_back("BLACK.BMP");
    gnd::Surface filler = g.surfaces[0];
    filler.texture = 2;
    g.surfaces.push_back(filler);
    g.cells[0].top = 2;                    // dry: at -30 (the west column)
    g.cells[1].top = 2;                    // dry
    g.cells[2 * 16 + 5].top = 2;           // under the water
    for (float& h : g.cells[2 * 16 + 5].h) h = 30.0f;
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 10.0f;
    const size_t surfaces = g.surfaces.size();
    const std::vector<uint8_t> own = outskirts::splitFiller(g, o);
    CHECK(own == (std::vector<uint8_t>{0, 0, 0, 1}));
    CHECK(g.textures.size() == 4 && g.textures[3] == "BLACK.BMP");
    CHECK(g.surfaces.size() == surfaces + 1);  // one copy of the filler's surface for the two cells that shared it
    CHECK(g.cells[0].top == g.cells[1].top && g.cells[0].top >= int32_t(surfaces));
    CHECK(g.surfaces[size_t(g.cells[0].top)].texture == 3);
    CHECK(g.cells[2 * 16 + 5].top == 2 && g.surfaces[2].texture == 2);  // the wet one the map's own
    CHECK(outskirts::fillerCell(g, o, 0, 0) && !outskirts::fillerCell(g, o, 5, 2));  // told the same after it
    // none to take: nothing appended
    gnd::Ground plain = groundOf();
    CHECK(outskirts::splitFiller(plain, o).empty() && plain.textures.size() == 2);
}

// 3.0.27-beta.49 (nameless_n on TestHD 22.12, a map with no neighbours, from the air: a thin black line over the sea
// all round it - its frame's walls, BACKSIDE.BMP from the bed up to 10 over the water; 672 of them, odin_tem03 792,
// spl_fild01-03, mid_camp): the filler's own walls between a cell the land takes and any other left out with its top
TEST(outskirts_the_fillers_walls_go_with_its_tops) {
    gnd::Ground g = groundOf();
    const int w = g.width;
    g.textures.push_back("BACKSIDE.BMP");
    gnd::Surface filler = g.surfaces[0];
    filler.texture = 2;
    g.surfaces.push_back(filler);
    const int32_t black = int32_t(g.surfaces.size() - 1);
    const auto at = [&](int x, int y) -> gnd::Cell& { return g.cells[size_t(y) * size_t(w) + size_t(x)]; };
    at(0, 5).top = black;                             // a cell of the frame, dry
    at(0, 5).right = black, at(0, 5).front = black;   // its walls to the ground beside it and north of it
    at(0, 4).front = black;                           // the ground's south of it, up to it
    at(1, 5).front = 0;                               // a cliff's picture: the ground's
    at(6, 6).right = black;                           // a black wall between two cells of the ground: the makers' own
    at(9, 9).top = black, at(9, 9).right = black;     // a pit of the makers' own
    at(10, 9).top = black, at(10, 9).right = black;   // and a frame's cell beside it
    std::vector<uint8_t> pits(g.cells.size(), 0);
    pits[size_t(9 * w + 9)] = 1;
    outskirts::Options o;
    o.pits = &pits;
    const std::vector<uint8_t> own = outskirts::splitFiller(g, o);
    CHECK(own == (std::vector<uint8_t>{0, 0, 0, 1}));
    const auto split = [&](int32_t s) { return s >= 0 && own[size_t(g.surfaces[size_t(s)].texture)] == 1; };
    CHECK(split(at(0, 5).top) && split(at(0, 5).right) && split(at(0, 5).front) && split(at(0, 4).front));
    CHECK(!split(at(1, 5).front) && !split(at(6, 6).right));
    CHECK(!split(at(9, 9).top) && !split(at(9, 9).right));    // the pit's side to the frame: the pit's own
    CHECK(split(at(10, 9).top) && split(at(10, 9).right));
}


// 3.0.27-beta.23 (cmd_fild08 on TestHD 17.12: a soft black line along its south band - its row 9, nine cells in, in
// the ground's own picture blackened by its colour, past kBlackEdge): the cells whose colours the game's draws don't
// teach - the filler, the black border, and the black cells reached from the filler through black cells within
// kBlackRimSteps; a black cell apart from them, or further on, as it is
TEST(outskirts_the_black_rim_along_the_filler) {
    gnd::Ground g = groundOf();
    g.width = g.height = 50;
    g.cells.assign(size_t(50 * 50), g.cells[5]);  // all the land: a.bmp at -20, its colour white
    g.textures.push_back("BACKSIDE.BMP");
    gnd::Surface filler = g.surfaces[0], black = g.surfaces[0];
    filler.texture = 2;
    black.color = 0xFF000000u;  // the land's own picture blackened
    g.surfaces.push_back(filler);
    g.surfaces.push_back(black);
    const auto put = [&g](int x, int y, int16_t top) { g.cells[size_t(y * 50 + x)].top = top; };
    for (int x = 0; x < 50; ++x) {
        for (int y = 0; y < 9; ++y) put(x, y, 2);  // the filler along the south edge
        put(x, 9, 3);                              // the makers' black row by it
    }
    for (int y = 10; y <= 30; ++y) put(25, y, 3);  // a black line on from it, north
    put(40, 30, 3);                                // a black cell apart
    put(3, 30, 3);                                 // one by the west edge: the black border
    const std::vector<uint8_t> f = outskirts::fillerCellsOf(g, outskirts::Options{});
    CHECK_EQ(f.size(), size_t(50 * 50));
    if (f.size() != size_t(50 * 50)) return;
    const auto at = [&f](int x, int y) { return f[size_t(y * 50 + x)] != 0; };
    CHECK(at(10, 0) && at(30, 8));                // the filler
    CHECK(at(10, 9) && at(30, 9) && at(0, 9));    // its black row
    CHECK(at(25, 10) && at(25, 12));              // the black reached through black: 4 steps from the filler
    CHECK(!at(25, 13) && !at(25, 30));            // further on: as it is
    CHECK(!at(40, 30));                           // black apart from the filler
    CHECK(at(3, 30));                             // the black border (blackEdgeCell)
    CHECK(!at(10, 10) && !at(24, 12));            // the land
    // wet filler (under the map's water) none: nothing reached from it
    outskirts::Options wet;
    wet.water = true;
    wet.waterLevel = -30.0f;  // the filler at -20 under it (up along -y)
    const std::vector<uint8_t> w = outskirts::fillerCellsOf(g, wet);
    CHECK(w.size() == f.size() && !w[size_t(0 * 50 + 10)] && !w[size_t(9 * 50 + 10)]);
    // 3.0.27-beta.47: but the makers' frame of it the ring lids (nearring::wetFrameOf) - no one's colours either
    std::vector<uint8_t> frame(size_t(50 * 50), 0);
    for (int y = 0; y < 9; ++y)
        for (int x = 0; x < 20; ++x) frame[size_t(y * 50 + x)] = 1;
    const std::vector<uint8_t> lidded = outskirts::fillerCellsOf(g, wet, &frame);
    CHECK(lidded[size_t(0 * 50 + 10)] == 1 && lidded[size_t(8 * 50 + 19)] == 1);
    CHECK(lidded[size_t(9 * 50 + 10)] == 1 && lidded[size_t(9 * 50 + 23)] == 1);  // the black row over it too
    CHECK(!lidded[size_t(9 * 50 + 24)] && !lidded[size_t(0 * 50 + 30)]);
}

// 3.0.27-beta.43 (TestHD 22.12 from Payon's south bridge: pay_fild01's cliff by the seam a dark wall, a black band on
// its grass - the ring takes our nearest edge corner's colour, and Payon's row 0 is BLACK.BMP under its river painted
// #000000; the census: 395 such cells on 15 maps, 213 in the edge rows): the filler under the water painted black by
// the map's edge teaches no colour either; one in its own light, or deeper in, as it is
TEST(outskirts_the_black_filler_under_the_water) {
    gnd::Ground g = groundOf();
    g.width = g.height = 50;
    g.cells.assign(size_t(50 * 50), g.cells[5]);  // all the bed: a.bmp at -20, under the water at -30
    g.textures.push_back("BLACK.BMP");
    gnd::Surface lit = g.surfaces[0];
    lit.texture = 2;
    gnd::Surface black = lit;
    black.color = 0xFF000000u;
    g.surfaces.push_back(lit);    // 2: the filler in its own light
    g.surfaces.push_back(black);  // 3: painted black
    const auto put = [&g](int x, int y, int16_t top) { g.cells[size_t(y * 50 + x)].top = top; };
    for (int x = 0; x < 50; ++x) put(x, 0, 3), put(x, 49, 2);
    put(20, 20, 3);
    outskirts::Options wet;
    wet.water = true;
    wet.waterLevel = -30.0f;
    const std::vector<uint8_t> f = outskirts::fillerCellsOf(g, wet);
    CHECK_EQ(f.size(), size_t(50 * 50));
    if (f.size() != size_t(50 * 50)) return;
    CHECK(f[10] && f[49]);                 // the black row by the edge
    CHECK(!f[size_t(1 * 50 + 10)]);        // the bed beside it
    CHECK(!f[size_t(49 * 50 + 10)]);       // the filler lit as the land
    CHECK(!f[size_t(20 * 50 + 20)]);       // black deep inside
}

// 3.0.27-beta.44 (TestHD 22.12, moc_fild17's west: a dark band along the seam; gef_fild10's the same): the makers'
// border isn't always black - #323232 on gef_fild10 and pay_fild10, #202020 on izlu2dun, #0A0A0A on gef_fild04, a cell
// wide all along an edge (the census of 83 maps: 19 such lines on 9 of them, each 3/4 of its line or more with the
// black and the filler in it; the shades painted on the land by an edge: 37 % of a line at the most). A line of the
// edge's cells dark (kDarkMost at the most) under half the land's straight in from it - the border, its dark cells
// teach no colour; a patch by the edge, a line deeper in, a map dark all over - as they are
TEST(outskirts_a_dark_line_along_the_edge_is_the_makers_border) {
    gnd::Ground g = groundOf();
    g.width = g.height = 50;
    g.cells.assign(size_t(50 * 50), g.cells[5]);  // all the land: a.bmp, its colour white
    gnd::Surface grey = g.surfaces[0], shade = g.surfaces[0];
    grey.color = 0xFF323232u;
    shade.color = 0xFF1F1F1Fu;
    g.surfaces.push_back(grey);   // 2
    g.surfaces.push_back(shade);  // 3
    const auto put = [&g](int x, int y, int16_t top) { g.cells[size_t(y * 50 + x)].top = top; };
    for (int y = 0; y < 50; ++y) put(1, y, 2);     // gef_fild10's west: its second column
    for (int y = 10; y < 25; ++y) put(47, y, 3);   // a cliff's shade by the east edge: 15 of the 38 between the ends
    for (int x = 8; x < 42; ++x) put(x, 9, 2);     // a line nine rows in
    const std::vector<uint8_t> f = outskirts::fillerCellsOf(g, outskirts::Options{});
    CHECK_EQ(f.size(), size_t(50 * 50));
    if (f.size() != size_t(50 * 50)) return;
    const auto at = [&f](int x, int y) { return f[size_t(y * 50 + x)] != 0; };
    CHECK(at(1, 25) && at(1, 6) && at(1, 0) && at(1, 49));  // the line, to its ends
    CHECK(!at(0, 25) && !at(2, 25));                        // the land each side of it
    CHECK(!at(47, 15));                                     // the shade
    CHECK(!at(20, 9));                                      // deeper in
    // three quarters of a line with the black among it: the rest of it too (moc_fild18's west: 168 black, 8 #202020)
    gnd::Ground mixed = g;
    mixed.cells.assign(size_t(50 * 50), g.cells[size_t(25 * 50 + 25)]);
    gnd::Surface black = g.surfaces[0];
    black.color = 0xFF000000u;
    mixed.surfaces.push_back(black);  // 4
    for (int y = 0; y < 50; ++y) mixed.cells[size_t(y * 50 + 1)].top = y % 10 == 5 ? 2 : 4;
    const std::vector<uint8_t> m = outskirts::fillerCellsOf(mixed, outskirts::Options{});
    CHECK(m.size() == size_t(50 * 50) && m[size_t(24 * 50 + 1)] && m[size_t(25 * 50 + 1)]);
    // 3.0.27-beta.61 (einbroch's north-east: a dark line over the hills along ein_fild05's edges, on that map itself
    // too - its row and its column 1 in #5F5F5F, the land in from them #BEBEBE to white): at half the land's light at
    // the most, whatever its own - to the corner the two meet in; a shade over 57 % of a line (gef_fild04's east) not
    gnd::Ground rim = g;
    rim.cells.assign(size_t(50 * 50), g.cells[size_t(25 * 50 + 25)]);
    gnd::Surface half = g.surfaces[0], dull = g.surfaces[0];
    half.color = 0xFF5F5F5Fu;
    dull.color = 0xFFBEBEBEu;
    rim.surfaces.push_back(half);  // 4
    rim.surfaces.push_back(dull);  // 5
    for (int y = 10; y < 25; ++y)
        for (int x = 2; x < 12; ++x) rim.cells[size_t(y * 50 + x)].top = 5;
    for (int k = 1; k < 50; ++k) rim.cells[size_t(k * 50 + 1)].top = rim.cells[size_t(50 + k)].top = 4;
    for (int y = 8; y < 30; ++y) rim.cells[size_t(y * 50 + 47)].top = 4;  // 22 of 38
    const std::vector<uint8_t> r = outskirts::fillerCellsOf(rim, outskirts::Options{});
    CHECK_EQ(r.size(), size_t(50 * 50));
    if (r.size() != size_t(50 * 50)) return;
    for (int k = 1; k < 50; ++k) CHECK(r[size_t(k * 50 + 1)] && r[size_t(50 + k)]);
    CHECK(!r[size_t(15 * 50 + 2)] && !r[size_t(30 * 50 + 2)] && !r[size_t(2 * 50 + 30)]);  // the land in from it
    CHECK(!r[size_t(20 * 50 + 47)]);
    // its cells the makers' own ground dimmed (kDimmed); those of a line as dark as kDarkMost their border (1), the
    // lighter ones in it dimmed; where two such meet the border
    std::vector<uint8_t> b = outskirts::makersBorderOf(rim);
    CHECK(b[size_t(20 * 50 + 1)] == outskirts::kDimmed && b[size_t(50 + 1)] == outskirts::kDimmed);
    CHECK(b[size_t(50 + 30)] == outskirts::kDimmed && !b[size_t(20 * 50 + 47)]);
    for (int y = 1; y < 50; ++y) rim.cells[size_t(y * 50 + 1)].top = y % 5 == 4 ? 4 : 2;
    b = outskirts::makersBorderOf(rim);
    CHECK(b[size_t(20 * 50 + 1)] == 1 && b[size_t(24 * 50 + 1)] == outskirts::kDimmed);
    CHECK(b[size_t(50 + 1)] == 1 && b[size_t(50 + 30)] == outskirts::kDimmed);
    // a line of the lighter ones, under half the land's too: its darker cells dimmed as well; the border wins whichever
    // of the two comes first
    for (int y = 10; y < 25; ++y)
        for (int x = 2; x < 12; ++x) rim.cells[size_t(y * 50 + x)].top = g.cells[size_t(25 * 50 + 25)].top;
    for (int k = 1; k < 50; ++k) {
        rim.cells[size_t(k * 50 + 1)].top = k % 5 == 4 ? 2 : 4;
        rim.cells[size_t(50 + k)].top = 2;
    }
    b = outskirts::makersBorderOf(rim);
    CHECK(b[size_t(20 * 50 + 1)] == outskirts::kDimmed && b[size_t(24 * 50 + 1)] == outskirts::kDimmed);
    CHECK(b[size_t(50 + 1)] == 1 && b[size_t(50 + 30)] == 1);
    // a black line's cell as light as the land in from it: that land's own dark, no border's
    for (int y = 0; y < 50; ++y) mixed.cells[size_t(y * 50 + 1)].top = y == 25 ? 2 : 4;
    mixed.surfaces.push_back(half);  // 5
    for (int x = 6; x < 10; ++x) mixed.cells[size_t(25 * 50 + x)].top = 5;
    b = outskirts::makersBorderOf(mixed);
    CHECK(b[size_t(24 * 50 + 1)] == 1 && !b[size_t(25 * 50 + 1)]);
    // a map dark all over: its own light, no border
    gnd::Ground dark = g;
    for (gnd::Cell& c : dark.cells) c.top = 2;
    const std::vector<uint8_t> d = outskirts::fillerCellsOf(dark, outskirts::Options{});
    for (const uint8_t v : d) CHECK_EQ(int(v), 0);
}

// 3.0.27-beta.44 (moc_fild17: its row 1 BACKSIDE.BMP under the water in #202020, the black one of its ground's picture
// beside it read that): a filler's picture under the water by the edge as dark as the border teaches no colour, and
// where the map has no ground at all none does either (kNoGround, not the makers' filler) - the corners beside it read
// the land's nearest, not the map's mean
TEST(outskirts_a_dark_wet_filler_and_no_ground_teach_nothing) {
    gnd::Ground g = groundOf();
    g.width = g.height = 50;
    g.cells.assign(size_t(50 * 50), g.cells[5]);  // the land: a.bmp at -20, over the water at 25
    g.textures.push_back("BACKSIDE.BMP");
    gnd::Surface dim = g.surfaces[0];
    dim.texture = 2;
    dim.color = 0xFF202020u;
    g.surfaces.push_back(dim);  // 2
    for (int y = 0; y < 50; ++y) {
        g.cells[size_t(y * 50 + 0)].top = -1;
        gnd::Cell& c = g.cells[size_t(y * 50 + 1)];
        c.top = 2;
        for (float& h : c.h) h = 50.0f;  // under it
    }
    gnd::Cell& deep = g.cells[size_t(25 * 50 + 25)];
    deep.top = 2;
    for (float& h : deep.h) h = 50.0f;
    outskirts::Options wet;
    wet.water = true;
    wet.waterLevel = 25.0f;
    const std::vector<uint8_t> f = outskirts::fillerCellsOf(g, wet);
    CHECK_EQ(f.size(), size_t(50 * 50));
    if (f.size() != size_t(50 * 50)) return;
    CHECK_EQ(int(f[size_t(20 * 50 + 1)]), 1);
    CHECK_EQ(int(f[size_t(20 * 50 + 0)]), int(outskirts::kNoGround));
    CHECK(!f[size_t(20 * 50 + 2)] && !f[size_t(25 * 50 + 25)]);  // the land; the same filler deep in the map
}

// 3.0.27-beta.47: what has no ground inside a map told by what is drawn there - open to the outside the land lies in
// it (kNoGround), closed round by the ground nothing does (kHole: the corners by it stay the game's black); through
// the makers' filler too, as the land goes
TEST(outskirts_a_hole_the_ground_closes_round_apart) {
    gnd::Ground g = groundOf();
    g.width = g.height = 50;
    g.cells.assign(size_t(50 * 50), g.cells[5]);  // the land: a.bmp at -20
    g.textures.push_back("BLACK.BMP");
    gnd::Surface filler = g.surfaces[0];
    filler.texture = 2;
    g.surfaces.push_back(filler);  // 2
    const auto cell = [&g](int x, int y) -> gnd::Cell& { return g.cells[size_t(y * 50 + x)]; };
    cell(20, 20).top = cell(21, 20).top = -1;  // the ground round it
    for (int x = 0; x < 6; ++x) cell(x, 30).top = -1;  // open to the west edge
    cell(6, 30).top = 2;   // the filler goes on from there
    cell(7, 30).top = -1;  // and past it none again
    const std::vector<uint8_t> f = outskirts::fillerCellsOf(g, outskirts::Options{});
    CHECK_EQ(f.size(), size_t(50 * 50));
    if (f.size() != size_t(50 * 50)) return;
    CHECK_EQ(int(f[size_t(20 * 50 + 20)]), int(outskirts::kHole));
    CHECK_EQ(int(f[size_t(20 * 50 + 21)]), int(outskirts::kHole));
    CHECK_EQ(int(f[size_t(30 * 50 + 3)]), int(outskirts::kNoGround));
    CHECK_EQ(int(f[size_t(30 * 50 + 6)]), 1);
    CHECK_EQ(int(f[size_t(30 * 50 + 7)]), int(outskirts::kNoGround));
    CHECK_EQ(int(f[size_t(20 * 50 + 22)]), 0);
}

// 3.0.24-beta.61 (the near ring): the land left out where a neighbouring map lies (Options::covered, the cells round the
// map in its own grid) - its chunks there gone, the others as they were
TEST(outskirts_left_out_where_a_neighbour_lies) {
    const gnd::Ground g = groundOf();
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options all;
    const terrain::Mesh whole = outskirts::build(g, atlas, terrain::Sun{}, all);
    outskirts::Options east = all;
    east.covered = [&g](int x, int) { return x >= g.width; };  // a neighbour all along the east
    const terrain::Mesh part = outskirts::build(g, atlas, terrain::Sun{}, east);
    CHECK(!part.chunks.empty() && part.chunks.size() < whole.chunks.size());
    for (const terrain::Chunk& c : part.chunks) CHECK(c.lo[0] < float(g.width) * 0.5f * g.zoom);  // none east of it
}

// 3.0.24-beta.62: the land left out cell by cell where a neighbour lies - a chunk (32 cells) whose middle is free was
// drawn whole over a neighbour's ground under part of it, one whose middle lay on it left a hole beside it
TEST(outskirts_left_out_cell_by_cell) {
    const gnd::Ground g = groundOf();  // 16 x 16
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.covered = [&g](int x, int) { return x >= g.width && x < g.width + 8; };  // a neighbour 8 cells wide, east
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    bool onIt = false, pastIt = false;
    for (const terrain::Batch& bt : m.batches)  // a batch's indices from its first vertex
        for (uint32_t i = bt.firstIndex; i + 3 <= bt.firstIndex + bt.indexCount; i += 3) {
            float x = 0, z = 0;
            for (uint32_t k = 0; k < 3; ++k) {
                const terrain::Vertex& v = m.vertices[bt.firstVertex + m.indices[i + k]];
                x += v.pos[0] / 3.0f, z += v.pos[2] / 3.0f;
            }
            const float cx = x / g.zoom + float(g.width) / 2.0f, cy = z / g.zoom + float(g.height) / 2.0f;
            if (cy < 0.0f || cy > float(g.height)) continue;  // beside the map's east edge alone
            if (cx > float(g.width) + 0.05f && cx < float(g.width + 8) - 0.05f) onIt = true;
            if (cx > float(g.width + 8) + 0.05f && cx < float(g.width + 16)) pastIt = true;
        }
    CHECK(!onIt);
    CHECK(pastIt);
}

// 3.0.27-beta.26 (moc_fild12 on TestHD 17.12: thin straight light strips in the sea along the far edges of the sea's
// neighbours - the sky through the land; the census: 911 cells in 201 quads of 2-8 cells): far out a quad of q cells
// whose middle lay on a neighbour was left out whole - its cells off the neighbour a hole up to q/2 wide -, one whose
// middle lay off it drawn whole over its edge; now such a quad's cells off the neighbour drawn one by one, none on it
TEST(outskirts_a_far_quad_partly_on_a_neighbour_drawn_cell_by_cell) {
    const gnd::Ground g = groundOf();  // 16 x 16
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    // a neighbour from x 167 to 228: its west edge inside a quad of 4 (164-167, its middle 166 off it), its east edge
    // inside one of 8 (224-231, its middle 228 on it)
    o.covered = [](int x, int) { return x >= 167 && x < 229; };
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    struct Flat {
        float x[3], y[3];
    };
    std::vector<Flat> flats;  // the triangles seen from above (the skirts and curtains none: no area there)
    for (const terrain::Batch& bt : m.batches)
        for (uint32_t i = bt.firstIndex; i + 3 <= bt.firstIndex + bt.indexCount; i += 3) {
            Flat f{};
            for (uint32_t k = 0; k < 3; ++k) {
                const terrain::Vertex& v = m.vertices[bt.firstVertex + m.indices[i + k]];
                f.x[k] = v.pos[0] / g.zoom + float(g.width) / 2.0f, f.y[k] = v.pos[2] / g.zoom + float(g.height) / 2.0f;
            }
            const float area = (f.x[1] - f.x[0]) * (f.y[2] - f.y[0]) - (f.y[1] - f.y[0]) * (f.x[2] - f.x[0]);
            if (std::fabs(area) > 1e-4f) flats.push_back(f);
        }
    const auto drawn = [&flats](float px, float py) {
        for (const Flat& f : flats) {
            const float d0 = (f.x[1] - f.x[0]) * (py - f.y[0]) - (f.y[1] - f.y[0]) * (px - f.x[0]);
            const float d1 = (f.x[2] - f.x[1]) * (py - f.y[1]) - (f.y[2] - f.y[1]) * (px - f.x[1]);
            const float d2 = (f.x[0] - f.x[2]) * (py - f.y[2]) - (f.y[0] - f.y[2]) * (px - f.x[2]);
            if ((d0 >= 0 && d1 >= 0 && d2 >= 0) || (d0 <= 0 && d1 <= 0 && d2 <= 0)) return true;
        }
        return false;
    };
    int open = 0;
    for (int y = 0; y < 16; ++y)
        for (const int x : {164, 165, 166, 229, 230, 231, 232}) open += drawn(float(x) + 0.5f, float(y) + 0.5f) ? 0 : 1;
    CHECK_EQ(open, 0);  // beside it no hole
    int over = 0;
    for (const Flat& f : flats) {
        const float x0 = std::min({f.x[0], f.x[1], f.x[2]}), x1 = std::max({f.x[0], f.x[1], f.x[2]});
        const float y0 = std::min({f.y[0], f.y[1], f.y[2]}), y1 = std::max({f.y[0], f.y[1], f.y[2]});
        if (y1 > 0.05f && y0 < 15.95f && x1 > 167.05f && x0 < 228.95f) ++over;
    }
    CHECK_EQ(over, 0);  // on it nothing
}

// 3.0.27-beta.59 (F143; gef_fild12 looking south, ve_fild07 south east: slits of the sky along a far neighbour's
// edge): a quad of several cells beside a neighbour went straight past the corners of its edge between its own - by up
// to 50 on dry land; such a quad drawn cell by cell too, where they lie off that line alone
TEST(outskirts_a_far_neighbours_edge_met_at_every_corner) {
    const gnd::Ground g = groundOf();  // 16 x 16
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.relief = false;
    // a neighbour whose sides run along the quads': of 2 cells west of it, of 4 (another chunk's) elsewhere
    o.covered = [](int x, int y) { return x >= 128 && x < 160 && y >= -8 && y < 24; };
    float bumps = 6.0f;
    const auto corner = [&bumps](int i, int j) {
        return -40.0f + 0.5f * float(j) + bumps * float((i * 7 + j * 13 + 1000) % 5 - 2);
    };
    o.ringHeight = [&](int x, int y) {
        if (!o.covered(x, y)) return std::nanf("");
        return 0.25f * (corner(x, y) + corner(x + 1, y) + corner(x, y + 1) + corner(x + 1, y + 1));
    };
    o.ringEdge = [&](int x, int y) {
        return x >= 128 && x <= 160 && y >= -8 && y <= 24 ? corner(x, y) : std::nanf("");
    };
    const auto count = [&] { return outskirts::build(g, atlas, terrain::Sun{}, o).indices.size() / 3; };
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    const auto topAt = [&](float px, float py) {  // the land there, its skirts none (no area seen from above)
        float top = 1e9f;
        for (const terrain::Batch& b : m.batches)
            for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
                float x[3], y[3], h[3];
                for (uint32_t k = 0; k < 3; ++k) {
                    const terrain::Vertex& v = m.vertices[b.firstVertex + m.indices[i + k]];
                    x[k] = v.pos[0] / g.zoom + 8.0f, y[k] = v.pos[2] / g.zoom + 8.0f, h[k] = v.pos[1];
                }
                const float area = (x[1] - x[0]) * (y[2] - y[0]) - (y[1] - y[0]) * (x[2] - x[0]);
                if (std::fabs(area) < 1e-4f) continue;
                const float s = ((px - x[0]) * (y[2] - y[0]) - (py - y[0]) * (x[2] - x[0])) / area;
                const float t = ((x[1] - x[0]) * (py - y[0]) - (y[1] - y[0]) * (px - x[0])) / area;
                if (s >= -1e-4f && t >= -1e-4f && s + t <= 1.0001f)
                    top = std::min(top, h[0] + (h[1] - h[0]) * s + (h[2] - h[0]) * t);
            }
        return top;
    };
    float off = 0.0f;
    const auto side = [&](int x, int y, int dx, int dy, float out) {  // a cell's side, seen from the land `out` it
        const float mx = float(x) + 0.5f * float(dx) + out * float(dy);
        const float my = float(y) + 0.5f * float(dy) + out * float(dx);
        const float its = 0.5f * (corner(x, y) + corner(x + dx, y + dy));
        off = std::max(off, std::fabs(topAt(mx, my) - its));
    };
    for (int k = 0; k < 32; ++k) {
        side(128, k - 8, 0, 1, -0.002f), side(160, k - 8, 0, 1, 0.002f);
        side(128 + k, -8, 1, 0, -0.002f), side(128 + k, 24, 1, 0, 0.002f);
    }
    CHECK(off < 0.1f);
    const size_t bumpy = count();
    bumps = 0.0f;
    CHECK(count() < bumpy);  // by a straight edge its whole quads
}

// and where a coarser chunk's quads are drawn so, the finer one's beside them go by the same corners: no crack
TEST(outskirts_two_quad_sizes_meet_by_a_neighbour) {
    const gnd::Ground g = groundOf();
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.relief = false;
    // over a part of the quads of 4 along the border of two chunks (x 128: 2 cells wide west of it)
    o.covered = [](int x, int y) { return x >= 130 && x < 160 && y >= 2 && y < 30; };
    const auto corner = [](int i, int j) {
        return -40.0f + 0.5f * float(j) + 9.0f * float((i * 7 + j * 13 + 1000) % 5 - 2);
    };
    o.ringHeight = [&](int x, int y) {
        if (!o.covered(x, y)) return std::nanf("");
        return 0.25f * (corner(x, y) + corner(x + 1, y) + corner(x, y + 1) + corner(x + 1, y + 1));
    };
    o.ringEdge = [&](int x, int y) {
        return x >= 130 && x <= 160 && y >= 2 && y <= 30 ? corner(x, y) : std::nanf("");
    };
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    std::map<int, float> sides[2];  // the corners of the triangles with a side on that line, by y: west, east of it
    for (const terrain::Batch& b : m.batches)
        for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
            float x[3], y[3], h[3];
            for (uint32_t k = 0; k < 3; ++k) {
                const terrain::Vertex& v = m.vertices[b.firstVertex + m.indices[i + k]];
                x[k] = v.pos[0] / g.zoom + 8.0f, y[k] = v.pos[2] / g.zoom + 8.0f, h[k] = v.pos[1];
            }
            if (std::fabs((x[1] - x[0]) * (y[2] - y[0]) - (y[1] - y[0]) * (x[2] - x[0])) < 1e-4f) continue;
            const int side = x[0] + x[1] + x[2] < 3.0f * 128.0f ? 0 : 1;
            for (int k = 0; k < 3; ++k)
                if (std::fabs(x[k] - 128.0f) < 1e-3f) sides[side][int(std::lround(y[k]))] = h[k];
        }
    int both = 0, off = 0;
    for (const auto& p : sides[1]) {
        if (p.first < 0 || p.first > 32) continue;
        const auto at = sides[0].find(p.first);
        const bool odd = p.first % 2 != 0;  // between the finer one's own corners, 2 apart
        if (at == sides[0].end() && odd) continue;
        ++both, off += at == sides[0].end() || std::fabs(at->second - p.second) > 0.01f ? 1 : 0;
    }
    CHECK(both >= 16);
    CHECK_EQ(off, 0);
}

// 3.0.24-beta.69 (Q3: a hole of the sheet by a sea's map - the owner 29.11 01:20 «если дыра листа рядом с морской
// картой, рисовать там море»): a dry map's land sinks to the sea's bed where the near ring says a hole is sea (south
// here), stays land elsewhere, and the sea's frame is made for it though its own edge is dry
TEST(outskirts_a_hole_by_a_sea_map_is_sea) {
    const gnd::Ground g = groundOf();  // all dry, its water at 0 (up along -y: the ground at -20 over it)
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 0.0f;
    o.relief = false;
    o.holeSea = [](int, int y) { return y < -4 ? 1.0f : 0.0f; };  // south of the map, past 4 cells: a sea's hole
    o.seaHoles = true;
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    int south = 0, southUnder = 0, north = 0, northOver = 0;
    for (const terrain::Vertex& v : m.vertices) {
        const float cx = v.pos[0] / g.zoom + 8.0f, cy = v.pos[2] / g.zoom + 8.0f;
        if (cx > 2.0f && cx < 14.0f && cy < -30.0f && cy > -200.0f) ++south, southUnder += v.pos[1] > o.waterLevel;
        if (cx > 2.0f && cx < 14.0f && cy > 46.0f && cy < 200.0f) ++north, northOver += v.pos[1] < o.waterLevel;
    }
    CHECK(south > 0 && southUnder == south);  // the hole's land under the water (up along -y: under it greater)
    CHECK(north > 0 && northOver == north);   // the land elsewhere as before
    CHECK(std::fabs(frameArea(outskirts::seaFrame(g, o)) - ringArea(g, o.ring)) < 1.0f);  // the frame made for it
    o.seaHoles = false;
    o.holeSea = nullptr;
    CHECK(outskirts::seaFrame(g, o).empty());  // a dry map with no sea's hole: none, as before
}

namespace {
// a neighbour of the ring at the cells `theirs`, all of it a sea's at our water's level
void besideASea(outskirts::Options& o, bool (*theirs)(int x, int y)) {
    o.covered = theirs;
    o.ringHeight = [theirs, level = o.waterLevel](int x, int y) { return theirs(x, y) ? level : std::nanf(""); };
    o.ringWater = [theirs, level = o.waterLevel](int x, int y, int, bool& sea) {
        sea = true;
        return theirs(x, y) ? level : std::nanf("");
    };
}
}  // namespace

// 3.0.24-beta.73 (the census after R-RSEB5W: prontera's frame at its water's 23 lay over prt_fild07, whose meadows lie
// at 38 - a field under 15 units of sea; 1.66 million cells of the neighbours under a frame on 74 maps): with the near
// ring the frame lies round the map less the neighbours' rectangles
TEST(outskirts_the_seas_frame_leaves_the_neighbours_out) {
    const gnd::Ground g = groundOf();  // 16 x 16, its middle at 0
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 0.0f;
    o.relief = false;
    o.seaHoles = true;
    o.holeSea = [](int, int) { return 1.0f; };
    besideASea(o, [](int x, int y) { return x >= 30 && x < 60 && y >= -10 && y < 26; });  // east, a gap of 14
    const std::vector<float> frame = outskirts::seaFrame(g, o);
    const auto under = [&frame, &g](float cx, float cy) {  // a place (cells) under one of the frame's triangles
        const float px = (cx - 8.0f) * g.zoom, pz = (cy - 8.0f) * g.zoom;
        for (size_t k = 0; k + 8 < frame.size(); k += 9) {
            const float ax = frame[k], az = frame[k + 2], bx = frame[k + 3], bz = frame[k + 5];
            const float cxx = frame[k + 6], czz = frame[k + 8];
            const float d0 = (bx - ax) * (pz - az) - (bz - az) * (px - ax);
            const float d1 = (cxx - bx) * (pz - bz) - (czz - bz) * (px - bx);
            const float d2 = (ax - cxx) * (pz - czz) - (az - czz) * (px - cxx);
            if ((d0 >= 0 && d1 >= 0 && d2 >= 0) || (d0 <= 0 && d1 <= 0 && d2 <= 0)) return true;
        }
        return false;
    };
    CHECK(under(-40.5f, 8.5f));   // a hole west: the sea's
    CHECK(under(22.5f, 8.5f));    // the gap between the map and the neighbour
    CHECK(under(45.5f, 40.5f));   // past the neighbour's north side
    CHECK(under(70.5f, 8.5f));    // past its east side
    CHECK(!under(45.5f, 8.5f));   // the neighbour's own: none of ours
    CHECK(!under(8.5f, 8.5f));    // the map's own water its own
    // a few boxes, not the cells - 3.0.24-beta.78: in tiles of kSeaTile cells at most (the far land's bend);
    // 3.0.27-beta.27: a tile's side by the map's or the neighbour's water cut every kSeaEdge cells, and at the corners
    // of the boxes it meets (a fan of its middle: a triangle more a cut, two more a tile cut)
    const size_t across = size_t((16 + 2 * outskirts::kRing) / outskirts::kSeaTile + 2);
    const size_t cuts = size_t(2 * (16 + 16) + 2 * (30 + 36)) / size_t(outskirts::kSeaEdge) + 16;
    CHECK(frame.size() / 9 <= 2 * across * across + 4 * cuts);
}

// 3.0.27-beta.27 (TestHD 17.12 on .26: thin dark lines in the sea along the neighbours' water and across it from their
// corners, gone with [view3d] world_bend 0): the far bend lowers each corner by k (d - from)^2 - an edge of the frame's
// tile 64 cells long went straight between its corners where the water beside it (another box of the frame, a
// neighbour's, ours) bent with its own corners every few cells: a slit of k L^2 / 4 between them, the dark bed through
// it. Each edge of the frame where it meets anything else now kSeaEdge cells long at most - a slit of 1/16 of it
TEST(outskirts_the_seas_frame_no_long_edge_by_another_water) {
    const gnd::Ground g = groundOf();  // 16 x 16, its middle at 0
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 0.0f;
    o.relief = false;
    o.seaHoles = true;
    o.holeSea = [](int, int) { return 1.0f; };
    besideASea(o, [](int x, int y) { return x >= 30 && x < 157 && y >= -10 && y < 126; });  // a neighbour east
    const std::vector<float> frame = outskirts::seaFrame(g, o);
    CHECK(!frame.empty());
    const float zoom = g.zoom, most = float(outskirts::kSeaEdge) * zoom + 0.01f;
    const auto cellX = [&](float x) { return x / zoom + 8.0f; };  // the frame's places back to cells
    std::vector<std::pair<float, float>> corners;
    for (size_t k = 0; k + 2 < frame.size(); k += 3) corners.push_back({frame[k], frame[k + 2]});
    const auto onOutline = [&](float ax, float az, float bx, float bz) {  // along the neighbour's or our map's side
        const float x0 = cellX(std::min(ax, bx)), x1 = cellX(std::max(ax, bx));
        const float z0 = cellX(std::min(az, bz)), z1 = cellX(std::max(az, bz));
        const auto near = [](float a, float b) { return std::fabs(a - b) < 0.01f; };
        if (near(x0, x1))  // a north-south edge
            return ((near(x0, 30.0f) || near(x0, 157.0f)) && z1 > -10.0f && z0 < 126.0f) ||
                   ((near(x0, 0.0f) || near(x0, 16.0f)) && z1 > 0.0f && z0 < 16.0f);
        return ((near(z0, -10.0f) || near(z0, 126.0f)) && x1 > 30.0f && x0 < 157.0f) ||
               ((near(z0, 0.0f) || near(z0, 16.0f)) && x1 > 0.0f && x0 < 16.0f);
    };
    int longByAnother = 0, longOnOutline = 0, longByOurs = 0;
    for (size_t t = 0; t + 8 < frame.size(); t += 9)
        for (int e = 0; e < 3; ++e) {
            const float ax = frame[t + size_t(e) * 3], az = frame[t + size_t(e) * 3 + 2];
            const float bx = frame[t + size_t((e + 1) % 3) * 3], bz = frame[t + size_t((e + 1) % 3) * 3 + 2];
            const bool alongX = std::fabs(az - bz) < 1e-3f, alongZ = std::fabs(ax - bx) < 1e-3f;
            if (!alongX && !alongZ) continue;  // a diagonal (inside a tile): no other water there
            const float length = std::fabs(ax - bx) + std::fabs(az - bz);
            const float ox0 = cellX(std::min(ax, bx)), ox1 = cellX(std::max(ax, bx));
            const float oz0 = cellX(std::min(az, bz)), oz1 = cellX(std::max(az, bz));
            const bool byOurs = alongX ? (std::fabs(oz0) < 0.01f || std::fabs(oz0 - 16.0f) < 0.01f) && ox1 > 0.0f &&
                                             ox0 < 16.0f
                                       : (std::fabs(ox0) < 0.01f || std::fabs(ox0 - 16.0f) < 0.01f) && oz1 > 0.0f &&
                                             oz0 < 16.0f;
            if (byOurs && length > float(terrain::kChunk) * zoom + 0.01f) ++longByOurs;
            if (length <= most) continue;
            if (onOutline(ax, az, bx, bz)) ++longOnOutline;
            for (const auto& [cx, cz] : corners) {  // another tile's corner inside it: a T
                const bool inside = alongX ? std::fabs(cz - az) < 1e-3f && cx > std::min(ax, bx) + 1e-3f &&
                                                 cx < std::max(ax, bx) - 1e-3f
                                           : std::fabs(cx - ax) < 1e-3f && cz > std::min(az, bz) + 1e-3f &&
                                                 cz < std::max(az, bz) - 1e-3f;
                if (inside) {
                    ++longByAnother;
                    break;
                }
            }
        }
    CHECK_EQ(longOnOutline, 0);  // by the neighbour's water and ours: short
    CHECK_EQ(longByOurs, 0);     // by ours as short as our water's chunks (terrain::kChunk): its corners on them
    CHECK_EQ(longByAnother, 0);  // by the frame's other boxes: short
    CHECK(std::fabs(frameArea(frame) - (ringArea(g, o.ring) - 127.0f * 136.0f * zoom * zoom)) < 1.0f);  // as before
}

// 3.0.27-beta.27 (the census of the waters' corners after the cuts: the last long sides with another water's corners
// on them the ring's own edge - the next maps' water past it, alb2trea's west, alberta's south): cut every kSeaEdge
// cells where a next map's water lies past it (Options::farGround's), left whole where none does
TEST(outskirts_the_seas_frame_cut_by_the_next_maps_water_past_the_ring) {
    const gnd::Ground g = groundOf();  // 16 x 16, its middle at 0
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 0.0f;
    o.relief = false;
    o.seaHoles = true;
    o.ring = 64;
    o.holeSea = [](int, int) { return 1.0f; };
    o.farGround = [](int x, int, outskirts::FarPoint& p) {  // a next map's sea east past the ring (x 80 on)
        if (x < 80) return false;
        p.share = 1.0f;
        p.water = 0.0f;
        return true;
    };
    const std::vector<float> frame = outskirts::seaFrame(g, o);
    CHECK(!frame.empty());
    const float zoom = g.zoom;
    int longEast = 0, longWest = 0;
    for (size_t t = 0; t + 8 < frame.size(); t += 9)
        for (int e = 0; e < 3; ++e) {
            const float ax = frame[t + size_t(e) * 3] / zoom + 8.0f, az = frame[t + size_t(e) * 3 + 2] / zoom + 8.0f;
            const size_t f = size_t((e + 1) % 3) * 3;
            const float bx = frame[t + f] / zoom + 8.0f, bz = frame[t + f + 2] / zoom + 8.0f;
            if (std::fabs(ax - bx) > 1e-3f || std::fabs(az - bz) <= float(outskirts::kSeaEdge) + 1e-3f) continue;
            if (std::fabs(ax - 80.0f) < 1e-3f) ++longEast;
            if (std::fabs(ax + 64.0f) < 1e-3f) ++longWest;
        }
    CHECK_EQ(longEast, 0);  // by the next map's water: short
    CHECK(longWest > 0);    // by none: a tile's side whole (no triangles for nothing)
}

// 3.0.24-beta.78 (the owner: «дымка - ее надо убрать»: the far land bent under the horizon a vertex at a time): the
// sea's frame in tiles of kSeaTile cells at most - a quad as wide as the frame would stay flat across the bend
TEST(outskirts_the_seas_frame_in_tiles) {
    const gnd::Ground g = groundOf();
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 0.0f;
    o.relief = false;
    o.seaHoles = true;
    o.holeSea = [](int, int) { return 1.0f; };
    const std::vector<float> frame = outskirts::seaFrame(g, o);
    CHECK(!frame.empty());
    const float most = float(outskirts::kSeaTile) * g.zoom + 1e-3f;
    for (size_t k = 0; k + 8 < frame.size(); k += 9) {
        const float xs[3] = {frame[k], frame[k + 3], frame[k + 6]}, zs[3] = {frame[k + 2], frame[k + 5], frame[k + 8]};
        CHECK(*std::max_element(xs, xs + 3) - *std::min_element(xs, xs + 3) <= most);
        CHECK(*std::max_element(zs, zs + 3) - *std::min_element(zs, zs + 3) <= most);
    }
}

// 3.0.24-beta.80 (idea 6): the far maps' real ground (Options::farGround) - the land past the edge eased to it by how
// much a corner is theirs, as it was where none lies; its vertices' light by theirs
TEST(outskirts_the_far_maps_ground_taken) {
    const gnd::Ground g = groundOf();  // 16 x 16
    outskirts::Options none;
    none.relief = false;
    outskirts::Options o = none;
    o.farGround = [](int x, int, outskirts::FarPoint& p) {
        p.share = x >= 90 && x <= 110 ? 1.0f : x >= 80 && x <= 120 ? 0.5f : 0.0f;
        p.height = -200.0f;
        p.light = 0.5f;
        return p.share > 0.0f;
    };
    CHECK(std::fabs(outskirts::heightAt(g, o, 100.0f, 8.0f) - (-200.0f)) < 1e-2f);
    const float own = outskirts::heightAt(g, none, 115.0f, 8.0f);
    CHECK(std::fabs(outskirts::heightAt(g, o, 115.0f, 8.0f) - (own + (-200.0f - own) * 0.5f)) < 1e-2f);
    CHECK(std::fabs(outskirts::heightAt(g, o, 200.0f, 8.0f) - outskirts::heightAt(g, none, 200.0f, 8.0f)) < 1e-4f);
    // a vertex deep in theirs half as bright as there unlit by them
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    const terrain::Mesh lit = outskirts::build(g, atlas, terrain::Sun{}, o);
    const terrain::Mesh plain = outskirts::build(g, atlas, terrain::Sun{}, none);
    const auto greyAt = [&g](const terrain::Mesh& m, float cx, float cy) {
        for (const terrain::Vertex& v : m.vertices)
            if (std::fabs(v.pos[0] / g.zoom + 8.0f - cx) < 0.5f && std::fabs(v.pos[2] / g.zoom + 8.0f - cy) < 0.5f)
                return int(v.color & 0xFFu);
        return -1;
    };
    const int a = greyAt(lit, 96.0f, 8.0f), b = greyAt(plain, 96.0f, 8.0f);
    CHECK(a >= 0 && b > 0);
    CHECK(std::abs(a * 2 - b) <= 2);
}

// 3.0.24-beta.83 (the desktop check 29.11, alberta: the map's own water dark navy, the sea past it a light cyan with a
// hard edge between - the game's sea's bed lies near black under its half-clear water, the land's bed under ours was
// lit as dry land): the land under the water darker the deeper it lies, to kBedLeast of its light
TEST(outskirts_the_seas_bed_dark_under_the_water) {
    gnd::Ground g = groundOf();
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 8; ++x)
            for (float& h : g.cells[size_t(y) * 16 + size_t(x)].h) h = 10.0f;  // the west half under the water
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 0.0f;
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    int deep = 0, dry = 0;
    for (const terrain::Vertex& v : m.vertices) {
        const int grey = int(v.color & 0xFFu);
        const float cx = v.pos[0] / g.zoom + 8.0f;
        // the bed west of the map, 15 under (the chunks' skirts and the ground's curtains hang under their own land)
        if (cx < -2.0f && v.pos[1] > o.waterLevel + 14.0f && v.pos[1] < o.waterLevel + 16.0f) {
            ++deep;
            // by its depth, or no darker than the map's own bed by its edge (its lightmap: 100 of 255)
            CHECK(grey <= int(255.0f * std::max(outskirts::bedShade(v.pos[1] - o.waterLevel), 100.0f / 255.0f) + 1.0f));
        }
        if (v.pos[1] < o.waterLevel - 5.0f) {
            ++dry;
            CHECK(grey >= 76);  // the dry land lit (its darkest slope by the light all round, 0.3)
        }
    }
    CHECK(deep > 0 && dry > 0);
    CHECK(outskirts::bedShade(0.0f) == 1.0f);
    CHECK(outskirts::bedShade(15.0f) < 0.3f && outskirts::bedShade(100.0f) >= outskirts::kBedLeast);
}

// 3.0.25-beta.33 (hugel's rim, the desktop check 11.12: from the camera's height a near-black sea past its east edge
// by its own light one - its sand 22 under the water, its lightmaps at 255; beta.83's rule darkened every bed past 20
// under to kBedLeast): the bed past a wet edge no darker than the map's own there as the game draws it (its lightmaps'
// brightness by its surfaces' colour; a filler's picture black) - by alberta's black bed as dark as before
TEST(outskirts_the_seas_bed_no_darker_than_the_maps_own_by_its_edge) {
    // the same ground twice, its west half 22 under the water: its sand lit (lightmap 255), then of BLACK.BMP - the
    // land's shape alike, its bed's light past the west edge 15 under the water or more (bedShade under 0.23 there)
    const auto bedGrey = [](bool black, int& deep, outskirts::BedStats& stats) {
        gnd::Ground g = groundOf();
        for (int i = 0; i < 64; ++i) g.lightmaps[0].brightness[i] = 255;
        if (black) g.textures[0] = "BLACK.BMP";
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 8; ++x)
                for (float& h : g.cells[size_t(y) * 16 + size_t(x)].h) h = 22.0f;
        const terrain::Atlas atlas = terrain::lightmapAtlas(g);
        outskirts::Options o;
        o.water = true;
        o.waterLevel = 0.0f;
        o.bedStats = &stats;
        const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
        double sum = 0.0;
        deep = 0;
        for (const terrain::Batch& b : m.batches) {
            if (b.layer == terrain::kRim) continue;  // 3.0.27-beta.53: the ground's own over it
            for (uint32_t at = b.firstVertex; at < b.firstVertex + b.vertexCount; ++at) {
                const terrain::Vertex& v = m.vertices[at];
                const float cx = v.pos[0] / g.zoom + 8.0f, cy = v.pos[2] / g.zoom + 8.0f;
                if (cx < -0.5f && cy > 1.0f && cy < 15.0f && v.pos[1] > o.waterLevel + 15.0f) {
                    ++deep;
                    sum += double(v.color & 0xFFu);
                }
            }
        }
        return deep ? sum / deep : 0.0;
    };
    int lit = 0, dark = 0;
    outskirts::BedStats litStats, darkStats;
    const double litGrey = bedGrey(false, lit, litStats), darkGrey = bedGrey(true, dark, darkStats);
    // the log's counts: all under the water lit as the sand by it (its light 1), none by the black bed
    CHECK(litStats.under > 0 && litStats.raised > 0 && litStats.raised <= litStats.under);
    CHECK(std::fabs(litStats.light / double(litStats.raised) - 1.0) < 0.01);
    CHECK(darkStats.under > 0 && darkStats.raised == 0);
    CHECK(lit > 0 && lit == dark);
    CHECK(litGrey > 3.0 * darkGrey);           // by a lit bed: as lit as it, not beta.83's near black
    CHECK(darkGrey < 255.0 * 0.23 + 1);  // by a black one: beta.83's dark as before
}

// 3.0.24-beta.83: and under a next map's own water (outskirts::FarPoint::water) - darker by its depth there
TEST(outskirts_the_seas_bed_dark_under_a_next_maps_water) {
    const gnd::Ground g = groundOf();  // all dry at -20, no water of its own
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.farGround = [](int x, int, outskirts::FarPoint& out) {
        if (x > -40) return false;  // a next map far west: its bed at 40 under its water at 0
        out.height = 40.0f, out.share = 1.0f, out.light = 1.0f, out.water = 0.0f;
        return true;
    };
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    int deep = 0;
    for (const terrain::Vertex& v : m.vertices) {
        const float cx = v.pos[0] / g.zoom + 8.0f;
        if (cx < -60.0f && std::fabs(v.pos[1] - 40.0f) < 0.5f) {
            ++deep;
            CHECK(int(v.color & 0xFFu) < 40);
        }
    }
    CHECK(deep > 0);
}

// 3.0.24-beta.92 (the desktop check 29.11: past the ring one flat lime to the horizon): the land over the next maps
// (share 1) in their own colours - its quads in the plain picture (Options::farTexture), its vertices' colours that
// map's albedo times their light; the rest of it in the edge's picture, grey as before
TEST(outskirts_the_next_maps_in_their_own_colours) {
    const gnd::Ground g = groundOf();
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.farTexture = 5;
    o.farGround = [](int x, int, outskirts::FarPoint& out) {
        if (x < 40) return false;  // the next map far east
        out.height = -20.0f, out.share = 1.0f, out.light = 1.0f;
        out.albedo[0] = 0.8f, out.albedo[1] = 0.6f, out.albedo[2] = 0.3f;
        return true;
    };
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    int far = 0, near = 0;
    for (const terrain::Batch& b : m.batches) {
        for (uint32_t k = b.firstVertex; k < b.firstVertex + b.vertexCount; ++k) {
            const terrain::Vertex& v = m.vertices[k];
            const int r = int((v.color >> 16) & 0xFFu), gr = int((v.color >> 8) & 0xFFu), bl = int(v.color & 0xFFu);
            if (b.texture == 5) {
                ++far;
                CHECK(r > gr && gr > bl);  // sand's colours, red over green over blue
            } else {
                ++near;
                CHECK(r == gr && gr == bl);  // grey as ever
            }
        }
    }
    CHECK(far > 0 && near > 0);
}

// 3.0.24-beta.155 (R-PE6GJP, cmd_fild02: «в дали есть без текстур горы»): over the next maps each chunk its own picture
// of their pictures (Options::farTile) - asked once a chunk, its quads in it, their UVs its edge texels' centres at the
// chunk's edges, their colours grey (the picture carries theirs); the plain picture no longer
TEST(outskirts_the_next_maps_in_their_chunks_pictures) {
    const gnd::Ground g = groundOf();  // 16 x 16
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.farTexture = 5;
    o.farGround = [](int x, int, outskirts::FarPoint& out) {
        if (x < 40) return false;  // the next map far east
        out.height = -20.0f, out.share = 1.0f, out.light = 1.0f;
        out.albedo[0] = 0.8f, out.albedo[1] = 0.6f, out.albedo[2] = 0.3f;
        return true;
    };
    std::map<std::pair<int, int>, int> asked;
    std::map<int, int> sideOf;
    int next = 100;
    o.farTile = [&](int ox, int oy, float dmin) {
        ++asked[{ox, oy}];
        const outskirts::FarTile t{next++, fartiles::texelsOfCell(dmin) * outskirts::kChunkCells};
        sideOf[t.texture] = t.side;
        return t;
    };
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    for (const auto& a : asked) CHECK(a.second == 1);
    int checked = 0;
    std::set<int> tiles;  // 3.0.27-beta.46: a chunk's own by its number - whole and softly over the land's
    for (const terrain::Chunk& ch : m.chunks)
        for (uint32_t b = ch.firstBatch; b < ch.firstBatch + ch.batchCount; ++b) {
            const terrain::Batch& bt = m.batches[b];
            CHECK(bt.texture != 5);
            if (bt.texture < 100) continue;
            tiles.insert(bt.texture);
            const int side = sideOf[bt.texture];
            for (uint32_t k = bt.firstVertex; k < bt.firstVertex + bt.vertexCount; ++k) {
                const terrain::Vertex& v = m.vertices[k];
                const int r = int((v.color >> 16) & 0xFFu), gr = int((v.color >> 8) & 0xFFu), bl = int(v.color & 0xFFu);
                CHECK(r == gr && gr == bl);
                const float cx = std::round(v.pos[0] / g.zoom + 8.0f), cy = std::round(v.pos[2] / g.zoom + 8.0f);
                CHECK(std::fabs(v.uv[0] - fartiles::uvOf(cx - float(ch.cellX), outskirts::kChunkCells, side)) < 1e-4f);
                CHECK(std::fabs(v.uv[1] - fartiles::uvOf(cy - float(ch.cellY), outskirts::kChunkCells, side)) < 1e-4f);
                ++checked;
            }
        }
    CHECK(!tiles.empty() && tiles.size() == asked.size() && checked > 0);
}

// 3.0.24-beta.93 (the desktop check 29.11, morocc south: the near ring's field a table with cliff walls over the flat
// land past it - census: the ring's outer edge 42 units over that land on average, gef_fild07 54): the land past the
// ring eased to the ring's own edge within kRingEase cells of it (Options::ringHeight) - a slope, not a cliff
TEST(outskirts_the_land_meets_the_rings_edge) {
    const gnd::Ground g = groundOf();  // 16 x 16 at -20 (its west column -30)
    outskirts::Options o;
    o.relief = false;
    // a neighbour's plateau at -80 east of ours: cells x 30 .. 60 of our grid, all rows
    o.covered = [](int x, int) { return x >= 30 && x < 60; };
    o.ringHeight = [](int x, int) { return x >= 30 && x < 60 ? -80.0f : std::nanf(""); };
    const float byRing = outskirts::heightAt(g, o, 29.0f, 8.0f);  // a cell west of its edge
    const float between = outskirts::heightAt(g, o, 22.0f, 8.0f);
    const float plain = outskirts::heightAt(g, o, -60.0f, 8.0f);  // far from it, west of ours
    CHECK(byRing < -70.0f);                   // up to the plateau's edge (up is -y)
    CHECK(between > byRing && between < -20.0f);  // a slope towards ours
    CHECK(plain < -50.0f && plain > -70.0f);  // far from both by both (3.0.27-beta.59; the mean of ours else, -21)
    outskirts::Options none = o;
    none.ringHeight = nullptr;
    CHECK(outskirts::heightAt(g, none, 29.0f, 8.0f) > -40.0f);  // none known: as before
}

// 3.0.27-beta.53 (F109, the census of 180 rings: a slit 306 deep and a cell wide along the whole north and east edge of
// ve_fild06, the land past it falling into a sea there is none of): a last row of BLACK.BMP a few units under a map's
// water, its ground high and dry behind it - the near ring lids it at the ground's height (nearring::wetFrameOf), so
// it is none of the ground for the land past it either: that begins at the lids, dry
TEST(outskirts_the_frame_under_the_water_lidded_is_no_shore) {
    gnd::Ground g = groundOf();  // 16 x 16 at -20 (its west column -30)
    g.textures.push_back("BLACK.BMP");
    gnd::Surface black = g.surfaces[0];
    black.texture = 2;
    g.surfaces.push_back(black);
    const auto framed = [](int x, int y) { return x >= 0 && y >= 0 && x < 16 && y < 16 && (x == 15 || y == 15); };
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            if (!framed(x, y)) continue;
            gnd::Cell& c = g.cells[size_t(y * 16 + x)];
            c.top = int32_t(g.surfaces.size() - 1);
            for (float& h : c.h) h = 61.0f;
        }
    outskirts::Options o;
    o.relief = false;
    o.water = true, o.waterLevel = 55.0f;
    o.covered = framed;  // the ring's lids over them
    std::vector<uint8_t> lids(256, 0);
    for (int i = 0; i < 256; ++i) lids[size_t(i)] = framed(i % 16, i / 16) ? 1 : 0;
    o.lids = &lids;
    o.ringHeight = [&](int x, int y) { return framed(x, y) ? -20.0f : std::nanf(""); };
    for (const float y : {16.0f, 17.0f, 20.0f, 40.0f}) {
        const float at = outskirts::heightAt(g, o, 8.0f, y);
        CHECK(at < -15.0f && at > -35.0f);  // on from the ground's own height, no slit and no bed
    }
}

// the same (yuno_fild11's south, two cells of its sea's bed left among the lids: a ridge 100 over the sea from them to
// the horizon): what the lids leave of the ground in small pieces of its own is none of its edge
TEST(outskirts_a_piece_left_among_the_lids_is_no_edge) {
    gnd::Ground g = groundOf();  // 16 x 16 at -20 (its west column -30)
    const auto framed = [](int x, int y) { return x >= 0 && y >= 12 && x < 16 && y < 16 && !(x == 8 && y == 14); };
    for (float& h : g.cells[size_t(14 * 16 + 8)].h) h = 61.0f;  // one cell of the last four rows not lidded
    std::vector<uint8_t> lids(256, 0);
    for (int i = 0; i < 256; ++i) lids[size_t(i)] = framed(i % 16, i / 16) ? 1 : 0;
    outskirts::Options o;
    o.relief = false;
    o.covered = framed;
    o.ringHeight = [&](int x, int y) { return framed(x, y) ? -20.0f : std::nanf(""); };
    o.lids = &lids;
    for (const float y : {17.0f, 24.0f, 40.0f}) {
        const float at = outskirts::heightAt(g, o, 8.0f, y);
        CHECK(at < -15.0f && at > -35.0f);
    }
}

// the same: the ring's rectangles lie over our own ground too where a neighbour's comes in under it (`covered`) - ours
// is drawn there, the land by it begins at its own height all the same
TEST(outskirts_our_ground_within_a_neighbours_rectangle_is_the_lands_edge) {
    const gnd::Ground g = groundOf();  // 16 x 16 at -20, its west column -30
    outskirts::Options o;
    o.relief = false;
    const float alone = outskirts::heightAt(g, o, 0.0f, 16.0f);
    CHECK(std::fabs(alone + 30.0f) < 0.01f);
    o.covered = [](int x, int y) { return x < 1 && y >= 0 && y < 16; };
    o.ringHeight = [](int, int) { return std::nanf(""); };
    CHECK(std::fabs(outskirts::heightAt(g, o, 0.0f, 16.0f) - alone) < 0.01f);
}

// 3.0.24-beta.94 (the desktop check 29.11, alberta: past its north-east corner a light cyan field to the horizon -
// the outskirts' quarter past that corner empty, the sea's frame alone over the sky): a map's corner of the makers'
// filler under its water (alberta: 1529 cells of BLACK.BMP within 48 of it, no other top nearer than 71) - the edge's
// picture vote (to kWindow x 8) found none there and every quad by it was left out; the map's most common then
TEST(outskirts_a_wet_filler_corner_keeps_its_land) {
    gnd::Ground g;
    g.width = g.height = 120;
    g.zoom = 10.0f;
    g.textures = {"a.bmp", "BLACK.BMP"};
    gnd::Lightmap l{};
    for (int i = 0; i < 64; ++i) l.brightness[i] = 200;
    g.lightmaps.push_back(l);
    for (int t = 0; t < 2; ++t) {
        gnd::Surface s;
        s.u[0] = 0.0f, s.u[1] = 0.25f, s.u[2] = 0.0f, s.u[3] = 0.25f;
        s.v[0] = 0.0f, s.v[1] = 0.0f, s.v[2] = 0.25f, s.v[3] = 0.25f;
        s.texture = int16_t(t);
        s.lightmap = 0;
        g.surfaces.push_back(s);
    }
    for (int y = 0; y < 120; ++y)
        for (int x = 0; x < 120; ++x) {
            gnd::Cell c;
            const bool filler = x >= 50 && y >= 50;  // the corner's 70 x 70: the makers' filler deep under the water
            for (float& h : c.h) h = filler ? 60.0f : 0.0f;
            c.top = filler ? 1 : 0;
            g.cells.push_back(c);
        }
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 10.0f;  // the ground at 0 over it, the filler at 60 under it (up along -y)
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    size_t past = 0;  // the land's corners past the north-east corner (cells 125 on both ways)
    for (const terrain::Vertex& v : m.vertices) {
        const float cx = v.pos[0] / g.zoom + 60.0f, cy = v.pos[2] / g.zoom + 60.0f;
        past += cx > 125.0f && cy > 125.0f ? 1 : 0;
    }
    CHECK(past > 100);
    for (const terrain::Batch& b : m.batches) CHECK(b.texture != 1);  // never the filler's picture
}

// 3.0.24-beta.95 (the desktop check 30.11, alberta on .94: light cyan strips with straight edges on the sea by
// alb2trea - .93's ease lifted the outskirts' sea bed (58, the water at 43) to a neighbour's dry coast at -13.7 over
// 16 cells, a beach out of the sea): a sea's bed never eased up to the ring - its coast meets the deep water as the
// game's own maps' edges do. 3.0.27-beta.37 (TestHD 18.12 from the sea south of gef_fild12 in gef_fild13's ring: a
// wall of stretched grass ~100 over the ice along the neighbour's coast, the sea's bed 150 under its edge): by a coast
// over the water the land eased up to it where it stands over the water - a bank down to the water's edge, the sea's
// bed under the water past it as before (no shallow shelf: .95's light strips)
TEST(outskirts_a_coast_over_the_sea_meets_it_with_a_bank) {
    const gnd::Ground g = groundOf();  // 16 x 16 at -20 (its west column -30)
    outskirts::Options o;
    o.relief = o.coasts = false;
    o.water = true;
    o.waterLevel = -25.0f;  // the ground at -20 under it: a sea's map, the land past it its sea's bed
    o.covered = [](int x, int) { return x >= 40 && x < 70; };
    o.ringHeight = [](int x, int) { return x >= 40 && x < 70 ? -80.0f : std::nanf(""); };  // a dry coast there
    outskirts::Options none = o;
    none.ringHeight = nullptr;
    CHECK(outskirts::heightAt(g, none, 39.0f, 8.0f) > -25.0f);  // the sea's bed past the edge: under the water
    CHECK(outskirts::heightAt(g, o, 39.0f, 8.0f) < -70.0f);     // up to the coast (55 over the water; up along -y)
    int over = 0, bed = 0;
    float last = -1.0e9f;
    for (int x = 39; x >= 25; --x) {  // from the coast towards ours
        const float h = outskirts::heightAt(g, o, float(x), 8.0f);
        if (h < o.waterLevel) {
            CHECK(!bed && h >= last - 0.01f);  // the bank down from the coast to the water's edge, the sea past it
            last = h;
            ++over;
        } else {  // under the water: the sea's bed as it was
            CHECK(std::fabs(h - outskirts::heightAt(g, none, float(x), 8.0f)) < 0.01f);
            ++bed;
        }
    }
    CHECK(over >= 8 && bed >= 1);
    // the ring's own water at ours (its surface its height there): no bank, the bed kept
    outskirts::Options wetCoast = o;
    wetCoast.ringHeight = [](int x, int) { return x >= 40 && x < 70 ? -25.0f : std::nanf(""); };
    for (int x = 39; x >= 25; --x)
        CHECK(std::fabs(outskirts::heightAt(g, wetCoast, float(x), 8.0f) -
                        outskirts::heightAt(g, none, float(x), 8.0f)) < 0.01f);
}

// 3.0.27-beta.54 (nif_fild01's crest at its edge 330 over the sea's bed, down to it within 8 cells: an upright wall, up
// to 60 a cell): a high edge's bank as wide as it is high, a low one's as before
TEST(outskirts_a_high_edges_bank_into_the_sea_no_wall) {
    outskirts::Options o;
    o.relief = o.coasts = false;
    o.water = true;
    o.waterLevel = 0.0f;
    o.seaHoles = true;
    o.holeSea = [](int, int) { return 1.0f; };  // the sea all round
    const auto steepest = [&o](float top) {
        gnd::Ground g = groundOf();
        for (gnd::Cell& c : g.cells)
            for (float& h : c.h) h = top;
        float most = 0.0f;
        for (int x = 0; x < 30; ++x)
            most = std::max(most, std::fabs(outskirts::heightAt(g, o, float(-x - 1), 8.0f) -
                                            outskirts::heightAt(g, o, float(-x), 8.0f)));
        CHECK(std::fabs(outskirts::heightAt(g, o, -25.0f, 8.0f) - 15.0f) < 0.01f);  // its bed, 15 under the water
        return most;
    };
    CHECK(steepest(-300.0f) < 21.0f);
    const float low = steepest(-20.0f);
    CHECK(low > 5.0f && low < 7.0f);  // 35 in 8 cells
    // by the near ring's ground the ease from it goes on from the bed: together no steeper than before
    o.covered = [](int x, int) { return x >= -4 && x < 0; };
    o.ringHeight = [](int x, int) { return x >= -4 && x < 0 ? -300.0f : std::nanf(""); };
    gnd::Ground g = groundOf();
    for (gnd::Cell& c : g.cells)
        for (float& h : c.h) h = -300.0f;
    float most = 0.0f;
    for (int x = 4; x < 30; ++x)
        most = std::max(most, std::fabs(outskirts::heightAt(g, o, float(-x - 1), 8.0f) -
                                        outskirts::heightAt(g, o, float(-x), 8.0f)));
    CHECK(most < 30.0f);  // 29.4; its own bank as wide as with no ring there: 31.5
}

// 3.0.27-beta.38 (F32, gef_fild13 on .37 from above: a dark notch where the ring's lake ice meets the land past it
// by 308,200 - that land the next maps' hill at 7.4 over the ice at 20, its corners in a hole of the sheet by a sea's
// map (wet), so never eased to the ring: the ring's wall up to it stood 13 over the ice): land standing over our water
// eased to the ring as dry land, down to its water by its edge
TEST(outskirts_land_over_the_sea_comes_down_to_the_rings_water) {
    const gnd::Ground g = groundOf();  // 16 x 16 at -20 (its west column -30)
    outskirts::Options o;
    o.relief = false;
    o.water = true;
    o.waterLevel = -25.0f;  // the ground at -20 under it: a sea's map, the land past it wet
    o.covered = [](int x, int) { return x >= 40 && x < 70; };
    o.ringHeight = [](int x, int) { return x >= 40 && x < 70 ? -25.0f : std::nanf(""); };  // the ring's lake at ours
    o.farGround = [](int x, int, outskirts::FarPoint& p) {  // the next maps' land past our sea, 20 over the water
        if (x < 18) return false;
        p.share = 1.0f, p.height = -45.0f;
        return true;
    };
    outskirts::Options none = o;
    none.ringHeight = nullptr;
    CHECK(outskirts::heightAt(g, none, 40.0f, 8.0f) < -40.0f);  // the far land by the ring's water: over it
    const float edge = outskirts::heightAt(g, o, 40.0f, 8.0f);
    CHECK(std::fabs(edge - o.waterLevel) < 0.5f);  // down to the lake's surface by its edge
    float last = edge;
    for (int x = 39; x >= 22; --x) {  // a slope up from the lake to the far land's own
        const float h = outskirts::heightAt(g, o, float(x), 8.0f);
        CHECK(h <= last + 0.01f && h < o.waterLevel);
        last = h;
    }
    CHECK(std::fabs(outskirts::heightAt(g, o, 22.0f, 8.0f) + 45.0f) < 0.5f);
}

// 3.0.27-beta.38 (F32's census, Prontera's ring: a diagonal of steps up to 53 where land over our water in a hole of
// the sheet stopped over the water while the same land beside it, dry, went down into the sea to the ring's bed): land
// over our water eased alike, wet or dry
TEST(outskirts_land_over_the_sea_eases_as_the_dry_land_beside_it) {
    const gnd::Ground g = groundOf();  // 16 x 16 at -20
    outskirts::Options o;
    o.relief = o.coasts = false;
    o.water = true;
    o.waterLevel = -15.0f;  // the map dry, over its water
    o.seaHoles = true;
    o.holeSea = [](int, int y) { return y >= 8 ? 1.0f : 0.0f; };  // a hole of the sheet by a sea's map: rows 8 on
    o.covered = [](int x, int) { return x >= 40 && x < 70; };
    o.ringHeight = [](int x, int) { return x >= 40 && x < 70 ? 60.0f : std::nanf(""); };  // its edge the sea's bed
    o.farGround = [](int x, int, outskirts::FarPoint& p) {  // the next maps' land over our water
        if (x < 18) return false;
        p.share = 1.0f, p.height = -45.0f;
        return true;
    };
    for (int x = 39; x >= 25; --x) {
        const float dry = outskirts::heightAt(g, o, float(x), 7.0f), wet = outskirts::heightAt(g, o, float(x), 8.0f);
        CHECK(std::fabs(dry - wet) < 0.5f);
    }
    CHECK(outskirts::heightAt(g, o, 39.0f, 8.0f) > o.waterLevel);  // into the sea by the ring's bed (up is -y)
}

// 3.0.27-beta.38 (F32's census, Prontera's ring again: land 0.2 over the water eased whole beside the bed 0.2 under it
// held by its water - a step of 16): the land's share grows with its height over the water, none at its level
TEST(outskirts_land_coming_out_of_the_sea_eased_without_a_step) {
    const gnd::Ground g = groundOf();  // 16 x 16 at -20
    outskirts::Options o;
    o.relief = false;
    o.water = true;
    o.waterLevel = -15.0f;
    o.seaHoles = true;
    o.holeSea = [](int, int) { return 1.0f; };
    o.covered = [](int x, int) { return x >= 40 && x < 70; };
    o.ringHeight = [](int x, int) { return x >= 40 && x < 70 ? 20.0f : std::nanf(""); };  // its edge the sea's bed
    // a slope out of the water: 2 a cell, the water's line at 30.5
    o.farGround = [](int x, int, outskirts::FarPoint& p) {
        if (x < 18) return false;
        p.share = 1.0f, p.height = -15.0f + (float(x) - 30.5f) * 2.0f;
        return true;
    };
    for (int x = 25; x < 39; ++x)
        CHECK(std::fabs(outskirts::heightAt(g, o, float(x), 8.0f) - outskirts::heightAt(g, o, float(x + 1), 8.0f)) <
              6.0f);
}

// 3.0.27-beta.38 (F32's census, prt_fild01's ring: a far map's plateau over our water now eased down to the ring's
// deep edge, the far sea's bed beside it held - a wall of 45 under the water): the sea's bed by the ring eased down to
// an edge deeper than it as the land beside it (never up: .95's light shelf)
TEST(outskirts_the_sea_bed_goes_down_to_a_deeper_rings_edge_with_the_land_beside_it) {
    const gnd::Ground g = groundOf();  // 16 x 16 at -20
    outskirts::Options o;
    o.relief = false;
    o.water = true;
    o.waterLevel = -15.0f;
    o.seaHoles = true;
    o.holeSea = [](int, int) { return 1.0f; };
    o.covered = [](int x, int) { return x >= 40 && x < 70; };
    o.ringHeight = [](int x, int) { return x >= 40 && x < 70 ? 55.0f : std::nanf(""); };  // its edge deep
    // a plateau 45 over the water south, the sea's bed north
    o.farGround = [](int x, int y, outskirts::FarPoint& p) {
        if (x < 18) return false;
        p.share = 1.0f, p.height = y < 8 ? -60.0f : -3.0f;
        return true;
    };
    for (int x = 37; x <= 39; ++x)
        CHECK(std::fabs(outskirts::heightAt(g, o, float(x), 7.0f) - outskirts::heightAt(g, o, float(x), 8.0f)) <
              8.0f);
    outskirts::Options shallow = o;  // an edge shallower than the bed: the bed kept (no shelf)
    shallow.ringHeight = [](int x, int) { return x >= 40 && x < 70 ? -10.0f : std::nanf(""); };
    for (int x = 30; x <= 39; ++x) CHECK(std::fabs(outskirts::heightAt(g, shallow, float(x), 9.0f) + 3.0f) < 0.01f);
}

// 3.0.24-beta.95: the ring's ground under its own water - the land past it eased to that water's surface, not down
// to its bed (a river's mouth at a neighbour's outer edge: a dry trench beside it)
TEST(outskirts_the_rings_water_is_its_shore) {
    gnd::Ground ring;
    ring.width = 4, ring.height = 4, ring.zoom = 10.0f;
    gnd::Cell c;
    for (float& h : c.h) h = 40.0f;  // its bed at 40, its water at 10 (up along -y)
    c.top = 0;
    ring.cells.assign(16, c);
    const std::vector<nearring::Piece> pieces = {{&ring, 300.0f, 0.0f, 0.0f}};
    const gnd::Ground ours = groundOf();
    const nearring::Merged m = nearring::merge(ours, pieces);
    const nearring::Merged::Rect& r = m.rects[0];
    std::vector<float> surface(m.g.cells.size() * 4, 10.0f);  // 3.0.27-beta.43: ringwater::Waters', 4 a cell
    CHECK(std::fabs(nearring::ringHeightAt(m, r.x0 + 1, r.y0 + 1, surface) - 10.0f) < 0.01f);
    const std::vector<float> dry(m.g.cells.size() * 4, std::nanf(""));
    CHECK(std::fabs(nearring::ringHeightAt(m, r.x0 + 1, r.y0 + 1, dry) - 40.0f) < 0.01f);
    CHECK(std::fabs(nearring::ringHeightAt(m, r.x0 + 1, r.y0 + 1, {}) - 40.0f) < 0.01f);  // no waters: the ground's
    CHECK(std::isnan(nearring::ringHeightAt(m, m.ox + 3, m.oy + 3, surface)));             // ours: none
    // 3.0.27-beta.58: its bed under that water; dry ground and ours: none
    CHECK(std::fabs(nearring::ringBedAt(m, r.x0 + 1, r.y0 + 1, surface) - 40.0f) < 0.01f);
    CHECK(std::isnan(nearring::ringBedAt(m, r.x0 + 1, r.y0 + 1, dry)));
    CHECK(std::isnan(nearring::ringBedAt(m, m.ox + 3, m.oy + 3, surface)));
    // over a slope the mean of its corners
    const size_t at = size_t(r.y0 + 1) * size_t(m.g.width) + size_t(r.x0 + 1);
    surface[at * 4] = surface[at * 4 + 2] = -10.0f;
    CHECK(std::fabs(nearring::ringHeightAt(m, r.x0 + 1, r.y0 + 1, surface)) < 0.01f);
}

// 3.0.27-beta.59 (F132; gef_fild10's ring past gef_fild01's north, hu_fild07's past hu_fild06's: a dead straight
// light band a cell wide in the middle of a lake): the ring's lake and the next map's are one water - the land
// between them its bed, no dam up to the surface; by the next map's shore up to it as before, no stair of cells
TEST(outskirts_one_lake_goes_on_past_the_ring) {
    const gnd::Ground g = groundOf();  // 16 x 16 at -20
    outskirts::Options o;
    o.relief = false;
    o.covered = [](int x, int) { return x >= 40 && x < 70; };
    o.ringHeight = [](int x, int) { return x >= 40 && x < 70 ? 25.0f : std::nanf(""); };  // its lake's surface
    o.ringBed = [](int x, int) { return x >= 40 && x < 70 ? 50.0f : std::nanf(""); };
    float level = 25.0f;
    o.farGround = [&level](int x, int y, outskirts::FarPoint& p) {  // a lake 25 deep, its shore north of row 28
        if (x < 18) return false;
        const auto bed = [](int j) { return std::clamp(50.0f - 3.0f * float(j - 20), 20.0f, 50.0f); };
        p.share = 1.0f, p.height = bed(y);
        if (bed(y - 1) > level) p.water = level;  // up is -y; the corner by a wet one's too (nearring::farGroundOf)
        return true;
    };
    for (const bool ourWater : {false, true}) {
        o.water = ourWater, o.waterLevel = 25.0f;
        for (int x = 28; x <= 39; ++x)
            CHECK(std::fabs(outskirts::heightAt(g, o, float(x), 8.0f) - 50.0f) < 0.5f);
        CHECK(std::fabs(outskirts::heightAt(g, o, 39.0f, 36.0f) - 25.0f) < 0.5f);  // dry: at the ring's surface
        for (int y = 16; y < 36; ++y)
            CHECK(std::fabs(outskirts::heightAt(g, o, 39.0f, float(y + 1)) -
                            outskirts::heightAt(g, o, 39.0f, float(y))) < 15.0f);
    }
    level = 40.0f;  // another water, 15 under the ring's: a bank between the two up to the ring's surface
    CHECK(std::fabs(outskirts::heightAt(g, o, 39.0f, 8.0f) - 25.0f) < 1.0f);
}

// 3.0.24-beta.95: the land past the ring lower than our water's level but no sea of the outskirts (prontera's 23 over
// prt_fild07's meadows at 38: 299 of its ring's outer sides) - eased to the ring as any land, no table back
TEST(outskirts_land_under_our_waters_level_meets_the_ring) {
    const gnd::Ground g = groundOf();  // 16 x 16 at -20 (its west column -30)
    outskirts::Options o;
    o.relief = false;
    o.water = true;
    o.waterLevel = -10.0f;  // under the ground (up along -y): its edge dry, no sea
    o.covered = [](int x, int) { return x >= 30 && x < 60; };
    o.ringHeight = [](int x, int) { return x >= 30 && x < 60 ? -80.0f : std::nanf(""); };
    o.farGround = [](int x, int, outskirts::FarPoint& p) {  // the next maps' land at 5: under the water's level
        if (x < 18) return false;
        p.share = 1.0f, p.height = 5.0f;
        return true;
    };
    outskirts::Options none = o;
    none.ringHeight = nullptr;
    CHECK(outskirts::heightAt(g, none, 29.0f, 8.0f) > -10.0f);  // the land there under the water's level
    CHECK(outskirts::heightAt(g, o, 29.0f, 8.0f) < -70.0f);     // eased to the ring all the same
}

// 3.0.27-beta.34 (TestHD 18.12 over gef_fild13 on .33: thin sky-coloured lines across the far land - the outskirts',
// [view3d] hide_part 2 took them; the census: 68 corners on the seams of two quad sizes more than the skirts' 10 off
// the coarser chunk's edge, 57 at most): a chunk's edge by a coarser one on that one's edge line - no crack between
// two sizes however steep the land
TEST(outskirts_no_crack_where_two_quad_sizes_meet) {
    const gnd::Ground g = groundOf();
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.farGround = [](int x, int y, outskirts::FarPoint& p) {  // the next maps' steep land all round
        p.height = -60.0f * std::sin(float(x) * 0.9f) * std::cos(float(y) * 0.7f);
        p.share = 1.0f;
        return true;
    };
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    std::map<std::pair<int, int>, float> top;  // each corner's highest (the skirts hang under it; up is -y)
    for (const terrain::Vertex& v : m.vertices) {
        const std::pair<int, int> at{int(std::lround(v.pos[0] / g.zoom + 8.0f)), int(std::lround(v.pos[2] / g.zoom + 8.0f))};
        const auto [it, fresh] = top.try_emplace(at, v.pos[1]);
        if (!fresh) it->second = std::min(it->second, v.pos[1]);
    }
    const int C = outskirts::kChunkCells, R = o.ring, start = -((R + C - 1) / C) * C;
    size_t seams = 0, cracks = 0;
    float most = 0.0f;
    const auto check = [&](int x0, int y0, bool vertical, int qa, int qb) {
        if (!qa || !qb || qa == qb) return;
        const int c = std::max(qa, qb), f = std::min(qa, qb);
        const auto at = [&](int k) { return vertical ? std::make_pair(x0, y0 + k) : std::make_pair(x0 + k, y0); };
        for (int k = f; k < C; k += f) {
            if (k % c == 0) continue;
            const int k0 = k / c * c;
            const auto a = top.find(at(k0)), b = top.find(at(k0 + c)), v = top.find(at(k));
            if (a == top.end() || b == top.end() || v == top.end()) continue;
            const float t = float(k - k0) / float(c);
            const float gap = std::fabs(v->second - (a->second * (1.0f - t) + b->second * t));
            ++seams;
            cracks += gap > 0.01f ? 1 : 0;
            most = std::max(most, gap);
        }
    };
    for (int oy = start; oy < g.height + R; oy += C)
        for (int ox = start; ox < g.width + R; ox += C) {
            const int q = outskirts::quadStepOf(g.width, g.height, R, ox, oy);
            if (!q) continue;
            check(ox + C, oy, true, q, outskirts::quadStepOf(g.width, g.height, R, ox + C, oy));
            check(ox, oy + C, false, q, outskirts::quadStepOf(g.width, g.height, R, ox, oy + C));
        }
    CHECK(seams > 100);
    CHECK(cracks == 0);
    CHECK(most < 0.01f);
}

// 3.0.27-beta.35 (TestHD 18.12 over gef_fild13 on .33: a thin step running diagonally off a corner of the ring's land
// where it meets the lake - the far ground eased smooth there since .33, the land past the ring not; census: the step
// there 10 by the corner, 29 four cells out, 39 six): the land eased to the ring's edge without a crease up a concave
// corner's bisector - the nearest edge's height jumped there where two edges level at the corner part along it
TEST(outskirts_the_land_by_a_corner_of_the_ring_smooth) {
    const gnd::Ground g = groundOf();  // 16 x 16 at -20
    outskirts::Options o;
    o.relief = false;
    // the ring's land round a corner at 40, 40: east of it flat at 10; south of it 10 by the corner, falling 9 a
    // cell west of it to -80 and flat on (as gef_fild13's corner by the lake)
    o.covered = [](int x, int y) { return x >= 40 || y >= 40; };
    o.ringHeight = [](int x, int y) {
        if (x >= 40) return 10.0f;
        return y >= 40 ? std::max(10.0f - 9.0f * float(40 - x), -80.0f) : std::nanf("");
    };
    const int x0 = 22, y0 = 22, n = 19;  // corners 22 .. 40 both ways
    const std::vector<float> h = outskirts::heightsOf(g, o, x0, y0, x0 + n - 1, y0 + n - 1);
    CHECK(h.size() == size_t(n) * size_t(n));
    if (h.size() != size_t(n) * size_t(n)) return;
    const auto at = [&](int x, int y) { return h[size_t(y - y0) * size_t(n) + size_t(x - x0)]; };
    float most = 0.0f;
    for (int y = y0; y < 39; ++y)  // corners off the ring's land, side by side
        for (int x = x0; x < 39; ++x)
            most = std::max({most, std::fabs(at(x, y) - at(x + 1, y)), std::fabs(at(x, y) - at(x, y + 1))});
    CHECK(most < 16.0f);  // from the nearest edge alone: a step up the bisector (43 here; 11 eased)
}

// 3.0.27-beta.59 (F134): by the ring's ground as it is drawn - at each corner of its edge the very height of that,
// not the mean of a cell by it, and on from there as smooth as the edge is
TEST(outskirts_the_land_begins_at_the_rings_own_corners) {
    const gnd::Ground g = groundOf();
    outskirts::Options o;
    o.relief = false;
    o.covered = [](int x, int y) { return x >= 40 && x < 70 && y >= -30 && y < 50; };
    const auto corner = [](int i, int j) {
        return -40.0f - 6.0f * float(i - 40) - 20.0f * std::sin(float(j) * 0.3f);
    };
    o.ringHeight = [&](int x, int y) {
        if (!o.covered(x, y)) return std::nanf("");
        return 0.25f * (corner(x, y) + corner(x + 1, y) + corner(x, y + 1) + corner(x + 1, y + 1));
    };
    o.ringEdge = [&](int x, int y) {
        return x >= 40 && x <= 70 && y >= -30 && y <= 50 ? corner(x, y) : std::nanf("");
    };
    const std::vector<float> h = outskirts::heightsOf(g, o, 20, -30, 40, 50);
    const auto at = [&h](int x, int y) { return h[size_t(y + 30) * 21u + size_t(x - 20)]; };
    float off = 0.0f, bump = 0.0f, edge = 0.0f;
    for (int y = -30; y <= 50; ++y) off = std::max(off, std::fabs(at(40, y) - corner(40, y)));
    CHECK(off < 0.01f);
    for (int y = -28; y <= 48; ++y)
        for (int x = 30; x <= 40; ++x) {
            const float turn = std::fabs(at(x, y - 1) - 2.0f * at(x, y) + at(x, y + 1));
            (x == 40 ? edge : bump) = std::max(x == 40 ? edge : bump, turn);
        }
    CHECK(bump <= edge + 0.01f);  // no sharper across than the edge itself
}

// (3.0.27-beta.59, F134; ve_fild07 looking south on TestHD 23.12: by our own lids dashes of a wall .15 high) near the
// water's level too, where the ease is not whole a cell on: the land over the ring's shore begins at that shore
TEST(outskirts_the_land_begins_at_the_rings_shore) {
    gnd::Ground g = groundOf();
    for (gnd::Cell& c : g.cells)
        for (float& h : c.h) h = -12.0f;
    outskirts::Options o;
    o.relief = false, o.water = true, o.waterLevel = 10.0f;
    o.holeSea = [](int, int) { return 0.25f; };  // a hole of the sheet by a sea's map: its bed's share
    o.covered = [](int x, int y) { return x >= 40 && x < 70 && y >= -30 && y < 50; };
    const auto corner = [](int j) { return 9.0f + 0.5f * std::sin(float(j) * 0.3f); };  // .5 to 1.5 over the water
    o.ringHeight = [&](int x, int y) {
        return o.covered(x, y) ? 0.5f * (corner(y) + corner(y + 1)) : std::nanf("");
    };
    o.ringEdge = [&](int x, int y) {
        return x >= 40 && x <= 70 && y >= -30 && y <= 50 ? corner(y) : std::nanf("");
    };
    const std::vector<float> h = outskirts::heightsOf(g, o, 20, -30, 40, 50);
    const auto at = [&h](int x, int y) { return h[size_t(y + 30) * 21u + size_t(x - 20)]; };
    float off = 0.0f, step = 0.0f;
    for (int y = -30; y <= 50; ++y) {
        off = std::max(off, std::fabs(at(40, y) - corner(y)));
        for (int x = 24; x < 40; ++x) step = std::max(step, std::fabs(at(x + 1, y) - at(x, y)));
        CHECK(at(24, y) < 8.0f);  // the land beside it over it
    }
    CHECK(off < 0.01f);
    CHECK(step < 2.0f);  // no wall a cell on instead
}

// (3.0.27-beta.59, F134; cmd_fild08's north by the river, in the offline tool's picture: a crest up to 40 over the
// land on both its sides) by the edges it touches alone: not through our own ground by a lid's inner corner behind it
TEST(outskirts_the_land_by_our_ground_not_by_the_lids_behind_it) {
    gnd::Ground g = groundOf();
    for (gnd::Cell& c : g.cells)
        for (float& h : c.h) h = 40.0f;
    // the lids: the top row's 9 to 12, 7 to 12 of the one under it - our own ground over its first two
    const auto lid = [](int x, int y) { return y >= 14 && y < 16 && x < 13 && x >= (y == 15 ? 9 : 7); };
    std::vector<uint8_t> lids(256, 0);
    for (int i = 0; i < 256; ++i) lids[size_t(i)] = lid(i % 16, i / 16) ? 1 : 0;
    const auto corner = [](int j) { return j >= 16 ? 40.0f : -20.0f; };
    outskirts::Options o;
    o.relief = false;
    o.lids = &lids;
    o.covered = lid;
    o.ringHeight = [&](int x, int y) { return lid(x, y) ? 0.5f * (corner(y) + corner(y + 1)) : std::nanf(""); };
    o.ringEdge = [&](int x, int y) {
        const bool by = lid(x, y) || lid(x - 1, y) || lid(x, y - 1) || lid(x - 1, y - 1);
        return by ? corner(y) : std::nanf("");
    };
    const std::vector<float> h = outskirts::heightsOf(g, o, 0, 16, 16, 20);
    for (int y = 17; y <= 20; ++y)
        for (int x = 0; x <= 16; ++x) CHECK(std::fabs(h[size_t(y - 16) * 17u + size_t(x)] - 40.0f) < 1.0f);
}

// 3.0.27-beta.35 (the census of the first try: the ease's carried height relaxed whole bent the first row off the
// ring's land away from it - gef_fild07: steps over 20 from its edge 0 -> 18, the most 19 -> 35): a bumpy edge's
// bumps carried straight out as before - the first row off the ring's land by the land's own height
TEST(outskirts_the_first_row_past_the_ring_keeps_its_edge) {
    const gnd::Ground g = groundOf();
    outskirts::Options o;
    o.relief = false;
    o.covered = [](int x, int) { return x >= 40; };
    o.ringHeight = [](int x, int y) { return x >= 40 ? ((y + 99) / 3 % 2 ? 40.0f : 10.0f) : std::nanf(""); };
    const int y0 = -30, n = 61;
    const std::vector<float> h = outskirts::heightsOf(g, o, 39, y0, 40, y0 + n - 1);
    CHECK(h.size() == size_t(n) * 2);
    if (h.size() != size_t(n) * 2) return;
    float most = 0.0f;
    for (int k = 0; k < n; ++k) most = std::max(most, std::fabs(h[size_t(k) * 2] - h[size_t(k) * 2 + 1]));
    CHECK(most < 3.0f);  // its bumps of 30 smoothed off at once: a fold along the edge
}

// 3.0.27-beta.36 (TestHD 18.12 on .35 over gef_fild13's NE corner: teeth along the foot of the land past the ring
// easing down off Geffen's edge to the lake - the foot ran on a slant across quads all split on their other diagonal,
// one triangle of each on the slope and one off it): a quad's two triangles split along its flatter diagonal - a
// crease on a slant held by the triangles' edges
TEST(outskirts_a_slanted_crease_held_by_the_quads_split) {
    const gnd::Ground g = groundOf();  // 16 x 16 at -20
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.relief = false;
    o.farGround = [](int x, int y, outskirts::FarPoint& p) {  // the next maps' land flat, a slope up past y = x + 64
        p.height = -12.0f * float(std::max(0, y - x - 64));
        p.share = 1.0f;
        return true;
    };
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    size_t near = 0, across = 0;
    for (const terrain::Batch& b : m.batches)
        for (uint32_t k = 0; k + 2 < b.indexCount; k += 3) {
            float s[3], gx[3], gy[3];
            for (int c = 0; c < 3; ++c) {
                const terrain::Vertex& v = m.vertices[b.firstVertex + m.indices[b.firstIndex + k + uint32_t(c)]];
                gx[c] = v.pos[0] / g.zoom + 8.0f, gy[c] = v.pos[2] / g.zoom + 8.0f;
                s[c] = gy[c] - gx[c] - 64.0f;  // which side of the crease
            }
            const float area = (gx[1] - gx[0]) * (gy[2] - gy[0]) - (gx[2] - gx[0]) * (gy[1] - gy[0]);
            if (std::fabs(area) < 1e-3f) continue;  // a skirt's (upright)
            const float lo = std::min({s[0], s[1], s[2]}), hi = std::max({s[0], s[1], s[2]});
            if (lo > 0.5f || hi < -0.5f) continue;  // wholly on one side, not touching it
            ++near;
            across += lo < -0.5f && hi > 0.5f ? 1 : 0;
        }
    CHECK(near > 50);
    CHECK(across == 0);
}

// 3.0.27-beta.45 (cmd_fild08's north edge, TestHD 22.12: the hill between two neighbours in stripes - our edge's
// cliffs, its sand's rim, the river's dark bed each laid straight out as a carpet; from above cliffs' tiles over the
// whole land west and north of the map): a picture the land may be covered in - its opposite edges alike (laid side by
// side no seam between), no large blots (a rim of two grounds, a cliff's crest)
namespace {
std::vector<uint32_t> pictureOf(int side, const std::function<float(int, int)>& light) {
    std::vector<uint32_t> px(size_t(side) * size_t(side));
    uint32_t dice = 12345u;
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            dice = dice * 1664525u + 1013904223u;  // a grain of its own, as sand's and grass's
            const float v = std::clamp(light(x, y) + float(int(dice >> 24) - 128) * 0.15f, 0.0f, 255.0f);
            const uint32_t c = uint32_t(v);
            px[size_t(y) * size_t(side) + size_t(x)] = 0xFF000000u | c << 16 | (c * 3 / 4) << 8 | c / 2;
        }
    return px;
}
}  // namespace

TEST(outskirts_a_plain_picture_told_by_its_texels) {
    const auto plain = [](int side, const std::function<float(int, int)>& light) {
        const std::vector<uint32_t> px = pictureOf(side, light);
        return outskirts::plainPicture(px.data(), side, side);
    };
    CHECK(plain(64, [](int, int) { return 150.0f; }));   // sand
    CHECK(plain(256, [](int, int) { return 150.0f; }));  // of any size
    CHECK(!plain(64, [](int x, int) { return x < 32 ? 90.0f : 180.0f; }));  // half one ground, half another
    CHECK(!plain(64, [](int, int y) { return 100.0f + float(y); }));        // darker towards one edge
    CHECK(!plain(64, [](int x, int y) {  // its edges alike, a blot in its middle
        return std::hypot(float(x) - 32.0f, float(y) - 32.0f) < 22.0f ? 90.0f : 180.0f;
    }));
    CHECK(!outskirts::plainPicture(nullptr, 64, 64));  // none read
    const uint32_t one = 0xFF808080u;
    CHECK(outskirts::plainPicture(&one, 1, 1));
}

namespace {
// 60 x 60 cells of sand (0) at 0; two strips straight to the north edge: cliffs (1) at columns 20-27, a river's bed (2)
// at 32-37, 30 deep
gnd::Ground stripedGround() {
    gnd::Ground g;
    g.width = g.height = 60;
    g.zoom = 10.0f;
    g.textures = {"sand.bmp", "cliff.bmp", "bed.bmp"};
    gnd::Lightmap l{};
    for (int i = 0; i < 64; ++i) l.brightness[i] = 200;
    g.lightmaps.push_back(l);
    for (int t = 0; t < 3; ++t) {
        gnd::Surface s;
        s.u[0] = 0.0f, s.u[1] = 0.25f, s.u[2] = 0.0f, s.u[3] = 0.25f;
        s.v[0] = 0.0f, s.v[1] = 0.0f, s.v[2] = 0.25f, s.v[3] = 0.25f;
        s.texture = int16_t(t);
        s.lightmap = 0;
        g.surfaces.push_back(s);
    }
    for (int y = 0; y < 60; ++y)
        for (int x = 0; x < 60; ++x) {
            gnd::Cell c;
            c.top = x >= 20 && x < 28 ? 1 : x >= 32 && x < 38 ? 2 : 0;
            for (float& h : c.h) h = c.top == 2 ? 30.0f : 0.0f;
            g.cells.push_back(c);
        }
    return g;
}
// how much of each picture shows at a place (its texture's number, its share)
using Shares = std::map<int, float>;
float shareOf(const Shares& s, int texture) {
    const auto it = s.find(texture);
    return it == s.end() ? 0.0f : it->second;
}
// a flat triangle of the land as the renderer draws it - the picture drawn whole, then those laid over it softly
// (terrain::kSoft) in their textures' order, each by its corners' alpha
struct Worn {
    size_t chunk = 0;
    const terrain::Vertex* v[3] = {};                     // the whole one's
    std::vector<std::pair<int, std::array<float, 3>>> by;  // a texture, its alpha at each corner
    Shares at(float a, float b, float c) const {  // of the corners' weights
        Shares s;
        for (const auto& p : by) {
            const float alpha = p.second[0] * a + p.second[1] * b + p.second[2] * c;
            for (auto& one : s) one.second *= 1.0f - alpha;
            s[p.first] += alpha;
        }
        return s;
    }
};
// each flat triangle of the mesh drawn whole with those over it; `odd` counts the soft ones over none and those out of
// order
std::vector<Worn> wornOf(const terrain::Mesh& m, size_t* odd = nullptr) {
    std::vector<Worn> out;
    for (size_t k = 0; k < m.chunks.size(); ++k) {
        const terrain::Chunk& ch = m.chunks[k];
        std::map<std::array<float, 9>, size_t> whole;  // a chunk's triangle by its corners' places
        for (uint32_t n = ch.firstBatch; n < ch.firstBatch + ch.batchCount; ++n) {
            const terrain::Batch& b = m.batches[n];
            if (b.layer == terrain::kRim) continue;  // 3.0.27-beta.53: the ground's own over the land's
            for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
                const terrain::Vertex* v[3];
                std::array<float, 9> key;
                for (int c = 0; c < 3; ++c) {
                    v[c] = &m.vertices[b.firstVertex + m.indices[i + uint32_t(c)]];
                    for (int a = 0; a < 3; ++a) key[size_t(c * 3 + a)] = v[c]->pos[a];
                }
                const float ax = v[1]->pos[0] - v[0]->pos[0], az = v[1]->pos[2] - v[0]->pos[2];
                const float bx = v[2]->pos[0] - v[0]->pos[0], bz = v[2]->pos[2] - v[0]->pos[2];
                if (std::fabs(ax * bz - az * bx) < 1.0f) continue;  // upright: a skirt or a curtain
                const auto it = whole.find(key);
                if (b.layer == terrain::kGround) {
                    if (it != whole.end() && odd) ++*odd;  // drawn whole twice
                    whole[key] = out.size();
                    out.push_back({k, {v[0], v[1], v[2]}, {{b.texture, {1.0f, 1.0f, 1.0f}}}});
                    continue;
                }
                if (b.layer != terrain::kSoft || it == whole.end() || out[it->second].by.back().first >= b.texture) {
                    if (odd) ++*odd;
                    continue;
                }
                std::array<float, 3> alpha;
                for (int c = 0; c < 3; ++c) alpha[size_t(c)] = float(v[c]->color >> 24) / 255.0f;
                out[it->second].by.push_back({b.texture, alpha});
            }
        }
    }
    return out;
}
// each flat triangle of the land: its middle (cells from the map's corner), its lowest and highest corner, its
// pictures' shares there
void eachTriangle(const terrain::Mesh& m, const gnd::Ground& g,
                  const std::function<void(float x, float y, float low, float high, const Shares& worn)>& take) {
    const float third = 1.0f / 3.0f;
    for (const Worn& w : wornOf(m))
        take((w.v[0]->pos[0] + w.v[1]->pos[0] + w.v[2]->pos[0]) / 3.0f / g.zoom + 0.5f * float(g.width),
             (w.v[0]->pos[2] + w.v[1]->pos[2] + w.v[2]->pos[2]) / 3.0f / g.zoom + 0.5f * float(g.height),
             std::max({w.v[0]->pos[1], w.v[1]->pos[1], w.v[2]->pos[1]}),  // up along -y
             std::min({w.v[0]->pos[1], w.v[1]->pos[1], w.v[2]->pos[1]}), w.at(third, third, third));
}
}  // namespace

// the land past the edges in the plain pictures of the edge's dry cells - never a cliff's or a rim's laid out as a
// carpet, nor a river's bed over dry land; under the water the bed's own
TEST(outskirts_the_land_in_plain_pictures_of_the_dry_edge) {
    const gnd::Ground g = stripedGround();
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 10.0f;  // up along -y: the sand over it, the river's bed under
    o.plain = {1, 0, 1};   // the cliff's not plain
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    std::vector<std::array<float, 2>> wet;  // the bed's triangles
    eachTriangle(m, g, [&](float x, float y, float low, float, const Shares&) {
        if (low >= o.waterLevel - 1.0f) wet.push_back({x, y});
    });
    size_t dry = 0, dryOther = 0, bed = 0, bedOther = 0, cliff = 0;
    eachTriangle(m, g, [&](float x, float y, float low, float high, const Shares& worn) {
        cliff += shareOf(worn, 1) > 0.0f ? 1 : 0;
        // 3.0.27-beta.46: the two softly over each other by the water's edge alone
        const bool byWater = std::any_of(wet.begin(), wet.end(), [x, y](const std::array<float, 2>& w) {
            return std::fabs(w[0] - x) < 8.0f && std::fabs(w[1] - y) < 8.0f;
        });
        if (!byWater && low < o.waterLevel - 1.0f) ++dry, dryOther += shareOf(worn, 0) < 0.999f ? 1 : 0;
        if (y > 60.0f && y < 61.0f && x > 34.0f && x < 36.0f && high > o.waterLevel + 1.0f)
            ++bed, bedOther += shareOf(worn, 2) < 0.75f ? 1 : 0;
    });
    CHECK(!wet.empty());
    CHECK(dry > 1000 && dryOther == 0);
    CHECK(bed > 0 && bedOther == 0);
    CHECK(cliff == 0);
}

// a plain strip's picture (a road, a meadow's tongue) by the edge as there, gone within a couple of its widths: the
// cells asked round the land's place the further from the edge the further round
TEST(outskirts_a_narrow_strips_picture_dies_out) {
    gnd::Ground g = stripedGround();
    for (gnd::Cell& c : g.cells) {
        for (float& h : c.h) h = 0.0f;
        if (c.top == 2) c.top = 0;
    }
    outskirts::Options o;
    o.plain = {1, 1, 1};
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    size_t by = 0, byStrip = 0, far = 0, farStrip = 0;
    eachTriangle(m, g, [&](float x, float y, float, float, const Shares& worn) {
        if (y > 60.0f && y < 61.0f && x > 23.0f && x < 25.0f) ++by, byStrip += shareOf(worn, 1) > 0.75f ? 1 : 0;
        if (y > 60.0f + 32.0f) ++far, farStrip += shareOf(worn, 1) > 0.0f ? 1 : 0;
    });
    CHECK(by > 0 && byStrip == by);
    CHECK(far > 1000 && farStrip == 0);
}

// a town's paving, the most of its map, 14 cells in from a meadow round it: the land past it the meadow's however far
// (the windows wide enough to take the town in ask the ground by the edge alone), a map all wet by its edge its bed's
TEST(outskirts_the_lands_picture_by_the_edge_not_the_towns) {
    gnd::Ground g = stripedGround();
    g.width = g.height = 120;
    g.cells.assign(120 * 120, gnd::Cell{});
    for (int y = 0; y < 120; ++y)
        for (int x = 0; x < 120; ++x) {
            gnd::Cell& c = g.cells[size_t(y) * 120 + size_t(x)];
            c.top = x >= 14 && y >= 14 && x < 106 && y < 106 ? 0 : 2;  // the paving (8464), the meadow (5936)
            for (float& h : c.h) h = 0.0f;
        }
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 10.0f;
    o.plain = {1, 1, 1};
    const auto wornBesides = [&](int meadow) {
        const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
        size_t other = 0, all = 0;
        eachTriangle(m, g, [&](float, float, float, float, const Shares& worn) {
            ++all, other += worn.size() != 1 || shareOf(worn, meadow) < 1.0f ? 1 : 0;
        });
        CHECK(all > 1000);
        return other;
    };
    CHECK(wornBesides(2) == 0);
    for (gnd::Cell& c : g.cells)  // the meadow under the water: a moat's bed (geffen), the land past it no paving
        if (c.top == 2)
            for (float& h : c.h) h = 12.0f;
    CHECK(wornBesides(2) == 0);
}

// a field's edge all cliffs (no plain picture) but a town's paving in four rows of one side (prt_fild08's north): the
// cliffs count for the plain ground nearest to them - the land past the other sides the field's meadow, not the paving
TEST(outskirts_a_cliffs_cell_counts_for_the_ground_by_it) {
    gnd::Ground g = stripedGround();
    g.width = g.height = 120;
    g.cells.assign(120 * 120, gnd::Cell{});
    for (int y = 0; y < 120; ++y)
        for (int x = 0; x < 120; ++x) {
            gnd::Cell& c = g.cells[size_t(y) * 120 + size_t(x)];
            const bool cliffs = x < 12 || y < 12 || x >= 108 || y >= 108;
            c.top = y >= 116 ? 0 : cliffs ? 1 : 2;  // the paving, the cliffs, the meadow
        }
    outskirts::Options o;
    o.plain = {1, 0, 1};
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    size_t south = 0, southPaved = 0, north = 0, northPaved = 0, far = 0, farPaved = 0;
    eachTriangle(m, g, [&](float x, float y, float, float, const Shares& worn) {
        const float paved = shareOf(worn, 0);
        if (y < -1.0f && x > 0.0f && x < 120.0f) ++south, southPaved += paved > 0.0f ? 1 : 0;
        if (y > 120.0f && y < 121.0f && x > 20.0f && x < 100.0f) ++north, northPaved += paved > 0.75f ? 1 : 0;
        if (y > 120.0f + 220.0f) ++far, farPaved += paved > 0.0f ? 1 : 0;
    });
    CHECK(south > 1000 && southPaved == 0);
    CHECK(north > 0 && northPaved == north);  // by the paving itself its own
    CHECK(far > 100 && farPaved == 0);
}

// a paving in the very rows and columns a sparse count asks (each 16th): four rows of one side of a big field, its
// meadow of three grasses mixed - the far land no paving
TEST(outskirts_a_narrow_strip_counts_for_its_cells_alone) {
    gnd::Ground g = stripedGround();
    g.textures.push_back("ground\\grass2.bmp");  // 3
    g.textures.push_back("ground\\grass3.bmp");  // 4
    for (const int t : {3, 4}) {
        gnd::Surface s = g.surfaces[2];
        s.texture = int16_t(t);
        g.surfaces.push_back(s);
    }
    g.width = g.height = 200;
    g.cells.assign(200 * 200, gnd::Cell{});
    for (int y = 0; y < 200; ++y)
        for (int x = 0; x < 200; ++x)
            g.cells[size_t(y) * 200 + size_t(x)].top = y >= 190 && y < 196 ? 0 : 2 + (x + y) % 3;
    outskirts::Options o;
    o.plain = {1, 1, 1, 1, 1};
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    size_t far = 0, paved = 0;
    eachTriangle(m, g, [&](float x, float y, float, float, const Shares& worn) {
        if (y > -150.0f && x > -150.0f && y < 350.0f && x < 350.0f) return;
        ++far, paved += shareOf(worn, 0) > 0.0f ? 1 : 0;
    });
    CHECK(far > 1000);
    CHECK(paved == 0);
}

// no plain picture on the map at all (a town's edge all rims and walls): its most common dry one, as before - never
// none (every quad left out)
TEST(outskirts_no_plain_picture_at_all) {
    const gnd::Ground g = stripedGround();
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 10.0f;
    o.plain = {0, 0, 0};
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    size_t all = 0, none = 0;
    eachTriangle(m, g, [&](float, float, float, float, const Shares& worn) {
        ++all, none += worn.empty() || worn.begin()->first < 0 ? 1 : 0;
    });
    outskirts::Options as = o;
    as.plain.clear();
    const terrain::Mesh before = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, as);
    size_t allBefore = 0;
    eachTriangle(before, g, [&](float, float, float, float, const Shares&) { ++allBefore; });
    CHECK(all > 1000 && none == 0 && all == allBefore);
}

namespace {
// 60 x 60 cells flat at 0, a picture west of column `split`, another east of it, the two with nothing between them
gnd::Ground halvesGround(int split) {
    gnd::Ground g = stripedGround();
    g.textures = {"grass.bmp", "sand.bmp"};
    g.surfaces.pop_back();
    for (int y = 0; y < 60; ++y)
        for (int x = 0; x < 60; ++x) {
            gnd::Cell& c = g.cells[size_t(y) * 60 + size_t(x)];
            c.top = x < split ? 0 : 1;
            for (float& h : c.h) h = 0.0f;
        }
    return g;
}
// the shares at each corner of the land's triangles by the corner's place (cells from the map's first corner), a
// triangle's each; `apart`: the most two triangles meeting at one differ by
std::map<std::pair<int, int>, Shares> sharesAtCorners(const terrain::Mesh& m, const gnd::Ground& g, float& apart) {
    std::map<std::pair<int, int>, Shares> at;
    apart = 0.0f;
    for (const Worn& w : wornOf(m))
        for (int k = 0; k < 3; ++k) {
            const std::pair<int, int> place{int(std::lround(w.v[k]->pos[0] / g.zoom + 0.5f * float(g.width))),
                                            int(std::lround(w.v[k]->pos[2] / g.zoom + 0.5f * float(g.height)))};
            const Shares s = w.at(k == 0 ? 1.0f : 0.0f, k == 1 ? 1.0f : 0.0f, k == 2 ? 1.0f : 0.0f);
            const auto was = at.emplace(place, s);
            if (was.second) continue;
            const Shares& first = was.first->second;
            for (const Shares* one : {&s, &first})
                for (const auto& p : *one)
                    apart = std::max(apart, std::fabs(shareOf(s, p.first) - shareOf(first, p.first)));
        }
    return at;
}
}  // namespace

// 3.0.27-beta.46 (cmd_fild08's north slope, Hugel's north plain: the land's two pictures in a hard border of steps a
// quad high): one softly over the other - the lowest with a share at any of a quad's corners drawn whole, each next
// over it by its corners' alpha; where triangles meet, within a chunk or on its edges, the same shares of each
TEST(outskirts_two_pictures_of_the_land_softly_over_each_other) {
    const gnd::Ground g = halvesGround(30);
    outskirts::Options o;
    o.patches = false;  // 3.0.27-beta.67: a picture in one piece, what is told here (test_land_patches: in patches)
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    size_t odd = 0;
    const std::vector<Worn> worn = wornOf(m, &odd);
    CHECK(odd == 0);  // each soft one over a whole one of the same corners, by its texture's number after it
    size_t two = 0;
    for (const Worn& w : worn) two += w.by.size() == 2 ? 1 : 0;
    CHECK(two > 100 && two < worn.size() / 4);  // where they meet alone
    float apart = 0.0f;
    const std::map<std::pair<int, int>, Shares> at = sharesAtCorners(m, g, apart);
    CHECK(apart < 0.02f);
    // north of the edge, a cell off: from the one to the other over some cells, never a step of half or more a cell
    float before = 0.0f, most = 0.0f;
    int between = 0;
    for (int x = 0; x <= 60; ++x) {
        const auto it = at.find({x, 61});
        CHECK(it != at.end());
        if (it == at.end()) continue;
        const float sand = shareOf(it->second, 1);
        CHECK(std::fabs(shareOf(it->second, 0) + sand - 1.0f) < 0.01f);
        if (x) most = std::max(most, sand - before);
        between += sand > 0.05f && sand < 0.95f ? 1 : 0;
        before = sand;
    }
    CHECK(shareOf(at.at({4, 61}), 0) > 0.999f && shareOf(at.at({56, 61}), 1) > 0.999f);
    CHECK(between >= 4 && between <= 9 && most < 0.4f);
}

// 3.0.27-beta.62 (F152; gef_fild06, glast_01 from above: the lands' borders out to the horizon as if cut by a knife):
// far off the one goes over into the other over more cells, by the ground as sharply as ever
TEST(outskirts_two_pictures_of_the_land_softer_far_off) {
    gnd::Ground g = halvesGround(30);
    g.width = 400;  // the halves' border at 200, as far as the widest window goes each way
    g.cells.assign(400 * 60, g.cells[0]);
    for (size_t at = 0; at < g.cells.size(); ++at) g.cells[at].top = at % 400 < 200 ? 0 : 1;
    outskirts::Options o;
    o.patches = false;  // 3.0.27-beta.67: a picture in one piece, what is told here (test_land_patches: in patches)
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    float apart = 0.0f;
    const std::map<std::pair<int, int>, Shares> at = sharesAtCorners(m, g, apart);
    CHECK(apart < 0.02f);
    const auto between = [&](int y, float& steepest) {  // cells from the one to the other along that row
        int first = 1000, last = -1000, was = -1000;
        float before = 0.0f;
        for (int x = 0; x <= 400; ++x) {
            const auto it = at.find({x, y});
            if (it == at.end()) continue;
            const float sand = shareOf(it->second, 1);
            if (sand > 0.05f) first = std::min(first, x);
            if (sand < 0.95f) last = std::max(last, x);
            if (was > -1000) steepest = std::max(steepest, std::fabs(sand - before) / float(x - was));
            was = x, before = sand;
        }
        return last - first;
    };
    float nearSteep = 0.0f, farSteep = 0.0f;
    const int by = between(61, nearSteep), off = between(60 + 160, farSteep);
    CHECK(by >= 4 && by <= 10);
    CHECK(off >= 24 && farSteep < 0.08f);
}

// what a town's makers built - paving, planks, a hall's floor - by the names of the game's own pictures; a town's
// meadow or a desert city's rock none
TEST(outskirts_a_built_floor_told_by_its_name) {
    const std::string floor = "\xC7\xCA\xB5\xE5\xB9\xD9\xB4\xDA\\";  // the folder of the ground's pictures
    const std::string paving = floor + "prt_\xB5\xB5\xBD\xC3" "02.bmp";
    const std::vector<std::string> built = {
        paving, floor + "gef_01.bmp", floor + "GEF_02.BMP", floor + "glst-cstle9.bmp",
        floor + "\xC1\xDF\xB1\xB9\xB9\xD9\xB4\xDA" "11.bmp", "\xB1\xE2\xC5\xB8\xB8\xB6\xC0\xBB\\aru_sinwall09.bmp",
        floor + "\xB6\xF3\xC7\xEF\xBD\xC5\xC0\xFC\xB9\xD9\xB4\xDA_07.bmp"};
    for (const std::string& name : built) CHECK(outskirts::builtTexture(name));
    const std::vector<std::string> grown = {
        floor + "prt_\xC3\xCA\xBF\xF8" "01.bmp", floor + "\xBB\xE7\xB8\xB7\xB5\xB5\xBD\xC3_08.bmp",
        floor + "\xB1\xE2\xBE\xF7\xB5\xB5\xBD\xC3\xC7\xCA\xB5\xE5" "04.bmp",
        floor + "\xB1\xE2\xBE\xF7\xB5\xB5\xBD\xC3\xB8\xB6\xC0\xBB" "03.bmp",
        floor + "\xC1\xDF\xB1\xB9\xB9\xD9\xB4\xDA" "06.bmp", "backside.bmp", ""};
    for (const std::string& name : grown) CHECK(!outskirts::builtTexture(name));
    // the land past our own edge: in the grass, though the edge is paved nearly all round; paved where nothing else
    // is
    gnd::Ground g = halvesGround(30);
    g.textures = {"grass.bmp", paving};
    for (size_t at = 0; at < g.cells.size(); ++at) g.cells[at].top = at % 60 == 7 ? 0 : 1;
    const auto paved = [&](const gnd::Ground& of) {
        outskirts::Options o;
        const terrain::Mesh land = outskirts::build(of, terrain::lightmapAtlas(of), terrain::Sun{}, o);
        size_t cells = 0, all = 0;
        eachTriangle(land, of, [&](float, float, float, float, const Shares& worn) {
            ++all, cells += shareOf(worn, 1) > 0.01f ? 1 : 0;
        });
        return all ? float(cells) / float(all) : -1.0f;
    };
    CHECK_EQ(paved(g), 0.0f);
    g.textures[0] = "backside.bmp";
    CHECK_EQ(paved(g), 1.0f);
}

// where a chunk's quads are twice as wide as the next one's: a corner between two of the wide ones' on that line its
// shares and its light between theirs - no line of another picture or shade along it
TEST(outskirts_two_quad_sizes_meet_in_one_look) {
    const gnd::Ground g = halvesGround(30);
    outskirts::Options o;
    o.patches = false;  // 3.0.27-beta.67: a picture in one piece, what is told here (test_land_patches: in patches)
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    float apart = 0.0f;
    const std::map<std::pair<int, int>, Shares> at = sharesAtCorners(m, g, apart);
    std::map<std::pair<int, int>, const terrain::Vertex*> any;
    float shades = 0.0f, normals = 0.0f;  // the most apart at one corner
    for (const Worn& w : wornOf(m))
        for (const terrain::Vertex* v : w.v) {
            const std::pair<int, int> place{int(std::lround(v->pos[0] / g.zoom + 30.0f)),
                                            int(std::lround(v->pos[2] / g.zoom + 30.0f))};
            const auto was = any.emplace(place, v);
            const terrain::Vertex& f = *was.first->second;
            shades = std::max(shades, std::fabs(float(v->color & 0xFFu) - float(f.color & 0xFFu)));
            for (int a = 0; a < 3; ++a) normals = std::max(normals, std::fabs(v->normal[a] - f.normal[a]));
        }
    CHECK(shades <= 1.0f);
    CHECK(normals < 0.01f);
    // the line past the south edge between quads of one cell and of two: 60 rounded up to the chunks' 64, 96
    int lines = 0, checked = 0;
    float off = 0.0f, dim = 0.0f;
    for (int y = 64; y < 60 + o.ring; y += outskirts::kChunkCells) {
        const int near = outskirts::quadStepOf(60, 60, o.ring, 0, y - outskirts::kChunkCells);
        const int wide = outskirts::quadStepOf(60, 60, o.ring, 0, y);
        if (!near || !wide || near == wide) continue;
        ++lines;
        for (int x = 0; x < 64; x += near) {
            if (x % wide == 0) continue;
            const int x0 = x / wide * wide;
            const float t = float(x - x0) / float(wide);
            const auto here = at.find({x, y}), a = at.find({x0, y}), b = at.find({x0 + wide, y});
            CHECK(here != at.end() && a != at.end() && b != at.end());
            if (here == at.end() || a == at.end() || b == at.end()) continue;
            const float mid = shareOf(a->second, 1) * (1.0f - t) + shareOf(b->second, 1) * t;
            off = std::max(off, std::fabs(shareOf(here->second, 1) - mid));
            const auto shade = [&](int px) { return float(any.at({px, y})->color & 0xFFu); };
            dim = std::max(dim, std::fabs(shade(x) - (shade(x0) * (1.0f - t) + shade(x0 + wide) * t)));
            ++checked;
        }
    }
    CHECK(lines == 4 && checked == 60);
    CHECK(off < 0.02f);
    CHECK(dim <= 1.5f);
}

// the ground's pictures under the land's own names (Options::landTextures: drawn again and again, the map's cells'
// clamped at their edges as the game's); the next maps' by their own numbers
TEST(outskirts_the_lands_names_for_its_pictures) {
    const gnd::Ground g = halvesGround(30);
    outskirts::Options o;
    const terrain::Mesh plain = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    o.landTextures = 40;
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    CHECK(m.batches.size() == plain.batches.size() && m.vertices.size() == plain.vertices.size());
    size_t rims = 0;
    for (size_t k = 0; k < m.batches.size() && k < plain.batches.size(); ++k) {
        CHECK_EQ(m.batches[k].layer, plain.batches[k].layer);
        const bool rim = m.batches[k].layer == terrain::kRim;  // the ground's cells as the ground has them
        CHECK_EQ(m.batches[k].texture, plain.batches[k].texture + (rim ? 0 : 40));
        rims += rim ? 1 : 0;
    }
    CHECK(rims > 0);
}

// 3.0.27-beta.62 (F152; ve_fild03 from above: its grey rock round the brown fields past it): past a neighbour the
// land in that one's picture, as large as on its ground, past ours in ours, one softly over the other between
TEST(outskirts_past_a_neighbour_the_land_in_its_picture) {
    const gnd::Ground g = halvesGround(60);  // all grass
    gnd::Ground sand = halvesGround(60);
    sand.textures = {"dune.bmp", "sand.bmp"};
    for (gnd::Surface& s : sand.surfaces)
        for (int k = 0; k < 4; ++k) s.u[k] = (k & 1) ? 0.5f : 0.0f, s.v[k] = (k >> 1) ? 0.5f : 0.0f;
    nearring::Piece p;
    p.g = &sand, p.dx = 120.0f;  // our x 60 - 119
    const nearring::Merged ring = nearring::merge(g, {p});
    const int dune = 2;
    CHECK_EQ(ring.g.textures[size_t(dune)], std::string("dune.bmp"));
    const landpictures::Field beside = landpictures::fieldOf(ring, {}, {1, 1, 1}, std::nanf(""), 5u);
    outskirts::Options o;
    o.patches = false;  // 3.0.27-beta.67: a picture in one piece, what is told here (test_land_patches: in patches)
    o.seed = 5u;
    o.covered = [&ring](int x, int y) { return ring.covers(x + ring.ox, y + ring.oy); };
    o.landPictures = &beside;
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    float apart = 0.0f;
    const std::map<std::pair<int, int>, Shares> at = sharesAtCorners(m, g, apart);
    CHECK(apart < 0.02f);
    const auto dunes = [&at](int x, int y) {
        const auto it = at.find({x, y});
        return it == at.end() ? -1.0f : shareOf(it->second, dune);
    };
    for (const int y : {4, 30, 56}) CHECK(dunes(122, y) > 0.999f && std::fabs(dunes(-2, y)) < 0.001f);
    CHECK(dunes(100, 62) > 0.999f && dunes(100, -2) > 0.999f && std::fabs(dunes(20, 62)) < 0.001f);
    float most = 0.0f, before = dunes(30, 62);
    for (int x = 32; x <= 100; x += 2) {
        const float here = dunes(x, 62);
        CHECK(here > -0.001f);
        most = std::max(most, std::fabs(here - before)), before = here;
    }
    CHECK(before > 0.999f && most < 0.7f);  // two cells apart
    // half a picture a cell, as the neighbour's ground has it
    int cells = 0, off = 0;
    for (const terrain::Batch& b : m.batches) {
        if (b.texture != dune || b.layer == terrain::kRim) continue;
        for (size_t i = b.firstIndex; i + 2 < b.firstIndex + b.indexCount; i += 3) {
            const terrain::Vertex& u = m.vertices[b.firstVertex + m.indices[i]];
            const terrain::Vertex& v = m.vertices[b.firstVertex + m.indices[i + 1]];
            const float wide = std::fabs(u.pos[0] - v.pos[0]) / g.zoom;
            if (wide < 0.5f) continue;
            ++cells, off += std::fabs(std::fabs(u.uv[0] - v.uv[0]) - 0.5f * wide) > 0.01f ? 1 : 0;
        }
    }
    CHECK(cells > 100);
    CHECK_EQ(off, 0);
}

// two of its pictures over each other by the way off that neighbour, not off our map: by its edge as sharply as by
// ours
TEST(outskirts_past_a_neighbour_two_pictures_as_by_ours) {
    const gnd::Ground g = halvesGround(60);  // all grass
    gnd::Ground both = halvesGround(60);
    both.textures = {"dune.bmp", "snow.bmp"};
    both.width = 80, both.height = 160;  // our x 60 - 139, y -50 - 109
    both.cells.assign(80 * 160, both.cells[0]);
    for (size_t at = 0; at < both.cells.size(); ++at) both.cells[at].top = at / 80 < 80 ? 0 : 1;
    nearring::Piece p;
    p.g = &both, p.dx = 140.0f;
    const nearring::Merged ring = nearring::merge(g, {p});
    std::vector<uint8_t> plain(ring.g.textures.size(), 1);
    const landpictures::Field beside = landpictures::fieldOf(ring, {}, plain, std::nanf(""), 5u);
    outskirts::Options o;
    o.covered = [&ring](int x, int y) { return ring.covers(x + ring.ox, y + ring.oy); };
    o.landPictures = &beside;
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    float apart = 0.0f;
    const std::map<std::pair<int, int>, Shares> at = sharesAtCorners(m, g, apart);
    const auto between = [&](int x) {  // cells from the one to the other along that column
        int first = 1000, last = -1000;
        for (int y = -40; y <= 100; ++y) {
            const auto it = at.find({x, y});
            if (it == at.end()) continue;
            const float snow = shareOf(it->second, 3);
            if (snow > 0.05f) first = std::min(first, y);
            if (snow < 0.95f) last = std::max(last, y);
        }
        return last - first;
    };
    CHECK(between(144) <= 12);
    CHECK(between(232) >= 24);
}

// the land's own picture and the next maps' over each other as softly, a chunk's own asked once wherever a share of it
// shows
TEST(outskirts_the_next_maps_pictures_softly_over_the_lands) {
    const gnd::Ground g = halvesGround(60);  // all the one picture
    // theirs from a column on, near where the quads are two cells wide and far off where they are eight
    for (const std::array<int, 2>& from : {std::array<int, 2>{104, 8}, std::array<int, 2>{272, 16}}) {
        outskirts::Options o;
        o.patches = false;  // 3.0.27-beta.67: a picture in one piece, what is told here (test_land_patches: in patches)
        o.farTexture = 5;
        o.farGround = [&from](int x, int, outskirts::FarPoint& out) {
            if (x < from[0] - 4) return false;  // the next map far east, a half theirs at its column
            out.height = 0.0f, out.share = std::min(1.0f, float(x - from[0] + 4) / 8.0f), out.light = 1.0f;
            out.albedo[0] = 0.8f, out.albedo[1] = 0.6f, out.albedo[2] = 0.3f;
            return true;
        };
        std::map<std::pair<int, int>, int> asked;
        int next = 100;
        o.farTile = [&](int ox, int oy, float dmin) {
            ++asked[{ox, oy}];
            return outskirts::FarTile{next++, fartiles::texelsOfCell(dmin) * outskirts::kChunkCells};
        };
        const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
        size_t odd = 0;
        const std::vector<Worn> worn = wornOf(m, &odd);
        CHECK(odd == 0);
        for (const auto& a : asked) CHECK(a.second == 1);
        // their share by the way east on the rows by the map, each corner's in any chunk's own
        std::map<int, float> theirs;
        float apart = 0.0f;
        for (const Worn& w : worn)
            for (int k = 0; k < 3; ++k) {
                const int x = int(std::lround(w.v[k]->pos[0] / g.zoom + 30.0f));
                const int y = int(std::lround(w.v[k]->pos[2] / g.zoom + 30.0f));
                if (y < 0 || y > 60) continue;
                const Shares s = w.at(k == 0 ? 1.0f : 0.0f, k == 1 ? 1.0f : 0.0f, k == 2 ? 1.0f : 0.0f);
                float share = 0.0f;
                for (const auto& p : s) share += p.first >= 100 ? p.second : 0.0f;
                const auto was = theirs.emplace(x, share);
                if (!was.second) apart = std::max(apart, std::fabs(was.first->second - share));
            }
        CHECK(apart < 0.02f);
        CHECK(theirs.at(from[0] - from[1]) < 0.001f && theirs.at(from[0] + from[1]) > 0.999f);
        CHECK(theirs.at(from[0]) > 0.3f && theirs.at(from[0]) < 0.7f);
    }
}

// 3.0.27-beta.53 (F107, TestHD 22.12: hu_fild01's grey rock against the grass past its edge along one straight line;
// 16175 of the 32837 cells of the rings' edges so): the land begins in the ground's own cells, mirrored over the edge,
// where its picture there is another - no step of colour, dying out within a few cells
TEST(outskirts_the_land_begins_in_the_grounds_pictures) {
    gnd::Ground g;
    g.width = g.height = 40;
    g.zoom = 10.0f;
    g.textures = {"rock.bmp", "grass.bmp"};
    gnd::Lightmap l{};
    for (uint8_t& b : l.brightness) b = 200;
    g.lightmaps.push_back(l);
    for (int t = 0; t < 2; ++t)
        for (int part = 0; part < 16; ++part) {  // a picture over 4 x 4 cells
            gnd::Surface s;
            for (int k = 0; k < 4; ++k)
                s.u[k] = 0.25f * float(part % 4 + (k & 1)), s.v[k] = 0.25f * float(part / 4 + (k >> 1));
            s.texture = int16_t(t), s.lightmap = 0;
            g.surfaces.push_back(s);
        }
    for (int y = 0; y < 40; ++y)
        for (int x = 0; x < 40; ++x) {
            gnd::Cell c;
            for (int k = 0; k < 4; ++k) c.h[k] = -20.0f - 3.0f * float((x + (k & 1)) % 5);
            c.top = (x < 20 ? 0 : 16) + (y % 4) * 4 + x % 4;
            g.cells.push_back(c);
        }
    outskirts::Options o;
    o.plain = {0, 1};  // the rock no picture to cover the land in: it is all grass
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    std::map<std::pair<int, int>, const terrain::Vertex*> land;  // its corners as they are drawn whole
    for (const terrain::Batch& b : m.batches) {
        if (b.layer != terrain::kGround) continue;
        CHECK_EQ(b.texture, 1);
        for (uint32_t v = b.firstVertex; v < b.firstVertex + b.vertexCount; ++v) {
            const terrain::Vertex& at = m.vertices[v];
            const int cx = int(std::lround(at.pos[0] / 10.0f)) + 20, cy = int(std::lround(at.pos[2] / 10.0f)) + 20;
            const auto it = land.find({cx, cy});
            if (it == land.end() || at.pos[1] < it->second->pos[1]) land[{cx, cy}] = &at;  // not a skirt's foot
        }
    }
    size_t atEdge = 0, corners = 0;
    for (const terrain::Batch& b : m.batches) {
        if (b.layer != terrain::kRim) continue;
        CHECK_EQ(b.texture, 0);  // by the grass none: the land there is the same
        for (uint32_t v = b.firstVertex; v < b.firstVertex + b.vertexCount; ++v, ++corners) {
            const terrain::Vertex& at = m.vertices[v];
            const int cx = int(std::lround(at.pos[0] / 10.0f)) + 20, cy = int(std::lround(at.pos[2] / 10.0f)) + 20;
            const auto it = land.find({cx, cy});
            CHECK(it != land.end());
            if (it == land.end()) continue;
            for (int k = 0; k < 3; ++k) CHECK_EQ(at.pos[k], it->second->pos[k]);  // on the land's very corners
            CHECK_EQ(at.color & 0xFFFFFFu, it->second->color & 0xFFFFFFu);        // in its light
            const float off = std::hypot(float(std::max({-cx, cx - 40, 0})), float(std::max({-cy, cy - 40, 0})));
            CHECK(off <= float(landrim::kReach));
            atEdge += off == 0.0f ? 1 : 0;
            if (off == 0.0f) CHECK_EQ(at.color >> 24, 255u);
            if (off >= 1.0f) CHECK((at.color >> 24) < 255u);
        }
    }
    CHECK(corners > 80 * 4 * 4 && atEdge > 80);
    // the ground as it is drawn, where another says (the near ring's): its pictures, none where it has none
    o.shown = [](int x, int y, landrim::Cell& out) {
        out.texture = 7;
        return x >= 0 && y >= 0 && x < 40 && y < 20;
    };
    size_t sevens = 0;
    for (const terrain::Mesh& other : {outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o)})
        for (const terrain::Batch& b : other.batches) {
            if (b.layer != terrain::kRim) continue;
            CHECK_EQ(b.texture, 7);
            sevens += b.vertexCount;
            for (uint32_t v = b.firstVertex; v < b.firstVertex + b.vertexCount; ++v)
                CHECK(other.vertices[v].pos[2] <= float(landrim::kReach) * 10.0f);
        }
    CHECK(sevens > 0);
    // 3.0.27-beta.64 (F157): in what its makers would have laid there, where that is told
    o.laid = [](int x, int y, int ex, int ey, landrim::Cell& out) {
        CHECK((x < 0 || y < 0 || x >= 40 || y >= 20) && ex >= 0 && ey >= 0 && ex < 40 && ey < 20);
        for (float* at : {out.u, out.v}) std::fill_n(at, 4, 0.5f);
        return out.texture = x < 0 ? 9 : 8, x < 0 || y < 0;
    };
    std::map<int, size_t> by;
    const terrain::Mesh laid = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    for (const terrain::Batch& b : laid.batches)
        for (uint32_t v = b.firstVertex; b.layer == terrain::kRim && v < b.firstVertex + b.vertexCount; ++v) {
            by[b.texture] += 1;
            CHECK_EQ(laid.vertices[v].uv[0] == 0.5f, b.texture != 7);
        }
    CHECK(by.size() == 3 && by[9] > 100 && by[8] > 100 && by[7] > 100);
}

// 3.0.27-beta.53 (F107): and in the light painted on them (their lightmaps) - a mountain's shadow the makers laid to
// the map's edge does not end there along a straight line; where the land has both the same, nothing
TEST(outskirts_the_painted_light_goes_on_over_the_land) {
    gnd::Ground g;
    g.width = g.height = 40;
    g.zoom = 10.0f;
    g.textures = {"grass.bmp"};
    for (const uint8_t light : {200, 40}) {  // the land lies in 196 of it (the cells' mean)
        gnd::Lightmap l{};
        for (uint8_t& b : l.brightness) b = light;
        g.lightmaps.push_back(l);
        gnd::Surface s;
        for (int k = 0; k < 4; ++k) s.u[k] = 0.25f * float(k & 1), s.v[k] = 0.25f * float(k >> 1);
        s.texture = 0, s.lightmap = uint32_t(g.lightmaps.size() - 1);
        g.surfaces.push_back(s);
    }
    for (int y = 0; y < 40; ++y)
        for (int x = 0; x < 40; ++x) {
            gnd::Cell c;
            for (float& h : c.h) h = -20.0f;
            c.top = x < 4 && y >= 10 && y < 20 ? 1 : 0;  // the shadow by the west edge
            g.cells.push_back(c);
        }
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, outskirts::Options{});
    size_t shadowed = 0;
    for (const terrain::Batch& b : m.batches) {
        if (b.layer != terrain::kRim) continue;
        for (uint32_t v = b.firstVertex; v + 4 <= b.firstVertex + b.vertexCount; v += 4) {
            const terrain::Vertex* at = &m.vertices[v];
            const float cx = at[0].pos[0] / 10.0f + 20.0f, cy = at[0].pos[2] / 10.0f + 20.0f;
            CHECK(cx > -4.5f && cx < -0.5f && cy > 9.5f && cy < 19.5f);  // over the shadow's own cells alone
            for (int k = 0; k < 4; ++k) {
                float uv[2];  // the mirrored cell's: its corner over the edge
                terrain::lightmapUv(atlas, 1, float((k & 1) ^ 1), float(k >> 1), uv);
                CHECK_EQ(at[k].lm[0], uv[0]);
                CHECK_EQ(at[k].lm[1], uv[1]);
            }
            ++shadowed;
        }
    }
    CHECK_EQ(shadowed, size_t(10 * 4));  // as deep as the shadow is on the ground
}

// 3.0.27-beta.53 (F107): by a neighbour's far edge too, where the land's quads are 2 cells wide (the census of the
// ring's outer edges: three quarters of them a line) - the land cell by cell under it, each of its triangles the land's
// very own (they are drawn at its depth), none left out by the edge
TEST(outskirts_the_rim_on_the_lands_own_triangles) {
    const gnd::Ground g = halvesGround(40);  // 60 x 60
    outskirts::Options o;
    const auto theirs = [](int x, int y) { return x >= 60 && x < 140 && y >= 0 && y < 40; };  // a neighbour east of us
    o.covered = theirs;
    o.ringHeight = [](int x, int y) { return -30.0f - 4.0f * float((x * 7 + y * 3) % 5); };
    o.shown = [theirs](int x, int y, landrim::Cell& out) {
        const bool ours = x >= 0 && y >= 0 && x < 60 && y < 60;
        out.texture = ours ? 5 : 7;
        for (int k = 0; k < 4; ++k) out.u[k] = 0.25f * float(k & 1), out.v[k] = 0.25f * float(k >> 1);
        return ours || theirs(x, y);
    };
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    using Key = std::array<float, 9>;
    const auto keyOf = [&m](const terrain::Batch& b, uint32_t i) {
        Key key;
        for (uint32_t c = 0; c < 3; ++c)
            for (int a = 0; a < 3; ++a) key[c * 3 + uint32_t(a)] = m.vertices[b.firstVertex + m.indices[i + c]].pos[a];
        return key;
    };
    std::set<Key> land;
    for (const terrain::Batch& b : m.batches)
        if (b.layer == terrain::kGround)
            for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) land.insert(keyOf(b, i));
    size_t rims = 0, off = 0;
    std::set<int> whole[3];  // its north, south, east edge: the places along it where the rim lies whole
    for (const terrain::Batch& b : m.batches) {
        if (b.layer != terrain::kRim) continue;
        for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3, ++rims)
            off += land.count(keyOf(b, i)) ? 0 : 1;
        for (uint32_t v = b.firstVertex; v < b.firstVertex + b.vertexCount; ++v) {
            const terrain::Vertex& at = m.vertices[v];
            const int cx = int(std::lround(at.pos[0] / 10.0f)) + 30, cy = int(std::lround(at.pos[2] / 10.0f)) + 30;
            if ((at.color >> 24) != 255u || b.texture != 7) continue;
            if (cy == 40 && cx >= 60 && cx <= 140) whole[0].insert(cx);
            if (cy == 0 && cx >= 60 && cx <= 140) whole[1].insert(cx);
            if (cx == 140 && cy >= 0 && cy <= 40) whole[2].insert(cy);
        }
    }
    CHECK(rims > 800);
    CHECK_EQ(off, size_t(0));
    CHECK_EQ(whole[0].size(), size_t(81));  // every corner of its north and south edges
    CHECK_EQ(whole[1].size(), size_t(81));
    CHECK_EQ(whole[2].size(), size_t(41));  // and of its east one, 80 cells off
}

// 3.0.27-beta.58 (F33; gef_fild13's north east from the air: the next maps' shores in teeth, straight pieces of the
// quads' sides and diagonals): the makers' cliffs have a tooth a cell deep every four cells, a quad's side from a
// high cliff to a shallow bed met the water's level up to its whole width off the shore. The drawn line within a cell
// of the true one whatever the quads there, for a few triangles more
namespace {

// a coast of the next maps' on a slant all round groundOf's map: cliffs 30 over their water (level 0), every fourth
// column a cell further out, its bed 12 under it
constexpr float kCoastRise = 0.3f, kCoastFrom = 70.0f;
bool toothedCoast(int x, int y, outskirts::FarPoint& p) {
    const float shore = kCoastFrom + kCoastRise * float(x) + ((x & 3) == 0 ? 1.0f : 0.0f);
    p.height = float(y) < shore ? -30.0f : 12.0f;
    p.share = 1.0f;
    p.water = 0.0f;
    return true;
}
// the makers' teeth and the rows' steps evened out: the line a quarter of a cell further, the first wet row half a
// cell past it, the level 30 / 42 of the way to that row from the one before
float evenShore(float x) { return kCoastFrom + kCoastRise * x + 0.25f + 0.5f - (1.0f - 30.0f / 42.0f); }

struct ShorePiece {  // of the line a level makes on the land, in cells of the map's grid
    float x[2], y[2];
    int quad;  // the quads' width there
};
std::vector<ShorePiece> shoreOn(const terrain::Mesh& m, const gnd::Ground& g, float level) {
    std::vector<ShorePiece> out;
    for (const terrain::Chunk& ch : m.chunks)
        for (uint32_t bi = ch.firstBatch; bi < ch.firstBatch + ch.batchCount; ++bi) {
            const terrain::Batch& b = m.batches[bi];
            if (b.layer != terrain::kGround) continue;
            for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
                float x[3], y[3], h[3];
                for (uint32_t c = 0; c < 3; ++c) {
                    const terrain::Vertex& v = m.vertices[b.firstVertex + m.indices[i + c]];
                    x[c] = v.pos[0] / g.zoom + 0.5f * float(g.width);
                    y[c] = v.pos[2] / g.zoom + 0.5f * float(g.height);
                    h[c] = v.pos[1] - level;  // under it over 0
                }
                const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
                if (std::fabs(area) < 1e-3f) continue;  // a skirt
                ShorePiece s{};
                int ends = 0;
                for (int c = 0; c < 3; ++c) {
                    const int d = (c + 1) % 3;
                    if ((h[c] > 0.0f) == (h[d] > 0.0f) || ends == 2) continue;
                    const float t = h[c] / (h[c] - h[d]);
                    s.x[ends] = x[c] + (x[d] - x[c]) * t, s.y[ends] = y[c] + (y[d] - y[c]) * t, ++ends;
                }
                if (ends < 2 || std::hypot(s.x[1] - s.x[0], s.y[1] - s.y[0]) < 1e-3f) continue;
                s.quad = outskirts::quadStepOf(g.width, g.height, outskirts::kRing, ch.cellX, ch.cellY);
                out.push_back(s);
            }
        }
    return out;
}

}  // namespace

TEST(outskirts_the_far_shore_a_line_not_teeth) {
    const gnd::Ground g = groundOf();
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    outskirts::Options o;
    o.patches = false;  // 3.0.27-beta.67: a picture in one piece, what is told here (test_land_patches: in patches)
    o.relief = false;
    o.farGround = toothedCoast;
    const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
    std::map<int, std::array<float, 3>> by;  // by the quads' width: the line's length, its way off summed, the most
    for (const ShorePiece& s : shoreOn(m, g, 0.0f)) {
        const float l = std::hypot(s.x[1] - s.x[0], s.y[1] - s.y[0]);
        const int n = std::max(1, int(std::ceil(l * 4.0f)));
        std::array<float, 3>& at = by[s.quad];
        for (int k = 0; k < n; ++k) {
            const float t = (float(k) + 0.5f) / float(n);
            const float x = s.x[0] + (s.x[1] - s.x[0]) * t, y = s.y[0] + (s.y[1] - s.y[0]) * t;
            const float off = std::fabs(y - evenShore(x)) / std::hypot(1.0f, kCoastRise);
            at[0] += l / float(n), at[1] += off * l / float(n), at[2] = std::max(at[2], off);
        }
    }
    for (const int q : {2, 4, 8, 16}) {
        CHECK(by.count(q) && by[q][0] > 40.0f);
        if (!by.count(q)) continue;
        CHECK(by[q][1] / by[q][0] < 0.3f);  // was 0.57 of a cell by quads of 2, 1.35, 2.38, 4.22 by the wider
        CHECK(by[q][2] < 1.0f);             // was 1.64, 5.35, 10.8, 10.8
    }
    // the same land with no water over it: what the line costs
    o.farGround = [](int x, int y, outskirts::FarPoint& p) {
        toothedCoast(x, y, p);
        p.water = std::numeric_limits<float>::quiet_NaN();
        return true;
    };
    const terrain::Mesh dry = outskirts::build(g, atlas, terrain::Sun{}, o);
    CHECK(m.indices.size() > dry.indices.size());
    CHECK(m.indices.size() < dry.indices.size() + dry.indices.size() / 50);
}

// where the line crosses from quads of one width to another's both sides in the very same corners, points and light:
// no slit, no step of light (F28, F59 with the line's points in the sides)
TEST(outskirts_the_shores_points_shared_by_two_quad_sizes) {
    const gnd::Ground g = groundOf();
    outskirts::Options o;
    o.relief = false;
    o.farGround = toothedCoast;
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    struct Along {  // a triangle's side on a line between two chunks: from, to along it, its heights and lights there
        float k[2], h[2], light[2];
    };
    // by the line's way (0 along x, 1 along y), its cell, the chunk's first along it: the chunk before it, after it
    std::map<std::array<int, 3>, std::array<std::vector<Along>, 2>> lines;
    const int C = outskirts::kChunkCells;
    for (const terrain::Chunk& ch : m.chunks)
        for (uint32_t bi = ch.firstBatch; bi < ch.firstBatch + ch.batchCount; ++bi) {
            const terrain::Batch& b = m.batches[bi];
            if (b.layer != terrain::kGround) continue;
            for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
                const terrain::Vertex* v[3];
                float at[3][2];
                for (uint32_t c = 0; c < 3; ++c) {
                    v[c] = &m.vertices[b.firstVertex + m.indices[i + c]];
                    at[c][0] = v[c]->pos[0] / g.zoom + 8.0f, at[c][1] = v[c]->pos[2] / g.zoom + 8.0f;
                }
                const float area = (at[1][0] - at[0][0]) * (at[2][1] - at[0][1]) -
                                   (at[2][0] - at[0][0]) * (at[1][1] - at[0][1]);
                if (std::fabs(area) < 1e-3f) continue;
                for (int way = 0; way < 2; ++way)
                    for (int side = 0; side < 2; ++side) {
                        const int line = (way ? ch.cellX : ch.cellY) + side * C;
                        for (int c = 0; c < 3; ++c) {
                            const int d = (c + 1) % 3;
                            if (std::fabs(at[c][1 - way] - float(line)) > 1e-3f ||
                                std::fabs(at[d][1 - way] - float(line)) > 1e-3f)
                                continue;
                            lines[{way, line, way ? ch.cellY : ch.cellX}][size_t(1 - side)].push_back(
                                {{at[c][way], at[d][way]},
                                 {v[c]->pos[1], v[d]->pos[1]},
                                 {float(v[c]->color & 0xFFu), float(v[d]->color & 0xFFu)}});
                        }
                    }
            }
        }
    size_t sizes = 0, crossed = 0;
    float apart = 0.0f, lit = 0.0f;
    for (const auto& [key, sides] : lines) {
        if (sides[0].empty() || sides[1].empty()) continue;
        const int from = key[2], line = key[1];
        const auto quadAt = [&](int off) {
            return key[0] ? outskirts::quadStepOf(16, 16, o.ring, line + off, from)
                          : outskirts::quadStepOf(16, 16, o.ring, from, line + off);
        };
        if (quadAt(-C) == quadAt(0)) continue;
        ++sizes;
        bool wet = false, dry = false;
        for (float k = 0.05f; k < float(C); k += 0.1f) {
            float h[2] = {NAN, NAN}, light[2] = {NAN, NAN};
            for (size_t s = 0; s < 2; ++s)
                for (const Along& a : sides[s]) {
                    const float t = (float(from) + k - a.k[0]) / (a.k[1] - a.k[0]);
                    if (t < 0.0f || t > 1.0f) continue;
                    h[s] = a.h[0] + (a.h[1] - a.h[0]) * t, light[s] = a.light[0] + (a.light[1] - a.light[0]) * t;
                }
            if (std::isnan(h[0]) || std::isnan(h[1])) continue;  // the ground's own cells there
            apart = std::max(apart, std::fabs(h[0] - h[1])), lit = std::max(lit, std::fabs(light[0] - light[1]));
            wet |= h[0] > 0.0f, dry |= h[0] < 0.0f;
        }
        crossed += wet && dry ? 1 : 0;
    }
    CHECK(sizes > 40);
    CHECK(crossed >= 3);
    CHECK(apart < 0.01f);
    CHECK(lit < 1.6f);
}

// by the near ring's own edge (a neighbour's rectangle) the point where the ground there meets the water, not the
// mean of the lines beside it: the land meets the ring in its own corners - an edge within a chunk and between two
TEST(outskirts_the_shore_by_the_ring_where_the_rings_is) {
    const gnd::Ground g = groundOf();
    for (const int edge : {80, 96}) {
        outskirts::Options o;
        o.relief = false;
        o.covered = [edge](int x, int y) { return x >= 16 && x < edge && y >= -20 && y < 120; };  // one east of us
        o.farGround = [edge](int x, int y, outskirts::FarPoint& p) {  // cliffs to y 41 by its edge, to 46 past it
            p.height = y < (x < edge + 2 ? 41 : 46) ? -30.0f : 12.0f;
            p.share = 1.0f, p.water = 0.0f;
            return true;
        };
        const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
        const std::vector<float> h = outskirts::heightsOf(g, o, edge, 32, edge, 48);  // along the edge
        float meets = NAN;
        for (size_t k = 0; k + 1 < h.size(); ++k)
            if (h[k] < 0.0f && h[k + 1] > 0.0f) meets = 32.0f + float(k) + h[k] / (h[k] - h[k + 1]);
        CHECK(!std::isnan(meets));
        float drawn = NAN;
        for (const ShorePiece& s : shoreOn(m, g, 0.0f))
            for (int e = 0; e < 2; ++e)
                if (std::fabs(s.x[e] - float(edge)) < 1e-3f && s.y[e] > 32.0f && s.y[e] < 48.0f) drawn = s.y[e];
        CHECK(!std::isnan(drawn));
        CHECK(std::fabs(drawn - meets) < 0.05f);  // was 0.71 of a cell off by the quads of 2 there
    }
}

// whatever way the line goes through a quad (a ford, a spit, a bend: one to four points on its sides) the land stays
// whole - its triangles as much ground as without the water, none turned over -, and a picture softly over another
// lies on its very triangles
TEST(outskirts_the_shores_quads_whole) {
    const gnd::Ground g = halvesGround(30);  // two pictures of the land
    outskirts::Options o;
    o.relief = false;
    float level = 0.0f;
    o.farGround = [&level](int x, int y, outskirts::FarPoint& p) {  // hills and hollows every ten cells or so
        p.height = 20.0f * std::sin(float(x) * 0.41f + 0.3f * float(y)) * std::cos(float(y) * 0.33f);
        p.share = 1.0f, p.water = level;
        return true;
    };
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    using Key = std::array<float, 9>;
    double ground[2] = {};
    size_t turned = 0, triangles[2] = {}, soft = 0, off = 0;
    for (int wet = 0; wet < 2; ++wet) {
        level = wet ? 0.0f : std::numeric_limits<float>::quiet_NaN();
        const terrain::Mesh m = outskirts::build(g, atlas, terrain::Sun{}, o);
        std::set<Key> whole;
        for (const uint8_t layer : {terrain::kGround, terrain::kSoft})
            for (const terrain::Batch& b : m.batches) {
                if (b.layer != layer) continue;
                for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
                    Key key;
                    for (uint32_t c = 0; c < 3; ++c)
                        for (int a = 0; a < 3; ++a)
                            key[c * 3 + uint32_t(a)] = m.vertices[b.firstVertex + m.indices[i + c]].pos[a];
                    if (layer == terrain::kSoft) {
                        ++soft, off += whole.count(key) ? 0 : 1;
                        continue;
                    }
                    whole.insert(key);
                    const double area = 0.5 * ((double(key[3]) - key[0]) * (double(key[8]) - key[2]) -
                                               (double(key[6]) - key[0]) * (double(key[5]) - key[2]));
                    if (std::fabs(area) < 0.05) continue;  // a skirt's
                    turned += area < 0.0 ? 1 : 0;
                    ground[wet] += area, ++triangles[wet];
                }
            }
    }
    CHECK(triangles[1] > triangles[0] + 5000);
    CHECK_EQ(turned, size_t(0));
    CHECK(std::fabs(ground[1] / ground[0] - 1.0) < 1e-6);
    CHECK(soft > 1000);
    CHECK_EQ(off, size_t(0));
}

// the land bright down to the water: the line's points in the light of their own place, not between the dry corner's
// and the drowned one's (dark by its depth) - a dark rim along the whole shore
TEST(outskirts_the_shore_in_its_own_light) {
    const gnd::Ground g = groundOf();
    outskirts::Options o;
    o.relief = false;
    o.farGround = [](int, int y, outskirts::FarPoint& p) {  // one slope down into the water, its line at y 101.5
        p.height = 2.0f * (float(y) - 101.5f);
        p.share = 1.0f, p.water = 0.0f;
        return true;
    };
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    size_t points = 0;
    float dry[2] = {255.0f, 0.0f}, line[2] = {255.0f, 0.0f}, bed = 255.0f;  // the least and the most of their light
    for (const terrain::Batch& b : m.batches) {
        if (b.layer != terrain::kGround) continue;
        for (uint32_t i = b.firstIndex; i < b.firstIndex + b.indexCount; ++i) {
            const terrain::Vertex& v = m.vertices[b.firstVertex + m.indices[i]];
            const float y = v.pos[2] / g.zoom + 8.0f, light = float(v.color & 0xFFu);
            if (std::fabs(y - 101.5f) < 1e-3f && v.pos[1] == 0.0f)
                ++points, line[0] = std::min(line[0], light), line[1] = std::max(line[1], light);
            else if (y > 80.0f && y < 101.0f && v.pos[1] == 2.0f * (std::round(y) - 101.5f))
                dry[0] = std::min(dry[0], light), dry[1] = std::max(dry[1], light);
            else if (y > 103.0f && y < 113.0f)
                bed = std::min(bed, light);
        }
    }
    CHECK(points > 100);
    CHECK(dry[1] - dry[0] <= 1.0f && bed < 0.6f * dry[0]);
    CHECK(std::fabs(line[0] - dry[0]) <= 1.0f && std::fabs(line[1] - dry[1]) <= 1.0f);
}

// a high cliff the water's line runs along almost straight, slanted the one way and the other: by turns close to the
// quads' corners and to the far ends of their next sides. No face down to the water steeper than the sides may be
// (kShoreFall 60 a cell, both ways at once)
TEST(outskirts_the_shore_no_upright_walls) {
    const gnd::Ground g = groundOf();
    outskirts::Options o;
    o.relief = false;
    for (const float slant : {0.07f, -0.07f}) {
        o.farGround = [slant](int x, int y, outskirts::FarPoint& p) {  // 60 over the water, 12 under it: 72 in a cell
            p.height = float(y) < 64.0f + slant * float(x) ? -60.0f : 12.0f;
            p.share = 1.0f, p.water = 0.0f;
            return true;
        };
        const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
        size_t faces = 0;
        float steepest = 0.0f;
        for (const terrain::Chunk& c : m.chunks) {
            if (outskirts::quadStepOf(g.width, g.height, o.ring, c.cellX, c.cellY) < 2) continue;  // the true cliff
            for (uint32_t k = c.firstBatch; k < c.firstBatch + c.batchCount; ++k) {
                const terrain::Batch& b = m.batches[k];
                if (b.layer != terrain::kGround) continue;
                for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
                    float x[3], y[3], h[3];
                    for (uint32_t n = 0; n < 3; ++n) {
                        const terrain::Vertex& v = m.vertices[b.firstVertex + m.indices[i + n]];
                        x[n] = v.pos[0] / g.zoom, y[n] = v.pos[2] / g.zoom, h[n] = v.pos[1];
                    }
                    const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
                    // a skirt's; one under the water
                    if (std::fabs(area) < 1e-3f || h[0] + h[1] + h[2] > -1e-3f) continue;
                    const float dx = ((h[1] - h[0]) * (y[2] - y[0]) - (h[2] - h[0]) * (y[1] - y[0])) / area;
                    const float dy = ((h[2] - h[0]) * (x[1] - x[0]) - (h[1] - h[0]) * (x[2] - x[0])) / area;
                    const float fall = std::sqrt(dx * dx + dy * dy);
                    faces += fall > 5.0f ? 1 : 0, steepest = std::max(steepest, fall);
                }
            }
        }
        CHECK(faces > 200);
        CHECK(steepest < 86.0f);
    }
}

// the shore of our own sea past the edges: the line's points where its frame lies, none on a neighbour of the ring
TEST(outskirts_the_shore_of_our_own_sea) {
    const gnd::Ground g = groundOf();  // 16 x 16 at -20
    outskirts::Options o;
    o.relief = false;
    o.water = true;
    o.waterLevel = -15.0f;
    o.seaHoles = true;
    o.holeSea = [](int, int) { return 1.0f; };  // the sea all round
    o.farGround = [](int, int y, outskirts::FarPoint& p) {  // a dry map's slope down into it, its line at y 101.5
        p.share = 1.0f, p.height = -15.0f + 2.0f * (float(y) - 101.5f);
        return true;
    };
    o.covered = [](int x, int) { return x >= 60 && x < 160; };
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    size_t ours = 0, theirs = 0;
    for (const terrain::Batch& b : m.batches) {
        if (b.layer != terrain::kGround) continue;
        for (uint32_t i = b.firstIndex; i < b.firstIndex + b.indexCount; ++i) {
            const terrain::Vertex& v = m.vertices[b.firstVertex + m.indices[i]];
            const float x = v.pos[0] / g.zoom + 8.0f, y = v.pos[2] / g.zoom + 8.0f;
            if (std::fabs(y - 101.5f) > 1e-3f || v.pos[1] != o.waterLevel) continue;
            ours += x < 60.0f ? 1 : 0, theirs += x > 60.0f && x < 160.0f ? 1 : 0;
        }
    }
    CHECK(ours > 100);
    CHECK_EQ(theirs, size_t(0));
}

// a quad beside one drawn cell by cell (partly on a neighbour of the ring), in its chunk and over the chunk's edge:
// the line's point on the side between them where those cells have it, in their light - a point of its own would
// stand beside their corners, a step of light down to the water (gef_fild13's isle by 305,208)
TEST(outskirts_the_shore_beside_quads_drawn_cell_by_cell) {
    const gnd::Ground g = groundOf();
    outskirts::Options o;
    o.relief = false;
    o.farGround = toothedCoast;  // its line by y 91, quads of 2 there
    for (const int from : {71, 65}) {
        // our map, and a neighbour across the line from an odd cell on: the quads of the cell before partly on it
        o.covered = [from](int x, int y) {
            return (x >= 0 && y >= 0 && x < 16 && y < 16) || (x >= from && x < 131 && y >= 40 && y < 140);
        };
        const float side = float(from - 1);
        const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
        struct Place {
            float y, light;
        };
        std::vector<Place> met[2];  // where the level crosses the side: the quads west of it, the cells east
        for (const terrain::Batch& b : m.batches) {
            if (b.layer != terrain::kGround) continue;
            for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
                const terrain::Vertex* v[3];
                float x[3];
                for (uint32_t c = 0; c < 3; ++c)
                    v[c] = &m.vertices[b.firstVertex + m.indices[i + c]], x[c] = v[c]->pos[0] / g.zoom + 8.0f;
                for (int c = 0; c < 3; ++c) {
                    const int d = (c + 1) % 3, e = (c + 2) % 3;
                    if (std::fabs(x[c] - side) > 1e-3f || std::fabs(x[d] - side) > 1e-3f) continue;
                    if (std::fabs(x[e] - side) < 1e-3f || (v[c]->pos[1] < 0.0f) == (v[d]->pos[1] < 0.0f)) continue;
                    const float t = v[c]->pos[1] / (v[c]->pos[1] - v[d]->pos[1]);
                    const float light[2] = {float(v[c]->color & 0xFFu), float(v[d]->color & 0xFFu)};
                    met[x[e] < side ? 0 : 1].push_back({v[c]->pos[2] + (v[d]->pos[2] - v[c]->pos[2]) * t,
                                                        light[0] + (light[1] - light[0]) * t});
                }
            }
        }
        CHECK_EQ(met[0].size(), size_t(1));
        CHECK_EQ(met[1].size(), size_t(1));
        if (met[0].size() != 1 || met[1].size() != 1) continue;
        CHECK(std::fabs(met[0][0].y - met[1][0].y) < 0.1f);  // of a cell's 10; 5 apart
        CHECK(std::fabs(met[0][0].light - met[1][0].light) <= 2.0f);  // 107 apart
    }
}

// 3.0.27-beta.58 (F119; ayothaya's south east on TestHD 23.12: between the next map's river at 130 and our sea at 20
// a black wall of water; louyang: the sea 107 over lou_fild01's own). A map of ours, dry at -20 with a fountain at 0,
// in a sea; a neighbour east of it (x 60-119, y -40 to 59), the next map's sea far west (x -200 to -101) at 20
namespace {

struct SeaRing {
    gnd::Ground g = groundOf();
    outskirts::Options o;
    std::function<float(int x, int y)> shown;             // the neighbour's own surface at its cell
    std::function<float(int x, int y, bool& sea)> water;  // and its water's; NaN dry
    static constexpr int kNorth = -40, kSouth = 60;  // (its rows)
    static bool theirs(int x, int y) { return x >= 60 && x < 120 && y >= kNorth && y < kSouth; }
    static bool far(int x) { return x >= -200 && x < -100; }
    void lay() {
        o.relief = o.coasts = false;  // (3.0.27-beta.63: along the edges, but where a test asks for them)
        o.water = true, o.waterLevel = 0.0f;
        o.seaHoles = true;
        o.holeSea = [](int, int) { return 1.0f; };
        o.covered = theirs;
        o.ringHeight = [this](int x, int y) { return theirs(x, y) ? shown(x, y) : std::nanf(""); };
        o.ringWater = [this](int x, int y, int, bool& sea) { return theirs(x, y) ? water(x, y, sea) : std::nanf(""); };
        o.farGround = [](int x, int, outskirts::FarPoint& p) {
            if (x < -200 || x > -100) return false;
            p.share = 1.0f, p.height = 45.0f, p.water = 20.0f, p.sea = true;
            return true;
        };
    }
    // the sea's level over each cell from -160 to 175 each way, NaN where it doesn't lie
    static constexpr int kFrom = -160, kSide = 336;
    std::vector<float> sheet() const {
        std::vector<float> at(size_t(kSide) * size_t(kSide), std::nanf(""));
        const std::vector<float> f = outskirts::seaFrame(g, o);
        for (size_t t = 0; t + 9 <= f.size(); t += 9) {
            float x[3], y[3], h[3];
            for (size_t k = 0; k < 3; ++k)
                x[k] = f[t + k * 3] / g.zoom + 8.0f, y[k] = f[t + k * 3 + 2] / g.zoom + 8.0f, h[k] = f[t + k * 3 + 1];
            const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
            if (std::fabs(area) < 1e-3f) continue;
            for (int b = std::max(kFrom, int(std::floor(std::min({y[0], y[1], y[2]}))));
                 b < std::min(kFrom + kSide, int(std::ceil(std::max({y[0], y[1], y[2]})))); ++b)
                for (int a = std::max(kFrom, int(std::floor(std::min({x[0], x[1], x[2]}))));
                     a < std::min(kFrom + kSide, int(std::ceil(std::max({x[0], x[1], x[2]})))); ++a) {
                    const float px = float(a) + 0.5f, py = float(b) + 0.5f;
                    const float u = ((x[1] - px) * (y[2] - py) - (x[2] - px) * (y[1] - py)) / area;
                    const float v = ((x[2] - px) * (y[0] - py) - (x[0] - px) * (y[2] - py)) / area;
                    if (u >= -1e-4f && v >= -1e-4f && u + v <= 1.0001f)
                        at[size_t(b - kFrom) * size_t(kSide) + size_t(a - kFrom)] =
                            u * h[0] + v * h[1] + (1.0f - u - v) * h[2];
                }
        }
        return at;
    }
    // the sides of its cells it stands upright at, seen, over what lies beside it by more than `by`
    int dams(float by) const {
        const std::vector<float> sea = sheet();
        const std::vector<float> h = outskirts::heightsOf(g, o, kFrom, kFrom, kFrom + kSide, kFrom + kSide);
        const auto land = [&h](int a, int b) {
            const size_t i = size_t(b) * size_t(kSide + 1) + size_t(a);
            return 0.25f * (h[i] + h[i + 1] + h[i + size_t(kSide) + 1] + h[i + size_t(kSide) + 2]);
        };
        int n = 0;
        for (int b = 1; b + 1 < kSide; ++b)
            for (int a = 1; a + 1 < kSide; ++a) {
                const float level = sea[size_t(b) * size_t(kSide) + size_t(a)];
                if (std::isnan(level) || land(a, b) < level) continue;  // none, or the land over it
                for (int d = 0; d < 4; ++d) {
                    const int p = a + (d == 0) - (d == 1), q = b + (d == 2) - (d == 3);
                    if (!std::isnan(sea[size_t(q) * size_t(kSide) + size_t(p)])) continue;
                    const int x = p + kFrom, y = q + kFrom;
                    const float beside = theirs(x, y) ? shown(x, y) : far(x) ? 20.0f : land(p, q);
                    n += beside > level + by ? 1 : 0;  // up is -y
                }
            }
        return n;
    }
    // 3.0.27-beta.59 (F134): the sides the sheet ends at over the land past the edges, the ground under it by more
    // than `by` at both their corners - no neighbour's cell beyond nor ours; `turns`: the corners two of them meet in
    // at a right angle
    int bare(float by, const std::function<bool(int x, int y)>& other, int* turns = nullptr) const {
        const std::vector<float> sea = sheet();
        const auto ground = land();
        std::set<std::pair<int, int>> along, down;  // the corners of those along x, along y
        int n = 0;
        for (int y = kFrom + 1; y < kFrom + kSide - 1; ++y)
            for (int x = kFrom + 1; x < kFrom + kSide - 1; ++x) {
                const auto level = [&](int a, int b) {
                    return sea[size_t(b - kFrom) * size_t(kSide) + size_t(a - kFrom)];
                };
                if (std::isnan(level(x, y))) continue;
                for (int d = 0; d < 4; ++d) {
                    const int a = x + (d == 0) - (d == 1), b = y + (d == 2) - (d == 3);
                    if (!std::isnan(level(a, b)) || other(a, b)) continue;
                    const std::pair<int, int> p(x + (d == 0), y + (d == 2)), q(x + (d != 1), y + (d != 3));
                    if (std::min(ground(p.first, p.second), ground(q.first, q.second)) < level(x, y) + by) continue;
                    ++n;
                    for (const auto& c : {p, q}) (d < 2 ? down : along).insert(c);
                }
            }
        if (turns)
            for (const auto& c : along) *turns += int(down.count(c));
        return n;
    }
    // the land's heights at the corners of the same square, made at once
    std::function<float(int x, int y)> land() const {
        return [h = outskirts::heightsOf(g, o, kFrom, kFrom, kFrom + kSide, kFrom + kSide)](int x, int y) {
            return h[size_t(y - kFrom) * size_t(kSide + 1) + size_t(x - kFrom)];
        };
    }
};

}  // namespace

// the neighbour a sea's map at 50: the sea goes up from it to the next map's at 20, each met at its own level, and no
// steeper than 2 units a cell; its bed under it all the way
TEST(outskirts_the_sea_goes_from_one_seas_level_to_anothers) {
    SeaRing s;
    s.shown = [](int, int) { return 50.0f; };
    s.water = [](int, int, bool& sea) { return sea = true, 50.0f; };
    s.lay();
    const std::vector<float> sea = s.sheet();
    const auto at = [&sea](int x, int y) {
        return sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) + size_t(x - SeaRing::kFrom)];
    };
    const auto land = s.land();
    CHECK(std::isnan(at(60, 0)) && std::isnan(at(-101, 0)));  // each its own there
    for (int y = -40; y < 60; y += 9) CHECK(std::fabs(at(59, y) - 50.0f) < 1.5f);
    for (int y = -160; y < 160; y += 9) CHECK(std::fabs(at(-100, y) - 20.0f) < 1.0f);
    CHECK(at(-40, 8) > 25.0f && at(-40, 8) < 45.0f);
    float steepest = 0.0f;
    int over = 0;
    for (int y = -150; y < 150; ++y)
        for (int x = -99; x < 150; ++x) {
            if (std::isnan(at(x, y))) continue;
            if (!std::isnan(at(x + 1, y))) steepest = std::max(steepest, std::fabs(at(x + 1, y) - at(x, y)));
            if (!std::isnan(at(x, y + 1))) steepest = std::max(steepest, std::fabs(at(x, y + 1) - at(x, y)));
            const bool byOurs = x > -30 && x < 46 && y > -30 && y < 46;  // our dry edge's bank
            // (3.0.27-beta.58: by the neighbour's very edge too - its bed no higher there than its water)
            if (!byOurs && y % 7 == 0 && (x % 7 == 0 || x == 57 || x == 59))
                over += land(x, y) < at(x, y) + 4.0f ? 1 : 0;
        }
    CHECK(steepest < 2.0f);
    CHECK_EQ(over, 0);
    CHECK_EQ(s.dams(1.5f), 0);
}

// the neighbour a land's at -10 with a river at 130 out over its west edge (y 0-7): no wall of water 110 high at its
// mouth, and none of earth across it (3.0.27-beta.59, F140: ayo_fild01's south end) - the sea comes down to it, its
// bed under it all the way; by the dry edge beside the mouth it lies nearly as far off
TEST(outskirts_the_sea_goes_down_to_a_low_river) {
    SeaRing s;
    const auto river = [](int x, int y) { return x < 100 && y >= 0 && y < 8; };
    s.shown = [river](int x, int y) { return river(x, y) ? 130.0f : -10.0f; };
    s.water = [river](int x, int y, bool&) { return river(x, y) ? 130.0f : std::nanf(""); };
    s.lay();
    CHECK_EQ(s.dams(1.5f), 0);
    const std::vector<float> sea = s.sheet();
    const auto at = [&sea](int x, int y) {
        return sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) + size_t(x - SeaRing::kFrom)];
    };
    const auto land = s.land();
    CHECK(std::fabs(at(59, 4) - 130.0f) < 1.5f);
    int none = 0, over = 0;
    float steepest = 0.0f;
    for (int x = 59; x > -90; --x) {
        if (x > -30 && x < 46) continue;  // our dry edge's bank
        none += std::isnan(at(x, 4)) ? 1 : 0;
        if (std::isnan(at(x, 4))) continue;
        over += land(x, 4) < at(x, 4) + 1.0f ? 1 : 0;
        if (x < 59) steepest = std::max(steepest, std::fabs(at(x + 1, 4) - at(x, 4)));
    }
    CHECK_EQ(none, 0);
    CHECK_EQ(over, 0);
    CHECK(steepest < 4.0f);
    CHECK(at(-90, 4) < 40.0f);  // far off the seas' own
}

// the neighbour a land's at -10 with a low plain at 130 out over its west edge (y 0-7): no wall of water 110 high by
// it but a bank up out of it, over the sea and down into it again; its high edge by the sea as before
TEST(outskirts_a_bank_between_a_low_plain_and_the_sea) {
    SeaRing s;
    const auto plain = [](int x, int y) { return x < 100 && y >= 0 && y < 8; };
    s.shown = [plain](int x, int y) { return plain(x, y) ? 130.0f : -10.0f; };
    s.water = [](int, int, bool&) { return std::nanf(""); };
    s.lay();
    CHECK_EQ(s.dams(1.5f), 0);
    const auto land = s.land();
    CHECK(std::fabs(land(60, 4) - 130.0f) < 1.0f);  // out of the plain's very ground
    float last = 131.0f, crest = 1e9f;
    int steep = 0;
    for (int x = 59; x > 34; --x) {
        const float h = land(x, 4);
        CHECK(h < last + 0.01f || h < 20.0f);  // up to over the sea, no step of it back
        steep += std::fabs(h - land(x + 1, 4)) > 16.0f ? 1 : 0;
        last = h, crest = std::min(crest, h);
    }
    CHECK_EQ(steep, 0);
    CHECK(crest <= 17.0f && crest > 0.0f);  // a low one
    CHECK(land(-20, 4) > 24.0f);  // the sea's bed past it
    const std::vector<float> sea = s.sheet();
    const auto at = [&sea](int x, int y) {
        return sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) + size_t(x - SeaRing::kFrom)];
    };
    CHECK(std::isnan(at(50, 4)) && std::fabs(at(20, 4) - 20.0f) < 1.0f);
    CHECK(std::fabs(at(59, 50) - 20.0f) < 1.0f);  // by its dry edge 42 cells on: the sea
}

// dry land by its edge a little lower than the sea (10 of its 20, y 0-7; Alberta's north: 2-6 lower, eleven corners
// of it, a tongue of grass 30 cells out into the sea): the sea comes down to it, no bank between them
TEST(outskirts_the_sea_comes_down_to_a_low_shore) {
    SeaRing s;
    const auto low = [](int x, int y) { return x < 100 && y >= 0 && y < 8; };
    s.shown = [low](int x, int y) { return low(x, y) ? 30.0f : -10.0f; };
    s.water = [](int, int, bool&) { return std::nanf(""); };
    s.lay();
    CHECK_EQ(s.dams(1.5f), 0);
    const std::vector<float> sea = s.sheet();
    const auto at = [&sea](int x, int y) {
        return sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) + size_t(x - SeaRing::kFrom)];
    };
    CHECK(at(59, 4) > 30.0f && at(59, 4) < 31.0f);  // by it: as low
    CHECK(at(45, 4) > 20.0f && at(45, 4) < at(59, 4) - 1.5f);  // and up to its own level again
    CHECK(std::fabs(at(-90, 4) - 20.0f) < 1.5f);
    const auto land = s.land();
    int dry = 0;
    for (int y = 0; y < 8; ++y)
        for (int x = 32; x < 59; ++x) dry += land(x, y) < at(x, y) + 8.0f ? 1 : 0;  // (our own shore ends by 30)
    CHECK_EQ(dry, 0);  // its bed under it all the way out
}

// 3.0.27-beta.59 (F134; ve_fild07 looking south on TestHD 23.12: past the edge at 205-215, -5..-13 the sea ended in
// right-angled stairs over its shallow bed, nif_fild02's black chasm 22 cells on): between our own sea's edge, lidded
// by the ring, and a far lower one with less room than the bank's 16 cells up and 20 to where the sheet is left out -
// the bank stands over the sea there all the same, the water ends at the land
TEST(outskirts_the_sea_ends_at_the_land_in_a_narrow_strip) {
    SeaRing s;
    const auto theirs = [](int x, int y) { return x >= 38 && x < 98 && y >= -40 && y < 60; };
    const auto chasm = [](int x, int y) { return x < 70 && y >= 2 && y < 14; };
    const auto ours = [](int x, int y) { return x >= 0 && y >= 0 && x < 16 && y < 16; };
    s.lay();
    for (gnd::Cell& c : s.g.cells)
        for (float& h : c.h) h = 32.0f;  // our own sea's bed, 12 under it
    s.o.waterLevel = 20.0f;
    std::vector<uint8_t> lids(256, 0);
    for (int i = 0; i < 256; ++i) lids[size_t(i)] = std::min({i % 16, i / 16, 15 - i % 16, 15 - i / 16}) < 3 ? 1 : 0;
    s.o.lids = &lids;
    s.o.covered = theirs;
    s.o.ringHeight = [&](int x, int y) {
        if (ours(x, y)) return 20.0f;  // the lids: their water's
        return !theirs(x, y) ? std::nanf("") : chasm(x, y) ? 110.0f : -10.0f;
    };
    s.o.ringBed = [&](int x, int y) { return ours(x, y) ? 32.0f : std::nanf(""); };
    s.o.ringWater = [&](int x, int y, int, bool&) { return ours(x, y) ? 20.0f : std::nanf(""); };
    const auto other = [&](int x, int y) { return theirs(x, y) || SeaRing::far(x) || ours(x, y); };
    int turns = 0;
    CHECK_EQ(s.bare(0.5f, other, &turns), 0);
    CHECK_EQ(turns, 0);
    const std::vector<float> sea = s.sheet();
    const auto at = [&sea](int x, int y) {
        return sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) + size_t(x - SeaRing::kFrom)];
    };
    const auto land = s.land();
    CHECK(std::isnan(at(36, 8)) && std::fabs(land(38, 8) - 110.0f) < 1.0f);  // down to the chasm's edge
    CHECK(std::fabs(at(8, 60) - 20.0f) < 0.1f && std::fabs(at(20, -60) - 20.0f) < 0.1f);  // the sea beside it
    int steep = 0;
    for (int x = 16; x < 38; ++x) steep += std::fabs(land(x + 1, 8) - land(x, 8)) > 16.0f ? 1 : 0;
    CHECK_EQ(steep, 0);
}

// (F134; prt_fild01's and prt_fild02's far south, five more such stairs) by a neighbour's lower sea the sheet goes up
// from its level faster than the land eased to that level did, so it ended over land up to 10 under it beside a bank
TEST(outskirts_the_sea_ends_at_the_land_by_a_lower_sea) {
    SeaRing s;
    const auto chasm = [](int x, int y) { return x < 90 && y >= 20 && y < 32; };
    s.shown = [chasm](int x, int y) { return chasm(x, y) ? 170.0f : y < 20 ? 80.0f : -10.0f; };
    s.water = [](int, int y, bool& sea) { return y < 20 ? (sea = true, 80.0f) : std::nanf(""); };
    s.lay();
    s.o.ringBed = [](int x, int y) { return SeaRing::theirs(x, y) && y < 20 ? 110.0f : std::nanf(""); };
    const auto other = [](int x, int y) {
        return SeaRing::theirs(x, y) || SeaRing::far(x) || (x >= 0 && y >= 0 && x < 16 && y < 16);
    };
    int turns = 0;
    CHECK_EQ(s.bare(0.5f, other, &turns), 0);
    CHECK_EQ(turns, 0);
    const auto land = s.land();
    CHECK(std::fabs(land(60, 26) - 170.0f) < 1.0f && std::fabs(land(60, 50) + 10.0f) < 1.0f);  // the edges' own
}

// 3.0.27-beta.59 (F141; the offline pictures of cmd_fild08 looking north and of ve_fild07 looking south): 19 cells
// between our own sea and a neighbour's plain 50 lower the bank past our edge stands over the sea from its second cell
// on - our water ended at the edge over the first one's low side, a ledge with a dark slope behind it, and beside the
// sheet's end a pool was cut off straight. The sea goes on to the land there; none where the bank has no room at all
TEST(outskirts_the_sea_goes_on_to_the_bank_by_our_edge) {
    for (const int wide : {19, 10}) {
        SeaRing s;
        const auto theirs = [wide](int x, int y) { return x >= 16 + wide && x < 90 && y >= -40 && y < 60; };
        const auto ours = [](int x, int y) { return x >= 0 && y >= 0 && x < 16 && y < 16; };
        s.lay();
        for (gnd::Cell& c : s.g.cells)
            for (float& h : c.h) h = 32.0f;  // our own sea's bed, 12 under it
        s.o.waterLevel = 20.0f;
        s.o.covered = theirs;
        s.o.ringHeight = [&](int x, int y) { return theirs(x, y) ? 70.0f : std::nanf(""); };
        s.o.ringWater = [](int, int, int, bool&) { return std::nanf(""); };
        const std::vector<float> sea = s.sheet();
        const auto at = [&sea](int x, int y) {
            return sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) + size_t(x - SeaRing::kFrom)];
        };
        const auto land = s.land();
        CHECK(std::fabs(land(16, 8) - 32.0f) < 0.01f && std::fabs(land(16 + wide, 8) - 70.0f) < 0.01f);
        int bare = 0, on = 0;  // our water's sides with none past them, the sheet's cells by our edge
        for (int y = 0; y < 16; ++y) on += std::isnan(at(16, y)) ? 0 : 1;
        for (int x = 16; x < 16 + wide; ++x)
            for (int y = -20; y < 36; ++y)
                for (int d = 0; d < 4 && !std::isnan(at(x, y)); ++d) {
                    const int a = x + (d == 0) - (d == 1), b = y + (d == 2) - (d == 3);
                    if (!std::isnan(at(a, b)) || ours(a, b)) continue;
                    const float p = land(x + (d == 0), y + (d == 2)), q = land(x + (d != 1), y + (d != 3));
                    bare += std::max(p, q) > at(x, y) + 0.5f ? 1 : 0;
                }
        if (wide == 19) {
            CHECK_EQ(on, 16);
            CHECK_EQ(bare, 0);
            CHECK(land(18, 8) < 20.0f - 2.0f);  // the bank
        } else {
            CHECK_EQ(on, 0);
        }
    }
}

// low ground round our map and the neighbour's no sea reaches - the next map's lies past a ridge, 80 over it or 10:
// no sheet in the hollow, no bank along its edges nor a shore, the ground as if there were no sea (ra_fild09's south:
// a dam 180 high straight along the whole edge, a strip of the sea behind it, the sea itself 100 cells on past the
// hills)
TEST(outskirts_no_sea_in_a_hollow_it_never_reaches) {
    for (const float level : {-100.0f, -30.0f}) {
        SeaRing s;
        s.shown = [](int, int) { return -20.0f; };
        s.water = [](int, int, bool&) { return std::nanf(""); };
        s.lay();
        s.o.holeSea = [](int x, int) { return x < -60 ? 1.0f : 0.0f; };
        s.o.farGround = [level](int x, int, outskirts::FarPoint& p) {
            const bool ridge = x >= -60 && x <= -40, sea = x >= -200 && x <= -100;
            if (!ridge && !sea) return false;
            p.share = 1.0f, p.height = ridge ? level - 50.0f : level + 25.0f;
            p.water = sea ? level : std::nanf(""), p.sea = sea;
            return true;
        };
        const std::vector<float> sea = s.sheet();
        const auto at = [&sea](int x, int y) {
            return sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) + size_t(x - SeaRing::kFrom)];
        };
        CHECK(std::fabs(at(-80, 8) - level) < 1.0f);  // past the ridge the sea
        const auto land = s.land();
        int laid = 0;  // seen: over the land (3.0.27-beta.59: that goes up from the hollow to the ridge's height)
        for (int y = SeaRing::kFrom; y < SeaRing::kFrom + SeaRing::kSide; ++y)
            for (int x = -36; x < SeaRing::kFrom + SeaRing::kSide; ++x) laid += at(x, y) < land(x, y) ? 1 : 0;
        CHECK_EQ(laid, 0);
        s.o.water = false;
        const auto dry = s.land();
        int off = 0;
        for (int y = -80; y < 90; ++y)
            for (int x = -36; x < 100; ++x) off += std::fabs(land(x, y) - dry(x, y)) > 0.01f ? 1 : 0;
        CHECK_EQ(off, 0);
    }
}

// a river 28 under the sea, a shore 8 under it past its one end (Izlude's south: pay_fild04's at 70, the sea at 45):
// come down by the shore the sea is near the river's end alone, the rest of it told too low - a green shoal piled up
// in the sea before it (54 at 57.7). One water, met whole
TEST(outskirts_the_sea_meets_a_river_along_the_whole_of_it) {
    SeaRing s;
    const auto river = [](int x, int y) { return x < 100 && y >= -38 && y < 6; };
    const auto low = [](int x, int y) { return x < 100 && y >= 20 && y < 30; };
    s.shown = [river, low](int x, int y) { return river(x, y) ? 48.0f : low(x, y) ? 28.0f : -10.0f; };
    s.water = [river](int x, int y, bool&) { return river(x, y) ? 48.0f : std::nanf(""); };
    s.lay();
    CHECK_EQ(s.dams(1.5f), 0);
    const std::vector<float> sea = s.sheet();
    const auto at = [&sea](int x, int y) {
        return sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) + size_t(x - SeaRing::kFrom)];
    };
    const auto land = s.land();
    int dry = 0;
    for (int y = -38; y < 6; ++y)
        for (int x = 42; x < 59; ++x) dry += land(x, y) < at(x, y) + 4.0f || std::isnan(at(x, y)) ? 1 : 0;
    CHECK_EQ(dry, 0);  // its bed under it all the way out
    CHECK(std::fabs(at(59, 3) - 48.0f) < 1.5f && std::fabs(at(59, -34) - 48.0f) < 1.5f);
}

// our own edge a sea's bed whose outer cells the ring lids (Alberta: the makers' black frame 7 under its water at 43,
// a next map's sea at 20): the lids' water ours - the sea held at its very level there, its bed under it by them (a
// black line along the whole edge: the bed on the water's level, the sea half a unit lower)
TEST(outskirts_the_sea_by_our_lids_under_the_water) {
    SeaRing s;
    s.shown = [](int, int) { return 40.0f; };
    s.water = [](int, int, bool& sea) { return sea = true, 40.0f; };
    s.lay();
    for (gnd::Cell& c : s.g.cells)
        for (float& h : c.h) h = 50.0f;  // all under our water at 43
    s.o.waterLevel = 43.0f;
    std::vector<uint8_t> lids(256, 0);
    for (int i = 0; i < 16; ++i)
        for (int k = 0; k < 2; ++k)
            lids[size_t(i) * 16 + size_t(k)] = lids[size_t(i) * 16 + size_t(15 - k)] = 1,
            lids[size_t(k) * 16 + size_t(i)] = lids[size_t(15 - k) * 16 + size_t(i)] = 1;
    s.o.lids = &lids;
    const auto ours = [](int x, int y) { return x >= 0 && y >= 0 && x < 16 && y < 16; };
    const auto height = s.o.ringHeight;
    s.o.ringHeight = [height, ours](int x, int y) { return ours(x, y) ? 43.0f : height(x, y); };  // its water's
    const auto water = s.o.ringWater;
    s.o.ringWater = [water, ours](int x, int y, int k, bool& sea) {
        return ours(x, y) ? 43.0f : water(x, y, k, sea);
    };
    const std::vector<float> sea = s.sheet();
    const auto at = [&sea](int x, int y) {
        return sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) + size_t(x - SeaRing::kFrom)];
    };
    const auto land = s.land();
    for (int k = 0; k < 16; ++k) {
        CHECK(std::fabs(at(k, 16) - 43.0f) < 0.3f && std::fabs(at(k, -1) - 43.0f) < 0.3f);
        for (int d = 0; d < 4; ++d)
            CHECK(land(k, 17 + d) > at(k, 16 + d) + 4.0f && land(k, -1 - d) > at(k, -1 - d) + 4.0f);
    }
}

// a neighbour's lake by land that is lower than the sea and so under it (glast_01's south west corner looking out: a
// thin green line under the water along the whole edge, its moat's level and the sea's one): the land under the sheet
// not eased up to the lake's surface, wherever the hole's sea begins
TEST(outskirts_no_ridge_between_two_waters_of_one_level) {
    SeaRing s;
    s.shown = [](int, int) { return 20.0f; };
    s.water = [](int, int, bool&) { return 20.0f; };
    s.lay();
    for (gnd::Cell& c : s.g.cells)
        for (float& h : c.h) h = 32.0f;
    s.o.waterLevel = 40.0f;                                            // ours dry, 12 lower than the sea about
    s.o.holeSea = [](int x, int) { return x > 30 ? 0.0f : 1.0f; };  // the painted sea further out alone
    s.o.ringBed = [](int x, int y) { return SeaRing::theirs(x, y) ? 45.0f : std::nanf(""); };
    const std::vector<float> sea = s.sheet();
    const auto at = [&sea](int x, int y) {
        return sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) + size_t(x - SeaRing::kFrom)];
    };
    const auto land = s.land();
    CHECK(std::fabs(at(58, 4) - 20.0f) < 1.5f);
    int shallow = 0;
    for (int x = 46; x <= 60; ++x) shallow += land(x, 4) < at(std::min(x, 59), 4) + 5.0f ? 1 : 0;
    CHECK_EQ(shallow, 0);
}

// the neighbour's lake 40 deep by the sea over our low land, 12 under it (gef_fild12's south east: a light square of
// shallow bed with straight edges seen through the water, in the gap between three neighbours): the land under the
// sheet down to the lake's bed by its edge, up again over the ease's cells
TEST(outskirts_the_bed_goes_on_from_a_deeper_lakes) {
    SeaRing s;
    s.shown = [](int, int) { return 20.0f; };
    s.water = [](int, int, bool&) { return 20.0f; };
    s.lay();
    for (gnd::Cell& c : s.g.cells)
        for (float& h : c.h) h = 32.0f;
    s.o.waterLevel = 40.0f;
    s.o.holeSea = [](int, int) { return 0.5f; };
    s.o.ringBed = [&s](int x, int y) { return s.theirs(x, y) ? 60.0f : std::nanf(""); };
    const auto land = s.land();
    CHECK(std::fabs(land(60, 4) - 60.0f) < 0.5f && land(56, 4) > 50.0f);
    float last = land(60, 4);
    int steep = 0;
    for (int x = 59; x > 40; --x) steep += std::fabs(land(x, 4) - last) > 6.0f ? 1 : 0, last = land(x, 4);
    CHECK_EQ(steep, 0);
    // from a shallower lake's down to the sea's within a few cells (F131), no shelf of light out past them
    s.o.holeSea = [](int, int) { return 1.0f; };
    const auto before = s.land();
    s.o.ringBed = [&s](int x, int y) { return s.theirs(x, y) ? 23.0f : std::nanf(""); };
    const auto after = s.land();
    int moved = 0;
    for (int x = 20; x < 54; ++x) moved += after(x, 4) < before(x, 4) - 25.5f ? 1 : 0;
    CHECK_EQ(moved, 0);
    CHECK(after(50, 4) > 34.0f);
}

// 3.0.27-beta.58 (alb2trea by Alberta's quay, a thin dotted black line on the sea): the ring's water has a corner at
// every cell where it isn't level - the sheet's side beside it goes by each of them, no slit between the two
TEST(outskirts_the_sheets_side_goes_by_every_corner_of_the_rings_water) {
    SeaRing s;
    s.shown = [](int, int) { return 60.0f; };
    s.water = [](int, int, bool& sea) { return sea = true, 0.0f; };
    s.lay();
    const auto level = [](int y) { return 10.0f + 4.0f * std::sin(float(y) * 0.21f); };  // at a corner's row
    s.o.ringWater = [&level](int x, int y, int k, bool& sea) {
        return SeaRing::theirs(x, y) ? (sea = true, level(y + (k >> 1))) : std::nanf("");
    };
    const std::vector<float> f = outskirts::seaFrame(s.g, s.o);
    float worst = 0.0f;
    int met = 0;
    for (size_t t = 0; t + 9 <= f.size(); t += 9)
        for (size_t k = 0; k < 3; ++k) {
            const float* p = &f[t + k * 3];
            const float* q = &f[t + (k + 1) % 3 * 3];
            const float* r = &f[t + (k + 2) % 3 * 3];
            const auto cell = [&s](float v) { return v / s.g.zoom + 8.0f; };
            if (std::fabs(cell(p[0]) - 60.0f) > 0.01f || std::fabs(cell(q[0]) - 60.0f) > 0.01f) continue;
            if (cell(r[0]) > 60.0f) continue;  // a side of it at the ring's west edge
            const float from = cell(std::min(p[2], q[2])), to = cell(std::max(p[2], q[2]));
            const float h0 = p[2] < q[2] ? p[1] : q[1], h1 = p[2] < q[2] ? q[1] : p[1];
            for (int y = std::max(-40, int(std::lround(from))); y <= std::min(60, int(std::lround(to))); ++y) {
                const float at = h0 + (h1 - h0) * (float(y) - from) / (to - from);
                worst = std::max(worst, std::fabs(at - level(y)));
                ++met;
            }
        }
    CHECK(met > 100);
    CHECK(worst < 0.05f);
}

// 3.0.27-beta.58 (F131, izlude's and hu_fild06's south: the neighbour's light shelf cut off by a straight line where
// our sea's deep bed begins): from a shallower bed under the same sea down to ours, within a few cells, never over it
TEST(outskirts_the_bed_goes_down_from_a_neighbours_shelf) {
    SeaRing s;
    s.shown = [](int, int) { return 0.0f; };
    s.water = [](int, int, bool& sea) { return sea = true, 0.0f; };
    s.lay();
    for (gnd::Cell& c : s.g.cells)
        for (float& h : c.h) h = 60.0f;
    s.o.ringBed = [&s](int x, int y) { return s.theirs(x, y) ? 12.0f : std::nanf(""); };
    const auto land = s.land();
    CHECK(std::fabs(land(60, 4) - 12.0f) < 0.5f);
    int steep = 0, over = 0;
    for (int x = 60; x > 30; --x) {
        steep += std::fabs(land(x - 1, 4) - land(x, 4)) > 15.0f ? 1 : 0;
        over += land(x, 4) < 11.5f ? 1 : 0;  // up is -y: a ridge over the shelf
    }
    CHECK_EQ(steep, 0);
    CHECK_EQ(over, 0);
    CHECK(land(52, 4) > 58.0f && land(90, -48) > 58.0f);  // the deep bed a few cells off
    // a bed at the sea's level draws none up to it: no strip of sand along the edge
    s.o.ringBed = [&s](int x, int y) { return s.theirs(x, y) ? 0.2f : std::nanf(""); };
    const auto bar = s.land();
    int strip = 0;
    for (int x = 59; x > 30; --x) strip += bar(x, 4) < 20.0f ? 1 : 0;
    CHECK_EQ(strip, 0);
}

// 3.0.27-beta.58 (F130, alberta's south: a tuft of grass in the open sea right by the corner of pay_fild06's water): a
// neighbour's sea at 50 over ours - round its corners the sea falls away from its level faster than the land eased
// from it; past a water the sea meets the land stays the sea's bed
TEST(outskirts_no_islet_by_a_corner_of_the_seas) {
    SeaRing s;
    s.shown = [](int, int) { return -50.0f; };
    s.water = [](int, int, bool& sea) { return sea = true, -50.0f; };
    s.lay();
    s.o.ringBed = [&s](int x, int y) { return s.theirs(x, y) ? -20.0f : std::nanf(""); };
    const std::vector<float> sea = s.sheet();
    const auto land = s.land();
    int over = 0, by = 0;
    for (int y = -60; y < 80; ++y)
        for (int x = 40; x < 140; ++x) {
            const float level = sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) + size_t(x - SeaRing::kFrom)];
            if (std::isnan(level)) continue;
            const float lies = 0.25f * (land(x, y) + land(x + 1, y) + land(x, y + 1) + land(x + 1, y + 1));
            ++by, over += lies < level ? 1 : 0;  // up is -y
        }
    CHECK(by > 5000);
    CHECK_EQ(over, 0);
    CHECK_EQ(s.dams(1.5f), 0);
}

// (F130, lou_fild01's corners: a round islet of sand in the open sea, a light strip from it along both edges) past our
// own edge wholly under our water its bed goes on down to the sea's: no ridge up towards the mean of all the edges
TEST(outskirts_no_ridge_past_our_own_sea) {
    gnd::Ground g = groundOf();
    for (int y = 0; y < g.height; ++y)
        for (int x = 0; x < g.width; ++x)
            for (float& h : g.cells[size_t(y) * size_t(g.width) + size_t(x)].h) h = x > 9 || y > 9 ? -150.0f : 21.0f;
    outskirts::Options o;
    o.relief = o.coasts = false;
    o.water = true, o.waterLevel = 10.0f;
    const std::vector<float> h = outskirts::heightsOf(g, o, -40, -40, 0, 0);
    const auto at = [&h](int x, int y) { return h[size_t(y + 40) * 41u + size_t(x + 40)]; };
    float corner = 0.0f, side = 0.0f;
    for (int d = 1; d <= 30; ++d) corner = std::max(corner, 21.0f - at(-d, -d));
    CHECK(corner < 1.0f);
    CHECK(std::fabs(at(-30, -30) - 25.0f) < 1.0f);  // the sea's bed there
    const std::vector<float> west = outskirts::heightsOf(g, o, -40, 0, 0, 6);
    for (int d = 1; d <= 30; ++d) side = std::max(side, 21.0f - west[size_t(4) * 41u + size_t(40 - d)]);
    CHECK(side < 1.0f);
}

// land going slowly down under the sea along the edge of that lake (prt_fild03's south: the shore in scallops a cell
// wide, the bed the lake's 15 deep right from where the land goes under): down to its bed over some cells, not 38 in
// one
TEST(outskirts_the_shore_by_a_deeper_lake_no_stair) {
    SeaRing s;
    s.shown = [](int, int) { return 20.0f; };
    s.water = [](int, int, bool&) { return 20.0f; };
    s.lay();
    for (gnd::Cell& c : s.g.cells)
        for (float& h : c.h) h = 32.0f;
    s.o.waterLevel = 40.0f;
    s.o.holeSea = [](int x, int) { return x > 30 ? 0.0f : 1.0f; };
    s.o.ringBed = [&s](int x, int y) { return s.theirs(x, y) ? 60.0f : std::nanf(""); };
    s.o.farGround = [far = s.o.farGround](int x, int y, outskirts::FarPoint& p) {
        if (x < 30) return far(x, y, p);
        p.share = 0.9f, p.height = 20.0f + 0.5f * float(y - 4), p.water = std::nanf(""), p.sea = false;
        return true;
    };
    const auto land = s.land();
    CHECK(land(54, -34) < 20.0f && land(58, 54) > 50.0f);
    int steep = 0;
    for (int y = -34; y < 54; ++y) steep += std::fabs(land(58, y + 1) - land(58, y)) > 20.0f ? 1 : 0;
    CHECK_EQ(steep, 0);
}

// 3.0.27-beta.59 (F144; cmd_fild09 looking west: a bar of sand in the sea, straight along the neighbour's edge; rivers
// ending at a ruled line, up to 116 cells on 87 of 180 rings): past a neighbour's water, the sea's sheet over it, the
// land goes up from the bed there, not from the surface - out of the water by itself, the lower the land the further
// off
TEST(outskirts_the_land_comes_out_of_a_neighbours_water_by_itself) {
    SeaRing s;
    s.shown = [](int, int) { return 20.0f; };
    s.water = [](int, int, bool&) { return 20.0f; };
    s.lay();
    for (gnd::Cell& c : s.g.cells)
        for (float& h : c.h) h = 32.0f;
    s.o.waterLevel = 20.0f;
    s.o.holeSea = [](int x, int) { return x > 30 ? 0.0f : 1.0f; };
    s.o.ringBed = [](int x, int y) { return SeaRing::theirs(x, y) ? 35.0f : std::nanf(""); };
    float over = 3.0f;
    s.o.farGround = [&over, far = s.o.farGround](int x, int y, outskirts::FarPoint& p) {
        if (x < 30) return far(x, y, p);
        p.share = 0.99f, p.height = 20.0f - over, p.water = std::nanf(""), p.sea = false;
        return true;
    };
    const auto shoreAt = [&](float* steepest) {  // how far off the neighbour's west side the land stands out
        const auto land = s.land();
        *steepest = 0.0f;
        for (int x = 59; x > 40; --x) *steepest = std::max(*steepest, std::fabs(land(x, 10) - land(x + 1, 10)));
        CHECK(std::fabs(land(60, 10) - 35.0f) < 0.1f);  // the neighbour's bed
        CHECK(std::fabs(land(40, 10) - (20.0f - over)) < 1.0f);
        for (int off = 1; off < 20; ++off)
            if (land(60 - off, 10) < 20.0f) return off;
        return 20;
    };
    float steep = 0.0f;
    const int low = shoreAt(&steep);
    CHECK(low >= 8 && low <= 12);
    CHECK(steep < 4.0f);
    over = 12.0f;
    const int middle = shoreAt(&steep);
    CHECK(middle < low && middle >= 4);
    over = 60.0f;
    const int high = shoreAt(&steep);
    CHECK(high < middle && high >= 2);
    CHECK(steep < 14.0f);
    const auto others = [](int x, int y) {
        return SeaRing::theirs(x, y) || SeaRing::far(x) || (x >= 0 && x < 16 && y >= 0 && y < 16);
    };
    CHECK_EQ(s.bare(1.0f, others), 0);
    // by a higher edge beside it too, to whose height the edge's own goes over off it (moc_fild08's south east: the
    // land a cell off that water 46 over its bed, a black wall)
    const auto high2 = [](int x, int y) { return x >= 20 && x < 60 && y >= -40 && y < -10; };
    s.o.covered = [high2](int x, int y) { return SeaRing::theirs(x, y) || high2(x, y); };
    s.o.ringHeight = [high2](int x, int y) {
        return high2(x, y) ? -40.0f : SeaRing::theirs(x, y) ? 20.0f : std::nanf("");
    };
    const auto beside = s.land();
    for (int y = -5; y < 14; ++y) {
        CHECK(beside(59, y) > 20.0f && beside(59, y) < 35.0f);
        CHECK(beside(60, y) - beside(59, y) < 15.0f);
    }
    // no sheet there: the land holds the neighbour's water, as before
    over = 3.0f;
    for (gnd::Cell& c : s.g.cells)
        for (float& h : c.h) h = 10.0f;
    s.o.seaHoles = false;
    const auto land = s.land();
    for (int x = 59; x > 50; --x) CHECK(land(x, 10) < 20.1f);
}

// our own cells with no ground of the makers' are no water's either: those a neighbour's rectangle lies over
// (ra_fild08's south rows, under ra_fild12's: the sea past the map, 70 over them, laid a strip of itself two cells
// wide in the air along the whole edge) and those the near ring lids
TEST(outskirts_no_sea_over_the_rings_cells_within_the_map) {
    SeaRing s;
    s.shown = [](int, int) { return -120.0f; };
    s.water = [](int, int, bool& sea) { return sea = true, -120.0f; };
    s.lay();
    for (gnd::Cell& c : s.g.cells)
        for (float& h : c.h) h = -125.0f;  // no edge lower than the sea: no bank keeps it off
    std::vector<uint8_t> lids(256, 0);
    for (int y = 0; y < 16; ++y) {
        lids[size_t(y) * 16] = lids[size_t(y) * 16 + 1] = 1;                        // the west columns: lids
        s.g.cells[size_t(y) * 16 + 14].top = s.g.cells[size_t(y) * 16 + 15].top = -1;  // the east ones open
    }
    s.o.lids = &lids;
    const auto under = [](int x, int y) { return x >= 14 && x < 60 && y >= -60 && y < 76; };  // another neighbour
    s.o.covered = [under](int x, int y) { return SeaRing::theirs(x, y) || under(x, y); };
    s.o.ringHeight = [&s, under](int x, int y) {
        if (under(x, y) || (x >= 0 && x < 2 && y >= 0 && y < 16)) return -125.0f;
        return SeaRing::theirs(x, y) ? s.shown(x, y) : std::nanf("");
    };
    const std::vector<float> sea = s.sheet();
    int over[2] = {0, 0};
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
            over[x > 7] += std::isnan(sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) +
                                          size_t(x - SeaRing::kFrom)]) ? 0 : 1;
    CHECK_EQ(over[0], 0);
    CHECK_EQ(over[1], 0);
}

// its slope down to the plain has no water over it: in the light of dry land, not of a bed as deep under the sea
TEST(outskirts_the_bank_by_a_low_plain_in_dry_light) {
    SeaRing s;
    s.shown = [](int, int) { return 130.0f; };
    s.water = [](int, int, bool&) { return std::nanf(""); };
    s.lay();
    const terrain::Mesh m = outskirts::build(s.g, terrain::lightmapAtlas(s.g), terrain::Sun{}, s.o);
    int slope = 0, dark = 0, bed = 0;
    for (const terrain::Vertex& v : m.vertices) {
        if (terrain::isWall(v)) continue;
        const float x = v.pos[0] / s.g.zoom + 8.0f, y = v.pos[2] / s.g.zoom + 8.0f;
        const int light = int(v.color >> 8 & 0xFFu);
        if (x > 48.0f && x < 60.0f && y > -20.0f && y < 40.0f && v.pos[1] > 40.0f && v.normal[1] < -0.5f)
            ++slope, dark += light < 90 ? 1 : 0;
        if (x > -60.0f && x < -30.0f && y > -20.0f && y < 40.0f) bed = std::max(bed, light);
    }
    CHECK(slope > 100);
    CHECK_EQ(dark, 0);
    CHECK(bed > 0 && bed < 90);
}

// 3.0.27-beta.59 (F137; yuno_fild11's south east: the next map's river ended 37-43 over the sea past it, a plate of
// water in the air over its dark mouth): it comes down to the sea over kRunOut cells of water, its bed under it all
// the way; a pond behind a bank stays as it is. The next map west of x -60, its land at -70 (its share over the first
// 12 cells), the river at -50 (y -4 to 12), 10 deep, a pond from x -80 on (y 40 to 46)
namespace {
SeaRing riverToTheSea(outskirts::Runs& runs, bool slant = false, int edge = -60, float deep = 10.0f) {
    SeaRing s;
    s.shown = [](int, int) { return -20.0f; };
    s.water = [](int, int, bool&) { return std::nanf(""); };
    s.lay();
    s.o.farGround = [slant, edge, deep](int x, int y, outskirts::FarPoint& p) {  // slant: its north bank askew
        const auto wet = [slant](int in, int j) {
            return (j >= -4 && j <= (slant ? 12 + in : 12)) || (in >= 20 && in <= 30 && j >= 40 && j <= 46);
        };
        const int in = edge - x;  // cells from its edge
        if (in < 0 || in > 140) return false;
        const float t = std::clamp(float(in) / 12.0f, 0.0f, 1.0f);
        p.share = t * t * (3.0f - 2.0f * t);
        p.height = wet(in, y) ? deep - 50.0f : -70.0f;
        for (int k = 0; k < 9; ++k)  // told at every corner of a wet cell (nearring::farGroundOf)
            if (wet(in - 1 + k % 3, y - 1 + k / 3)) p.water = -50.0f;
        return p.share > 0.0f;
    };
    s.o.runs = &runs;
    return s;
}
}  // namespace
TEST(outskirts_a_next_maps_river_runs_down_to_the_sea) {
    outskirts::Runs runs;
    const SeaRing s = riverToTheSea(runs);
    const std::vector<float> sea = s.sheet();
    const auto at = [&sea](int x, int y) {
        return sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) + size_t(x - SeaRing::kFrom)];
    };
    const auto land = s.land();
    CHECK(std::fabs(at(-60, 4)) < 1.0f);  // the sea by its mouth
    float steepest = 0.0f;
    int up = 0, out = 0, across = 0;
    for (int y = -3; y <= 11; ++y) {
        CHECK(std::fabs(runs.at(-60, y, -50.0f)) < 1.0f);  // at its map's edge the sea's own
        CHECK(std::fabs(runs.at(-90, y, -50.0f) + 50.0f) < 0.01f);  // further in its level
        for (int x = -61; x >= -100; --x) {
            const float h = runs.at(x, y, -50.0f);
            steepest = std::max(steepest, std::fabs(h - runs.at(x + 1, y, -50.0f)));
            up += h > runs.at(x + 1, y, -50.0f) + 0.01f ? 1 : 0;  // up is -y: never down going inland
            out += land(x, y) < h + 5.0f ? 1 : 0;                 // its bed out of it, or nearly
            across += std::fabs(h - runs.at(x, 4, -50.0f)) > 1.5f ? 1 : 0;
        }
    }
    CHECK_EQ(up, 0);
    CHECK_EQ(out, 0);
    CHECK_EQ(across, 0);  // as high from bank to bank: the sheet goes on under the banks, not seen by the river there
    CHECK(steepest < 1.6f * 50.0f / float(outskirts::kRunOut));
    CHECK(std::fabs(land(-100, 4) + 40.0f) < 0.1f);  // level, its bed as it was
    for (int y = 40; y <= 46; ++y)
        for (int x = -90; x <= -80; ++x) CHECK(std::fabs(runs.at(x, y, -50.0f) + 50.0f) < 0.01f);
    // on its banks as high as the water nearest to them, as far as a sheet grows to a quad's shore (4 cells here);
    // further on they are asked for no water
    for (int x = -62; x >= -74; x -= 3)
        for (int off = 1; off <= 4; ++off) {
            CHECK(std::fabs(runs.at(x, -4 - off, -50.0f) - runs.at(x, -4, -50.0f)) < 0.01f);
            CHECK(std::fabs(runs.at(x, 12 + off, -50.0f) - runs.at(x, 12, -50.0f)) < 0.01f);
        }
    for (int off = 7; off <= 26; ++off) CHECK(!runs.by(-66, -4 - off) && !runs.by(-66, 12 + off));
    // no sheet by it: none runs
    outskirts::Options none = s.o;
    none.seaHoles = false, none.holeSea = nullptr, none.water = false;
    outskirts::heightsOf(s.g, none, 0, 0, 0, 0);
    outskirts::build(s.g, terrain::lightmapAtlas(s.g), terrain::Sun{}, none);
    CHECK_EQ(runs.at(-61, 4, -50.0f), -50.0f);
}
// what stands out of it there in the light of dry land (the land by the mouths near black: dark by the river's level
// 40 over it)
TEST(outskirts_the_land_by_a_rivers_mouth_in_dry_light) {
    outskirts::Runs runs;
    const SeaRing s = riverToTheSea(runs);
    const terrain::Mesh m = outskirts::build(s.g, terrain::lightmapAtlas(s.g), terrain::Sun{}, s.o);
    int dry = 0, dark = 0, under = 0, bright = 0;
    for (const terrain::Vertex& v : m.vertices) {
        if (terrain::isWall(v)) continue;
        const float x = v.pos[0] / s.g.zoom + 8.0f, y = v.pos[2] / s.g.zoom + 8.0f;
        if (x < -84.0f || x > -61.0f || y < -4.0f || y > 12.0f || v.normal[1] > -0.5f) continue;
        const float water = runs.at(int(std::lround(x)), int(std::lround(y)), -50.0f);
        const int light = int(v.color >> 8 & 0xFFu);
        if (v.pos[1] < water - 1.0f) ++dry, dark += light < 90 ? 1 : 0;
        if (v.pos[1] > water + 9.0f) ++under, bright += light > 120 ? 1 : 0;
    }
    CHECK_EQ(dark, 0);
    CHECK(under > 20);
    CHECK_EQ(bright, 0);
}

// the water's line on the sides of the land's wide quads there at the height the water has at that very place (by the
// low corner's alone up to a half of the fall off it: teeth of the sheet's cells along the banks)
TEST(outskirts_the_shore_of_a_river_on_its_way_down) {
    outskirts::Runs runs;
    const SeaRing s = riverToTheSea(runs, true);
    const terrain::Mesh m = outskirts::build(s.g, terrain::lightmapAtlas(s.g), terrain::Sun{}, s.o);
    const auto level = [&runs](float x, float y) {  // the sheet's, between the corners of its cell
        const int i = int(std::floor(x)), j = int(std::floor(y));
        const float u = x - float(i), v = y - float(j);
        const auto at = [&](int a, int b) { return runs.at(i + a, j + b, -50.0f); };
        return (at(0, 0) * (1.0f - u) + at(1, 0) * u) * (1.0f - v) + (at(0, 1) * (1.0f - u) + at(1, 1) * u) * v;
    };
    std::map<std::pair<int, int>, float> tops;  // the land's height at a place, the skirts' feet under it left out
    for (const terrain::Vertex& v : m.vertices) {
        if (terrain::isWall(v) || v.normal[1] > -0.2f) continue;
        const std::pair<int, int> at{int(std::lround(v.pos[0] * 10.0f)), int(std::lround(v.pos[2] * 10.0f))};
        const auto [it, fresh] = tops.emplace(at, v.pos[1]);
        if (!fresh) it->second = std::min(it->second, v.pos[1]);  // up is -y
    }
    int on = 0, off = 0;
    for (const auto& [at, height] : tops) {
        const float x = float(at.first) / (10.0f * s.g.zoom) + 8.0f, y = float(at.second) / (10.0f * s.g.zoom) + 8.0f;
        if (x < -90.0f || x > -62.0f || y < -12.0f || y > 40.0f) continue;
        if (std::fabs(x - std::round(x)) < 0.01f && std::fabs(y - std::round(y)) < 0.01f) continue;  // a cell's corner
        if (x > -64.0f && std::fabs(height) < 0.01f) continue;  // the sea's own shore
        ++on, off += std::fabs(height - level(x, y)) > 1.5f ? 1 : 0;
    }
    CHECK(on > 8);
    CHECK_EQ(off, 0);
}

// far off, where the land's quads are 8 cells wide and more, a shallow river covers its bed as well (a straight side
// of a quad stood 3 out of the water's hollow curve)
TEST(outskirts_a_far_river_covers_its_bed) {
    for (int turn = 0; turn < 8; ++turn) {
        const bool slant = turn >= 4;
        const int edge = -250 - 2 * (turn % 4);
        outskirts::Runs runs;
        const SeaRing s = riverToTheSea(runs, slant, edge, 3.0f);
        const terrain::Mesh m = outskirts::build(s.g, terrain::lightmapAtlas(s.g), terrain::Sun{}, s.o);
        constexpr int kWest = -340, kAcross = 90, kDown = 40, kNorth = -8;  // the corners looked at
        std::vector<float> top(size_t(kAcross) * size_t(kDown), 1e9f);     // the land's highest there (up is -y)
        std::vector<size_t> of(m.indices.size());  // each index's vertex: counted from its batch's first
        for (const terrain::Batch& batch : m.batches)
            for (uint32_t k = 0; k < batch.indexCount; ++k)
                of[batch.firstIndex + k] = batch.firstVertex + m.indices[batch.firstIndex + k];
        for (size_t t = 0; t + 3 <= of.size(); t += 3) {
            float x[3], y[3], h[3];
            bool wall = false;
            for (size_t k = 0; k < 3; ++k) {
                const terrain::Vertex& v = m.vertices[of[t + k]];
                wall |= terrain::isWall(v);
                x[k] = v.pos[0] / s.g.zoom + 8.0f, y[k] = v.pos[2] / s.g.zoom + 8.0f, h[k] = v.pos[1];
            }
            const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
            if (wall || std::fabs(area) < 1e-3f) continue;
            const auto low = [](const float* p) { return int(std::ceil(std::min({p[0], p[1], p[2]}) - 1e-3f)); };
            const auto high = [](const float* p) { return int(std::floor(std::max({p[0], p[1], p[2]}) + 1e-3f)); };
            for (int b = std::max(kNorth, low(y)); b <= std::min(kNorth + kDown - 1, high(y)); ++b)
                for (int a = std::max(kWest, low(x)); a <= std::min(kWest + kAcross - 1, high(x)); ++a) {
                    const float px = float(a), py = float(b);
                    const float u = ((x[1] - px) * (y[2] - py) - (x[2] - px) * (y[1] - py)) / area;
                    const float v = ((x[2] - px) * (y[0] - py) - (x[0] - px) * (y[2] - py)) / area;
                    if (u < -1e-3f || v < -1e-3f || u + v > 1.001f) continue;
                    float& at = top[size_t(b - kNorth) * size_t(kAcross) + size_t(a - kWest)];
                    at = std::min(at, u * h[0] + v * h[1] + (1.0f - u - v) * h[2]);
                }
        }
        int seen = 0, out = 0;
        for (int x = edge - 1; x >= kWest; --x)
            for (int y = 0; y <= 8; ++y) {  // between the corners in its bed: past them a bank's side
                const size_t at = size_t(y - kNorth) * size_t(kAcross) + size_t(x - kWest);
                const float over = runs.at(x, y, -50.0f) - top[at];
                if (over < -1e8f) continue;  // no land there
                ++seen, out += over > 0.5f ? 1 : 0;
            }
        CHECK(seen > 500);
        CHECK_EQ(out, 0);
    }
}

// 3.0.27-beta.59 (F137; cmd_fild08's east, ein_fild07's west: plates of water in the air over the pits of their own
// ground laid down by the ring's edge): a next map's water goes with its ground. The ring from x 40 to 70, a lake of
// its own there at 25, 25 deep; past it the next map: its land at -40, its lake at -20, 10 deep out to x 160 (y 0 to
// 20) where the map ends, all of it `down` lower by the ring's edge, out by 16 cells - and `low` everywhere; past the
// lake `past`
namespace {
struct FarLake {
    gnd::Ground g = groundOf();
    outskirts::Options o;
    outskirts::Runs runs;
    float down = 45.0f, low = 0.0f, past = -40.0f;
    bool water = true;
    int dried = 1000;  // from there on left out
    int bank = 160;    // past its shore its land as far as there, then `past`
    int rise = 1000;   // from there on over the water again

    float laid(int x) const {
        const float t = std::clamp(float(x - 70) / 16.0f, 0.0f, 1.0f);
        return low + down * (1.0f - t * t * (3.0f - 2.0f * t));
    }
    float top(int x, int y) const { return runs.at(x, y, -20.0f); }
    terrain::Mesh lay() {
        o.relief = false;
        o.covered = [](int x, int) { return x >= 40 && x < 70; };
        o.ringHeight = [](int x, int) { return x >= 40 && x < 70 ? 25.0f : std::nanf(""); };
        o.ringBed = [](int x, int) { return x >= 40 && x < 70 ? 50.0f : std::nanf(""); };
        o.farGround = [this](int x, int y, outskirts::FarPoint& p) {
            if (x < 70 || x > 260) return false;
            const auto bed = [](int i, int j) { return i <= 160 && j >= 0 && j <= 20; };
            p.share = 1.0f, p.moved = laid(x) - (bed(x, y) ? 0.0f : 4.0f);  // its dry land a little less
            p.height = (bed(x, y) ? -10.0f : x > bank && x < rise ? past : -40.0f) + p.moved;
            p.dried = x >= dried;
            for (int k = -1; k <= 1 && water && !p.dried; ++k)  // told at every corner of a wet cell of its map
                if (bed(x, y + k) || (bank > 160 && bed(x - 1, y + k))) p.water = -20.0f;
            return true;
        };
        o.runs = &runs;
        return outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    }
};
}  // namespace
TEST(outskirts_a_next_maps_water_goes_with_its_ground) {
    FarLake lake;
    lake.lay();
    constexpr int kOff = 70 + outskirts::kRunOut;  // from there on none of the ring's water in it
    for (int x = kOff; x <= 140; ++x) {
        for (int y = 0; y <= 20; y += 5) CHECK(std::fabs(lake.top(x, y) - (-20.0f + lake.laid(x))) < 0.01f);
        for (const int y : {-1, 21})  // its banks as the beds beside them
            CHECK(std::fabs(lake.top(x, y) - (-20.0f + lake.laid(x))) < 0.5f);
    }
    CHECK(lake.top(kOff, 10) > -15.0f);  // down with it there
    for (int x = 70; x < kOff; ++x)
        CHECK(lake.top(x, 10) > -20.0f + lake.laid(x) - 0.01f && lake.top(x, 10) < 25.01f);
}

// by the ring's own water no lower than that; from higher down to it over kRunOut cells of water
TEST(outskirts_a_next_maps_water_comes_to_the_rings) {
    FarLake deep;
    deep.down = 70.0f;
    deep.lay();
    for (int x = 70; x < 86; ++x)
        CHECK(deep.top(x, 10) > std::min(-20.0f + deep.laid(x), 25.0f) - 0.01f && deep.top(x, 10) < 25.01f);
    FarLake high;
    high.down = 25.0f;
    high.lay();
    CHECK(std::fabs(high.top(70, 10) - 25.0f) < 0.01f);
    const int off = 70 + outskirts::kRunOut;
    CHECK(std::fabs(high.top(off, 10) - (-20.0f + high.laid(off))) < 0.01f);
    float steepest = 0.0f;
    for (int x = 71; x <= 90; ++x) {
        CHECK(high.top(x, 10) <= high.top(x - 1, 10) + 0.01f);  // up is -y: never down going out
        steepest = std::max(steepest, high.top(x - 1, 10) - high.top(x, 10));
    }
    CHECK(steepest < 6.0f);  // 20 over 12 cells and its ground's own slope
}

// where its map ends, a bed there: down to the bed over as many cells, dry at the edge - no wall of water
TEST(outskirts_a_next_maps_water_ends_on_its_bed) {
    for (const float past : {30.0f, -5.0f}) {  // up is -y: far lower, a little lower
        FarLake lake;
        lake.past = past;
        lake.lay();
        for (int y = 4; y <= 16; y += 4) {
            CHECK(lake.top(160, y) > -10.0f && lake.top(160, y) < -5.0f);
            CHECK(std::fabs(lake.top(160 - outskirts::kRunOut, y) + 20.0f) < 0.01f);
            for (int x = 149; x <= 160; ++x) CHECK(lake.top(x, y) >= lake.top(x - 1, y) - 0.01f);
        }
    }
}

// not told on the land a part of a water was left out of
TEST(outskirts_no_run_told_where_a_water_is_left_out) {
    FarLake lake;
    lake.low = 5.0f, lake.past = 30.0f;
    lake.lay();
    CHECK(lake.runs.by(150, 10) && lake.runs.by(164, 10));  // the lake, the land by it within a quad
    lake.dried = 161;
    lake.lay();
    CHECK(lake.runs.by(150, 10));
    for (int x = 161; x < 180; ++x) CHECK(!lake.runs.by(x, 10));
}

// the land behind its shore lies dry however low it is: in daylight (yuno_fild10 looking south west: a black hollow
// behind the city's wall, 23 under the level of a lake on the other side of it)
TEST(outskirts_low_land_behind_a_waters_shore_in_daylight) {
    std::map<int, int> light[2];  // by the row, at x 168: without the lake, with it
    for (const bool water : {false, true}) {
        FarLake lake;
        lake.low = 5.0f, lake.past = 30.0f, lake.bank = 165, lake.water = water;
        const terrain::Mesh m = lake.lay();
        if (water) CHECK(lake.runs.by(168, 8));
        for (const terrain::Vertex& v : m.vertices) {
            const float x = v.pos[0] / lake.g.zoom + 8.0f, y = v.pos[2] / lake.g.zoom + 8.0f;
            if (terrain::isWall(v) || v.normal[1] > -0.2f || y < 0.0f || y > 20.0f) continue;
            CHECK(x < 164.01f || x > 167.99f);  // no water's line either: the quads' own corners alone
            if (std::fabs(x - 168.0f) < 0.01f) light[water][int(std::lround(y))] = int(v.color >> 8 & 0xFFu);
        }
    }
    CHECK(light[1].size() > 4);
    for (const auto& [y, lit] : light[1]) CHECK(!light[0].count(y) || std::abs(lit - light[0][y]) <= 2);
}

// its shore on a wide quad's side, one end of it past where the water is told: the shore's point there all the same (43
// places round 180 maps had no number for it)
TEST(outskirts_a_next_maps_shore_past_where_its_water_is_told) {
    FarLake lake;
    lake.low = 5.0f, lake.past = 30.0f, lake.rise = 171;
    const terrain::Mesh m = lake.lay();
    std::map<int, float> shore;  // by the row, between x 168 and 172
    for (const terrain::Vertex& v : m.vertices) {
        CHECK(std::isfinite(v.pos[0]) && std::isfinite(v.pos[1]) && std::isfinite(v.pos[2]));
        const float x = v.pos[0] / lake.g.zoom + 8.0f, y = v.pos[2] / lake.g.zoom + 8.0f;
        if (terrain::isWall(v) || v.normal[1] > -0.2f || x < 168.1f || x > 171.9f || y < 0.0f || y > 20.0f) continue;
        if (std::fabs(y - std::round(y)) < 0.01f) shore[int(std::lround(y))] = v.pos[1];
    }
    for (int y = 4; y <= 16; y += 4) {
        CHECK(lake.runs.by(168, y) && !lake.runs.by(172, y));
        CHECK(shore.count(y) == 1);
        if (shore.count(y)) CHECK(std::fabs(shore[y] - lake.runs.at(168, y, 0.0f)) < 0.5f);
    }
}

// 3.0.27-beta.59 (F138; yuno_fild05 looking north: the whole plain past the edge black): the land is dark under a
// water that lies over it alone - on a map with no sea (a lake of its own, or a level under all its ground) none does
// past its edges, however low the next maps lay it there
TEST(outskirts_low_land_with_no_sea_over_it_in_daylight) {
    const gnd::Ground g = groundOf();  // 20 over 0, 30 its west edge
    outskirts::Options o;
    o.relief = false;
    o.farGround = [](int x, int, outskirts::FarPoint& p) {  // the next maps' far lower, a lake of theirs
        if (x > -40) return false;
        p.share = 1.0f, p.height = 150.0f, p.water = x < -100 && x > -140 ? 130.0f : std::nanf("");
        return true;
    };
    const auto lit = [&](bool ring) {
        outskirts::Options with = o;
        with.water = true, with.waterLevel = 60.0f;  // under all our own ground
        if (ring) with.ringWater = [](int, int, int, bool&) { return std::nanf(""); };
        return outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, with);
    };
    const terrain::Mesh dry = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    for (const bool ring : {false, true}) {
        const terrain::Mesh m = lit(ring);
        CHECK_EQ(m.vertices.size(), dry.vertices.size());
        int low = 0, other = 0, bed = 0;
        for (size_t k = 0; k < std::min(m.vertices.size(), dry.vertices.size()); ++k) {
            const terrain::Vertex& v = m.vertices[k];
            low += v.pos[1] > 61.0f ? 1 : 0, other += v.color != dry.vertices[k].color ? 1 : 0;
            const float x = v.pos[0] / g.zoom + 8.0f;
            bed += x < -101.0f && x > -139.0f && int(v.color >> 8 & 0xFFu) < 90 ? 1 : 0;
        }
        CHECK(low > 1000);
        CHECK_EQ(other, 0);
        CHECK(bed > 100);  // under its own lake dark as before
    }
}

// 3.0.27-beta.58 (F126; yuno_fild01 looking east: squares of brown land on the painted horizon right over the drawn
// sea, the two told by rules of their own): what the land past the edges shows where the sea's sheet ends, by the way
// one looks at it from the map's middle - the painted horizon goes on from that
TEST(outskirts_what_it_shows_where_it_ends) {
    const gnd::Ground g = groundOf();  // 20 over 0, 30 its west edge
    outskirts::Options o;
    o.relief = o.coasts = false;
    o.water = true, o.waterLevel = 30.0f;
    o.seaHoles = true;
    o.holeSea = [](int x, int) { return x > 100 ? 1.0f : 0.0f; };  // the sea far out east, the land all round else
    std::vector<uint8_t> end;
    o.end = &end;
    outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    CHECK_EQ(int(end.size()), outskirts::kEndWays);
    if (end.size() != size_t(outskirts::kEndWays)) return;
    const auto at = [&end](float round) { return int(end[size_t(round * float(outskirts::kEndWays))]); };
    CHECK_EQ(at(0.0f), 1);   // east
    CHECK_EQ(at(0.99f), 1);
    CHECK_EQ(at(0.12f), 1);  // its east side up to the corner
    CHECK_EQ(at(0.25f), 0);  // north, west, south
    CHECK_EQ(at(0.5f), 0);
    CHECK_EQ(at(0.75f), 0);
    // the north side from the corner (328, 328) to where the sea ends (100): atan2(320, 92) - 0.206 of the round
    CHECK_EQ(at(0.198f), 1);
    CHECK_EQ(at(0.214f), 0);
    // no sea at all: land all round
    o.seaHoles = false, o.holeSea = nullptr;
    outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    CHECK_EQ(int(std::count(end.begin(), end.end(), 1)), 0);
}

// 3.0.27-beta.59 (F128, the 180 rings: past the ring and the next maps the land went back to the mean of our own
// edge, 100-300 over or under them - a wall round the world at the horizon, the foot of its mountains at the ring's
// edge): its level far off goes by all the ground there is - ours, the ring's, the next maps' -, a sheet between them
// and on from them
namespace {
// ours at -20, the ring's fields from its east edge 200 cells on, 100 more to the north and south of it, at -150
outskirts::Options byHighFields() {
    outskirts::Options o;
    o.relief = false;
    o.covered = [](int x, int y) { return x >= 16 && x < 216 && y >= -100 && y < 116; };
    o.ringHeight = [](int x, int y) { return x >= 16 && x < 216 && y >= -100 && y < 116 ? -150.0f : std::nanf(""); };
    return o;
}
}  // namespace
TEST(outskirts_the_lands_level_goes_by_the_rings) {
    const gnd::Ground g = groundOf();
    const outskirts::Options o = byHighFields();
    for (const float out : {20.0f, 60.0f, 120.0f}) {  // east of the ring: as high as it, however far
        const float h = outskirts::heightAt(g, o, 216.0f + out, 8.0f);
        CHECK(std::fabs(h + 150.0f) < 8.0f);
    }
    // west of ours, from its edge (-30) up to where they lie: no step
    const std::vector<float> west = outskirts::heightsOf(g, o, -120, 8, 0, 8);
    CHECK(std::fabs(west.back() + 30.0f) < 0.1f && west.front() < -100.0f);
    for (size_t k = 1; k < west.size(); ++k) CHECK(std::fabs(west[k] - west[k - 1]) < 5.0f);
    // no ring: as before, the mean of its edges
    const outskirts::Options alone = [] {
        outskirts::Options n;
        n.relief = false;
        return n;
    }();
    CHECK(std::fabs(outskirts::heightAt(g, alone, 300.0f, 8.0f) + 20.65f) < 0.1f);
}

// by the dry ground alone: a lake's surface, ours, the ring's or a next map's, is none of the land's level
TEST(outskirts_the_lands_level_goes_by_dry_ground) {
    const gnd::Ground g = groundOf();
    outskirts::Options o = byHighFields();
    o.ringHeight = [](int x, int y) {  // from 100 on a lake at 60
        return x < 16 || x >= 216 || y < -100 || y >= 116 ? std::nanf("") : x < 100 ? -150.0f : 60.0f;
    };
    o.ringBed = [](int x, int y) {
        return x < 100 || x >= 216 || y < -100 || y >= 116 ? std::nanf("") : 140.0f;
    };
    CHECK(outskirts::heightAt(g, o, 330.0f, 8.0f) < -100.0f);
}

// between ours and a next map 180 higher the land goes up all the way, no wall by that map's edge
TEST(outskirts_the_land_goes_up_to_a_high_next_map) {
    const gnd::Ground g = groundOf();
    outskirts::Options o;
    o.relief = false;
    o.covered = [](int, int) { return false; };
    o.ringHeight = [](int, int) { return std::nanf(""); };
    o.farGround = [](int x, int, outskirts::FarPoint& p) {  // from 150 on at -200, its share over the first 12 cells
        if (x < 150) return false;
        const float t = std::min(float(x - 150) / 12.0f, 1.0f);
        p.share = t * t * (3.0f - 2.0f * t), p.height = -200.0f;
        return p.share > 0.0f;
    };
    const std::vector<float> h = outskirts::heightsOf(g, o, 16, 8, 170, 8);
    float most = 0.0f;
    for (size_t k = 1; k < h.size(); ++k) most = std::max(most, std::fabs(h[k] - h[k - 1]));
    CHECK(most < 5.0f);  // 22 a cell with the land back at our edge's mean
    CHECK(std::fabs(h.back() + 200.0f) < 1.0f);
}

// and its mountains begin past them all: no foot of one by the ring's far edge
TEST(outskirts_no_mountain_by_the_rings_far_edge) {
    const gnd::Ground g = groundOf();
    outskirts::Options o = byHighFields();
    outskirts::Options bare = o;
    o.relief = true;
    float by = 0.0f, far = 0.0f;
    const auto upAt = [&](float x, float y) {
        return outskirts::heightAt(g, bare, x, y) - outskirts::heightAt(g, o, x, y);
    };
    for (int y = -80; y <= 96; y += 8)
        by = std::max(by, upAt(250.0f, float(y))), far = std::max(far, upAt(390.0f, float(y)));
    CHECK(by < 20.0f);   // the hills alone, 34 cells past it
    CHECK(far > 60.0f);  // mountains on the horizon
}

// 3.0.27-beta.63 (F155; the 180 rings from very high: the sea past a neighbour ended along its edge, a dozen cells off
// it, dead straight - 551 such shores of 40 cells and more on 140 rings): the coasts in capes and bays (core/coasts)
namespace {

// how far off the neighbour's east edge (x 120) the land stands out of the sea, row by row (or lies under it: `bay`)
std::vector<float> shoresOf(const SeaRing& s, bool bay = false) {
    const auto land = s.land();
    std::vector<float> off;
    for (int y = SeaRing::kNorth + 6; y <= SeaRing::kSouth - 6; ++y) {
        int x = 121;
        while (x < 174 && (land(x, y) > s.o.waterLevel) == bay) ++x;
        off.push_back(float(x - 120));
    }
    return off;
}

// the longest run of rows whose shore lies within a cell of one line
int straightestOf(const std::vector<float>& off) {
    int most = 0;
    for (size_t i = 0; i < off.size(); ++i) {
        float a = off[i], b = a;
        size_t k = i;
        for (; k < off.size() && std::max(b, off[k]) - std::min(a, off[k]) <= 1.0f; ++k)
            a = std::min(a, off[k]), b = std::max(b, off[k]);
        most = std::max(most, int(k - i));
    }
    return most;
}

}  // namespace

TEST(outskirts_a_coast_past_a_straight_edge_winds) {
    for (const bool bay : {false, true}) {
        SeaRing s;  // the neighbour dry, the sea all round; or a sea's map, land all round
        s.shown = [bay](int, int) { return bay ? 0.0f : -10.0f; };
        s.water = [bay](int, int, bool& sea) { return sea = bay, bay ? 0.0f : std::nanf(""); };
        s.lay();
        s.o.farGround = nullptr;
        if (bay) s.o.holeSea = [](int, int) { return 0.0f; }, s.o.ringBed = [](int x, int y) {
            return SeaRing::theirs(x, y) ? 15.0f : std::nanf("");
        };
        const std::vector<float> along = shoresOf(s, bay);
        s.o.coasts = true;
        const std::vector<float> winds = shoresOf(s, bay);
        CHECK_EQ(straightestOf(along), int(along.size()));  // as .62 had it: one line
        const auto [least, most] = std::minmax_element(winds.begin(), winds.end());
        CHECK(*least >= 2.0f && *most - *least > 12.0f);
        CHECK(straightestOf(winds) < 30);
    }
}

// so past our own edge where no ring is, past a next map's - from its very edge on, where it is eased away -, and the
// border of the open sea the world's map shows (holeSea)
TEST(outskirts_every_coast_winds) {
    for (int way = 0; way < 3; ++way) {
        SeaRing s;
        s.shown = [](int, int) { return -10.0f; };
        s.water = [](int, int, bool&) { return std::nanf(""); };
        s.lay();
        s.o.farGround = nullptr;
        int from = -10, to = -159;  // the open sea's border at x -60, in the land all round
        if (way == 0) {             // our own: a wide field alone in the sea
            s.g = wideGroundOf(100);
            s.o.covered = nullptr, s.o.ringHeight = nullptr, s.o.ringWater = nullptr;
            from = 100, to = 174;
        } else if (way == 1) {  // a next map's, its last twelve cells eased away
            s.o.farGround = [](int x, int, outskirts::FarPoint& p) {
                p = {};
                if (x < -260 || x > -110) return false;
                const float in = std::clamp(float(-110 - x) / 12.0f, 0.0f, 1.0f);
                p.share = in * in * (3.0f - 2.0f * in), p.height = -20.0f;
                return true;
            };
            from = -110, to = -20;
        } else {
            s.o.holeSea = [](int x, int) { return x < -60 ? 1.0f : 0.0f; };
        }
        std::vector<float> shores[2];
        for (const bool winds : {false, true}) {
            s.o.coasts = winds;
            const auto land = s.land();
            for (int y = 0; y <= 100; ++y) {
                int x = from;
                while (x != to && land(x, y) < 0.0f) x += to > from ? 1 : -1;  // up is -y
                shores[winds].push_back(float(std::abs(x - from)));
            }
        }
        const auto [least, most] = std::minmax_element(shores[1].begin(), shores[1].end());
        CHECK(straightestOf(shores[0]) > 90);
        CHECK(straightestOf(shores[1]) < 30);
        CHECK(*least >= 2.0f && *most - *least > 8.0f);
    }
}

// and the ground they go out from stays: every corner of the edges as high as without them, the land by them no steeper
TEST(outskirts_the_coasts_leave_the_edges_as_they_are) {
    for (const float shown : {-10.0f, -120.0f, 50.0f}) {
        SeaRing s;
        s.shown = [shown](int, int) { return shown; };
        s.water = [shown](int, int, bool& sea) { return sea = shown > 0.0f, sea ? 50.0f : std::nanf(""); };
        s.lay();
        s.o.ringBed = [shown](int x, int y) { return SeaRing::theirs(x, y) && shown > 0.0f ? 65.0f : std::nanf(""); };
        const auto before = s.land();
        s.o.coasts = true;
        const auto land = s.land();
        float edges = 0.0f, steep[2] = {};
        const auto same = [&](int x, int y) { edges = std::max(edges, std::fabs(land(x, y) - before(x, y))); };
        for (int y = SeaRing::kNorth; y <= SeaRing::kSouth; ++y) same(60, y), same(120, y);
        for (int x = 60; x <= 120; ++x) same(x, SeaRing::kNorth), same(x, SeaRing::kSouth);
        for (int k = 0; k <= 16; ++k) same(0, k), same(16, k), same(k, 0), same(k, 16);
        CHECK(edges < 0.01f);
        for (int y = -90; y < 110; ++y)
            for (int x = -90; x < 170; ++x) {
                const bool ground = SeaRing::theirs(x, y) || SeaRing::theirs(x - 1, y - 1);
                if (ground || (x >= 0 && x <= 16 && y >= 0 && y <= 16)) continue;
                for (int way = 0; way < 2; ++way) {
                    const auto& at = way ? land : before;
                    const float a = std::fabs(at(x + 1, y) - at(x, y)), b = std::fabs(at(x, y + 1) - at(x, y));
                    steep[way] = std::max({steep[way], a, b});
                }
            }
        CHECK(steep[1] < steep[0] + 3.0f);
    }
}

// the same with edges between the coasts' own places (four corners apart): ours past column 18, the ring's all round
TEST(outskirts_the_coasts_leave_any_edge_as_it_is) {
    SeaRing s;
    s.g = wideGroundOf(18);
    s.lay();
    const auto theirs = [](int x, int y) { return x >= 62 && x < 119 && y >= -41 && y < 57; };
    s.o.covered = theirs;
    s.o.ringHeight = [theirs](int x, int y) { return theirs(x, y) ? -10.0f : std::nanf(""); };
    s.o.ringWater = [](int, int, int, bool&) { return std::nanf(""); };
    const auto before = s.land();
    s.o.coasts = true;
    const auto land = s.land();
    float edges = 0.0f, moved = 0.0f;
    const auto same = [&](int x, int y) { edges = std::max(edges, std::fabs(land(x, y) - before(x, y))); };
    for (int y = -41; y <= 57; ++y) same(62, y), same(119, y);
    for (int x = 62; x <= 119; ++x) same(x, -41), same(x, 57);
    for (int k = 0; k <= 18; ++k) same(0, k), same(18, k), same(k, 0), same(k, 18);
    for (int k = 0; k <= 18; ++k) moved = std::max(moved, std::fabs(land(30, k) - before(30, k)));
    CHECK(edges < 0.01f);
    CHECK(moved > 1.0f);  // twelve cells off them they are told aside
}

// a high edge's bank down to the sea: its slope winds as the coast under it does, no terraces along the edge
TEST(outskirts_a_high_edges_bank_winds) {
    SeaRing s;
    s.shown = [](int, int) { return -120.0f; };
    s.water = [](int, int, bool&) { return std::nanf(""); };
    s.lay();
    s.o.farGround = nullptr;
    float least[2] = {1.0e9f, 1.0e9f}, most[2] = {};
    for (const bool winds : {false, true}) {
        s.o.coasts = winds;
        const auto land = s.land();
        for (int y = SeaRing::kNorth + 16; y <= SeaRing::kSouth - 16; ++y) {
            float x = 120.0f;  // where it is half as high
            for (int k = 120; k < 150 && land(k, y) < -60.0f; ++k)
                x = float(k) + (land(k, y) + 60.0f) / std::min(land(k, y) - land(k + 1, y), -0.01f);
            least[winds] = std::min(least[winds], x), most[winds] = std::max(most[winds], x);
        }
    }
    CHECK(most[0] - least[0] < 0.5f);
    CHECK(most[1] - least[1] > 2.0f);
}

// our own map half under its sea: the coast from where the two halves' edges meet does not run straight out
TEST(outskirts_the_coast_between_a_wet_edge_and_a_dry_winds) {
    SeaRing s;
    s.g = wideGroundOf(100);
    for (size_t k = 0; k < s.g.cells.size(); ++k)
        for (float& h : s.g.cells[k].h) h = k % 100 < 50 ? 25.0f : -20.0f;
    s.lay();
    s.o.covered = nullptr, s.o.ringHeight = nullptr, s.o.ringWater = nullptr, s.o.farGround = nullptr;
    s.o.holeSea = nullptr, s.o.seaHoles = false;
    std::vector<float> shores[2];
    for (const bool winds : {false, true}) {
        s.o.coasts = winds;
        const auto land = s.land();
        for (int y = 116; y <= 170; ++y) {
            int x = 90;
            while (x > -40 && land(x, y) < 0.0f) --x;
            shores[winds].push_back(float(x));
        }
    }
    CHECK(straightestOf(shores[0]) > 30);
    CHECK(straightestOf(shores[1]) < 20);
}

// by an edge now under the sea, now over it, every ten rows: each corner by it as the edge at its own row is - the last
// wet row's not half as dry as the next -, and the border between the two goes out winding, no straight wall in the sea
TEST(outskirts_the_coasts_by_an_edge_now_wet_now_dry) {
    SeaRing s;
    const auto wet = [](int y) { return (y - SeaRing::kNorth) / 10 % 2 == 1; };
    s.shown = [wet](int, int y) { return wet(y) ? 0.0f : -20.0f; };
    s.water = [wet](int, int y, bool& sea) { return sea = true, wet(y) ? 0.0f : std::nanf(""); };
    s.lay();
    s.o.farGround = nullptr;
    s.o.ringBed = [wet](int x, int y) { return SeaRing::theirs(x, y) && wet(y) ? 40.0f : std::nanf(""); };
    s.o.coasts = true;
    const auto land = s.land();
    int other = 0, walls = 0;
    for (int y = SeaRing::kNorth + 4; y < SeaRing::kSouth - 4; ++y) {
        other += std::fabs(land(121, y) - land(120, y)) > 30.0f ? 1 : 0;
        const int in = (y - SeaRing::kNorth) % 10;
        if (in == 0 || in == 1 || in == 9)  // the rows the edge itself goes down in, and those beside them
            for (int x = 121; x < 150; ++x) walls += std::fabs(land(x, y + 1) - land(x, y)) > 24.0f ? 1 : 0;
    }
    CHECK_EQ(other, 0);
    CHECK(walls < 42);
}

// by an edge up and down by 6 a cell the land no rougher than that: told between the corners of the ring's edge, its
// height and its bed alike, not by the nearest of them (stairs)
TEST(outskirts_the_coasts_by_an_uneven_edge_no_stairs) {
    for (const bool under : {false, true}) {
        SeaRing s;
        const auto up = [](int y) { return 6.0f * std::fabs(float((y + 400) % 20 - 10)); };
        s.shown = [=](int, int y) { return under ? 0.0f : -20.0f - up(y); };
        s.water = [under](int, int, bool& sea) { return sea = true, under ? 0.0f : std::nanf(""); };
        s.lay();
        s.o.farGround = nullptr;
        s.o.ringBed = [=](int x, int y) {
            return SeaRing::theirs(x, y) && under ? 20.0f + up(y) : std::nanf("");
        };
        s.o.coasts = true;
        const auto land = s.land();
        float most = 0.0f;
        for (int y = SeaRing::kNorth + 10; y < SeaRing::kSouth - 10; ++y)
            for (int x = 122; x < 132; ++x) most = std::max(most, std::fabs(land(x, y + 1) - land(x, y)));
        CHECK(most < 9.5f);
    }
}

// a cape out over a next map's own bed right up to the ring's edge (gef_fild09's north west: a wall of 43 under it):
// its foot goes down into the water by a slope
TEST(outskirts_a_capes_foot_goes_down_by_a_slope) {
    SeaRing s;
    s.shown = [](int, int) { return -10.0f; };
    s.water = [](int, int, bool&) { return std::nanf(""); };
    s.lay();
    s.o.farGround = [](int x, int, outskirts::FarPoint& p) {
        p = {};
        if (x < 110 || x > 250) return false;
        p.share = 1.0f, p.height = 40.0f, p.water = 0.0f, p.sea = true;
        return true;
    };
    s.o.coasts = true;
    const auto land = s.land();
    float most = 0.0f;
    for (int y = SeaRing::kNorth + 10; y < SeaRing::kSouth - 10; ++y)
        for (int x = 121; x < 150; ++x)
            most = std::max({most, std::fabs(land(x, y + 1) - land(x, y)), std::fabs(land(x + 1, y) - land(x, y))});
    CHECK(land(122, 10) < 0.0f && land(140, 10) > 35.0f);
    CHECK(most < 30.0f);
}

// and the land of a cape goes from the edge to its shore all the way, by a high edge and by a low one: no flat shelf
// at the foot of a steep fall, no step up to it - a line along the map's edge (ayothaya's north west, 62 over the sea)
TEST(outskirts_a_cape_goes_from_the_edge_to_its_shore_all_the_way) {
    for (const bool ring : {false, true})
        for (const float high : {2.0f, 120.0f}) {
            SeaRing s;
            s.shown = [high](int, int) { return -high; };
            s.water = [](int, int, bool&) { return std::nanf(""); };
            s.lay();
            s.o.farGround = nullptr;
            if (!ring) {
                s.g = wideGroundOf(100);
                for (gnd::Cell& c : s.g.cells) std::fill(std::begin(c.h), std::end(c.h), -high);
                s.o.covered = nullptr, s.o.ringHeight = nullptr, s.o.ringWater = nullptr;
            }
            s.o.coasts = true;
            const auto land = s.land();
            const int from = ring ? 120 : 100;
            float first = 0.0f, half = 0.0f;
            int rows = 0;
            for (int y = ring ? SeaRing::kNorth + 10 : 10; y <= (ring ? SeaRing::kSouth - 10 : 90); ++y) {
                int wide = 0;
                while (wide < 60 && land(from + wide, y) < 0.0f) ++wide;  // up is -y
                if (wide < 20) continue;
                ++rows;
                first = std::max(first, std::fabs(land(from + 1, y) + high));
                half -= land(from + wide / 2, y);
            }
            CHECK(rows > 20);
            CHECK(first < 1.0f);
            half /= float(rows);  // half way to the shore, on the mean
            CHECK(half > (high > 100.0f ? 30.0f : 2.0f) && half < (high > 100.0f ? 100.0f : 9.0f));
        }
}

// a neighbour's lake 30 over the sea at its edge, land past it: no bay of the sea by it
TEST(outskirts_no_bay_by_a_lake_over_the_sea) {
    SeaRing s;
    s.shown = [](int, int) { return -30.0f; };
    s.water = [](int, int, bool& sea) { return sea = false, -30.0f; };
    s.lay();
    s.o.farGround = nullptr;
    s.o.ringBed = [](int x, int y) { return SeaRing::theirs(x, y) ? -10.0f : std::nanf(""); };
    s.o.holeSea = [](int, int) { return 0.0f; };
    s.o.coasts = true;
    const auto land = s.land();
    float lowest = -1.0e9f;  // up is -y
    for (int y = SeaRing::kNorth + 10; y < SeaRing::kSouth - 10; ++y)
        for (int x = 121; x < 131; ++x) lowest = std::max(lowest, land(x, y));
    CHECK(lowest < -10.0f);  // not under that lake's bed, let alone the sea's
}

// land lower than the sea by the edge (F119): the bank that keeps the sea off it as before, no bay of the sea in it
TEST(outskirts_no_bay_by_a_lower_plain) {
    SeaRing s;
    s.shown = [](int, int) { return 130.0f; };
    s.water = [](int, int, bool&) { return std::nanf(""); };
    s.lay();
    s.o.coasts = true;
    const std::vector<float> sea = s.sheet();
    const auto at = [&sea](int x, int y) {
        return sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) + size_t(x - SeaRing::kFrom)];
    };
    const auto land = s.land();
    int open = 0, low = 0;
    for (int y = SeaRing::kNorth; y < SeaRing::kSouth; ++y) {
        float crest = 1.0e9f;
        int x = 121;
        for (; x < 174 && std::isnan(at(x, y)); ++x) crest = std::min(crest, land(x, y));
        open += x < 130 ? 1 : 0;
        low += crest > at(x, y) - 2.0f ? 1 : 0;  // up is -y
    }
    CHECK_EQ(open, 0);
    CHECK_EQ(low, 0);
    CHECK_EQ(s.dams(1.5f), 0);
    const auto other = [](int x, int y) {
        return SeaRing::theirs(x, y) || SeaRing::far(x) || (x >= 0 && x < 16 && y >= 0 && y < 16);
    };
    CHECK_EQ(s.bare(1.0f, other), 0);
}

// low ground round our map and the neighbour's no sea reaches (F119): none of its bays, no sheet seen there
TEST(outskirts_no_bay_in_a_hollow) {
    for (const float level : {-100.0f, -30.0f}) {
        SeaRing s;
        s.shown = [](int, int) { return -20.0f; };
        s.water = [](int, int, bool&) { return std::nanf(""); };
        s.lay();
        s.o.coasts = true;
        s.o.holeSea = [](int x, int) { return x < -60 ? 1.0f : 0.0f; };
        s.o.farGround = [level](int x, int, outskirts::FarPoint& p) {
            const bool ridge = x >= -60 && x <= -40, sea = x >= -200 && x <= -100;
            if (!ridge && !sea) return false;
            p.share = 1.0f, p.height = ridge ? level - 50.0f : level + 25.0f;
            p.water = sea ? level : std::nanf(""), p.sea = sea;
            return true;
        };
        const std::vector<float> sea = s.sheet();
        const auto land = s.land();
        s.o.water = false;
        const auto dry = s.land();
        int laid = 0;
        float off = 0.0f;
        for (int y = SeaRing::kFrom; y < SeaRing::kFrom + SeaRing::kSide; ++y)
            for (int x = -36; x < SeaRing::kFrom + SeaRing::kSide; ++x) {
                const size_t at = size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) + size_t(x - SeaRing::kFrom);
                laid += sea[at] < land(x, y) ? 1 : 0;
                if (y > -80 && y < 90 && x < 100) off = std::max(off, std::fabs(land(x, y) - dry(x, y)));
            }
        CHECK_EQ(laid, 0);
        CHECK(off < 8.0f);  // its heights told aside, no bed 15 under the sea
    }
}

// a next map's plain lower than the sea (F119's hollow) forty cells off a neighbour's sea (moc_fild17 looking north
// west): the bank between them stays - no bay through it, a wall of water by the hollow's blocks
TEST(outskirts_no_bay_through_a_hollows_bank) {
    SeaRing s;
    const auto wet = [](int x) { return x >= 104; };
    s.shown = [wet](int x, int) { return wet(x) ? 20.0f : -60.0f; };
    s.water = [wet](int x, int, bool& sea) { return sea = true, wet(x) ? 20.0f : std::nanf(""); };
    s.lay();
    s.o.ringBed = [wet](int x, int y) { return SeaRing::theirs(x, y) && wet(x) ? 45.0f : std::nanf(""); };
    s.o.holeSea = [](int x, int) { return x < -60 ? 1.0f : 0.0f; };
    s.o.farGround = [](int x, int y, outskirts::FarPoint& p) {
        if (x >= -200 && x <= -100) return p.share = 1.0f, p.height = 45.0f, p.water = 20.0f, p.sea = true;
        if (x < 150 || x > 250 || y < -90 || y > 110) return false;
        p.share = std::min(float(x - 149) / 14.0f, 1.0f), p.height = 60.0f, p.water = std::nanf(""), p.sea = false;
        return true;
    };
    CHECK_EQ(s.dams(1.5f), 0);
    s.o.coasts = true;
    CHECK_EQ(s.dams(1.5f), 0);
}

// a river's mouth between two banks, its water at the sea's level: open all the way out, the capes beside it
TEST(outskirts_no_cape_over_a_rivers_mouth) {
    SeaRing s;
    const auto river = [](int, int y) { return y >= -4 && y < 16; };
    s.shown = [river](int x, int y) { return river(x, y) ? 0.0f : -10.0f; };
    s.water = [river](int x, int y, bool&) { return river(x, y) ? 0.0f : std::nanf(""); };
    s.lay();
    s.o.farGround = nullptr;
    s.o.ringBed = [river](int x, int y) { return SeaRing::theirs(x, y) && river(x, y) ? 15.0f : std::nanf(""); };
    s.o.coasts = true;
    const auto land = s.land();
    int shallow = 0, capes = 0;
    for (int x = 120; x < 170; ++x) {
        for (int y = -1; y <= 13; ++y) shallow += land(x, y) < 5.0f ? 1 : 0;
        if (x > 122 && x < 128) capes += (land(x, -10) < 0.0f ? 1 : 0) + (land(x, 22) < 0.0f ? 1 : 0);
    }
    CHECK_EQ(shallow, 0);
    CHECK(capes == 10);
}

// 3.0.27-beta.63 (F155; pay_fild05 looking east past alberta: a green plain with a ruled shore in the sea, a dry pit 36
// under its level behind it): a next map's dry land laid down under the ring's water by its edge (FarPoint::sunk) lies
// under that sea - its sheet over it, no bank by it; land as low of itself kept dry by one. And none where the map's
// own water goes on over it (farshore::grow, sixteen cells): from its own cells, not past its map, over land lower than
// it - and the sea at its level by it
TEST(outskirts_the_sea_over_land_laid_down_under_it) {
    struct Way {
        bool sunk;
        float lake;         // its own water's level north of the row 24, NaN none
        int from, dried;    // its map's first row, how many of its rows left dry (less than 0: one, west of 140)
        int rows;           // the sea's
    };
    const float none = std::nanf("");
    const Way ways[] = {{false, none, -100, 0, 0}, {true, none, -100, 0, 60}, {true, 20.0f, -100, 0, 31},
                        {true, 20.0f, 18, 0, 38},  {true, 70.0f, -100, 0, 45}, {true, 20.0f, -100, 3, 45},
                        {true, 20.0f, -100, -1, -1}};
    for (const Way& way : ways) {
        SeaRing s;
        s.shown = [](int, int) { return 20.0f; };
        s.water = [](int, int, bool& sea) { return sea = true, 20.0f; };
        s.lay();
        s.o.ringBed = [](int x, int y) { return SeaRing::theirs(x, y) ? 45.0f : std::nanf(""); };
        s.o.farGround = [way](int x, int y, outskirts::FarPoint& p) {
            p = {};
            if (x < 125 || x > 160 || y < -20 || y > 40) return false;
            const bool wet = std::isfinite(way.lake) && y > 24;
            p.dried = wet && (way.dried < 0 ? y == 25 && x < 140 : y <= 24 + way.dried);  // a bank, over that water
            p.share = 1.0f, p.height = p.dried ? 16.0f : wet ? 80.0f : 60.0f, p.moved = 100.0f;
            p.sunk = way.sunk && !wet;
            if (wet && !p.dried) p.water = way.lake, p.box = {125, way.from, 161, 41};
            return true;
        };
        const auto land = s.land();
        const std::vector<float> sea = s.sheet();
        int over = 0, laid = 0;
        for (int y = -60; y <= 24; ++y)
            for (int x = 122; x < 175; ++x) over += land(x, y) < 19.0f ? 1 : 0;  // up is -y
        for (int y = -20; y < 40; ++y)
            for (int x = 125; x < 160; ++x)
                laid += std::isnan(sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) +
                                       size_t(x - SeaRing::kFrom)]) ? 0 : 1;
        CHECK(way.sunk ? over == 0 : over > 500);
        const auto on = [&sea](int x, int y) {
            return !std::isnan(sea[size_t(y - SeaRing::kFrom) * size_t(SeaRing::kSide) + size_t(x - SeaRing::kFrom)]);
        };
        if (way.rows >= 0) CHECK_EQ(laid, way.rows * 35);
        else CHECK(on(136, 24) && !on(136, 23) && !on(145, 24));  // round the bank's cells, none on them
        if (std::isnan(way.lake)) CHECK_EQ(s.dams(1.5f), 0);
    }
}

// 3.0.27-beta.63 (F154; comodo from um_fild01: a black wall round it over the sea): its frame wears the black last
// quarter of a dungeon's picture, not a filler's by its name - in the ring it is one
TEST(outskirts_a_dungeon_s_black_quarter_is_the_filler) {
    gnd::Ground g;
    g.width = 4, g.height = 1;
    g.textures = {"grass.bmp", "f\\GP-lostdun_g03.BMP"};
    g.lightmaps.resize(1);
    g.surfaces.resize(4);
    g.cells.resize(4);
    const float from[4][2] = {{0.0f, 0.0f}, {0.75f, 0.75f}, {0.75f, 0.5f}, {0.5f, 0.75f}};
    for (int k = 0; k < 4; ++k) {
        g.cells[size_t(k)].top = k;
        gnd::Surface& s = g.surfaces[size_t(k)];
        s.texture = k ? 1 : 0;
        for (int c = 0; c < 4; ++c)
            s.u[c] = from[k][0] + (c & 1 ? 0.25f : 0.0f), s.v[c] = from[k][1] + (c & 2 ? 0.25f : 0.0f);
    }
    const gnd::Ground was = g;
    CHECK_EQ(outskirts::nameFiller(g), size_t(1));
    CHECK(outskirts::fillerTexture(g.textures[size_t(g.surfaces[1].texture)]));
    for (const size_t k : {size_t(0), size_t(2), size_t(3)}) CHECK_EQ(g.surfaces[k].texture, was.surfaces[k].texture);
    CHECK_EQ(g.textures[0], was.textures[0]);
    CHECK_EQ(g.textures[1], was.textures[1]);
    CHECK_EQ(outskirts::nameFiller(g), size_t(0));  // told already
    // with the filler's own picture among them its own number
    gnd::Ground two = was;
    two.textures.push_back("BACKSIDE.BMP");
    CHECK_EQ(outskirts::nameFiller(two), size_t(1));
    CHECK_EQ(two.textures.size(), size_t(3));
    CHECK_EQ(int(two.surfaces[1].texture), 2);
    // a surface of no picture, or of one the map has none of: as it is
    gnd::Ground odd = was;
    odd.surfaces[2].texture = -1, odd.surfaces[3].texture = 9;
    CHECK_EQ(outskirts::nameFiller(odd), size_t(1));
    CHECK(odd.surfaces[2].texture == -1 && odd.surfaces[3].texture == 9);
}

// 3.0.27-beta.70 (F167): a map with all there may be past its edges - the sea by its west side, a neighbour east of it,
// next maps south of it in their chunks' own pictures, an open sea far north
namespace {
struct Coast {
    gnd::Ground g = halvesGround(30), sand = halvesGround(60);
    nearring::Merged ring;
    landpictures::Field beside;
    landlight::Field light;
    terrain::Atlas atlas;
    groundcolours::Corners corners;
    std::vector<float> normals;
    std::vector<std::pair<int, int>> tiles;  // the chunks that got a picture, in the order it was numbered in
    outskirts::BedStats bed;
    std::vector<uint8_t> end;
    const std::vector<uint8_t> taken;  // none of its cells the makers' filler

    Coast() {
        for (int y = 0; y < 60; ++y)
            for (int x = 0; x < 60; ++x)
                for (int k = 0; k < 4; ++k)
                    g.cells[size_t(y) * 60 + size_t(x)].h[k] =
                        std::min(30.0f, 40.0f - 2.0f * float(x + (k & 1)) - float((y + (k >> 1)) % 7));
        sand.textures = {"dune.bmp", "snow.bmp"};
        nearring::Piece p;
        p.g = &sand, p.dx = 120.0f, p.dz = 30.0f;  // our x 60 - 119, y 15 - 74
        ring = nearring::merge(g, {p});
        beside = landpictures::fieldOf(ring, {}, std::vector<uint8_t>(ring.g.textures.size(), 1), 10.0f, 5u);
        atlas = terrain::lightmapAtlas(g);
        corners = groundcolours::cornersOf(g, terrain::Sun{}, {}, 10.0f);
        light = landlight::fieldOf(ring, {}, {}, 10.0f, outskirts::kRing);
        for (int k = 0; k < 61 * 61; ++k) normals.insert(normals.end(), {0.6f, -0.8f, 0.0f});
    }
    outskirts::Options shape() {
        outskirts::Options o;
        o.water = true, o.waterLevel = 10.0f, o.seed = 7u;
        o.covered = [this](int x, int y) { return ring.covers(x + ring.ox, y + ring.oy); };
        o.ringHeight = [this](int x, int y) { return nearring::ringHeightAt(ring, x + ring.ox, y + ring.oy, {}); };
        o.ringEdge = [this](int x, int y) { return nearring::ringEdgeAt(ring, x + ring.ox, y + ring.oy, {}); };
        o.farGround = [](int x, int y, outskirts::FarPoint& out) {
            if (y < 130 || x < -100) return false;
            out.height = -30.0f - 0.1f * float(y), out.light = 0.8f;
            out.share = std::min(1.0f, float(y - 130) / 8.0f);
            for (float& c : out.albedo) c = 0.5f;
            return true;
        };
        o.seaHoles = true;
        o.holeSea = [](int, int y) { return std::clamp(float(-100 - y) / 30.0f, 0.0f, 1.0f); };
        return o;
    }
    // its pictures and its lights, told after the plan is made (outskirts::planOf)
    void dress(outskirts::Options& o, const parallel::For& run) {
        o.landTextures = 10, o.farTexture = 50;
        o.landPictures = &beside, o.light = &corners, o.landLight = &light, o.normals = &normals;
        o.shown = nearring::shownOf(ring, taken), o.laid = nearring::laidOf(ring);
        o.ringColour = [this](int x, int y, float, outskirts::RingCorner& out) {
            out.tint = 0xFF406080u, out.colour = 0xFF804020u;
            return ring.covers(x + ring.ox, y + ring.oy);
        };
        bed = {}, end.clear(), tiles.clear();
        o.bedStats = &bed, o.end = &end;
        o.run = run;
        o.farTile = [this, run](int ox, int oy, float dmin) {
            outskirts::FarTile t{1000, fartiles::texelsOfCell(dmin) * outskirts::kChunkCells};
            if (run) t.its = std::make_shared<std::pair<int, int>>(ox, oy);
            else t.texture += int(tiles.size()), tiles.push_back({ox, oy});
            return t;
        };
        if (!run) return;
        o.farTileKept = [this](const outskirts::FarTile& t) {
            tiles.push_back(*static_cast<const std::pair<int, int>*>(t.its.get()));
            return 1000 + int(tiles.size()) - 1;
        };
    }
};
}  // namespace

// its heights and its chunks worked out by several threads, in any order: the very same land, its chunks' own pictures
// numbered in the chunks' order
TEST(outskirts_the_very_same_by_several_threads) {
    Coast coast;
    outskirts::Options o = coast.shape();
    coast.dress(o, nullptr);
    std::vector<float> sea;
    const terrain::Mesh one = outskirts::build(coast.g, coast.atlas, terrain::Sun{}, o, &sea);
    const std::vector<float> heights = outskirts::heightsOf(coast.g, o, -40, -50, 130, 90);
    const std::vector<std::pair<int, int>> tiles = coast.tiles;
    const outskirts::BedStats bed = coast.bed;
    const std::vector<uint8_t> end = coast.end;
    CHECK(!sea.empty() && tiles.size() > 20 && bed.under > 100 && !end.empty() && heights.size() == 171 * 141);
    // the last of its chunks there: their number no whole pieces of work (four of them each)
    size_t chunks = 0;
    std::pair<int, int> last;
    const int start = -o.ring / outskirts::kChunkCells * outskirts::kChunkCells;
    for (int oy = start; oy < 60 + o.ring; oy += outskirts::kChunkCells)
        for (int ox = start; ox < 60 + o.ring; ox += outskirts::kChunkCells)
            if (outskirts::quadStepOf(60, 60, o.ring, ox, oy)) ++chunks, last = {ox, oy};
    CHECK(chunks % 4 && one.chunks.back().cellX == last.first && one.chunks.back().cellY == last.second);
    int rounds = 0, byChunks = 0, byRows = 0;
    for (const parallel::For& run : {backwards(&rounds), parallel::For(hostPool(4))}) {
        const int from = rounds;
        coast.dress(o, run);
        std::vector<float> its;
        CHECK(sameMesh(outskirts::build(coast.g, coast.atlas, terrain::Sun{}, o, &its), one));
        CHECK(its == sea && coast.tiles == tiles && coast.end == end);
        CHECK(coast.bed.under == bed.under && coast.bed.raised == bed.raised && coast.bed.light == bed.light);
        byChunks += rounds - from;
        CHECK(outskirts::heightsOf(coast.g, o, -40, -50, 130, 90) == heights);
        byRows += rounds - from;
    }
    CHECK(byChunks > 0 && byRows > byChunks);  // the helpers asked for either
}

// one plan for its heights and its mesh, made before the land is told its pictures and its light
TEST(outskirts_one_plan_for_its_heights_and_its_mesh) {
    Coast coast;
    outskirts::Options o = coast.shape();
    coast.dress(o, nullptr);
    std::vector<float> sea;
    const terrain::Mesh one = outskirts::build(coast.g, coast.atlas, terrain::Sun{}, o, &sea);
    const std::vector<float> heights = outskirts::heightsOf(coast.g, o, -40, -50, 130, 90);
    outskirts::Options later = coast.shape();
    std::map<std::pair<int, int>, int> asked;  // how often a corner's ring's edge is asked for
    later.ringEdge = [&asked, edge = later.ringEdge](int x, int y) {
        ++asked[{x, y}];
        return edge(x, y);
    };
    const std::shared_ptr<outskirts::Plan> plan = outskirts::planOf(coast.g, later);
    CHECK(outskirts::heightsOf(*plan, -40, -50, 130, 90) == heights);
    coast.dress(later, nullptr);
    std::vector<float> its;
    CHECK(sameMesh(outskirts::build(coast.g, coast.atlas, terrain::Sun{}, later, &its, plan), one));
    CHECK(its == sea);
    CHECK(!asked.empty());
    for (const auto& corner : asked) CHECK_EQ(corner.second, 1);  // by that plan: no second one made
    // of another ground's or other options': a plan of its own
    outskirts::Options lower = coast.shape();
    lower.waterLevel = 14.0f;
    coast.dress(lower, nullptr);
    const terrain::Mesh by = outskirts::build(coast.g, coast.atlas, terrain::Sun{}, lower);
    CHECK(!sameMesh(by, one));
    coast.dress(lower, nullptr);
    CHECK(sameMesh(outskirts::build(coast.g, coast.atlas, terrain::Sun{}, lower, nullptr, plan), by));
    gnd::Ground flat = coast.g;
    for (gnd::Cell& c : flat.cells) std::fill(c.h, c.h + 4, 0.0f);
    coast.dress(later, nullptr);
    const terrain::Mesh level = outskirts::build(flat, coast.atlas, terrain::Sun{}, later);
    coast.dress(later, nullptr);
    CHECK(sameMesh(outskirts::build(flat, coast.atlas, terrain::Sun{}, later, nullptr, plan), level));
}
