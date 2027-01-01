#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "core/grass_beds.hpp"
#include "core/ground_cells.hpp"
#include "core/terrain.hpp"
#include "shader_text.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// A cell of `side` at (ix, iz), its corners at height y (up along -y).
void cell(std::vector<seams::Triangle>& out, int ix, int iz, float side, float y) {
    seams::Vertex c[4];
    for (int k = 0; k < 4; ++k) {
        c[k].pos[0] = (float(ix) + float(k & 1)) * side + 3.0f;
        c[k].pos[1] = y;
        c[k].pos[2] = (float(iz) + float(k >> 1)) * side - 7.0f;
    }
    seams::Triangle a, b;
    a.v[0] = c[0], a.v[1] = c[1], a.v[2] = c[2];
    b.v[0] = c[2], b.v[1] = c[1], b.v[2] = c[3];
    out.push_back(a);
    out.push_back(b);
}

}  // namespace

// 3.0.18-beta.252 (R-9UNG8S): the halls' floors of a castle (a carpet, green tiles - green as grass) taken out of the
// grass's ground - a cell whose middle the caller says is such a floor has no ground then; counted
TEST(ground_cells_the_halls_floors_grow_no_grass) {
    ground_cells::Grid g;
    g.originX = 100.0f;
    g.originZ = -50.0f;
    g.side = 10.0f;
    g.width = 3;
    g.height = 2;
    g.span = {-1.0f, 2.0f, -1.0f, 2.0f, -1.0f, 2.0f, 1e30f, -1e30f, -1.0f, 2.0f, -1.0f, 2.0f};
    std::vector<std::pair<float, float>> asked;
    const size_t dropped = ground_cells::dropWhere(g, [&](float x, float z) {
        asked.emplace_back(x, z);
        return x > 120.0f || (x < 110.0f && z > -40.0f);  // the third column; the first cell of the second row
    });
    CHECK_EQ(dropped, size_t(2));            // (2, 0) and (2, 1); (0, 1) had no ground already
    CHECK_EQ(asked.size(), size_t(5));        // the cells with ground, at their middles
    CHECK(asked[0].first == 105.0f && asked[0].second == -45.0f);
    CHECK(g.span[4] > g.span[5] && g.span[10] > g.span[11]);  // the third column: no ground
    CHECK(g.span[0] <= g.span[1] && g.span[2] <= g.span[3] && g.span[8] <= g.span[9]);
    CHECK(g.span[6] > g.span[7]);
    ground_cells::Grid none;
    CHECK_EQ(ground_cells::dropWhere(none, [](float, float) { return true; }), size_t(0));
}

namespace {

// a triangle of a mesh's ground (its own batch): corners x, y, z; the plain ground's height each `plain`
void meshTriangle(terrain::Mesh& m, const float a[3], const float b[3], const float c[3], float plain,
                  uint8_t layer = terrain::kGround, bool wall = false) {
    terrain::Batch batch;
    batch.layer = layer;
    batch.firstVertex = uint32_t(m.vertices.size());
    batch.vertexCount = 3;
    batch.firstIndex = uint32_t(m.indices.size());
    batch.indexCount = 3;
    for (const float* p : {a, b, c}) {
        terrain::Vertex v{};
        v.pos[0] = p[0], v.pos[1] = p[1], v.pos[2] = p[2];
        v.plain = plain;
        v.normal[1] = wall ? 0.0f : -1.0f;  // terrain::isWall: a wall's normal lies across
        m.vertices.push_back(v);
    }
    for (uint32_t i = 0; i < 3; ++i) m.indices.push_back(i);
    m.batches.push_back(batch);
}

}  // namespace

// 3.0.20-beta.41 (the audit of the 3D view's grass): over the own ground in the 3D view none of the game's ground is
// noted, and the grass's cells stayed those of the frames before it - a part of the map, or another map's. The whole
// map's cells from the own ground's meshes: a cell's heights those its ground's triangles span (the smooth ground and
// the plain one it eases onto; the walls left out), none where it has no ground; the world's places by the map's axes
TEST(ground_cells_of_the_own_grounds_meshes_the_whole_map) {
    terrain::Mesh smooth;  // 3 x 1 cells of 10: file x -15..15, z -5..5
    const float a[3] = {-15.0f, -5.5f, -5.0f}, b[3] = {-5.0f, -5.0f, -5.0f}, c[3] = {-15.0f, -5.0f, 5.0f};
    const float d[3] = {-5.0f, -4.0f, 5.0f};
    meshTriangle(smooth, a, b, c, -5.0f);  // cell 0: its smooth ground from -5.5 ...
    meshTriangle(smooth, c, b, d, -5.0f);  // ... to -4
    const float w0[3] = {-5.0f, -5.0f, -5.0f}, w1[3] = {-5.0f, -5.0f, 5.0f}, w2[3] = {-5.0f, -40.0f, 0.0f};
    meshTriangle(smooth, w0, w1, w2, -5.0f);  // a wall at cell 0's side: upright, not the ground's
    const float n0[3] = {-12.0f, -90.0f, 0.0f}, n1[3] = {-12.0f, -90.0f, 0.0f}, n2[3] = {-12.0f, 60.0f, 0.0f};
    meshTriangle(smooth, n0, n1, n2, -5.0f, terrain::kGround, true);  // a wall's face of no size: none of the ground's
    const float e[3] = {5.0f, 2.0f, -5.0f}, f[3] = {15.0f, 2.0f, -5.0f}, g2[3] = {5.0f, 2.0f, 5.0f};
    meshTriangle(smooth, e, f, g2, 3.0f);  // cell 2: at 2, the plain ground under it at 3; cell 1: none
    meshTriangle(smooth, e, f, g2, 3.0f, terrain::kNeighbour);  // a strip between textures: not counted again
    const ground_cells::Grid g = ground_cells::ofMeshes({&smooth}, 3, 1, 10.0f, 1, 1, 1);
    CHECK(g.width == 3 && g.height == 1 && g.side == 10.0f && g.originX == -15.0f && g.originZ == -5.0f);
    CHECK(g.span.size() == 6);
    CHECK(g.span[0] == -5.5f && g.span[1] == -4.0f);  // the wall's -40 left out
    CHECK(g.span[2] > g.span[3]);                     // no ground
    CHECK(g.span[4] == 2.0f && g.span[5] == 3.0f);
    // the map's x the other way round, its heights too (up along +y): the cells mirrored, the spans turned over
    const ground_cells::Grid m = ground_cells::ofMeshes({&smooth}, 3, 1, 10.0f, -1, -1, 1);
    CHECK(m.span[0] == -3.0f && m.span[1] == -2.0f && m.span[2] > m.span[3]);
    CHECK(m.span[4] == 4.0f && m.span[5] == 5.5f);
    CHECK(ground_cells::ofMeshes({}, 3, 1, 10.0f, 1, 1, 1).side == 0.0f);  // nothing to make it of
}

// 3.0.20-beta.46 (R-HGTAKK «в пронте мигает трава, но по идее ее на асфальте быть не должно»): the 3D view's grass
// asked the picture's pixel at each root whether the ground is green - lit and graded as it is shown, a grey paving
// stone's joint passes one frame and not the next. Where the map's own ground is known a cell grows grass by its own
// texture: the part of the picture the cell shows, a quarter of it green at least (the game's own picture, unlit - no
// time of day in it); a cell of paving has none
TEST(ground_cells_grass_by_the_cells_own_texture) {
    gnd::Ground g;
    g.width = 6, g.height = 1;
    g.zoom = 10.0f;
    g.textures = {"grass.bmp", "paving.bmp", "sheet.bmp", "missing.bmp", "olive.bmp"};
    // the pictures 8 x 8: grass green; paving grey with three mossy texels; a sheet - its left half grass, its right
    // half paving (two tiles side by side); the fourth not found
    // an olive meadow - green by 0.4 of the grass's measure all over: the grass grows thinner there, but it grows
    std::vector<uint32_t> grass(64, 0xFF4C8A32u), paving(64, 0xFF8C8A84u), sheet(64), olive(64, 0xFFC8C496u);
    paving[5] = paving[20] = paving[41] = 0xFF5A8C3Cu;
    for (int i = 0; i < 64; ++i) sheet[size_t(i)] = i % 8 < 4 ? 0xFF4C8A32u : 0xFF8C8A84u;
    const std::vector<ground_cells::Picture> pictures = {
        {8, 8, grass.data()}, {8, 8, paving.data()}, {8, 8, sheet.data()}, {0, 0, nullptr}, {8, 8, olive.data()}};
    const auto surface = [&](int texture, float u0, float u1) {
        gnd::Surface s;
        s.u[0] = u0, s.u[1] = u1, s.u[2] = u0, s.u[3] = u1;
        s.v[0] = 0.0f, s.v[1] = 0.0f, s.v[2] = 1.0f, s.v[3] = 1.0f;
        s.texture = int16_t(texture);
        g.surfaces.push_back(s);
        return int32_t(g.surfaces.size() - 1);
    };
    const int32_t tops[6] = {surface(0, 0.0f, 1.0f), surface(1, 0.0f, 1.0f), surface(2, 0.0f, 0.5f),
                             surface(2, 0.5f, 1.0f), surface(3, 0.0f, 1.0f), surface(4, 0.0f, 1.0f)};
    for (int x = 0; x < 6; ++x) {
        gnd::Cell c{};
        c.top = tops[x];
        g.cells.push_back(c);
    }
    const std::vector<uint8_t> grassy = ground_cells::grassyCells(g, pictures);
    // grass; paving (its moss too little); the sheet's grass tile; its paving tile; a picture not found - as before;
    // the olive meadow
    CHECK(grassy == (std::vector<uint8_t>{1, 0, 1, 0, 1, 1}));
    const auto green = [&](size_t cell) { return ground_cells::lookOfCell(g, cell, pictures).green; };
    CHECK(green(0) > 0.99f && green(4) < 0.0f);
    CHECK(std::fabs(green(5) - 0.4f) < 0.05f);
    CHECK(green(1) < 0.06f);  // three mossy texels of 64
    // ... the same measure the card asks the ground's picture by (bladeGreen)
    const hlsl::Shader s;
    for (const uint32_t argb : {0xFF4C8A32u, 0xFF8C8A84u, 0xFFC8C496u, 0xFF74765Fu, 0xFF838267u, 0xFF0D0F0Au}) {
        for (uint32_t& p : grass) p = argb;
        const hlsl::float3 c(float(argb >> 16 & 255u), float(argb >> 8 & 255u), float(argb & 255u));
        CHECK(std::fabs(green(0) - s.bladeGreen(c / 255.0f)) < 1e-5f);
    }
    for (uint32_t& p : grass) p = 0xFF4C8A32u;
    g.cells[0].top = -1;  // no top: the land past the ground's edge may lie there - not this rule's to say
    CHECK(ground_cells::grassyCells(g, pictures)[0] == 1);
}

// 3.0.20-beta.53 (the owner's «делай 1-9», 8 - «трава не на камне у всех»): beta.46's rule needed the own ground - its
// pictures all in memory at once. Without it (the own ground off, no room for it, Direct3D 11) the same answer with
// one picture in memory at a time: each texture a top wears asked for once, its cells judged, the next
TEST(ground_cells_grass_by_the_cells_own_texture_a_picture_at_a_time) {
    gnd::Ground g;
    g.width = 5, g.height = 1;
    g.zoom = 10.0f;
    g.textures = {"grass.bmp", "paving.bmp", "unused.bmp", "missing.bmp", "wall.bmp"};
    std::vector<uint32_t> grass(64, 0xFF4C8A32u), paving(64, 0xFF8C8A84u);
    const auto surface = [&](int texture) {
        gnd::Surface s;
        s.u[0] = 0.0f, s.u[1] = 1.0f, s.u[2] = 0.0f, s.u[3] = 1.0f;
        s.v[0] = 0.0f, s.v[1] = 0.0f, s.v[2] = 1.0f, s.v[3] = 1.0f;
        s.texture = int16_t(texture);
        g.surfaces.push_back(s);
        return int32_t(g.surfaces.size() - 1);
    };
    const int32_t tops[5] = {surface(1), surface(0), surface(3), surface(1), surface(0)};
    for (int x = 0; x < 5; ++x) {
        gnd::Cell c{};
        c.top = tops[x];
        g.cells.push_back(c);
    }
    g.cells[2].front = surface(4);  // a wall's texture alone: no top wears it - never asked for
    std::vector<size_t> asked;
    std::vector<uint32_t> held;  // the one picture in memory
    const auto pictureOf = [&](size_t texture, ground_cells::Picture& out) {
        asked.push_back(texture);
        if (texture > 1) return false;  // not found
        held = texture == 0 ? grass : paving;
        out = {8, 8, held.data()};
        return true;
    };
    const std::vector<uint8_t> grassy = ground_cells::grassyCells(g, pictureOf);
    // paving, grass, a picture not found (as before: the screen's colour decides), paving, grass
    CHECK(grassy == (std::vector<uint8_t>{0, 1, 1, 0, 1}));
    // each texture the tops wear once, in the textures' order; the unused one and the wall's never
    CHECK(asked == (std::vector<size_t>{0, 1, 3}));
    // the same as with them all at once
    const std::vector<ground_cells::Picture> pictures = {
        {8, 8, grass.data()}, {8, 8, paving.data()}, {0, 0, nullptr}, {0, 0, nullptr}, {0, 0, nullptr}};
    CHECK(grassy == ground_cells::grassyCells(g, pictures));
    g.cells[1].top = -1;  // no top: not this rule's to say
    CHECK(ground_cells::grassyCells(g, pictureOf)[1] == 1);
    CHECK(ground_cells::grassyCells(gnd::Ground{}, pictureOf).empty());
}

// 3.0.22-beta.19 (the owner's R-9J8RH5, hugel «трава на брусчатке и немножко мигает»): Hugel's cobbles - pale stones,
// green moss in their joints, green by 0.17 of the grass's measure, over kGrassy (Prontera's paving 0.10 at most) -
// grow no grass: a cell mostly pale stone (kPaving) is paving, grass on it only where it is as green as a lawn (a
// border's half); a forest floor as green, dark soil under its blades, grows it as before; the olive meadow too
TEST(ground_cells_no_grass_on_mossy_cobbles) {
    gnd::Ground g;
    g.width = 4, g.height = 1;
    g.zoom = 10.0f;
    g.textures = {"cobbles.bmp", "forest.bmp", "border.bmp", "olive.bmp"};
    std::vector<uint32_t> cobbles(64, 0xFFC8C8C3u), forest(64, 0xFF46372Au), border(64), olive(64, 0xFFC8C496u);
    for (int i = 0; i < 64; ++i) {
        if (i % 6 == 0) cobbles[size_t(i)] = 0xFF3C8C32u;  // the moss in the joints, a sixth
        if (i % 4 == 0) forest[size_t(i)] = 0xFF4C8A32u;   // blades over dark soil, a quarter
        border[size_t(i)] = i % 8 < 4 ? 0xFF4C8A32u : 0xFFC8C8C3u;  // a lawn's edge on the paving
    }
    const std::vector<ground_cells::Picture> pictures = {
        {8, 8, cobbles.data()}, {8, 8, forest.data()}, {8, 8, border.data()}, {8, 8, olive.data()}};
    for (int x = 0; x < 4; ++x) {
        gnd::Surface s;
        s.u[0] = 0.0f, s.u[1] = 1.0f, s.u[2] = 0.0f, s.u[3] = 1.0f;
        s.v[0] = 0.0f, s.v[1] = 0.0f, s.v[2] = 1.0f, s.v[3] = 1.0f;
        s.texture = int16_t(x);
        g.surfaces.push_back(s);
        gnd::Cell c{};
        c.top = x;
        g.cells.push_back(c);
    }
    const std::vector<uint8_t> grassy = ground_cells::grassyCells(g, pictures);
    CHECK(grassy == (std::vector<uint8_t>{0, 1, 1, 1}));
    const ground_cells::CellLook cobble = ground_cells::lookOfCell(g, 0, pictures);
    CHECK(cobble.green >= ground_cells::kGrassy && cobble.stone >= ground_cells::kPaving);  // the old rule's grass
    CHECK(ground_cells::lookOfCell(g, 1, pictures).stone < 0.05f);
    CHECK(ground_cells::lookOfCell(g, 3, pictures).stone < 0.05f);  // olive: too warm for grey stone
    const ground_cells::PictureOf pictureOf = [&](size_t t, ground_cells::Picture& out) {
        if (t >= pictures.size()) return false;
        out = pictures[t];
        return true;
    };
    CHECK(ground_cells::grassyCells(g, pictureOf) == grassy);
}

// 3.0.24-beta.120 (the owner: «трава когда ходишь блымает» - the 3D grass found its height on the frame's picture,
// a pixel up or down each frame): each cell's four corners' heights from its own faces, for the grass to stand on the
// map's ground itself; packed for the card as the lowest, the highest and the corners over the lowest in halves
namespace {
void slope(std::vector<seams::Triangle>& out, int ix, int iz, float side, const float y[4]) {  // corners 00 10 01 11
    seams::Vertex c[4];
    for (int k = 0; k < 4; ++k) {
        c[k].pos[0] = (float(ix) + float(k & 1)) * side + 3.0f;
        c[k].pos[1] = y[k];
        c[k].pos[2] = (float(iz) + float(k >> 1)) * side - 7.0f;
    }
    seams::Triangle a, b;
    a.v[0] = c[0], a.v[1] = c[1], a.v[2] = c[2];
    b.v[0] = c[2], b.v[1] = c[1], b.v[2] = c[3];
    out.push_back(a);
    out.push_back(b);
}
float corner(const ground_cells::Grid& g, int x, int z, int k) {
    return g.corners[(size_t(z) * size_t(g.width) + size_t(x)) * 4 + size_t(k)];
}
}  // namespace

TEST(ground_cells_corners_of_a_sloped_cell) {
    std::vector<seams::Triangle> tris;
    const float y[4] = {-10.0f, -12.0f, -11.0f, -14.0f};
    slope(tris, 4, 5, 10.0f, y);
    cell(tris, 5, 5, 10.0f, -3.0f);
    const ground_cells::Grid g = ground_cells::build(tris);
    CHECK(g.corners.size() == size_t(g.width) * size_t(g.height) * 4);
    const int x = int(std::floor((4.0f * 10.0f + 3.0f + 5.0f - g.originX) / g.side));
    const int z = int(std::floor((5.0f * 10.0f - 7.0f + 5.0f - g.originZ) / g.side));
    for (int k = 0; k < 4; ++k) CHECK(std::fabs(corner(g, x, z, k) - y[k]) < 1e-4f);
    for (int k = 0; k < 4; ++k) CHECK(std::fabs(corner(g, x + 1, z, k) + 3.0f) < 1e-4f);  // the flat one beside it
}

TEST(ground_cells_corners_unknown_without_ground) {
    std::vector<seams::Triangle> tris;
    cell(tris, 0, 0, 10.0f, -2.0f);
    cell(tris, 2, 0, 10.0f, -2.0f);  // the cell between them has none
    const ground_cells::Grid g = ground_cells::build(tris);
    const int x = int(std::floor((1.0f * 10.0f + 3.0f + 5.0f - g.originX) / g.side));
    CHECK(!ground_cells::cornersKnown(g, x, 0));
    CHECK(ground_cells::cornersKnown(g, x - 1, 0));
}

TEST(ground_cells_packed_for_the_card) {
    std::vector<seams::Triangle> tris;
    const float y[4] = {-10.0f, -12.0f, -11.0f, -14.0f};
    slope(tris, 0, 0, 10.0f, y);
    const ground_cells::Grid g = ground_cells::build(tris);
    const std::vector<float> rgba = ground_cells::packed(g);
    CHECK(rgba.size() == size_t(g.width) * size_t(g.height) * 4);
    CHECK(rgba[0] == -14.0f && rgba[1] == -10.0f);  // the lowest and the highest, as the span's
    // as the card reads it (meadow_roots_ps): a root at a corner, one in the cell's middle
    const hlsl::Shader s;
    const hlsl::float4 cell(rgba[0], rgba[1], rgba[2], rgba[3]);
    CHECK(s.cornersTold(cell));
    for (int k = 0; k < 4; ++k) CHECK(std::fabs(s.cellGround(cell, {float(k % 2), float(k / 2)}) - y[k]) < 0.01f);
    CHECK(std::fabs(s.cellGround(cell, {0.5f, 0.5f}) + 11.75f) < 0.01f);
    // a cell with no ground of its own: its corners not told
    std::vector<seams::Triangle> apart;
    ::cell(apart, 0, 0, 10.0f, -2.0f);
    ::cell(apart, 2, 0, 10.0f, -2.0f);
    const ground_cells::Grid gap = ground_cells::build(apart);
    const size_t at = size_t(std::floor((1.0f * 10.0f + 3.0f + 5.0f - gap.originX) / gap.side));
    const std::vector<float> with = ground_cells::packed(gap);
    CHECK(!s.cornersTold({with[at * 4], with[at * 4 + 1], with[at * 4 + 2], with[at * 4 + 3]}));
}

// 3.0.27-beta.79 (F188: Aldebaran after Alberta - tufts in the air for good): a cell of ground where no grass grows
// (paving, a hall, a trodden path) is not one whose ground was not noted this frame: on the first a root stands
// nothing, on the second it is held as it was. Both were the same mark, and a tuft that once stood on the paving stayed
TEST(ground_cells_bare_ground_is_not_ground_not_noted) {
    std::vector<seams::Triangle> tris;
    cell(tris, 0, 0, 10.0f, -2.0f);
    cell(tris, 1, 0, 10.0f, -3.0f);
    cell(tris, 3, 0, 10.0f, -4.0f);  // the third cell of the row: none of its ground noted
    for (int x = 0; x < 4; ++x) cell(tris, x, 1, 10.0f, -5.0f);
    ground_cells::Grid g = ground_cells::build(tris);
    const auto at = [&](int c) { return int(std::floor((float(c) * 10.0f + 3.0f + 5.0f - g.originX) / g.side)); };
    const float middle = float(at(1)) * g.side + g.originX + 5.0f;
    const auto paved = [&](float x, float z) { return std::fabs(x - middle) < 1.0f && z < g.originZ + g.side; };
    CHECK_EQ(ground_cells::dropWhere(g, paved), size_t(1));
    CHECK(ground_cells::standsOn(g, at(0), 0) == ground_cells::Stands::Ground);
    CHECK(ground_cells::standsOn(g, at(1), 0) == ground_cells::Stands::Bare);
    CHECK(ground_cells::standsOn(g, at(2), 0) == ground_cells::Stands::NotNoted);
    CHECK(ground_cells::standsOn(g, at(3), 0) == ground_cells::Stands::Ground);
    CHECK(ground_cells::standsOn(g, -1, 0) == ground_cells::Stands::NotNoted);  // off the grid
    CHECK(ground_cells::standsOn(g, -1, 1) == ground_cells::Stands::NotNoted);  // not the last cell of the row before
    CHECK(ground_cells::standsOn(g, g.width, 0) == ground_cells::Stands::NotNoted);  // nor the first of the next
    CHECK(ground_cells::standsOn(g, 0, g.height) == ground_cells::Stands::NotNoted);
    CHECK(ground_cells::standsOn(ground_cells::Grid{}, 0, 0) == ground_cells::Stands::NotNoted);
    // on the card (packed): the same three told apart by the first two numbers alone
    const std::vector<float> rgba = ground_cells::packed(g);
    const auto low = [&](int c) { return rgba[size_t(at(c)) * 4]; };
    const auto high = [&](int c) { return rgba[size_t(at(c)) * 4 + 1]; };
    CHECK(low(0) <= high(0));
    CHECK(low(1) > high(1) && low(1) > ground_cells::kBareFrom);
    CHECK(low(2) > high(2) && low(2) < ground_cells::kBareFrom);
}

// the shaders' twin: meadow_roots_ps answers «none» for a bare cell before it answers «not seen» for one not noted,
// by the core's own number
TEST(ground_cells_the_meadows_shader_tells_bare_ground_too) {
    std::ifstream f(std::string(UAGFX_SOURCE_DIR) + "/src/win/gpu/shaders.cpp", std::ios::binary);
    std::stringstream b;
    b << f.rdbuf();
    const std::string s = b.str();
    const size_t roots = s.find("float4 meadow_roots_ps(");
    CHECK(roots != std::string::npos);
    char bare[64];
    std::snprintf(bare, sizeof bare, "if (span.x > %.1fe30) return none;", double(ground_cells::kBareFrom / 1e30f));
    const size_t none = s.find(bare, roots), unseen = s.find("if (span.x > span.y) return unseen;", roots);
    CHECK(none != std::string::npos);
    CHECK(unseen != std::string::npos);
    CHECK(none < unseen);
}

// a flower bed on a bare cell stands on its own top again, as on one of no ground (grass_beds::addTo widens the span)
TEST(ground_cells_a_flower_bed_on_the_paving_is_ground) {
    std::vector<seams::Triangle> tris;
    cell(tris, 0, 0, 10.0f, -2.0f);
    cell(tris, 1, 0, 10.0f, -2.0f);
    ground_cells::Grid g = ground_cells::build(tris);
    CHECK_EQ(ground_cells::dropWhere(g, [](float, float) { return true; }), size_t(2));
    grass_beds::Box bed;
    bed.lo[0] = g.originX + 2.0f, bed.hi[0] = g.originX + 8.0f;
    bed.lo[1] = -6.0f, bed.hi[1] = -5.0f;
    bed.lo[2] = g.originZ + 2.0f, bed.hi[2] = g.originZ + 8.0f;
    grass_beds::addTo(g, {bed});
    CHECK(ground_cells::standsOn(g, 0, 0) == ground_cells::Stands::Ground);
    CHECK(g.span[0] == -6.0f && g.span[1] == -5.0f);
    CHECK(ground_cells::standsOn(g, 1, 0) == ground_cells::Stands::Bare);
}

// 3.0.27-beta.79 (F188): a new map's first picture has no cells of its own yet - the grass waits for them
TEST(ground_cells_known_once_there_are_any) {
    CHECK(!ground_cells::known(ground_cells::Grid{}));
    std::vector<seams::Triangle> tris;
    CHECK(!ground_cells::known(ground_cells::build(tris)));
    cell(tris, 0, 0, 10.0f, -2.0f);
    ground_cells::Grid g = ground_cells::build(tris);
    CHECK(ground_cells::known(g));
    ground_cells::Grid cut = g;
    cut.span.pop_back();
    CHECK(!ground_cells::known(cut));  // fewer heights than cells: not to be read
    CHECK(ground_cells::standsOn(g, 0, 0) == ground_cells::Stands::Ground);
    CHECK(ground_cells::standsOn(cut, 0, 0) == ground_cells::Stands::NotNoted);
    cut = g;
    cut.side = 0.0f;
    CHECK(!ground_cells::known(cut));
    CHECK_EQ(ground_cells::dropWhere(cut, [](float, float) { return true; }), size_t(0));  // no places to ask about
    cut = g;
    cut.width = 0;
    CHECK(!ground_cells::known(cut));
    cut = g;
    cut.height = 0;
    CHECK(!ground_cells::known(cut));
}
