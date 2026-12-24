#include <cmath>
#include <fstream>
#include <iterator>
#include <set>
#include <string>

#include "core/horizon.hpp"
#include "core/real_horizon_mesh.hpp"
#include "core/horizon_terrain.hpp"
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
    CHECK(sharp.slices == 112);
    CHECK(full.width == 4096 && full.height == 448 && full.steps == 128 && full.shadowSteps == 24 && full.slices == 64);
    CHECK(weak.width == 2048 && weak.height == 224 && weak.steps == 64 && weak.shadowSteps == 0 && weak.slices == 28);
    CHECK(horizon::levelForCard(0).width == 2048 && horizon::levelForCard(4).width == 8192);
    for (const horizon::Level& l : {sharp, full, weak}) {
        CHECK(l.height % l.slices == 0);
        CHECK(l.width * (l.height / l.slices) <= 65536);  // texels a frame
    }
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
    std::ifstream f(std::string(UAGFX_SOURCE_DIR) + "/src/win/gpu/shaders.cpp", std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    CHECK(text.find("hzRiseHigh = 0.35, hzRiseLow = -0.05, hzRiseEnd = -0.16, hzRowsOver = 6.0 / 7.0;") !=
          std::string::npos);
    CHECK(near(horizon::kRiseHigh, 0.35f) && near(horizon::kRiseLow, -0.05f) && near(horizon::kRiseEnd, -0.16f));
}

TEST(horizon_wanted) {
    CHECK(horizon::wanted(true, true, true, false));
    CHECK(!horizon::wanted(false, true, true, false));
    CHECK(!horizon::wanted(true, false, true, false));
    CHECK(!horizon::wanted(true, true, false, false));
    CHECK(!horizon::wanted(true, true, true, true));
}

TEST(horizon_key_and_pack) {
    horizon::Key a{"Prontera", {0.5f, -0.7f, 0.5f}, false, 1200.0f};
    horizon::Key b = a;
    b.sun[1] += 0.0005f;
    CHECK(a == b);
    b.sun[1] += 0.01f;
    CHECK(!(a == b));
    horizon::Key c = a;
    c.region = "Payon";
    CHECK(!(a == c));
    horizon::Key d = a;
    d.weak = true;
    CHECK(!(a == d));
    float out[horizon::kPackedFloats] = {};
    const horizon::Climate lutie = horizon::climateOf("Lutie");
    const horizon::Level l = horizon::levelForCard(2);
    horizon::pack(lutie, 1200.0f, a.sun, l, 48, 96, out);
    CHECK(out[0] == float(int(Land::Alps)));
    CHECK(out[1] == float(lutie.seed));
    CHECK(out[2] == 1200.0f);
    CHECK(out[18] == 128.0f && out[19] == 24.0f);
    CHECK(out[28] == 0.5f && out[29] == -0.7f && out[30] == 0.5f);
    CHECK(out[32] == 4096.0f && out[33] == 448.0f);
    CHECK(out[36] == 48.0f && out[37] == 96.0f);
    CHECK(out[38] == lutie.sand.r && out[40] == lutie.sand.b);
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

// The panorama's light by the time (the sky pass's twin): the night darker, the dusk warmer than the day; and the
// land's colour into the screen's (ACES, gamma) the same way in the shader and the preview
TEST(horizon_light_by_the_night) {
    const horizon::LightSet day = horizon::lightAt(0.0f), dusk = horizon::lightAt(0.5f), night = horizon::lightAt(1.0f);
    CHECK(night.sun.r + night.sun.g + night.sun.b < 0.25f * (day.sun.r + day.sun.g + day.sun.b));
    CHECK(night.ambient.b < day.ambient.b);
    CHECK(dusk.sun.r / dusk.sun.b > day.sun.r / day.sun.b);
    const horizon::Rgb black = horizon::toDisplay({0, 0, 0}), bright = horizon::toDisplay({4, 4, 4});
    CHECK(black.r == 0.0f && black.g == 0.0f && black.b == 0.0f);
    CHECK(bright.r > 0.95f && bright.r <= 1.0f);
    const horizon::Rgb mid = horizon::toDisplay({0.18f, 0.18f, 0.18f});
    CHECK(mid.r > 0.3f && mid.r < 0.6f);
}

// The bake's progress, the renderers' twin state (core horizon::Bake): a slice of rows a frame, ready after the last,
// faded in over a second; a new key (another region's map mid-bake, another level) starts it anew
TEST(horizon_bake_by_slices) {
    horizon::Bake b;
    const horizon::Key k{"Prontera", {0.5f, -0.7f, 0.5f}, false, 1000.0f};
    const horizon::Level l = horizon::levelForCard(2);  // 448 rows over 64 frames: 7 a frame
    horizon::Slice s = horizon::step(b, k, l, 1000);
    CHECK(s.restart && s.row0 == 0 && s.row1 == 7 && !s.last);
    CHECK(!b.ready && horizon::fadeOf(b, 1000) == 0.0f);
    for (int i = 1; i < 64; ++i) s = horizon::step(b, k, l, 1000 + uint64_t(i) * 16);
    CHECK(s.last && s.row0 == 441 && s.row1 == 448 && !s.restart);
    CHECK(b.ready && b.frames == 64);
    const uint64_t at = 1000 + 63 * 16;
    s = horizon::step(b, k, l, at + 100);
    CHECK(s.row1 <= s.row0 && !s.restart && !s.last);  // nothing more to draw
    CHECK(horizon::fadeOf(b, at + 500) > 0.45f && horizon::fadeOf(b, at + 500) < 0.55f);
    CHECK(horizon::fadeOf(b, at + 2000) == 1.0f);
}

TEST(horizon_bake_restarts_on_a_new_key) {
    horizon::Bake b;
    const horizon::Level l = horizon::levelForCard(2);
    const horizon::Key k{"Prontera", {0.5f, -0.7f, 0.5f}, false, 1000.0f};
    horizon::step(b, k, l, 0);
    horizon::step(b, k, l, 16);
    horizon::Key m = k;
    m.region = "Payon";
    const horizon::Slice s = horizon::step(b, m, l, 32);  // a map of another region mid-bake
    CHECK(s.restart && s.row0 == 0 && !b.ready && horizon::fadeOf(b, 32) == 0.0f);
    horizon::Bake w;
    for (int i = 0; i < 64; ++i) horizon::step(w, k, l, uint64_t(i));
    CHECK(w.ready);
    const horizon::Slice r = horizon::step(w, k, horizon::levelForCard(1), 100);  // the weak level's textures
    CHECK(r.restart && r.row0 == 0 && r.row1 == 8 && !w.ready);  // 224 rows over 28 frames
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

// 3.0.22-beta.15 (the owner 19.11 «можно» - the sun moving by the clock): the sun moved on more than a degree - the
// strip's shadows drawn again slice by slice while it stays shown (no fade, no new textures); less than a degree, or
// while they are being drawn, nothing new till they are done; the weak level draws no shadows, the sun nothing there
TEST(horizon_bake_relights_as_the_sun_moves) {
    horizon::Bake b;
    const horizon::Level l = horizon::levelForCard(2);  // 64 frames of 7 rows
    const horizon::Key k{"Prontera", {0.5f, -0.7f, 0.5f}, false, 1000.0f};
    for (int i = 0; i < 64; ++i) horizon::step(b, k, l, uint64_t(i));
    CHECK(b.ready);
    horizon::Key small = k;
    small.sun[0] += 0.01f;  // half a degree
    const horizon::Slice none = horizon::step(b, small, l, 4000);
    CHECK(!none.restart && !none.relight && none.row1 <= none.row0);
    horizon::Key m = k;
    m.sun[0] = 0.6f;
    const horizon::Slice s = horizon::step(b, m, l, 5000);
    CHECK(!s.restart && s.relight && s.row0 == 0 && s.row1 == 7 && !s.last);
    CHECK(b.ready && horizon::fadeOf(b, 5000) == 1.0f);
    horizon::Key again = m;
    again.sun[2] = 0.3f;  // on again while its shadows are drawn: those finished first
    horizon::Slice t = horizon::step(b, again, l, 5001);
    CHECK(t.relight && t.row0 == 7 && !t.restart);
    for (int i = 2; i < 64; ++i) t = horizon::step(b, again, l, 5000 + uint64_t(i));
    CHECK(t.last && t.relight && b.ready && t.row1 == 448 && b.frames == 64);  // the first bake's frames kept
    const horizon::Slice next = horizon::step(b, again, l, 6000);  // then for the sun as it stands now
    CHECK(next.relight && next.row0 == 0);
    horizon::Bake w;
    const horizon::Level weak = horizon::levelForCard(1);
    for (int i = 0; i < 28; ++i) horizon::step(w, k, weak, uint64_t(i));
    CHECK(w.ready);
    const horizon::Slice n = horizon::step(w, m, weak, 100);
    CHECK(!n.restart && !n.relight && n.row1 <= n.row0);
}

// 3.0.22-beta.15: the panorama's light by the height of what lights it (the sky pass's twin): as before high up; a
// low sun's warmer; at the horizon and under it none of its own, the ambient left
TEST(horizon_light_by_the_height_of_its_source) {
    const horizon::LightSet day = horizon::lightAt(0.0f), high = horizon::lightAt(0.0f, 0.7f);
    CHECK(high.sun.r == day.sun.r && high.sun.g == day.sun.g && high.sun.b == day.sun.b);
    CHECK(high.ambient.r == day.ambient.r && high.ambient.b == day.ambient.b);
    const horizon::LightSet low = horizon::lightAt(0.0f, 0.12f);
    CHECK(low.sun.r / low.sun.b > day.sun.r / day.sun.b);  // golden
    const horizon::LightSet edge = horizon::lightAt(0.0f, -0.02f), under = horizon::lightAt(1.0f, -0.3f);
    CHECK(edge.sun.r == 0.0f && edge.sun.g == 0.0f && edge.sun.b == 0.0f);
    CHECK(under.sun.r == 0.0f && under.ambient.b > 0.0f);
    const horizon::LightSet moon = horizon::lightAt(1.0f, 0.6f), night = horizon::lightAt(1.0f);
    CHECK(moon.sun.b == night.sun.b);  // a high moon's light the night's as it was
}

// 3.0.27-beta.52 (ra_fild02's west, TestHD 22.12: the painted land over the drawn land's end pale, (231, 220, 181) over
// (207, 173, 97) - its colours through the tone curve, the drawn world's none): the painted land's texels are what the
// drawn level land shows; a slope has more or less of the level land's light, by the same light
TEST(horizon_the_painted_land_as_the_drawn) {
    const auto unit = [](float x, float y, float z) {
        const float l = std::sqrt(x * x + y * y + z * z);
        return horizon::Vec3{x / l, y / l, z / l};
    };
    const horizon::Vec3 up{0.0f, 1.0f, 0.0f};
    for (const float night : {0.0f, 0.5f, 1.0f})
        for (const float height : {0.1f, 0.7f, 2.0f}) {
            const horizon::Vec3 toward = unit(0.5f, height, 0.5f);
            const horizon::Rgb level = horizon::reliefOf(night, up, toward, 1.0f);
            CHECK(std::fabs(level.r - 1.0f) < 1e-5f && std::fabs(level.g - 1.0f) < 1e-5f &&
                  std::fabs(level.b - 1.0f) < 1e-5f);
            const horizon::Rgb facing = horizon::reliefOf(night, toward, toward, 1.0f);
            CHECK(facing.r >= 1.0f && facing.r <= horizon::kReliefMost && facing.b <= horizon::kReliefMost);
        }
    const horizon::Vec3 toward = unit(0.5f, 0.7f, 0.5f);
    const horizon::Rgb away = horizon::reliefOf(0.0f, unit(-1.0f, 0.0f, -1.0f), toward, 1.0f);
    CHECK(away.r > 0.15f && away.r < 0.4f && away.b > away.r);  // a wall in shade: a third of it, bluer
    CHECK(horizon::reliefOf(0.0f, up, toward, 0.0f).r < 0.4f);  // in a painted shadow
    // the texel's colour as shown: on level ground its own, no curve
    const horizon::Rgb sand = horizon::landShown({144.0f / 255.0f, 98.0f / 255.0f, 41.0f / 255.0f}, {1.0f, 1.0f, 1.0f});
    CHECK(std::fabs(sand.r - 0.771f) < 0.002f && std::fabs(sand.g - 0.647f) < 0.002f &&
          std::fabs(sand.b - 0.436f) < 0.002f);
    CHECK(horizon::landShown({0.9f, 0.9f, 0.9f}, {1.25f, 1.25f, 1.25f}).g == 1.0f);  // no more than white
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
    const horizon::Rgb sky{0.80f, 0.86f, 0.95f};
    const horizon::Rgb air = horizon::airOf(sky);
    CHECK(air.r < sky.r && air.g < sky.g && air.b < sky.b);
    CHECK(air.b / air.r > sky.b / sky.r);
    CHECK(air.r > 0.6f * sky.r);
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

// 3.0.27-beta.58 (moc_fild12, louyang looking over the sea from above: a paler band between the end of the drawn sea
// and the sky): the painted sea mirrors the sky as the drawn one does - the steeper the look the less of it, and the
// sky as high over the horizon as the look goes under it
// 3.0.27-beta.59 (F135; lou_fild01, Alberta from above, TestHD 23.12: the painted sea a dark band past the end of the
// drawn one, 8-25 of 255 darker): by the drawn one's own numbers (water_ps) - its share by [effects] water_reflections,
// not cut at 0.55, the body half the water's picture, and the sky with its clouds and the sun's halo, not a bare one
TEST(horizon_the_far_sea_mirrors_as_the_drawn) {
    const auto share = [](float down, float reflections, float is) {
        return std::fabs(horizon::seaMirror(down, reflections) - is) < 0.002f;
    };
    CHECK(share(0.0f, 0.5f, 1.0f) && share(0.1f, 0.5f, 0.656f) && share(-0.3f, 0.5f, 1.0f));
    CHECK(share(0.1874f, 0.5f, 0.4575f) && share(1.0f, 0.5f, 0.16f));
    CHECK(share(0.1f, 0.0f, 0.5987f) && share(0.1f, 1.0f, 0.7133f) && share(1.0f, 0.0f, 0.02f));
    for (float d = 0.0f; d < 0.99f; d += 0.01f)
        CHECK(horizon::seaMirror(d + 0.01f, 0.5f) <= horizon::seaMirror(d, 0.5f) + 1e-6f);
    std::ifstream f(std::string(UAGFX_SOURCE_DIR) + "/src/win/gpu/shaders.cpp", std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    const auto part = [&text](const char* begin, const char* end) {
        const size_t from = text.find(begin), to = from == std::string::npos ? from : text.find(end, from + 1);
        CHECK(from != std::string::npos && to != std::string::npos);
        return from != std::string::npos && to != std::string::npos ? text.substr(from, to - from) : std::string();
    };
    const auto has = [](const std::string& where, const char* what) { return where.find(what) != std::string::npos; };
    const std::string drawn = part("float4 water(WaterIn i)", "\n}\n");
    const std::string panorama = part("float3 skyPanorama(", "\n}\n");
    const std::string fill = part("float4 sky3d_ps(", "\n}\n");
    // the share, one formula in both
    CHECK(has(drawn, "float f0r = lerp(0.02, 0.3, twinX);") && has(panorama, "float f0r = lerp(0.02, 0.3, seaShare);"));
    CHECK(has(drawn, "float fresnel = f0r + (1.0 - f0r) * pow(1.0 - ndv, 5.0);"));
    CHECK(has(panorama, "float mirror = f0r + (1.0 - f0r) * pow(1.0 - saturate(dir.y), 5.0);"));
    // the body of deep water: 0.45 of its picture, then a tenth of it over that (core realhz::waterBody undone)
    CHECK(has(drawn, "tint * 0.45, absorb)") && has(drawn, "body = lerp(body, tint, 0.1);"));
    CHECK(has(panorama, "pow(max(albedo / 0.16, 0.0), 1.0 / 2.2) * 0.505"));
    const float one[3] = {1.0f, 1.0f, 1.0f};
    float texel[3];
    realhz::waterBody(one, texel);
    CHECK(std::fabs(texel[0] - 0.16f) < 1e-6f);
    // the sky it mirrors: the open sky's along the way back up, as the drawn one's (reflect by a flat face)
    CHECK(has(panorama, "mirrored * 0.92, mirror)"));
    CHECK(has(fill, "skyOpen(float3(dir.x, -dir.y, dir.z)"));
}
