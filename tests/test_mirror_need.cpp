// 3.0.28-beta.25: what the water's mirror and the torches' shadows need of the world (core/mirror_need)
#include "core/mirror_need.hpp"
#include "test.hpp"

using namespace uagfx;
using mirrorneed::Mirror;

namespace {
// an eye at (0, -20, 0) looking along +z, level; the game's up is -y, its view's y down
const float kEye[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, -20, 0};
struct Thing {
    uint32_t count, texture;
    bool alphaTest;
    float ref;
};
bool shows(const Mirror& m, float x, float y, float z, float half = 5) {
    const float lo[3] = {x - half, y - half, z - half}, hi[3] = {x + half, y + half, z + half};
    return mirrorneed::shows(m, lo, hi);
}
}  // namespace

TEST(mirror_need_what_is_turned_over_the_water_in_sight) {
    Mirror m;
    CHECK(mirrorneed::make(kEye, 800, 600, 0.0f, 1.0f, m));
    CHECK(shows(m, 0, -10, 300));    // a house ahead
    CHECK(!shows(m, 0, -10, -300));  // behind
    CHECK(!shows(m, 900, -10, 300));  // far aside
    CHECK(!shows(m, 0, 40, 300));    // under the water
    // the thing itself above the picture's top, its reflection within it or below: by the reflection it is told
    const camera::Projection p = camera::projectionFor(800, 600);
    const float down = 300.0f * (600.0f - p.cy) / p.f1;  // the picture's bottom at 300
    CHECK(!shows(m, 0, -(down + 20.0f), 300));  // turned over: under the picture's bottom
}

TEST(mirror_need_a_margin_for_the_camera_turned) {
    Mirror tight, wide;
    CHECK(mirrorneed::make(kEye, 800, 600, 0.0f, 1.0f, tight));
    CHECK(mirrorneed::make(kEye, 800, 600, 0.0f, mirrorneed::kMargin, wide));
    const camera::Projection p = camera::projectionFor(800, 600);
    const float edge = 300.0f * (800.0f - p.cx) / p.f0;
    CHECK(!shows(tight, edge * 1.12f, -5, 300, 1));
    CHECK(shows(wide, edge * 1.12f, -5, 300, 1));
}

TEST(mirror_need_by_a_light) {
    mirrorneed::Need n;
    CHECK(n.none());
    n.lights.push_back({{0, -20, -300}, 80});
    CHECK(!n.none());
    const float lo[3] = {90, -30, -310}, hi[3] = {110, -10, -290};
    const float far[3] = {400, -30, -310}, farHi[3] = {410, -10, -290};
    CHECK(n.wants(lo, hi));  // behind the camera, but it casts
    CHECK(!n.wants(far, farHi));
}

TEST(mirror_need_water_told_by_the_card) {
    mirrorneed::WaterSeen w;
    CHECK(!w.lately());  // none yet
    for (int k = 0; k < 2000; ++k) w.drawn(true), w.told(false), w.frame();
    CHECK(!w.lately());  // drawn, but behind the houses
    w.told(true);
    CHECK(w.lately());
    for (uint32_t k = 0; k < mirrorneed::kWaterFrames; ++k) w.frame();
    CHECK(w.lately());
    w.frame();
    CHECK(!w.lately());
    w.drawn(false);  // no way to ask: by the draw
    CHECK(w.lately());
}

TEST(mirror_need_draws_joined_in_their_order) {
    const std::vector<Thing> all = {{3, 7, false, 0.5f}, {6, 7, false, 0.5f}, {9, 8, false, 0.5f},
                                    {3, 7, true, 0.5f},  {3, 7, false, 0.5f}};
    const auto d = mirrorneed::drawsOf(all, {0, 1, 2, 3, 4});
    CHECK(d.size() == 4);
    CHECK(d[0].first == 0 && d[0].count == 9 && d[0].of == 0);
    CHECK(d[1].first == 9 && d[1].count == 9 && d[1].of == 2);
    CHECK(d[3].first == 21 && d[3].count == 3 && d[3].of == 4);
    const auto left = mirrorneed::drawsOf(all, {0, 4});  // what stood between them left out: side by side now
    CHECK(left.size() == 1 && left[0].count == 6);
    CHECK(mirrorneed::drawsOf(all, {}).empty());
}
