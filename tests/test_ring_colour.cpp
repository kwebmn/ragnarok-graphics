// 3.0.27-beta.47 (core/ring_colour): the near ring's ground in the light the game would give it, one map with ours
// (TestHD 22.12: hard-edged bands of light along the grid on the neighbours' slopes by gef_fild01's and gef_fild10's
// seams - each cell lit flat by itself; and their makers' own colours of the cells, a quarter of all, not drawn at all)
#include <algorithm>
#include <cmath>
#include <vector>

#include "core/gnd.hpp"
#include "core/ground_colours.hpp"
#include "core/land_light.hpp"
#include "core/near_ring.hpp"
#include "core/outskirts.hpp"
#include "core/own_ground.hpp"
#include "core/ring_colour.hpp"
#include "core/terrain.hpp"
#include "several_threads.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// a w x h ground, each cell a surface of its own (white) of one picture, its corners by their place
template <class Height>
gnd::Ground groundBy(int w, int h, const Height& height) {
    gnd::Ground g;
    g.width = w, g.height = h, g.zoom = 10.0f;
    g.textures = {"grass.bmp"};
    g.lightmaps.resize(1);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            gnd::Surface s;
            s.texture = 0;
            gnd::Cell c;
            c.top = int32_t(g.surfaces.size());
            for (int k = 0; k < 4; ++k) c.h[k] = height(x + (k & 1), y + (k >> 1));
            g.surfaces.push_back(s);
            g.cells.push_back(c);
        }
    return g;
}

uint32_t& tintOf(gnd::Ground& g, int x, int y) {
    return g.surfaces[size_t(g.cells[size_t(y) * size_t(g.width) + size_t(x)].top)].color;
}

terrain::Sun sunHalf() {  // its light down and to the east: a slope rising to the east the brighter
    const float diffuse[3] = {0.6f, 0.6f, 0.5f}, ambient[3] = {0.2f, 0.2f, 0.3f};
    terrain::Sun s;
    s.way[0] = 0.6f, s.way[1] = 0.8f, s.way[2] = 0.0f;
    std::copy(diffuse, diffuse + 3, s.diffuse);
    std::copy(ambient, ambient + 3, s.ambient);
    return s;
}

groundcolours::Corners cornersOf(const gnd::Ground& g) {
    return groundcolours::cornersOf(g, sunHalf(), outskirts::fillerCellsOf(g, outskirts::Options{}), std::nanf(""));
}

const float kAcrossX[3] = {-1.0f, 0.0f, 0.0f};  // a wall whose higher side lies west
const float kFlat[3] = {0.0f, 1.0f, 0.0f};

}  // namespace

// a slope of theirs: every corner smooth over the cells at it, as the game lights it on its own map (before: each
// cell by itself); past its last column and row, where the game has black, the cell's own colour
TEST(ring_colour_a_neighbours_slope_as_the_game_lights_it) {
    const gnd::Ground ours = groundBy(8, 8, [](int, int) { return 0.0f; });
    const gnd::Ground east = groundBy(8, 8, [](int x, int y) {
        return -(x > 3 ? 6.0f * float(x - 3) : 0.0f) - (y > 4 ? 4.0f * float(y - 4) : 0.0f);
    });
    const nearring::Merged m = nearring::merge(ours, {{&east, 16.0f, 0.0f, 0.0f}});
    const gnd::Ground ring = nearring::ringOnly(m);
    const groundcolours::Corners own = cornersOf(ours), theirs = cornersOf(east);
    const ringcolour::Ring colours(m, ring, &own, sunHalf(), {});
    const int x0 = m.ox + 8, y0 = m.oy;
    uint32_t least = 0xFFu, most = 0;
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            for (int k = 0; k < 4; ++k) {
                const int gx = x + (k & 1), gy = y + (k >> 1);
                if (gx == 0) continue;  // by ours (the next test)
                const uint32_t c = colours.of(x0 + x, y0 + y, terrain::Face::Top, k);
                CHECK_EQ(c, theirs.land[size_t(gy) * 9 + size_t(gx)]);
                least = std::min(least, c & 0xFFu), most = std::max(most, c & 0xFFu);
            }
    CHECK(most > least + 10);  // a slope to tell
}

// by our edge: at the same height ours exactly - no step of light over the seam, whatever lies on either side; at
// another (a step there) its own light, the makers' colour eased to ours all the same
TEST(ring_colour_ours_at_the_seam) {
    gnd::Ground ours = groundBy(8, 8, [](int x, int) { return x > 6 ? -5.0f * float(x - 6) : 0.0f; });  // -10 there
    tintOf(ours, 7, 3) = 0xFF806040u;
    const groundcolours::Corners own = cornersOf(ours);
    for (const float at : {-10.0f, -20.0f}) {
        gnd::Ground east = groundBy(8, 8, [at](int, int) { return at; });
        tintOf(east, 0, 5) = 0xFF404040u;
        const nearring::Merged m = nearring::merge(ours, {{&east, 16.0f, 0.0f, 0.0f}});
        const gnd::Ground ring = nearring::ringOnly(m);
        const ringcolour::Ring colours(m, ring, &own, sunHalf(), {});
        for (int y = 0; y < 8; ++y)
            for (const int k : {0, 2}) {
                const uint32_t c = colours.of(m.ox + 8, m.oy + y, terrain::Face::Top, k);
                const int gy = y + (k >> 1);
                if (at == -10.0f) CHECK_EQ(c, own.land[size_t(gy) * 9 + 8]);
                else CHECK_EQ(c, terrain::lit(gy == 3 ? 0xFF806040u : 0xFFFFFFFFu, sunHalf(), kFlat));
            }
    }
}

// the makers' own colours: a corner's by the cell it is the first of; past the last row and column the cell's own (the
// game: black)
TEST(ring_colour_the_makers_own_colours) {
    const gnd::Ground ours = groundBy(8, 24, [](int, int) { return 0.0f; });
    gnd::Ground east = groundBy(24, 24, [](int, int) { return 0.0f; });
    tintOf(east, 12, 11) = 0xFF806040u;
    tintOf(east, 23, 11) = 0xFF404040u;
    const nearring::Merged m = nearring::merge(ours, {{&east, 32.0f, 0.0f, 0.0f}});
    const gnd::Ground ring = nearring::ringOnly(m);
    const groundcolours::Corners own = cornersOf(ours);
    const ringcolour::Ring colours(m, ring, &own, sunHalf(), {});
    const int x0 = m.ox + 8, y0 = m.oy;
    const auto top = [&](int x, int y, int k) { return colours.of(x0 + x, y0 + y, terrain::Face::Top, k); };
    const auto flat = [](uint32_t tint) { return terrain::lit(tint, sunHalf(), kFlat); };
    CHECK_EQ(top(12, 11, 0), flat(0xFF806040u));  // the cell's own first corner, and from the three round it
    CHECK_EQ(top(11, 11, 1), flat(0xFF806040u));
    CHECK_EQ(top(12, 10, 2), flat(0xFF806040u));
    CHECK_EQ(top(11, 10, 3), flat(0xFF806040u));
    CHECK_EQ(top(12, 11, 1), flat(0xFFFFFFFFu));  // its others the next cells'
    CHECK_EQ(top(23, 11, 1), flat(0xFF404040u));  // nothing past the last column: its own
    CHECK_EQ(colours.tint(x0 + 12, y0 + 11, 0), 0xFF806040u);
    CHECK_EQ(colours.tint(x0 + 23, y0 + 11, 1), 0xFF404040u);
}

namespace {

int greyOf(uint32_t c) { return int(c & 0xFFu); }

}  // namespace

// 3.0.27-beta.47 (the census of the 74 rings: neighbouring cells' own colours over 0.2 apart 21.7 % of them along the
// seams, 6.4 % inside the maps; gef_fild11's dark patches by gef_fild10 cut off in a straight line): along our edge a
// neighbour's go over to ours within kTintReach cells - whole at the seam, its own past them, never past ours
TEST(ring_colour_the_makers_colours_eased_to_ours) {
    const gnd::Ground ours = groundBy(8, 24, [](int, int) { return 0.0f; });  // white
    gnd::Ground east = groundBy(24, 24, [](int, int) { return 0.0f; });
    for (int y = 0; y < 24; ++y)
        for (int x = 0; x < 24; ++x) tintOf(east, x, y) = 0xFF808080u;
    tintOf(east, 2, 12) = 0xFF404040u;  // a dark one by the seam
    const nearring::Merged m = nearring::merge(ours, {{&east, 32.0f, 0.0f, 0.0f}});
    const std::vector<uint32_t> tints = ringcolour::tintsOf(m);
    CHECK(tints.size() == m.g.cells.size());
    if (tints.size() != m.g.cells.size()) return;
    const auto at = [&](int x, int y) {  // of the neighbour's cells
        return greyOf(tints[size_t(m.oy + y) * size_t(m.g.width) + size_t(m.ox + 8 + x)]);
    };
    CHECK_EQ(at(-1, 5), 255);  // ours as they are
    CHECK_EQ(at(0, 5), 255);   // the seam's
    int before = 255;
    for (int x = 1; x < 24; ++x) {
        CHECK(at(x, 5) <= before && before - at(x, 5) <= 28);
        before = at(x, 5);
        if (x >= ringcolour::kTintReach) CHECK_EQ(at(x, 5), 128);
    }
    CHECK(at(2, 12) > 0x40 && at(2, 12) < at(2, 5));  // lighter by the seam, still darker than those round it
    // ours darker than theirs: theirs darkened, none past ours
    gnd::Ground dark = ours;
    for (int y = 0; y < 24; ++y) tintOf(dark, 7, y) = 0xFF606060u;
    const nearring::Merged d = nearring::merge(dark, {{&east, 32.0f, 0.0f, 0.0f}});
    const std::vector<uint32_t> eased = ringcolour::tintsOf(d);
    for (int x = 0; x < 24; ++x)
        for (int y = 0; y < 24; ++y) {
            const int g = greyOf(eased[size_t(d.oy + y) * size_t(d.g.width) + size_t(d.ox + 8 + x)]);
            const int was = x == 2 && y == 12 ? 0x40 : 0x80;
            CHECK(g >= std::min(was, 0x60) && g <= std::max(was, 0x60));
        }
}

// gef_fild10's last row (22.12): our own cells the ring draws (Merged::healed) between our ground and a neighbour's -
// no step at either side of them, whatever colour they were given: the neighbour's, eased to ours from our edge on
TEST(ring_colour_the_makers_colours_eased_over_our_healed_edge) {
    const gnd::Ground ours = groundBy(8, 24, [](int, int) { return 0.0f; });  // white
    gnd::Ground east = groundBy(24, 24, [](int, int) { return 0.0f; });
    for (int y = 0; y < 24; ++y)
        for (int x = 0; x < 24; ++x) tintOf(east, x, y) = 0xFF808080u;
    for (const int band : {1, 3}) {
        nearring::Merged m = nearring::merge(ours, {{&east, 32.0f, 0.0f, 0.0f}});
        m.healed.assign(m.g.cells.size(), 0);
        for (int y = 0; y < 24; ++y)
            for (int x = 8 - band; x < 8; ++x) {
                const size_t i = size_t(m.oy + y) * size_t(m.g.width) + size_t(m.ox + x);
                m.healed[i] = 1, m.theirs[i] = 1;
                m.g.surfaces[size_t(m.g.cells[i].top)].color = y & 1 ? 0xFF202020u : 0xFFFFFFFFu;  // in stripes
            }
        const std::vector<uint32_t> tints = ringcolour::tintsOf(m);
        const auto at = [&](int x, int y) {
            return greyOf(tints[size_t(m.oy + y) * size_t(m.g.width) + size_t(m.ox + x)]);
        };
        for (const int y : {8, 9}) {
            CHECK_EQ(at(8 - band, y), 255);  // by our edge ours'
            for (int x = 8 - band; x < 24; ++x) CHECK(at(x, y) <= at(x - 1, y) && at(x - 1, y) - at(x, y) <= 28);
            CHECK_EQ(at(8 - band + ringcolour::kTintReach, y), 128);
        }
    }
}

// hu_fild01's west (22.12): our cells of the makers' filler (black, the land past us drawn over them) are no colour to
// go over to - the neighbours' stay theirs, no corner black
TEST(ring_colour_the_makers_colours_not_eased_to_our_filler) {
    gnd::Ground ours = groundBy(8, 24, [](int, int) { return 0.0f; });
    gnd::Ground east = groundBy(24, 24, [](int, int) { return 0.0f; });
    for (int y = 0; y < 24; ++y)
        for (int x = 0; x < 24; ++x) tintOf(east, x, y) = 0xFF808080u;
    std::vector<uint8_t> filler(8 * 24, 0);
    for (int y = 0; y < 24; ++y)
        for (int x = 6; x < 8; ++x) filler[size_t(y) * 8 + size_t(x)] = 1, tintOf(ours, x, y) = 0xFF000000u;
    const nearring::Merged m = nearring::merge(ours, {{&east, 32.0f, 0.0f, 0.0f}});
    const std::vector<uint32_t> tints = ringcolour::tintsOf(m, &filler);
    for (int y = 0; y < 24; ++y)
        for (int x = -2; x < 24; ++x) {
            const size_t i = size_t(m.oy + y) * size_t(m.g.width) + size_t(m.ox + 8 + x);
            CHECK_EQ(tints[i], x < 0 ? 0u : 0xFF808080u);
        }
    const gnd::Ground ring = nearring::ringOnly(m);
    const groundcolours::Corners own = groundcolours::cornersOf(ours, sunHalf(), filler, std::nanf(""));
    const ringcolour::Ring colours(m, ring, &own, sunHalf(), {}, &filler);
    CHECK_EQ(colours.of(m.ox + 8, m.oy + 5, terrain::Face::Top, 0), terrain::lit(0xFF808080u, sunHalf(), kFlat));
}

// two neighbours along their seam each to the middle of the two; the healed and filled cells (Merged::lent: their
// surface another cell's) between those round them, whatever they were lent
TEST(ring_colour_the_makers_colours_eased_between) {
    const gnd::Ground ours = groundBy(24, 8, [](int, int) { return 0.0f; });
    gnd::Ground west = groundBy(24, 24, [](int, int) { return 0.0f; }), east = west;
    for (int y = 0; y < 24; ++y)
        for (int x = 0; x < 24; ++x) tintOf(east, x, y) = 0xFF808080u;
    nearring::Merged m = nearring::merge(ours, {{&west, 0.0f, 32.0f, 0.0f}, {&east, 48.0f, 32.0f, 0.0f}});
    const auto at = [&m](const std::vector<uint32_t>& t, int x, int y) {
        return greyOf(t[size_t(m.oy + 8 + y) * size_t(m.g.width) + size_t(m.ox + x)]);
    };
    const std::vector<uint32_t> tints = ringcolour::tintsOf(m);
    CHECK(tints.size() == m.g.cells.size());
    if (tints.size() != m.g.cells.size()) return;
    const int y = 16;  // far off ours
    CHECK(std::abs(at(tints, 23, y) - 192) <= 1 && std::abs(at(tints, 24, y) - 192) <= 1);
    for (int x = 1; x < 48; ++x) CHECK(at(tints, x, y) <= at(tints, x - 1, y));
    CHECK_EQ(at(tints, 23 - ringcolour::kTintReach, y), 255);
    CHECK_EQ(at(tints, 24 + ringcolour::kTintReach, y), 128);
    // a gap between them filled with one cell's surface: from the one's colour over to the other's
    m.lent.assign(m.g.cells.size(), 0);
    for (int gy = 0; gy < 24; ++gy)
        for (int x = 20; x < 28; ++x) {
            const size_t i = size_t(m.oy + 8 + gy) * size_t(m.g.width) + size_t(m.ox + x);
            m.lent[i] = 1, m.owner[i] = -2;
            m.g.surfaces[size_t(m.g.cells[i].top)].color = gy & 1 ? 0xFF202020u : 0xFFFFFFFFu;  // in stripes
        }
    const std::vector<uint32_t> filled = ringcolour::tintsOf(m);
    for (int x = 20; x < 28; ++x) {
        CHECK(at(filled, x, y) <= at(filled, x - 1, y) && at(filled, x, y) >= 128);
        CHECK(std::abs(at(filled, x, y) - at(filled, x, y + 1)) <= 1);
    }
    CHECK(at(filled, 20, y) > 215 && at(filled, 27, y) < 165);
}

// their walls: the light across them, each corner in the colour of the top at it (terrain::wallLight) - by our edge
// and past their last cells, where the game has black, the nearest one's
TEST(ring_colour_walls_never_black) {
    const gnd::Ground ours = groundBy(8, 8, [](int, int) { return 0.0f; });
    gnd::Ground east = groundBy(16, 8, [](int, int) { return 0.0f; });
    for (int y = 0; y < 8; ++y)
        for (int x = 12; x < 16; ++x)
            for (float& h : east.cells[size_t(y) * 16 + size_t(x)].h) h = 30.0f;  // a step down inside it
    tintOf(east, 12, 5) = 0xFF806040u;
    nearring::Merged m = nearring::merge(ours, {{&east, 24.0f, 0.0f, 0.0f}});
    for (int y = 0; y < 8; ++y)  // and one along our edge
        for (float& h : m.g.cells[size_t(m.oy + y) * size_t(m.g.width) + size_t(m.ox + 7)].h) h = -20.0f;
    gnd::Ground ring = nearring::ringOnly(m);
    CHECK(nearring::closeSteps(ring, nearring::kStepLeast) >= 16);
    const groundcolours::Corners own = cornersOf(ours);
    const ringcolour::Ring colours(m, ring, &own, sunHalf(), {});
    const uint32_t white = terrain::lit(0xFFFFFFFFu, sunHalf(), kAcrossX);
    for (int y = 0; y < 8; ++y)
        for (int k = 0; k < 4; ++k) {
            const uint32_t inside = colours.of(m.ox + 8 + 11, m.oy + y, terrain::Face::Right, k);
            const int gy = y + 1 - (k & 1);
            CHECK_EQ(inside, gy == 5 ? terrain::lit(0xFF806040u, sunHalf(), kAcrossX) : white);
            CHECK_EQ(colours.of(m.ox + 7, m.oy + y, terrain::Face::Right, k), white);
        }
}

// 3.0.24-beta.91 (the desktop check 29.11, alberta: alb2trea's sea a light cyan field with a straight seam to alberta's
// dark one - its bed 65 under its water, its own light lightmaps): a sea's map's bed in the ring darker the deeper it
// lies under its water, as the outskirts' bed (outskirts::bedShade), its walls too, each corner by its own height; a
// land's map's (a river) as it is
TEST(ring_colour_a_sea_maps_bed_dark) {
    const gnd::Ground ours = groundBy(8, 8, [](int, int) { return 60.0f; });
    gnd::Ground east = groundBy(8, 8, [](int, int) { return 60.0f; });  // 60 under the water at 0 (up is -y)
    for (int y = 0; y < 8; ++y)
        for (int x = 4; x < 8; ++x)
            for (float& h : east.cells[size_t(y) * 8 + size_t(x)].h) h = 5.0f;  // a shoal
    const nearring::Merged m = nearring::merge(ours, {{&east, 16.0f, 0.0f, 0.0f}});
    gnd::Ground ring = nearring::ringOnly(m);
    nearring::closeSteps(ring, nearring::kStepLeast);
    const groundcolours::Corners own = cornersOf(ours);
    const int x0 = m.ox + 8;
    const auto seaAt = [x0](int x, int) { return x >= x0 ? 0.0f : std::nanf(""); };
    const ringcolour::Ring sea(m, ring, &own, sunHalf(), seaAt), dry(m, ring, &own, sunHalf(), {});
    const auto shade = [](uint32_t c, float by) { return int(float(c & 0xFFu) * by + 0.5f); };
    using terrain::Face;
    const uint32_t bed = dry.of(x0 + 1, m.oy + 2, Face::Top, 0), wall = dry.of(x0 + 3, m.oy + 2, Face::Right, 0);
    CHECK_EQ(int(sea.of(x0 + 1, m.oy + 2, Face::Top, 0) & 0xFFu), shade(bed, outskirts::bedShade(60.0f)));
    CHECK_EQ(int(sea.of(x0 + 5, m.oy + 2, Face::Top, 0) & 0xFFu), shade(bed, outskirts::bedShade(5.0f)));
    CHECK_EQ(int(sea.of(x0 + 3, m.oy + 2, Face::Right, 0) & 0xFFu), shade(wall, outskirts::bedShade(60.0f)));
    CHECK_EQ(int(sea.of(x0 + 3, m.oy + 2, Face::Right, 2) & 0xFFu), shade(wall, outskirts::bedShade(5.0f)));
    CHECK_EQ(sea.of(x0, m.oy + 2, Face::Top, 0), own.land[2 * 9 + 8]);  // by our edge ours
}

// where the ring ends the land past it begins in its colour (outskirts::Options::ringColour): the ring's corners by
// cells it doesn't cover, by their place on our grid and their height - the nearest one within a cell's size of it
TEST(ring_colour_told_to_the_land_past_it) {
    const gnd::Ground ours = groundBy(8, 8, [](int, int) { return 0.0f; });
    gnd::Ground east = groundBy(16, 8, [](int x, int) { return x > 14 ? -5.0f * float(x - 14) : 0.0f; });
    tintOf(east, 15, 3) = 0xFF806040u;
    const nearring::Merged m = nearring::merge(ours, {{&east, 24.0f, 0.0f, 0.0f}});
    const gnd::Ground ring = nearring::ringOnly(m);
    const groundcolours::Corners own = cornersOf(ours);
    const ringcolour::Ring colours(m, ring, &own, sunHalf(), {});
    const ringcolour::Rim rim(m, ring, colours);
    outskirts::RingCorner at;
    CHECK(rim.at(24, 4, -10.0f, at));  // the east one's last column: its corner 1 of row 4's cell (white)
    CHECK_EQ(at.colour, colours.of(m.ox + 23, m.oy + 4, terrain::Face::Top, 1));
    CHECK_EQ(at.tint, 0xFFFFFFFFu);
    CHECK(rim.at(24, 3, -4.0f, at));  // near enough
    CHECK_EQ(at.tint, 0xFF806040u);
    CHECK_EQ(at.colour, colours.of(m.ox + 23, m.oy + 3, terrain::Face::Top, 1));
    CHECK(!rim.at(24, 3, 5.0f, at));   // 15 off it
    CHECK(rim.at(12, 0, 0.0f, at));    // its south edge
    CHECK(!rim.at(12, 4, 0.0f, at));   // inside it: covered all round
    CHECK(!rim.at(0, 4, 0.0f, at));    // ours
    CHECK(!rim.at(60, 4, 0.0f, at));   // none there
    CHECK(rim.at(8, 0, 0.0f, at));     // where ours, the ring and the land meet: ours there
    CHECK_EQ(at.colour, own.land[8]);
    CHECK(at.normal[0] == 0.0f && at.normal[1] == -1.0f && at.normal[2] == 0.0f);  // none told: flat
}

namespace {

// our map 64 wide: its land white, 4 cells painted black by the makers' filler from column 16 on, the ring's lids over
// the filler's first 24 columns; a neighbour west of it, by none of them
struct Lids {
    gnd::Ground ours, west;
    std::vector<uint8_t> filler, healed;
    nearring::Merged m;
    explicit Lids(float under = 0.0f)
        : ours(groundBy(64, 16, [under](int x, int) { return x < 16 ? 0.0f : under; })),
          west(groundBy(16, 16, [](int, int) { return 0.0f; })), filler(64 * 16, 0), healed(64 * 16, 0) {
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 64; ++x) {
                const size_t at = size_t(y) * 64 + size_t(x);
                if (x >= 16) filler[at] = 1, healed[at] = x < 40 ? 1 : 0;
                else tintOf(ours, x, y) = x < 12 ? 0xFFBFBFBFu : 0xFF000000u;
            }
        m = nearring::merge(ours, {{&west, -80.0f, 0.0f, 0.0f}}, &healed);
    }
    int grey(const std::vector<uint32_t>& tints, int x, int y) const {
        return greyOf(tints[size_t(m.oy + y) * size_t(m.g.width) + size_t(m.ox + x)]);
    }
};

}  // namespace

// 3.0.27-beta.48 (nif_fild02, ra_fild07 and ra_fild10 on .47: a light patch with a hard edge in the makers' black
// pits): past the lids' reach the land lies on our own filler - it begins there in the lids' colour too
TEST(ring_colour_told_to_the_land_over_our_filler) {
    const Lids by;
    const gnd::Ground ring = nearring::ringOnly(by.m);
    const groundcolours::Corners own = groundcolours::cornersOf(by.ours, sunHalf(), by.filler, std::nanf(""));
    const ringcolour::Ring colours(by.m, ring, &own, sunHalf(), {}, &by.filler);
    const ringcolour::Rim rim(by.m, ring, colours, nullptr, &by.filler);
    outskirts::RingCorner at;
    CHECK(rim.at(40, 8, 0.0f, at));  // the last lid's corner by the filler left open
    CHECK_EQ(at.colour, colours.of(by.m.ox + 39, by.m.oy + 8, terrain::Face::Top, 1));
    CHECK(!rim.at(30, 8, 0.0f, at));  // between two lids
    CHECK(!rim.at(16, 8, 0.0f, at));  // by our ground: no land there
    CHECK(!ringcolour::Rim(by.m, ring, colours).at(40, 8, 0.0f, at));  // no filler told: a top is ground
}

// ra_fild07's west and ra_fild10's north (22.12): the ground painted black by a pit - the lids over the pit black 24
// cells on, a band no land has. By no neighbour's colour a lid goes over to the land's mean within kTintReach cells of
// our ground, as the land past it does
TEST(ring_colour_the_lids_of_our_dark_edge_fade_to_the_land) {
    const Lids by;
    const groundcolours::Corners own = groundcolours::cornersOf(by.ours, sunHalf(), by.filler, std::nanf(""));
    CHECK_EQ(greyOf(own.mean), 191);  // the four black columns none of it (3.0.27-beta.49)
    const std::vector<uint32_t> tints = ringcolour::tintsOf(by.m, &by.filler, &own);
    CHECK(tints.size() == by.m.g.cells.size());
    if (tints.size() != by.m.g.cells.size()) return;
    CHECK_EQ(by.grey(tints, 15, 8), 0);
    CHECK(by.grey(tints, 16, 8) <= 16);  // no step by our edge
    for (int x = 17; x < 40; ++x) {
        const int step = by.grey(tints, x, 8) - by.grey(tints, x - 1, 8);
        CHECK(step >= 0 && step <= 48);
        if (x >= 16 + ringcolour::kTintReach) CHECK_EQ(by.grey(tints, x, 8), 191);
    }
    // under our water the mean of the ground under it, here the map's one for both
    gnd::Ground wet = by.ours;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 4; ++x) {
            tintOf(wet, x, y) = 0xFF404040u;
            for (float& h : wet.cells[size_t(y) * 64 + size_t(x)].h) h = 30.0f;
        }
    for (const float level : {-10.0f, 10.0f}) {  // up is -y: the lids at 0 under the one, over the other
        const groundcolours::Corners c = groundcolours::cornersOf(wet, sunHalf(), by.filler, level);
        const nearring::Merged m = nearring::merge(wet, {{&by.west, -80.0f, 0.0f, 0.0f}}, &by.healed);
        const std::vector<uint32_t> t = ringcolour::tintsOf(m, &by.filler, &c);
        const uint32_t mean = level < 0.0f ? c.meanUnder : c.mean;
        CHECK_EQ(greyOf(t[size_t(m.oy + 8) * size_t(m.g.width) + size_t(m.ox + 30)]), greyOf(mean));
    }
}

// 3.0.27-beta.62 (F150): the land past them lies in the colour of the ground nearest to it (core/land_light) - the
// lids go over to that, not to the whole map's mean; under our water to the mean of the ground under it as before
TEST(ring_colour_the_lids_far_off_as_the_land_past_them) {
    const Lids by, wet(10.0f);
    gnd::Ground beside = groundBy(64, 16, [](int, int) { return 0.0f; });
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 64; ++x) tintOf(beside, x, y) = 0xFF608040u;
    const landlight::Field land = landlight::fieldOf(beside, {}, std::nanf(""), 64);
    for (const Lids* lids : {&by, &wet}) {
        const groundcolours::Corners own = groundcolours::cornersOf(lids->ours, sunHalf(), lids->filler, 5.0f);
        const std::vector<uint32_t> tints = ringcolour::tintsOf(lids->m, &lids->filler, &own, &land);
        const auto at = [&](int x) {
            return tints[size_t(lids->m.oy + 8) * size_t(lids->m.g.width) + size_t(lids->m.ox + x)];
        };
        CHECK(greyOf(at(16)) <= 16);  // no step by our edge
        CHECK_EQ(at(30), lids == &by ? 0xFF608040u : own.meanUnder);
        const gnd::Ground ring = nearring::ringOnly(lids->m);
        const ringcolour::Ring colours(lids->m, ring, &own, sunHalf(), {}, &lids->filler, &land);
        CHECK_EQ(colours.tint(lids->m.ox + 30, lids->m.oy + 8, 0), at(30));
    }
}

// ... each in the land's colour at its own place
TEST(ring_colour_the_lids_far_off_by_their_places) {
    const Lids by;
    gnd::Ground beside = groundBy(64, 16, [](int, int) { return 0.0f; });
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 64; ++x) tintOf(beside, x, y) = x < 32 ? 0xFF808080u : 0xFF505050u;
    const landlight::Field land = landlight::fieldOf(beside, {}, std::nanf(""), 64);
    const groundcolours::Corners own = groundcolours::cornersOf(by.ours, sunHalf(), by.filler, std::nanf(""));
    const std::vector<uint32_t> tints = ringcolour::tintsOf(by.m, &by.filler, &own, &land);
    for (int x = 26; x < 40; ++x) {
        const float wanted = land.at(float(x) + 0.5f, 8.5f).tint[1] * 255.0f;
        CHECK(std::fabs(float(by.grey(tints, x, 8)) - wanted) <= 1.0f);
    }
    CHECK(by.grey(tints, 26, 8) > 120 && by.grey(tints, 39, 8) < 88);
}

// ra_fild07's west after that (22.12): a band of lids 100 cells long black all along by one black cell of a neighbour's
// at its end. A neighbour's colours beside the lids go over to what its land has (its cells' mean but the dark ones)
// within kTintReach cells of it, and that to our land's mean by 24
TEST(ring_colour_the_lids_by_a_neighbours_dark_edge) {
    Lids by;
    for (int y = 0; y < 16; ++y)
        for (int x = 40; x < 64; ++x) by.healed[size_t(y) * 64 + size_t(x)] = 1;  // the lids up to the east edge
    gnd::Ground east = groundBy(16, 16, [](int, int) { return 0.0f; });
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) tintOf(east, x, y) = x < 3 ? 0xFF000000u : 0xFF808080u;
    by.m = nearring::merge(by.ours, {{&east, 80.0f, 0.0f, 0.0f}}, &by.healed);
    const groundcolours::Corners own = groundcolours::cornersOf(by.ours, sunHalf(), by.filler, std::nanf(""));
    const std::vector<uint32_t> tints = ringcolour::tintsOf(by.m, &by.filler, &own);
    CHECK(tints.size() == by.m.g.cells.size());
    if (tints.size() != by.m.g.cells.size()) return;
    const auto at = [&](int x) { return by.grey(tints, x, 8); };
    CHECK_EQ(at(64), 0);    // the neighbour's own
    CHECK(at(63) <= 12);    // no step by it
    CHECK_EQ(at(56), 128);  // eight off it: its land's
    CHECK_EQ(at(40), 191);  // 24 off: ours
    CHECK_EQ(at(24), 191);
    for (int x = 57; x < 64; ++x) CHECK(at(x) <= at(x - 1) && at(x - 1) - at(x) <= 28);
    for (int x = 41; x <= 56; ++x) CHECK(at(x) <= at(x - 1) && at(x - 1) - at(x) <= 8);
    CHECK(at(16) <= 16);
    for (int x = 17; x <= 24; ++x) CHECK(at(x) >= at(x - 1) && at(x) - at(x - 1) <= 48);
}

// 3.0.27-beta.48 (the makers' own chasms, black in the game, going on to the map's edge - hu_fild01, ra_fild10,
// yuno_fild04, nif_fild02): their picture black whatever their cells' colour - a neighbour's ground by ours goes over
// to black as by any dark ground, the land past a neighbour's begins in black; to its land's usual colour, to the lids
// beside it, a chasm gives nothing
TEST(ring_colour_by_a_chasm) {
    const auto put = [](gnd::Ground& g, int x0, int x1) {  // the makers' black on those columns, their tint white
        g.textures.push_back("BLACK.BMP");
        for (int y = 0; y < g.height; ++y)
            for (int x = x0; x <= x1; ++x)
                g.surfaces[size_t(g.cells[size_t(y) * size_t(g.width) + size_t(x)].top)].texture =
                    int16_t(g.textures.size() - 1);
    };
    gnd::Ground ours = groundBy(24, 16, [](int, int) { return 0.0f; });
    put(ours, 8, 23);
    gnd::Ground east = groundBy(64, 16, [](int, int) { return 0.0f; });
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 32; ++x) tintOf(east, x, y) = 0xFF646464u;
    put(east, 32, 63);
    nearring::Merged m = nearring::merge(ours, {{&east, 88.0f, 0.0f, 0.0f}});
    CHECK(m.rects[0].x0 == m.ox + 24);
    for (int y = 0; y < 16; ++y)  // its lids between its ground and its chasm
        for (int x = 16; x < 32; ++x) m.lent[size_t(m.oy + y) * size_t(m.g.width) + size_t(m.ox + 24 + x)] = 1;
    const groundcolours::Corners own =
        groundcolours::cornersOf(ours, sunHalf(), std::vector<uint8_t>(24 * 16, 0), std::nanf(""));
    const std::vector<uint32_t> tints = ringcolour::tintsOf(m, nullptr, &own);
    const auto grey = [&](int x) {
        return greyOf(tints[size_t(m.oy + 8) * size_t(m.g.width) + size_t(m.ox + x)]);
    };
    CHECK(grey(24) <= 8);  // its first column, by our chasm
    for (int x = 25; x < 24 + ringcolour::kTintReach; ++x) CHECK(grey(x) >= grey(x - 1) && grey(x) - grey(x - 1) <= 24);
    CHECK_EQ(grey(24 + ringcolour::kTintReach), 100);
    CHECK(std::abs(grey(24 + 20) - 100) <= 1 && std::abs(grey(24 + 31) - 100) <= 1);  // its lids: its land's colour
    CHECK_EQ(grey(24 + 40), 255);  // the chasm's own cells as the file has them: the game's rule for their corners

    const gnd::Ground ring = nearring::ringOnly(m);
    const ringcolour::Ring colours(m, ring, &own, sunHalf(), {});
    const ringcolour::Rim rim(m, ring, colours);
    outskirts::RingCorner at;
    CHECK(rim.at(24 + 64, 8, 0.0f, at));
    CHECK_EQ(at.colour, 0xFF000000u);
    CHECK_EQ(at.tint, 0xFF000000u);
    CHECK(rim.at(24 + 8, 0, 0.0f, at) && greyOf(at.tint) == 100);  // the ground's edge as it was
}

// 3.0.27-beta.49 (the census once the chasms painted black went on to their maps' edges: 60 seams where one map has a
// chasm and the next its lit ground - ra_fild02 by ra_fild07, lhz_fild03 by lhz_fild02, a line cut straight in black;
// and a bright one beside it, the lit cells' corners along the seam white by the colour of the black picture's cells):
// a chasm has no colour to meet halfway with - the other neighbour's ground goes over to its black whole, black along
// the seam
TEST(ring_colour_between_two_by_a_chasm) {
    const gnd::Ground ours = groundBy(24, 8, [](int, int) { return 0.0f; });
    gnd::Ground south = groundBy(24, 24, [](int, int) { return 0.0f; }), north = south;
    north.textures.push_back("BACKSIDE.BMP");
    for (int y = 0; y < 24; ++y)
        for (int x = 8; x < 24; ++x) north.surfaces[size_t(north.cells[size_t(y * 24 + x)].top)].texture = 1;  // white
    const nearring::Merged m = nearring::merge(ours, {{&south, 0.0f, 32.0f, 0.0f}, {&north, 0.0f, 80.0f, 0.0f}});
    const int y0 = m.oy + 8, seam = y0 + 24, x = m.ox + 16;
    CHECK(m.rects[1].y0 == seam);
    const std::vector<uint32_t> tints = ringcolour::tintsOf(m);
    const auto grey = [&](int cx, int y) { return greyOf(tints[size_t(y) * size_t(m.g.width) + size_t(cx)]); };
    CHECK(grey(x, seam - 1) <= 8);
    for (int d = 2; d <= ringcolour::kTintReach; ++d) CHECK(grey(x, seam - d) >= grey(x, seam - d + 1));
    CHECK_EQ(grey(x, seam - 1 - ringcolour::kTintReach), 255);
    CHECK_EQ(grey(m.ox + 0, seam - 1), 255);  // by its lit columns nothing changes, but beside the chasm's
    const gnd::Ground ring = nearring::ringOnly(m);
    const ringcolour::Ring colours(m, ring, nullptr, sunHalf(), {});
    for (int k = 2; k < 4; ++k) CHECK_EQ(greyOf(colours.tint(x, seam - 1, k)), 0);  // its corners along the seam
    CHECK_EQ(greyOf(colours.tint(x, seam + 8, 0)), 255);                             // within the chasm the game's rule
    CHECK_EQ(greyOf(colours.tint(m.ox + 8, seam + 8, 0)), 255);                      // beside its own ground too
    // its lids by the seam (healed, another cell's surface) the same; those by its own chasm's side never
    nearring::Merged lids = m;
    for (int y = seam - 5; y < seam; ++y)
        for (int cx = m.ox; cx < m.ox + 24; ++cx) lids.lent[size_t(y) * size_t(m.g.width) + size_t(cx)] = 1;
    for (int y = seam; y < seam + 24; ++y) lids.lent[size_t(y) * size_t(m.g.width) + size_t(m.ox + 7)] = 1;
    const std::vector<uint32_t> over = ringcolour::tintsOf(lids);
    const auto lid = [&](int cx, int y) { return greyOf(over[size_t(y) * size_t(m.g.width) + size_t(cx)]); };
    CHECK(lid(x, seam - 1) <= 8);
    for (int d = 2; d <= ringcolour::kTintReach; ++d) CHECK(lid(x, seam - d) >= lid(x, seam - d + 1));
    CHECK_EQ(lid(x, seam - 1 - ringcolour::kTintReach), 255);
    CHECK_EQ(lid(m.ox + 7, seam + 12), 255);
    // a filled gap's row between the two (ra_fild10's ring by ra_fild02 and ra_fild07): over it into its ground
    nearring::Merged gap = m;
    for (int cx = m.ox; cx < m.ox + 24; ++cx) {
        const size_t i = size_t(seam - 1) * size_t(m.g.width) + size_t(cx);
        gap.lent[i] = 1, gap.owner[i] = -2;
    }
    const std::vector<uint32_t> past = ringcolour::tintsOf(gap);
    const auto by = [&](int y) { return greyOf(past[size_t(y) * size_t(m.g.width) + size_t(x)]); };
    CHECK(by(seam - 1) <= 8 && by(seam - 2) <= 40 && by(seam - 5) > by(seam - 3) && by(seam - 5) < 200);
    // four cells of a chasm by a seam (ra_fild06's ring: a corner of ra_fild05's): not as far darkened as by a wide one
    nearring::Merged few = m;
    for (int y = seam; y < seam + 24; ++y)
        for (int cx = m.ox + 8; cx < m.ox + 24; ++cx)
            if (cx < x - 2 || cx > x + 1)  // its lit surface there
                few.g.cells[size_t(y) * size_t(m.g.width) + size_t(cx)].top =
                    m.g.cells[size_t(y) * size_t(m.g.width) + size_t(m.ox + 2)].top;
    const std::vector<uint32_t> little = ringcolour::tintsOf(few);
    const auto spot = [&](int y) { return greyOf(little[size_t(y) * size_t(m.g.width) + size_t(x)]); };
    CHECK(spot(seam - 1) <= 8);
    CHECK(spot(seam - 4) > grey(x, seam - 4) + 40);
    CHECK(spot(seam - 6) > grey(x, seam - 6) + 20);
}

// 3.0.27-beta.51 (the census of .50: yuno_fild04's north by yuno_fild05 from ein_fild01, a line cut in black again): a
// neighbour's chasm by a seam with its way out opened (outskirts::openWays: another surface than the file's, a lid by
// Merged::lent) is the chasm still - by the other neighbour's ground all as with its cells the file's, in the black
// picture and black by colour alone
TEST(ring_colour_between_two_by_a_way_out_opened) {
    const gnd::Ground ours = groundBy(24, 8, [](int, int) { return 0.0f; });
    const gnd::Ground south = groundBy(24, 24, [](int, int) { return 0.0f; });
    for (const bool picture : {true, false}) {
        gnd::Ground north = south;
        north.textures.push_back("BACKSIDE.BMP");
        for (int y = 0; y < 24; ++y)
            for (int x = 8; x < 24; ++x) {
                gnd::Surface& top = north.surfaces[size_t(north.cells[size_t(y * 24 + x)].top)];
                if (picture) top.texture = 1;  // its colour white
                else top.color = 0xFF000000u;
            }
        nearring::Merged m = nearring::merge(ours, {{&south, 0.0f, 32.0f, 0.0f}, {&north, 0.0f, 80.0f, 0.0f}});
        const int seam = m.oy + 8 + 24, x = m.ox + 16;
        CHECK(m.rects[1].y0 == seam);
        const auto at = [&](int cx, int y) { return size_t(y) * size_t(m.g.width) + size_t(cx); };
        for (int y = seam; y < seam + 24; ++y)
            for (int cx = m.ox + 8; cx < m.ox + 24; ++cx) m.pit[at(cx, y)] = 1;
        const std::vector<uint32_t> filed = ringcolour::tintsOf(m);
        CHECK(greyOf(filed[at(x, seam - 1)]) <= (picture ? 8 : 128));
        for (int y = seam; y < seam + 2; ++y)
            for (int cx = m.ox + 8; cx < m.ox + 24; ++cx) m.lent[at(cx, y)] = 1;
        CHECK(ringcolour::tintsOf(m) == filed);
        const gnd::Ground ring = nearring::ringOnly(m);
        const ringcolour::Ring colours(m, ring, nullptr, sunHalf(), {});
        for (int k = 2; k < 4; ++k) CHECK(greyOf(colours.tint(x, seam - 1, k)) <= (picture ? 0 : 128));
    }
}

// 3.0.27-beta.51 (the census: lhz_fild02's chasm, black by its cells' colour alone, by ein_fild03's lids in Einbroch's
// ring - black, half and white within two cells): a neighbour's chasm by colour alone (Merged::pit) a chasm for the
// others as one in the black picture is - their ground and lids over to its black within kTintReach, its own black
TEST(ring_colour_between_two_by_a_chasm_by_colour) {
    const gnd::Ground ours = groundBy(24, 8, [](int, int) { return 0.0f; });
    gnd::Ground south = groundBy(24, 24, [](int, int) { return 0.0f; }), north = south;
    for (int y = 0; y < 24; ++y)
        for (int x = 8; x < 24; ++x) tintOf(north, x, y) = 0xFF000000u;
    nearring::Merged m = nearring::merge(ours, {{&south, 0.0f, 32.0f, 0.0f}, {&north, 0.0f, 80.0f, 0.0f}});
    const int seam = m.oy + 8 + 24;
    CHECK(m.rects[1].y0 == seam);
    const auto at = [&](int x, int y) { return size_t(y) * size_t(m.g.width) + size_t(m.ox + x); };
    for (int y = seam; y < seam + 24; ++y)
        for (int x = 8; x < 24; ++x) m.pit[at(x, y)] = 1;
    for (int x = 0; x < 24; ++x)  // the south's lids: its last row, in places two
        for (int y = seam - (x % 7 < 3 ? 2 : 1); y < seam; ++y) m.lent[at(x, y)] = 1;
    const std::vector<uint32_t> tints = ringcolour::tintsOf(m);
    const auto grey = [&](int x, int y) { return greyOf(tints[at(x, y)]); };
    for (int x = 12; x < 24; ++x) {
        CHECK(grey(x, seam - 1) <= 8);
        for (int d = 2; d <= ringcolour::kTintReach; ++d) {
            CHECK(grey(x, seam - d) >= grey(x, seam - d + 1));
            CHECK(grey(x, seam - d) - grey(x, seam - d + 1) <= 64);
            CHECK(std::abs(grey(x, seam - d) - grey(x - 1, seam - d)) <= 16);  // the lids as the ground beside them
        }
        CHECK_EQ(grey(x, seam - 1 - ringcolour::kTintReach), 255);
        CHECK_EQ(grey(x, seam), 0);
        CHECK_EQ(grey(x, seam + 5), 0);
    }
    CHECK_EQ(grey(0, seam - 1), 255);
    CHECK_EQ(grey(7, seam + 12), 255);  // its own ground beside it as the file's
    for (int y = seam + 8; y < seam + 16; ++y) m.lent[at(7, y)] = 1;  // its own lids there take none of its black
    const std::vector<uint32_t> beside = ringcolour::tintsOf(m);
    for (int y = seam + 8; y < seam + 16; ++y) CHECK_EQ(greyOf(beside[at(7, y)]), 255);
}

// 3.0.27-beta.50: our chasm's way out laid by the ring (outskirts::openWays) - black as the chasm it is, by its colour
// alone too (lhz_fild02's), no lid's colour by the ground round it; the neighbour's ground past it goes over to it
TEST(ring_colour_our_chasms_way_out_opened) {
    gnd::Ground ours = groundBy(24, 40, [](int, int) { return 0.0f; });
    std::vector<uint8_t> pits(ours.cells.size(), 0), healed(ours.cells.size(), 0);
    for (int y = 0; y < 40; ++y) {
        for (int x = 8; x < 24 && y >= 16 && y < 24; ++x)
            tintOf(ours, x, y) = 0xFF000000u, pits[size_t(y * 24 + x)] = x > 21 ? outskirts::kPitShut : 1;
        for (int x = 22; x < 24; ++x) healed[size_t(y * 24 + x)] = 1;
    }
    const gnd::Ground east = groundBy(24, 40, [](int, int) { return 0.0f; });
    const nearring::Merged m = nearring::merge(ours, {{&east, 48.0f, 0.0f, 0.0f}}, &healed, nullptr, nullptr, &pits);
    CHECK(m.rects[0].x0 == m.ox + 24);
    const std::vector<uint32_t> tints = ringcolour::tintsOf(m);
    const auto grey = [&](int x, int y) {
        return greyOf(tints[size_t(m.oy + y) * size_t(m.g.width) + size_t(m.ox + x)]);
    };
    CHECK_EQ(grey(22, 20), 0);
    CHECK_EQ(grey(23, 20), 0);
    CHECK(grey(24, 20) <= 8);
    CHECK_EQ(grey(23, 2), 255);  // the lids along the edge in the ground's colour
    const gnd::Ground ring = nearring::ringOnly(m);
    const ringcolour::Ring colours(m, ring, nullptr, sunHalf(), {});
    for (int k = 0; k < 4; ++k) CHECK(greyOf(colours.tint(m.ox + 23, m.oy + 20, k)) <= 8);
}

// 3.0.27-beta.49: our ground's picture on into a chasm (nearring::lightMouths) and a chasm painted black by colour
// (outskirts::pitsOf's way out): where such a cell ends by one in the black picture the corner black, not white by that
// one's colour (yuno_fild04's north: a light line round the end of the paving fading out)
TEST(ring_colour_a_chasms_corners_by_its_black_picture) {
    const gnd::Ground ours = groundBy(8, 24, [](int, int) { return 0.0f; });
    gnd::Ground east = groundBy(24, 24, [](int, int) { return 0.0f; });
    east.textures.push_back("BLACK.BMP");
    for (int y = 0; y < 24; ++y)
        for (int x = 6; x < 24; ++x) east.surfaces[size_t(east.cells[size_t(y * 24 + x)].top)].texture = 1;  // white
    std::vector<uint8_t> pits(east.cells.size(), 0);
    for (int y = 0; y < 24; ++y)
        for (int x = 3; x < 24; ++x) pits[size_t(y * 24 + x)] = 1;
    for (int y = 0; y < 24; ++y)
        for (int x = 3; x < 6; ++x) tintOf(east, x, y) = 0xFF000000u;  // the chasm's, black by colour
    nearring::Piece piece{&east, 32.0f, 0.0f, 0.0f};
    piece.pits = &pits;
    nearring::Merged m = nearring::merge(ours, {piece});
    const gnd::Ground ring = nearring::ringOnly(m);
    const int x0 = m.rects[0].x0, y0 = m.rects[0].y0;
    const ringcolour::Ring colours(m, ring, nullptr, sunHalf(), {});
    CHECK_EQ(greyOf(colours.tint(x0 + 5, y0 + 12, 1)), 0);
    CHECK_EQ(greyOf(colours.tint(x0 + 5, y0 + 12, 3)), 0);
    CHECK_EQ(greyOf(colours.tint(x0 + 9, y0 + 12, 1)), 255);  // within the black picture the game's rule
    m.pit.assign(m.pit.size(), 0);                            // the neighbour's own ground by its filler: the game's
    const ringcolour::Ring was(m, ring, nullptr, sunHalf(), {});
    CHECK_EQ(greyOf(was.tint(x0 + 5, y0 + 12, 1)), 255);
    // the cells given our ground's picture (Merged::mouth) by the chasm's own map's lit ground: no light of its let in
    // over their last cell (the black picture had none there), that ground's corners as they were; two of them one
    const auto cellOf = [&](int x, int y) { return size_t(y0 + y) * size_t(m.g.width) + size_t(x0 + x); };
    for (int y = 0; y < 24; ++y)
        for (int x = 6; x < 24; ++x) m.g.surfaces[size_t(m.g.cells[cellOf(x, y)].top)].texture = 0;
    for (int y = 0; y < 24; ++y)
        for (int x = 3; x < 6; ++x) m.pit[cellOf(x, y)] = 1;
    const ringcolour::Ring lit(m, ring, nullptr, sunHalf(), {});
    CHECK_EQ(greyOf(lit.tint(x0 + 5, y0 + 12, 1)), 255);  // black by colour alone: the game's rule
    m.mouth = m.pit;
    const ringcolour::Ring given(m, ring, nullptr, sunHalf(), {});
    for (int k = 0; k < 4; ++k) CHECK_EQ(greyOf(given.tint(x0 + 5, y0 + 12, k)), 0);
    CHECK_EQ(greyOf(given.tint(x0 + 6, y0 + 12, 0)), 255);
    for (int k = 0; k < 4; ++k) CHECK_EQ(greyOf(given.tint(x0 + 4, y0 + 12, k)), 0);
    // hu_fild02's west: that map's cells beside them black by colour as they are (an ordinary picture, no pit), all of
    // them fading out from our colour - one colour either side, no step between
    for (int y = 0; y < 24; ++y)
        for (int x = 0; x < 24; ++x) m.g.surfaces[size_t(m.g.cells[cellOf(x, y)].top)].color = 0xFF000000u;
    const ringcolour::Ring faded(m, ring, nullptr, sunHalf(), {});
    const int step = greyOf(faded.tint(x0 + 4, y0 + 12, 0)) - greyOf(faded.tint(x0 + 5, y0 + 12, 0));
    CHECK(step > 15);
    CHECK(greyOf(faded.tint(x0 + 6, y0 + 12, 0)) > 0);
    CHECK_EQ(greyOf(faded.tint(x0 + 5, y0 + 12, 1)), greyOf(faded.tint(x0 + 6, y0 + 12, 0)));
}

// a sea's bed there: its tint as dark as it is drawn - the land goes on from it (outskirts::Options::ringColour)
TEST(ring_colour_told_to_the_land_past_a_seas_bed) {
    const gnd::Ground ours = groundBy(8, 8, [](int, int) { return 0.0f; });
    const gnd::Ground east = groundBy(16, 8, [](int, int) { return 0.0f; });
    const nearring::Merged m = nearring::merge(ours, {{&east, 24.0f, 0.0f, 0.0f}});
    const gnd::Ground ring = nearring::ringOnly(m);
    const groundcolours::Corners own = cornersOf(ours);
    const ringcolour::Ring colours(m, ring, &own, sunHalf(), [](int, int) { return -10.0f; });  // 10 under the water
    const ringcolour::Rim rim(m, ring, colours);
    outskirts::RingCorner at;
    CHECK(rim.at(24, 4, 0.0f, at));
    const uint32_t part = uint32_t(255.0f * outskirts::bedShade(10.0f) + 0.5f);
    CHECK_EQ(at.tint, 0xFF000000u | part << 16 | part << 8 | part);
    CHECK_EQ(at.colour, colours.of(m.ox + 23, m.oy + 4, terrain::Face::Top, 1));
}

// 3.0.27-beta.58 (Gonryun from ama_fild01, hung in the sky over the sea): the land goes on under a hung neighbour -
// it begins in the light of none of its corners, near in height as they may be; at a low one's outer edge as before
TEST(ring_colour_none_told_under_a_hung_neighbour) {
    const auto level = [](int, int) { return 0.0f; };
    const gnd::Ground ours = groundBy(8, 8, level), low = groundBy(20, 20, level);
    gnd::Ground town = low;  // two islands, nothing round and between them
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 20; ++x)
            if (x < 2 || x >= 18 || y < 2 || y >= 18 || (x >= 8 && x < 12))
                town.cells[size_t(y) * 20 + size_t(x)].top = -1;
    CHECK(nearring::hungGround(town) && !nearring::hungGround(low));
    const groundcolours::Corners own = cornersOf(ours);
    size_t told[2] = {0, 0};
    for (size_t k = 0; k < 2; ++k) {
        const nearring::Merged m = nearring::merge(ours, {{k ? &low : &town, 28.0f, 0.0f, 0.0f}});
        const gnd::Ground ring = nearring::ringOnly(m);
        const ringcolour::Ring colours(m, ring, &own, sunHalf(), {});
        const ringcolour::Rim rim(m, ring, colours);
        outskirts::RingCorner at;
        for (int y = 0; y <= 20; ++y)
            for (int x = 0; x <= 20; ++x) told[k] += rim.at(8 + x, y - 6, 0.0f, at) ? 1 : 0;
    }
    CHECK_EQ(told[0], size_t(0));
    CHECK_EQ(told[1], size_t(80 - 7));  // its outer corners less those between it and ours alone
}

// the smooth hills' light (own_ground::reliefLight; till .46 baked into our own ground alone - of 54127 corners of the
// 74 rings' seams 6.2 % over a tenth apart by it): the corners' normals of the whole merged ground - the neighbours'
// tops keep theirs in the vertices, ours by the seam take the same ones, the land past the ring begins in them
TEST(ring_colour_the_hills_light_over_the_seam) {
    const gnd::Ground ours = groundBy(8, 8, [](int, int) { return 0.0f; });
    gnd::Ground east = groundBy(16, 8, [](int x, int) { return -5.0f * float(x); });  // a slope up
    for (int y = 0; y < 8; ++y) {
        east.cells[size_t(y) * 16 + 12].right = 0;  // and a wall down in it
        for (size_t x = 13; x < 16; ++x) std::fill_n(east.cells[size_t(y) * 16 + x].h, 4, -40.0f);
    }
    const nearring::Merged m = nearring::merge(ours, {{&east, 24.0f, 0.0f, 0.0f}});
    const std::vector<float> alone = own_ground::cornerNormals(ours);
    std::vector<float> own = alone;
    const std::vector<float> normals = ringcolour::hillNormals(m, own);
    const size_t row = size_t(m.g.width + 1);
    CHECK(normals.size() == row * size_t(m.g.height + 1) * 3 && own.size() == alone.size());
    if (normals.size() != row * size_t(m.g.height + 1) * 3 || own.size() != alone.size()) return;
    for (int j = 0; j <= 8; ++j)
        for (int i = 0; i <= 8; ++i)
            for (size_t a = 0; a < 3; ++a) {
                const float ringsThere = normals[(size_t(m.oy + j) * row + size_t(m.ox + i)) * 3 + a];
                const size_t at = (size_t(j) * 9 + size_t(i)) * 3 + a;
                CHECK_EQ(own[at], ringsThere);
                CHECK(i == 8 || own[at] == alone[at]);
            }
    CHECK(own[8 * 3] < -0.1f && own[8 * 3] > -0.4f);  // by the seam between the flat's and the slope's
    const gnd::Ground ring = nearring::ringOnly(m);
    terrain::Mesh mesh = terrain::build(ring, 1, terrain::lightmapAtlas(m.g));
    ringcolour::giveNormals(mesh, m, normals);
    int tops = 0, walls = 0;
    for (const terrain::Vertex& v : mesh.vertices) {
        const int i = int(std::lround(v.pos[0] / 10.0f + 0.5f * float(m.g.width)));
        const int j = int(std::lround(v.pos[2] / 10.0f + 0.5f * float(m.g.height)));
        if (v.normal[1] == 0.0f) {
            ++walls;
            CHECK(std::fabs(v.normal[0]) == 1.0f);
            continue;
        }
        ++tops;
        for (size_t a = 0; a < 3; ++a) CHECK_EQ(v.normal[a], normals[(size_t(j) * row + size_t(i)) * 3 + a]);
    }
    CHECK(tops == 16 * 8 * 4 && walls == 8 * 4);
    // and told to the land past it
    const groundcolours::Corners own2 = cornersOf(ours);
    const ringcolour::Ring colours(m, ring, &own2, sunHalf(), {});
    const ringcolour::Rim rim(m, ring, colours, &normals);
    outskirts::RingCorner at;
    CHECK(rim.at(12, 8, -20.0f, at));  // its north edge
    for (size_t a = 0; a < 3; ++a)
        CHECK_EQ(at.normal[a], normals[(size_t(m.oy + 8) * row + size_t(m.ox + 12)) * 3 + a]);
    CHECK(at.normal[0] < -0.4f);
}

// 3.0.29-beta.46: the hills' normals given by several threads, and the ring's colours with its tints told before - the
// very same
TEST(ring_colour_the_very_same_by_several_threads) {
    const auto hills = [](int x, int y) { return 9.0f * std::sin(0.7f * float(x)) - 5.0f * std::cos(0.4f * float(y)); };
    gnd::Ground ours = groundBy(12, 12, hills), east = groundBy(100, 100, hills);
    for (int k = 0; k < 100; ++k) tintOf(east, k, (k * 7) % 100) = 0xFF405060u + uint32_t(k);
    const nearring::Merged m = nearring::merge(ours, {{&east, 112.0f, 0.0f, 0.0f}});
    const gnd::Ground ring = nearring::ringOnly(m);
    const groundcolours::Corners own = cornersOf(ours);
    const ringcolour::Ring colours(m, ring, &own, sunHalf(), {});
    const ringcolour::Ring told(m, ring, &own, sunHalf(), {}, ringcolour::tintsOf(m, nullptr, &own));
    bool same = true;
    for (int y = 0; y < m.g.height; ++y)
        for (int x = 0; x < m.g.width; ++x)
            for (int c = 0; c < 4; ++c)
                for (const terrain::Face f : {terrain::Face::Top, terrain::Face::Right, terrain::Face::Far})
                    same = same && colours.of(x, y, f, c) == told.of(x, y, f, c);
    CHECK(same);
    std::vector<float> ourNormals;
    const std::vector<float> normals = ringcolour::hillNormals(m, ourNormals);
    const terrain::Mesh flatly = terrain::build(ring, 1, terrain::lightmapAtlas(m.g));
    CHECK(flatly.vertices.size() > 2 * 16384);  // more than one piece of work
    terrain::Mesh one = flatly;
    ringcolour::giveNormals(one, m, normals);
    CHECK(!sameMesh(one, flatly));
    int rounds = 0;
    for (const parallel::For& run : {backwards(&rounds), parallel::For(hostPool(3))}) {
        terrain::Mesh its = flatly;
        ringcolour::giveNormals(its, m, normals, run);
        CHECK(sameMesh(its, one));
    }
    CHECK_EQ(rounds, 1);
}
