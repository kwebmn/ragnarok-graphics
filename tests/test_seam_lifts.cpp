// 3.0.27-beta.20 (the owner 17.12 «похоже там какаято проблема с высотами и склейкой»; the check of .19 on TestHD:
// from moc_fild12 Morocc onto its copy 83.5 lower than the medians had it, moc_fild19 beside it left - a cliff of 30
// its oasis kept): a town's change of height onto its copy carried on to the maps beside it over their seams
#include <cmath>
#include <string>
#include <vector>

#include "core/gnd.hpp"
#include "core/near_ring.hpp"
#include "core/seam_lifts.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// a w x h ground (zoom 10) flat at y
gnd::Ground flat(int w, int h, float y) {
    gnd::Ground g;
    g.width = w, g.height = h, g.zoom = 10.0f;
    g.textures = {"grass.bmp"};
    g.lightmaps.push_back(gnd::Lightmap{});
    g.surfaces.push_back(gnd::Surface{});
    for (int k = 0; k < w * h; ++k) {
        gnd::Cell c;
        for (float& v : c.h) v = y;
        c.top = 0;
        g.cells.push_back(c);
    }
    return g;
}

const seamlift::Seam* seam(const std::vector<seamlift::Seam>& seams, int p, int q) {
    for (const seamlift::Seam& s : seams)
        if (s.p == p && s.q == q) return &s;
    return nullptr;
}

const float kNone = std::nanf("");

}  // namespace

// ours (20 x 20), A east of it, B north of A: ours|A and A|B 20 pairs each; ours and B touch at a corner - no seam
TEST(seam_lifts_seams_where_they_meet) {
    const gnd::Ground ours = flat(20, 20, 0.0f), a = flat(20, 20, 30.0f), b = flat(20, 20, -10.0f);
    const std::vector<seamlift::Seam> seams =
        seamlift::seamsOf(ours, {{&a, 40.0f, 0.0f, 0.0f}, {&b, 40.0f, 40.0f, 0.0f}}, kNone, {kNone, kNone});
    CHECK_EQ(seams.size(), size_t(2));
    const seamlift::Seam* oa = seam(seams, -1, 0);
    const seamlift::Seam* ab = seam(seams, 0, 1);
    CHECK(oa && oa->pairs == 20 && oa->wet == 0);
    CHECK(ab && ab->pairs == 20 && ab->wet == 0);
    CHECK(!seam(seams, -1, 1));
}

// a piece over ours: ours keeps its cells - the seam where A's own begin (its first 10 columns under ours)
TEST(seam_lifts_seams_past_an_overlap) {
    const gnd::Ground ours = flat(20, 20, 0.0f), a = flat(20, 20, 30.0f);
    const std::vector<seamlift::Seam> seams = seamlift::seamsOf(ours, {{&a, 20.0f, 0.0f, 0.0f}}, kNone, {kNone});
    CHECK(seams.size() == 1 && seams[0].p == -1 && seams[0].q == 0 && seams[0].pairs == 20);
}

// our edge's filler split off (its last 3 columns no ground): the seam behind it all the same
TEST(seam_lifts_seams_past_our_filler) {
    gnd::Ground ours = flat(20, 20, 0.0f);
    for (int y = 0; y < 20; ++y)
        for (int x = 17; x < 20; ++x) ours.cells[size_t(y) * 20 + size_t(x)].top = -1;
    const gnd::Ground a = flat(20, 20, 30.0f);
    const std::vector<seamlift::Seam> seams = seamlift::seamsOf(ours, {{&a, 40.0f, 0.0f, 0.0f}}, kNone, {kNone});
    CHECK(seams.size() == 1 && seams[0].pairs == 20);
}

// a seam under water on both sides (ours at 5 over its bed at 20, A's at 15 over its at 40 - its lift counted:
// lifted 30 up, A's bed at 10 is dry) - its pairs wet
TEST(seam_lifts_seams_wet_on_both_sides) {
    const gnd::Ground ours = flat(20, 20, 20.0f), a = flat(20, 20, 40.0f);
    const std::vector<seamlift::Seam> wet = seamlift::seamsOf(ours, {{&a, 40.0f, 0.0f, 0.0f}}, 5.0f, {15.0f});
    CHECK(wet.size() == 1 && wet[0].wet == 20);
    const std::vector<seamlift::Seam> dry = seamlift::seamsOf(ours, {{&a, 40.0f, 0.0f, -30.0f}}, 5.0f, {15.0f});
    CHECK(dry.size() == 1 && dry[0].wet == 0);
}

// A (a town onto its copy) moved 30: B beside it alone goes with it; ours stays
TEST(seam_lifts_spread_to_the_one_beside) {
    const std::vector<seamlift::Seam> seams = {{-1, 0, 20, 0}, {0, 1, 20, 0}};
    const std::vector<float> d = seamlift::spread(seams, {30.0f, 0.0f}, {1, 0}, 0.001f);
    CHECK(d.size() == 2 && d[0] == 0.0f && std::fabs(d[1] - 30.0f) < 0.01f);
}

// B by ours (60 pairs) and by A moved 40 (20 pairs): 3 to 1 - 10
TEST(seam_lifts_spread_by_the_seams_lengths) {
    const std::vector<seamlift::Seam> seams = {{-1, 1, 60, 0}, {0, 1, 20, 0}};
    const std::vector<float> d = seamlift::spread(seams, {40.0f, 0.0f}, {1, 0}, 0.001f);
    CHECK(d.size() == 2 && std::fabs(d[1] - 10.0f) < 0.01f);
}

// water weighs kWetWeight times (flat, no seam eases it): the 20 pairs with A wet - 8 x 20 to 60: 29.1
TEST(seam_lifts_spread_water_weighs_more) {
    const std::vector<seamlift::Seam> seams = {{-1, 1, 60, 0}, {0, 1, 20, 20}};
    const std::vector<float> d = seamlift::spread(seams, {40.0f, 0.0f}, {1, 0}, 0.001f);
    CHECK(d.size() == 2 && std::fabs(d[1] - 160.0f * 40.0f / 220.0f) < 0.05f);
}

// a chain: A moved 30, B beside A, C beside B and ours - B between them, C nearer ours
TEST(seam_lifts_spread_along_a_chain) {
    const std::vector<seamlift::Seam> seams = {{0, 1, 20, 0}, {1, 2, 20, 0}, {-1, 2, 20, 0}};
    const std::vector<float> d = seamlift::spread(seams, {30.0f, 0.0f, 0.0f}, {1, 0, 0}, 0.001f);
    CHECK(d.size() == 3 && std::fabs(d[1] - 20.0f) < 0.01f && std::fabs(d[2] - 10.0f) < 0.01f);
}

// no seam: stays; the prior pulls toward its place: a seam of 4 pairs to A moved 30, prior 4 - halfway; a held one
// moved nothing (a map hung in the sky) holds those by it
TEST(seam_lifts_spread_the_prior) {
    const std::vector<float> none = seamlift::spread({{-1, 0, 20, 0}}, {0.0f, 0.0f, 0.0f}, {}, 4.0f);
    CHECK(none.size() == 3 && none[0] == 0.0f && none[1] == 0.0f && none[2] == 0.0f);
    const std::vector<float> half = seamlift::spread({{0, 1, 4, 0}}, {30.0f, 0.0f}, {1, 0}, 4.0f);
    CHECK(half.size() == 2 && std::fabs(half[1] - 15.0f) < 0.01f);
    const std::vector<float> hung = seamlift::spread({{0, 1, 20, 0}, {1, 2, 20, 0}}, {30.0f, 0.0f, 0.0f}, {1, 0, 1},
                                                     0.001f);
    CHECK(hung.size() == 3 && std::fabs(hung[1] - 15.0f) < 0.01f && hung[2] == 0.0f);
}

// 3.0.27-beta.26 (moc_fild12 on TestHD 17.12: moc_fild17's sea at ours, 7.0, lifted 9.7 with Morocc - its water off
// ours, our frame laid over it, its beach under the frame's water): a sea's map one sea with ours - its water at ours
// within kOneSea, the near ring's rule of .73 for leaving it its own - held where it is; none known: not one sea
TEST(seam_lifts_a_sea_at_ours_one_sea) {
    CHECK(seamlift::oneSea(7.0f, 7.0f));
    CHECK(seamlift::oneSea(7.0f, 7.9f));
    CHECK(seamlift::oneSea(7.0f, 6.1f));
    CHECK(!seamlift::oneSea(7.0f, 12.1f));
    CHECK(!seamlift::oneSea(7.0f, std::nanf("")));
    CHECK(!seamlift::oneSea(std::nanf(""), 7.0f));
    // moc_fild12's case: Morocc (0) moved 83.5; moc_fild11 (1) by it and by moc_fild17 (2), moc_fild17 by ours -
    // held, it stays and moc_fild11 goes less far
    const std::vector<seamlift::Seam> seams = {{0, 1, 32, 0}, {1, 2, 167, 0}, {-1, 2, 35, 0}, {-1, 1, 224, 0}};
    const std::vector<float> free = seamlift::spread(seams, {83.5f, 0.0f, 0.0f}, {1, 0, 0});
    const std::vector<float> one = seamlift::spread(seams, {83.5f, 0.0f, 0.0f}, {1, 0, 1});
    CHECK(free.size() == 3 && free[2] > 1.0f);
    CHECK(one.size() == 3 && one[2] == 0.0f && one[1] > 0.0f && one[1] < free[1]);
}
