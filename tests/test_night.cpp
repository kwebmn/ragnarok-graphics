#include <cmath>
#include <fstream>
#include <iterator>
#include <string>

#include "core/config.hpp"
#include "core/daylight.hpp"
#include "core/effect_groups.hpp"
#include "core/night_look.hpp"
#include "core/region_look.hpp"
#include "core/seasons.hpp"
#include "core/settings/schema.hpp"
#include "core/sun_shadows.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(night_always_by_the_clock) {
    // 2.6.19, «Часы» the master (the user's choice): the night goes by the clock always - dusk from 20:00, deep from
    // 21:00 to 5:00, dawn to 6:00 - at its strength alone (effects.night_strength; 0: none)
    EffectSettings e;
    e.nightStrength = 60;
    CHECK(nightAmount(e, 12, 0) == 0);
    CHECK(nightAmount(e, 23, 30) == 60);
    CHECK(nightAmount(e, 3, 0) == 60);
    CHECK(nightAmount(e, 20, 30) == 30);  // dusk
    CHECK(nightAmount(e, 5, 30) == 30);   // dawn
    CHECK(nightAmount(e, 6, 0) == 0);
    e.nightStrength = 0;
    CHECK(nightAmount(e, 23, 30) == 0);
    CHECK(effectsOff().nightNow == 0);
}

TEST(night_and_day_follow_the_chosen_clock) {
    // 2.6.11: the minute the effects go by - the day's sun, the night, the creatures, the dew, the fog - is the chosen
    // moment when there is one, the computer's otherwise
    EffectSettings e;
    e.nightStrength = 60;
    e.clock = daylight::kClockNight;
    applyClock(e, 13 * 60);  // the computer says noon
    CHECK_EQ(e.dayNow, 0);
    CHECK_EQ(e.nightNow, 60);
    e.clock = daylight::kClockDay;
    applyClock(e, 23 * 60);  // the computer says night
    CHECK_EQ(e.dayNow, 13 * 60);
    CHECK_EQ(e.nightNow, 0);
    e.clock = daylight::kClockAuto;
    applyClock(e, 23 * 60);
    CHECK_EQ(e.dayNow, 23 * 60);
    CHECK_EQ(e.nightNow, 60);
    e.clock = daylight::kClockServer;  // 2.6.19: the server's word, as the server clock makes it a minute
    applyClock(e, 13 * 60, 0);
    CHECK_EQ(e.dayNow, 0);
    CHECK_EQ(e.nightNow, 60);
    applyClock(e, 23 * 60, -1);  // nothing heard from the server: day
    CHECK_EQ(e.dayNow, 13 * 60);
    CHECK_EQ(e.nightNow, 0);
}

TEST(night_in_old_files_goes_by_the_clock_too) {
    // 2.6.19: an old file's night and night_clock switches are not read - the night is the clock's, at 60 %
    EffectSettings e = parseConfig("[effects]\nnight = 0\nnight_clock = 0\n").effects;
    applyClock(e, 23 * 60);
    CHECK_EQ(e.nightNow, 60);
}

// 3.0.27-beta.52: the light of the time as numbers - the night's pass over the drawn world and the land painted on the
// sky take the same ones, through the same function of the shaders
TEST(night_the_painted_land_in_the_drawn_worlds_light) {
    EffectSettings e;
    e.nightStrength = 60;
    applyClock(e, 13 * 60);
    e.dayCycle = false;
    const night_look::Look noon = night_look::of(e, region_look::Look{}, seasons::Cool{}, 0.0f);
    for (int k = 0; k < 3; ++k) CHECK(noon.tint[k] == 1.0f && noon.cool[k] == 0.0f);
    CHECK(noon.saturation == 0.0f && noon.amount == 0.0f && noon.deep == 0.0f && noon.winterLight == 0.0f);
    e.nightNow = 150;  // the deep night
    e.moonLight = true;
    e.moonStrength = 80;
    region_look::Look region;
    region.tint[2] = 1.1f;
    region.saturation = 0.9f;
    seasons::Cool cool;
    cool.tint[0] = 0.95f;
    cool.saturation = 0.9f;
    const night_look::Look deep = night_look::of(e, region, cool, 0.5f);
    CHECK(deep.amount == 1.0f && deep.deep == 0.5f && std::fabs(deep.moon - 0.8f) < 1e-6f);
    CHECK(deep.tint[2] == 1.1f && std::fabs(deep.cool[0] + 0.05f) < 1e-6f && deep.winterLight == 0.5f);
    CHECK(std::fabs(deep.saturation - (0.81f - 1.0f)) < 1e-6f);
    e.moonLight = false;
    CHECK(night_look::of(e, region, cool, 0.5f).moon == 0.0f);

    std::ifstream f(std::string(UAGFX_SOURCE_DIR) + "/src/win/gpu/shaders.cpp", std::ios::binary);
    const std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    const size_t land = s.find("float3 skyPanorama("), sky = s.find("float3 skyAlong(");
    const size_t night = s.find("float4 night_ps(");
    CHECK(land != std::string::npos && sky != std::string::npos && night != std::string::npos);
    if (land == std::string::npos || sky == std::string::npos || night == std::string::npos) return;
    const std::string panorama = s.substr(land, sky - land), pass = s.substr(night, s.find("\n}\n", night) - night);
    CHECK(panorama.find("nightOf(") != std::string::npos);
    CHECK(pass.find("nightOf(") != std::string::npos);
    CHECK(panorama.find("1.25)") != std::string::npos);  // horizon::kReliefMost
}

TEST(night_none_with_the_effects_set_off) {
    // «Якість: Вимк.» - the game's own picture: no night either
    EffectSettings e = effect_groups::effective(parseConfig("[effects]\npreset = off\n").effects, 3);
    applyClock(e, 23 * 60);
    CHECK_EQ(e.nightNow, 0);
    e = effect_groups::effective(parseConfig("[effects]\npreset = weak\n").effects, 3);
    applyClock(e, 23 * 60);
    CHECK_EQ(e.nightNow, 60);
}

TEST(deep_night_near_black_whatever_the_strength) {
    // 2.7.16 (the user: «ночь какая-то светлая, возможно надо ввести ещё одну ночь, когда вообще темно» - chose a
    // choice of «Годинник» of its own): «Глибока ніч» at 3:00, past the strength's whole night (night_ps darkens
    // further above 100) - but none where the night is off (0 %: the effects' set «off» makes it so)
    EffectSettings e;
    e.nightStrength = 30;
    e.clock = daylight::kClockDeepNight;
    applyClock(e, 13 * 60);  // the computer says noon
    CHECK_EQ(e.dayNow, 3 * 60);
    CHECK_EQ(e.nightNow, 200);
    e.nightStrength = 100;
    applyClock(e, 13 * 60);
    CHECK_EQ(e.nightNow, 200);
    e.nightStrength = 0;
    applyClock(e, 13 * 60);
    CHECK_EQ(e.nightNow, 0);
    const Config deep = parseConfig("[effects]\nclock = deep_night\n");
    CHECK(deep.effects.clock == daylight::kClockDeepNight);
    CHECK(settings::tokenOf(*settings::findSetting("effects.clock"), deep) == "deep_night");
}

TEST(night_lights_moon_on_by_default) {
    // 2.7.18 (the user: «очень темно ночью, надо продумать какой-то источник освещения типа луна светит ... и такие
    // вещи как светлячки, скилы должны освещать»): the moon lights the night, the fireflies in the grass the ground
    // under them. 2.7.19 (the user: «свет вокруг героя так себе, его можно убрать»): the light about the hero gone.
    const Config c = parseConfig("");
    CHECK(c.effects.moonLight && c.effects.moonStrength == 100);
    CHECK(c.effects.firefliesLight);
    const Config off = parseConfig("[effects]\nmoon_light = 0\nmoon_strength = 150\nfireflies_light = 0\n");
    CHECK(!off.effects.moonLight && !off.effects.firefliesLight && off.effects.moonStrength == 150);
    CHECK(!effectsOff().moonLight);
    const effect_groups::Member* moon = effect_groups::memberOf("effects.moon_light");
    CHECK(moon && moon->group == effect_groups::Time && moon->level == 1);
    CHECK(effect_groups::memberOf("effects.hero_light") == nullptr);
    CHECK(settings::findSetting("effects.hero_light") == nullptr);
}

TEST(night_moon_beams_on_by_default) {
    // 2.7.20 (the user: «хочется чтобы было видно сам луч света луны на карте»): the moon's beams on the ground, a
    // part of the moonlight - on with it, off with the effects
    const Config c = parseConfig("");
    CHECK(c.effects.moonBeams);
    CHECK(!parseConfig("[effects]\nmoon_beams = 0\n").effects.moonBeams);
    CHECK(!effectsOff().moonBeams);
}

// 3.0.29-beta.18 (the survey 30.12, 3): the world's night ahead of its strength, none and all as they were
TEST(night_shown_amount) {
    CHECK(night_look::shownAmount(0.0f) == 0.0f && night_look::shownAmount(1.0f) == 1.0f);
    CHECK(std::fabs(night_look::shownAmount(0.6f) - 0.769f) < 0.002f);
    CHECK(sun_shadows::shadeShare(0.0f, 0.0f) == 1.0f);
    CHECK(std::fabs(sun_shadows::shadeShare(1.0f, 0.0f) - sun_shadows::kNightShade) < 1e-5f);
    CHECK(std::fabs(sun_shadows::shadeShare(0.0f, 1.0f) - sun_shadows::kRainShade) < 1e-5f);
}
