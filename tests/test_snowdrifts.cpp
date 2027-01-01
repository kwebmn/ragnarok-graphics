#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "core/snowdrifts.hpp"
#include "shader_text.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// a flat map of `w` x `h` cells one walks on, its ground at height `y` (up is -y)
groundway::Heights flat(int w, int h, float y = 0.0f) {
    groundway::Heights g;
    g.w = w;
    g.h = h;
    g.corners.assign(size_t(w) * size_t(h) * 4, y);
    g.types.assign(size_t(w) * size_t(h), 0);
    return g;
}

void block(groundway::Heights& g, int x, int y, float height) {
    const size_t i = size_t(y) * size_t(g.w) + size_t(x);
    g.types[i] = 1;
    for (int k = 0; k < 4; ++k) g.corners[i * 4 + size_t(k)] = height;
}

float at(const std::vector<float>& f, int w, int x, int y) { return f[size_t(y) * size_t(w) + size_t(x)]; }

}  // namespace

// 3.0.25-beta.35 (the owner 11.12 on the drifts page): one wind a map, by its name - the same each time, mostly toward
// the south (the walls' sides the game's camera sees take the lee), not the same on every map
TEST(snowdrifts_blow_one_way_a_map_mostly_south) {
    std::set<int> ways;
    for (const char* map :
         {"prontera", "geffen", "prt_fild08", "payon", "lutie", "ra_fild01", "izlude", "mjolnir_01"}) {
        const snowdrifts::Wind a = snowdrifts::windOf(map), b = snowdrifts::windOf(map);
        CHECK(std::fabs(a.x - b.x) < 1e-6f && std::fabs(a.z - b.z) < 1e-6f);
        CHECK(std::fabs(std::hypot(a.x, a.z) - 1.0f) < 1e-4f);
        CHECK(a.z < -0.3f);  // within kWindTurn of the south
        ways.insert(int(std::lround(std::atan2(a.z, a.x) * 57.29578f)));
    }
    CHECK(ways.size() >= 5);  // the maps' own
    CHECK_EQ(snowdrifts::seedOf("Prontera"), snowdrifts::seedOf("prontera"));
    CHECK(snowdrifts::seedOf("prontera") != snowdrifts::seedOf("geffen"));
}

// 3.0.25-beta.38 (the .37 check over the MCP 11.12: narrow but faint - a third of the mock-up's white by the walls):
// a cell's drift as its place - the distance from the nearest obstacle's face and the reach there - in one float, exact
TEST(snowdrifts_place_packs_into_one_float) {
    for (float d : {-1.5f, -0.5f, 0.0f, 0.5f, 0.7071f, 1.5f, 3.5f})
        for (float r : {0.0f, 0.27f, 0.7f, 1.3f, 1.99f}) {
            const float v = snowdrifts::packPlace(d, r);
            CHECK(v >= 0.0f && v < 16777216.0f && v == std::floor(v));  // a whole number a float holds exactly
            float d2 = -9.0f, r2 = -9.0f;
            snowdrifts::unpackPlace(v, d2, r2);
            CHECK(std::fabs(d2 - d) <= 1.0f / 128.0f + 1e-6f);
            CHECK(std::fabs(r2 - r) <= 1.0f / 255.0f + 1e-6f);
        }
    float d = 0.0f, r = 0.0f;
    snowdrifts::unpackPlace(snowdrifts::packPlace(10.0f, 3.0f), d, r);  // past the ends: the ends
    CHECK(d > 5.9f && d < 6.0f && std::fabs(r - 2.0f) < 1e-6f);
    snowdrifts::unpackPlace(snowdrifts::packPlace(-5.0f, -1.0f), d, r);
    CHECK(std::fabs(d + 2.0f) < 1e-6f && r == 0.0f);
    snowdrifts::unpackPlace(0.0f, d, r);  // a texel with no drifts yet: none
    CHECK(r == 0.0f);
}

// The card reads each cell's place as it was packed (ground_life_ps's driftsAt): the same distance and reach where the
// cells round it are alike, a distance growing a cell a cell on its way straight; the posts' heaps, the roads' soft
// edge
TEST(snowdrifts_read_by_the_card_as_packed) {
    hlsl::Shader s;
    const int w = 7, h = 6;
    s.sourceClamp = {float(w), float(h), 0.0f, 0.0f};
    s.tex1.make(w, h);
    hlsl::float4 wall;
    hlsl::float3 post, road;
    for (float d : {-1.5f, 0.0f, 0.5f, 2.7f})
        for (float r : {0.0f, 0.7f, 1.99f}) {
            for (hlsl::float4& t : s.tex1.texels) t = {51.0f * 4.0f + 2.5f, 9.0f, snowdrifts::packPlace(d, r), 0.25f};
            s.driftsAt({3.3f, 2.8f}, wall, post, road);
            float d2 = 0.0f, r2 = 0.0f;
            snowdrifts::unpackPlace(s.tex1.texels[0].z, d2, r2);
            CHECK(std::fabs(wall.x - d2) < 1e-5f && std::fabs(wall.w - r2) < 1e-5f);
            CHECK(std::fabs(wall.y) < 1e-4f && std::fabs(wall.z) < 1e-4f);  // level
            CHECK(std::fabs(post.x - 0.25f) < 1e-6f && std::fabs(road.x - 0.2f) < 1e-6f);
        }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) s.tex1.put(x, y) = {0.0f, 0.0f, snowdrifts::packPlace(float(x) - 1.0f, 1.0f), 0.0f};
    for (float x : {2.0f, 2.4f, 3.5f, 4.1f}) {
        s.driftsAt({x, 2.5f}, wall, post, road);
        CHECK(std::fabs(wall.x - (x - 1.0f)) < 1e-4f && std::fabs(wall.y - 1.0f) < 1e-4f && std::fabs(wall.z) < 1e-4f);
    }
    s.driftsAt({-3.0f, 2.0f}, wall, post, road);  // off the map: none
    CHECK(wall.w == 0.0f);
}

namespace {
// ground_life_ps's fresh snow on a drift `distance` from the face of what heaps it, `reach` its reach there
float coverOf(float distance, float reach) {
    const hlsl::Shader s;
    return s.driftOver(s.driftNear(distance, reach));
}
}  // namespace

// ... as the approved mock-up's (mock/py/drifts.py): three quarters at the face
// whatever the reach, thinning away from it ((1 - d / reach)^1.6), none at the reach and past it
TEST(snowdrifts_cover_as_the_mock_ups_profile) {
    for (float r : {0.3f, 0.7f, 1.3f}) {
        CHECK(std::fabs(coverOf(0.0f, r) - 0.75f) < 1e-5f);
        CHECK(std::fabs(coverOf(-0.5f, r) - 0.75f) < 1e-5f);  // on the obstacle's edge
        CHECK(coverOf(r, r) == 0.0f && coverOf(2.0f * r, r) == 0.0f);
        const float half = coverOf(0.5f * r, r);
        CHECK(half > 0.28f && half < 0.34f);
        float was = 1.0f;
        for (float d = 0.0f; d < r; d += r / 16.0f) {
            CHECK(coverOf(d, r) <= was + 1e-6f);
            was = coverOf(d, r);
        }
    }
    CHECK(coverOf(0.1f, 0.0f) == 0.0f && coverOf(0.0f, 0.01f) == 0.0f);  // no drift there
}

namespace {

float distanceAt(const std::vector<float>& f, int w, int x, int y) {
    float d = 0.0f, r = 0.0f;
    snowdrifts::unpackPlace(f[size_t(y) * size_t(w) + size_t(x)], d, r);
    return d;
}

float reachAt(const std::vector<float>& f, int w, int x, int y) {
    float d = 0.0f, r = 0.0f;
    snowdrifts::unpackPlace(f[size_t(y) * size_t(w) + size_t(x)], d, r);
    return r;
}

}  // namespace

// a wall across the wind: its foot white on both sides, the drift a little longer on its lee side than before it,
// a cell or less wide as the mock-up's, nothing far off; its own cells on the edge carrying the drift at their foot
TEST(snowdrifts_lie_along_every_wall_white_at_its_foot) {
    const int w = 40, h = 30;
    groundway::Heights g = flat(w, h);
    for (int x = 5; x < 35; ++x) block(g, x, 15, 0.0f);
    const snowdrifts::Wind south{0.0f, -1.0f};  // toward -y: the lee side is y < 15
    const std::vector<float> f = snowdrifts::field(g, {}, south, 7);
    CHECK_EQ(f.size(), size_t(w) * size_t(h));
    const float leeMost = snowdrifts::kReachMean * snowdrifts::kVarietyMost * snowdrifts::kLeeLonger;
    const float windwardLeast = snowdrifts::kReachMean * snowdrifts::kVarietyLeast * snowdrifts::kWindwardShorter;
    for (int x = 10; x < 30; ++x) {
        CHECK(std::fabs(distanceAt(f, w, x, 14) - 0.5f) < 0.01f && std::fabs(distanceAt(f, w, x, 16) - 0.5f) < 0.01f);
        CHECK(std::fabs(distanceAt(f, w, x, 13) - 1.5f) < 0.01f);
        CHECK(reachAt(f, w, x, 14) > reachAt(f, w, x, 16) * 1.2f);  // the lee side's longer (the place's own variety
                                                                      // two cells apart)
        CHECK(reachAt(f, w, x, 16) >= windwardLeast - 0.01f && reachAt(f, w, x, 14) <= leeMost + 0.01f);
        CHECK(leeMost < 1.4f);  // a cell or so at most, as the mock-up's
        // white by the face on both sides, none three cells off
        CHECK(coverOf(0.0f, reachAt(f, w, x, 14)) > 0.7f);
        CHECK(coverOf(0.0f, reachAt(f, w, x, 16)) > 0.7f);
        CHECK(coverOf(distanceAt(f, w, x, 12), reachAt(f, w, x, 12)) == 0.0f);
        CHECK(coverOf(distanceAt(f, w, x, 18), reachAt(f, w, x, 18)) == 0.0f);
        CHECK(reachAt(f, w, x, 3) == 0.0f);  // twelve cells off: no obstacle near
        // the wall's own cell: inside its face, the larger reach of its sides
        CHECK(std::fabs(distanceAt(f, w, x, 15) + 0.5f) < 0.01f);
        float beside = 0.0f;  // the cells one walks on beside it, aslant too
        for (int k = x - 1; k <= x + 1; ++k) beside = std::max({beside, reachAt(f, w, k, 14), reachAt(f, w, k, 16)});
        CHECK(std::fabs(reachAt(f, w, x, 15) - beside) < 0.01f);
    }
    // a thick block: its inner cells none
    groundway::Heights thick = flat(w, h);
    for (int y = 10; y < 16; ++y)
        for (int x = 5; x < 35; ++x) block(thick, x, y, 0.0f);
    const std::vector<float> t = snowdrifts::field(thick, {}, south, 7);
    CHECK(reachAt(t, w, 20, 12) == 0.0f && distanceAt(t, w, 20, 12) < -1.0f);
    CHECK(std::fabs(distanceAt(t, w, 20, 10) + 0.5f) < 0.01f && reachAt(t, w, 20, 10) > 0.2f);
}

// «где-то много, где-то мало»: along a long wall the drift wide in some places and slight in others
TEST(snowdrifts_vary_by_place) {
    const int w = 220, h = 24;
    groundway::Heights g = flat(w, h);
    for (int x = 0; x < w; ++x) block(g, x, 14, 0.0f);
    const std::vector<float> f =
        snowdrifts::field(g, {}, snowdrifts::Wind{0.0f, -1.0f}, snowdrifts::seedOf("prontera"));
    float least = 9.0f, most = 0.0f;
    for (int x = 10; x < w - 10; ++x) {
        least = std::min(least, reachAt(f, w, x, 13));
        most = std::max(most, reachAt(f, w, x, 13));
    }
    CHECK(most > 0.95f);
    CHECK(least < most * 0.5f);
    const std::vector<float> other =
        snowdrifts::field(g, {}, snowdrifts::Wind{0.0f, -1.0f}, snowdrifts::seedOf("geffen"));
    int differ = 0;
    for (int x = 10; x < w - 10; ++x)
        differ += std::fabs(reachAt(other, w, x, 13) - reachAt(f, w, x, 13)) > 0.1f ? 1 : 0;
    CHECK(differ > 30);  // another map, other places
}

// 3.0.27-beta.53 (F105, TestHD 22.12, hu_fild01's north: a thin blue line on the snow all along the map's edge, gone
// with season_snowdrifts off): the files' last row is walked, the rock before it is not - a drift lay along the whole
// edge, a cell wide, cut by it. None by a map's edge (groundway::awayFromEdge), the drift of a wall that runs to it
// thinning away; the rock's other side as it was. A post's heap the same
TEST(snowdrifts_none_along_the_maps_edge) {
    const int w = 40, h = 40;
    groundway::Heights g = flat(w, h);
    for (int x = 0; x < w; ++x)
        for (int y = 30; y < h - 1; ++y) block(g, x, y, 0.0f);  // the rock, the frame's row north of it walked
    const std::vector<float> f = snowdrifts::field(g, {}, snowdrifts::Wind{}, 7);
    CHECK_EQ(f.size(), size_t(w) * size_t(h));
    float d = 0.0f, r = 0.0f, most = 0.0f, inner = 0.0f, third = 0.0f;
    for (int x = 0; x < w; ++x) {
        for (int y = h - 2; y < h; ++y) {
            snowdrifts::unpackPlace(at(f, w, x, y), d, r);
            most = std::max(most, r);
        }
        snowdrifts::unpackPlace(at(f, w, x, 29), d, r);
        if (x < 2) CHECK(r < 0.02f);  // the wall's own foot, by the west edge
        if (x >= 6 && x < w - 6) inner = x == 6 ? r : std::min(inner, r);
        if (x == 3) third = r;
        if (x == 5) CHECK(third > 0.05f && third < 0.6f * r);  // thinning away to it, not cut
    }
    CHECK(most < 0.02f);
    CHECK(inner > 0.2f);
    std::vector<float> heaps(size_t(w) * size_t(h), 0.0f);
    snowdrifts::addPosts(heaps, w, h, {{0.5f, 20.5f}, {20.5f, 39.5f}, {20.5f, 20.5f}}, snowdrifts::Wind{});
    CHECK(at(heaps, w, 0, 20) < 0.01f && at(heaps, w, 20, 39) < 0.01f);
    CHECK(at(heaps, w, 20, 20) > 0.9f);
}

// none on the paths trodden between the warps, none by an obstacle lying lower (water, a pit), none with no cells
TEST(snowdrifts_spare_the_paths_and_the_water) {
    const int w = 20, h = 20;
    groundway::Heights g = flat(w, h);
    for (int x = 2; x < 18; ++x) block(g, x, 10, 0.0f);
    std::vector<uint8_t> tread(size_t(w) * size_t(h), 0);
    for (int y = 0; y < h; ++y) tread[size_t(y) * size_t(w) + 6] = 255;  // a path north to south at x 6
    const std::vector<float> f = snowdrifts::field(g, tread, snowdrifts::Wind{0.0f, -1.0f}, 3);
    CHECK(reachAt(f, w, 6, 9) < 0.01f);
    CHECK(reachAt(f, w, 12, 9) > 0.2f);

    groundway::Heights lake = flat(w, h);
    for (int x = 2; x < 18; ++x) block(lake, x, 10, 6.0f);  // six units below the bank (up is -y)
    const std::vector<float> l = snowdrifts::field(lake, {}, snowdrifts::Wind{0.0f, -1.0f}, 3);
    for (int x = 4; x < 16; ++x) CHECK(reachAt(l, w, x, 9) == 0.0f && reachAt(l, w, x, 11) == 0.0f);

    CHECK(snowdrifts::field(groundway::Heights{}, {}, snowdrifts::Wind{}, 1).empty());
}

// a lamp post: tall and thin at its foot, standing; a wide block, a low stone, a lamp hanging over the ground are not
TEST(snowdrifts_find_the_posts_by_their_shape) {
    const auto box = [](float x0, float x1, float z0, float z1, float yTop, float yBottom, std::vector<float>& out) {
        for (float x : {x0, x1})
            for (float y : {yTop, yBottom})
                for (float z : {z0, z1}) out.insert(out.end(), {x, y, z});
    };
    std::vector<float> post, lamp, wide, low;
    box(10.0f, 12.0f, 20.0f, 22.0f, -20.0f, 0.0f, post);  // 2 x 2, 20 high, its foot at y 0
    box(10.0f, 12.0f, 20.0f, 22.0f, -20.0f, 0.0f, lamp);
    box(4.0f, 18.0f, 20.0f, 22.0f, -20.0f, -16.0f, lamp);  // its arms at the top, 14 across
    box(0.0f, 12.0f, 0.0f, 12.0f, -20.0f, 0.0f, wide);
    box(10.0f, 12.0f, 20.0f, 22.0f, -5.0f, 0.0f, low);
    snowdrifts::Foot foot;
    float lowest = 0.0f;
    CHECK(snowdrifts::postOf(post, foot, lowest));
    CHECK(std::fabs(foot.x - 11.0f) < 1e-4f && std::fabs(foot.z - 21.0f) < 1e-4f && std::fabs(lowest) < 1e-4f);
    CHECK(snowdrifts::postOf(lamp, foot, lowest));
    CHECK(std::fabs(foot.x - 11.0f) < 1e-4f);
    CHECK(!snowdrifts::postOf(wide, foot, lowest));
    CHECK(!snowdrifts::postOf(low, foot, lowest));
    CHECK(!snowdrifts::postOf({}, foot, lowest));
}

// a post's heap round its foot, its tail downwind
TEST(snowdrifts_heap_round_a_posts_foot) {
    const int w = 20, h = 20;
    std::vector<float> heaps(size_t(w) * size_t(h), 0.0f);
    snowdrifts::addPosts(heaps, w, h, {{10.5f, 10.5f}}, snowdrifts::Wind{1.0f, 0.0f});
    CHECK(at(heaps, w, 10, 10) > 0.8f);
    CHECK(at(heaps, w, 11, 10) > at(heaps, w, 9, 10) + 0.1f);  // downwind (east) more than before it
    CHECK(at(heaps, w, 10, 17) < 0.01f && at(heaps, w, 2, 10) < 0.01f);
    // .37 as the mock-up's: half a cell round, a tail of a cell or so - three cells downwind and two aside none
    CHECK(at(heaps, w, 13, 10) < 0.05f && at(heaps, w, 10, 12) < 0.05f && at(heaps, w, 10, 8) < 0.05f);
    CHECK(at(heaps, w, 12, 10) < 0.15f && at(heaps, w, 10, 11) < 0.15f);  // two downwind, one aside: little
    for (float v : heaps) CHECK(v >= 0.0f && v <= 1.0f);
    std::vector<float> two = heaps;
    snowdrifts::addPosts(two, w, h, {{10.5f, 10.5f}}, snowdrifts::Wind{1.0f, 0.0f});
    CHECK(std::fabs(at(two, w, 10, 10) - at(heaps, w, 10, 10)) < 1e-6f);  // the highest, not added up
    snowdrifts::addPosts(heaps, w, h, {{-50.0f, 3.0f}, {300.0f, 300.0f}}, snowdrifts::Wind{1.0f, 0.0f});  // off it
}

// the winter's height: none in March's thaw, half in December, all in February and in a snowfall
TEST(snowdrifts_stand_higher_as_the_winter_deepens) {
    CHECK(snowdrifts::heightBySnow(0.0f) == 0.0f);
    CHECK(snowdrifts::heightBySnow(0.15f) < 0.01f);
    CHECK(std::fabs(snowdrifts::heightBySnow(0.45f) - 0.5f) < 0.05f);
    CHECK(snowdrifts::heightBySnow(0.7f) > snowdrifts::heightBySnow(0.45f) + 0.15f);
    CHECK(snowdrifts::heightBySnow(0.8f) > 0.85f);
    CHECK(std::fabs(snowdrifts::heightBySnow(1.05f) - 1.0f) < 1e-4f);
}

// the card's cells four floats each: the trodden paths' two as they were, the drift, the posts' heaps
TEST(snowdrifts_ride_on_the_cells_texels) {
    const std::vector<float> trodden = {6.5f, -2.0f, 1.0f, -3.0f};  // two cells: a mark and a height each
    const std::vector<float> t = snowdrifts::texels(trodden, {0.25f, 0.75f});
    CHECK_EQ(t.size(), size_t(8));
    CHECK(t[0] == 6.5f && t[1] == -2.0f && t[2] == 0.25f && t[3] == 0.0f);
    CHECK(t[4] == 1.0f && t[5] == -3.0f && t[6] == 0.75f && t[7] == 0.0f);
    const std::vector<float> none = snowdrifts::texels(trodden, {0.5f});  // another size: no drifts
    CHECK(none.size() == 8 && none[2] == 0.0f && none[6] == 0.0f && none[4] == 1.0f);
    CHECK(snowdrifts::texels({}, {}).empty());
    std::vector<float> with = t;
    snowdrifts::putPosts(with, {0.0f, 0.5f});
    CHECK(with[3] == 0.0f && with[7] == 0.5f && with[6] == 0.75f);
    snowdrifts::putPosts(with, {1.0f});  // another size: left
    CHECK(with[3] == 0.0f && with[7] == 0.5f);
}

// ground_life_ps's numbers: each part its own box, the height by the slider and the winter, the road's kind
TEST(snowdrifts_tell_the_shader_their_look) {
    const snowdrifts::Wind wind{0.6f, -0.8f};
    const snowdrifts::Look off = snowdrifts::lookOf(false, false, false, 0, 100, 0.8f, wind);
    CHECK(off.walls == 0.0f && off.posts == 0.0f && off.ripples == 0.0f && off.road == 0.0f);
    const snowdrifts::Look all = snowdrifts::lookOf(true, true, true, 2, 100, 0.8f, wind);
    const float deep = snowdrifts::heightBySnow(0.8f);
    CHECK(std::fabs(all.walls - deep) < 1e-6f && std::fabs(all.posts - deep) < 1e-6f);
    CHECK(std::fabs(all.deep - deep) < 1e-6f);
    CHECK(all.ripples > 0.99f && all.road == 2.0f);
    CHECK(all.windX == 0.6f && all.windZ == -0.8f);
    const snowdrifts::Look twice = snowdrifts::lookOf(true, false, false, 1, 200, 0.8f, wind);
    CHECK(std::fabs(twice.walls - 2.0f * deep) < 1e-5f && twice.posts == 0.0f && twice.road == 1.0f);
    const snowdrifts::Look low = snowdrifts::lookOf(true, false, false, 0, 5, 0.8f, wind);  // the slider's least: 25
    CHECK(std::fabs(low.walls - 0.25f * deep) < 1e-5f);
    const snowdrifts::Look thaw = snowdrifts::lookOf(true, true, true, 1, 100, 0.1f, wind);  // March: none
    CHECK(thaw.walls == 0.0f && thaw.posts == 0.0f && thaw.ripples == 0.0f && thaw.road == 0.0f);
    CHECK(snowdrifts::lookOf(false, false, false, 7, 100, 0.8f, wind).road == 0.0f);  // not a kind
}

TEST(snowdrifts_are_told_once_their_cells_have_come) {
    const snowdrifts::Wind wind{0.6f, -0.8f};
    const snowdrifts::Look all = snowdrifts::lookOf(true, true, true, 1, 100, 0.8f, wind);
    CHECK(snowdrifts::toldOf(all, true, true) == 0);  // the cells not on the card yet: nothing told
    const int told = snowdrifts::toldOf(all, false, true);
    CHECK(told != 0);
    // the ripples alone (no cells wanted) told at once, not as the whole set
    const snowdrifts::Look ripples = snowdrifts::lookOf(false, false, true, 0, 100, 0.8f, wind);
    CHECK(snowdrifts::toldOf(ripples, false, true) != 0 && snowdrifts::toldOf(ripples, false, true) != told);
    // a deeper winter or a higher slider: the same telling; the sun coming known, another road kind: a new one
    CHECK(snowdrifts::toldOf(snowdrifts::lookOf(true, true, true, 1, 200, 0.6f, wind), false, true) == told);
    CHECK(snowdrifts::toldOf(all, false, false) != told);
    CHECK(snowdrifts::toldOf(snowdrifts::lookOf(true, true, true, 2, 100, 0.8f, wind), false, true) != told);
    // all off, or March's thaw: nothing
    CHECK(snowdrifts::toldOf(snowdrifts::lookOf(false, false, false, 0, 100, 0.8f, wind), false, true) == 0);
    CHECK(snowdrifts::toldOf(snowdrifts::lookOf(true, true, true, 1, 100, 0.1f, wind), false, true) == 0);
}

// 3.0.25-beta.44 (the owner 11.12 on the ripples a map showed with going a few seconds later, «прикольно» - «1»: a
// box of their own): the ripples over the packed snow of the roads and the paths too when chosen - with the ripples
// on and the snow lying alone; told again when it changes
TEST(snowdrifts_ripples_on_the_roads_too_when_chosen) {
    const snowdrifts::Wind wind{0.6f, -0.8f};
    CHECK_EQ(snowdrifts::lookOf(false, false, true, 0, 100, 0.8f, wind, true).roadRipples, 1.0f);
    CHECK_EQ(snowdrifts::lookOf(false, false, true, 0, 100, 0.8f, wind).roadRipples, 0.0f);         // not chosen
    CHECK_EQ(snowdrifts::lookOf(false, false, false, 0, 100, 0.8f, wind, true).roadRipples, 0.0f);  // no ripples
    CHECK_EQ(snowdrifts::lookOf(false, false, true, 0, 100, 0.1f, wind, true).roadRipples, 0.0f);   // March
    const snowdrifts::Look on = snowdrifts::lookOf(false, false, true, 0, 100, 0.8f, wind, true);
    const snowdrifts::Look off = snowdrifts::lookOf(false, false, true, 0, 100, 0.8f, wind);
    CHECK(snowdrifts::toldOf(on, false, true) != 0 && snowdrifts::toldOf(on, false, true) != snowdrifts::toldOf(off,
                                                                                                         false, true));
}

// 3.0.25-beta.44 («и 2»: nothing showing at a map's start and going): the ripples wait for the map's cells while the
// ways that leave them out are wanted (the roads, the paths, the drifts - none known till then), eased in with them;
// none wanted, or the cells failed: whole at once
TEST(snowdrifts_ripples_wait_for_the_maps_cells) {
    CHECK_EQ(snowdrifts::ripplesNow(1.0f, true, false, 0.0f), 0.0f);  // the cells not come yet
    CHECK(std::fabs(snowdrifts::ripplesNow(1.0f, true, false, 0.4f) - 0.4f) < 1e-6f);  // with the ways' easing
    CHECK_EQ(snowdrifts::ripplesNow(1.0f, true, false, 1.0f), 1.0f);
    CHECK_EQ(snowdrifts::ripplesNow(1.0f, false, false, 0.0f), 1.0f);  // no ways wanted: at once
    CHECK_EQ(snowdrifts::ripplesNow(1.0f, true, true, 0.0f), 1.0f);    // the cells failed: at once
    CHECK(std::fabs(snowdrifts::ripplesNow(0.5f, true, false, 0.5f) - 0.25f) < 1e-6f);  // their own share by it
    CHECK_EQ(snowdrifts::ripplesNow(0.0f, false, false, 1.0f), 0.0f);
    CHECK_EQ(snowdrifts::ripplesNow(1.0f, true, false, 3.0f), 1.0f);  // the easing past its end: whole
}
