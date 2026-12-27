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
