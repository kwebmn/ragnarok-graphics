#include "core/snow_light.hpp"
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
    CHECK(snowlight::frostOf(0.25f, 1.0f, 1.0f) > 0.6f);
    CHECK(snowlight::frostOf(0.02f, 1.0f, 1.0f) == 0.0f);  // upright: a green banner
    CHECK(snowlight::frostOf(0.25f, 0.0f, 1.0f) == 0.0f);  // not green: a wall
    CHECK(snowlight::frostOf(0.25f, 1.0f, 0.0f) == 0.0f);  // on the ground: grass by its own rule
}

// Over a roof's ridge the snow ends ragged: at one slope some of it holds, some not; level all, upright none
TEST(snow_light_a_roofs_snow_ends_ragged) {
    CHECK(snowlight::roofHoldOf(0.9f, 0.9f, -0.5f) == 1.0f);
    CHECK(snowlight::roofHoldOf(0.1f, 0.1f, 0.5f) == 0.0f);
    CHECK(snowlight::roofHoldOf(0.15f, 0.8f, 0.4f) > snowlight::roofHoldOf(0.15f, 0.8f, -0.4f) + 0.4f);
}

// Payon's houses stand on turf: its bank (0.17-0.5 up, 0-5 over the ground) is white as its top is
TEST(snow_light_a_turfed_bank_is_under_the_snow) {
    for (const float up : {0.18f, 0.33f, 0.5f}) CHECK(snowlight::turfOf(0.40f, 0.42f, 0.16f, up, 1.0f) > 0.6f);
    CHECK(snowlight::turfOf(0.41f, 0.29f, 0.24f, 0.3f, 3.0f) == 0.0f);  // wood
    CHECK(snowlight::turfOf(0.55f, 0.50f, 0.41f, 0.3f, 3.0f) < 0.1f);    // thatch
    CHECK(snowlight::turfOf(0.243f, 0.231f, 0.133f, 0.3f, 3.0f) > 0.6f);  // turf in the shade
    CHECK(snowlight::turfOf(0.50f, 0.50f, 0.50f, 0.3f, 3.0f) == 0.0f);  // stone
    CHECK(snowlight::turfOf(0.40f, 0.42f, 0.16f, 0.02f, 3.0f) == 0.0f);  // upright: a hedge, a banner
    CHECK(snowlight::turfOf(0.40f, 0.42f, 0.16f, 0.3f, 0.0f) == 0.0f);   // the ground itself
    CHECK(snowlight::turfOf(0.40f, 0.42f, 0.16f, 0.3f, 20.0f) == 0.0f);  // a roof, a crown
}
