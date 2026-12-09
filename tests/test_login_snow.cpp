#include <cmath>
#include <vector>

#include "core/login_snow.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.25-beta.7 (the seasons page's 27: «зимний экран входа»): snow over the login screen and the launcher's winter
// picture - by the time alone, three depths, about one a 9000 square pixels
TEST(login_snow_falls_by_the_time_alone) {
    std::vector<loginsnow::Flake> a, b, later;
    loginsnow::flakes(100.0, 1920, 1080, 1.0f, a);
    loginsnow::flakes(100.0, 1920, 1080, 1.0f, b);
    CHECK(a.size() > 180 && a.size() < 300);
    CHECK(a.size() == b.size());
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) CHECK(a[i].x == b[i].x && a[i].y == b[i].y);
    loginsnow::flakes(100.0 + 1.0 / 60.0, 1920, 1080, 1.0f, later);
    int down = 0;
    for (size_t i = 0; i < a.size() && i < later.size(); ++i) {
        CHECK(a[i].x >= -20 && a[i].x <= 1940 && a[i].y >= -20 && a[i].y <= 1100);
        const float dy = later[i].y - a[i].y, dx = later[i].x - a[i].x;
        if (dy > 0.0f && dy < 3.0f && std::fabs(dx) < 3.0f) ++down;  // a little down, a little aside
    }
    CHECK(down > int(a.size()) * 9 / 10);  // all but those just wrapping round
}

TEST(login_snow_far_flakes_smaller_fainter_slower) {
    std::vector<loginsnow::Flake> f;
    loginsnow::flakes(42.0, 1280, 720, 1.0f, f);
    float smallest = 1e9f, largest = 0.0f;
    for (const loginsnow::Flake& k : f) {
        CHECK(k.alpha > 0.0f && k.alpha <= 1.0f && k.size > 0.0f);
        smallest = std::min(smallest, k.size);
        largest = std::max(largest, k.size);
        if (k.depth == 0) CHECK(k.alpha < 0.5f);  // the far ones faint
        if (k.depth == 2) CHECK(k.alpha > 0.6f);
    }
    CHECK(largest > smallest * 1.8f);
    std::vector<loginsnow::Flake> big;
    loginsnow::flakes(42.0, 1280, 720, 2.0f, big);  // the interface twice as big: the flakes too
    CHECK(big.size() == f.size() && big[0].size == 2.0f * f[0].size);
    std::vector<loginsnow::Flake> none;
    loginsnow::flakes(42.0, 0, 0, 1.0f, none);
    CHECK(none.empty());
}
