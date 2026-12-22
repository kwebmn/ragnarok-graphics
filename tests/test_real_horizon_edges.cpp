// 3.0.27-beta.47 (TestHD 22.12 over the horizon west of ein_fild04 and north of Rachel: pale slabs and lips of rock
// hanging in the air): a far map's ground comes down by its tile's edge to what lies past it - the next map's ground
// where that is the lower one, the land under the gaps where there is none
#include <algorithm>
#include <cmath>
#include <vector>

#include "core/gnd.hpp"
#include "core/real_horizon_edges.hpp"
#include "core/real_horizon_mesh.hpp"
#include "core/rsw.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::realhz;

namespace {

gnd::Ground flat(int w, int h, float y) {
    gnd::Ground g;
    g.width = w, g.height = h, g.zoom = 10.0f;
    g.surfaces.push_back(gnd::Surface{});
    g.cells.assign(size_t(w) * size_t(h), gnd::Cell{});
    for (gnd::Cell& c : g.cells) {
        for (float& v : c.h) v = y;
        c.top = 0, c.front = c.right = -1;
    }
    return g;
}

FarField fieldAt(const gnd::Ground& g, float x, float z, float lift, float water = kNoWater) {
    return fieldOf(groundOf(g, nullptr), g.width, g.height, g.zoom, x, z, lift, water);
}

float at(const FarField& f, const std::vector<float>& drops, int i, int j) {
    return drops[size_t(j) * size_t(f.w + 1) + size_t(i)];
}

bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

}  // namespace

TEST(real_horizon_edges_down_to_the_land) {
    const std::vector<FarField> all = {fieldAt(flat(60, 50, -100.0f), 300.0f, -700.0f, 20.0f)};  // at -80, 80 up
    const std::vector<float> drops = edgesOf(all, 0, 0.0f).drops;
    CHECK_EQ(drops.size(), size_t(61 * 51));
    if (drops.size() != size_t(61 * 51)) return;
    CHECK(near(at(all[0], drops, 0, 25), 80.0f) && near(at(all[0], drops, 60, 25), 80.0f));
    CHECK(near(at(all[0], drops, 30, 0), 80.0f) && near(at(all[0], drops, 30, 50), 80.0f));
    CHECK(near(at(all[0], drops, kEdgeEase / 2, 25), 40.0f));  // half way in half of it
    CHECK(near(at(all[0], drops, kEdgeEase, 25), 0.0f) && near(at(all[0], drops, 30, 25), 0.0f));
    for (int i = 1; i <= 30; ++i) CHECK(at(all[0], drops, i, 25) <= at(all[0], drops, i - 1, 25) + 1e-3f);
    // the land over the ground's edge: nothing raised to it
    const std::vector<float> none = edgesOf(all, 0, -90.0f).drops;
    for (const float d : none) CHECK(near(d, 0.0f));
}

TEST(real_horizon_edges_down_to_the_next_map) {
    const gnd::Ground high = flat(40, 40, -100.0f), low = flat(40, 40, -30.0f);
    // side by side; 5 cells of nothing between; 12 cells of it
    for (const int apart : {0, 5, 12}) {
        const std::vector<FarField> all = {fieldAt(high, 0.0f, 0.0f, 0.0f),
                                           fieldAt(low, float(40 + apart) * 10.0f, 0.0f, 0.0f)};
        const std::vector<float> h = edgesOf(all, 0, 0.0f).drops, l = edgesOf(all, 1, 0.0f).drops;
        const bool met = apart <= kEdgeAcross;
        CHECK(near(at(all[0], h, 40, 20), met ? 70.0f : 100.0f));  // to its neighbour's ground, else to the land
        CHECK(near(at(all[0], h, 0, 20), 100.0f));                 // the far side by nothing
        CHECK(near(at(all[1], l, 0, 20), met ? 0.0f : 30.0f));     // the lower one as it is there
        CHECK(near(at(all[1], l, 40, 20), 30.0f));
    }
}

TEST(real_horizon_edges_by_a_map_not_read) {
    FarField none;  // not read: nothing of it, its place by the edge
    none.x = 200.0f;
    const std::vector<FarField> all = {none, fieldAt(flat(40, 40, -100.0f), 0.0f, 0.0f, 0.0f)};
    CHECK(edgesOf(all, 0, 0.0f).drops.empty());
    CHECK(near(at(all[1], edgesOf(all, 1, 0.0f).drops, 40, 20), 100.0f));  // down to the land
}

TEST(real_horizon_edges_where_the_ground_ends) {
    gnd::Ground g = flat(60, 60, -100.0f);
    for (int j = 0; j < 60; ++j)
        for (int i = 0; i < 10; ++i) g.cells[size_t(j * 60 + i)].top = -1;  // nothing along the west
    g.cells[size_t(30 * 60 + 35)].top = g.cells[size_t(30 * 60 + 36)].top = -1;  // a hole in the middle ...
    g.cells[size_t(31 * 60 + 35)].top = g.cells[size_t(31 * 60 + 36)].top = -1;
    const std::vector<FarField> all = {fieldAt(g, 0.0f, 0.0f, 0.0f)};
    CHECK(std::isnan(all[0].high[size_t(30 * 61 + 5)]) && near(all[0].high[size_t(30 * 61 + 10)], -100.0f));
    CHECK(std::isnan(all[0].high[size_t(31 * 61 + 36)]));
    const std::vector<float> drops = edgesOf(all, 0, 0.0f).drops;
    CHECK(near(at(all[0], drops, 10, 30), 100.0f));  // the edge of the ground, not of the tile
    CHECK(near(at(all[0], drops, 10 + kEdgeEase, 30), 0.0f));
    CHECK(near(at(all[0], drops, 35, 31), 0.0f) && near(at(all[0], drops, 37, 31), 0.0f));  // ... no edge by it
    CHECK(near(at(all[0], drops, 5, 30), 0.0f));                                             // nothing there
}

// ground whose own cliff goes down from its edge does not hang in the air: a quay over a sea with no bed
TEST(real_horizon_edges_with_their_cliff) {
    for (const float foot : {50.0f, -40.0f}) {  // down past the land's level; 40 short of it
        gnd::Ground g = flat(60, 60, -100.0f);
        for (int j = 0; j < 60; ++j) {
            for (int i = 40; i < 60; ++i) {
                gnd::Cell& c = g.cells[size_t(j * 60 + i)];
                c.top = -1;
                for (float& v : c.h) v = foot;
            }
            g.cells[size_t(j * 60 + 39)].right = 0;
        }
        const std::vector<FarField> all = {fieldAt(g, 0.0f, 0.0f, 0.0f)};
        const std::vector<float> drops = edgesOf(all, 0, 0.0f).drops;
        CHECK(near(all[0].high[size_t(30 * 61 + 40)], -100.0f) && near(all[0].low[size_t(30 * 61 + 40)], foot));
        CHECK(near(at(all[0], drops, 40, 30), std::max(-foot, 0.0f)));
        CHECK(near(at(all[0], drops, 0, 30), 100.0f));  // the west has none
    }
}

// a field under its water shows its water's surface: the next one comes down to that, not to its bed
TEST(real_horizon_edges_down_to_the_water) {
    const std::vector<FarField> all = {fieldAt(flat(40, 40, -100.0f), 0.0f, 0.0f, 0.0f),
                                       fieldAt(flat(40, 40, 90.0f), 400.0f, 0.0f, -10.0f, 20.0f)};
    CHECK(near(at(all[0], edgesOf(all, 0, 60.0f).drops, 40, 20), 110.0f));  // to 20 less its lift of 10
    CHECK(near(all[1].low[size_t(20 * 41 + 20)], 80.0f));                    // its bed
    CHECK(near(at(all[1], edgesOf(all, 1, 60.0f).drops, 40, 20), 0.0f));     // under the land's level as it is
}

// the sheet's tiles stand a few cells apart, or ones of other sizes: over a gap that narrow the ground's edge reaches
// out to the other's (one saw the sky through the slit: ein_fild04)
TEST(real_horizon_edges_reach_over_the_gap) {
    const gnd::Ground a = flat(40, 40, -100.0f), b = flat(40, 36, -100.0f);
    const std::vector<FarField> all = {fieldAt(a, 0.0f, 0.0f, 0.0f), fieldAt(b, 455.0f, 0.0f, 0.0f)};  // 5.5 cells
    FarMesh m = groundOf(a, nullptr);
    const FarMesh before = m;
    reachOut(m, all[0], edgesOf(all, 0, 0.0f));
    CHECK_EQ(m.v.size(), before.v.size());
    size_t moved = 0;
    for (size_t k = 0; k < m.v.size() && k < before.v.size(); ++k) {
        const float *p = m.v[k].pos, *q = before.v[k].pos;
        CHECK(near(p[1], q[1]));
        const bool east = near(q[0], 200.0f);
        if (east && std::fabs(q[2]) < 181.0f) CHECK(near(p[0], 255.0f) && near(p[2], q[2]));  // to its west edge
        if (!east) CHECK(near(p[0], q[0]) && near(p[2], q[2]));                              // the others stay
        moved += near(p[0], q[0]) ? 0 : 1;
    }
    CHECK(moved > 0);
}

// where two maps stand side by side and nothing lies south of them, their south edges go down to the land up to the
// seam itself, both alike; from there each side rises again within the same cells as anywhere - no slab left standing
// at the tiles' corners, no jump between two corners beside each other
TEST(real_horizon_edges_smooth_round_the_corners) {
    const gnd::Ground g = flat(40, 40, -100.0f);
    const std::vector<FarField> all = {fieldAt(g, 0.0f, 0.0f, 0.0f), fieldAt(g, 400.0f, 0.0f, 0.0f)};
    const std::vector<float> west = edgesOf(all, 0, 0.0f).drops, east = edgesOf(all, 1, 0.0f).drops;
    CHECK(at(all[0], west, 40, 0) > 98.0f && at(all[1], east, 0, 0) > 98.0f);  // the seam's own end
    CHECK(near(at(all[0], west, 36, 0), 100.0f) && near(at(all[1], east, 4, 0), 100.0f));
    CHECK(near(at(all[0], west, 40, 20), 0.0f) && near(at(all[1], east, 0, 20), 0.0f));  // the seam's middle stays
    for (int j = 0; j <= 40; ++j) {
        CHECK(near(at(all[0], west, 40, j), at(all[1], east, 0, j)));  // the seam closed
        for (int i = 1; i <= 40; ++i) CHECK(std::fabs(at(all[0], west, i, j) - at(all[0], west, i - 1, j)) < 10.0f);
    }
}

// a side whose nearest other ground lies past the next side of its own (a gap of 5 cells to the west, of one to the
// south) still reaches out over its own gap
TEST(real_horizon_edges_each_side_over_its_own_gap) {
    const gnd::Ground g = flat(40, 40, -100.0f);
    const std::vector<FarField> all = {fieldAt(g, 0.0f, 0.0f, 0.0f), fieldAt(g, -450.0f, 0.0f, 0.0f),
                                       fieldAt(g, 0.0f, -410.0f, 0.0f)};
    FarMesh m = groundOf(g, nullptr);
    const FarMesh before = m;
    reachOut(m, all[0], edgesOf(all, 0, 0.0f));
    for (size_t k = 0; k < m.v.size(); ++k) {
        const float *p = m.v[k].pos, *q = before.v[k].pos;
        const bool west = near(q[0], -200.0f), south = near(q[2], -200.0f);
        if (west && !south) CHECK(near(p[0], -250.0f) && near(p[2], q[2]));
        if (south && !west) CHECK(near(p[0], q[0]) && near(p[2], -210.0f));
        if (!west && !south) CHECK(near(p[0], q[0]) && near(p[2], q[2]));
    }
}

TEST(real_horizon_edges_the_ground_and_its_models) {
    gnd::Ground g = flat(60, 60, -100.0f);
    g.cells[size_t(30 * 60 + 1)].h[0] = -140.0f;  // a step up from the cell before it
    const std::vector<FarField> all = {fieldAt(g, 500.0f, -200.0f, 0.0f)};
    const std::vector<float> drops = edgesOf(all, 0, 0.0f).drops;
    rsw::Model edge, middle, off;
    edge.pos[0] = -285.0f, edge.pos[1] = -100.0f, edge.pos[2] = 0.0f;  // a cell and a half in from the west edge
    middle.pos[0] = 10.0f, middle.pos[1] = -100.0f, middle.pos[2] = 0.0f;
    off.pos[0] = -310.0f, off.pos[1] = -100.0f, off.pos[2] = 0.0f;  // past its ground
    std::vector<rsw::Model> models = {edge, middle, off};
    lower(models, all[0], drops);
    const gnd::Ground before = g;
    lower(g, drops);
    // every corner of a grid point by the same: the walls between the cells as they were
    for (int j = 0; j < 60; ++j)
        for (int i = 0; i < 60; ++i)
            for (int k = 0; k < 4; ++k) {
                const size_t c = size_t(j * 60 + i);
                CHECK(near(g.cells[c].h[k] - before.cells[c].h[k], at(all[0], drops, i + (k & 1), j + (k >> 1))));
            }
    const float west = 0.5f * (at(all[0], drops, 1, 30) + at(all[0], drops, 2, 30));
    CHECK(west > 80.0f && near(models[0].pos[1], -100.0f + west));  // the ground's own way down under it
    CHECK(near(models[1].pos[1], -100.0f) && near(models[2].pos[1], -100.0f));
}
