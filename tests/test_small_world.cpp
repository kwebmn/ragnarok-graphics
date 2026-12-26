#include <cmath>

#include "core/small_world.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {
bool near(double a, double b, double by) { return std::fabs(a - b) <= by; }
// A depth as the game's projection makes it: near 10, far 1500
float depthOf(double w) { return float(1500.0 / 1490.0 * (1.0 - 10.0 / w)); }
}  // namespace

// 3.0.27-beta.72 (F175): the super-light mode's half on both renderers; the slider's share and the battery saver's 75 %
// are Direct3D 11's, as their hints say
TEST(small_world_share_by_the_modes) {
    Config c;
    const light::Overrides none = light::overridesOf(c, false);
    CHECK_EQ(smallworld::shareOf(100, none, true), 1.0);
    CHECK_EQ(smallworld::shareOf(100, none, false), 1.0);
    CHECK_EQ(smallworld::shareOf(75, none, false), 1.0);
    CHECK_EQ(smallworld::shareOf(75, none, true), 0.75);
    c.batterySaver = true;
    const light::Overrides battery = light::overridesOf(c, true);
    CHECK_EQ(smallworld::shareOf(100, battery, true), 0.75);
    CHECK_EQ(smallworld::shareOf(100, battery, false), 1.0);
    CHECK_EQ(smallworld::shareOf(60, battery, true), 0.6);
    CHECK_EQ(smallworld::shareOf(60, battery, false), 1.0);
    c.superLight = true;
    const light::Overrides both = light::overridesOf(c, true);
    CHECK_EQ(smallworld::shareOf(100, both, true), 0.5);
    CHECK_EQ(smallworld::shareOf(100, both, false), 0.5);
    c.batterySaver = false;
    CHECK_EQ(smallworld::shareOf(100, light::overridesOf(c, false), false), 0.5);
}

TEST(small_world_wanted_where_nothing_else_sizes_it) {
    CHECK(smallworld::wanted(0.5, false, 1, 1920, 1080));
    CHECK(!smallworld::wanted(0.5, true, 1, 1920, 1080));   // DLSS's or TAA's own
    CHECK(!smallworld::wanted(0.5, false, 4, 1920, 1080));  // MSAA
    CHECK(!smallworld::wanted(1.0, false, 1, 1920, 1080));
    CHECK(!smallworld::wanted(0.5, false, 1, 0, 1080));
    CHECK(!smallworld::wanted(0.5, false, 1, 1920, 0));
    CHECK(!smallworld::wanted(0.9, false, 1, 1920, 5));  // a row's worth less than one
    CHECK(!smallworld::wanted(0.9, false, 1, 5, 1920));  // a column's
}

TEST(small_world_size_loses_no_row) {
    const smallworld::Size half = smallworld::sizeOf(1920, 1080, 0.5);
    CHECK_EQ(half.width, 960);
    CHECK_EQ(half.height, 540);
    const smallworld::Size odd = smallworld::sizeOf(1601, 863, 0.5);
    CHECK_EQ(odd.width, 801);
    CHECK_EQ(odd.height, 432);
    const smallworld::Size fifths = smallworld::sizeOf(1000, 1005, 0.6);  // 0.6 is not whole in binary
    CHECK_EQ(fifths.width, 600);
    CHECK_EQ(fifths.height, 603);
}

// Level ground seen slanting: its depth is even over the picture - the pixel's is the ground's own to the last bits, so
// a round shadow lying on it is not striped
TEST(small_world_ground_keeps_its_depth) {
    const float at = depthOf(420.0), along = 3e-5f, down = -2.1e-4f;
    const float z[4] = {at, at + along, at + down, at + along + down};
    for (float fy : {0.25f, 0.75f, 0.1f})
        for (float fx : {0.25f, 0.75f, 0.9f}) {
            const smallworld::Pixel p = smallworld::pixelOf(z, fx, fy);
            CHECK(near(p.z, at + along * fx + down * fy, 2e-7));
            CHECK(near(p.w[0], (1 - fx) * (1 - fy), 1e-6));
            CHECK(near(p.w[1], fx * (1 - fy), 1e-6));
            CHECK(near(p.w[2], (1 - fx) * fy, 1e-6));
            CHECK(near(p.w[3], fx * fy, 1e-6));
        }
}

// Far off, from the eyes: a row of the small picture is 6 % of the way there further than the one under it - ground
// still, no edge
TEST(small_world_ground_seen_along_it) {
    const float z[4] = {depthOf(318.0), depthOf(318.0), depthOf(300.0), depthOf(300.0)};
    CHECK(near(smallworld::pixelOf(z, 0.5f, 0.25f).z, z[0] * 0.75f + z[2] * 0.25f, 1e-7));
}

// A wall before the street: the pixel stands on the one or the other, its colour between them
TEST(small_world_edge_takes_the_nearest_depth) {
    const float wall = depthOf(200.0), street = depthOf(260.0);
    const float z[4] = {wall, street, wall, street};
    CHECK_EQ(smallworld::pixelOf(z, 0.25f, 0.75f).z, wall);
    CHECK_EQ(smallworld::pixelOf(z, 0.75f, 0.75f).z, street);
    CHECK(near(smallworld::pixelOf(z, 0.25f, 0.75f).w[1], 0.0625, 1e-6));
    const float roof[4] = {street, street, wall, wall};
    CHECK_EQ(smallworld::pixelOf(roof, 0.25f, 0.25f).z, street);
    CHECK_EQ(smallworld::pixelOf(roof, 0.75f, 0.75f).z, wall);
}

// A tree before the sky, which is drawn later where nothing has a depth: the sky's pixels stay empty, the tree's take
// none of the empty picture's colour
TEST(small_world_nothing_drawn_gives_no_colour) {
    const float tree = depthOf(150.0);
    const float z[4] = {tree, 1.0f, tree, 1.0f};
    const smallworld::Pixel crown = smallworld::pixelOf(z, 0.25f, 0.25f);
    CHECK_EQ(crown.z, tree);
    CHECK(near(crown.w[0], 0.75, 1e-6));
    CHECK_EQ(crown.w[1], 0.0f);
    CHECK(near(crown.w[2], 0.25, 1e-6));
    CHECK_EQ(crown.w[3], 0.0f);
    const smallworld::Pixel sky = smallworld::pixelOf(z, 0.75f, 0.25f);
    CHECK_EQ(sky.z, 1.0f);
    CHECK_EQ(sky.w[1], 1.0f);
    CHECK_EQ(sky.w[0] + sky.w[2] + sky.w[3], 0.0f);
    CHECK_EQ(smallworld::pixelOf(z, 0.75f, 0.75f).w[3], 1.0f);
}
