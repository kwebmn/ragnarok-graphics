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

// how full a colour is: 0 a grey, 1 one of its parts none
float full(const float3& c) {
    const float most = std::max({c.x, c.y, c.z}), least = std::min({c.x, c.y, c.z});
    return most > 0.0f ? (most - least) / most : 0.0f;
}
float bright(const float3& c) { return 0.299f * c.x + 0.587f * c.y + 0.114f * c.z; }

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
// 3.0.29-beta.66: a light in the snow, they wait for no cells - the map's cells keep them on the ground once they come
TEST(snow_tone_waves_lie_without_the_cells) {
    hlsl::Shader s;
    CHECK_EQ(s.wavesHere(0.0f, 0.0f), 1.0f);  // no cells: nothing known of the ground
    CHECK_EQ(s.wavesHere(1.0f, 0.4f), 1.0f);  // on the ground the same all along
    CHECK_EQ(s.wavesHere(0.0f, 1.0f), 0.0f);  // off a roof once they are in
    CHECK_EQ(s.wavesHere(0.0f, 5.0f), 0.0f);
    CHECK(std::fabs(s.wavesHere(0.0f, 0.5f) - 0.5f) < 1e-6f);
}

// 3.0.29-beta.66: a town's square, all packed snow, comes out within a shade of the page's colour in both looks; the
// white snow's roads as they were
TEST(snow_tone_a_towns_square_is_as_approved) {
    hlsl::Shader s;
    for (int k = 0; k < 2; ++k) {
        const bool anime = k == 1;
        const uint32_t tone = seasons::snowTone(seasons::kToneByLook, anime);
        const float3 even = s.snowColour(tone, 0.0f, 1.0f) * kGrain, square = even * s.packedSnow(tone);
        const float3 free = anime ? throughAnime(even) : even, paved = anime ? throughAnime(square) : square;
        CHECK(free.y - paved.y > 0.01f);  // a road still
        CHECK(free.y - paved.y < 0.04f);  // 0.05-0.07 by the white snow's
    }
    CHECK(apart(s.packedSnow(0u), float3(0.93f, 0.925f, 0.92f)) == 0.0f);
}

// 3.0.29-beta.66: a joint of the paving (the ground's light a third less) no darker in the anime world's snow than it
// was in the white snow there
TEST(snow_tone_the_paving_does_not_show_through) {
    hlsl::Shader s;
    const float joint = -0.3f;
    const auto dark = [&](uint32_t tone) {
        const float3 flat = s.snowColour(tone, 0.0f, 1.0f) * kGrain;
        return throughAnime(flat).y - throughAnime(flat + joint * s.snowGrain(tone)).y;
    };
    const float white = dark(0u);
    for (int choice : {seasons::kToneByLook, seasons::kToneSoft, seasons::kToneBluish, seasons::kToneWarm}) {
        const float now = dark(seasons::snowTone(choice, true));
        CHECK(now > 0.004f);  // a little of it there
        CHECK(now < 1.25f * white);
    }
    CHECK_EQ(s.snowGrain(0u), 0.25f);
    CHECK(s.snowGrain(seasons::kToneSoft) < 0.25f);
}

// 3.0.29-beta.66: the earth through a road's packed snow (a third of it at most) in the anime world: brown still, less
// than half as yellow as it was; in the usual look the earth's own
TEST(snow_tone_the_earth_on_a_road_is_no_yellow_stain) {
    hlsl::Shader s;
    const float3 earth{0.382f, 0.306f, 0.10f};  // prt_fild08's in the light, before the painting
    CHECK(apart(s.earthShown(seasons::kToneSoft, earth), earth) == 0.0f);
    CHECK(apart(s.earthShown(0u, earth), earth) == 0.0f);
    const uint32_t warm = seasons::snowTone(seasons::kToneByLook, true);
    const float3 road = s.snowColour(warm, 0.0f, 1.0f) * s.packedSnow(warm);
    const float3 was = throughAnime(hlsl::lerp(road, earth, 0.32f));
    const float3 is = throughAnime(hlsl::lerp(road, s.earthShown(warm, earth), 0.32f));
    CHECK(was.x - was.z > 0.10f);
    CHECK(is.x - is.z > 0.02f && is.x - is.z < 0.5f * (was.x - was.z));
    CHECK(std::fabs(is.y - was.y) < 0.02f);  // as dark against the snow
}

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

// 3.0.29-beta.67: the winter's grass of the 3D view comes out of the anime world's light pale, frosted at its tips (a
// mustard yellow by the usual look's straw); in the usual look the straw of before
TEST(snow_tone_the_winters_grass_is_frosted_in_the_anime_world) {
    hlsl::Shader s;
    const auto blade = [&s](float light, float tip, bool winters) {  // meadow_ps's, a card's shade from root to tip
        return throughAnime(s.winterStraw(light, winters) * s.animeBlade(tip, winters ? 1.0f : 0.0f) *
                            (0.55f + 0.62f * (0.35f + 0.6f * tip)));
    };
    for (const float light : {0.5f, 0.83f, 1.0f}) {
        const float3 straw = float3(0.74f, 0.64f, 0.40f) * (0.55f + 0.5f * light);
        CHECK(apart(s.winterStraw(light, false), straw) < 1e-6f);
        for (const float tip : {0.25f, 0.5f, 0.75f, 1.0f}) {
            const float3 was = blade(light, tip, false), is = blade(light, tip, true);
            CHECK(full(was) > 0.45f);
            CHECK(full(is) < 0.36f && full(is) < 0.62f * full(was));
            CHECK(is.x >= is.y - 0.01f && is.y > is.z);           // a dry grass's still: warm
            CHECK(std::fabs(bright(is) - bright(was)) < 0.10f);  // about as light as it was
        }
        CHECK(bright(blade(light, 1.0f, true)) > bright(blade(light, 0.0f, true)) + 0.25f);  // its tip stands out
    }
}

// ... by how much of the snow lies: no step as the winter comes
TEST(snow_tone_the_grass_is_frosted_little_by_little) {
    hlsl::Shader s;
    for (const float tip : {0.0f, 0.3f, 1.0f}) {
        const float3 from = s.animeBlade(tip, 0.0f), to = s.animeBlade(tip, 1.0f);
        CHECK(apart(from, hlsl::lerp(float3(0.52f, 0.66f, 0.62f), float3(1.26f, 1.22f, 0.92f), tip)) < 1e-6f);
        CHECK(apart(s.animeBlade(tip, 0.5f), (from + to) * 0.5f) < 1e-5f);
    }
}

// 3.0.29-beta.67: Hugel's mountains (their colours of the usual look): the slopes the snow does not hold come out of
// the anime world's light a calmer green; the season's greens with any other snow, or none, as they were
TEST(snow_tone_a_bare_slope_is_no_lime_in_the_anime_world) {
    hlsl::Shader s;
    const float3 slopes[] = {{0.443f, 0.525f, 0.369f}, {0.576f, 0.651f, 0.494f}};
    for (const float3& c : slopes) {
        const float luma = bright(c);
        for (const float dry : {0.0f, 0.3f, 1.0f})
            for (const float lush : {0.0f, 1.0f})
                for (uint32_t tone = 0; tone < 4; ++tone) {
                    const float3 straw(luma * 1.2f, luma * 1.05f, luma * 0.55f);
                    const float3 was = hlsl::lerp(hlsl::lerp(c, straw, dry * 0.7f), c * float3(0.9f, 1.12f, 0.88f),
                                                  lush * 0.6f);
                    CHECK(apart(s.groundGreen(c, dry, lush, tone), was) < 1e-6f);
                }
        const float green = std::min((c.y - std::max(c.x, c.z)) * 6.0f, 1.0f);  // as much of it is laid on
        const auto shown = [&](uint32_t tone) {
            return throughAnime(hlsl::lerp(c, s.groundGreen(c, 0.3f, 0.0f, tone), green));
        };
        for (int choice : {seasons::kToneByLook, seasons::kToneSoft, seasons::kToneBluish, seasons::kToneWarm}) {
            const float3 was = shown(0u), is = shown(seasons::snowTone(choice, true));
            CHECK(full(was) > 0.3f);
            CHECK(full(is) < 0.8f * full(was));
            CHECK(is.y > is.z + 0.05f && is.y >= is.x);  // green still, no violet in it
            CHECK(std::fabs(bright(is) - bright(was)) < 0.04f);
        }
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
