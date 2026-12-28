#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include "core/breath.hpp"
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

// 3.0.25-beta.13 (the owner 9.12 «Зимние мелочи: сосульки по карнизам ... пар изо рта на морозе»): the icicles along
// the eaves (core/garlands Icicle, the file's places) and the breath's puffs (core/breath, the world's) in the same
// list - kind 3 an icicle from its root down to its tip, kind 4 a puff

TEST(holiday_sprites_an_icicle_hangs_from_its_root) {
    std::vector<garlands::Icicle> icicles(1);
    icicles[0].x = 0.0f, icicles[0].y = 0.0f, icicles[0].z = 100.0f;
    icicles[0].length = 2.0f, icicles[0].width = 0.4f, icicles[0].phase = 0.25f;
    holiday_sprites::Winter winter;
    winter.icicles = &icicles;
    auto day = std::make_unique<holiday_sprites::Frame>();
    holiday_sprites::build(viewOf(false), {}, winter, 0.0f, 10.0, 0.0f, *day);
    CHECK(day->count == 1 && day->icicles == 1 && day->bulbs == 0);
    const float(*d)[4] = day->data;
    CHECK(std::fabs(d[0][0] - 400.5f) < 0.01f && std::fabs(d[0][1] - 300.5f) < 0.01f);  // its root
    CHECK(std::fabs(d[0][2] - 2.0f) < 0.01f);    // 0.4 wide at 100 away: 2 pixels
    CHECK(std::fabs(d[0][3] - 100.0f) < 0.01f);  // hidden behind what is nearer
    CHECK(d[1][0] == 3.0f);
    CHECK(std::fabs(d[1][1]) < 0.01f && std::fabs(d[1][2] - 10.0f) < 0.01f);  // its tip 10 pixels down
    CHECK(d[1][3] == 1.0f);                        // all of it (the game's view: none faded)
    CHECK(d[2][2] >= d[2][0] && d[2][2] > 0.5f);  // ice: white, a little blue
    CHECK(d[2][3] < 0.0f);                         // no glint on it now (its phase's moment is another)
    auto night = std::make_unique<holiday_sprites::Frame>();
    holiday_sprites::build(viewOf(false), {}, winter, 1.0f, 10.0, 0.0f, *night);
    CHECK(night->count == 1 && night->data[2][2] < d[2][2]);  // dimmer at night
    CHECK(day->y1 >= 310.5f && day->y0 <= 300.5f);              // the quads cover it down to its tip
    // its glint's moment: 10 seconds a third of kGlintEvery - a phase of two thirds starts it now, a little more
    // runs it on down
    icicles[0].phase = 1.0f - 10.0f / holiday_sprites::kGlintEvery + holiday_sprites::kGlintShare * 0.5f;
    holiday_sprites::build(viewOf(false), {}, winter, 0.0f, 10.0, 0.0f, *day);
    CHECK(day->count == 1 && std::fabs(day->data[2][3] - 0.5f) < 0.01f);
}

TEST(holiday_sprites_no_icicle_smaller_than_a_pixel) {
    std::vector<garlands::Icicle> icicles(2);
    icicles[0].z = 3000.0f;  // 2 long, 3000 away: a third of a pixel
    icicles[0].length = 2.0f;
    icicles[1].z = -40.0f;  // behind the eye
    holiday_sprites::Winter winter;
    winter.icicles = &icicles;
    auto out = std::make_unique<holiday_sprites::Frame>();
    holiday_sprites::build(viewOf(false), {}, winter, 0.0f, 10.0, 0.0f, *out);
    CHECK(out->count == 0);
}

TEST(holiday_sprites_the_nearest_icicles_first) {
    // more icicles in sight than the list holds: the nearest kept (the far ones the smallest)
    std::vector<garlands::Icicle> icicles(20000);
    for (size_t i = 0; i < icicles.size(); ++i) {
        icicles[i].x = float(i % 100) - 50.0f;
        icicles[i].z = 1000.0f - float(i) * 0.04f;  // the last the nearest
        icicles[i].length = 3.0f;
    }
    holiday_sprites::Winter winter;
    winter.icicles = &icicles;
    auto out = std::make_unique<holiday_sprites::Frame>();
    holiday_sprites::build(viewOf(false), {}, winter, 0.0f, 10.0, 0.0f, *out);
    CHECK(out->count <= holiday_sprites::kMost && out->icicles > 1000);
    float farthest = 0.0f;
    bool nearest = false;
    for (size_t i = 0; i < out->count; ++i) {
        farthest = std::max(farthest, out->data[3 * i][3]);
        nearest = nearest || out->data[3 * i][3] < 201.0f;
    }
    CHECK(nearest && farthest < 700.0f);
    // Direct3D 11's level 10 cards: the list's texture 8192 wide at most
    CHECK(holiday_sprites::kMost * 3 <= 8192);
}

TEST(holiday_sprites_a_puff_of_breath) {
    std::vector<breath::Puff> puffs(1);
    puffs[0].x = 0.0f, puffs[0].y = -10.0f, puffs[0].z = 100.0f;
    puffs[0].born = 9.5f, puffs[0].size = 20.0f, puffs[0].pull = 6.0f, puffs[0].seed = 0.3f;
    holiday_sprites::Winter winter;
    winter.puffs = &puffs;
    auto out = std::make_unique<holiday_sprites::Frame>();
    holiday_sprites::build(viewOf(false), {}, winter, 0.0f, 10.0, 0.0f, *out);
    CHECK(out->count == 1 && out->puffs == 1);
    breath::PuffNow now;
    CHECK(breath::puffAt(puffs[0], 10.0f, now));
    const float(*d)[4] = out->data;
    CHECK(std::fabs(d[0][0] - (now.x / now.z * 500.0f + 400.5f)) < 0.01f);
    CHECK(std::fabs(d[0][1] - (now.y / now.z * 500.0f + 300.5f)) < 0.01f);
    CHECK(std::fabs(d[0][2] - now.radius * 500.0f / now.z) < 0.01f);
    CHECK(std::fabs(d[0][3] - (now.z - 6.0f)) < 0.01f);  // before its character's sprite (drawn nearer than it is)
    CHECK(d[1][0] == 4.0f && std::fabs(d[1][1] - 0.3f) < 1e-4f && std::fabs(d[1][3] - now.thick) < 1e-4f);
    // q.z: the way it goes on the screen (radians) - none pushed out nor drifting: up as it rises
    CHECK(std::fabs(d[1][2] - -1.5707964f) < 0.05f);
    // pushed out to the right: right and a little up
    puffs[0].sideX = 1.0f;
    holiday_sprites::build(viewOf(false), {}, winter, 0.0f, 10.0, 0.0f, *out);
    CHECK(out->count == 1 && std::cos(out->data[1][2]) > 0.5f && std::sin(out->data[1][2]) < 0.0f);
    puffs[0].sideX = 0.0f;
    CHECK(d[2][0] > 0.5f && d[2][2] >= d[2][0]);  // white, a little cold
    // not breathed out yet, or gone: none
    puffs[0].born = 10.5f;
    holiday_sprites::build(viewOf(false), {}, winter, 0.0f, 10.0, 0.0f, *out);
    CHECK(out->count == 0);
    puffs[0].born = 10.0f - breath::kLife - 0.1f;
    holiday_sprites::build(viewOf(false), {}, winter, 0.0f, 10.0, 0.0f, *out);
    CHECK(out->count == 0);
}

TEST(holiday_sprites_puffs_before_the_lights) {
    // the list full of bulbs: the breath still in it
    std::vector<garlands::Bulb> bulbs(5000);
    for (size_t i = 0; i < bulbs.size(); ++i) bulbs[i].x = float(i % 50) - 25.0f, bulbs[i].z = 200.0f + float(i / 50);
    std::vector<breath::Puff> puffs(1);
    puffs[0].z = 100.0f, puffs[0].born = 9.8f;
    holiday_sprites::Winter winter;
    winter.puffs = &puffs;
    auto out = std::make_unique<holiday_sprites::Frame>();
    holiday_sprites::build(viewOf(false), bulbs, winter, 1.0f, 10.0, 0.0f, *out);
    CHECK(out->puffs == 1 && out->count <= holiday_sprites::kMost);
}

// 3.0.28-beta.17: thousands of icicles left out by their roots alone - all those in sight there still:
// by the plain rule, over places round the screen's edges, near and far
TEST(holiday_sprites_no_icicle_in_sight_left_out) {
    uint32_t seed = 11;
    const auto next = [&seed](float a, float b) {
        seed = seed * 1664525u + 1013904223u;
        return a + (b - a) * float(seed >> 8) / 16777216.0f;
    };
    const holiday_sprites::View v = viewOf(false);
    auto out = std::make_unique<holiday_sprites::Frame>();
    size_t in = 0;
    bool same = true;
    for (int round = 0; round < 40; ++round) {
        std::vector<garlands::Icicle> icicles(400);
        unsigned plain = 0;
        for (garlands::Icicle& i : icicles) {
            i.z = round % 4 ? next(60.0f, 900.0f) : next(-5.0f, 60.0f);
            const float edge = next(0.7f, 1.4f) * (next(0.0f, 1.0f) < 0.5f ? -1.0f : 1.0f);
            const bool byX = next(0.0f, 1.0f) < 0.5f;
            i.x = i.z * 0.8f * (byX ? edge : next(-1.0f, 1.0f));
            i.y = i.z * 0.6f * (byX ? next(-1.0f, 1.0f) : edge);
            i.length = next(0.5f, 4.0f);
            if (i.z < 2.0f) continue;  // behind the eye
            const float sx = i.x / i.z * 500.0f + 400.5f, sy = i.y / i.z * 500.0f + 300.5f;
            const float span = i.length / i.z * 500.0f, half = 0.5f * span + 4.0f;
            const float mid = sy + 0.5f * span;
            plain += span >= 1.5f && sx >= -half && mid >= -half && sx <= 800.0f + half && mid <= 600.0f + half;
        }
        holiday_sprites::Winter winter;
        winter.icicles = &icicles;
        holiday_sprites::build(v, {}, winter, 0.0f, 10.0, 0.0f, *out);
        // the quad's own reach is a little less than the first look's: some at the very edge not drawn
        same = same && out->icicles <= plain && out->icicles + 12 >= plain;
        in += out->icicles;
    }
    CHECK(same);
    CHECK(in > 2000);
}

// 3.0.28-beta.28: the runs out of sight left out whole - the list as if each had been looked at
TEST(holiday_sprites_runs_leave_out_nothing_in_sight) {
    uint32_t seed = 7;
    const auto next = [&seed](float span) {
        seed = seed * 1664525u + 1013904223u;
        return (float(seed >> 8) / 16777216.0f - 0.5f) * span;
    };
    std::vector<garlands::Bulb> bulbs;
    std::vector<garlands::Icicle> icicles;
    for (int eave = 0; eave < 60; ++eave) {
        const float x = next(1600), y = next(200), z = next(2600), along = next(6.28f);
        for (int k = 0; k < 40; ++k) {
            garlands::Bulb b;
            b.x = x + float(k) * 3.0f * std::cos(along), b.y = y, b.z = z + float(k) * 3.0f * std::sin(along);
            bulbs.push_back(b);
            garlands::Icicle i;
            i.x = b.x, i.y = y, i.z = b.z, i.length = 2.0f + next(2.0f);
            icicles.push_back(i);
        }
    }
    auto all = std::make_unique<holiday_sprites::Frame>(), one = std::make_unique<holiday_sprites::Frame>();
    for (const bool wide : {false, true}) {
        const holiday_sprites::View v = viewOf(wide);
        holiday_sprites::Winter winter;
        winter.icicles = &icicles;
        holiday_sprites::build(v, bulbs, winter, 0.5f, 10.0, 0.0f, *all);
        // each by itself: a run of one, told by its own ball - and by the check a thing had before the runs
        unsigned bulbsSeen = 0, iciclesSeen = 0;
        const camera::Projection& p = v.proj;
        const auto inside = [&](float x, float y, float z) {
            return z > p.nearZ + 1.0f && std::fabs(x / z) * p.f0 < 400.0f && std::fabs(y / z) * p.f1 < 300.0f;
        };
        for (const garlands::Bulb& b : bulbs) bulbsSeen += inside(b.x, b.y, b.z) && (!wide || b.z < 999.0f);
        for (const garlands::Icicle& i : icicles)
            iciclesSeen += inside(i.x, i.y, i.z) && i.length * p.f1 / i.z > 1.6f && (!wide || i.z < 699.0f);
        CHECK(bulbsSeen > 20 && iciclesSeen > 20);
        CHECK(all->bulbs >= bulbsSeen && all->icicles >= iciclesSeen);
    }
    // another list at the same place in memory: its own runs
    const unsigned before = all->bulbs;
    for (garlands::Bulb& b : bulbs) b.x = 0.0f, b.y = 0.0f, b.z = 100.0f;
    holiday_sprites::build(viewOf(true), bulbs, 0.5f, 10.0, 0.0f, *one);
    CHECK(one->bulbs > before);
}
