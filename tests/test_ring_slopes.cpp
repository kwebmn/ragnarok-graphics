// 3.0.27-beta.54 (TestHD 22.12, Geffen's west gate in winter: a green wall 55 high over a flat plateau of the makers'):
// the walls the ring's own easing made spread over the ground round them (core/ring_slopes)
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "core/ring_slopes.hpp"
#include "several_threads.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

gnd::Ground flat(int w, int h, float y) {
    gnd::Ground g;
    g.width = w, g.height = h, g.zoom = 10.0f;
    g.textures = {"grass.bmp"};
    g.lightmaps.push_back({});
    gnd::Surface s;
    s.texture = 0, s.lightmap = 0;
    g.surfaces.push_back(s);
    gnd::Cell c;
    for (float& v : c.h) v = y;
    c.top = 0;
    g.cells.assign(size_t(w) * size_t(h), c);
    return g;
}

gnd::Cell& cell(gnd::Ground& g, int x, int y) { return g.cells[size_t(y) * size_t(g.width) + size_t(x)]; }

float range(const float (&h)[4]) { return std::max({h[0], h[1], h[2], h[3]}) - std::min({h[0], h[1], h[2], h[3]}); }

// ours 20 x 20 flat at 0, a neighbour `east` of it as wide as it is, laid beside it - its cell x at 20 + x
struct Ring {
    gnd::Ground ours = flat(20, 20, 0.0f);
    gnd::Ground east;
    nearring::Merged m;
    ringslopes::Heights makers;
    ringslopes::Piece piece;
    std::vector<uint8_t> houses;
    explicit Ring(const gnd::Ground& g) : east(g) {
        m = nearring::merge(ours, {{&east, 20.0f + float(g.width), 0.0f, 0.0f}});  // the game's cells: two of these
        makers = ringslopes::heightsOf(east);
        piece.makers = &makers, piece.width = g.width, piece.height = g.height;
        piece.x0 = 20, piece.y0 = 0;
    }
    gnd::Cell& at(int x, int y) { return cell(m.g, x, y); }
    // our easing's: the neighbour's ground from its column x on `by` higher (up is -y), its cell x the wall
    void wall(int x, float by) {
        for (int y = 0; y < 20; ++y)
            for (int i = x; i < m.g.width; ++i)
                for (int k = 0; k < 4; ++k)
                    if (i > x || k == 1 || k == 3) at(i, y).h[k] -= by;
    }
};

// the steepest of the neighbour's cells
float steepest(Ring& r) {
    float most = 0;
    for (int y = 0; y < 20; ++y)
        for (int x = 20; x < r.m.g.width; ++x) most = std::max(most, range(r.at(x, y).h));
    return most;
}

// a box standing at 0 (up is -y), as core/rsm gives a file: wide x deep, tall
void box(rsm::Model& f, float x0, float z0, float x1, float z1, float bottom, float top) {
    const float xs[2] = {x0, x1}, zs[2] = {z0, z1};
    for (int s = 0; s < 2; ++s) {
        rsm::Face a, b;  // two of its sides, corner to corner: all eight of its corners in them
        const float x = xs[s];
        const float p[4][3] = {{x, bottom, zs[0]}, {x, bottom, zs[1]}, {x, top, zs[0]}, {x, top, zs[1]}};
        for (int c = 0; c < 3; ++c)
            for (int k = 0; k < 3; ++k) a.pos[c][k] = p[c][k], b.pos[c][k] = p[c + 1][k];
        f.faces.push_back(a), f.faces.push_back(b);
    }
    f.lo[0] = std::min(f.lo[0], x0), f.hi[0] = std::max(f.hi[0], x1);
    f.lo[1] = std::min(f.lo[1], top), f.hi[1] = std::max(f.hi[1], bottom);
    f.lo[2] = std::min(f.lo[2], z0), f.hi[2] = std::max(f.hi[2], z1);
}

}  // namespace

// the wall of one cell our easing made on ground its makers had flat: taken over the ground round it, sixteen cells
// either way; past them, and ours, as they were
TEST(ring_slopes_a_wall_of_ours_spread) {
    Ring r(flat(60, 20, 0.0f));
    r.wall(50, 60.0f);  // merged x 50: a cell 60 steep
    CHECK(std::fabs(steepest(r) - 60.0f) < 1e-3f);
    std::vector<float> moved;
    const ringslopes::Told told = ringslopes::spread(r.m, {r.piece}, &moved);
    CHECK_EQ(told.steep, size_t(20));
    CHECK(told.corners > 1000);
    CHECK(steepest(r) < 4.0f);  // 60 over its 33 cells
    bool ours = true, past = true, falls = true;
    for (int y = 0; y < 20; ++y) {
        for (int x = 0; x < 20; ++x)
            for (const float v : r.at(x, y).h) ours = ours && v == 0.0f;
        for (int x = 68; x < 80; ++x)
            for (const float v : r.at(x, y).h) past = past && v == -60.0f;
        for (int x = 34; x < 67; ++x) falls = falls && r.at(x, y).h[1] < r.at(x, y).h[0] + 1e-3f;
    }
    CHECK(ours);
    CHECK(past);
    CHECK(falls);  // up all the way (up is -y)
    CHECK_EQ(moved.size(), r.m.g.cells.size());
    if (moved.size() != r.m.g.cells.size()) return;
    const gnd::Cell& c = r.at(45, 10);
    CHECK(std::fabs(moved[10 * 80 + 45] - (c.h[0] + c.h[1] + c.h[2] + c.h[3]) / 4.0f) < 1e-3f);  // it lay at 0
    CHECK(moved[10 * 80 + 45] < -5.0f);
    CHECK(moved[10 * 80 + 10] == 0.0f && moved[10 * 80 + 75] == 0.0f);
}

// the census after the walls were spread (22.12): along our seams 13812 cells lit over 12 apart from the ones across,
// 11168 with the walls left - the slope began at the seam itself, a line of another light along it: it begins gently
// there, and ends so
TEST(ring_slopes_gentle_by_what_stays) {
    Ring r(flat(60, 20, 0.0f));
    r.wall(28, 60.0f);  // eight cells in from the seam
    ringslopes::spread(r.m, {r.piece});
    const auto slope = [&r](int x) { return range(r.at(x, 10).h); };
    const float middle = slope(32);
    CHECK(middle > 2.0f && middle < 4.0f);
    CHECK(slope(20) < middle / 4.0f && slope(44) < middle / 4.0f);  // at the seam, at the far end (44 the last)
    CHECK(slope(21) < middle / 2.0f && slope(43) < middle / 2.0f);
    float sum = 0.0f;
    for (int x = 20; x < 46; ++x) sum += slope(x);
    CHECK(std::fabs(sum - 60.0f) < 0.1f);  // up all of it
}

// the makers' own cliff no fault: a ring with nothing steep of ours byte for byte as it was; beside a wall of ours it
// keeps its height - in a cell, and as a step between two
TEST(ring_slopes_the_makers_cliffs_kept) {
    gnd::Ground g = flat(60, 20, 0.0f);
    for (int y = 0; y < 20; ++y) {
        for (int x = 24; x < 60; ++x)  // its cell 24 a slope 40 high
            for (int k = 0; k < 4; ++k)
                if (x > 24 || k == 1 || k == 3) cell(g, x, y).h[k] = -40.0f;
        for (int x = 34; x < 60; ++x)  // a step 30 high between its cells 33 and 34
            for (float& v : cell(g, x, y).h) v = -70.0f;
    }
    Ring r(g);
    const nearring::Merged before = r.m;
    std::vector<float> moved;
    ringslopes::Told told = ringslopes::spread(r.m, {r.piece}, &moved);
    bool same = true;
    for (size_t i = 0; i < before.g.cells.size(); ++i)
        for (int k = 0; k < 4; ++k) same = same && before.g.cells[i].h[k] == r.m.g.cells[i].h[k];
    CHECK(same);
    CHECK(told.steep == 0 && told.corners == 0);
    r.wall(48, 60.0f);  // ours, between them
    told = ringslopes::spread(r.m, {r.piece}, &moved);
    CHECK_EQ(told.steep, size_t(20));
    const float slope = r.at(44, 10).h[0] - r.at(44, 10).h[1], step = r.at(53, 10).h[1] - r.at(54, 10).h[0];
    CHECK(slope > 40.0f && slope < 44.0f);  // its own 40 and its cell's part of ours
    CHECK(step > 29.0f && step < 31.5f);
}

// ours, the lids, a pit and a piece held stay as they lie
TEST(ring_slopes_what_stays) {
    Ring held(flat(60, 20, 0.0f));
    held.wall(50, 60.0f);
    held.piece.held = true;
    CHECK_EQ(ringslopes::spread(held.m, {held.piece}).corners, size_t(0));
    CHECK(std::fabs(steepest(held) - 60.0f) < 1e-3f);
    Ring r(flat(60, 20, 0.0f));
    r.wall(50, 60.0f);
    const size_t all = r.m.g.cells.size();
    r.m.pit.assign(all, 0), r.m.healed.assign(all, 0);
    for (int y = 0; y < 20; ++y) r.m.pit[size_t(y * 80 + 55)] = 1, r.m.healed[size_t(y * 80 + 40)] = 1;
    ringslopes::spread(r.m, {r.piece});
    bool stay = true;
    for (int y = 0; y < 20; ++y)
        for (int k = 0; k < 4; ++k) stay = stay && r.at(55, y).h[k] == -60.0f && r.at(40, y).h[k] == 0.0f;
    CHECK(stay);
    CHECK(std::fabs(r.at(39, 10).h[1]) < 1e-4f && std::fabs(r.at(56, 10).h[0] + 60.0f) < 1e-4f);  // joined to them yet
    CHECK(steepest(r) < 6.5f);  // over what is left between
}

// a corner under its map's water stays under it, a dry one over it
TEST(ring_slopes_the_water_kept) {
    Ring r(flat(60, 20, 10.0f));  // ten under the water at 0
    r.wall(50, 60.0f);           // from its cell 30 on 50 over it
    r.piece.level = 0.0f;
    std::vector<uint8_t> wet;
    for (const gnd::Cell& c : r.m.g.cells)
        for (const float v : c.h) wet.push_back(v > 0.0f);
    CHECK_EQ(ringslopes::spread(r.m, {r.piece}).steep, size_t(20));
    CHECK(steepest(r) < 8.0f);  // over the sixteen cells of the land's side, all but nine of it
    bool kept = true;
    for (size_t i = 0; i < r.m.g.cells.size(); ++i)
        for (int k = 0; k < 4; ++k)
            if (int(i % 80) >= 20) kept = kept && (r.m.g.cells[i].h[k] > 0.0f) == (wet[i * 4 + size_t(k)] != 0);
    CHECK(kept);
    CHECK(r.at(49, 10).h[1] >= 1.0f - 1e-3f && r.at(51, 10).h[0] <= -1.0f + 1e-3f);
}

// a gap filled between the maps: nobody's ground - a wall in it spread too; its water's corners stay
TEST(ring_slopes_a_filled_gap) {
    Ring r(flat(60, 20, 0.0f));
    r.wall(50, 60.0f);
    const size_t all = r.m.g.cells.size();
    r.m.filled.assign(all, 0), r.m.gapWater.assign(all * 4, std::nanf(""));
    for (int y = 0; y < 20; ++y)
        for (int x = 48; x < 53; ++x) r.m.filled[size_t(y * 80 + x)] = 1, r.m.owner[size_t(y * 80 + x)] = -2;
    nearring::Merged wet = r.m;
    CHECK_EQ(ringslopes::spread(r.m, {r.piece}).steep, size_t(20));
    CHECK(steepest(r) < 4.0f);
    for (int y = 0; y < 20; ++y)
        for (int k = 0; k < 4; ++k) wet.gapWater[size_t(y * 80 + 52) * 4 + size_t(k)] = -70.0f;
    ringslopes::spread(wet, {r.piece});
    CHECK(std::fabs(cell(wet.g, 52, 10).h[0] + 60.0f) < 1e-4f);
}

// a house by the seam: its ground turned under it by an ease (4 a cell: no wall) moved as one again, its makers' relief
// under it as it was; the ground round it takes the turn
TEST(ring_slopes_a_house_moves_as_one) {
    gnd::Ground g = flat(60, 20, 0.0f);
    for (float& v : cell(g, 32, 9).h) v = -3.0f;  // a stone of its makers' under it
    Ring r(g);
    for (int y = 0; y < 20; ++y)
        for (int x = 40; x < 80; ++x)
            for (int k = 0; k < 4; ++k)
                r.at(x, y).h[k] -= 4.0f * std::min(20.0f, float(x - 40 + (k == 1 || k == 3)));  // 80 over 20 cells
    const float foot[4] = {-10.0f, -40.0f, 60.0f, 30.0f};  // its cells 29 .. 36 of 60, 6 .. 13 of 20
    ringslopes::houseCells(r.east, foot, r.houses);
    CHECK_EQ(std::count(r.houses.begin(), r.houses.end(), 1), long(8 * 8));
    r.piece.houses = &r.houses;
    std::vector<float> moved;
    const auto turned = [&] {  // the change under it, the most less the least
        float lo = 1e9f, hi = -1e9f;
        for (int y = 6; y <= 13; ++y)
            for (int x = 49; x <= 56; ++x)
                for (int k = 0; k < 4; ++k) {
                    const float d = r.at(x, y).h[k] - cell(r.east, x - 20, y).h[k];
                    lo = std::min(lo, d), hi = std::max(hi, d);
                }
        return hi - lo;
    };
    CHECK(turned() > 31.0f);
    const ringslopes::Told told = ringslopes::spread(r.m, {r.piece}, &moved);
    CHECK_EQ(told.turned, size_t(8 * 8));
    CHECK(turned() < 3.0f);
    CHECK(steepest(r) < 14.0f);  // no wall by it
    CHECK(moved.size() == r.m.g.cells.size() &&
          std::fabs(moved[10 * 80 + 50] - moved[10 * 80 + 55]) > 15.0f);  // told of the turn taken back
}

// what stands on a wide foot is a house: not a tree (its crown wide, its trunk not), not a low bush; its foot as the
// map places it - its scale and its turn taken
TEST(ring_slopes_a_houses_foot) {
    rsm::Model house, tree, bush, tower;
    box(house, -30, -20, 30, 20, 0, -70);
    box(tree, -5, -5, 5, 5, 0, -40), box(tree, -45, -45, 45, 45, -40, -90);
    box(bush, -30, -30, 30, 30, 0, -15);
    box(tower, -22, -22, 22, 22, 0, -20), box(tower, -60, -60, 60, 60, -20, -200);  // wider above
    rsw::Model at;
    at.pos[0] = 500, at.pos[1] = -20, at.pos[2] = -300;
    float b[4] = {};
    CHECK(ringslopes::houseFoot(at, house, b));
    CHECK(std::fabs(b[0] - 470) < 1e-3f && std::fabs(b[1] + 320) < 1e-3f && std::fabs(b[2] - 530) < 1e-3f &&
          std::fabs(b[3] + 280) < 1e-3f);
    CHECK(!ringslopes::houseFoot(at, tree, b));
    CHECK(!ringslopes::houseFoot(at, bush, b));
    CHECK(ringslopes::houseFoot(at, tower, b));
    CHECK(std::fabs(b[2] - b[0] - 44) < 1e-3f);  // its foot, not its top
    at.rot[1] = 90;                              // a quarter turned: its long way along z
    CHECK(ringslopes::houseFoot(at, house, b));
    CHECK(std::fabs(b[2] - b[0] - 40) < 1e-2f && std::fabs(b[3] - b[1] - 60) < 1e-2f);
    for (float& s : at.scale) s = 0.5f;
    CHECK(!ringslopes::houseFoot(at, house, b));  // half as large: 20 x 30
    CHECK(!ringslopes::houseFoot(at, rsm::Model{}, b));
}

// 3.0.29-beta.46: walls too far apart to hear of each other settled each by itself, by several threads - the very same
// ground
TEST(ring_slopes_the_very_same_by_several_threads) {
    size_t most = 0;
    const auto ground = [&most](const parallel::For& run) {
        Ring r(flat(200, 20, 0.0f));
        for (int y = 0; y < 20; ++y)
            for (int x = 20; x < 220; ++x)
                for (float& v : r.at(x, y).h) v -= 0.25f * float((x * 7 + y * 3) % 5);  // none of it even
        r.wall(60, 60.0f), r.wall(130, -45.0f), r.wall(200, 80.0f);
        std::vector<float> all;
        const parallel::For counted = [&](size_t count, const std::function<void(size_t)>& body) {
            most = std::max(most, count);
            run(count, body);
        };
        const ringslopes::Told told =
            ringslopes::spread(r.m, {r.piece}, &all, run ? counted : parallel::For{});
        for (const size_t n : {told.steep, told.corners, told.turned}) all.push_back(float(n));
        for (const gnd::Cell& c : r.m.g.cells) all.insert(all.end(), c.h, c.h + 4);
        return all;
    };
    const std::vector<float> one = ground(nullptr);
    CHECK(one.size() == size_t(220 * 20 * 5 + 3) && one[size_t(220 * 20)] >= 60.0f);
    CHECK(ground(backwards()) == one);
    CHECK(most >= 3);  // the three walls' ground at least
    CHECK(ground(hostPool(3)) == one);
}
