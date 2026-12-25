// 3.0.27-beta.63 (F155): where the coasts past the maps' edges run (core/coasts)
#include <algorithm>
#include <cmath>
#include <vector>

#include "core/coasts.hpp"
#include "test.hpp"

using namespace uagfx;
using coasts::End;
using coasts::Field;

namespace {

// a field from (-40, -40) on, 201 x 201 corners, told along its row 0 from x `a` to `b`
Field straight(int a, int b, End end, uint32_t seed = 7) {
    Field f(-40, -40, 201, 201, seed);
    for (int x = a; x <= b; ++x) f.tell(x, 0, end);
    return f;
}

// how far off row 0 the shore of its capes or bays runs over column x: the first way out it is not told in
template <typename In>
float reachOf(float x, const In& in) {
    float last = in(x, 0.0f);
    if (!(last > 0.0f)) return 0.0f;
    for (float y = 0.25f; y < 100.0f; y += 0.25f) {
        const float now = in(x, y);
        if (!(now > 0.0f)) return y - 0.25f * now / (now - last);
        last = now;
    }
    return 100.0f;
}

// the longest row of columns whose shore lies within a cell of one line
int straightest(const std::vector<float>& reach) {
    int most = 0;
    for (size_t i = 0; i < reach.size(); ++i) {
        float a = reach[i], b = a;
        size_t k = i;
        for (; k < reach.size() && std::max(b, reach[k]) - std::min(a, reach[k]) <= 1.0f; ++k)
            a = std::min(a, reach[k]), b = std::max(b, reach[k]);
        most = std::max(most, int(k - i));
    }
    return most;
}

}  // namespace

TEST(coasts_empty_where_no_edge_is_told) {
    CHECK(Field().empty());
    Field f(-10, -10, 41, 31, 7);
    f.tell(-11, 0, End::kDry), f.tell(31, 0, End::kSea), f.tell(0, 21, End::kDry), f.tell(0, -11, End::kDry);  // off it
    f.spread();
    CHECK(f.empty());
    f = Field(-10, -10, 41, 31, 7);
    f.tell(30, 20, End::kNeither);  // its last corner
    f.spread();
    CHECK(!f.empty());
    CHECK(f.off(30.0f, 20.0f) < 3.0f);  // told by blocks of 4 cells
}

// the way to the nearest corner told, of whatever kind: a corner's own place and the ones between the field's
TEST(coasts_the_way_off_the_edges) {
    Field f(-40, -40, 201, 201, 7);
    f.tell(20, 24, End::kDry), f.tell(101, 57, End::kNeither), f.tell(-3, 131, End::kSea);
    f.spread();
    float worst = 0.0f;
    for (int y = -40; y <= 160; y += 3)
        for (int x = -40; x <= 160; x += 3) {
            const float a = std::hypot(float(x - 20), float(y - 24)), b = std::hypot(float(x - 101), float(y - 57)),
                        c = std::hypot(float(x + 3), float(y - 131)), is = std::min({a, b, c});
            worst = std::max(worst, std::fabs(f.off(float(x), float(y)) - is) / std::max(is, 16.0f));
        }
    CHECK(worst < 0.15f);
}

// a place at an edge is its own; off it aside by no more than three quarters of the way, and not all of them alike
TEST(coasts_a_place_aside_no_further_than_the_edge) {
    const Field f(-400, -400, 1001, 1001, 7);
    float x = 12.0f, y = 34.0f;
    f.bend(0.0f, x, y);
    CHECK(x == 12.0f && y == 34.0f);
    float most = 0.0f, least = 1.0e9f, step = 0.0f, last[2] = {};
    int apart = 0, farApart = 0;
    for (int i = 0; i <= 300; ++i) {
        for (float off : {2.0f, 9.0f, 30.0f, 200.0f}) {
            x = float(i), y = 90.0f;
            f.bend(off, x, y);
            const float aside[2] = {x - float(i), y - 90.0f};
            const float bound = std::min(0.5f * off, 16.0f) + std::min(0.25f * off, 40.0f);
            CHECK(std::fabs(aside[0]) <= bound && std::fabs(aside[1]) <= bound);
            farApart += off == 200.0f && std::fabs(aside[0] - aside[1]) > 25.0f;
            if (off != 30.0f) continue;
            most = std::max(most, aside[1]), least = std::min(least, aside[1]);
            apart += std::fabs(aside[0] - aside[1]) > 8.0f;
            if (i) step = std::max({step, std::fabs(aside[0] - last[0]), std::fabs(aside[1] - last[1])});
            last[0] = aside[0], last[1] = aside[1];
        }
    }
    CHECK(most > 6.0f && least < -6.0f);
    CHECK(apart > 40 && farApart > 40);  // each way by noises of its own
    CHECK(step < 2.5f);  // and never torn: two corners side by side told by places near each other
}

// off its field's own side nothing is told
TEST(coasts_a_place_aside_stays_on_the_field) {
    const Field f(-40, -40, 201, 201, 7);
    for (int i = -40; i <= 160; ++i)
        for (float side : {-40.0f, 160.0f}) {
            float x = float(i), y = side;
            f.bend(300.0f, x, y);
            CHECK(x >= -40.0f && x <= 160.0f && y >= -40.0f && y <= 160.0f);
            x = side, y = float(i);
            f.bend(300.0f, x, y);
            CHECK(x >= -40.0f && x <= 160.0f && y >= -40.0f && y <= 160.0f);
        }
}

// past a straight dry edge the land goes on into the sea, here further and there less: no straight shore
TEST(coasts_capes_past_a_dry_edge) {
    Field f = straight(-40, 160, End::kDry);
    f.spread();
    std::vector<float> reach;
    for (int x = -40; x <= 160; ++x)
        reach.push_back(reachOf(float(x), [&](float a, float b) { return f.cape(a, b); }));
    const auto [least, most] = std::minmax_element(reach.begin(), reach.end());
    CHECK(*least >= coasts::kLeast - 0.5f);
    CHECK(*most <= coasts::kMost + 0.5f);
    CHECK(*most - *least > 15.0f);
    CHECK(straightest(reach) < 20);
    // at the edge itself they are as far in as they go out; far off no further out than kPast
    CHECK(f.cape(60.0f, 0.0f) > 5.0f);
    CHECK(f.cape(60.0f, 100.0f) == -coasts::kPast);
    CHECK(f.bay(60.0f, 0.0f) == -coasts::kPast);  // and no water of theirs anywhere
}

// the sea's own water goes on into the land alike; a lake's or a river's at another level does not
TEST(coasts_bays_past_the_seas_own_edge) {
    Field sea = straight(-40, 160, End::kSea), lake = straight(-40, 160, End::kNeither);
    Field dry = straight(-40, 160, End::kDry);
    sea.spread(), lake.spread(), dry.spread();
    float least = 1.0e9f, most = 0.0f;
    int other = 0;
    for (int x = -40; x <= 160; ++x) {
        const float far = reachOf(float(x), [&](float a, float b) { return sea.bay(a, b); });
        least = std::min(least, far), most = std::max(most, far);
        other += std::fabs(reachOf(float(x), [&](float a, float b) { return dry.cape(a, b); }) - far) > 3.0f;
        for (int y = 0; y <= 100; ++y) {
            CHECK(lake.bay(float(x), float(y)) == -coasts::kPast);
            CHECK(sea.cape(float(x), float(y)) == -coasts::kPast);
            CHECK(sea.bay(float(x), float(y)) >= -coasts::kPast && dry.cape(float(x), float(y)) >= -coasts::kPast);
        }
    }
    CHECK(least >= coasts::kLeast - 0.5f && most <= coasts::kMost + 0.5f && most - least > 15.0f);
    CHECK(other > 60);  // no land's cape where the sea's bay would be
}

// by a water no cape goes over it nor across its mouth, and no bay over a neck of dry land or the bank of a lake:
// always nearer to the edge it goes on from than to the other's
TEST(coasts_no_cape_across_a_rivers_mouth) {
    for (uint32_t seed : {7u, 8u, 9u})
        for (int way = 0; way < 4; ++way) {
            const End from = way < 2 ? End::kDry : End::kSea;
            const End over = way % 2 == 0 ? End::kNeither : way == 1 ? End::kSea : End::kDry;
            Field f = straight(-40, 50, from, seed);
            for (int x = 51; x <= 70; ++x) f.tell(x, 0, over);
            for (int x = 71; x <= 160; ++x) f.tell(x, 0, from);
            f.spread();
            for (int x = 51; x <= 70; ++x)
                for (int y = 0; y <= 60; ++y) {
                    const float in = way < 2 ? f.cape(float(x), float(y)) : f.bay(float(x), float(y));
                    const float own = std::hypot(float(std::min(x - 50, 71 - x)), float(y));
                    if (in > 0.0f) CHECK(own < 0.8f * float(y) + 1.5f);
                }
        }
}

// every map's own coast, and always the same one
TEST(coasts_by_the_maps_seed) {
    Field a = straight(-40, 160, End::kDry), b = straight(-40, 160, End::kDry), c = straight(-40, 160, End::kDry, 8);
    a.spread(), b.spread(), c.spread();
    int differ = 0;
    for (int x = -40; x <= 160; ++x) {
        float ax = float(x), ay = 25.0f, bx = ax, by = ay, cx = ax, cy = ay;
        a.bend(25.0f, ax, ay), b.bend(25.0f, bx, by), c.bend(25.0f, cx, cy);
        CHECK(ax == bx && ay == by && a.cape(float(x), 10.0f) == b.cape(float(x), 10.0f));
        differ += std::fabs(ax - cx) > 1.0f || std::fabs(a.cape(float(x), 10.0f) - c.cape(float(x), 10.0f)) > 1.0f;
    }
    CHECK(differ > 100);
}
