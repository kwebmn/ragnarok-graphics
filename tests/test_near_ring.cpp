// 3.0.24-beta.61 (the plan 2026-11-29-near-ring, task 1; the owner 29.11: «Вариант 1: соседи в 3D
// вплотную», «всем»): this map's ground and its neighbours' merged into one - their cells where the world sheet puts
// them, lifted, their textures and lightmaps after ours; ours kept wherever they meet; the seam eased; the ring alone
// for the third mesh, moved to this map's middle
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <string>

#include "core/gnd.hpp"
#include "core/as_laid.hpp"
#include "core/near_ring.hpp"
#include "core/outskirts.hpp"
#include "core/terrain.hpp"
#include "several_threads.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// a w x h ground (zoom 10), flat at y, one texture and one lightmap of the given brightness
gnd::Ground flat(int w, int h, float y, const std::string& tex, uint8_t light) {
    gnd::Ground g;
    g.width = w, g.height = h, g.zoom = 10.0f;
    g.textures = {tex};
    gnd::Lightmap lm;
    for (uint8_t& b : lm.brightness) b = light;
    for (uint8_t& c : lm.rgb) c = 0;
    g.lightmaps.push_back(lm);
    gnd::Surface s{};
    s.texture = 0;
    s.lightmap = 0;
    g.surfaces.push_back(s);
    for (int k = 0; k < w * h; ++k) {
        gnd::Cell c;
        for (float& v : c.h) v = y;
        c.top = 0;
        g.cells.push_back(c);
    }
    return g;
}

// g with the makers' black filler (black.bmp, its own surface 1) on the cells x0..x1 of every row, at height y
void fillerOn(gnd::Ground& g, int x0, int x1, float y) {
    g.textures.push_back("black.bmp");
    gnd::Surface black = g.surfaces[0];
    black.texture = int16_t(g.textures.size() - 1);
    g.surfaces.push_back(black);
    for (int j = 0; j < g.height; ++j)
        for (int i = x0; i <= x1; ++i) {
            gnd::Cell& c = g.cells[size_t(j) * size_t(g.width) + size_t(i)];
            c.top = int32_t(g.surfaces.size() - 1);
            for (float& v : c.h) v = y;
        }
}

const gnd::Cell& at(const nearring::Merged& m, int i, int j) {
    return m.g.cells[size_t(j) * size_t(m.g.width) + size_t(i)];
}

}  // namespace

TEST(near_ring_merge_places_and_indices) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground east = flat(20, 20, 0.0f, "grass.bmp", 200);  // the same texture, a lightmap alike to ours
    const gnd::Ground north = flat(20, 20, 0.0f, "sand.bmp", 90);
    // east: 40 GAT cells = 20 GND cells right; north: 20 GND cells up; north lifted 6 (up is -y)
    const nearring::Merged m = nearring::merge(ours, {{&east, 40.0f, 0.0f, 0.0f}, {&north, 0.0f, 40.0f, -6.0f}});
    CHECK_EQ(m.g.width, 40);
    CHECK_EQ(m.g.height, 40);
    CHECK(m.ox == 0 && m.oy == 0);
    CHECK_EQ(m.g.textures.size(), size_t(2));  // grass once, sand after it
    CHECK(m.g.textures[0] == "grass.bmp" && m.g.textures[1] == "sand.bmp");
    // ours, then ours' mean cell (terrain::meanLightCell of ours: the outskirts' light), then theirs - 3.0.27-beta.46
    // (F57): east's its own though alike to ours. The sun's own shadows ([view3d] shadows) light ours' lightmaps where
    // they are painted dark: a neighbour's cell sharing one (5 % of them, wholly in a shadow) was lit with them, a
    // hole in its painted shadow
    CHECK_EQ(m.g.lightmaps.size(), size_t(4));
    CHECK(m.g.lightmaps[1].brightness[0] == 200 && m.g.lightmaps[1].brightness[63] == 200);
    const gnd::Cell& e = at(m, 25, 5);
    CHECK(e.top >= 0 && m.g.surfaces[size_t(e.top)].texture == 0 && m.g.surfaces[size_t(e.top)].lightmap == 2);
    const gnd::Cell& n = at(m, 5, 25);
    CHECK(n.top >= 0 && m.g.surfaces[size_t(n.top)].texture == 1 && m.g.surfaces[size_t(n.top)].lightmap == 3);
    CHECK(std::fabs(n.h[0] + 6.0f) < 1e-4f);
    CHECK(at(m, 25, 25).top < 0);  // the corner no map covers
    CHECK(!m.theirs[size_t(5) * 40 + 5] && m.theirs[size_t(5) * 40 + 25] && m.theirs[size_t(25) * 40 + 5]);
    CHECK(m.rects.size() == 2 && m.rects[0].x0 == 20 && m.rects[0].x1 == 40 && m.rects[1].y0 == 20);
    CHECK(m.covers(30, 10) && m.covers(10, 30) && !m.covers(30, 30) && !m.covers(10, 10));
}

// 3.0.27-beta.46 (the census of 74 rings: ten with over 65535 lightmaps together - Prontera's 91733, 22282 cells of its
// neighbours lit by the last one a surface's 16 bits could name): each cell by its own
TEST(near_ring_merge_a_cell_by_its_own_lightmap_past_65535) {
    const auto many = [](uint8_t tag) {  // 200 x 200, a lightmap a cell, its number in its first texels
        gnd::Ground g = flat(200, 200, 0.0f, "grass.bmp", 0);
        g.lightmaps.resize(size_t(200) * 200, g.lightmaps[0]);
        g.surfaces.resize(size_t(200) * 200, g.surfaces[0]);
        for (size_t k = 0; k < g.cells.size(); ++k) {
            uint8_t* b = g.lightmaps[k].brightness;
            b[0] = tag, b[1] = uint8_t(k & 255), b[2] = uint8_t(k >> 8);
            g.surfaces[k].lightmap = decltype(g.surfaces[k].lightmap)(k);
            g.cells[k].top = int32_t(k);
        }
        return g;
    };
    const gnd::Ground ours = many(1), east = many(2);
    const nearring::Merged m = nearring::merge(ours, {{&east, 400.0f, 0.0f, 0.0f}});
    CHECK_EQ(m.g.lightmaps.size(), size_t(80001));  // ours, ours' mean, theirs
    size_t wrong = 0;
    for (int j = 0; j < 200; ++j)
        for (int i = 0; i < 200; ++i) {
            const size_t k = size_t(j) * 200 + size_t(i);
            const uint8_t* b = m.g.lightmaps[m.g.surfaces[size_t(at(m, 200 + i, j).top)].lightmap].brightness;
            wrong += b[0] != 2 || b[1] != uint8_t(k & 255) || b[2] != uint8_t(k >> 8);
        }
    CHECK_EQ(wrong, size_t(0));
}

// 3.0.27-beta.46 (core/ring_light): the cells lit by another cell's lightmap marked - whatever step gave them its
// surface (healFiller, sinkBackdrop, a gap filled, the risen filler painted): by the lightmaps their files have there
TEST(near_ring_the_cells_lit_by_another_s_marked) {
    const auto each = [](float light) {  // each cell a lightmap of its own, as the makers' files
        gnd::Ground g = flat(20, 20, 0.0f, "grass.bmp", uint8_t(light));
        const gnd::Surface s = g.surfaces[0];
        const gnd::Lightmap lm = g.lightmaps[0];
        g.surfaces.assign(400, s), g.lightmaps.assign(400, lm);
        for (size_t i = 0; i < 400; ++i) g.surfaces[i].lightmap = uint32_t(i), g.cells[i].top = int32_t(i);
        return g;
    };
    const gnd::Ground file = each(200);
    gnd::Ground ours = file, east = each(90);
    const std::vector<uint32_t> eastWas = nearring::lightsOf(east);
    CHECK(eastWas.size() == 400 && eastWas[7] == 7u);
    ours.cells[5 * 20 + 19].top = ours.cells[5 * 20 + 17].top;  // healed
    east.cells[7 * 20 + 2].top = east.cells[7 * 20 + 3].top;    // theirs
    east.surfaces.push_back(east.surfaces[9 * 20]);             // a copy of its own surface: its own light still
    east.cells[9 * 20].top = 400;
    std::vector<uint8_t> drawn(400, 0);
    drawn[5 * 20 + 19] = drawn[5 * 20 + 18] = 1;  // two of ours the ring draws, one of them healed
    nearring::Piece piece{&east, 44.0f, 0.0f, 0.0f};  // two columns of nothing between
    piece.light = &eastWas;
    nearring::Merged m = nearring::merge(ours, {piece}, &drawn, &file);
    CHECK_EQ(m.lent.size(), m.g.cells.size());
    CHECK_EQ(std::count(m.lent.begin(), m.lent.end(), uint8_t(1)), std::ptrdiff_t(2));
    CHECK(m.lent[5 * 42 + 19] && !m.lent[5 * 42 + 18] && m.lent[7 * 42 + 24]);
    CHECK_EQ(m.meanLight, 400);
    CHECK_EQ(nearring::fillGaps(m, 8), size_t(40));
    CHECK_EQ(std::count(m.lent.begin(), m.lent.end(), uint8_t(1)), std::ptrdiff_t(42));
    CHECK(m.lent[9 * 42 + 20] && m.lent[9 * 42 + 21]);
}

TEST(near_ring_merge_ours_and_first_win) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(20, 20, -30.0f, "a.bmp", 10);
    const gnd::Ground b = flat(20, 20, -50.0f, "b.bmp", 20);
    // a overlaps ours by 5 cells; b overlaps a by 10
    const nearring::Merged m = nearring::merge(ours, {{&a, 30.0f, 0.0f, 0.0f}, {&b, 50.0f, 0.0f, 0.0f}});
    CHECK(std::fabs(at(m, 17, 5).h[0]) < 1e-4f);         // ours where a overlaps it
    CHECK(std::fabs(at(m, 21, 5).h[0] + 30.0f) < 1e-4f);  // a's
    CHECK(std::fabs(at(m, 29, 5).h[0] + 30.0f) < 1e-4f);  // a's where b overlaps it
    CHECK(std::fabs(at(m, 36, 5).h[0] + 50.0f) < 1e-4f);  // b's beyond
}

TEST(near_ring_stitch_eases_the_seam) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground east = flat(20, 20, -40.0f, "grass.bmp", 200);  // a 40-unit step at the seam
    nearring::Merged m = nearring::merge(ours, {{&east, 40.0f, 0.0f, 0.0f}});
    nearring::stitch(m, 8);
    CHECK(std::fabs(at(m, 20, 5).h[0]) < 1e-4f);           // the seam's corner: ours
    CHECK(at(m, 22, 5).h[0] > -20.0f && at(m, 22, 5).h[0] < 0.0f);  // easing
    CHECK(std::fabs(at(m, 28, 5).h[0] + 40.0f) < 1e-4f);   // 8 cells off: its own
    CHECK(std::fabs(at(m, 5, 5).h[0]) < 1e-4f);            // ours as they were
}

TEST(near_ring_ring_only_and_moved) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground west = flat(20, 20, 0.0f, "grass.bmp", 200);
    const nearring::Merged m = nearring::merge(ours, {{&west, -40.0f, 0.0f, 0.0f}});
    CHECK(m.ox == 20 && m.oy == 0);
    const gnd::Ground ring = nearring::ringOnly(m);
    for (int j = 0; j < 20; ++j)
        for (int i = 20; i < 40; ++i) CHECK(ring.cells[size_t(j) * 40 + size_t(i)].top < 0);  // ours gone
    CHECK(ring.cells[5].top >= 0);  // west's kept
    const terrain::Atlas atlas = terrain::lightmapAtlas(ring);
    terrain::Mesh mesh = terrain::build(ring, 1, atlas, nullptr, nullptr, nullptr);
    CHECK(!mesh.vertices.empty());
    nearring::moveToOurs(mesh, m, ours);
    float hi = -1e9f;
    for (const terrain::Vertex& v : mesh.vertices) hi = std::max(hi, v.pos[0]);
    CHECK(std::fabs(hi + 100.0f) < 1e-3f);  // west's east edge at our west edge: x -100
}

// a neighbour's middle in world units from ours, as merge places its cells (rounded to the ground's cells)
TEST(near_ring_offset_of) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground east = flat(10, 10, 0.0f, "grass.bmp", 200);
    float x = 0, z = 0;
    nearring::offsetOf(ours, {&east, 41.0f, -40.0f, 0.0f}, x, z);
    CHECK(std::fabs(x - 210.0f) < 1e-3f);   // 20.5 ground cells rounded to 21
    CHECK(std::fabs(z + 200.0f) < 1e-3f);
}

// the lift: medians alike; two sea maps by their waters
TEST(near_ring_lift_of) {
    const gnd::Ground ours = flat(10, 10, 5.0f, "grass.bmp", 200);
    const gnd::Ground high = flat(10, 10, -15.0f, "grass.bmp", 200);
    CHECK(std::fabs(nearring::liftOf(ours, high, false, 0, false, 0) - 20.0f) < 1e-4f);
    gnd::Ground sea = flat(10, 10, 30.0f, "sand.bmp", 200);  // all of it under its water at 20 (up is -y)
    gnd::Ground pond = ours;
    pond.cells[44].h[0] = 15.0f;  // ours shows its water at 12 (3.0.27-beta.58: else no water to lay the sea's by)
    CHECK(std::fabs(nearring::liftOf(pond, sea, true, 12.0f, true, 20.0f) + 8.0f) < 1e-4f);
}

// one mesh after another: the batches' and chunks' first vertices and indices moved on, the textures renumbered, the
// moved one's places shifted
TEST(near_ring_append_mesh) {
    terrain::Mesh a, b;
    a.vertices.resize(4, terrain::Vertex{});
    a.indices = {0, 1, 2};
    a.batches = {{0, terrain::kGround, 0, 4, 0, 3}};
    a.chunks.resize(1);
    a.chunks[0].firstVertex = 0, a.chunks[0].vertexCount = 4, a.chunks[0].firstBatch = 0, a.chunks[0].batchCount = 1;
    b.vertices.resize(3, terrain::Vertex{});
    b.vertices[0].pos[0] = 1.0f;
    b.indices = {0, 2, 1};
    b.batches = {{1, terrain::kGround, 0, 3, 0, 3}};
    b.chunks.resize(1);
    b.chunks[0].firstVertex = 0, b.chunks[0].vertexCount = 3, b.chunks[0].firstBatch = 0, b.chunks[0].batchCount = 1;
    b.chunks[0].lo[0] = b.chunks[0].hi[0] = 1.0f;
    nearring::appendMesh(a, b, {5, 7}, 100.0f, -2.0f, 30.0f);
    CHECK(a.vertices.size() == 7 && a.indices.size() == 6 && a.batches.size() == 2 && a.chunks.size() == 2);
    CHECK(a.batches[1].firstVertex == 4 && a.batches[1].firstIndex == 3 && a.batches[1].texture == 7);
    CHECK(a.indices[3] == 0 && a.indices[4] == 2);  // a batch's own
    CHECK(a.chunks[1].firstVertex == 4 && a.chunks[1].firstBatch == 1);
    CHECK(std::fabs(a.vertices[4].pos[0] - 101.0f) < 1e-4f && std::fabs(a.vertices[4].pos[1] + 2.0f) < 1e-4f);
    CHECK(std::fabs(a.chunks[1].lo[0] - 101.0f) < 1e-4f && std::fabs(a.vertices[4].pos[2] - 30.0f) < 1e-4f);
}

// an open sea's cells with no ground given a floor under its water (terrain::water lays its quads over cells with a
// top): the sea round an island drawn, not a hole
TEST(near_ring_sea_floor) {
    gnd::Ground g = flat(24, 14, 0.0f, "sand.bmp", 200);
    const auto cell = [&g](gnd::Ground& of, int x, int y) -> gnd::Cell& { return of.cells[size_t(y * g.width + x)]; };
    cell(g, 11, 7).top = cell(g, 12, 7).top = -1;
    const gnd::Ground s0 = nearring::seaFloor(g, 30.0f);
    gnd::Ground s = s0;
    CHECK(cell(s, 11, 7).top == 0 && cell(s, 12, 7).top == 0);
    CHECK(std::fabs(cell(s, 11, 7).h[0] - 50.0f) < 1e-4f);  // 20 under the water at 30 (up is -y)
    CHECK(std::fabs(cell(s, 3, 7).h[0]) < 1e-4f);           // a cell with ground as it was
    const terrain::Mesh water = terrain::water(s, 30.0f, 0.0f);
    CHECK(water.vertices.size() >= 8);  // the two cells at least
}

// 3.0.27-beta.43 (the census 22.12: a canal a cell wide along gef_fild01's edge by gef_fild07's land, 343 cells of it,
// gef_fild09's 331 - every sea's map's one column with no ground at its edge laid as a sea floor beside dry land): a
// sea's map's open margin (openFrameOf) goes on as the ground beside it, dry or wet; the holes deeper in a sea floor
TEST(near_ring_a_seas_open_margin_its_grounds_end) {
    gnd::Ground g = flat(24, 14, -20.0f, "sand.bmp", 200);  // 20 over the water at 0 (up is -y)
    const auto cell = [&g](gnd::Ground& of, int x, int y) -> gnd::Cell& { return of.cells[size_t(y * g.width + x)]; };
    for (int y = 0; y < 7; ++y)
        for (int x = 0; x < 24; ++x)
            for (float& v : cell(g, x, y).h) v = 40.0f;         // the south half a sea's bed
    for (int y = 0; y < 14; ++y) cell(g, 23, y).top = -1;       // the makers' open last column
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 12; ++x) cell(g, x, y).top = -1;    // an open sea deeper than the margin
    gnd::Ground s = nearring::seaFloor(g, 0.0f);
    CHECK_EQ(cell(s, 23, 11).top, 0);
    for (const float v : cell(s, 23, 11).h) CHECK(std::fabs(v + 20.0f) < 1e-3f);  // the land's end, dry
    for (const float v : cell(s, 23, 3).h) CHECK(std::fabs(v - 40.0f) < 1e-3f);   // the bed's
    CHECK(cell(s, 8, 4).top == 0 && std::fabs(cell(s, 8, 4).h[0] - nearring::kSeaBed) < 1e-3f);
    for (const gnd::Cell& c : s.cells) CHECK(c.top >= 0);  // no hole left
}

// 3.0.27-beta.43 (the census 22.12: moc_fild17's row 1 BACKSIDE.BMP 25 under its water all round, dry land behind it -
// a canal round the map; payon's row 0 BLACK.BMP in the river): the makers' frame under the water, a few cells of
// their filler by the edge (past the open margin) with ground behind, is the frame's too - lidded as the dry filler
// is, by the ground behind; a wide bed of it (alberta's sea) and an ordinary picture's water by the edge are not
TEST(near_ring_the_wet_frame) {
    gnd::Ground g = flat(40, 30, -50.0f, "grass.bmp", 200);
    g.textures.push_back("BACKSIDE.BMP");
    gnd::Surface filler = g.surfaces[0];
    filler.texture = 1;
    g.surfaces.push_back(filler);
    const auto cell = [&g](int x, int y) -> gnd::Cell& { return g.cells[size_t(y * 40 + x)]; };
    const auto put = [&](int x, int y, int32_t top, float h) {
        cell(x, y).top = top;
        for (float& v : cell(x, y).h) v = h;
    };
    outskirts::Options o;
    o.water = true;
    o.waterLevel = -20.0f;  // the filler at 5 is 25 under it
    for (int x = 0; x < 40; ++x) cell(x, 0).top = -1, put(x, 1, 1, 5.0f), put(x, 2, 1, 5.0f);  // the south's
    for (int y = 1; y < 30; ++y) put(0, y, 1, 5.0f), put(1, y, 1, 5.0f);                         // the west's
    for (int y = 10; y < 20; ++y) put(0, y, 0, 5.0f), put(1, y, 0, 5.0f), put(2, y, 0, 5.0f);    // a river's mouth
    for (int x = 20; x < 30; ++x)
        for (int y = 20; y < 30; ++y) put(x, y, 1, 5.0f);  // a wide bed of it by the north edge
    const std::vector<uint8_t> f = nearring::wetFrameOf(g, o);
    CHECK_EQ(f.size(), size_t(40 * 30));
    if (f.size() != size_t(40 * 30)) return;
    const auto at = [&f](int x, int y) { return f[size_t(y * 40 + x)] != 0; };
    CHECK(at(10, 1) && at(10, 2) && at(39, 2) && !at(10, 0) && !at(10, 3));  // the open row its own rule's
    CHECK(at(0, 5) && at(1, 25) && !at(2, 5));
    CHECK(at(0, 1) && at(1, 1) && at(1, 2));    // the corner the two meet in
    CHECK(!at(0, 15) && !at(1, 15));            // the river's mouth in its own picture
    CHECK(!at(25, 29) && !at(25, 25));          // the wide bed
    // 3.0.27-beta.47 (cmd_fild06's and cmd_fild08's south: nine rows of it under their river, a black rectangle at its
    // end from the next maps): as deep as that yet
    for (int x = 4; x < 9; ++x)
        for (int y = 21; y < 30; ++y) put(x, y, 1, 5.0f);
    const std::vector<uint8_t> nine = nearring::wetFrameOf(g, o);
    CHECK(nine[size_t(29 * 40 + 5)] && nine[size_t(21 * 40 + 8)] && !nine[size_t(20 * 40 + 5)]);
    CHECK(!nine[size_t(25 * 40 + 25)] && !nine[size_t(29 * 40 + 25)]);  // ten: the wide bed
    // and the bed's row blackened by its colour over it (cmd_fild06's row 9) the rim's too, lidded with it
    gnd::Surface black = g.surfaces[0];
    black.color = 0xFF000000u;
    gnd::Ground river = g;
    river.surfaces.push_back(black);
    for (int x = 4; x < 9; ++x) river.cells[size_t(20 * 40 + x)].top = 2;
    std::vector<uint8_t> lidded;
    nearring::healFiller(river, o, &lidded, &nine);
    for (int x = 4; x < 9; ++x) {
        CHECK(lidded[size_t(20 * 40 + x)] && river.cells[size_t(20 * 40 + x)].top == 0);
        CHECK_EQ(river.cells[size_t(29 * 40 + x)].top, 0);
    }
    {  // the corner of the nine rows and the west's two columns (cmd_fild06's south-west)
        gnd::Ground wide = g;
        for (int x = 2; x < 16; ++x)
            for (int y = 21; y < 30; ++y) wide.cells[size_t(y * 40 + x)] = g.cells[size_t(25 * 40 + 5)];
        const std::vector<uint8_t> corner = nearring::wetFrameOf(wide, o);
        CHECK(corner[size_t(29 * 40 + 0)] && corner[size_t(21 * 40 + 1)] && corner[size_t(25 * 40 + 15)]);
    }
    outskirts::Options dry = o;
    dry.water = false;
    CHECK(nearring::wetFrameOf(g, dry).empty());  // no water: the filler's own rule
    // 3.0.27-beta.48: a pit of the makers' own (outskirts::pitsOf), dry by the edge, is no frame under the water
    gnd::Ground pit = flat(40, 30, -50.0f, "grass.bmp", 200);
    pit.textures = g.textures;
    pit.surfaces.push_back(filler);
    std::vector<uint8_t> pits(size_t(40 * 30), 0);
    for (int x = 10; x < 20; ++x) pit.cells[size_t(2 * 40 + x)].top = 1, pits[size_t(2 * 40 + x)] = 1;
    outskirts::Options with = o;
    with.pits = &pits;
    CHECK(nearring::wetFrameOf(pit, with).empty());
    std::vector<uint8_t> left;
    CHECK_EQ(nearring::healFiller(pit, with, &left), size_t(0));  // nor lidded
    CHECK_EQ(pit.cells[size_t(2 * 40 + 15)].top, 1);
    std::vector<uint8_t> healed;
    CHECK(nearring::healFiller(g, o, &healed, &f) > 0);
    CHECK_EQ(cell(10, 1).top, 0);
    for (const float v : cell(10, 1).h) CHECK(std::fabs(v + 50.0f) < 1e-3f);
    CHECK(cell(25, 25).top == 1 && std::fabs(cell(25, 25).h[0] - 5.0f) < 1e-3f);
}

// 3.0.27-beta.48 (tur_dun01 under the open sky: a black wall 43 over the sea round the turtles' island, two cells from
// its map's edge - the makers' frame, dry at the edge, then a cell of its picture down into the water, the bed of that
// picture past it): lidded whole, on the bed
TEST(near_ring_the_filler_standing_over_the_sea) {
    gnd::Ground g = flat(40, 30, 0.0f, "sand.bmp", 200);  // the bed, 65 under the sea
    g.textures.push_back("BACKSIDE.BMP");
    gnd::Surface filler = g.surfaces[0];
    filler.texture = 1;
    g.surfaces.push_back(filler);
    for (int y = 0; y < 30; ++y)
        for (int x = 0; x < 40; ++x) {
            gnd::Cell& c = g.cells[size_t(y * 40 + x)];
            if (std::min({x, y, 39 - x, 29 - y}) < 12) c.top = 1;  // a wide bed of the filler's picture
            for (int k = 0; k < 4; ++k) {
                const int cx = x + (k & 1), cy = y + (k >> 1);
                if (std::min({cx, cy, 40 - cx, 30 - cy}) < 2) c.h[k] = -108.0f;
            }
        }
    outskirts::Options o;
    o.water = true;
    o.waterLevel = -65.0f;
    gnd::Ground ours = g;
    std::vector<uint8_t> healed, leftOut;
    CHECK(nearring::healOurBand(g, ours, o, healed, leftOut) > 0);
    CHECK_EQ(healed.size(), size_t(40 * 30));
    if (healed.size() != size_t(40 * 30)) return;
    for (int y = 0; y < 30; ++y)
        for (int x = 0; x < 40; ++x) {
            const size_t i = size_t(y * 40 + x);
            CHECK_EQ(healed[i] != 0, std::min({x, y, 39 - x, 29 - y}) < 2);
            for (int k = 0; k < 4; ++k) CHECK_EQ(ours.cells[i].h[k], 0.0f);  // on the bed
        }
}

// 3.0.27-beta.59 (F132): a map 60 cells each way in a frame of BACKSIDE.BMP `frame` cells wide lying at 0, the water
// at `water`; the ground's corners by `height` (their place, how far in from the frame; up is -y)
template <class Height>
gnd::Ground framedMap(int frame, float water, outskirts::Options& o, const Height& height) {
    gnd::Ground g = flat(60, 60, 0.0f, "sand.bmp", 200);
    g.textures.push_back("BACKSIDE.BMP");
    gnd::Surface filler = g.surfaces[0], black = g.surfaces[0];
    filler.texture = 1;
    black.color = 0xFF000000u;  // the ground's own picture painted black: hu_fild06's row beside the south frame
    g.surfaces.push_back(filler);
    g.surfaces.push_back(black);
    for (int y = 0; y < 60; ++y)
        for (int x = 0; x < 60; ++x) {
            gnd::Cell& c = g.cells[size_t(y * 60 + x)];
            if (std::min({x, y, 59 - x, 59 - y}) < frame) {
                c.top = 1;
                continue;
            }
            for (int k = 0; k < 4; ++k) {
                const int cx = x + (k & 1), cy = y + (k >> 1);
                c.h[k] = height(cx, cy, std::min({cx, cy, 60 - cx, 60 - cy}) - frame);
            }
        }
    o.water = true;
    o.waterLevel = water;
    return g;
}

// 3.0.27-beta.96 (F223): the ring of no neighbours - the lids over the frame alone, ours in its middle
TEST(near_ring_of_no_neighbours_is_the_lids) {
    outskirts::Options o;
    gnd::Ground g = framedMap(4, 40.0f, o, [](int, int, int) { return -20.0f; });
    gnd::Ground ours = g;
    std::vector<uint8_t> healed, leftOut;
    CHECK(nearring::healOurBand(g, ours, o, healed, leftOut) > 0);
    nearring::Merged m = nearring::merge(ours, {}, &healed, &g, nullptr, nullptr);
    CHECK(m.ox == 0 && m.oy == 0 && m.g.width == 60 && m.g.height == 60 && m.rects.empty());
    CHECK_EQ(nearring::easeBetween(m, nearring::kBetween, {}, {}, nullptr), size_t(0));
    nearring::layPast(m, healed);
    size_t lids = 0, middle = 0;
    for (int y = 0; y < 60; ++y)
        for (int x = 0; x < 60; ++x) {
            const bool edge = std::min({x, y, 59 - x, 59 - y}) < 4;
            const bool drawn = m.healed[size_t(y * 60 + x)] != 0 && m.g.cells[size_t(y * 60 + x)].top >= 0;
            lids += edge && drawn ? 1 : 0, middle += !edge && drawn ? 1 : 0;
        }
    CHECK_EQ(lids, size_t(60 * 60 - 52 * 52));
    CHECK_EQ(middle, size_t(0));
}

// (F132; hu_fild06 in the 3D view: a dead straight yellow bar in the sea along its whole east edge, 3 over the water,
// a light band along its south): the makers' frame over the sea, the bed drawn up to it - 50, 38, 25, 12, 0 over the
// last cells: the frame and that ramp lie on the bed at its foot, the shore's end and the land as they were
TEST(near_ring_the_bed_drawn_up_to_the_frame) {
    // land in the west, a shore ten cells wide from x 12 on, the sea's bed past it
    const auto land = [](int cx) { return std::min(50.0f, -10.0f + 6.0f * float(std::max(cx - 12, 0))); };
    const auto height = [&](int cx, int, int in) { return std::min(land(cx), 12.5f * float(in)); };
    outskirts::Options o;
    gnd::Ground g = framedMap(2, 3.0f, o, height);
    for (int x = 2; x < 58; ++x) g.cells[size_t(2 * 60 + x)].top = 2;  // the ramp's first row black in the south
    const gnd::Ground makers = g;
    gnd::Ground ours = g, theirs = g;
    std::vector<uint8_t> healed, leftOut, neighbours;
    CHECK(nearring::healOurBand(g, ours, o, healed, leftOut) > 0);
    CHECK_EQ(healed.size(), size_t(3600));
    if (healed.size() != size_t(3600)) return;
    nearring::healFiller(theirs, o, &neighbours);
    CHECK(neighbours == healed);  // a neighbour's edge as ours
    float highest = 1e9f, apart = 0.0f;
    size_t wrong = 0, moved = 0, dry = 0;
    for (int y = 0; y < 60; ++y)
        for (int x = 0; x < 60; ++x) {
            const size_t i = size_t(y * 60 + x);
            const int in = std::min({x, y, 59 - x, 59 - y});
            for (int k = 0; k < 4; ++k) {
                apart = std::max(apart, std::fabs(ours.cells[i].h[k] - theirs.cells[i].h[k]));
                if (x >= 28) highest = std::min(highest, ours.cells[i].h[k]);  // the sea's part
                if (x >= 18 && ours.cells[i].h[k] < o.waterLevel) ++dry;
                if (!healed[i] && ours.cells[i].h[k] != makers.cells[i].h[k]) ++moved;
            }
            if (x >= 24) wrong += (healed[i] != 0) != (std::min({y, 59 - x, 59 - y}) < 6) ? 1 : 0;
            if (x < 12 && in >= 3) wrong += healed[i] ? 1 : 0;  // the land behind the frame and the black row
        }
    CHECK_EQ(highest, 50.0f);  // no bar, no band of light: the bed out to the map's very edge, its corners too
    CHECK_EQ(dry, size_t(0));  // the shore (the water's line at x 14) on out to it, no spit along the edge
    CHECK_EQ(wrong, size_t(0));
    CHECK_EQ(moved, size_t(0));
    CHECK_EQ(apart, 0.0f);
    CHECK_EQ(ours.cells[size_t(30 * 60 + 58)].top, 0);  // in the bed's own picture
    CHECK(ours.cells[size_t(30 * 60 + 1)].h[0] <= 0.0f);  // the west's lids at the land's height, dry
}

// (F132; Umbala's lake in its corner: a dry line a cell wide along the map's edge and a straight ditch behind it, 42
// cells long): on a map that is no sea's the land goes on past the frame - its cells at the height of the lake's
// shore, where the ground ends; laid down to the bed beside them they lay under the water
TEST(near_ring_a_lakes_shore_at_the_frame) {
    // the lake in the north-east corner: x from 36 on, y from 40 on; land 40 over the water round it
    const auto height = [](int cx, int cy, int in) {
        const float lake = float(std::min(cx - 36, cy - 40));
        return lake <= 0.0f ? -40.0f : std::min({-40.0f + 16.0f * lake, 11.0f * float(in), 60.0f});
    };
    outskirts::Options o;
    gnd::Ground g = framedMap(1, 2.0f, o, height);
    gnd::Ground ours = g;
    std::vector<uint8_t> healed, leftOut;
    CHECK_EQ(nearring::healOurBand(g, ours, o, healed, leftOut), size_t(4 * 59));  // the frame alone
    size_t drowned = 0;
    for (int t = 44; t < 60; ++t)
        for (int k = 0; k < 4; ++k) {
            drowned += ours.cells[size_t(59 * 60 + t)].h[k] >= o.waterLevel ? 1 : 0;  // the north's lids
            drowned += ours.cells[size_t(t * 60 + 59)].h[k] >= o.waterLevel ? 1 : 0;  // the east's
        }
    CHECK_EQ(drowned, size_t(0));
    CHECK_EQ(ours.cells[size_t(59 * 60 + 50)].top, 0);  // and in the ground's picture
}

// what is no such ramp stays as the makers drew it: only the frame lidded
TEST(near_ring_a_shore_by_the_frame_is_left) {
    const auto lids = [](int frame, float water, const auto& height) {
        outskirts::Options o;
        gnd::Ground g = framedMap(frame, water, o, height);
        std::vector<uint8_t> healed;
        return nearring::healFiller(g, o, &healed);
    };
    const size_t frame = size_t(60 * 60 - 56 * 56);
    const auto ramp = [](int, int, int in) { return std::min(50.0f, 12.5f * float(in)); };
    CHECK_EQ(lids(2, 3.0f, ramp), size_t(60 * 60 - 48 * 48));  // the ramp itself, all round
    CHECK_EQ(lids(2, 20.0f, ramp), frame);                     // the frame 20 over the water: a bank
    const auto beach = [](int, int, int in) { return std::min(50.0f, 6.0f * float(in)); };  // nine cells wide
    CHECK_EQ(lids(2, 3.0f, beach), frame);
    const auto shoal = [](int, int, int in) { return std::min(7.0f, 3.5f * float(in)); };
    CHECK_EQ(lids(2, 3.0f, shoal), frame);
    const auto reef = [&](int cx, int cy, int in) { return in > 5 && in < 9 ? -4.0f : ramp(cx, cy, in); };
    CHECK_EQ(lids(2, 3.0f, reef), frame);
    // a rock's side seven cells long by the edge of a deep sea
    const auto rock = [&](int cx, int cy, int in) {
        return cx > 50 && cy >= 20 && cy <= 27 ? ramp(cx, cy, in) : 50.0f;
    };
    CHECK_EQ(lids(2, 3.0f, rock), frame);
}

// ours too: the wet frame lidded for the ring, its faces left out (healOurBand)
TEST(near_ring_our_wet_frame_lidded) {
    gnd::Ground file = flat(30, 20, -50.0f, "grass.bmp", 200);
    file.textures.push_back("BLACK.BMP");
    gnd::Surface filler = file.surfaces[0];
    filler.texture = 1;
    file.surfaces.push_back(filler);
    for (int x = 0; x < 30; ++x) {
        gnd::Cell& c = file.cells[size_t(x)];
        c.top = 1;
        for (float& v : c.h) v = 5.0f;
    }
    gnd::Ground ours = file;
    outskirts::Options o;
    o.water = true;
    o.waterLevel = -20.0f;
    std::vector<uint8_t> healed, leftOut;
    CHECK_EQ(nearring::healOurBand(file, ours, o, healed, leftOut), size_t(30));
    CHECK(healed.size() == 600 && healed[7] && !healed[size_t(30 + 7)]);
    CHECK_EQ(ours.cells[7].top, 0);
    CHECK(std::fabs(ours.cells[7].h[0] + 50.0f) < 1e-3f);
    const int t = file.surfaces[size_t(file.cells[7].top)].texture;
    CHECK(t >= 0 && size_t(t) < leftOut.size() && leftOut[size_t(t)] == 1);  // its own face left out
}

// 3.0.24-beta.62: the makers' filler round a ground (black.bmp, backside.bmp - mostly under the ground, up to 120
// units; level with it in geffen and morocc; now and then over it) given the nearest real cell's surface, a lid at the
// ground's height
TEST(near_ring_heal_filler_takes_the_real_cell) {
    gnd::Ground g = flat(6, 2, -50.0f, "grass.bmp", 200);
    fillerOn(g, 4, 5, 0.0f);  // 50 under the ground (up is -y)
    std::vector<uint8_t> healed;
    CHECK_EQ(nearring::healFiller(g, outskirts::Options{}, &healed), size_t(4));
    CHECK(healed.size() == 12 && healed[4] && healed[5] && healed[11] && !healed[3] && !healed[0]);
    for (int i = 4; i < 6; ++i) {
        const gnd::Cell& c = g.cells[size_t(i)];
        CHECK_EQ(c.top, 0);  // the real cell's surface
        for (float v : c.h) CHECK(std::fabs(v + 50.0f) < 1e-4f);
    }
    CHECK(std::fabs(g.cells[3].h[1] + 50.0f) < 1e-4f);  // the real ones as they were
    // 3.0.27-beta.44 (pay_fild01's river: a thin dark line along Payon's healed frame): one height along their edge
    CHECK(g.cells[3].h[1] == g.cells[4].h[0] && g.cells[3].h[3] == g.cells[4].h[2]);
}

// 3.0.27-beta.22 (.21 checked on TestHD 17.12 over cmd_fild08: its filler 9 cells wide along its east and south
// edges, healed out to 8 alone - the last row left at the black's 92 under the healed lid at -173, a trench 265 deep
// the whole seam long, the neighbours stitched down to its floor; its corner 18 off the real ground): a band of 10 on
// two sides healed to the map's edge, its corner too
TEST(near_ring_heal_filler_a_wide_band_to_the_edge) {
    gnd::Ground g = flat(24, 24, -150.0f, "grass.bmp", 200);
    fillerOn(g, 14, 23, 92.0f);  // the east band, 10 wide
    const int32_t black = g.cells[size_t(14)].top;
    for (int j = 0; j < 10; ++j)  // the south band, 10 wide
        for (int i = 0; i < 24; ++i) {
            gnd::Cell& c = g.cells[size_t(j) * 24 + size_t(i)];
            c.top = black;
            for (float& v : c.h) v = 92.0f;
        }
    std::vector<uint8_t> healed;
    nearring::healFiller(g, outskirts::Options{}, &healed);
    CHECK(healed[size_t(5) * 24 + 23]);  // the east band's last column
    CHECK(healed[size_t(0) * 24 + 5]);   // the south band's last row
    CHECK(healed[size_t(0) * 24 + 23]);  // its corner, 20 off the real ground (a wave a cell at a time, four ways)
    CHECK(g.cells[size_t(0) * 24 + 23].h[0] < 0.0f);  // a lid at the ground's height, not the black's
}

// 3.0.27-beta.18 (the owner's check 17.12, moc_fild10's east edge in the 3D view: spikes along the gully's rims at the
// seam - a lid's corner that touched no real ground took its own cell's source's mean, the next row's another: cracks
// up to 16 between two healed cells, 3084 over 10 on the census's maps, nothing under them): a corner two healed cells
// share one height - the real ground's round it as before, else the mean of the sources of the cells healed round it
// in the same wave, kept for the waves after
TEST(near_ring_heal_filler_lid_without_cracks) {
    gnd::Ground g = flat(6, 4, 0.0f, "grass.bmp", 200);
    const auto at = [](int x, int y) { return size_t(y) * 6 + size_t(x); };
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 4; ++i)
            for (float& v : g.cells[at(i, j)].h) v = -10.0f * float(j);  // a row a step higher (up is -y)
    fillerOn(g, 4, 5, 0.0f);
    std::vector<uint8_t> healed;
    CHECK_EQ(nearring::healFiller(g, outskirts::Options{}, &healed), size_t(8));
    // a grid point's height as each healed cell round it has it: all the same
    size_t shared = 0;
    for (int gy = 1; gy < 4; ++gy)
        for (int gx = 5; gx <= 6; ++gx) {  // between the two waves, and the map's edge
            std::vector<float> seen;
            for (int cy = gy - 1; cy <= gy; ++cy)
                for (int cx = gx - 1; cx <= gx; ++cx)
                    if (cx < 6 && healed[at(cx, cy)])
                        seen.push_back(g.cells[at(cx, cy)].h[(gx - cx) | ((gy - cy) << 1)]);
            for (const float v : seen) CHECK(std::fabs(v - seen[0]) < 1e-4f);
            shared += seen.size();
        }
    CHECK_EQ(shared, size_t(18));
    CHECK(std::fabs(g.cells[at(4, 0)].h[3] - (-5.0f)) < 1e-4f);  // between the two rows' sources (0 and -10)
    CHECK(std::fabs(g.cells[at(5, 1)].h[0] - (-5.0f)) < 1e-4f);  // the next wave's: as the one before had it
    CHECK(std::fabs(g.cells[at(4, 1)].h[0] - (-5.0f)) < 1e-4f);  // by the real ground: its corners' mean, as before
    for (int j = 0; j < 4; ++j) CHECK(std::fabs(g.cells[at(3, j)].h[0] + 10.0f * float(j)) < 1e-4f);  // the real
}

// 3.0.27-beta.62 (F153; hu_fild03's north edge in the 3D view: a dark straight line along the snow - the slope up to
// the edge, 14 a cell, went down again by half of that on the lid past it): a lid goes on level from the edge's own
// corners, not from its source's mean - no crest, no ditch along the edge of a slope; at a band's corner too
TEST(near_ring_heal_filler_level_past_a_slope) {
    const auto at = [](int x, int y) { return size_t(y) * 8 + size_t(x); };
    const auto slope = [](int x, int y) { return -15.0f * float(x) - 2.0f * float(y * y); };  // up is -y
    gnd::Ground g = flat(8, 8, 0.0f, "grass.bmp", 200);
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            for (int k = 0; k < 4; ++k) g.cells[at(x, y)].h[k] = slope(x + (k & 1), y + (k >> 1));
    fillerOn(g, 6, 7, 0.0f);  // two columns along the east edge, a row along the north
    for (int x = 0; x < 6; ++x) {
        g.cells[at(x, 7)].top = g.cells[at(6, 0)].top;
        for (float& v : g.cells[at(x, 7)].h) v = 0.0f;
    }
    CHECK_EQ(nearring::healFiller(g, outskirts::Options{}), size_t(22));
    float east = 0.0f, north = 0.0f;
    for (int y = 0; y < 7; ++y)
        for (int x = 6; x < 8; ++x)
            for (int k = 0; k < 4; ++k)
                east = std::max(east, std::fabs(g.cells[at(x, y)].h[k] - slope(6, y + (k >> 1))));
    for (int x = 0; x < 6; ++x)
        for (int k = 0; k < 4; ++k)
            north = std::max(north, std::fabs(g.cells[at(x, 7)].h[k] - slope(x + (k & 1), 7)));
    CHECK(east < 1e-3f);
    CHECK(north < 1e-3f);
    for (int k = 0; k < 4; ++k) CHECK(std::fabs(g.cells[at(7, 7)].h[k] - slope(6, 7)) < 1e-3f);
}

// 3.0.27-beta.62 (F153, odin_tem02's north: the sea's bed by the edge black by its surfaces' colour, its lids'
// picture the bank's 16 cells off - with it came the bank's height, a black slab over the water): the heights by the
// ground nearest, whatever its picture
TEST(near_ring_heal_filler_as_high_as_the_ground_nearest) {
    constexpr int kSide = 40, kBank = 20;
    const auto at = [](int x, int y) { return size_t(y) * kSide + size_t(x); };
    gnd::Ground g = flat(kSide, kSide, 0.0f, "sand.bmp", 200);
    gnd::Surface black = g.surfaces[0];
    black.color = 0xFF000000u;
    g.surfaces.push_back(black);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) {
            gnd::Cell& c = g.cells[at(x, y)];
            if (x < kBank) c.top = 1;  // the bed
            else
                for (float& v : c.h) v = -48.0f;  // the bank
        }
    std::vector<uint8_t> healed;
    CHECK(nearring::healFiller(g, outskirts::Options{}, &healed) > 0);
    int off = 0, bare = 0;
    for (int y = kSide - outskirts::kBlackEdge; y < kSide; ++y)
        for (int x = 0; x < kBank - outskirts::kBlackEdge - 1; ++x) {
            const gnd::Cell& c = g.cells[at(x, y)];
            for (const float v : c.h) off += std::fabs(v) > 1e-3f ? 1 : 0;  // the bed goes on
            bare += healed[at(x, y)] && c.top == 0 ? 0 : 1;                  // in the bank's picture
        }
    CHECK_EQ(off, 0);
    CHECK_EQ(bare, 0);
    const gnd::Cell& by = g.cells[at(kBank - 1, kSide - 1)];  // beside the bank its height
    CHECK(std::fabs(by.h[1] + 48.0f) < 1e-3f && std::fabs(by.h[3] + 48.0f) < 1e-3f);
}

// ... and where two lands' lids meet the later one keeps to the corners of those laid before it: no crack between
// them, one slope from the one land to the other
TEST(near_ring_heal_filler_meets_from_two_sides) {
    gnd::Ground g = flat(9, 1, 0.0f, "grass.bmp", 200);
    for (int x = 6; x < 9; ++x)
        for (float& v : g.cells[size_t(x)].h) v = -30.0f;
    fillerOn(g, 3, 5, 0.0f);
    CHECK_EQ(nearring::healFiller(g, outskirts::Options{}), size_t(3));
    float off = 0.0f;
    for (int x = 3; x < 6; ++x)
        for (int k = 0; k < 4; ++k)
            off = std::max(off, std::fabs(g.cells[size_t(x)].h[k] - (x + (k & 1) > 4 ? -30.0f : 0.0f)));
    CHECK(off < 1e-3f);
}

// ... and none goes down into a chasm beside it (outskirts::pitsOf: its floor far under the land): level with the
// land over it, down to its floor along its own side alone
TEST(near_ring_heal_filler_past_a_chasm) {
    constexpr int kW = 12, kH = 6, kChasm = 6;
    gnd::Ground g = flat(kW, kH, 0.0f, "rock.bmp", 200);
    fillerOn(g, 0, kW - 1, 0.0f);
    std::vector<uint8_t> pits(size_t(kW * kH), 0);
    for (int y = 0; y < kH - 2; ++y)
        for (int x = 0; x < kW; ++x) {
            gnd::Cell& c = g.cells[size_t(y * kW + x)];
            c.top = 0;
            if (x < kChasm) continue;
            pits[size_t(y * kW + x)] = 1;
            for (float& v : c.h) v = 200.0f;  // up is -y
        }
    outskirts::Options o;
    o.pits = &pits;
    CHECK_EQ(nearring::healFiller(g, o), size_t(2 * kW));
    for (int x = 0; x < kW; ++x) {
        const gnd::Cell &by = g.cells[size_t((kH - 2) * kW + x)], &far = g.cells[size_t((kH - 1) * kW + x)];
        const float left = x < kChasm ? 0.0f : x == kChasm ? 100.0f : 200.0f;
        const float right = x + 1 < kChasm ? 0.0f : x + 1 == kChasm ? 100.0f : 200.0f;
        CHECK(std::fabs(by.h[0] - left) < 1e-3f && std::fabs(by.h[1] - right) < 1e-3f);
        for (const float v : {by.h[2], by.h[3], far.h[0], far.h[1], far.h[2], far.h[3]}) CHECK(std::fabs(v) < 1e-3f);
    }
}

// 3.0.25-beta.30 (hugel's rim): a filler over the ground laid down to it - ours as a neighbour's (.73), the faces
// over it of our own ground left out (healOurBand): no ridge over the black to hide
TEST(near_ring_heal_filler_lays_a_higher_one_down) {
    gnd::Ground g = flat(4, 1, -50.0f, "grass.bmp", 200);
    fillerOn(g, 3, 3, -90.0f);  // 40 over the ground
    CHECK_EQ(nearring::healFiller(g, outskirts::Options{}), size_t(1));
    const gnd::Cell& c = g.cells[3];
    CHECK_EQ(c.top, 0);
    for (float v : c.h) CHECK(std::fabs(v + 50.0f) < 1e-4f);  // at the ground's height
}

TEST(near_ring_heal_filler_leaves_the_sea_bed) {
    gnd::Ground g = flat(4, 1, -50.0f, "grass.bmp", 200);
    fillerOn(g, 2, 3, 0.0f);
    outskirts::Options o;
    o.water = true;
    o.waterLevel = -10.0f;  // the filler under the water: the map's sea bed (alberta's)
    std::vector<uint8_t> healed;
    CHECK_EQ(nearring::healFiller(g, o, &healed), size_t(0));
    CHECK(g.cells[2].top == 1 && !healed[2]);
}

// 3.0.24-beta.73 (R-RSEB5W «а можно чтото с этими стыками сделать между картами?»: izlude's band of BLACK.BMP at the
// editor's 0, 45 over its sea, healed at its own height - a raised olive strip between two seas; the census of 176
// maps: such rims on 92): a neighbour's filler (the game never draws it - no black to hide) healed at the real ground's
// height, over the filler's own too - under the sea there
TEST(near_ring_heal_filler_of_a_neighbour_follows_the_ground) {
    gnd::Ground g = flat(4, 1, 60.0f, "sand.bmp", 200);  // the sea's bed, 60 under the editor's 0 (up is -y)
    fillerOn(g, 3, 3, 0.0f);                              // the filler at 0, dry over the sea at 45
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 45.0f;
    CHECK_EQ(nearring::healFiller(g, o), size_t(1));
    CHECK_EQ(g.cells[3].top, 0);
    for (float v : g.cells[3].h) CHECK(std::fabs(v - 60.0f) < 1e-4f);  // under the sea
}

// 3.0.25-beta.30 (hugel's rim, the desktop 10.12 night, «Своя земля» on: a white strip 4.5 over the sea along the
// map's east edge, a black band under it - the ring's lid over our filler at the filler's own height, 2.8 (BLACK.BMP,
// 4.2 over the water at 7), our own ground's walls from the sea's bed at 28.8 up to it): our band healed at the real
// ground's height as a neighbour's - under the sea there -, and our own ground's faces over it (the filler's tops, the
// walls up to it) textures of their own the 3D view leaves out where the ring draws the band: nothing of ours over
// the water by the edge
TEST(near_ring_our_band_no_rim_over_the_sea) {
    gnd::Ground file = flat(6, 3, 28.8f, "field.bmp", 200);  // the sea's bed, 21.8 under the water (up is -y)
    fillerOn(file, 5, 5, 2.8f);                               // the edge's filler, 4.2 over it
    for (int j = 0; j < 3; ++j) file.cells[size_t(j * 6 + 4)].right = 1;  // the bed's walls up to it, BLACK.BMP
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 7.0f;
    gnd::Ground ours = file;
    std::vector<uint8_t> healed, leftOut(file.textures.size(), 0);
    CHECK_EQ(nearring::healOurBand(file, ours, o, healed, leftOut), size_t(3));
    CHECK(healed.size() == 18 && healed[5] && healed[11] && healed[17] && !healed[4] && !healed[0]);
    // 3.0.25-beta.43 (payon's south river: a thin bright line at the band's inner edge through our one sea - the lid
    // 0.3 over our bed beside it, no wall between, the void under it seen through the slit): our band's lid at the
    // real ground's height itself - nothing of ours or the game's under it in the 3D view to stand over
    for (float v : ours.cells[5].h) CHECK(std::fabs(v - 28.8f) < 1e-4f);  // under the sea
    CHECK(std::fabs(ours.cells[5].h[0] - file.cells[4].h[1]) < 1e-4f);    // no step at the bed's edge
    CHECK(ours.textures == file.textures && leftOut.size() == file.textures.size());  // the merged grid's order
    const terrain::Mesh mesh = terrain::build(file, 1, terrain::lightmapAtlas(file));
    size_t gone = 0, kept = 0;
    for (const terrain::Batch& b : mesh.batches) {
        const bool out = b.texture >= 0 && size_t(b.texture) < leftOut.size() && leftOut[size_t(b.texture)];
        for (uint32_t i = 0; i < b.indexCount; ++i)
            if (mesh.vertices[b.firstVertex + mesh.indices[b.firstIndex + i]].pos[1] < 7.0f - 0.5f)
                ++(out ? gone : kept);
    }
    CHECK(gone > 0);            // the filler's tops and the walls up to them: left out
    CHECK_EQ(kept, size_t(0));  // nothing of ours over the water
    const auto texture = [&file](int32_t sf) { return sf < 0 ? -1 : int(file.surfaces[size_t(sf)].texture); };
    CHECK(!leftOut[size_t(texture(file.cells[4].top))]);  // the bed beside it drawn
    // no band: nothing split, nothing left out
    gnd::Ground plainFile = flat(6, 3, 28.8f, "field.bmp", 200), plainOurs = plainFile;
    std::vector<uint8_t> none, noneOut(1, 0);
    CHECK_EQ(nearring::healOurBand(plainFile, plainOurs, o, none, noneOut), size_t(0));
    CHECK(plainFile.textures.size() == 1 && noneOut.size() == 1 && !noneOut[0]);
}

// 3.0.27-beta.17 (the owner's check 17.12, moc_fild10's east edge in the game's own view: a black strip two cells wide
// between our ground and the ring's - its filler, BLACK.BMP, lidded, the last column past it with no ground at all
// left open: the game draws nothing there, the ring none of ours but the healed): the cells with no ground joined to
// the map's edge within kOpenFrame of it lidded from the ground beside them as the filler is; a pit deeper in, one by
// the edge not joined to it, and a map hung in the sky (hungGround) as they are
TEST(near_ring_our_band_lids_the_open_frame) {
    gnd::Ground file = flat(20, 15, -50.0f, "sand.bmp", 200);
    fillerOn(file, 18, 18, 0.0f);  // the makers' filler, 50 under the ground (up is -y)
    const auto cell = [](int x, int y) { return size_t(y) * 20 + size_t(x); };
    for (int j = 0; j < 15; ++j) file.cells[cell(19, j)].top = -1;  // the last column: no ground
    file.cells[cell(10, 7)].top = -1;                               // a pit deeper in
    file.cells[cell(2, 7)].top = -1;                                // one by the west edge, ground round it
    gnd::Ground ours = file;
    std::vector<uint8_t> healed, leftOut(file.textures.size(), 0);
    CHECK_EQ(nearring::healOurBand(file, ours, outskirts::Options{}, healed, leftOut), size_t(30));
    CHECK(healed[cell(18, 7)] && healed[cell(19, 7)] && healed[cell(19, 0)] && healed[cell(19, 14)]);
    CHECK(!healed[cell(10, 7)] && !healed[cell(2, 7)] && !healed[cell(17, 7)]);
    const gnd::Cell& last = ours.cells[cell(19, 7)];
    CHECK_EQ(last.top, 0);                                        // the real ground's surface
    for (float v : last.h) CHECK(std::fabs(v + 50.0f) < 1e-4f);  // level with it
    CHECK(last.front < 0 && last.right < 0);
    CHECK(ours.cells[cell(10, 7)].top < 0 && ours.cells[cell(2, 7)].top < 0);
    CHECK(file.cells[cell(19, 7)].top < 0);  // the file's as read
    const std::vector<uint8_t> frame = nearring::openFrameOf(file);
    CHECK(frame.size() == 300 && frame[cell(19, 3)] && !frame[cell(18, 3)]);
    CHECK(frame.size() == 300 && !frame[cell(10, 7)] && !frame[cell(2, 7)]);
    // deeper than kOpenFrame from the edge: as it is (a sea or a gap between the makers' islands)
    gnd::Ground deep = flat(40, 30, -50.0f, "sand.bmp", 200);  // an eighth with no ground: not hung
    const auto deepCell = [](int x, int y) { return size_t(y) * 40 + size_t(x); };
    for (int j = 1; j < 29; ++j)  // the first and last rows' ground kept: the margin reached across from the edge
        for (int i = 40 - nearring::kOpenFrame - 1; i < 40; ++i) deep.cells[deepCell(i, j)].top = -1;
    const std::vector<uint8_t> deepFrame = nearring::openFrameOf(deep);
    CHECK(deepFrame.size() == 1200 && deepFrame[deepCell(39, 7)] && deepFrame[deepCell(40 - nearring::kOpenFrame, 7)]);
    CHECK(deepFrame.size() == 1200 && !deepFrame[deepCell(40 - nearring::kOpenFrame - 1, 7)]);
    // a map hung in the sky (a fifth of its cells with no ground at least: yuno, gonryun; 3.0.27-beta.28: a tenth of
    // what's left past its open bands by the edges too - gaps between its islands): its open frame as it is
    gnd::Ground hung = flat(20, 15, -50.0f, "sand.bmp", 200), hungOurs;
    for (int j = 0; j < 15; ++j)
        for (int i = 15; i < 20; ++i) hung.cells[cell(i, j)].top = -1;  // a quarter
    for (int j = 4; j < 11; ++j)
        for (int i = 5; i < 10; ++i) hung.cells[cell(i, j)].top = -1;  // 35 of the 15 x 15 left: 15.6 %
    hungOurs = hung;
    std::vector<uint8_t> hungHealed, hungOut(1, 0);
    CHECK(nearring::openFrameOf(hung).empty());
    CHECK_EQ(nearring::healOurBand(hung, hungOurs, outskirts::Options{}, hungHealed, hungOut), size_t(0));
}

// 3.0.24-beta.85 (R-B5URTU, payon: a black strip along its river at the seam - its edge row in an ordinary picture
// blackened by its surface's colour #000000, under the river's water): the cells of an ordinary picture blackened so
// within kBlackEdge of the map's edge healed as the filler is - under the water too (the lid there under it); deeper in
// as they are
TEST(near_ring_heal_the_blackened_edge) {
    gnd::Ground g = flat(30, 30, 0.0f, "riverbed.bmp", 200);  // under its water at -15 (up is -y)
    gnd::Surface black = g.surfaces[0];
    black.color = 0xFF000000u;  // the same picture, its colour black
    g.surfaces.push_back(black);
    for (int i = 0; i < 30; ++i) g.cells[size_t(1 * 30 + i)].top = 1;  // its second row from the south edge
    g.cells[size_t(15 * 30 + 15)].top = 1;                                // one deep inside
    outskirts::Options o;
    o.water = true;
    o.waterLevel = -15.0f;
    CHECK(outskirts::blackEdgeCell(g, 3, 1) && !outskirts::blackEdgeCell(g, 15, 15) &&
          !outskirts::blackEdgeCell(g, 3, 3));
    std::vector<uint8_t> healed;
    CHECK_EQ(nearring::healFiller(g, o, &healed), size_t(30));
    CHECK(healed[size_t(1 * 30 + 3)] && !healed[size_t(15 * 30 + 15)]);
    const gnd::Cell& c = g.cells[size_t(1 * 30 + 3)];
    CHECK_EQ(c.top, 0);  // the river bed's own surface
    for (float v : c.h) CHECK(std::fabs(v) < 1e-4f && v > o.waterLevel);  // under it
    CHECK_EQ(g.cells[size_t(15 * 30 + 15)].top, 1);  // deep inside: as it is
    // 3.0.24-beta.88 (R-B5URTU's left: a dark fin in payon's river at the seam - a healed cell's own walls, the
    // filler's, standing from its new height to its neighbour's): a healed cell has no walls of its own
    gnd::Ground walled = flat(30, 30, 0.0f, "riverbed.bmp", 200);
    walled.surfaces.push_back(black);
    for (int i = 0; i < 30; ++i) {
        gnd::Cell& e = walled.cells[size_t(1 * 30 + i)];
        e.top = 1;
        e.front = e.right = 1;  // the makers' walls of it
    }
    nearring::healFiller(walled, o);
    CHECK(walled.cells[size_t(1 * 30 + 3)].front == -1 && walled.cells[size_t(1 * 30 + 3)].right == -1);
}

// 3.0.27-beta.44 (gef_fild10's west: a dark band along the seam - its second column in #323232, the makers' border as
// the black one): a dark line of an ordinary picture along an edge healed too, from the land beside it; a filler's
// under the water by its frame's rule alone (wetFrameOf)
TEST(near_ring_heal_the_makers_dark_line) {
    gnd::Ground g = flat(40, 40, -20.0f, "grass.bmp", 200);
    gnd::Surface grey = g.surfaces[0];
    grey.color = 0xFF323232u;
    g.surfaces.push_back(grey);
    for (int y = 0; y < 40; ++y) {
        g.cells[size_t(y * 40 + 1)].top = 1;
        for (float& h : g.cells[size_t(y * 40 + 1)].h) h = -26.0f;
    }
    g.cells[size_t(20 * 40 + 37)].top = 1;  // one alone by the east edge
    std::vector<uint8_t> healed;
    CHECK_EQ(nearring::healFiller(g, outskirts::Options{}, &healed), size_t(40));
    const gnd::Cell& c = g.cells[size_t(20 * 40 + 1)];
    CHECK(healed[size_t(20 * 40 + 1)] && c.top == 0);  // the grass in its own light
    for (const float v : c.h) CHECK(std::fabs(v + 20.0f) < 1e-3f);
    CHECK(!healed[size_t(20 * 40 + 37)] && g.cells[size_t(20 * 40 + 37)].top == 1);
    // 3.0.27-beta.61: and one at half the land's light, over kDarkMost (ein_fild05's column 1 in #5F5F5F): the makers'
    // own ground dimmed - its picture and its heights stay (cmd_fild08's north: the beach's edge at the water, a
    // cliff's picture in from it), lit as the land in from it, no channel darker; the filler past it lidded with that
    gnd::Ground half = flat(40, 40, -20.0f, "grass.bmp", 200);
    half.surfaces[0].color = 0xFFBE30BEu;
    half.textures.push_back("beach.bmp");
    gnd::Surface dim = half.surfaces[0];
    dim.color = 0xFF5F405Fu;
    dim.texture = 1;
    half.surfaces.push_back(dim);
    for (int y = 0; y < 40; ++y) {
        gnd::Cell* row = &half.cells[size_t(y * 40)];
        row[1].top = row[2].top = row[1].right = 1;  // two columns of it
        for (float& h : row[1].h) h = -24.0f;
    }
    fillerOn(half, 0, 0, 40.0f);
    half.surfaces.back().color = 0xFFFFFFFFu;
    half.surfaces.push_back(half.surfaces[0]);
    half.surfaces.back().color = 0xFF000000u;
    half.cells[size_t(10 * 40)].top = int32_t(half.surfaces.size() - 1);  // one of the filler's the ground's, blackened
    std::vector<uint8_t> pit(half.cells.size(), 0);
    pit[size_t(30 * 40)] = 1;  // and one a chasm's: it stays
    outskirts::Options with;
    with.pits = &pit;
    const size_t was = half.surfaces.size();
    CHECK_EQ(nearring::healFiller(half, with, &healed), size_t(39 + 80));
    for (const int y : {10, 30})  // neither lights the one beside it
        CHECK_EQ(half.surfaces[size_t(half.cells[size_t(y * 40 + 1)].top)].color, 0xFFBE40BEu);
    for (int x = 0; x < 3; ++x) {
        const gnd::Cell& of = half.cells[size_t(20 * 40 + x)];
        const gnd::Surface& s = half.surfaces[size_t(of.top)];
        CHECK_EQ(s.color, 0xFFBE40BEu);
        CHECK_EQ(half.textures[size_t(s.texture)], std::string("beach.bmp"));
        CHECK(healed[size_t(20 * 40 + x)] && of.front == -1 && of.right == -1);
        for (const float v : of.h) CHECK(std::fabs(v + (x == 2 ? 20.0f : 24.0f)) < 1e-3f);
    }
    CHECK_EQ(half.surfaces.size(), was + 1);  // one lit for them all
    CHECK(!healed[size_t(20 * 40 + 3)] && half.cells[size_t(20 * 40 + 3)].top == 0);
}

// 3.0.27-beta.47 (cmd_fild08's row 9, cmd_fild06's, pay_arche's column 12, hu_fild01's 852: the ground's own picture
// blackened by its colour along the filler, past the edge's kBlackEdge - the filler's lids took their surface of it,
// all of the band black once the ring is drawn in the makers' colours): healed as the filler (outskirts::blackRimOf)
TEST(near_ring_heal_the_black_rim_along_the_filler) {
    gnd::Ground g = flat(40, 40, -20.0f, "grass.bmp", 200);
    g.surfaces[0].color = 0xFFB0A080u;
    fillerOn(g, 0, 8, 40.0f);  // far under it
    gnd::Surface black = g.surfaces[0];
    black.color = 0xFF000000u;
    g.surfaces.push_back(black);
    for (int y = 0; y < 40; ++y) g.cells[size_t(y * 40 + 9)].top = 2;
    for (int x = 10; x < 16; ++x) g.cells[size_t(20 * 40 + x)].top = 2;  // a black crack on from it, into the land
    g.cells[size_t(30 * 40 + 30)].top = 2;                               // one alone
    std::vector<uint8_t> healed;
    CHECK_EQ(nearring::healFiller(g, outskirts::Options{}, &healed), size_t(10 * 40 + 3));
    for (int x = 0; x < 10; ++x) {
        const gnd::Cell& c = g.cells[size_t(25 * 40 + x)];
        CHECK(healed[size_t(25 * 40 + x)] && c.top == 0);
        for (const float v : c.h) CHECK(std::fabs(v + 20.0f) < 1e-3f);
    }
    // kBlackRimSteps cells of the crack, the rest of it as it is
    CHECK(healed[size_t(20 * 40 + 12)] && g.cells[size_t(20 * 40 + 12)].top == 0);
    CHECK(!healed[size_t(20 * 40 + 13)] && g.cells[size_t(20 * 40 + 13)].top == 2);
    CHECK(!healed[size_t(30 * 40 + 30)] && g.cells[size_t(30 * 40 + 30)].top == 2);
}

// 3.0.27-beta.47 (cmd_fild08's south from the next map: a black trapezoid by its gorge, a cell wider each row out): the
// band's dry cells beside the filler under the water, the rim over both, wait for the land's picture - none takes the
// black one a step sooner
TEST(near_ring_heal_the_band_beside_the_wet_filler_waits_for_the_land) {
    gnd::Ground g = flat(40, 40, -20.0f, "grass.bmp", 200);
    fillerOn(g, 0, 39, 20.0f);  // whole, dry: the water's at 30
    gnd::Surface black = g.surfaces[0];
    black.color = 0xFF000000u;
    g.surfaces.push_back(black);
    for (int y = 0; y < 40; ++y)
        for (int x = 0; x < 40; ++x) {
            gnd::Cell& c = g.cells[size_t(y * 40 + x)];
            if (y > 8) c.top = y == 9 ? 2 : 0;
            for (float& v : c.h) v = y > 8 ? -20.0f : x < 20 ? 20.0f : 40.0f;  // the right half's under the water
        }
    outskirts::Options o;
    o.water = true;
    o.waterLevel = 30.0f;
    std::vector<uint8_t> healed;
    // the dry band, the rim over it and kBlackRimSteps on, the black border by the east edge
    CHECK_EQ(nearring::healFiller(g, o, &healed), size_t(200 + outskirts::kBlackRimSteps + outskirts::kBlackEdge));
    for (int y = 0; y < 9; ++y)
        for (int x = 0; x < 20; ++x) CHECK_EQ(g.cells[size_t(y * 40 + x)].top, 0);
    CHECK_EQ(g.cells[size_t(4 * 40 + 20)].top, 1);  // the bed under the water as it is
}

// 3.0.25-beta.43 (payon's south river, the desktop check 11.12 with our water hidden: a black band at the river's end
// - its row 0 BLACK.BMP under the water (no dry filler: not healed, the real ground's), row 1 the bed blackened by its
// colour): a healed cell takes a real picture's surface beside it before the wet filler's - the bed's, not the black
TEST(near_ring_heal_takes_a_real_picture_over_the_wet_filler) {
    gnd::Ground g = flat(30, 30, 0.0f, "riverbed.bmp", 200);  // under its water at -15 (up is -y)
    gnd::Surface black = g.surfaces[0];
    black.color = 0xFF000000u;
    g.surfaces.push_back(black);  // surface 1: the bed's picture blackened
    g.textures.push_back("BLACK.BMP");
    gnd::Surface filler = g.surfaces[0];
    filler.texture = 1;
    g.surfaces.push_back(filler);  // surface 2: the makers' filler
    for (int i = 0; i < 30; ++i) {
        g.cells[size_t(i)].top = 2;           // row 0: the filler, under the water
        g.cells[size_t(1 * 30 + i)].top = 1;  // row 1: the blackened bed
    }
    outskirts::Options o;
    o.water = true;
    o.waterLevel = -15.0f;
    std::vector<uint8_t> healed;
    CHECK_EQ(nearring::healFiller(g, o, &healed), size_t(30));
    CHECK(healed[size_t(1 * 30 + 3)] && !healed[size_t(3)]);  // the wet filler itself left
    CHECK_EQ(g.cells[size_t(1 * 30 + 3)].top, 0);              // the bed's own, from row 2
    CHECK_EQ(g.cells[size_t(3)].top, 2);
    // no real picture beside it at all: the filler's as before, healed still
    gnd::Ground lone = flat(3, 3, 0.0f, "riverbed.bmp", 200);
    lone.surfaces.push_back(black);
    lone.textures.push_back("BLACK.BMP");
    lone.surfaces.push_back(filler);
    for (int i = 0; i < 9; ++i) lone.cells[size_t(i)].top = i == 4 ? 1 : 2;
    CHECK_EQ(nearring::healFiller(lone, o), size_t(1));
    CHECK_EQ(lone.cells[4].top, 2);
}

// 3.0.27-beta.49 (the census of the seams by a chasm: hu_fild02's west by hu_fild01's, ra_fild10's south by
// ra_fild11's, 23 and 11 cells - our lit ground, drawn as the game has it, cut off straight by the black across): our
// ground's picture goes on into a neighbour's chasm beside it, black there but for the colours eased to ours'
// (core/ring_colour, as many cells); round our ground's ends too, over a band of our lids by the seam (hu_fild02: two
// cells of them) and over a filled gap
TEST(near_ring_our_ground_goes_on_into_a_neighbours_chasm) {
    gnd::Ground ours = flat(24, 24, -50.0f, "grass.bmp", 200);
    gnd::Ground east = flat(24, 24, -20.0f, "rock.bmp", 200);
    fillerOn(east, 0, 23, 30.0f);
    fillerOn(ours, 20, 23, 0.0f);  // ours: four columns, but the rows from 12 on its ground
    const int32_t ground = ours.cells[0].top;
    for (int y = 12; y < 24; ++y)
        for (int x = 20; x < 24; ++x) ours.cells[size_t(y * 24 + x)].top = ground;
    std::vector<uint8_t> pits(east.cells.size(), 1);
    for (int x = 0; x < 24; ++x) pits[size_t(23 * 24 + x)] = 0;  // its last row a filler of no pit
    nearring::Piece piece{&east, 48.0f, 0.0f, 0.0f};
    piece.pits = &pits;
    nearring::Merged m = nearring::merge(ours, {piece});
    const auto placeOf = [&](int x, int y) { return size_t(m.oy + y) * size_t(m.g.width) + size_t(m.ox + x); };
    const auto surfaceAt = [&](int x, int y) { return m.g.surfaces[size_t(m.g.cells[placeOf(x, y)].top)]; };
    const auto pictureAt = [&](int x, int y) { return m.g.textures[size_t(surfaceAt(x, y).texture)]; };
    const auto off = [](int x, int y, int x0) {  // steps from the first column past ours, by our ground's rows
        const float dx = float(x - x0), dy = float(std::max(12 - y, 0));
        return std::max(dx, dy) + 0.41421356f * std::min(dx, dy);
    };
    CHECK_EQ(pictureAt(24, 16), std::string("black.bmp"));
    const gnd::Surface was = surfaceAt(30, 16);
    const nearring::Merged before = m;
    const size_t given = nearring::lightMouths(m);
    size_t ran = 0;
    for (int y = 0; y < 24; ++y)
        for (int x = 24; x < 48; ++x) {
            const bool on = y < 23 && off(x, y, 24) < float(nearring::kMouthReach);
            ran += on;
            CHECK_EQ(pictureAt(x, y), std::string(on ? "grass.bmp" : "black.bmp"));
            CHECK_EQ(surfaceAt(x, y).color, on ? 0xFF000000u : was.color);
            CHECK_EQ(m.g.cells[placeOf(x, y)].h[0], 30.0f);  // its floor where it lies
            CHECK_EQ(int(m.mouth[placeOf(x, y)]), on ? 1 : 0);
        }
    CHECK_EQ(given, ran);
    CHECK(ran > size_t(11 * nearring::kMouthReach));  // the rows from 12 to 22, and round their end
    CHECK_EQ(surfaceAt(30, 16).lightmap, was.lightmap);
    for (int k = 0; k < 4; ++k) CHECK(surfaceAt(24, 16).u[k] == ours.surfaces[size_t(ground)].u[k]);
    // our two last columns there lids of the ring's: from them on the same
    m = before;
    for (int y = 12; y < 24; ++y)
        for (int x = 22; x < 24; ++x) m.theirs[placeOf(x, y)] = m.healed[placeOf(x, y)] = 1;
    CHECK_EQ(nearring::lightMouths(m), ran);
    CHECK_EQ(pictureAt(24, 16), std::string("grass.bmp"));
    // two columns between of a gap filled in our ground's picture: over them, none given to them
    m = before;
    m.filled.assign(m.g.cells.size(), 0);
    for (int y = 0; y < 24; ++y)
        for (int x = 24; x < 26; ++x) {
            m.g.cells[placeOf(x, y)].top = ground, m.pit[placeOf(x, y)] = 0;
            m.owner[placeOf(x, y)] = -2, m.filled[placeOf(x, y)] = 1;
        }
    CHECK(nearring::lightMouths(m) > 0);
    for (int x = 24; x < 48; ++x)
        CHECK_EQ(pictureAt(x, 16), std::string(x < 24 + nearring::kMouthReach ? "grass.bmp" : "black.bmp"));
    CHECK_EQ(surfaceAt(25, 16).color, ours.surfaces[size_t(ground)].color);
    // a column of another neighbour's lit ground between (ra_fild06's west: lhz_fild01's): over it too; of the
    // chasm's own map: its own edge, as its makers have it
    for (const int16_t whose : {int16_t(1), int16_t(0)}) {
        m = before;
        for (int y = 0; y < 24; ++y) {
            m.g.cells[placeOf(24, y)].top = ground, m.pit[placeOf(24, y)] = 0;
            m.owner[placeOf(24, y)] = whose;
        }
        CHECK_EQ(nearring::lightMouths(m) > 0, whose != 0);
        for (int x = 25; x < 48; ++x) {
            const bool on = whose != 0 && x < 24 + nearring::kMouthReach;
            CHECK_EQ(pictureAt(x, 16), std::string(on ? "grass.bmp" : "black.bmp"));
        }
    }
    // a damaged file's numbers past the table along our edge: nothing of them goes on
    m = before;
    for (int y = 0; y < 24; ++y) m.g.cells[placeOf(23, y)].top = int32_t(m.g.surfaces.size()) + 1000;
    CHECK_EQ(nearring::lightMouths(m), size_t(0));
    // ours painted black, a chasm of ours: nothing of it goes on
    ours.surfaces[size_t(ground)].color = 0xFF000000u;
    m = nearring::merge(ours, {piece});
    CHECK_EQ(nearring::lightMouths(m), size_t(0));
}

// 3.0.24-beta.85 (R-B5URTU, payon: its bridge cut at the seam - pay_fild01's two spans of it, 190 south of ours over
// its own copy of the river, left out as copies of ours): a neighbour's model that goes on from one of ours end to end
// - an elongated one offset along its long way by no more than 1.5 of its length - kept; one beside ours left out
TEST(near_ring_a_seams_copy_that_goes_on) {
    const std::vector<std::pair<float, float>> ours = {{-140.0f, -750.0f}, {-140.0f, -850.0f}};
    CHECK(nearring::seamGoesOn(-140.0f, -940.0f, 0.0f, 1.0f, 100.0f, 40.0f, ours));   // along it: the next span
    CHECK(!nearring::seamGoesOn(-140.0f, -1040.0f, 0.0f, 1.0f, 100.0f, 40.0f, ours));  // 190 on: too far alone
    std::vector<std::pair<float, float>> chain = ours;
    chain.push_back({-140.0f, -940.0f});  // the span kept before it: it goes on from that one
    CHECK(nearring::seamGoesOn(-140.0f, -1040.0f, 0.0f, 1.0f, 100.0f, 40.0f, chain));
    CHECK(!nearring::seamGoesOn(160.0f, -850.0f, 0.0f, 1.0f, 100.0f, 40.0f, ours));   // beside it: a copy
    CHECK(!nearring::seamGoesOn(-140.0f, -1200.0f, 0.0f, 1.0f, 100.0f, 40.0f, ours)); // too far on
    CHECK(!nearring::seamGoesOn(-140.0f, -940.0f, 0.0f, 1.0f, 50.0f, 45.0f, ours));   // no long way: a copy
    CHECK(!nearring::seamGoesOn(-140.0f, -940.0f, 0.0f, 1.0f, 100.0f, 40.0f, {}));    // none of ours
}

// 3.0.27-beta.41 (R-XAEE5X «какаято лажа с мостом»: from pay_fild01 Payon's real south bridge - placed by the landing
// rule 32 cells south of the field's copy of it, over the field's own land past its gate - kept as our bridge's next
// two spans at its height, the deck flush with the grass; from Payon the field's two spans inside the town): a span
// whose middle lies deeper in our ground than half its length - wholly over ours - no next span of ours
TEST(near_ring_a_span_wholly_over_ours_no_next_span) {
    // pay_fild01 (200 x 200 cells of 10): Payon's two spans of 100 at GAT y 340 and 360, ours ends at y 400
    CHECK(nearring::spanInsideOurs(670.0f, 700.0f, 100.0f, 1000.0f, 1000.0f));
    CHECK(nearring::spanInsideOurs(670.0f, 800.0f, 100.0f, 1000.0f, 1000.0f));
    CHECK(!nearring::spanInsideOurs(670.0f, 980.0f, 100.0f, 1000.0f, 1000.0f));   // across our edge: on the seam
    CHECK(!nearring::spanInsideOurs(670.0f, 1040.0f, 100.0f, 1000.0f, 1000.0f));  // past our edge
    CHECK(!nearring::spanInsideOurs(960.0f, 0.0f, 100.0f, 1000.0f, 1000.0f));     // by the east edge: on the seam
    // Payon (150 x 180 cells): R-B5URTU's next span past its south edge kept as before; the field's spans inside it not
    CHECK(!nearring::spanInsideOurs(-140.0f, -940.0f, 100.0f, 750.0f, 900.0f));
    CHECK(nearring::spanInsideOurs(-140.0f, -690.0f, 100.0f, 750.0f, 900.0f));
    CHECK(!nearring::spanInsideOurs(0.0f, 0.0f, 0.0f, 750.0f, 900.0f));  // no length: none
}

// 3.0.27-beta.21 (.20 checked on TestHD: from gef_fild07 Geffen's wall still down to its battlements - with the town
// placed onto the field's copy (.19) each of the copy's walls stands on its twin, 0 off: «along» 0 >= 0.9 x 0 made it
// the next span of itself, 18 copies kept, the copy's hull 8 cells short of the edge, its floor lost and with it the
// field's gate pieces .20 keeps): a model over one of its file - less than half its length off - a copy
TEST(near_ring_a_copy_over_its_twin_no_next_span) {
    const std::vector<std::pair<float, float>> town = {{770.0f, 30.2f}, {770.0f, 70.0f}};
    CHECK(!nearring::seamGoesOn(770.0f, 30.0f, 0.0f, -1.0f, 40.0f, 10.0f, town));  // on its twin: a copy
    CHECK(!nearring::seamGoesOn(770.0f, 85.0f, 0.0f, -1.0f, 40.0f, 10.0f, town));  // 15 on: over it still
    CHECK(nearring::seamGoesOn(770.0f, 100.0f, 0.0f, -1.0f, 40.0f, 10.0f, town));  // 30 on: the next span
}

// 3.0.24-beta.89 (R-B5URTU's left: a dark fin in payon's river - pay_fild07's plateau at -92, its wall down to its
// open margin's 0, the outskirts at -95 past it): the ring's cells of nothing (not ours) given the outskirts' heights
// there - a wall to them ends at the land past the ring, not at the editor's 0
TEST(near_ring_nothing_at_the_outskirts_height) {
    nearring::Merged m;
    m.g = flat(4, 3, -92.0f, "grass.bmp", 200);  // a neighbour's plateau
    for (int x = 0; x < 4; ++x) {
        gnd::Cell& open = m.g.cells[size_t(2 * 4 + x)];  // its open margin: no top, the editor's 0
        open.top = -1;
        for (float& v : open.h) v = 0.0f;
        m.g.cells[size_t(1 * 4 + x)].front = 0;  // its wall to the margin
    }
    m.ox = 0, m.oy = 0, m.ourWidth = 1, m.ourHeight = 1;  // ours: the cell (0, 0) alone
    m.theirs.assign(12, 1);
    m.theirs[0] = 0;
    std::vector<float> corners(size_t(5 * 4), -95.0f);  // the outskirts' heights at the merged grid's corners
    gnd::Ground ring = nearring::ringOnly(m);
    nearring::nothingAtLand(ring, m, corners);
    for (int x = 0; x < 4; ++x)
        for (const float v : ring.cells[size_t(2 * 4 + x)].h) CHECK(std::fabs(v + 95.0f) < 1e-4f);
    CHECK(std::fabs(ring.cells[0].h[0] + 92.0f) < 1e-4f);  // ours (no top in the ring) as it is
    CHECK(std::fabs(ring.cells[size_t(1 * 4 + 1)].h[0] + 92.0f) < 1e-4f);  // a cell with ground as it is
}

// 3.0.24-beta.97 (the desktop check 30.11 on .97: a dark fence along alberta's east edge over the sea - the walls
// closeSteps made from alb2trea's border up to alberta's open cells at the editor's 0, 43 over the water): our cells
// with no top (the land past the ring takes them) at the outskirts' heights too; ours with ground as they are
TEST(near_ring_our_open_cells_at_the_outskirts_height) {
    nearring::Merged m;
    m.g = flat(3, 1, 50.0f, "sea.bmp", 200);  // ours: (0, 0) ground at 50, (1, 0) open at the editor's 0
    gnd::Cell& open = m.g.cells[1];
    open.top = -1;
    for (float& v : open.h) v = 0.0f;
    m.ox = 0, m.oy = 0, m.ourWidth = 2, m.ourHeight = 1;
    m.theirs.assign(3, 0);
    m.theirs[2] = 1;  // (2, 0): a neighbour's
    std::vector<float> corners(size_t(4 * 2), 49.0f);
    gnd::Ground ring = nearring::ringOnly(m);
    nearring::nothingAtLand(ring, m, corners);
    for (const float v : ring.cells[1].h) CHECK(std::fabs(v - 49.0f) < 1e-4f);  // the land's
    CHECK(std::fabs(ring.cells[0].h[0] - 50.0f) < 1e-4f);  // ours with ground: the game draws it there
}

// 3.0.27-beta.27 (TestHD 17.12 on .26: thin dark lines along the neighbours' water under the far bend, gone with
// [view3d] world_bend 0): its rectangles kWaterRun cells a side at most, within blocks at its multiples in our cells
// (the sea's frame's cuts there too) - the bend's slit by a long edge (k L^2 / 4) a sixteenth of a frame's tile's at
// most, none where the corners meet; all of it covered once, as before
TEST(near_ring_water_rectangles_no_longer_than_a_run) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    gnd::Ground east = flat(40, 40, 10.0f, "grass.bmp", 200);  // all of it under its water at 0 (up is -y)
    for (int j = 5; j < 12; ++j)
        for (int i = 21; i < 26; ++i)
            for (float& v : east.cells[size_t(j) * 40 + size_t(i)].h) v = -40.0f;  // an island
    const nearring::Piece p{&east, 60.0f, 0.0f, 0.0f};  // its first cell at our east edge
    const terrain::Mesh w = nearring::waterOf(ours, p, 0.0f, 0.0f);
    CHECK(!w.vertices.empty());
    double area = 0.0;
    int longSides = 0, acrossBlocks = 0;
    for (const terrain::Batch& b : w.batches)
        for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
            const terrain::Vertex* v[3] = {&w.vertices[b.firstVertex + w.indices[i]],
                                           &w.vertices[b.firstVertex + w.indices[i + 1]],
                                           &w.vertices[b.firstVertex + w.indices[i + 2]]};
            const double cross = double(v[1]->pos[0] - v[0]->pos[0]) * double(v[2]->pos[2] - v[0]->pos[2]) -
                                 double(v[1]->pos[2] - v[0]->pos[2]) * double(v[2]->pos[0] - v[0]->pos[0]);
            area += std::fabs(cross) * 0.5 / 100.0;  // cells of 10 x 10
            float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
            for (int k = 0; k < 3; ++k) {  // in our cells (ours 20 x 20, its middle at 0)
                const float cx = v[k]->pos[0] / 10.0f + 10.0f, cy = v[k]->pos[2] / 10.0f + 10.0f;
                lo[0] = std::min(lo[0], cx), hi[0] = std::max(hi[0], cx);
                lo[1] = std::min(lo[1], cy), hi[1] = std::max(hi[1], cy);
            }
            for (int a = 0; a < 2; ++a) {
                if (hi[a] - lo[a] > float(nearring::kWaterRun) + 1e-3f) ++longSides;
                const float block = std::floor((lo[a] + 1e-3f) / float(nearring::kWaterRun));
                if (hi[a] > (block + 1.0f) * float(nearring::kWaterRun) + 1e-3f) ++acrossBlocks;
            }
        }
    CHECK_EQ(longSides, 0);     // no side longer than a run
    CHECK_EQ(acrossBlocks, 0);  // none across a block's line: the corners of two side by side at the same places
    CHECK(std::fabs(area - (40.0 * 40.0 - 5.0 * 7.0)) < 1e-3);  // all its wet cells, once
}

// 3.0.24-beta.94 (the census of 30.11: the neighbours' wet cells over ours or another's - gef_fild07 358 and 5500,
// geffen 13507 - their water drawn twice there, a band of doubled water by the seams): the merged grid knows each
// cell's owner (ours -1, the pieces by their order, -2 none), a neighbour's water on its own cells alone
TEST(near_ring_water_on_its_own_cells_alone) {
    const gnd::Ground ours = flat(4, 4, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(4, 4, 30.0f, "sand.bmp", 200), b = flat(4, 4, 30.0f, "sand.bmp", 200);
    // a east of ours, b over a's east half (two of its columns)
    const std::vector<nearring::Piece> pieces = {{&a, 8.0f, 0.0f, 0.0f}, {&b, 12.0f, 0.0f, 0.0f}};
    const nearring::Merged m = nearring::merge(ours, pieces);
    CHECK_EQ(m.owner.size(), m.g.cells.size());
    CHECK_EQ(m.owner[size_t(1 * m.g.width + m.ox + 1)], int16_t(-1));  // ours
    const nearring::Merged::Rect& rb = m.rects[1];
    CHECK_EQ(m.owner[size_t(rb.y0 * m.g.width + rb.x0)], int16_t(0));      // b's first column: a's before it
    CHECK_EQ(m.owner[size_t(rb.y0 * m.g.width + rb.x0 + 3)], int16_t(1));  // past a: b's
    const auto mine = [&](int x, int y) {
        return m.owner[size_t((rb.y0 + y) * m.g.width + rb.x0 + x)] == int16_t(1);
    };
    const terrain::Mesh all = nearring::waterOf(ours, pieces[1], 10.0f, 0.0f);
    const terrain::Mesh own = nearring::waterOf(ours, pieces[1], 10.0f, 0.0f, mine);
    float leastAll = 1e9f, leastOwn = 1e9f;
    for (const terrain::Vertex& v : all.vertices) leastAll = std::min(leastAll, v.pos[0]);
    for (const terrain::Vertex& v : own.vertices) leastOwn = std::min(leastOwn, v.pos[0]);
    CHECK(!own.vertices.empty() && leastOwn > leastAll + 15.0f);  // its first two columns, a's, left out
}

// 3.0.24-beta.96 (the desktop check 30.11: light strips along alb2trea's edges - its open border filled as a sea floor
// at 63 by its bed at 107.7, no wall between: a gap 45 high one sees the sky through, under the water): a step along a
// shared edge with no wall gets one (the drawn cell's own picture), towards a neighbour with no top as well
TEST(near_ring_steps_with_no_wall_closed) {
    gnd::Ground g;
    g.width = 3, g.height = 2, g.zoom = 10.0f;
    gnd::Cell flat;
    flat.top = 0;
    flat.front = flat.right = -1;
    for (float& v : flat.h) v = 0.0f;
    g.cells.assign(6, flat);
    gnd::Cell& deep = g.cells[1];  // (1, 0): 40 under its west neighbour (up along -y)
    for (float& v : deep.h) v = 40.0f;
    deep.top = 3;
    g.cells[2].top = -1;  // (2, 0): no top (the nothing past the ring), at 0
    g.cells[3].right = 7;  // (0, 1) - (1, 1): a wall there already, the same heights
    const size_t made = nearring::closeSteps(g, 0.5f);
    CHECK_EQ(g.cells[0].right, int32_t(0));  // (0, 0) - (1, 0): the step closed with (0, 0)'s own
    CHECK_EQ(g.cells[1].right, int32_t(3));  // (1, 0) - (2, 0): towards the nothing, (1, 0)'s own
    CHECK_EQ(g.cells[1].front, int32_t(3));  // (1, 0) - (1, 1): 40 over
    CHECK_EQ(g.cells[0].front, int32_t(-1));  // (0, 0) - (0, 1): level
    CHECK_EQ(g.cells[3].right, int32_t(7));   // kept
    CHECK_EQ(g.cells[2].front, int32_t(-1));  // (2, 0) - (2, 1): no top above, (2, 1) level with it
    CHECK_EQ(made, size_t(3));
}

// 3.0.27-beta.44 (pay_fild01's river by its bridge, TestHD 22.12: a thin dark line over the water, two cells inside
// Payon - its healed frame 0.3 over its own bed beside it, a step too small for a wall: the census 69 thousand edges
// 0.1-0.5 apart on 74 rings): the ring's own measure closes a few tenths too; two heights all but equal left
TEST(near_ring_steps_of_a_few_tenths_closed) {
    gnd::Ground g;
    g.width = 3, g.height = 1, g.zoom = 10.0f;
    gnd::Cell bed;
    bed.top = 0;
    bed.front = bed.right = -1;
    for (float& v : bed.h) v = 0.0f;
    g.cells.assign(3, bed);
    for (float& v : g.cells[1].h) v = 0.3f;
    for (float& v : g.cells[2].h) v = 0.31f;
    CHECK_EQ(nearring::closeSteps(g, nearring::kStepLeast), size_t(1));
    CHECK_EQ(g.cells[0].right, int32_t(0));
    CHECK_EQ(g.cells[1].right, int32_t(-1));
}

// 3.0.27-beta.42 (R-B5FYPU: Payon placed by its bridge, its bank not stitched to pay_fild01's river - a cliff 15-75
// high along the seam over the field's healed river bed): a wall beside a cell `prefer`s (the held piece's) of its
// picture
TEST(near_ring_steps_closed_with_the_preferred_picture) {
    gnd::Ground g;
    g.width = 2, g.height = 2, g.zoom = 10.0f;
    gnd::Cell bed;
    bed.top = 1;
    bed.front = bed.right = -1;
    for (float& v : bed.h) v = 17.0f;  // a river's bed (ours healed)
    g.cells.assign(4, bed);
    gnd::Cell& bank = g.cells[2];  // (0, 1): the town's bank 50 over it
    for (float& v : bank.h) v = -33.0f;
    bank.top = 5;
    std::vector<uint8_t> prefer(4, 0);
    prefer[2] = 1;
    gnd::Ground plain = g;
    CHECK_EQ(nearring::closeSteps(g, 0.5f, &prefer), size_t(2));
    CHECK_EQ(g.cells[0].front, int32_t(5));  // (0, 0) - (0, 1): the bank's own picture
    CHECK_EQ(g.cells[2].right, int32_t(5));  // (0, 1) - (1, 1): the bank's again
    CHECK_EQ(nearring::closeSteps(plain, 0.5f), size_t(2));
    CHECK_EQ(plain.cells[0].front, int32_t(1));  // none preferred: the near one's as before
    CHECK_EQ(plain.cells[2].right, int32_t(5));
}

// 3.0.24-beta.99 (the desktop check 30.11: a dashed dark line along payon's river seam - the game's water waves at
// its edge, the neighbour's flat beside it, a slit opening where the wave dips): a neighbour's water cells touching
// our map one quad each - a corner at every cell's on the seam, for the renderer to wave them as the game's
TEST(near_ring_water_by_our_edge_a_quad_a_cell) {
    const gnd::Ground ours = flat(4, 4, 0.0f, "grass.bmp", 200);
    const gnd::Ground wet = flat(4, 4, 30.0f, "sand.bmp", 200);  // all of it under its water at 10
    const nearring::Piece east{&wet, 8.0f, 0.0f, 0.0f};  // right by ours, east of it (8 of the game's cells)
    const terrain::Mesh water = nearring::waterOf(ours, east, 10.0f, 0.0f);
    float least = 1e9f;
    for (const terrain::Vertex& v : water.vertices) least = std::min(least, v.pos[0]);
    size_t onSeam = 0;
    for (const terrain::Vertex& v : water.vertices) onSeam += std::fabs(v.pos[0] - least) < 1e-3f ? 1 : 0;
    CHECK(onSeam >= 8);  // its west column's four cells: two corners each on the seam (merged: two in all)
    CHECK(std::fabs(least - 20.0f) < 1e-3f);  // the seam at our east edge (x 20 by our middle)
}

// 3.0.24-beta.100 (the desktop check 30.11: a dark line along hugel's sea edges - its edge filler healed down to the
// sea's bed, under the water's level, but dry in the file: neither the game's water nor ours over it; census: hugel 237
// such lids): water over our healed lids that lie under our water's level where the cell had none
TEST(near_ring_water_over_our_healed_lids) {
    const gnd::Ground full = flat(3, 1, 0.0f, "sea.bmp", 200);  // the file: all at 0, dry over the water at 10
    gnd::Ground healed = full;
    for (float& v : healed.cells[1].h) v = 20.0f;   // healed down to the bed: under the water
    for (float& v : healed.cells[2].h) v = -5.0f;   // healed over it: dry
    gnd::Ground wetFile = full;
    for (float& v : wetFile.cells[0].h) v = 20.0f;  // a cell wet in the file: the game's own water there
    const std::vector<uint8_t> band = {1, 1, 1};
    const terrain::Mesh water = nearring::bandWaterOf(full, healed, band, 10.0f, 0.0f);
    CHECK_EQ(water.vertices.size(), size_t(4));  // the cell 1 alone
    float x0 = 1e9f;
    for (const terrain::Vertex& v : water.vertices) {
        x0 = std::min(x0, v.pos[0]);
        CHECK(std::fabs(v.pos[1] - 10.0f) < 1e-4f);  // at the water's level
    }
    CHECK(std::fabs(x0 - -5.0f) < 1e-3f);  // its west side (the map's middle at 0: x from -15 to 15)
    gnd::Ground healedWet = wetFile;
    for (float& v : healedWet.cells[0].h) v = 20.0f;
    CHECK(nearring::bandWaterOf(wetFile, healedWet, {1, 0, 0}, 10.0f, 0.0f).vertices.empty());  // the game's water
}

// 3.0.24-beta.103 (the owner's frame 30.11, payon's south bridge: its two halves overlapping, the neighbour's lower -
// pay_fild01's copy kept going on from ours (.85) placed by pay_fild01's lift and its border's ease): a copy kept at
// the height of the nearest of ours it goes on from
TEST(near_ring_a_seam_copy_at_our_height) {
    const std::vector<std::pair<float, float>> places = {{0.0f, 0.0f}, {100.0f, 0.0f}};
    const std::vector<float> heights = {5.0f, 7.0f};
    CHECK(std::fabs(nearring::seamCopyHeight(110.0f, 0.0f, places, heights, -30.0f) - 7.0f) < 1e-4f);
    CHECK(std::fabs(nearring::seamCopyHeight(-20.0f, 3.0f, places, heights, -30.0f) - 5.0f) < 1e-4f);
    CHECK(std::fabs(nearring::seamCopyHeight(0.0f, 0.0f, {}, {}, -30.0f) - -30.0f) < 1e-4f);  // none: its own
}

TEST(near_ring_merge_hands_our_healed_cells_over) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground east = flat(20, 20, 0.0f, "grass.bmp", 200);
    std::vector<uint8_t> healed(400, 0);
    for (int j = 0; j < 20; ++j) healed[size_t(j) * 20 + 19] = 1;  // our east column
    const nearring::Merged m = nearring::merge(ours, {{&east, 40.0f, 0.0f, 0.0f}}, &healed);
    CHECK(m.theirs[size_t(5) * 40 + 19] && m.healed[size_t(5) * 40 + 19]);
    CHECK(!m.theirs[size_t(5) * 40 + 18] && !m.healed[size_t(5) * 40 + 25] && m.theirs[size_t(5) * 40 + 25]);
    CHECK(m.covers(19, 5) && !m.covers(18, 5) && m.covers(25, 5));
    const gnd::Ground ring = nearring::ringOnly(m);
    CHECK(ring.cells[size_t(5) * 40 + 19].top >= 0 && ring.cells[size_t(5) * 40 + 18].top < 0);
}

TEST(near_ring_stitch_from_our_healed_edge) {
    gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    std::vector<uint8_t> healed(400, 0);
    for (int j = 0; j < 20; ++j) {
        healed[size_t(j) * 20 + 19] = 1;
        for (float& v : ours.cells[size_t(j) * 20 + 19].h) v = -10.0f;  // the lid over our filler
    }
    const gnd::Ground east = flat(20, 20, -40.0f, "grass.bmp", 200);
    nearring::Merged m = nearring::merge(ours, {{&east, 40.0f, 0.0f, 0.0f}}, &healed);
    nearring::stitch(m, 8);
    CHECK(std::fabs(at(m, 19, 5).h[1] + 10.0f) < 1e-4f);  // the lid as it was: ours
    CHECK(std::fabs(at(m, 20, 5).h[0] + 10.0f) < 1e-4f);  // the neighbour's seam corner at the lid's
    CHECK(std::fabs(at(m, 28, 5).h[0] + 40.0f) < 1e-4f);  // 8 cells off: its own
}

// 3.0.24-beta.62: the neighbours' water in the ring - a sea's map (a quarter of its edge under its water, as the
// outskirts' sea) given a sea floor under its open cells; its water laid as the game lays it, where the sheet puts it
TEST(near_ring_sea_map_by_its_edge) {
    gnd::Ground g = flat(10, 10, 0.0f, "sand.bmp", 200);
    CHECK(nearring::seaMap(g, -10.0f));  // all of it 10 under the water (up is -y)
    CHECK(!nearring::seaMap(g, 10.0f));
    for (int j = 1; j < 9; ++j)
        for (int i = 1; i < 9; ++i)
            for (float& v : g.cells[size_t(j) * 10 + size_t(i)].h) v = -40.0f;  // an island: its edge alone wet
    CHECK(nearring::seaMap(g, -10.0f));
}

// 3.0.27-beta.53 (F109): no sea's by its makers' frame alone - BLACK.BMP a few units under a map's water along its
// edges, high dry ground behind (ve_fild06, mjolnir_12, ma_fild01: half of the edge, a sea laid past them)
TEST(near_ring_no_sea_map_by_the_makers_frame) {
    gnd::Ground g = flat(20, 20, -245.0f, "sand.bmp", 200);
    g.textures.push_back("BLACK.BMP");
    gnd::Surface black = g.surfaces[0];
    black.texture = 1;
    g.surfaces.push_back(black);
    outskirts::Options o;
    o.water = true, o.waterLevel = 55.0f;
    CHECK(!nearring::seaMap(g, o));
    const auto lay = [&](int32_t top) {  // the last row and the last column
        for (int k = 0; k < 20; ++k)
            for (const int at : {19 * 20 + k, k * 20 + 19}) {
                g.cells[size_t(at)].top = top;
                for (float& v : g.cells[size_t(at)].h) v = 61.0f;
            }
    };
    lay(1);
    CHECK(nearring::seaMap(g, 55.0f));  // by the edge as it is
    CHECK(!nearring::seaMap(g, o));
    lay(0);  // the same row a real shore, in the ground's picture
    CHECK(nearring::seaMap(g, o));
    o.water = false;
    CHECK(!nearring::seaMap(g, o));
}

TEST(near_ring_water_of_a_neighbour) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    gnd::Ground east = flat(20, 20, -40.0f, "grass.bmp", 200);
    for (int j = 0; j < 20; ++j)
        for (float& v : east.cells[size_t(j) * 20 + 3].h) v = 10.0f;  // a stream under its water at 0
    const nearring::Piece p{&east, 40.0f, 0.0f, -6.0f};
    const terrain::Mesh w = nearring::waterOf(ours, p, 0.0f, 0.0f);
    // flat, its cells joined into rectangles a chunk (the processor places each triangle every picture): fewer than
    // a quad a cell, all of the stream's 20 cells covered once
    CHECK(!w.vertices.empty() && w.vertices.size() < size_t(20 * 4));
    float ox = 0, oz = 0;
    nearring::offsetOf(ours, p, ox, oz);
    double area = 0.0;
    for (const terrain::Batch& b : w.batches)
        for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
            const terrain::Vertex& a = w.vertices[b.firstVertex + w.indices[i]];
            const terrain::Vertex& c = w.vertices[b.firstVertex + w.indices[i + 1]];
            const terrain::Vertex& d = w.vertices[b.firstVertex + w.indices[i + 2]];
            const double cross = double(c.pos[0] - a.pos[0]) * double(d.pos[2] - a.pos[2]) -
                                 double(c.pos[2] - a.pos[2]) * double(d.pos[0] - a.pos[0]);
            area += std::fabs(cross) * 0.5 / 100.0;  // cells of 10 x 10
        }
    CHECK(std::fabs(area - 20.0) < 1e-3);
    for (const terrain::Vertex& v : w.vertices) {
        CHECK(std::fabs(v.pos[1] + 6.0f) < 1e-4f);  // its level, lifted
        const float cell = (v.pos[0] - ox) / 10.0f + 10.0f;  // in its own cells
        CHECK(cell >= 3.0f - 1e-3f && cell <= 4.0f + 1e-3f);
        // a picture every four cells, as the game's (wrapped); 3.0.27-beta.43: of ours - it goes on from our water's
        CHECK(std::fabs(v.uv[0] - (v.pos[0] / 10.0f + 10.0f) * 0.25f) < 1e-4f);
    }
    for (const terrain::Chunk& c : w.chunks) CHECK(c.lo[0] >= 100.0f);  // east of ours (x 100 our edge)
}

// 3.0.27-beta.58 (ein_fild07's south east: a square hill of land in the open sea, in the gap between two seas' maps,
// by our land's corner that lies behind both of them): a land's map keeps no land by a corner other maps hide where
// all that shows round the gap is their water
TEST(near_ring_no_land_kept_by_a_hidden_corner) {
    const std::vector<nearring::Box> maps = {
        {{0, 0, 200, 200}, false}, {{176, -2, 376, 198}, true}, {{-2, -164, 198, 36}, true}};
    const auto all = [](int, int) { return true; };
    std::vector<nearring::Box> wet = maps;
    nearring::hideCorners(wet, all);
    CHECK(nearring::holeSea(wet, 206, -8) > 0.99f && nearring::holeSea(wet, 212, -12) > 0.99f);
    CHECK(nearring::holeSea(wet, 199, -12) > 0.99f && nearring::holeSea(wet, 198, -24) > 0.99f);  // the gap's west end
    CHECK(nearring::holeSea(wet, -10, 210) < 0.01f);  // its corners seen: the land's as before
    // dry land by the gap (prt_monk's north, a sea's map's own hills there): the land goes on into it as before
    std::vector<nearring::Box> dry = maps;
    nearring::hideCorners(dry, [](int x, int) { return x < 210; });
    CHECK(nearring::holeSea(dry, 206, -8) < 0.01f);
    // open along one of its two sides: seen
    std::vector<nearring::Box> one = {{{0, 0, 200, 200}, false}, {{200, 0, 400, 200}, true}};
    nearring::hideCorners(one, all);
    CHECK(nearring::holeSea(one, 204, -4) < 0.01f);
    // the map before it a land's itself: that keeps it
    std::vector<nearring::Box> lands = maps;
    lands[1].sea = false;
    nearring::hideCorners(lands, all);
    CHECK(nearring::holeSea(lands, 206, -8) < 0.01f);
}

// 3.0.24-beta.69 (Q3; the owner 29.11 01:20: «да, делай так как предлагаешь» - «если дыра листа рядом с морской картой,
// рисовать там море, а не землю»; the full check 29.11: south of Alberta a raised flat green slab over the sea): a hole
// of the sheet (no map on it) is sea where its nearest map is a sea's and no land's map lies within kLandKeep cells;
// eased between - no sea at all with no sea's map about
TEST(near_ring_holes_by_a_sea_map_are_sea) {
    using nearring::Box;
    // Alberta-like: ours a sea's map 0..280, a land map west of it (-200..-8) and a sea map east (280..420), all 0..280
    const std::vector<Box> maps = {{{0, 0, 280, 280}, true}, {{-200, 0, -8, 280}, false}, {{280, 0, 420, 280}, true}};
    CHECK(nearring::holeSea(maps, 140, -60) > 0.99f);   // south of ours, far from the land map: sea
    CHECK(nearring::holeSea(maps, 350, -60) > 0.99f);   // south of the sea neighbour: sea
    CHECK(nearring::holeSea(maps, -4, 140) < 0.01f);    // the thin gap between ours and the land map: no channel
    CHECK(nearring::holeSea(maps, -100, -60) < 0.01f);  // south of the land map: land
    const float between = nearring::holeSea(maps, -2, -40);  // the land map's corner: land at least half
    CHECK(between < 0.5f);
    const std::vector<Box> fields = {{{0, 0, 280, 280}, false}, {{280, 0, 560, 280}, false}};
    CHECK(nearring::holeSea(fields, 140, -60) < 0.01f);  // no sea's map about: the land as before
}

// 3.0.24-beta.72 (the census of 176 maps after .71: 19211 neighbours' models left out by the seams, 10544 of them the
// fields' own trees, 2288 Juno's rocks between its fields): a copy of ours by the seam left out only between a town and
// a field (the field's backdrop of the town's walls), never of the game's common folders (trees and flowers, outdoor
// and indoor props) - two fields keep all of theirs
TEST(near_ring_seam_copies_only_a_towns_structures) {
    const std::string wall = "\xC7\xC1\xB7\xD0\xC5\xD7\xB6\xF3\\\xBC\xBA_\xBC\xBA\xBA\xAE.rsm";  // 프론테라\성_성벽
    const std::string tree = "\xB3\xAA\xB9\xAB\xC0\xE2\xC3\xCA\xB2\xC9\\\xB3\xAA\xB9\xAB" "01.rsm";  // 나무잡초꽃\나무01
    const std::string bench = "\xBF\xDC\xBA\xCE\xBC\xD2\xC7\xB0\\bench01.rsm";  // 외부소품
    const std::string rock = "\xC0\xAF\xB3\xEB\\rock01.rsm";  // 유노\ (Juno's own)
    CHECK(nearring::seamCopy("prontera", "prt_fild05", wall));     // the field's backdrop of the town's wall
    CHECK(nearring::seamCopy("prt_fild05", "prontera", wall));     // from the field: the town's beside our copy
    CHECK(!nearring::seamCopy("prontera", "prt_fild05", tree));    // the field's trees stay
    CHECK(!nearring::seamCopy("prontera", "prt_fild05", bench));   // common props stay
    CHECK(!nearring::seamCopy("yuno_fild01", "yuno_fild02", rock));  // two fields: theirs stays
    CHECK(!nearring::seamCopy("mjolnir_01", "gef_fild04", rock));    // 3.0.27-beta.54: a mountain's a field
    // 3.0.27-beta.43 (the census: pay_fild01's pines by Payon, hu_fild03's and hu_fild06's trees and reefs by Hugel -
    // 63 of the fields' own hidden as a copy of the town): the trees and reefs in the towns' own folders
    const std::string pine = "\xC6\xE4\xC0\xCC\xBF\xE6\\\xBC\xD2\xB3\xAA\xB9\xAB.rsm";                  // 페이욘\소나무
    const std::string fence = "\xC6\xE4\xC0\xCC\xBF\xE6\\\xB3\xAA\xB9\xAB\xBF\xEF\xC5\xB8\xB8\xAE.rsm";  // 페이욘\나무울타리
    const std::string birch = "\xB8\xAE\xC8\xF7\xC5\xB8\xB8\xA3\xC1\xA8\\\xB3\xAA\xB9\xAB" "02.RSM";  // 리히타르젠\나무02
    const std::string reef = "\xB5\xEE\xB4\xEB\xBC\xB6\\\xBE\xCF\xC3\xCA.rsm";                        // 등대섬\암초
    CHECK(!nearring::seamCopy("payon", "pay_fild01", pine));
    CHECK(!nearring::seamCopy("hugel", "hu_fild06", birch));
    CHECK(!nearring::seamCopy("hugel", "hu_fild06", reef));
    CHECK(nearring::seamCopy("payon", "pay_fild01", fence));  // a wooden fence is built, no tree
}

// 3.0.27-beta.43 (TestHD 22.12: in Payon's ring pay_fild01's own gate gone from the bridge's south end - Payon has
// three of its file, the nearest 959 off; the census: from Payon 100 of pay_gld's buildings and fences gone too, ours
// of their files 394-1668 off): a neighbour's model of a file of ours is a copy where one of ours stands at its place,
// or where its painted copy of our wall stands by it (a gate in that wall goes with the wall)
TEST(near_ring_a_copy_stands_for_one_of_ours) {
    const std::vector<std::pair<float, float>> gates = {{1000.0f, 0.0f}, {0.0f, 500.0f}};
    CHECK(nearring::copyOfOurs(1022.0f, 14.0f, gates, {}));    // moc_ruins' wall 14-22 off Morocc's own
    CHECK(!nearring::copyOfOurs(1000.0f, 60.0f, gates, {}));   // 60 off: its own
    CHECK(!nearring::copyOfOurs(41.0f, -959.0f, gates, {}));   // pay_fild01's gate
    const std::vector<std::pair<float, float>> wall = {{40.0f, -1040.0f}, {400.0f, -1040.0f}};
    CHECK(nearring::copyOfOurs(41.0f, -959.0f, gates, wall));   // prt_fild06's gate in the painted wall, 81 by it
    CHECK(!nearring::copyOfOurs(220.0f, -1040.0f, gates, wall));  // 180 from either piece: its own
    CHECK(!nearring::copyOfOurs(0.0f, 0.0f, {}, {}));
}

// 3.0.24-beta.159 (R-SC9HX6 «два Геффена»: from gef_fild07 in 3D its own copy of Geffen's walls and houses by its
// east edge stood 120-350 in front of the real town the near ring draws past the seam): a field's backdrop of the town
// beside it - its models of the town's own files within kBackdropReach of the town's ground whose twin the town has
// by the seam - left out; a bridge's span (a deck, or going on from the town's end to end) and the rest stay
TEST(near_ring_a_fields_backdrop_of_the_town) {
    const std::string wall = "\xB0\xD4\xC6\xE4\xB4\xCF\xBE\xC6\\\xBC\xBA\xBA\xAE" "01.rsm";  // 게페니아\성벽01
    const std::string span = "\xB0\xD4\xC6\xE4\xB4\xCF\xBE\xC6\\\xB4\xD9\xB8\xAE.rsm";        // 게페니아\다리
    const std::string house = "\xB0\xD4\xC6\xE4\xB4\xCF\xBE\xC6\\\xB9\xCE\xB0\xA1" "05.rsm";  // 게페니아\민가05
    const std::string gate = "\xB0\xD4\xC6\xE4\xB4\xCF\xBE\xC6\\\xB4\xEB\xB9\xAE.rsm";        // 게페니아\대문
    const std::string tree = "\xB3\xAA\xB9\xAB\xC0\xE2\xC3\xCA\xB2\xC9\\\xB3\xAA\xB9\xAB" "01.rsm";  // 나무잡초꽃\나무01
    // the field 1900 a side (its middle 0, 0); the town's ground east of its edge (950): x 950..2150, z -610..590 -
    // its own of those files (its gate 500 past the field's edge: no twin by the seam)
    const std::map<std::string, std::vector<std::pair<float, float>>> townAt = {
        {nearring::fileKey(wall), {{1070.0f, 110.0f}, {1070.0f, -130.0f}}},
        {nearring::fileKey(span), {{980.0f, 300.0f}}},
        {nearring::fileKey(gate), {{1450.0f, 0.0f}}},
        {nearring::fileKey(tree), {{1200.0f, 0.0f}}}};
    const auto model = [](const std::string& file, float x, float z, bool alongX, bool deck = false) {
        nearring::FieldModel m;
        m.file = file, m.x = x, m.z = z, m.length = 100.0f, m.width = 40.0f, m.deck = deck;
        m.axisX = alongX ? 1.0f : 0.0f, m.axisZ = alongX ? 0.0f : 1.0f;
        return m;
    };
    const std::vector<nearring::FieldModel> models = {
        model(wall, 720.0f, 0.0f, false),      // 0: 230 from the town - the copy of its wall
        model(wall, 935.0f, 50.0f, false),     // 1: by the edge, along it
        model(wall, 600.0f, 0.0f, false),      // 2: 350 off - the field's own
        model(tree, 900.0f, 0.0f, false),      // 3: the common trees - the field's
        model(house, 900.0f, 100.0f, false),   // 4: a file the town has none of
        model(span, 880.0f, -200.0f, false, true),  // 5: a deck - a character walks over the ground on it
        model(span, 880.0f, 300.0f, true),     // 6: the town's span goes on from it end to end - a bridge
        model(span, 780.0f, 300.0f, true),     // 7: and the next one on from that
        model(wall, 900.0f, 700.0f, false),    // 8: past the town's corner, 121 from it
        model(wall, 700.0f, 900.0f, false),    // 9: past the corner, 398 from it
        model(gate, 900.0f, -400.0f, false)};  // 10: the town's gate stands 500 in: the field's own gate
    const std::vector<size_t> left =
        nearring::backdropOf("gef_fild07", "geffen", models, 950.0f, 950.0f, townAt, 950.0f, -610.0f, 2150.0f, 590.0f);
    CHECK((left == std::vector<size_t>{0, 1, 8}));
    // only a field's of a town: two fields, a town's own, the other way round - none
    CHECK(nearring::backdropOf("gef_fild07", "gef_fild08", models, 950, 950, townAt, 950, -610, 2150, 590).empty());
    CHECK(nearring::backdropOf("geffen", "gef_fild07", models, 950, 950, townAt, 950, -610, 2150, 590).empty());
    CHECK(nearring::backdropOf("geffen", "prontera", models, 950, 950, townAt, 950, -610, 2150, 590).empty());
    // 3.0.27-beta.54: the maps of the Mjolnir mountains are fields too (mjolnir_12's copy of Aldebaran's gate)
    CHECK((nearring::backdropOf("mjolnir_12", "aldebaran", models, 950, 950, townAt, 950, -610, 2150, 590) == left));
    CHECK(nearring::backdropOf("gef_fild07", "mjolnir_01", models, 950, 950, townAt, 950, -610, 2150, 590).empty());
    CHECK(nearring::fileKey("A\\B.RSM") == "a\\b.rsm");
    CHECK(nearring::fromBox(900.0f, 700.0f, 950.0f, -610.0f, 2150.0f, 590.0f) > 120.0f);
    CHECK(nearring::fromBox(1000.0f, 0.0f, 950.0f, -610.0f, 2150.0f, 590.0f) == 0.0f);  // inside
}

// 3.0.24-beta.159: a .gat's cells over the ground by more than kDeck (up is -y) - a deck a character walks on (a
// bridge's, a pier's); the walk map's cells at the ground's height (a gate on the ground, a wall's foot) none
TEST(near_ring_decks_of_a_gat) {
    gnd::Ground g = flat(2, 1, 18.0f, "grass.bmp", 200);  // a river's bed at 18
    std::vector<uint8_t> gat(14 + 8 * 20, 0);
    std::memcpy(gat.data(), "GRAT", 4);
    gat[4] = 1, gat[5] = 2;
    const int32_t w = 4, h = 2;
    std::memcpy(&gat[6], &w, 4);
    std::memcpy(&gat[10], &h, 4);
    const auto cell = [&gat](int x, int y, float height, uint32_t type) {
        for (int k = 0; k < 4; ++k) std::memcpy(&gat[size_t(14 + (y * 4 + x) * 20 + 4 * k)], &height, 4);
        std::memcpy(&gat[size_t(14 + (y * 4 + x) * 20 + 16)], &type, 4);
    };
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 4; ++x) cell(x, y, 18.0f, 0);  // the ground's own height
    cell(0, 0, -40.0f, 0);  // the bridge's deck, walked on
    cell(1, 0, -40.0f, 1);  // its rail: not walked on, over the ground all the same
    cell(2, 0, 12.0f, 1);   // 6 over the ground: no deck
    const std::vector<uint8_t> decks = nearring::decksOf(gat, g);
    CHECK(decks.size() == 8);
    CHECK(decks.size() == 8 && decks[0] && decks[1] && !decks[2] && !decks[3] && !decks[4]);
    CHECK(nearring::decksOf(gat, flat(3, 1, 18.0f, "grass.bmp", 200)).empty());  // not the ground's twice
}

// 3.0.24-beta.73: a map's .gat by its ground's cells (two by two each) - 1 one a character walks on (a type other than
// 1 or 5); none when the .gat is not the ground's twice
TEST(near_ring_walk_of_a_gat) {
    std::vector<uint8_t> gat(14 + 8 * 20, 0);
    std::memcpy(gat.data(), "GRAT", 4);
    gat[4] = 1, gat[5] = 2;
    const int32_t w = 4, h = 2;
    std::memcpy(&gat[6], &w, 4);
    std::memcpy(&gat[10], &h, 4);
    const auto type = [&gat](int x, int y, uint32_t t) {
        std::memcpy(&gat[size_t(14 + (y * 4 + x) * 20 + 16)], &t, 4);
    };
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 4; ++x) type(x, y, x == 1 ? 5u : 1u);
    type(2, 0, 0);  // the east cell's south-west quarter walked on (3.0.24-beta.160: the last column and row the
                    // editors' zeros - read as the one before them)
    const std::vector<uint8_t> walk = nearring::walkOf(gat, 2, 1);
    CHECK(walk.size() == 2 && !walk[0] && walk[1]);
    CHECK(nearring::walkOf(gat, 3, 1).empty());  // not the ground's twice
}

// 3.0.24-beta.73 (R-RSEB5W «а можно чтото с этими стыками сделать между картами?»: izlude's north - Prontera's cliff
// and meadow at the editor's 0, 45 over its sea, its north way's landing on it - a long strip between two seas in the
// ring): a sea's map's land by its edge laid on its sea's bed where past that edge lies a map's water; the cells round
// the way walked on kept, its island in the middle kept, all kept where past the edge is land
TEST(near_ring_a_seas_backdrop_by_its_edge_laid_down) {
    gnd::Ground g = flat(30, 30, 60.0f, "sand.bmp", 200);  // the sea's bed, its water at 45 (up is -y)
    const auto raise = [&g](int x0, int x1, int y0, int y1) {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                for (float& v : g.cells[size_t(y) * 30 + size_t(x)].h) v = 0.0f;
    };
    raise(0, 29, 27, 29);   // the north band
    raise(13, 16, 13, 16);  // the island in the middle
    std::vector<uint8_t> walk(900, 0);
    walk[14 * 30 + 14] = 1;  // the island walked on
    walk[28 * 30 + 2] = 1;   // the way's landing on the band
    const gnd::Ground before = g;
    // water past the north and the east edges (the band's east end looks east)
    CHECK_EQ(nearring::sinkBackdrop(g, 45.0f, walk, [](int x, int y) { return y >= 30 || x >= 30; }), size_t(90 - 18));
    for (float v : g.cells[28 * 30 + 20].h) CHECK(std::fabs(v - 60.0f) < 1e-4f);  // on the sea's bed beside it (.39)
    CHECK(std::fabs(g.cells[28 * 30 + 4].h[0]) < 1e-4f);   // by the way's landing: kept
    CHECK(std::fabs(g.cells[15 * 30 + 15].h[0]) < 1e-4f);  // the island as it was
    gnd::Ground land = before;
    CHECK_EQ(nearring::sinkBackdrop(land, 45.0f, walk, [](int, int) { return false; }), size_t(0));  // land past it
}

// 3.0.27-beta.26 (alb2trea on .25: round tur_dun01 a square wall 43 over the open sea - its makers' frame, past it no
// map): past a sea's map's edge, in a map's box its own water there; in none - a hole of the sheet - the sea the
// outskirts lay there when they lay one; with the sheet's sea past it only the frame of a sea's map laid down (a
// filler's picture: the census's alberta - its hills 60-110 over its water by its edges - kept), with a map's water
// past it any land by its edge as before
TEST(near_ring_water_past_a_seas_edge_in_the_sheets_hole) {
    const std::vector<nearring::Box> maps{{{0, 0, 40, 40}, true}, {{40, 0, 70, 30}, true}};
    struct Ask {
        size_t k;
        int x, y;
    };
    std::vector<Ask> asked;
    const auto wetIn = [&asked](size_t k, int lx, int ly) {
        asked.push_back({k, lx, ly});
        return k == 1 && lx < 5;
    };
    CHECK_EQ(nearring::waterPast(maps, 42, 10, &maps, wetIn), int(nearring::kPastMapWater));  // the neighbour's own
    CHECK_EQ(nearring::waterPast(maps, 50, 10, &maps, wetIn), int(nearring::kPastLand));      // its land
    CHECK_EQ(asked.size(), size_t(2));
    CHECK(asked[0].k == 1 && asked[0].x == 2 && asked[0].y == 10);
    CHECK_EQ(nearring::waterPast(maps, 10, 10, &maps, [](size_t, int, int) { return false; }),
             int(nearring::kPastLand));                                                       // ours: our land
    CHECK_EQ(nearring::waterPast(maps, 76, 10, &maps, wetIn), int(nearring::kPastSheetSea));  // a hole by two seas
    CHECK_EQ(nearring::waterPast(maps, 76, 10, nullptr, wetIn), int(nearring::kPastLand));    // no sea in the holes
    CHECK_EQ(asked.size(), size_t(2));                                                        // a hole asks no map
    const std::vector<nearring::Box> byLand{{{0, 0, 40, 40}, false}, {{40, 0, 70, 30}, true}};
    CHECK_EQ(nearring::waterPast(byLand, -6, 10, &byLand, wetIn), int(nearring::kPastLand));  // by a land's map
    // a next map past the ring: its own water in its box; the holes' sea by ours and the neighbours' alone
    std::vector<nearring::Box> withNext = maps;
    withNext.push_back({{80, 0, 100, 20}, false});
    CHECK_EQ(nearring::waterPast(withNext, 85, 5, &maps, wetIn), int(nearring::kPastLand));
    CHECK(asked.back().k == 2 && asked.back().x == 5 && asked.back().y == 5);
    CHECK_EQ(nearring::waterPast(withNext, 76, 10, &maps, wetIn), int(nearring::kPastSheetSea));  // by it, a hole
    gnd::Ground g = flat(30, 30, 60.0f, "sand.bmp", 200);  // the sea's bed, its water at 45 (up is -y)
    g.textures.push_back("backside.bmp");
    gnd::Surface frame = g.surfaces[0];
    frame.texture = int16_t(g.textures.size() - 1);
    g.surfaces.push_back(frame);
    for (int y = 0; y < 30; ++y)
        for (int x = 0; x < 30; ++x)
            if (x == 0 || y == 0 || x == 29 || y == 29) {
                gnd::Cell& c = g.cells[size_t(y) * 30 + size_t(x)];
                for (float& v : c.h) v = 2.0f;                                     // 43 over its water
                if (!(y == 0 && x >= 10 && x < 20)) c.top = int32_t(g.surfaces.size() - 1);  // the frame
            }
    const gnd::Ground before = g;
    const std::vector<uint8_t> walk(900, 0);
    const std::vector<nearring::Box> seas{{{0, 0, 40, 40}, true}, {{100, 0, 130, 30}, true}};
    CHECK_EQ(nearring::sinkBackdrop(g, 45.0f, walk,
                                    [&seas](int x, int y) {
                                        return nearring::waterPast(seas, 100 + x, y, &seas,
                                                                   [](size_t, int, int) { return false; });
                                    }),
             size_t(106));
    for (float v : g.cells[0].h) CHECK(std::fabs(v - 60.0f) < 1e-4f);  // the frame laid down on the bed (.39)
    CHECK(std::fabs(g.cells[15].h[0] - 2.0f) < 1e-4f);              // the land's picture by it kept: the sea a guess
    CHECK(std::fabs(g.cells[15 * 30 + 15].h[0] - 60.0f) < 1e-4f);  // its bed as it was
    gnd::Ground byWater = before;  // a map's water past it: all its land by the edge
    CHECK_EQ(nearring::sinkBackdrop(byWater, 45.0f, walk, [](int, int) { return int(nearring::kPastMapWater); }),
             size_t(116));
}

// 3.0.27-beta.39 (F21, alb2trea's ring from above: light lines round tur_dun01 - its makers' frame, 2 cells round it,
// laid kSeaBed under its water: a ridge 45 over its bed 65 under, its filler picture through the sea): the cells laid
// down on the sea's bed beside them - their corners where they meet it, its picture; no bed: kSeaBed under as before
TEST(near_ring_a_seas_frame_laid_on_the_bed_beside_it) {
    gnd::Ground g = flat(30, 30, 110.0f, "sand.bmp", 200);  // the sea's bed 65 under its water at 45 (up is -y)
    g.textures.push_back("backside.bmp");
    gnd::Surface frame = g.surfaces[0];
    frame.texture = int16_t(g.textures.size() - 1);
    g.surfaces.push_back(frame);
    const int32_t framed = int32_t(g.surfaces.size() - 1);
    for (int y = 0; y < 30; ++y)
        for (int x = 0; x < 30; ++x) {
            gnd::Cell& c = g.cells[size_t(y) * 30 + size_t(x)];
            if (std::min({x, y, 29 - x, 29 - y}) < 2) {
                for (float& v : c.h) v = 2.0f;  // the frame 43 over its water
                c.top = framed;
            } else if (x < 6) {  // the bed down westwards to it: 110 at the corners' x 6, 130 at 2
                c.h[0] = c.h[2] = 110.0f + float(6 - x) * 5.0f;
                c.h[1] = c.h[3] = 110.0f + float(5 - x) * 5.0f;
            }
        }
    g.textures.push_back("black.bmp");  // the makers' black filler under the water by the frame: not the bed's picture
    gnd::Surface black = g.surfaces[0];
    black.texture = int16_t(g.textures.size() - 1);
    g.surfaces.push_back(black);
    g.cells[15 * 30 + 2].top = int32_t(g.surfaces.size() - 1);
    const gnd::Ground before = g;
    const std::vector<uint8_t> walk(900, 0);
    CHECK_EQ(nearring::sinkBackdrop(g, 45.0f, walk, [](int, int) { return int(nearring::kPastMapWater); }),
             size_t(900 - 26 * 26));
    CHECK_EQ(g.cells[15 * 30 + 1].top, 0);  // by the black filler: the bed's picture past it
    // the west band's inner corners on the bed's edge (130) - no step - and the band past them flat at it
    const gnd::Cell& inner = g.cells[15 * 30 + 1];
    CHECK(std::fabs(inner.h[1] - 130.0f) < 1e-3f && std::fabs(inner.h[3] - 130.0f) < 1e-3f);
    for (const float v : g.cells[15 * 30].h) CHECK(std::fabs(v - 130.0f) < 1e-3f);
    // the east band on the bed's 110 (not kSeaBed's 65 - the ridge), in the bed's picture (not the frame's)
    for (const float v : g.cells[15 * 30 + 29].h) CHECK(std::fabs(v - 110.0f) < 1e-3f);
    CHECK_EQ(g.cells[15 * 30 + 29].top, 0);
    CHECK_EQ(g.cells[15 * 30].top, 0);
    for (const float v : g.cells[0].h) CHECK(v > 45.0f + 1.0f);  // its corner under the water too
    CHECK(std::fabs(g.cells[15 * 30 + 3].h[0] - before.cells[15 * 30 + 3].h[0]) < 1e-6f);  // the bed as it was
    // no bed in the map (land all over): kSeaBed under its water as before
    gnd::Ground dry = flat(30, 30, 2.0f, "sand.bmp", 200);
    CHECK(nearring::sinkBackdrop(dry, 45.0f, walk, [](int, int) { return int(nearring::kPastMapWater); }) > 0);
    for (const float v : dry.cells[15 * 30].h) CHECK(std::fabs(v - (45.0f + nearring::kSeaBed)) < 1e-4f);
    CHECK_EQ(dry.cells[15 * 30].top, 0);
}

// 3.0.27-beta.59 (Geffen looking south, gef_fild00's corner by its lake: a pale square with straight edges in the water
// - the corner's hill laid on the nearest bed, its own bank's foot a unit under the water, the lake's 23; 40 % of the
// 28 508 cells so laid in the 180 rings less than 4 under): the bank of the land laid down goes with it - on the bed
// past it; the bank of what stays as it was
TEST(near_ring_a_backdrop_laid_with_its_bank) {
    gnd::Ground g = flat(40, 40, 33.0f, "bed.bmp", 200);  // a lake's bed 23 under its water at 10 (up is -y)
    g.textures.push_back("grass.bmp");
    gnd::Surface grass = g.surfaces[0];
    grass.texture = int16_t(g.textures.size() - 1);
    g.surfaces.push_back(grass);
    const int32_t green = int32_t(g.surfaces.size() - 1);
    const auto at = [](int off) {  // corners off the hill: it, its bank's foot, the bed
        return off <= 0 ? -50.0f : off == 1 ? 11.0f : off == 2 ? 14.0f : off == 3 ? 22.0f : 33.0f;
    };
    const auto lay = [&](int hx, int hy, bool east) {  // a hill in the corner by the west (east) edge, its bank round
        for (int y = 0; y < 40; ++y)
            for (int x = 0; x < 40; ++x) {
                gnd::Cell& c = g.cells[size_t(y) * 40 + size_t(x)];
                for (int k = 0; k < 4; ++k) {
                    const int cx = x + (k & 1), cy = y + (k >> 1);
                    const float v = at(std::max(east ? (40 - hx) - cx : cx - hx, cy - hy));
                    if (v < c.h[k]) c.h[k] = v, c.top = v < 10.0f || c.top == green ? green : 0;
                }
            }
    };
    lay(9, 9, false);  // the hill 9 cells from the west and the south
    std::vector<uint8_t> walk(1600, 0);
    const gnd::Ground before = g;
    std::vector<uint8_t> laid;  // those laid down, their bank too: what stood on them goes (ringstands::onLaid)
    CHECK(nearring::sinkBackdrop(g, 10.0f, walk, [](int, int) { return int(nearring::kPastMapWater); }, &laid) >= 100);
    CHECK_EQ(laid.size(), size_t(1600));
    CHECK(laid[5 * 40 + 5] == 1 && laid[5 * 40 + 10] == 1 && laid[5 * 40 + 20] == 0 && laid[30 * 40 + 5] == 0);
    for (int y = 0; y < 14; ++y)
        for (int x = 0; x < 14; ++x)
            for (const float v : g.cells[size_t(y) * 40 + size_t(x)].h) CHECK(std::fabs(v - 33.0f) < 1e-3f);
    CHECK_EQ(g.cells[5 * 40 + 5].top, 0);  // in the bed's picture
    // a hill walked on stays, its bank with it
    g = before;
    walk[3 * 40 + 3] = walk[8 * 40 + 8] = walk[3 * 40 + 8] = walk[8 * 40 + 3] = 1;
    CHECK_EQ(nearring::sinkBackdrop(g, 10.0f, walk, [](int, int) { return int(nearring::kPastMapWater); }, &laid),
             size_t(0));
    CHECK(laid.empty());
    CHECK_EQ(g.cells[5 * 40 + 11].h[0], 14.0f);
}

// 3.0.27-beta.60 (F146, gef_fild04 looking east: a grey wall 120 high straight up out of the lake, its picture stretched
// - gef_fild00's hill, the part of it by the edge laid on the bed, the rest kept; 4921 sides so on 66 of 180 rings): the
// land kept goes down to the bed over the land laid down by it, no higher than that stood, in that one's own picture as
// far as it stands out of the water; what stood there stays on it
TEST(near_ring_a_backdrop_laid_with_a_slope_by_the_land_kept) {
    gnd::Ground g = flat(40, 40, 60.0f, "bed.bmp", 200);  // the sea's bed, its water at 30 (up is -y)
    g.textures.push_back("grass.bmp"), g.textures.push_back("black.bmp");
    for (int16_t t = 1; t < 3; ++t) g.surfaces.push_back(g.surfaces[0]), g.surfaces.back().texture = t;
    for (int y = 10; y < 40; ++y)  // a hill 110 over the water, the north's 30 rows; in it by the edge a hollow
        for (int x = 0; x < 40; ++x) {
            gnd::Cell& c = g.cells[size_t(y) * 40 + size_t(x)];
            c.top = 1;
            for (int k = 0; k < 4; ++k) {
                const int cx = x + (k & 1), cy = y + (k >> 1);
                c.h[k] = cx > 21 && cx < 27 && cy > 28 ? 25.0f : -80.0f;
            }
        }
    const gnd::Ground before = g;
    std::vector<uint8_t> walk(1600, 0), laid;
    for (int x = 0; x < 40; ++x) walk[size_t(15) * 40 + size_t(x)] = 1;  // the hill walked on; the edges' water north
    const auto past = [](int, int y) { return int(y >= 40 ? nearring::kPastMapWater : nearring::kPastLand); };
    const auto at = [&g](int x, int y) -> const gnd::Cell& { return g.cells[size_t(y) * 40 + size_t(x)]; };
    CHECK(nearring::sinkBackdrop(g, 30.0f, walk, past, &laid) > 200);
    CHECK_EQ(at(18, 26).h[0], -80.0f);  // the land kept
    float steepest = 0.0f;
    size_t out = 0, under = 0, stays = 0;
    for (int y = 11; y < 40; ++y) {
        const gnd::Cell& c = at(18, y);
        for (int k = 0; k < 2 && y < 39; ++k)  // each two cells meet: no upright side
            CHECK(std::fabs(c.h[2 + k] - at(18, y + 1).h[k]) < 0.01f);
        steepest = std::max(steepest, c.h[2] - c.h[0]);
        CHECK(c.h[2] >= c.h[0]);  // down to the bed all the way
        if (y < 27) continue;
        const bool shows = std::min(c.h[0], c.h[2]) < 30.0f, drowned = c.h[0] + c.h[2] > 60.0f;
        CHECK_EQ(c.top, shows ? 1 : 0);
        // what stood there goes with it, but where it lies about as it did (alberta's houses 116 over their slope)
        const bool gone = 0.5f * (c.h[0] + c.h[2]) + 80.0f > nearring::kSlopeStays;
        CHECK_EQ(int(laid[size_t(y) * 40 + 18]), int(drowned || gone));
        out += shows, under += drowned, stays += !drowned && !gone;
        for (int k = 0; k < 4 && y > 35; ++k) CHECK(std::fabs(c.h[k] - 60.0f) < 0.01f);  // the water open by the edge
    }
    CHECK(steepest > 10.0f && steepest < 35.0f);
    CHECK(out >= 3 && under >= 5 && stays >= 1 && stays < out);
    for (int y = 29; y < 40; ++y)  // the hollow: never higher than the land stood
        for (int k = 0; k < 4; ++k) CHECK(at(24, y).h[k] >= 24.99f);
    // walked on nearer to the edge: on the bed kSlopeOff cells before it still
    walk[size_t(30) * 40 + 18] = 1;
    g = before;
    CHECK(nearring::sinkBackdrop(g, 30.0f, walk, past, &laid) > 200);
    CHECK_EQ(at(18, 33).h[2], -80.0f);
    CHECK(at(18, 35).h[0] > -60.0f && at(18, 35).h[2] < 40.0f);
    for (int k = 0; k < 4; ++k)
        CHECK(std::fabs(at(18, 38).h[k] - 60.0f) < 0.01f && std::fabs(at(18, 39).h[k] - 60.0f) < 0.01f);
    walk[size_t(30) * 40 + 18] = 0;
    // the makers' frame laid down: the slope in the land's picture, not in its black
    g = before;
    for (size_t i = size_t(27) * 40; i < 1600; ++i) g.cells[i].top = 2;
    CHECK(nearring::sinkBackdrop(g, 30.0f, walk, past, &laid) > 200);
    for (int y = 27; y < 40; ++y) CHECK_EQ(at(18, y).top, std::min(at(18, y).h[0], at(18, y).h[2]) < 30.0f ? 1 : 0);
    // a town's paving (prt_gld looking east: prt_fild06's way along Prontera's wall) ends by an upright quay as before
    for (const char* paving : {"\xC7\xCA\xB5\xE5\xB9\xD9\xB4\xDA\\prt_\xB5\xB5\xBD\xC3" "02.bmp",
                               "\xBE\xCB\xBA\xA3\xB8\xA3\xC5\xB8\xB8\xB6\xC0\xBB\xB9\xD9\xB4\xDA-1.bmp"}) {
        CHECK(nearring::pavingTexture(paving));
        g = before;
        g.textures[1] = paving;
        CHECK(nearring::sinkBackdrop(g, 30.0f, walk, past, &laid) > 200);
        CHECK_EQ(at(18, 26).h[2], -80.0f);
        for (int y = 27; y < 40; ++y) {
            for (int k = 0; k < 4; ++k) CHECK(std::fabs(at(18, y).h[k] - 60.0f) < 0.01f);
            CHECK(laid[size_t(y) * 40 + 18] == 1 && at(18, y).top == 0);
        }
    }
    CHECK(!nearring::pavingTexture("\xC7\xCA\xB5\xE5\xB9\xD9\xB4\xDA\\prt_01.bmp") && !nearring::pavingTexture(""));
}

// 3.0.24-beta.76 (R-3YAQNJ «на краю карти видно артефакти зшивки між картами, потрібно заповнити порожнини»): the cells
// with nothing between two maps' ground (a gap of their places, a map's open margin) filled across from the ground on
// both sides - the heights eased from one side's to the other's, the nearer side's surface; the ring draws them, the
// outskirts leave them; a wider gap left to the outskirts
// 3.0.24-beta.99 (the desktop check 30.11: a lime patch floating on payon's river at the three maps' corner - a gap's
// ground eased between the banks' edges stood 31 over the water laid across it; census: payon 9 such cells, izlude
// 10): a gap filled under water across keeps its ground under that water
TEST(near_ring_a_gaps_ground_under_its_water) {
    nearring::Merged m;
    m.g = flat(4, 8, 10.0f, "grass.bmp", 200);  // the banks' edges at 10 (up along -y)
    for (int y = 2; y < 6; ++y)
        for (int x = 0; x < 4; ++x) m.g.cells[size_t(y) * 4 + size_t(x)].top = -1;  // the gap
    m.theirs.assign(32, 0);
    m.healed.assign(32, 0);
    const auto waterAt = [](int, int y) { return y < 2 || y >= 6 ? 50.0f : std::nanf(""); };  // water 50 both sides
    CHECK_EQ(nearring::fillGaps(m, 8, {}, waterAt), size_t(16));
    nearring::stitch(m, nearring::kStitch);  // the seams' stitch after it as well
    for (int y = 2; y < 6; ++y)
        for (int x = 0; x < 4; ++x) {
            const size_t at = size_t(y) * 4 + size_t(x);
            for (int k = 0; k < 4; ++k) CHECK(m.g.cells[at].h[k] > m.gapWater[at * 4 + size_t(k)]);  // under it
        }
}

TEST(near_ring_gaps_between_maps_filled) {
    nearring::Merged m;
    m.g = flat(4, 12, 60.0f, "grass.bmp", 200);
    m.g.textures.push_back("sand.bmp");
    gnd::Surface sand = m.g.surfaces[0];
    sand.texture = 1;
    m.g.surfaces.push_back(sand);
    for (int y = 0; y < 12; ++y)
        for (int x = 0; x < 4; ++x) {
            gnd::Cell& c = m.g.cells[size_t(y) * 4 + size_t(x)];
            if (y >= 4 && y < 8) c.top = -1;  // the gap: nothing
            if (y >= 8) {
                c.top = 1;
                for (float& v : c.h) v = 100.0f;
            }
        }
    m.theirs.assign(48, 0);
    m.healed.assign(48, 0);
    nearring::Merged wide = m;
    CHECK_EQ(nearring::fillGaps(wide, 3), size_t(0));  // four rows: wider than three
    // 3.0.24-beta.87 (R-B5URTU's left: a dry strip between two waters over a gap filled): the water of both sides over
    // a gap's cells - eased between them as the heights are; none where one side is dry
    nearring::Merged wet = m;
    const auto waterAt = [](int, int y) { return y < 4 ? 50.0f : y >= 8 ? 70.0f : std::nanf(""); };
    nearring::fillGaps(wet, 8, {}, waterAt);
    CHECK_EQ(wet.gapWater.size(), size_t(48 * 4));
    const auto surf = [&](int x, int y, int k) { return wet.gapWater[(size_t(y) * 4 + size_t(x)) * 4 + size_t(k)]; };
    CHECK(std::fabs(surf(1, 4, 0) - 50.0f) < 1e-3f && std::fabs(surf(1, 7, 2) - 70.0f) < 1e-3f);
    CHECK(surf(1, 5, 0) > 50.0f && surf(1, 5, 0) < 70.0f);
    CHECK(std::isnan(surf(1, 2, 0)));  // not a gap's cell
    nearring::Merged half = m;
    nearring::fillGaps(half, 8, {}, [](int, int y) { return y < 4 ? 50.0f : std::nanf(""); });
    for (const float v : half.gapWater) CHECK(std::isnan(v));  // one side dry: none
    CHECK_EQ(nearring::fillGaps(m, 8), size_t(16));
    // the corners' rows 4 .. 8 eased from 60 to 100: 60, 70, 80, 90, 100
    const gnd::Cell& low = m.g.cells[4 * 4 + 1];
    CHECK(std::fabs(low.h[0] - 60.0f) < 1e-3f && std::fabs(low.h[2] - 70.0f) < 1e-3f);
    const gnd::Cell& high = m.g.cells[7 * 4 + 2];
    CHECK(std::fabs(high.h[0] - 90.0f) < 1e-3f && std::fabs(high.h[3] - 100.0f) < 1e-3f);
    CHECK(low.top == 0 && high.top == 1);  // the nearer side's surface
    CHECK(m.theirs[5 * 4 + 3] == 1);        // the ring draws them
    CHECK(m.has(2, 6) && !wide.has(2, 6));
}

// 3.0.27-beta.47 (mjolnir_09 from above, 22.12: a black slit a cell wide along its NE and SW neighbours' outer edges -
// their last rows and columns with no ground, the land past the ring kept off all their rectangle; the census: 40939
// cells on 58 of the 74 rings, Prontera's margin three wide all round, pay_arche's bands): a neighbour's cells with no
// ground joined to the outside of the ring are the land's, up to its ground; a hole in it as the makers left it
TEST(near_ring_a_neighbours_bare_edge_left_to_the_land) {
    const gnd::Ground ours = flat(8, 8, 0.0f, "a.bmp", 255);
    gnd::Ground east = flat(16, 8, 0.0f, "b.bmp", 255);
    const auto bare = [&east](int x, int y) { east.cells[size_t(y) * 16 + size_t(x)].top = -1; };
    for (int y = 0; y < 8; ++y) bare(15, y);  // its last column
    bare(14, 3), bare(13, 3), bare(13, 4);    // a band in from it
    bare(8, 4), bare(9, 4);                   // a hole in its ground
    nearring::Merged m = nearring::merge(ours, {{&east, 24.0f, 0.0f, 0.0f}});
    const auto covered = [&m](int x, int y) { return m.covers(m.ox + 8 + x, m.oy + y); };
    CHECK(covered(15, 2));  // till it is worked out: the whole rectangle
    CHECK_EQ(nearring::openBare(m), size_t(11));
    for (int y = 0; y < 8; ++y) CHECK(!covered(15, y));
    CHECK(!covered(14, 3) && !covered(13, 3) && !covered(13, 4));
    CHECK(covered(8, 4) && covered(9, 4));
    CHECK(covered(14, 2) && covered(0, 0) && covered(13, 5));
    CHECK(!covered(16, 2) && !covered(-1, 2));  // past it; ours
    // a map hung in the sky keeps the sky round its ground
    nearring::Merged hung = nearring::merge(ours, {{&east, 24.0f, 0.0f, 0.0f}});
    CHECK_EQ(nearring::openBare(hung, {1}), size_t(0));
    CHECK(hung.covers(hung.ox + 8 + 15, hung.oy + 2));
}

// 3.0.27-beta.48 (the census of the sheet's 176 rings: 46465 cells of the neighbours' dry filler past their lids' 24
// cells black on 26 of them - ra_fild07's pit from ra_fild10, hu_fild01's from Hugel -, 8315 of ours on 7 with nothing
// drawn at all where a neighbour's rectangle lies over them): the land past the ring takes those as it takes ours -
// the neighbour's none of the ring's ground (another's lies there where it has any), neither covered
TEST(near_ring_the_filler_past_the_lids_the_lands) {
    outskirts::Options o;
    gnd::Ground ours = flat(80, 20, 0.0f, "ours.bmp", 200);
    fillerOn(ours, 20, 79, 30.0f);  // 60 columns of it, the lids over the first 24
    std::vector<uint8_t> healed;
    CHECK(nearring::healFiller(ours, o, &healed) > 0);
    const std::vector<uint8_t> oursLeft = nearring::leftFiller(ours, o);
    CHECK_EQ(oursLeft.size(), size_t(80 * 20));
    if (oursLeft.size() != size_t(80 * 20)) return;
    CHECK(!oursLeft[10] && !oursLeft[43] && oursLeft[44] && oursLeft[79]);
    CHECK(nearring::leftFiller(flat(8, 8, 0.0f, "a.bmp", 200), o).empty());

    // a neighbour over ours' last 10 columns: its ground, a pit of the filler 60 wide in it, ground again
    gnd::Ground east = flat(100, 20, 0.0f, "east.bmp", 200);
    fillerOn(east, 20, 79, 30.0f);
    nearring::healFiller(east, o);
    const std::vector<uint8_t> eastLeft = nearring::leftFiller(east, o);
    CHECK_EQ(size_t(std::count(eastLeft.begin(), eastLeft.end(), 1)), size_t(12 * 20));  // 24 from each side
    // and one past it, over its columns 50 on: its ground shows through what is left of the pit
    const gnd::Ground far = flat(60, 20, 0.0f, "far.bmp", 200);
    std::vector<nearring::Piece> pieces;
    pieces.push_back({&east, float(70 + 50 - 40) * 2.0f, 0.0f, 0.0f});
    pieces.back().left = &eastLeft;
    pieces.push_back({&far, float(120 + 30 - 40) * 2.0f, 0.0f, 0.0f});
    nearring::Merged m = nearring::merge(ours, pieces, &healed, nullptr, &oursLeft);
    CHECK(m.rects[0].x0 == m.ox + 70 && m.rects[1].x0 == m.ox + 120);
    const auto owner = [&m](int x) { return int(m.owner[size_t(m.oy + 10) * size_t(m.g.width) + size_t(m.ox + x)]); };
    const auto has = [&m](int x) { return m.has(m.ox + x, m.oy + 10); };
    const auto covers = [&m](int x) { return m.covers(m.ox + x, m.oy + 10); };
    CHECK(owner(90) == 0 && has(90) && owner(113) == 0);  // its ground, its lids
    CHECK(!has(114) && !has(119) && owner(119) == -2);    // the pit past them
    CHECK(owner(120) == 1 && owner(125) == 1);            // the other's ground there
    CHECK(owner(126) == 0);                               // its lids again
    CHECK(has(75) && covers(75) && covers(116));          // not worked out yet
    CHECK(nearring::openBare(m) > 0);
    CHECK(!covers(75) && !covers(70));      // ours under its rectangle: the land's
    CHECK(!covers(114) && !covers(119));    // its own: the land's
    CHECK(covers(90) && covers(113) && covers(120) && covers(126));
    CHECK(m.leftAt(m.ox + 75, m.oy + 10) && m.leftAt(m.ox + 116, m.oy + 10));
    CHECK(!m.leftAt(m.ox + 90, m.oy + 10) && !m.leftAt(m.ox + 122, m.oy + 10) && !m.leftAt(-5, 0));
    // the ring's own mesh: ours' not drawn by it
    const gnd::Ground ring = nearring::ringOnly(m);
    CHECK(ring.cells[size_t(m.oy + 10) * size_t(m.g.width) + size_t(m.ox + 75)].top < 0);
}

// 3.0.27-beta.48: a next map's past its lids none of its ground either - the land goes on over it
TEST(near_ring_the_next_maps_filler_past_the_lids) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "ours.bmp", 200);
    gnd::Ground next = flat(200, 40, 5.0f, "next.bmp", 200);
    fillerOn(next, 80, 199, 80.0f);
    const outskirts::Options o;
    nearring::healFiller(next, o);
    const std::vector<uint8_t> left = nearring::leftFiller(next, o);
    nearring::Piece p{&next, float(40 + 100 - 10) * 2.0f, 0.0f, 0.0f};  // its first column at 40 of ours
    const nearring::FarGround whole = nearring::farGroundOf(ours, {p}, 260);
    CHECK(whole.at(90, 10).share > 0.9f && whole.at(190, 10).share > 0.9f);
    p.left = &left;
    const nearring::FarGround f = nearring::farGroundOf(ours, {p}, 260);
    CHECK(f.at(90, 10).share > 0.9f);  // its ground
    CHECK(f.at(143, 10).share < 0.1f && f.at(150, 10).share == 0.0f && f.at(190, 10).share == 0.0f);
}

// 3.0.27-beta.48 (nif_fild02's south pit: a dark hollow 24 deep in the middle of the land there, a sheet of sea over it
// - the sheet's Niflheim lies in the open sea of the world map's painting): that sea is past the maps - none deep
// within a land's map (the makers' filler, a hole of its own), whole by its edge and past it; a sea's map none's bar
TEST(near_ring_no_open_sea_within_the_maps) {
    using nearring::Box;
    const std::vector<Box> maps = {
        {{0, 0, 200, 200}, false}, {{200, 0, 400, 200}, false}, {{400, 0, 600, 200}, true}};
    CHECK(nearring::pastMaps(maps, -30, 100) == 1.0f && nearring::pastMaps(maps, 100, 260) == 1.0f);
    CHECK(nearring::pastMaps(maps, 3, 100) == 1.0f && nearring::pastMaps(maps, 100, 8) == 1.0f);  // the edge's band
    CHECK(nearring::pastMaps(maps, 100, 100) == 0.0f && nearring::pastMaps(maps, 16, 100) == 0.0f);
    CHECK(nearring::pastMaps(maps, 300, 30) == 0.0f);
    CHECK(nearring::pastMaps(maps, 200, 100) == 0.0f);  // two maps side by side: within them
    CHECK(nearring::pastMaps(maps, 500, 100) == 1.0f && nearring::pastMaps(maps, 397, 100) == 1.0f);  // the sea's
    float before = 1.0f;
    for (int x = 0; x <= 20; ++x) {
        const float now = nearring::pastMaps(maps, x, 100);
        CHECK(now <= before && before - now <= 0.3f);
        before = now;
    }
    CHECK(nearring::pastMaps({}, 5, 5) == 1.0f);
}

// 3.0.27-beta.59 (F145, amatsu looking north: a narrow bar of land in the middle of the sea, along the line where the
// painted open sea and the hole by amatsu's own sea cross, each eased out to about 0.7 there): the two put together
// leave no ridge between them, each alone as it is
TEST(near_ring_two_shares_of_one_sea_leave_no_ridge) {
    CHECK(nearring::seaOfBoth(0.0f, 0.0f) == 0.0f && nearring::seaOfBoth(1.0f, 0.3f) == 1.0f);
    CHECK(nearring::seaOfBoth(0.2f, 1.0f) == 1.0f);
    CHECK(std::fabs(nearring::seaOfBoth(0.4f, 0.0f) - 0.4f) < 1e-6f);
    CHECK(std::fabs(nearring::seaOfBoth(0.0f, 0.4f) - 0.4f) < 1e-6f);
    // amatsu's row 205, columns 22 to 46: what the two are there
    const float painted[] = {0.41f, 0.47f, 0.53f, 0.59f, 0.66f, 0.72f, 0.77f, 0.82f, 0.86f, 0.90f, 0.93f, 0.95f, 0.96f};
    const float hole[] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.96f, 0.68f, 0.32f, 0.04f, 0.0f, 0.0f, 0.0f, 0.0f};
    for (int i = 0; i < 13; ++i) {
        const float both = nearring::seaOfBoth(painted[i], hole[i]);
        CHECK(both > 0.86f && both <= 1.0f);
        CHECK(both >= painted[i] && both >= hole[i]);
    }
}

// 3.0.27-beta.30 (TestHD 17.12, the free camera over Geffen's south: a flat shelf at the town's rim between its wall
// and the lake maps, a straight drop and a staircase at its end - the outskirts in nine rows of nothing, x 30..89 under
// Geffen, the lake maps placed by the portals nine rows off; west of Hugel a trench of fourteen; kGapFill was 8): gaps
// of nine and fourteen rows filled across by the ring; seventeen left to the outskirts
TEST(near_ring_a_gap_of_nine_rows_filled) {
    const auto gapOf = [](int rows) {
        nearring::Merged m;
        const int h = 3 + rows + 3;
        m.g = flat(4, h, -40.0f, "grass.bmp", 200);  // the town's rim at 40 up (up along -y)
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < 4; ++x) {
                gnd::Cell& c = m.g.cells[size_t(y) * 4 + size_t(x)];
                if (y >= 3 && y < 3 + rows) c.top = -1;  // nothing
                if (y >= 3 + rows)
                    for (float& v : c.h) v = 50.0f;  // the lake map's shore
            }
        m.theirs.assign(size_t(4 * h), 0);
        m.healed.assign(size_t(4 * h), 0);
        return m;
    };
    nearring::Merged nine = gapOf(9);
    CHECK_EQ(nearring::fillGaps(nine, nearring::kGapFill), size_t(36));
    const gnd::Cell& first = nine.g.cells[3 * 4 + 1];
    const gnd::Cell& last = nine.g.cells[11 * 4 + 2];
    CHECK(std::fabs(first.h[0] - -40.0f) < 1e-3f && std::fabs(last.h[3] - 50.0f) < 1e-3f);  // from the rim to the shore
    CHECK(first.h[2] > first.h[0] && first.h[2] < last.h[3]);                                  // eased down between
    nearring::Merged fourteen = gapOf(14);
    CHECK_EQ(nearring::fillGaps(fourteen, nearring::kGapFill), size_t(56));
    nearring::Merged seventeen = gapOf(17);
    CHECK_EQ(nearring::fillGaps(seventeen, nearring::kGapFill), size_t(0));
}

// 3.0.27-beta.31 (TestHD 17.12 on .30, the free camera over Geffen's south: the band under the wall filled, but a step
// of 3-5 at its west end by the land beside it - each column eased from its own two ends alone): the filled ground a
// membrane - every corner it shares with ground not filled held, the band's ends meet the land beside them
TEST(near_ring_a_filled_band_meets_the_land_beside_it) {
    nearring::Merged m;
    const int w = 24, h = 3 + 9 + 3;
    m.g = flat(w, h, -40.0f, "grass.bmp", 200);  // the town's rim at 40 up (up along -y)
    const auto slope = [](int row) {  // a neighbour's land beside the band: from the rim down to the shore, not straight
        const float t = float(row - 3) / 9.0f;
        return -40.0f + 90.0f * t * t;
    };
    for (int y = 3; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            gnd::Cell& c = m.g.cells[size_t(y) * size_t(w) + size_t(x)];
            if (y >= 12) {
                for (float& v : c.h) v = 50.0f;  // the lake map's shore
            } else if (x == 0) {
                c.h[0] = c.h[1] = slope(y), c.h[2] = c.h[3] = slope(y + 1);
            } else {
                c.top = -1;  // nothing
            }
        }
    m.theirs.assign(size_t(w * h), 0);
    m.healed.assign(size_t(w * h), 0);
    CHECK_EQ(nearring::fillGaps(m, nearring::kGapFill), size_t(23 * 9));
    for (int y = 3; y < 12; ++y) {
        const gnd::Cell& beside = m.g.cells[size_t(y) * size_t(w)];
        const gnd::Cell& end = m.g.cells[size_t(y) * size_t(w) + 1];
        CHECK(std::fabs(end.h[0] - beside.h[1]) < 1e-3f && std::fabs(end.h[2] - beside.h[3]) < 1e-3f);
    }
}

// 3.0.27-beta.31 (the census of .30: 35 dry pits under gef_fild09's lake by the band under Geffen's south wall in
// gef_fild07's and gef_fild13's rings - water laid over a gap only with water on both its sides): a lake beside the
// filled cells reaches over those dipping under it, their ground as it is - the stitch after it too; none where they
// run on to dry land so deep under that water that the walls it would end in there stand higher, all told, than those it
// takes away by the lake
TEST(near_ring_a_lake_reaches_into_a_gap_dipping_under_it) {
    const int w = 12, h = 3 + 9 + 3;
    const auto gapBy = [&](float rim) {
        nearring::Merged m;
        m.g = flat(w, h, rim, "grass.bmp", 200);  // the town's rim (up along -y)
        for (int y = 3; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                gnd::Cell& c = m.g.cells[size_t(y) * size_t(w) + size_t(x)];
                if (y < 12 && x > 0 && x < w - 1)
                    c.top = -1;  // nothing
                else
                    for (float& v : c.h) v = 60.0f;  // the lake map's bed round the gap's three sides
            }
        m.theirs.assign(size_t(w * h), 0);
        m.healed.assign(size_t(w * h), 0);
        return m;
    };
    const auto lakeAt = [&](const nearring::Merged& m) {  // its water at 20 over its cells under it, as the ring's
        return [&m, w, h](int x, int y) {
            if (x < 0 || y < 3 || x >= w || y >= h) return std::nanf("");  // the rim's map: no water
            const gnd::Cell& c = m.g.cells[size_t(y) * size_t(w) + size_t(x)];
            if (c.top < 0) return std::nanf("");
            for (const float v : c.h)
                if (v > 20.0f) return 20.0f;
            return std::nanf("");
        };
    };
    nearring::Merged high = gapBy(-40.0f);  // the rim out of the water
    CHECK_EQ(nearring::fillGaps(high, nearring::kGapFill, {}, lakeAt(high)), size_t(90));
    const auto water = [&](const nearring::Merged& m, int x, int y) {
        return m.gapWater[(size_t(y) * size_t(w) + size_t(x)) * 4];
    };
    CHECK(std::fabs(water(high, 5, 11) - 20.0f) < 1e-3f);  // by the lake: its water
    CHECK(std::isnan(water(high, 5, 3)));                    // by the rim: out of it
    int shoreX = -1, shoreY = -1, shoreK = -1;
    for (int y = 3; y < 12; ++y)
        for (int x = 1; x < w - 1; ++x) {
            const gnd::Cell& c = high.g.cells[size_t(y) * size_t(w) + size_t(x)];
            bool under = false;
            for (const float v : c.h) under = under || v > 20.0f;
            CHECK(under == std::isfinite(water(high, x, y)));  // no dry dip under the lake, no water over dry land
            for (int k = 0; k < 4 && std::isfinite(water(high, x, y)); ++k)
                if (c.h[k] < 20.0f && x > 2 && x < w - 3) shoreX = x, shoreY = y, shoreK = k;
        }
    CHECK(shoreK >= 0);  // a shore cell: the water over part of it
    nearring::stitch(high, nearring::kStitch);
    if (shoreK >= 0) CHECK(high.g.cells[size_t(shoreY) * size_t(w) + size_t(shoreX)].h[shoreK] < 20.0f);  // still out
    nearring::Merged low = gapBy(200.0f);  // the rim's land dry and 180 under the lake's level
    CHECK_EQ(nearring::fillGaps(low, nearring::kGapFill, {}, lakeAt(low)), size_t(90));
    for (const float v : low.gapWater) CHECK(std::isnan(v));
}

// 3.0.27-beta.31 (gef_fild07's ring: the band under Geffen's south wall open at its east end - Geffen's last column and
// the land past it nothing, the outskirts' - 3 such sides of its 269 cells dipping under gef_fild09's lake, 89 by the
// lake): the lake reaches in all the same - the walls it makes by nothing lower, all told, than those it takes away
TEST(near_ring_a_lake_reaches_into_a_band_open_at_its_end) {
    const int w = 24, h = 3 + 9 + 3;
    nearring::Merged m;
    m.g = flat(w, h, -40.0f, "grass.bmp", 200);  // the rim out of the water
    for (int y = 3; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            gnd::Cell& c = m.g.cells[size_t(y) * size_t(w) + size_t(x)];
            if (y < 12 && x > 0)
                c.top = -1;  // nothing, on past the grid's east edge
            else
                for (float& v : c.h) v = 60.0f;  // the lake's bed by the gap's south and west
        }
    m.theirs.assign(size_t(w * h), 0);
    m.healed.assign(size_t(w * h), 0);
    const auto lakeAt = [&m, w, h](int x, int y) {
        if (x < 0 || y < 3 || x >= w || y >= h) return std::nanf("");
        const gnd::Cell& c = m.g.cells[size_t(y) * size_t(w) + size_t(x)];
        if (c.top < 0) return std::nanf("");
        for (const float v : c.h)
            if (v > 20.0f) return 20.0f;
        return std::nanf("");
    };
    CHECK_EQ(nearring::fillGaps(m, nearring::kGapFill, {}, lakeAt), size_t(23 * 9));
    const auto water = [&](int x, int y) { return m.gapWater[(size_t(y) * size_t(w) + size_t(x)) * 4]; };
    CHECK(std::fabs(water(12, 11) - 20.0f) < 1e-3f);    // by the lake: its water
    CHECK(std::fabs(water(w - 1, 11) - 20.0f) < 1e-3f);  // to the band's open end
    CHECK(std::isnan(water(12, 3)));                     // by the rim: out of it
}

// 3.0.24-beta.76: hung in the sky - a fifth of the map's cells with no ground at least (yuno 29.8 %, gonryun 65.1 %);
// Prontera's own open margin all round (6.8 %) no sky
TEST(near_ring_a_map_hung_in_the_sky) {
    gnd::Ground margin = flat(20, 20, 0.0f, "grass.bmp", 200);
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 20; ++x)
            if (x == 0 || y == 0 || x == 19 || y == 19) margin.cells[size_t(y) * 20 + size_t(x)].top = -1;
    CHECK(!nearring::hungGround(margin));  // 76 of 400 open: a margin
    gnd::Ground islands = margin;
    for (int y = 4; y < 16; ++y)
        for (int x = 4; x < 9; ++x) islands.cells[size_t(y) * 20 + size_t(x)].top = -1;  // + 60: 34 %
    CHECK(nearring::hungGround(islands));
}

// 3.0.27-beta.28 (the census after .27: payon and pay_arche 51 apart in pay_gld's ring, nothing eased between them -
// pay_arche hung in the sky: 23.6 % of it open, its makers' bands 12 and 10 columns wide at its west and east, one row
// of ground across its south edge): the open columns and rows by the edges (nine tenths open or more) taken away first,
// the sky is what's open in the box of the ground left - pay_arche 0 %, yuno 19.4 %, gonryun 56.3 %, the rest 2.3 % at
// the most
TEST(near_ring_wide_open_bands_by_the_edge_no_sky) {
    gnd::Ground bands = flat(20, 20, 0.0f, "grass.bmp", 200);
    for (int y = 1; y < 20; ++y)
        for (int x = 0; x < 20; ++x)
            if (x < 3 || x >= 17) bands.cells[size_t(y) * 20 + size_t(x)].top = -1;  // 6 x 19 = 114 of 400: 28.5 %
    CHECK(!nearring::hungGround(bands));  // its south row has ground across: the bands still the edge's
    gnd::Ground holes = bands;
    for (int y = 6; y < 14; ++y)
        for (int x = 7; x < 13; ++x) holes.cells[size_t(y) * 20 + size_t(x)].top = -1;  // 48 inside: 14 x 20 box, 17 %
    CHECK(nearring::hungGround(holes));
}

// 3.0.24-beta.79 (the owner 29.11 on gef_fild07: «стыки между картами ... получилось немного некрасиво», idea 1
// «надо делать»): a neighbour's border by a seam - the land no one walks on within kBorderMost cells of a side where
// another map's ground lies across - eased to a slope from its walked land to that height: a ridge by the seam gone,
// the walked land, its water and what lies deeper in as they were
TEST(near_ring_a_border_eased_to_the_seam) {
    gnd::Ground g = flat(40, 6, 0.0f, "grass.bmp", 200);  // up is -y
    std::vector<uint8_t> walk(size_t(40 * 6), 0);
    for (int j = 0; j < 6; ++j)
        for (int i = 0; i < 40; ++i) {
            gnd::Cell& c = g.cells[size_t(j * 40 + i)];
            if (i < 10) walk[size_t(j * 40 + i)] = 1;          // the walked land, at 0
            if (i >= 30) for (float& v : c.h) v = -60.0f;      // a ridge by the east edge
        }
    std::vector<float> moved;
    const auto across = [](int x, int) { return x >= 40 ? 0.0f : std::nanf(""); };  // east: a map at 0
    const size_t eased = nearring::softenBorder(g, walk, false, 0.0f, across, &moved);
    CHECK(eased > 0);
    const auto h = [&g](int i, int j) {
        const gnd::Cell& c = g.cells[size_t(j * 40 + i)];
        return (c.h[0] + c.h[1] + c.h[2] + c.h[3]) / 4.0f;
    };
    CHECK(std::fabs(h(39, 3)) < 6.0f);         // by the seam: the height across
    CHECK(h(35, 3) > -45.0f);                   // the ridge brought down towards it
    CHECK(h(5, 3) == 0.0f);                     // the walked land as it was
    CHECK(moved[size_t(3 * 40 + 39)] > 50.0f);  // down by most of the ridge (+y)
    CHECK(moved[size_t(3 * 40 + 5)] == 0.0f);
    // deeper in than kBorderMost from a seam, and no map across: as they were
    gnd::Ground wide = flat(80, 4, 0.0f, "grass.bmp", 200);
    std::vector<uint8_t> none(size_t(80 * 4), 0);
    for (gnd::Cell& c : wide.cells) for (float& v : c.h) v = -60.0f;
    for (int j = 0; j < 4; ++j) none[size_t(j * 80)] = 1;
    const auto east80 = [](int x, int) { return x >= 80 ? 0.0f : std::nanf(""); };
    nearring::softenBorder(wide, none, false, 0.0f, east80, nullptr);
    const gnd::Cell& deep = wide.cells[size_t(1 * 80 + 80 - nearring::kBorderMost - 2)];
    CHECK(deep.h[0] == -60.0f);
    gnd::Ground alone = flat(20, 4, -60.0f, "grass.bmp", 200);
    const auto nothing = [](int, int) { return std::nanf(""); };
    CHECK(nearring::softenBorder(alone, std::vector<uint8_t>(size_t(80), 0), false, 0.0f, nothing, nullptr) == 0);
}

TEST(near_ring_a_borders_water_kept) {
    gnd::Ground g = flat(30, 4, 0.0f, "grass.bmp", 200);
    std::vector<uint8_t> walk(size_t(30 * 4), 0);
    for (int j = 0; j < 4; ++j) {
        walk[size_t(j * 30)] = 1;
        for (int i = 20; i < 30; ++i)
            for (float& v : g.cells[size_t(j * 30 + i)].h) v = 30.0f;  // under its water at 10 (up is -y)
    }
    const auto across = [](int x, int) { return x >= 30 ? -40.0f : std::nanf(""); };
    nearring::softenBorder(g, walk, true, 10.0f, across, nullptr);
    CHECK(g.cells[size_t(2 * 30 + 28)].h[0] == 30.0f);  // the sea's bed as it was
}

// 3.0.27-beta.22 (.21 checked on TestHD 17.12 from moc_fild12, looking south: moc_fild17's plateau no one walks on,
// 230 over the oasis, a straight wall along its seam with moc_fild18 - the makers' moat round its edge, a cell under
// its own water, kept as its water, the easing stopped at it): a moat of a few cells by the edge let through - the dry
// land behind it eased down to just over the water, the moat's bed as it was; a sea's wide water stops it still
TEST(near_ring_a_border_eased_past_its_moat) {
    gnd::Ground g = flat(30, 4, -200.0f, "sand.bmp", 200);  // a plateau 225 over its water at 25 (up is -y)
    std::vector<uint8_t> walk(size_t(30 * 4), 0);
    for (int j = 0; j < 4; ++j) {
        for (int i = 0; i < 8; ++i) walk[size_t(j * 30 + i)] = 1;  // walked on west of 8
        for (float& v : g.cells[size_t(j * 30 + 29)].h) v = 50.0f;  // the moat by the east edge: 25 under its water
    }
    const auto across = [](int x, int) { return x >= 30 ? 17.0f : std::nanf(""); };  // the land across at 17
    nearring::softenBorder(g, walk, true, 25.0f, across, nullptr);
    for (const float v : g.cells[size_t(2 * 30 + 29)].h) CHECK(v == 50.0f);  // the moat's bed as it was
    const gnd::Cell& behind = g.cells[size_t(2 * 30 + 28)];
    CHECK(behind.h[1] > 10.0f);                                     // by the moat: down to the land across (17)
    CHECK(behind.h[1] <= 25.0f - nearring::kDryOverWater + 1e-4f);  // over its water still
    CHECK(behind.h[0] > -60.0f);                                    // the plateau's edge brought down
    CHECK(g.cells[size_t(2 * 30 + 3)].h[0] == -200.0f);                         // the walked land as it was
    // the plateau's last cell down into the moat (its east corners under the water, moc_fild17's): its dry corners
    // eased with the next cell's - no crack between them - its wet ones as they were
    gnd::Ground ramp = flat(30, 4, -200.0f, "sand.bmp", 200);
    for (int j = 0; j < 4; ++j) {
        for (float& v : ramp.cells[size_t(j * 30 + 29)].h) v = 50.0f;
        gnd::Cell& r = ramp.cells[size_t(j * 30 + 28)];
        r.h[1] = r.h[3] = 50.0f;
    }
    nearring::softenBorder(ramp, walk, true, 25.0f, across, nullptr);
    const gnd::Cell& down = ramp.cells[size_t(2 * 30 + 28)];
    const gnd::Cell& next = ramp.cells[size_t(2 * 30 + 27)];
    CHECK(down.h[1] == 50.0f && down.h[3] == 50.0f);         // under the water: as they were
    CHECK(down.h[0] > -60.0f);                               // over it: eased
    CHECK(std::fabs(down.h[0] - next.h[1]) < 1e-3f);         // with the next cell's corner
    CHECK(down.h[0] <= 25.0f - nearring::kDryOverWater + 1e-4f);
    // a sea by the edge, 10 cells of its water: the land behind as it was
    gnd::Ground sea = flat(30, 4, -200.0f, "sand.bmp", 200);
    for (int j = 0; j < 4; ++j)
        for (int i = 20; i < 30; ++i)
            for (float& v : sea.cells[size_t(j * 30 + i)].h) v = 50.0f;
    nearring::softenBorder(sea, walk, true, 25.0f, across, nullptr);
    CHECK(sea.cells[size_t(2 * 30 + 19)].h[0] == -200.0f);
}

// 3.0.27-beta.23 (the check of .22 on TestHD 17.12 from moc_fild12: moc_fild17's border eased past its moat, but its
// first dry corner the slope's 3 cells from the seam - 70 over the moat's bed within one cell, a straight steep bank
// along the seam): the land past a moat from its water's edge - just over the water by the moat, up from there
TEST(near_ring_a_border_past_its_moat_from_the_water) {
    gnd::Ground g = flat(30, 4, -200.0f, "sand.bmp", 200);  // a plateau 225 over its water at 25 (up is -y)
    std::vector<uint8_t> walk(size_t(30 * 4), 0);
    for (int j = 0; j < 4; ++j) {
        for (int i = 0; i < 20; ++i) walk[size_t(j * 30 + i)] = 1;  // walked on west of 20: 7 cells from the moat
        for (int i = 27; i < 30; ++i)
            for (float& v : g.cells[size_t(j * 30 + i)].h) v = 50.0f;  // the moat: 3 cells by the east edge
    }
    const auto across = [](int x, int) { return x >= 30 ? 17.0f : std::nanf(""); };  // the land across at 17
    nearring::softenBorder(g, walk, true, 25.0f, across, nullptr);
    const gnd::Cell& bank = g.cells[size_t(2 * 30 + 26)];
    CHECK(bank.h[1] >= 25.0f - nearring::kDryOverWater - 1.0f);    // by the moat: at its water's edge
    CHECK(bank.h[1] <= 25.0f - nearring::kDryOverWater + 1e-4f);   // over it still
    CHECK(bank.h[1] - bank.h[0] < 20.0f);                          // its first cell up gently
    for (int i = 20; i < 27; ++i) CHECK(g.cells[size_t(2 * 30 + i)].h[0] <= g.cells[size_t(2 * 30 + i)].h[1]);
    CHECK(g.cells[size_t(2 * 30 + 19)].h[0] == -200.0f);           // the walked land as it was
    for (const float v : g.cells[size_t(2 * 30 + 28)].h) CHECK(v == 50.0f);  // the moat's bed as it was
}

// 3.0.24-beta.83 (the desktop check 29.11, prontera's corner by izlude's sea: sheets of prontera's water over its
// border eased down towards the sea's bed, a saw of water where the slope crossed its level): the dry land eased no
// lower than just over its own water - its water stays on the cells it was on
TEST(near_ring_a_dry_border_kept_over_its_water) {
    gnd::Ground g = flat(30, 4, 0.0f, "grass.bmp", 200);  // dry at 0 over its water at 10 (up is -y)
    std::vector<uint8_t> walk(size_t(30 * 4), 0);
    for (int j = 0; j < 4; ++j) walk[size_t(j * 30)] = 1;
    const auto across = [](int x, int) { return x >= 30 ? 60.0f : std::nanf(""); };  // a sea's bed across, at 60
    nearring::softenBorder(g, walk, true, 10.0f, across, nullptr);
    for (const gnd::Cell& c : g.cells)
        for (const float v : c.h) CHECK(v <= 10.0f - nearring::kDryOverWater + 1e-4f);  // over the water still
    const gnd::Cell& seam = g.cells[size_t(2 * 30 + 29)];
    CHECK(seam.h[1] > 10.0f - nearring::kDryOverWater - 1e-3f);  // eased down to just over it
    gnd::Ground dryMap = flat(30, 4, 0.0f, "grass.bmp", 200);  // no water: down to the bed across as before
    nearring::softenBorder(dryMap, walk, false, 0.0f, across, nullptr);
    CHECK(dryMap.cells[size_t(2 * 30 + 29)].h[1] > 50.0f);
}

// 3.0.27-beta.48 (the census of 180 rings: on 112 of them 46135 cells of the neighbours eased to 0.5 over their water,
// under its waves' crests - a film of water flickering over the dry land; yuno_fild03's black chasm by yuno_fild04's
// corner with a puddle in it): eased no lower than just over the waves; a cell the game lays water on as it was
TEST(near_ring_a_dry_border_over_the_waves) {
    const gnd::Ground ours = flat(10, 4, 60.0f, "grass.bmp", 200);  // a sea's bed across, at 60
    gnd::Ground a = flat(30, 4, 0.0f, "grass.bmp", 200);            // dry at 0 over its water at 10
    for (float& v : a.cells[size_t(1 * 30 + 3)].h) v = 9.4f;        // within the waves' reach: the game's water on it
    std::vector<nearring::Border> maps(1);
    maps[0].g = &a, maps[0].x0 = 10, maps[0].y0 = 0;  // east of ours
    maps[0].walk.assign(size_t(30 * 4), 0);
    for (int j = 0; j < 4; ++j) maps[0].walk[size_t(j * 30 + 29)] = 1;
    maps[0].water = true, maps[0].waterLevel = 10.0f, maps[0].waves = 1.0f;
    CHECK(nearring::softenBorders(ours, maps) > 0);
    const float crest = 10.0f - 1.0f;
    for (int i = 0; i < 30 * 4; ++i) {
        if (i == 1 * 30 + 3) continue;
        for (const float v : a.cells[size_t(i)].h) CHECK(v <= crest - nearring::kDryOverWater + 1e-4f);
    }
    CHECK(a.cells[size_t(2 * 30)].h[0] > crest - nearring::kDryOverWater - 1e-3f);  // eased down to just over them
    for (const float v : a.cells[size_t(1 * 30 + 3)].h) CHECK(v == 9.4f);
}

// 3.0.24-beta.79: the ring's neighbours eased by their seams together - across ours ours (it stays), between two
// neighbours the middle of their edges (both eased to it: they meet)
TEST(near_ring_borders_eased_to_meet) {
    gnd::Ground ours = flat(10, 10, 0.0f, "grass.bmp", 200);
    gnd::Ground a = flat(10, 10, -40.0f, "grass.bmp", 200), b = flat(10, 10, 40.0f, "grass.bmp", 200);
    std::vector<nearring::Border> maps(2);
    maps[0].g = &a, maps[0].x0 = 10, maps[0].y0 = 0;   // east of ours
    maps[1].g = &b, maps[1].x0 = 20, maps[1].y0 = 0;   // east of a
    for (nearring::Border& m : maps) {
        m.walk.assign(100, 0);
        for (int j = 0; j < 10; ++j) m.walk[size_t(j * 10 + 5)] = 1;  // a way down its middle column
    }
    const size_t eased = nearring::softenBorders(ours, maps);
    CHECK(eased > 0);
    const auto hAt = [](const gnd::Ground& g, int i, int j, int k) { return g.cells[size_t(j * 10 + i)].h[k]; };
    CHECK(std::fabs(hAt(a, 0, 5, 0) - 0.0f) < 1.0f);  // a's west edge: ours, at 0
    CHECK(std::fabs(hAt(a, 9, 5, 1) - hAt(b, 0, 5, 0)) < 1.0f);  // a and b meet
    CHECK(std::fabs(hAt(a, 9, 5, 1)) < 3.0f);         // in the middle of -40 and 40
    CHECK(hAt(a, 5, 5, 0) == -40.0f);                 // their ways as they were
    CHECK(maps[0].moved.size() == 100 && maps[0].moved[size_t(5 * 10)] > 30.0f);
}

// 3.0.24-beta.80 (the owner 29.11: «посмотри на нарисованную карту мира, как должен выглядеть мир», idea 6 «надо
// делать»): the next maps past the near ring on our grid - their corners' heights (lifted to ours) where they lie,
// how much each is theirs (1 inside, less within kFarEase of their edge, none off them)
TEST(near_ring_the_far_maps_on_our_grid) {
    const gnd::Ground ours = flat(10, 10, 0.0f, "grass.bmp", 200);
    const gnd::Ground next = flat(40, 40, -50.0f, "grass.bmp", 200);
    // its middle 60 game cells (30 ground cells) east of ours, 10 down: its first cell at (5 + 30 - 20, 5 - 20) on ours
    const std::vector<nearring::Piece> pieces = {{&next, 60.0f, 0.0f, -10.0f}};
    const nearring::FarGround fg = nearring::farGroundOf(ours, pieces, 80);
    int fx = 0, fy = 0;
    nearring::firstCellOf(ours, pieces[0], fx, fy);
    const outskirts::FarPoint mid = fg.at(fx + 20, fy + 20);
    CHECK(std::fabs(mid.height - (-60.0f)) < 1e-3f);  // its -50 lifted by -10 (up is -y)
    CHECK(mid.share > 0.99f);
    CHECK(std::fabs(mid.light - 1.0f) < 1e-3f);       // one light all over: as its mean
    CHECK(fg.at(fx, fy + 20).share < 0.01f);          // its edge
    const float byEdge = fg.at(fx + 3, fy + 20).share;
    CHECK(byEdge > 0.0f && byEdge < 1.0f);            // within kFarEase of it
    CHECK(fg.at(fx - 5, fy + 20).share == 0.0f);      // off it
    CHECK(fg.at(5000, 5000).share == 0.0f);           // off the grid
    // its light by its lightmaps against its mean: a darker half darker, the other brighter
    gnd::Ground two = flat(40, 40, 0.0f, "grass.bmp", 200);
    gnd::Lightmap dark = two.lightmaps[0];
    for (uint8_t& b : dark.brightness) b = 100;
    two.lightmaps.push_back(dark);
    gnd::Surface shade = two.surfaces[0];
    shade.lightmap = 1;
    two.surfaces.push_back(shade);
    for (int j = 0; j < 40; ++j)
        for (int i = 0; i < 20; ++i) two.cells[size_t(j * 40 + i)].top = 1;
    const std::vector<nearring::Piece> twoAt = {{&two, 60.0f, 0.0f, 0.0f}};
    const nearring::FarGround lit = nearring::farGroundOf(ours, twoAt, 80);
    nearring::firstCellOf(ours, twoAt[0], fx, fy);
    CHECK(lit.at(fx + 8, fy + 20).light < 0.8f);
    CHECK(lit.at(fx + 32, fy + 20).light > 1.2f);
    // 3.0.27-beta.62 (F150): and as it is painted - by the drawn texels, not the makers' black round them
    CHECK(std::fabs(lit.at(fx + 8, fy + 20).bright - 100.0f / 255.0f) < 0.01f);
    CHECK(std::fabs(lit.at(fx + 32, fy + 20).bright - 200.0f / 255.0f) < 0.01f);
    CHECK(lit.at(fx - 5, fy + 20).bright < 0.0f && lit.at(5000, 5000).bright < 0.0f);
    for (gnd::Lightmap& l : two.lightmaps)
        for (int k = 0; k < 64; ++k)
            if (k % 8 == 0 || k % 8 == 7 || k < 8 || k >= 56) l.brightness[k] = 0;
    CHECK(std::fabs(nearring::farGroundOf(ours, twoAt, 80).at(fx + 8, fy + 20).bright - 100.0f / 255.0f) < 0.01f);
}

// 3.0.24-beta.83 (the desktop check 29.11, alberta: tur_dun01's sea light cyan over the outskirts' lit land): where a
// next map's own water lies (its wet cells' corners) the level of it, lifted as its land; none elsewhere
TEST(near_ring_the_far_maps_water_where_it_lies) {
    const gnd::Ground ours = flat(10, 10, 0.0f, "grass.bmp", 200);
    gnd::Ground next = flat(40, 40, -20.0f, "grass.bmp", 200);
    for (int j = 0; j < 40; ++j)
        for (int i = 20; i < 40; ++i)
            for (float& v : next.cells[size_t(j * 40 + i)].h) v = 30.0f;  // its east half under its water at 10
    std::vector<nearring::Piece> pieces = {{&next, 60.0f, 0.0f, -10.0f}};
    pieces[0].water = true;
    pieces[0].waterLevel = 10.0f;
    const nearring::FarGround fg = nearring::farGroundOf(ours, pieces, 80);
    int fx = 0, fy = 0;
    nearring::firstCellOf(ours, pieces[0], fx, fy);
    CHECK(std::fabs(fg.at(fx + 30, fy + 20).water - 0.0f) < 1e-3f);  // its 10 lifted by -10
    CHECK(std::isnan(fg.at(fx + 10, fy + 20).water));                // its dry half
    CHECK(std::isnan(fg.at(5000, 5000).water));                       // off the grid
    pieces[0].water = false;
    CHECK(std::isnan(nearring::farGroundOf(ours, pieces, 80).at(fx + 30, fy + 20).water));  // no water known
}

// 3.0.24-beta.92 (the desktop check 29.11: past the ring one flat lime to the horizon - our edge's grass): the next
// maps' own colours - each corner the mean of its cells' pictures' means (Piece::means) times their surfaces' colour
TEST(near_ring_the_far_maps_colours) {
    const gnd::Ground ours = flat(10, 10, 0.0f, "grass.bmp", 200);
    gnd::Ground sand = flat(40, 40, -20.0f, "sand.bmp", 200);
    std::vector<nearring::Piece> pieces = {{&sand, 60.0f, 0.0f, 0.0f}};
    const std::vector<float> means = {0.8f, 0.6f, 0.3f};  // sand.bmp's mean, 0-1
    pieces[0].means = &means;
    const nearring::FarGround fg = nearring::farGroundOf(ours, pieces, 80);
    int fx = 0, fy = 0;
    nearring::firstCellOf(ours, pieces[0], fx, fy);
    const outskirts::FarPoint mid = fg.at(fx + 20, fy + 20);
    CHECK(std::fabs(mid.albedo[0] - 0.8f) < 1e-3f && std::fabs(mid.albedo[1] - 0.6f) < 1e-3f &&
          std::fabs(mid.albedo[2] - 0.3f) < 1e-3f);
    CHECK(fg.at(5000, 5000).albedo[0] < 0.0f);  // off them: none
    pieces[0].means = nullptr;
    CHECK(nearring::farGroundOf(ours, pieces, 80).at(fx + 20, fy + 20).albedo[0] < 0.0f);  // no pictures known
    // 3.0.27-beta.44: the makers' border along its edge (outskirts::makersBorderOf: gef_fild10's second column in
    // #323232) no colour of the land's - the corners by it their other cells'
    gnd::Surface grey = sand.surfaces[0];
    grey.color = 0xFF323232u;
    sand.surfaces.push_back(grey);
    for (int j = 0; j < 40; ++j) sand.cells[size_t(j * 40 + 1)].top = 1;
    pieces[0].means = &means;
    const outskirts::FarPoint byBorder = nearring::farGroundOf(ours, pieces, 80).at(fx + 2, fy + 20);
    CHECK(std::fabs(byBorder.albedo[0] - 0.8f) < 1e-3f && std::fabs(byBorder.albedo[2] - 0.3f) < 1e-3f);
}

// two next maps side by side: theirs together - their shared edge wholly theirs (no sea between them), only the outer
// edge of the two eased
TEST(near_ring_the_far_maps_side_by_side) {
    const gnd::Ground ours = flat(10, 10, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(40, 40, -20.0f, "grass.bmp", 200), b = flat(40, 40, -20.0f, "grass.bmp", 200);
    const std::vector<nearring::Piece> two = {{&a, 100.0f, 0.0f, 0.0f}, {&b, 180.0f, 0.0f, 0.0f}};  // b east of a
    const nearring::FarGround fg = nearring::farGroundOf(ours, two, 200);
    int ax = 0, ay = 0, bx = 0, by = 0;
    nearring::firstCellOf(ours, two[0], ax, ay);
    nearring::firstCellOf(ours, two[1], bx, by);
    CHECK(bx == ax + 40);                              // touching
    CHECK(fg.at(bx, by + 20).share > 0.99f);           // their shared edge
    CHECK(fg.at(ax, ay + 20).share < 0.01f);           // a's outer edge
    CHECK(fg.at(bx + 40, by + 20).share < 0.01f);      // b's
}

// 3.0.27-beta.59 (F128): one going on past the end of our sheet - wholly its there (the end taken for its edge: the
// land back at its own level in the last twelve cells before the horizon, a wall round the world)
TEST(near_ring_a_far_map_past_the_sheets_end) {
    const gnd::Ground ours = flat(10, 10, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(40, 40, -20.0f, "grass.bmp", 200);
    const std::vector<nearring::Piece> one = {{&a, 100.0f, 0.0f, 0.0f}};
    int ax = 0, ay = 0;
    nearring::firstCellOf(ours, one[0], ax, ay);
    const int margin = ax + 20 - 10;  // the sheet ends in the middle of it
    const nearring::FarGround fg = nearring::farGroundOf(ours, one, margin);
    CHECK(fg.at(ax + 20, ay + 20).share > 0.99f);
    CHECK(fg.at(ax + 14, ay + 20).share > 0.99f);
    CHECK(fg.at(ax, ay + 20).share < 0.01f);       // its own edge as before
    CHECK(fg.at(ax + 20, ay).share < 0.01f);
}

// the near ring's own land beside one of them (`alsoLand`): no edge of theirs there - wholly theirs up to it
TEST(near_ring_the_far_maps_by_the_ring) {
    const gnd::Ground ours = flat(10, 10, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(40, 40, -20.0f, "grass.bmp", 200);
    const std::vector<nearring::Piece> one = {{&a, 100.0f, 0.0f, 0.0f}};
    int ax = 0, ay = 0;
    nearring::firstCellOf(ours, one[0], ax, ay);
    const auto ring = [ax](int x, int) { return x < ax && x >= ax - 30; };  // the ring's land west of it
    const nearring::FarGround fg = nearring::farGroundOf(ours, one, 200, ring);
    CHECK(fg.at(ax, ay + 20).share > 0.99f);        // by the ring: whole
    CHECK(fg.at(ax - 5, ay + 20).share == 0.0f);    // the ring's own: none of theirs
    CHECK(fg.at(ax + 40, ay + 20).share < 0.01f);   // its outer edge eased as before
}

// a narrow gap between two of them (the sheet's places, not touching): closed with theirs - whole across it, its
// height the nearer one's; a wide one left open
TEST(near_ring_the_far_maps_gap_closed) {
    const gnd::Ground ours = flat(10, 10, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(40, 40, -20.0f, "grass.bmp", 200), b = flat(40, 40, -30.0f, "grass.bmp", 200);
    const std::vector<nearring::Piece> narrow = {{&a, 100.0f, 0.0f, 0.0f}, {&b, 192.0f, 0.0f, 0.0f}};  // 6 cells
    const nearring::FarGround fg = nearring::farGroundOf(ours, narrow, 200);
    int ax = 0, ay = 0, bx = 0, by = 0;
    nearring::firstCellOf(ours, narrow[0], ax, ay);
    nearring::firstCellOf(ours, narrow[1], bx, by);
    CHECK(bx - (ax + 40) == 6);
    const outskirts::FarPoint mid = fg.at(ax + 41, ay + 20);  // in the gap, by a
    CHECK(mid.share > 0.9f);
    CHECK(std::fabs(mid.height - (-20.0f)) < 1e-3f);
    CHECK(std::fabs(fg.at(bx - 1, by + 20).height - (-30.0f)) < 1e-3f);  // by b: b's
    const std::vector<nearring::Piece> wide = {{&a, 100.0f, 0.0f, 0.0f}, {&b, 240.0f, 0.0f, 0.0f}};  // 30 cells
    const nearring::FarGround open = nearring::farGroundOf(ours, wide, 200);
    nearring::firstCellOf(ours, wide[0], ax, ay);
    CHECK(open.at(ax + 55, ay + 20).share == 0.0f);
    // 3.0.24-beta.90 (R-B5URTU's left: a dark fin in payon's river - a hole where payon, pay_fild01 and pay_fild07
    // meet given a far map's height, -91, by the closing): a gap by the ring's land alone (no far map within kFarGap
    // of it) not closed from a far map further off
    const gnd::Ground far = flat(40, 40, -91.0f, "grass.bmp", 200);
    const std::vector<nearring::Piece> away = {{&far, 400.0f, 0.0f, 0.0f}};  // far east, well past kFarGap
    const auto ringLand = [](int x, int y) {  // the ring's land: all but a hole of two cells north-east of ours
        return !(x >= 12 && x < 14 && y >= 4 && y < 6);
    };
    const nearring::FarGround byRing = nearring::farGroundOf(ours, away, 200, ringLand);
    CHECK(byRing.at(12, 4).share == 0.0f && byRing.at(13, 5).share == 0.0f);
}

// 3.0.27-beta.63 (F155; prt_fild03 looking south: an isle of 60 cells with ruled shores beside izlude): a gap by one's
// sea left to the sea - a strip of its bed there with no water over it was lower ground, banked up; by dry land closed
TEST(near_ring_the_far_maps_gap_by_a_sea) {
    const gnd::Ground ours = flat(10, 10, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(40, 40, 35.0f, "sand.bmp", 200), b = flat(40, 40, -30.0f, "grass.bmp", 200);
    std::vector<nearring::Piece> two = {{&a, 100.0f, 0.0f, 0.0f}, {&b, 192.0f, 0.0f, 0.0f}};  // 6 cells apart
    two[0].water = true, two[0].waterLevel = 0.0f;
    int ax = 0, ay = 0, bx = 0, by = 0;
    nearring::firstCellOf(ours, two[0], ax, ay);
    nearring::firstCellOf(ours, two[1], bx, by);
    for (const bool sea : {false, true}) {
        two[0].sea = sea;
        const nearring::FarGround fg = nearring::farGroundOf(ours, two, 200);
        CHECK(std::isfinite(fg.at(ax + 20, ay + 20).water));
        const outskirts::FarPoint in = fg.at(ax + 42, ay + 20), byLand = fg.at(bx - 1, by + 20);
        CHECK(std::fabs(byLand.height + 30.0f) < 1e-3f && byLand.share > 0.0f);
        CHECK((in.share > 0.0f) == !sea);  // a lake's shore goes on as before
    }
}

// 3.0.27-beta.63 (F155): each water of theirs tells its own map's box - the films go on no further than it
// (farshore::grow) -, on the line the two meet at too; where there is none nothing is told
TEST(near_ring_the_far_maps_waters_tell_their_boxes) {
    const gnd::Ground ours = flat(10, 10, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(40, 40, 35.0f, "sand.bmp", 200), b = flat(30, 50, 35.0f, "sand.bmp", 200);
    std::vector<nearring::Piece> two = {{&a, 100.0f, 0.0f, 0.0f}, {&b, 170.0f, 0.0f, 0.0f}};  // side by side
    two[0].water = two[1].water = true, two[0].waterLevel = 0.0f, two[1].waterLevel = 4.0f;
    std::array<int, 4> box[2];
    for (int k = 0; k < 2; ++k) {
        nearring::firstCellOf(ours, two[size_t(k)], box[k][0], box[k][1]);
        box[k][2] = box[k][0] + (k ? 30 : 40), box[k][3] = box[k][1] + (k ? 50 : 40);
    }
    CHECK_EQ(box[1][0], box[0][2]);
    const nearring::FarGround fg = nearring::farGroundOf(ours, two, 200);
    int told[2] = {}, wrong = 0;
    for (int y = -40; y < 60; ++y)
        for (int x = 0; x < 140; ++x) {
            const outskirts::FarPoint p = fg.at(x, y);
            if (std::isfinite(p.water)) {
                const int k = p.water > 2.0f ? 1 : 0;
                ++told[k], wrong += p.box != box[k] ? 1 : 0;
            } else {
                wrong += p.box != outskirts::FarPoint{}.box ? 1 : 0;
            }
        }
    CHECK(told[0] > 1000 && told[1] > 1000);
    CHECK_EQ(wrong, 0);
}

// 3.0.24-beta.81 (R-S6D2VR, izlude: «у нас тут с высотами есть проблемы»: its land neighbours lowered 65-80 by the
// medians - a sea's map's is its sea's bed - prt_fild08's sea 82 under izlude's, its coast a slab with a cliff): one
// sea between two maps - both wet by the seam facing the other - by their waters; else by their dry land's medians
TEST(near_ring_a_lift_by_one_sea_or_the_dry_land) {
    // ours: a sea's map - its west half's bed at 80 under its water at 45, its east half land at 0 (up is -y)
    gnd::Ground ours = flat(40, 40, 0.0f, "sand.bmp", 200);
    for (int j = 0; j < 40; ++j)
        for (int i = 0; i < 30; ++i)
            for (float& v : ours.cells[size_t(j * 40 + i)].h) v = 80.0f;
    // west of it a field: its land at -30, its east strip its sea's bed at 60 under its water at 47
    gnd::Ground field = flat(40, 40, -30.0f, "grass.bmp", 200);
    for (int j = 0; j < 40; ++j)
        for (int i = 34; i < 40; ++i)
            for (float& v : field.cells[size_t(j * 40 + i)].h) v = 60.0f;
    CHECK(std::fabs(nearring::liftOf(ours, field, true, 45.0f, true, 47.0f, -80.0f, 0.0f) - (-2.0f)) < 1e-3f);
    // the same field north of ours: its sea not by the seam - by the dry land, ours at 0 and its at -30
    CHECK(std::fabs(nearring::liftOf(ours, field, true, 45.0f, true, 47.0f, 0.0f, 80.0f) - 30.0f) < 1e-3f);
    // no direction known: by the dry land as well
    CHECK(std::fabs(nearring::liftOf(ours, field, true, 45.0f, true, 47.0f) - 30.0f) < 1e-3f);
    // two dry maps: their medians as ever
    const gnd::Ground a = flat(20, 20, -10.0f, "grass.bmp", 200), b = flat(20, 20, 5.0f, "grass.bmp", 200);
    CHECK(std::fabs(nearring::liftOf(a, b, false, 0.0f, false, 0.0f, 40.0f, 0.0f) - (-15.0f)) < 1e-3f);
}

// 3.0.27-beta.58 (F124; 12 neighbours of 7 maps): a level our own map shows no water at - its file's 110 under all of
// its ground but the makers' filler (yuno_fild07, its lakes' neighbours laid 210 lower than from their own side;
// Geffen's 60) - no sea of ours: a sea's map by it by the dry land, as from its own side
TEST(near_ring_no_lift_by_a_water_ours_never_shows) {
    gnd::Ground ours = flat(40, 40, -170.0f, "rock.bmp", 200);
    gnd::Ground lakes = flat(40, 40, -90.0f, "grass.bmp", 200);
    for (int j = 0; j < 40; ++j)
        for (int i = 0; i < 20; ++i)
            for (float& v : lakes.cells[size_t(j * 40 + i)].h) v = 0.0f;  // half of it under its water at -18
    const float dry = -170.0f - -90.0f;
    CHECK(std::fabs(nearring::liftOf(ours, lakes, true, 110.0f, true, -18.0f, 80.0f, 0.0f) - dry) < 1e-3f);
    CHECK(std::fabs(nearring::liftOf(lakes, ours, true, -18.0f, true, 110.0f, -80.0f, 0.0f) + dry) < 1e-3f);
    // our filler lies as deep as its editor left it: no ground of ours
    fillerOn(ours, 0, 2, 200.0f);
    CHECK(std::fabs(nearring::liftOf(ours, lakes, true, 110.0f, true, -18.0f, 80.0f, 0.0f) - dry) < 1e-3f);
    // a pond of ours at it: one water, as before
    for (float& v : ours.cells[20 * 40 + 20].h) v = 115.0f;
    CHECK(std::fabs(nearring::liftOf(ours, lakes, true, 110.0f, true, -18.0f, 80.0f, 0.0f) - 128.0f) < 1e-3f);
}

// 3.0.27-beta.59 (F128; nif_fild01's file names a water at 100, under all its ground - 45 of 180 maps so: the sea in a
// gap between two maps taken at it, a trench 160 deep by Niflheim's river): a map's water is the level it shows
TEST(near_ring_a_water_under_all_the_ground_is_none) {
    gnd::Ground g = flat(8, 8, 0.0f, "grass.bmp", 200);
    CHECK(std::isnan(nearring::shownWater(g, true, 0, 100.0f)));
    CHECK(std::isnan(nearring::shownWater(g, false, 0, -5.0f)));
    CHECK(std::isnan(nearring::shownWater(g, true, 4, -5.0f)));  // lava
    CHECK_EQ(nearring::shownWater(g, true, 0, -5.0f), -5.0f);
    g.cells[9].h[2] = 120.0f;  // one corner under it
    CHECK_EQ(nearring::shownWater(g, true, 3, 100.0f), 100.0f);
    fillerOn(g, 0, 2, 120.0f);  // the makers' filler under it is no ground: that corner's cell among it
    CHECK(std::isnan(nearring::shownWater(g, true, 3, 100.0f)));
}

// 3.0.24-beta.87 (R-B5URTU's left: pay_fild07's river by payon's lay past three open rows and its black-and-filler
// border - its side taken for dry, its water 17 under payon's): a side's wetness by its first rows of real ground, the
// open cells, the makers' filler and the blackened edge passed over
TEST(near_ring_a_wet_side_past_its_border) {
    gnd::Ground ours = flat(40, 40, 0.0f, "riverbed.bmp", 200);  // all under its water at -15 (up is -y)
    gnd::Ground field = flat(40, 40, 30.0f, "riverbed.bmp", 200);  // its river's bed, under its water at 10
    for (int i = 0; i < 40; ++i) {
        field.cells[size_t(39 * 40 + i)].top = -1;  // its north row open
        field.cells[size_t(38 * 40 + i)].top = -1;
    }
    fillerOn(field, 0, 39, 0.0f);  // a filler's columns over all of it at first: then only its rows 36 and 37
    for (int j = 0; j < 36; ++j)
        for (int i = 0; i < 40; ++i) {
            gnd::Cell& c = field.cells[size_t(j * 40 + i)];
            c.top = 0;
            for (float& v : c.h) v = j >= 33 ? 30.0f : -20.0f;  // its river along the north side, dry land south
        }
    for (int i = 0; i < 40; ++i) field.cells[size_t(38 * 40 + i)].top = field.cells[size_t(39 * 40 + i)].top = -1;
    // the field south of ours (its north side by our south): one water by the seam - by the waters, 10 to -15
    CHECK(std::fabs(nearring::liftOf(ours, field, true, -15.0f, true, 10.0f, 0.0f, -80.0f) - (-25.0f)) < 1e-3f);
}

// 3.0.24-beta.160 (the owner 6.12 «да, делай оба пункта»: gef_fild07's copy of Geffen stood in a pit by its seam, from
// Geffen's ring the pit stayed as it was - its border not eased: the .gat's last column walked on): of 21 maps' .gat
// the last column (and row) all walked on, the one before it none - the editors' zeros: read as the one before them
TEST(near_ring_walk_of_a_gat_past_its_editors_zeros) {
    std::vector<uint8_t> gat(14 + 36 * 20, 0);
    std::memcpy(gat.data(), "GRAT", 4);
    gat[4] = 1, gat[5] = 2;
    const int32_t w = 6, h = 6;
    std::memcpy(&gat[6], &w, 4);
    std::memcpy(&gat[10], &h, 4);
    const auto type = [&gat](int x, int y, uint32_t t) {
        std::memcpy(&gat[size_t(14 + (y * 6 + x) * 20 + 16)], &t, 4);
    };
    for (int y = 0; y < 6; ++y)
        for (int x = 0; x < 6; ++x) type(x, y, x == 5 || y == 5 ? 0u : 1u);  // closed, the last column and row zeros
    std::vector<uint8_t> walk = nearring::walkOf(gat, 3, 3);
    CHECK(walk.size() == 9);
    for (const uint8_t v : walk) CHECK(v == 0);
    type(4, 1, 0);  // by the east edge, the column before the last walked on: the edge's cell walked
    type(2, 4, 0);  // and by the north edge
    walk = nearring::walkOf(gat, 3, 3);
    CHECK(walk.size() == 9 && walk[2] && walk[7] && !walk[0] && !walk[8]);
}

namespace {

// a field 40 x 30 (zoom 10, its middle at 0, 0) by a town past its east edge: its walked land west of x 26 at -30; a
// strip no one walks on x 26..29 at -30 (between the copy's two walls); the copy's floor x 30..39, rows 5..24 at +10
// (40 under the field, up is -y), its ends rows 0..4 and 25..29 at -30; the copy's models along x 27 and x 39
struct CopyField {
    gnd::Ground g = flat(40, 30, -30.0f, "grass.bmp", 200);
    std::vector<uint8_t> walk = std::vector<uint8_t>(1200, 0);
    std::vector<std::pair<float, float>> copyAt;
    CopyField() {
        g.textures.push_back("paving.bmp");
        gnd::Surface paving = g.surfaces[0];
        paving.texture = 1;
        g.surfaces.push_back(paving);
        for (int j = 0; j < 30; ++j)
            for (int i = 0; i < 40; ++i) {
                gnd::Cell& c = g.cells[size_t(j * 40 + i)];
                if (i < 26) walk[size_t(j * 40 + i)] = 1;
                if (i >= 30 && j >= 5 && j <= 24) {
                    for (float& v : c.h) v = 10.0f;
                    c.top = 1;
                }
            }
        const auto at = [](float cx, float cy) { return std::make_pair((cx - 20.0f) * 10.0f, (cy - 15.0f) * 10.0f); };
        for (int r = 4; r <= 25; r += 3) copyAt.push_back(at(27.5f, float(r) + 0.5f));  // its outer wall
        for (int r = 5; r <= 24; r += 4) copyAt.push_back(at(39.5f, float(r) + 0.5f));  // its houses by the edge
    }
    float mean(int i, int j) const {
        const gnd::Cell& c = g.cells[size_t(j * 40 + i)];
        return (c.h[0] + c.h[1] + c.h[2] + c.h[3]) * 0.25f;
    }
};

size_t count(const std::vector<uint8_t>& v) {
    size_t n = 0;
    for (const uint8_t x : v) n += x ? 1 : 0;
    return n;
}

}  // namespace

// the copy's floor: in its hull, no one walks on it, kFloorDrop under the walked land round it or more, reaching the
// map's edge - not the strip between its walls at the field's height, not a pit off the edge, not under the water
TEST(near_ring_a_copys_floor_found) {
    const CopyField f;
    const std::vector<uint8_t> floor = nearring::copyFloorOf(f.g, f.walk, false, 0.0f, f.copyAt);
    CHECK(floor.size() == 1200);
    CHECK_EQ(count(floor), size_t(200));
    CHECK(floor.size() == 1200 && floor[15 * 40 + 35] && floor[5 * 40 + 39] && !floor[15 * 40 + 28] &&
          !floor[2 * 40 + 35] && !floor[15 * 40 + 20]);
    CopyField off;  // its east columns at the field's height: the pit off the edge
    for (int j = 0; j < 30; ++j)
        for (int i = 35; i < 40; ++i)
            for (float& v : off.g.cells[size_t(j * 40 + i)].h) v = -30.0f;
    CHECK(count(nearring::copyFloorOf(off.g, off.walk, false, 0.0f, off.copyAt)) == 0);
    CHECK(count(nearring::copyFloorOf(f.g, f.walk, true, 0.0f, f.copyAt)) == 0);  // its water at 0 over the pit
    CHECK(count(nearring::copyFloorOf(f.g, f.walk, false, 0.0f, {})) == 0);     // no copy
    // its stairs' landing by it (x 28..29, rows 14..15) 15 under the field: joined to it; such a dip off it not
    CopyField stairs;
    for (int j = 14; j <= 15; ++j)
        for (int i = 28; i <= 29; ++i)
            for (float& v : stairs.g.cells[size_t(j * 40 + i)].h) v = -15.0f;
    for (float& v : stairs.g.cells[size_t(9 * 40 + 27)].h) v = -15.0f;
    const std::vector<uint8_t> withStairs = nearring::copyFloorOf(stairs.g, stairs.walk, false, 0.0f, stairs.copyAt);
    CHECK_EQ(count(withStairs), size_t(204));
    CHECK(withStairs.size() == 1200 && withStairs[14 * 40 + 28] && !withStairs[9 * 40 + 27]);
    // the models standing on it
    const std::vector<std::pair<float, float>> places = {
        {(35.5f - 20.0f) * 10.0f, 0.0f}, {(28.5f - 20.0f) * 10.0f, 0.0f}, {(39.2f - 20.0f) * 10.0f, -95.0f}};
    CHECK((nearring::onFloor(f.g, floor, places) == std::vector<size_t>{0, 2}));
}

// levelled: its corners by the field's cells beside it at theirs (a hill by its south end too), a smooth fill
// between; at the map's edge free; the rest as it was
TEST(near_ring_a_copys_floor_levelled) {
    CopyField f;
    for (int j = 0; j <= 4; ++j)
        for (int i = 26; i < 40; ++i)
            for (float& v : f.g.cells[size_t(j * 40 + i)].h) v = -50.0f;  // a hill by its south end
    const std::vector<uint8_t> floor = nearring::copyFloorOf(f.g, f.walk, false, 0.0f, f.copyAt);
    CHECK_EQ(count(floor), size_t(200));
    std::vector<float> moved;
    CHECK_EQ(nearring::levelFloor(f.g, floor, &moved), size_t(200));
    const auto cell = [&f](int i, int j) -> const gnd::Cell& { return f.g.cells[size_t(j * 40 + i)]; };
    CHECK(std::fabs(cell(30, 15).h[0] + 30.0f) < 0.01f);  // by the strip: the field's
    CHECK(std::fabs(cell(35, 5).h[0] + 50.0f) < 0.01f);   // by the hill: the hill's
    CHECK(std::fabs(cell(35, 24).h[2] + 30.0f) < 0.01f);  // by its north end: the field's
    float lo = 1e9f, hi = -1e9f;
    for (int j = 5; j <= 24; ++j)
        for (int i = 30; i < 40; ++i)
            for (const float v : cell(i, j).h) lo = std::min(lo, v), hi = std::max(hi, v);
    CHECK(lo > -50.01f && hi < -29.99f);
    CHECK(cell(39, 15).h[1] < -30.0f && cell(39, 15).h[1] > -50.0f);  // at the map's edge: between them
    CHECK(moved.size() == 1200 && moved[15 * 40 + 35] < -35.0f);      // up by most of the pit
    CHECK(moved.size() == 1200 && moved[15 * 40 + 28] == 0.0f);
    CHECK(f.mean(28, 15) == -30.0f && f.mean(35, 2) == -50.0f);
    // by the field alone: its height all over
    CopyField alone;
    CHECK_EQ(nearring::levelFloor(alone.g, floor, nullptr), size_t(200));
    float most = 0.0f;
    for (int j = 5; j <= 24; ++j)
        for (int i = 30; i < 40; ++i)
            for (const float v : alone.g.cells[size_t(j * 40 + i)].h) most = std::max(most, std::fabs(v + 30.0f));
    CHECK(most < 0.05f);
    CHECK(nearring::levelFloor(alone.g, {}, nullptr) == 0);
}

// the floor's faces their own textures (copies, named as theirs): its tops, its walls, the walls beside facing it; the
// ring's copy of the ground given the old ones back
TEST(near_ring_a_copys_floor_its_own_textures) {
    CopyField f;
    f.g.textures.push_back("wall.bmp");
    gnd::Surface wall = f.g.surfaces[0];
    wall.texture = 2;
    f.g.surfaces.push_back(wall);  // 2: the pit's walls
    for (int j = 0; j < 30; ++j) f.g.cells[size_t(j * 40 + 29)].right = 2;  // the strip's walls down to the floor
    f.g.cells[size_t(4 * 40 + 35)].front = 2;                                  // the south end's wall to it
    f.g.cells[size_t(2 * 40 + 35)].front = 2;                                  // a wall off it
    const std::vector<uint8_t> floor = nearring::copyFloorOf(f.g, f.walk, false, 0.0f, f.copyAt);
    const gnd::Ground before = f.g;
    std::vector<int32_t> originalOf;
    const std::vector<uint8_t> own = nearring::splitFloor(f.g, floor, originalOf);
    CHECK(own.size() == f.g.textures.size() && f.g.textures.size() == 5);  // paving and wall again
    CHECK(f.g.textures.size() == 5 && f.g.textures[3] == "paving.bmp" && f.g.textures[4] == "wall.bmp");
    const auto texture = [&f](int32_t s) { return s < 0 ? -1 : int(f.g.surfaces[size_t(s)].texture); };
    const auto cell = [&f](int i, int j) -> const gnd::Cell& { return f.g.cells[size_t(j * 40 + i)]; };
    CHECK(own.size() == 5 && own[size_t(texture(cell(35, 15).top))]);       // the floor's top
    CHECK(own.size() == 5 && own[size_t(texture(cell(29, 15).right))]);     // the strip's wall facing it
    CHECK(own.size() == 5 && own[size_t(texture(cell(35, 4).front))]);      // the south end's wall facing it
    CHECK(own.size() == 5 && !own[size_t(texture(cell(29, 2).right))]);     // the strip's wall off it
    CHECK(own.size() == 5 && !own[size_t(texture(cell(35, 2).front))]);
    CHECK(own.size() == 5 && !own[size_t(texture(cell(20, 15).top))]);
    CHECK(originalOf.size() == f.g.surfaces.size());
    gnd::Ground ring = f.g;
    nearring::unsplit(ring, originalOf);
    bool same = true;
    for (size_t i = 0; i < ring.cells.size(); ++i)
        same = same && ring.cells[i].top == before.cells[i].top && ring.cells[i].front == before.cells[i].front &&
               ring.cells[i].right == before.cells[i].right;
    CHECK(same);
    std::vector<int32_t> none;
    gnd::Ground plain = before;
    CHECK(nearring::splitFloor(plain, std::vector<uint8_t>(1200, 0), none).empty());
    CHECK(plain.surfaces.size() == before.surfaces.size());
}

// 3.0.27-beta.8 (the landing rule: a neighbour's painted border past its portal over ours): the owner of the merged
// grid's cell under a place of our world - a neighbour's model there drawn on its own cells alone
TEST(near_ring_owner_at) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);  // x -100 .. 100 (world units)
    const gnd::Ground a = flat(20, 20, -30.0f, "a.bmp", 10);         // 5 cells over ours on the east: x 50 .. 250
    const nearring::Merged m = nearring::merge(ours, {{&a, 30.0f, 0.0f, 0.0f}});
    CHECK_EQ(nearring::ownerAt(m, ours, 0.0f, 0.0f), -1);
    CHECK_EQ(nearring::ownerAt(m, ours, 75.0f, 0.0f), -1);    // a's cell under ours: ours
    CHECK_EQ(nearring::ownerAt(m, ours, 105.0f, 0.0f), 0);    // a's own
    CHECK_EQ(nearring::ownerAt(m, ours, 105.0f, 150.0f), -2); // off the grid
}

// 3.0.27-beta.8 (the landing rule: the seam meets a neighbour's walked land, eased wider): the stitch tells each merged
// cell's change of height (+y down) - its models moved with it; cellOf finds a place's cell
TEST(near_ring_stitch_tells_the_moves) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground east = flat(20, 20, -40.0f, "grass.bmp", 200);  // 40 over ours (up is -y)
    nearring::Merged m = nearring::merge(ours, {{&east, 40.0f, 0.0f, 0.0f}});
    std::vector<float> moved;
    nearring::stitch(m, 8, &moved);
    CHECK_EQ(moved.size(), m.g.cells.size());
    CHECK(std::fabs(moved[5 * 40 + 5]) < 1e-4f);  // ours
    CHECK(moved[5 * 40 + 21] > 20.0f);            // by the seam: down towards ours
    CHECK(std::fabs(moved[5 * 40 + 30]) < 1e-4f); // past the band
    const float mean = (at(m, 21, 5).h[0] + at(m, 21, 5).h[1] + at(m, 21, 5).h[2] + at(m, 21, 5).h[3]) / 4;
    CHECK(std::fabs(mean - (-40.0f + moved[5 * 40 + 21])) < 1e-3f);  // the cell's mean moved by it
    CHECK_EQ(nearring::cellOf(m, ours, 115.0f, -45.0f), long(5 * 40 + 21));  // x 115: cell 21, z -45: row 5
    CHECK_EQ(nearring::cellOf(m, ours, 115.0f, 250.0f), -1L);
}

// 3.0.27-beta.42 (R-B5FYPU: Payon placed by its bridge over pay_fild01's river - the landing stitch sank its bank
// into the river from the field's edge, the bridge's end over the water): a piece held is not stitched, its ground as
// placed; the others eased as before
TEST(near_ring_stitch_leaves_the_held) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground east = flat(20, 20, -40.0f, "grass.bmp", 200);
    const gnd::Ground north = flat(20, 20, -40.0f, "grass.bmp", 200);
    nearring::Merged m = nearring::merge(ours, {{&east, 40.0f, 0.0f, 0.0f}, {&north, 0.0f, 40.0f, 0.0f}});
    CHECK(m.ox == 0 && m.oy == 0 && m.g.width == 40 && m.g.height == 40);
    std::vector<float> moved;
    const std::vector<uint8_t> held = {1, 0};
    nearring::stitch(m, 8, &moved, &held);
    CHECK(std::fabs(at(m, 20, 5).h[0] + 40.0f) < 1e-4f);  // the held one's corner on the seam: its own
    CHECK(std::fabs(at(m, 22, 5).h[3] + 40.0f) < 1e-4f);
    CHECK(std::fabs(moved[5 * 40 + 21]) < 1e-6f);
    CHECK(at(m, 5, 22).h[0] > -20.0f && at(m, 5, 22).h[0] < 0.0f);  // the other one eased
    CHECK(moved[22 * 40 + 5] > 10.0f);
    nearring::Merged plain = nearring::merge(ours, {{&east, 40.0f, 0.0f, 0.0f}, {&north, 0.0f, 40.0f, 0.0f}});
    nearring::stitch(plain, 8);  // none held: both
    CHECK(at(plain, 22, 5).h[0] > -20.0f && at(plain, 22, 5).h[0] < 0.0f);
}

// 3.0.27-beta.44 (Payon's river by pay_fild01, TestHD 22.12: a straight strip of pebble bed just under the water -
// the field held as placed by its bridge, the next one beside it stitched down to our bed: 15 apart between them): the
// held one's bed under its water eased to our edge as the others, all of it under the water still; its land and the
// bed by its shore as placed, its models too
TEST(near_ring_stitch_eases_the_held_under_its_water) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "bed.bmp", 200);  // under the water at -15 (up is -y)
    gnd::Ground east = flat(20, 20, -14.0f, "pebble.bmp", 200);   // its bed a unit under it
    for (int y = 0; y < 20; ++y)
        for (int x = 14; x < 20; ++x)
            for (float& v : east.cells[size_t(y * 20 + x)].h) v = -40.0f;  // its bank
    const std::vector<uint8_t> held = {1};
    const std::vector<float> levels = {-15.0f};
    nearring::Merged m = nearring::merge(ours, {{&east, 40.0f, 0.0f, 0.0f}});
    std::vector<float> moved;
    nearring::stitch(m, 16, &moved, &held, &levels);
    CHECK(std::fabs(at(m, 20, 5).h[0]) < 1e-3f);                              // met by our bed at the seam
    CHECK(at(m, 25, 5).h[0] < -1.0f && at(m, 25, 5).h[0] > -13.0f);          // on its way
    CHECK(at(m, 33, 5).h[0] > -14.1f && at(m, 33, 5).h[0] < -12.5f);         // a cell off its bank: all but as placed
    CHECK(std::fabs(at(m, 35, 5).h[0] + 40.0f) < 1e-4f);                      // its bank as placed
    bool wet = true, still = true;
    for (int y = 0; y < 20; ++y)
        for (int x = 20; x < 34; ++x)
            for (const float v : at(m, x, y).h) wet = wet && v > -15.0f;
    for (const float v : moved) still = still && v == 0.0f;
    CHECK(wet);
    CHECK(still);  // its models as placed (its bridge)
    // our edge over the water: its bed up to the water's edge at the most
    const gnd::Ground bank = flat(20, 20, -30.0f, "grass.bmp", 200);
    nearring::Merged dry = nearring::merge(bank, {{&east, 40.0f, 0.0f, 0.0f}});
    nearring::stitch(dry, 16, nullptr, &held, &levels);
    CHECK(at(dry, 20, 5).h[0] > -15.0f && at(dry, 20, 5).h[0] <= -14.0f + 1e-3f);
    // no water of its own: as placed
    const std::vector<float> none = {std::nanf("")};
    nearring::Merged plain = nearring::merge(ours, {{&east, 40.0f, 0.0f, 0.0f}});
    nearring::stitch(plain, 16, nullptr, &held, &none);
    CHECK(std::fabs(at(plain, 20, 5).h[0] + 14.0f) < 1e-4f);
}

// 3.0.27-beta.59 (offline, Payon looking south over its river: a green bar one cell wide, dead straight, 24 long -
// pay_fild01, held by its bridge, its bed's last row by pay_fild07's bank: the seam between those two eased halfway
// between their waters, 2.6 apart, a unit over the held one's, and so taken for its land and left; the bank beside it
// stitched down to our bed): what was bed as placed is bed to the stitch, however the ease between two raised it
TEST(near_ring_stitch_a_held_bed_the_ease_between_two_raised) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "bed.bmp", 200);
    const gnd::Ground bed = flat(20, 10, 15.0f, "pebble.bmp", 200);    // held, 30 under its water
    const gnd::Ground bank = flat(20, 10, -40.0f, "grass.bmp", 200);  // the next one north of it: its land
    const std::vector<float> levels = {-15.0f, -17.6f};
    const std::vector<uint8_t> held = {1, 0};
    const auto lay = [&](bool told) {
        nearring::Merged m = nearring::merge(ours, {{&bed, 40.0f, -10.0f, 0.0f}, {&bank, 40.0f, 10.0f, 0.0f}});
        const std::vector<uint8_t> beds = nearring::bedCorners(m, levels);
        nearring::easeBetween(m, 16, levels, {0, 0});
        nearring::stitch(m, 16, nullptr, &held, &levels, told ? &beds : nullptr);
        return m;
    };
    const nearring::Merged m = lay(true), old = lay(false);
    CHECK_EQ(int(m.owner[5 * 40 + 25]), 0);
    CHECK_EQ(int(m.owner[15 * 40 + 25]), 1);
    CHECK(at(old, 22, 9).h[2] < -16.0f && at(old, 22, 10).h[0] > -1.0f);  // the bar, the bank beside it at our bed
    float over = 0.0f, apart = 0.0f;
    for (int x = 20; x < 30; ++x) {
        for (int y = 0; y < 10; ++y)
            for (const float v : at(m, x, y).h) over = std::max(over, levels[0] - v);  // up is -y
        for (int k = 0; k < 2; ++k) apart = std::max(apart, std::fabs(at(m, x, 9).h[2 + k] - at(m, x, 10).h[k]));
    }
    CHECK_EQ(over, 0.0f);
    CHECK(apart < 1.0f);  // one height on the seam
    // its corners as merged: the bits of those under its water, none with no water of its own
    const nearring::Merged raw = nearring::merge(ours, {{&bed, 40.0f, -10.0f, 0.0f}, {&bank, 40.0f, 10.0f, 0.0f}});
    const std::vector<uint8_t> beds = nearring::bedCorners(raw, levels);
    CHECK_EQ(beds.size(), raw.g.cells.size());
    CHECK_EQ(int(beds[5 * 40 + 25]), 15);
    CHECK_EQ(int(beds[15 * 40 + 25]), 0);
    CHECK_EQ(int(beds[5 * 40 + 5]), 0);  // ours are not asked
    CHECK_EQ(int(nearring::bedCorners(raw, {std::nanf(""), 0.0f})[5 * 40 + 25]), 0);
}

// 3.0.27-beta.16 (RO Classic+ idea 21: «соседние карты за краем и в обычном виде»): the ring in the 3D view always,
// in the game's own view by [view3d] near_maps_normal; the third mesh there - the ring's - only while the ring is drawn
// (a map indoors keeps its rooms' walls and ceilings to the 3D view)
TEST(near_ring_in_the_game_view_by_its_switch) {
    CHECK(nearring::ringInView(true, false));
    CHECK(nearring::ringInView(false, true));
    CHECK(!nearring::ringInView(false, false));
    CHECK(nearring::outskirtsInView(true, true, false, false));   // the 3D view outdoors: as before
    CHECK(nearring::outskirtsInView(true, false, true, false));   // indoors, its rooms' walls and ceilings
    CHECK(!nearring::outskirtsInView(true, false, false, true));  // indoors, none
    CHECK(nearring::outskirtsInView(false, true, false, true));   // the game's view: with the ring drawn
    CHECK(!nearring::outskirtsInView(false, true, false, false));
    CHECK(!nearring::outskirtsInView(false, false, true, false));  // never those there
    // 3.0.27-beta.96 (F223): «Своя земля» off - read for the ring while the neighbours are wanted, in the ring's
    // views; without them for the land alone, in the 3D view, where the card draws it
    CHECK(nearring::aloneInView(true, true, true, false, true));
    CHECK(nearring::aloneInView(true, false, true, false, false));  // (the ring's wait for the card its own)
    CHECK(nearring::aloneInView(true, false, false, true, true));   // [view3d] near_maps_normal
    CHECK(!nearring::aloneInView(true, false, false, false, true));
    CHECK(nearring::aloneInView(false, true, true, false, true));
    CHECK(!nearring::aloneInView(false, true, false, true, true));  // the game's own view keeps its black
    CHECK(!nearring::aloneInView(false, true, true, false, false));
    CHECK(!nearring::aloneInView(false, false, true, false, true));
}

// 3.0.27-beta.45 (alberta's docks, izlude's south, izlu2dun on TestHD 22.12: with the neighbours in the game's own view
// the sea ended at the map's edge in a straight line, the bed bare past it - the sea there was the 3D view's alone):
// the sea past the edges wherever the land past them is, on a map under the sky
TEST(near_ring_the_sea_past_the_edges_in_the_game_view_too) {
    CHECK(nearring::seaPastInView(true, true, false));    // the 3D view: as before, a ring or none
    CHECK(nearring::seaPastInView(true, true, true));
    CHECK(nearring::seaPastInView(false, true, true));    // the game's own view: with the ring drawn
    CHECK(!nearring::seaPastInView(false, true, false));  // none: the game's black past the edge
    CHECK(!nearring::seaPastInView(true, false, false));  // indoors never
    CHECK(!nearring::seaPastInView(false, false, true));
}

// 3.0.27-beta.19 (the owner 17.12 «посмотри склейку по мсп, там проблемы»: cliffs where two neighbours meet): ours
// west, A east of it 40 over ours, B north of A 20 under ours - their seam (y 20, x 21..40) to the middle of them,
// each one's change carried into it over `cells`, ours as it was
TEST(near_ring_between_two_neighbours_eased) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(20, 20, -40.0f, "grass.bmp", 200), b = flat(20, 20, 20.0f, "grass.bmp", 200);
    nearring::Merged m = nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}});
    const float none = std::nanf("");
    std::vector<float> moved(m.g.cells.size(), 0.0f);
    const size_t eased = nearring::easeBetween(m, 8, {none, none}, {0, 0}, &moved);
    CHECK(eased > 0);
    CHECK(std::fabs(at(m, 30, 19).h[2] + 10.0f) < 1e-3f);  // A's corner on the seam (30, 20): -10, the middle
    CHECK(std::fabs(at(m, 30, 20).h[0] + 10.0f) < 1e-3f);  // B's there too
    CHECK(std::fabs(at(m, 30, 15).h[2] + 25.0f) < 1e-3f);  // A's at (30, 16), 4 off: half its change
    CHECK(std::fabs(at(m, 30, 11).h[0] + 40.0f) < 1e-3f);  // 9 off (30, 11): its own
    CHECK(std::fabs(at(m, 30, 23).h[2] - 5.0f) < 1e-3f);   // B's at (30, 24), 4 off: half
    CHECK(std::fabs(at(m, 30, 30).h[0] - 20.0f) < 1e-3f);  // its own
    CHECK(std::fabs(at(m, 5, 5).h[0]) < 1e-4f && std::fabs(at(m, 19, 19).h[3]) < 1e-4f);  // ours
    CHECK(moved[size_t(19) * size_t(m.g.width) + 30] > 10.0f);  // A's cell by the seam: down (+y)
    CHECK(moved[size_t(20) * size_t(m.g.width) + 30] < -10.0f); // B's: up
    CHECK(std::fabs(moved[size_t(5) * size_t(m.g.width) + 30]) < 1e-4f);
}

// a bump of A's by the seam stays a bump over the land eased round it
TEST(near_ring_between_keeps_the_relief) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    gnd::Ground a = flat(20, 20, -40.0f, "grass.bmp", 200);
    const gnd::Ground b = flat(20, 20, 20.0f, "grass.bmp", 200);
    a.cells[size_t(17) * 20 + 10].h[3] -= 6.0f;  // a's cell (10, 17): its corner (11, 18) 6 higher - (31, 18) merged
    nearring::Merged m = nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}});
    const float none = std::nanf("");
    nearring::easeBetween(m, 8, {none, none}, {0, 0});
    CHECK(std::fabs((at(m, 30, 17).h[3] - at(m, 32, 17).h[3]) + 6.0f) < 1e-3f);  // (31, 18) over (33, 18) by 6
}

// B a sea - its corners under its water at 10 kept under it: its bed up to 11 at the most. 3.0.27-beta.21 (.20's
// census: by the portals gef_fild09|10 58 apart in gef_fild03's ring, prt_fild02|06 43, izlude|prt_fild08 30 - the
// middle over the sea's water, the sea's side held under it, the dry one only halfway down): they meet where the
// water lets them both - A dry, without water of its own, down to B's shore at 11, B's bed up to it
TEST(near_ring_between_a_sea_kept_under_its_water) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(20, 20, -20.0f, "grass.bmp", 200), b = flat(20, 20, 30.0f, "sand.bmp", 200);
    nearring::Merged m = nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}});
    nearring::easeBetween(m, 8, {std::nanf(""), 10.0f}, {0, 0});
    CHECK(std::fabs(at(m, 30, 19).h[2] - 11.0f) < 1e-3f);  // A's: down to B's shore, one under its water
    CHECK(std::fabs(at(m, 30, 20).h[0] - 11.0f) < 1e-3f);  // B's: under its water still - no step between
    CHECK(std::fabs(at(m, 30, 15).h[2] + 4.5f) < 1e-3f);   // A's 4 off: half its change of 31
    CHECK(std::fabs(at(m, 30, 22).h[0] - 13.97f) < 1e-2f); // B's 2 off: 30 - 19 x (1 - smooth(2/8))
    CHECK(at(m, 30, 25).h[0] > 11.0f && at(m, 30, 25).h[0] < 30.0f);  // 5 off: 24.0
}

// A dry with its own water at 0 under it (its land never under it: -1 at the most), B a sea under its water at 10:
// no height both keep to. 3.0.27-beta.28 (TestHD 17.12 on .27: south of Geffen gef_fild07's and gef_fild00's corners
// 52 over gef_fild09's lake, a straight wall each - each side as far as its own water let it, 51 apart): they meet at
// A's water's edge, -1 - B's bed up out of its water there, its shore
TEST(near_ring_between_two_waters_apart) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(20, 20, -20.0f, "grass.bmp", 200), b = flat(20, 20, 30.0f, "sand.bmp", 200);
    nearring::Merged m = nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}});
    nearring::easeBetween(m, 8, {0.0f, 10.0f}, {0, 0});
    CHECK(std::fabs(at(m, 30, 19).h[2] + 1.0f) < 1e-3f);  // A's: over its own water still
    CHECK(std::fabs(at(m, 30, 20).h[0] + 1.0f) < 1e-3f);  // B's: up to it - no step between
    CHECK(std::fabs(at(m, 30, 22).h[0] - 3.84f) < 1e-2f); // B's 2 off: 30 - 31 x (1 - smooth(2/8)), out of its water
    CHECK(at(m, 30, 25).h[0] > 10.0f && at(m, 30, 25).h[0] < 30.0f);  // 5 off: under its water again
    CHECK(std::fabs(at(m, 30, 30).h[0] - 30.0f) < 1e-4f);  // 10 off: its own
}

// 3.0.27-beta.28 (prt_gld's ring by the census: prt_fild06's edge row its sea's bed at 102, its shore behind at 76-82
// under prt_fild02's meadow 50 over its water - the bed's change carried inland lifted the shore over the seam): where
// two waters keep no height between them no corner carried past the height they meet at
TEST(near_ring_between_two_waters_apart_no_ridge) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(20, 20, -20.0f, "grass.bmp", 200);
    gnd::Ground b = flat(20, 20, 8.0f, "sand.bmp", 200);  // B's shore at 8: 2 over its water at 10
    for (int i = 0; i < 20; ++i)
        for (float& v : b.cells[size_t(i)].h) v = 30.0f;  // its edge row (y 0, by A) its sea's bed
    nearring::Merged m = nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}});
    nearring::easeBetween(m, 8, {0.0f, 10.0f}, {0, 0});
    CHECK(std::fabs(at(m, 30, 20).h[0] + 1.0f) < 1e-3f);  // B's bed by the seam: up to A's water's edge, -1
    for (int y = 21; y < 30; ++y)  // its shore behind: never over that (up is -y), its own 8 at the most below it
        for (int k = 0; k < 4; ++k) CHECK(at(m, 30, y).h[k] >= -1.0f - 1e-3f);
    CHECK(std::fabs(at(m, 30, 30).h[0] - 8.0f) < 1e-4f);  // past the reach: its own
}

// 3.0.27-beta.28 (Geffen's ring: gef_fild13's water at 59.5, gef_fild09's at 60 - its bed brought up to gef_fild13's
// shore raised a strip of land along the seam, bright stripes in the water off it where gef_fild13's shore and its
// water took turns by the seam): two waters kApartWall apart or less. 3.0.27-beta.29 (the census 17.12: there each
// side as far as its own water let it - gef_fild13's land 25 over gef_fild09's lake, a straight bank along the seam):
// they meet halfway between their waters - A's shore 1.5 under its water at 0, B's bed 1.5 over its own at 3
TEST(near_ring_between_two_waters_a_little_apart) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(20, 20, -20.0f, "grass.bmp", 200), b = flat(20, 20, 30.0f, "sand.bmp", 200);
    nearring::Merged m = nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}});
    nearring::easeBetween(m, 8, {0.0f, 3.0f}, {0, 0});  // A's shore at -1, B's bed at 4 at the least: 5 apart
    CHECK(std::fabs(at(m, 30, 19).h[2] - 1.5f) < 1e-3f);  // A's: down to halfway - no step between
    CHECK(std::fabs(at(m, 30, 20).h[0] - 1.5f) < 1e-3f);  // B's: up to it
    for (int y = 10; y < 20; ++y)  // no corner of A's carried past that, nor of B's
        for (int k = 0; k < 4; ++k) CHECK(at(m, 30, y).h[k] <= 1.5f + 1e-3f);
    for (int y = 20; y < 30; ++y)
        for (int k = 0; k < 4; ++k) CHECK(at(m, 30, y).h[k] >= 1.5f - 1e-3f);
    CHECK(at(m, 30, 22).h[0] > 3.0f);  // B's 2 off under its water again: 30 - 28.5 x (1 - smooth(2/8))
}

// 3.0.27-beta.29 (the census 17.12, Geffen's ring: gef_fild13's shore by the seam at its water's edge, gef_fild09's
// lake bed 20 deep - where gef_fild13's corners were a little under its water the middle pulled them 10 down, where a
// little over it they stayed: teeth along the seam): both under their waters - they meet at the shallower one's,
// the deeper bed up to it (under every water there still)
TEST(near_ring_between_two_wet_sides_keep_the_shore) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(20, 20, 2.0f, "grass.bmp", 200), b = flat(20, 20, 30.0f, "sand.bmp", 200);
    nearring::Merged m = nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}});
    nearring::easeBetween(m, 8, {0.0f, 0.5f}, {0, 0});  // A's shore 2 under its water, B's bed 29.5 under its own
    CHECK(std::fabs(at(m, 30, 19).h[2] - 2.0f) < 1e-3f);  // A's: as it was
    CHECK(std::fabs(at(m, 30, 20).h[0] - 2.0f) < 1e-3f);  // B's: up to it
    CHECK(std::fabs(at(m, 30, 15).h[2] - 2.0f) < 1e-3f);  // A's 4 off: as it was
    // a shore at its water's edge, 0.6 under it: kKeepWet under every water at the least - 1.5
    nearring::Merged m2 = nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}});
    nearring::easeBetween(m2, 8, {1.4f, 0.5f}, {0, 0});
    CHECK(std::fabs(at(m2, 30, 19).h[2] - 2.4f) < 1e-3f);  // under A's 1.4 by 1
    CHECK(std::fabs(at(m2, 30, 20).h[0] - 2.4f) < 1e-3f);
}

// 3.0.27-beta.57 (F106, yuno_fild07 on TestHD 22.12: a light still wave 200 high over the lake where ein_fild07 and
// yuno_fild11 meet - both beds eased under the lower water, the higher one's surface led down over them): two waters
// further than kWatersApart apart - A's bed up out of its water by the seam, a bank kBankOver over it, B's ground up
// to that, its lake at the foot
TEST(near_ring_between_two_waters_far_apart_a_bank) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(20, 20, 18.0f, "sand.bmp", 200), b = flat(20, 20, 220.0f, "sand.bmp", 200);
    nearring::Merged m = nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}});
    std::vector<float> moved(m.g.cells.size(), 0.0f);
    nearring::easeBetween(m, 8, {0.0f, 200.0f}, {0, 0}, &moved);
    const float crest = -nearring::kBankOver;  // up is -y: over A's water at 0
    CHECK(std::fabs(at(m, 30, 19).h[2] - crest) < 1e-3f);  // A's on the seam
    CHECK(std::fabs(at(m, 30, 20).h[0] - crest) < 1e-3f);  // B's too - no step between
    CHECK(std::fabs(at(m, 30, 15).h[2] - 7.0f) < 1e-3f);   // A's 4 off: half its change of 22, under its water again
    CHECK(std::fabs(at(m, 30, 23).h[2] - 108.0f) < 1e-3f);  // B's 4 off: half its change of 224, the cliff
    CHECK(std::fabs(at(m, 30, 11).h[0] - 18.0f) < 1e-4f);  // past the reach: their own
    CHECK(std::fabs(at(m, 30, 30).h[0] - 220.0f) < 1e-4f);
    for (int y = 0; y < 40; ++y)
        for (int x = 20; x < 40; ++x)
            for (const float v : at(m, x, y).h) CHECK(v >= crest - 1e-3f);  // no corner carried over the bank
    CHECK(moved[size_t(19) * size_t(m.g.width) + 30] < 0.0f);  // A's models by the seam up with their bed
    CHECK(std::fabs(at(m, 19, 10).h[1]) < 1e-4f);              // ours as it was
}

// ... kWatersApart or less apart (a river down from one map to the next, a sea a little lower): as before, both beds
// under both waters, one surface led down over them - a bank there would dam it
TEST(near_ring_between_two_waters_less_apart_no_bank) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(20, 20, 18.0f, "sand.bmp", 200);
    const gnd::Ground b = flat(20, 20, nearring::kWatersApart + 20.0f, "sand.bmp", 200);
    nearring::Merged m = nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}});
    nearring::easeBetween(m, 8, {0.0f, nearring::kWatersApart}, {0, 0});
    const float under = nearring::kWatersApart + 1.0f;
    CHECK(std::fabs(at(m, 30, 19).h[2] - under) < 1e-3f && std::fabs(at(m, 30, 20).h[0] - under) < 1e-3f);
    nearring::Merged far = nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}});
    nearring::easeBetween(far, 8, {0.0f, nearring::kWatersApart + 1.0f}, {0, 0});
    CHECK(std::fabs(at(far, 30, 19).h[2] + nearring::kBankOver) < 1e-3f);
}

// ... the bank goes on along the lower map's shore too, by the two maps' waters and not by the ground at each point
// (lhz_fild02's ring, ein_fild08 by lhz_fild03: the ground across 85 to 46 under the higher water, a bank a few cells
// long in the middle of the stream and the water round it); where that map's land stands over it, their middle
TEST(near_ring_between_two_waters_far_apart_along_the_shore) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(20, 20, 18.0f, "sand.bmp", 200);
    gnd::Ground b = flat(20, 20, 220.0f, "sand.bmp", 200);
    for (int y = 0; y < 20; ++y)
        for (int x = 8; x < 20; ++x)
            for (float& v : b.cells[size_t(y) * 20 + size_t(x)].h) v = x < 14 ? 50.0f : -60.0f;  // shore, hill
    nearring::Merged m = nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}});
    nearring::easeBetween(m, 8, {0.0f, 200.0f}, {0, 0});
    const float crest = -nearring::kBankOver;
    CHECK(std::fabs(at(m, 24, 19).h[2] - crest) < 1e-3f);          // by its lake
    CHECK(std::fabs(at(m, 31, 19).h[2] - crest) < 1e-3f);          // by its shore, 50 under A's water
    CHECK(std::fabs(at(m, 37, 19).h[2] - (18.0f - 60.0f) * 0.5f) < 1e-3f);  // by its hill: halfway to it
    for (int x = 21; x < 40; ++x)  // (at x 20 ours: the stitch's)
        for (int k = 2; k < 4; ++k) CHECK(at(m, x, 19).h[k] <= crest + 1e-3f);  // A's water nowhere to the seam
}

// 3.0.27-beta.29 (the census 17.12: gef_fild09's edge column at 80 by its shore at 60, its level - the corners of one
// grid point a little under and a little over the water, one held under it, one carried 40 up: a crack in the piece):
// a grid point's corners kept to the same side of the water - under it or over it by their mean
TEST(near_ring_between_one_point_one_side_of_the_water) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(20, 20, -20.0f, "grass.bmp", 200);
    gnd::Ground b = flat(20, 20, 30.0f, "sand.bmp", 200);
    // B's point (11, 1) - merged (31, 21), 1 off the seam: its west cells' corners 8 (over its water at 10), its east
    // ones' 13 (under it) - their mean 10.5, under it
    b.cells[size_t(0) * 20 + 10].h[3] = 8.0f, b.cells[size_t(1) * 20 + 10].h[1] = 8.0f;
    b.cells[size_t(0) * 20 + 11].h[2] = 13.0f, b.cells[size_t(1) * 20 + 11].h[0] = 13.0f;
    nearring::Merged m = nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}});
    nearring::easeBetween(m, 8, {std::nanf(""), 10.0f}, {0, 0});
    const float west = at(m, 30, 21).h[1], east = at(m, 31, 21).h[0];
    CHECK(std::fabs(west - east) <= 5.0f + 1e-3f);  // 5 apart as they were at the most - no crack
    CHECK(east >= 11.0f - 1e-3f);                    // the bed under the water still
    CHECK(west >= 8.0f - 1e-3f);                     // its corner over it not carried up out of it
}

// 3.0.27-beta.29 (the census 17.12: 2066 cells of the 74 maps' rings with their corners pulled 20 apart or more by the
// ease - gef_fild13's land by gef_fild07 down 13, by gef_fild09's lake 45, a straight cliff 50 high along the line
// halfway between the two seams): A's change carried in from both its seams, weighed by the way to each - no crease
// between them. Ours west, A east of it at -40, B north of A at 20 (their middle -10: A 30 down), C east of A at 100
// (their middle 30: A 70 down)
TEST(near_ring_between_two_seams_no_crease) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(20, 20, -40.0f, "grass.bmp", 200), b = flat(20, 20, 20.0f, "grass.bmp", 200);
    const gnd::Ground c = flat(20, 20, 100.0f, "grass.bmp", 200);
    nearring::Merged m =
        nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}, {&c, 80.0f, 0.0f, 0.0f}});
    const float none = std::nanf("");
    nearring::easeBetween(m, 8, {none, none, none}, {0, 0, 0});
    CHECK(std::fabs(at(m, 30, 19).h[2] + 10.0f) < 1e-3f);  // A's on its seam with B (30, 20): their middle
    CHECK(std::fabs(at(m, 39, 10).h[1] - 30.0f) < 1e-3f);  // on its seam with C (40, 10): theirs
    CHECK(std::fabs(at(m, 25, 5).h[0] + 40.0f) < 1e-3f);   // past both: its own
    // A's cells by the corner the two seams meet at (not on them): their corners no more than 20 apart - the way from
    // one seam's change to the other's (40) over the cells between, not at one line
    float most = 0.0f;
    for (int y = 12; y < 19; ++y)
        for (int x = 32; x < 39; ++x) {
            const gnd::Cell& cell = at(m, x, y);
            most = std::max(most, *std::max_element(cell.h, cell.h + 4) - *std::min_element(cell.h, cell.h + 4));
        }
    CHECK(most < 20.0f);
}

// a piece hung in the sky (yuno) left as it is: B fixed - no seam, A's as it was
TEST(near_ring_between_a_hung_piece_left) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(20, 20, -40.0f, "grass.bmp", 200), b = flat(20, 20, 20.0f, "grass.bmp", 200);
    nearring::Merged m = nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}});
    const float none = std::nanf("");
    CHECK_EQ(nearring::easeBetween(m, 8, {none, none}, {0, 1}), size_t(0));
    CHECK(std::fabs(at(m, 30, 19).h[2] + 40.0f) < 1e-4f && std::fabs(at(m, 30, 20).h[0] - 20.0f) < 1e-4f);
}

// 3.0.27-beta.19: a town's model over our field kept where it stands on our ground - within kSitsOn of our cell's
// corners' mean there (ours 0 at its west half, 30 deeper at its east half: up is -y); not over a cell of theirs
TEST(near_ring_a_model_sits_on_ours) {
    gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    for (int j = 0; j < 20; ++j)
        for (int i = 10; i < 20; ++i)
            for (float& v : ours.cells[size_t(j) * 20 + size_t(i)].h) v = 30.0f;
    const gnd::Ground east = flat(20, 20, 0.0f, "grass.bmp", 200);
    const nearring::Merged m = nearring::merge(ours, {{&east, 40.0f, 0.0f, 0.0f}});
    // our middle at 0: x -100..100; cell (5, 10) at x -45, z 5; cell (15, 10) at x 55
    CHECK(nearring::sitsOnOurs(m, ours, -45.0f, 4.0f, 5.0f));     // 4 under its foot: on it
    CHECK(!nearring::sitsOnOurs(m, ours, -45.0f, -15.0f, 5.0f));  // 15 over it: in the air
    CHECK(!nearring::sitsOnOurs(m, ours, -45.0f, 25.0f, 5.0f));   // 25 in it
    CHECK(nearring::sitsOnOurs(m, ours, 55.0f, 28.0f, 5.0f));     // the deep half: 30
    CHECK(!nearring::sitsOnOurs(m, ours, 55.0f, 0.0f, 5.0f));
    CHECK(!nearring::sitsOnOurs(m, ours, 150.0f, 0.0f, 5.0f));    // over east's cell
    CHECK(!nearring::sitsOnOurs(m, ours, 950.0f, 0.0f, 5.0f));    // off the grid
}

// 3.0.27-beta.19: a next map by the ring's land (its height -20 there, theirs -60): at it the ring's height, half its
// change kFarJoin / 2 in, its own kFarJoin in; a bump of its kept over the land eased round it
TEST(near_ring_the_far_maps_meet_the_ring) {
    const gnd::Ground ours = flat(10, 10, 0.0f, "grass.bmp", 200);
    gnd::Ground a = flat(40, 40, -50.0f, "grass.bmp", 200);
    a.cells[size_t(20) * 40 + 3].h[0] -= 5.0f;  // its corner (3, 20): 5 higher
    const std::vector<nearring::Piece> one = {{&a, 100.0f, 0.0f, -10.0f}};
    int ax = 0, ay = 0;
    nearring::firstCellOf(ours, one[0], ax, ay);
    const auto ring = [ax](int x, int) { return x < ax && x >= ax - 30; };  // the ring's land west of it
    const auto ringHeight = [ax](int x, int) { return x < ax && x >= ax - 30 ? -20.0f : std::nanf(""); };
    const nearring::FarGround fg = nearring::farGroundOf(ours, one, 200, ring, ringHeight);
    const int half = nearring::kFarJoin / 2;
    CHECK(std::fabs(fg.at(ax, ay + 10).height + 20.0f) < 1e-3f);           // by the ring: its height
    CHECK(std::fabs(fg.at(ax + half, ay + 10).height + 40.0f) < 1e-3f);    // half way: -60 + 40 / 2
    CHECK(std::fabs(fg.at(ax + nearring::kFarJoin + 1, ay + 10).height + 60.0f) < 1e-3f);  // its own
    // the bump at (3, 20) over (3, 22) - as far from the ring - as before; moved with the land round it
    const nearring::FarGround was = nearring::farGroundOf(ours, one, 200, ring);
    const float bump = fg.at(ax + 3, ay + 20).height, beside = fg.at(ax + 3, ay + 22).height;
    const float bumpWas = was.at(ax + 3, ay + 20).height, besideWas = was.at(ax + 3, ay + 22).height;
    CHECK(bumpWas < besideWas - 1.0f);
    CHECK(std::fabs((bump - beside) - (bumpWas - besideWas)) < 1e-3f);
    CHECK(bump - bumpWas > 30.0f);
}

// 3.0.27-beta.59 (F137; cmd_fild08's east, ein_fild07's west: plates of water over black pits by the ring's edge): the
// next map's ground laid down by the ring's lower land - a pool on the way down left out, the land on over it; a lake
// ends by a bank where its ground begins to go down; into the ring's own water it goes down with its ground
namespace {
struct FarWaters {  // a map of 40 x 40 at -60, 40 over the ring's land west of it; its water at -55 where `wet` holds
    gnd::Ground ours, a;
    std::vector<nearring::Piece> one;
    int ax = 0, ay = 0;
    FarWaters(const std::function<bool(int, int)>& wet, float bed)
        : ours(flat(10, 10, 0.0f, "grass.bmp", 200)), a(flat(40, 40, -50.0f, "grass.bmp", 200)) {
        for (int y = 0; y < 40; ++y)
            for (int x = 0; x < 40; ++x)
                for (int k = 0; k < 4; ++k)  // its corners strictly inside the bed
                    if (wet(x + (k & 1), y + (k >> 1)) && wet(x + (k & 1) - 1, y + (k >> 1) - 1))
                        a.cells[size_t(y) * 40 + size_t(x)].h[k] = bed;
        one = {{&a, 100.0f, 0.0f, -10.0f}};
        one[0].water = true, one[0].waterLevel = -45.0f;
        nearring::firstCellOf(ours, one[0], ax, ay);
    }
    // the ring's land at `height` - with its water at -22 in its rows from..to that its bed there, 8 over the water
    // past them -, over the map's first `over` columns too
    nearring::FarGround ground(float height, int from = 1, int to = 0, int over = 0) const {
        const int x0 = ax + over, y0 = ay;
        const auto ring = [x0](int x, int) { return x < x0 && x >= x0 - 30; };
        const auto ringHeight = [x0, y0, height, from, to](int x, int y) {
            if (x > x0 || x < x0 - 30) return std::nanf("");
            return from <= to && (y < y0 + from || y > y0 + to) ? -30.0f : height;
        };
        const auto ringWater = [x0, y0, from, to](int x, int y) {
            return x <= x0 && x >= x0 - 30 && y >= y0 + from && y <= y0 + to ? -22.0f : std::nanf("");
        };
        return nearring::farGroundOf(ours, one, 200, ring, ringHeight, ringWater);
    }
};
}  // namespace

TEST(near_ring_a_far_pool_on_the_way_down_left_out) {
    const auto none = [](int, int) { return false; };
    const auto pools = [](int x, int y) {
        return y >= 18 && y < 24 && ((x >= 4 && x < 10) || (x >= 24 && x < 30));
    };
    const FarWaters with(pools, -30.0f), without(none, 0.0f);
    const nearring::FarGround f = with.ground(-20.0f), plain = without.ground(-20.0f);
    const int ax = with.ax, ay = with.ay;
    CHECK(std::isfinite(with.ground(-90.0f).at(ax + 7, ay + 21).water));  // by higher land it stays
    for (int y = 17; y < 26; ++y)
        for (int x = 0; x < 14; ++x) {  // the one by the ring: none, the ground as if it never was
            const outskirts::FarPoint p = f.at(ax + x, ay + y);
            CHECK(std::isnan(p.water));
            CHECK(std::fabs(p.height - plain.at(ax + x, ay + y).height) < 0.05f);
        }
    CHECK(f.leftDry(ax + 6, ay + 20) && !f.leftDry(ax + 26, ay + 20) && !plain.leftDry(ax + 6, ay + 20));
    const outskirts::FarPoint far = f.at(ax + 27, ay + 21);  // the one past the join as it was
    CHECK(std::fabs(far.water + 55.0f) < 1e-3f && std::fabs(far.height + 40.0f) < 1e-3f);
}

TEST(near_ring_a_far_lake_ends_by_a_bank) {
    const FarWaters with([](int x, int y) { return y >= 12 && y < 28 && x >= 3 && x < 34; }, -30.0f);
    const nearring::FarGround f = with.ground(-20.0f);
    int wet = 0, banks = 0;
    for (int y = 14; y < 26; ++y)
        for (int x = 0; x < 34; ++x) {
            const outskirts::FarPoint p = f.at(with.ax + x, with.ay + y), next = f.at(with.ax + x + 1, with.ay + y);
            if (std::isnan(p.water)) {
                if (std::isnan(next.water)) continue;
                ++banks;
                CHECK(next.height < next.water - 1.0f);  // up is -y
                continue;
            }
            ++wet;
            CHECK(p.moved < nearring::kFarTilt + 0.01f);
        }
    CHECK(banks == 12 && wet > 12 * 16);
    CHECK(std::isnan(f.at(with.ax + 6, with.ay + 20).water) && f.at(with.ax + 20, with.ay + 20).height > -41.0f);
}

// gef_fild03's north east (a strip of bare ground along the ring's edge through one lake): the map under the ring too -
// its water there no end of it
TEST(near_ring_a_far_lake_under_the_ring_too_whole) {
    const FarWaters with([](int, int y) { return y >= 12 && y < 28; }, -30.0f);
    const nearring::FarGround f = with.ground(-20.0f, 5, 35, 4);
    for (int x = 4; x < 39; ++x) {
        const outskirts::FarPoint p = f.at(with.ax + x, with.ay + 20);
        CHECK(std::fabs(p.water + 55.0f) < 1e-3f && p.height > -41.0f);
        CHECK(!f.leftDry(with.ax + x, with.ay + 20));
    }
    CHECK(f.dried.empty());
    // the ring's land dry there: the lake left out by it, whatever lies under the ring
    const nearring::FarGround dry = with.ground(-20.0f, 1, 0, 4);
    CHECK(dry.leftDry(with.ax + 5, with.ay + 20) && !dry.leftDry(with.ax + 1, with.ay + 20));
    CHECK(std::isnan(dry.at(with.ax + 8, with.ay + 20).water));
}

// gef_fild01's north west, lighthalzen's river: its shore laid down under the ring's water - the lake behind it joined
TEST(near_ring_a_far_lake_past_a_shore_under_the_rings_water) {
    const FarWaters with([](int x, int y) { return y >= 12 && y < 28 && x >= 5 && x < 34; }, -30.0f);
    const nearring::FarGround f = with.ground(0.0f, 5, 35);  // the ring's bed 22 under its water
    CHECK(f.underRing(with.ax + 1, with.ay + 20) && f.underRing(with.ax + 3, with.ay + 20));
    CHECK(!f.underRing(with.ax + 12, with.ay + 20) && !f.underRing(with.ax + 1, with.ay + 39));  // the lake; dry land
    CHECK(f.dried.empty());
    for (int x = 6; x < 33; ++x) CHECK(std::isfinite(f.at(with.ax + x, with.ay + 20).water));
    // a shore over the ring's water: the lake ends behind it
    const nearring::FarGround over = with.ground(-20.0f, 5, 35);
    CHECK(over.sunk.empty() || !over.underRing(with.ax + 3, with.ay + 20));
    CHECK(over.leftDry(with.ax + 6, with.ay + 20) && !over.leftDry(with.ax + 24, with.ay + 20));
    CHECK(with.ground(0.0f, 0, 3).leftDry(with.ax + 6, with.ay + 20));  // the ring's water far along its edge
}

TEST(near_ring_a_far_river_into_the_rings_water) {
    const auto rivers = [](int x, int y) { return x < 34 && ((y >= 10 && y < 14) || (y >= 26 && y < 30)); };
    const FarWaters with(rivers, -30.0f);
    const nearring::FarGround f = with.ground(-20.0f, 9, 15);  // the first alone
    for (int x = 0; x < 30; ++x) {
        CHECK(std::isfinite(f.at(with.ax + x, with.ay + 12).water));
        const bool dry = std::isnan(f.at(with.ax + x, with.ay + 28).water);
        CHECK(x < 11 ? dry : x > 17 ? !dry : true);
    }
    CHECK(f.at(with.ax + 2, with.ay + 12).moved > 5.0f);
}

// 3.0.27-beta.19: a town's model where our hidden copy of it stood - of its file within kTwinAt each way
TEST(near_ring_a_model_where_our_copy_stood) {
    const std::map<std::string, std::vector<std::pair<float, float>>> hidden = {
        {"wall.rsm", {{10.0f, 20.0f}, {100.0f, 20.0f}}}, {"tower.rsm", {{50.0f, 50.0f}}}};
    CHECK(nearring::twinAt(hidden, "wall.rsm", 15.0f, 25.0f));     // 5 off
    CHECK(nearring::twinAt(hidden, "wall.rsm", 108.0f, 12.0f));    // 8 off the second
    CHECK(!nearring::twinAt(hidden, "wall.rsm", 25.0f, 20.0f));    // 15 off
    CHECK(!nearring::twinAt(hidden, "tower.rsm", 15.0f, 25.0f));   // not where a tower stood
    CHECK(!nearring::twinAt(hidden, "gate.rsm", 10.0f, 20.0f));    // no copy of its file
}

// 3.0.27-beta.20: a copy's piece of the field's own - no model of the town of its file within kOwnPiece (Geffen's fields:
// the gate wall on the pit's rim 50 off the town's west wall); a town's model by such a piece kept - within kOwnPiece
TEST(near_ring_a_copy_piece_its_own) {
    const std::map<std::string, std::vector<std::pair<float, float>>> town = {{"wall.rsm", {{770.0f, 30.0f}}}};
    CHECK(nearring::twinAt(town, "wall.rsm", 785.0f, 30.0f, nearring::kOwnPiece));    // 15 off: the town's own there
    CHECK(!nearring::twinAt(town, "wall.rsm", 720.0f, 30.0f, nearring::kOwnPiece));   // 50 off: the field's own
    CHECK(!nearring::twinAt(town, "tower.rsm", 770.0f, 30.0f, nearring::kOwnPiece));  // no such file in the town
    const std::vector<std::pair<float, float>> rim = {{720.0f, 30.0f}, {720.0f, -50.0f}};
    CHECK(nearring::nearAny(rim, 718.0f, 28.9f, nearring::kOwnPiece));   // a tree of the town in the gate's tower
    CHECK(nearring::nearAny(rim, 734.0f, -44.5f, nearring::kOwnPiece));  // 14 off the other
    CHECK(!nearring::nearAny(rim, 745.0f, 30.0f, nearring::kOwnPiece));  // 25 behind it
    CHECK(!nearring::nearAny({}, 720.0f, 30.0f, nearring::kOwnPiece));
}

// 3.0.27-beta.25 (moc_fild12 on TestHD 17.12: a black slit along its south crest - moc_fild17's west frame, BACKSIDE.BMP
// under its sea, stitched up to our edge): a neighbour's filler out of its water after the easing and the stitch takes
// the nearest real picture's surface; under its water, ours, of a piece with no water - as they were; a gap's filled
// cell out of its own water likewise
TEST(near_ring_the_filler_risen_out_of_its_water_painted) {
    gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    fillerOn(ours, 0, 0, -5.0f);  // ours' own black at x 0 - the game's, left
    gnd::Ground a = flat(20, 20, 30.0f, "sand.bmp", 200);  // a sea's floor at 30, its water at 10 (up is -y)
    fillerOn(a, 0, 1, 30.0f);                              // its frame at merged x 20, 21: under its water
    nearring::Merged m = nearring::merge(ours, {{&a, 40.0f, 0.0f, 0.0f}});
    const auto texOf = [&m](int x, int y) {
        const gnd::Cell& c = at(m, x, y);
        return m.g.textures[size_t(m.g.surfaces[size_t(c.top)].texture)];
    };
    CHECK_EQ(texOf(20, 5), std::string("black.bmp"));
    for (int y = 0; y < 10; ++y)  // the stitch's rise: rows 0-9 of the frame out of the water at -50
        for (int x = 20; x <= 21; ++x)
            for (float& v : m.g.cells[size_t(y) * size_t(m.g.width) + size_t(x)].h) v = -50.0f;
    m.g.cells[size_t(12) * size_t(m.g.width) + 20].h[3] = 9.0f;  // row 12: one corner over the water - out too
    // 3.0.27-beta.43: the water over the ring's cells (ringwater::Waters::surface), 4 a cell; NaN none
    std::vector<float> surface(m.g.cells.size() * 4, 10.0f);
    CHECK_EQ(nearring::paintRisenFiller(m, {std::nanf("")}, surface), size_t(0));  // no water known: left
    CHECK_EQ(texOf(20, 5), std::string("black.bmp"));
    CHECK_EQ(nearring::paintRisenFiller(m, {10.0f}, surface), size_t(21));
    CHECK_EQ(std::count(m.lent.begin(), m.lent.end(), uint8_t(1)), std::ptrdiff_t(21));  // 3.0.27-beta.46: marked
    CHECK_EQ(texOf(20, 5), std::string("grass.bmp"));  // ours beside it the nearest
    CHECK_EQ(texOf(21, 5), std::string("sand.bmp"));   // its own land beside it
    CHECK_EQ(texOf(20, 12), std::string("grass.bmp"));
    CHECK_EQ(texOf(20, 15), std::string("black.bmp"));  // under its water: its sea's floor still
    CHECK_EQ(texOf(21, 12), std::string("black.bmp"));
    CHECK_EQ(texOf(0, 5), std::string("black.bmp"));    // ours
    CHECK(std::fabs(at(m, 20, 5).h[0] + 50.0f) < 1e-4f);  // its heights kept
    // a gap's filled cell with the filler's picture: out where its corners have no water over them
    const size_t gap = size_t(17) * size_t(m.g.width) + 21;
    m.owner[gap] = -2;
    m.filled.assign(m.g.cells.size(), 0);
    m.filled[gap] = 1;
    for (int k = 0; k < 4; ++k) surface[gap * 4 + size_t(k)] = std::nanf("");
    CHECK_EQ(nearring::paintRisenFiller(m, {10.0f}, surface), size_t(1));
    CHECK_EQ(texOf(21, 17), std::string("sand.bmp"));
    // 3.0.27-beta.43: under a slope's surface over its own level there: its sea's floor still
    fillerOn(m.g, 25, 25, 5.0f);  // over its level at 10
    for (int y = 0; y < 20; ++y) {
        const size_t i = size_t(y) * size_t(m.g.width) + 25;
        for (int k = 0; k < 4; ++k) surface[i * 4 + size_t(k)] = -5.0f;  // the water across comes in over it
    }
    CHECK_EQ(nearring::paintRisenFiller(m, {10.0f}, surface), size_t(0));
}

// 3.0.27-beta.49 (yuno_fild04 on TestHD 22.12 on .48: past its east and north seams its canyon went on in the
// neighbours in a cliff's stone tiles - 8368 cells of their pits, dry, BACKSIDE.BMP, taken for a sea's floor risen out
// of its water): a pit of the makers' own stays in its black, the floor risen beside it painted as before
TEST(near_ring_a_neighbours_pit_stays_black) {
    gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    fillerOn(ours, 0, 2, 90.0f);  // a chasm of ours
    gnd::Ground a = flat(20, 20, 30.0f, "sand.bmp", 200);
    fillerOn(a, 5, 9, 90.0f);    // its chasm
    fillerOn(a, 14, 15, 30.0f);  // its sea's floor
    std::vector<uint8_t> oursPits(ours.cells.size(), 0), pits(a.cells.size(), 0);
    for (size_t i = 0; i < pits.size(); ++i) {
        oursPits[i] = i % 20 <= 2 ? 1 : 0;
        pits[i] = i % 20 >= 5 && i % 20 <= 9 ? 1 : 0;
    }
    nearring::Piece piece{&a, 40.0f, 0.0f, 0.0f};
    piece.pits = &pits;
    nearring::Merged m = nearring::merge(ours, {piece}, nullptr, nullptr, nullptr, &oursPits);
    CHECK_EQ(m.pit.size(), m.g.cells.size());
    for (int x = 0; x < 40 && m.pit.size() == m.g.cells.size(); ++x)
        CHECK_EQ(int(m.pit[size_t(4) * size_t(m.g.width) + size_t(x)]), int(x <= 2 || (x >= 25 && x <= 29)));
    const auto texOf = [&m](int x, int y) {
        return m.g.textures[size_t(m.g.surfaces[size_t(at(m, x, y).top)].texture)];
    };
    const std::vector<float> dry(m.g.cells.size() * 4, std::nanf(""));  // no water over any of it
    CHECK_EQ(nearring::paintRisenFiller(m, {200.0f}, dry), size_t(40));  // the floor's two columns alone
    CHECK_EQ(texOf(27, 5), std::string("black.bmp"));
    CHECK_EQ(texOf(34, 5), std::string("sand.bmp"));
    CHECK_EQ(texOf(1, 5), std::string("black.bmp"));
}

// 3.0.27-beta.50 (outskirts::kPitShut): a chasm's way out its makers' frame shut, laid at its floor's height among the
// ring's lids - the frame beside it lidded in the ground's picture as ever -, drawn by the ring in the chasm's black
TEST(near_ring_a_chasms_way_out_opened) {
    gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    fillerOn(ours, 0, 19, 50.0f);
    const gnd::Cell land = flat(1, 1, 0.0f, "grass.bmp", 200).cells[0];
    std::vector<uint8_t> pits(ours.cells.size(), 0);
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 20; ++x) {
            const bool pit = y >= 6 && y < 14 && x < 12;
            gnd::Cell& c = ours.cells[size_t(y * 20 + x)];
            if (x > 0 && !pit) c = land;
            if (x == 0) std::fill_n(c.h, 4, -30.0f);  // the makers' frame over all
            pits[size_t(y * 20 + x)] = !pit ? 0 : x == 0 ? outskirts::kPitShut : 1;
        }
    outskirts::Options o;
    o.pits = &pits;
    const gnd::Ground file = ours;
    std::vector<uint8_t> healed;
    CHECK_EQ(nearring::healFiller(ours, o, &healed), size_t(20));
    for (int y = 0; y < 20 && healed.size() == ours.cells.size(); ++y) {
        const bool pit = y >= 6 && y < 14;
        CHECK_EQ(int(healed[size_t(y * 20)]), 1);
        CHECK_EQ(int(healed[size_t(y * 20 + 1)]), 0);
        const gnd::Cell& c = ours.cells[size_t(y * 20)];
        CHECK_EQ(ours.textures[size_t(ours.surfaces[size_t(c.top)].texture)],
                 std::string(pit ? "black.bmp" : "grass.bmp"));
        if (pit) CHECK(std::count(c.h, c.h + 4, 50.0f) == 4);
    }
    CHECK(ours.cells[size_t(2 * 20)].h[0] == 0.0f);  // the frame's lid beside it at the ground's height
    const gnd::Ground west = flat(20, 20, 0.0f, "sand.bmp", 200);
    const nearring::Merged m = nearring::merge(ours, {{&west, -40.0f, 0.0f, 0.0f}}, &healed, &file, nullptr, &pits);
    const size_t row = size_t(m.oy + 8) * size_t(m.g.width) + size_t(m.ox);
    CHECK(m.theirs[row] && m.healed[row] && m.pit[row]);
    CHECK(!m.theirs[row + 1] && m.pit[row + 1]);
    CHECK(!m.pit[size_t(m.oy + 2) * size_t(m.g.width) + size_t(m.ox)]);
}

// a gap between a pit and the next map's ground (or its pit): the cells filled with the pit's picture the pit's too
TEST(near_ring_a_gap_by_a_pit_stays_black) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    gnd::Ground a = flat(20, 20, 30.0f, "sand.bmp", 200);
    fillerOn(a, 0, 5, 90.0f);
    std::vector<uint8_t> pits(a.cells.size(), 0);
    for (size_t i = 0; i < pits.size(); ++i) pits[i] = i % 20 <= 5 ? 1 : 0;
    nearring::Piece piece{&a, 48.0f, 0.0f, 0.0f};  // its first column at merged x 24: nothing at 20..23
    piece.pits = &pits;
    nearring::Merged m = nearring::merge(ours, {piece});
    CHECK_EQ(nearring::fillGaps(m, 16), size_t(80));
    const size_t row = size_t(7) * size_t(m.g.width);
    CHECK_EQ(m.pit.size(), m.g.cells.size());
    for (int x = 18; x < 32 && m.pit.size() == m.g.cells.size(); ++x)
        CHECK_EQ(int(m.pit[row + size_t(x)]), int(x >= 22 && x <= 29));
    const std::vector<float> dry(m.g.cells.size() * 4, std::nanf(""));
    CHECK_EQ(nearring::paintRisenFiller(m, {200.0f}, dry), size_t(0));
}

namespace {

// a 20 x 20 ground flat at `y` with the rows y0..y1 (south 0, north 19) 30 under it: a lake by that edge
gnd::Ground lakeRows(float y, int y0, int y1, int x0 = 0, int x1 = 19) {
    gnd::Ground g = flat(20, 20, y, "grass.bmp", 200);
    for (int j = y0; j <= y1; ++j)
        for (int i = x0; i <= x1; ++i)
            for (float& v : g.cells[size_t(j) * 20 + size_t(i)].h) v = 30.0f;  // up is -y
    return g;
}

}  // namespace

// 3.0.27-beta.32 (TestHD 18.12 on .31, gef_fild13's ring: a straight black line along gef_fild09's north edge east of
// Geffen - the next map gef_fild00's lake 20.6 over gef_fild09's beside it, each lifted to ours on its own): a next
// map whose wet cells past the ring meet a neighbour's wet cells - the lift laying its water at the neighbour's, lifted
TEST(near_ring_a_next_maps_water_meets_the_rings) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground east = lakeRows(0.0f, 15, 19);  // its lake by its north edge, its level 20
    const gnd::Ground next = lakeRows(-10.0f, 0, 4);   // its lake by its south edge, its level 10
    // east lifted 8: its water at 28; the next map north of it, past the ring (its rows from our grid's 20 on)
    const nearring::Merged m = nearring::merge(ours, {{&east, 40.0f, 0.0f, 8.0f}});
    nearring::Piece far{&next, 40.0f, 40.0f, -10.6f};
    far.water = true, far.waterLevel = 10.0f;
    size_t meets = 0;
    int by = -3;
    const float lift = nearring::waterMeetLift(m, ours, far, {28.0f}, std::nanf(""), nearring::kWaterMeets, &meets, &by);
    CHECK(std::fabs(lift - 18.0f) < 1e-4f);  // its 10 laid at 28
    CHECK_EQ(meets, size_t(20));
    CHECK_EQ(by, 0);
    // its rows on the ring's own cells (drawn over there, not past it) not counted: two of them on east's lake
    far.dz = 36.0f;
    CHECK(std::fabs(nearring::waterMeetLift(m, ours, far, {28.0f}, std::nanf(""), nearring::kWaterMeets, &meets, &by) -
                    18.0f) < 1e-4f);
    CHECK_EQ(meets, size_t(20));
    // ours wet by our north edge, the next map north of us: by ours (-1), at our level
    const gnd::Ground wetOurs = lakeRows(0.0f, 15, 19);
    const nearring::Merged mo = nearring::merge(wetOurs, {{&east, 40.0f, 0.0f, 8.0f}});
    far.dx = 0.0f, far.dz = 40.0f;
    CHECK(std::fabs(nearring::waterMeetLift(mo, wetOurs, far, {28.0f}, 20.0f, nearring::kWaterMeets, &meets, &by) -
                    10.0f) < 1e-4f);
    CHECK_EQ(by, -1);
}

// none where its water meets dry land of the ring, or a few cells of its water alone: its lift as it is (NaN)
TEST(near_ring_a_next_maps_water_not_meeting_the_rings_left) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground dryEast = flat(20, 20, 0.0f, "grass.bmp", 200);
    const nearring::Merged dry = nearring::merge(ours, {{&dryEast, 40.0f, 0.0f, 8.0f}});
    const gnd::Ground next = lakeRows(-10.0f, 0, 4);
    nearring::Piece far{&next, 40.0f, 40.0f, -10.6f};
    far.water = true, far.waterLevel = 10.0f;
    size_t meets = 7;
    int by = 7;
    CHECK(std::isnan(nearring::waterMeetLift(dry, ours, far, {28.0f}, std::nanf(""), nearring::kWaterMeets, &meets, &by)));
    CHECK_EQ(meets, size_t(0));
    CHECK_EQ(by, -2);
    const gnd::Ground east = lakeRows(0.0f, 15, 19);
    const nearring::Merged m = nearring::merge(ours, {{&east, 40.0f, 0.0f, 8.0f}});
    const gnd::Ground fewWet = lakeRows(-10.0f, 0, 4, 0, nearring::kWaterMeets - 2);  // one short of kWaterMeets cells
    nearring::Piece few{&fewWet, 40.0f, 40.0f, -10.6f};
    few.water = true, few.waterLevel = 10.0f;
    CHECK(std::isnan(nearring::waterMeetLift(m, ours, few, {28.0f}, std::nanf(""), nearring::kWaterMeets, &meets, &by)));
    CHECK_EQ(meets, size_t(nearring::kWaterMeets - 1));
    nearring::Piece noWater{&next, 40.0f, 40.0f, -10.6f};  // a map with no water of its own: none
    CHECK(std::isnan(nearring::waterMeetLift(m, ours, noWater, {28.0f}, std::nanf(""), nearring::kWaterMeets)));
}

// 3.0.27-beta.58 (louyang looking west: gon_fild01 two maps off, its water 52 over the sea past lou_fild01 - a box
// standing in it, its black bed seen in under its water's edge): a next map whose own water meets that sea along its
// outer sides - the lift laying its water at the sea's level, the middle one's where it is not one
TEST(near_ring_a_next_maps_water_meets_the_sea) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground next = lakeRows(-10.0f, 0, 4);  // its lake by its south edge, its level 10
    nearring::Piece far{&next, 40.0f, 40.0f, -10.6f};  // its first row our grid's 20
    far.water = true, far.waterLevel = 10.0f;
    const float none = std::nanf("");
    const auto south = [none](int x, int y) { return y >= 20 ? none : x < 23 ? 50.0f : 28.0f; };
    size_t meets = 0;
    CHECK(std::fabs(nearring::seaMeetLift(ours, far, south, &meets) - 18.0f) < 1e-4f);  // its 10 laid at 28
    CHECK_EQ(meets, size_t(20));
    // its dry sides alone by the sea, a few of its cells' water, no water of its own, no sea: its lift as it is
    CHECK(std::isnan(nearring::seaMeetLift(ours, far, [none](int, int y) { return y < 40 ? none : 28.0f; }, &meets)));
    CHECK_EQ(meets, size_t(0));
    const auto few = [none](int x, int y) { return y < 20 && x < 27 ? 28.0f : none; };
    CHECK(std::isnan(nearring::seaMeetLift(ours, far, few, &meets)));
    CHECK_EQ(meets, size_t(7));
    nearring::Piece dry = far;
    dry.water = false;
    CHECK(std::isnan(nearring::seaMeetLift(ours, dry, south, &meets)));
    CHECK(std::isnan(nearring::seaMeetLift(ours, far, [none](int, int) { return none; })));
    // a river's mouth: 12 of a wide map's 400 sides - its land's height, not the river's, is to be kept
    gnd::Ground wide = flat(100, 100, -10.0f, "grass.bmp", 200);
    for (int x = 40; x < 52; ++x)
        for (float& v : wide.cells[size_t(x)].h) v = 30.0f;
    nearring::Piece mouth{&wide, 0.0f, 120.0f, 0.0f};
    mouth.water = true, mouth.waterLevel = 10.0f;
    CHECK(std::isnan(nearring::seaMeetLift(ours, mouth, [none](int, int y) { return y < 20 ? 28.0f : none; }, &meets)));
    CHECK_EQ(meets, size_t(12));
}

// the level of that sea: its nearest sea's map's, where the hole between the maps is the sea's (holeSea)
TEST(near_ring_the_level_of_a_holes_sea) {
    const std::vector<nearring::Box> maps = {
        {{0, 0, 200, 200}, false}, {{200, 0, 400, 200}, true}, {{0, -600, 200, -400}, true}};
    const std::vector<float> levels = {5.0f, 30.0f, 45.0f};
    CHECK_EQ(nearring::holeSeaLevel(maps, levels, 500, 100), 30.0f);
    CHECK_EQ(nearring::holeSeaLevel(maps, levels, 100, -350), 45.0f);
    CHECK(std::isnan(nearring::holeSeaLevel(maps, levels, -100, 100)));  // by the land's map
    CHECK(std::isnan(nearring::holeSeaLevel({{{0, 0, 200, 200}, false}}, {5.0f}, 500, 100)));
    // the world map's painted sea there (3.0.27-beta.59): the nearest sea's map's level, with none about `alone`
    CHECK_EQ(nearring::holeSeaLevel(maps, levels, -100, 100, 1.0f, 7.0f), 30.0f);
    CHECK_EQ(nearring::holeSeaLevel({{{0, 0, 200, 200}, false}}, {5.0f}, 500, 100, 1.0f, 7.0f), 7.0f);
    CHECK(std::isnan(nearring::holeSeaLevel({{{0, 0, 200, 200}, false}}, {5.0f}, 500, 100, 0.4f, 7.0f)));
    CHECK(std::isnan(nearring::holeSeaLevel({{{0, 0, 200, 200}, false}}, {5.0f}, 100, 100, 1.0f, 7.0f)));  // in it
}

// 3.0.27-beta.33 (TestHD 18.12 on .32 over gef_fild13's ring from above: a thin straight crease up the bisector of the
// corner where Geffen's south band meets gef_fild09's lake, past them on gef_fild00; the census 18.12: up to 109 on
// gef_fild13's ring): the ring's land at a concave corner of two heights - the change carried into the far land smooth
// across the corner's bisector (from the nearest corner alone it jumped there), still the ring's own at its edge
TEST(near_ring_the_far_land_smooth_by_a_corner_of_the_ring) {
    const gnd::Ground ours = flat(10, 10, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(40, 40, -50.0f, "grass.bmp", 200);
    const std::vector<nearring::Piece> one = {{&a, 100.0f, 0.0f, 0.0f}};
    int ax = 0, ay = 0;
    nearring::firstCellOf(ours, one[0], ax, ay);
    // the ring's land west of it at -20, south of it at +10: a corner at (ax, ay)
    const auto west = [ax, ay](int x, int y) { return x < ax && x >= ax - 30 && y >= ay && y <= ay + 40; };
    const auto south = [ax, ay](int x, int y) { return y < ay && y >= ay - 30 && x >= ax && x <= ax + 40; };
    const auto ring = [west, south](int x, int y) { return west(x, y) || south(x, y); };
    const auto ringHeight = [west, south](int x, int y) {
        return west(x, y) ? -20.0f : south(x, y) ? 10.0f : std::nanf("");
    };
    const nearring::FarGround fg = nearring::farGroundOf(ours, one, 200, ring, ringHeight);
    CHECK(std::fabs(fg.at(ax, ay + 20).height + 20.0f) < 1e-3f);  // by the west land: its height
    CHECK(std::fabs(fg.at(ax + 20, ay).height - 10.0f) < 1e-3f);   // by the south land: its
    CHECK(std::fabs(fg.at(ax + nearring::kFarJoin + 2, ay + nearring::kFarJoin + 2).height + 50.0f) < 1e-3f);
    float most = 0.0f;  // the steepest step between two corners side by side, off the corner and the edges
    for (int j = 3; j < nearring::kFarJoin; ++j)
        for (int i = 3; i < nearring::kFarJoin; ++i) {
            const float h = fg.at(ax + i, ay + j).height;
            most = std::max({most, std::fabs(h - fg.at(ax + i + 1, ay + j).height),
                             std::fabs(h - fg.at(ax + i, ay + j + 1).height)});
        }
    CHECK(most < 10.0f);  // from the nearest alone: 29
}

// 3.0.27-beta.64 (F157; hu_fild03 looking to Hugel: pale green rectangles four cells long along the hill; ein_fild01's
// north: a grid of stone - each lid in the picture of the edge's last cell over and over): the lids as their makers
// laid the ground behind the edge (core/as_laid), each in the light it was given
namespace {

// kWide x kHigh cells, the first kLids columns the makers' filler; what lies at a cell - its picture's column and row
// of four by four; a lightmap and a colour each cell
constexpr int kLids = 5, kWide = 30, kHigh = 24;
enum { kLawn = 0, kRoad, kRock, kFiller, kBlack };
struct Tile {
    int picture, across, up;
    bool operator==(const Tile& o) const { return picture == o.picture && across == o.across && up == o.up; }
};
Tile inPlace(int picture, int x, int y) { return {picture, x & 3, y & 3}; }
gnd::Ground laidOf(const std::function<Tile(int x, int y)>& tile, const std::function<float(int cx, int cy)>& height) {
    gnd::Ground g;
    g.width = kWide, g.height = kHigh, g.zoom = 10.0f;
    g.textures = {"lawn.bmp", "road.bmp", "rock.bmp", "black.bmp", "BLACK.BMP"};
    g.lightmaps.resize(kWide * kHigh);
    for (int y = 0; y < kHigh; ++y)
        for (int x = 0; x < kWide; ++x) {
            const Tile t = x < kLids ? Tile{kFiller, 0, 0} : tile(x, y);
            gnd::Surface s;
            gnd::Cell c;
            for (int k = 0; k < 4; ++k) {
                s.u[k] = float(t.across + (k & 1)) / 4.0f, s.v[k] = float(t.up + (k >> 1)) / 4.0f;
                c.h[k] = height(x + (k & 1), y + (k >> 1));
            }
            s.texture = int16_t(t.picture), s.lightmap = uint32_t(y * kWide + x), s.color = 0xFF202020u + uint32_t(x);
            c.top = int32_t(g.surfaces.size()), c.front = c.right = -1;
            g.surfaces.push_back(s), g.cells.push_back(c);
        }
    return g;
}
const gnd::Surface& topAt(const gnd::Ground& g, int x, int y) {
    return g.surfaces[size_t(g.cells[size_t(y * g.width + x)].top)];
}
Tile tileAt(const gnd::Ground& g, int x, int y) {
    const gnd::Surface& s = topAt(g, x, y);
    return {s.texture, int(s.u[0] * 4.0f + 0.5f), int(s.v[0] * 4.0f + 0.5f)};
}

}  // namespace

TEST(near_ring_lids_as_the_makers_laid_the_ground) {
    // a road along the edge two cells in, another further: the edge's row over again or a mirror would lay it past
    const auto tile = [](int x, int y) {
        return inPlace((x >= 7 && x < 10) || (x >= 19 && x < 22) ? kRoad : kLawn, x, y);
    };
    gnd::Ground g = laidOf(tile, [](int, int) { return -50.0f; });
    const gnd::Ground before = g;
    std::vector<uint8_t> healed;
    CHECK_EQ(nearring::healFiller(g, outskirts::Options{}, &healed), size_t(kLids * kHigh));
    for (int y = 0; y < kHigh; ++y)
        for (int x = 0; x < kWide; ++x) {
            const size_t at = size_t(y * kWide + x);
            if (x >= kLids) {  // the makers' own as it was
                CHECK_EQ(g.cells[at].top, before.cells[at].top);
                continue;
            }
            CHECK(tileAt(g, x, y) == inPlace(kLawn, x, y));  // whole across the edge too
            CHECK_EQ(topAt(g, x, y).lightmap, topAt(before, kLids, y).lightmap);
            CHECK_EQ(topAt(g, x, y).color, topAt(before, kLids, y).color);
        }
}

TEST(near_ring_lids_by_a_cliff) {
    // a step along the rows 6 and 7 runs out over the edge: its rock goes on over the slope laid there; a plateau by
    // the edge at the rows 12-15, its wall in rock too: the level lids at its foot lie in the lawn beside it
    const auto height = [](int cx, int cy) {  // up is -y
        return cx > kLids && cy >= 12 && cy <= 16 ? -85.0f : cy < 7 ? -5.0f : cy < 8 ? -25.0f : -45.0f;
    };
    const auto tile = [](int x, int y) {
        const bool wall = (x == kLids && y > 10 && y < 17) || (x > kLids && (y == 11 || y == 16));
        return y == 6 || y == 7 ? Tile{kRock, x & 3, y - 6} : wall ? Tile{kRock, y & 3, 2} : inPlace(kLawn, x, y);
    };
    gnd::Ground g = laidOf(tile, height);
    CHECK_EQ(nearring::healFiller(g, outskirts::Options{}, nullptr), size_t(kLids * kHigh));
    for (int y = 0; y < kHigh; ++y)
        for (int x = 0; x < kLids; ++x)
            CHECK(tileAt(g, x, y) == (y == 6 || y == 7 ? Tile{kRock, x & 3, y - 6} : inPlace(kLawn, x, y)));
}

TEST(near_ring_lids_by_a_bed_in_the_makers_black) {
    // that black goes on, whatever ground lies past it; two columns of filler further in lie as the lawn round them
    const auto bed = [](int x) { return x >= kLids && x < kLids + 3; };
    outskirts::Options o;
    o.water = true, o.waterLevel = 0.0f;  // up is -y
    gnd::Ground g = laidOf(
        [&](int x, int y) { return x == 14 || x == 15 ? Tile{kFiller, 0, 0} : inPlace(bed(x) ? kBlack : kLawn, x, y); },
        [&](int cx, int) { return cx > kLids && cx < kLids + 3 ? 10.0f : -5.0f; });
    nearring::healFiller(g, o, nullptr);
    for (int y = 0; y < kHigh; ++y) {
        for (int x = 0; x < kLids; ++x) CHECK_EQ(int(topAt(g, x, y).texture), int(kBlack));
        for (int x : {14, 15}) CHECK(tileAt(g, x, y) == inPlace(kLawn, x, y));
    }
}

TEST(near_ring_lids_none_of_the_makers_says) {
    // each column in a picture of its own: none ever lay beside the edge's - the edge's own over them
    gnd::Ground g = laidOf([](int x, int) { return Tile{kBlack + x, 0, 0}; }, [](int, int) { return -50.0f; });
    for (int x = 1; x < kWide; ++x) g.textures.push_back("column" + std::to_string(x) + ".bmp");
    CHECK_EQ(nearring::healFiller(g, outskirts::Options{}, nullptr), size_t(kLids * kHigh));
    for (int y = 0; y < kHigh; ++y)
        for (int x = 0; x < kLids; ++x) CHECK_EQ(int(topAt(g, x, y).texture), kBlack + kLids);
}

// each map's ground on past its own as its makers would have laid it (Merged::past): over the others', a gap, past the
// ring; begun from what is drawn of it alone; and what a rim is told of it
TEST(near_ring_the_maps_on_past_their_own) {
    nearring::Merged m;
    m.g = laidOf([](int x, int y) { return inPlace(x < 12 ? kLawn : kRoad, x, y); }, [](int, int) { return -50.0f; });
    m.ox = 2, m.oy = 1, m.ourWidth = 10, m.ourHeight = kHigh - 2;
    const auto at = [](int x, int y) { return size_t(y * kWide + x); };
    const size_t n = m.g.cells.size();
    m.owner.assign(n, -2), m.pit.assign(n, 0);
    for (int y = 0; y < kHigh; ++y)
        for (int x = 0; x < 18; ++x) m.owner[at(x, y)] = int16_t(x < 12 ? -1 : 1);  // ours, the second of two maps
    m.pit[at(8, 10)] = 1;
    std::vector<uint8_t> taken(size_t(m.ourWidth * m.ourHeight), 0);
    taken[size_t(4 * m.ourWidth + 7)] = 1;  // ours the land takes: (9, 5)
    CHECK(!nearring::laidOf(m));
    for (const bool gap : {false, true}) {  // nothing on from the neighbour's; a gap filled there, 12 wide
        if (gap) m.filled.assign(n, 0);
        for (int y = 0; y < kHigh; ++y)
            for (int x = 18; x < kWide; ++x) {
                m.g.cells[at(x, y)].top = gap ? m.g.cells[at(17, y)].top : -1;
                if (gap) m.filled[at(x, y)] = 1;
            }
        nearring::layPast(m, taken);
        CHECK_EQ(m.past->maps(), 3);  // the first has none of its own there
        CHECK_EQ(m.past->whose(6, 6), 0);
        CHECK_EQ(m.past->whose(14, 6), 2);
        CHECK_EQ(m.past->whose(3, 6), -1);  // the makers' filler
        CHECK_EQ(m.past->whose(8, 10), -1);
        CHECK_EQ(m.past->whose(9, 5), -1);
        CHECK_EQ(m.past->whose(6, 0), -1);  // off our grid
        CHECK_EQ(m.past->whose(20, 6), -1);
        const landrim::Rim::Laid laid = nearring::laidOf(m);
        const auto told = [&](int x, int y, int ex, int ey) {  // the merged ground's cells
            landrim::Cell c;
            if (!laid(x - m.ox, y - m.oy, ex - m.ox, ey - m.oy, c)) return Tile{-1, 0, 0};
            return Tile{c.texture, int(c.u[0] * 4.0f + 0.5f), int(c.v[0] * 4.0f + 0.5f)};
        };
        CHECK(told(13, 9, 11, 9) == inPlace(kLawn, 13, 9));    // ours over the neighbour's
        CHECK(told(9, 14, 12, 14) == (Tile{-1, 0, 0}));        // not the neighbour's over ours
        CHECK(told(7, -4, 7, 1) == inPlace(kLawn, 7, -4));     // past the ring
        CHECK(told(14, kHigh + 5, 14, kHigh - 1) == inPlace(kRoad, 14, kHigh + 5));
        CHECK(told(26, 8, 17, 8) == inPlace(kRoad, 26, 8));
        CHECK(told(29, 8, 17, 8) == (gap ? inPlace(kRoad, 29, 8) : Tile{-1, 0, 0}));  // so far over a gap alone
        CHECK(told(7, 7, 6, 7) == (Tile{-1, 0, 0}));   // its own ground
        CHECK(told(13, 9, 20, 9) == (Tile{-1, 0, 0}));  // by a cell of no map's
    }
}

// 3.0.27-beta.53 (F107): what is drawn at a cell of the ring for the land past it to begin in (landrim::Shown) - ours,
// the neighbours', the lids over our filler, a gap's filled; none in a filler's picture, of a pit, of those the land
// takes, off the ring
TEST(near_ring_shown_to_the_land_by_it) {
    nearring::Merged m;
    m.g = flat(8, 2, -20.0f, "grass.bmp", 200);
    m.g.textures.push_back("BLACK.BMP");
    m.g.textures.push_back("rock.bmp");
    for (const int t : {1, 2}) {
        gnd::Surface s = m.g.surfaces[0];
        s.texture = int16_t(t);
        for (float& u : s.u) u = float(t);
        m.g.surfaces.push_back(s);
    }
    m.ox = 1, m.oy = 0, m.ourWidth = 4, m.ourHeight = 2;
    const size_t all = m.g.cells.size();
    m.owner.assign(all, -1);
    m.pit.assign(all, 0), m.healed.assign(all, 0), m.left.assign(all, 0), m.bare.assign(all, 0);
    for (int x = 5; x < 8; ++x) m.owner[size_t(x)] = 0;  // a neighbour's
    m.g.cells[2].top = 2;                                // ours in rock
    m.g.cells[3].top = 1;                                // our filler
    m.pit[4] = 1;                                        // our pit
    m.g.cells[6].top = -1;                               // none of the neighbour's
    m.left[7] = 1;                                       // its filler past the lids
    m.g.cells[8 + 3].top = 2, m.healed[8 + 3] = 1;       // our filler healed
    std::vector<uint8_t> taken(8, 0);                    // ours the land takes (fillerCellsOf)
    taken[2] = 1, taken[4 + 2] = 1, taken[4 + 1] = 1;    // (2, 0), (2, 1) healed, (1, 1)
    const landrim::Shown of = nearring::shownOf(m, taken);
    const auto shown = [&of](int x, int y) {
        landrim::Cell c;
        return of(x, y, c) ? c.texture : -1;
    };
    CHECK_EQ(shown(0, 0), 0);
    CHECK_EQ(shown(1, 0), 2);
    CHECK_EQ(shown(2, 0), -1);  // our filler, not healed
    CHECK_EQ(shown(3, 0), -1);  // the pit
    CHECK_EQ(shown(4, 0), 0);   // the neighbour's
    CHECK_EQ(shown(5, 0), -1);
    CHECK_EQ(shown(6, 0), -1);
    CHECK_EQ(shown(2, 1), 2);   // healed: the lid
    CHECK_EQ(shown(1, 1), -1);  // the land's
    CHECK_EQ(shown(-2, 0), -1);
    CHECK_EQ(shown(0, 2), -1);
    landrim::Cell c;
    CHECK(of(1, 0, c) && c.u[3] == 2.0f && c.v[0] == m.g.surfaces[2].v[0]);
}

namespace {

// a map hung in the sky by its makers, 20 x 20: two islands 6 x 16 at -80, a wall of the file's own from the west
// one's east side down to the editor's 0, a terrace 10 higher on the east one with no wall
gnd::Ground islandsAt80() {
    gnd::Ground g = flat(20, 20, -80.0f, "rock.bmp", 200);
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 20; ++x) {
            gnd::Cell& c = g.cells[size_t(y) * 20 + size_t(x)];
            c.front = c.right = -1;
            const bool west = x >= 2 && x < 8, east = x >= 12 && x < 18;
            if (y < 2 || y >= 18 || (!west && !east)) {
                c.top = -1;
                for (float& v : c.h) v = 0.0f;
            }
            if (x == 7 && y == 9) c.right = 0;
            if (x >= 15 && c.top >= 0)
                for (float& v : c.h) v = -90.0f;
        }
    return g;
}

}  // namespace

// 3.0.27-beta.58 (TestHD 23.12 from ama_fild01: Gonryun, hung in the sky, in a square hole of the sea - 14657 of its
// 22500 cells with nothing drawn at, the land and the sea past the ring left out over its whole rectangle): it lies
// over that land, not in its place; another neighbour's rectangle, and its ground where the two overlap, as before
TEST(near_ring_a_hung_neighbour_over_the_land) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "sand.bmp", 200), town = islandsAt80();
    const gnd::Ground north = flat(20, 20, 0.0f, "grass.bmp", 200);
    CHECK(nearring::hungGround(town) && !nearring::hungGround(north));
    // the town 20 cells east of ours, the other north of ours and 4 cells into the town's place
    nearring::Merged m = nearring::merge(ours, {{&town, 40.0f, 0.0f, -70.0f}, {&north, 8.0f, 24.0f, 0.0f}});
    const int tx = m.rects[0].x0, ty = m.rects[0].y0, nx = m.rects[1].x0, ny = m.rects[1].y0;
    CHECK(tx == m.ox + 20 && ty == m.oy && nx == m.ox + 4 && ny == m.oy + 12);
    nearring::openBare(m, {1, 0});
    // its ground, its nothing
    for (const auto& c : {std::pair<int, int>{4, 5}, {14, 5}, {10, 5}, {0, 0}, {19, 19}}) {
        CHECK(!m.covers(tx + c.first, ty + c.second));
        CHECK(m.hangs(tx + c.first, ty + c.second));
    }
    CHECK(m.has(tx + 4, ty + 5) && m.theirs[size_t(ty + 5) * size_t(m.g.width) + size_t(tx + 4)]);  // still drawn
    CHECK(m.covers(nx + 5, ny + 15) && !m.hangs(nx + 5, ny + 15));  // the other's
    CHECK(m.covers(tx + 1, ty + 14) && !m.hangs(tx + 1, ty + 14));  // over the town's nothing: the other's ground
    CHECK(!m.hangs(m.ox + 3, m.oy + 3) && !m.hangs(-1, 0) && !m.hangs(m.g.width, 0));  // ours, off the grid
    const std::vector<uint8_t> hanging = nearring::hangingCells(m);
    CHECK_EQ(hanging.size(), m.g.cells.size());
    size_t told = 0;
    for (size_t i = 0; i < hanging.size(); ++i) {
        CHECK_EQ(int(hanging[i]), m.hangs(int(i) % m.g.width, int(i) / m.g.width) ? 1 : 0);
        told += hanging[i];
    }
    CHECK(told >= size_t(20 * 20 - 4 * 8 - 12) && told <= size_t(20 * 20));
    // none of its pictures begin in the land under it
    const std::vector<uint8_t> none;
    const landrim::Shown shown = nearring::shownOf(m, none);
    landrim::Cell cell;
    CHECK(!shown(20 + 4, 5, cell) && shown(3, 3, cell) && shown(4 + 5, 12 + 15, cell));
    // no map in the sky: nothing told
    const nearring::Merged low = nearring::merge(ours, {{&north, 0.0f, 40.0f, 0.0f}});
    CHECK(nearring::hangingCells(low).empty() && low.covers(low.ox + 5, low.oy + 25));
}

// 3.0.27-beta.58 (the walls closeSteps hung from a map's edge in the sky: Gonryun's 690, 10 long in the mean and up
// to 70, Yuno's 1113, its guild ground's 126 up to 115 - grass under the islands' rock): its nothing at its own
// file's height, lifted - the file's walls end where they do in the town itself -, no other wall from its sides to
// nothing; a step within its ground closed as any
TEST(near_ring_a_hung_neighbours_edge_as_its_file_has_it) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "sand.bmp", 200), town = islandsAt80();
    nearring::Merged m = nearring::merge(ours, {{&town, 40.0f, 0.0f, -70.0f}});
    nearring::openBare(m, {1});
    gnd::Ground ring = nearring::ringOnly(m);
    const std::vector<float> corners(size_t(m.g.width + 1) * size_t(m.g.height + 1), 120.0f);  // the bed under it
    nearring::nothingAtLand(ring, m, corners);
    const auto cell = [&](int x, int y) -> gnd::Cell& {
        return ring.cells[size_t(m.rects[0].y0 + y) * size_t(m.g.width) + size_t(m.rects[0].x0 + x)];
    };
    for (const float v : cell(8, 9).h) CHECK(std::fabs(v + 70.0f) < 1e-4f);  // its 0, lifted
    for (const float v : cell(4, 9).h) CHECK(std::fabs(v + 150.0f) < 1e-4f);
    gnd::Ground walled = ring;
    const std::vector<uint8_t> hanging = nearring::hangingCells(m);
    const size_t inside = nearring::closeSteps(ring, nearring::kStepLeast, nullptr, &hanging);
    CHECK_EQ(inside, size_t(16));  // the terrace's side alone, 16 cells of it
    CHECK(cell(14, 9).right >= 0 && cell(14, 9).right == cell(14, 9).top);
    CHECK(cell(7, 9).right >= 0 && cell(7, 8).right < 0 && cell(1, 9).right < 0 && cell(4, 17).front < 0);
    CHECK(nearring::closeSteps(walled, nearring::kStepLeast) > inside + 80);  // told nothing: as before
}

// 3.0.27-beta.59 (F134; ve_fild07 looking south on TestHD 23.12: a thin dark dashed line along the crest of the land
// past the edge - the land met each cell of the ring at its mean height, its corners lay off it, the steps between
// closed by walls in the side's light, at the merged grid's own border by nothing): the land begins at the very
// heights the ring's ground ends in, no wall at all
TEST(near_ring_the_land_begins_where_the_rings_ground_ends) {
    const gnd::Ground ours = flat(16, 16, -20.0f, "grass.bmp", 200);
    gnd::Ground north = flat(16, 16, 0.0f, "grass.bmp", 200);
    const auto hill = [](int i, int j) { return -20.0f - float(j) * (2.0f + 1.5f * std::sin(float(i) * 0.9f)); };
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
            for (int k = 0; k < 4; ++k)  // whole across its cells
                north.cells[size_t(y * 16 + x)].h[k] = hill(x + (k & 1), y + (k >> 1));
    const nearring::Merged m = nearring::merge(ours, {{&north, 0.0f, 160.0f, 0.0f}});  // 64 cells north of ours
    outskirts::Options o;
    o.relief = false;
    o.covered = [&m](int x, int y) { return m.covers(x + m.ox, y + m.oy); };
    o.ringHeight = [&m](int x, int y) { return nearring::ringHeightAt(m, x + m.ox, y + m.oy, {}); };
    o.ringEdge = [&m](int x, int y) { return nearring::ringEdgeAt(m, x + m.ox, y + m.oy, {}); };
    const std::vector<float> land = outskirts::heightsOf(ours, o, -m.ox, -m.oy, m.g.width - m.ox, m.g.height - m.oy);
    int sides = 0, off = 0;  // its cells' sides by the land, those of them a step or a slit stands along
    for (int y = 0; y < m.g.height; ++y)
        for (int x = 0; x < m.g.width; ++x)
            for (int d = 0; d < 4 && m.covers(x, y); ++d) {
                if (m.covers(x + (d == 0) - (d == 1), y + (d == 2) - (d == 3))) continue;
                static const int corners[4][2] = {{1, 3}, {0, 2}, {2, 3}, {0, 1}};
                float most = 0.0f;
                for (const int k : corners[d]) {
                    const float at = land[size_t(y + (k >> 1)) * size_t(m.g.width + 1) + size_t(x + (k & 1))];
                    most = std::max(most, std::fabs(at - m.g.cells[size_t(y * m.g.width + x)].h[k]));
                }
                ++sides, off += most > nearring::kStepLeast ? 1 : 0;
            }
    CHECK_EQ(sides, 64);
    CHECK_EQ(off, 0);
    gnd::Ground ring = nearring::ringOnly(m);
    nearring::nothingAtLand(ring, m, land);
    CHECK_EQ(nearring::closeSteps(ring, nearring::kStepLeast), size_t(0));
}

// the ring's ground at a corner as it is drawn: its cells' own height there, the mean of two that differ, a water's
// surface where it lies over that; none of ours nor of a cell with no ground
TEST(near_ring_its_ground_at_a_corner) {
    const gnd::Ground ours = flat(16, 16, -20.0f, "grass.bmp", 200);
    gnd::Ground north = flat(16, 16, -30.0f, "grass.bmp", 200);
    for (int k = 0; k < 4; ++k) north.cells[size_t(15 * 16 + 5)].h[k] = (k & 1) ? -10.0f : 50.0f;  // a slope
    north.cells[size_t(15 * 16 + 9)].top = -1;                                                       // a hole
    const nearring::Merged m = nearring::merge(ours, {{&north, 0.0f, 160.0f, 0.0f}});
    const nearring::Merged::Rect& r = m.rects[0];
    const auto at = [&](int i, int j, const std::vector<float>& surface) {
        return nearring::ringEdgeAt(m, r.x0 + i, r.y0 + j, surface);
    };
    const std::vector<float> none;
    CHECK(std::fabs(at(12, 16, none) + 30.0f) < 1e-3f);
    CHECK(std::fabs(at(5, 16, none) - 10.0f) < 1e-3f);  // between -30 and 50 the middle
    CHECK(std::fabs(at(6, 16, none) + 20.0f) < 1e-3f);  // between -10 and -30
    CHECK(std::fabs(at(9, 16, none) + 30.0f) < 1e-3f);  // by the hole the other cell's alone
    CHECK(std::isnan(at(20, 16, none)));                // past it
    CHECK(std::isnan(at(3, -4, none)));                 // ours
    std::vector<float> surface(m.g.cells.size() * 4, std::nanf(""));
    const auto lay = [&](int x, float level, float slope) {
        const size_t cell = size_t(r.y0 + 15) * size_t(m.g.width) + size_t(r.x0 + x);
        for (size_t k = 0; k < 4; ++k) surface[cell * 4 + k] = level + slope * float(k & 1);
    };
    lay(5, 20.0f, 0.0f);
    CHECK(std::fabs(at(5, 16, surface) - 10.0f) < 1e-3f);  // over the water: the ground
    lay(5, 4.0f, 0.0f);
    CHECK(std::fabs(at(5, 16, surface) - 4.0f) < 1e-3f);
    lay(12, -40.0f, -8.0f);  // a water of one cell alone, the next one's ground under it too
    CHECK(std::fabs(at(12, 16, surface) + 40.0f) < 1e-3f);
    CHECK(std::fabs(at(13, 16, surface) + 48.0f) < 1e-3f);  // its own height at that corner
}

// 3.0.27-beta.58 (Gonryun from ama_fild01): the land and the sea past the ring as they are drawn - under the whole of
// a map in the sky, its ground and its nothing, the sea's bed at its own depth, not drawn up to the town
TEST(near_ring_the_sea_goes_on_under_a_hung_neighbour) {
    const gnd::Ground ours = flat(20, 20, 30.0f, "sand.bmp", 200), town = islandsAt80();  // ours a bed 30 under
    nearring::Merged m = nearring::merge(ours, {{&town, 40.0f, 0.0f, -70.0f}});
    nearring::openBare(m, {1});
    outskirts::Options o;
    o.water = true, o.waterLevel = 0.0f, o.relief = false;
    o.covered = [&m](int x, int y) { return m.covers(x + m.ox, y + m.oy); };
    o.ringHeight = [&m](int x, int y) { return nearring::ringHeightAt(m, x + m.ox, y + m.oy, {}); };
    o.ringWater = [](int, int, int, bool&) { return std::nanf(""); };  // no water in the town
    std::vector<float> frame;
    const terrain::Mesh land = outskirts::build(ours, terrain::lightmapAtlas(ours), terrain::Sun{}, o, &frame);
    // the height drawn over a cell's middle; NaN none
    const auto over = [&ours](const float* a, const float* b, const float* c, float px, float py) {
        const float* p[3] = {a, b, c};
        float x[3], y[3];
        for (int k = 0; k < 3; ++k)
            x[k] = p[k][0] / ours.zoom + 10.0f - px, y[k] = p[k][2] / ours.zoom + 10.0f - py;
        const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
        if (std::fabs(area) < 1e-3f) return std::nanf("");
        const float u = (x[1] * y[2] - x[2] * y[1]) / area, v = (x[2] * y[0] - x[0] * y[2]) / area;
        const float w = 1.0f - u - v;
        if (std::min({u, v, w}) < -1e-4f) return std::nanf("");
        return u * p[0][1] + v * p[1][1] + w * p[2][1];
    };
    for (int y = 0; y < 20; y += 3)
        for (int x = 20; x < 40; ++x) {
            const float px = float(x) + 0.5f, py = float(y) + 0.5f;
            float bed = std::nanf(""), sea = std::nanf("");
            for (const terrain::Batch& b : land.batches)
                for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount && !std::isfinite(bed); i += 3) {
                    const auto pos = [&](uint32_t k) {
                        return land.vertices[b.firstVertex + land.indices[i + k]].pos;
                    };
                    bed = over(pos(0), pos(1), pos(2), px, py);
                }
            for (size_t i = 0; i + 9 <= frame.size() && !std::isfinite(sea); i += 9)
                sea = over(&frame[i], &frame[i + 3], &frame[i + 6], px, py);
            CHECK(std::isfinite(bed) && bed > 5.0f);
            CHECK(std::isfinite(sea) && std::fabs(sea) < 1e-3f);
        }
}

// 3.0.27-beta.70 (F167): the neighbours' borders eased by several threads, a map each - each to the others' heights as
// they were
TEST(near_ring_borders_eased_by_several_threads) {
    const auto eased = [](const parallel::For& run) {
        const gnd::Ground ours = flat(12, 12, 0.0f, "grass.bmp", 200);
        std::vector<gnd::Ground> maps;
        for (const float at : {-40.0f, 40.0f, -20.0f}) maps.push_back(flat(12, 12, at, "grass.bmp", 200));
        std::vector<nearring::Border> borders(3);
        for (int k = 0; k < 3; ++k) {
            nearring::Border& b = borders[size_t(k)];
            b.g = &maps[size_t(k)], b.x0 = 12 * (k + 1), b.y0 = 0;  // each beside the one before it
            b.walk.assign(144, 0);
            for (int j = 0; j < 12; ++j) b.walk[size_t(j * 12 + 6)] = 1;
        }
        std::vector<float> all = {float(nearring::softenBorders(ours, borders, run))};
        for (int k = 0; k < 3; ++k) {
            for (const gnd::Cell& c : maps[size_t(k)].cells) all.insert(all.end(), c.h, c.h + 4);
            all.insert(all.end(), borders[size_t(k)].moved.begin(), borders[size_t(k)].moved.end());
        }
        return all;
    };
    const std::vector<float> one = eased(nullptr);
    CHECK(one[0] > 0.0f && one.size() == 1 + 3 * 144 * 5);
    int rounds = 0;
    CHECK(eased(backwards(&rounds)) == one && rounds == 1);
    CHECK(eased(hostPool(3)) == one);
}

// 3.0.27-beta.70 (F167): a ring's shape answers all the land past it asks for as the ring does, its lights and its
// pictures not kept
TEST(near_ring_a_rings_shape) {
    const gnd::Ground ours = flat(10, 10, 0.0f, "grass.bmp", 200);
    gnd::Ground a = flat(10, 10, -40.0f, "sand.bmp", 100), b = flat(10, 10, 40.0f, "rock.bmp", 50);
    for (size_t i = 0; i < 100; i += 9) a.cells[i].top = -1;
    nearring::Merged m = nearring::merge(ours, {{&a, 20.0f, 6.0f, 0.0f}, {&b, -20.0f, -8.0f, 5.0f}});
    CHECK(m.ox > 0 && m.oy > 0);
    const size_t n = m.g.cells.size();
    std::vector<float> surface(n * 4, std::nanf(""));
    m.bare.assign(n, 0), m.left.assign(n, 0), m.pit.assign(n, 0), m.filled.assign(n, 0), m.lake.assign(n, 0);
    m.healed.assign(n, 0), m.gapWater.assign(n * 4, std::nanf(""));
    for (size_t i = 0; i < n; ++i) {  // something of each
        m.bare[i] = i % 7 == 0, m.left[i] = i % 5 == 0, m.pit[i] = i % 11 == 0, m.filled[i] = i % 13 == 0;
        m.healed[i] = i % 17 == 0;
        for (size_t k = 0; k < 4; ++k) {
            m.g.cells[i].h[k] += 0.5f * float((i * 7 + k) % 23);
            if (i % 3) surface[i * 4 + k] = 3.0f * float((i * 5 + k) % 17) - 20.0f;
        }
    }
    m.hung = {0, 1};
    m.g.zoom = 9.0f;  // (a cell's size: kept too)
    const nearring::Merged shape = nearring::shapeOf(m);
    CHECK(shape.g.surfaces.empty() && shape.g.lightmaps.empty() && shape.g.textures.empty());
    CHECK(shape.ox == m.ox && shape.oy == m.oy && shape.g.width == m.g.width && shape.g.height == m.g.height);
    size_t unlike = 0, known = 0;
    const auto same = [&](float p, float q) {
        known += std::isfinite(p) ? 1 : 0;
        unlike += p == q || (std::isnan(p) && std::isnan(q)) ? 0 : 1;
    };
    for (int y = -2; y < m.g.height + 2; ++y)
        for (int x = -2; x < m.g.width + 2; ++x) {
            unlike += m.covers(x, y) != shape.covers(x, y) || m.has(x, y) != shape.has(x, y) ? 1 : 0;
            unlike += m.hangs(x, y) != shape.hangs(x, y) || m.leftAt(x, y) != shape.leftAt(x, y) ? 1 : 0;
            same(nearring::ringHeightAt(m, x, y, surface), nearring::ringHeightAt(shape, x, y, surface));
            same(nearring::ringBedAt(m, x, y, surface), nearring::ringBedAt(shape, x, y, surface));
            same(nearring::ringEdgeAt(m, x, y, surface), nearring::ringEdgeAt(shape, x, y, surface));
            same(nearring::ringWaterAt(m, x, y, surface), nearring::ringWaterAt(shape, x, y, surface));
            const float wx = float(x - m.ox - 5) * 10.0f + 4.0f, wz = float(y - m.oy - 5) * 10.0f + 4.0f;
            unlike += nearring::ownerAt(m, ours, wx, wz) != nearring::ownerAt(shape, ours, wx, wz) ? 1 : 0;
            unlike += nearring::cellOf(m, ours, wx, wz) != nearring::cellOf(shape, ours, wx, wz) ? 1 : 0;
            unlike += nearring::sitsOnOurs(m, ours, wx, 5.0f, wz) != nearring::sitsOnOurs(shape, ours, wx, 5.0f, wz);
        }
    CHECK(unlike == 0 && known > 500);
    CHECK(shape.pit == m.pit && shape.filled == m.filled && shape.gapWater.size() == m.gapWater.size());
    CHECK(shape.theirs == m.theirs && shape.healed == m.healed && shape.lake == m.lake);
    CHECK(shape.ourWidth == m.ourWidth && shape.ourHeight == m.ourHeight && shape.g.zoom == m.g.zoom);
}

namespace {

// a w x h ground of hills, each cell's top, right and front a surface and a lightmap of its own - every fifth one's
// lightmap the first's again
gnd::Ground hilly(int w, int h, int seed, const std::string& tex) {
    gnd::Ground g;
    g.width = w, g.height = h, g.zoom = 10.0f;
    g.textures = {"grass.bmp", tex};
    for (int k = 0; k < w * h; ++k) {
        gnd::Lightmap lm{};
        for (int t = 0; t < 64; ++t)
            lm.brightness[t] = uint8_t(k % 5 ? (k * 31 + t * seed + k / 251) % 256 : 77),
            lm.rgb[t] = uint8_t(k % 5 ? k : 3);
        g.lightmaps.push_back(lm);
        gnd::Cell c;
        for (int q = 0; q < 4; ++q)
            c.h[q] = 12.0f * std::sin(0.31f * float(k % w + (q & 1) + seed)) + 0.7f * float((k / w + (q >> 1)) % 17);
        for (int32_t* at : {&c.top, &c.right, &c.front}) {
            gnd::Surface s{};
            s.texture = int16_t((k + int(g.surfaces.size())) % 2), s.lightmap = uint32_t(k);
            s.color = 0xFF000000u | uint32_t(k * 97 + seed);
            *at = int32_t(g.surfaces.size());
            g.surfaces.push_back(s);
        }
        if (k % 97 == 5) c.top = -1;
        g.cells.push_back(c);
    }
    return g;
}

template <class T, class A>
bool sameBytes(const std::vector<T, A>& a, const std::vector<T, A>& b) {
    return a.size() == b.size() && (a.empty() || !std::memcmp(a.data(), b.data(), a.size() * sizeof(T)));
}

bool sameGround(const gnd::Ground& a, const gnd::Ground& b) {
    return a.width == b.width && a.height == b.height && a.zoom == b.zoom && a.textures == b.textures &&
           sameBytes(a.lightmaps, b.lightmaps) && sameBytes(a.cells, b.cells) &&
           std::equal(a.surfaces.begin(), a.surfaces.end(), b.surfaces.begin(), b.surfaces.end(),
                      [](const gnd::Surface& p, const gnd::Surface& q) {
                          return std::equal(p.u, p.u + 4, q.u) && std::equal(p.v, p.v + 4, q.v) &&
                                 p.texture == q.texture && p.lightmap == q.lightmap && p.color == q.color;
                      });
}

}  // namespace

// 3.0.29-beta.46: the maps merged by several threads - each cell, picture and light at its place, as by one
TEST(near_ring_merged_by_several_threads) {
    const gnd::Ground ours = hilly(40, 50, 1, "ours.bmp"), file = hilly(40, 50, 4, "ours.bmp");
    const gnd::Ground east = hilly(90, 80, 2, "sand.bmp"), north = hilly(70, 60, 3, "ours.bmp");
    std::vector<uint32_t> asFiled = nearring::lightsOf(east);
    for (size_t k = 0; k < asFiled.size(); k += 3) ++asFiled[k];
    const std::vector<uint8_t> healed(ours.cells.size(), 1), left(north.cells.size(), 1), pits(ours.cells.size(), 1);
    std::vector<nearring::Piece> pieces = {{&east, 120.0f, 10.0f, 3.0f}, {&north, 20.0f, 100.0f, -6.0f}};
    pieces[0].light = &asFiled, pieces[1].left = &left;
    const auto merged = [&](const parallel::For& run) {
        return nearring::merge(ours, pieces, &healed, &file, nullptr, &pits, run);
    };
    const nearring::Merged one = merged(nullptr);
    CHECK_EQ(one.g.textures.size(), size_t(3));
    const size_t lights = ours.lightmaps.size() + east.lightmaps.size() + north.lightmaps.size();
    CHECK(one.g.lightmaps.size() < lights);  // some of them twice
    int rounds = 0;
    for (const parallel::For& run : {backwards(&rounds), parallel::For(hostPool(4))}) {
        const nearring::Merged m = merged(run);
        CHECK(sameGround(m.g, one.g) && m.ox == one.ox && m.oy == one.oy && m.meanLight == one.meanLight);
        CHECK(m.owner == one.owner && m.theirs == one.theirs && m.healed == one.healed && m.left == one.left);
        CHECK(m.pit == one.pit && m.lent == one.lent && m.hung == one.hung);
    }
    CHECK(rounds >= 4);
}

// 3.0.29-beta.46: the ring alone without its lightmaps - its mesh of the merged ones' atlas the same as with them
TEST(near_ring_ring_alone_without_its_lights) {
    const gnd::Ground ours = hilly(20, 20, 1, "ours.bmp"), east = hilly(30, 20, 2, "sand.bmp");
    const nearring::Merged m = nearring::merge(ours, {{&east, 50.0f, 0.0f, 0.0f}});
    const gnd::Ground ring = nearring::ringOnly(m);
    CHECK(ring.lightmaps.empty() && ring.cells.size() == m.g.cells.size());
    gnd::Ground with = ring;
    with.lightmaps = m.g.lightmaps;
    const terrain::Atlas atlas = terrain::lightmapAtlas(m.g);
    const terrain::Mesh mesh = terrain::build(ring, 1, atlas);
    CHECK(!mesh.vertices.empty());
    CHECK(sameMesh(mesh, terrain::build(with, 1, atlas)));
}

// 3.0.29-beta.46: the next maps' land on our grid by several threads - the ring's land beside it, its water and its
// heights asked for by them at once
TEST(near_ring_the_far_maps_by_several_threads) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = hilly(60, 60, 2, "sand.bmp"), b = hilly(50, 70, 5, "rock.bmp");
    const std::vector<float> means = {0.2f, 0.4f, 0.1f, 0.5f, 0.4f, 0.3f};
    std::vector<nearring::Piece> pieces = {{&a, 150.0f, 0.0f, -4.0f}, {&b, 160.0f, 110.0f, 6.0f}};
    pieces[0].water = true, pieces[0].waterLevel = 5.0f, pieces[0].means = &means;
    pieces[1].water = pieces[1].sea = true, pieces[1].waterLevel = 8.0f;
    const auto land = [](int x, int y) { return x >= 20 && x < 50 && y >= -4 && y < 24; };
    const auto height = [&](int x, int y) { return land(x, y) ? 3.0f * std::sin(0.2f * float(x + y)) : std::nanf(""); };
    const auto water = [&](int x, int y) { return land(x, y) && x > 44 ? 4.0f : std::nanf(""); };
    const auto told = [&](const parallel::For& run) {
        return nearring::farGroundOf(ours, pieces, 140, land, height, water, run);
    };
    const nearring::FarGround one = told(nullptr);
    CHECK(one.at(60, 0).share > 0.9f && !one.moved.empty());
    int rounds = 0;
    for (const parallel::For& run : {backwards(&rounds), parallel::For(hostPool(4))}) {
        const nearring::FarGround f = told(run);
        CHECK(f.x0 == one.x0 && f.y0 == one.y0 && f.w == one.w && f.h == one.h && f.boxes == one.boxes);
        CHECK(sameBytes(f.height, one.height) && sameBytes(f.share, one.share) && sameBytes(f.light, one.light));
        CHECK(sameBytes(f.bright, one.bright) && sameBytes(f.water, one.water) && sameBytes(f.albedo, one.albedo));
        CHECK(sameBytes(f.moved, one.moved) && f.sea == one.sea && f.whose == one.whose);
        CHECK(f.dried == one.dried && f.sunk == one.sunk);
    }
    CHECK(rounds > 0);
}

// 3.0.29-beta.46: a mesh after another by several threads - its own moved, the one before it as it was
TEST(near_ring_a_mesh_after_another_by_several_threads) {
    const gnd::Ground g = hilly(100, 90, 2, "sand.bmp");
    const terrain::Mesh from = terrain::build(g, 1, terrain::lightmapAtlas(g));
    CHECK(from.vertices.size() > 2 * 16384);
    const auto both = [&](const parallel::For& run) {
        terrain::Mesh to = terrain::build(flat(9, 9, 1.0f, "grass.bmp", 90), 1, terrain::Atlas{});
        const terrain::Mesh before = to;
        nearring::appendMesh(to, from, {4, -1}, 10.0f, -2.0f, 30.0f, run);
        CHECK(sameBytes(before.chunks, std::vector<terrain::Chunk>(to.chunks.begin(),
                                                                  to.chunks.begin() + long(before.chunks.size()))));
        const size_t bytes = before.vertices.size() * sizeof(terrain::Vertex);
        CHECK(!std::memcmp(before.vertices.data(), to.vertices.data(), bytes));
        return to;
    };
    const terrain::Mesh one = both(nullptr);
    const size_t first = one.vertices.size() - from.vertices.size();
    CHECK(one.indices.size() > from.indices.size());
    CHECK(one.vertices[first + 5].pos[0] == from.vertices[5].pos[0] + 10.0f);
    CHECK(one.vertices[first + 5].plain == from.vertices[5].plain - 2.0f);
    int rounds = 0;
    CHECK(sameMesh(both(backwards(&rounds)), one) && rounds >= 1);
    CHECK(sameMesh(both(hostPool(4)), one));
}
