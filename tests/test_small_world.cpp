#include <cmath>

#include "core/config.hpp"
#include "core/small_world.hpp"
#include "shader_text.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {
bool near(double a, double b, double by) { return std::fabs(a - b) <= by; }
// A depth as the game's projection makes it: near 10, far 1500
float depthOf(double w) { return float(1500.0 / 1490.0 * (1.0 - 10.0 / w)); }
// What the whole picture's pixel takes of the small one's four texels round it (small_lift_ps) - z their depths, a b /
// c d, fx and fy how far past the first it lies: its depth, and the four's weights in its colour
struct Pixel {
    float z = 1.0f;
    float w[4] = {0.0f, 0.0f, 0.0f, 0.0f};
};
Pixel pixelOf(const float (&z)[4], float fx, float fy) {
    hlsl::Shader s;
    s.tex0.make(4, 4);
    s.tex1.make(4, 4);
    s.sourceClamp = {4.0f, 4.0f, 0.0f, 0.0f};
    s.footprint = 1.0f;
    const hlsl::float3 colours[4] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f}};
    for (int i = 0; i < 4; ++i) {
        s.tex0.put(1 + i % 2, 1 + i / 2) = {colours[i], 1.0f};
        s.tex1.put(1 + i % 2, 1 + i / 2) = {z[i], 0.0f, 0.0f, 0.0f};
    }
    hlsl::Shader::PresentOut i;
    i.pos = {1.5f + fx, 1.5f + fy, 0.0f, 1.0f};
    const hlsl::Shader::SmallLift out = s.small_lift_ps(i);
    return {out.depth, {out.colour.x, out.colour.y, out.colour.z, 1.0f - out.colour.x - out.colour.y - out.colour.z}};
}
}  // namespace

// 3.0.28-beta.1: the slider, the battery saver's 75 % and the super-light mode's half - the least, on both renderers
TEST(small_world_share_by_the_modes) {
    Config c;
    const light::Overrides none = light::overridesOf(c, false);
    CHECK_EQ(smallworld::shareOf(100, none), 1.0);
    CHECK_EQ(smallworld::shareOf(75, none), 0.75);
    c.batterySaver = true;
    const light::Overrides battery = light::overridesOf(c, true);
    CHECK_EQ(smallworld::shareOf(100, battery), 0.75);
    CHECK_EQ(smallworld::shareOf(60, battery), 0.6);
    c.superLight = true;
    CHECK_EQ(smallworld::shareOf(100, light::overridesOf(c, true)), 0.5);
}

// 3.0.28-beta.1: keep_fps's last step - 75 %, then 50 %, then nothing left; the slider moved by hand is the player's
TEST(small_world_lowered_when_no_effect_is_left) {
    using smallworld::Step;
    smallworld::Cap cap;
    CHECK_EQ(smallworld::drawnScale(100, cap), 100);
    CHECK(smallworld::lower(100, 100, true, 31.0, cap) == Step::Lower);
    CHECK_EQ(smallworld::drawnScale(100, cap), 75);
    CHECK(smallworld::lower(100, 75, true, 24.0, cap) == Step::Lower);
    CHECK_EQ(smallworld::drawnScale(100, cap), 50);
    CHECK(smallworld::lower(100, 50, true, 18.0, cap) == Step::None);
    CHECK_EQ(smallworld::drawnScale(100, cap), 50);
    CHECK_EQ(smallworld::drawnScale(90, cap), 90);
    CHECK(smallworld::lower(90, 90, true, 30.0, cap) == Step::Lower);
    CHECK_EQ(smallworld::drawnScale(90, cap), 75);
    // under DLSS or MSAA the world has a size of its own; the super-light mode draws half already
    smallworld::Cap none;
    CHECK(smallworld::lower(100, 100, false, 31.0, none) == Step::None);
    CHECK(smallworld::lower(100, 50, true, 31.0, none) == Step::None);
    CHECK_EQ(smallworld::drawnScale(100, none), 100);
}

// A softer picture that made nothing faster is not kept - nor tried again this game; on another map it is not judged
TEST(small_world_step_with_no_use_is_taken_back) {
    using smallworld::Step;
    smallworld::Cap cap;
    CHECK(smallworld::lower(100, 100, true, 31.0, cap) == Step::Lower);
    smallworld::Cap other = cap;
    CHECK(smallworld::lower(100, 75, true, 30.5, cap) == Step::Back);
    CHECK_EQ(smallworld::drawnScale(100, cap), 100);
    CHECK(smallworld::lower(100, 100, true, 31.0, cap) == Step::None);
    other.beforeMs = -1;  // another map since
    CHECK(smallworld::lower(100, 75, true, 40.0, other) == Step::Lower);
    CHECK_EQ(smallworld::drawnScale(100, other), 50);
}

TEST(small_world_wanted_where_nothing_else_sizes_it) {
    CHECK_EQ(smallworld::shareOn(0.5, false), 0.5);
    CHECK_EQ(smallworld::shareOn(0.5, true), 1.0);  // 3.0.28-beta.33: no card - making it larger costs more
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
            const Pixel p = pixelOf(z, fx, fy);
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
    CHECK(near(pixelOf(z, 0.5f, 0.25f).z, z[0] * 0.75f + z[2] * 0.25f, 1e-7));
}

// A wall before the street: the pixel stands on the one or the other, its colour between them
TEST(small_world_edge_takes_the_nearest_depth) {
    const float wall = depthOf(200.0), street = depthOf(260.0);
    const float z[4] = {wall, street, wall, street};
    CHECK_EQ(pixelOf(z, 0.25f, 0.75f).z, wall);
    CHECK_EQ(pixelOf(z, 0.75f, 0.75f).z, street);
    CHECK(near(pixelOf(z, 0.25f, 0.75f).w[1], 0.0625, 1e-6));
    const float roof[4] = {street, street, wall, wall};
    CHECK_EQ(pixelOf(roof, 0.25f, 0.25f).z, street);
    CHECK_EQ(pixelOf(roof, 0.75f, 0.75f).z, wall);
}

// A tree before the sky, which is drawn later where nothing has a depth: the sky's pixels stay empty, the tree's take
// none of the empty picture's colour
TEST(small_world_nothing_drawn_gives_no_colour) {
    const float tree = depthOf(150.0);
    const float z[4] = {tree, 1.0f, tree, 1.0f};
    const Pixel crown = pixelOf(z, 0.25f, 0.25f);
    CHECK_EQ(crown.z, tree);
    CHECK(near(crown.w[0], 0.75, 1e-6));
    CHECK_EQ(crown.w[1], 0.0f);
    CHECK(near(crown.w[2], 0.25, 1e-6));
    CHECK_EQ(crown.w[3], 0.0f);
    const Pixel sky = pixelOf(z, 0.75f, 0.25f);
    CHECK_EQ(sky.z, 1.0f);
    CHECK_EQ(sky.w[1], 1.0f);
    CHECK_EQ(sky.w[0] + sky.w[2] + sky.w[3], 0.0f);
    CHECK_EQ(pixelOf(z, 0.75f, 0.75f).w[3], 1.0f);
}
