// 3.0.27-beta.47 (core/ground_colours): the light the game gives the tops of its ground (uaRO.exe FUN_004E4190), worked
// out from the map's file - for the neighbours' ground, the land past the edges and our own corners not drawn yet
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "core/gnd.hpp"
#include "core/ground_colours.hpp"
#include "core/outskirts.hpp"
#include "core/terrain.hpp"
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

gnd::Cell& cellOf(gnd::Ground& g, int x, int y) { return g.cells[size_t(y) * size_t(g.width) + size_t(x)]; }
uint32_t& tintOf(gnd::Ground& g, int x, int y) { return g.surfaces[size_t(cellOf(g, x, y).top)].color; }

bool near3(const float n[3], float x, float y, float z) {
    return std::fabs(n[0] - x) < 1e-4f && std::fabs(n[1] - y) < 1e-4f && std::fabs(n[2] - z) < 1e-4f;
}

terrain::Sun sunHalf() {  // its light down and to the east: a slope rising to the east the brighter
    const float diffuse[3] = {0.6f, 0.6f, 0.6f}, ambient[3] = {0.2f, 0.2f, 0.2f};
    terrain::Sun s;
    s.way[0] = 0.6f, s.way[1] = 0.8f, s.way[2] = 0.0f;
    std::copy(diffuse, diffuse + 3, s.diffuse);
    std::copy(ambient, ambient + 3, s.ambient);
    return s;
}

const float kNone = std::nanf("");

}  // namespace

// a top's corner: the unit normals (into the ground) of the triangles that meet there - 0 1 2 and 1 3 2 of each cell -
// summed over the cells whose own corner there stands at the same height
TEST(ground_colours_a_corner_shared_by_the_cells_at_its_height) {
    // flat to x = 1, then a slope up to the east at 45 degrees (up is -y)
    const gnd::Ground g = groundBy(3, 2, [](int x, int) { return x > 1 ? -10.0f * float(x - 1) : 0.0f; });
    float out[3];
    groundcolours::normalOf(g, 0, 0, 0, 0.0f, out);
    CHECK(near3(out, 0.0f, 1.0f, 0.0f));  // the flat's own
    groundcolours::normalOf(g, 2, 0, 1, 0.0f, out);
    const float s = std::sqrt(0.5f);
    CHECK(near3(out, s, s, 0.0f));  // the slope's own: into the ground, to the east
    // the corner between them on the map's south edge: both triangles of the flat's meet there, one of the slope's
    float x = s, y = 2.0f + s;
    float l = std::hypot(x, y);
    groundcolours::normalOf(g, 0, 0, 1, 0.0f, out);
    CHECK(near3(out, x / l, y / l, 0.0f));
    groundcolours::normalOf(g, 1, 0, 0, 0.0f, out);
    CHECK(near3(out, x / l, y / l, 0.0f));  // from the slope's cell the very same: no edge of light there
    // inside the map three of each cell pair's: 2 + 1 of the flat's, 1 + 2 of the slope's
    x = 3.0f * s, y = 3.0f + 3.0f * s, l = std::hypot(x, y);
    groundcolours::normalOf(g, 1, 1, 0, 0.0f, out);
    CHECK(near3(out, x / l, y / l, 0.0f));
    // a cell with no top: straight into the ground
    gnd::Ground open = g;
    cellOf(open, 2, 0).top = -1;
    groundcolours::normalOf(open, 2, 0, 0, 0.0f, out);
    CHECK(near3(out, 0.0f, 1.0f, 0.0f));
    groundcolours::normalOf(open, 1, 0, 1, 0.0f, out);  // and no part of its neighbours'
    CHECK(near3(out, s, s, 0.0f));
}

// a step between two cells: each its own light - the game's own rule is the very same height; the near ring's, moved
// along its seams, `apart` (heights this near are one)
TEST(ground_colours_a_step_parts_the_light) {
    gnd::Ground g = groundBy(2, 1, [](int x, int) { return x > 1 ? -10.0f : 0.0f; });
    const float s = std::sqrt(0.5f);
    for (float& h : cellOf(g, 1, 0).h) h -= 0.01f;  // the slope's cell lifted by a hair
    float out[3];
    groundcolours::normalOf(g, 0, 0, 1, 0.0f, out);
    CHECK(near3(out, 0.0f, 1.0f, 0.0f));
    groundcolours::normalOf(g, 1, 0, 0, 0.0f, out);
    CHECK(near3(out, s, s, 0.0f));
    groundcolours::normalOf(g, 1, 0, 0, 0.02f, out);
    CHECK(out[1] > s + 0.05f);  // one height: the flat's in it
}

// its colour: the TOP's of the cell the grid point is the FIRST corner of, whichever cell is drawn; none with a top
// there - black (the last row and column, a cell by a hole)
TEST(ground_colours_a_corners_colour_by_the_cell_it_is_first_of) {
    gnd::Ground g = groundBy(3, 2, [](int x, int) { return x > 1 ? -10.0f * float(x - 1) : 0.0f; });
    tintOf(g, 0, 0) = 0xFF804020u, tintOf(g, 1, 0) = 0xFF406080u, tintOf(g, 1, 1) = 0xFFC0A080u;
    const terrain::Sun sun = sunHalf();
    const std::vector<uint8_t> filler = outskirts::fillerCellsOf(g, outskirts::Options{});
    const groundcolours::Corners c = groundcolours::cornersOf(g, sun, filler, kNone);
    CHECK(c.game.size() == 4 * 3 && c.land.size() == 4 * 3 && c.tint.size() == 4 * 3);
    if (c.game.size() != 4 * 3 || c.land.size() != 4 * 3 || c.tint.size() != 4 * 3) return;
    float into[3];
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 3; ++x) {
            groundcolours::normalOf(g, x, y, 0, 0.0f, into);
            CHECK_EQ(c.game[size_t(y * 4 + x)], terrain::lit(tintOf(g, x, y), sun, into));
            CHECK_EQ(c.land[size_t(y * 4 + x)], c.game[size_t(y * 4 + x)]);  // the land's own: the same
            CHECK_EQ(c.tint[size_t(y * 4 + x)], tintOf(g, x, y));
        }
    // the last column and row: the game's black - the land's as the cell beside them, lit by its own corner there
    CHECK_EQ(c.game[0 * 4 + 3], 0xFF000000u);
    CHECK_EQ(c.game[2 * 4 + 1], 0xFF000000u);
    groundcolours::normalOf(g, 2, 0, 1, 0.0f, into);
    CHECK_EQ(c.land[0 * 4 + 3], terrain::lit(0xFFFFFFFFu, sun, into));
    groundcolours::normalOf(g, 1, 1, 2, 0.0f, into);
    CHECK_EQ(c.land[2 * 4 + 1], terrain::lit(0xFFC0A080u, sun, into));
    CHECK_EQ(c.tint[2 * 4 + 1], 0xFFC0A080u);
    CHECK(std::fabs(c.at[0 * 4 + 3] - -20.0f) < 1e-5f);  // the height that light is at
}

// the makers' filler and what has no ground: the game's own colour there kept apart from the land's - the land's cell
// beside it; past those the nearest one's, eased to the land's mean over kTintFade cells; a hole the ground closes
// round black in both (nothing is drawn there)
TEST(ground_colours_the_land_goes_on_past_the_makers_filler) {
    gnd::Ground g = groundBy(16, 1, [](int, int) { return 0.0f; });
    g.textures.push_back("BLACK.BMP");
    for (int x = 0; x < 16; ++x) tintOf(g, x, 0) = x < 8 ? 0xFF808080u : 0xFF000000u;
    tintOf(g, 0, 0) = tintOf(g, 1, 0) = 0xFF505050u;  // the land's mean under its edge's
    for (int x = 8; x < 16; ++x) g.surfaces[size_t(cellOf(g, x, 0).top)].texture = 1;
    const terrain::Sun sun = sunHalf();
    const std::vector<uint8_t> filler = outskirts::fillerCellsOf(g, outskirts::Options{});
    CHECK(filler[7] == 0 && filler[8] == 1 && filler[15] == 1);
    const groundcolours::Corners c = groundcolours::cornersOf(g, sun, filler, kNone);
    if (c.land.size() != 17 * 2) {
        CHECK(false);
        return;
    }
    const float flat[3] = {0.0f, 1.0f, 0.0f};
    const auto level = [](uint32_t v) { return int(v & 0xFFu); };
    const int mean = level(c.mean);
    CHECK(mean == (0x50 * 2 + 0x80 * 6) / 8);
    CHECK_EQ(c.game[8], 0xFF000000u);  // the filler's first corner: the game's black
    CHECK_EQ(c.land[8], terrain::lit(0xFF808080u, sun, flat));  // the land's: as the cell beside it
    CHECK_EQ(c.tint[8], 0xFF808080u);
    CHECK(level(c.tint[9]) < 0x80 && level(c.tint[9]) > level(c.tint[10]) && level(c.tint[10]) > mean);
    CHECK(std::abs(level(c.tint[12]) - mean) <= 1 && std::abs(level(c.tint[16]) - mean) <= 1);
    CHECK_EQ(c.land[12], terrain::lit(c.tint[12], sun, flat));
    // the height: of the land's cells' corners alone (the near ring meets ours by it)
    CHECK(c.at[7] == 0.0f && c.at[8] == 0.0f && std::isnan(c.at[9]) && std::isnan(c.at[16]));

    // a hole in the middle of a ground: its corner black for the land too, the cells round it not left without a tint
    gnd::Ground holed = groundBy(5, 5, [](int, int) { return 0.0f; });
    cellOf(holed, 2, 2).top = -1;
    const std::vector<uint8_t> kinds = outskirts::fillerCellsOf(holed, outskirts::Options{});
    const groundcolours::Corners r = groundcolours::cornersOf(holed, sun, kinds, kNone);
    if (r.land.size() != 36) {
        CHECK(false);
        return;
    }
    CHECK_EQ(r.game[2 * 6 + 2], 0xFF000000u);
    CHECK_EQ(r.land[2 * 6 + 2], 0xFF000000u);
    CHECK_EQ(r.tint[2 * 6 + 2], 0xFFFFFFFFu);
    CHECK_EQ(r.land[2 * 6 + 3], terrain::lit(0xFFFFFFFFu, sun, flat));
    // the same open to the edge: the land lies in it, lit
    gnd::Ground open = holed;
    cellOf(open, 2, 1).top = cellOf(open, 2, 0).top = -1;
    const groundcolours::Corners o =
        groundcolours::cornersOf(open, sun, outskirts::fillerCellsOf(open, outskirts::Options{}), kNone);
    CHECK_EQ(o.game[2 * 6 + 2], 0xFF000000u);
    CHECK_EQ(o.land[2 * 6 + 2], terrain::lit(0xFFFFFFFFu, sun, flat));
}

// the means the land goes over to: of the dry land's cells and of those under the map's water apart (a gorge painted
// near black under its river darkened all the land round gef_fild07)
TEST(ground_colours_the_dry_lands_mean_and_the_beds) {
    gnd::Ground g = groundBy(8, 2, [](int x, int) { return x > 4 ? 30.0f : 0.0f; });
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 8; ++x) tintOf(g, x, y) = x < 4 ? 0xFFE0C0A0u : 0xFF202020u;
    const std::vector<uint8_t> filler = outskirts::fillerCellsOf(g, outskirts::Options{});
    const groundcolours::Corners c = groundcolours::cornersOf(g, sunHalf(), filler, 10.0f);
    CHECK_EQ(c.mean, 0xFFE0C0A0u);
    CHECK_EQ(c.meanUnder, 0xFF202020u);
    // no water, or none of one kind: the one mean for both
    const groundcolours::Corners dry = groundcolours::cornersOf(g, sunHalf(), filler, kNone);
    CHECK_EQ(dry.mean, dry.meanUnder);
    // 3.0.27-beta.49 (ra_fild02 from above, a quarter of its cells painted black: all the land past its edge a third
    // darker than its sand): the dark paint none of the mean where there is other land, as in the neighbours' (Ring)
    CHECK_EQ(dry.mean, 0xFFE0C0A0u);
    gnd::Ground shade = g;
    for (int y = 0; y < 2; ++y)
        for (int x = 4; x < 8; ++x) tintOf(shade, x, y) = 0xFF606060u;  // a shade, no paint
    CHECK((groundcolours::cornersOf(shade, sunHalf(), filler, kNone).mean & 0xFFu) == (0xA0u + 0x60u) / 2u);
    // a bed's dark is its depth, no paint round the map
    gnd::Ground bed = g;
    for (int y = 0; y < 2; ++y)
        for (int x = 5; x < 8; ++x) tintOf(bed, x, y) = 0xFFE0C0A0u;
    CHECK((groundcolours::cornersOf(bed, sunHalf(), filler, 10.0f).meanUnder & 0xFFu) == (0xA0u * 3u + 0x20u) / 4u);
    // most of the ground so dark: its own look (mora's rocks) - all of it counts
    gnd::Ground most = g;
    for (int y = 0; y < 2; ++y) tintOf(most, 3, y) = 0xFF202020u;
    CHECK((groundcolours::cornersOf(most, sunHalf(), filler, kNone).mean & 0xFFu) == (0xA0u * 3u + 0x20u * 5u) / 8u);
    // 3.0.27-beta.48: a pit of the makers' own is ground (outskirts::pitsOf: none of `filler`), its black picture's
    // colours no land's
    gnd::Ground pit = g;
    pit.textures.push_back("BLACK.BMP");
    for (int y = 0; y < 2; ++y)
        for (int x = 1; x < 3; ++x) {
            gnd::Surface& s = pit.surfaces[size_t(pit.cells[size_t(y) * 8 + size_t(x)].top)];
            s.texture = int16_t(pit.textures.size() - 1), s.color = 0xFFFFFFFFu;
        }
    CHECK_EQ(groundcolours::cornersOf(pit, sunHalf(), {}, 10.0f).mean, 0xFFE0C0A0u);
    // not a whole ground: nothing
    CHECK(groundcolours::cornersOf(gnd::Ground{}, sunHalf(), {}, kNone).game.empty());
}

// 3.0.27-beta.48 (nif_fild02's south chasm by the map's edge: a bright strip a cell wide down each side of its mouth):
// a pit of the makers' own is black whatever its cells' colour - where it alone stands by the filler, the lids over
// that begin in its black; a corner that land shares with it stays as the game has it
TEST(ground_colours_the_filler_by_a_pit) {
    gnd::Ground g = groundBy(12, 3, [](int, int) { return 0.0f; });
    g.textures.push_back("BLACK.BMP");
    std::vector<uint8_t> filler(12 * 3, 0);
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 12; ++x) {
            if (x < 3) tintOf(g, x, y) = 0xFFE0C0A0u;
            else if (x < 6) g.surfaces[size_t(cellOf(g, x, y).top)].texture = 1;  // the pit, its cells' colour white
            else filler[size_t(y) * 12 + size_t(x)] = 1;
        }
    const groundcolours::Corners c = groundcolours::cornersOf(g, sunHalf(), filler, kNone);
    const auto at = [](int x) { return size_t(1 * 13 + x); };
    CHECK_EQ(c.land[at(6)], 0xFF000000u);
    CHECK_EQ(c.tint[at(6)], 0xFF000000u);
    for (int x = 7; x <= 12; ++x) CHECK((c.tint[at(x)] & 0xFFu) > (c.tint[at(x - 1)] & 0xFFu) || x > 10);  // eased
    CHECK_EQ(c.tint[at(10)], 0xFFE0C0A0u);
    CHECK_EQ(c.land[at(3)], c.game[at(3)]);  // the land's and the pit's: the game's
    CHECK((c.game[at(3)] & 0xFFu) > 100u);
    CHECK_EQ(c.land[at(2)], c.game[at(2)]);
}

// 3.0.27-beta.62 (F151, gon_fild01's and umbala's east and north edges: a thin dark line across the grass): the
// makers' black cells by the edge fall steeply away - never drawn where the land goes on past the ground, so none of
// the light at the corners by them: the land's by its own cells alone, on the west and south too (mjolnir_03's west:
// 96 of 255 darker in the game), where a cell of the land owns the corner - the game's own there told apart
TEST(ground_colours_the_lands_last_corners_without_the_fillers_slope) {
    const auto at = [](int x, int y) { return size_t(y * 9 + x); };
    const auto down = [](int v) { return v > 6 || v < 2 ? 68.0f : 0.0f; };  // cells 2 .. 5 level, 1 and 6 the slopes
    for (const bool along : {false, true}) {
        gnd::Ground g = groundBy(8, 8, [&](int x, int y) { return down(along ? y : x); });
        std::vector<uint8_t> filler(8 * 8, 0);
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) {
                const int v = along ? y : x;
                if (v > 1 && v < 6) continue;
                filler[size_t(y * 8 + x)] = 1;
                tintOf(g, x, y) = 0xFF000000u;
            }
        terrain::Sun sun = sunHalf();
        if (along) std::swap(sun.way[0], sun.way[2]);
        const groundcolours::Corners c = groundcolours::cornersOf(g, sun, filler, kNone);
        if (c.land.size() != 9 * 9) {
            CHECK(false);
            return;
        }
        const float flat[3] = {0.0f, 1.0f, 0.0f};
        const uint32_t level = terrain::lit(0xFFFFFFFFu, sun, flat);
        const size_t last = along ? at(4, 6) : at(6, 4), first = along ? at(4, 2) : at(2, 4);
        CHECK_EQ(c.land[last], level);
        CHECK_EQ(c.game[last], 0xFF000000u);
        CHECK_EQ(c.land[along ? at(4, 5) : at(5, 4)], level);
        CHECK(c.game[first] != level);  // the slope up to it in its light
        CHECK_EQ(c.land[first], level);
        CHECK_EQ(c.game[along ? at(4, 3) : at(3, 4)], level);  // the next ones: none of the filler's
    }
}

// 3.0.27-beta.66 (F158: a light line along Ayothaya's west and south edges): the makers' brush left a few maps' first
// row and column white - the painted cell behind each lends it its colour, on a surface of its own; a white cell or
// two of the makers', white over white and white over the makers' black stay
TEST(ground_colours_the_outermost_row_left_white) {
    const auto flat = [](int, int) { return 0.0f; };
    const uint32_t green = 0xFFBED2B4u, white = 0xFFFFFFFFu;
    gnd::Ground g = groundBy(20, 12, flat);
    for (gnd::Surface& s : g.surfaces) s.color = green;
    for (int x = 0; x < 20; ++x) tintOf(g, x, 0) = white;  // the south row and the west column, their corner too
    for (int y = 0; y < 12; ++y) tintOf(g, 0, y) = white;
    tintOf(g, 9, 1) = 0xFF9EB294u;  // another green behind
    cellOf(g, 12, 5).top = cellOf(g, 12, 0).top;  // the makers' surface of two cells: the one inside stays white
    CHECK_EQ(groundcolours::mendWhiteEdge(g), size_t(31));
    CHECK_EQ(tintOf(g, 5, 0), green);
    CHECK_EQ(tintOf(g, 9, 0), 0xFF9EB294u);
    CHECK_EQ(tintOf(g, 0, 7), green);
    CHECK_EQ(tintOf(g, 0, 0), green);
    CHECK_EQ(tintOf(g, 12, 0), green);
    CHECK_EQ(tintOf(g, 12, 5), white);
    CHECK_EQ(groundcolours::mendWhiteEdge(g), size_t(0));

    gnd::Ground n = groundBy(20, 12, flat);
    for (gnd::Surface& s : n.surfaces) s.color = green;
    for (int x = 3; x < 3 + groundcolours::kWhiteRow - 1; ++x) tintOf(n, x, 0) = white;  // a cell too few
    for (int x = 0; x < 20; ++x) tintOf(n, x, 11) = white;                               // over the makers' black
    for (int x = 0; x < 20; ++x) tintOf(n, x, 10) = 0xFF202020u;
    CHECK_EQ(groundcolours::mendWhiteEdge(n), size_t(0));
    for (int x = 0; x < 20; ++x) tintOf(n, x, 10) = white;  // over white
    CHECK_EQ(groundcolours::mendWhiteEdge(n), size_t(0));
    // over the makers' dim line (ein_fild05: 255, 95, 190 - 180 - 165 on): that is no colour to lend; a step of their
    // brush is (Ayothaya's south: 210 behind, 178 the next)
    for (int x = 0; x < 20; ++x) tintOf(n, x, 10) = 0xFF5F5F5Fu;
    CHECK_EQ(groundcolours::mendWhiteEdge(n), size_t(0));
    for (int x = 0; x < 20; ++x) tintOf(n, x, 9) = 0xFF9EB294u, tintOf(n, x, 10) = green;
    gnd::Ground step = n;
    CHECK_EQ(groundcolours::mendWhiteEdge(step), size_t(20));
    CHECK_EQ(tintOf(step, 5, 11), green);
    for (int x = 0; x < 20; ++x) tintOf(n, x, 9) = green;

    // the corners of ours: the land in the colour lent, the game's own as the file has them - white
    gnd::Ground file = groundBy(20, 12, flat);
    for (gnd::Surface& s : file.surfaces) s.color = green;
    for (int x = 2; x < 12; ++x) tintOf(file, x, 0) = white;
    const terrain::Sun sun;
    const float dry = std::numeric_limits<float>::quiet_NaN();
    const groundcolours::Corners was = groundcolours::cornersOf(file, sun, {}, dry);
    gnd::Ground mended = file;
    std::vector<groundcolours::WhiteCell> cells;
    CHECK_EQ(groundcolours::mendWhiteEdge(mended, &cells), size_t(10));
    CHECK_EQ(cells.size(), size_t(10));
    groundcolours::Corners now = groundcolours::cornersOf(mended, sun, {}, dry);
    CHECK(now.game != was.game);
    groundcolours::gameWhite(now, mended, sun, cells);
    CHECK(now.game == was.game);
    CHECK_EQ(now.tint[5], green);
    CHECK_EQ(was.tint[5], white);
    CHECK(now.land[5] != now.game[5]);  // two colours at that corner: the land's stays while the land goes on past it

    cellOf(n, 7, 11).top = -1;  // no ground there: the row ends by it
    for (int x = 0; x < 20; ++x) tintOf(n, x, 10) = green;
    CHECK_EQ(groundcolours::mendWhiteEdge(n), size_t(19));

    // each side alone, a run of the fewest cells; the makers' yellowish light is paint; two black rows behind lend none
    for (int side = 0; side < 4; ++side) {
        const auto row = [side](gnd::Ground& m, int i, int line) -> uint32_t& {  // `line` in from the side's edge
            return side == 0 ? tintOf(m, i, line) : side == 1 ? tintOf(m, i, 11 - line)
                 : side == 2 ? tintOf(m, line, i) : tintOf(m, 19 - line, i);
        };
        gnd::Ground m = groundBy(20, 12, flat);
        for (gnd::Surface& s : m.surfaces) s.color = green;
        for (int i = 3; i < 3 + groundcolours::kWhiteRow; ++i) row(m, i, 0) = 0xFFFFFFC8u;
        CHECK_EQ(groundcolours::mendWhiteEdge(m), size_t(0));
        for (int i = 3; i < 3 + groundcolours::kWhiteRow; ++i) row(m, i, 0) = white;
        gnd::Ground black = m;
        for (int i = 0; i < 12; ++i) row(black, i, 1) = row(black, i, 2) = 0xFF202020u;
        CHECK_EQ(groundcolours::mendWhiteEdge(black), size_t(0));
        CHECK_EQ(groundcolours::mendWhiteEdge(m), size_t(groundcolours::kWhiteRow));
        for (int i = 0; i < 12; ++i) CHECK_EQ(row(m, i, 0), green);
    }
    gnd::Ground strip = groundBy(20, 2, flat);  // no third row to look at
    for (int x = 0; x < 20; ++x) tintOf(strip, x, 0) = white, tintOf(strip, x, 1) = green;
    CHECK_EQ(groundcolours::mendWhiteEdge(strip), size_t(0));
}
