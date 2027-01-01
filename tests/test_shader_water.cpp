// The water's formulas as the card runs them (src/win/gpu/shaders.cpp)
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>

#include "core/real_horizon_mesh.hpp"
#include "core/water.hpp"
#include "shader_text.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.24-beta.129 (the owner: «можно ли воду как-то сделать чтобы она была быстрее и не грузила карту и красивее?»,
// «делай 1-5»): a wave's share by how many pixels its length spans there (waveSlopeLimited) - whole from 6,
// none under 2: far off the short ones fell between the pixels and made a band of stripes under the horizon
TEST(water_a_wave_too_short_for_its_pixels_goes) {
    hlsl::Shader s;
    CHECK(s.waveKeep(6.0f, 1.0f) == 1.0f && s.waveKeep(60.0f, 1.0f) == 1.0f);
    CHECK(s.waveKeep(2.0f, 1.0f) == 0.0f && s.waveKeep(1.0f, 1.0f) == 0.0f);
    const float mid = s.waveKeep(4.0f, 1.0f);
    CHECK(mid > 0.4f && mid < 0.6f);
    float before = -1.0f;
    for (int k = 1; k <= 100; ++k) {  // the pixel ever smaller: the wave only comes in
        const float keep = s.waveKeep(1.0f, 1.0f / float(k));
        CHECK(keep >= before);
        before = keep;
    }
}

// 3.0.24-beta.130 (the owner on .129: «направил на скалу, там если двигать мышкой то блымает отражение в воде»): the
// reflection's march the same at every distance - .129 took 14 coarser steps past 250 of the water's depth along the
// look, and that line swept the water as the view turned: the rock's reflection jumped at it. In the 3D view it fades
// out by the water's own distance (500 to 700 - the same as the view turns), none past; the top view as before
TEST(water_the_reflection_fades_far_off) {
    hlsl::Shader s;
    CHECK(s.reflectedFar(true, 100.0f) == 1.0f && s.reflectedFar(true, 500.0f) == 1.0f);
    const float mid = s.reflectedFar(true, 600.0f);
    CHECK(mid > 0.4f && mid < 0.6f);
    CHECK(s.reflectedFar(true, 700.0f) == 0.0f && s.reflectedFar(true, 2000.0f) == 0.0f);
    CHECK(s.reflectedFar(false, 2000.0f) == 1.0f);  // the game's top view: as before
    float before = 2.0f;
    for (int k = 0; k <= 100; ++k) {  // only fading as the water is further: no step
        const float f = s.reflectedFar(true, float(k) * 10.0f);
        CHECK(f <= before && before - f < 0.08f + (k == 0 ? 2.0f : 0.0f));  // a smoothstep over 200: at most 0.075
        before = f;
    }
}

// 3.0.24-beta.129: deep water - the bed through it a fiftieth at most: none of its shifted reads, no light on it
TEST(water_the_bed_shows_through_shallow_water_only) {
    hlsl::Shader s;
    const auto shows = [&s](float thick, float clarity) { return s.bedShows(thick, s.waterTakes(clarity)); };
    CHECK(shows(2.0f, 0.5f) && shows(30.0f, 1.0f));  // clear water shows a deep bed
    CHECK(!shows(40.0f, 0.0f) && !shows(400.0f, 0.5f));
    CHECK(shows(0.0f, 0.0f));
    CHECK(std::exp(-19.1f * s.waterTakes(0.0f)) < 0.02f);  // a fiftieth of the bed at the most where it does not
    CHECK(shows(19.0f, 0.0f) && !shows(19.1f, 0.0f));
}

// 3.0.24-beta.129 (the owner: «вода как будто с одной повторяющейся текстурой»): the share of the turned picture -
// wide soft patches over the world, 0-1, evened out far off
TEST(water_the_two_pictures_mix_in_wide_patches) {
    hlsl::Shader s;
    float low = 1e9f, high = -1e9f;
    for (int x = 0; x < 2000; x += 25)
        for (int z = 0; z < 2000; z += 25) {
            const float m = s.tileMix({float(x), float(z)}, 100.0f);
            CHECK(m >= 0.0f && m <= 1.0f);
            low = std::min(low, m);
            high = std::max(high, m);
        }
    CHECK(low < 0.25f && high > 0.75f);  // both pictures show somewhere
    // wide: neighbouring cells alike
    CHECK((std::fabs(s.tileMix({100.0f, 100.0f}, 100.0f) - s.tileMix({110.0f, 100.0f}, 100.0f)) < 0.1f));
    CHECK((std::fabs(s.tileMix({333.0f, 777.0f}, 2000.0f) - 0.5f) < 1e-4f));  // far off: even
}

// 3.0.24-beta.129 («делай 1-5», 3): the sky map's place of a way and back - the azimuth across, the rise up by the
// square root (more rows by the horizon), a tenth under the horizon at its bottom
TEST(water_the_sky_map_holds_every_way_over_the_water) {
    hlsl::Shader s;
    CHECK(float(water::kSkyMapW) == s.kSkyMapW && float(water::kSkyMapH) == s.kSkyMapH);  // the renderers' picture
    for (int i = 0; i < 16; ++i)
        for (int j = 1; j < 16; ++j) {
            const hlsl::float2 at((float(i) + 0.5f) / 16.0f, float(j) / 16.0f);
            const hlsl::float3 dir = s.skyMapWay(at);
            CHECK(std::fabs(hlsl::dot(dir, dir) - 1.0f) < 1e-4f);  // a way
            CHECK(hlsl::all(hlsl::abs(s.skyMapUv(dir) - at) < 1e-4f));  // and back
        }
    CHECK(std::fabs(s.skyMapUv({0.0f, -1.0f, 0.0f}).y - 1.0f) < 1e-5f);  // the zenith
    const float horizon = s.skyMapUv({1.0f, 0.0f, 0.0f}).y;
    CHECK(horizon > 0.25f && horizon < 0.35f);  // its row low on it: more of it over the horizon's band
    CHECK(s.skyMapUv({0.0f, 1.0f, 0.0f}).y == 0.0f);  // straight down: its bottom row
}

// 3.0.27-beta.58 (moc_fild12, louyang looking over the sea from above: a paler band between the end of the drawn sea
// and the sky): the painted sea mirrors the sky as the drawn one does - the steeper the look the less of it, and the
// sky as high over the horizon as the look goes under it
// 3.0.27-beta.59 (F135; lou_fild01, Alberta from above, TestHD 23.12: the painted sea a dark band past the end of the
// drawn one, 8-25 of 255 darker): by the drawn one's own numbers (water_ps) - its share by [effects] water_reflections,
// not cut at 0.55, the body half the water's picture, and the sky with its clouds and the sun's halo, not a bare one
TEST(horizon_the_far_sea_mirrors_as_the_drawn) {
    hlsl::Shader s;
    const auto share = [&s](float down, float reflections, float is) {
        return std::fabs(s.seaMirror(down, reflections) - is) < 0.002f;
    };
    CHECK(share(0.0f, 0.5f, 1.0f) && share(0.1f, 0.5f, 0.656f));
    CHECK(share(0.1874f, 0.5f, 0.4575f) && share(1.0f, 0.5f, 0.16f));
    CHECK(share(0.1f, 0.0f, 0.5987f) && share(0.1f, 1.0f, 0.7133f) && share(1.0f, 0.0f, 0.02f));
    for (float d = 0.0f; d < 0.99f; d += 0.01f)
        CHECK(s.seaMirror(d + 0.01f, 0.5f) <= s.seaMirror(d, 0.5f) + 1e-6f);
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
    CHECK(has(drawn, "seaMirror(ndv, twinX)") && has(panorama, "seaMirror(saturate(dir.y), seaShare)"));
    // the body of deep water: 0.45 of its picture, then a tenth of it over that (core realhz::waterBody undone)
    CHECK(has(drawn, "tint * 0.45, absorb)") && has(drawn, "body = lerp(body, tint, 0.1);"));
    const float one[3] = {1.0f, 1.0f, 1.0f};
    float texel[3];
    realhz::waterBody(one, texel);
    CHECK(has(panorama, "hzSeaShown(albedo)") && std::fabs(s.hzSeaShown({texel[0], 0.0f, 0.0f}).x - 0.505f) < 1e-5f);
    // the sky it mirrors: the open sky's along the way back up, as the drawn one's (reflect by a flat face)
    CHECK(has(panorama, "mirrored * 0.92, mirror)"));
    CHECK(has(fill, "skyOpen(float3(dir.x, -dir.y, dir.z)"));
}

// 3.0.25-beta.11: none of the winter's snow under the water (its line: water_snow_line_is_the_grass_line)
TEST(water_snow_none_under_the_water) {
    hlsl::Shader s;
    const float line = water::snowWaterLine(true, 44.0f);
    CHECK(s.snowOver(60.0f, line) == 0.0f);    // the sea's floor, seen through the water
    CHECK(s.snowOver(45.0f, line) == 0.0f);    // the water's own face (the sea round the map)
    CHECK(s.snowOver(44.05f, line) == 0.0f);   // at the line
    CHECK(s.snowOver(40.0f, line) == 1.0f);    // the shore over it: whole
    CHECK(s.snowOver(43.05f, line) == 1.0f);   // a unit over the line: whole
    const float edge = s.snowOver(43.55f, line);  // between: soft
    CHECK(edge > 0.4f && edge < 0.6f);
    const float none = water::snowWaterLine(false, 0.0f);
    CHECK(s.snowOver(5000.0f, none) == 1.0f);  // no water known: everywhere as before
    CHECK(s.snowOver(-5000.0f, none) == 1.0f);
}
