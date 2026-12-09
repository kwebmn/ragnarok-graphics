#include <cmath>
#include <memory>
#include <vector>

#include "core/holiday.hpp"
#include "core/holiday_sprites.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.25-beta.6 (the seasons page's 21, 23): the garlands' bulbs and the fireworks' sparks turned to the screen for
// holiday_vs/holiday_ps - three float4s each

namespace {

const float kIdentity[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};  // the view's axes the world's, at its middle

holiday_sprites::View viewOf(bool wide) {
    holiday_sprites::View v;
    v.viewToWorld = kIdentity;
    v.proj.f0 = v.proj.f1 = 500.0f;
    v.proj.cx = 400.0f;
    v.proj.cy = 300.0f;
    v.proj.nearZ = 1.0f;
    v.proj.farZ = 4000.0f;
    v.width = 800;
    v.height = 600;
    v.wide = wide;
    v.axes = map::Axes{1, 1, 1};
    return v;
}

}  // namespace

TEST(holiday_sprites_a_bulb_ahead_on_the_screen) {
    std::vector<garlands::Bulb> bulbs(1);
    bulbs[0].x = 0.0f, bulbs[0].y = 0.0f, bulbs[0].z = 100.0f;
    bulbs[0].colour = 1;
    auto out = std::make_unique<holiday_sprites::Frame>();
    holiday_sprites::build(viewOf(false), bulbs, 1.0f, 10.0, 0.0f, *out);
    CHECK(out->count == 1 && out->bulbs == 1 && out->sparks == 0);
    const float(*d)[4] = out->data;
    CHECK(std::fabs(d[0][0] - 400.5f) < 0.01f && std::fabs(d[0][1] - 300.5f) < 0.01f);
    CHECK(std::fabs(d[0][3] - 100.0f) < 0.01f);  // its depth: hidden behind what is nearer
    CHECK(d[0][2] >= 1.0f);
    CHECK(d[1][0] == 0.0f && d[1][3] > 0.0f);  // a bulb, lit
    CHECK(d[2][0] > d[2][1] && d[2][0] > d[2][2]);  // red
    CHECK(out->x0 < 400.5f && out->x1 > 400.5f && out->y0 < 300.5f && out->y1 > 300.5f);
}

TEST(holiday_sprites_none_behind_or_off_the_screen) {
    std::vector<garlands::Bulb> bulbs(2);
    bulbs[0].z = -50.0f;                     // behind the eye
    bulbs[1].x = 5000.0f, bulbs[1].z = 100.0f;  // far off to the side
    auto out = std::make_unique<holiday_sprites::Frame>();
    holiday_sprites::build(viewOf(false), bulbs, 0.0f, 10.0, 0.0f, *out);
    CHECK(out->count == 0);
    // the axes not known: no bulbs (their places are the file's)
    holiday_sprites::View v = viewOf(false);
    v.axes = map::Axes{};
    bulbs[0].z = 100.0f;
    holiday_sprites::build(v, bulbs, 0.0f, 10.0, 0.0f, *out);
    CHECK(out->count == 0);
}

TEST(holiday_sprites_fireworks_on_the_games_view) {
    // the game's view looks down: the show over the picture by the bursts' own places on it, nothing in front of it
    double at = 0.0;
    std::vector<holiday::Burst> bursts;
    for (at = 1000.0; at < 1100.0 && bursts.empty(); at += 0.25) bursts = holiday::burstsAt(at, 1.0f);
    CHECK(!bursts.empty());
    auto out = std::make_unique<holiday_sprites::Frame>();
    holiday_sprites::build(viewOf(false), {}, 1.0f, at - 0.25, 1.0f, *out);
    CHECK(out->sparks > 0 && out->count == out->sparks);
    for (size_t i = 0; i < out->count; ++i) {
        CHECK(out->data[3 * i][3] == 0.0f);  // no depth: over everything
        CHECK(out->data[3 * i + 1][0] >= 1.0f);  // a spark or a flash
        CHECK(out->data[3 * i][0] > -200.0f && out->data[3 * i][0] < 1000.0f);
    }
}

TEST(holiday_sprites_a_bounded_number) {
    std::vector<garlands::Bulb> bulbs(5000);
    for (size_t i = 0; i < bulbs.size(); ++i) bulbs[i].x = float(i % 50) - 25.0f, bulbs[i].z = 200.0f + float(i / 50);
    auto out = std::make_unique<holiday_sprites::Frame>();
    holiday_sprites::build(viewOf(false), bulbs, 1.0f, 10.0, 0.0f, *out);
    CHECK(out->count <= holiday_sprites::kMost && out->count > 500);
}
