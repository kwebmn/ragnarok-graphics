#include "core/snow_light.hpp"
#include "shader_text.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.28-beta.1: the small pictures the snow's light is taken from cover the whole picture, whatever its size
TEST(snow_light_its_small_pictures_cover_the_whole_picture) {
    for (const auto& s : {snowlight::Size{1496, 843}, {1920, 1080}, {3841, 2161}, {640, 480}, {1, 1}}) {
        const snowlight::Size q = snowlight::quarterOf(s.width, s.height), w = snowlight::wideOf(s.width, s.height);
        CHECK(q.width * 4 >= s.width && q.height * 4 >= s.height);
        CHECK(w.width * 32 >= s.width && w.height * 32 >= s.height);
        CHECK(q.width * 4 < s.width + 4 && w.width * 32 < s.width + 32 + 3);
    }
}

// Alberta's palms: a leaf's hanging tip is frosted, the banners of Prontera and the walls stay as they are
TEST(snow_light_a_hanging_green_leaf_is_frosted) {
    hlsl::Shader s;
    CHECK(s.leafFrost(0.25f, 1.0f) > 0.6f);
    CHECK(s.leafFrost(0.02f, 1.0f) == 0.0f);  // upright: a green banner
    CHECK(s.leafFrost(0.25f, 0.0f) == 0.0f);  // not green: a wall
}

// Over a roof's ridge the snow ends ragged: at one slope some of it holds, some not; level all, upright none
TEST(snow_light_a_roofs_snow_ends_ragged) {
    hlsl::Shader s;
    CHECK(s.roofHold(0.9f, 0.9f, -0.5f) == 1.0f);
    CHECK(s.roofHold(0.1f, 0.1f, 0.5f) == 0.0f);
    CHECK(s.roofHold(0.15f, 0.8f, 0.4f) > s.roofHold(0.15f, 0.8f, -0.4f) + 0.4f);
}

// 3.0.29-beta.67: a roof's edge has its soft line, the little holes between a crown's leaves have none (rings and
// crosses all over the snowed trees)
TEST(snow_light_a_roofs_edge_is_drawn_a_hole_in_the_leaves_is_not) {
    hlsl::Shader s;
    using hlsl::float4;
    const float4 level(0.0f, 0.0f, 0.0f, 0.0f);
    CHECK(s.eaveLine({0.06f, 0.0f, 0.0f, 0.0f}, {0.06f, 0.0f, 0.0f, 0.0f}) > 0.99f);  // the ground beside the roof
    CHECK(s.eaveLine({0.0f, 0.0f, 0.0f, 0.03f}, {0.0f, 0.0f, 0.0f, 0.03f}) > 0.3f);
    CHECK_EQ(s.eaveLine({0.06f, 0.0f, 0.0f, 0.0f}, level), 0.0f);  // the leaves again behind the hole
    CHECK_EQ(s.eaveLine({0.06f, 0.06f, 0.06f, 0.06f}, {0.004f, 0.002f, 0.0f, 0.006f}), 0.0f);
    CHECK(s.eaveLine({0.06f, 0.06f, 0.0f, 0.0f}, {0.0f, 0.06f, 0.0f, 0.0f}) > 0.99f);  // a hole by the crown's edge
    CHECK_EQ(s.eaveLine({0.01f, 0.01f, 0.01f, 0.01f}, {0.06f, 0.06f, 0.06f, 0.06f}), 0.0f);  // no step: a slope
}

// Payon's houses stand on turf: its bank (0.17-0.5 up, 0-5 over the ground) is white as its top is
TEST(snow_light_a_turfed_bank_is_under_the_snow) {
    hlsl::Shader s;
    const hlsl::float3 turf(0.40f, 0.42f, 0.16f);
    for (const float up : {0.18f, 0.33f, 0.5f}) CHECK(s.turfSnow(turf, up, 1.0f) > 0.6f);
    CHECK(s.turfSnow({0.41f, 0.29f, 0.24f}, 0.3f, 3.0f) == 0.0f);      // wood
    CHECK(s.turfSnow({0.55f, 0.50f, 0.41f}, 0.3f, 3.0f) < 0.1f);       // thatch
    CHECK(s.turfSnow({0.243f, 0.231f, 0.133f}, 0.3f, 3.0f) > 0.6f);    // turf in the shade
    CHECK(s.turfSnow({0.50f, 0.50f, 0.50f}, 0.3f, 3.0f) == 0.0f);      // stone
    CHECK(s.turfSnow(turf, 0.02f, 3.0f) == 0.0f);                      // upright: a hedge, a banner
    CHECK(s.turfSnow(turf, 0.3f, 0.0f) == 0.0f);                       // the ground itself
    CHECK(s.turfSnow(turf, 0.3f, 20.0f) == 0.0f);                      // a roof, a crown
}
