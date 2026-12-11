#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "core/snowdrifts.hpp"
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

// a drift's shape as the approved mock-up's (3.0.25-beta.37: the .36 check over the MCP 11.12 - three cells downwind
// still deep, two or three times the mock-up's, white and flat): a wedge from the obstacle's face, about two thirds
// of it in the next cell downwind, a little in the second, none in the third; a third of it in the cell before it
TEST(snowdrifts_heap_a_cell_or_so_from_the_face_as_the_mock_up) {
    CHECK(snowdrifts::heapOf(0.5f, 0.0f) > 0.99f);  // the obstacle's face
    CHECK(snowdrifts::heapOf(1.0f, 0.0f) > 0.55f && snowdrifts::heapOf(1.0f, 0.0f) < 0.8f);  // the next cell downwind
    CHECK(snowdrifts::heapOf(2.0f, 0.0f) > 0.05f && snowdrifts::heapOf(2.0f, 0.0f) < 0.25f);
    CHECK(snowdrifts::heapOf(3.0f, 0.0f) < 0.01f);  // three cells downwind: gone
    CHECK(snowdrifts::heapOf(-1.0f, 0.0f) > 0.1f && snowdrifts::heapOf(-1.0f, 0.0f) < 0.4f);  // the cell before it
    CHECK(snowdrifts::heapOf(-2.0f, 0.0f) < 0.01f);
    CHECK(snowdrifts::heapOf(1.0f, 0.0f) > snowdrifts::heapOf(-1.0f, 0.0f) * 2.0f);
    CHECK(snowdrifts::heapOf(0.0f, 1.0f) < 0.2f);  // to the side of the wind
}

// a wall across the wind: deeper on its lee side than before it, nothing far off, its own cells on the edge carrying
// the drift at their foot
TEST(snowdrifts_lie_by_a_wall_deeper_on_its_lee_side) {
    const int w = 40, h = 30;
    groundway::Heights g = flat(w, h);
    for (int x = 5; x < 35; ++x) block(g, x, 15, 0.0f);
    const snowdrifts::Wind south{0.0f, -1.0f};  // toward -y: the lee side is y < 15
    const std::vector<float> f = snowdrifts::field(g, {}, south, 7);
    CHECK_EQ(f.size(), size_t(w) * size_t(h));
    int deeper = 0;
    for (int x = 10; x < 30; ++x) {
        CHECK(at(f, w, x, 14) > at(f, w, x, 16) * 1.5f);  // the next cell either side (the place's own variety
                                                           // between them)
        deeper += at(f, w, x, 13) > at(f, w, x, 17) ? 1 : 0;
        CHECK(at(f, w, x, 12) < 0.05f && at(f, w, x, 18) < 0.05f);  // three cells off: the softening's spill (.37)
        CHECK(at(f, w, x, 3) < 0.05f);  // twelve cells off
        CHECK(at(f, w, x, 15) + 1e-6f >= std::max(at(f, w, x, 14), at(f, w, x, 16)));  // the wall's foot
    }
    CHECK_EQ(deeper, 20);
    for (float v : f) CHECK(v >= 0.0f && v <= 1.0f);
}

// «где-то много, где-то мало»: along a long wall the drift deep in some places and slight in others
TEST(snowdrifts_vary_by_place) {
    const int w = 220, h = 12;
    groundway::Heights g = flat(w, h);
    for (int x = 0; x < w; ++x) block(g, x, 8, 0.0f);
    const std::vector<float> f =
        snowdrifts::field(g, {}, snowdrifts::Wind{0.0f, -1.0f}, snowdrifts::seedOf("prontera"));
    float least = 1.0f, most = 0.0f;
    for (int x = 10; x < w - 10; ++x) {
        least = std::min(least, at(f, w, x, 7));
        most = std::max(most, at(f, w, x, 7));
    }
    CHECK(most > 0.45f);  // .37: two thirds of a drift in the next cell at most
    CHECK(least < most * 0.35f);
    const std::vector<float> other =
        snowdrifts::field(g, {}, snowdrifts::Wind{0.0f, -1.0f}, snowdrifts::seedOf("geffen"));
    int differ = 0;
    for (int x = 10; x < w - 10; ++x) differ += std::fabs(at(other, w, x, 7) - at(f, w, x, 7)) > 0.1f ? 1 : 0;
    CHECK(differ > 30);  // another map, other places
}

// none on the paths trodden between the warps, none by an obstacle lying lower (water, a pit), none with no cells
TEST(snowdrifts_spare_the_paths_and_the_water) {
    const int w = 20, h = 20;
    groundway::Heights g = flat(w, h);
    for (int x = 2; x < 18; ++x) block(g, x, 10, 0.0f);
    std::vector<uint8_t> tread(size_t(w) * size_t(h), 0);
    for (int y = 0; y < h; ++y) tread[size_t(y) * size_t(w) + 6] = 255;  // a path north to south at x 6
    const std::vector<float> f = snowdrifts::field(g, tread, snowdrifts::Wind{0.0f, -1.0f}, 3);
    CHECK(at(f, w, 6, 9) < 0.01f);
    CHECK(at(f, w, 12, 9) > at(f, w, 6, 9) + 0.05f);

    groundway::Heights lake = flat(w, h);
    for (int x = 2; x < 18; ++x) block(lake, x, 10, 6.0f);  // six units below the bank (up is -y)
    const std::vector<float> l = snowdrifts::field(lake, {}, snowdrifts::Wind{0.0f, -1.0f}, 3);
    for (int x = 4; x < 16; ++x) CHECK(at(l, w, x, 9) < 0.01f && at(l, w, x, 11) < 0.01f);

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
