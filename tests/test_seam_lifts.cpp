// The heights of the maps round ours (core/seam_lifts), 3.0.27-beta.59: yuno_fild07's castle bridge leaning 45 degrees,
// a cliff round Rachel - the dry land's medians know nothing of where two maps meet
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/gnd.hpp"
#include "core/seam_lifts.hpp"
#include "core/world_place.hpp"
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

const float kNone = std::nanf("");

seamlift::Body body(const char* map, const gnd::Ground& g, float dx, float dz, float lift = 0.0f, float level = kNone) {
    seamlift::Body b;
    b.map = map, b.g = &g, b.dx = dx, b.dz = dz, b.lift = lift, b.level = level;
    return b;
}

const seamlift::Seam* seam(const std::vector<seamlift::Seam>& seams, int p, int q) {
    for (const seamlift::Seam& s : seams)
        if (s.p == p && s.q == q) return &s;
    return nullptr;
}

// a seam of n pairs asking for `step`, `wet` more under water
seamlift::Seam seamAt(int p, int q, size_t n, float step, size_t wet = 0) {
    seamlift::Seam s;
    s.p = p, s.q = q, s.wet = wet;
    s.steps.assign(n, step);
    return s;
}

bool all(const std::vector<float>& v, float at) {
    return std::all_of(v.begin(), v.end(), [&](float x) { return std::fabs(x - at) < 0.01f; });
}

const gnd::Ground kAny = flat(1, 1, 0.0f);

std::vector<seamlift::Body> bodies(size_t n) { return std::vector<seamlift::Body>(n, body("any", kAny, 0.0f, 0.0f)); }

}  // namespace

// ours (20 x 20) at 0, A at 30 east of it, B at -10 north of A: ours|A asks for 30 up, A|B for 40 down; ours and B
// touch at a corner - no seam
TEST(seam_lifts_seams_where_they_meet) {
    const gnd::Ground ours = flat(20, 20, 0.0f), a = flat(20, 20, 30.0f), b = flat(20, 20, -10.0f);
    const std::vector<seamlift::Seam> seams =
        seamlift::seamsOf(ours, false, kNone, {body("a", a, 40.0f, 0.0f), body("b", b, 40.0f, 40.0f)});
    CHECK_EQ(seams.size(), size_t(2));
    const seamlift::Seam* oa = seam(seams, -1, 0);
    const seamlift::Seam* ab = seam(seams, 0, 1);
    CHECK(oa && oa->steps.size() == 20 && oa->wet == 0 && all(oa->steps, -30.0f));
    CHECK(ab && ab->steps.size() == 20 && ab->wet == 0 && all(ab->steps, 40.0f));
}

// the sea past the maps at 40 east of a next map (`seaAt`: our grid's cells): the ten rows of its lake at 5 behind its
// three columns of no ground are wet pairs with it, its dry shore asks for nothing; no sea there, or one of the ring's
// (the sea laid by them): none
TEST(seam_lifts_seams_with_the_sea) {
    const gnd::Ground ours = flat(20, 20, 0.0f);
    gnd::Ground a = flat(20, 20, 0.0f);
    for (int y = 0; y < 20; ++y)
        for (int x = 10; x < 20; ++x) {
            gnd::Cell& c = a.cells[size_t(y) * 20 + size_t(x)];
            if (y < 10)
                for (float& v : c.h) v = 15.0f;
            if (x >= 17) c.top = -1;
        }
    seamlift::Body next = body("a", a, 40.0f, 0.0f, 0.0f, 5.0f);
    next.next = true;
    const seamlift::SeaAt sea = [](int x, int) { return x >= 40 ? 40.0f : kNone; };
    const std::vector<seamlift::Seam> seams = seamlift::seamsOf(ours, false, kNone, {next}, sea);
    const seamlift::Seam* s = seam(seams, seamlift::kSea, 0);
    CHECK(s && s->wet == 10 && s->steps.empty() && std::fabs(s->level - 40.0f) < 0.01f);
    CHECK(seam(seams, -1, 0) != nullptr);
    CHECK(!seam(seamlift::seamsOf(ours, false, kNone, {next}), seamlift::kSea, 0));
    CHECK(!seam(seamlift::seamsOf(ours, false, kNone, {next}, [](int, int) { return kNone; }), seamlift::kSea, 0));
    next.next = false;
    CHECK(!seam(seamlift::seamsOf(ours, false, kNone, {next}, sea), seamlift::kSea, 0));
}

// a piece over ours: ours keeps its cells - the seam where A's own begin; its filler at the edge split off (3 columns
// no ground): behind it all the same; A's own no ground (left): none there
TEST(seam_lifts_seams_past_an_overlap_and_filler) {
    gnd::Ground ours = flat(20, 20, 0.0f);
    const gnd::Ground a = flat(20, 20, 30.0f);
    const std::vector<seamlift::Seam> over = seamlift::seamsOf(ours, false, kNone, {body("a", a, 20.0f, 0.0f)});
    CHECK(over.size() == 1 && over[0].p == -1 && over[0].q == 0 && over[0].steps.size() == 20);
    for (int y = 0; y < 20; ++y)
        for (int x = 17; x < 20; ++x) ours.cells[size_t(y) * 20 + size_t(x)].top = -1;
    const std::vector<seamlift::Seam> behind = seamlift::seamsOf(ours, false, kNone, {body("a", a, 40.0f, 0.0f)});
    CHECK(behind.size() == 1 && behind[0].steps.size() == 20);
    const std::vector<uint8_t> none(400, 1);
    seamlift::Body left = body("a", a, 40.0f, 0.0f);
    left.left = &none;
    CHECK(seamlift::seamsOf(ours, false, kNone, {left}).empty());
}

// over a gap of 16 ground cells they meet, over 17 they do not
TEST(seam_lifts_seams_over_a_gap) {
    const gnd::Ground ours = flat(20, 20, 0.0f), a = flat(20, 20, 30.0f);
    const std::vector<seamlift::Seam> near = seamlift::seamsOf(ours, false, kNone, {body("a", a, 72.0f, 0.0f)});
    CHECK(near.size() == 1 && near[0].steps.size() == 20);
    CHECK(seamlift::seamsOf(ours, false, kNone, {body("a", a, 74.0f, 0.0f)}).empty());
}

// a side's height the mean of its first four cells from the seam: A a row's step of 8 at the seam, 0 past it - 2
TEST(seam_lifts_a_sides_height) {
    const gnd::Ground ours = flat(20, 20, 0.0f);
    gnd::Ground a = flat(20, 20, 0.0f);
    for (int y = 0; y < 20; ++y)
        for (float& v : a.cells[size_t(y) * 20].h) v = 8.0f;
    const std::vector<seamlift::Seam> seams = seamlift::seamsOf(ours, false, kNone, {body("a", a, 40.0f, 0.0f)});
    CHECK(seams.size() == 1 && all(seams[0].steps, -2.0f));
}

// under water on both sides (ours at 5 over its bed at 20, A's at 15 over its at 40): its pairs wet; ours dry - A's
// water's surface against our ground
TEST(seam_lifts_seams_under_water) {
    const gnd::Ground bed = flat(20, 20, 20.0f), dry = flat(20, 20, 3.0f), a = flat(20, 20, 40.0f);
    const std::vector<seamlift::Body> lake = {body("a", a, 40.0f, 0.0f, 0.0f, 15.0f)};
    const std::vector<seamlift::Seam> wet = seamlift::seamsOf(bed, false, 5.0f, lake);
    CHECK(wet.size() == 1 && wet[0].wet == 20 && wet[0].steps.empty());
    const std::vector<seamlift::Seam> shore = seamlift::seamsOf(dry, false, 5.0f, lake);
    CHECK(shore.size() == 1 && shore[0].wet == 0 && shore[0].steps.size() == 20 && all(shore[0].steps, -12.0f));
}

// what hangs in the sky has no seams - nor does it take the cells of the maps under it
TEST(seam_lifts_no_seams_with_what_hangs) {
    const gnd::Ground ours = flat(20, 20, 0.0f), a = flat(20, 20, 30.0f), sky = flat(20, 20, -200.0f);
    seamlift::Body hung = body("sky", sky, 40.0f, 0.0f);
    hung.hung = true;
    const std::vector<seamlift::Seam> seams = seamlift::seamsOf(ours, false, kNone, {hung, body("a", a, 40.0f, 0.0f)});
    CHECK(seams.size() == 1 && seams[0].p == -1 && seams[0].q == 1 && seams[0].steps.size() == 20);
    CHECK(seamlift::seamsOf(ours, true, kNone, {body("a", a, 40.0f, 0.0f)}).empty());
}

// the warps between two of them, either way round: the ground at the one end and at the other (the middle one of
// those round it: a stone beside the road counts for nothing); one to a map not here for nothing
TEST(seam_lifts_the_portals) {
    gnd::Ground ours = flat(20, 20, 5.0f);
    const gnd::Ground a = flat(20, 20, 30.0f), b = flat(20, 20, -40.0f);
    for (float& v : ours.cells[size_t(9) * 20 + 18].h) v = -300.0f;
    const std::vector<worldplace::Link> warps = {{"ours", 38, 20, "a", 2, 20},
                                                 {"a", 1, 20, "ours", 36, 20},
                                                 {"b", 10, 1, "a", 10, 38},
                                                 {"ours", 4, 4, "far", 1, 1}};
    const std::vector<seamlift::Portal> p =
        seamlift::portalsOf("ours", ours, {body("a", a, 40.0f, 0.0f), body("b", b, 40.0f, 40.0f)}, warps);
    CHECK_EQ(p.size(), size_t(3));
    CHECK(p.size() == 3 && p[0].p == -1 && p[0].q == 0 && std::fabs(p[0].step + 25.0f) < 0.01f);
    CHECK(p.size() == 3 && p[1].p == -1 && p[1].q == 0 && std::fabs(p[1].step + 25.0f) < 0.01f);
    CHECK(p.size() == 3 && p[2].p == 0 && p[2].q == 1 && std::fabs(p[2].step - 70.0f) < 0.01f);
}

// a map lies where its seam asks for it, whatever height the medians gave it; no seam, no warp: where it was
TEST(seam_lifts_by_the_seam) {
    std::vector<seamlift::Body> b = bodies(2);
    b[0].lift = -80.0f, b[1].lift = 17.0f;
    const std::vector<float> d = seamlift::liftsOf(kNone, b, {seamAt(-1, 0, 200, 12.0f)}, {});
    CHECK(d.size() == 2 && std::fabs(d[0] - 12.0f) < 1.5f && d[1] == 17.0f);
}

// a cliff along a third of the seam: the most of it has it (the mean would lay it 72 off)
TEST(seam_lifts_a_cliff_does_not_pull_it_down) {
    seamlift::Seam s = seamAt(-1, 0, 140, 5.0f);
    s.steps.insert(s.steps.end(), 70, 220.0f);
    const std::vector<float> d = seamlift::liftsOf(kNone, bodies(1), {s}, {});
    CHECK(d.size() == 1 && d[0] > 0.0f && d[0] < 45.0f);
}

// a circle that does not close (ours|A 0, A|B 0, ours|B 90): what is left is shared by the three seams, those with
// ours the less
TEST(seam_lifts_a_circle_shared) {
    const std::vector<float> d = seamlift::liftsOf(
        kNone, bodies(2), {seamAt(-1, 0, 100, 0.0f), seamAt(0, 1, 100, 0.0f), seamAt(-1, 1, 100, 90.0f)}, {});
    CHECK(d.size() == 2 && d[0] > 10.0f && d[0] < 30.0f && d[1] > 60.0f && d[1] < 80.0f);
}

// the warps with ours weigh as much as 60 pairs of its seam: those at 0, the two warps at 40 - half way
TEST(seam_lifts_a_portal_weighs) {
    const std::vector<float> d =
        seamlift::liftsOf(kNone, bodies(1), {seamAt(-1, 0, 60, 0.0f)}, {{-1, 0, 40.0f}, {-1, 0, 40.0f}});
    CHECK(d.size() == 1 && std::fabs(d[0] - 20.0f) < 1.0f);
    // the only one there is: at its height
    const std::vector<float> alone = seamlift::liftsOf(kNone, bodies(1), {}, {{-1, 0, 40.0f}});
    CHECK(alone.size() == 1 && std::fabs(alone[0] - 40.0f) < 2.0f);
}

// waters that meet are one water, whatever the land beside them asks for - 20 off; 200 off they stay two
TEST(seam_lifts_waters_that_meet) {
    std::vector<seamlift::Body> b = bodies(1);
    b[0].level = 30.0f;
    const std::vector<float> one = seamlift::liftsOf(10.0f, b, {seamAt(-1, 0, 150, 0.0f, 30)}, {});
    CHECK(one.size() == 1 && one[0] == -20.0f);
    b[0].level = 210.0f;
    const std::vector<float> two = seamlift::liftsOf(10.0f, b, {seamAt(-1, 0, 400, 0.0f, 10)}, {});
    CHECK(two.size() == 1 && two[0] > -40.0f && two[0] < 0.0f);
}

// a next map's river running into the sea 30 under it over 30 cells: the sea's level, its short seam with ours 30
// off; its mouth of 3 cells 60 under, by a long seam: where its ground meets ours
TEST(seam_lifts_the_sea_past_the_maps) {
    std::vector<seamlift::Body> of = bodies(1);
    of[0].next = true, of[0].level = 10.0f;
    seamlift::Seam sea = seamAt(seamlift::kSea, 0, 0, 0.0f, 30);
    sea.level = 40.0f;
    const std::vector<float> one = seamlift::liftsOf(kNone, of, {sea, seamAt(-1, 0, 20, 0.0f)}, {});
    CHECK(std::fabs(one[0] - 30.0f) < 0.01f);
    sea.wet = 3, sea.level = 70.0f;
    const std::vector<float> mouth = seamlift::liftsOf(kNone, of, {sea, seamAt(-1, 0, 200, 0.0f)}, {});
    CHECK(std::fabs(mouth[0]) < 2.0f);
}

// a lake over three maps: one water all of it, and the land round them moves the three together (A|B's 8 apart as
// made, B|C's 4, no water of ours)
TEST(seam_lifts_a_lake_over_three) {
    std::vector<seamlift::Body> b = bodies(3);
    b[0].level = 0.0f, b[1].level = 8.0f, b[2].level = 12.0f;
    const std::vector<float> d = seamlift::liftsOf(
        kNone, b, {seamAt(-1, 0, 200, 50.0f), seamAt(0, 1, 40, 0.0f, 60), seamAt(1, 2, 40, 0.0f, 60)}, {});
    CHECK_EQ(d.size(), size_t(3));
    CHECK(d.size() == 3 && std::fabs(d[0] - d[1] - 8.0f) < 0.01f && std::fabs(d[1] - d[2] - 4.0f) < 0.01f);
    CHECK(d.size() == 3 && d[0] > 40.0f && d[0] < 55.0f);
}

// a town onto its copy (held) carries the ones beside it with it; its own height stays
TEST(seam_lifts_a_held_one_carries_the_others) {
    std::vector<seamlift::Body> b = bodies(3);
    b[0].held = true, b[0].lift = 83.5f;
    const std::vector<float> d = seamlift::liftsOf(kNone, b, {seamAt(0, 1, 200, 0.0f), seamAt(1, 2, 200, 0.0f)}, {});
    CHECK(d.size() == 3 && d[0] == 83.5f && d[1] > 78.0f && d[1] <= 83.5f && d[2] > 74.0f && d[2] <= d[1]);
}

// one hung in the sky: by its warps' ends when the others lie - it pulls none of them; with no warp where it was
TEST(seam_lifts_what_hangs_by_its_warps) {
    std::vector<seamlift::Body> b = bodies(2);
    b[1].hung = true, b[1].lift = 7.0f;
    const std::vector<seamlift::Seam> by = {seamAt(-1, 0, 200, 20.0f)};
    const std::vector<float> alone = seamlift::liftsOf(kNone, b, by, {});
    const std::vector<float> d = seamlift::liftsOf(kNone, b, by, {{0, 1, -60.0f}, {0, 1, -62.0f}, {0, 1, 300.0f}});
    CHECK(alone.size() == 2 && alone[1] == 7.0f);
    CHECK(d.size() == 2 && d[0] == alone[0] && std::fabs(d[1] - (d[0] - 60.0f)) < 0.01f);
}

// the whole of it: A a field at 100 as made, its warp's ends and its seam with ours at one height, its lift by the
// medians -20 - laid 100 up; the same with nothing by ours: as it was
TEST(seam_lifts_lay) {
    const gnd::Ground ours = flat(20, 20, 0.0f), a = flat(20, 20, 100.0f);
    const std::vector<float> d = seamlift::lay("ours", ours, false, kNone, {body("a", a, 40.0f, 0.0f, -20.0f)},
                                               {{"ours", 38, 20, "a", 2, 20}});
    CHECK(d.size() == 1 && std::fabs(d[0] + 100.0f) < 3.0f);
    CHECK(seamlift::lay("ours", ours, false, kNone, {}, {}).empty());
    const std::vector<float> off = seamlift::lay("ours", ours, false, kNone, {body("a", a, 400.0f, 0.0f, -20.0f)}, {});
    CHECK(off.size() == 1 && off[0] == -20.0f);
}
