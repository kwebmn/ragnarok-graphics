#include "core/map_axes.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.29-beta.90: known from the first frame on every PC (Comodo's vault was not drawn till four torches were seen)
TEST(map_axes_of_the_game_are_known) {
    CHECK(map::kGameAxes.known());  // nothing that needs the map's places is drawn without them
    const map::Point w = map::toWorld(map::kGameAxes, map::Point{10, -5, 20});
    CHECK(w.x == 10.0f && w.y == -5.0f && w.z == 20.0f);
}

TEST(map_axes_turn_a_place_into_the_world_and_back) {
    const map::Axes a{-1, 1, 1};
    const map::Point w = map::toWorld(a, map::Point{10, -5, 20});
    CHECK(w.x == -10.0f && w.y == -5.0f && w.z == 20.0f);
    const map::Point p = map::toWorld(a, w);
    CHECK(p.x == 10.0f && p.y == -5.0f && p.z == 20.0f);
    CHECK(!map::Axes{}.known());
}
