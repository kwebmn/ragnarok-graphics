// 3.0.27-beta.43: the waters of the near ring as one (core/ring_water), a seam's change carried (core/seam_carry)
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/gnd.hpp"
#include "core/near_ring.hpp"
#include "core/ring_water.hpp"
#include "core/seam_carry.hpp"
#include "core/terrain.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

const float kNone = std::nanf("");

gnd::Ground flatGround(int w, int h, float y, const std::string& tex) {
    gnd::Ground g;
    g.width = w, g.height = h, g.zoom = 10.0f;
    g.textures = {tex};
    gnd::Lightmap lm;
    for (uint8_t& b : lm.brightness) b = 200;
    for (uint8_t& c : lm.rgb) c = 0;
    g.lightmaps.push_back(lm);
    gnd::Surface s;
    s.texture = 0;
    s.lightmap = 0;
    g.surfaces.push_back(s);
    gnd::Cell c;
    for (float& v : c.h) v = y;
    c.top = 0;
    g.cells.assign(size_t(w) * size_t(h), c);
    return g;
}

// a merged grid over ours (0, 0) .. and the pieces east of it, each `under` of its columns under the map before
struct Ring {
    nearring::Merged m;
    std::vector<uint8_t> wet;
    std::vector<ringwater::Level> levels;
    ringwater::Level ours;
    size_t at(int x, int y) const { return size_t(y + m.oy) * size_t(m.g.width) + size_t(x + m.ox); }
    gnd::Cell& cell(int x, int y) { return m.g.cells[at(x, y)]; }
    void flat(int x, int y, float v) {
        for (float& h : cell(x, y).h) h = v;
    }
};

// a cell's surface's corner (x, y ours; k 0 the near left, 1 right, 2 far left, 3 far right)
float surf(const Ring& r, const ringwater::Waters& w, int x, int y, int k) {
    const size_t i = r.at(x, y) * 4 + size_t(k);
    return i < w.surface.size() ? w.surface[i] : -999.0f;
}
bool has(const Ring& r, const ringwater::Waters& w, int x, int y) { return std::isfinite(surf(r, w, x, y, 0)); }

// ours 10 x 8 at `bed`, its water at `level` (NaN none); each piece's width, bed and level east of the one before
struct Next {
    int width;
    float bed, level;
    int under = 0;  // columns of it under the one before
};
Ring ringOf(float bed, float level, const std::vector<Next>& next) {
    const gnd::Ground ours = flatGround(10, 8, bed, "ours.bmp");
    std::vector<gnd::Ground> grounds;
    for (const Next& n : next) grounds.push_back(flatGround(n.width, 8, n.bed, "theirs.bmp"));
    std::vector<nearring::Piece> pieces;
    Ring r;
    int x = 10;
    for (size_t k = 0; k < next.size(); ++k) {
        const int first = x - next[k].under;
        // its middle from ours, the game's cells (two a ground cell)
        pieces.push_back({&grounds[k], 2.0f * (float(first) + float(next[k].width) * 0.5f - 5.0f), 0.0f, 0.0f});
        x = first + next[k].width;
        r.levels.push_back({next[k].level, 0.0f});
    }
    r.m = nearring::merge(ours, pieces);
    r.ours = {level, 0.0f};
    r.wet = ringwater::wetCells(r.m, r.levels, r.ours);
    return r;
}
ringwater::Waters over(const Ring& r) { return ringwater::over(r.m, r.wet, r.levels, r.ours); }

}  // namespace

TEST(seam_carry_goes_over_its_points) {
    const int w = 12, h = 5;
    std::vector<float> given(size_t(w * h), kNone);
    for (int y = 0; y < h; ++y) given[size_t(y * w)] = 8.0f;  // the west side's: 8 each
    std::vector<uint8_t> mine(size_t(w * h), 1);
    for (int y = 0; y < h; ++y) mine[size_t(y * w + 9)] = 0;  // not over this column
    const nearring::Carried c = nearring::carry(given, mine, w, h, 8);
    CHECK_EQ(c.change.size(), size_t(w * h));
    CHECK_EQ(c.distance.size(), size_t(w * h));
    if (c.change.size() != size_t(w * h) || c.distance.size() != size_t(w * h)) return;
    CHECK(std::fabs(c.change[size_t(2 * w)] - 8.0f) < 1e-4f && std::fabs(c.distance[size_t(2 * w)]) < 1e-4f);
    CHECK(std::fabs(c.change[size_t(2 * w + 5)] - 8.0f) < 1e-3f);    // all alike: the same
    CHECK(std::fabs(c.distance[size_t(2 * w + 5)] - 5.0f) < 1e-3f);  // five off
    CHECK_EQ(c.nearest[size_t(2 * w + 5)], int32_t(2 * w));
    CHECK(std::isnan(c.change[size_t(2 * w + 8)]));  // the reach's end
    CHECK(std::isnan(c.change[size_t(2 * w + 10)]) && c.nearest[size_t(2 * w + 10)] == -1);  // past the column
    // two given apart: one's own at it, between them both weighed
    std::vector<float> two(size_t(w * h), kNone);
    two[size_t(2 * w)] = 0.0f, two[size_t(2 * w + 6)] = 12.0f;
    const nearring::Carried t = nearring::carry(two, std::vector<uint8_t>(size_t(w * h), 1), w, h, 8);
    CHECK(std::fabs(t.change[size_t(2 * w + 6)] - 12.0f) < 1e-4f);
    CHECK(std::fabs(t.change[size_t(2 * w + 3)] - 6.0f) < 0.01f);
    CHECK(t.change[size_t(2 * w + 1)] > 0.0f && t.change[size_t(2 * w + 1)] < t.change[size_t(2 * w + 2)]);
}

TEST(ring_water_wet_cells_by_their_owner) {
    Ring r = ringOf(20.0f, 10.0f, {{6, 5.0f, 0.0f}, {6, 5.0f, 12.0f}, {6, 5.0f, kNone}});
    CHECK_EQ(r.wet.size(), r.m.g.cells.size());
    if (r.wet.size() != r.m.g.cells.size()) return;
    CHECK(r.wet[r.at(3, 3)]);     // ours 10 under its water
    CHECK(r.wet[r.at(12, 3)]);    // the first's bed at 5 under its water at 0
    CHECK(!r.wet[r.at(18, 3)]);   // the second's over its at 12
    CHECK(!r.wet[r.at(24, 3)]);   // no water known
    r.levels[1].waves = 8.0f;     // its waves' height reaches it (12 - 8 < 5): the game lays its water there
    r.wet = ringwater::wetCells(r.m, r.levels, r.ours);
    CHECK(r.wet[r.at(18, 3)]);
}

// two neighbours' water at one level: flat all over, none where the ground is over it
TEST(ring_water_one_level_flat) {
    Ring r = ringOf(-20.0f, kNone, {{30, 30.0f, 10.0f}, {30, 30.0f, 10.0f}});
    r.flat(15, 4, -5.0f);
    r.wet = ringwater::wetCells(r.m, r.levels, r.ours);
    const ringwater::Waters w = over(r);
    CHECK_EQ(w.surface.size(), r.m.g.cells.size() * 4);
    CHECK(!has(r, w, 5, 4));  // ours: none
    CHECK(!has(r, w, 15, 4));
    CHECK_EQ(w.flooded, size_t(0));
    for (int x : {12, 25, 39, 40, 55, 69})
        for (int k = 0; k < 4; ++k) CHECK(std::fabs(surf(r, w, x, 4, k) - 10.0f) < 1e-3f);
}

// Our river (its water at -10) running into a neighbour's lower one at 10: theirs at our edge ours' level, its own
// kBorderMost off, falling between; its bank the raised water reaches under it too, a hollow it does not reach dry
TEST(ring_water_ours_let_into_the_next) {
    Ring r = ringOf(20.0f, -10.0f, {{60, 30.0f, 10.0f}});
    for (int x = 12; x < 30; ++x) r.flat(x, 7, 0.0f);                    // its north bank, dry over its water at 10
    for (int x = 14; x < 19; ++x)
        for (int y = 0; y < 3; ++y) r.flat(x, y, -60.0f);                // a hill
    r.flat(16, 1, -5.0f);                                                // a hollow in it, under the surface there
    r.wet = ringwater::wetCells(r.m, r.levels, r.ours);
    const ringwater::Waters w = over(r);
    CHECK_EQ(w.surface.size(), r.m.g.cells.size() * 4);
    CHECK(std::fabs(surf(r, w, 9, 4, 1) + 10.0f) < 1e-3f);   // ours flat
    CHECK(std::fabs(surf(r, w, 10, 4, 0) + 10.0f) < 1e-3f);  // theirs at the seam: ours' level
    float before = -10.0f;
    for (int x = 10; x < 10 + nearring::kBorderMost; ++x) {  // falling to its own, no step between two cells
        CHECK(std::fabs(surf(r, w, x, 4, 0) - before) < 1e-3f);
        CHECK(surf(r, w, x, 4, 1) >= before - 1e-3f && surf(r, w, x, 4, 1) < before + 2.0f);
        before = surf(r, w, x, 4, 1);
    }
    CHECK(std::fabs(surf(r, w, 10 + nearring::kBorderMost, 4, 0) - 10.0f) < 1e-3f);
    CHECK(std::fabs(surf(r, w, 60, 4, 0) - 10.0f) < 1e-3f);
    CHECK(has(r, w, 13, 7));   // the bank at 0 under the surface near the seam: flooded
    CHECK(!has(r, w, 29, 7));  // farther on over it: dry still
    CHECK(!has(r, w, 16, 1));  // the hollow no water reaches
    CHECK(!has(r, w, 15, 1));  // the hill
    CHECK(w.flooded > 5 && w.flooded < 20);
}

// Placed by the portals, its first columns under ours: the slope begins at our edge
TEST(ring_water_slope_from_our_edge) {
    const Ring r = ringOf(20.0f, -10.0f, {{60, 30.0f, 10.0f, 6}});
    const ringwater::Waters w = over(r);
    CHECK(std::fabs(surf(r, w, 10, 4, 0) + 10.0f) < 1e-3f);
    CHECK(std::fabs(surf(r, w, 10 + nearring::kBorderMost, 4, 0) - 10.0f) < 1e-3f);
}

// Two neighbours' waters at two levels: the higher keeps its own, the lower comes up to it at the seam
TEST(ring_water_two_neighbours_meet_at_the_higher) {
    const Ring r = ringOf(-40.0f, kNone, {{40, 30.0f, 10.0f}, {40, 30.0f, -20.0f}});
    const ringwater::Waters w = over(r);
    CHECK(std::fabs(surf(r, w, 50, 4, 0) + 20.0f) < 1e-3f);  // the second at its own, at the seam (x 50) and on
    CHECK(std::fabs(surf(r, w, 60, 4, 0) + 20.0f) < 1e-3f);
    CHECK(std::fabs(surf(r, w, 49, 4, 1) + 20.0f) < 1e-3f);  // the first there: the second's
    CHECK(std::fabs(surf(r, w, 50 - nearring::kBorderMost, 4, 0) - 10.0f) < 1e-3f);
}

// 3.0.27-beta.57 (F106: where ein_fild07 and yuno_fild11 meet a wave 200 high over the lake, 12.6 up a cell; 1875
// cells steeper than 8 on 15 of the 180 rings): two lakes further than nearring::kWatersApart apart, their seam
// eased - each level up to its shore, the bank between dry; less apart - one surface from the higher to the lower
TEST(ring_water_two_lakes_far_apart_each_its_level) {
    const auto steepest = [](const Ring& r, const ringwater::Waters& w) {
        float most = 0.0f;
        for (int x = 10; x < 70; ++x)
            for (int y = 0; y < 8; ++y)
                if (has(r, w, x, y)) most = std::max(most, std::fabs(surf(r, w, x, y, 1) - surf(r, w, x, y, 0)));
        return most;
    };
    Ring far = ringOf(-60.0f, kNone, {{30, 18.0f, 0.0f}, {30, 220.0f, 200.0f}});
    nearring::easeBetween(far.m, nearring::kBetween, {0.0f, 200.0f}, {0, 0});
    const ringwater::Waters w = ringwater::over(far.m, far.wet, far.levels, far.ours);
    CHECK(steepest(far, w) < 1e-3f);
    CHECK(std::fabs(surf(far, w, 25, 4, 0)) < 1e-3f);           // the higher at its level
    CHECK(std::fabs(surf(far, w, 60, 4, 0) - 200.0f) < 1e-3f);  // the lower at its own
    CHECK(!has(far, w, 39, 4) && !has(far, w, 40, 4));          // the bank, over both
    CHECK(w.flooded == 0);
    Ring near = ringOf(-60.0f, kNone, {{30, 18.0f, 0.0f}, {30, 60.0f, 40.0f}});
    nearring::easeBetween(near.m, nearring::kBetween, {0.0f, 40.0f}, {0, 0});
    const ringwater::Waters down = ringwater::over(near.m, near.wet, near.levels, near.ours);
    CHECK(has(near, down, 39, 4) && has(near, down, 40, 4));
    CHECK(std::fabs(surf(near, down, 40, 4, 0)) < 1e-3f);
    CHECK(steepest(near, down) > 1.0f && steepest(near, down) < 2.6f);  // 40 over 24 cells
}

// Our ground by the seam dry and lower than the neighbour's water: that water comes down to it, none hanging over it
TEST(ring_water_down_to_lower_dry_ground) {
    const Ring r = ringOf(22.0f, kNone, {{60, 30.0f, 10.0f}});  // ours at 22, no water of its own
    const ringwater::Waters w = over(r);
    CHECK(std::fabs(surf(r, w, 10, 4, 0) - 22.0f) < 1e-3f);
    CHECK(surf(r, w, 20, 4, 0) < 22.0f && surf(r, w, 20, 4, 0) > 10.0f);
    CHECK(std::fabs(surf(r, w, 10 + nearring::kBorderMost, 4, 0) - 10.0f) < 1e-3f);
    const Ring high = ringOf(-22.0f, kNone, {{60, 30.0f, 10.0f}});  // ours over it: flat to the bank
    const ringwater::Waters flat = over(high);
    CHECK(std::fabs(surf(high, flat, 10, 4, 0) - 10.0f) < 1e-3f);
}

// 3.0.27-beta.48 (ein_fild04's river into Einbroch: a step of 12): our river's bed up to its surface at the seam - no
// depth there for the neighbour's higher water to meet, so it comes down to that ground as to a dry one
TEST(ring_water_ours_no_depth_at_the_seam) {
    Ring r = ringOf(38.0f, 35.0f, {{60, 38.0f, 23.0f}});
    for (int y = 0; y < 8; ++y) {
        r.cell(9, y).h[1] = r.cell(9, y).h[3] = 35.0f;
        r.cell(10, y).h[0] = r.cell(10, y).h[2] = 35.0f;
    }
    r.wet = ringwater::wetCells(r.m, r.levels, r.ours);
    const ringwater::Waters w = over(r);
    CHECK(std::fabs(surf(r, w, 9, 4, 1) - 35.0f) < 1e-3f);
    CHECK(std::fabs(surf(r, w, 10, 4, 0) - 35.0f) < 1e-3f);
    CHECK(surf(r, w, 20, 4, 0) < 35.0f && surf(r, w, 20, 4, 0) > 23.0f);
    CHECK(std::fabs(surf(r, w, 10 + nearring::kBorderMost, 4, 0) - 23.0f) < 1e-3f);
}

// 3.0.27-beta.48 (yuno_fild03 by yuno_fild02 - ten edges, 10.6 at the most; einbech by Einbroch's channel): cells the
// easing laid under the water, flooded from it, end at a lower dry ground across too - the surface down to it as from
// the cells wet in the map, none hanging over the seam
TEST(ring_water_flooded_cells_down_to_dry_ground) {
    Ring r = ringOf(17.0f, kNone, {{60, 30.0f, 6.0f}});
    for (int y = 0; y < 8; ++y)
        for (int x = 10; x < 16; ++x) r.flat(x, y, -10.0f);  // its bank, dry in the map
    r.wet = ringwater::wetCells(r.m, r.levels, r.ours);
    for (int y = 0; y < 8; ++y)
        for (int x = 10; x < 16; ++x) r.flat(x, y, 17.0f);  // the easing: down to ours
    const ringwater::Waters w = over(r);
    CHECK(has(r, w, 15, 4));  // the bank flooded by the water beside it
    int ends = 0;
    for (int x = 10; x < 40; ++x) {
        if (!has(r, w, x, 4)) continue;
        if (has(r, w, x - 1, 4)) {
            CHECK(std::fabs(surf(r, w, x, 4, 0) - surf(r, w, x - 1, 4, 1)) < 1e-3f);
            continue;
        }
        ++ends;
        CHECK(17.0f - surf(r, w, x, 4, 0) < 0.5f);  // its end at the ground, nothing hanging
    }
    CHECK_EQ(ends, 1);
    CHECK(std::fabs(surf(r, w, 10 + nearring::kBorderMost, 4, 0) - 6.0f) < 1e-3f);
}

// 3.0.27-beta.52 (F103; hu_fild01's north on TestHD 22.12: a tilted blue plate in the air over the chasm's end): a
// neighbour's shallow pool by its edge, our chasm's floor 81 under it - eased down with its ground it was a sheet of
// water lying on the chasm's side. Alone, most of it far under its level, steeper than any water lies: none. A lake
// with such an end keeps its water, a pool let down a little too, and one a water runs on from
TEST(ring_water_a_pool_fallen_into_a_chasm) {
    const auto poolBy = [](float floor, float ourLevel, int longer) {  // its pool 8 + `longer` cells from the seam
        Ring r = ringOf(floor, ourLevel, {{60, -30.0f, 0.0f}});
        for (int y = 2; y < 6; ++y)
            for (int x = 10; x < 18 + longer; ++x) r.flat(x, y, 6.0f);
        r.wet = ringwater::wetCells(r.m, r.levels, r.ours);
        // the easing: its ground from the chasm's floor up to its own over kBorderMost cells
        for (int y = 0; y < 8; ++y)
            for (int x = 10; x < 10 + nearring::kBorderMost; ++x)
                for (int k = 0; k < 4; ++k) {
                    float& h = r.cell(x, y).h[k];
                    const float t = float(x + (k & 1) - 10) / float(nearring::kBorderMost);
                    h += floor * (1.0f - t * t * (3.0f - 2.0f * t));
                }
        return r;
    };
    const auto cellsOf = [](const Ring& r, const ringwater::Waters& w) {
        size_t n = 0;
        for (int y = 0; y < 8; ++y)
            for (int x = 10; x < 70; ++x) n += has(r, w, x, y);
        return n;
    };
    const Ring fallen = poolBy(81.0f, kNone, 0);
    CHECK_EQ(cellsOf(fallen, over(fallen)), size_t(0));
    const Ring lake = poolBy(81.0f, kNone, 40);  // a lake's end alone let down
    const ringwater::Waters its = over(lake);
    CHECK(cellsOf(lake, its) >= size_t(160) && std::fabs(surf(lake, its, 50, 4, 0)) < 1e-3f);
    const Ring little = poolBy(12.0f, kNone, 0);
    CHECK(cellsOf(little, over(little)) >= size_t(20));
    const Ring runsOn = poolBy(81.0f, 60.0f, 0);  // our river across, 21 deep there
    CHECK(cellsOf(runsOn, over(runsOn)) >= size_t(8));
}

// The easing raised a wet cell out of its water: none there; a gap filled between two of them its nearest's
TEST(ring_water_risen_cells_and_gaps) {
    Ring r = ringOf(-40.0f, kNone, {{30, 30.0f, 10.0f}, {30, 30.0f, 10.0f}});
    r.flat(20, 4, 0.0f);  // after the merge: eased up over its water at 10
    const ringwater::Waters w = over(r);
    CHECK(!has(r, w, 20, 4) && has(r, w, 21, 4));
    CHECK_EQ(w.dried, size_t(1));
    Ring g = ringOf(-40.0f, kNone, {{30, 30.0f, 10.0f}, {30, 30.0f, -20.0f}});
    g.m.filled.assign(g.m.g.cells.size(), 0);
    for (int x = 38; x < 42; ++x)  // four columns by the seam as a gap's filled
        for (int y = 0; y < 8; ++y) g.m.owner[g.at(x, y)] = -2, g.m.filled[g.at(x, y)] = 1, g.wet[g.at(x, y)] = 0;
    const ringwater::Waters over2 = over(g);
    for (int x = 38; x < 42; ++x) CHECK(has(g, over2, x, 4));
    CHECK(std::fabs(surf(g, over2, 40, 4, 0) + 20.0f) < 1e-3f);  // the higher's half at its level
    CHECK(std::fabs(surf(g, over2, 39, 4, 1) + 20.0f) < 1e-3f);  // the lower's half up to it
}

namespace {

double areaOf(const terrain::Mesh& w, int* longSides, int* acrossBlocks) {
    double area = 0.0;
    for (const terrain::Batch& b : w.batches)
        for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
            const terrain::Vertex* v[3];
            for (uint32_t k = 0; k < 3; ++k) v[k] = &w.vertices[b.firstVertex + w.indices[i + k]];
            const double cross = double(v[1]->pos[0] - v[0]->pos[0]) * double(v[2]->pos[2] - v[0]->pos[2]) -
                                 double(v[1]->pos[2] - v[0]->pos[2]) * double(v[2]->pos[0] - v[0]->pos[0]);
            area += std::fabs(cross) * 0.5 / 100.0;  // cells of 10 x 10
            float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
            for (int k = 0; k < 3; ++k) {  // in our cells (ours 10 x 8, its middle at 0)
                const float at[2] = {v[k]->pos[0] / 10.0f + 5.0f, v[k]->pos[2] / 10.0f + 4.0f};
                for (int a = 0; a < 2; ++a) lo[a] = std::min(lo[a], at[a]), hi[a] = std::max(hi[a], at[a]);
            }
            for (int a = 0; a < 2; ++a) {
                if (hi[a] - lo[a] > float(nearring::kWaterRun) + 1e-3f && longSides) ++*longSides;
                const float block = std::floor((lo[a] + 1e-3f) / float(nearring::kWaterRun));
                if (hi[a] > (block + 1.0f) * float(nearring::kWaterRun) + 1e-3f && acrossBlocks) ++*acrossBlocks;
            }
        }
    return area;
}

}  // namespace

// The mesh: every wet cell of theirs once, none of ours; joined where level, no longer than a run, none across a
// block's line; by our edge and on a slope a quad a cell, at its corners' surface
TEST(ring_water_mesh_covers_each_cell_once) {
    Ring r = ringOf(20.0f, 10.0f, {{70, 30.0f, 10.0f}});
    for (int x = 21; x < 26; ++x)
        for (int y = 2; y < 6; ++y) r.flat(x, y, -40.0f);  // an island
    r.wet = ringwater::wetCells(r.m, r.levels, r.ours);
    const ringwater::Waters w = over(r);
    const gnd::Ground ours = flatGround(10, 8, 20.0f, "ours.bmp");
    const terrain::Mesh mesh = ringwater::meshOf(r.m, ours, w.surface);
    int longSides = 0, acrossBlocks = 0;
    CHECK(std::fabs(areaOf(mesh, &longSides, &acrossBlocks) - (70.0 * 8.0 - 5.0 * 4.0)) < 1e-3);
    CHECK_EQ(longSides, 0);
    CHECK_EQ(acrossBlocks, 0);
    CHECK(mesh.vertices.size() < 70u * 8u * 4u / 4u);  // joined
    float least = 1e9f;
    size_t onSeam = 0;
    for (const terrain::Vertex& v : mesh.vertices) {
        CHECK(std::fabs(v.pos[1] - 10.0f) < 1e-3f);
        least = std::min(least, v.pos[0]);
        onSeam += std::fabs(v.pos[0] - 50.0f) < 1e-3f ? 1 : 0;
    }
    CHECK(std::fabs(least - 50.0f) < 1e-3f);  // our east edge (x 50 by our middle): none of ours
    CHECK_EQ(onSeam, size_t(16));             // its eight cells there two corners each
    // the picture goes on from ours: every four cells of ours
    for (const terrain::Vertex& v : mesh.vertices)
        CHECK(std::fabs(v.uv[0] - (v.pos[0] / 10.0f + 5.0f) * 0.25f) < 1e-3f);
    const Ring s = ringOf(20.0f, -10.0f, {{60, 30.0f, 10.0f}});
    const ringwater::Waters sw = over(s);
    const terrain::Mesh sloped = ringwater::meshOf(s.m, ours, sw.surface);
    CHECK(std::fabs(areaOf(sloped, nullptr, nullptr) - 60.0 * 8.0) < 1e-3);
    float top = 1e9f, low = -1e9f;
    for (const terrain::Vertex& v : sloped.vertices) top = std::min(top, v.pos[1]), low = std::max(low, v.pos[1]);
    CHECK(std::fabs(top + 10.0f) < 1e-3f && std::fabs(low - 10.0f) < 1e-3f);
    CHECK(sloped.vertices.size() >= size_t(nearring::kBorderMost - 1) * 8u * 4u);
}
