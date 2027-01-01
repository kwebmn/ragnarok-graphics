// The winter's snow in its tone ([effects] season_snow_tone, 3.0.29-beta.65): what the setting means, the colours the
// shaders give it and how they come out of the anime world's light, the waves the wind laid in it
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/seasons.hpp"
#include "core/snow_hold.hpp"
#include "core/trees.hpp"
#include "shader_text.hpp"
#include "test.hpp"
#include "win/gpu/draw_constants.hpp"

using namespace uagfx;
using hlsl::float2;
using hlsl::float3;

namespace {

// the page's approved colours: in even light, in a hollow, on a crest (0 by the tone, soft to warm)
struct Approved {
    float3 even, hollow, crest;
};
const Approved kApproved[3] = {
    {{0.858f, 0.874f, 0.906f}, {0.805f, 0.831f, 0.888f}, {0.908f, 0.919f, 0.938f}},
    {{0.812f, 0.838f, 0.890f}, {0.716f, 0.760f, 0.856f}, {0.915f, 0.926f, 0.944f}},
    {{0.862f, 0.858f, 0.868f}, {0.748f, 0.784f, 0.876f}, {0.955f, 0.936f, 0.902f}},
};
constexpr float kGrain = 0.9825f;  // ground_life_ps's own over it, in the mean

float apart(const float3& a, const float3& b) {
    return std::max({std::fabs(a.x - b.x), std::fabs(a.y - b.y), std::fabs(a.z - b.z)});
}

// the anime world's light over a colour in the sun under the open sky (anime_ps; the snow's crests not held back)
float3 throughAnime(const float3& c) {
    hlsl::Shader s;
    s.twinY = 1.0f;
    return s.animeRgb(s.animeShown(s.animeLab(c), s.animeKind(c), 0.0f, 0.0f, 0.0f));
}

// the ready noise of the snow's looks, as snow_light_ps makes it
struct Snow : hlsl::Shader {
    Snow() {
        mirrorTex.make(481, 271);
        for (int y = 0; y < 271; ++y)
            for (int x = 0; x < 481; ++x)
                mirrorTex.put(x, y).z = hash12(float2(float(x < 480 ? x : 0), float(y < 270 ? y : 0)));
    }
};

}  // namespace

TEST(snow_tone_by_the_choice_and_the_look) {
    CHECK_EQ(seasons::snowTone(seasons::kToneByLook, false), uint32_t(seasons::kToneSoft));
    CHECK_EQ(seasons::snowTone(seasons::kToneByLook, true), seasons::kToneWarm + seasons::kToneForAnime);
    CHECK_EQ(seasons::snowTone(seasons::kToneBluish, false), uint32_t(seasons::kToneBluish));
    CHECK_EQ(seasons::snowTone(seasons::kToneSoft, true), seasons::kToneSoft + seasons::kToneForAnime);
    CHECK_EQ(seasons::snowTone(seasons::kToneWhite, false), 0u);
    CHECK_EQ(seasons::snowTone(seasons::kToneWhite, true), 0u);
    CHECK_EQ(seasons::snowTone(99, true), seasons::snowTone(seasons::kToneByLook, true));
}

TEST(snow_tone_white_is_the_snow_of_before) {
    hlsl::Shader s;
    for (const float r : {-1.0f, -0.3f, 0.0f, 0.4f, 1.0f}) {
        CHECK(apart(s.snowColour(0, r, 1.0f), {0.93f, 0.945f, 0.958f}) < 1e-6f);
        CHECK(apart(s.snowColour(0, r, 0.0f), {0.60f, 0.62f, 0.68f}) < 1e-6f);
    }
}

// as the owner saw them on the page, in both looks
TEST(snow_tone_comes_out_as_approved) {
    hlsl::Shader s;
    for (uint32_t tone = 1; tone <= 3; ++tone) {
        const Approved& a = kApproved[tone - 1];
        const struct { float wave; float3 to; } kinds[] = {{0.0f, a.even}, {-1.0f, a.hollow}, {1.0f, a.crest}};
        for (const auto& k : kinds) {
            CHECK(apart(s.snowColour(tone, k.wave, 1.0f) * kGrain, k.to) < 0.013f);
            const float3 laid = s.snowColour(tone + seasons::kToneForAnime, k.wave, 1.0f) * kGrain;
            CHECK(apart(throughAnime(laid), k.to) < 0.013f);
        }
        // darker in the shade than in the light, in both; and no lighter than the white's
        for (const uint32_t add : {0u, seasons::kToneForAnime}) {
            CHECK(s.snowColour(tone + add, 0.0f, 0.0f).y < s.snowColour(tone + add, -1.0f, 1.0f).y - 0.05f);
            CHECK(s.snowColour(tone + add, 0.0f, 1.0f).y < s.snowColour(0, 0.0f, 1.0f).y - 0.04f);
        }
    }
}

// anime_ps: a hollow of the waves is no shade of the map's, the shade on the snow is
TEST(snow_tone_a_hollow_is_in_the_sun) {
    hlsl::Shader s;
    const auto sunny = [&s](const float3& c) { return s.snowInSun(s.animeLab(c).x, s.animeKind(c).y); };
    for (uint32_t tone = 5; tone <= 7; ++tone) {
        for (float r = -1.0f; r <= 1.0f; r += 0.25f)
            for (const float grain : {0.965f, 1.0f}) CHECK(sunny(s.snowColour(tone, r, 1.0f) * grain) > 0.85f);
        for (const float grain : {0.965f, 1.0f}) CHECK(sunny(s.snowColour(tone, 0.0f, 0.0f) * grain) < 0.1f);
    }
    CHECK(sunny({0.80f, 0.66f, 0.50f}) < 0.01f);  // a wooden floor
}

TEST(snow_tone_waves_take_the_light) {
    const Snow s;
    for (int a = 0; a < 360; a += 45) {  // wherever the sun stands
        const float turn = float(a) * 3.14159265f / 180.0f;
        const float3 sun(0.6f * std::cos(turn), -0.8f, 0.6f * std::sin(turn));
        double sum = 0.0, squares = 0.0;
        int n = 0;
        float step = 0.0f;
        for (float z = -800.0f; z < 800.0f; z += 13.0f)
            for (float x = -800.0f; x < 800.0f; x += 13.0f, ++n) {
                const float r = s.snowRelief({x, z}, sun, false);
                CHECK(r >= -1.0f && r <= 1.0f);
                step = std::max(step, std::fabs(s.snowRelief({x + 0.5f, z}, sun, false) - r));
                sum += r, squares += double(r) * r;
            }
        CHECK(std::fabs(sum / n) < 0.05);
        const double spread = std::sqrt(squares / n);
        CHECK(spread > 0.30 && spread < 0.50);  // the page's 0.40
        CHECK(step < 0.15f);                    // no edges: a tenth of a cell on, hardly another light
    }
    // the sun straight above: still theirs by the wind alone
    CHECK(std::isfinite(s.snowRelief({10.0f, 20.0f}, {0.0f, -1.0f, 0.0f}, false)));
}

// in the anime world the waves in broad tones: what is hardly lit another way is left flatter, the sides the same
TEST(snow_tone_waves_drawn_in_broad_tones) {
    const Snow s;
    const float3 sun(-0.5f, -0.7f, -0.5f);
    for (float x = -500.0f; x < 500.0f; x += 7.0f) {
        const float r = s.snowRelief({x, 90.0f}, sun, false), d = s.snowRelief({x, 90.0f}, sun, true);
        CHECK(r * d >= 0.0f);
        if (std::fabs(r) < 0.1f) CHECK(std::fabs(d) <= std::fabs(r) * 0.46f);
        if (std::fabs(r) > 0.55f) CHECK(std::fabs(d) > 0.79f);
    }
}

// the tone beside our map's cells in one constant, whichever is told first
TEST(snow_tone_told_beside_the_cells) {
    snowhold::Map m;
    m.width = 620, m.height = 540, m.side = 10.0f, m.ownWidth = 200, m.ownHeight = 260;
    for (const bool first : {false, true}) {
        gpu::Constants c{};
        if (first) gpu::tellSnowTone(7, c);
        gpu::tellSnowHold(m, c);
        if (!first) gpu::tellSnowTone(7, c);
        hlsl::Shader s;
        hlsl::tell(s, c);
        CHECK_EQ(s.snowTone(), 7u);
        s.sourceRect.y = 12.5f;
        CHECK_EQ(s.snowLine({990.0f, -1290.0f}), 12.5f);  // within our own 200 x 260 cells
    }
    gpu::Constants none{};
    gpu::tellSnowTone(3, none);  // Direct3D 11 with no hold told: the one line everywhere
    hlsl::Shader s;
    hlsl::tell(s, none);
    s.sourceRect.y = 3.0f;
    CHECK_EQ(s.snowLine({5000.0f, 0.0f}), 3.0f);
}

TEST(snow_tone_of_the_crowns) {
    hlsl::Shader s;
    for (uint32_t tone = 0; tone < 8; ++tone)
        for (const float rime : {0.0f, 0.37f, 1.0f})
            for (const float caps : {0.0f, 0.5f, 1.0f}) {
                const float3 told = s.rimeAndCaps(trees::packRimeAndCaps(rime, caps, tone));
                CHECK(std::fabs(told.x - std::min(rime, 0.99f)) < 1e-4f);
                CHECK_EQ(told.y, caps * float(trees::kCapsSteps));
                CHECK_EQ(told.z, caps > 0.0f ? float(tone) : 0.0f);
            }
}

// the 3D grass's tufts stand out of the snow in any tone, lit or in the shade; out of a sand they do not
TEST(snow_tone_the_grass_knows_the_snow) {
    hlsl::Shader s;
    for (uint32_t tone = 0; tone < 8; ++tone)
        for (const float r : {-1.0f, 0.0f, 1.0f}) CHECK(s.winterGreen(s.snowColour(tone, r, 1.0f), 1.0f) > 0.6f);
    CHECK(s.winterGreen({0.60f, 0.62f, 0.68f}, 1.0f) > 0.6f);
    CHECK(s.winterGreen({0.80f, 0.70f, 0.55f}, 1.0f) == 0.0f);
    CHECK(s.winterGreen({0.93f, 0.945f, 0.958f}, 0.0f) == 0.0f);  // the makers' road
}
