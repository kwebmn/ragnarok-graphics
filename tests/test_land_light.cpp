#include "test.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

#include "core/land_light.hpp"

using namespace uagfx;

namespace {

constexpr float kDry = std::numeric_limits<float>::quiet_NaN();  // no water

// a flat ground, each cell in its own light (0-255) and colour
gnd::Ground lit(int w, int h, const std::function<int(int x, int y)>& light,
                const std::function<uint32_t(int x, int y)>& colour = {}) {
    gnd::Ground g;
    g.width = w, g.height = h;
    g.textures = {"grass.bmp", "BACKSIDE.BMP"};
    for (int k = 0; k < 256; ++k) {
        gnd::Lightmap l{};
        std::fill(l.brightness, l.brightness + 64, uint8_t(k));
        g.lightmaps.push_back(l);
    }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            gnd::Surface s;
            s.texture = 0, s.lightmap = uint32_t(light(x, y)), s.color = colour ? colour(x, y) : 0xFFFFFFFFu;
            gnd::Cell c;
            c.top = int32_t(g.surfaces.size());
            g.surfaces.push_back(s), g.cells.push_back(c);
        }
    return g;
}

int levelAt(const landlight::Field& f, float x, float y) { return int(std::lround(f.at(x, y).light * 255.0f)); }

}  // namespace

// 3.0.27-beta.62 (F150; TestHD 24.12, um_fild03 looking north east: past its edge a square in another light): the
// land past the edges in one light for the whole map, the mean of all its ground: now in that of the ground beside it
TEST(land_light_goes_on_as_the_ground_beside_it) {
    const gnd::Ground g = lit(128, 128, [](int x, int) { return x < 64 ? 240 : 120; });
    const landlight::Field f = landlight::fieldOf(g, {}, kDry, 384);
    CHECK(f.any());
    CHECK(std::abs(levelAt(f, -3.0f, 64.0f) - 240) <= 2);
    CHECK(std::abs(levelAt(f, 131.0f, 64.0f) - 120) <= 2);
    CHECK(std::abs(levelAt(f, 20.0f, -3.0f) - 240) <= 2 && std::abs(levelAt(f, 110.0f, 131.0f) - 120) <= 2);
}

// far off it by all of it, softly: no step from one cell to the next, never past the two sides' own
TEST(land_light_far_off_softly) {
    const gnd::Ground g = lit(128, 128, [](int x, int) { return x < 64 ? 240 : 120; });
    const landlight::Field f = landlight::fieldOf(g, {}, kDry, 384);
    float most = 0.0f;
    for (int y = -380; y < 508; y += 3)
        for (int x = -384; x < 512; ++x) {
            const float a = f.at(float(x), float(y)).light, b = f.at(float(x + 1), float(y)).light;
            const bool past = x < -1 || x > 128 || y < -1 || y > 128;
            if (past) most = std::max(most, std::fabs(a - b));
            CHECK(a > 119.0f / 255.0f && a < 241.0f / 255.0f);
        }
    CHECK(most < 10.0f / 255.0f);  // the ground's own step of 120 in one cell: over fifteen and more
    const int west = levelAt(f, -380.0f, 64.0f), east = levelAt(f, 508.0f, 64.0f);
    CHECK(west < 220 && east > 140 && west >= east);  // each less its own side's there
}

// the light of its lit ground, not the mean of it with the shadows of its trees
TEST(land_light_is_the_lit_grounds) {
    const gnd::Ground g = lit(64, 64, [](int x, int y) { return (x * 7 + y * 3) % 10 < 4 ? 90 : 230; });
    const landlight::Field f = landlight::fieldOf(g, {}, kDry, 64);
    CHECK_EQ(levelAt(f, -3.0f, 30.0f), 230);
    // but a side wholly in a shadow is dark
    const gnd::Ground wood = lit(64, 64, [](int, int y) { return y < 24 ? 90 : 230; });
    CHECK(levelAt(landlight::fieldOf(wood, {}, kDry, 64), 30.0f, -3.0f) < 100);
}

// nor the lightest cells' of it, a patch of snow or sand
TEST(land_light_a_few_bright_patches_left_out) {
    const gnd::Ground g = lit(64, 64, [](int x, int y) { return (x * 7 + y * 3) % 10 < 1 ? 255 : 200; });
    CHECK_EQ(levelAt(landlight::fieldOf(g, {}, kDry, 64), -3.0f, 30.0f), 200);
}

// a block with a cell or two of ground tells little of itself: the most of it by the ground round it
TEST(land_light_a_handful_of_cells_tells_little) {
    const gnd::Ground g = lit(64, 64, [](int x, int) { return x < 8 ? 40 : 200; });
    std::vector<uint8_t> taken(g.cells.size(), 0);
    for (size_t i = 0; i < taken.size(); ++i) taken[i] = i % 64 < 8 && !(i % 64 == 4 && i / 64 % 8 == 3);
    CHECK(levelAt(landlight::fieldOf(g, taken, kDry, 64), 4.0f, 32.0f) > 180);
}

// far off it the ground nearest counts for the most
TEST(land_light_the_nearer_ground_the_more) {
    const gnd::Ground g = lit(128, 128, [](int x, int) { return x < 16 ? 240 : 120; });
    CHECK(levelAt(landlight::fieldOf(g, {}, kDry, 384), -60.0f, 64.0f) > 145);  // 139 by one wide round
}

// its colour with it: the makers' tint of the ground by each edge
TEST(land_light_the_colour_with_it) {
    const gnd::Ground g = lit(
        128, 128, [](int, int) { return 255; }, [](int, int y) { return y < 64 ? 0xFFC0A080u : 0xFFFFFFFFu; });
    const landlight::Field f = landlight::fieldOf(g, {}, kDry, 384);
    const landlight::Look south = f.at(64.0f, -3.0f), north = f.at(64.0f, 131.0f);
    CHECK(std::fabs(south.tint[0] - 192.0f / 255.0f) < 0.02f && std::fabs(south.tint[1] - 160.0f / 255.0f) < 0.02f &&
          std::fabs(south.tint[2] - 128.0f / 255.0f) < 0.02f);
    CHECK(north.tint[0] > 0.98f && north.tint[2] > 0.98f);
}

// what tells nothing: the filler the land takes, what lies under the water, the makers' dark paint, no ground
TEST(land_light_by_dry_ground_alone) {
    gnd::Ground g = lit(64, 64, [](int x, int) { return x < 16 ? 100 : 200; });
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 16; ++x)
            for (float& h : g.cells[size_t(y * 64 + x)].h) h = 30.0f;
    CHECK(std::abs(levelAt(landlight::fieldOf(g, {}, kDry, 64), -3.0f, 32.0f) - 100) <= 2);
    CHECK_EQ(levelAt(landlight::fieldOf(g, {}, 10.0f, 64), -3.0f, 32.0f), 200);  // under its water
    std::vector<uint8_t> taken(g.cells.size(), 0);
    for (size_t i = 0; i < taken.size(); ++i) taken[i] = i % 64 < 16;
    CHECK_EQ(levelAt(landlight::fieldOf(g, taken, kDry, 64), -3.0f, 32.0f), 200);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 16; ++x) g.surfaces[size_t(y * 64 + x)].color = 0xFF202020u;
    CHECK_EQ(levelAt(landlight::fieldOf(g, {}, kDry, 64), -3.0f, 32.0f), 200);  // painted dark
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 16; ++x) {
            g.surfaces[size_t(y * 64 + x)].color = 0xFFFFFFFFu;
            g.surfaces[size_t(y * 64 + x)].texture = 1;
        }
    CHECK_EQ(levelAt(landlight::fieldOf(g, {}, kDry, 64), -3.0f, 32.0f), 200);  // in the filler's picture
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 16; ++x) g.cells[size_t(y * 64 + x)].top = -1;
    CHECK_EQ(levelAt(landlight::fieldOf(g, {}, kDry, 64), -3.0f, 32.0f), 200);
}

// a map painted dark all over is as dark past its edges; one with no dry ground at all tells nothing
TEST(land_light_of_a_dark_map_and_of_a_sea) {
    const gnd::Ground dark = lit(
        64, 64, [](int, int) { return 200; }, [](int, int) { return 0xFF303030u; });
    const landlight::Field f = landlight::fieldOf(dark, {}, kDry, 64);
    CHECK(f.any());
    CHECK(std::fabs(f.at(-3.0f, 32.0f).tint[0] - 48.0f / 255.0f) < 0.01f);
    gnd::Ground sea = lit(64, 64, [](int, int) { return 200; });
    for (gnd::Cell& c : sea.cells)
        for (float& h : c.h) h = 30.0f;
    CHECK(!landlight::fieldOf(sea, {}, 0.0f, 64).any());
    CHECK(!landlight::fieldOf(gnd::Ground{}, {}, kDry, 64).any());
}

// the makers' black outer texels of a lightmap are none of its light
TEST(land_light_by_the_drawn_texels) {
    gnd::Ground g = lit(64, 64, [](int, int) { return 200; });
    for (int k = 0; k < 64; ++k)
        if (k % 8 == 0 || k % 8 == 7 || k < 8 || k >= 56) g.lightmaps[200].brightness[k] = 0;
    CHECK_EQ(levelAt(landlight::fieldOf(g, {}, kDry, 64), -3.0f, 32.0f), 200);
}

// in the near ring the ground beside it is the neighbour's: its light and its colour go on past it
TEST(land_light_past_a_neighbour) {
    const gnd::Ground ours = lit(64, 64, [](int, int) { return 120; });
    const gnd::Ground east = lit(
        64, 64, [](int, int) { return 240; }, [](int, int) { return 0xFF80FF80u; });
    const nearring::Merged m = nearring::merge(ours, {nearring::Piece{&east, 128.0f, 0.0f, 0.0f}});
    const std::vector<float> none(m.g.cells.size() * 4, kDry);
    const landlight::Field f = landlight::fieldOf(m, none, {}, kDry, 384);
    CHECK(std::abs(levelAt(f, 131.0f, 32.0f) - 240) <= 2);
    CHECK(std::fabs(f.at(131.0f, 32.0f).tint[0] - 128.0f / 255.0f) < 0.02f);
    CHECK(std::abs(levelAt(f, -3.0f, 32.0f) - 120) <= 2);
    CHECK(f.at(131.0f, 32.0f).ours < 0.05f && f.at(-3.0f, 32.0f).ours > 0.95f);
    CHECK(f.at(64.0f, -40.0f).ours > 0.2f && f.at(64.0f, -40.0f).ours < 0.8f);
    // the neighbour's ground under its own water: none of it
    std::vector<float> wet = none;
    for (size_t i = 0; i < m.g.cells.size(); ++i)
        if (m.owner[i] == 0)
            for (size_t k = 0; k < 4; ++k) wet[i * 4 + k] = -5.0f;
    CHECK(std::abs(levelAt(landlight::fieldOf(m, wet, {}, kDry, 384), 131.0f, 32.0f) - 120) <= 2);
}

// ... and of both what tells: none of ours the land takes or under our water, none of the neighbours' cells in
// another's light (nearring::Merged::lent) nor in a chasm of theirs
TEST(land_light_in_the_ring_by_dry_ground_alone) {
    gnd::Ground ours = lit(64, 64, [](int x, int) { return x < 16 ? 60 : 120; });
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 16; ++x)
            for (float& h : ours.cells[size_t(y * 64 + x)].h) h = 30.0f;
    const gnd::Ground east = lit(64, 64, [](int x, int) { return x < 48 ? 240 : 100; });
    nearring::Merged m = nearring::merge(ours, {nearring::Piece{&east, 128.0f, 0.0f, 0.0f}});
    const std::vector<float> none(m.g.cells.size() * 4, kDry);
    std::vector<uint8_t> taken(ours.cells.size(), 0), theirs(m.g.cells.size(), 0);
    for (size_t i = 0; i < taken.size(); ++i) taken[i] = i % 64 < 16;
    for (int y = 0; y < m.g.height; ++y)
        for (int x = m.ox + 64 + 48; x < m.g.width; ++x) theirs[size_t(y * m.g.width + x)] = 1;
    const auto west = [&](const std::vector<uint8_t>& t, float level) {
        return levelAt(landlight::fieldOf(m, none, t, level, 384), -3.0f, 32.0f);
    };
    CHECK(std::abs(west({}, kDry) - 60) <= 2);
    CHECK(std::abs(west(taken, kDry) - 120) <= 2);
    CHECK(std::abs(west({}, 10.0f) - 120) <= 2);
    const auto past = [&] { return levelAt(landlight::fieldOf(m, none, {}, kDry, 384), 131.0f, 32.0f); };
    CHECK(std::abs(past() - 100) <= 2);
    m.lent = theirs;
    CHECK(std::abs(past() - 240) <= 2);
    m.lent.clear(), m.pit = theirs;
    CHECK(std::abs(past() - 240) <= 2);
}
