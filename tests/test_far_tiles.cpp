#include "core/far_tiles.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "core/gnd.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// a ground of w x h cells, each topped by surface 0: texture 0 across the cell (its corners' UVs 0 - 1)
gnd::Ground plainGround(int w, int h, uint32_t tint = 0xFFFFFFFFu) {
    gnd::Ground g;
    g.width = w, g.height = h, g.zoom = 10.0f;
    gnd::Surface s;
    s.u[0] = 0.0f, s.u[1] = 1.0f, s.u[2] = 0.0f, s.u[3] = 1.0f;
    s.v[0] = 0.0f, s.v[1] = 0.0f, s.v[2] = 1.0f, s.v[3] = 1.0f;
    s.texture = 0;
    s.color = tint;
    g.surfaces.push_back(s);
    g.textures.push_back("t.bmp");
    gnd::Cell c;
    for (float& v : c.h) v = 0.0f;
    c.top = 0;
    g.cells.assign(size_t(w) * size_t(h), c);
    return g;
}

int channel(uint32_t px, int k) { return int((px >> (16 - 8 * k)) & 0xFFu); }

fartiles::Source sourceOf(const gnd::Ground& g, int x0, int y0, const std::vector<std::vector<uint32_t>>& levels,
                          int side) {
    fartiles::Source s;
    s.g = &g;
    s.x0 = x0, s.y0 = y0;
    s.textures.push_back(fartiles::Texture{side, side, &levels});
    fartiles::prepare(s);
    return s;
}

}  // namespace

// 3.0.24-beta.155 (R-PE6GJP, cmd_fild02: «в дали есть без текстур горы»): a chunk's picture finer by the map's edge
TEST(far_tiles_texels_a_cell_by_the_distance) {
    CHECK(fartiles::texelsOfCell(0.0f) == 4);
    CHECK(fartiles::texelsOfCell(191.0f) == 4);
    CHECK(fartiles::texelsOfCell(192.0f) == 2);
    CHECK(fartiles::texelsOfCell(320.0f) == 2);
}

// a chunk's edges on its edge texels' centres - the next chunk's edge texels baked at the same place: no seam
TEST(far_tiles_chunks_meet_on_their_edge_texels) {
    CHECK(std::fabs(fartiles::uvOf(0.0f, 32, 128) - 0.5f / 128.0f) < 1e-6f);
    CHECK(std::fabs(fartiles::uvOf(32.0f, 32, 128) - 127.5f / 128.0f) < 1e-6f);
    CHECK(std::fabs(fartiles::uvOf(16.0f, 32, 128) - 0.5f) < 1e-6f);
    // a picture red to blue across its 4 texels on a ground of 8 cells: two chunks of 4 cells side by side
    const gnd::Ground g = plainGround(8, 4);
    const std::vector<std::vector<uint32_t>> levels = {
        {0xFFFF0000u, 0xFFAA0055u, 0xFF5500AAu, 0xFF0000FFu, 0xFFFF0000u, 0xFFAA0055u, 0xFF5500AAu, 0xFF0000FFu,
         0xFFFF0000u, 0xFFAA0055u, 0xFF5500AAu, 0xFF0000FFu, 0xFFFF0000u, 0xFFAA0055u, 0xFF5500AAu, 0xFF0000FFu}};
    const std::vector<fartiles::Source> sources = {sourceOf(g, 0, 0, levels, 4)};
    const auto none = [](float, float) { return 0xFF00FF00u; };
    const std::vector<uint32_t> a = fartiles::bake(sources, 0, 0, 4, 8, none);
    const std::vector<uint32_t> b = fartiles::bake(sources, 4, 0, 4, 8, none);
    CHECK(a.size() == 64 && b.size() == 64);
    for (int j = 0; j < 8; ++j) CHECK(a[size_t(j) * 8 + 7] == b[size_t(j) * 8]);  // a's east edge, b's west
}

// each texel the next map's picture at its place (between its cell's corners' UVs) times its surface's tint
TEST(far_tiles_the_next_maps_pictures_times_their_tint) {
    const gnd::Ground g = plainGround(4, 4, 0xFF808080u);
    const std::vector<std::vector<uint32_t>> levels = {std::vector<uint32_t>(4, 0xFFFF8000u)};
    const std::vector<fartiles::Source> sources = {sourceOf(g, 0, 0, levels, 2)};
    const std::vector<uint32_t> t = fartiles::bake(sources, 0, 0, 4, 8, [](float, float) { return 0xFF00FF00u; });
    CHECK(t.size() == 64);
    for (const uint32_t px : t) {
        CHECK((px >> 24) == 0xFFu);
        CHECK(std::abs(channel(px, 0) - 128) <= 1);  // 255 x 128/255
        CHECK(std::abs(channel(px, 1) - 64) <= 1);   // 128 x 128/255
        CHECK(channel(px, 2) == 0);
    }
}

// where none of theirs lies within kReachOut, or their picture is the makers' black, the far ground's own colour
TEST(far_tiles_none_of_theirs_or_black_their_own_colour) {
    const gnd::Ground g = plainGround(4, 4);
    const std::vector<std::vector<uint32_t>> red = {std::vector<uint32_t>(4, 0xFFFF0000u)};
    const std::vector<fartiles::Source> sources = {sourceOf(g, 0, 0, red, 2)};
    const auto green = [](float, float) { return 0xFF00FF00u; };
    const int cells = 32, side = 64;  // theirs the first 4 x 4 cells, the reach 16 past them
    const std::vector<uint32_t> t = fartiles::bake(sources, 0, 0, cells, side, green);
    int theirs = 0, own = 0;
    for (int j = 0; j < side; ++j)
        for (int i = 0; i < side; ++i) {
            const float x = float(i * cells) / float(side - 1), y = float(j * cells) / float(side - 1);
            const uint32_t px = t[size_t(j) * size_t(side) + size_t(i)];
            if (x < 3.9f && y < 3.9f) {
                CHECK(px == 0xFFFF0000u);
                ++theirs;
            }
            if (x > 4.0f + float(fartiles::kReachOut) + 0.1f || y > 4.0f + float(fartiles::kReachOut) + 0.1f) {
                CHECK(px == 0xFF00FF00u);
                ++own;
            }
        }
    CHECK(theirs > 0 && own > 0);
    const std::vector<std::vector<uint32_t>> black = {std::vector<uint32_t>(4, 0xFF000000u)};
    const std::vector<fartiles::Source> filler = {sourceOf(g, 0, 0, black, 2)};
    for (const uint32_t px : fartiles::bake(filler, 0, 0, 4, 8, green)) CHECK(px == 0xFF00FF00u);
}

// 3.0.24-beta.155 (cmd_fild06's south: its 9 rows blackened by their surfaces' colour, past kBlackEdge's 6 that
// healFiller takes - a brown stripe along it): a surface's colour black (the makers' darkened edge, never drawn for a
// next map) - its picture as it is
TEST(far_tiles_a_black_tint_their_picture_untinted) {
    const gnd::Ground g = plainGround(4, 4, 0xFF000000u);
    const std::vector<std::vector<uint32_t>> levels = {std::vector<uint32_t>(4, 0xFF336699u)};
    const std::vector<fartiles::Source> sources = {sourceOf(g, 0, 0, levels, 2)};
    for (const uint32_t px : fartiles::bake(sources, 0, 0, 4, 8, [](float, float) { return 0xFF00FF00u; }))
        CHECK(px == 0xFF336699u);
}

// 3.0.27-beta.44 (gef_fild10, pay_fild10: the makers' border #323232, not black - a thin dark line along the seam of
// two next maps): the makers' border of a next map (outskirts::makersBorderOf) - its picture as it is too; the same
// colour elsewhere on it (a shade painted on its land) kept
TEST(far_tiles_the_makers_dark_border_untinted) {
    gnd::Ground g = plainGround(40, 40, 0xFFFFFFFFu);
    gnd::Surface grey = g.surfaces[0];
    grey.color = 0xFF323232u;
    g.surfaces.push_back(grey);
    for (int y = 0; y < 40; ++y) g.cells[size_t(y * 40 + 1)].top = 1;  // its second column
    for (int y = 18; y < 22; ++y)
        for (int x = 18; x < 22; ++x) g.cells[size_t(y * 40 + x)].top = 1;
    const std::vector<std::vector<uint32_t>> levels = {std::vector<uint32_t>(4, 0xFF336699u)};
    const std::vector<fartiles::Source> sources = {sourceOf(g, 0, 0, levels, 2)};
    for (const uint32_t px : fartiles::bake(sources, 0, 0, 4, 8, [](float, float) { return 0xFF00FF00u; }))
        CHECK(px == 0xFF336699u);
    for (const uint32_t px : fartiles::bake(sources, 19, 19, 1, 2, [](float, float) { return 0xFF00FF00u; }))
        CHECK(channel(px, 2) < 0x40);
}

// past their edge (a hole of the sheet, the ring's land), or on a cell of theirs with no picture (their outer rows
// none, the makers' black past healFiller's reach - cmd_fild06/07's seam a brown line), within kReachOut the nearest
// cell of theirs with one, its picture mirrored a cell over (prepare) - no line of the plain colour in their land
TEST(far_tiles_their_nearest_cell_past_their_edge_and_over_none) {
    gnd::Ground g = plainGround(4, 4);
    gnd::Surface blue = g.surfaces[0];
    blue.texture = 1;
    g.surfaces.push_back(blue);
    g.textures.push_back("b.bmp");
    for (int y = 0; y < 4; ++y) g.cells[size_t(y) * 4 + 3].top = 1;  // the east column blue, the rest red
    g.cells[size_t(2) * 4 + 1].top = -1;                               // a cell of no top in the red
    const std::vector<std::vector<uint32_t>> red = {std::vector<uint32_t>(4, 0xFFFF0000u)};
    const std::vector<std::vector<uint32_t>> bl = {std::vector<uint32_t>(4, 0xFF0000FFu)};
    fartiles::Source s = sourceOf(g, 0, 0, red, 2);
    s.textures.push_back(fartiles::Texture{2, 2, &bl});
    fartiles::prepare(s);
    const std::vector<fartiles::Source> sources = {s};
    const auto green = [](float, float) { return 0xFF00FF00u; };
    // a chunk of 32 cells from x 0, 32 texels a side: texel i at x = i 32 / 31
    const std::vector<uint32_t> t = fartiles::bake(sources, 0, 0, 32, 32, green);
    const auto at = [&t](int i, int j) { return t[size_t(j) * 32 + size_t(i)]; };
    CHECK(at(3, 1) == 0xFF0000FFu);   // x 3.10: the blue column
    CHECK(at(4, 1) == 0xFF0000FFu);   // x 4.13: past the edge - the blue column, mirrored
    CHECK(at(5, 1) == 0xFF0000FFu);   // x 5.16: two cells past it, the same
    CHECK(at(2, 2) == 0xFFFF0000u);   // (2.06, 2.06): the red beside the cell of no top
    CHECK(at(1, 2) == 0xFFFF0000u);   // (1.03, 2.06): on it - its nearest, red
    CHECK(at(31, 1) == 0xFF00FF00u);  // x 32: past the reach - the plain colour
}

// the picture's level by its texels a tile's texel takes in: a checker sampled whole 2 to 1 is its grey level
TEST(far_tiles_a_pictures_level_by_the_texels_a_cell) {
    const gnd::Ground g = plainGround(4, 4);
    std::vector<uint32_t> checker(16);
    for (int k = 0; k < 16; ++k) checker[size_t(k)] = ((k & 1) ^ ((k >> 2) & 1)) ? 0xFFFFFFFFu : 0xFF000000u;
    const std::vector<std::vector<uint32_t>> levels = {checker, std::vector<uint32_t>(4, 0xFF808080u),
                                                       std::vector<uint32_t>(1, 0xFF808080u)};
    const std::vector<fartiles::Source> sources = {sourceOf(g, 0, 0, levels, 4)};
    const auto none = [](float, float) { return 0xFF00FF00u; };
    // 8 texels over 4 cells: some 2 of the picture's 4 a cell to each - its level 1
    for (const uint32_t px : fartiles::bake(sources, 0, 0, 4, 8, none)) CHECK(std::abs(channel(px, 0) - 128) <= 2);
    // 16 over 4: about one to one - its level 0, the checker
    int far = 0;
    for (const uint32_t px : fartiles::bake(sources, 0, 0, 4, 16, none))
        far += std::abs(channel(px, 0) - 128) > 64 ? 1 : 0;
    CHECK(far > 0);
}

// a tile's levels down to 1 x 1, each texel the mean of the four under it
TEST(far_tiles_levels_halve_by_means) {
    std::vector<uint32_t> whole(16, 0xFF000000u);
    whole[0] = whole[1] = whole[4] = whole[5] = 0xFFFFFFFFu;  // the top left 2 x 2 white
    const std::vector<std::vector<uint32_t>> l = fartiles::levelsOf(whole, 4);
    CHECK(l.size() == 3);
    CHECK(l[0] == whole && l[1].size() == 4 && l[2].size() == 1);
    CHECK(l[1][0] == 0xFFFFFFFFu && l[1][1] == 0xFF000000u);
    CHECK(std::abs(channel(l[2][0], 0) - 64) <= 1 && (l[2][0] >> 24) == 0xFFu);
}
