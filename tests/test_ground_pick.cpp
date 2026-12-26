#include <cmath>
#include <cstdint>
#include <vector>

#include "core/ground_pick.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// uaRO.exe's own: a triangle against the ray (0x40B250, Moller-Trumbore, the distance not bounded) and a cell's two
// triangles (0x42A9A0: corners (x0, h0, z0), (x1, h1, z0), (x0, h2, z1), (x1, h3, z1)), the nearer hit or none.
bool triangle(const float r[6], const float a[3], const float b[3], const float c[3], float& t) {
    const float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    const float p[3] = {e2[2] * r[4] - e2[1] * r[5], e2[0] * r[5] - e2[2] * r[3], e2[1] * r[3] - e2[0] * r[4]};
    const float det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2];
    if (det > -1e-5f && det < 1e-5f) return false;
    const float inv = 1.0f / det;
    const float s[3] = {r[0] - a[0], r[1] - a[1], r[2] - a[2]};
    const float u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) * inv;
    if (u < 0.0f || u > 1.0f) return false;
    const float q[3] = {s[1] * e1[2] - s[2] * e1[1], s[2] * e1[0] - e1[2] * s[0], s[0] * e1[1] - s[1] * e1[0]};
    const float v = (q[0] * r[3] + q[1] * r[4] + q[2] * r[5]) * inv;
    if (v < 0.0f || u + v > 1.0f) return false;
    t = (q[0] * e2[0] + q[1] * e2[1] + q[2] * e2[2]) * inv;
    return true;
}

struct Ground {
    int w, h;
    float size;
    std::vector<float> heights;  // four a cell
    float cell(const float r[6], int x, int z) const {
        const float* hh = &heights[size_t(z * w + x) * 4];
        const float x0 = float(x - w / 2) * size, x1 = float(x - w / 2 + 1) * size;
        const float z0 = float(z - h / 2) * size, z1 = float(z - h / 2 + 1) * size;
        const float v0[3] = {x0, hh[0], z0}, v1[3] = {x1, hh[1], z0}, v2[3] = {x0, hh[2], z1}, v3[3] = {x1, hh[3], z1};
        float best = pick::kNone, t = 0;
        if (triangle(r, v0, v1, v2, t) && t < best) best = t;
        if (triangle(r, v1, v3, v2, t) && t < best) best = t;
        return best;
    }
};

uint32_t g_seed = 12345;
float rnd(float a, float b) {
    g_seed = g_seed * 1664525u + 1013904223u;
    return a + (b - a) * float(g_seed >> 8) / float(1 << 24);
}

}  // namespace

TEST(ground_pick_walk_finds_what_testing_every_cell_finds) {
    // 0.89: thousands of rays - from above the map and from beside it, steep and grazing, a few nearly straight down,
    // some missing the map - the walk's cell is the cell every cell's test finds (or the same distance: a tie).
    for (int map = 0; map < 6; ++map) {
        Ground g{20 + map * 13, 15 + map * 7, map % 2 ? 10.0f : 5.0f, {}};
        g.heights.resize(size_t(g.w * g.h) * 4);
        for (int z = 0; z < g.h; ++z)
            for (int x = 0; x < g.w; ++x)
                for (int k = 0; k < 4; ++k) {  // a rolling ground (corner by corner), a raised cell now and then
                    const float cx = float(x + (k & 1)), cz = float(z + (k >> 1));
                    const float raised = (x * 7 + z * 3) % 23 == 0 ? -30.0f : 0.0f;
                    g.heights[size_t(z * g.w + x) * 4 + size_t(k)] =
                        -8.0f * std::sin(cx * 0.3f) * std::cos(cz * 0.2f) + raised;
                }
        int hits = 0;
        for (int i = 0; i < 2000; ++i) {
            const float spanX = float(g.w) * g.size, spanZ = float(g.h) * g.size;
            float r[6] = {rnd(-0.8f * spanX, 0.8f * spanX), rnd(-300.0f, 100.0f), rnd(-0.8f * spanZ, 0.8f * spanZ),
                          rnd(-1.0f, 1.0f), rnd(-1.0f, 1.0f), rnd(-1.0f, 1.0f)};
            if (i % 50 == 0) r[3] = r[5] = 1e-9f;  // straight down
            if (i % 7 == 0) r[4] = std::fabs(r[4]) + 0.5f;  // down onto the ground
            const float len = std::sqrt(r[3] * r[3] + r[4] * r[4] + r[5] * r[5]);
            for (int k = 3; k < 6; ++k) r[k] /= len;
            int bx = -1, bz = -1;
            float best = pick::kNone;
            for (int z = 0; z < g.h; ++z)
                for (int x = 0; x < g.w; ++x) {
                    const float t = g.cell(r, x, z);
                    if (t < best) {
                        best = t;
                        bx = x;
                        bz = z;
                    }
                }
            int wx = -1, wz = -1;
            float wt = 0;
            const auto test = [&](int x, int z) { return g.cell(r, x, z); };
            const bool found = pick::walk(r, g.w, g.h, g.size, test, wx, wz, wt);
            CHECK(found == (best < pick::kNone));
            if (found && best < pick::kNone) {
                ++hits;
                CHECK((wx == bx && wz == bz) || std::fabs(wt - best) < 1e-3f);
            }
        }
        CHECK(hits > 150);  // most rays find the ground (a small map is missed more often)
    }
}

TEST(ground_pick_walk_not_behind_the_eye) {
    // 0.90.1: the game's pick counts no hit behind the eye (its pieces of the map wholly behind it are dropped): the
    // walk from the eye on finds what every cell's test finds among the hits in front of it.
    Ground g{60, 50, 10.0f, {}};
    g.heights.resize(size_t(g.w * g.h) * 4);
    for (size_t i = 0; i < g.heights.size(); ++i) g.heights[i] = -40.0f * std::sin(float(i % 977) * 0.01f);
    int behind = 0;
    for (int i = 0; i < 3000; ++i) {
        float r[6] = {rnd(-300, 300), rnd(-80, 40), rnd(-250, 250), rnd(-1, 1), rnd(-1, 1), rnd(-1, 1)};
        const float len = std::sqrt(r[3] * r[3] + r[4] * r[4] + r[5] * r[5]);
        for (int k = 3; k < 6; ++k) r[k] /= len;
        int bx = -1, bz = -1;
        float best = pick::kNone, any = pick::kNone;
        for (int z = 0; z < g.h; ++z)
            for (int x = 0; x < g.w; ++x) {
                const float t = g.cell(r, x, z);
                if (t < any) any = t;
                if (t >= 0.0f && t < best) best = t, bx = x, bz = z;
            }
        behind += any < 0.0f ? 1 : 0;
        int wx = -1, wz = -1;
        float wt = 0;
        const auto test = [&](int x, int z) { return g.cell(r, x, z); };
        const bool found = pick::walk(r, g.w, g.h, g.size, test, wx, wz, wt, 0.0f);
        CHECK(found == (best < pick::kNone));
        if (found && best < pick::kNone) CHECK((wx == bx && wz == bz) || std::fabs(wt - best) < 1e-3f);
    }
    CHECK(behind > 100);  // rays that would have hit behind the eye were there
}

TEST(ground_pick_walk_no_map_no_cell) {
    const float r[6] = {0, -100, 0, 0.3f, 0.9f, 0.3f};
    int x = 0, z = 0;
    float t = 0;
    CHECK(!pick::walk(r, 0, 10, 10.0f, [](int, int) { return 1.0f; }, x, z, t));
    CHECK(!pick::walk(r, 10, 10, 0.0f, [](int, int) { return 1.0f; }, x, z, t));
    CHECK(!pick::walk(r, 10, 10, 10.0f, [](int, int) { return pick::kNone; }, x, z, t));
}

TEST(ground_pick_trusted_after_agreeing_on_each_map) {
    pick::Trust trust;
    CHECK(trust.on(0x1000));
    // 3.0.2-beta.13: a map's first kSettle picks ask neither - the game's own answer is none while it sets the map up,
    // and 240 checks of the game's own at 7.6 ms made the second half of a map's loading (beta.12's measure)
    for (int i = 0; i < pick::Trust::kSettle; ++i) CHECK(trust.settling());
    CHECK(!trust.settling());
    CHECK(!trust.trusted());
    CHECK(trust.check());
    for (int i = 1; i < pick::Trust::kAgree; ++i) CHECK(!trust.result(true));
    CHECK(trust.result(true));  // the kAgree-th: trusted from now on
    CHECK(trust.trusted());
    CHECK(!trust.result(true));
    int checked = 0;
    for (int i = 0; i < 10 * pick::Trust::kEvery; ++i) checked += trust.check() ? 1 : 0;
    CHECK(checked == 10);  // trusted: one pick in kEvery checked still
    CHECK(!trust.on(0x1000));  // the same map: still
    CHECK(trust.trusted() && !trust.settling());
    trust.on(0x2000);  // another: it settles, then every pick is checked anew
    CHECK(!trust.trusted());
    for (int i = 0; i < pick::Trust::kSettle; ++i) CHECK(trust.settling());
    CHECK(!trust.settling() && trust.check() && trust.check());
    CHECK(!trust.result(false));  // a disagreement: checked anew
    CHECK(!trust.off() && !trust.trusted());
    for (int i = 1; i < pick::Trust::kAgree; ++i) trust.result(true);
    CHECK(trust.result(true));
    CHECK(!trust.result(false) && !trust.result(false));  // the third: the game's own from then on
    CHECK(trust.off());
    for (int i = 0; i < 300; ++i) trust.result(true);
    trust.on(0x3000);
    CHECK(!trust.trusted());
}

// 3.0.27-beta.69 (1090 of the players' logs: in 237 the walk was given up for the whole run after three answers unlike
// the game's - in all 762 of those the game's own was the wrong one: none where its own test of the cell under the
// mouse says yes, or a cell behind the eye). None is what it finds for a look along the map's axis - the camera
// straight north, the mouse in the middle: its test of a piece's box (0x4ED660) takes 0.7 of the box across such a ray
TEST(ground_pick_the_games_own_answer_may_be_the_wrong_one) {
    using pick::Verdict;
    CHECK(pick::compare(true, 507.0f, false, pick::kNone) == Verdict::OursBetter);   // ein_fild04 28,307
    CHECK(pick::compare(false, 0.0f, true, -5.6f) == Verdict::OursBetter);           // prontera 263,201: behind the eye
    CHECK(pick::compare(true, 40.0f, true, -5.6f) == Verdict::OursBetter);
    CHECK(pick::compare(false, 0.0f, false, pick::kNone) == Verdict::Same);
    CHECK(pick::compare(true, 250.0f, true, 250.1f) == Verdict::Same);  // the ray at the edge of two cells
    CHECK(pick::compare(true, 250.0f, true, 260.0f) == Verdict::OursBetter);  // the nearer one is under the mouse
    CHECK(pick::compare(true, 260.0f, true, 250.0f) == Verdict::Differ);
    CHECK(pick::compare(false, 0.0f, true, 250.0f) == Verdict::Differ);  // one in front that the walk missed
    CHECK(pick::compare(false, 0.0f, true, 0.0f) == Verdict::Differ);    // at the eye itself: the walk counts it too
}

TEST(ground_pick_settles_on_each_map_given_up_or_not) {
    // 3.0.27-beta.69 (TestHD 26.12, mjolnir_08 loaded in 2.12 s, 87 % of it the game's own pick; all 28 such loads of
    // the players' logs, 1.0-4.3 s, with the walk given up before): a map's first picks, its camera not built yet, ask
    // the game's own no more than when the walk is trusted
    pick::Trust trust;
    trust.on(0x1000);
    for (int i = 0; i < pick::Trust::kOff; ++i) trust.result(false);
    CHECK(trust.off());
    CHECK(trust.ask() == pick::Trust::Ask::Nobody);  // the map's first
    for (int i = 1; i < pick::Trust::kSettle; ++i) trust.ask();
    CHECK(trust.ask() == pick::Trust::Ask::Game);
    trust.on(0x2000);
    CHECK(trust.ask() == pick::Trust::Ask::Nobody);

    pick::Trust fresh;  // trusted: nobody, then both till they agree, then the walk but for one in kEvery
    fresh.on(0x1000);
    for (int i = 0; i < pick::Trust::kSettle; ++i) CHECK(fresh.ask() == pick::Trust::Ask::Nobody);
    for (int i = 0; i < pick::Trust::kAgree; ++i) {
        CHECK(fresh.ask() == pick::Trust::Ask::Both);
        fresh.result(true);
    }
    int both = 0, walk = 0;
    for (int i = 0; i < 2 * pick::Trust::kEvery; ++i) {
        const pick::Trust::Ask a = fresh.ask();
        both += a == pick::Trust::Ask::Both;
        walk += a == pick::Trust::Ask::Walk;
    }
    CHECK(both == 2 && walk == 2 * pick::Trust::kEvery - 2);
}

TEST(ground_pick_each_map_start_anew) {
    // 3.0.2-beta.15: a map's key takes the game's map starts too - the same map entered again with its ground in the
    // same memory still settles first (its first picks, before the camera is built, cost the game's own 0.9 s)
    CHECK(pick::mapKey(0x12340000, 0x56780000, 200, 200, 1) != pick::mapKey(0x12340000, 0x56780000, 200, 200, 2));
    CHECK(pick::mapKey(0x12340000, 0x56780000, 200, 200, 1) == pick::mapKey(0x12340000, 0x56780000, 200, 200, 1));
    CHECK(pick::mapKey(0x12340000, 0x56780000, 200, 200, 1) != pick::mapKey(0x12340000, 0x56780000, 156, 196, 1));
}

TEST(ground_pick_a_map_checked_briefly) {
    // 3.0.2-beta.13: a map's checks before it is trusted cost at most some 0.25 s of the game's own (7.6 ms each on
    // a 200x200 map), not 1.8 s
    CHECK(pick::Trust::kAgree * 7.6 <= 250.0);
}

TEST(ground_pick_same_distance_is_a_tie) {
    CHECK(pick::sameDistance(250.0f, 250.1f));
    CHECK(!pick::sameDistance(250.0f, 251.0f));
    CHECK(pick::sameDistance(0.0f, 0.0005f));
    CHECK(!pick::sameDistance(0.0f, 0.01f));
}
