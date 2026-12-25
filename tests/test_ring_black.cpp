// 3.0.27-beta.61 (TestHD 24.12, gef_fild04 looking east: soot on a hillside between mjolnir_02 and mjolnir_06): the
// makers' black at the bottom of a neighbour's gorge, kept only as far as the ring has the gorge (core/ring_black)
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <vector>

#include "core/gap_pictures.hpp"
#include "core/outskirts.hpp"
#include "core/ring_black.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

constexpr int kSide = 60;

int32_t surface(gnd::Ground& g, int texture, uint32_t colour) {
    gnd::Surface s;
    s.texture = int16_t(texture), s.lightmap = 0, s.color = colour;
    g.surfaces.push_back(s);
    return int32_t(g.surfaces.size()) - 1;
}

gnd::Ground flat(int w, int h) {
    gnd::Ground g;
    g.width = w, g.height = h, g.zoom = 10.0f;
    g.textures = {"grass.bmp", "BACKSIDE.BMP", "rock.bmp"};
    g.lightmaps.push_back({});
    gnd::Cell c;
    for (float& v : c.h) v = 0.0f;
    c.top = surface(g, 0, 0xFFFFFFFFu);
    g.cells.assign(size_t(w) * size_t(h), c);
    return g;
}

gnd::Cell& cell(gnd::Ground& g, int x, int y) { return g.cells[size_t(y) * size_t(g.width) + size_t(x)]; }

void lay(gnd::Cell& c, float y) {
    for (float& v : c.h) v = y;
}

// a neighbour east of ours with a gorge along its edge by us: its columns `from` .. `to` - 1 `deep` under the rest,
// painted `colour` there, and a half-lit column of its slope at either side
gnd::Ground gorge(int from, int to, float deep, uint32_t colour = 0xFF000000u) {
    gnd::Ground g = flat(kSide, kSide);
    const int32_t dark = surface(g, 0, colour), half = surface(g, 0, 0xFF808080u);
    for (int y = 0; y < kSide; ++y) {
        for (int x = from; x < to; ++x) lay(cell(g, x, y), deep), cell(g, x, y).top = dark;
        for (const int x : {from - 1, to})
            if (x >= 0 && x < kSide) lay(cell(g, x, y), deep * 0.5f), cell(g, x, y).top = half;
    }
    return g;
}

// ours flat at 0, the neighbour beside it on the east
struct Ring {
    gnd::Ground ours = flat(kSide, kSide), east;
    nearring::Merged m;
    ringslopes::Heights makers;
    std::vector<uint8_t> kinds, pits;
    ringblack::Piece piece;
    std::vector<float> water;
    explicit Ring(const gnd::Ground& g, const std::vector<uint8_t>& makersPits = {}, float lift = 0.0f)
        : east(g), pits(makersPits) {
        nearring::Piece p{&east, float(kSide + east.width), 0.0f, lift};  // the game's cells: two of these
        p.pits = pits.empty() ? nullptr : &pits;
        m = nearring::merge(ours, {p});
        makers = ringslopes::heightsOf(east), kinds = ringblack::kindsOf(east, pits);
        piece.makers = &makers, piece.kinds = &kinds, piece.width = east.width, piece.height = east.height;
        piece.x0 = m.rects[0].x0, piece.y0 = m.rects[0].y0, piece.lift = lift;
    }
    ringblack::Told run() { return ringblack::lighten(m, {piece}, water); }
    gnd::Cell& at(int x, int y) { return cell(m.g, x + piece.x0, y + piece.y0); }  // the neighbour's own cell
    const gnd::Surface& top(int x, int y) { return m.g.surfaces[size_t(at(x, y).top)]; }
    int light(int x, int y) { return int(top(x, y).color & 0xFFu); }
};

}  // namespace

// the seam's ease has raised the gorge's bottom to the ground round it: no gorge there, no black, nor its fade's
TEST(ring_black_a_gorge_raised_is_lit) {
    Ring r(gorge(6, 16, 50.0f));
    for (int y = 0; y < kSide; ++y)
        for (int x = 5; x <= 16; ++x) lay(r.at(x, y), 0.0f);
    CHECK_EQ(r.light(10, 30), 0);
    const ringblack::Told told = r.run();
    CHECK(told.lightened > 0);
    CHECK(r.light(6, 30) > 240 && r.light(10, 30) > 240 && r.light(15, 30) > 240);
    CHECK(r.light(5, 30) > 240 && r.light(16, 30) > 240);
    CHECK_EQ(int(r.top(10, 30).texture), 0);
}

// a gorge that runs from us, not along our edge
TEST(ring_black_a_gorge_the_other_way_is_lit) {
    gnd::Ground g = flat(kSide, kSide);
    const int32_t black = surface(g, 0, 0xFF000000u), half = surface(g, 0, 0xFF808080u);
    for (int x = 0; x < kSide; ++x) {
        for (int y = 26; y < 36; ++y) lay(cell(g, x, y), 50.0f), cell(g, x, y).top = black;
        cell(g, x, 25).top = cell(g, x, 36).top = half;
    }
    Ring left(g), r(g);
    for (int x = 0; x < kSide; ++x)
        for (int y = 26; y < 36; ++y) lay(r.at(x, y), 0.0f);
    CHECK_EQ(r.run().ends, size_t(0));  // where it ends by us no dim end: lit already
    left.run();
    CHECK(r.light(30, 30) > 240);
    CHECK_EQ(left.light(30, 30), 0);
}

// a dim one too, by a map's edge the makers' dark of its depth is often that (mjolnir_08's by prt_fild01)
TEST(ring_black_a_dim_gorge_raised_is_lit) {
    Ring r(gorge(6, 16, 50.0f, 0xFF303030u));
    for (int y = 0; y < kSide; ++y)
        for (int x = 5; x <= 16; ++x) lay(r.at(x, y), 0.0f);
    r.run();
    CHECK(r.light(10, 30) > 240);
}

// black that ends in the full light at once, by no fade: a cave's mouth in a cliff, not the dark of a depth
// (ein_fild04's tunnel, the rails run into it: lit by ein_fild03, its hill's other side gone)
TEST(ring_black_a_caves_mouth_stays) {
    struct {
        uint32_t mouth, round;
        bool lit;
    } const each[] = {{0x00, 0xFF, false}, {0x00, 0x80, true}, {0x00, 0x30, true}, {0x30, 0xFF, true}};
    for (const auto& of : each) {
        gnd::Ground g = flat(kSide, kSide);
        const int32_t mouth = surface(g, 0, 0xFF000000u | of.mouth * 0x10101u);
        const int32_t round = surface(g, 0, 0xFF000000u | of.round * 0x10101u);
        for (int y = 0; y < kSide; ++y)
            for (int x = 0; x < kSide; ++x) {
                gnd::Cell& c = cell(g, x, y);
                lay(c, x < 6 ? -40.0f : x < 20 ? 0.0f : x < 24 ? -10.0f * float(x - 19) : -50.0f);
                if (x >= 20 && x < 24 && y >= 28 && y < 32) c.top = mouth;
                else if (x >= 19 && x <= 24 && y >= 27 && y <= 32) c.top = round;
            }
        Ring r(g);
        for (int y = 0; y < kSide; ++y)
            for (int x = 0; x < 6; ++x) lay(r.at(x, y), 0.0f);
        r.run();
        CHECK_EQ(r.light(21, 30) > 240, of.lit);
        CHECK(of.lit || r.light(21, 30) == 0);
    }
}

// a cave's mouth by the seam, a gorge of another map's black beside it lit: two maps' patches, the mouth stays
TEST(ring_black_a_cave_by_anothers_gorge_stays) {
    gnd::Ground g = gorge(6, 16, 50.0f);
    for (int y = 0; y < 30; ++y)  // the south half in full light but for a mouth at its end
        for (int x = 5; x <= 16; ++x)
            if (y < 26 || x < 8 || x >= 12) cell(g, x, y).top = 0;
    Ring r(g);
    for (int y = 0; y < kSide; ++y)
        for (int x = 5; x <= 16; ++x) lay(r.at(x, y), 0.0f);
    for (int y = 30; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) r.m.owner[size_t(&r.at(x, y) - r.m.g.cells.data())] = 1;
    ringblack::lighten(r.m, {r.piece, r.piece}, {});
    CHECK(r.light(10, 31) > 200 && r.light(10, 45) > 240);
    CHECK_EQ(r.light(10, 29), 0);
    CHECK_EQ(r.light(9, 27), 0);
}

// as its makers left it: a gorge, black - not a surface more
TEST(ring_black_a_gorge_left_is_black) {
    Ring r(gorge(6, 16, 50.0f));
    const size_t surfaces = r.m.g.surfaces.size();
    CHECK_EQ(r.run().lightened, size_t(0));
    CHECK_EQ(r.m.g.surfaces.size(), surfaces);
    CHECK_EQ(r.light(10, 30), 0);
    CHECK_EQ(r.light(5, 30), 0x80);
}

// its outer side, by the seam, gave way to low ground of another's: a hillside's foot, not a gorge's bottom
TEST(ring_black_a_gorge_with_one_side_is_lit) {
    Ring r(gorge(6, 16, 50.0f));
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < 6; ++x) lay(r.at(x, y), 50.0f);
        for (int x = 0; x < kSide; ++x) lay(cell(r.m.g, x, y), 50.0f);
    }
    r.run();
    CHECK(r.light(6, 30) > 240 && r.light(15, 30) > 240);
}

// half as deep as its black asks for: half-lit, darker the deeper it lies
TEST(ring_black_as_dark_as_deep) {
    int light[3] = {};
    const float left[3] = {25.0f, 15.0f, 8.0f};
    for (int k = 0; k < 3; ++k) {
        Ring r(gorge(6, 16, 50.0f));
        for (int y = 0; y < kSide; ++y)
            for (int x = 6; x < 16; ++x) lay(r.at(x, y), left[k]);
        r.run();
        light[k] = r.light(10, 30);
    }
    CHECK(light[0] > 0 && light[0] < 48);
    CHECK(light[1] > 96 && light[1] < 160);
    CHECK(light[2] > 180 && light[2] < 250);
}

// a plain painted black where its makers had no gorge (ra_fild02's): as the game has it, moved or not
TEST(ring_black_a_black_plain_stays) {
    Ring r(gorge(6, 40, 4.0f));
    for (int y = 0; y < kSide; ++y)
        for (int x = 5; x <= 40; ++x) lay(r.at(x, y), 0.0f);
    r.run();
    CHECK_EQ(r.light(20, 30), 0);
}

// a gorge that runs out along the map's end with no side there: its black goes on into the nothing past the map -
// deep by the one side it has; in the ring the ground past that end lies level with it
TEST(ring_black_by_the_maps_end) {
    Ring r(gorge(0, 12, 50.0f));
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) lay(cell(r.m.g, x, y), 50.0f);
    r.run();
    CHECK(r.light(4, 30) > 240);
    // and where ours stands over it: a gorge between the two
    Ring s(gorge(0, 12, 50.0f));
    s.run();
    CHECK_EQ(s.light(4, 30), 0);
}

// wide, its other side farther off than its own map had the end (Einbroch's west: a light spot on the gorge's bottom
// from the thirty-third cell on): black to the middle of it and over
TEST(ring_black_a_wide_gorge_stays) {
    Ring r(gorge(0, 28, 100.0f));
    for (int y = 0; y < kSide; ++y)
        for (int x = 40; x < kSide; ++x) lay(cell(r.m.g, x, y), 100.0f);  // twenty of ours as deep, a wall past them
    r.run();
    CHECK_EQ(r.light(4, 30), 0);
    CHECK_EQ(r.light(16, 30), 0);
}

namespace {

// a black gorge's floor ten cells wide between two pits as deep, a wall over its south end
gnd::Ground betweenPits(std::vector<uint8_t>& pits) {
    gnd::Ground g = gorge(6, 46, 80.0f);
    pits.assign(g.cells.size(), 0);
    const int32_t black = surface(g, 1, 0xFFFFFFFFu);
    for (int y = 0; y < kSide; ++y)
        for (int x = 6; x < 46; ++x)
            if (x < 20 || x >= 30) cell(g, x, y).top = black, pits[size_t(y * kSide + x)] = 1;
            else if (y < 10) cell(g, x, y).top = 0, lay(cell(g, x, y), 0.0f);
    return g;
}

// in the ring: that wall and all round down, the floor at `level`
void between(Ring& r, float level) {
    for (gnd::Cell& c : r.m.g.cells)
        if (c.h[0] < 72.0f) lay(c, 72.0f);
    for (int y = 0; y < kSide; ++y)
        for (int x = 20; x < 30; ++x) lay(r.at(x, y), level);
}

}  // namespace

// a side far across a valley is no gorge's (gef_fild04's northeast: a slope black between two hills 800 units apart)
TEST(ring_black_a_wide_valley_is_no_gorge) {
    gnd::Ground g = flat(kSide, kSide);
    const int32_t black = surface(g, 0, 0xFF000000u), half = surface(g, 0, 0xFF808080u);
    for (int y = 0; y < kSide; ++y) {
        for (int x = 40; x < 46; ++x) lay(cell(g, x, y), 40.0f), cell(g, x, y).top = black;
        cell(g, 39, y).top = cell(g, 46, y).top = half;
    }
    Ring r(g);
    for (int y = 0; y < kSide; ++y)
        for (int x = 2; x < 40; ++x) lay(r.at(x, y), 40.0f);  // its near side gone, ours beyond as high as it was
    r.run();
    CHECK(r.light(42, 30) > 160);
}

// where a side of it ends its dark ends by and by: aslant there are two yet
TEST(ring_black_a_side_that_ends) {
    Ring r(gorge(6, 16, 50.0f));
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < kSide; ++x) lay(cell(r.m.g, x, y), 50.0f);
        for (int x = 0; x < 6 && y >= 30; ++x) lay(r.at(x, y), 50.0f);
    }
    r.run();
    CHECK_EQ(r.light(10, 20), 0);
    CHECK(r.light(10, 34) < 64);
    CHECK(r.light(10, 55) > 240);
}

// a pit far off is not the nothing a gorge ends by: that way there is no side
TEST(ring_black_a_pit_far_off) {
    gnd::Ground g = gorge(40, 50, 50.0f);
    std::vector<uint8_t> pits(g.cells.size(), 0);
    const int32_t filler = surface(g, 1, 0xFFFFFFFFu);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < 2; ++x) {
            lay(cell(g, x, y), 50.0f), cell(g, x, y).top = filler;
            pits[size_t(y * kSide + x)] = 1;
        }
    Ring r(g, pits);
    for (int y = 0; y < kSide; ++y)
        for (int x = 2; x < 40; ++x) lay(r.at(x, y), 50.0f);
    r.run();
    CHECK(r.light(42, 30) > 240);
}

// between two pits it lies in their black, no gorge's sides by it (ra_fild07's north-west: a light spot in the dark)
TEST(ring_black_between_two_pits_stays) {
    std::vector<uint8_t> pits;
    const gnd::Ground g = betweenPits(pits);
    Ring r(g, pits);
    between(r, 72.0f);
    r.run();
    CHECK_EQ(r.light(22, 30), 0);
    CHECK_EQ(r.light(27, 30), 0);
}

// raised well over the pits either side of it: a ridge, lit (lhz_fild01's north-west: a black wedge on the meadow)
TEST(ring_black_over_two_pits_is_lit) {
    std::vector<uint8_t> pits;
    const gnd::Ground g = betweenPits(pits);
    Ring r(g, pits);
    between(r, 30.0f);
    r.run();
    CHECK(r.light(22, 30) > 240 && r.light(27, 30) > 240);
}

// a pit as high on either side past lit ground is no more of its black (the same wedge: a pit past our own meadow)
TEST(ring_black_a_pit_past_lit_ground_is_no_side) {
    gnd::Ground g = gorge(6, 16, 50.0f);
    std::vector<uint8_t> pits(g.cells.size(), 0);
    const int32_t black = surface(g, 1, 0xFFFFFFFFu);
    for (int y = 0; y < kSide; ++y)
        for (const int x : {0, 1, 30, 31, 32}) cell(g, x, y).top = black, pits[size_t(y * kSide + x)] = 1;
    Ring r(g, pits);
    for (int y = 0; y < kSide; ++y)
        for (int x = 5; x <= 16; ++x) lay(r.at(x, y), 0.0f);
    r.run();
    CHECK(r.light(10, 30) > 240);
}

// one side the makers' filler's picture: that way the nothing, as past the map's end
TEST(ring_black_a_gorge_by_the_makers_filler) {
    gnd::Ground g = gorge(6, 16, 50.0f);
    const int32_t filler = surface(g, 1, 0xFFFFFFFFu);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < 6; ++x) lay(cell(g, x, y), 50.0f), cell(g, x, y).top = filler;
    Ring r(g);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x <= 16; ++x) lay(r.at(x, y), 0.0f);
    r.run();
    CHECK(r.light(10, 30) > 240);
}

// not as deep as the makers' blackest, and as deep in the ring as that: black as they have it
TEST(ring_black_a_shallower_gorge_left_is_black) {
    Ring r(gorge(6, 16, 20.0f));
    CHECK_EQ(r.run().lightened, size_t(0));
    CHECK_EQ(r.light(10, 30), 0);
}

// its fade into the light is as wide as the makers have it, and goes with it all
TEST(ring_black_its_wide_fade_goes_with_it) {
    gnd::Ground g = gorge(6, 16, 50.0f);
    for (int y = 0; y < kSide; ++y)
        for (int k = 0; k < 4; ++k)
            cell(g, 16 + k, y).top = surface(g, 0, 0xFF000000u | uint32_t(0x30 * (k + 1)) * 0x10101u);
    Ring r(g);
    for (gnd::Cell& c : r.m.g.cells) lay(c, 0.0f);
    r.run();
    for (int x = 6; x < 20; ++x) CHECK(r.light(x, 30) > 215);
}

// past its fade another edge, or another dark: not its own, as they were
TEST(ring_black_what_is_not_its_fade_stays) {
    for (const int beside : {0xE0, 0x50}) {
        gnd::Ground g = gorge(6, 16, 50.0f);
        const int32_t other = surface(g, 0, 0xFF000000u | uint32_t(beside) * 0x10101u);
        for (int y = 0; y < kSide; ++y) cell(g, 17, y).top = other;
        Ring r(g);
        for (gnd::Cell& c : r.m.g.cells) lay(c, 0.0f);
        r.run();
        CHECK(r.light(10, 30) > 240 && r.light(16, 30) > 200);
        CHECK_EQ(r.light(17, 30), beside);
    }
}

// where the ring has a half of it only: from its black into the light over some cells, not from one to the next
TEST(ring_black_no_edge_across_it) {
    Ring r(gorge(6, 16, 50.0f));
    for (int y = 30; y < kSide; ++y)
        for (int x = 5; x <= 16; ++x) lay(r.at(x, y), 0.0f);
    r.run();
    CHECK_EQ(r.light(10, 10), 0);
    CHECK(r.light(10, 50) > 240);
    for (int y = 1; y < kSide; ++y) CHECK(std::abs(r.light(10, y) - r.light(10, y - 1)) <= 128);
}

// a shallow end of it by our own dark ground is not as light as by our lit: ours is the game's own there
TEST(ring_black_no_lighter_than_our_dark) {
    int light[2];
    for (const bool dark : {false, true}) {
        gnd::Ground g = gorge(6, 16, 50.0f);
        const int32_t black = surface(g, 0, 0xFF000000u);
        for (int y = 0; y < kSide; ++y)
            for (int x = 0; x < 6; ++x) lay(cell(g, x, y), x < 3 ? 0.0f : 50.0f), cell(g, x, y).top = black;
        Ring r(g);
        for (gnd::Cell& c : r.m.g.cells) lay(c, 0.0f);
        if (dark)
            for (int y = 0; y < kSide; ++y) cell(r.m.g, kSide - 1, y).top = surface(r.m.g, 0, 0xFF101010u);
        r.run();
        light[dark ? 1 : 0] = r.light(0, 30);
    }
    CHECK(light[0] > 100 && light[1] < light[0] - 32);
}

// a black hollow in a valley whose far side the ring has not: its light rim loses that side, the hollow itself is as
// deep as it was - its black stays, the shallow of it too (yuno_fild09's from yuno_fild10)
TEST(ring_black_a_hollow_in_a_valley_stays) {
    constexpr int kWide = 140;  // its ends far from the hollow
    gnd::Ground g = flat(kWide, kWide);
    const int32_t black = surface(g, 0, 0xFF000000u), rim = surface(g, 0, 0xFFBFBFBFu);
    for (int y = 0; y < kWide; ++y)
        for (int x = 0; x < kWide; ++x) {
            gnd::Cell& c = cell(g, x, y);
            const int in = x - 40;
            lay(c, in < 0 ? -20.0f : in < 6 ? 18.0f : in < 9 ? 10.0f : in < 52 ? 0.0f : -80.0f);
            if (in >= 0 && in < 12) c.top = in < 9 ? black : rim;
        }
    Ring r(g);
    for (int y = 0; y < kWide; ++y)
        for (int x = 92; x < kWide; ++x) lay(r.at(x, y), 0.0f);
    r.run();
    CHECK(r.light(50, 70) > 0xBF);
    CHECK_EQ(r.light(42, 70), 0);
    CHECK(r.light(46, 70) < 32 && r.light(47, 70) < 48);
}

// what its makers had shallow in the same black goes with the black round it
TEST(ring_black_its_shallow_end_goes_with_it) {
    gnd::Ground g = gorge(6, 16, 50.0f);
    for (int y = 28; y < 31; ++y)
        for (int x = 6; x < 16; ++x) lay(cell(g, x, y), 8.0f);
    Ring r(g);
    for (int y = 0; y < kSide; ++y)
        for (int x = 5; x <= 16; ++x) lay(r.at(x, y), 0.0f);
    r.run();
    CHECK(r.light(10, 29) > 200);
}

// the hue of a coloured dark is kept: each channel as much nearer the full light
TEST(ring_black_keeps_the_hue) {
    gnd::Ground g = gorge(6, 16, 50.0f);
    const int32_t tint = surface(g, 0, 0xFF402000u);
    for (int y = 0; y < kSide; ++y) cell(g, 16, y).top = tint;
    Ring r(g);
    for (int y = 0; y < kSide; ++y)
        for (int x = 5; x <= 16; ++x) lay(r.at(x, y), 12.0f);
    r.run();
    const uint32_t c = r.top(16, 30).color;
    const int red = int((c >> 16) & 255u), green = int((c >> 8) & 255u), blue = int(c & 255u);
    CHECK(red > green && green > blue && blue > 60 && red < 255);
    CHECK_EQ(c >> 24, 0xFFu);
}

// under a water the bed is as dark as it was
TEST(ring_black_under_water_stays) {
    Ring r(gorge(6, 16, 50.0f));
    for (int y = 0; y < kSide; ++y)
        for (int x = 5; x <= 16; ++x) lay(r.at(x, y), 10.0f);
    r.water.assign(r.m.g.cells.size() * 4, 5.0f);
    CHECK_EQ(r.run().lightened, size_t(0));
    CHECK_EQ(r.light(10, 30), 0);
}

// ours is the game's own
TEST(ring_black_ours_stays) {
    Ring r(flat(kSide, kSide));
    const int32_t dark = surface(r.m.g, 0, 0xFF000000u);
    for (int y = 0; y < kSide; ++y) cell(r.m.g, 30, y).top = dark;
    CHECK_EQ(r.run().lightened, size_t(0));
    CHECK_EQ(cell(r.m.g, 30, 30).top, dark);
}

// no heights of its makers told (a map hung in the sky), or not as many as its cells: left as it is
TEST(ring_black_none_told_left) {
    Ring r(gorge(6, 16, 50.0f));
    for (int y = 0; y < kSide; ++y)
        for (int x = 5; x <= 16; ++x) lay(r.at(x, y), 0.0f);
    r.piece.makers = nullptr;
    CHECK_EQ(r.run().lightened, size_t(0));
    r.makers.resize(100), r.piece.makers = &r.makers;
    CHECK_EQ(r.run().lightened, size_t(0));
    CHECK_EQ(ringblack::lighten(r.m, {}).lightened, size_t(0));
    CHECK_EQ(r.light(10, 30), 0);
}

namespace {

// a pit in the makers' black picture along the edge by us, columns 0 .. 19, 80 deep; rock past it, grass ours
gnd::Ground chasm(std::vector<uint8_t>& pits) {
    gnd::Ground g = flat(kSide, kSide);
    const int32_t black = surface(g, 1, 0xFFFFFFFFu), rock = surface(g, 2, 0xFFFFFFFFu);
    pits.assign(g.cells.size(), 0);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) {
            gnd::Cell& c = cell(g, x, y);
            c.top = x < 20 ? black : rock;
            if (x < 20) lay(c, 80.0f), pits[size_t(y) * size_t(kSide) + size_t(x)] = 1;
        }
    return g;
}

}  // namespace

// a pit's end the seam's ease raised to the ground beside it: that ground's picture, no pit there any more; deep as
// its makers have it a chasm as before
TEST(ring_black_a_pit_raised_by_lit_ground) {
    std::vector<uint8_t> pits;
    const gnd::Ground g = chasm(pits);
    Ring r(g, pits);
    const size_t at = size_t(30 * r.m.g.width + kSide + 5);
    CHECK_EQ(int(r.m.pit[at]), 1);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < 20; ++x) lay(r.at(x, y), y >= 20 ? 0.0f : 80.0f);
    const ringblack::Told told = r.run();
    CHECK(told.raised > 0);
    CHECK_EQ(int(r.m.pit[at]), 0);
    CHECK(r.top(3, 30).texture == 0 || r.top(3, 30).texture == 2);  // our grass or its rock,
    CHECK_EQ(int(r.top(17, 30).texture), int(r.top(3, 30).texture));  // the one over it all
    CHECK(r.light(3, 40) > 200 && r.light(17, 40) > 200);
    CHECK_EQ(int(r.top(10, 5).texture), 1);
    CHECK_EQ(int(r.m.pit[size_t(5 * r.m.g.width + kSide + 10)]), 1);
}

// the whole map laid higher, its pit with it: not raised out of anything
TEST(ring_black_a_map_laid_higher_keeps_its_pit) {
    std::vector<uint8_t> pits;
    const gnd::Ground g = chasm(pits);
    Ring r(g, pits, -60.0f);
    CHECK_EQ(r.at(10, 30).h[0], 20.0f);
    CHECK_EQ(r.run().raised, size_t(0));
    CHECK_EQ(int(r.top(10, 30).texture), 1);
}

// raised by the most of its depth and yet deep between two walls: a gorge's black
TEST(ring_black_a_pit_raised_and_deep_yet_is_black) {
    std::vector<uint8_t> pits;
    gnd::Ground g = chasm(pits);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < 20; ++x) lay(cell(g, x, y), 200.0f);
    Ring r(g, pits);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < 20; ++x) lay(r.at(x, y), 50.0f);
    CHECK_EQ(r.run().raised, size_t(0));
    CHECK_EQ(int(r.top(2, 30).texture), 1);
}

// raised to the ground beside it by its rims alone, its middle deep between them: that stays black
TEST(ring_black_a_pit_deep_between_its_rims_is_black) {
    std::vector<uint8_t> pits;
    gnd::Ground g = chasm(pits);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < 20; ++x) lay(cell(g, x, y), 200.0f);
    Ring r(g, pits);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < 20; ++x) lay(r.at(x, y), x < 4 || x >= 16 ? 0.0f : 50.0f);
    CHECK(r.run().raised > 0);
    CHECK(r.top(1, 30).texture != 1);
    CHECK_EQ(int(r.top(10, 30).texture), 1);
}

// under a water there: as it is
TEST(ring_black_a_pit_raised_under_water_stays) {
    std::vector<uint8_t> pits;
    const gnd::Ground g = chasm(pits);
    Ring r(g, pits);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < 20; ++x) lay(r.at(x, y), 0.0f);
    r.water.assign(r.m.g.cells.size() * 4, -5.0f);
    CHECK_EQ(r.run().raised, size_t(0));
    CHECK_EQ(int(r.top(10, 30).texture), 1);
}

// raised between two grounds it gets the one picture, of the longer side by it: no edge of two across a bare slope
// (yuno_fild05's east: our sand and their rock met by stairs)
TEST(ring_black_a_pit_raised_in_one_picture) {
    std::vector<uint8_t> pits;
    gnd::Ground g = chasm(pits);
    const int32_t rock = surface(g, 2, 0xFFFFFFFFu);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < 20; ++x)
            if (y < 20 || y >= 30) cell(g, x, y).top = rock, pits[size_t(y * kSide + x)] = 0;
    Ring r(g, pits);
    for (gnd::Cell& c : r.m.g.cells) lay(c, 0.0f);
    r.run();
    for (int y = 20; y < 30; ++y)
        for (int x = 0; x < 20; ++x) CHECK_EQ(int(r.top(x, y).texture), 2);
    CHECK(r.light(10, 25) > 240);
}

// what our ground's picture went on into already keeps it, lit (nearring::lightMouths), and it goes on from there
TEST(ring_black_a_mouth_raised_keeps_its_picture) {
    std::vector<uint8_t> pits;
    gnd::Ground g = chasm(pits);
    const int32_t black = surface(g, 1, 0xFFFFFFFFu);
    for (size_t i = 0; i < g.cells.size(); ++i) g.cells[i].top = black, lay(g.cells[i], 80.0f), pits[i] = 1;
    Ring r(g, pits);
    for (gnd::Cell& c : r.m.g.cells) lay(c, 0.0f);
    CHECK(nearring::lightMouths(r.m) > 0);
    const int32_t rock = surface(r.m.g, 2, 0xFFFFFFFFu);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x)
            if (y < 25 || y >= 35) r.at(x, y).top = rock, r.m.pit[size_t(y * r.m.g.width + kSide + x)] = 0;
    const size_t mouth = size_t(30 * r.m.g.width + kSide + 3);
    CHECK_EQ(int(r.m.mouth[mouth]), 1);
    CHECK_EQ(r.run().lightened, size_t(0));
    CHECK_EQ(int(r.top(3, 30).texture), 0);
    CHECK_EQ(int(r.top(3, 26).texture), 0);
    CHECK(r.light(3, 30) > 240 && r.light(3, 26) > 240);
    CHECK_EQ(int(r.m.mouth[mouth]), 0);
    CHECK_EQ(int(r.m.pit[mouth]), 0);
}

// 3.0.27-beta.64: the ground beside it is over it at once, in its own painted light; no map's own ground any more, it
// goes on as a gap's cells do (core/gap_pictures) - part by part of the picture, not one cell's piece again and again
TEST(ring_black_a_pit_raised_goes_on_with_the_ground) {
    for (const bool along : {false, true}) {
        gnd::Ground g = flat(kSide, kSide);
        g.lightmaps.push_back({}), g.lightmaps[1].brightness[0] = 77;  // alike ones are made one
        std::vector<uint8_t> pits(g.cells.size(), 0);
        const int32_t black = surface(g, 1, 0xFFFFFFFFu);
        g.surfaces[size_t(black)].lightmap = 1;
        for (int y = 0; y < kSide; ++y)
            for (int x = 0; x < kSide; ++x) {
                gnd::Cell& c = cell(g, x, y);
                if ((along ? y : x) < 20) {
                    c.top = black, lay(c, 80.0f), pits[size_t(y * kSide + x)] = 1;
                    continue;
                }
                c.top = surface(g, 2, 0xFFFFFFFFu);
                gnd::Surface& s = g.surfaces[size_t(c.top)];
                for (int k = 0; k < 4; ++k)
                    s.u[k] = float((x & 3) + (k & 1)) * 0.25f, s.v[k] = float((y & 3) + (k >> 1)) * 0.25f;
            }
        Ring r(g, pits);
        for (gnd::Cell& c : r.m.g.cells) lay(c, 0.0f);
        const int32_t dark = surface(r.m.g, 0, 0xFF000000u);
        for (int y = 0; y < kSide; ++y) cell(r.m.g, kSide - 1, y).top = dark;  // ours by it no ground to go on from
        const auto on = [&](int back) -> const gnd::Surface& { return along ? r.top(30, back) : r.top(back, 30); };
        const uint32_t its = on(19).lightmap;
        r.run();
        const gnd::Surface edge = on(20);
        for (int back = 19; back > 13; --back) {
            CHECK_EQ(int(on(back).texture), 2);
            CHECK(on(back).lightmap == its && edge.lightmap != its);
            CHECK(std::equal(edge.u, edge.u + 4, on(back).u) && std::equal(edge.v, edge.v + 4, on(back).v));
        }
        nearring::layPast(r.m, {});
        CHECK(gappictures::paint(r.m, 7).cells > 0);
        for (int back = 19; back > 13; --back) {
            CHECK(on(back).texture == 2 && on(back).lightmap == its);
            const int x = along ? 30 : back, y = along ? back : 30;
            CHECK(on(back).u[0] == float(x & 3) * 0.25f && on(back).v[0] == float(y & 3) * 0.25f);
        }
    }
}

// a narrow strip of it raised amid its black, lit ground at the one end only: no light stripe there (yuno_fild03's,
// yuno_fild04's north); as wide as a path, it is lit
TEST(ring_black_a_narrow_strip_raised_stays_dark) {
    for (const int wide : {2, 3, 4, 12}) {
        std::vector<uint8_t> pits;
        gnd::Ground g = chasm(pits);
        const int32_t black = surface(g, 1, 0xFFFFFFFFu);
        for (int y = 0; y < 50; ++y)
            for (int x = 20; x < kSide; ++x) {
                cell(g, x, y).top = black, lay(cell(g, x, y), 80.0f);
                pits[size_t(y * kSide + x)] = 1;
            }
        Ring r(g, pits);
        for (int y = 0; y < 50; ++y)
            for (int x = 30; x < 30 + wide; ++x) lay(r.at(x, y), 0.0f);
        r.run();
        const bool given = r.top(30 + wide / 2, 44).texture != 1;
        const int light = given ? r.light(30 + wide / 2, 44) : 0;
        CHECK(wide < 4 ? light < 80 : light > 200);
    }
}

// a pit raised amid black, no lit ground by it (ra_fild11's, ra_fild07's): as it was
TEST(ring_black_a_pit_raised_amid_black_stays) {
    std::vector<uint8_t> pits;
    gnd::Ground g = chasm(pits);
    const int32_t black = surface(g, 1, 0xFFFFFFFFu);
    for (size_t i = 0; i < g.cells.size(); ++i) g.cells[i].top = black, lay(g.cells[i], 80.0f), pits[i] = 1;
    Ring r(g, pits);
    const int32_t dark = surface(r.m.g, 0, 0xFF000000u);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) cell(r.m.g, x, y).top = dark, lay(r.at(x, y), 40.0f);
    CHECK_EQ(r.run().raised, size_t(0));
    CHECK_EQ(int(r.top(10, 30).texture), 1);
    CHECK_EQ(int(r.m.pit[size_t(30 * r.m.g.width + kSide + 10)]), 1);
}

// raised a little with the wall over it, a small part of its depth (Rachel's chasms: 4 to 16 of 90): a chasm still,
// its other side farther off than a gorge's
TEST(ring_black_a_pit_raised_with_its_wall_stays) {
    std::vector<uint8_t> pits(size_t(kSide * kSide), 0);
    gnd::Ground g = flat(kSide, kSide);
    const int32_t black = surface(g, 1, 0xFFFFFFFFu);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < 50; ++x) {
            cell(g, x, y).top = black, lay(cell(g, x, y), 90.0f);
            pits[size_t(y * kSide + x)] = 1;
        }
    Ring r(g, pits);
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < 50; ++x) lay(r.at(x, y), 78.0f);
        for (int x = 0; x < kSide; ++x) lay(cell(r.m.g, x, y), 78.0f);
    }
    CHECK_EQ(r.run().raised, size_t(0));
    CHECK_EQ(int(r.top(48, 30).texture), 1);
}

// by a dark cell it is as dark as that one (Einbroch's west: a light strip along the foot of a gorge's wall)
TEST(ring_black_a_pit_raised_no_lighter_than_beside_it) {
    std::vector<uint8_t> pits;
    gnd::Ground g = chasm(pits);
    const int32_t foot = surface(g, 2, 0xFF202020u);
    for (int y = 0; y < kSide; ++y) cell(g, 20, y).top = foot;
    Ring r(g, pits);
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < 20; ++x) lay(r.at(x, y), 0.0f);
        cell(r.m.g, kSide - 1, y).top = surface(r.m.g, 0, 0xFF101010u);  // ours dark by it too
    }
    CHECK(r.run().raised > 0);
    CHECK(r.top(18, 30).texture != 1 && r.light(18, 30) <= 0x20 && r.light(1, 30) <= 0x10);
}

// not raised: a chasm by lit ground stays one, its shallow part too
TEST(ring_black_a_pit_not_raised_stays) {
    std::vector<uint8_t> pits;
    gnd::Ground g = chasm(pits);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < 20; ++x) lay(cell(g, x, y), 6.0f);
    Ring r(g, pits);
    CHECK_EQ(r.run().raised, size_t(0));
    CHECK_EQ(int(r.top(10, 30).texture), 1);
}

// one its makers painted black by its colours, not their picture: with our low ground by it a chasm still
TEST(ring_black_a_painted_pit_stays) {
    std::vector<uint8_t> pits;
    gnd::Ground g = chasm(pits);
    const int32_t black = surface(g, 2, 0xFF000000u);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < 20; ++x) cell(g, x, y).top = black;
    Ring r(g, pits);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) lay(cell(r.m.g, x, y), 80.0f);
    const ringblack::Told told = r.run();
    CHECK_EQ(told.raised + told.lightened, size_t(0));
    CHECK_EQ(r.light(0, 30), 0);
}

// far from lit ground a raised pit goes back into its black, step by step
TEST(ring_black_a_pit_raised_fades_from_the_light) {
    std::vector<uint8_t> pits;
    gnd::Ground g = chasm(pits);
    const int32_t black = surface(g, 1, 0xFFFFFFFFu);
    for (size_t i = 0; i < g.cells.size(); ++i) g.cells[i].top = black, lay(g.cells[i], 80.0f), pits[i] = 1;
    Ring r(g, pits);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) lay(r.at(x, y), 0.0f);
    r.m.filled.assign(r.m.g.cells.size(), 0), r.m.filled[0] = 1;  // a gap's
    r.run();
    CHECK_EQ(int(r.m.filled[0]), 1);
    CHECK(r.light(2, 30) > 240);
    CHECK_EQ(int(r.top(16, 30).texture), 0);
    CHECK(r.light(16, 30) > 60 && r.light(16, 30) < 200);
    CHECK_EQ(int(r.top(30, 30).texture), 1);
    const auto pit = [&](int x) { return int(r.m.pit[size_t(30 * r.m.g.width + kSide + x)]); };
    CHECK(!pit(2) && pit(30));
    CHECK(r.top(20, 30).texture == 0 && r.light(20, 30) < 100 && pit(20));  // more black than not: a pit's yet
    // no map's own ground those that are none any more, them alone
    const auto filled = [&](int x) { return int(r.m.filled[size_t(30 * r.m.g.width + kSide + x)]); };
    CHECK(filled(2) && !filled(20) && !filled(30));
    CHECK_EQ(int(r.m.filled[size_t(30 * r.m.g.width + 30)]), 0);
}

// a neighbour east of ours, level, its land #C0C0A0, its rows `from` .. `to` - 1 dimmed to `colour` over `deep`
// columns in from its end by us
gnd::Ground dimEnd(int from, int to, int deep, uint32_t colour = 0xFF406040u) {
    gnd::Ground g = flat(kSide, kSide);
    g.surfaces[0].color = 0xFFC0C0A0u;
    const int32_t dim = surface(g, 2, colour);
    for (int y = from; y < to; ++y)
        for (int x = 0; x < deep; ++x) cell(g, x, y).top = dim;
    return g;
}

// 3.0.27-beta.61 (um_fild04 looking south-east: a dark green slope across the hill, um_fild03's north; gef_fild02's
// west, mjolnir_04's north-west): the fade to dark its makers laid along an end of their map on level ground, the
// nothing past it - the land goes on there in the ring: that end as lit as the land in from it, its picture its own
TEST(ring_black_a_dim_end_is_lit) {
    Ring r(dimEnd(15, 45, 8));
    const ringblack::Told told = r.run();
    CHECK_EQ(told.ends, size_t(30 * 8));
    CHECK_EQ(told.lightened, size_t(0));
    for (int x = 0; x < 8; ++x) CHECK_EQ(r.top(x, 30).color, 0xFFC0C0A0u);
    CHECK(r.top(0, 15).color == 0xFFC0C0A0u && r.top(0, 44).color == 0xFFC0C0A0u);
    CHECK(r.at(0, 10).top == r.at(30, 30).top && r.at(8, 30).top == r.at(30, 30).top);  // the land itself
    CHECK_EQ(int(r.top(3, 30).texture), 2);
}

// whichever end of its map it is
TEST(ring_black_a_dim_end_on_every_side) {
    const gnd::Ground west = dimEnd(15, 45, 8);
    for (const int side : {0, 1, 2, 3}) {
        const auto there = [&](int along, int deep) {
            const int in = side % 2 ? kSide - 1 - deep : deep;
            return side < 2 ? std::pair<int, int>{in, along} : std::pair<int, int>{along, in};
        };
        gnd::Ground g = west;
        for (int along = 0; along < kSide; ++along)
            for (int deep = 0; deep < kSide; ++deep) {
                const auto [x, y] = there(along, deep);
                cell(g, x, y) = west.cells[size_t(along) * size_t(kSide) + size_t(deep)];
            }
        Ring r(g);
        CHECK_EQ(r.run().ends, size_t(30 * 8));
        const auto [x, y] = there(30, 7);
        CHECK_EQ(r.light(x, y), 0xA0);
    }
}

// a piece of it no longer than a shade on the land may be: that's as it was painted
TEST(ring_black_a_short_shade_by_an_end_stays) {
    Ring r(dimEnd(20, 29, 8));
    CHECK_EQ(r.run().ends, size_t(0));
    CHECK_EQ(r.top(3, 24).color, 0xFF406040u);
    Ring one(dimEnd(20, 30, 8));  // longer by one
    CHECK_EQ(one.run().ends, size_t(10 * 8));
}

// a map too small to tell its end from its land; one with next to no land to tell by behind the end
TEST(ring_black_a_dim_end_with_no_land_stays) {
    gnd::Ground small = flat(30, 30);
    small.surfaces[0].color = 0xFFC0C0A0u;
    const int32_t dim = surface(small, 0, 0xFF406040u);
    for (int y = 0; y < 30; ++y)
        for (int x = 0; x < 8; ++x) cell(small, x, y).top = dim;
    CHECK_EQ(Ring(small).run().ends, size_t(0));
    gnd::Ground g = dimEnd(0, kSide, 8);
    for (int y = 0; y < kSide; ++y)
        for (int x = 10; x < 13; ++x) cell(g, x, y).top = -1;  // two of its five cells left
    CHECK_EQ(Ring(g).run().ends, size_t(0));
}

// the end begins by its first ground, and is told by what of it is seen
TEST(ring_black_a_dim_end_by_its_first_ground) {
    gnd::Ground g = dimEnd(15, 45, 12);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < 4; ++x) cell(g, x, y).top = -1;
    Ring r(g);
    CHECK_EQ(r.run().ends, size_t(30 * 8));
    CHECK(r.light(4, 30) == 0xA0 && r.light(11, 30) == 0xA0);
    Ring under(dimEnd(15, 45, 8));  // six of its rows under lit ground of ours
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < 6; ++x) {
            const size_t i = size_t(y + under.piece.y0) * size_t(under.m.g.width) + size_t(x + under.piece.x0);
            under.m.theirs[i] = 0, under.m.owner[i] = -1, under.m.g.cells[i].top = under.at(30, 30).top;
        }
    CHECK_EQ(under.run().ends, size_t(30 * 2));
    CHECK_EQ(under.light(7, 30), 0xA0);
}

// another neighbour's ground over it is that one's, dim or not
TEST(ring_black_a_dim_end_of_its_own_ground) {
    Ring r(dimEnd(10, 50, 8));
    const gnd::Ground other = flat(kSide, kSide);
    const ringslopes::Heights heights = ringslopes::heightsOf(other);
    const std::vector<uint8_t> kinds = ringblack::kindsOf(other, {});
    ringblack::Piece over = r.piece;  // these cells in its middle
    over.makers = &heights, over.kinds = &kinds, over.x0 -= 30;
    for (int y = 25; y < 35; ++y)
        for (int x = 0; x < 8; ++x)
            r.m.owner[size_t(y + r.piece.y0) * size_t(r.m.g.width) + size_t(x + r.piece.x0)] = 1;
    CHECK_EQ(ringblack::lighten(r.m, {r.piece, over}).ends, size_t(30 * 8));
    CHECK(r.light(3, 30) == 0x40 && r.light(3, 20) == 0xA0);
}

// nor a slight one, whatever its length; but what such a one goes on into from a dark one goes with it
TEST(ring_black_a_slight_shade_by_an_end_stays) {
    Ring r(dimEnd(10, 50, 8, 0xFFB0B094u));  // 16 under the land's
    CHECK_EQ(r.run().ends, size_t(0));
    gnd::Ground g = dimEnd(10, 30, 8);
    const int32_t slight = surface(g, 0, 0xFFB0B094u);
    for (int y = 30; y < 40; ++y)
        for (int x = 0; x < 8; ++x) cell(g, x, y).top = slight;
    const int32_t hardly = surface(g, 0, 0xFFBCBC9Cu);  // 4 under: the land's
    for (int y = 40; y < 50; ++y)
        for (int x = 0; x < 8; ++x) cell(g, x, y).top = hardly;
    Ring on(g);
    CHECK_EQ(on.run().ends, size_t(30 * 8));
    CHECK_EQ(on.top(3, 38).color, 0xFFC0C0A0u);
    gnd::Ground line = dimEnd(0, 0, 0);  // a line of one cell along it
    const int32_t dim = surface(line, 0, 0xFFA0A088u);
    for (int y = 0; y < kSide; ++y) cell(line, 0, y).top = dim;
    CHECK_EQ(Ring(line).run().ends, size_t(0));
}

// a channel brighter than the land's stays; the land's own light is that behind it, one row's odd light no one's
TEST(ring_black_a_dim_end_is_no_darker) {
    Ring r(dimEnd(15, 45, 8, 0xFF4060A6u));
    r.run();
    CHECK_EQ(r.top(3, 20).color, 0xFFC0C0A6u);
    gnd::Ground g = dimEnd(15, 45, 8);
    const int32_t odd = surface(g, 0, 0xFF101010u);
    for (int x = 8; x < 20; ++x) cell(g, x, 30).top = odd;
    Ring by(g);
    by.run();
    CHECK(((by.top(3, 30).color >> 8) & 255u) > 0x90u);
}

// deeper in from the end the light goes back to its own; ground dim from there on is dim land
TEST(ring_black_a_dim_end_is_lit_by_the_end_alone) {
    Ring r(dimEnd(15, 45, 10));
    r.run();
    CHECK_EQ(r.light(7, 30), 0xA0);
    CHECK(r.light(8, 30) <= 0xA0 && r.light(9, 30) < 0x98 && r.light(9, 30) > 0x40);
    Ring all(dimEnd(15, 45, 20));
    CHECK_EQ(all.run().ends, size_t(0));
    CHECK_EQ(all.light(3, 30), 0x40);
}

// one that lies under the land in from it - a hollow's own shade; a little under it, still the end's
TEST(ring_black_a_dim_end_under_the_land_stays) {
    for (const float deep : {30.0f, 6.0f}) {
        gnd::Ground g = dimEnd(15, 45, 8);
        for (int y = 15; y < 45; ++y)
            for (int x = 0; x < 8; ++x) lay(cell(g, x, y), deep);
        Ring r(g);
        CHECK_EQ(r.run().ends, deep > 20.0f ? size_t(0) : size_t(30 * 8));
        CHECK_EQ(r.light(3, 30), deep > 20.0f ? 0x40 : 0xA0);
    }
    struct {
        int rows;
        float deep;
        int outer, inner;
    } const each[] = {{4, 40.0f, 0x40, 0x40}, {2, 20.0f, 0x4F, 0xA0}};  // most of it in a hollow; its rim a bit down
    for (const auto& of : each) {
        gnd::Ground g = dimEnd(15, 45, 8);
        for (int y = 15; y < 45; ++y)
            for (int x = 0; x < of.rows; ++x) lay(cell(g, x, y), of.deep);
        Ring r(g);
        r.run();
        CHECK_EQ(r.light(0, 30), of.outer);
        CHECK_EQ(r.light(5, 30), of.inner);
    }
}

// the black in it has a rule of its own (a plain painted so, ra_fild02's east): it and its soft side stay
TEST(ring_black_a_dim_end_leaves_the_black) {
    gnd::Ground g = dimEnd(5, 55, 8);
    const int32_t black = surface(g, 0, 0xFF000000u), side = surface(g, 0, 0xFF202020u);
    for (int y = 28; y < 40; ++y)
        for (int x = 0; x < 30; ++x) cell(g, x, y).top = y == 28 || y == 39 ? side : black;
    Ring r(g);
    r.run();
    CHECK_EQ(r.light(3, 34), 0);
    CHECK_EQ(r.light(3, 28), 0x20);
    CHECK(r.light(3, 27) < 0x60 && r.light(3, 26) > r.light(3, 27) && r.light(3, 25) > r.light(3, 26));
    CHECK_EQ(r.light(3, 15), 0xA0);
}

// behind it a gorge the ring has not, its black lit: no land to go by (mjolnir_02's south by mjolnir_01)
TEST(ring_black_a_dim_end_by_a_gorge_stays) {
    gnd::Ground g = dimEnd(0, kSide, 8);
    const int32_t black = surface(g, 0, 0xFF000000u), half = surface(g, 0, 0xFF808080u);
    for (int y = 0; y < kSide; ++y)
        for (int x = 9; x < 20; ++x)
            lay(cell(g, x, y), x % 10 == 9 ? 25.0f : 50.0f), cell(g, x, y).top = x % 10 == 9 ? half : black;
    Ring r(g);
    for (int y = 0; y < kSide; ++y)
        for (int x = 9; x < 20; ++x) lay(r.at(x, y), 0.0f);
    const ringblack::Told told = r.run();
    CHECK(told.lightened > 0 && r.light(14, 30) > 240);
    CHECK_EQ(told.ends, size_t(0));
    CHECK_EQ(r.light(3, 30), 0x40);
    Ring by(gorge(1, 8, 16.0f));  // along the end itself: a bit of its dark left it, that much of it still there
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < 9; ++x) lay(by.at(x, y), x % 8 ? 3.5f : 1.75f);
    const ringblack::Told still = by.run();
    CHECK(still.lightened > 0 && by.light(4, 30) > 220 && by.light(4, 30) < 250);
    CHECK_EQ(still.ends, size_t(0));
}

// by our own dark ground, the game's there: no edge between the two, its light back from it over some cells
TEST(ring_black_a_dim_end_by_our_dark) {
    Ring r(dimEnd(15, 45, 8));
    const int32_t dark = surface(r.m.g, 0, 0xFF404040u);
    for (int y = 0; y < kSide; ++y) cell(r.m.g, kSide - 1, y).top = dark;
    r.run();
    CHECK_EQ(r.light(0, 30), 0x40);
    CHECK(r.light(1, 30) > 0x40 && r.light(2, 30) > r.light(1, 30) && r.light(3, 30) > r.light(2, 30));
    CHECK_EQ(r.light(4, 30), 0xA0);
}

// the corner two such ends meet in: lit as the lighter of the two has it, once
TEST(ring_black_two_dim_ends_meet) {
    gnd::Ground g = dimEnd(0, 45, 8);
    const int32_t dim = g.cells[0].top;
    for (int x = 0; x < 45; ++x)
        for (int y = 0; y < 8; ++y) cell(g, x, y).top = dim;
    Ring r(g);
    CHECK_EQ(r.run().ends, size_t(45 * 8 * 2 - 64));
    CHECK(r.light(3, 30) == 0xA0 && r.light(30, 3) == 0xA0 && r.light(9, 3) == 0xA0);
    CHECK(r.light(3, 3) == 0xA0 && r.light(0, 0) == 0xA0);
}

// what lies under water stays as it is, and the makers' pits, their frames' colour too
TEST(ring_black_a_dim_end_under_water_stays) {
    std::vector<uint8_t> pits(size_t(kSide) * size_t(kSide), 0);
    pits[size_t(30) * size_t(kSide) + 3] = 1;
    Ring pit(dimEnd(15, 45, 8), pits);
    pit.run();
    CHECK(pit.light(3, 30) == 0x40 && pit.light(4, 30) == 0xA0);
    Ring r(dimEnd(15, 45, 8));
    r.water.assign(r.m.g.cells.size() * 4, std::nanf(""));
    const size_t cell = size_t(30 + r.piece.y0) * size_t(r.m.g.width) + size_t(3 + r.piece.x0);
    for (size_t k = 0; k < 4; ++k) r.water[cell * 4 + k] = -10.0f;
    r.run();
    CHECK_EQ(r.light(3, 30), 0x40);
    CHECK_EQ(r.light(4, 30), 0xA0);
}

// a map's cells told apart: no ground or its makers' filler's picture, their pits, lit ground, dark
TEST(ring_black_kinds_of_cells) {
    std::vector<uint8_t> pits;
    gnd::Ground g = chasm(pits);
    pits[0] = 0;
    cell(g, 40, 0).top = -1;
    cell(g, 41, 0).top = surface(g, 0, 0xFF402010u);
    cell(g, 42, 0).top = surface(g, 0, 0xFFC00000u);
    pits[size_t(50)] = 1;
    const std::vector<uint8_t> kinds = ringblack::kindsOf(g, pits);
    CHECK_EQ(kinds.size(), g.cells.size());
    CHECK_EQ(int(kinds[0]), int(ringblack::kNothing));
    CHECK_EQ(int(kinds[1]), int(ringblack::kPit));
    CHECK_EQ(int(kinds[30]), int(ringblack::kLit));
    CHECK_EQ(int(kinds[40]), int(ringblack::kNothing));
    CHECK_EQ(int(kinds[41]), int(ringblack::kGround));
    CHECK_EQ(int(kinds[50]), int(ringblack::kPit));
    CHECK_EQ(int(kinds[42]), int(ringblack::kLit));  // red alone, as bright
}
