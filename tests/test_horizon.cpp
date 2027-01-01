#include <cmath>
#include <fstream>
#include <iterator>
#include <set>
#include <string>

#include "core/horizon.hpp"
#include "core/real_horizon_mesh.hpp"
#include "core/horizon_terrain.hpp"
#include "shader_text.hpp"
#include "test.hpp"

using namespace uagfx;
using horizon::Land;

// 3.0.22-beta.11 (the owner 19.11: «я хочу панорамы горизонта в клиенте красивые», «я хочу чтобы ты нарисовал это на
// видеокарте, не генерировал с помощью ИИ готовое»): the 3D view's horizon drawn by the card - a climate per region,
// the 360° strip's geometry, what a bake depends on and how it reaches the shader

TEST(horizon_climates_by_region) {
    CHECK(horizon::climateOf("Prontera").land == Land::Hills);
    CHECK(horizon::climateOf("Lutie").land == Land::Alps);
    CHECK(horizon::climateOf("Morroc").land == Land::Desert);
    CHECK(horizon::climateOf("Alberta").land == Land::Sea);
    CHECK(horizon::climateOf("Comodo").land == Land::Sea);
    CHECK(horizon::climateOf("Louyang").land == Land::Karst);
    CHECK(horizon::climateOf("Veins").land == Land::Canyon);
    CHECK(horizon::climateOf("Rachel").land == Land::Canyon);
    CHECK(horizon::climateOf("Niflheim").land == Land::Waste);
    CHECK(horizon::climateOf("Glast Heim").land == Land::Waste);
    const horizon::Climate a = horizon::climateOf(""), b = horizon::climateOf("Prontera");
    CHECK(a.land == b.land && a.seed == b.seed && a.mountAmp == b.mountAmp && a.grass.g == b.grass.g);
    const char* const regions[] = {"Alberta", "Amatsu",  "Ayothaya", "Comodo",   "Einbroch", "Geffen",   "Glast Heim",
                                   "Hugel",   "Juno",    "Kunlun",   "Lighthalzen", "Louyang", "Lutie",  "Morroc",
                                   "Niflheim", "Payon",  "Prontera", "Rachel",   "Umbala",   "Veins"};
    std::set<uint32_t> seeds;
    for (const char* r : regions) seeds.insert(horizon::climateOf(r).seed);
    CHECK_EQ(seeds.size(), size_t(20));
}

// 3.0.22-beta.13 (R-VDN9YH «очень размыто»: 4096 round the circle, a texel some 5 pixels wide on the owner's 4K
// screen): the strip by the card (effect_groups::cardLevel) - 8192 x 768 from 8 GB on Direct3D 12, 4096 x 384 from
// 4 GB, 2048 x 192 else; whole rows a frame, a few - the bake a second or two, a frame's share of it small
TEST(horizon_strip_geometry) {
    const horizon::Level sharp = horizon::levelForCard(3), full = horizon::levelForCard(2),
                         weak = horizon::levelForCard(1);
    CHECK(sharp.width == 8192 && sharp.height == 896 && sharp.steps == 128 && sharp.shadowSteps == 24);
    CHECK(full.width == 4096 && full.height == 448 && full.steps == 128 && full.shadowSteps == 24);
    CHECK(weak.width == 2048 && weak.height == 224 && weak.steps == 64 && weak.shadowSteps == 0);
    CHECK(horizon::levelForCard(0).width == 2048 && horizon::levelForCard(4).width == 8192);
    const auto near = [](float a, float b) { return std::fabs(a - b) < 1e-5f; };
    CHECK(near(horizon::uOf(1, 0), 0.0f));
    CHECK(near(horizon::uOf(0, 1), 0.25f));
    CHECK(near(horizon::uOf(-1, 0), 0.5f));
    CHECK(near(horizon::uOf(0, -1), 0.75f));
    CHECK(near(horizon::rowOfRise(horizon::kRiseHigh), 0.0f));
    CHECK(near(horizon::riseOfRow(3.0f / 7.0f), 0.15f));
}

// 3.0.27-beta.59 (ve_fild05's south east, ve_fild06's south west: the land drawn in 3D ends up to 460 lower than the
// ground under the eye - 60 pixels under the strip's last row, with which the sky goes on straight down: the far sea
// cut off from the land by upright edges): a seventh more rows for what lies so far under the horizon, those over it as
// fine as they were; the shader's strip by the same rows
TEST(horizon_strip_rows_under_the_horizon) {
    const auto near = [](float a, float b) { return std::fabs(a - b) < 1e-5f; };
    CHECK(near(horizon::rowOfRise(horizon::kRiseLow), 6.0f / 7.0f));
    CHECK(near(horizon::rowOfRise(horizon::kRiseEnd), 1.0f) && horizon::kRiseEnd <= -0.155f);
    CHECK(horizon::rowOfRise(horizon::kRiseEnd - 0.05f) > 1.0f);
    CHECK(horizon::rowOfRise(horizon::kRiseHigh + 0.05f) < 0.0f);
    for (int k = 0; k <= 140; ++k) {
        const float row = float(k) / 140.0f;
        CHECK(near(horizon::rowOfRise(horizon::riseOfRow(row)), row));
    }
    for (const int card : {1, 2, 3}) {
        const float rows = float(horizon::levelForCard(card).height);
        const float before = 0.4f / (card == 1 ? 192.0f : card == 2 ? 384.0f : 768.0f);
        CHECK(near(horizon::riseOfRow(0.0f) - horizon::riseOfRow(1.0f / rows), before));
    }
    const hlsl::Shader s;
    for (float rise = -0.2f; rise < 0.4f; rise += 0.005f) CHECK(near(s.hzRowOfRise(rise), horizon::rowOfRise(rise)));
}

TEST(horizon_wanted) {
    CHECK(horizon::wanted(true, true, true, false));
    CHECK(!horizon::wanted(false, true, true, false));
    CHECK(!horizon::wanted(true, false, true, false));
    CHECK(!horizon::wanted(true, true, false, false));
    CHECK(!horizon::wanted(true, true, true, true));
}

// The CPU twin of the bake shader's land (core/horizon_terrain; shaders.cpp hz... the same math): its shape, its
// materials and the ray's march - the tests and the preview tool see what the card draws

namespace {

const char* const kRegions[] = {"Alberta", "Amatsu",  "Ayothaya", "Comodo",      "Einbroch", "Geffen", "Glast Heim",
                                "Hugel",   "Juno",    "Kunlun",   "Lighthalzen", "Louyang",  "Lutie",  "Morroc",
                                "Niflheim", "Payon",  "Prontera", "Rachel",      "Umbala",   "Veins"};

float meanOnCircle(const horizon::Climate& c, float radius) {
    float sum = 0.0f;
    for (int k = 0; k < 64; ++k) {
        const float a = 6.2831853f * float(k) / 64.0f;
        sum += horizon::heightAt(c, 1500.0f, radius * std::cos(a), radius * std::sin(a));
    }
    return sum / 64.0f;
}

bool within(const horizon::Rgb& a, const horizon::Rgb& b, float d) {
    return std::fabs(a.r - b.r) <= d && std::fabs(a.g - b.g) <= d && std::fabs(a.b - b.b) <= d;
}

}  // namespace

TEST(horizon_terrain_shape) {
    const horizon::Climate hills = horizon::climateOf("Prontera"), alps = horizon::climateOf("Lutie");
    CHECK(horizon::heightAt(hills, 1500.0f, 100.0f, 200.0f) == 0.0f);  // the map itself
    CHECK(horizon::heightAt(hills, 1500.0f, 5000.0f, -2500.0f) == horizon::heightAt(hills, 1500.0f, 5000.0f, -2500.0f));
    CHECK(meanOnCircle(hills, 10000.0f) > meanOnCircle(hills, 3500.0f));
    CHECK(meanOnCircle(alps, 10000.0f) > meanOnCircle(alps, 3500.0f));
    const horizon::Climate sea = horizon::climateOf("Alberta"), desert = horizon::climateOf("Morroc");
    bool below = false, under = true;
    for (int k = 0; k < 256; ++k) {
        const float a = 6.2831853f * float(k) / 256.0f;
        below = below || horizon::heightAt(sea, 1500.0f, 8000.0f * std::cos(a), 8000.0f * std::sin(a)) < 0.0f;
        under = under && horizon::heightAt(desert, 1500.0f, 8000.0f * std::cos(a), 8000.0f * std::sin(a)) <
                             desert.mountAmp + desert.hillAmp;
    }
    CHECK(below);
    CHECK(under);
}

TEST(horizon_terrain_materials) {
    const horizon::Climate alps = horizon::climateOf("Lutie");
    CHECK(within(horizon::albedoAt(alps, 7000.0f, 300.0f, alps.snowLine + 400.0f, 0.9f), alps.snow, 0.1f));
    CHECK(within(horizon::albedoAt(alps, 7000.0f, 300.0f, alps.snowLine + 400.0f, 0.4f), alps.rock, 0.15f));
    const horizon::Climate sea = horizon::climateOf("Alberta");
    const horizon::Rgb water = horizon::albedoAt(sea, 7000.0f, 300.0f, -30.0f, 1.0f);
    CHECK(water.b > water.r);  // the sea is blue
}

TEST(horizon_terrain_march) {
    const horizon::Climate hills = horizon::climateOf("Prontera");
    const float pixel = 6.2831853f / 4096.0f;
    const horizon::Hit ground = horizon::march(hills, 1500.0f, horizon::kEyeHeight, 1.0f, -0.02f, 0.0f, 128, pixel);
    CHECK(ground.hit && ground.coverage == 1.0f && ground.distance > 1500.0f);
    // the strip's top row is sky in every climate all round: no land cut flat by it
    for (const char* region : kRegions) {
        const horizon::Climate c = horizon::climateOf(region);
        for (int k = 0; k < 32; ++k) {
            const float a = 6.2831853f * float(k) / 32.0f;
            const float flat = std::sqrt(1.0f - horizon::kRiseHigh * horizon::kRiseHigh);
            const horizon::Hit top = horizon::march(c, 1500.0f, horizon::kEyeHeight, flat * std::cos(a),
                                                    horizon::kRiseHigh, flat * std::sin(a), 128, pixel);
            if (top.hit || top.coverage > 0.0f) std::printf("  %s: land at the top row, way %d\n", region, k);
            CHECK(!top.hit && top.coverage == 0.0f);
        }
    }
}

namespace {
// the light of the land painted on the horizon as the shaders have it: by the time, by the height of what gives it
struct Light {
    hlsl::float3 sun, ambient;
};
Light lightAt(float night) {
    Light l;
    hlsl::Shader().hzLightAt(night, l.sun, l.ambient);
    return l;
}
Light lightAt(float night, float rise) {
    Light l;
    hlsl::Shader().hzLightFor(night, rise, l.sun, l.ambient);
    return l;
}
}  // namespace

// The panorama's light by the time: the night darker, the dusk warmer than the day
TEST(horizon_light_by_the_night) {
    const Light day = lightAt(0.0f), dusk = lightAt(0.5f), night = lightAt(1.0f);
    CHECK(night.sun.x + night.sun.y + night.sun.z < 0.25f * (day.sun.x + day.sun.y + day.sun.z));
    CHECK(night.ambient.z < day.ambient.z);
    CHECK(dusk.sun.x / dusk.sun.z > day.sun.x / day.sun.z);
}

// 3.0.22-beta.13 (the owner's R-VDN9YH «над горизонтом ... очень размыто», cmd_fild02): no wall right past the map's
// edge - Comodo's islands stood at their whole height a step past the beach, up to the strip's roof; within 1500 of
// the edge the land in every climate stays under 0.15 of its distance, its mountains and islands rising farther off
TEST(horizon_no_wall_past_the_edge) {
    for (const char* region : kRegions) {
        const horizon::Climate c = horizon::climateOf(region);
        for (const float radius : {800.0f, 1500.0f, 2500.0f}) {
            float worst = 0.0f;
            for (int k = 0; k < 256; ++k) {
                const float a = 6.2831853f * float(k) / 256.0f;
                for (float d = radius; d <= radius + 1500.0f; d += 50.0f)
                    worst = std::max(worst, horizon::heightAt(c, radius, d * std::cos(a), d * std::sin(a)) / d);
            }
            if (worst >= 0.15f)
                std::printf("  %s, the map %.0f: the land %.2f of its distance\n", region, radius, worst);
            CHECK(worst < 0.15f);
        }
    }
}

// 3.0.22-beta.13: the far sea pale toward the horizon (the sky in it at a grazing look, as the world's own water's) -
// the strip's sea was dark blue to the horizon, a dark band past the sight's end where the world's water turns into it
TEST(horizon_sea_shines_toward_the_horizon) {
    CHECK(horizon::seaShine(0.0f) == 1.0f);
    CHECK(horizon::seaShine(-0.005f) > 0.8f);
    CHECK(horizon::seaShine(horizon::kRiseLow) < 0.2f);
    CHECK(horizon::seaShine(-0.01f) > horizon::seaShine(-0.03f));
    CHECK(horizon::seaShine(0.02f) == horizon::seaShine(-0.02f));
}

// 3.0.22-beta.15: the panorama's light by the height of what lights it: as before high up; a low sun's warmer; at the
// horizon and under it none of its own, the ambient left
TEST(horizon_light_by_the_height_of_its_source) {
    const Light day = lightAt(0.0f), high = lightAt(0.0f, 0.7f);
    CHECK(hlsl::all(high.sun == day.sun) && hlsl::all(high.ambient == day.ambient));
    const Light low = lightAt(0.0f, 0.12f);
    CHECK(low.sun.x / low.sun.z > day.sun.x / day.sun.z);  // golden
    const Light edge = lightAt(0.0f, -0.02f), under = lightAt(1.0f, -0.3f);
    CHECK(edge.sun.x == 0.0f && edge.sun.y == 0.0f && edge.sun.z == 0.0f);
    CHECK(under.sun.x == 0.0f && under.ambient.z > 0.0f);
    CHECK(lightAt(1.0f, 0.6f).sun.z == lightAt(1.0f).sun.z);  // a high moon's light the night's as it was
}

// 3.0.27-beta.52 (ra_fild02's west, TestHD 22.12: the painted land over the drawn land's end pale, (231, 220, 181) over
// (207, 173, 97) - its colours through the tone curve, the drawn world's none): the painted land's texels are what the
// drawn level land shows; a slope has more or less of the level land's light, by the same light
TEST(horizon_the_painted_land_as_the_drawn) {
    const hlsl::Shader s;
    const auto unit = [](float x, float y, float z) { return hlsl::normalize(hlsl::float3{x, y, z}); };
    const hlsl::float3 up{0.0f, 1.0f, 0.0f};
    for (const float night : {0.0f, 0.5f, 1.0f})
        for (const float height : {0.1f, 0.7f, 2.0f}) {
            const hlsl::float3 toward = unit(0.5f, height, 0.5f);
            const hlsl::float3 level = s.hzRelief(night, up, toward, 1.0f);
            CHECK(hlsl::all(hlsl::abs(level - 1.0f) < 1e-5f));
            const hlsl::float3 facing = s.hzRelief(night, toward, toward, 1.0f);
            CHECK(facing.x >= 1.0f && hlsl::all(facing <= 1.25f));  // the game's light stops at a picture's colours
        }
    const hlsl::float3 toward = unit(0.5f, 0.7f, 0.5f);
    const hlsl::float3 away = s.hzRelief(0.0f, unit(-1.0f, 0.0f, -1.0f), toward, 1.0f);
    CHECK(away.x > 0.15f && away.x < 0.4f && away.z > away.x);  // a wall in shade: a third of it, bluer
    CHECK(s.hzRelief(0.0f, up, toward, 0.0f).x < 0.4f);         // in a painted shadow
    // the texel's colour as shown: on level ground its own, no curve
    const hlsl::float3 texel{144.0f / 255.0f, 98.0f / 255.0f, 41.0f / 255.0f}, level{1.0f, 1.0f, 1.0f};
    const hlsl::float3 sand{0.771f, 0.647f, 0.436f};
    CHECK(hlsl::all(hlsl::abs(s.hzShown(texel, level) - sand) < 0.002f));
    CHECK(s.hzShown(level * 0.9f, level * 1.25f).y == 1.0f);  // no more than white
}

// 3.0.22-beta.16 (the owner's R-PTSZNW «горы в небе», R-VT7R3Q, prt_fild08): far peaks capped with snow, not white
// to their feet - the snow line at least 0.62 of the strip's roof that far off (white cones on the horizon read as
// clouds); near, the climate's own line as before
TEST(horizon_far_peaks_only_capped_with_snow) {
    const horizon::Climate c = horizon::climateOf("Prontera");
    const float far = 15000.0f;
    CHECK(!within(horizon::albedoAt(c, far, 0.0f, 2000.0f, 0.95f), c.snow, 0.1f));
    CHECK(within(horizon::albedoAt(c, far, 0.0f, 3400.0f, 0.95f), c.snow, 0.1f));
    CHECK(within(horizon::albedoAt(c, 5000.0f, 0.0f, c.snowLine + 400.0f, 0.95f), c.snow, 0.1f));
}

// 3.0.22-beta.16 (R-PTSZNW, R-VT7R3Q): the far land's air a shade darker and bluer than the sky at the horizon - hazed
// into the sky's own colour its feet were lost in the sky, the peaks hung in it
TEST(horizon_air_darker_and_bluer_than_the_horizon) {
    const hlsl::float3 sky{0.80f, 0.86f, 0.95f}, air = hlsl::Shader().hzAir(sky);
    CHECK(hlsl::all(air < sky));
    CHECK(air.z / air.x > sky.z / sky.x);
    CHECK(air.x > 0.6f * sky.x);
}

// 3.0.22-beta.17 (the owner's R-AN347W, jawaii: snowy Alps behind a tropical island - no region of its own, the
// default climate): a map without a region of its own takes another's land where it has one - jawaii the sea's
TEST(horizon_climate_of_maps_without_a_region) {
    CHECK(horizon::climateRegion("jawaii", "") == "Comodo");
    CHECK(horizon::climateRegion("prt_fild08", "Prontera") == "Prontera");
    CHECK(horizon::climateRegion("somewhere", "").empty());
    CHECK(horizon::climateOf(horizon::climateRegion("jawaii", "")).land == horizon::Land::Sea);
}

// 3.0.22-beta.20 (the owner's R-XK5BK9, lou_fild01: «в дали какойто неестественный горизонт, лесенкой»): the karst's
// land towers standing apart, round and steep - not mesas with white walls in steps: on a ring far off its high land
// is a row of separate towers, none of them a long wall
TEST(horizon_karst_towers_stand_apart) {
    for (const char* region : {"Louyang", "Kunlun"}) {
        const horizon::Climate c = horizon::climateOf(region);
        constexpr int kSamples = 1440;
        std::vector<float> h(kSamples);
        float most = 0.0f;
        for (int k = 0; k < kSamples; ++k) {
            const float a = 6.2831853f * float(k) / float(kSamples);
            h[size_t(k)] = horizon::heightAt(c, 1500.0f, 11000.0f * std::cos(a), 11000.0f * std::sin(a));
            most = std::max(most, h[size_t(k)]);
        }
        int towers = 0, run = 0, longest = 0;
        for (int k = 0; k < kSamples; ++k) {
            run = h[size_t(k)] > 0.5f * most ? run + 1 : 0;
            towers += run == 1 ? 1 : 0;
            longest = std::max(longest, run);
        }
        std::printf("  %s: %d towers, the widest %d of %d, the highest %.0f\n", region, towers, longest, kSamples,
                    double(most));
        CHECK(most > 600.0f);
        CHECK(towers >= 6);
        CHECK(longest < kSamples / 30);  // none wider than 12 degrees of the ring
    }
}

// 3.0.24-beta.156 (R-GHNBP2, malangdo: «горизонт чтото не такой как надо. возможно если там океан то имеет смысл
// рисовать воду»): a map off the world sheet in the sea - its outline mostly under its water - takes the open ocean
// with a few islands far off, not its region's land (malangdo, of none: Prontera's green hills past the sea)
TEST(horizon_ocean_round_a_map_in_the_sea) {
    CHECK(horizon::climateRegion("malangdo", "", true) == "Ocean");
    CHECK(horizon::climateRegion("malangdo", "", false).empty());
    CHECK(horizon::climateRegion("jawaii", "", true) == "Comodo");          // its tropical sea as before
    CHECK(horizon::climateRegion("alberta", "Alberta", true) == "Alberta");  // a sea's region keeps its own
    CHECK(horizon::climateRegion("ama_in01", "Amatsu", true) == "Ocean");
    CHECK(horizon::climateRegion("ama_in01", "Amatsu", false) == "Amatsu");
    const horizon::Climate ocean = horizon::climateOf("Ocean");
    CHECK(ocean.land == Land::Sea);
    for (const char* r : {"", "Alberta", "Comodo", "Payon", "Niflheim", "Glast Heim", "Veins", "Rachel"})
        CHECK(horizon::climateOf(r).seed != ocean.seed);
    // its islands few: some land along the horizon all round, far less than in Comodo's sea of rocky islands
    const auto landAlong = [](const horizon::Climate& c) {
        int land = 0;
        for (int k = 0; k < 720; ++k) {
            const float a = 6.2831853f * float(k) / 720.0f, rise = -0.001f, flat = std::sqrt(1.0f - rise * rise);
            const horizon::Hit h = horizon::march(c, 950.0f, horizon::kEyeHeight, flat * std::cos(a), rise,
                                                  flat * std::sin(a), horizon::kClimateSteps, 6.2831853f / 2048.0f);
            land += h.hit && !horizon::onSea(c, h.height) ? 1 : 0;
        }
        return land;
    };
    const int few = landAlong(ocean), many = landAlong(horizon::climateOf("Comodo"));
    std::printf("  the land along the horizon: the ocean's %d of 720, Comodo's %d\n", few, many);
    CHECK(few > 0 && few * 3 < many);
}

// 3.0.24-beta.156: a sea's strip under its horizon the sea - a ray down within the map meets it there (the land's
// climates leave that to the game's own world): what the sky pass goes on with under the strip, not the sky's white
TEST(horizon_sea_under_its_horizon) {
    const float rise = -0.2f, flat = std::sqrt(1.0f - rise * rise), pixel = 6.2831853f / 2048.0f;
    for (const char* region : {"Ocean", "Comodo", "Alberta"}) {
        const horizon::Climate c = horizon::climateOf(region);
        const horizon::Hit h = horizon::march(c, 950.0f, horizon::kEyeHeight, flat, rise, 0.0f, 64, pixel);
        CHECK(h.hit && h.coverage == 1.0f && horizon::onSea(c, h.height));
    }
    const horizon::Hit land =
        horizon::march(horizon::climateOf("Prontera"), 950.0f, horizon::kEyeHeight, flat, rise, 0.0f, 64, pixel);
    CHECK(!land.hit && land.coverage == 0.0f);
}

