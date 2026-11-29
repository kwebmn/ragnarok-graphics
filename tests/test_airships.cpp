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

// 3.0.24-beta.75 (the owner 29.11: «давай так чтобы дерижабли друг об друга не врезались»): a pass's variants, a flight
// by the clock, and a new pass kept clear of the ships already in the sky
TEST(airships_a_pass_has_variants) {
    const airships::Pass a = airships::passOf(99u, 2, 5, 0), b = airships::passOf(99u, 2, 5, 1);
    CHECK(a.way[0] != b.way[0] || a.off != b.off || a.height != b.height);
    const airships::Pass c = airships::passOf(99u, 2, 5);  // the first variant by default
    CHECK(a.way[0] == c.way[0] && a.off == c.off && a.height == c.height);
}

TEST(airships_a_flight_by_the_clock) {
    airships::Flight f;
    f.pass = airships::passOf(7u, 0, 3);
    f.place[0] = 50, f.place[1] = -40, f.ground = 10, f.begun = 1000.0;
    airships::Ship s;
    CHECK(!airships::shipAt(f, 999.0, s));  // not yet
    CHECK(!airships::shipAt(f, 1000.0 + airships::passSeconds() + 1.0, s));  // gone
    CHECK(airships::shipAt(f, 1000.0 + 0.5 * airships::passSeconds(), s));
    const airships::Ship mid = airships::placeOn(f.pass, 50, -40, 10, 0.5);
    CHECK(std::fabs(s.pos[0] - mid.pos[0]) < 1e-2f && std::fabs(s.pos[2] - mid.pos[2]) < 1e-2f);
}

TEST(airships_two_flights_clear_or_not) {
    airships::Flight a;
    a.pass.way[0] = 1, a.pass.way[1] = 0, a.pass.off = 1000, a.pass.height = 400;
    a.place[0] = 0, a.place[1] = 0, a.ground = 0, a.begun = 0.0;
    airships::Flight same = a;
    CHECK(!airships::clear(a, same));  // one line, one time, one height: they meet
    airships::Flight later = a;
    later.begun = a.begun + airships::passSeconds() + 5.0;
    CHECK(airships::clear(a, later));  // one after the other
    airships::Flight apart = a;
    apart.pass.off = a.pass.off + 1.5f * airships::kGapAcross;  // parallel, well apart
    CHECK(airships::clear(a, apart));
    airships::Flight across = a;  // crossing its line at its middle when it is there
    across.pass.way[0] = 0, across.pass.way[1] = 1, across.pass.off = 0;
    across.place[1] = 1000;
    CHECK(!airships::clear(a, across));
}

TEST(airships_a_new_pass_kept_clear) {
    // the ship in the sky flies what ship 1's first variant would: the new pass takes another, clear of it
    airships::Flight other;
    other.pass = airships::passOf(4242u, 1, 17, 0);
    other.place[0] = 300, other.place[1] = -200, other.ground = 0, other.begun = 500.0;
    const airships::Flight f = airships::clearFlight(4242u, 1, 17, 300, -200, 0, 500.0, {other});
    CHECK(airships::clear(f, other));
    CHECK(f.pass.way[0] != other.pass.way[0] || f.pass.off != other.pass.off);
    const airships::Flight again = airships::clearFlight(4242u, 1, 17, 300, -200, 0, 500.0, {other});
    CHECK(again.pass.way[0] == f.pass.way[0] && again.pass.off == f.pass.off);  // the same every time
    const airships::Flight alone = airships::clearFlight(4242u, 1, 17, 300, -200, 0, 500.0, {});
    CHECK(alone.pass.way[0] == other.pass.way[0] && alone.pass.off == other.pass.off);  // nothing near: the first
}
