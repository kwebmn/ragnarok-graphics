// 3.0.24-beta.74 (the owner 29.11: «сделай просто дерижабли и чтобы их было видно на каждой карте и они двигались в
// небе»): the 3D view's airships - their passes across the sky, where a ship is along one, its turn and its fade
#include <cmath>
#include <string>

#include "core/airships.hpp"
#include "core/rsw.hpp"
#include "test.hpp"

using namespace uagfx;

// the game's own model, its file named as the .rsw names it (CP949): 아인브로크\비공정.rsm
TEST(airships_the_games_model) {
    CHECK(std::string(airships::kModel) == "\xBE\xC6\xC0\xCE\xBA\xEA\xB7\xCE\xC5\xA9\\\xBA\xF1\xB0\xF8\xC1\xA4.rsm");
}

// the nose (-z at no turn, the model's pointed end) along the way flown: the turn as rsw::placeInMap makes it
TEST(airships_the_nose_along_the_way) {
    const float ways[4][2] = {{1, 0}, {0, 1}, {-0.6f, 0.8f}, {-0.8f, -0.6f}};
    for (const auto& w : ways) {
        rsw::Model at;
        at.rot[1] = airships::yawFor(w[0], w[1]);
        float nose[3] = {0, 0, -100}, tail[3] = {0, 0, 100};
        rsw::placeInMap(at, nose);
        rsw::placeInMap(at, tail);
        const float dx = nose[0] - tail[0], dz = nose[2] - tail[2], len = std::sqrt(dx * dx + dz * dz);
        CHECK(std::fabs(dx / len - w[0]) < 1e-3f && std::fabs(dz / len - w[1]) < 1e-3f);
    }
}

// a pass: its way a unit one, its line kNearest-kFarthest off the place it began over, kLowest-kHighest high; the
// same for the same seed, ship and number; another number another pass
TEST(airships_a_pass_by_its_number) {
    const airships::Pass a = airships::passOf(1234u, 0, 77), b = airships::passOf(1234u, 0, 77);
    CHECK(a.way[0] == b.way[0] && a.way[1] == b.way[1] && a.off == b.off && a.height == b.height);
    CHECK(std::fabs(std::hypot(a.way[0], a.way[1]) - 1.0f) < 1e-4f);
    int differ = 0;
    for (int64_t n = 0; n < 40; ++n) {
        const airships::Pass p = airships::passOf(1234u, 1, n);
        CHECK(std::fabs(p.off) >= airships::kNearest - 1e-3f && std::fabs(p.off) <= airships::kFarthest + 1e-3f);
        CHECK(p.height >= airships::kLowest - 1e-3f && p.height <= airships::kHighest + 1e-3f);
        differ += std::fabs(p.way[0] - a.way[0]) > 0.05f ? 1 : 0;
    }
    CHECK(differ > 20);  // the passes go their own ways
}

// the clock: a pass kPassLength / kSpeed seconds, one after another; the ships kShips apart in it
TEST(airships_the_clock) {
    const double pass = double(airships::kPassLength / airships::kSpeed);
    double along = 0;
    const int64_t n = airships::passAt(10.0 * pass + 0.25 * pass, 0, along);
    CHECK_EQ(n, int64_t(10));
    CHECK(std::fabs(along - 0.25) < 1e-6);
    double other = 0;
    airships::passAt(10.0 * pass + 0.25 * pass, 1, other);
    CHECK(std::fabs(std::fmod(other - along + 1.0, 1.0) - 1.0 / airships::kShips) < 1e-6);
}

// a ship along its pass: over the place it began (its middle the line's nearest), kPassLength from end to end, its
// height over the ground there (up along -y), seen whole in the middle and fading at the ends
TEST(airships_a_ship_along_its_pass) {
    airships::Pass p;
    p.way[0] = 1, p.way[1] = 0, p.off = 500, p.height = 300;
    const airships::Ship mid = airships::placeOn(p, 100, 200, -20, 0.5);
    CHECK(std::fabs(mid.pos[0] - 100) < 1e-3f);           // abreast of the place
    CHECK(std::fabs(std::fabs(mid.pos[2] - 200) - 500) < 1e-3f);  // its line kept off it
    CHECK(std::fabs(mid.pos[1] - (-20 - 300)) < 1e-3f);    // over the ground
    CHECK(mid.fade > 0.999f);
    const airships::Ship start = airships::placeOn(p, 100, 200, -20, 0.0), end = airships::placeOn(p, 100, 200, -20, 1.0);
    CHECK(std::fabs((end.pos[0] - start.pos[0]) - airships::kPassLength) < 1e-2f);  // along its way
    CHECK(start.fade < 1e-3f && end.fade < 1e-3f);
    CHECK(std::fabs(mid.yaw - airships::yawFor(1, 0)) < 1e-4f);
}
