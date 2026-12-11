#include <algorithm>
#include <cmath>
#include <vector>

#include "core/holiday.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 21-23, its question 7: the holiday by
// itself from 15.12 to 15.01, a choice of its own)

TEST(holiday_days_by_the_calendar) {
    CHECK(holiday::on(holiday::kAuto, 12, 15));
    CHECK(holiday::on(holiday::kAuto, 12, 31));
    CHECK(holiday::on(holiday::kAuto, 1, 1));
    CHECK(holiday::on(holiday::kAuto, 1, 15));
    CHECK(!holiday::on(holiday::kAuto, 12, 14));
    CHECK(!holiday::on(holiday::kAuto, 1, 16));
    CHECK(!holiday::on(holiday::kAuto, 7, 1));
    CHECK(holiday::on(holiday::kAlways, 7, 1));  // to see it on any day
    CHECK(!holiday::on(holiday::kNever, 12, 31));
}

TEST(holiday_fireworks_at_the_new_years_midnight) {
    using holiday::fireworksAt;
    CHECK(fireworksAt(holiday::kAuto, 12, 31, 23, 59, 59.0) == 0.0f);
    CHECK(fireworksAt(holiday::kAuto, 1, 1, 0, 0, 0.0) == 0.0f);  // eased in from nothing
    CHECK(fireworksAt(holiday::kAuto, 1, 1, 0, 1, 0.0) == 1.0f);
    CHECK(fireworksAt(holiday::kAuto, 1, 1, 0, 9, 59.9) < 0.1f);
    CHECK(fireworksAt(holiday::kAuto, 1, 1, 0, 10, 0.0) == 0.0f);
    CHECK(fireworksAt(holiday::kAuto, 1, 1, 1, 0, 30.0) == 0.0f);  // not every hour
    CHECK(fireworksAt(holiday::kAuto, 1, 2, 0, 1, 0.0) == 0.0f);   // nor every midnight
    CHECK(fireworksAt(holiday::kAlways, 7, 3, 14, 0, 30.0) == 1.0f);  // «always»: each hour's first minute too
    CHECK(fireworksAt(holiday::kAlways, 7, 3, 14, 1, 0.0) == 0.0f);
    CHECK(fireworksAt(holiday::kAlways, 1, 1, 0, 5, 0.0) == 1.0f);
    CHECK(fireworksAt(holiday::kNever, 1, 1, 0, 1, 0.0) == 0.0f);
}

// 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 5): the first star of the Holy Supper - on
// the computer's calendar from 24.12 noon to 25.12 noon (the sky's own night shows it, from dusk); «always» every
// night; «never» none
TEST(holiday_first_star_on_the_holy_suppers_evening) {
    using holiday::firstStarOn;
    CHECK(firstStarOn(holiday::kAuto, 12, 24, 12));
    CHECK(firstStarOn(holiday::kAuto, 12, 24, 20));
    CHECK(firstStarOn(holiday::kAuto, 12, 24, 23));
    CHECK(firstStarOn(holiday::kAuto, 12, 25, 0));  // the night goes on past midnight
    CHECK(firstStarOn(holiday::kAuto, 12, 25, 11));
    CHECK(!firstStarOn(holiday::kAuto, 12, 24, 11));  // not the morning before
    CHECK(!firstStarOn(holiday::kAuto, 12, 25, 12));
    CHECK(!firstStarOn(holiday::kAuto, 12, 25, 20));  // nor the next evening
    CHECK(!firstStarOn(holiday::kAuto, 12, 23, 20));
    CHECK(!firstStarOn(holiday::kAuto, 1, 6, 20));
    CHECK(!firstStarOn(holiday::kAuto, 11, 24, 20));
    CHECK(firstStarOn(holiday::kAlways, 7, 3, 21));  // «always»: every night
    CHECK(firstStarOn(holiday::kAlways, 7, 3, 9));
    CHECK(!firstStarOn(holiday::kNever, 12, 24, 20));
}

TEST(holiday_bursts_a_few_at_once_up_in_the_air) {
    const double midnight = 1767225600.0;  // 1.1.2026 00:00 UTC - any moment does
    CHECK(holiday::burstsAt(midnight + 60.0, 0.0f).empty());
    size_t most = 0, total = 0;
    for (double t = midnight; t < midnight + 180.0; t += 0.2) {
        const std::vector<holiday::Burst> b = holiday::burstsAt(t, 1.0f);
        most = std::max(most, b.size());
        total += b.size();
        for (const holiday::Burst& x : b) {
            const double age = t - x.launch;
            CHECK(age >= 0.0 && age < double(holiday::kRise + holiday::kLife));
            CHECK(x.up >= 120.0f && x.up <= 240.0f && x.radius >= 30.0f && x.radius <= 70.0f);
            CHECK(std::hypot(x.x, x.z) >= 370.0f && std::hypot(x.x, x.z) <= 670.0f);
            CHECK(x.screenX >= 0.08f && x.screenX <= 0.92f && x.screenY >= 0.1f && x.screenY <= 0.5f);
            CHECK(x.palette >= 0 && x.palette < holiday::kPalette);
        }
    }
    CHECK(most >= 2 && most <= size_t(holiday::kMost));
    CHECK(total > 300);
    // every player's the same at the same moment (by the clock alone)
    const std::vector<holiday::Burst> a = holiday::burstsAt(midnight + 30.0, 1.0f);
    const std::vector<holiday::Burst> b = holiday::burstsAt(midnight + 30.0, 1.0f);
    CHECK(a.size() == b.size());
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) CHECK(a[i].launch == b[i].launch && a[i].x == b[i].x);
    // fewer as the show eases
    size_t half = 0;
    for (double t = midnight; t < midnight + 180.0; t += 0.2) half += holiday::burstsAt(t, 0.3f).size();
    CHECK(half < total / 2);
}

TEST(holiday_a_rocket_rises_then_bursts) {
    holiday::Burst b;
    b.launch = 100.0;
    b.up = 200.0f;
    b.radius = 50.0f;
    b.palette = 2;
    CHECK(holiday::sparksAt(b, 99.9).empty());  // not launched yet
    CHECK(holiday::sparksAt(b, 100.0 + holiday::kRise + holiday::kLife + 0.01).empty());  // gone
    const std::vector<holiday::Spark> rising = holiday::sparksAt(b, 100.4);
    CHECK(rising.size() == 1);
    CHECK(rising[0].y > 0.0f && rising[0].y < b.up);  // under the burst's place (y down), on its way up
    CHECK(rising[0].vy < 0.0f);
    CHECK(rising[0].size == holiday::kSparkSize);
    const std::vector<holiday::Spark> early = holiday::sparksAt(b, 100.0 + holiday::kRise + 0.1);
    CHECK(early.size() == size_t(holiday::kSparks) + 1);  // and the flash
    int flashes = 0;
    for (const holiday::Spark& s : early) {
        flashes += s.size > holiday::kSparkSize ? 1 : 0;
        CHECK(s.colour >= 0 && s.colour < holiday::kPalette);
        CHECK(s.bright > 0.0f && s.bright <= 1.0f);
    }
    CHECK(flashes == 1);
    CHECK(holiday::sparksAt(b, 100.0 + holiday::kRise + 0.5).size() == size_t(holiday::kSparks));  // the flash over
}

TEST(holiday_sparks_spread_fall_and_fade) {
    holiday::Burst b;
    b.launch = 0.0;
    b.up = 200.0f;
    b.radius = 50.0f;
    const auto mean = [&](double at, float holiday::Spark::*field, bool distance) {
        float sum = 0.0f;
        const std::vector<holiday::Spark> all = holiday::sparksAt(b, at);
        for (const holiday::Spark& s : all)
            sum += distance ? std::sqrt(s.x * s.x + s.y * s.y + s.z * s.z) : s.*field;
        return sum / float(all.size());
    };
    const double burst = double(holiday::kRise);
    CHECK(mean(burst + 0.05, &holiday::Spark::x, true) < 0.4f * b.radius);  // all close at first
    CHECK(mean(burst + 1.0, &holiday::Spark::x, true) > 0.7f * b.radius);   // out to its size
    CHECK(mean(burst + 1.6, &holiday::Spark::y, false) > mean(burst + 0.3, &holiday::Spark::y, false));  // falling
    CHECK(mean(burst + 1.8, &holiday::Spark::bright, false) < 0.5f * mean(burst + 0.3, &holiday::Spark::bright, false));
    for (const holiday::Spark& s : holiday::sparksAt(b, burst + 1.0))
        CHECK(std::sqrt(s.x * s.x + s.z * s.z) <= 1.1f * b.radius);
}
