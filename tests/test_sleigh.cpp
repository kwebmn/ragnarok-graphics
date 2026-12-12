#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "core/sleigh.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 1: «сани Санты над городом»): Lutie's sleigh
// with its reindeer across the 3D view's night sky in the holiday, its bells heard

namespace {

float rms(const std::vector<int16_t>& w, size_t from, size_t n) {
    double s = 0.0;
    for (size_t i = from; i < from + n && i < w.size(); ++i) s += double(w[i]) * double(w[i]);
    return float(std::sqrt(s / double(std::max<size_t>(n, 1))));
}

}  // namespace

TEST(sleigh_a_pass_every_two_and_a_half_minutes) {
    double along = -1.0;
    CHECK(sleigh::passAt(0.0, along) == 0 && along == 0.0);
    const double pass = sleigh::passSeconds();
    CHECK(pass > 35.0 && pass < 60.0);  // crosses the sky in under a minute
    CHECK(sleigh::passAt(pass / 2, along) == 0 && std::fabs(along - 0.5) < 1e-9);
    CHECK(sleigh::passAt(pass + 1.0, along) == -1);  // then an empty sky till the next
    CHECK(sleigh::passAt(sleigh::kEvery - 1.0, along) == -1);
    CHECK(sleigh::passAt(sleigh::kEvery + 1.0, along) == 1 && along > 0.0 && along < 0.1);
    CHECK(sleigh::passAt(1000.0 * sleigh::kEvery + pass * 0.25, along) == 1000 && std::fabs(along - 0.25) < 1e-6);
}

TEST(sleigh_crosses_in_front_of_the_eye) {
    const float ways[4][2] = {{0.0f, 1.0f}, {1.0f, 0.0f}, {-0.6f, 0.8f}, {0.0f, -1.0f}};
    int leftToRight = 0;
    for (const auto& f : ways) {
        for (int64_t n = 0; n < 60; ++n) {
            const sleigh::Pass p = sleigh::passOf(n, f[0], f[1]);
            CHECK(std::fabs(std::hypot(p.way[0], p.way[1]) - 1.0f) < 1e-4f);
            // its middle ahead of the eye, as far as the sky allows
            const float ahead = p.middle[0] * f[0] + p.middle[1] * f[1];
            const float aside = p.middle[0] * f[1] - p.middle[1] * f[0];
            CHECK(ahead >= sleigh::kNearest - 0.01f && ahead <= sleigh::kFarthest + 0.01f);
            CHECK(std::fabs(aside) < 0.01f);
            // across the sight: within 35 degrees of square to it
            CHECK(std::fabs(p.way[0] * f[0] + p.way[1] * f[1]) <= std::sin(35.0f * 3.14159265f / 180.0f) + 1e-4f);
            CHECK(p.height >= sleigh::kLowest && p.height <= sleigh::kHighest);
            // the way to the eye's right (x east, z north: the right of (fx, fz) is (fz, -fx)) as the number says
            const bool right = p.way[0] * f[1] - p.way[1] * f[0] > 0.0f;
            CHECK(right == sleigh::leftToRight(n));
            leftToRight += right ? 1 : 0;
        }
    }
    CHECK(leftToRight > 60 && leftToRight < 180);  // both ways
}

TEST(sleigh_its_nose_along_its_way_and_its_fade) {
    const sleigh::Pass p = sleigh::passOf(7, 0.0f, 1.0f);
    const sleigh::Sleigh mid = sleigh::placeOn(p, 100.0f, 200.0f, -5.0f, 0.5, 0.0);
    CHECK(std::fabs(mid.pos[0] - (100.0f + p.middle[0])) < 0.01f);
    CHECK(std::fabs(mid.pos[2] - (200.0f + p.middle[1])) < 0.01f);
    CHECK(std::fabs(mid.pos[1] - (-5.0f - p.height)) <= sleigh::kBob + 0.01f);  // up along -y, bobbing a little
    CHECK(mid.fade == 1.0f);
    // the model's nose (-x unturned) turned as rsw turns (x' = c x + s z, z' = -s x + c z) lies along the way
    const float r = mid.yaw * 3.14159265f / 180.0f;
    CHECK(std::fabs(-std::cos(r) - p.way[0]) < 1e-4f && std::fabs(std::sin(r) - p.way[1]) < 1e-4f);
    // out of the air at its ends, along its way
    const sleigh::Sleigh first = sleigh::placeOn(p, 100.0f, 200.0f, -5.0f, 0.0, 0.0);
    const sleigh::Sleigh late = sleigh::placeOn(p, 100.0f, 200.0f, -5.0f, 0.75, 0.0);
    CHECK(first.fade == 0.0f && late.fade == 1.0f);
    CHECK(sleigh::placeOn(p, 100.0f, 200.0f, -5.0f, 1.0, 0.0).fade == 0.0f);
    const float moved = (late.pos[0] - mid.pos[0]) * p.way[0] + (late.pos[2] - mid.pos[2]) * p.way[1];
    CHECK(std::fabs(moved - 0.25f * sleigh::kPassLength) < 0.5f);
}

TEST(sleigh_the_team_ahead_of_the_nose_and_santa_in_the_seat) {
    int reindeer = 0, santa = 0;
    for (const sleigh::Rider& r : sleigh::riders()) {
        if (r.who == sleigh::Who::Reindeer) {
            ++reindeer;
            CHECK(r.at[0] < sleigh::kNose - 8.0f);  // ahead of the nose (-x), clear of it
            CHECK(std::fabs(r.at[2]) > 2.0f && std::fabs(r.at[2]) < 7.0f);  // in pairs, side by side
        } else {
            ++santa;
            CHECK(r.at[0] > -5.0f && r.at[0] < 5.0f && r.at[2] == 0.0f);  // between the front's board and the sack
        }
    }
    CHECK(reindeer == 4 && santa == 1);
}

TEST(sleigh_the_sprites_turned_as_the_game_turns_them) {
    // the 3/4 views of the game's eight (0 down, 1 down-left ... 7 down-right): toward the eye or away, left or right
    CHECK(sleigh::facing(-1.0f, -0.2f) == 1);  // to the left, a little toward the eye
    CHECK(sleigh::facing(-1.0f, 0.3f) == 1);   // across: its face, not its back
    CHECK(sleigh::facing(-0.4f, 0.9f) == 3);   // to the left and away
    CHECK(sleigh::facing(0.4f, 0.9f) == 5);
    CHECK(sleigh::facing(1.0f, 0.3f) == 7);
    CHECK(sleigh::facing(1.0f, -0.5f) == 7);
}

TEST(sleigh_its_bells_jingle_and_loop) {
    const int rate = 44100;
    const std::vector<int16_t> b = sleigh::bellsLoop(rate);
    CHECK(b.size() == size_t(double(rate) * sleigh::kBellsSeconds + 0.5));
    int peak = 0;
    for (int16_t s : b) peak = std::max(peak, std::abs(int(s)));
    CHECK(peak > 8000 && peak < 30000);  // heard, never clipped
    // shaken at a gallop: loud and quiet by turns, never silent
    float lo = 1e9f, hi = 0.0f;
    const size_t tenth = size_t(rate) / 10;
    for (size_t k = 0; k + tenth <= b.size(); k += tenth) {
        lo = std::min(lo, rms(b, k, tenth));
        hi = std::max(hi, rms(b, k, tenth));
    }
    CHECK(lo > 100.0f && hi > lo * 2.0f);
    // bright: it crosses zero often (small bells ring high)
    size_t crossings = 0;
    for (size_t i = 1; i < b.size(); ++i) crossings += (b[i - 1] < 0) != (b[i] < 0) ? 1 : 0;
    CHECK(double(crossings) / sleigh::kBellsSeconds > 3000.0);
    // its end runs into its start: the rings that pass the end go on at its start
    CHECK(std::abs(int(b.back()) - int(b.front())) < peak / 3);
    CHECK(std::fabs(rms(b, 0, tenth) - rms(b, b.size() - tenth, tenth)) < 0.8f * hi);
}

TEST(sleigh_its_bells_come_and_go_with_it) {
    CHECK(sleigh::bellsGain(0.0) == 0.0f && sleigh::bellsGain(1.0) == 0.0f);
    CHECK(std::fabs(sleigh::bellsGain(0.5) - 1.0f) < 1e-4f);
    CHECK(sleigh::bellsGain(0.25) > 0.3f && sleigh::bellsGain(0.25) < 0.9f);
    CHECK(sleigh::bellsGain(0.25) == sleigh::bellsGain(0.75));
    // from the side it comes from to the side it goes to
    CHECK(sleigh::bellsAzimuth(0.0, true) < -45.0f && sleigh::bellsAzimuth(1.0, true) > 45.0f);
    CHECK(sleigh::bellsAzimuth(0.0, false) > 45.0f && sleigh::bellsAzimuth(1.0, false) < -45.0f);
    CHECK(sleigh::bellsAzimuth(0.5, true) == 0.0f);
}

// 3.0.25-beta.48 (the owner 12.12 «2 делай» - a key to call the sleigh for the video): Ctrl+Shift+S - the clock's
// shift that begins a new pass at once, a little way into it (the sleigh near the view's side, its bells coming in);
// the passes after it every kEvery as before; the clock never goes back
TEST(sleigh_called_now_its_next_pass_begins) {
    for (const double now : {1000.0, 1010.0, 1049.0, 1200.0, 123456.7}) {
        for (const double shift : {0.0, 58.9, 300.0}) {
            const auto before = int64_t(std::floor((now + shift) / sleigh::kEvery));  // the pass now (or the last)
            const double s = sleigh::summon(now, shift);
            CHECK(s >= shift);
            double along = -1.0;
            const int64_t n = sleigh::passAt(now + s, along);
            CHECK(n > before);  // a pass of its own: begun anew ahead of the eye
            CHECK(std::fabs(along - sleigh::kCalledAlong) < 1e-6);
            double next = -1.0;
            CHECK(sleigh::passAt(now + s + sleigh::kEvery, next) == n + 1);
            CHECK(std::fabs(next - sleigh::kCalledAlong) < 1e-6);
        }
    }
    CHECK(sleigh::kCalledAlong > 0.1 && sleigh::kCalledAlong < 0.3);  // off the view yet, the bells soft
}
