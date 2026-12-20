// 3.0.27-beta.19 (the owner 17.12 «посмотри склейку по мсп, там проблемы»: from gef_fild07 in 3D Geffen's west gate
// a cliff over the field, its walls 10 cells short of the field's painted copy of them): a town by a field placed onto
// the field's copy of it - the twins of its models there, one offset and one height for them all
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "core/gnd.hpp"
#include "core/twin_fit.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// a small fixed run of numbers 0..1 (no two test runs apart)
struct Run {
    uint32_t s = 12345u;
    float next() {
        s = s * 1664525u + 1013904223u;
        return float(s >> 8) / float(1u << 24);
    }
};

// a town of 40 models of 5 files over 600 x 600 units, heights -40..0; and 30 trees
std::vector<twinfit::Model> townOf(Run& r) {
    const char* files[] = {"wall_a", "tower", "house1", "house2", "gate"};
    std::vector<twinfit::Model> t;
    for (int k = 0; k < 40; ++k)
        t.push_back({files[k % 5], r.next() * 600.0f - 300.0f, -40.0f * r.next(), r.next() * 600.0f - 300.0f});
    for (int k = 0; k < 30; ++k)
        t.push_back({"tree", r.next() * 600.0f - 300.0f, -10.0f * r.next(), r.next() * 600.0f - 300.0f});
    return t;
}

// a field's copies of the town's first `n` models (placed at townX, townZ from it) moved by (ox, oz), dy lower (+y);
// heights `spread` apart one by one when given; and 60 trees of its own about
std::vector<twinfit::Model> fieldOf(Run& r, const std::vector<twinfit::Model>& town, int n, float townX, float townZ,
                                    float ox, float oz, float dy, float spread = 0.0f) {
    std::vector<twinfit::Model> f;
    for (int k = 0; k < n; ++k) {
        const twinfit::Model& t = town[size_t(k)];
        f.push_back({t.key, t.x + townX + ox, t.y + dy + spread * float(k % 7), t.z + townZ + oz});
    }
    for (int k = 0; k < 60; ++k)
        f.push_back(
            {"tree", townX + r.next() * 1400.0f - 700.0f, -10.0f * r.next(), townZ + r.next() * 1400.0f - 700.0f});
    return f;
}

}  // namespace

TEST(twin_fit_finds_the_copy) {
    Run r;
    const std::vector<twinfit::Model> town = townOf(r);
    // the town placed 900 east of the field's middle; its copy 45 further east, 20 south, 10 lower (Geffen's 10 cells)
    const std::vector<twinfit::Model> field = fieldOf(r, town, 20, 900.0f, 0.0f, 45.0f, -20.0f, 10.0f);
    const twinfit::Fit f = twinfit::fit(field, town, 900.0f, 0.0f);
    CHECK(f.found);
    CHECK(std::fabs(f.dx - 45.0f) < 0.01f);
    CHECK(std::fabs(f.dz + 20.0f) < 0.01f);
    CHECK(std::fabs(f.dy - 10.0f) < 0.01f);
    CHECK(f.twins >= size_t(20) && f.twins <= size_t(22));  // a tree or two of theirs there by chance
    CHECK(f.files >= size_t(5));
    CHECK(f.level >= size_t(20));
}

// the town's place from a field to its west (the town ours: the field's middle west of it, the town's from the field's
// east): as the field ours, the offset the town's from the field's
TEST(twin_fit_from_the_town) {
    Run r;
    const std::vector<twinfit::Model> town = townOf(r);
    const std::vector<twinfit::Model> field = fieldOf(r, town, 16, -880.0f, 30.0f, -35.0f, 10.0f, -25.0f);
    const twinfit::Fit f = twinfit::fit(field, town, -880.0f, 30.0f);
    CHECK(f.found);
    CHECK(std::fabs(f.dx + 35.0f) < 0.01f && std::fabs(f.dz - 10.0f) < 0.01f && std::fabs(f.dy + 25.0f) < 0.01f);
    CHECK(f.twins >= size_t(16) && f.twins <= size_t(18));
}

// too few twins (a few props of the same files by chance): none
TEST(twin_fit_too_few_twins) {
    Run r;
    const std::vector<twinfit::Model> town = townOf(r);
    const std::vector<twinfit::Model> field = fieldOf(r, town, 6, 900.0f, 0.0f, 45.0f, -20.0f, 10.0f);
    const twinfit::Fit f = twinfit::fit(field, town, 900.0f, 0.0f);
    CHECK(!f.found);
    CHECK(f.twins >= size_t(6) && f.twins < twinfit::kTwins);
}

// twins at one offset but no one height (not a copy laid as one): none
TEST(twin_fit_heights_scattered) {
    Run r;
    const std::vector<twinfit::Model> town = townOf(r);
    const std::vector<twinfit::Model> field = fieldOf(r, town, 20, 900.0f, 0.0f, 45.0f, -20.0f, 10.0f, 6.0f);
    const twinfit::Fit f = twinfit::fit(field, town, 900.0f, 0.0f);
    CHECK(!f.found);
    CHECK(f.twins >= size_t(20));
    CHECK(f.level < size_t(15));
}

// a copy further than kMost from where the town is placed (another of its copies, or by chance): left as it is
TEST(twin_fit_too_far) {
    Run r;
    const std::vector<twinfit::Model> town = townOf(r);
    const std::vector<twinfit::Model> field = fieldOf(r, town, 20, 900.0f, 0.0f, 300.0f, 0.0f, 10.0f);
    const twinfit::Fit f = twinfit::fit(field, town, 900.0f, 0.0f);
    CHECK(!f.found);
    CHECK(f.twins >= size_t(20));
}

// no file of the town's in the field but trees: none
TEST(twin_fit_no_copy) {
    Run r;
    const std::vector<twinfit::Model> town = townOf(r);
    const std::vector<twinfit::Model> field = fieldOf(r, town, 0, 900.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    const twinfit::Fit f = twinfit::fit(field, town, 900.0f, 0.0f);
    CHECK(!f.found);
    CHECK(f.twins < twinfit::kTwins);
}

// a copy of a wall of two pieces again and again (Prontera's by its fields): a short way off taken, a long one (a piece
// or two along the wall) a guess - left; of one piece none
TEST(twin_fit_few_files_a_short_way_alone) {
    std::vector<twinfit::Model> town;
    for (int k = 0; k < 14; ++k) town.push_back({"wall", 200.0f, -20.0f, -260.0f + 40.0f * float(k)});
    town.push_back({"tower", 200.0f, -30.0f, -300.0f});
    town.push_back({"tower", 200.0f, -30.0f, 300.0f});
    const auto copyAt = [&town](float ox, float oz, bool towers) {
        std::vector<twinfit::Model> f;
        for (const twinfit::Model& t : town)
            if (towers || t.key == "wall") f.push_back({t.key, t.x - 900.0f + ox, t.y + 5.0f, t.z + oz});
        return f;
    };
    twinfit::Fit f = twinfit::fit(copyAt(40.0f, 0.0f, true), town, -900.0f, 0.0f);
    CHECK(f.found && std::fabs(f.dx - 40.0f) < 0.01f && f.files == size_t(2));
    f = twinfit::fit(copyAt(-35.0f, 100.0f, true), town, -900.0f, 0.0f);
    CHECK(!f.found && f.twins >= twinfit::kTwins);  // 20 cells off: further than kMostFew
    f = twinfit::fit(copyAt(40.0f, 0.0f, false), town, -900.0f, 0.0f);
    CHECK(!f.found && f.files == size_t(1));
}

// 3.0.27-beta.42 (R-B5FYPU, the owner on pay_fild01 20.12 «мост порезаный»: the field's bridge ending over the river at
// its edge, Payon's bank 4-5 cells past it - the landing rule put Payon 32 GAT cells south of the field's copy of its
// bridge): a town by a field placed by its bridge - the field's models standing over its water with twins in the town
// (the same file and turn, the scale aside); pay_fild01's two spans (다리.rsm, turned 90, z 860 and 960, y 20) and
// Payon's (z -849.9 and -749.9, y -1; the north one mirrored) with Payon placed by the landing rule at (810, 1550)
namespace {

twinfit::Model turned(const std::string& key, float x, float y, float z, float turn) {
    twinfit::Model m{key, x, y, z};
    m.turn[1] = turn;
    return m;
}

}  // namespace

TEST(twin_bridge_fit_by_the_spans) {
    const std::vector<twinfit::Model> field = {turned("bridge", 670.0f, 20.0f, 960.0f, 90.0f),
                                               turned("bridge", 670.0f, 20.0f, 860.0f, 90.0f)};
    const std::vector<twinfit::Model> town = {turned("bridge", -140.0f, -1.0f, -749.9f, 90.0f),
                                              turned("bridge", -140.0f, -1.0f, -849.9f, 90.0f),
                                              turned("tree", 300.0f, -60.0f, 200.0f, 0.0f)};
    const twinfit::Fit f = twinfit::bridgeFit(field, town, 810.0f, 1550.0f);
    CHECK(f.found);
    CHECK(std::fabs(f.dx) < 0.01f);
    CHECK(std::fabs(f.dz - 159.9f) < 0.01f);  // Payon 32 GAT cells north onto the field's spans
    CHECK(std::fabs(f.dy - 21.0f) < 0.01f);
    CHECK_EQ(f.twins, size_t(2));
    CHECK_EQ(f.files, size_t(1));
}

// a span alone (one twin), the twins turned another way, or at two heights: not a bridge of both
TEST(twin_bridge_fit_needs_two_twins_one_turn_one_height) {
    const std::vector<twinfit::Model> town = {turned("bridge", -140.0f, -1.0f, -749.9f, 90.0f),
                                              turned("bridge", -140.0f, -1.0f, -849.9f, 90.0f)};
    CHECK(!twinfit::bridgeFit({turned("bridge", 670.0f, 20.0f, 960.0f, 90.0f)}, town, 810.0f, 1550.0f).found);
    const twinfit::Fit across = twinfit::bridgeFit({turned("bridge", 670.0f, 20.0f, 960.0f, 0.0f),
                                                    turned("bridge", 670.0f, 20.0f, 860.0f, 0.0f)},
                                                   town, 810.0f, 1550.0f);
    CHECK(!across.found && across.twins == size_t(0));
    // a turn a whole round apart (450 and 90, -270 and 90) the same
    const twinfit::Fit round = twinfit::bridgeFit({turned("bridge", 670.0f, 20.0f, 960.0f, 450.0f),
                                                   turned("bridge", 670.0f, 20.0f, 860.0f, -270.0f)},
                                                  town, 810.0f, 1550.0f);
    CHECK(round.found && std::fabs(round.dz - 159.9f) < 0.01f);
    const twinfit::Fit apart = twinfit::bridgeFit({turned("bridge", 670.0f, 20.0f, 960.0f, 90.0f),
                                                   turned("bridge", 670.0f, 45.0f, 860.0f, 90.0f)},
                                                  town, 810.0f, 1550.0f);
    CHECK(!apart.found && apart.twins == size_t(2));
}

// two offsets with as many twins (a row of posts: which pair is the bridge?) - a guess, none; too far - none
TEST(twin_bridge_fit_not_a_guess) {
    std::vector<twinfit::Model> town, field;
    for (int k = 0; k < 3; ++k) {
        town.push_back(turned("post", 0.0f, 0.0f, 100.0f * float(k), 0.0f));
        field.push_back(turned("post", 500.0f, 10.0f, 100.0f * float(k) + 40.0f, 0.0f));
    }
    // three twins at +40, two at -60 and at +140: the best alone
    twinfit::Fit f = twinfit::bridgeFit(field, town, 500.0f, 0.0f);
    CHECK(f.found && f.twins == size_t(3) && std::fabs(f.dz - 40.0f) < 0.01f);
    // two posts of each: +40 twice, -60 and +140 once - found
    field.pop_back(), town.pop_back();
    f = twinfit::bridgeFit(field, town, 500.0f, 0.0f);
    CHECK(f.found && f.twins == size_t(2) && std::fabs(f.dz - 40.0f) < 0.01f);
    // the town's third post again: +40 twice, -60 twice - the same count, a guess
    town.push_back(turned("post", 0.0f, 0.0f, 200.0f, 0.0f));
    f = twinfit::bridgeFit(field, town, 500.0f, 0.0f);
    CHECK(!f.found && f.twins == size_t(2));
    f = twinfit::bridgeFit({turned("bridge", 670.0f, 20.0f, 960.0f, 90.0f),
                            turned("bridge", 670.0f, 20.0f, 860.0f, 90.0f)},
                           {turned("bridge", -140.0f, -1.0f, -749.9f, 90.0f),
                            turned("bridge", -140.0f, -1.0f, -849.9f, 90.0f)},
                           810.0f, 1050.0f);  // 660 off: further than kReach
    CHECK(!f.found);
}

// the field's models over its water: its cell there (+y down) deeper than the water's level
TEST(twin_over_water) {
    gnd::Ground g;
    g.width = 4, g.height = 4, g.zoom = 10.0f;
    gnd::Cell dry;
    for (float& v : dry.h) v = 0.0f;
    dry.top = 0;
    g.cells.assign(16, dry);
    for (float& v : g.cells[size_t(2) * 4 + 1].h) v = 20.0f;  // cell (1, 2): a river's bed 20 under the ground
    g.cells[size_t(3) * 4 + 3].top = -1;                        // cell (3, 3): no ground
    for (float& v : g.cells[size_t(3) * 4 + 3].h) v = 20.0f;
    CHECK(twinfit::overWater(g, 10.0f, -5.0f, 5.0f));    // x -5: cell 1, z 5: row 2
    CHECK(!twinfit::overWater(g, 10.0f, 5.0f, 5.0f));    // cell (2, 2): dry
    CHECK(!twinfit::overWater(g, 25.0f, -5.0f, 5.0f));   // the water's level under the bed
    CHECK(!twinfit::overWater(g, 10.0f, 15.0f, 15.0f));  // no ground there
    CHECK(!twinfit::overWater(g, 10.0f, 25.0f, 5.0f));   // off the ground
}
