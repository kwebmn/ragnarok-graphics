// 3.0.20-beta.50 (the owner's «делай 1-9», 2 - a trial of real shadows in the 3D view): the houses', the trees' and
// the ground's shadows from the map's own models and ground, kept whole on the card - a map of depths from the sun's
// side (the renderers' sun_shadows.cpp), laid over the picture by each pixel's place in it. 2.1.2-2.1.4's «Тени от
// солнца» and «Настоящие тени» were made of what the frame showed («крутились и прыгали вместе с камерой») and lay
// over the map's own painted shadows («спорили с тенями, которые игра уже нарисовала»): these are of the whole map's
// geometry, and the painted ones are taken out of the ground's light where they are drawn
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <random>
#include <string>
#include <vector>

#include "core/settings/catalogue.hpp"
#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "core/sun_shadows.hpp"
#include "core/terrain.hpp"
#include "shader_text.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// the shaders' own look at a place among the map's tops (sun_shadow_ps), told them as the renderer does
struct Top {
    float there = 0.0f, real = 1.0f, painted = 1.0f;
};
struct TopsOnCard : hlsl::Shader {
    TopsOnCard(const sun_shadows::Tops& t, float zoom) {
        if (!t.texels.empty()) tex0.take(t.texels, t.width, t.height);
        holeF = 1.0f / zoom;
    }
    Top at(const float place[3], const float way[3], float away) const {
        const hlsl::float3 top = sunTopAt({place[0], place[1], place[2]}, {way[0], way[1], way[2]}, away);
        return {top.x, top.y, top.z};
    }
};
// how light it is left there: `facing` its facet's way to the sun, `shade` as dark as the map's own shadows
float laidOver(const Top& top, float shadowed, float facing, float inside, float shade) {
    hlsl::Shader s;
    s.twinH = shade;
    return s.sunLaid({top.there, top.real, top.painted}, shadowed, hlsl::saturate(facing * 4.0f), inside);
}

float dot3(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

}  // namespace

TEST(sun_shadows_the_lights_own_axes_stand_square) {
    const float ways[3][3] = {{0.5f, -0.7071f, 0.5f}, {0.0f, -1.0f, 0.0f}, {-0.8f, -0.2f, 0.5657f}};
    for (const float* way : {ways[0], ways[1], ways[2]}) {
        float right[3], up[3];
        sun_shadows::axesOf(way, right, up);
        CHECK(std::fabs(dot3(right, right) - 1.0f) < 1e-4f && std::fabs(dot3(up, up) - 1.0f) < 1e-4f);
        CHECK(std::fabs(dot3(right, way)) < 1e-4f && std::fabs(dot3(up, way)) < 1e-4f);
        CHECK(std::fabs(dot3(right, up)) < 1e-4f);
        CHECK(std::fabs(right[1]) < 1e-4f);  // its right along the ground
    }
}

TEST(sun_shadows_a_place_in_the_box) {
    const float toSun[3] = {0.5f, -0.7071f, 0.5f};
    const float focus[3] = {100.0f, -20.0f, 300.0f};
    const sun_shadows::Box b = sun_shadows::boxAt(focus, toSun, 320.0f, 1500.0f, 2048);
    float at[3];
    sun_shadows::placeIn(b, b.middle, at);
    CHECK(std::fabs(at[0] - 0.5f) < 1e-5f && std::fabs(at[1] - 0.5f) < 1e-5f && std::fabs(at[2] - 0.5f) < 1e-5f);
    const float aside[3] = {b.middle[0] + b.right[0] * 320.0f, b.middle[1] + b.right[1] * 320.0f,
                            b.middle[2] + b.right[2] * 320.0f};
    sun_shadows::placeIn(b, aside, at);
    CHECK(std::fabs(at[0] - 1.0f) < 1e-4f && std::fabs(at[1] - 0.5f) < 1e-4f);
    const float above[3] = {b.middle[0] + b.up[0] * 160.0f, b.middle[1] + b.up[1] * 160.0f,
                            b.middle[2] + b.up[2] * 160.0f};
    sun_shadows::placeIn(b, above, at);
    CHECK(std::fabs(at[1] - 0.25f) < 1e-4f);  // up in the light's view: the map's rows run down
    // nearer the sun a lesser depth: a crown thirty over a spot of the ground along the way to the sun lies at the
    // spot's own place in the map, before it
    const float spot[3] = {120.0f, -20.0f, 310.0f};
    const float crown[3] = {spot[0] + toSun[0] * 30.0f, spot[1] + toSun[1] * 30.0f, spot[2] + toSun[2] * 30.0f};
    float s[3], c[3];
    sun_shadows::placeIn(b, spot, s);
    sun_shadows::placeIn(b, crown, c);
    CHECK(std::fabs(s[0] - c[0]) < 1e-4f && std::fabs(s[1] - c[1]) < 1e-4f);
    CHECK(c[2] < s[2] && std::fabs((s[2] - c[2]) * 2.0f * 1500.0f - 30.0f) < 0.01f);
}

TEST(sun_shadows_the_box_moves_by_whole_texels) {
    const float toSun[3] = {0.5f, -0.7071f, 0.5f};
    const float texel = 2.0f * 320.0f / 2048.0f;
    float focus[3] = {100.0f, -20.0f, 300.0f};
    const sun_shadows::Box a = sun_shadows::boxAt(focus, toSun, 320.0f, 1500.0f, 2048);
    focus[0] += 0.05f, focus[2] -= 0.04f;  // a step shorter than a texel: the same box (no shimmer walking)
    const sun_shadows::Box near = sun_shadows::boxAt(focus, toSun, 320.0f, 1500.0f, 2048);
    float d[3] = {near.middle[0] - a.middle[0], near.middle[1] - a.middle[1], near.middle[2] - a.middle[2]};
    const float alongRight = dot3(d, a.right) / texel, alongUp = dot3(d, a.up) / texel;
    CHECK(std::fabs(alongRight - std::round(alongRight)) < 1e-3f && std::fabs(alongUp - std::round(alongUp)) < 1e-3f);
    CHECK(std::fabs(alongRight) <= 1.001f && std::fabs(alongUp) <= 1.001f);
    focus[0] += 50.0f;  // a long way: it follows, still on the texels
    const sun_shadows::Box off = sun_shadows::boxAt(focus, toSun, 320.0f, 1500.0f, 2048);
    for (int k = 0; k < 3; ++k) d[k] = off.middle[k] - a.middle[k];
    CHECK(std::fabs(dot3(d, a.right) / texel - std::round(dot3(d, a.right) / texel)) < 1e-2f);
    CHECK(std::fabs(dot3(d, a.right)) > 20.0f);
    // the middle never further from the focus than a texel along the light's axes
    for (int k = 0; k < 3; ++k) d[k] = off.middle[k] - focus[k];
    CHECK(std::fabs(dot3(d, off.right)) <= texel && std::fabs(dot3(d, off.up)) <= texel);
}

// 3.0.27-beta.74 (F179; prontera with the maps round it, TestHD 26.12): 342 draws of the casters a picture, 1.5 ms of
// the renderer's thread, for houses and trees that never move
TEST(sun_shadows_the_box_stays_while_the_eye_is_about_there) {
    const float toSun[3] = {0.5f, -0.7071f, 0.5f};
    const int side = sun_shadows::kTexels, step = sun_shadows::kBoxStep;
    const float texel = 2.0f * sun_shadows::kHalf / float(side), far = texel * float(step);
    CHECK(step >= 8 && far <= 20.0f);
    const auto at = [&](float x, float y, float z) {
        const float focus[3] = {x, y, z};
        return sun_shadows::boxAt(focus, toSun, sun_shadows::kHalf, sun_shadows::kDepth, side, step);
    };
    // a walk of 200 units by a tenth of one: the box is another a few times, and the same bit for bit in between
    int moved = 0;
    sun_shadows::Box was = at(100.0f, -20.0f, 300.0f);
    CHECK(sun_shadows::sameBox(was, was));
    for (int k = 1; k <= 2000; ++k) {
        const float focus[3] = {100.0f + 0.1f * float(k), -20.0f - 0.01f * float(k), 300.0f};
        const sun_shadows::Box b = at(focus[0], focus[1], focus[2]);
        moved += sun_shadows::sameBox(was, b) ? 0 : 1;
        was = b;
        // on the texels as ever, a whole number of steps along each of the light's axes
        for (const float* axis : {b.right, b.up, b.toSun}) {
            const float steps = dot3(b.middle, axis) / far;
            CHECK(std::fabs(steps - std::round(steps)) < 1e-2f);
        }
        // the focus within half a step of the middle, told as its place in the map
        float aside[2];
        sun_shadows::asideOf(b, focus, aside);
        CHECK(std::fabs(aside[0]) <= 0.5001f * float(step) / float(side));
        CHECK(std::fabs(aside[1]) <= 0.5001f * float(step) / float(side));
        float place[3];
        sun_shadows::placeIn(b, focus, place);
        CHECK(std::fabs(place[0] - 0.5f - aside[0]) < 1e-5f && std::fabs(place[1] - 0.5f - aside[1]) < 1e-5f);
        CHECK(std::fabs(place[2] - 0.5f) < 0.005f);  // as deep under as over it
    }
    CHECK(moved >= 15 && moved <= 60);
    // back where it was: the same box again, not one worked out from another focus to the last bit
    CHECK(sun_shadows::sameBox(at(100.0f, -20.0f, 300.0f), at(100.03f, -20.01f, 299.98f)));
    // another height, another sun: another box
    CHECK(!sun_shadows::sameBox(at(100.0f, -20.0f, 300.0f), at(100.0f, -60.0f, 300.0f)));
    const float focus[3] = {100.0f, -20.0f, 300.0f}, noon[3] = {0.0f, -1.0f, 0.0f};
    CHECK(!sun_shadows::sameBox(at(100.0f, -20.0f, 300.0f),
                                sun_shadows::boxAt(focus, noon, sun_shadows::kHalf, sun_shadows::kDepth, side, step)));
    const float none[3] = {0.0f, 0.0f, 0.0f};  // the same middle: by the sun, the size and the depth alone
    const sun_shadows::Box here = at(0.0f, 0.0f, 0.0f);
    CHECK(sun_shadows::sameBox(here, at(0.1f, 0.1f, 0.1f)));
    CHECK(!sun_shadows::sameBox(here, sun_shadows::boxAt(none, noon, here.half, here.depth, side, step)));
    CHECK(!sun_shadows::sameBox(here, sun_shadows::boxAt(none, toSun, 300.0f, here.depth, side, step)));
    CHECK(!sun_shadows::sameBox(here, sun_shadows::boxAt(none, toSun, here.half, 1000.0f, side, step)));
}

TEST(sun_shadows_their_end_goes_on_with_the_eye) {
    // where they are eased out round the eye: by its own place, not by the box's steps, and never past what is drawn
    const float toSun[3] = {0.5f, -0.7071f, 0.5f};
    const int side = sun_shadows::kTexels;
    const float spot[3] = {550.0f, -20.0f, 300.0f};
    hlsl::Shader s;
    s.uiPixels.w = float(sun_shadows::kTexels);
    const auto insideOf = [&s](const float place[3], const float aside[2]) {
        s.holeUy = aside[0], s.holeUz = aside[1];
        return s.sunInside({place[0], place[1], place[2]});
    };
    float before = -1.0f, most = 0.0f, least = 1.0f;
    for (int k = 0; k <= 800; ++k) {
        const float focus[3] = {60.0f + 0.2f * float(k), -20.0f, 300.0f};
        const sun_shadows::Box b = sun_shadows::boxAt(focus, toSun, sun_shadows::kHalf, sun_shadows::kDepth, side,
                                                      sun_shadows::kBoxStep);
        float place[3], aside[2];
        sun_shadows::placeIn(b, spot, place);
        sun_shadows::asideOf(b, focus, aside);
        const float inside = insideOf(place, aside);
        if (before >= 0.0f) CHECK(std::fabs(inside - before) < 0.012f);  // 0.2 units of 38 to ease over
        before = inside, most = std::max(most, inside), least = std::min(least, inside);
        if (inside > 0.0f)
            CHECK(place[0] > 0.0f && place[0] < 1.0f && place[1] > 0.0f && place[1] < 1.0f);
    }
    CHECK(least == 0.0f && most > 0.99f);
    const float middle[3] = {0.5f, 0.5f, 0.5f}, none[2] = {0.0f, 0.0f};
    CHECK(insideOf(middle, none) == 1.0f);
    const float quarter[3] = {0.5f, 1.0f - 0.0078125f - 0.25f * 0.06f, 0.5f};  // eased as the shader's
    CHECK(std::fabs(insideOf(quarter, none) - 0.15625f) < 1e-3f);
    // the focus at the farthest from the middle: nothing at the map's very edge, on either side
    const float off = 0.5f * float(sun_shadows::kBoxStep) / float(side);
    for (int axis = 0; axis < 2; ++axis)
        for (const float way : {-1.0f, 1.0f}) {
            float edge[3] = {0.5f, 0.5f, 0.5f}, aside[2] = {0.0f, 0.0f};
            edge[axis] = 0.5f + 0.5f * way, aside[axis] = off * way;
            CHECK(insideOf(edge, aside) == 0.0f);
        }
    // deeper than the box and over it: no shadow told
    const float under[3] = {0.5f, 0.5f, 1.0f}, over[3] = {0.5f, 0.5f, 0.0f};
    CHECK(insideOf(under, none) == 0.0f && insideOf(over, none) == 0.0f);
}

TEST(sun_shadows_the_box_ahead_of_the_eye) {
    const float eye[3] = {10.0f, -30.0f, 20.0f}, forward[3] = {0.6f, 0.3f, 0.7416f};
    float focus[3];
    sun_shadows::focusOf(eye, forward, 320.0f, focus);
    const float flat = std::sqrt(0.6f * 0.6f + 0.7416f * 0.7416f);
    CHECK(std::fabs(focus[0] - (10.0f + 0.6f / flat * 160.0f)) < 0.01f);
    CHECK(std::fabs(focus[2] - (20.0f + 0.7416f / flat * 160.0f)) < 0.01f && focus[1] == eye[1]);
    const float down[3] = {0.0f, 1.0f, 0.0f};  // looking straight down: round the eye
    sun_shadows::focusOf(eye, down, 320.0f, focus);
    CHECK(focus[0] == eye[0] && focus[2] == eye[2]);
}

namespace {

// 2 x 1 cells: the first's top of lightmap 0 (lit, 200), the second's of lightmap 1 (in a painted shadow, 90); a
// wall of lightmap 2 (60); eight more lit tops so that most of the ground is lit
gnd::Ground shaded() {
    gnd::Ground g;
    g.width = 10, g.height = 1;
    g.zoom = 10.0f;
    g.textures = {"a.bmp"};
    const uint8_t levels[3] = {200, 90, 60};
    for (int k = 0; k < 3; ++k) {
        gnd::Lightmap l{};
        for (int i = 0; i < 64; ++i) l.brightness[i] = levels[k];
        for (int i = 0; i < 192; ++i) l.rgb[i] = uint8_t(10 + k);
        g.lightmaps.push_back(l);
    }
    for (int k = 0; k < 3; ++k) {
        gnd::Surface s;
        s.texture = 0;
        s.lightmap = uint16_t(k);
        g.surfaces.push_back(s);
    }
    for (int x = 0; x < 10; ++x) {
        gnd::Cell c{};
        c.top = x == 1 ? 1 : 0;
        c.front = x == 1 ? 2 : -1;
        c.right = -1;
        g.cells.push_back(c);
    }
    return g;
}

}  // namespace

// 3.0.27-beta.46 (core/ring_light): the near ring's lightmaps beside ours have a brightness of their own there - eased
// to ours without its shadows; the others, a neighbour's too, as the atlas has them
TEST(sun_shadows_the_ring_s_own_light_there) {
    gnd::Ground g = shaded();
    const sun_shadows::Sunless plain = sun_shadows::sunlessOf(g);
    const size_t first = g.lightmaps.size() + 1;  // ours' mean cell between
    g.lightmaps.resize(first + 300, g.lightmaps[1]);
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    sun_shadows::Sunless s = plain;
    std::array<uint8_t, 64> own;
    for (int k = 0; k < 64; ++k) own[size_t(k)] = uint8_t(120 + k);
    sun_shadows::giveOwn(s, {uint32_t(first + 2), uint32_t(first + 290)}, {own, own});
    std::vector<uint32_t> out(atlas.argb.size());
    for (int row = 0; row < atlas.height; row += 3)  // in strips that cut through the cells
        sun_shadows::sunlessRows(atlas, s, row, std::min(3, atlas.height - row),
                                 out.data() + size_t(row) * size_t(atlas.width));
    const auto at = [&](const std::vector<uint32_t>& a, size_t lightmap, int k) {
        const size_t cols = size_t(atlas.width) / 8;
        return a[(lightmap / cols * 8 + size_t(k / 8)) * size_t(atlas.width) + lightmap % cols * 8 + size_t(k % 8)];
    };
    size_t wrong = 0;
    for (const size_t l : {first + 2, first + 290})
        for (int k = 0; k < 64; ++k)
            wrong += at(out, l, k) != ((at(atlas.argb, l, k) & 0xFFFFFFu) | uint32_t(120 + k) << 24);
    for (const size_t l : {first + 1, first + 3, first + 289, first + 291})
        for (int k = 0; k < 64; ++k) wrong += at(out, l, k) != at(atlas.argb, l, k);
    CHECK_EQ(wrong, size_t(0));
    CHECK((at(out, 1, 9) >> 24) == 200u);  // ours' as before
}

TEST(sun_shadows_the_painted_shadows_out_of_the_grounds_light) {
    const gnd::Ground g = shaded();
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    const terrain::Atlas sunless = sun_shadows::sunlessAtlas(g, atlas);
    CHECK(sunless.width == atlas.width && sunless.height == atlas.height);
    const auto at = [](const terrain::Atlas& a, int lightmap) {  // a texel within its eight by eight
        return a.argb[size_t(lightmap) * 8 + size_t(a.width) * 3 + 3];
    };
    CHECK((at(atlas, 1) >> 24) == 90u);
    CHECK((at(sunless, 0) >> 24) == 200u);                     // the lit ground as it was
    CHECK((at(sunless, 1) >> 24) == 200u);                     // the shadow's cell as bright as the lit ground
    CHECK((at(sunless, 1) & 0xFFFFFFu) == (at(atlas, 1) & 0xFFFFFFu));  // its coloured light kept
    CHECK((at(sunless, 2) >> 24) == 60u);                      // a wall's own light kept
    CHECK((at(atlas, 3) >> 24) < 200u && (at(sunless, 3) >> 24) == 200u);  // the mean cell after them (the land's)
    // 3.0.27-beta.62 (F150): the land's levels of light after it no darker either by our ground, those over the lit
    // one's as they are; by a neighbour's, its painted shadows kept, as painted; between the two between
    for (const float level : {0.2f, 0.6f, 0.9f})
        for (const float ours : {0.0f, 0.43f, 1.0f}) {
            float uv[2];
            terrain::lightRampUv(atlas, level, ours, uv);
            const size_t x = size_t(uv[0] * float(atlas.width)), y = size_t(uv[1] * float(atlas.height));
            const float was = float(atlas.argb[y * size_t(atlas.width) + x] >> 24);
            const float now = float(sunless.argb[y * size_t(atlas.width) + x] >> 24);
            CHECK(std::fabs(now - was - ours * std::max(200.0f - was, 0.0f)) < 2.0f);
        }
    // a renderer takes it a strip of rows at a time, from what the map's read left it: which lightmaps are tops',
    // the lit level
    const sun_shadows::Sunless kept = sun_shadows::sunlessOf(g);
    CHECK(kept.lit == 200u && kept.tops.size() == 4 && kept.tops[0] && kept.tops[1] && !kept.tops[2] && kept.tops[3]);
    std::vector<uint32_t> rows(size_t(atlas.width) * 3);
    sun_shadows::sunlessRows(atlas, kept, 2, 3, rows.data());
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 32; ++x)
            CHECK(rows[size_t(y) * size_t(atlas.width) + size_t(x)] ==
                  sunless.argb[size_t(y + 2) * size_t(atlas.width) + size_t(x)]);
    // how dark the map paints its shadows: the darkest tenth of its ground's light over its lit ground's
    gnd::Ground many = shaded();
    many.cells[2].top = 1;  // two cells of ten in the shadow
    const float shade = sun_shadows::shadeOf(many);
    CHECK(std::fabs(shade - 90.0f / 200.0f) < 0.02f);
    CHECK(sun_shadows::shadeOf(gnd::Ground{}) == sun_shadows::kShadeUsual);  // nothing known
    gnd::Ground flat = shaded();
    flat.cells[1].top = 0;  // no shadow painted at all: the usual one
    CHECK(std::fabs(sun_shadows::shadeOf(flat) - sun_shadows::kShadeUsual) < 1e-4f);
}

// 3.0.27-beta.78 (F183): a strip of it into the card's memory, a lightmap's eight texels at once - by the rules a texel
// at a time: a lightmap's own light, the land's levels past the ramp's first, the tops' lit, the rest as painted
TEST(sun_shadows_a_strip_of_the_sunless_light_texel_by_texel) {
    std::mt19937 r(8);
    size_t of[4] = {};
    for (int t = 0; t < 150; ++t) {
        terrain::Atlas a;
        const int cols = 1 + int(r() % 9);
        a.width = cols * 8 + (t % 4 ? 0 : 3), a.height = 1 + int(r() % 44);
        a.argb.resize(size_t(a.width * a.height));
        for (uint32_t& c : a.argb) c = r();
        const size_t all = size_t((a.height + 7) / 8 * cols);
        a.ramp = t % 3 ? int(r() % (all + 1)) : -1;
        sun_shadows::Sunless s;
        s.lit = r() % 256;
        s.tops.resize(r() % (all + 3));
        for (uint8_t& c : s.tops) c = r() % 2;
        std::vector<uint32_t> at;
        std::vector<std::array<uint8_t, 64>> light;
        for (size_t k = 0; k < all; ++k) {
            if (r() % 4) continue;
            at.push_back(uint32_t(k));
            light.emplace_back();
            for (uint8_t& c : light.back()) c = uint8_t(r());
        }
        sun_shadows::giveOwn(s, at, light);
        const auto want = [&](int x, int y) {
            const uint32_t c = a.argb[size_t(y * a.width + x)], rgb = c & 0x00FFFFFFu, level = c >> 24;
            const size_t lightmap = x / 8 < cols ? size_t(y / 8 * cols + x / 8) : ~size_t(0);
            const auto own = std::find(at.begin(), at.end(), lightmap);
            if (own != at.end()) {
                ++of[0];
                return rgb | uint32_t(light[size_t(own - at.begin())][size_t(y % 8 * 8 + x % 8)]) << 24;
            }
            if (a.ramp >= 0 && lightmap >= size_t(a.ramp)) {
                ++of[1];
                const uint32_t to = std::max(s.lit, level) - level;
                return rgb | (level + (to * uint32_t(y % 8) + 3) / 7) << 24;
            }
            if (lightmap < s.tops.size() && s.tops[lightmap] && level < s.lit) return ++of[2], rgb | s.lit << 24;
            return ++of[3], c;
        };
        const int from = int(r() % 6) - 2, rows = int(r() % 60);  // from before its first row to past its last
        const size_t pitch = t % 2 ? 0 : size_t(a.width) + r() % 5, wide = pitch ? pitch : size_t(a.width);
        constexpr uint32_t kLeft = 0xDEADBEEFu;
        std::vector<uint32_t> out(size_t(rows) * wide, kLeft);
        sun_shadows::sunlessRows(a, s, from, rows, out.data(), pitch);
        size_t wrong = 0;
        for (int y = 0; y < rows; ++y)
            for (size_t x = 0; x < wide; ++x) {
                const bool in = x < size_t(a.width) && from + y >= 0 && from + y < a.height;
                wrong += out[size_t(y) * wide + x] != (in ? want(int(x), from + y) : kLeft);
            }
        CHECK_EQ(wrong, size_t(0));
    }
    for (size_t n : of) CHECK(n > 1000);
}

// its switch: [view3d] shadows - a trial, off at first (the owner 2026-10-15: «тени тоже мне кажется лишнее» -
// 2.1.4 took the old ones out); live. 3.0.21-beta.2: a trial of the catalogue - a row of the console's «Проби»
// 3.0.26-beta.31 (the owner 15.12: «ок» on the trials' verdicts): a setting of Alt+O now, still off by default
TEST(config_view3d_shadows_a_setting_off_by_default) {
    CHECK(!parseConfig("").effects.sunShadows3d);
    CHECK(parseConfig("[view3d]\nshadows = 1\n").effects.sunShadows3d);
    CHECK(!parseConfig("[effects]\nsun_shadows = 1\nreal_shadows = 1\n").effects.sunShadows3d);  // the old lines: none
    const settings::IniSetting* row = settings::findSetting("view3d.shadows");
    CHECK(row != nullptr);
    if (row) CHECK(row->page == settings::Page::Game && row->control == settings::Control::Check);
    CHECK(appliesNow("view3d.shadows"));
    const settings::catalogue::Row* row3d = settings::catalogue::find("view3d.shadows");
    CHECK(row3d && row3d->status == settings::catalogue::Status::Permanent);
}

// 3.0.27-beta.24 (moc_fild12 on TestHD 17.12: a thin dark line along its south edge, gone with [view3d] shadows 0):
// the ground's casters as it is drawn - the makers' filler (OwnGround::fillerTextures), left out of the picture where
// the near ring draws its healed band instead, in a run of its own after the rest, so the map of depths can leave it
// out too: its raw heights stood 4 over the band and shaded it in a line
TEST(sun_shadows_the_grounds_casters_with_the_filler_apart) {
    terrain::Mesh m;
    m.vertices.resize(12, terrain::Vertex{});
    const uint32_t quad[6] = {0, 1, 2, 2, 1, 3};
    for (int b = 0; b < 3; ++b) {  // a quad each: the sand, the filler, the sand's blend over a neighbour's
        terrain::Batch bt;
        bt.texture = b == 1 ? 1 : 0;
        bt.layer = b == 2 ? terrain::kNeighbour : terrain::kGround;
        bt.firstVertex = uint32_t(b) * 4u, bt.vertexCount = 4;
        bt.firstIndex = uint32_t(m.indices.size()), bt.indexCount = 6;
        m.indices.insert(m.indices.end(), quad, quad + 6);
        m.batches.push_back(bt);
    }
    const std::vector<uint8_t> filler = {0, 1};
    sun_shadows::GroundRuns r = sun_shadows::groundRuns(m, filler);
    CHECK_EQ(r.indices.size(), size_t(12));  // the blend no caster
    CHECK_EQ(r.drawn, 6u);
    for (uint32_t i = 0; i < 6; ++i) CHECK(r.indices[i] < 4u);  // the sand's first
    for (size_t i = 6; i < r.indices.size(); ++i) CHECK(r.indices[i] >= 4u && r.indices[i] < 8u);  // the filler's
    CHECK_EQ(r.indices[7], 5u);  // its own vertices: the batch's first vertex on
    // none left out: all of it drawn
    r = sun_shadows::groundRuns(m, {});
    CHECK_EQ(r.indices.size(), size_t(12));
    CHECK_EQ(r.drawn, 12u);
    // the other texture the filler: its quad last
    r = sun_shadows::groundRuns(m, {1, 0});
    CHECK_EQ(r.drawn, 6u);
    for (uint32_t i = 0; i < 6; ++i) CHECK(r.indices[i] >= 4u && r.indices[i] < 8u);
}

// 3.0.27-beta.78 (F183): all of a map's casters worked out with it, not in the map's first picture - its ground's
// cells, the filler's after them, then its models a picture a run, each picture's faces in the mesh's order; the
// vertices the ground's, then the models', by their places and their pictures' alone
TEST(sun_shadows_the_casters_as_the_card_is_given_them) {
    const auto meshOf = [](const std::vector<int>& pictures, float from) {  // a triangle of its own vertices each
        terrain::Mesh m;
        for (int texture : pictures) {
            terrain::Batch b;
            b.texture = texture;
            b.firstVertex = uint32_t(m.vertices.size()), b.vertexCount = 3;
            b.firstIndex = uint32_t(m.indices.size()), b.indexCount = 3;
            for (uint32_t i : {2u, 0u, 1u}) m.indices.push_back(i);
            for (int k = 0; k < 3; ++k) {
                terrain::Vertex v{};
                const float n = from + float(m.vertices.size());
                v.pos[0] = n, v.pos[1] = n + 0.25f, v.pos[2] = n + 0.5f;
                v.uv[0] = -n, v.uv[1] = -n - 0.5f;
                m.vertices.push_back(v);
            }
            m.batches.push_back(b);
        }
        return m;
    };
    const terrain::Mesh ground = meshOf({1, 0, 1}, 100.0f), models = meshOf({2, -1, 0, 2, 5}, 200.0f);
    const sun_shadows::Casters c = sun_shadows::castersOf(ground, models, {0, 1});
    const std::vector<uint32_t> first = {3, 0, 6, 12, 15, 9, 18, 21};  // of each triangle, in the runs' order
    CHECK_EQ(c.indices.size(), first.size() * 3);
    for (size_t t = 0; t < first.size() && t * 3 + 2 < c.indices.size(); ++t) {
        CHECK_EQ(c.indices[t * 3], first[t] + 2);
        CHECK_EQ(c.indices[t * 3 + 1], first[t]);
        CHECK_EQ(c.indices[t * 3 + 2], first[t] + 1);
    }
    const sun_shadows::CasterRun runs[] = {{-1, 0, 3, false}, {-1, 3, 6, true}, {-1, 9, 3, false},
                                           {0, 12, 3, false}, {2, 15, 6, false}, {5, 21, 3, false}};
    CHECK_EQ(c.runs.size(), std::size(runs));
    for (size_t k = 0; k < std::min(c.runs.size(), std::size(runs)); ++k) {
        CHECK_EQ(c.runs[k].texture, runs[k].texture);
        CHECK_EQ(c.runs[k].first, runs[k].first);
        CHECK_EQ(c.runs[k].count, runs[k].count);
        CHECK_EQ(c.runs[k].filler, runs[k].filler);
    }
    CHECK_EQ(c.vertices.size(), size_t(9 + 15) * sun_shadows::kCasterFloats);
    for (size_t v = 0; v < c.vertices.size() / sun_shadows::kCasterFloats; ++v) {
        const float n = v < 9 ? 100.0f + float(v) : 200.0f + float(v - 9);
        const float is[] = {n, n + 0.25f, n + 0.5f, -n, -n - 0.5f};
        for (size_t k = 0; k < std::size(is); ++k)
            CHECK_EQ(c.vertices[v * sun_shadows::kCasterFloats + k], is[k]);
    }
    // the ground alone, none of its cells the filler's; nothing at all: no run
    CHECK_EQ(sun_shadows::castersOf(ground, terrain::Mesh{}, {}).runs.size(), size_t(1));
    CHECK(sun_shadows::castersOf(terrain::Mesh{}, terrain::Mesh{}, {}).runs.empty());
}

namespace {

// 6 x 3 cells, the same in every row: two high up in the sun, a slope down turned from it (its light 80), its foot in
// the slope's shadow (100), one in the sun, one a step of 20 over it - a wall between
gnd::Ground cliffsFoot() {
    gnd::Ground g;
    g.width = 6, g.height = 3;
    g.zoom = 10.0f;
    g.textures = {"a.bmp"};
    const uint8_t levels[3] = {200, 80, 100};
    for (int k = 0; k < 3; ++k) {
        gnd::Lightmap l{};
        for (int i = 0; i < 64; ++i) l.brightness[i] = levels[k];
        g.lightmaps.push_back(l);
        gnd::Surface s;
        s.texture = 0;
        s.lightmap = uint16_t(k);
        g.surfaces.push_back(s);
    }
    g.surfaces.push_back(g.surfaces[0]);  // the wall's
    const float left[6] = {-40, -40, -40, 0, 0, -20}, right[6] = {-40, -40, 0, 0, 0, -20};
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 6; ++x) {
            gnd::Cell c{};
            c.h[0] = c.h[2] = left[x], c.h[1] = c.h[3] = right[x];
            c.top = x == 2 ? 1 : x == 3 ? 2 : 0;
            c.front = -1, c.right = x == 4 ? 3 : -1;
            g.cells.push_back(c);
        }
    return g;
}

// a ground bent both ways: its corners' heights by no rule
gnd::Ground rough() {
    gnd::Ground g = cliffsFoot();
    g.width = g.height = 9;
    g.cells.clear();
    const auto h = [](int i, int j) { return float((i * 7 + j * 5 + i * j * 3) % 11) * -2.0f; };
    for (int y = 0; y < g.height; ++y)
        for (int x = 0; x < g.width; ++x) {
            gnd::Cell c{};
            c.h[0] = h(x, y), c.h[1] = h(x + 1, y), c.h[2] = h(x, y + 1), c.h[3] = h(x + 1, y + 1);
            c.top = 0, c.front = c.right = -1;
            g.cells.push_back(c);
        }
    return g;
}

// the same with its rows and columns changed over: the wall along the other axis
gnd::Ground turnedOver(const gnd::Ground& g) {
    gnd::Ground out = g;
    out.width = g.height, out.height = g.width;
    for (int y = 0; y < g.height; ++y)
        for (int x = 0; x < g.width; ++x) {
            const gnd::Cell& c = g.cells[size_t(y * g.width + x)];
            gnd::Cell& to = out.cells[size_t(x * out.width + y)];
            to = c;
            std::swap(to.h[1], to.h[2]);
            std::swap(to.front, to.right);
        }
    return out;
}

const float kOverWest[3] = {-0.5f, -0.70710677f, -0.5f};  // the sun as most maps have it
const float kUp[3] = {0.0f, -1.0f, 0.0f}, kWest[3] = {-1.0f, 0.0f, 0.0f};

}  // namespace

// 3.0.27-beta.60 (F147; gef_fild12 on TestHD 24.12: a cliff's foot in sharp facets with thin dark lines under
// [view3d] shadows, soft without): the shade was let fade by each facet's own way to the sun, one dark and the next
// light, over ground whose painted shadow had been taken out. The makers painted whether the sun sees a place, no
// more: what is turned from it is wholly dark. So the pass is told the map's own tops - where they lie as they are
// drawn, how much of the real shadow each place takes, the light painted there
TEST(sun_shadows_the_tops_as_they_are_drawn) {
    const gnd::Ground g = cliffsFoot();
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    const terrain::Mesh smooth = terrain::build(g, 3, atlas);
    std::vector<uint8_t> taken(g.cells.size(), 0);
    taken[0] = 1;  // another's ground drawn over it
    const sun_shadows::Tops t =
        sun_shadows::topsOf(smooth, g.width, g.height, g.zoom, kOverWest, atlas, sun_shadows::sunlessOf(g), taken);
    CHECK_EQ(t.width, 24);
    CHECK_EQ(t.height, 12);
    if (t.width != 24 || t.height != 12 || t.texels.size() != 24u * 12u * 4u) return;
    const auto at = [&](int x, int y, int i, int j) {
        return &t.texels[(size_t(y * 4 + j) * size_t(t.width) + size_t(x * 4 + i)) * 4];
    };
    size_t off = 0, there = 0;  // each of the smooth mesh's vertices in its cell's place
    for (const terrain::Vertex& v : smooth.vertices) {
        if (terrain::isWall(v)) continue;
        bool found = false;
        for (int x = 0; x < 6 && !found; ++x)
            for (int i = 0; i < 4 && !found; ++i)
                for (int j = 0; j < 4 && !found; ++j) {
                    const float px = (float(x) + float(i) / 3.0f - 3.0f) * 10.0f;
                    const float pz = (1.0f + float(j) / 3.0f - 1.5f) * 10.0f;  // the middle row's
                    if (std::fabs(px - v.pos[0]) > 0.01f || std::fabs(pz - v.pos[2]) > 0.01f) continue;
                    const float* p = at(x, 1, i, j);
                    found = std::fabs(p[0] - v.pos[1]) < 0.01f && std::fabs(p[1] - v.plain) < 0.01f;
                }
        const bool middle = std::fabs(v.pos[2]) < 4.9f;
        off += middle && !found ? 1 : 0, there += middle && found ? 1 : 0;
    }
    CHECK_EQ(off, size_t(0));
    CHECK_EQ(there, size_t(6 * 4 * 2));  // the row's two lines within it
    for (int i = 0; i < 4; ++i) {
        CHECK(at(0, 0, i, i)[0] == sun_shadows::kNoTop);          // taken
        CHECK(at(0, 1, i, 1)[2] > 0.999f && at(4, 1, i, 1)[2] > 0.999f);  // flat ground faces the sun
        CHECK(std::fabs(at(0, 1, i, 1)[3] - 1.0f) < 1e-4f);
        CHECK(std::fabs(at(2, 1, i, 1)[3] - 0.4f) < 1e-4f);        // the light painted there, of the ground's
        CHECK(std::fabs(at(3, 1, i, 1)[3] - 0.5f) < 1e-4f);
    }
    CHECK(at(2, 1, 1, 1)[2] < 0.001f && at(2, 1, 2, 2)[2] < 0.001f);  // turned from the sun
    // a crease shares its slope: its two sides take the shadow alike
    CHECK(std::fabs(at(2, 1, 3, 1)[2] - at(3, 1, 0, 1)[2]) < 1e-4f && at(3, 1, 0, 1)[2] < 0.999f);
    CHECK(std::fabs(at(2, 0, 3, 3)[2] - at(3, 1, 0, 0)[2]) < 1e-4f);
    // over a wall nothing is shared: each side at its own height, its own slope
    CHECK(std::fabs(at(4, 1, 3, 1)[0]) < 0.01f && std::fabs(at(5, 1, 0, 1)[0] + 20.0f) < 0.01f);
    gnd::Ground cut = g;
    for (int y = 0; y < 3; ++y)
        for (int k = 0; k < 4; ++k) cut.cells[size_t(y * 6 + 3)].h[k] = -12.0f;  // a step at the slope's foot
    const sun_shadows::Tops stepped = sun_shadows::topsOf(terrain::build(cut, 3, atlas), g.width, g.height, g.zoom,
                                                          kOverWest, atlas, sun_shadows::sunlessOf(g), {});
    const auto real = [&](int x, int i) { return stepped.texels[(size_t(5 * 24) + size_t(x * 4 + i)) * 4 + 2]; };
    CHECK(real(2, 3) < 0.001f && real(3, 0) > 0.999f);
    // a mesh of other places than these: none told
    const terrain::Mesh plain = terrain::build(g, 1, atlas);
    CHECK(sun_shadows::topsOf(plain, g.width, g.height, g.zoom, kOverWest, atlas, sun_shadows::sunlessOf(g), taken)
              .texels.empty());
}

// the near ring's cells beside ours lit another way without our painted shadows (Sunless::own: eased to ours lit) -
// told as ours are: past the box, where ours' painted ones lie again, theirs as they are painted too
TEST(sun_shadows_the_rings_cells_beside_ours) {
    const gnd::Ground g = cliffsFoot();
    gnd::Ground wide = g;  // two cells more on each side: ours taken out of it but one the ring draws over
    wide.width = 10, wide.height = 7;
    for (const int level : {100, 100}) {  // the ring's lightmaps, the first with another light there
        gnd::Lightmap l{};
        for (int i = 0; i < 64; ++i) l.brightness[i] = uint8_t(level);
        wide.lightmaps.push_back(l);
        gnd::Surface s;
        s.texture = 0;
        s.lightmap = uint16_t(wide.lightmaps.size() - 1);
        wide.surfaces.push_back(s);
    }
    wide.cells.assign(70, gnd::Cell{});
    for (int y = 0; y < 7; ++y)
        for (int x = 0; x < 10; ++x) {
            gnd::Cell& c = wide.cells[size_t(y * 10 + x)];
            const bool ours = x > 1 && x < 8 && y > 1 && y < 5;
            c.top = ours ? (x == 2 && y == 2 ? 4 : -1) : x < 5 ? 4 : 5;
            c.front = c.right = -1;
            c.h[1] = c.h[3] = -9.0f;  // a slope; its other corner by itself
            c.h[2] = -3.0f;
        }
    const terrain::Atlas atlas = terrain::lightmapAtlas(wide);
    sun_shadows::Sunless light = sun_shadows::sunlessOf(g);
    std::array<uint8_t, 64> lit;
    lit.fill(180);
    sun_shadows::giveOwn(light, {3}, {lit});
    std::vector<uint8_t> taken(g.cells.size(), 0);
    taken[0] = 1;
    const terrain::Mesh ring = terrain::build(wide, 1, atlas);
    const sun_shadows::Tops t = sun_shadows::topsOf(terrain::build(g, 3, atlas), g.width, g.height, g.zoom, kOverWest,
                                                    atlas, light, taken, &ring, ring.chunks.size());
    CHECK_EQ(t.width, 4 * 10);
    CHECK_EQ(t.height, 4 * 7);
    const TopsOnCard card(t, g.zoom);
    const auto at = [&](float x, float y, float z) {
        const float place[3] = {x, y, z};
        return card.at(place, kUp, 0.0f);
    };
    // on both its triangles, at the height drawn there
    for (const float x : {-45.0f, -35.0f, -25.0f}) {
        const float z = x == -25.0f ? -10.0f : 0.0f;  // the one over a cell of ours
        const Top lower = at(x - 2.5f, -9.0f * 0.25f - 3.0f * 0.25f, z - 2.5f);
        const Top upper = at(x + 2.5f, -9.0f + 6.0f * 0.25f, z + 2.5f);
        CHECK(lower.there > 0.999f && std::fabs(lower.painted - 100.0f / 180.0f) < 1e-3f);
        CHECK(upper.there > 0.999f && std::fabs(upper.painted - 100.0f / 180.0f) < 1e-3f);
        CHECK(at(x, 9.0f, z).there < 0.001f);
    }
    CHECK(at(45.0f, -5.25f, 0.0f).there < 0.001f);  // one lit the same both ways: as it was
    CHECK(at(-15.0f, -40.0f, 0.0f).there > 0.999f && std::fabs(at(-5.0f, -20.0f, 0.0f).painted - 0.4f) < 1e-3f);
    // the whole ring not told: ours alone, as before
    CHECK_EQ(sun_shadows::topsOf(terrain::build(g, 3, atlas), g.width, g.height, g.zoom, kOverWest, atlas, light, taken,
                                 &ring, 0).width, 24);
}

// their heights, their light and what they take of the real shadow place by place; none of it a wall's; what lies
// farther than kTopRing not told
TEST(sun_shadows_the_rings_cells_place_by_place) {
    const gnd::Ground g = cliffsFoot();
    constexpr int kPast = sun_shadows::kTopRing + 2;
    for (const int outer : {8, -3}) {  // the one farthest off ours, three cells: to the right, to the left
        gnd::Ground wide = g;
        wide.width = 6 + 2 * kPast;
        // the ring's lightmaps, lighter to the right and down; the first with a light of its own there
        for (int k = 0; k < 2; ++k) {
            gnd::Lightmap l{};
            for (int i = 0; i < 64; ++i) l.brightness[i] = uint8_t(40 + 10 * (i % 8) + 5 * (i / 8));
            wide.lightmaps.push_back(l);
            gnd::Surface s;
            s.texture = 0;
            s.lightmap = uint16_t(wide.lightmaps.size() - 1);
            wide.surfaces.push_back(s);
        }
        wide.cells.assign(size_t(wide.width) * 3u, gnd::Cell{});
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < wide.width; ++x) {
                gnd::Cell& c = wide.cells[size_t(y * wide.width + x)];
                const int at = x - kPast;  // ours 0 to 5
                c.top = at >= 0 && at < 6 ? -1 : at == -kPast || at == -2 || at == -1 || at == outer ? 4 : 5;
                c.front = -1, c.right = at == -2 ? 4 : -1;  // a wall between the two beside ours
                if (at == -2) c.h[1] = c.h[3] = -9.0f, c.h[2] = -3.0f;
                if (at == -1) c.h[0] = c.h[2] = -40.0f;  // turned from the sun
            }
        const terrain::Atlas atlas = terrain::lightmapAtlas(wide);
        sun_shadows::Sunless light = sun_shadows::sunlessOf(g);
        std::array<uint8_t, 64> lit;
        lit.fill(180);
        sun_shadows::giveOwn(light, {3}, {lit});
        const terrain::Mesh ring = terrain::build(wide, 1, atlas);
        size_t walls = 0;
        for (const terrain::Vertex& v : ring.vertices) walls += terrain::isWall(v) ? 1 : 0;
        CHECK(walls > 0);
        const sun_shadows::Tops t = sun_shadows::topsOf(terrain::build(g, 3, atlas), g.width, g.height, g.zoom,
                                                        kOverWest, atlas, light, {}, &ring, ring.chunks.size());
        CHECK_EQ(t.width, 4 * 12);  // three cells round ours, not kPast
        CHECK_EQ(t.height, 4 * 9);
        if (t.width != 48 || t.height != 36) return;
        float high = 0.0f, painted = 0.0f, turned = 0.0f, facing = 1.0f;
        for (int j = 0; j < 4; ++j)
            for (int i = 0; i < 4; ++i) {
                const float u = float(i) / 3.0f, w = float(j) / 3.0f;
                const auto at = [&](int x) { return &t.texels[size_t(((1 + 3) * 4 + j) * 48 + (x + 3) * 4 + i) * 4]; };
                const float rough = i + j < 4 ? -9.0f * u - 3.0f * w  // cut from its second corner to its third
                                              : -9.0f * (1.0f - w) - 3.0f * (1.0f - u) - 9.0f * (u + w - 1.0f);
                high = std::max({high, std::fabs(at(-2)[0] - rough), std::fabs(at(-1)[0] + 40.0f * (1.0f - u)),
                                 std::fabs(at(outer)[0]), std::fabs(at(-2)[1] - rough)});
                for (const int x : {-2, -1, outer})
                    painted = std::max(painted, std::fabs(at(x)[3] - (47.5f + 60.0f * u + 30.0f * w) / 180.0f));
                if (i == 0 || i == 3) continue;  // on a side the slopes of both its cells
                turned = std::max(turned, at(-1)[2]), facing = std::min(facing, at(outer)[2]);
            }
        CHECK(high < 0.01f && painted < 0.005f);
        CHECK(turned < 0.001f && facing > 0.999f);
    }
}

// on a ground bent both ways each of its triangles is found on its own plain, drawn near or far, between the two too
TEST(sun_shadows_a_top_found_on_rough_ground) {
    const gnd::Ground g = rough();
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    const terrain::Mesh smooth = terrain::build(g, 3, atlas);
    const sun_shadows::Tops t =
        sun_shadows::topsOf(smooth, g.width, g.height, g.zoom, kOverWest, atlas, sun_shadows::sunlessOf(g), {});
    const TopsOnCard card(t, g.zoom);
    size_t missed = 0, apart = 0, over = 0, leaning = 0, lost = 0;
    for (const terrain::Batch& b : smooth.batches)
        for (uint32_t i = 0; b.layer == terrain::kGround && i + 2 < b.indexCount; i += 3) {
            const terrain::Vertex* v[3];
            for (uint32_t k = 0; k < 3; ++k)
                v[k] = &smooth.vertices[b.firstVertex + smooth.indices[b.firstIndex + i + k]];
            float p[3], e[2][3], slope[2];
            for (int k = 0; k < 3; ++k) p[k] = (v[0]->pos[k] + v[1]->pos[k] + v[2]->pos[k]) / 3.0f;
            const float drawn = p[1], plain = (v[0]->plain + v[1]->plain + v[2]->plain) / 3.0f;
            for (int far = 0; far < 2; ++far) {  // the squares of its slopes
                for (int k = 0; k < 2; ++k)
                    e[k][0] = v[k + 1]->pos[0] - v[0]->pos[0], e[k][2] = v[k + 1]->pos[2] - v[0]->pos[2],
                    e[k][1] = far ? v[k + 1]->plain - v[0]->plain : v[k + 1]->pos[1] - v[0]->pos[1];
                const float nx = e[0][1] * e[1][2] - e[0][2] * e[1][1], ny = e[0][2] * e[1][0] - e[0][0] * e[1][2];
                const float nz = e[0][0] * e[1][1] - e[0][1] * e[1][0];
                slope[far] = (nx * nx + nz * nz) / (ny * ny);
            }
            for (const float y : {drawn, plain, (drawn + plain) * 0.5f}) {
                const float place[3] = {p[0], y, p[2]};
                missed += card.at(place, kUp, 0.0f).there < 0.99f ? 1 : 0;
            }
            apart += std::fabs(drawn - plain) > 2.0f * std::sqrt(1.0f + slope[0]) ? 1 : 0;
            const float higher[3] = {p[0], std::min(drawn, plain) - 1.1f * std::sqrt(1.0f + slope[0]), p[2]};
            over += card.at(higher, kUp, 0.0f).there > 0.01f ? 1 : 0;
            // an upright facet by it: its own where the ground drawn far is steep there
            if (slope[1] < 0.6f || slope[0] > 0.4f) continue;
            const float by[3] = {p[0], std::min(drawn, plain) - 0.3f, p[2]};
            ++leaning, lost += card.at(by, kWest, 0.0f).there < 0.99f ? 1 : 0;
        }
    CHECK_EQ(missed, size_t(0));
    CHECK_EQ(over, size_t(0));
    CHECK_EQ(lost, size_t(0));
    CHECK(apart > 20 && leaning > 20);
}

TEST(sun_shadows_a_top_found_by_its_place) {
    const gnd::Ground g = cliffsFoot();
    const terrain::Atlas atlas = terrain::lightmapAtlas(g);
    const terrain::Mesh smooth = terrain::build(g, 3, atlas);
    const sun_shadows::Tops t =
        sun_shadows::topsOf(smooth, g.width, g.height, g.zoom, kOverWest, atlas, sun_shadows::sunlessOf(g), {});
    const TopsOnCard card(t, g.zoom);
    const auto at = [&](float x, float y, float z, float away) {
        const float place[3] = {x, y, z};
        return card.at(place, kUp, away);
    };
    // each of the smooth mesh's triangles is found on it: at its middle, by its own plain
    size_t missed = 0, told = 0;
    for (const terrain::Batch& b : smooth.batches)
        for (uint32_t i = 0; b.layer == terrain::kGround && i + 2 < b.indexCount; i += 3) {
            const terrain::Vertex* v[3];
            for (uint32_t k = 0; k < 3; ++k)
                v[k] = &smooth.vertices[b.firstVertex + smooth.indices[b.firstIndex + i + k]];
            if (terrain::isWall(*v[0])) continue;
            float p[3];
            for (int k = 0; k < 3; ++k) p[k] = (v[0]->pos[k] + v[1]->pos[k] + v[2]->pos[k]) / 3.0f;
            missed += at(p[0], p[1], p[2], 0.0f).there < 0.999f ? 1 : 0, ++told;
            missed += at(p[0], (v[0]->plain + v[1]->plain + v[2]->plain) / 3.0f, p[2], 0.0f).there < 0.999f;
        }
    CHECK_EQ(missed, size_t(0));
    CHECK_EQ(told, size_t(6 * 3 * 18));
    const Top slope = at(-5.0f, -20.0f, 0.0f, 0.0f);
    CHECK(slope.there > 0.999f && slope.real < 0.001f && std::fabs(slope.painted - 0.4f) < 1e-3f);
    // how far off it lies is asked square to it: on the slope, four times as steep as it is wide, 2 over is on it still
    CHECK(at(-5.0f, -22.0f, 0.0f, 0.0f).there > 0.999f && at(5.0f, -2.0f, 0.0f, 0.0f).there < 0.001f);
    CHECK(at(5.0f, -12.0f, 0.0f, 100.0f).there < 0.001f);  // a house by the foot
    CHECK(at(19.9f, -10.0f, 0.0f, 0.0f).there < 0.001f);   // half up the step's wall
    CHECK(at(19.9f, -0.4f, 0.0f, 0.0f).there > 0.999f && at(20.1f, -20.4f, 0.0f, 0.0f).there > 0.999f);
    // an upright facet by the ground: a house's foot on the flat, not the ground's; on the slope it may be its own
    const auto upright = [&](float x, float y, float away = 0.0f) {
        const float place[3] = {x, y, 0.0f};
        return card.at(place, kWest, away).there;
    };
    CHECK(upright(5.0f, -0.3f) < 0.001f && upright(-22.0f, -40.3f) < 0.001f && upright(-5.0f, -21.0f) > 0.999f);
    CHECK(upright(5.0f, -0.05f) > 0.999f);  // on it to a hair: the ground, seen between two leaves
    // but not where the picture's depth tells a facet's way no more (past the far plane all of it in its last steps)
    CHECK(upright(5.0f, -1.0f, 900.0f) < 0.001f && upright(5.0f, -1.0f, 1100.0f) > 0.999f);
    // far off, where a pixel's depth tells its place less well, by more
    CHECK(at(5.0f, -3.0f, 0.0f, 100.0f).there < 0.001f && at(5.0f, -3.0f, 0.0f, 1400.0f).there > 0.999f);
    CHECK(at(31.0f, -20.0f, 0.0f, 0.0f).there < 0.001f && at(0.0f, 0.0f, 15.1f, 0.0f).there < 0.001f);
    CHECK(TopsOnCard(sun_shadows::Tops{}, 10.0f).at(kOverWest, kUp, 0.0f).there < 0.001f);
}

// the walls of its steps are painted by the same rule (180 maps: turned from the sun or shaded by the ground - wholly
// dark) and keep that light under the pass: a real shadow over it shaded them twice
TEST(sun_shadows_a_wall_as_its_makers_painted_it) {
    for (const bool turned : {false, true}) {
        gnd::Ground made = cliffsFoot();
        made.cells[2 * 6 + 4].right = -1;  // its last row's left open by the makers
        const gnd::Ground g = turned ? turnedOver(made) : made;
        const terrain::Atlas atlas = terrain::lightmapAtlas(g);
        const terrain::Mesh smooth = terrain::build(g, 3, atlas);
        const sun_shadows::Tops t =
            sun_shadows::topsOf(smooth, g.width, g.height, g.zoom, kOverWest, atlas, sun_shadows::sunlessOf(g), {});
        const TopsOnCard card(t, g.zoom);
        const auto at = [&](float x, float y, float z, const float n[3], float away) {  // x across the wall
            const float place[3] = {turned ? z : x, y, turned ? x : z};
            const float way[3] = {turned ? n[2] : n[0], n[1], turned ? n[0] : n[2]};
            const Top top = card.at(place, way, away);
            return top.there > 0.999f ? laidOver(top, 1.0f, 0.5f, 1.0f, 0.5f) : top.there < 0.001f ? 9.0f : 5.0f;
        };
        size_t walls = 0, missed = 0;  // each of the mesh's walls, all of it: no shade over it
        for (const terrain::Batch& b : smooth.batches)
            for (uint32_t i = 0; b.layer == terrain::kGround && i + 2 < b.indexCount; i += 3) {
                const terrain::Vertex* v[3];
                for (uint32_t k = 0; k < 3; ++k)
                    v[k] = &smooth.vertices[b.firstVertex + smooth.indices[b.firstIndex + i + k]];
                if (!terrain::isWall(*v[0])) continue;
                float p[3];
                for (int k = 0; k < 3; ++k) p[k] = (v[0]->pos[k] + v[1]->pos[k] + v[2]->pos[k]) / 3.0f;
                const Top top = card.at(p, v[0]->normal, 0.0f);
                missed += std::fabs(laidOver(top, 1.0f, 0.5f, 1.0f, 0.5f) - 1.0f) > 1e-4f ? 1 : 0;
                ++walls;
            }
        CHECK_EQ(walls, size_t(2 * 2));
        CHECK_EQ(missed, size_t(0));
        CHECK_EQ(at(20.0f, -10.0f, 0.0f, kWest, 0.0f), 1.0f);
        CHECK_EQ(at(20.0f, -0.3f, 0.0f, kWest, 0.0f), 1.0f);  // down to its foot and up to its edge
        CHECK_EQ(at(20.0f, -19.7f, 0.0f, kWest, 0.0f), 1.0f);
        CHECK_EQ(at(19.9f, -0.3f, 0.0f, kUp, 0.0f), 0.5f);  // the flat ground there in the shade
        CHECK_EQ(at(17.0f, -10.0f, 0.0f, kWest, 0.0f), 9.0f);  // a house's wall before it: by its own way
        CHECK_EQ(at(20.0f, -24.0f, 0.0f, kWest, 0.0f), 9.0f);  // over it, under it
        CHECK_EQ(at(20.0f, 4.0f, 0.0f, kWest, 0.0f), 9.0f);
        CHECK_EQ(at(20.0f, -10.0f, 0.0f, kUp, 0.0f), 9.0f);  // a board by it
        const float along[3] = {0.0f, 0.0f, -1.0f};          // a wall across it
        CHECK_EQ(at(20.0f, -10.0f, 0.0f, along, 0.0f), 9.0f);
        CHECK_EQ(at(10.0f, -10.0f, 0.0f, kWest, 0.0f), 9.0f);  // a house's wall where two cells meet at one height
        CHECK_EQ(at(17.0f, -10.0f, 0.0f, kWest, 1400.0f), 1.0f);  // far off: less well told
        std::vector<uint8_t> taken(g.cells.size(), 0);  // the ground on one of its sides another's: by its own way
        taken[size_t(turned ? 5 * 3 + 1 : 1 * 6 + 5)] = 1;
        const sun_shadows::Tops half =
            sun_shadows::topsOf(smooth, g.width, g.height, g.zoom, kOverWest, atlas, sun_shadows::sunlessOf(g), taken);
        for (const float y : {-10.0f, 40.0f}) {
            const float place[3] = {turned ? 0.0f : 20.0f, y, turned ? 20.0f : 0.0f};
            const float way[3] = {turned ? 0.0f : -1.0f, 0.0f, turned ? -1.0f : 0.0f};
            CHECK(TopsOnCard(half, g.zoom).at(place, way, 0.0f).there < 0.001f);
        }
        CHECK_EQ(at(20.0f, -10.0f, 10.0f, kWest, 0.0f), 9.0f);  // where they left none ours stands (core/ground_steps)
        for (float z = -14.5f; z < 15.0f; z += 1.0f) {  // the light of the tops by it told as it is
            const float place[3] = {turned ? z : 20.5f, -20.0f, turned ? 20.5f : z};
            CHECK(std::fabs(card.at(place, kUp, 0.0f).painted - 1.0f) < 1e-4f);
        }
    }
}

TEST(sun_shadows_a_cliffs_foot_in_one_shade) {
    // a place of the map's own ground turned from the sun: as its makers painted it, whatever its facet's way
    const Top turned{1.0f, 0.0f, 0.45f}, flat{1.0f, 1.0f, 0.5f}, none{};
    for (const float facing : {-0.3f, 0.01f, 0.06f, 0.14f, 0.24f})
        for (const float shadowed : {0.0f, 0.4f, 1.0f})
            CHECK(std::fabs(laidOver(turned, shadowed, facing, 1.0f, 0.55f) - 0.45f) < 1e-5f);
    // facing it: the real shadow alone, all of it whatever the facet, none of the painted one
    CHECK(std::fabs(laidOver(flat, 1.0f, 0.1f, 1.0f, 0.55f) - 0.55f) < 1e-5f);
    CHECK(std::fabs(laidOver(flat, 0.0f, 0.7f, 1.0f, 0.55f) - 1.0f) < 1e-5f);
    // past the box, where there are no real ones, the painted ones again
    CHECK(std::fabs(laidOver(flat, 0.0f, 0.7f, 0.0f, 0.55f) - 0.5f) < 1e-5f);
    // what is no top of ours keeps its painted light: by its own way to the sun, as before
    CHECK(std::fabs(laidOver(none, 1.0f, 0.01f, 1.0f, 0.5f) - 0.98f) < 1e-5f);
    CHECK(std::fabs(laidOver(none, 1.0f, 0.7f, 1.0f, 0.5f) - 0.5f) < 1e-5f);
    CHECK(std::fabs(laidOver(none, 1.0f, 0.7f, 0.0f, 0.5f) - 1.0f) < 1e-5f);
}
