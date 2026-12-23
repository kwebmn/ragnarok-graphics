// 3.0.27-beta.58 (F121; gef_fild04 142-203,34 from the 3D view, TestHD 23.12: flat patches of the horizon's green
// under Geffen's wall): the makers' ground steps between two of its cells with no wall in the file where their own
// camera never looked from - the 3D view's looked through. Walls there in what the driver draws alone
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "core/gnd.hpp"
#include "core/ground_steps.hpp"
#include "core/own_models.hpp"
#include "core/terrain.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

constexpr int kGrass = 0, kPaving = 1, kFacade = 2, kBlack = 3;

gnd::Cell& cellAt(gnd::Ground& g, int x, int y) { return g.cells[size_t(y) * size_t(g.width) + size_t(x)]; }
const gnd::Cell& cellAt(const gnd::Ground& g, int x, int y) {
    return g.cells[size_t(y) * size_t(g.width) + size_t(x)];
}

int surfaceOf(gnd::Ground& g, int texture, const float (&u)[4], const float (&v)[4], uint32_t color = 0xFFFFFFFFu) {
    gnd::Surface s;
    std::copy(u, u + 4, s.u);
    std::copy(v, v + 4, s.v);
    s.texture = int16_t(texture);
    s.lightmap = uint32_t(g.lightmaps.size());
    s.color = color;
    g.lightmaps.push_back({});
    g.surfaces.push_back(s);
    return int(g.surfaces.size() - 1);
}

// width x height cells, each corner's height (up along -y) by `high` of its cell; the tops a quarter of their picture
// each, on from cell to cell
gnd::Ground groundOf(int width, int height, const std::function<float(int, int)>& high,
                     const std::function<int(int, int)>& texture = [](int, int) { return kGrass; }) {
    gnd::Ground g;
    g.width = width, g.height = height, g.zoom = 10.0f;
    g.textures = {"grass.bmp", "paving.bmp", "facade.bmp", "backside.bmp"};
    g.cells.resize(size_t(width) * size_t(height));
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const float u0 = float(x % 4) * 0.25f, v0 = float(y % 4) * 0.25f;
            gnd::Cell& c = cellAt(g, x, y);
            for (float& h : c.h) h = high(x, y);
            c.top = surfaceOf(g, texture(x, y), {u0, u0 + 0.25f, u0, u0 + 0.25f}, {v0, v0, v0 + 0.25f, v0 + 0.25f},
                              0xFF000000u | uint32_t(0x404040 + 0x050301 * x + 0x010507 * y));
        }
    return g;
}

// the makers' walls of a step picture `texture` on the sides `where` says (right: the cell's right side, else its far
// one), their pictures upright: 0 at the top, 1 at the foot, a quarter of the width a cell as one looks at them
void wallUp(gnd::Ground& g, int texture, const std::function<bool(int, int, bool)>& where) {
    for (int y = 0; y < g.height; ++y)
        for (int x = 0; x < g.width; ++x)
            for (const bool right : {true, false}) {
                const int nx = x + (right ? 1 : 0), ny = y + (right ? 0 : 1);
                if (nx >= g.width || ny >= g.height || !where(x, y, right)) continue;
                const bool own = cellAt(g, x, y).h[3] < cellAt(g, nx, ny).h[0];  // this cell the higher
                const int along = right ? y : x;
                // from the low side: the left end the south or the west one but for a wall to the west or the north
                const bool leftLow = right == own;
                const float at = float((leftLow ? along - 3 : 6 - along) & 3) * 0.25f;  // its left end's at cell 3
                const float low = leftLow ? at : at + 0.25f, high = leftLow ? at + 0.25f : at;  // u by the end
                const float up = own ? 0.0f : 1.0f;  // v of its corners 0 and 1, this cell's
                const int s = right ? surfaceOf(g, texture, {high, low, high, low}, {up, up, 1 - up, 1 - up})
                                    : surfaceOf(g, texture, {low, high, low, high}, {up, up, 1 - up, 1 - up});
                (right ? cellAt(g, x, y).right : cellAt(g, x, y).front) = s;
            }
}

struct Hit {
    float way = 1e30f;
    const terrain::Mesh* mesh = nullptr;
    int texture = -1;
    float uv[2] = {0, 0}, place[3] = {0, 0, 0};
};
// the first face of the meshes a look from `from` along `dir` meets
Hit meets(const std::vector<const terrain::Mesh*>& meshes, const float (&from)[3], const float (&dir)[3]) {
    Hit out;
    for (const terrain::Mesh* m : meshes)
        for (const terrain::Batch& b : m->batches) {
            if (b.layer != terrain::kGround) continue;
            for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
                const terrain::Vertex* v[3];
                for (uint32_t k = 0; k < 3; ++k) v[k] = &m->vertices[b.firstVertex + m->indices[i + k]];
                double e[2][3], s[3];
                for (int k = 0; k < 3; ++k) {
                    e[0][k] = double(v[1]->pos[k]) - double(v[0]->pos[k]);
                    e[1][k] = double(v[2]->pos[k]) - double(v[0]->pos[k]);
                    s[k] = double(from[k]) - double(v[0]->pos[k]);
                }
                const double h[3] = {dir[1] * e[1][2] - dir[2] * e[1][1], dir[2] * e[1][0] - dir[0] * e[1][2],
                                     dir[0] * e[1][1] - dir[1] * e[1][0]};
                const double det = e[0][0] * h[0] + e[0][1] * h[1] + e[0][2] * h[2];
                if (std::fabs(det) < 1e-9) continue;
                const double u = (s[0] * h[0] + s[1] * h[1] + s[2] * h[2]) / det;
                const double q[3] = {s[1] * e[0][2] - s[2] * e[0][1], s[2] * e[0][0] - s[0] * e[0][2],
                                     s[0] * e[0][1] - s[1] * e[0][0]};
                const double w = (dir[0] * q[0] + dir[1] * q[1] + dir[2] * q[2]) / det;
                const double way = (e[1][0] * q[0] + e[1][1] * q[1] + e[1][2] * q[2]) / det;
                if (u < -1e-6 || w < -1e-6 || u + w > 1.000001 || way < 1e-4 || way >= double(out.way)) continue;
                out.way = float(way), out.mesh = m, out.texture = b.texture;
                for (int k = 0; k < 2; ++k)
                    out.uv[k] = float((1 - u - w) * double(v[0]->uv[k]) + u * double(v[1]->uv[k]) +
                                      w * double(v[2]->uv[k]));
                for (int k = 0; k < 3; ++k) out.place[k] = float(double(from[k]) + way * double(dir[k]));
            }
        }
    return out;
}

// a model of the faces given: two triangles each, its corners a b c d round
terrain::Mesh modelOf(const std::vector<std::vector<float>>& quads) {
    terrain::Mesh m;
    for (const std::vector<float>& q : quads) {
        const uint32_t first = uint32_t(m.vertices.size());
        for (size_t k = 0; k < 4; ++k) {
            terrain::Vertex v{};
            for (size_t a = 0; a < 3; ++a) v.pos[a] = q[k * 3 + a];
            m.vertices.push_back(v);
        }
        for (const uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) m.indices.push_back(first + k);
    }
    terrain::Batch b;
    b.texture = 0;
    b.vertexCount = uint32_t(m.vertices.size()), b.indexCount = uint32_t(m.indices.size());
    m.batches.push_back(b);
    terrain::Chunk c;
    for (int a = 0; a < 3; ++a) c.lo[a] = 1e30f, c.hi[a] = -1e30f;
    for (const terrain::Vertex& v : m.vertices)
        for (int a = 0; a < 3; ++a) c.lo[a] = std::min(c.lo[a], v.pos[a]), c.hi[a] = std::max(c.hi[a], v.pos[a]);
    c.vertexCount = b.vertexCount, c.batchCount = 1;
    m.chunks.push_back(c);
    return m;
}

struct Made {
    terrain::Mesh ground, walls;
    groundsteps::Told told;
};
Made madeOf(const gnd::Ground& g, const groundsteps::Options& o = {}) {
    Made out;
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    const terrain::Sun sun;
    out.ground = terrain::build(g, 1, atlas, nullptr, nullptr, &sun);
    out.walls = groundsteps::build(g, atlas, sun, o, &out.told);
    return out;
}

// looks from over the low ground at the step along y = `line` (cells, the high ground beyond it) at x0-x1 (cells),
// between `top` and `foot`: how many go through past `past` units
size_t through(const std::vector<const terrain::Mesh*>& meshes, const gnd::Ground& g, float line, float x0, float x1,
               float top, float foot, float past = 60.0f) {
    size_t out = 0;
    const float halfW = float(g.width) * 5.0f, halfH = float(g.height) * 5.0f;
    for (int i = 0; i < 40; ++i)
        for (int j = 0; j < 12; ++j)
            for (const float side : {-1.4f, -0.5f, 0.0f, 0.5f, 1.4f})
                for (const float down : {-0.7f, -0.15f, 0.15f, 0.7f}) {
                    const float at[3] = {(x0 + (x1 - x0) * (float(i) + 0.5f) / 40.0f) * 10.0f - halfW,
                                         top + (foot - top) * (float(j) + 0.5f) / 12.0f, line * 10.0f - halfH};
                    const float dir[3] = {side, down, 1.0f};
                    const float back = 0.4f;  // from just before it
                    const float from[3] = {at[0] - side * back, at[1] - down * back, at[2] - back};
                    if (from[1] > foot) continue;  // under the low ground
                    out += meets(meshes, from, dir).way > past ? 1u : 0u;
                }
    return out;
}

}  // namespace

// 6 x 6, the south three rows at 0, the north three 30 higher (up along -y), no wall between
static gnd::Ground cliff() {
    return groundOf(6, 6, [](int, int y) { return y < 3 ? 0.0f : -30.0f; });
}

TEST(ground_steps_close_a_step_the_makers_left_open) {
    const gnd::Ground g = cliff();
    const Made m = madeOf(g);
    CHECK_EQ(m.told.steps, size_t(6));
    CHECK(through({&m.ground}, g, 3, 0, 6, -30, 0) > 1000);  // the makers' ground alone: open
    CHECK_EQ(through({&m.ground, &m.walls}, g, 3, 0, 6, -30, 0), size_t(0));
    CHECK(!m.walls.vertices.empty());
    for (const terrain::Vertex& v : m.walls.vertices) {
        CHECK(terrain::isWall(v));  // no grass on them, no hills' light
        CHECK(std::fabs(v.pos[2]) < 1e-3f);  // in the step's plane: nothing stands there
        CHECK(v.pos[1] <= 1e-3f && v.pos[1] >= -30.001f);
        CHECK_EQ(v.plain, v.pos[1]);
    }
}

TEST(ground_steps_from_every_side_and_sloping_ones) {
    // a block of 2 x 2 cells 25 up, its south side sloping down to 5; all four sides open
    gnd::Ground g = groundOf(6, 6, [](int x, int y) { return x >= 2 && x < 4 && y >= 2 && y < 4 ? -25.0f : 0.0f; });
    for (int x = 2; x < 4; ++x) cellAt(g, x, 2).h[0] = cellAt(g, x, 2).h[1] = -5.0f;
    const Made m = madeOf(g);
    CHECK_EQ(m.told.steps, size_t(8));
    size_t open = 0, openBefore = 0;
    for (int i = 0; i < 360; ++i)
        for (int j = 0; j < 10; ++j) {
            const float a = float(i) * 3.14159265f / 180.0f, y = -0.5f - 2.0f * float(j);
            const float from[3] = {28 * std::sin(a), y, 28 * std::cos(a)}, dir[3] = {-std::sin(a), 0, -std::cos(a)};
            const auto closedAt = [&](const Hit& h) {  // met before the block's middle, or over its slope
                return h.way < 28.0f;
            };
            openBefore += closedAt(meets({&m.ground}, from, dir)) ? 0u : 1u;
            open += closedAt(meets({&m.ground, &m.walls}, from, dir)) ? 0u : 1u;
        }
    CHECK(openBefore > 2000);
    CHECK_EQ(open, size_t(0));
}

TEST(ground_steps_leave_the_makers_walls_the_filler_and_small_steps_alone) {
    gnd::Ground g = cliff();
    wallUp(g, kFacade, [](int x, int y, bool right) { return !right && y == 2 && x < 2; });  // two of the six
    cellAt(g, 3, 3).top = surfaceOf(g, kBlack, {0, 1, 0, 1}, {0, 0, 1, 1});  // the filler: not drawn in the 3D view
    cellAt(g, 4, 2).top = -1;                                                // nothing drawn there
    const std::vector<uint8_t> leftOut = {0, 0, 0, 1};
    groundsteps::Options o;
    o.leftOut = &leftOut;
    CHECK_EQ(madeOf(g, o).told.steps, size_t(2));  // x 2 and 5
    const gnd::Ground low = groundOf(4, 4, [](int, int y) { return y < 2 ? 0.0f : -0.4f; });  // the smooth ground's
    CHECK_EQ(madeOf(low).told.steps, size_t(0));
    CHECK(madeOf(low).walls.chunks.empty());
    CHECK_EQ(madeOf(gnd::Ground{}).told.steps, size_t(0));
}

// gef_fild06 4,226 from 14,221: a step 0.49 high, a line of the horizon a pixel wide through the grass - 854 of them
// on 76 maps. Our own smooth ground's corners are one there (terrain::kJoin), the game's own cells' are not
TEST(ground_steps_close_a_hairline_between_the_games_own_cells) {
    const gnd::Ground g = groundOf(4, 5, [](int, int y) { return y < 2 ? 0.0f : y < 4 ? -0.4f : -30.4f; });
    groundsteps::Options o;
    o.least = groundsteps::kHair;
    const Made m = madeOf(g, o), smooth = madeOf(g);
    CHECK(through({&m.ground}, g, 2, 0, 4, -0.4f, 0) > 500);
    CHECK_EQ(through({&m.ground, &m.walls}, g, 2, 0, 4, -0.4f, 0), size_t(0));
    CHECK_EQ(smooth.told.steps, size_t(4));
    CHECK_EQ(m.told.steps, size_t(8));
    std::vector<float> high[2];  // the great one's walls are the same with them and without
    for (const terrain::Vertex& v : m.walls.vertices) {
        const bool great = std::fabs(v.pos[2] - 15.0f) < 1e-3f;
        if (great) high[0].insert(high[0].end(), {v.pos[0], v.pos[1], v.uv[0], v.uv[1]});
        CHECK(great || (std::fabs(v.pos[2] + 5.0f) < 1e-3f && v.pos[1] >= -0.401f && v.pos[1] <= 0.0f));
    }
    for (const terrain::Vertex& v : smooth.walls.vertices)
        high[1].insert(high[1].end(), {v.pos[0], v.pos[1], v.uv[0], v.uv[1]});
    CHECK(!high[1].empty());
    CHECK(high[0] == high[1]);
}

// yuno, gonryun, sch_gld, izlude hang in the sky: the cells round the islands lie at 0, their pictures see-through -
// 1566 edges of the census, up to 113 units: walls there would hang down from the islands' rims
TEST(ground_steps_hang_no_wall_from_an_islands_rim) {
    const gnd::Ground g = groundOf(6, 6, [](int, int y) { return y < 3 ? 0.0f : -30.0f; },
                                   [](int, int y) { return y < 3 ? kPaving : kGrass; });
    groundsteps::Options o;
    o.clear = [](int texture, float, float) { return texture == kPaving; };
    const Made m = madeOf(g, o);
    CHECK_EQ(m.told.steps, size_t(0));
    CHECK_EQ(m.told.rims, size_t(6));
    CHECK(m.walls.vertices.empty());
    // see-through in its middle alone - a grating, a fallen leaf - there by the edge: closed
    o.clear = [](int texture, float u, float v) {
        const float du = u * 4 - std::floor(u * 4), dv = v * 4 - std::floor(v * 4);
        return texture == kPaving && du > 0.2f && du < 0.8f && dv > 0.2f && dv < 0.8f;
    };
    CHECK_EQ(madeOf(g, o).told.steps, size_t(6));
}

// cmd_fild09's fort and rachel's town wall: a model's wall in the very plane of the step - 144 edges -, or a hair
// before it; gef_fild06's castle walls 0.1 behind it, alberta's houses 5: the faces there stay the ones seen, the
// rest is closed behind them, none of ours in the plane of one (rachel 54,180 and 274,142-180: the two flicker)
TEST(ground_steps_stand_behind_what_stands_in_the_opening) {
    const gnd::Ground g = cliff();
    for (const float deep : {-0.1f, -0.0001f, 0.0f, 0.1f, 3.3f, 5.0f}) {
        // a model's wall over the west half of the step, down to its half height; the plane z = 0
        const terrain::Mesh model = modelOf({{-30, -30, deep, 0, -30, deep, 0, -14, deep, -30, -14, deep}});
        groundsteps::Options o;
        o.models = &model;
        const Made m = madeOf(g, o);
        CHECK_EQ(m.told.steps, size_t(6));
        CHECK_EQ(m.told.behind, size_t(3));
        CHECK_EQ(through({&m.ground, &m.walls}, g, 3, 0, 6, -30, 0), size_t(0));
        for (int i = 0; i < 60; ++i)  // straight in: the model's face where it is, ours elsewhere
            for (int j = 0; j < 30; ++j) {
                const float from[3] = {-29.5f + float(i), -29.5f + float(j), -5.0f}, dir[3] = {0, 0, 1};
                const Hit h = meets({&m.ground, &m.walls, &model}, from, dir);
                const bool his = from[0] < 0 && from[1] < -14;
                CHECK(h.mesh == (his ? &model : &m.walls));
            }
        for (const terrain::Vertex& v : m.walls.vertices)
            if (terrain::isWall(v) && v.pos[0] < -0.01f && v.pos[1] < -14.01f && v.pos[1] > -29.99f)
                CHECK(v.pos[2] > deep + 0.2f || std::fabs(v.pos[0] + 30) < 0.01f);  // or a niche's own side
    }
    // a house's inside 20 behind: closed in the plane, the house's lower wall in it hidden with the hole
    const terrain::Mesh inside = modelOf({{-30, -30, 20, 30, -30, 20, 30, 0, 20, -30, 0, 20}});
    groundsteps::Options o;
    o.models = &inside;
    const Made m = madeOf(g, o);
    CHECK_EQ(m.told.behind, size_t(0));
    for (const terrain::Vertex& v : m.walls.vertices) CHECK(std::fabs(v.pos[2]) < 1e-3f);
}

// set back, a wall's top keeps to the ground over it: under a slope up from the edge no slit, over one down no fin
TEST(ground_steps_set_back_keep_under_the_ground_over_them) {
    gnd::Ground g = cliff();
    for (int x = 0; x < 6; ++x) {
        const float inner = x < 3 ? -42.0f : -22.0f;  // the north row's far corners: up, down
        cellAt(g, x, 3).h[2] = cellAt(g, x, 3).h[3] = inner;
    }
    for (int x = 0; x < 6; ++x)
        for (int y = 4; y < 6; ++y)
            for (float& h : cellAt(g, x, y).h) h = x < 3 ? -42.0f : -22.0f;
    const terrain::Mesh model = modelOf({{-30, -30, 4, 30, -30, 4, 30, -14, 4, -30, -14, 4}});
    groundsteps::Options o;
    o.models = &model;
    const Made m = madeOf(g, o);
    CHECK_EQ(m.told.steps, size_t(9));   // the two halves' own step by the middle too, the model edge-on there
    CHECK_EQ(m.told.behind, size_t(6));
    CHECK_EQ(through({&m.ground, &m.walls}, g, 3, 0.1f, 2.9f, -30, 0, 34.0f), size_t(0));
    CHECK_EQ(through({&m.ground, &m.walls}, g, 3, 3.1f, 5.9f, -30, 0, 34.0f), size_t(0));
    for (int i = 0; i < 60; ++i) {  // from right over the high ground: its tops alone
        if (std::fabs(-29.5f + float(i)) < 1) continue;  // the cells' own step by the middle
        const float from[3] = {-29.5f + float(i), -80, 4.25f}, dir[3] = {0, 1, 0};
        CHECK(meets({&m.ground, &m.walls}, from, dir).mesh == &m.ground);
    }
}

// alberta 182,90, two houses' walls seen from behind: the game shows their fronts alone - they close nothing, and no
// wall of ours goes behind them. Of the 777 steps a camera sees 405 have no face at all it would show
TEST(ground_steps_take_a_face_turned_away_for_none) {
    const gnd::Ground g = cliff();
    const terrain::Mesh model = modelOf({{-40, -40, 4, 40, -40, 4, 40, 10, 4, -40, 10, 4}});  // a b c d round
    for (const uint8_t side : {uint8_t(own_models::kFront), uint8_t(own_models::kFrontMirrored)}) {
        const std::vector<uint8_t> sides(2, side);
        groundsteps::Options o;
        o.models = &model, o.sides = &sides;
        const Made m = madeOf(g, o);
        const bool seen = side == own_models::kFrontMirrored;  // its corners turn to the north, off the low ground
        CHECK_EQ(m.told.filled, seen ? size_t(6) : size_t(0));
        CHECK_EQ(m.told.steps, seen ? size_t(0) : size_t(6));
        for (const terrain::Vertex& v : m.walls.vertices) CHECK(std::fabs(v.pos[2]) < 1e-3f);  // in the plane
    }
}

// rachel 54,184 and gef_fild06 22,340 with a wall behind every face: a town's wall and a tower's inside had black
// bands beside them - the sides of niches no one looked into. What the models fill is left as the makers have it
TEST(ground_steps_leave_an_opening_the_models_fill) {
    const gnd::Ground g = cliff();
    groundsteps::Options o;
    // a model's wall over all of it and past its ends, down under the low ground, however deep in the cell
    for (const float deep : {0.0f, 0.7f, 5.0f, 9.5f}) {
        const terrain::Mesh model = modelOf({{-60, -50, deep, 60, -50, deep, 60, 10, deep, -60, 10, deep}});
        o.models = &model;
        const Made m = madeOf(g, o);
        CHECK_EQ(m.told.filled, size_t(6));
        CHECK_EQ(m.told.steps, size_t(0));
        CHECK(m.walls.vertices.empty());
        // its picture see-through all over: no wall at all
        o.modelClear = [](int, float, float) { return true; };
        CHECK_EQ(madeOf(g, o).told.steps, size_t(6));
        o.modelClear = nullptr;
    }
    // it ends at the low ground's height: the ground goes on to its foot, nothing else
    const terrain::Mesh stands = modelOf({{-60, -50, 5, 60, -50, 5, 60, 0, 5, -60, 0, 5}});
    o.models = &stands;
    const Made m = madeOf(g, o);
    CHECK_EQ(m.told.filled, size_t(0));
    CHECK(!m.walls.vertices.empty());
    for (const terrain::Vertex& v : m.walls.vertices)
        CHECK(std::fabs(v.pos[1]) < 1e-3f && v.pos[2] > -1e-3f && v.pos[2] < 5.3f);
    CHECK_EQ(through({&m.ground, &m.walls, &stands}, g, 3, 1, 5, -30, 0), size_t(0));
    // a gate in it, two cells wide: walls behind those two, a niche's side to neither end - the model goes on there
    const terrain::Mesh gate = modelOf({{-60, -50, 5, -10, -50, 5, -10, 10, 5, -60, 10, 5},
                                        {10, -50, 5, 60, -50, 5, 60, 10, 5, 10, 10, 5}});
    o.models = &gate;
    const Made w = madeOf(g, o);
    CHECK_EQ(w.told.filled, size_t(2));  // the ones no look comes from by the gate
    CHECK_EQ(through({&w.ground, &w.walls, &gate}, g, 3, 1, 5, -30, 0), size_t(0));
}

// veins 236,178-182: a door 4.5 behind the plane goes a hand's breadth on into the next cell's opening - few of the
// looks there, none of them caught before it. That cell's wall in the plane hid the door's edge, and the niche's side
// beside it stood across the door
TEST(ground_steps_leave_a_models_edge_in_the_next_opening) {
    const gnd::Ground g = cliff();
    const terrain::Mesh door = modelOf({{-20, -14, 4.5f, 1.3f, -14, 4.5f, 1.3f, 1, 4.5f, -20, 1, 4.5f}});
    groundsteps::Options o;
    o.models = &door;
    const Made m = madeOf(g, o);
    size_t seen = 0;
    for (int i = 0; i < 88; ++i)
        for (int j = 0; j < 13; ++j)
            for (const float side : {-0.6f, 0.0f, 0.6f, 1.2f}) {  // at the door, from the left and from the right
                const float at[3] = {-19.9f + 0.24f * float(i), -13.5f + float(j), 4.5f}, dir[3] = {side, 0, 1};
                const float from[3] = {at[0] - 6 * side, at[1], at[2] - 6};
                if (at[0] - at[2] * side < -20.0f) continue;  // in by the opening before it, whose wall stands there
                CHECK(meets({&m.ground, &m.walls, &door}, from, dir).mesh == &door);
                ++seen;
            }
    CHECK(seen > 3500);
    CHECK_EQ(through({&m.ground, &m.walls}, g, 3, 0.5f, 5.5f, -30, 0), size_t(0));
}

// cmd_fild09 116,156: a fort's wall 0.3 behind the east side of a ridge one cell wide, open to the west too - the
// wall for the west side stood behind that face, before it to one who looks from the east: the whole fort hidden
TEST(ground_steps_leave_a_narrow_ridges_other_side_its_faces) {
    const gnd::Ground g = groundOf(6, 6, [](int, int y) { return y == 3 ? -30.0f : 0.0f; });  // z 0 to 10
    // a wall 0.3 in from the north side, half as high as the ridge; seen from both sides
    const terrain::Mesh fort = modelOf({{-60, -40, 9.7f, 60, -40, 9.7f, 60, -14, 9.7f, -60, -14, 9.7f}});
    groundsteps::Options o;
    o.models = &fort;
    const Made m = madeOf(g, o);
    CHECK_EQ(m.told.steps, size_t(12));
    for (int i = 0; i < 40; ++i)
        for (int j = 0; j < 14; ++j) {
            const float from[3] = {-19.5f + float(i), -29.0f + 2.0f * float(j), 30.0f}, dir[3] = {0, 0, -1};
            const Hit h = meets({&m.ground, &m.walls, &fort}, from, dir);
            CHECK(h.mesh == (from[1] < -14 ? &fort : &m.walls));
            CHECK(h.way < 26.0f);  // the wall behind it, by its own side
        }
    CHECK_EQ(through({&m.ground, &m.walls}, g, 3, 1, 5, -30, 0, 12.0f), size_t(0));  // and closed from the south
}

// rachel 274,142-180, glast_01 28,204: faces the game hides from there, one behind another by the plane - past the
// sight the driver draws them -: a wall set behind the first lay 0.02 to 0.1 from the next one, two pictures in one
TEST(ground_steps_keep_out_of_the_plane_of_any_face) {
    const gnd::Ground g = cliff();
    for (const std::vector<float>& planes : std::vector<std::vector<float>>{
             {0.0f}, {-0.1f}, {0.2f}, {0.9f, 1.16f}, {0.0f, 0.2f, 0.4f, 0.6f}, {0.0f, 3.0f}}) {
        std::vector<std::vector<float>> quads;
        for (const float z : planes) quads.push_back({-40, -40, z, 40, -40, z, 40, -9, z, -40, -9, z});
        const terrain::Mesh model = modelOf(quads);
        const std::vector<uint8_t> sides(planes.size() * 2, uint8_t(own_models::kFront));  // turned to the north
        groundsteps::Options o;
        o.models = &model, o.sides = &sides;
        const Made m = madeOf(g, o);
        CHECK_EQ(m.told.steps, size_t(6));
        CHECK_EQ(through({&m.ground, &m.walls}, g, 3, 0, 6, -30, 0), size_t(0));
        const float from[3] = {5, -20, -3}, dir[3] = {0, 0, 1};
        const float wall = meets({&m.walls}, from, dir).place[2];
        CHECK(wall < planes.back() + 0.3f && wall < 1.5f);  // no further than it must
        for (const float z : planes) CHECK(std::fabs(wall - z) > 0.2f);
    }
}

// Two sides of a block met at its corner, a model before one of them alone: the other side's looks go in past it
TEST(ground_steps_close_a_corner_the_models_fill_on_one_side) {
    const gnd::Ground g = groundOf(6, 6, [](int x, int y) { return x >= 3 && y >= 3 ? -30.0f : 0.0f; });
    const terrain::Mesh model = modelOf({{0.0f, -40, 4, 60, -40, 4, 60, 10, 4, 0.0f, 10, 4}});  // by its south side
    groundsteps::Options o;
    o.models = &model;
    const Made m = madeOf(g, o);
    for (int i = 0; i < 40; ++i)
        for (int j = 0; j < 12; ++j)
            for (const float side : {-1.4f, -0.5f, 0.0f, 0.5f, 1.4f}) {  // into its west side, x = 0
                const float from[3] = {-0.3f, -29.0f + 28.0f * float(j) / 12.0f, 0.3f + 29.0f * float(i) / 40.0f};
                const float dir[3] = {1, 0, side};
                if (from[2] + 0.3f * side < 0.1f) continue;  // past the block
                CHECK(meets({&m.ground, &m.walls, &model}, from, dir).way < 40.0f);
            }
}

// A cell's ground is two triangles, folded from its corner 1 to its corner 2: over a wall set back it is no straight
// line. Of the 2454 walls set back on the 55 maps with such steps 34 left a slit under the ground (gef_fild04 124,16
// 7.6 high) and 56 stood out of it (glast_01 368,336 6.3)
TEST(ground_steps_set_back_follow_the_fold_of_the_ground_over_them) {
    for (int way = 0; way < 4; ++way) {  // the low ground to the south, the north, the west, the east
        const bool along_x = way < 2, up = way % 2 == 0;  // the step's line; the high ground past it, or before it
        gnd::Ground g = groundOf(6, 6, [&](int x, int y) { return ((along_x ? y : x) < 3) == up ? 0.0f : -30.0f; });
        // the high ground's second line of corners up by 18 at every other one
        for (int y = 0; y < 6; ++y)
            for (int x = 0; x < 6; ++x)
                for (int k = 0; k < 4 && cellAt(g, x, y).h[0] < -1.0f; ++k) {
                    const int cx = x + (k & 1), cy = y + (k >> 1);
                    if ((along_x ? cy : cx) == (up ? 4 : 2) && (along_x ? cx : cy) % 2) cellAt(g, x, y).h[k] = -48;
                }
        const float in = up ? 1.0f : -1.0f, z = in * 5.0f, stands = 5.25f;  // a model's wall 5 behind the plane
        const terrain::Mesh model = along_x ? modelOf({{-30, -30, z, 30, -30, z, 30, -14, z, -30, -14, z}})
                                            : modelOf({{z, -30, -30, z, -30, 30, z, -14, 30, z, -14, -30}});
        groundsteps::Options o;
        o.models = &model;
        const Made m = madeOf(g, o);
        CHECK_EQ(m.told.behind, size_t(6));
        for (int i = 1; i < 60; ++i)
            for (float h = -44.5f; h < -1; h += 1.5f) {  // looks across the wall's plane at a height
                const float along = -30.0f + float(i);
                const auto at = [&](float deep, float height, float (&out)[3]) {
                    out[0] = along_x ? along : in * deep, out[1] = height, out[2] = along_x ? in * deep : along;
                };
                float from[3], dir[3] = {along_x ? 0.0f : in, 0, along_x ? in : 0.0f};
                at(0.01f, h, from);  // straight in from the step's plane, under the ground: no further than it
                const Hit straight = meets({&m.ground, &m.walls}, from, dir);
                if (h > -30) CHECK(std::fabs(straight.way + 0.01f - stands) < 0.01f);
                for (const float slant : {-0.1f, 0.1f}) {  // from over the ground down across it: its tops alone
                    if (h > -29) continue;
                    at(stands - 20 * slant, h - 20, from);
                    dir[along_x ? 2 : 0] = in * slant, dir[1] = 1;
                    CHECK(meets({&m.ground, &m.walls}, from, dir).mesh == &m.ground);
                }
                dir[along_x ? 2 : 0] = in, dir[1] = -1.2f;  // up under it: the wall, or the ground before it
                at(0.01f, std::max(h, -29.9f), from);
                const Hit steep = meets({&m.ground, &m.walls}, from, dir);
                CHECK(steep.mesh != nullptr && std::fabs(steep.place[along_x ? 2 : 0]) < stands + 0.01f);
            }
    }
}

// veins 348,272: a bank 5 high whose ground falls away behind its edge, under the low ground's height 3 further - a
// wall set back behind the rock there laid its floor out over it, 4 up in the air (16 of the 2454)
TEST(ground_steps_set_back_lay_no_floor_over_ground_that_falls_away) {
    for (const bool folded : {false, true}) {
        gnd::Ground g = groundOf(6, 6, [](int, int y) { return y < 3 ? 0.0f : 9.0f; });
        for (int x = 0; x < 6; ++x) {
            cellAt(g, x, 3).h[0] = cellAt(g, x, 3).h[1] = -5.0f;  // down from 5 over to 9 under the low ground
            for (int k = 0; k < 2 && folded; ++k)  // every other corner of it 5 over
                if ((x + k) % 2) cellAt(g, x, 3).h[2 + k] = cellAt(g, x, 4).h[k] = -5.0f;
        }
        const terrain::Mesh model = modelOf({{-30, -5, 5, 30, -5, 5, 30, 0, 5, -30, 0, 5}});
        groundsteps::Options o;
        o.models = &model;
        const Made m = madeOf(g, o);
        CHECK_EQ(m.told.steps, size_t(6));
        CHECK_EQ(through({&m.ground, &m.walls}, g, 3, 0, 6, -5, 0, 20.0f), size_t(0));
        for (int i = 1; i < 60; ++i)
            for (float z = 0.2f; z < 9.9f; z += 0.4f) {  // from right over the high ground: its tops alone
                const float over[3] = {-30.0f + float(i), -80, z}, down[3] = {0, 1, 0};
                CHECK(meets({&m.ground, &m.walls}, over, down).mesh == &m.ground);
            }
    }
}

// set back where the ground over it falls away down to the low one, a wall ends in a point: its upper line and its foot
// meet there - but for the rounding, by which the foot came out up to 0.00002 over the line
TEST(ground_steps_set_back_end_in_a_point_where_the_ground_falls_to_the_low_one) {
    const std::array<float, 4> made[] = {{-0.443999767f, 8.78000069f, 9.23999977f, -0.399993896f},
                                         {-1.17600012f, 10.3800001f, 13.8810005f, 1.6000061f}};
    for (const auto& [slope, top, in, at] : made) {
        // the low ground slopes along the step; the high one goes from `top` over it to `in` under it a cell further
        gnd::Ground g = groundOf(3, 4, [](int, int) { return 0.0f; });
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 3; ++x)
                for (int k = 0; k < 4; ++k) {
                    const float low = at + slope * float(x + (k & 1));
                    const int line = y + (k >> 1);
                    cellAt(g, x, y).h[k] = y < 2 ? low : line == 2 ? low - top : low + in;
                }
        const terrain::Mesh model = modelOf({{-15, -60, 5, 15, -60, 5, 15, 60, 5, -15, 60, 5}});
        groundsteps::Options o;
        o.models = &model;
        const Made m = madeOf(g, o);
        CHECK_EQ(m.told.behind, size_t(2));  // the middle one closed by the model whole
        for (const terrain::Vertex& v : m.walls.vertices)
            CHECK(v.pos[1] > at - 3.6f - top && v.pos[1] < at + 1e-3f);
    }
}

// gef_fild06's ruined tower 26,376: a model's wall slants across the block's outer corner, both sides' walls are set
// back behind it - where they meet they end. Past it their stubs hid the model's wall, one stood out as a black post
TEST(ground_steps_set_back_end_where_they_meet_at_an_outer_corner) {
    const gnd::Ground g =
        groundOf(6, 6, [](int x, int y) { return x >= 2 && x < 4 && y >= 2 && y < 4 ? -30.0f : 0.0f; });
    // the block x -10..10, z -10..10; across its south-east corner, 5 off it, from the top half way down
    const terrain::Mesh model = modelOf({{5, -30, -10, 10, -30, -5, 10, -14, -5, 5, -14, -10}});
    groundsteps::Options o;
    o.models = &model;
    const Made m = madeOf(g, o);
    CHECK_EQ(m.told.steps, size_t(8));
    CHECK_EQ(m.told.behind, size_t(2));
    float south = 1e30f, east = -1e30f;  // the two walls' planes
    for (const terrain::Vertex& v : m.walls.vertices) {
        if (v.pos[1] > -0.01f) continue;
        if (std::fabs(v.pos[0]) < 0.01f && v.pos[2] > -9.9f) south = std::min(south, v.pos[2]);
        if (std::fabs(v.pos[2]) < 0.01f && v.pos[0] < 9.9f) east = std::max(east, v.pos[0]);
    }
    CHECK(south > -6 && south < -4);
    CHECK(east < 6 && east > 4);
    for (const terrain::Vertex& v : m.walls.vertices) {
        if (v.pos[1] > -0.01f) continue;  // their feet
        CHECK(!(v.pos[0] > east + 0.01f && v.pos[2] < south + 0.01f));
        CHECK(!(v.pos[0] > east - 0.01f && v.pos[2] < south - 0.01f));
    }
    for (int i = 0; i < 72; ++i)  // from every way of that quarter: the model's wall first wherever it stands
        for (int j = 0; j < 7; ++j)
            for (const float off : {-3.4f, -2.0f, 0.0f, 2.0f, 3.4f}) {
                const float a = (float(i) + 0.5f) * 3.14159265f / 144.0f, y = -29.0f + 2.0f * float(j);
                const float dir[3] = {-std::cos(a), 0, std::sin(a)};
                const float from[3] = {7.5f - 40 * dir[0] + off * dir[2], y, -7.5f - 40 * dir[2] - off * dir[0]};
                if (meets({&model}, from, dir).mesh)
                    CHECK(meets({&m.ground, &m.walls, &model}, from, dir).mesh == &model);
            }
    for (int i = 0; i < 40; ++i)  // and straight in from the south and from the east no hole
        for (int j = 0; j < 14; ++j) {
            const float along = -9.75f + 0.5f * float(i), y = -29.0f + 2.0f * float(j);
            const float s[3] = {along, y, -40}, north[3] = {0, 0, 1}, e[3] = {40, y, along}, west[3] = {-1, 0, 0};
            CHECK(meets({&m.ground, &m.walls, &model}, s, north).way < 41);  // by the block's middle at the farthest
            CHECK(meets({&m.ground, &m.walls, &model}, e, west).way < 41);
        }
    for (float x = 5.5f; x < 10; x += 1)  // the floor of the corner: there, and not twice
        for (float z = -9.5f; z < -5; z += 1) {
            const float from[3] = {x, -10, z}, dir[3] = {0, 1, 0};
            const Hit floor = meets({&m.walls}, from, dir);
            CHECK(std::fabs(floor.place[1]) < 1e-3f);
            size_t many = 0;
            for (const terrain::Batch& b : m.walls.batches)
                for (uint32_t t = b.firstIndex; t + 3 <= b.firstIndex + b.indexCount; t += 3) {
                    terrain::Mesh one;
                    for (uint32_t k = 0; k < 3; ++k) {
                        one.vertices.push_back(m.walls.vertices[b.firstVertex + m.walls.indices[t + k]]);
                        one.indices.push_back(k);
                    }
                    terrain::Batch all;
                    all.vertexCount = all.indexCount = 3;
                    one.batches.push_back(all);
                    many += meets({&one}, from, dir).mesh ? 1u : 0u;
                }
            CHECK_EQ(many, size_t(1));
        }
}

// the low ground steps up along the cliff's foot: a wall set back there ends on it, the one beside goes on down - no
// way between the two under the upper floor
TEST(ground_steps_set_back_close_under_the_next_ones_floor) {
    const gnd::Ground g = groundOf(6, 6, [](int x, int y) { return y >= 3 ? -30.0f : x < 3 ? 0.0f : -12.0f; });
    const terrain::Mesh model = modelOf({{-30, -30, 4, 30, -30, 4, 30, -14, 4, -30, -14, 4}});
    groundsteps::Options o;
    o.models = &model;
    const Made m = madeOf(g, o);
    CHECK_EQ(m.told.steps, size_t(9));  // the cliff's six, the low ground's own three
    CHECK_EQ(m.told.behind, size_t(6));
    size_t open = 0;
    for (int i = 0; i < 30; ++i)
        for (int j = 0; j < 20; ++j)
            for (const float side : {0.4f, 1.0f, 3.0f}) {  // from over the lower floor, under the upper one's height
                const float from[3] = {-29.5f + float(i), -0.3f - 0.55f * float(j), -0.5f}, dir[3] = {side, 0.02f, 1};
                open += meets({&m.ground, &m.walls}, from, dir).way > 34 ? 1u : 0u;
            }
    CHECK_EQ(open, size_t(0));
}

// the high ground ends at a slope between the two heights, a wall of the makers' down to it: the side of a wall set
// back goes on under the slope, from its own line - no piece of it in the makers' wall's plane over the same ground
TEST(ground_steps_set_back_begin_at_the_slope_beside) {
    gnd::Ground g = groundOf(6, 6, [](int x, int y) { return y < 3 ? 0.0f : x < 3 ? -30.0f : -10.0f; });
    for (int x = 3; x < 6; ++x) cellAt(g, x, 3).h[2] = cellAt(g, x, 3).h[3] = -20.0f;  // up to the north
    for (int x = 3; x < 6; ++x)
        for (int y = 4; y < 6; ++y)
            for (float& h : cellAt(g, x, y).h) h = -20.0f;
    wallUp(g, kFacade, [](int x, int, bool right) { return right && x == 2; });
    const terrain::Mesh model = modelOf({{-30, -30, 4, 0, -30, 4, 0, -14, 4, -30, -14, 4}});  // before the west half
    groundsteps::Options o;
    o.models = &model;
    const Made m = madeOf(g, o);
    CHECK_EQ(m.told.behind, size_t(3));
    for (float z = 0.3f; z < 4.2f; z += 0.3f) {  // from the slope's side: the side's top is the slope's line
        const float line = -10 - z;
        const float under[3] = {2, line + 0.2f, z}, over[3] = {2, line - 0.2f, z}, west[3] = {-1, 0, 0};
        CHECK(std::fabs(meets({&m.walls}, under, west).place[0]) < 0.01f);
        CHECK(std::fabs(meets({&m.walls}, over, west).place[0]) > 0.01f);
    }
}

// alberta's house 26-32,34: its other sides stand in al-a02.bmp, a facade with its base and its corners
TEST(ground_steps_take_the_picture_of_the_makers_wall_beside) {
    gnd::Ground g = groundOf(10, 10, [](int x, int y) { return x >= 3 && x < 7 && y >= 3 && y < 7 ? -30.0f : 0.0f; });
    const auto edge = [](int x, int y, bool right) {  // the block's sides; its north one (y 6 far) left open
        const bool in = x >= 3 && x < 7 && y >= 3 && y < 7;
        const int nx = x + (right ? 1 : 0), ny = y + (right ? 0 : 1);
        const bool to = nx >= 3 && nx < 7 && ny >= 3 && ny < 7;
        return in != to && !(in && !right && y == 6);
    };
    wallUp(g, kFacade, edge);
    const Made m = madeOf(g);
    CHECK_EQ(m.told.steps, size_t(4));
    CHECK_EQ(m.told.beside, size_t(4));
    float last = -1.0f;
    for (int i = 0; i < 16; ++i)  // from the north, from the left (the east) to the right
        for (const float y : {-29.0f, -15.0f, -1.0f}) {
            const float from[3] = {18.75f - 2.5f * float(i), y, 45}, dir[3] = {0, 0, -1};
            const Hit h = meets({&m.ground, &m.walls}, from, dir);
            CHECK(h.mesh == &m.walls);
            CHECK_EQ(h.texture, kFacade);
            CHECK(std::fabs(h.uv[1] - (y + 30.0f) / 30.0f) < 0.01f);  // the right way up, as high as theirs
            CHECK(h.uv[0] > last - 1e-4f);                             // and the right way round
            if (y < -28) last = h.uv[0];
        }
    CHECK(last > 0.9f);  // the four cells of it: the whole picture, as on the makers' south side
    // the makers' wall twice as high as ours: not its picture (a house's storeys squeezed)
    gnd::Ground low = g;
    for (int x = 3; x < 7; ++x)
        for (int y = 7; y < 10; ++y)
            for (float& h : cellAt(low, x, y).h) h = -18.0f;  // the ground north of it up: 12 left
    const Made n = madeOf(low);
    CHECK(n.told.steps >= 4);
    for (const terrain::Batch& b : n.walls.batches) CHECK(b.texture == kGrass);
}

// gef_fild04's 142-203,34, veins, ve_fild06: no wall of the makers' beside - the high ground's own picture goes over
// the edge and down, as dense as on the ground
TEST(ground_steps_fold_the_top_over_the_edge_where_no_wall_is_beside) {
    const gnd::Ground g = groundOf(6, 6, [](int, int y) { return y < 3 ? 0.0f : -40.0f; },
                                   [](int, int y) { return y < 3 ? kPaving : kGrass; });
    const Made m = madeOf(g);
    CHECK_EQ(m.told.steps, size_t(6));
    CHECK_EQ(m.told.beside, size_t(0));
    for (int x = 0; x < 6; ++x) {
        const gnd::Surface& top = g.surfaces[size_t(cellAt(g, x, 3).top)];
        const auto at = [&](float along, float y) {
            const float from[3] = {(float(x) + along) * 10 - 30, y, -5}, dir[3] = {0, 0, 1};
            const Hit h = meets({&m.walls}, from, dir);
            CHECK_EQ(h.texture, kGrass);
            return h;
        };
        for (const float along : {0.1f, 0.5f, 0.9f}) {
            const float u = top.u[0] + (top.u[1] - top.u[0]) * along;
            CHECK(std::fabs(at(along, -39.99f).uv[0] - u) < 1e-3f);        // the edge's own place of the picture
            CHECK(std::fabs(at(along, -39.99f).uv[1] - top.v[0]) < 1e-3f);
            // 10 down a cell's height of it, 20 down back again
            CHECK(std::fabs(at(along, -30.01f).uv[1] - top.v[2]) < 1e-3f);
            CHECK(std::fabs(at(along, -20.01f).uv[1] - top.v[0]) < 1e-3f);
        }
    }
    for (const terrain::Vertex& v : m.walls.vertices)  // the game's pictures are drawn clamped
        CHECK(v.uv[0] >= -1e-4f && v.uv[0] <= 1.0001f && v.uv[1] >= -1e-4f && v.uv[1] <= 1.0001f);
}

// lit as the makers' own walls beside them: the tops' colours at the corners in the sun's light across the wall
TEST(ground_steps_are_lit_as_the_makers_own_walls) {
    for (const bool east : {false, true}) {
        const gnd::Ground g = groundOf(6, 6, [east](int x, int y) { return (east ? x : y) < 3 ? 0.0f : -30.0f; });
        gnd::Ground made = g;
        wallUp(made, kFacade, [east](int x, int y, bool right) { return right == east && (east ? x : y) == 2; });
        const Made m = madeOf(g);
        const terrain::Sun sun;
        size_t looked = 0;
        for (const terrain::Vertex& v : m.walls.vertices)
            for (int along = 0; along < 6; ++along)
                for (int k = 0; k < 4; ++k) {
                    const terrain::Place p = terrain::placeOf(made, east ? 2 : along, east ? along : 2,
                                                              east ? terrain::Face::Right : terrain::Face::Far, k);
                    if (std::fabs(v.pos[0] - (float(p.x) - 3) * 10) > 0.01f || std::fabs(v.pos[1] - p.h) > 0.01f ||
                        std::fabs(v.pos[2] - (float(p.y) - 3) * 10) > 0.01f)
                        continue;
                    const auto theirsAt = [&](int by, int corner) {
                        return terrain::wallLight(made, east ? 2 : by, east ? by : 2, east, sun, corner);
                    };
                    const uint32_t theirs = theirsAt(along, k);
                    // a corner two cells share: of either
                    const int o = along + ((k & 1) == (east ? 0 : 1) ? 1 : -1);
                    const uint32_t other = o >= 0 && o < 6 ? theirsAt(o, k ^ 1) : theirs;
                    if (theirs == 0xFF000000u) continue;  // the map's edge: no top there, the game's own black
                    CHECK(v.color == theirs || v.color == other);
                    ++looked;
                }
        CHECK(looked >= 20);
    }
}

TEST(ground_steps_mesh_is_whole) {
    const gnd::Ground g = groundOf(20, 20, [](int x, int y) { return ((x / 3 + y / 4) % 2) ? -25.0f : 0.0f; });
    const Made m = madeOf(g);
    CHECK(m.told.steps > 60);
    CHECK(m.walls.chunks.size() > 3);
    uint32_t vertices = 0, batches = 0;
    for (const terrain::Chunk& c : m.walls.chunks) {
        CHECK_EQ(c.firstVertex, vertices);
        CHECK_EQ(c.firstBatch, batches);
        vertices += c.vertexCount, batches += c.batchCount;
        CHECK(c.cellX % terrain::kChunk == 0 && c.cellY % terrain::kChunk == 0);
        for (uint32_t i = c.firstVertex; i < c.firstVertex + c.vertexCount; ++i)
            for (int k = 0; k < 3; ++k)
                CHECK(m.walls.vertices[i].pos[k] >= c.lo[k] && m.walls.vertices[i].pos[k] <= c.hi[k]);
    }
    CHECK_EQ(size_t(vertices), m.walls.vertices.size());
    CHECK_EQ(size_t(batches), m.walls.batches.size());
    for (const terrain::Batch& b : m.walls.batches)
        for (uint32_t i = 0; i < b.indexCount; ++i) CHECK(m.walls.indices[b.firstIndex + i] < b.vertexCount);
}
