#include <algorithm>
#include <cmath>
#include <vector>

#include "core/login_snow.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.25-beta.7 (the seasons page's 27: «зимний экран входа»): snow over the login screen and the launcher's winter
// picture - by the time alone, three depths; 3.0.25-beta.8 about one a 4200 square pixels of the interface's own size
// (beta 7's one a 9000, small, looked like stars on the dark and was not seen on the light)
TEST(login_snow_falls_by_the_time_alone) {
    std::vector<loginsnow::Flake> a, b, later;
    loginsnow::flakes(100.0, 1920, 1080, 1.0f, a);
    loginsnow::flakes(100.0, 1920, 1080, 1.0f, b);
    CHECK(a.size() > 420 && a.size() < 560);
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
        if (k.depth == 0) CHECK(k.alpha < 0.55f);  // the far ones faint
        if (k.depth == 2) CHECK(k.alpha > 0.75f && k.size >= 5.0f);  // the near ones big and clear (beta 8)
    }
    CHECK(largest > smallest * 1.8f);
    std::vector<loginsnow::Flake> big;
    loginsnow::flakes(42.0, 1280, 720, 2.0f, big);  // the interface twice as big: the flakes too, a quarter as many
    CHECK(big.size() + 1 >= f.size() / 4 && big.size() <= f.size() / 4 + 1);
    CHECK(!big.empty() && big[0].size == 2.0f * f[0].size);
    std::vector<loginsnow::Flake> none;
    loginsnow::flakes(42.0, 0, 0, 1.0f, none);
    CHECK(none.empty());
}

// 3.0.25-beta.8: the login screen draws each flake as the launcher's three layers - a grey-blue rim (it shows the
// flake on the light ground), a soft middle, the white core - in quads: a layer 4 pixels across or more a plus of
// three quads (round enough, none over another: the layer's alpha even), a smaller one a square of the circle's area
TEST(login_snow_dots_round_and_even) {
    loginsnow::Flake near;
    near.x = 100;
    near.y = 50;
    near.size = 6.0f;
    near.alpha = 1.0f;
    near.depth = 2;
    loginsnow::Flake far = near;
    far.x = 300;
    far.size = 2.0f;
    far.alpha = 0.5f;
    far.depth = 0;
    std::vector<loginsnow::Dot> d;
    loginsnow::dots({near, far}, d);
    // the near one: rim 13.8 across, middle 9, core 5.4 - three pluses; the far one: rim 4.6 a plus, 3 and 1.8 squares
    CHECK(d.size() == 14);
    if (d.size() != 14) return;
    const auto box = [&](size_t from, size_t n, float& x0, float& y0, float& x1, float& y1) {
        x0 = y0 = 1e9f;
        x1 = y1 = -1e9f;
        for (size_t i = from; i < from + n; ++i) {
            x0 = std::min(x0, d[i].x);
            y0 = std::min(y0, d[i].y);
            x1 = std::max(x1, d[i].x + d[i].w);
            y1 = std::max(y1, d[i].y + d[i].h);
        }
    };
    const float across[3] = {13.8f, 9.0f, 5.4f};
    for (int layer = 0; layer < 3; ++layer) {  // the rim first, the core last (on top)
        const size_t from = size_t(layer) * 3;
        float x0, y0, x1, y1;
        box(from, 3, x0, y0, x1, y1);
        CHECK(std::fabs(x1 - x0 - across[layer]) < 1e-3f && std::fabs(y1 - y0 - across[layer]) < 1e-3f);
        CHECK(std::fabs((x0 + x1) * 0.5f - 100.0f) < 1e-3f && std::fabs((y0 + y1) * 0.5f - 50.0f) < 1e-3f);
        for (size_t i = from; i < from + 3; ++i) {
            CHECK(d[i].argb == d[from].argb);
            for (size_t j = i + 1; j < from + 3; ++j) {
                const float ox = std::min(d[i].x + d[i].w, d[j].x + d[j].w) - std::max(d[i].x, d[j].x);
                const float oy = std::min(d[i].y + d[i].h, d[j].y + d[j].h) - std::max(d[i].y, d[j].y);
                CHECK(ox <= 1e-4f || oy <= 1e-4f);  // none over another
            }
        }
    }
    CHECK((d[0].argb & 0xFFFFFFu) == 0x7C8AA0u && (d[0].argb >> 24) == 77u);  // the rim: grey-blue, 0.3
    CHECK(d[8].argb == 0xFFFFFFFFu);                                          // the core: white, whole
    // the far one: a plus rim, then two squares of the circles' areas (r √π), half as clear
    CHECK((d[13].argb >> 24) == 128u && (d[13].argb & 0xFFFFFFu) == 0xFFFFFFu);
    CHECK(std::fabs(d[13].w - 0.9f * 1.7724539f) < 1e-3f && d[13].w == d[13].h);
    CHECK(std::fabs(d[13].x + d[13].w * 0.5f - 300.0f) < 1e-3f && std::fabs(d[12].w - 1.5f * 1.7724539f) < 1e-3f);
}
