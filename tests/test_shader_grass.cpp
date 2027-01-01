// The 3D view's grass as the card works it out (src/win/gpu/shaders.cpp: meadow_roots_ps, meadow_hold_ps, meadow_vs,
// meadow_ps) on the grid of core/grass3d.hpp
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <initializer_list>
#include <vector>

#include "core/footsteps.hpp"
#include "core/grass3d.hpp"
#include "core/trample.hpp"
#include "shader_text.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// a grid's roots held from frame to frame (meadow_hold_ps): this frame's round one centre, the last ones round another
struct Roots : hlsl::Shader {
    explicit Roots(const grass3d::Grid& grid) : g(grid) {
        twinX = float(g.side), twinY = g.step, twinH = float(g.rings), holeH = 1.0f;
        tex0.make(g.side, g.side * g.rings);
        tex1.make(g.side, g.side * g.rings);
        round({0.4f, 0.4f}, {0.4f, 0.4f});
    }
    void round(const hlsl::float2& now, const hlsl::float2& last) {
        holeG = now.x, holeUy = now.y, holeX = last.x, holeY = last.y;
    }
    // the texel of the root of a half unit's cell in a ring's band of the picture found round `centre`
    hlsl::int2 texel(int ring, int x, int z, const hlsl::float2& centre) const {
        const float pitch = g.stepOf(ring);
        return {x / (1 << ring) - int(std::floor(centre.x / pitch)) + g.side / 2,
                z / (1 << ring) - int(std::floor(centre.y / pitch)) + g.side / 2 + ring * g.side};
    }
    hlsl::float4 held(const hlsl::int2& at) const {
        PresentOut i;
        i.pos = hlsl::float4(float(at.x) + 0.5f, float(at.y) + 0.5f, 0.0f, 1.0f);
        return meadow_hold_ps(i);
    }
    // a root's texel by the last frame's and by this one's, the eye still
    hlsl::float4 after(const hlsl::float4& last, const hlsl::float4& now) {
        const hlsl::int2 at = texel(0, 40, 8, {0.4f, 0.4f});
        tex1.put(at.x, at.y) = last, tex0.put(at.x, at.y) = now;
        return held(at);
    }
    float after(float last, float now) {  // ... its tuft's height (0: none, under 0: not seen)
        return after(hlsl::float4(0.0f, last, 0.0f, 0.0f), hlsl::float4(0.0f, now, 0.0f, 0.0f)).y;
    }
    grass3d::Grid g;
};

}  // namespace

// a root's level - the times its half units' cell halves evenly both ways (at most the last ring's); the level wanted
// by the distance; how much of a root stands there - its level whole, none a level past it, the last ones to the reach
TEST(grass3d_a_root_keeps_its_place_and_the_finer_ones_grow_in) {
    hlsl::Shader s;
    const auto level = [&s](int x, int z, int rings) { return int(s.bladeLevel({float(x), float(z)}, rings)); };
    CHECK(level(1, 0, 3) == 0 && level(0, 0, 3) == 2 && level(2, 4, 3) == 1);
    CHECK(level(4, 8, 3) == 2 && level(-2, 2, 6) == 1 && level(-4, 12, 6) == 2);
    CHECK(level(8, 16, 6) == 3 && level(1024, 0, 3) == 2);
    const float full = 27.5f;  // all the roots up to it
    CHECK(s.bladeNeed(10.0f, full) == 0.0f && s.bladeNeed(55.0f, full) == 1.0f);
    CHECK(std::fabs(s.bladeNeed(110.0f, full) - 2.0f) < 1e-5f);
    CHECK(s.bladePresence(0, 0.0f, 3) == 1.0f && s.bladePresence(0, 0.5f, 3) == 0.5f);
    CHECK(s.bladePresence(0, 1.0f, 3) == 0.0f && s.bladePresence(1, 1.0f, 3) == 1.0f);
    CHECK(s.bladePresence(1, 1.5f, 3) == 0.5f && s.bladePresence(1, 2.0f, 3) == 0.0f);
    CHECK(s.bladePresence(2, 2.4f, 3) == 1.0f && s.bladePresence(2, 3.0f, 3) == 1.0f);
    // the roots of a field 64 x 64 half units: a quarter of them a level on - and no step
    float before = 2.0f;
    for (int k = 0; k <= 300; ++k) {
        const float need = float(k) / 100.0f;
        float sum = 0.0f;
        for (int x = 0; x < 64; ++x)
            for (int z = 0; z < 64; ++z) sum += s.bladePresence(level(x, z, 3), need, 3);
        const float density = sum / 4096.0f;
        CHECK(density <= before && before - density < 0.02f + (k == 0 ? 2.0f : 0.0f));
        if (k == 0) CHECK(density == 1.0f);
        if (k == 100) CHECK(std::fabs(density - 0.25f) < 1e-4f);
        if (k >= 200) CHECK(std::fabs(density - 0.0625f) < 1e-4f);
        before = density;
    }
    // 3.0.24-beta.111: a card wider a level wanted (the sparser clumps far off still cover), no wider past the last
    CHECK(s.cardWider(0.0f, 3) == 1.0f && std::fabs(s.cardWider(1.0f, 3) - 1.6f) < 1e-5f);
    CHECK(std::fabs(s.cardWider(5.0f, 3) - 2.2f) < 1e-5f);
    CHECK(s.tuftTaller(0.0f, 3) == 1.0f && std::fabs(s.tuftTaller(1.0f, 3) - 1.35f) < 1e-5f);
    CHECK(std::fabs(s.tuftTaller(5.0f, 3) - 1.7f) < 1e-5f);
}

// 3.0.20-beta.25 (R-6YX3UF: blades in patches on prt_fild08's olive meadow - its pixels' green 0.99-1.03 of their red,
// the test 1.04); 3.0.20-beta.26 (R-PKPE9D «впечатление что трава мигает»: beta.25's 0.985 a hard edge the meadow lies
// on - a root whose pixel crossed it as the camera moved came and went): how green a pixel is, 0 to 1 - none below
// 0.96 of its red or 1.08 of its blue, all past 1.01 and 1.16; the report's meadow, its sand
TEST(grass3d_greenness_of_an_olive_meadow_not_sand) {
    hlsl::Shader s;
    const auto green = [&s](float r, float g, float b) { return s.bladeGreen({r / 255.0f, g / 255.0f, b / 255.0f}); };
    CHECK(green(116, 118, 96) == 1.0f);                             // the meadow, left
    CHECK(green(131, 130, 103) > 0.5f && green(131, 130, 103) < 0.8f);  // by the feet
    CHECK(green(175, 167, 146) == 0.0f);                            // its sand
    CHECK(green(103, 93, 73) == 0.0f);                              // a tree's bark
    CHECK(green(13, 15, 10) == 0.0f);                               // the dark
    CHECK(green(128, 128, 128) == 0.0f);                            // grey stone
    CHECK(green(0, 102, 0) == 1.0f);                                // no red, no blue
}

// 3.0.20-beta.26 (R-PKPE9D): a root by an edge - of the green ground, of a ring's thinning - grows and shrinks with how
// far it lies inside it, never comes and goes whole: its height share by its chance p and its own number u (0-1); all
// of them whole at p 1, none at 0
TEST(grass3d_a_root_by_an_edge_grows_not_blinks) {
    hlsl::Shader s;
    CHECK(s.bladeGrow(1.0f, 0.0f) == 1.0f && s.bladeGrow(1.0f, 0.999f) == 1.0f);
    CHECK(s.bladeGrow(0.0f, 0.0f) == 0.0f && s.bladeGrow(0.0f, 0.5f) == 0.0f);
    const float edge = s.bladeGrow(0.5f, 0.5f);  // just inside: small, a little further in: whole
    CHECK(edge > 0.0f && edge < 0.6f && s.bladeGrow(0.6f, 0.5f) == 1.0f);
    CHECK(s.bladeGrow(0.5f, 0.6f) == 0.0f);
    float before = 0.0f;  // as the chance rises the root only grows
    for (int k = 0; k <= 100; ++k) {
        const float g = s.bladeGrow(float(k) / 100.0f, 0.37f);
        CHECK(g >= before);
        before = g;
    }
}

// 3.0.24-beta.111 (way Б): which corner of which card of which clump a vertex is; the furthest ring's first, each
// ring's clumps row by row from the furthest row (the painter's order)
TEST(grass3d_a_vertex_is_a_corner_of_a_card_of_a_clump) {
    hlsl::Shader s;
    const grass3d::Grid g = grass3d::gridFor(false);
    const auto is = [&](uint32_t vertex, int ring, uint32_t clump, uint32_t card, uint32_t corner) {
        const hlsl::uint4 c = s.cardCorner(vertex, uint32_t(g.side), uint32_t(g.rings));
        return c.x == uint32_t(ring) && c.y == clump && c.z == card && c.w == corner;
    };
    for (uint32_t k = 0; k < grass3d::kCardVertices; ++k) CHECK(is(k, g.rings - 1, 0, 0, k));
    CHECK(is(6, g.rings - 1, 0, 1, 0));
    CHECK(is(12, g.rings - 1, 1, 0, 0));          // a far clump's two cards done: the next clump
    const uint32_t outer = g.roots() * g.tuftVertices(1);  // a further ring's vertices
    CHECK(is(outer, g.rings - 2, 0, 0, 0));
    CHECK(is(outer * 2u, 0, 0, 0, 0));
    CHECK(is(outer * 2u + 12u + 5u, 0, 0, 2, 5));  // the first ring's clump's third card's last corner
    CHECK(is(outer * 2u + 18u, 0, 1, 0, 0));
    CHECK(is(g.vertices() - 1u, 0, g.roots() - 1u, 2, 5));  // as many as the renderers draw
}

TEST(grass3d_tufts_are_drawn_from_the_furthest_row) {
    hlsl::Shader s;
    const auto is = [&s](uint32_t turn, float fx, float fz, uint32_t column, uint32_t row) {
        const hlsl::uint2 at = s.tuftAt(4, turn, {fx, 0.0f, fz});
        return at.x == column && at.y == row;
    };
    // (3.0.20-beta.69: inside a row from the furthest too - a little to +x here, the largest column first)
    CHECK(is(0, 0.1f, 0.9f, 3, 3));  // looking along +z: the row of the largest z first
    CHECK(is(15, 0.1f, 0.9f, 0, 0));
    CHECK(is(0, 0.1f, -0.9f, 3, 0));  // along -z: the row of the least z
    CHECK(is(0, 0.9f, 0.1f, 3, 3));   // along +x: the furthest column, row by row along it
    CHECK(is(5, -0.9f, 0.1f, 1, 2));  // along -x: the second column's second from the furthest
    // every tuft once, whichever way
    for (const hlsl::float3& ahead : {hlsl::float3(0.3f, 0.0f, 0.8f), {-0.7f, 0.0f, 0.2f}, {0.6f, 0.0f, -0.6f}}) {
        bool seen[25] = {};
        for (uint32_t n = 0; n < 25; ++n) {
            const hlsl::uint2 at = s.tuftAt(5, n, ahead);
            CHECK(at.x < 5 && at.y < 5 && !seen[at.y * 5 + at.x]);
            if (at.x < 5 && at.y < 5) seen[at.y * 5 + at.x] = true;
        }
    }
}

// 3.0.20-beta.69 (the owner's check list, 3: «не мигает почти, но есть чуть-чуть заметное мелькание» as the view
// turns): the tufts are laid over one another by their alpha, so they must come far to near. The rows did; inside a
// row the tufts went by their column's number whichever way the eye looked - near to far for half of the ways, and
// the other way round once the view crossed a diagonal: the blades' overlaps flipped there. A tuft's neighbour that
// stands further along the view is always drawn before it.
TEST(grass3d_tufts_are_painted_far_to_near_every_way) {
    hlsl::Shader s;
    const int side = 6;
    for (int deg = 5; deg < 360; deg += 10) {
        const float rad = float(deg) * 3.14159265f / 180.0f;
        const float fx = std::cos(rad), fz = std::sin(rad);
        int order[6][6];
        for (uint32_t n = 0; n < uint32_t(side * side); ++n) {
            const hlsl::uint2 at = s.tuftAt(side, n, {fx, 0.0f, fz});
            order[at.y][at.x] = int(n);
        }
        int wrong = 0;
        const int steps[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (int row = 0; row < side; ++row)
            for (int column = 0; column < side; ++column)
                for (const auto& step : steps) {
                    const int c = column + step[0], r = row + step[1];
                    if (c < 0 || r < 0 || c >= side || r >= side) continue;
                    const float further = float(step[0]) * fx + float(step[1]) * fz;  // along the view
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
    hlsl::Shader s;
    const int side = 40;
    const float ways[4][2] = {{0.2f, 0.9f}, {-0.8f, 0.3f}, {0.6f, -0.7f}, {-0.3f, -0.9f}};
    for (const auto& way : ways) {
        std::vector<int> order(size_t(side) * side);
        for (uint32_t n = 0; n < uint32_t(side * side); ++n) {
            const hlsl::uint2 at = s.tuftAt(side, n, {way[0], 0.0f, way[1]});
            order[size_t(at.y) * side + size_t(at.x)] = int(n);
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
    hlsl::Shader s;
    const grass3d::Grid g = grass3d::gridFor(false);
    const float full = g.fullTo();
    CHECK(s.thirdCard(10.0f, full) == 1.0f && s.thirdCard(g.reachOf(0) * 0.95f, full) == 0.0f);
    CHECK(s.thirdCard(full * 1.5f, full) > 0.0f && s.thirdCard(full * 1.5f, full) < 1.0f);
    float before = 1.0f;
    for (float d = 0.0f; d < g.reachOf(0); d += 0.5f) {
        const float now = s.thirdCard(d, full);
        CHECK(now <= before);
        before = now;
    }
}

TEST(grass3d_a_roots_colour_goes_whole_in_one_number) {
    // the roots' picture keeps a root's colour in one float: three bytes in its 24 bits, none lost
    hlsl::Shader s;
    for (const hlsl::float3& c : {hlsl::float3(0, 0, 0), {255, 255, 255}, {76, 138, 50}, {1, 254, 128}})
        CHECK(hlsl::all(s.unpackBytes(s.packBytes(c)) == c));
}

TEST(grass3d_the_meadow_has_clumps_and_an_edge) {
    hlsl::Shader s;
    // taller where the field's own noise is high, never bare; fewer roots where it is low
    CHECK(s.bladeTall(0.0f) == 1.6f && std::fabs(s.bladeTall(1.0f) - 4.6f) < 1e-4f);  // a character stands some 16 tall
    CHECK(s.bladeTall(0.5f) > 1.6f && s.bladeTall(0.5f) < s.bladeTall(0.8f));
    CHECK(s.bladeChance(0.0f) == 0.75f && s.bladeChance(1.0f) == 1.0f);
    // by the green's edge the grass goes down to nothing, not ends in a wall: by the share of green round the root
    CHECK(s.bladeEdge(0.2f) == 0.0f && s.bladeEdge(0.9f) == 1.0f);
    CHECK(s.bladeEdge(0.5f) > 0.2f && s.bladeEdge(0.5f) < 0.8f);
}

// 3.0.20-beta.58 (the owner: «когда двигаешься трава становится маленькой, когда останавливаешься большой»): the
// steps' grid (core/trample) keeps the share of a blade's height LEFT at a spot - 1 where no step fell, 0 trodden
// flat - and reads 1 past its edges. The 3D view's grass took that share for how hard the spot was trodden: with any
// step still holding (you walk) the whole field stood at 0.4 of its height and the trodden spots at their full one;
// with none left (you stand a while) the grid went and the field rose. A tuft's height by the share left: whole
// where none trod, 0.4 of it where trodden flat
TEST(grass3d_a_tufts_height_by_the_share_the_steps_left) {
    hlsl::Shader shader;
    CHECK(shader.bladeTrodden(1.0f) == 1.0f && shader.bladeTrodden(0.0f) == 0.4f);  // no step there; trodden flat
    CHECK(shader.bladeTrodden(0.5f) > shader.bladeTrodden(0.2f));                   // the more left the taller
    CHECK(shader.bladeTrodden(7.0f) == 1.0f && shader.bladeTrodden(-3.0f) == 0.4f);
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
    CHECK(shader.bladeTrodden(leftAt(0, 0)) > 0.99f && shader.bladeTrodden(leftAt(mx, mz)) < 0.75f);
}

// 3.0.20-beta.62 (the owner: «трава вдали дорисовывается, что-то надо придумать, чтобы не так заметно было»): the
// tufts go down to nothing toward the grass's reach - none sprouts at its edge
TEST(grass3d_the_field_tapers_to_nothing_at_its_reach) {
    hlsl::Shader s;
    const grass3d::Grid g = grass3d::gridFor(false);
    const float r = g.reach();  // 3.0.24-beta.111's clumps: some 216 units (the blades' 220)
    CHECK(r > 210.0f && r < 225.0f);
    CHECK_EQ(s.bladeTaper(0.0f, r), 1.0f);
    CHECK_EQ(s.bladeTaper(r * 0.5f, r), 1.0f);      // whole to the reach's half
    CHECK(s.bladeTaper(r * 0.727f, r) < 0.6f);
    CHECK(s.bladeTaper(r * 0.727f, r) > 0.4f);
    CHECK(s.bladeTaper(r * 0.909f, r) < 0.07f);     // where the last roots used to sprout whole
    CHECK_EQ(s.bladeTaper(r * 0.973f, r), 0.0f);
    CHECK_EQ(s.bladeTaper(500.0f, r), 0.0f);
    float before = 1.0f;
    for (float d = 100.0f; d <= 220.0f; d += 2.0f) {  // never up again: nothing grows as the eye goes away
        const float now = s.bladeTaper(d, r);
        CHECK(now <= before);
        before = now;
    }
    const grass3d::Grid thin = grass3d::gridFor(true);
    CHECK_EQ(s.bladeTaper(thin.reach() * 0.5f, thin.reach()), 1.0f);
    CHECK_EQ(s.bladeTaper(thin.reach(), thin.reach()), 0.0f);
}

// 3.0.24-beta.109 (the owner: «зашел, посмотрел. мигает»): a root found one frame and not the next no longer comes and
// goes whole - it sprouts and withers over frames; found every other frame it settles at a steady height
TEST(grass3d_a_root_found_now_and_then_stands_steady) {
    Roots s(grass3d::gridFor(false));
    CHECK(std::fabs(s.after(0.0f, 2.0f) - 0.6f) < 1e-6f);   // sprouting
    CHECK(std::fabs(s.after(2.0f, 0.0f) - 1.7f) < 1e-6f);   // withering (.120: slower)
    CHECK(s.after(0.058f, 0.0f) == 0.0f);                   // gone
    CHECK(std::fabs(s.after(1.0f, 2.0f) - 1.06f) < 1e-6f);  // eased
    // found every other frame: after a while it swings little round a steady height, never to nothing
    float h = 0.0f, low = 1e9f, high = 0.0f;
    for (int k = 0; k < 200; ++k) {
        h = s.after(h, (k & 1) ? 0.0f : 3.0f);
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
        h = s.after(h, 0.0f);
        ++frames;
    }
    CHECK(frames <= 30);
    // the way its colour eases: a twentieth of this frame's (3.0.24-beta.120: «трава когда ходишь блымает» - a fifth
    // followed the pixels round the root as the eye moved); on another surface (a unit off) a root of its own
    const hlsl::float4 last(5.0f, 2.0f, s.packBytes({100.0f, 60.0f, 20.0f}), 0.0f);
    const hlsl::float4 now(5.5f, 2.0f, s.packBytes({200.0f, 60.0f, 0.0f}), 7.0f);
    const hlsl::float4 held = s.after(last, now);
    CHECK(hlsl::all(s.unpackBytes(held.z) == hlsl::float3(105.0f, 60.0f, 19.0f)) && held.w == 7.0f);
    CHECK(std::fabs(held.x - 5.15f) < 1e-5f && held.y == 2.0f);
    CHECK(hlsl::all(s.after({8.0f, 2.0f, last.z, 0.0f}, now) == now));
}

// 3.0.24-beta.122 (the owner: «поводи мышкой и увидишь мигание ... надо режче мышку водить»): a root not seen this
// frame (off the picture, behind the eye, covered by a tree or a house: under 0) keeps its tuft as it was; one not
// seen the last frame comes into the picture whole, not sprouting from a third (a quick turn showed a band of short,
// growing grass where the picture had just turned)
TEST(grass3d_a_root_not_seen_is_held) {
    Roots s(grass3d::gridFor(false));
    CHECK(s.after(2.0f, -1.0f) == 2.0f);    // turned away from, covered: as it was
    CHECK(s.after(-1.0f, 2.0f) == 2.0f);    // into the picture: whole
    CHECK(std::fabs(s.after(0.0f, 2.0f) - 0.6f) < 1e-6f);  // a root new where it was none: sprouts
    CHECK(s.after(-1.0f, -1.0f) < 0.0f);    // still not seen
    CHECK(s.after(0.0f, -1.0f) == 0.0f);    // none stays none while not seen
    // a quick turn away and back: the tuft never shrinks
    float h = 3.0f;
    for (int k = 0; k < 30; ++k) h = s.after(h, k < 20 ? -1.0f : 3.0f);
    CHECK(h == 3.0f);
}

// 3.0.24-beta.126 (the owner on .125: «когда трава на скале и когда вожу возле нее камеру то она мигает и бывает
// меняет свой размер»): the camera behind stands 45 from the character, and the first ring's finer roots thin out from
// 27 to 54 from the eye - round the character; each tuft went from whole to none over 9 % of its distance (bladeGrow's
// band), some 4 units of a swing of the camera. Now each one fades over half its level's band, all of them whole at 1
// and none at 0
TEST(grass3d_a_tuft_thins_out_slowly_as_the_eye_goes) {
    hlsl::Shader s;
    for (const float u : {0.0f, 0.37f, 0.999f}) {
        CHECK(s.bladeFade(1.0f, u) == 1.0f);
        CHECK(s.bladeFade(0.0f, u) == 0.0f);
    }
    for (int i = 0; i <= 20; ++i) {
        const float u = float(i) / 20.0f;
        float before = 0.0f;
        for (int k = 0; k <= 100; ++k) {
            const float p = float(k) / 100.0f;
            const float f = s.bladeFade(p, u);
            CHECK(f >= before);  // only fades in as the presence rises
            before = f;
            if (k + 13 <= 100) CHECK(s.bladeFade(p + 0.13f, u) - f <= 0.27f);  // never whole over bladeGrow's band
        }
    }
    // the field still thins evenly: on the whole half the tufts at half the presence
    float sum = 0.0f;
    for (int i = 0; i < 1000; ++i) sum += s.bladeFade(0.5f, (float(i) + 0.5f) / 1000.0f);
    CHECK(std::fabs(sum / 1000.0f - 0.5f) < 0.01f);
}

// 3.0.24-beta.108 (the owner 30.11: «на стебле травы мигает цвет»): a root found again in the last frame's roots'
// picture - the same cell of the world's grid, a texel the eye's move away. 3.0.24-beta.126: whichever ring's band it
// lay in then (.112 took this frame's root whole as it crossed, and a root not seen then - its ground behind a rock's
// edge, a tree - was lost until seen again: a tuft gone as the camera swung)
TEST(grass3d_a_root_is_held_as_it_crosses_the_rings) {
    const grass3d::Grid g = grass3d::gridFor(false);
    enum Found { Held, ItsOwn, Lost };
    // the root of the cell (x, z), 2 tall this frame in the ring `now` round `eye`, 1 tall the last one in the ring
    // `last` round `was`: held from there, taken as its own, or looked for where nothing was (sprouting)
    const auto found = [&g](int x, int z, int now, const hlsl::float2& eye, int last, const hlsl::float2& was) {
        Roots s(g);
        s.round(eye, was);
        const hlsl::int2 here = s.texel(now, x, z, eye), there = s.texel(last, x, z, was);
        s.tex0.put(here.x, here.y) = hlsl::float4(0.0f, 2.0f, 0.0f, 0.0f);
        if (there.x >= 0 && there.x < g.side) s.tex1.put(there.x, there.y) = hlsl::float4(0.0f, 1.0f, 0.0f, 0.0f);
        const float h = s.held(here).y;
        return h == 2.0f ? ItsOwn : std::fabs(h - 1.06f) < 1e-5f ? Held : Lost;
    };
    const hlsl::float2 eye(0.4f, 0.4f);
    CHECK_EQ(found(40, 8, 0, eye, 0, eye), Held);                         // the eye still
    CHECK_EQ(found(40, 8, 0, {0.4f + g.step, 0.4f}, 0, eye), Held);       // a pitch on along x since
    CHECK_EQ(found(40, 8, 0, {0.4f, 0.4f - 2.0f * g.step}, 0, eye), Held);  // two back along z
    CHECK_EQ(found(40, 8, 0, {0.7f, 0.1f}, 0, eye), Held);                // a move inside the same pitch
    // the eye gone away from it since: in the second ring's band now, in the first's then - held from there; and back
    const hlsl::float2 far(40.5f * g.step - g.reachOf(0) - 5.0f, 0.4f);
    CHECK_EQ(found(40, 8, 1, far, 0, eye), Held);
    CHECK_EQ(found(40, 8, 0, eye, 1, far), Held);
    // a finer root (an odd cell, the first ring's only) in the second ring's band then: not in its grid
    CHECK_EQ(found(41, 9, 0, eye, 1, far), ItsOwn);
    // past the reach then: none held
    CHECK_EQ(found(40, 8, 0, eye, 2, {40.5f * g.step - g.reach() - 10.0f, 0.4f}), ItsOwn);
    // in the band then but just off that ring's grid (its last column past the eye's): none held
    CHECK_EQ(found(68, 0, 0, {10.0f, 0.4f}, 0, {0.79f, 0.4f}), ItsOwn);
}

// 3.0.24-beta.126 (the owner on .125: «когда трава на скале ... мигает»): a pale rock's light streaks lie at the edge
// of green - its pixel light one frame and its moss the next as the camera moved, the root's green share whole and
// none. A root on its ground keeps a tuft of no height (bladeAlive) while its colour is not green, and its height
// eases a sixteenth a frame (a third swung it by half): it stands steady at the share it settles at
TEST(grass3d_a_tuft_on_a_pale_rock_stands_steady) {
    Roots s(grass3d::gridFor(false));
    const auto share = [&s](float r, float g, float b) {
        return s.bladeGrow(s.bladeGreen({r / 255.0f, g / 255.0f, b / 255.0f}), 0.6f);
    };
    const float light = share(205.0f, 196.0f, 150.0f), moss = share(120.0f, 140.0f, 70.0f);
    CHECK(light == 0.0f && moss == 1.0f);
    CHECK(s.bladeAlive(0.0f) > 0.0f && s.bladeAlive(0.0f) < 0.01f);  // alive, not none
    CHECK(s.bladeAlive(1.5f) == 1.5f);
    float h = 3.0f, low = 1e9f, high = -1e9f;
    for (int k = 0; k < 400; ++k) {
        h = s.after(h, s.bladeAlive(3.0f * (k % 3 == 0 ? moss : light)));
        if (k >= 200) low = std::min(low, h), high = std::max(high, h);
    }
    CHECK(low > 0.0f && high - low < 0.15f * high);
    // its colour turned green for good: it grows to its height in a second or so, not withering on the way
    h = s.bladeAlive(0.0f);
    int frames = 0;
    while (h < 0.9f * 3.0f && frames < 200) h = s.after(h, 3.0f), ++frames;
    CHECK(frames < 60);
}

// 3.0.24-beta.126: a tuft at the camera fades as the camera comes to it - it was left out whole at nearZ + 1
TEST(grass3d_a_tuft_at_the_camera_fades) {
    hlsl::Shader s;
    s.nearZ = 2.0f;
    CHECK(s.bladeClose(3.0f) == 0.0f && s.bladeClose(2.0f) == 0.0f);
    CHECK(s.bladeClose(5.5f) == 1.0f && s.bladeClose(100.0f) == 1.0f);
    CHECK(s.bladeClose(4.25f) > 0.4f && s.bladeClose(4.25f) < 0.6f);
}

// 3.0.24-beta.128 (R-YVRSQ5 «висит в воздухе»: a pale veil of tufts over Payon's rock face): a root's share by its
// cell's slope (its heights' range across its side) - whole to some 24 degrees, none past some 40; a tuft's cards
// stand upright, and on a steep face one half went into the rock and the other hung over it (.106's band, 39-58
// degrees, left a 45-degree face all grown)
TEST(grass3d_no_tufts_on_a_steep_face) {
    hlsl::Shader s;
    CHECK(s.bladeFlat(0.0f) == 1.0f && s.bladeFlat(0.3f) == 1.0f && s.bladeFlat(0.45f) == 1.0f);  // a meadow's hill
    CHECK(s.bladeFlat(1.0f) == 0.0f && s.bladeFlat(0.85f) == 0.0f);  // 45 degrees: the rock face of the report
    float before = 2.0f;
    for (int k = 0; k <= 100; ++k) {
        const float f = s.bladeFlat(float(k) / 50.0f);
        CHECK(f <= before);
        before = f;
    }
}

// 3.0.24-beta.128 (the owner: «такое впечатление что мигает именно по поверхности»): a blade's part right before the
// surface behind it (the scene's depth there) fades over 0.8 - it was cut whole at 0.08 behind it,
// a stepped line where the cards go into the ground or a rock that ran over the pixels as the camera moved
TEST(grass3d_a_blade_fades_into_the_surface) {
    hlsl::Shader s;
    CHECK(s.bladeInto(-0.09f) == 0.0f);                            // behind it: none
    CHECK(s.bladeInto(0.8f) == 1.0f);                              // well before it: whole
    CHECK(s.bladeInto(0.0f) > 0.0f && s.bladeInto(0.0f) < 0.2f);  // at the surface: a little
    float before = -1.0f;
    for (int k = -20; k <= 100; ++k) {
        const float f = s.bladeInto(float(k) / 100.0f);
        CHECK(f >= before);
        before = f;
    }
}

// 3.0.27-beta.80 (F194: no flower was seen from the usual 3D camera): a flowers' card is never so narrow for its
// height that its round heads would be drawn out into buds
TEST(grass3d_a_flowers_card_is_wide_enough) {
    hlsl::Shader s;
    CHECK(s.flowerWide(1.6f, 1.2f) == 1.6f);  // a low one as it is
    // the tallest tuft's card (meadow_vs; a tenth more with flowers) at its widest and its narrowest
    const float tall = s.bladeTall(1.0f) * 1.1f * 0.8f * 1.15f;
    for (const float own : {0.0f, 1.0f}) CHECK(tall / s.flowerWide(s.bladeWide(own), tall) < 1.7f);
    CHECK(tall / 1.3f > 2.5f);  // what it would have been
}
