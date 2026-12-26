// 3.0.19-beta.33 (the owner: «кстати, я так траву в 3д и не увидел»; the 3D view's concept: «объёмная трава с
// цветами»): the 3D view's grass as blades in the world round the eye - their grid, and its switch [view3d] grass
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/footsteps.hpp"
#include "core/grass3d.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "core/trample.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(grass3d_grid_round_the_eye) {
    const grass3d::Grid g = grass3d::gridFor(false);
    CHECK(g.side == grass3d::kSide && g.step > 0.0f);
    CHECK(g.clumps() == uint32_t(g.side) * uint32_t(g.side) * uint32_t(g.rings));  // 3.0.20-beta.25: each ring's
    CHECK(g.reachOf(0) > 40.0f && g.reachOf(0) < 80.0f);   // the first ring about the eye
    // 3.0.24-beta.111 (the owner: «огромные стебли, не выглядит как трава, толстые очень» - way Б): a clump of three
    // crossed cards in the first ring, two further off, six vertices a card; a clump about each 0.9 units; under a
    // million vertices a frame (the blades' some 5.5 million)
    CHECK(grass3d::kCardsNear == 3u && grass3d::kCardsFar == 2u && grass3d::kCardVertices == 6u);
    CHECK(g.tuftVertices(0) == 18u && g.tuftVertices(1) == 12u && g.tuftVertices(2) == 12u);
    CHECK(g.vertices() == g.roots() * (18u + 12u * 2u));
    CHECK(g.vertices() < 1000000u && g.step >= 0.8f && g.step <= 1.0f);
    const grass3d::Grid thin = grass3d::gridFor(true);  // a weak card's, keep_fps's: fewer, a little further apart
    CHECK(thin.clumps() * 2u <= g.clumps() && thin.step > g.step);
    CHECK(thin.reach() > 30.0f);
}

TEST(config_view3d_grass_on_by_default_and_live) {
    CHECK(parseConfig("").effects.grass3d);
    CHECK(!parseConfig("[view3d]\ngrass = 0\n").effects.grass3d);
    const settings::IniSetting* row = settings::findSetting("view3d.grass");
    CHECK(row != nullptr);
    if (row) CHECK(row->page == settings::Page::Game && row->control == settings::Control::Check);
    CHECK(appliesNow("view3d.grass"));
    CHECK(!(parseConfig("").effects == parseConfig("[view3d]\ngrass = 0\n").effects));
}

// 3.0.20-beta.25 (R-6YX3UF «трава в 3д режимі трошки далі не видна»: none past some 55 units): rings of roots round
// the eye, each twice as far out, its roots twice as far apart. 3.0.20-beta.27 (R-TBD86F «когда идешь трава двигается
// не естественно»: beta.25's rings had roots of their own and blades twice and four times as wide - a ring's edge went
// along with the eye, and the grass at a place changed its blades as it crossed): a ring takes the half units' cells
// of its own step's corners alone - its roots the nearer rings' roots in the same spots, a level each (levelOf); the
// finer ones grow in round them as the eye nears (presenceOf), a blade's width and height going with the distance
TEST(grass3d_rings_reach_further_each_twice_as_sparse) {
    const grass3d::Grid g = grass3d::gridFor(false);
    CHECK(g.rings == grass3d::kRings && g.rings == 3);
    CHECK(g.roots() == uint32_t(g.side) * uint32_t(g.side) && g.clumps() == g.roots() * 3u);  // its rings' roots
    CHECK(g.stepOf(1) == 2.0f * g.step && g.reachOf(1) == 2.0f * g.reachOf(0));
    CHECK(g.reach() == g.reachOf(2) && g.reach() > 200.0f && g.fullTo() * 2.0f == g.reachOf(0));
    CHECK(grass3d::ringOf(g, 10.0f) == 0 && grass3d::ringOf(g, g.reachOf(0) + 1.0f) == 1);
    CHECK(grass3d::ringOf(g, g.reach() - 1.0f) == 2 && grass3d::ringOf(g, g.reach() + 1.0f) == -1);
    const grass3d::Grid thin = grass3d::gridFor(true);  // a weak card's: two rings of fewer roots
    CHECK(thin.rings == 2 && thin.clumps() * 2u < g.clumps() && thin.reach() > 80.0f);
}

// a root's level - the times its half units' cell halves evenly both ways (at most the last ring's); the level wanted
// by the distance; how much of a root stands there - its level whole, none a level past it, the last over half a level
TEST(grass3d_a_root_keeps_its_place_and_the_finer_ones_grow_in) {
    CHECK(grass3d::levelOf(1, 0, 2) == 0 && grass3d::levelOf(0, 0, 2) == 2 && grass3d::levelOf(2, 4, 2) == 1);
    CHECK(grass3d::levelOf(4, 8, 2) == 2 && grass3d::levelOf(-2, 2, 5) == 1 && grass3d::levelOf(-4, 12, 5) == 2);
    CHECK(grass3d::levelOf(8, 16, 5) == 3 && grass3d::levelOf(1024, 0, 2) == 2);
    const float full = 27.5f;  // all the roots up to it
    CHECK(grass3d::needOf(10.0f, full) == 0.0f && grass3d::needOf(55.0f, full) == 1.0f);
    CHECK(std::fabs(grass3d::needOf(110.0f, full) - 2.0f) < 1e-5f);
    CHECK(grass3d::presenceOf(0, 0.0f, 3) == 1.0f && grass3d::presenceOf(0, 0.5f, 3) == 0.5f);
    CHECK(grass3d::presenceOf(0, 1.0f, 3) == 0.0f && grass3d::presenceOf(1, 1.0f, 3) == 1.0f);
    CHECK(grass3d::presenceOf(1, 1.5f, 3) == 0.5f && grass3d::presenceOf(2, 2.4f, 3) == 1.0f);
    CHECK(grass3d::presenceOf(2, 2.75f, 3) == 0.5f && grass3d::presenceOf(2, 3.0f, 3) == 0.0f);
    // the roots of a field 64 x 64 half units: a quarter of them a level on, none past the last - and no step
    float before = 2.0f;
    for (int k = 0; k <= 300; ++k) {
        const float need = float(k) / 100.0f;
        float sum = 0.0f;
        for (int x = 0; x < 64; ++x)
            for (int z = 0; z < 64; ++z) sum += grass3d::presenceOf(grass3d::levelOf(x, z, 2), need, 3);
        const float density = sum / 4096.0f;
        CHECK(density <= before && before - density < 0.02f + (k == 0 ? 2.0f : 0.0f));
        if (k == 0) CHECK(density == 1.0f);
        if (k == 100) CHECK(std::fabs(density - 0.25f) < 1e-4f);
        if (k == 200) CHECK(std::fabs(density - 0.0625f) < 1e-4f);
        if (k == 300) CHECK(density == 0.0f);
        before = density;
    }
    // 3.0.24-beta.111: a card wider a level wanted (the sparser clumps far off still cover), no wider past the last
    CHECK(grass3d::cardWidthAt(0.0f, 3) == 1.0f && std::fabs(grass3d::cardWidthAt(1.0f, 3) - 1.6f) < 1e-5f);
    CHECK(std::fabs(grass3d::cardWidthAt(5.0f, 3) - 2.2f) < 1e-5f);
    CHECK(grass3d::heightAt(0.0f, 3) == 1.0f && std::fabs(grass3d::heightAt(1.0f, 3) - 1.35f) < 1e-5f);
    CHECK(std::fabs(grass3d::heightAt(5.0f, 3) - 1.7f) < 1e-5f);
}

// 3.0.20-beta.25 (R-6YX3UF: blades in patches on prt_fild08's olive meadow - its pixels' green 0.99-1.03 of their red,
// the test 1.04); 3.0.20-beta.26 (R-PKPE9D «впечатление что трава мигает»: beta.25's 0.985 a hard edge the meadow lies
// on - a root whose pixel crossed it as the camera moved came and went): how green a pixel is, 0 to 1 - none below
// 0.96 of its red or 1.08 of its blue, all past 1.01 and 1.16; the report's meadow, its sand
TEST(grass3d_greenness_of_an_olive_meadow_not_sand) {
    CHECK(grass3d::greenness(116.0f / 255.0f, 118.0f / 255.0f, 96.0f / 255.0f) == 1.0f);  // the meadow, left
    const float feet = grass3d::greenness(131.0f / 255.0f, 130.0f / 255.0f, 103.0f / 255.0f);  // by the feet
    CHECK(feet > 0.5f && feet < 0.8f);
    CHECK(grass3d::greenness(175.0f / 255.0f, 167.0f / 255.0f, 146.0f / 255.0f) == 0.0f);  // its sand
    CHECK(grass3d::greenness(103.0f / 255.0f, 93.0f / 255.0f, 73.0f / 255.0f) == 0.0f);    // a tree's bark
    CHECK(grass3d::greenness(0.05f, 0.06f, 0.04f) == 0.0f);                                 // the dark
    CHECK(grass3d::greenness(0.5f, 0.5f, 0.5f) == 0.0f);                                    // grey stone
    CHECK(grass3d::greenness(0.0f, 0.4f, 0.0f) == 1.0f);                                    // no red, no blue
}

// 3.0.20-beta.26 (R-PKPE9D): a root by an edge - of the green ground, of a ring's thinning - grows and shrinks with how
// far it lies inside it, never comes and goes whole: its height share by its chance p and its own number u (0-1); all
// of them whole at p 1, none at 0
TEST(grass3d_a_root_by_an_edge_grows_not_blinks) {
    CHECK(grass3d::growOf(1.0f, 0.0f) == 1.0f && grass3d::growOf(1.0f, 0.999f) == 1.0f);
    CHECK(grass3d::growOf(0.0f, 0.0f) == 0.0f && grass3d::growOf(0.0f, 0.5f) == 0.0f);
    const float edge = grass3d::growOf(0.5f, 0.5f);  // just inside: small, a little further in: whole
    CHECK(edge > 0.0f && edge < 0.6f && grass3d::growOf(0.6f, 0.5f) == 1.0f);
    CHECK(grass3d::growOf(0.5f, 0.6f) == 0.0f);
    float before = 0.0f;  // as the chance rises the root only grows
    for (int k = 0; k <= 100; ++k) {
        const float g = grass3d::growOf(float(k) / 100.0f, 0.37f);
        CHECK(g >= before);
        before = g;
    }
}

// 3.0.24-beta.111 (way Б): which corner of which card of which clump a vertex is (the renderers' meadow_vs counts the
// same way); the furthest ring's first, each ring's clumps row by row from the furthest row (the painter's order)
TEST(grass3d_a_vertex_is_a_corner_of_a_card_of_a_clump) {
    const grass3d::Grid g = grass3d::gridFor(false);
    // a card: bottom left, bottom right, top right; bottom left, top right, top left
    const int joints[6] = {0, 0, 1, 0, 1, 1}, sides[6] = {-1, 1, 1, -1, 1, -1};
    for (uint32_t k = 0; k < 6; ++k) {
        const grass3d::Corner c = grass3d::cornerOf(g, k);
        CHECK(c.ring == g.rings - 1 && c.tuft == 0u && c.member == 0u);
        CHECK(int(c.joint) == joints[k] && c.side == sides[k]);
    }
    grass3d::Corner c = grass3d::cornerOf(g, 6);
    CHECK(c.member == 1u && c.joint == 0u && c.side == -1 && c.tuft == 0u);
    c = grass3d::cornerOf(g, 12);  // a far clump's two cards done: the next clump
    CHECK(c.tuft == 1u && c.member == 0u && c.ring == g.rings - 1);
    const uint32_t outer = g.roots() * 12u;  // a further ring's vertices
    c = grass3d::cornerOf(g, outer);
    CHECK(c.ring == g.rings - 2 && c.tuft == 0u);
    c = grass3d::cornerOf(g, outer * 2u);
    CHECK(c.ring == 0 && c.tuft == 0u && c.member == 0u && c.joint == 0u && c.side == -1);
    c = grass3d::cornerOf(g, outer * 2u + 12u + 5u);  // the first ring's clump's third card's last corner
    CHECK(c.ring == 0 && c.tuft == 0u && c.member == 2u && c.joint == 1u && c.side == -1);
    c = grass3d::cornerOf(g, outer * 2u + 18u);
    CHECK(c.ring == 0 && c.tuft == 1u && c.member == 0u);
    c = grass3d::cornerOf(g, g.vertices() - 1u);
    CHECK(c.ring == 0 && c.tuft == g.roots() - 1u && c.member == 2u && c.joint == 1u && c.side == -1);
}

TEST(grass3d_tufts_are_drawn_from_the_furthest_row) {
    int column = -1, row = -1;
    // (3.0.20-beta.69: inside a row from the furthest too - a little to +x here, the largest column first)
    grass3d::tuftAt(4, 0, 0.1f, 0.9f, column, row);  // looking along +z: the row of the largest z first
    CHECK(row == 3 && column == 3);
    grass3d::tuftAt(4, 15, 0.1f, 0.9f, column, row);
    CHECK(row == 0 && column == 0);
    grass3d::tuftAt(4, 0, 0.1f, -0.9f, column, row);  // along -z: the row of the least z
    CHECK(row == 0 && column == 3);
    grass3d::tuftAt(4, 0, 0.9f, 0.1f, column, row);  // along +x: the furthest column, row by row along it
    CHECK(column == 3 && row == 3);
    grass3d::tuftAt(4, 5, -0.9f, 0.1f, column, row);  // along -x: the second column's second from the furthest
    CHECK(column == 1 && row == 2);
    // every tuft once, whichever way
    const float ways[3][2] = {{0.3f, 0.8f}, {-0.7f, 0.2f}, {0.6f, -0.6f}};
    for (const float* way : {ways[0], ways[1], ways[2]}) {
        bool seen[25] = {};
        for (uint32_t n = 0; n < 25; ++n) {
            grass3d::tuftAt(5, n, way[0], way[1], column, row);
            CHECK(column >= 0 && column < 5 && row >= 0 && row < 5 && !seen[row * 5 + column]);
            if (column >= 0 && column < 5 && row >= 0 && row < 5) seen[row * 5 + column] = true;
        }
    }
}

TEST(grass3d_tufts_are_painted_far_to_near_every_way) {
    const int side = 6;
    for (int deg = 5; deg < 360; deg += 10) {
        const float rad = float(deg) * 3.14159265f / 180.0f;
        const float fx = std::cos(rad), fz = std::sin(rad);
        int order[6][6];
        for (uint32_t n = 0; n < uint32_t(side * side); ++n) {
            int column = -1, row = -1;
            grass3d::tuftAt(side, n, fx, fz, column, row);
            order[row][column] = int(n);
        }
        int wrong = 0;
        const int steps[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (int row = 0; row < side; ++row)
            for (int column = 0; column < side; ++column)
                for (const auto& s : steps) {
                    const int c = column + s[0], r = row + s[1];
                    if (c < 0 || r < 0 || c >= side || r >= side) continue;
                    const float further = float(s[0]) * fx + float(s[1]) * fz;  // along the view
                    if (further > 0.0f && order[r][c] > order[row][column]) ++wrong;
                }
        if (wrong) std::printf("  looking %d degrees: %d neighbours drawn over a nearer tuft\n", deg, wrong);
        CHECK_EQ(wrong, 0);
    }
}

// 3.0.24-beta.114 (the owner on .113: «когда хожу мигает там где трава»): walking, the window moves a cell at a time
// under the clumps - no two neighbours (the cards overlap two cells round) may swap their order then, whichever way the
// eye looks (.112's rings swapped 0.9 % of them at every cell)
TEST(grass3d_a_walk_keeps_every_neighbours_order) {
    const int side = 40;
    const float ways[4][2] = {{0.2f, 0.9f}, {-0.8f, 0.3f}, {0.6f, -0.7f}, {-0.3f, -0.9f}};
    for (const auto& way : ways) {
        std::vector<int> order(size_t(side) * side);
        for (uint32_t n = 0; n < uint32_t(side * side); ++n) {
            int column = -1, row = -1;
            grass3d::tuftAt(side, n, way[0], way[1], column, row);
            order[size_t(row) * side + size_t(column)] = int(n);
        }
        int swaps = 0;
        for (const int step : {0, 1}) {  // the eye a cell along x, then along z: the clumps a cell back in the window
            for (int r = 3; r < side - 3; ++r)
                for (int c = 3; c < side - 3; ++c)
                    for (int dr = -2; dr <= 2; ++dr)
                        for (int dc = -2; dc <= 2; ++dc) {
                            const int c2 = c + dc, r2 = r + dr;
                            const int sc = step == 0 ? 1 : 0, sr = step == 1 ? 1 : 0;
                            const bool before = order[size_t(r) * side + c] < order[size_t(r2) * side + c2];
                            const bool after = order[size_t(r - sr) * side + (c - sc)] <
                                               order[size_t(r2 - sr) * side + (c2 - sc)];
                            if ((dr != 0 || dc != 0) && before != after) ++swaps;
                        }
        }
        CHECK_EQ(swaps, 0);
    }
}

// 3.0.24-beta.112: a near clump's third card gone before the first ring's edge (the next ring's clumps have two), the
// clumps' cards at the same turns in every ring - a clump crossing the ring's edge no longer changes its cards
TEST(grass3d_the_third_card_goes_before_the_rings_edge) {
    const grass3d::Grid g = grass3d::gridFor(false);
    CHECK(grass3d::thirdOf(g, 10.0f) == 1.0f && grass3d::thirdOf(g, g.reachOf(0) * 0.95f) == 0.0f);
    CHECK(grass3d::thirdOf(g, g.fullTo() * 1.5f) > 0.0f && grass3d::thirdOf(g, g.fullTo() * 1.5f) < 1.0f);
    float before = 1.0f;
    for (float d = 0.0f; d < g.reachOf(0); d += 0.5f) {
        const float now = grass3d::thirdOf(g, d);
        CHECK(now <= before);
        before = now;
    }
    CHECK(std::fabs(grass3d::kCardTurn - 3.14159265f / 3.0f) < 1e-5f);  // 60 degrees apart, three or two
}

TEST(grass3d_a_roots_colour_goes_whole_in_one_number) {
    // the roots' picture keeps a root's colour in one float: three bytes in its 24 bits, none lost
    for (const int* c : {(const int[3]){0, 0, 0}, (const int[3]){255, 255, 255}, (const int[3]){76, 138, 50},
                         (const int[3]){1, 254, 128}}) {
        const float packed = grass3d::packBytes(c[0], c[1], c[2]);
        int out[3] = {-1, -1, -1};
        grass3d::unpackBytes(packed, out);
        CHECK(out[0] == c[0] && out[1] == c[1] && out[2] == c[2]);
    }
}

TEST(grass3d_the_meadow_has_clumps_and_an_edge) {
    // taller where the field's own noise is high, never bare; fewer roots where it is low
    CHECK(std::fabs(grass3d::tallOf(0.0f) - grass3d::kTallLow) < 1e-4f);
    CHECK(std::fabs(grass3d::tallOf(1.0f) - grass3d::kTallHigh) < 1e-4f);
    CHECK(grass3d::tallOf(0.5f) > grass3d::kTallLow && grass3d::tallOf(0.5f) < grass3d::tallOf(0.8f));
    CHECK(grass3d::kTallLow >= 1.0f && grass3d::kTallHigh <= 5.0f);  // a character stands some 16 tall
    CHECK(std::fabs(grass3d::chanceOf(0.0f) - grass3d::kThin) < 1e-4f && grass3d::chanceOf(1.0f) == 1.0f);
    // by the green's edge the grass goes down to nothing, not ends in a wall: by the share of green round the root
    CHECK(grass3d::edgeOf(0.2f) == 0.0f && grass3d::edgeOf(0.9f) == 1.0f);
    CHECK(grass3d::edgeOf(0.5f) > 0.2f && grass3d::edgeOf(0.5f) < 0.8f);
}

// 3.0.20-beta.58 (the owner: «когда двигаешься трава становится маленькой, когда останавливаешься большой»): the
// steps' grid (core/trample) keeps the share of a blade's height LEFT at a spot - 1 where no step fell, 0 trodden
// flat - and reads 1 past its edges. The 3D view's grass took that share for how hard the spot was trodden: with any
// step still holding (you walk) the whole field stood at 0.4 of its height and the trodden spots at their full one;
// with none left (you stand a while) the grid went and the field rose. A tuft's height by the share left: whole
// where none trod, kTrodLeast of it where trodden flat
TEST(grass3d_a_tufts_height_by_the_share_the_steps_left) {
    CHECK(grass3d::troddenTo(1.0f) == 1.0f);                      // no step there: its whole height
    CHECK(std::fabs(grass3d::troddenTo(0.0f) - grass3d::kTrodLeast) < 1e-6f);  // trodden flat
    CHECK(grass3d::troddenTo(0.5f) > grass3d::troddenTo(0.2f));   // the more left the taller
    CHECK(grass3d::troddenTo(7.0f) == 1.0f && grass3d::troddenTo(-3.0f) == grass3d::kTrodLeast);
    // the steps' own grid: where no step fell the share left is whole - a field walked through keeps its height
    std::deque<footsteps::Step> steps;
    footsteps::Step s;
    s.x = 100.0f, s.z = 50.0f;
    s.born = 0.0f;
    steps.push_back(s);
    trample::Grid grid;
    trample::build(steps, 0.1f, 10.0f, grid);
    CHECK(!grid.texels.empty());
    const auto leftAt = [&](int x, int z) {
        return float(grid.texels[(size_t(z) * size_t(trample::Grid::kSide) + size_t(x)) * 4 + 2]) / 127.0f;
    };
    CHECK(leftAt(0, 0) > 0.99f);  // its edge: nothing trodden - what the shader reads past it
    const int mx = int((100.0f - grid.originX) / grid.cell), mz = int((50.0f - grid.originZ) / grid.cell);
    CHECK(leftAt(mx, mz) < 0.5f);  // under the step
    CHECK(grass3d::troddenTo(leftAt(0, 0)) > 0.99f && grass3d::troddenTo(leftAt(mx, mz)) < 0.75f);
}

// 3.0.20-beta.62 (the owner: «трава вдали дорисовывается, что-то надо придумать, чтобы не так заметно было»): the
// tufts go down to nothing toward the grass's reach - none sprouts at its edge
TEST(grass3d_the_field_tapers_to_nothing_at_its_reach) {
    const grass3d::Grid g = grass3d::gridFor(false);
    const float r = g.reach();  // 3.0.24-beta.111's clumps: some 216 units (the blades' 220)
    CHECK(r > 210.0f && r < 225.0f);
    CHECK_EQ(grass3d::taperOf(g, 0.0f), 1.0f);
    CHECK_EQ(grass3d::taperOf(g, r * 0.5f), 1.0f);      // whole to the reach's half
    CHECK(grass3d::taperOf(g, r * 0.727f) < 0.6f);
    CHECK(grass3d::taperOf(g, r * 0.727f) > 0.4f);
    CHECK(grass3d::taperOf(g, r * 0.909f) < 0.07f);     // where the last roots used to sprout whole
    CHECK_EQ(grass3d::taperOf(g, r * 0.973f), 0.0f);
    CHECK_EQ(grass3d::taperOf(g, 500.0f), 0.0f);
    float before = 1.0f;
    for (float d = 100.0f; d <= 220.0f; d += 2.0f) {  // never up again: nothing grows as the eye goes away
        const float now = grass3d::taperOf(g, d);
        CHECK(now <= before);
        before = now;
    }
    const grass3d::Grid thin = grass3d::gridFor(true);
    CHECK_EQ(grass3d::taperOf(thin, thin.reach() * 0.5f), 1.0f);
    CHECK_EQ(grass3d::taperOf(thin, thin.reach()), 0.0f);
}

// 3.0.20-beta.69 (the owner's check list, 3: «не мигает почти, но есть чуть-чуть заметное мелькание» as the view
// turns): the tufts are laid over one another by their alpha, so they must come far to near. The rows did; inside a
// row the tufts went by their column's number whichever way the eye looked - near to far for half of the ways, and
// the other way round once the view crossed a diagonal: the blades' overlaps flipped there. A tuft's neighbour that
// stands further along the view is always drawn before it.

// 3.0.24-beta.108 (the owner 30.11: «на стебле травы мигает цвет»): a root's place in the last frame's roots' picture -
// the same cell of the world's grid, a texel the eye's move away (meadow_roots_ps eases its colour from it)
TEST(grass3d_a_root_found_again_in_the_last_frames_picture) {
    int column = -1, row = -1;
    // the eye still: the same texel
    CHECK(grass3d::lastTexel(220, 0.5f, 10.2f, -3.1f, 10.2f, -3.1f, 7, 9, column, row));
    CHECK(column == 7 && row == 9);
    // the eye a pitch on along x since: the root a texel further along the last picture
    CHECK(grass3d::lastTexel(220, 0.5f, 10.7f, -3.1f, 10.2f, -3.1f, 7, 9, column, row));
    CHECK(column == 8 && row == 9);
    // two pitches back along z: two texels back
    CHECK(grass3d::lastTexel(220, 0.5f, 10.2f, -4.1f, 10.2f, -3.1f, 7, 9, column, row));
    CHECK(column == 7 && row == 7);
    // a move inside the same pitch: the grid not moved, the same texel
    CHECK(grass3d::lastTexel(220, 2.0f, 10.1f, -3.1f, 10.9f, -3.9f, 50, 60, column, row));
    CHECK(column == 50 && row == 60);
    // off the last picture: at its edge the root was not in it
    CHECK(!grass3d::lastTexel(220, 0.5f, 10.7f, -3.1f, 10.2f, -3.1f, 219, 9, column, row));
    CHECK(!grass3d::lastTexel(220, 0.5f, 10.2f, -3.6f, 10.2f, -3.1f, 7, 0, column, row));
    // the way it eases: a twentieth of this frame's colour (3.0.24-beta.120: «трава когда ходишь блымает» - a fifth
    // followed the pixels round the root as the eye moved), a third of its height
    CHECK(grass3d::kEaseColour == 0.05f && grass3d::kEaseHeight == 0.06f);  // 3.0.24-beta.126: a sixteenth
}

// 3.0.24-beta.109 (the owner: «зашел, посмотрел. мигает»): a root found one frame and not the next no longer comes and
// goes whole - it sprouts and withers over frames; found every other frame it settles at a steady height
TEST(grass3d_a_root_found_now_and_then_stands_steady) {
    CHECK(grass3d::heightAfter(0.0f, 2.0f) == 2.0f * grass3d::kSprout);         // sprouting
    CHECK(std::fabs(grass3d::heightAfter(2.0f, 0.0f) - 1.7f) < 1e-6f);           // withering (.120: slower)
    CHECK(grass3d::heightAfter(0.058f, 0.0f) == 0.0f);                           // gone
    CHECK(std::fabs(grass3d::heightAfter(1.0f, 2.0f) - 1.06f) < 1e-6f);          // eased
    // found every other frame: after a while it swings little round a steady height, never to nothing
    float h = 0.0f, low = 1e9f, high = 0.0f;
    for (int k = 0; k < 200; ++k) {
        h = grass3d::heightAfter(h, (k & 1) ? 0.0f : 3.0f);
        if (k >= 100) {
            low = std::min(low, h);
            high = std::max(high, h);
        }
    }
    CHECK(low > 0.5f);
    CHECK(high - low < 0.5f * high);
    // a root gone for good withers to nothing in under half a second (3.0.24-beta.120: a root missed one frame no
    // longer dims by a third)
    h = 3.0f;
    int frames = 0;
    while (h > 0.0f && frames < 50) {
        h = grass3d::heightAfter(h, 0.0f);
        ++frames;
    }
    CHECK(frames <= 30);
}

// 3.0.24-beta.122 (the owner: «поводи мышкой и увидишь мигание ... надо режче мышку водить»): a root not seen this
// frame (off the picture, behind the eye, covered by a tree or a house: under 0) keeps its tuft as it was; one not
// seen the last frame comes into the picture whole, not sprouting from a third (a quick turn showed a band of short,
// growing grass where the picture had just turned)
TEST(grass3d_a_root_not_seen_is_held) {
    CHECK(grass3d::heightAfter(2.0f, -1.0f) == 2.0f);    // turned away from, covered: as it was
    CHECK(grass3d::heightAfter(-1.0f, 2.0f) == 2.0f);    // into the picture: whole
    CHECK(grass3d::heightAfter(0.0f, 2.0f) == 2.0f * grass3d::kSprout);  // a root new where it was none: sprouts
    CHECK(grass3d::heightAfter(-1.0f, -1.0f) < 0.0f);    // still not seen
    CHECK(grass3d::heightAfter(0.0f, -1.0f) == 0.0f);    // none stays none while not seen
    // a quick turn away and back: the tuft never shrinks
    float h = 3.0f;
    for (int k = 0; k < 30; ++k) h = grass3d::heightAfter(h, k < 20 ? -1.0f : 3.0f);
    CHECK(h == 3.0f);
}

// 3.0.24-beta.126 (the owner on .125: «когда трава на скале и когда вожу возле нее камеру то она мигает и бывает
// меняет свой размер»): the camera behind stands 45 from the character, and the first ring's finer roots thin out from
// 27 to 54 from the eye - round the character; each tuft went from whole to none over 9 % of its distance (growOf's
// band), some 4 units of a swing of the camera. Now each one fades over half its level's band, all of them whole at 1
// and none at 0
TEST(grass3d_a_tuft_thins_out_slowly_as_the_eye_goes) {
    for (const float u : {0.0f, 0.37f, 0.999f}) {
        CHECK(grass3d::fadeOf(1.0f, u) == 1.0f);
        CHECK(grass3d::fadeOf(0.0f, u) == 0.0f);
    }
    for (int i = 0; i <= 20; ++i) {
        const float u = float(i) / 20.0f;
        float before = 0.0f;
        for (int k = 0; k <= 100; ++k) {
            const float p = float(k) / 100.0f;
            const float f = grass3d::fadeOf(p, u);
            CHECK(f >= before);  // only fades in as the presence rises
            before = f;
            if (k + 13 <= 100) CHECK(grass3d::fadeOf(p + 0.13f, u) - f <= 0.27f);  // never whole over growOf's band
        }
    }
    // the field still thins evenly: on the whole half the tufts at half the presence
    float sum = 0.0f;
    for (int i = 0; i < 1000; ++i) sum += grass3d::fadeOf(0.5f, (float(i) + 0.5f) / 1000.0f);
    CHECK(std::fabs(sum / 1000.0f - 0.5f) < 0.01f);
}

namespace {
// the texel of the root of half units' cell (cellX, cellZ) in `ring` of the grid round the eye (eyeX, eyeZ) - the
// renderers' meadow_roots_ps: cid = floor(eye / pitch) - side / 2 + texel
void texelOf(const grass3d::Grid& g, int ring, int cellX, int cellZ, float eyeX, float eyeZ, int& column, int& row) {
    const float pitch = g.stepOf(ring);
    column = cellX / (1 << ring) - (int(std::floor(eyeX / pitch)) - g.side / 2);
    row = cellZ / (1 << ring) - (int(std::floor(eyeZ / pitch)) - g.side / 2);
}
}  // namespace

// 3.0.24-beta.126: a root held across the rings - where the same root was in the last frame's grid, whichever ring's
// band it lay in then (.112 took this frame's root whole as it crossed, and a root not seen then - its ground behind a
// rock's edge, a tree - was lost until seen again: a tuft gone as the camera swung)
TEST(grass3d_a_root_is_held_as_it_crosses_the_rings) {
    const grass3d::Grid g = grass3d::gridFor(false);
    int ring = -1, column = -1, row = -1, c = -1, r = -1;
    // the eye still: the same ring, the same texel
    const int cx = 40, cz = 8;  // a level-2 root, 32 off the eye at (0.4, 0.4)
    const float x = (float(cx) + 0.5f) * g.step, z = (float(cz) + 0.5f) * g.step;
    CHECK(grass3d::heldTexel(g, cx, cz, x, z, 0.4f, 0.4f, ring, column, row));
    texelOf(g, 0, cx, cz, 0.4f, 0.4f, c, r);
    CHECK(ring == 0 && column == c && row == r);
    // the eye a pitch along x since: as lastTexel
    int lc = -1, lr = -1;
    texelOf(g, 0, cx, cz, 1.2f, 0.4f, c, r);
    CHECK(grass3d::lastTexel(g.side, g.step, 1.2f, 0.4f, 0.4f, 0.4f, c, r, lc, lr));
    CHECK(grass3d::heldTexel(g, cx, cz, x, z, 0.4f, 0.4f, ring, column, row));
    CHECK(ring == 0 && column == lc && row == lr);
    // the eye gone 30 away from it since: in the second ring's band now, in the first's then - held from there
    const float far = x - g.reachOf(0) - 5.0f;
    CHECK(grass3d::ringOf(g, x - far) == 1);
    CHECK(grass3d::heldTexel(g, cx, cz, x, z, 0.4f, 0.4f, ring, column, row));
    texelOf(g, 0, cx, cz, 0.4f, 0.4f, c, r);
    CHECK(ring == 0 && column == c && row == r);
    // and back: in the first ring's band now, in the second's then
    CHECK(grass3d::heldTexel(g, cx, cz, x, z, far, 0.4f, ring, column, row));
    texelOf(g, 1, cx, cz, far, 0.4f, c, r);
    CHECK(ring == 1 && column == c && row == r);
    // a finer root (an odd cell, the first ring's only) in the second ring's band then: not in its grid
    CHECK(!grass3d::heldTexel(g, 41, 9, (41.5f) * g.step, 9.5f * g.step, far, 0.4f, ring, column, row));
    // past the reach then: none held
    CHECK(!grass3d::heldTexel(g, cx, cz, x, z, x - g.reach() - 10.0f, 0.4f, ring, column, row));
    // in the band then but just off that ring's grid (its last column past the eye's): none held
    CHECK(grass3d::ringOf(g, 68.5f * g.step - 0.79f) == 0);
    CHECK(!grass3d::heldTexel(g, 68, 0, 68.5f * g.step, 0.4f, 0.79f, 0.4f, ring, column, row));
}

// 3.0.24-beta.126 (the owner on .125: «когда трава на скале ... мигает»): a pale rock's light streaks lie at the edge
// of green - its pixel light one frame and its moss the next as the camera moved, the root's green share whole and
// none. A root on its ground keeps a tuft of no height (kAlive) while its colour is not green, and its height eases
// a sixteenth a frame (kEaseHeight; a third swung it by half): it stands steady at the share it settles at
TEST(grass3d_a_tuft_on_a_pale_rock_stands_steady) {
    const float light[3] = {205.0f / 255.0f, 196.0f / 255.0f, 150.0f / 255.0f};
    const float moss[3] = {120.0f / 255.0f, 140.0f / 255.0f, 70.0f / 255.0f};
    const float u = 0.6f;
    const float lightShare = grass3d::growOf(grass3d::greenness(light[0], light[1], light[2]), u);
    const float mossShare = grass3d::growOf(grass3d::greenness(moss[0], moss[1], moss[2]), u);
    CHECK(lightShare == 0.0f && mossShare == 1.0f);
    CHECK(grass3d::tallNow(3.0f, 0.0f) == grass3d::kAlive && grass3d::kAlive > 0.0f);  // alive, not none
    CHECK(grass3d::tallNow(3.0f, 0.5f) == 1.5f);
    float h = 3.0f, low = 1e9f, high = -1e9f;
    for (int k = 0; k < 400; ++k) {
        h = grass3d::heightAfter(h, grass3d::tallNow(3.0f, k % 3 == 0 ? mossShare : lightShare));
        if (k >= 200) {
            low = std::min(low, h);
            high = std::max(high, h);
        }
    }
    CHECK(low > 0.0f && high - low < 0.15f * high);
    CHECK(grass3d::kEaseHeight <= 0.06f);
    // its colour turned green for good: it grows to its height in a second or so, not withering on the way
    h = grass3d::kAlive;
    int frames = 0;
    while (h < 0.9f * 3.0f && frames < 200) {
        h = grass3d::heightAfter(h, grass3d::tallNow(3.0f, 1.0f));
        ++frames;
    }
    CHECK(frames < 60);
}

// 3.0.24-beta.126: a tuft at the camera fades as the camera comes to it - it was left out whole at nearZ + 1
TEST(grass3d_a_tuft_at_the_camera_fades) {
    const float nearZ = 2.0f;
    CHECK(grass3d::closeFadeOf(nearZ + 1.0f, nearZ) == 0.0f && grass3d::closeFadeOf(nearZ, nearZ) == 0.0f);
    CHECK(grass3d::closeFadeOf(nearZ + 1.0f + grass3d::kCloseFade, nearZ) == 1.0f);
    CHECK(grass3d::closeFadeOf(100.0f, nearZ) == 1.0f);
    const float mid = grass3d::closeFadeOf(nearZ + 1.0f + 0.5f * grass3d::kCloseFade, nearZ);
    CHECK(mid > 0.4f && mid < 0.6f);
}

// 3.0.24-beta.128 (R-YVRSQ5 «висит в воздухе»: a pale veil of tufts over Payon's rock face): a root's share by its
// cell's slope (its heights' range across its side) - whole to some 24 degrees (kSlopeFrom), none past some 40
// (kSlopeTo); a tuft's cards stand upright, and on a steep face one half went into the rock and the other hung over
// it (.106's band, 39-58 degrees, left a 45-degree face all grown)
TEST(grass3d_no_tufts_on_a_steep_face) {
    CHECK(grass3d::flatnessOf(0.0f) == 1.0f && grass3d::flatnessOf(0.3f) == 1.0f);  // a meadow's hill
    CHECK(grass3d::flatnessOf(grass3d::kSlopeFrom) == 1.0f);
    CHECK(grass3d::flatnessOf(1.0f) == 0.0f);  // 45 degrees: the rock face of the report
    CHECK(grass3d::flatnessOf(grass3d::kSlopeTo) == 0.0f);
    CHECK(grass3d::kSlopeFrom >= 0.4f && grass3d::kSlopeFrom <= 0.5f && grass3d::kSlopeTo <= 0.9f);
    float before = 2.0f;
    for (int k = 0; k <= 100; ++k) {
        const float f = grass3d::flatnessOf(float(k) / 50.0f);
        CHECK(f <= before);
        before = f;
    }
}

// 3.0.24-beta.128 (the owner: «такое впечатление что мигает именно по поверхности»): a blade's part right before the
// surface behind it (the scene's depth there) fades over kSurfaceSoft - it was cut whole at kSurfaceSlack behind it,
// a stepped line where the cards go into the ground or a rock that ran over the pixels as the camera moved
TEST(grass3d_a_blade_fades_into_the_surface) {
    CHECK(grass3d::surfaceFadeOf(-grass3d::kSurfaceSlack - 0.01f) == 0.0f);  // behind it: none
    CHECK(grass3d::surfaceFadeOf(grass3d::kSurfaceSoft) == 1.0f);           // well before it: whole
    const float at = grass3d::surfaceFadeOf(0.0f);                           // at the surface: a little
    CHECK(at > 0.0f && at < 0.2f);
    float before = -1.0f;
    for (int k = -20; k <= 100; ++k) {
        const float f = grass3d::surfaceFadeOf(float(k) / 100.0f);
        CHECK(f >= before);
        before = f;
    }
    CHECK(grass3d::kSurfaceSoft >= 0.5f && grass3d::kSurfaceSoft <= 1.2f);
}

// 3.0.27-beta.80 (F194: no flower was seen from the usual 3D camera): a flowers' clump - two of its cards bear heads in
// every ring, none of them so narrow for its height that its round heads would be drawn out into buds
TEST(grass3d_a_flowers_clump) {
    CHECK(grass3d::kFlowerCards >= 2 && grass3d::kFlowerCards <= grass3d::kCardsFar);
    CHECK(grass3d::flowerWidthAt(1.6f, 1.2f) == 1.6f);  // a low one as it is
    // the tallest tuft's card (meadow_roots_ps: 4.6, a tenth more with flowers) at its widest and its narrowest
    const float tall = 4.6f * 1.1f * grass3d::kCardTall * 1.15f;
    const float least = grass3d::kCardWide, most = grass3d::kCardWide + grass3d::kCardWideRange;
    for (const float wide : {least, most}) CHECK(tall / grass3d::flowerWidthAt(wide, tall) < 1.7f);
    CHECK(tall / least > 2.5f);  // what it would have been
}

// ... and the shader's numbers are these
TEST(grass3d_a_flowers_clump_in_the_shader) {
    std::ifstream f(std::string(UAGFX_SOURCE_DIR) + "/src/win/gpu/shaders.cpp", std::ios::binary);
    std::stringstream b;
    b << f.rdbuf();
    const std::string s = b.str();
    CHECK(!s.empty());
    const auto has = [&](const std::string& w) { return s.find(w) != std::string::npos; };
    CHECK(has("bool blooms = flower && card < " + std::to_string(grass3d::kFlowerCards) + "u;"));
    char wide[64];
    std::snprintf(wide, sizeof wide, "if (blooms) wide = max(wide, h * %.1f);", double(grass3d::kFlowerWide));
    CHECK(has(wide));
}
