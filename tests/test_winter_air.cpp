#include <cmath>

#include "core/climate.hpp"
#include "core/config.hpp"
#include "core/daylight.hpp"
#include "core/seasons.hpp"
#include "core/view3d.hpp"
#include "core/weather.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.25-beta.5 (the owner 9.12 «делай все, все нравится» - the seasons page's second beta: items 5, 15, 16, 18, 19)

TEST(winter_snowfall_once_in_two_hours_for_twenty_minutes) {
    const double from = 1765000800.0;  // a whole span's start (2 h), 9.12.2025
    for (int span = 0; span < 12; ++span) {  // a day of them: each one snowfall, 20 minutes long, whole in its middle
        const double s0 = from + span * double(weather::kSnowEvery);
        double falling = 0.0;
        float most = 0.0f;
        for (double t = s0; t < s0 + weather::kSnowEvery; t += 5.0) {
            const float f = weather::snowfallAt(t);
            CHECK(f >= 0.0f && f <= 1.0f);
            if (f > 0.0f) falling += 5.0;
            most = std::max(most, f);
        }
        CHECK(most == 1.0f);
        CHECK(std::fabs(falling - double(2 * weather::kSnowRise + weather::kSnowHold)) <= 10.0);
        // its start as the schedule tells it: nothing before, the whole of it in its middle
        const double start = weather::snowfallStart(s0 + 1.0);
        CHECK(start >= s0 && start + 2 * weather::kSnowRise + weather::kSnowHold <= s0 + weather::kSnowEvery);
        CHECK(weather::snowfallAt(start - 1.0) == 0.0f);
        CHECK(weather::snowfallAt(start + weather::kSnowRise + weather::kSnowHold / 2.0) == 1.0f);
    }
    CHECK(2 * weather::kSnowRise + weather::kSnowHold == 20 * 60);
}

TEST(winter_blizzard_now_and_then_a_minute_and_a_half) {
    const double from = 1765000800.0;
    double blowing = 0.0;
    for (double t = from; t < from + weather::kBlizzardEvery; t += 1.0)
        if (weather::blizzardAt(t) > 0.0f) blowing += 1.0;
    CHECK(std::fabs(blowing - double(2 * weather::kBlizzardRise + weather::kBlizzardHold)) <= 2.0);
    // not the sandstorm's moment: the two schedules their own
    bool differs = false;
    for (double t = from; t < from + 6 * 3600.0 && !differs; t += 7.0)
        differs = (weather::blizzardAt(t) > 0.0f) != (weather::stormAt(t) > 0.0f);
    CHECK(differs);
}

TEST(winter_rain_turns_to_snow_and_the_leaves_stop) {
    using weather::Kind;
    CHECK(weather::seasonal(Kind::Rain, "einbroch", 1) == Kind::Snow);  // «зимой вместо дождя — снег»
    CHECK(weather::seasonal(Kind::Rain, "niflheim", 12) == Kind::Snow);
    CHECK(weather::seasonal(Kind::Rain, "einbroch", 7) == Kind::Rain);
    CHECK(weather::seasonal(Kind::Leaves, "payon", 1) == Kind::None);  // the crowns in rime: no leaves falling
    CHECK(weather::seasonal(Kind::Leaves, "payon", 10) == Kind::Leaves);
    CHECK(weather::seasonal(Kind::Sand, "morocc", 1) == Kind::Sand);
    CHECK(weather::seasonal(Kind::Snow, "xmas", 7) == Kind::Snow);
    CHECK(weather::seasonal(Kind::None, "prt_fild08", 1) == Kind::None);  // the schedule's snow is drawn by itself
}

TEST(winter_february_deeper_then_the_thaw) {
    using climate::Winter;
    // «декабрь — пятнами, январь — весь, февраль — глубже, март — оттепель с лужами»
    CHECK(climate::snowIn(Winter::Normal, 12) < climate::snowIn(Winter::Normal, 1));
    CHECK(climate::snowIn(Winter::Normal, 2) > climate::snowIn(Winter::Normal, 1));
    CHECK(climate::snowIn(Winter::Normal, 3) > 0.0f && climate::snowIn(Winter::Normal, 3) < 0.3f);
    CHECK(climate::thawIn(Winter::Normal, 3) >= 0.5f);
    CHECK(climate::thawIn(Winter::Normal, 1) == 0.0f && climate::thawIn(Winter::Normal, 4) == 0.0f);
    CHECK(climate::thawIn(Winter::Heavy, 4) > 0.0f && climate::snowIn(Winter::Heavy, 4) > 0.0f);  // a month later
    CHECK(climate::thawIn(Winter::Heavy, 3) == 0.0f);
    CHECK(climate::thawIn(Winter::Light, 3) > 0.0f && climate::snowIn(Winter::Light, 3) == 0.0f);
    CHECK(climate::thawIn(Winter::Rime, 3) == 0.0f && climate::thawIn(Winter::None, 3) == 0.0f);
    living::Place field;
    const seasons::Look march = seasons::of("prt_fild08", 3, true, field);
    CHECK(march.wet >= 0.5f && march.snow > 0.0f && march.lush == 0.0f);
    CHECK(seasons::of("prt_fild08", 1, true, field).wet == 0.0f);
    CHECK(seasons::of("prt_fild08", 3, false, field).wet == 0.0f);  // indoors none
    seasons::Look a, b;
    b.wet = 0.6f;
    CHECK(!seasons::same(a, b));
    CHECK(seasons::ease(a, b, 1.0f, 2.0f).wet == 0.5f);  // a whole step in the fade's seconds, as the snow's
}

TEST(winter_ice_on_a_normal_or_heavy_winters_water) {
    using climate::Winter;
    CHECK(climate::iceIn(Winter::Normal, 0.7f) == 1.0f);
    CHECK(climate::iceIn(Winter::Heavy, 0.85f) == 1.0f);
    CHECK(climate::iceIn(Winter::Normal, 0.2f) == 0.0f);  // March's thaw: open water
    CHECK(climate::iceIn(Winter::Normal, 0.45f) > 0.0f && climate::iceIn(Winter::Normal, 0.45f) < 0.5f);  // December
    CHECK(climate::iceIn(Winter::Light, 0.45f) == 0.0f);  // Payon's river runs
    CHECK(climate::iceIn(Winter::Rime, 0.25f) == 0.0f);
    CHECK(climate::iceIn(Winter::None, 1.0f) == 0.0f);
}

TEST(winter_snowfall_lays_snow_that_melts_after) {
    const double start = weather::snowfallStart(1765000800.0 + 1.0);
    const double length = double(2 * weather::kSnowRise + weather::kSnowHold);
    CHECK(seasons::fallenAt(start - 1.0) == 0.0f || seasons::fallenAt(start - 1.0) < seasons::kFallen);
    const float half = seasons::fallenAt(start + length / 2.0);
    const float end = seasons::fallenAt(start + length);
    CHECK(half > 0.0f && half < end);
    CHECK(std::fabs(end - seasons::kFallen) < 1e-4f);
    CHECK(std::fabs(seasons::fallenAt(start + length + seasons::kMeltSeconds / 2.0) - seasons::kFallen / 2.0f) < 1e-3f);
    CHECK(seasons::fallenAt(start + length + seasons::kMeltSeconds + 1.0) == 0.0f ||
          weather::snowfallStart(start + length + seasons::kMeltSeconds + 1.0) != start);
    seasons::Look l;
    l.snow = 0.5f;
    CHECK(std::fabs(seasons::withFallen(l, 0.25f).snow - 0.75f) < 1e-6f);
    l.snow = 0.9f;
    CHECK(seasons::withFallen(l, 0.25f).snow == 1.0f);
    l.snow = 0.0f;  // no winter there: nothing lies
    CHECK(seasons::withFallen(l, 0.25f).snow == 0.0f);
}

TEST(winter_short_day) {
    using climate::Winter;
    CHECK(climate::shortDayIn(Winter::Normal, 12) == 1.0f && climate::shortDayIn(Winter::Normal, 1) == 1.0f);
    CHECK(climate::shortDayIn(Winter::Light, 11) == 0.5f && climate::shortDayIn(Winter::Heavy, 2) == 0.5f);
    CHECK(climate::shortDayIn(Winter::Normal, 7) == 0.0f && climate::shortDayIn(Winter::None, 1) == 0.0f);
    for (int m = 0; m < 1440; m += 7) CHECK(daylight::winterMinute(m, 0.0f) == m);  // the usual day as it is
    // the deepest winter's: the sun up at 7:30 (the day's own 6:00), down at 17:00 (its 20:00)
    CHECK(daylight::winterMinute(7 * 60 + 30, 1.0f) == 6 * 60);
    CHECK(daylight::winterMinute(17 * 60, 1.0f) == 20 * 60);
    CHECK(daylight::winterMinute((7 * 60 + 30 + 17 * 60) / 2, 1.0f) == 13 * 60);  // noon in the middle
    int last = daylight::winterMinute(7 * 60 + 30, 1.0f), turns = 0;
    for (int m = 7 * 60 + 31; m < 7 * 60 + 30 + 1440; ++m) {  // a whole day on: always forward, round once
        const int w = daylight::winterMinute(m % 1440, 1.0f);
        CHECK(w >= 0 && w < 1440);
        if (w < last) ++turns;
        last = w;
    }
    CHECK(turns == 1);
    // at 18:30 of the deepest winter the night has come (the day's own past 21:00)
    CHECK(daylight::winterMinute(18 * 60 + 30, 1.0f) >= 21 * 60);
}

TEST(winter_cool_look) {
    const seasons::Cool none = seasons::coolOf(0.0f);
    CHECK(none.tint[0] == 1.0f && none.tint[1] == 1.0f && none.tint[2] == 1.0f && none.saturation == 1.0f);
    const seasons::Cool deep = seasons::coolOf(0.7f);
    CHECK(deep.tint[2] > 1.0f && deep.tint[0] < 1.0f && deep.tint[0] > 0.9f);  // soft
    CHECK(deep.saturation < 1.0f && deep.saturation > 0.85f);
    CHECK(seasons::coolOf(0.3f).tint[2] < deep.tint[2]);
}

TEST(winter_in_the_skys_parts) {
    CHECK(view3d::winterPart(0.0f) == 0);
    CHECK(view3d::winterPart(1.0f) == 15 << view3d::kWinterShift);
    CHECK((view3d::winterPart(1.0f) & 511) == 0);  // above every other part
    CHECK(view3d::winterPart(0.5f) == 8 << view3d::kWinterShift);
    CHECK(view3d::winterPart(2.0f) == view3d::winterPart(1.0f));
}

TEST(winter_weather_drawn_now) {
    using weather::Kind;
    // the map's own weather, the season's with the snowfall's box on and the weather left to the map
    CHECK(weather::drawnKind(weather::kWeatherAuto, "einbroch", 1, true) == Kind::Snow);
    CHECK(weather::drawnKind(weather::kWeatherAuto, "einbroch", 1, false) == Kind::Rain);
    CHECK(weather::drawnKind(weather::kWeatherRain, "prt_fild08", 1, true) == Kind::Rain);  // the player's choice
    CHECK(weather::drawnKind(weather::kWeatherClear, "einbroch", 1, true) == Kind::None);
    const double start = weather::snowfallStart(1765000800.0 + 1.0);
    const double middle = start + weather::kSnowRise + weather::kSnowHold / 2.0;
    // the schedule's snow where the winter lays snow and the map has no weather of its own
    weather::Now n = weather::now(Kind::None, true, true, true, false, middle);
    CHECK(n.kind == Kind::Snow && n.amount == 1.0f && n.blizzard == 0.0f);
    CHECK(weather::now(Kind::None, true, true, false, false, middle).kind == Kind::None);  // no winter there
    CHECK(weather::now(Kind::None, false, true, true, false, middle).kind == Kind::None);  // its box off
    CHECK(weather::now(Kind::None, true, true, true, false, start - 600.0).kind == Kind::None);  // between them
    n = weather::now(Kind::None, true, true, true, false, start + weather::kSnowRise / 2.0);
    CHECK(n.kind == Kind::Snow && n.amount > 0.0f && n.amount < 1.0f);  // coming
    n = weather::now(Kind::Leaves, true, true, true, false, middle);
    CHECK(n.kind == Kind::Leaves && n.amount == 1.0f);  // the map's own weather as it is
    // a blizzard while snow falls on a heavy winter's land: Lutie's own snow, any moment of the blizzards' schedule
    double blowing = -1.0;
    for (double t = 1765000800.0; t < 1765000800.0 + weather::kBlizzardEvery && blowing < 0.0; t += 1.0)
        if (weather::blizzardAt(t) == 1.0f) blowing = t;
    CHECK(blowing > 0.0);
    CHECK(weather::now(Kind::Snow, true, true, true, true, blowing).blizzard == 1.0f);
    CHECK(weather::now(Kind::Snow, true, false, true, true, blowing).blizzard == 0.0f);  // its box off
    CHECK(weather::now(Kind::Snow, true, true, true, false, blowing).blizzard == 0.0f);  // not a heavy winter
    CHECK(weather::now(Kind::Rain, true, true, true, true, blowing).blizzard == 0.0f);
}

TEST(winter_short_day_on_the_computers_clock) {
    EffectSettings e;
    e.nightStrength = 100;
    e.clock = daylight::kClockAuto;
    applyClock(e, 18 * 60 + 30, -1, 1.0f);  // 18:30 of the deepest winter: night
    CHECK(e.nightNow == 100 && e.dayNow >= 21 * 60);
    applyClock(e, 18 * 60 + 30, -1, 0.0f);  // of the summer: day
    CHECK(e.nightNow == 0 && e.dayNow == 18 * 60 + 30);
    applyClock(e, 12 * 60, -1, 1.0f);
    CHECK(e.nightNow == 0);
    e.clock = daylight::kClockDay;  // a moment the player chose stays as chosen
    applyClock(e, 18 * 60 + 30, -1, 1.0f);
    CHECK(e.dayNow == 13 * 60 && e.nightNow == 0);
    e.clock = daylight::kClockServer;  // the server's night is its own
    applyClock(e, 18 * 60 + 30, 13 * 60, 1.0f);
    CHECK(e.dayNow == 13 * 60);
}

// the log tells the testers when the next snowfall comes: none to wait for while it falls
TEST(winter_next_snowfall_told) {
    const double length = double(2 * weather::kSnowRise + weather::kSnowHold);
    int checked = 0;
    for (int span = 0; span < 40 && checked < 3; ++span) {
        const double from = (880000.0 + span) * double(weather::kSnowEvery);
        const double start = weather::snowfallStart(from + 1.0);
        if (start - from < 120.0 || from + weather::kSnowEvery - (start + length) < 120.0) continue;
        CHECK(weather::untilSnowfall(start + length / 2.0) == 0.0);
        CHECK(std::fabs(weather::untilSnowfall(start - 100.0) - 100.0) < 1e-6);
        const double after = start + length + 60.0;
        const double next = weather::snowfallStart(from + weather::kSnowEvery + 1.0);
        CHECK(next > after && std::fabs(weather::untilSnowfall(after) - (next - after)) < 1e-6);
        ++checked;
    }
    CHECK(checked == 3);
}

// 3.0.25-beta.15 (the owner 10.12, the winter page's 5 «сразу»): a light snow between the scheduled snowfalls where the
// land's winter lays snow ([effects] season_flurries) - always over a normal or a heavy winter's land, now and then
// over a light one's, none over a frost's or where there is no winter; the snowfall whole while it falls; a blizzard
// with the schedule's snowfall alone
TEST(winter_light_snow_between_snowfalls) {
    using climate::Winter;
    using weather::Kind;
    const double t0 = 1765000800.0;
    CHECK(weather::flurryFor(Winter::Normal, t0) == weather::kFlurry);
    CHECK(weather::flurryFor(Winter::Heavy, t0 + 777.0) == weather::kFlurry);
    CHECK(weather::flurryFor(Winter::Rime, t0) == 0.0f);
    CHECK(weather::flurryFor(Winter::None, t0) == 0.0f);
    CHECK(weather::kFlurry > 0.1f && weather::kFlurry < 0.5f);  // sparse flakes, not a snowfall
    int falling = 0, clear = 0, whole = 0;
    for (double t = t0; t < t0 + 6.0 * weather::kFlurryEvery; t += 5.0) {
        const float f = weather::flurryFor(Winter::Light, t);
        CHECK(f >= 0.0f && f <= weather::kFlurry);
        if (f > 0.0f) ++falling; else ++clear;
        if (f == weather::kFlurry) ++whole;
    }
    const double share = double(falling) / double(falling + clear);
    CHECK(whole > 0 && clear > 0);
    CHECK(share > 0.15 && share < 0.4);  // now and then
    const double start = weather::snowfallStart(t0 + 1.0);
    const double middle = start + weather::kSnowRise + weather::kSnowHold / 2.0;
    const float light = weather::kFlurry;
    weather::Now n = weather::now(Kind::None, true, true, true, false, start - 600.0, light);
    CHECK(n.kind == Kind::Snow && n.amount == light && n.blizzard == 0.0f);  // between the snowfalls
    n = weather::now(Kind::None, true, true, true, false, middle, light);
    CHECK(n.kind == Kind::Snow && n.amount == 1.0f);  // the snowfall whole while it falls
    n = weather::now(Kind::None, false, true, true, false, middle, light);
    CHECK(n.kind == Kind::Snow && n.amount == light);  // the schedule's box off: the light snow alone
    CHECK(weather::now(Kind::None, true, true, false, false, start - 600.0, light).kind == Kind::None);  // none lying
    CHECK(weather::now(Kind::None, true, true, true, false, start - 600.0, 0.0f).kind == Kind::None);  // its box off
    CHECK(weather::now(Kind::Leaves, true, true, true, false, start - 600.0, light).kind == Kind::Leaves);
    // a heavy winter's blizzard while the schedule's snow falls, never in the light snow between
    double blowing = -1.0;
    for (double t = t0; t < t0 + 4.0 * weather::kSnowEvery && blowing < 0.0; t += 1.0)
        if (weather::blizzardAt(t) == 1.0f && weather::snowfallAt(t) == 0.0f) blowing = t;
    CHECK(blowing > 0.0);
    CHECK(weather::now(Kind::None, true, true, true, true, blowing, light).blizzard == 0.0f);
    CHECK(weather::now(Kind::Snow, true, true, true, true, blowing, light).blizzard == 1.0f);  // Lutie's own snow
}
