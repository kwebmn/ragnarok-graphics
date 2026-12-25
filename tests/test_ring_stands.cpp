// 3.0.27-beta.55 (TestHD 23.12; Geffen's town wall sunk to its battlements from the fields round it): the neighbours'
// models go with the ground they stand on (core/ring_stands)
#include <algorithm>
#include <cmath>
#include <vector>

#include "core/ring_stands.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

gnd::Ground flat(int w, int h, float y) {
    gnd::Ground g;
    g.width = w, g.height = h, g.zoom = 10.0f;
    g.textures = {"grass.bmp"};
    g.lightmaps.push_back({});
    gnd::Surface s;
    s.texture = 0, s.lightmap = 0;
    g.surfaces.push_back(s);
    gnd::Cell c;
    for (float& v : c.h) v = y;
    c.top = 0;
    g.cells.assign(size_t(w) * size_t(h), c);
    return g;
}

constexpr float kLift = 7.0f;

// ours 20 x 20, a town of 60 x 20 east of it lifted by 7: its floor at 0, from its column 30 on the land behind it 40
// higher (up is -y), a step between
struct Town {
    gnd::Ground ours = flat(20, 20, 0.0f), g = flat(60, 20, 0.0f);
    nearring::Merged m;
    ringslopes::Heights makers;
    ringstands::Place place;
    std::vector<rsw::Model> models;
    std::vector<const rsm::Model*> files;
    std::vector<float> given;
    Town() : Town(0, 29) {}
    explicit Town(int lowFrom, int lowTo) {  // its low columns, the others 40 higher
        for (int y = 0; y < 20; ++y)
            for (int x = 0; x < 60; ++x)
                for (float& v : g.cells[size_t(y) * 60 + size_t(x)].h) v = x >= lowFrom && x <= lowTo ? 0.0f : -40.0f;
        m = nearring::merge(ours, {{&g, 80.0f, 0.0f, kLift}});  // the game's cells: two of these
        makers = ringslopes::heightsOf(g);
        place.makers = &makers, place.width = 60, place.height = 20, place.zoom = 10.0f;
        place.x0 = 20, place.y0 = 0, place.index = 0, place.lift = kLift;
    }
    // the ring's ground of its columns x0 .. x1 lower by `by` at x0's west side, by `to` at x1's east one
    void lower(int x0, int x1, float by, float to) {
        for (int y = 0; y < 20; ++y)
            for (int x = x0; x <= x1; ++x)
                for (int k = 0; k < 4; ++k)
                    m.g.cells[size_t(y) * size_t(m.g.width) + size_t(20 + x)].h[k] +=
                        by + (to - by) * float(x - x0 + (k == 1 || k == 3)) / float(x1 - x0 + 1);
    }
    // a model with its middle at the column's x (as its .rsw has it: from the map's middle), its foot at y
    void put(const rsm::Model& f, float column, float y, const char* file = "") {
        rsw::Model at;
        at.file = file;
        at.pos[0] = (column - 30.0f) * 10.0f, at.pos[1] = y, at.pos[2] = 5.0f;
        models.push_back(at), files.push_back(&f);
    }
    std::vector<ringstands::Change> moved() const { return ringstands::changesOf(m, place, models, files, given); }
    std::vector<float> changes() const {
        std::vector<float> out;
        for (const ringstands::Change& c : moved()) out.push_back(c.down);
        return out;
    }
    // how far apart two of them went over a column
    float apart(const std::vector<ringstands::Change>& d, size_t a, size_t b, float column) const {
        const float x = (column - 30.0f) * 10.0f;
        return std::fabs(d[a].at(models[a], x, 5.0f) - d[b].at(models[b], x, 5.0f));
    }
};

// a box standing at `bottom` (up is -y), its four upright sides
void box(rsm::Model& f, float x0, float z0, float x1, float z1, float bottom, float top) {
    const float at[5][2] = {{x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}, {x0, z0}};
    for (int s = 0; s < 4; ++s) {
        const float p[4][3] = {{at[s][0], bottom, at[s][1]}, {at[s + 1][0], bottom, at[s + 1][1]},
                               {at[s][0], top, at[s][1]}, {at[s + 1][0], top, at[s + 1][1]}};
        rsm::Face a, b;
        for (int c = 0; c < 3; ++c)
            for (int k = 0; k < 3; ++k) a.pos[c][k] = p[c][k], b.pos[c][k] = p[c + 1][k];
        f.faces.push_back(a), f.faces.push_back(b);
    }
    f.lo[0] = std::min(f.lo[0], x0), f.hi[0] = std::max(f.hi[0], x1);
    f.lo[1] = std::min(f.lo[1], top), f.hi[1] = std::max(f.hi[1], bottom);
    f.lo[2] = std::min(f.lo[2], z0), f.hi[2] = std::max(f.hi[2], z1);
}

// a box with a floor at its bottom: a bridge's piece with its rails
void deck(rsm::Model& f, float x0, float z0, float x1, float z1, float bottom, float top) {
    box(f, x0, z0, x1, z1, bottom, top);
    const float p[4][3] = {{x0, bottom, z0}, {x1, bottom, z0}, {x0, bottom, z1}, {x1, bottom, z1}};
    rsm::Face a, b;
    for (int c = 0; c < 3; ++c)
        for (int k = 0; k < 3; ++k) a.pos[c][k] = p[c][k], b.pos[c][k] = p[c + 1][k];
    f.faces.push_back(a), f.faces.push_back(b);
}

bool near(float a, float b) { return std::fabs(a - b) < 0.05f; }
bool upright(const ringstands::Change& c) { return std::fabs(c.lean[0]) < 1e-4f && std::fabs(c.lean[1]) < 1e-4f; }

// as the maps name them (cp949): leaves of the trees' folder, a trunk, a vine, a great sprout, blossom, a bush, a
// wooden bridge, a palace's outer wall, a wall's tower, rails, a gate's leaf, an arch, a village's outer wall
const char kLeaves[] = "\xB3\xAA\xB9\xAB\xC0\xE2\xC3\xCA\xB2\xC9\\\xB3\xAA\xB9\xB5\xC0\xD9" "01.rsm";
const char kTrunk[] = "\xB3\xAA\xB9\xAB\xB1\xE2\xB5\xD5" "01.rsm";
const char kVine[] = "\xB3\xAA\xB9\xAB\xC0\xE2\xC3\xCA\xB2\xC9\\\xB3\xD5\xC4\xF0" "02.rsm";
const char kSprout[] = "\xB9\xA6\xB8\xA3\xB4\xD2_\xB3\xD5\xC4\xF0" "01.rsm";
const char kBlossom[] = "\xC7\xCF\xBE\xE1\xB9\xFE\xB2\xC9.rsm";
const char kBush[] = "\xB4\xFD\xBA\xD2" "01.rsm";
const char kWoodenBridge[] = "\xB3\xAA\xB9\xAB\xB4\xD9\xB8\xAE" "2.rsm";
const char kPalaceWall[] = "\xB1\xC3\xBF\xDC\xBA\xAE" "03.rsm";
const char kWallTower[] = "\xBC\xBA\xBA\xAE\xB8\xC1\xB7\xE7.rsm";
const char kRails[] = "\xB1\xA4\xBB\xEA_\xB7\xB9\xC0\xCF" "01.rsm";
const char kGateLeaf[] = "\xB1\xC3\xC3\xB6\xB9\xAE.rsm";
const char kArch[] = "\xC0\xD4\xB1\xB8" "02.rsm";
const char kVillageWall[] = "\xB8\xB6\xC0\xBB\xBF\xDC\xBA\xAE" "04.rsm";

}  // namespace

// a wall at the step's foot, its middle on the upper cell: the land behind it laid down, the floor it stands on not -
// it stays with the floor; a tree on that land goes with the land
TEST(ring_stands_a_wall_by_its_floor) {
    rsm::Model wall, tree;
    box(wall, -4, -20, 4, 20, 0, -48);
    box(tree, -3, -3, 3, 3, 0, -40);
    Town t;
    t.put(wall, 30.0f, 0.0f);
    t.put(tree, 45.5f, -40.0f);
    t.lower(30, 59, 35.0f, 35.0f);
    const std::vector<float> d = t.changes();
    CHECK_EQ(d.size(), size_t(2));
    if (d.size() != 2) return;
    CHECK(near(d[0], 0.0f));
    CHECK(near(d[1], 35.0f));  // the lift not counted
}

// a model on the ground goes with it right where it stands, not by its cell's four corners
TEST(ring_stands_by_the_place_not_the_cell) {
    rsm::Model tree;
    box(tree, -1, -1, 1, 1, 0, -40);
    Town t;
    t.put(tree, 10.1f, 0.0f);
    t.put(tree, 10.9f, 0.0f);
    t.lower(10, 10, 0.0f, 50.0f);  // the cell tilted by 50
    const std::vector<float> d = t.changes();
    CHECK(d.size() == 2 && near(d[0], 5.0f) && near(d[1], 45.0f));
}

// dug in at its middle where the ground it stands on went lower than its middle's: with its middle's, as ever
TEST(ring_stands_only_raised) {
    rsm::Model wall;
    box(wall, -4, -20, 4, 20, 0, -48);
    Town t;
    t.put(wall, 30.0f, 0.0f);
    t.lower(0, 29, 30.0f, 30.0f);
    t.lower(30, 59, 10.0f, 10.0f);
    const std::vector<float> d = t.changes();
    CHECK(d.size() == 1 && near(d[0], 10.0f));
}

// raised with the mean of the ground it stands on, no side of it further over its own than kAir by that
TEST(ring_stands_no_side_in_the_air) {
    rsm::Model house;
    box(house, -40, -15, 1, 15, 0, -48);  // four cells of the floor, its middle past the step
    Town t;
    t.put(house, 30.0f, 0.0f);
    t.lower(26, 29, 24.0f, 0.0f);  // the floor by its far end 24 lower
    t.lower(30, 59, 35.0f, 35.0f);
    const std::vector<float> d = t.changes();
    CHECK(d.size() == 1 && std::fabs(d[0] - (24.0f - ringstands::kAir)) < 2.5f);
}

// what nothing holds goes with the ground at its middle
TEST(ring_stands_in_the_air_by_its_middle) {
    rsm::Model lamp;
    box(lamp, -2, -2, 2, 2, 0, -10);
    Town t;
    t.put(lamp, 10.0f, -25.0f);
    t.lower(0, 29, 12.0f, 12.0f);
    const std::vector<float> d = t.changes();
    CHECK(d.size() == 1 && near(d[0], 12.0f));
}

// a tree's crown goes with the trunk it is on - not with the ground under its own middle, nor with a slope as high as
// its bottom beside it
TEST(ring_stands_a_crown_with_its_trunk) {
    rsm::Model trunk, crown;
    box(trunk, -3, -3, 3, 3, 0, -45);
    box(crown, -45, -45, 45, 45, 0, -30);
    Town t;
    t.put(trunk, 31.0f, -40.0f);           // on the land behind the step, by its edge
    t.put(crown, 28.0f, -80.0f, kLeaves);  // its middle over the floor
    t.put(trunk, 10.0f, 0.0f);
    t.put(crown, 26.5f, -40.0f, kLeaves);  // that land at its bottom by one side
    t.models[2].pos[0] = t.models[3].pos[0];
    t.lower(0, 29, 5.0f, 5.0f);
    t.lower(30, 59, 35.0f, 35.0f);
    const std::vector<float> d = t.changes();
    CHECK_EQ(d.size(), size_t(4));
    if (d.size() != 4) return;
    CHECK(near(d[0], 35.0f) && near(d[1], 35.0f));
    CHECK(near(d[2], 5.0f) && std::fabs(d[3] - 5.0f) < 3.0f);
}

// a bridge over a gorge, one bank laid down: its pieces, of those that do not lean, evenly from the one's change to the
// other's, whatever the gorge's bottom under them did; what reaches a bank by its end goes with that bank
TEST(ring_stands_a_bridge_evenly) {
    rsm::Model piece;
    box(piece, -26, -15, 26, 15, 0, -30);
    Town t(10, 39);
    const float sag[8] = {0, 4, 7, 9, 9, 7, 4, 0};
    for (int k = 0; k < 8; ++k) t.put(piece, 8.0f + 5.0f * float(k), sag[k] - 40.0f);  // its ends on the banks
    t.lower(10, 39, -12.0f, 20.0f);
    t.lower(40, 59, 42.0f, 42.0f);
    const std::vector<float> d = t.changes();
    CHECK_EQ(d.size(), size_t(8));
    if (d.size() != 8) return;
    CHECK(near(d[0], 0.0f) && near(d[7], 42.0f) && d[6] > 40.0f);
    bool even = true;
    for (size_t k = 1; k < 7; ++k) even = even && std::fabs(d[k] - d[k - 1] - 7.0f) < 0.5f;
    CHECK(even);
}

// a bridge's first spans going on from ours at its height (nearring::seamGoesOn), wherever they lie: the rest of it
// evenly from that to the far bank; the given stay as given
TEST(ring_stands_a_bridge_on_from_ours) {
    rsm::Model piece;
    box(piece, -26, -15, 26, 15, 0, -30);
    Town t(10, 39);
    for (int k = 0; k < 8; ++k) t.put(piece, 8.0f + 5.0f * float(k), -40.0f);
    t.lower(0, 9, 30.0f, 30.0f);  // the near bank eased down; the bridge comes from ours 14 higher
    t.lower(10, 39, 5.0f, 5.0f);
    for (int y = 0; y < 20; ++y) t.m.owner[size_t(y) * size_t(t.m.g.width) + 28] = -1;  // the first over ours
    t.given = {-14.0f, -14.0f};
    t.given.resize(8, std::nanf(""));
    const std::vector<float> d = t.changes();
    CHECK_EQ(d.size(), size_t(8));
    if (d.size() != 8) return;
    CHECK(near(d[0], -14.0f) && near(d[1], -14.0f) && near(d[7], 0.0f));
    bool even = true;
    for (size_t k = 2; k < 7; ++k) even = even && std::fabs(d[k] - d[k - 1] - 14.0f / 6.0f) < 0.5f;
    CHECK(even);
}

// a bank laid down to a slope beside it that stayed: what hangs over that slope does not go into it with the bank - it
// comes down as near the ground as what stands on it is
TEST(ring_stands_not_into_the_ground) {
    rsm::Model piece;
    box(piece, -26, -15, 26, 15, 0, -30);
    Town t(10, 39);
    for (int k = 0; k < 8; ++k) t.put(piece, 8.0f + 5.0f * float(k), -40.0f);
    t.lower(10, 39, 0.0f, 0.0f);
    t.lower(30, 39, -30.0f, -30.0f);  // the gorge's end 30 higher: 10 under the bridge
    t.lower(40, 59, 38.0f, 38.0f);    // its bank down to 2
    const std::vector<float> d = t.changes();
    CHECK_EQ(d.size(), size_t(8));
    if (d.size() != 8) return;
    CHECK(near(d[0], 0.0f) && near(d[7], 38.0f));
    CHECK(near(d[6], 10.0f - ringstands::kOn));
    bool rising = true;  // evenly up to that one
    for (size_t k = 1; k < 7; ++k) rising = rising && std::fabs(d[k] - d[6] * float(k) / 6.0f) < 0.1f;
    CHECK(rising);
}

// what hangs together, held by nothing (lanterns on a rope): moved as one
TEST(ring_stands_a_rope_as_one) {
    rsm::Model lantern;
    box(lantern, -10, -6, 10, 6, 0, -12);
    Town t;
    for (int k = 0; k < 6; ++k) t.put(lantern, 8.0f + 2.0f * float(k), -60.0f);
    t.lower(8, 18, 0.0f, 30.0f);
    const std::vector<float> d = t.changes();
    CHECK_EQ(d.size(), size_t(6));
    if (d.size() != 6) return;
    const auto [lo, hi] = std::minmax_element(d.begin(), d.end());
    CHECK(*hi - *lo < 0.5f && *lo > 5.0f && *hi < 25.0f);
}

// what stands on a raised one goes up with it; a tree by it on the ground does not
TEST(ring_stands_what_stands_on_it) {
    rsm::Model wall, upper, tree;
    box(wall, -4, -20, 4, 20, 0, -48);
    box(upper, -4, -20, 4, 20, 0, -30);
    box(tree, -3, -3, 3, 3, 0, -40);
    Town t;
    t.put(wall, 30.0f, 0.0f);
    t.put(upper, 30.0f, -48.0f);
    t.put(tree, 30.6f, -40.0f);
    t.lower(30, 59, 35.0f, 35.0f);
    const std::vector<float> d = t.changes();
    CHECK(d.size() == 3 && near(d[0], 0.0f) && std::fabs(d[1]) < 0.5f && near(d[2], 35.0f));
}

// the ring's water over the lake of a Town(10, 39): 30 deep, 10 under its banks, `by` lower - none over its columns
// from `dry` on
std::vector<float> lake(Town& t, float by, int dry = 40) {
    std::vector<float> surface(t.m.g.cells.size() * 4, std::nanf(""));
    for (int y = 0; y < 20; ++y)
        for (int x = 20 + 10; x < 20 + dry; ++x)
            for (int k = 0; k < 4; ++k)
                surface[(size_t(y) * size_t(t.m.g.width) + size_t(x)) * 4 + size_t(k)] = kLift - 30.0f + by;
    t.place.water = -30.0f;
    return surface;
}

// what stands in the water and out of it goes with the water, not with the bed raised under it; what lies wholly under
// the water, with the bed; where the bed came up out of it, what stands on it with that
TEST(ring_stands_in_the_water_by_the_water) {
    rsm::Model pillar, weed;
    box(pillar, -3, -3, 3, 3, 0, -36);
    box(weed, -3, -3, 3, 3, 0, -10);
    Town t(10, 39);
    t.put(pillar, 20.5f, 0.0f), t.put(weed, 22.5f, 0.0f), t.put(pillar, 30.5f, 0.0f), t.put(pillar, 5.5f, -40.0f);
    t.lower(10, 29, -20.0f, -20.0f);
    t.lower(30, 39, -35.0f, -35.0f);
    t.lower(0, 9, 8.0f, 8.0f);
    const std::vector<float> surface = lake(t, 3.0f, 30);
    t.place.surface = &surface;
    const std::vector<float> d = t.changes();
    CHECK_EQ(d.size(), size_t(4));
    if (d.size() != 4) return;
    CHECK(near(d[0], 3.0f));    // the water 3 lower
    CHECK(near(d[1], -20.0f));  // the bed 20 higher
    CHECK(near(d[2], -35.0f));  // no water left there
    CHECK(near(d[3], 8.0f));    // the bank
}

// 3.0.27-beta.56 (Umbala's walk from um_fild03: three pieces between two trees, one tree 122 up - they went 1, 70 and
// 121, steps of 70 and 50 between): a piece of a walk leans, its joints closed
TEST(ring_stands_a_walk_leans) {
    rsm::Model tree, piece;
    box(tree, -30, -30, 30, 30, 0, -120);
    deck(piece, -21, -15, 21, 15, 0, -16);
    Town t(0, 59);
    t.put(tree, 10.0f, 0.0f), t.put(tree, 28.0f, 0.0f);
    for (int k = 0; k < 3; ++k) t.put(piece, 15.0f + 4.0f * float(k), -60.0f, kWoodenBridge);
    t.lower(16, 21, 0.0f, 72.0f), t.lower(22, 59, 72.0f, 72.0f);
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(5));
    if (d.size() != 5) return;
    CHECK(near(d[0].down, 0.0f) && near(d[1].down, 72.0f) && upright(d[0]) && upright(d[1]));
    CHECK(t.apart(d, 0, 2, 13.0f) < 1.0f && t.apart(d, 2, 3, 17.0f) < 1.0f);
    CHECK(t.apart(d, 3, 4, 21.0f) < 1.0f && t.apart(d, 4, 1, 25.0f) < 1.0f);
    for (size_t k = 2; k < 5; ++k) CHECK(std::fabs(d[k].lean[0] - 0.6f) < 0.1f && std::fabs(d[k].lean[1]) < 0.01f);
}

// the same walk askew to the map's axes (Umbala's by 25 degrees): it falls along itself, no deck of it rolls on a side
TEST(ring_stands_a_walk_askew_does_not_roll) {
    rsm::Model tree, piece;
    box(tree, -30, -30, 30, 30, 0, -120);
    deck(piece, -21, -15, 21, 15, 0, -16);
    const float c = std::cos(25.0f * 3.14159265f / 180.0f), s = std::sin(25.0f * 3.14159265f / 180.0f);
    Town t(0, 59);
    t.put(tree, 10.0f, 0.0f), t.put(tree, 10.0f + 18.0f * c, 0.0f);
    t.models[1].pos[2] -= 180.0f * s;
    for (int k = 0; k < 3; ++k) {
        t.put(piece, 10.0f + (5.0f + 4.0f * float(k)) * c, -60.0f, kWoodenBridge);
        t.models.back().pos[2] -= (50.0f + 40.0f * float(k)) * s, t.models.back().rot[1] = 25.0f;
    }
    t.lower(16, 20, 0.0f, 72.0f), t.lower(21, 59, 72.0f, 72.0f);
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(5));
    if (d.size() != 5) return;
    for (size_t k = 2; k < 5; ++k) {
        CHECK(std::fabs(d[k].lean[0] * c - d[k].lean[1] * s - 0.6f) < 0.12f);  // its way: c, -s
        CHECK(std::fabs(d[k].lean[0] * s + d[k].lean[1] * c) < 0.02f);
    }
}

// a tree's leaves over a walk hold none of it back: they stay upright, it leans on
TEST(ring_stands_leaves_hold_no_walk) {
    rsm::Model tree, piece, crown;
    box(tree, -30, -30, 30, 30, 0, -120);
    deck(piece, -21, -15, 21, 15, 0, -16);
    deck(crown, -45, -45, 45, 45, 0, -20);
    Town t(0, 59);
    t.put(tree, 10.0f, 0.0f), t.put(tree, 28.0f, 0.0f);
    for (int k = 0; k < 3; ++k) t.put(piece, 15.0f + 4.0f * float(k), -60.0f, kWoodenBridge);
    t.put(crown, 16.0f, -76.0f, kLeaves), t.put(crown, 22.0f, -76.0f, kLeaves);
    t.lower(16, 21, 0.0f, 72.0f), t.lower(22, 59, 72.0f, 72.0f);
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(7));
    if (d.size() != 7) return;
    CHECK(t.apart(d, 0, 2, 13.0f) < 1.0f && t.apart(d, 2, 3, 17.0f) < 1.0f);
    CHECK(t.apart(d, 3, 4, 21.0f) < 1.0f && t.apart(d, 4, 1, 25.0f) < 1.0f);
    CHECK(upright(d[5]) && upright(d[6]));
}

// what grows on a walk goes with it all the same (the flower pots on Aldebaran's bridge from yuno_fild01, 27 under its
// deck): not with the bush by it that stands on the ground
TEST(ring_stands_a_pot_on_a_leaning_walk) {
    rsm::Model tree, piece, pot, bush;
    box(tree, -30, -30, 30, 30, 0, -120);
    box(piece, -21, -15, 21, 15, 0, -10);
    box(pot, -4, -4, 4, 4, 0, -8);
    box(bush, -3, -3, 3, 3, 0, -90);
    Town t(0, 59);
    t.put(tree, 10.0f, 0.0f), t.put(tree, 28.0f, 0.0f);
    for (int k = 0; k < 3; ++k) t.put(piece, 15.0f + 4.0f * float(k), -60.0f, kWoodenBridge);
    t.put(pot, 22.0f, -70.0f, kLeaves), t.models.back().pos[2] += 11.0f;
    t.put(bush, 22.0f, 0.0f, kLeaves), t.models.back().pos[2] += 18.0f;  // against its side, the deck's too
    t.lower(16, 21, 0.0f, 72.0f), t.lower(22, 59, 72.0f, 72.0f);
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(7));
    if (d.size() != 7) return;
    CHECK(t.apart(d, 2, 3, 17.0f) < 1.0f && t.apart(d, 3, 4, 21.0f) < 1.0f);
    CHECK(near(d[6].down, 72.0f) && upright(d[5]) && std::fabs(d[4].lean[0] - 0.6f) < 0.1f);
    CHECK(std::fabs(d[5].down - d[4].at(t.models[4], t.models[5].pos[0], t.models[5].pos[2])) < 1.0f);
}

// walls (Geffen's by gef_fild07, its corner raised by 25-70) up the slope their ground became, slabs both ways; what is
// as wide as long and high (houses side by side) and trees' leaves stay upright
TEST(ring_stands_a_wall_up_the_slope) {
    rsm::Model wall, slab, house, bush;
    box(wall, -20, -4, 20, 4, 0, -48);
    box(slab, -20, -15, 20, 15, 0, -10);
    box(house, -20, -20, 20, 20, 0, -50);
    box(bush, -20, -20, 20, 20, 0, -10);
    Town t(0, 59);
    for (const float x : {8.0f, 12.0f}) {
        t.put(wall, x, 0.0f, kPalaceWall), t.put(slab, x, 0.0f, "slab1.rsm");
        t.put(house, x, 0.0f, "house1.rsm"), t.put(bush, x, 0.0f, kLeaves);
    }
    t.lower(4, 15, 0.0f, 48.0f);  // 4 a column
    for (int y = 0; y < 20; ++y)  // and 2 a row
        for (int x = 0; x < 60; ++x)
            for (int k = 0; k < 4; ++k)
                t.m.g.cells[size_t(y) * size_t(t.m.g.width) + size_t(20 + x)].h[k] += 2.0f * float(y + (k > 1));
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(8));
    if (d.size() != 8) return;
    const float row = 2.0f * 10.5f;  // the row their middles lie on
    for (size_t k = 0; k < 8; k += 4) {
        const float x = t.models[k].pos[0], down = row + (k ? 32.0f : 16.0f);
        CHECK(std::fabs(d[k].at(t.models[k], x - 20.0f, 5.0f) - down + 8.0f) < 0.5f);  // its ends on their ground
        CHECK(std::fabs(d[k].at(t.models[k], x + 20.0f, 5.0f) - down - 8.0f) < 0.5f);
        CHECK(std::fabs(d[k].lean[1]) < 1e-4f);  // along itself alone
        CHECK(std::fabs(d[k + 1].lean[0] - 0.4f) < 0.01f && std::fabs(d[k + 1].lean[1] - 0.2f) < 0.01f);
        CHECK(upright(d[k + 2]) && near(d[k + 2].down, down));
        CHECK(upright(d[k + 3]) && near(d[k + 3].down, down));
    }
    CHECK(t.apart(d, 0, 4, 10.0f) < 0.5f);
}

// one alone stays upright, whatever of another kind touches it: a gate, a piece of a ruin (cmd_fild08, Glast Heim)
// leaning as a whole looks as if it fell; the same wall going on to the next piece leans
TEST(ring_stands_one_alone_upright) {
    rsm::Model wall, tower, low;
    box(wall, -20, -4, 20, 4, 0, -48);
    box(tower, -16, -14, 16, 14, 0, -99);
    box(low, -20, -12, 20, 12, 0, -8);
    Town t(0, 59);
    t.put(wall, 5.0f, 0.0f, kPalaceWall), t.put(tower, 8.6f, 0.0f, kWallTower), t.put(low, 13.0f, 0.0f, "step1.rsm");
    t.put(wall, 20.0f, 0.0f, kPalaceWall), t.put(wall, 24.0f, 0.0f, kPalaceWall);
    t.lower(0, 29, 0.0f, 120.0f);  // 4 a column
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(5));
    if (d.size() != 5) return;
    CHECK(upright(d[0]) && near(d[0].down, 20.0f));  // with the ground at its middle
    CHECK(upright(d[1]) && upright(d[2]) && near(d[2].down, 52.0f));
    CHECK(std::fabs(d[3].lean[0] - 0.4f) < 0.01f && std::fabs(d[4].lean[0] - 0.4f) < 0.01f);
    CHECK(t.apart(d, 3, 4, 22.0f) < 0.5f);
}

// a house, a clock tower and the roofed passage between them, their files of one name (Hugel's inn from hu_fild06): the
// passage stays level. A wall between two towers of its name goes down the slope with them (aru_gld's by ve_fild01)
TEST(ring_stands_a_passage_between_two_houses) {
    rsm::Model house, tower, passage, wall;
    box(house, -60, -40, 60, 40, 0, -96);
    box(tower, -20, -20, 20, 20, 0, -117);
    box(passage, -20, -10, 20, 10, 0, -30);
    box(wall, -20, -5, 20, 5, 0, -30);
    Town t(0, 59);
    t.put(house, 8.0f, 0.0f, "inn01.rsm"), t.put(passage, 16.0f, -14.0f, "inn03.rsm");
    t.put(tower, 20.0f, 0.0f, "inn02.rsm");
    t.put(tower, 32.0f, 0.0f, kVillageWall), t.put(wall, 36.0f, 0.0f, kVillageWall);
    t.put(tower, 40.0f, 0.0f, kVillageWall);
    t.lower(0, 15, 18.0f, 18.0f), t.lower(16, 27, 5.0f, 5.0f), t.lower(28, 43, 0.0f, 64.0f);
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(6));
    if (d.size() != 6) return;
    CHECK(near(d[0].down, 18.0f) && near(d[2].down, 5.0f));
    CHECK(upright(d[1]) && d[1].down > 5.0f && d[1].down < 18.0f);
    CHECK(upright(d[3]) && upright(d[5]) && std::fabs(d[4].lean[0] - 0.4f) < 0.1f);
}

// rails, a rope bridge: along themselves alone - the ground's slope across them lifts neither side over the other
TEST(ring_stands_rails_along_themselves) {
    rsm::Model rail;
    box(rail, -20, -9, 20, 9, 0, -4);
    Town t(0, 59);
    t.put(rail, 8.0f, 0.0f, kRails), t.put(rail, 12.0f, 0.0f, kRails);
    t.lower(4, 15, 0.0f, 48.0f);
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 60; ++x)
            for (int k = 0; k < 4; ++k)
                t.m.g.cells[size_t(y) * size_t(t.m.g.width) + size_t(20 + x)].h[k] += 2.0f * float(y + (k > 1));
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(2));
    if (d.size() != 2) return;
    for (const ringstands::Change& c : d) CHECK(std::fabs(c.lean[0] - 0.4f) < 0.01f && std::fabs(c.lean[1]) < 1e-4f);
}

// 3.0.27-beta.68 (ein_fild04, the mine's rails 1.3 over their arches): rails and the post under them are one, up to 6
// apart; no more where the post stands beside them, nor leaves so near, over it or under them
TEST(ring_stands_rails_with_the_post_under_them) {
    rsm::Model rails, post;
    deck(rails, -20, -5, 20, 5, 0, -2);
    box(post, -3, -3, 3, 3, 0, -40);
    for (int which = 0; which < 6; ++which) {
        Town t;
        t.put(rails, 10.0f, which == 1 ? -47.0f : which == 2 ? -45.5f : -43.0f, which == 3 ? kLeaves : kRails);
        t.put(post, 8.5f, 0.0f, which == 5 ? kLeaves : "");
        if (which == 4) t.models[1].pos[2] += 7.0f;
        t.lower(8, 8, 20.0f, 20.0f);  // the ground under the post
        const std::vector<ringstands::Change> d = t.moved();
        CHECK(near(d[1].down, 20.0f));
        const bool one = which == 0 || which == 2;
        CHECK(one ? t.apart(d, 0, 1, 8.5f) < 1.0f : t.apart(d, 0, 1, 8.5f) > 15.0f);
    }
}

// an arch of two halves over a road (Glast Heim's from gef_fild08), its feet on walls laid down by 12, the gate's
// leaves by them on the road risen by 15: it stays an arch, no peak of two halves that lean on one another
TEST(ring_stands_an_arch_of_two_halves) {
    rsm::Model half, leaf;
    box(half, -16.5f, -5, 16.5f, 5, 0, -19);
    box(leaf, -2.5f, -13, 2.5f, 13, 0, -45);
    Town t(10, 15);  // the road, the walls' tops 40 over it
    t.put(half, 11.35f, -40.0f, kArch), t.put(half, 14.65f, -40.0f, kArch);
    t.put(leaf, 10.94f, 0.0f, kGateLeaf), t.put(leaf, 15.06f, 0.0f, kGateLeaf);
    t.lower(0, 9, 12.0f, 12.0f), t.lower(10, 15, -15.0f, -15.0f), t.lower(16, 59, 12.0f, 12.0f);
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(4));
    if (d.size() != 4) return;
    CHECK(near(d[2].down, -15.0f) && near(d[3].down, -15.0f));
    CHECK(std::fabs(d[0].lean[0]) < 0.25f && std::fabs(d[1].lean[0]) < 0.25f);
    CHECK(t.apart(d, 0, 1, 13.0f) < 1.0f);
}

// the same arch along the map's other axis
TEST(ring_stands_an_arch_the_other_way) {
    rsm::Model half, leaf;
    box(half, -16.5f, -5, 16.5f, 5, 0, -19);
    box(leaf, -2.5f, -13, 2.5f, 13, 0, -45);
    Town t(0, 59);
    for (const float z : {-16.5f, 16.5f}) t.put(half, 30.5f, -40.0f, kArch), t.models.back().pos[2] = z;
    for (const float z : {-20.6f, 20.6f}) t.put(leaf, 30.5f, 0.0f, kGateLeaf), t.models.back().pos[2] = z;
    for (rsw::Model& mo : t.models) mo.rot[1] = 90.0f;
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 60; ++x)
            for (size_t k = 0; k < 4; ++k) {
                const bool road = y >= 7 && y <= 12;
                t.makers[size_t(y) * 60 + size_t(x)][k] -= road ? 0.0f : 40.0f;
                t.m.g.cells[size_t(y) * size_t(t.m.g.width) + size_t(20 + x)].h[k] -= road ? 15.0f : 28.0f;
            }
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(4));
    if (d.size() != 4) return;
    CHECK(near(d[2].down, -15.0f) && near(d[3].down, -15.0f));
    CHECK(std::fabs(d[0].lean[1]) < 0.25f && std::fabs(d[1].lean[1]) < 0.25f);
    CHECK(std::fabs(d[0].at(t.models[0], 5.0f, 0.0f) - d[1].at(t.models[1], 5.0f, 0.0f)) < 1.0f);
}

// a piece between two that lie level, one 40 lower (rails down a hill of ein_fild03 from ein_fild04): it alone leans,
// as steep as that is - its joints closed, no stiffness opens them
TEST(ring_stands_a_ramp_between_two_levels) {
    rsm::Model rail;
    box(rail, -20, -9, 20, 9, 0, -4);
    Town t(0, 59);
    for (const float x : {8.0f, 12.0f, 16.0f}) t.put(rail, x, -40.0f, kRails);
    t.given = {0.0f, std::nanf(""), 40.0f};
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(3));
    if (d.size() != 3) return;
    CHECK(near(d[0].down, 0.0f) && near(d[2].down, 40.0f) && upright(d[0]) && upright(d[2]));
    CHECK(t.apart(d, 0, 1, 10.0f) < 1.0f && t.apart(d, 1, 2, 14.0f) < 1.0f);
}

// a railway's end past its last pillar (Einbech's from ein_fild09): that pillar's ground 10 up, the end is not turned
// up by the step between it and the piece before - like a drawbridge, 44 over its place
TEST(ring_stands_the_end_of_a_railway) {
    rsm::Model rail, pillar;
    box(rail, -20, -9, 20, 9, 0, -4);
    box(pillar, -2, -2, 2, 2, 0, -40);
    Town t(0, 59);
    t.put(rail, 8.0f, -40.0f, kRails), t.put(rail, 12.0f, -40.0f, kRails);
    for (const float x : {6.5f, 9.5f, 10.9f}) t.put(pillar, x, 0.0f, "pillar1.rsm");
    t.lower(10, 59, -10.0f, -10.0f);
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(5));
    if (d.size() != 5) return;
    CHECK(near(d[2].down, 0.0f) && near(d[3].down, 0.0f) && near(d[4].down, -10.0f));
    CHECK(std::fabs(d[1].at(t.models[1], t.models[4].pos[0], 5.0f) + 10.0f) < 1.0f);  // on its pillar
    CHECK(d[1].at(t.models[1], -160.0f, 5.0f) > -25.0f);
    CHECK(t.apart(d, 0, 1, 10.0f) < 8.0f);
}

// a wall's corner is as wide as long: it leans by its name (Ayothaya's palace wall from ayo_fild01, steps of 30 between
// its pieces); houses of its sizes side by side do not
TEST(ring_stands_a_corner_of_a_wall_by_its_name) {
    rsm::Model corner, wall;
    box(corner, -16, -16, 16, 16, 0, -39);
    box(wall, -16, -4, 16, 4, 0, -39);
    Town t(0, 59);
    t.put(corner, 8.0f, 0.0f, kPalaceWall), t.put(wall, 11.2f, 0.0f, kPalaceWall);
    t.put(corner, 17.0f, 0.0f, "house1.rsm"), t.put(corner, 20.2f, 0.0f, "house2.rsm");
    t.lower(4, 23, 0.0f, 80.0f);  // 4 a column
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(4));
    if (d.size() != 4) return;
    CHECK(std::fabs(d[0].lean[0] - 0.4f) < 0.01f && near(d[0].down, 16.0f) && t.apart(d, 0, 1, 9.6f) < 0.5f);
    CHECK(upright(d[2]) && upright(d[3]));
}

// what is about twice as high as long is upright on any slope: a wall's tower, a lamp with its two arms
TEST(ring_stands_towers_and_lamps_upright) {
    rsm::Model tower, lamp;
    box(tower, -16, -14, 16, 14, 0, -99);
    box(lamp, -15, -4, 15, 4, 0, -59);
    Town t(0, 59);
    t.put(tower, 10.0f, 0.0f, kWallTower), t.put(lamp, 18.0f, 0.0f);
    t.lower(4, 23, 0.0f, 80.0f);
    const std::vector<ringstands::Change> d = t.moved();
    CHECK(d.size() == 2 && upright(d[0]) && upright(d[1]));
}

// a chimney on a house's wall, the lower land beside the house risen past its foot (Einbech's from ein_fild09, 55 off
// their places): with its house, into that land
TEST(ring_stands_a_chimney_with_its_house) {
    rsm::Model house, pipe;
    box(house, -40, -20, 40, 20, 0, -60);
    box(pipe, -3, -3, 3, 3, 0, -20);
    Town t;
    t.put(house, 32.0f, -40.0f);  // from the column 28 on: its west side over the floor
    t.put(pipe, 29.0f, -50.0f);
    t.lower(0, 29, -70.0f, -70.0f);
    const std::vector<float> d = t.changes();
    CHECK(d.size() == 2 && near(d[0], 0.0f) && std::fabs(d[1]) < 0.1f);
}

// what hangs on a house with its foot as deep as the house's goes with the house, whichever of the two comes first
TEST(ring_stands_an_annex_with_its_house) {
    rsm::Model house, annex;
    box(house, -45, -20, 45, 20, 0, -60);
    box(annex, -9, -8, 9, 8, 0, -30);
    Town t;
    t.put(house, 32.0f, -40.0f, "house1.rsm");  // two columns and a half of it over the step
    t.put(annex, 27.9f, -40.0f, "annex1.rsm");  // over the floor, its west side out of the house
    t.put(annex, 28.9f, -40.0f, "annex2.rsm");  // all of it within the house
    t.lower(0, 29, -38.0f, -38.0f), t.lower(30, 59, 35.0f, 35.0f);  // the floor came up under them
    const std::vector<float> d = t.changes();
    CHECK_EQ(d.size(), size_t(3));
    if (d.size() != 3) return;
    for (const float v : d) CHECK(std::fabs(v - 35.0f) < 1.0f);
}

// walls turned on the map lean along themselves; dug in by the land behind them, along the floor they stand on
TEST(ring_stands_a_turned_wall_by_its_floor) {
    rsm::Model wall;
    box(wall, -20, -4, 20, 4, 0, -48);
    Town t;
    t.put(wall, 30.0f, 0.0f, kPalaceWall), t.put(wall, 30.0f, 0.0f, kPalaceWall);
    t.models[0].rot[1] = t.models[1].rot[1] = 90.0f;  // along the step's foot
    t.models[1].pos[2] += 40.0f;
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 60; ++x)
            for (int k = 0; k < 4; ++k)  // the floor 3 a row lower, the land behind it 35 all along
                t.m.g.cells[size_t(y) * size_t(t.m.g.width) + size_t(20 + x)].h[k] +=
                    x < 30 ? 3.0f * float(y + (k > 1)) : 35.0f;
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(2));
    if (d.size() != 2) return;
    CHECK(std::fabs(d[0].lean[1] - 0.3f) < 0.02f && std::fabs(d[0].lean[0]) < 0.01f);
    CHECK(std::fabs(d[0].at(t.models[0], 0.0f, 25.0f) - 3.0f * 12.5f) < 1.5f);
}

// turned by any angle, mirrored too: a slab leans as its ground does both ways, a wall by what of that goes along it
TEST(ring_stands_turned_by_any_angle) {
    rsm::Model wall, slab;
    box(wall, -20, -4, 20, 4, 0, -48);
    box(slab, -20, -15, 20, 15, 0, -10);
    const float c = std::cos(3.14159265f / 6.0f), s = std::sin(3.14159265f / 6.0f);
    for (const float mirrored : {1.0f, -1.0f}) {
        Town t(0, 59);
        for (const float k : {0.0f, 1.0f}) {
            t.put(wall, 10.0f + 4.0f * c * k, 0.0f, kPalaceWall), t.put(slab, 40.0f + 4.0f * c * k, 0.0f, "slab1.rsm");
            for (size_t m = t.models.size() - 2; m < t.models.size(); ++m)
                t.models[m].pos[2] -= 40.0f * s * k, t.models[m].rot[1] = 30.0f, t.models[m].scale[2] = mirrored;
        }
        for (int y = 0; y < 20; ++y)
            for (int x = 0; x < 60; ++x)
                for (int k = 0; k < 4; ++k)  // .3 a unit along x, -.2 along z
                    t.m.g.cells[size_t(y) * size_t(t.m.g.width) + size_t(20 + x)].h[k] +=
                        3.0f * float(x + (k & 1)) - 2.0f * float(y + (k > 1));
        const std::vector<ringstands::Change> d = t.moved();
        CHECK_EQ(d.size(), size_t(4));
        if (d.size() != 4) return;
        const float along = 0.3f * c + 0.2f * s;  // its way: c, -s
        for (size_t k = 0; k < 4; k += 2) {
            CHECK(std::fabs(d[k].lean[0] - along * c) < 0.01f && std::fabs(d[k].lean[1] + along * s) < 0.01f);
            CHECK(std::fabs(d[k + 1].lean[0] - 0.3f) < 0.01f && std::fabs(d[k + 1].lean[1] + 0.2f) < 0.01f);
        }
    }
}

// no steeper than kLean, whichever way: what stands on the ground, what pillars hold
TEST(ring_stands_no_steeper) {
    rsm::Model wall, slab, pillar;
    box(wall, -20, -4, 20, 4, 0, -48);
    box(slab, -22, -22, 22, 22, 0, -10);
    box(pillar, -2, -2, 2, 2, 0, -40);
    Town t(0, 59);
    for (const float x : {5.0f, 9.0f}) t.put(wall, x, 0.0f, kPalaceWall);
    for (const float x : {5.0f, 9.4f}) t.put(slab, x, 0.0f, "slab1.rsm");
    for (const float x : {18.0f, 22.4f}) t.put(slab, x, -40.0f, "slab2.rsm"), t.models.back().pos[2] += 20.0f;
    for (int k = 0; k < 6; ++k) {
        t.put(pillar, 16.0f + 4.2f * float(k / 2), 0.0f, "pillar1.rsm");
        t.models.back().pos[2] += k % 2 ? 40.0f : 0.0f;
    }
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 30; ++x)
            for (int k = 0; k < 4; ++k)  // 3 a unit both ways
                t.m.g.cells[size_t(y) * size_t(t.m.g.width) + size_t(20 + x)].h[k] +=
                    30.0f * float(x + (k & 1) + y + (k > 1));
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(12));
    if (d.size() != 12) return;
    for (size_t k = 0; k < 2; ++k) CHECK(near(d[k].lean[0], ringstands::kLean) && std::fabs(d[k].lean[1]) < 1e-4f);
    for (size_t k = 2; k < 6; ++k) {
        CHECK(std::hypot(d[k].lean[0], d[k].lean[1]) < ringstands::kLean + 0.01f);
        CHECK(d[k].lean[0] > 0.8f && d[k].lean[1] > 0.8f);
    }
}

// a frame along the edge of a roof (Lighthalzen's of glass from ra_fild09), its middle over the lower one beside it:
// down with the roof it lies on, though into the other
TEST(ring_stands_a_frame_on_the_roof_it_lies_on) {
    rsm::Model frame;
    box(frame, -20, -3, 20, 3, 0, -3);
    Town t;
    t.put(frame, 29.8f, -40.0f, "frame1.rsm");
    t.models[0].rot[1] = 90.0f;           // along the step, a third of it on the land behind that
    t.lower(0, 29, -12.0f, -12.0f);       // the floor 28 under it now
    t.lower(30, 59, 30.0f, 30.0f);
    const std::vector<float> d = t.changes();
    CHECK(d.size() == 1 && std::fabs(d[0] - 30.0f) < 1.0f);
}

// a roof lies as its house stands, whatever pulls at its eaves
TEST(ring_stands_a_roof_by_its_house) {
    rsm::Model house, roof, line;
    box(house, -20, -20, 20, 20, 0, -50);
    deck(roof, -24, -24, 24, 24, 0, -12);
    box(line, -42, -2, 42, 2, 0, -6);
    Town t(0, 59);
    t.put(house, 10.0f, 0.0f), t.put(house, 22.0f, 0.0f);
    t.put(roof, 10.0f, -50.0f), t.put(roof, 22.0f, -50.0f);
    t.put(line, 16.0f, -56.0f);  // from the one's eaves to the other's
    t.lower(14, 17, 0.0f, 40.0f), t.lower(18, 59, 40.0f, 40.0f);
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(5));
    if (d.size() != 5) return;
    CHECK(near(d[0].down, 0.0f) && near(d[1].down, 40.0f) && upright(d[0]) && upright(d[1]));
    CHECK(std::fabs(d[2].down) < 0.1f && std::fabs(d[3].down - 40.0f) < 0.1f);
    CHECK(std::fabs(d[2].lean[0]) < 0.01f && std::fabs(d[3].lean[0]) < 0.01f);
    CHECK(t.apart(d, 2, 4, 12.1f) < 1.0f && t.apart(d, 3, 4, 19.9f) < 1.0f);  // the line down from the one to the other
}

// a bridge of one piece over a lake goes with the banks its ends reach into, not with the water under its middle
TEST(ring_stands_a_bridge_by_its_banks) {
    rsm::Model bridge;
    box(bridge, -170, -10, 170, 10, 20, -50);  // two cells into either bank, its foot under the bed
    Town t(10, 39);
    t.put(bridge, 25.0f, 0.0f);
    t.lower(0, 9, -12.0f, -12.0f), t.lower(40, 59, -12.0f, -12.0f);
    const std::vector<float> surface = lake(t, 0.0f);
    t.place.surface = &surface;
    const std::vector<float> d = t.changes();
    CHECK(d.size() == 1 && std::fabs(d[0] + 12.0f) < 1.0f);
}

// what reaches the ground by its side alone, nothing by it: with that ground, not with what lies under its middle
TEST(ring_stands_a_ledge_by_the_side_it_reaches) {
    rsm::Model ledge;
    box(ledge, -25, -20, 25, 20, 0, -30);
    Town t;
    t.put(ledge, 28.0f, -40.0f);  // its end half a cell on the land behind the step
    t.lower(0, 29, 40.0f, 40.0f);
    const std::vector<float> d = t.changes();
    CHECK(d.size() == 1 && std::fabs(d[0]) < 1.0f);
}

// its banks apart: down from the one to the other
TEST(ring_stands_a_bridge_from_bank_to_bank) {
    rsm::Model bridge;
    box(bridge, -170, -10, 170, 10, 20, -50);
    Town t(10, 39);
    t.put(bridge, 25.0f, 0.0f);
    t.lower(0, 9, -12.0f, -12.0f), t.lower(40, 59, 18.0f, 18.0f);
    const std::vector<float> surface = lake(t, 0.0f);
    t.place.surface = &surface;
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(1));
    if (d.size() != 1) return;
    CHECK(std::fabs(d[0].at(t.models[0], -210.0f, 5.0f) + 12.0f) < 1.0f);
    CHECK(std::fabs(d[0].at(t.models[0], 110.0f, 5.0f) - 18.0f) < 1.0f);
}

// a wall of a ruin in a ditch, its ends in the ditch's sides, stays upright (Odin's temple from odin_tem01): no bridge
TEST(ring_stands_a_wall_in_a_ditch_upright) {
    rsm::Model wall;
    box(wall, -22, -6, 22, 6, 0, -44);
    Town t(23, 26);
    t.put(wall, 25.0f, 0.0f, kVillageWall);
    t.lower(0, 22, -12.0f, -12.0f), t.lower(27, 59, 18.0f, 18.0f);
    const std::vector<float> surface = lake(t, 0.0f);
    t.place.surface = &surface;
    const std::vector<ringstands::Change> d = t.moved();
    CHECK(d.size() == 1 && upright(d[0]));
}

// a bridge's deck that reaches its bank by a corner beside its joint with the piece on the bank, that corner moved
// otherwise (Mjolnir's from gef_fild04: .7 on its side): so near a joint it tells nothing of a slope across
TEST(ring_stands_a_deck_by_a_corner_does_not_roll) {
    rsm::Model tower, piece;
    box(tower, -20, -30, 20, 30, 0, -60);
    deck(piece, -21, -4, 21, 20, 0, -10);  // its place by one side of it
    Town t;
    t.put(tower, 14.0f, 0.0f);
    for (int k = 0; k < 5; ++k) t.put(piece, 16.1f + 4.0f * float(k), -40.0f, "bridge1.rsm");
    for (rsw::Model& mo : t.models) mo.pos[2] = 1.0f;
    t.lower(30, 59, 30.0f, 30.0f);
    for (int y = 0; y < 20; ++y) {  // of the bank's first column one cell reaches as far as the rest did; it went less
        const size_t at = size_t(y) * size_t(t.m.g.width) + 20 + 30;
        for (int k = 0; k < 4; ++k) {
            if (y == 10) t.m.g.cells[at].h[k] -= 20.0f;
            else t.makers[size_t(y) * 60 + 30][size_t(k)] += 40.0f, t.m.g.cells[at].h[k] += 40.0f;
        }
    }
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(6));
    if (d.size() != 6) return;
    CHECK(d[1].down < 5.0f && d[4].down > 12.0f);
    for (size_t k = 1; k < 5; ++k) CHECK(std::fabs(d[k].lean[1]) < 0.1f);  // .08: the bank's piece by its ground
}

// two decks side by side between two banks, their place by one edge of them: the east bank down by 20, and that side
// of them with it
TEST(ring_stands_decks_lean_across_their_length) {
    rsm::Model piece;
    deck(piece, -10, -31, 32, 31, 0, -10);
    Town t(0, 59);
    t.put(piece, 8.9f, -40.0f, "slab1.rsm"), t.put(piece, 12.9f, -40.0f, "slab1.rsm");
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 60; ++x)
            for (int k = 0; k < 4 && (x < 9 || x > 14); ++k) {
                t.makers[size_t(y) * 60 + size_t(x)][size_t(k)] -= 40.0f;
                t.m.g.cells[size_t(y) * size_t(t.m.g.width) + size_t(20 + x)].h[k] -= x > 14 ? 20.0f : 40.0f;
            }
    const std::vector<ringstands::Change> d = t.moved();
    CHECK_EQ(d.size(), size_t(2));
    if (d.size() != 2) return;
    for (const float z : {-25.0f, 5.0f, 35.0f})  // their joint
        CHECK(std::fabs(d[0].at(t.models[0], -180.0f, z) - d[1].at(t.models[1], -180.0f, z)) < 1.0f);
    CHECK(d[0].at(t.models[0], -218.0f, 5.0f) < 2.0f && d[1].at(t.models[1], -142.0f, 5.0f) > 18.0f);
}

// a pier from a bank raised by 24: up to it by its near end, piece by piece down to the water by its far one, its
// pillars with its deck; a boat by it afloat all the while
TEST(ring_stands_a_pier_down_to_the_water) {
    rsm::Model deck, pillar, boat;
    box(deck, -11, -10, 11, 10, 0, -4);
    box(pillar, -2, -2, 2, 2, 0, -42);
    box(boat, -20, -8, 20, 8, 4, -10);  // 4 of it in the water
    Town t(10, 39);
    for (int k = 0; k < 14; ++k) t.put(deck, 9.0f + 2.0f * float(k), -40.0f);  // the first on the bank
    for (int k = 1; k < 14; ++k) t.put(pillar, 9.0f + 2.0f * float(k), 0.0f);
    t.put(boat, 13.0f, -30.0f);
    t.models.back().pos[2] += 15.0f;  // against its side
    t.lower(0, 9, -24.0f, -24.0f);
    const std::vector<float> surface = lake(t, 0.0f);
    t.place.surface = &surface;
    const std::vector<ringstands::Change> way = t.moved();
    std::vector<float> d;
    for (const ringstands::Change& c : way) d.push_back(c.down);
    CHECK_EQ(d.size(), size_t(28));
    if (d.size() != 28) return;
    for (size_t k = 14; k < 28; ++k) CHECK(upright(way[k]));  // the pillars, the boat
    CHECK(near(d[0], -24.0f) && d[1] < -14.0f && d[13] > -4.0f);
    bool falls = true, one = true;
    for (size_t k = 1; k < 14; ++k) {
        falls = falls && d[k] >= d[k - 1] - 0.05f && d[k] - d[k - 1] < 10.0f;
        one = one && std::fabs(d[k] - d[13 + k]) < 1.5f;
    }
    CHECK(falls);
    CHECK(one);
    CHECK(d[27] >= -4.05f && d[27] <= 0.05f);  // no higher than its foot at the water
}

// what a boat carries goes with it, though the pier beside it would have the boat higher still
TEST(ring_stands_a_net_on_its_boat) {
    rsm::Model deck, boat, net;
    box(deck, -11, -10, 11, 10, 0, -4);
    box(boat, -20, -8, 20, 8, 4, -30);
    box(net, -4, -4, 4, 4, 0, -4);  // between its sides and its mast
    Town t(10, 39);
    for (int k = 0; k < 14; ++k) t.put(deck, 9.0f + 2.0f * float(k), -40.0f);
    t.put(boat, 13.0f, -30.0f), t.put(net, 13.0f, -42.0f);
    t.models[14].pos[2] += 15.0f, t.models[15].pos[2] += 17.0f;
    t.lower(0, 9, -24.0f, -24.0f);
    const std::vector<float> surface = lake(t, 0.0f);
    t.place.surface = &surface;
    const std::vector<float> d = t.changes();
    CHECK_EQ(d.size(), size_t(16));
    if (d.size() != 16) return;
    CHECK(near(d[14], -4.0f) && std::fabs(d[15] - d[14]) < 0.2f);
}

// its middle on another's cells, off the map, or no file: not told
TEST(ring_stands_not_on_its_own_ground) {
    rsm::Model tree;
    box(tree, -3, -3, 3, 3, 0, -40);
    Town t;
    t.put(tree, 10.5f, 0.0f);
    t.put(tree, 70.5f, 0.0f);
    t.put(tree, 12.5f, 0.0f);
    t.files[2] = nullptr;
    for (int y = 0; y < 20; ++y) t.m.owner[size_t(y) * size_t(t.m.g.width) + 30] = -1;
    const std::vector<float> d = t.changes();
    CHECK(d.size() == 3 && std::isnan(d[0]) && std::isnan(d[1]) && std::isnan(d[2]));
    t.place.makers = nullptr;
    t.models.resize(1), t.files.resize(1);
    CHECK(std::isnan(t.changes()[0]));
}

// 3.0.27-beta.59 (offline, cmd_fild07 looking north-west: nine palms of cmd_fild04's in the open sea): a sea's map's
// land by its edge is laid on the sea's bed where another map's water lies past it (nearring::sinkBackdrop) - what
// stood on it goes with it: a model by the half of its foot, a crown by its trunk; a boat by the beach stays
TEST(ring_stands_on_land_laid_down) {
    rsm::Model palm, trunk, crown, house, boat;
    box(palm, -3, -3, 3, 3, 0, -40);
    box(trunk, -3, -3, 3, 3, 0, -45);
    box(crown, -12, -12, 12, 12, 0, -30);
    box(house, -20, -10, 80, 10, 0, -50);
    box(boat, -15, -6, 15, 6, 0, -10);
    Town t(0, 59);  // 60 x 20 cells at 0; its columns 0 .. 11 and 40 .. 59 laid down
    std::vector<uint8_t> laid(60 * 20, 0);
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 60; ++x) laid[size_t(y) * 60 + size_t(x)] = x < 12 || x >= 40;
    for (int y = 0; y < 20; ++y)  // the beach's water: its bed at 30 there, its level 10
        for (int x = 0; x < 4; ++x)
            for (float& v : t.makers[size_t(y) * 60 + size_t(x)]) v = 30.0f;
    t.put(palm, 6.5f, 0.0f), t.put(palm, 20.5f, 0.0f);
    t.put(trunk, 11.5f, 0.0f), t.put(crown, 12.3f, -40.0f, kLeaves);  // the trunk on it, its crown over what stays
    t.put(trunk, 39.5f, 0.0f), t.put(crown, 40.3f, -40.0f, kLeaves);  // the other way about
    t.put(house, 11.5f, 0.0f), t.models.back().pos[2] = 75.0f;        // its middle on it, its foot off it
    t.put(boat, 1.5f, 12.0f);                                           // afloat over it
    t.put(crown, 30.5f, -40.0f, kLeaves);                             // held by nothing, over land that stays
    t.put(crown, 50.5f, -40.0f, kLeaves);                             // held by nothing over it
    t.put(palm, 8.5f, 0.0f), t.files.back() = nullptr;               // no file
    const std::vector<uint8_t> goes =
        ringstands::onLaid(t.makers, laid, 60, 20, 10.0f, 10.0f, t.models, t.files);
    CHECK(goes == (std::vector<uint8_t>{1, 0, 1, 1, 0, 0, 0, 0, 0, 1, 0}));
    CHECK(ringstands::onLaid(t.makers, {}, 60, 20, 10.0f, 10.0f, t.models, t.files) == std::vector<uint8_t>(11, 0));
}

// Izlude's great tree on its bank, seen from Prontera: its trunk sank with the bank, its crown, set on it with a gap
// of 2, hung over the sea by the arena it brushes against
TEST(ring_stands_a_crown_goes_with_the_trunk_under_it) {
    rsm::Model trunk, crown, side, house;
    box(trunk, -3, -3, 3, 3, 0, -45);
    box(crown, -40, -12, 40, 12, 0, -10);
    box(side, -12, -12, 12, 12, 0, -10);
    box(house, -20, -10, 20, 10, 0, -60);
    Town t(0, 59);  // 60 x 20 cells at 0; its columns 0 .. 11 laid down
    std::vector<uint8_t> laid(60 * 20, 0);
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 12; ++x) laid[size_t(y) * 60 + size_t(x)] = 1;
    t.put(trunk, 9.5f, 0.0f), t.put(crown, 9.5f, -47.0f, kLeaves);     // over the trunk's top, by a house that stays
    t.put(house, 15.4f, 0.0f);
    t.put(side, 5.0f, -47.0f, kLeaves), t.put(side, 4.8f, -56.0f, kLeaves);  // held by the crown, by one another
    t.put(house, 1.0f, 0.0f), t.models.back().pos[2] = 60.0f;          // the other way about, a row further on:
    t.put(trunk, 14.5f, 0.0f), t.models.back().pos[2] = 60.0f;         // a trunk that stays, its crown by one that goes
    t.put(crown, 14.0f, -47.0f, kLeaves), t.models.back().pos[2] = 60.0f;
    t.put(house, 8.0f, 0.0f), t.models.back().pos[2] = 60.0f;
    const std::vector<uint8_t> goes =
        ringstands::onLaid(t.makers, laid, 60, 20, 10.0f, std::nanf(""), t.models, t.files);
    CHECK(goes == (std::vector<uint8_t>{1, 1, 0, 1, 1, 1, 0, 0, 1}));
}

// what hangs by several at one distance goes with the most of them
TEST(ring_stands_a_deck_goes_with_the_most_of_its_posts) {
    rsm::Model post, deck;
    box(post, -2, -2, 2, 2, 0, -20);
    box(deck, -42, -4, 42, 4, 0, -4);
    Town t(0, 59);
    std::vector<uint8_t> laid(60 * 20, 0);
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 12; ++x) laid[size_t(y) * 60 + size_t(x)] = 1;
    t.put(deck, 10.0f, -12.0f);  // its posts reach up past it
    for (const float x : {6.5f, 8.5f, 10.5f, 13.5f}) t.put(post, x, 0.0f);
    t.put(deck, 12.0f, -12.0f), t.models.back().pos[2] = 60.0f;
    for (const float x : {8.5f, 10.5f, 13.5f, 15.5f}) t.put(post, x, 0.0f), t.models.back().pos[2] = 60.0f;
    const std::vector<uint8_t> goes =
        ringstands::onLaid(t.makers, laid, 60, 20, 10.0f, std::nanf(""), t.models, t.files);
    CHECK(goes == (std::vector<uint8_t>{1, 1, 1, 1, 0, 0, 1, 1, 0, 0}));  // three of four; two of four: it stays
}

// 3.0.27-beta.68 (from moc_fild02 301,265, where players stand: vines in the sky): a tree of the woods is a trunk, its
// leaves and its vines, each a model of its own, and the seam goes through it. What grows goes with what it grows on
TEST(ring_stands_what_grows_goes_with_its_trunk) {
    rsm::Model trunk, leaves, vine;
    box(trunk, -3, -3, 3, 3, 0, -45);
    box(leaves, -25, -12, 25, 12, 0, -20);
    box(vine, -8, -8, 8, 8, 0, -60);
    Town t(0, 59);
    std::vector<uint8_t> out;
    const auto put = [&](const rsm::Model& f, float column, float y, const char* file, bool left) {
        t.put(f, column, y, file), out.push_back(left);
        return out.size() - 1;
    };
    // its trunk left out: they go, the vine though it reaches the ground, the leaves held by leaves too
    const size_t gone = put(trunk, 6.0f, 0.0f, kTrunk, true);
    const size_t vineGone = put(vine, 7.0f, 0.0f, kVine, false);
    const size_t leavesGone = put(leaves, 7.0f, -40.0f, kLeaves, false);
    const size_t byThem = put(leaves, 11.0f, -45.0f, kLeaves, false);
    // its trunk stays: back
    const size_t stays = put(trunk, 22.0f, 0.0f, kTrunk, false);
    const size_t back = put(leaves, 21.0f, -40.0f, kLeaves, true);
    const size_t blossomBack = put(leaves, 23.0f, -40.0f, kBlossom, true);
    // between two trunks: by the one that stays, however near the other
    const size_t left = put(trunk, 32.0f, 0.0f, kTrunk, true);
    const size_t right = put(trunk, 35.0f, 0.0f, kTrunk, false);
    const size_t between = put(leaves, 32.9f, -40.0f, kLeaves, false);
    const size_t nearest = put(trunk, 36.0f, 0.0f, kTrunk, false);
    const size_t leftToo = put(trunk, 31.5f, 0.0f, kTrunk, true);  // told last, nearer to the leaves than the right one
    const size_t ofTwo = put(leaves, 35.8f, -40.0f, kLeaves, true);
    // by leaves whose trunk stays, its own nearer one gone: with its own
    const size_t farOff = put(trunk, 46.0f, 0.0f, kTrunk, false);
    const size_t itsOwn = put(leaves, 47.5f, -40.0f, kLeaves, false);
    const size_t other = put(leaves, 51.5f, -40.0f, kLeaves, false);
    const size_t otherTrunk = put(trunk, 52.5f, 0.0f, kTrunk, true);
    // past the map's edge by the half of them: no ground there
    const size_t atEdge = put(trunk, 0.5f, 0.0f, kTrunk, true);
    t.models.back().pos[2] = 60.0f;
    const size_t pastIt = put(leaves, 0.3f, -40.0f, kLeaves, false);
    t.models.back().pos[2] = 60.0f;
    // back by the trunk itself alone, not by the leaves on it: a crown of its own there, its trunk nowhere; a vine by
    // those that are back
    const size_t farLeaves = put(leaves, 17.6f, -40.0f, kLeaves, true);
    const size_t vineBack = put(vine, 18.0f, 0.0f, kVine, true);
    const ringstands::Grown got = ringstands::grownOn(t.place, t.models, t.files, out);
    CHECK(got.out.size() == out.size() && got.on.size() == out.size());
    CHECK(got.out[farLeaves] && !got.out[vineBack]);
    CHECK(got.out[atEdge] && got.out[pastIt]);
    CHECK_EQ(got.on[vineBack], int32_t(stays));
    CHECK(got.out[gone] && got.out[vineGone] && got.out[leavesGone] && got.out[byThem]);
    CHECK(!got.out[stays] && !got.out[back] && !got.out[blossomBack]);
    CHECK_EQ(got.on[back], int32_t(stays));
    CHECK_EQ(got.on[blossomBack], int32_t(stays));
    CHECK_EQ(got.on[stays], -1);
    CHECK(got.out[left] && !got.out[right] && !got.out[between] && !got.out[ofTwo] && !got.out[nearest]);
    CHECK(got.out[leftToo]);
    CHECK_EQ(got.on[between], int32_t(right));
    CHECK_EQ(got.on[ofTwo], int32_t(nearest));
    CHECK(!got.out[farOff] && !got.out[itsOwn] && got.out[otherTrunk] && got.out[other]);
    CHECK_EQ(got.on[byThem], int32_t(gone));
}

// what does not grow on another is as it was: a bridge's span by one left out, a plant standing on the ground by
// itself (Mjolnir's great sprouts, a vine by their name), leaves dug in a hillside, a vine that touches nothing; a
// bush holds no leaves
TEST(ring_stands_what_stands_by_itself_stays) {
    rsm::Model trunk, leaves, span, sprout, bush;
    box(trunk, -3, -3, 3, 3, 0, -45);
    box(leaves, -25, -12, 25, 12, 0, -20);
    box(span, -20, -5, 20, 5, 0, -4);
    box(sprout, -8, -8, 8, 8, 0, -30);
    box(bush, -6, -6, 6, 6, 0, -12);
    Town t(0, 49);  // a hill of 40 from its column 50 on
    std::vector<uint8_t> out;
    const auto put = [&](const rsm::Model& f, float column, float y, const char* file, bool left) {
        t.put(f, column, y, file), out.push_back(left);
        return out.size() - 1;
    };
    put(span, 4.0f, -30.0f, kWoodenBridge, true), put(span, 8.0f, -30.0f, kWoodenBridge, false);
    put(trunk, 15.0f, 0.0f, kTrunk, true), put(sprout, 15.5f, 0.0f, kSprout, false);
    put(trunk, 22.0f, 0.0f, kTrunk, false), put(sprout, 22.5f, 0.0f, kSprout, true);
    put(sprout, 30.0f, 0.0f, kVine, false), put(sprout, 34.0f, 0.0f, kVine, true);  // nothing by them
    put(trunk, 48.0f, 0.0f, kTrunk, true), put(leaves, 50.5f, -36.0f, kLeaves, false);
    put(trunk, 55.0f, -40.0f, kTrunk, true), put(leaves, 55.0f, -80.0f, kLeaves, false), t.files.back() = nullptr;
    CHECK(ringstands::grownOn(t.place, t.models, t.files, out).out == out);
    const size_t held = put(trunk, 40.0f, 0.0f, kTrunk, true);
    const size_t byBush = put(leaves, 41.0f, -16.0f, kLeaves, false);
    const size_t low = put(bush, 42.0f, -8.0f, kBush, false);
    const size_t hangs = put(sprout, 41.0f, -30.0f, kSprout, false);  // the sprout off the ground: a vine as any
    // leaves dug in the hillside bring none back, but hold what is by them, and take that with them
    const size_t dug = put(leaves, 50.5f, -36.0f, kLeaves, false);
    t.models.back().pos[2] = 60.0f;
    const size_t none = put(leaves, 46.0f, -40.0f, kLeaves, true);
    t.models.back().pos[2] = 60.0f;
    const size_t stays = put(sprout, 46.5f, -20.0f, kVine, false);
    t.models.back().pos[2] = 60.0f;
    const size_t dugOut = put(leaves, 50.5f, -36.0f, kLeaves, true);
    t.models.back().pos[2] = -60.0f;
    const size_t goes = put(sprout, 47.5f, -20.0f, kVine, false);
    t.models.back().pos[2] = -60.0f;
    // 5 over the ground they lie on it, 7 over it they hang; so by a quarter of their foot
    const auto over = [&](float column, float row, float y) {  // some leaves, the trunk by them left out
        put(trunk, column + 1.0f, 0.0f, kTrunk, true), t.models.back().pos[2] = row;
        const size_t at = put(leaves, column, y, kLeaves, false);
        t.models.back().pos[2] = row;
        return at;
    };
    const size_t lie = over(15.0f, 60.0f, -5.0f), hang = over(25.0f, 60.0f, -7.0f);
    const size_t aLittle = over(47.9f, -30.0f, -36.0f), aThird = over(49.1f, 30.0f, -36.0f);
    const ringstands::Grown got = ringstands::grownOn(t.place, t.models, t.files, out);
    CHECK(!got.out[dug] && got.out[none] && !got.out[stays] && got.out[dugOut] && got.out[goes]);
    CHECK(got.out[held] && got.out[byBush] && !got.out[low] && got.out[hangs]);
    CHECK(!got.out[lie] && got.out[hang] && got.out[aLittle] && !got.out[aThird]);
    CHECK_EQ(got.on[low], -1);
    t.place.makers = nullptr;
    CHECK(ringstands::grownOn(t.place, t.models, t.files, out).out == out);
}

// those back over other cells than the neighbour's own go as what they grow on does, not into the ground there
TEST(ring_stands_leaves_over_our_cells_go_with_their_trunk) {
    rsm::Model trunk, leaves;
    box(trunk, -3, -3, 3, 3, 0, -45);
    box(leaves, -25, -12, 25, 12, 0, -20);
    Town t(0, 59);
    t.lower(0, 5, 12.0f, 12.0f);
    for (int y = 0; y < 20; ++y)  // its columns 0 and 1 ours now
        for (int x = 0; x < 2; ++x) t.m.owner[size_t(y) * size_t(t.m.g.width) + size_t(20 + x)] = -1;
    t.put(trunk, 3.5f, 0.0f, kTrunk), t.put(leaves, 1.5f, -40.0f, kLeaves), t.put(leaves, 0.5f, -40.0f, kLeaves);
    t.put(leaves, 4.5f, -40.0f, kLeaves);
    const auto downs = [&](const std::vector<int32_t>& on) {
        std::vector<float> out;
        for (const auto& c : ringstands::changesOf(t.m, t.place, t.models, t.files, {}, on)) out.push_back(c.down);
        return out;
    };
    std::vector<float> d = downs({});
    CHECK(near(d[0], 12.0f) && std::isnan(d[1]) && std::isnan(d[2]) && near(d[3], 12.0f));
    d = downs({-1, 0, -1, 0});
    CHECK(near(d[0], 12.0f) && near(d[1], 12.0f) && std::isnan(d[2]) && near(d[3], 12.0f));
    for (float& v : t.m.g.cells[size_t(t.m.g.width) * 10 + 24].h) v = -80.0f;  // a pillar under the fourth: none there
    CHECK(std::isfinite(downs({-1, 0, -1, -1})[3]) && std::isnan(downs({-1, 0, -1, 0})[3]));
    for (float& v : t.m.g.cells[size_t(t.m.g.width) * 10 + 24].h) v = 12.0f + kLift;
    // our ground 5 deep in the leaves' foot as they go: they lie on it; 7 deep: none there
    const auto ours = [&](float y) {
        for (int row = 0; row < 20; ++row)
            for (float& v : t.m.g.cells[size_t(row) * size_t(t.m.g.width) + 21].h) v = y + kLift;
    };
    ours(-40.0f + 12.0f - 5.0f);
    CHECK(near(downs({-1, 0, -1, -1})[1], 12.0f));
    ours(-40.0f + 12.0f - 7.0f);
    CHECK(std::isnan(downs({-1, 0, -1, -1})[1]));
    for (int row = 0; row < 20; ++row) t.m.g.cells[size_t(row) * size_t(t.m.g.width) + 21].top = -1;
    CHECK(near(downs({-1, 0, -1, -1})[1], 12.0f));  // no ground there: none to stand in
    for (int row = 0; row < 20; ++row) t.m.g.cells[size_t(row) * size_t(t.m.g.width) + 21].top = 0;
    ours(0.0f);
    t.files[0] = nullptr;  // what they grow on not there
    CHECK(std::isnan(downs({-1, 0, -1, -1})[1]));
}

// 3.0.27-beta.59: a town laid by its portal over our field's cells
namespace {

// a field of ours 40 x 30, flat at 0; a town of 60 x 30, its floor at 0, laid over ours from our column 20 on and
// lifted by 30 up (-y): its columns 0 .. 19 lie over ours, our ground 30 lower than theirs
struct Over {
    gnd::Ground ours = flat(40, 30, 0.0f), g = flat(60, 30, 0.0f);
    nearring::Merged m;
    ringslopes::Heights makers;
    ringstands::Place place;
    std::vector<float> surface;
    std::vector<rsw::Model> models;
    std::vector<const rsm::Model*> files;
    Over() {
        m = nearring::merge(ours, {{&g, 60.0f, 0.0f, -30.0f}});
        makers = ringslopes::heightsOf(g);
        place.makers = &makers, place.width = 60, place.height = 30, place.zoom = 10.0f;
        place.x0 = 20, place.y0 = 0, place.index = 0, place.lift = -30.0f;
    }
    size_t cell(int x, int y) const { return size_t(y) * size_t(m.g.width) + size_t(20 + x); }
    // our ground under the town's columns x0 .. x1: from `by` lower at x0's west side to `to` at x1's east one
    void lower(int x0, int x1, float by, float to) {
        for (int y = 0; y < 30; ++y)
            for (int x = x0; x <= x1; ++x)
                for (int k = 0; k < 4; ++k)
                    m.g.cells[cell(x, y)].h[k] +=
                        by + (to - by) * float(x - x0 + (k == 1 || k == 3)) / float(x1 - x0 + 1);
    }
    // the ring's water over our cells of the town's columns x0 .. x1, and the town's own level (as made)
    void flood(int x0, int x1, float level, float theirs) {
        surface.resize(m.g.cells.size() * 4, std::nanf(""));
        for (int y = 0; y < 30; ++y)
            for (int x = x0; x <= x1; ++x)
                for (size_t k = 0; k < 4; ++k) surface[cell(x, y) * 4 + k] = level;
        place.water = theirs, place.surface = &surface;
    }
    // the town's floor of its columns x0 .. x1 at y
    void made(int x0, int x1, float y) {
        for (int row = 0; row < 30; ++row)
            for (int x = x0; x <= x1; ++x)
                for (float& v : makers[size_t(row) * 60 + size_t(x)]) v = y;
    }
    void put(const rsm::Model& f, float column, float y, const char* file = "") {
        rsw::Model at;
        at.file = file;
        at.pos[0] = (column - 30.0f) * 10.0f, at.pos[1] = y, at.pos[2] = 5.0f;
        models.push_back(at), files.push_back(&f);
    }
    std::vector<int> stay() const {
        std::vector<int> out;
        for (const uint8_t s : ringstands::overOurs(m, place, models, files)) out.push_back(s);
        return out;
    }
    std::vector<ringstands::Change> moved() {
        place.overOurs = true;
        return ringstands::changesOf(m, place, models, files);
    }
};

}  // namespace

// Prontera's gate, its tower and a tree by it over prt_fild08's painted copy, the town 30 over that: they stay, though
// their feet are 30 off our ground, and go down onto it; one on the town's own cells is no question of this; without
// the word for it (Place::overOurs) none of ours is touched
TEST(ring_stands_a_towns_gate_over_our_field) {
    rsm::Model gate, tower, tree, house;
    box(gate, -20, -5, 20, 5, 0, -60);
    box(tower, -8, -8, 8, 8, 0, -90);
    box(tree, -3, -3, 3, 3, 0, -40);
    box(house, -10, -10, 10, 10, 0, -50);
    Over t;
    t.put(gate, 10.5f, 0.0f), t.put(tower, 13.0f, 0.0f), t.put(tree, 4.5f, 0.0f), t.put(house, 30.5f, 0.0f);
    CHECK(t.stay() == (std::vector<int>{1, 1, 1, 0}));
    CHECK(!nearring::sitsOnOurs(t.m, t.ours, 105.0f, 0.0f - 30.0f, 5.0f));  // the gate, as before .59
    const std::vector<ringstands::Change> plain = ringstands::changesOf(t.m, t.place, t.models, t.files);
    CHECK(std::isnan(plain[0].down) && near(plain[3].down, 0.0f));
    const std::vector<ringstands::Change> d = t.moved();
    for (size_t k = 0; k < 3; ++k) CHECK(near(d[k].down, 30.0f) && upright(d[k]));
    CHECK(near(d[3].down, 0.0f));
}

// Amatsu's cherry trees over ama_fild01's lawn: a crown is a file of its own, its foot 40 over its trunk's. On a mound
// of ours 40 high the crown's foot met our ground and stayed, the trunk went: a crown lying on the grass. By the
// place's ground one verdict for both; on the lawn both stay
TEST(ring_stands_a_trunk_and_its_crown_one_verdict) {
    rsm::Model trunk, crown;
    box(trunk, -3, -3, 3, 3, 0, -45);
    box(crown, -12, -12, 12, 12, 0, -30);
    Over t;
    t.lower(0, 6, -70.0f, -70.0f);  // 40 over the town's floor as laid
    t.put(trunk, 3.5f, 0.0f), t.put(crown, 3.5f, -40.0f, kLeaves);
    t.put(trunk, 13.5f, 0.0f), t.put(crown, 13.5f, -40.0f, kLeaves);
    t.put(trunk, 16.5f, 0.0f), t.put(crown, 16.5f, -40.0f, kLeaves);
    CHECK(nearring::sitsOnOurs(t.m, t.ours, 35.0f, -40.0f - 30.0f, 5.0f));  // the crown, as before .59
    CHECK(!nearring::sitsOnOurs(t.m, t.ours, 35.0f, 0.0f - 30.0f, 5.0f));   // its trunk
    CHECK(t.stay() == (std::vector<int>{0, 0, 1, 1, 1, 1}));
}

// Izlude over prt_fild08's sea: its hedges stand on its island, ours is water there - out they stay; its pier's posts
// stand in the one sea of both - they stay, by the water
TEST(ring_stands_a_towns_land_over_our_sea) {
    rsm::Model hedge, post;
    box(hedge, -20, -4, 20, 4, 0, -12);
    box(post, -3, -3, 3, 3, 0, -40);
    Over t;
    t.lower(0, 19, 25.0f, 25.0f);  // our bed at 25, our sea at 5; the town's level there as made: 35, 5 with its lift
    t.flood(0, 19, 5.0f, 35.0f);
    t.made(0, 9, 55.0f);           // its own bed under its columns 0 .. 9: 25 with its lift
    t.put(post, 4.5f, 55.0f), t.put(hedge, 14.5f, 0.0f);
    CHECK(t.stay() == (std::vector<int>{1, 0}));
    t.place.water = 60.0f;  // its sea 25 lower than ours there: two waters
    t.made(0, 9, 80.0f);
    CHECK(t.stay() == (std::vector<int>{0, 0}));
}

// Einbech's sheds and rails on ein_fild09's cliff, a piece of Glast Heim's tower by gef_fild08: the two slopes only
// cross there, some cells wide - no copy of the town's edge. They go; on a square of 7 cells they stay
TEST(ring_stands_where_two_slopes_cross) {
    rsm::Model shed;
    box(shed, -8, -8, 8, 8, 0, -30);
    Over t;
    t.lower(0, 19, -60.0f, 60.0f);  // 6 a cell across: within 10 of the shed's on 4 cells of them
    t.put(shed, 9.5f, 0.0f);
    CHECK(t.stay() == (std::vector<int>{0}));
    Over u;
    u.lower(0, 6, -60.0f, -60.0f), u.lower(13, 19, 60.0f, 60.0f);  // 6 cells alike between a height and a pit
    u.put(shed, 9.5f, 0.0f);
    CHECK(u.stay() == (std::vector<int>{0}));
    Over w;
    w.lower(0, 5, -60.0f, -60.0f), w.lower(13, 19, 60.0f, 60.0f);  // 7
    w.put(shed, 9.5f, 0.0f);
    CHECK(w.stay() == (std::vector<int>{1}));
}

// Prontera castle's gate house at prt_fild01's portal: its towers stand on the lawn both maps have, the walls between
// them and the gate at a moat the field's makers left out, some cells alike there - what touches is one building. A
// wall's piece where our ground lies 40 off is left out of it, the rest stays
TEST(ring_stands_what_touches_is_one_building) {
    rsm::Model tower, wall, shed;
    box(tower, -8, -8, 8, 8, 0, -60);
    box(wall, -20, -4, 20, 4, 0, -40);
    box(shed, -4, -4, 4, 4, 0, -20);
    Over t;
    t.lower(8, 10, 40.0f, 40.0f), t.lower(15, 19, 40.0f, 40.0f);  // ours: alike on 0 .. 7 and on 11 .. 14
    t.put(tower, 4.5f, 0.0f), t.put(wall, 7.2f, 0.0f), t.put(wall, 9.5f, 0.0f), t.put(tower, 12.2f, 0.0f);
    CHECK(t.stay() == (std::vector<int>{1, 1, 0, 1}));
    Over u;  // the same tower with nothing by it
    u.lower(8, 10, 40.0f, 40.0f), u.lower(15, 19, 40.0f, 40.0f);
    u.put(shed, 4.5f, 0.0f), u.put(tower, 12.5f, 0.0f);
    CHECK(u.stay() == (std::vector<int>{1, 0}));
}

// Izlude's great tree by prt_fild06: it stands on the town's bank, its middle over the water a cell on - and by that it
// stayed, bank and all under our sea: in the air over it, its leaves with it. By what its foot stands on
TEST(ring_stands_a_tree_on_a_bank_our_sea_covers) {
    rsm::Model trunk, crown;
    box(trunk, -12, -12, 12, 12, 0, -45);
    box(crown, -25, -25, 25, 25, 0, -20);
    Over t;
    t.lower(0, 19, 25.0f, 25.0f);  // our bed at 25, our sea at 5; the town's level there as made: 35, 5 with its lift
    t.flood(0, 19, 5.0f, 35.0f);
    t.made(0, 9, 55.0f);           // its own bed under its columns 0 .. 9, its bank at 0 from there on
    t.put(trunk, 9.5f, 0.0f), t.put(crown, 6.5f, -40.0f, kLeaves), t.put(crown, 9.5f, -40.0f, kLeaves);
    CHECK(t.stay() == (std::vector<int>{0, 0, 0}));
}

// what hangs goes with what holds it, its own place not asked: a pier's deck with its posts, a crown with its trunk
// (Amatsu's over a brook of ours; the crown of a tree that goes over the lawn beside it), a banner with the wall by it.
// A pipe held by nothing: over the land as the makers hung it, over the water it goes
TEST(ring_stands_what_hangs_with_what_holds_it) {
    rsm::Model post, slab, wall, banner, pipe, trunk, crown;
    box(post, -3, -3, 3, 3, 0, -40);
    box(slab, -20, -8, 20, 8, 0, -4);
    box(wall, -5, -20, 5, 20, 0, -40);
    box(banner, -4, -1, 4, 1, 0, -8);
    box(pipe, -10, -3, 10, 3, 0, -6);
    box(trunk, -3, -3, 3, 3, 0, -45);
    box(crown, -30, -12, 30, 12, 0, -30);
    Over t;
    t.lower(0, 9, 25.0f, 25.0f);
    t.flood(0, 9, 5.0f, 35.0f);
    t.made(0, 9, 55.0f);
    t.put(post, 2.5f, 55.0f), t.put(slab, 3.5f, 15.0f), t.put(slab, 7.0f, 15.0f), t.put(pipe, 7.0f, -20.0f);
    CHECK(t.stay() == (std::vector<int>{1, 1, 1, 0}));
    Over u;
    u.lower(0, 3, 40.0f, 40.0f), u.lower(12, 12, 40.0f, 40.0f);
    u.put(trunk, 5.5f, 0.0f), u.put(crown, 3.5f, -40.0f, kLeaves);  // a brook of ours under its crown
    u.put(wall, 13.5f, 0.0f), u.put(banner, 12.6f, -30.0f);         // another under the banner
    u.put(pipe, 17.5f, -20.0f);
    CHECK(u.stay() == (std::vector<int>{1, 1, 1, 1, 1}));
    Over v;
    v.lower(0, 3, 40.0f, 40.0f);
    v.put(trunk, 2.5f, 0.0f), v.put(crown, 5.5f, -40.0f, kLeaves);
    CHECK(v.stay() == (std::vector<int>{0, 0}));
}

// ... but nothing of ours by the town's own that it touches (offline, alde_gld over yuno_fild01 and yuno_fild12): a
// bridge over the town's water went on from its shore span by span over our meadow, to end on the grass
TEST(ring_stands_no_bridge_goes_on_over_our_meadow) {
    rsm::Model span;
    box(span, -21, -10, 21, 10, 0, -4);
    Over t;
    t.flood(0, 25, std::nanf(""), 35.0f);  // the town's water, none of the ring's over our cells
    t.made(0, 25, 55.0f);
    for (const float column : {22.0f, 18.0f, 14.0f, 10.0f}) t.put(span, column, 15.0f);
    CHECK(t.stay() == (std::vector<int>{0, 0, 0, 0}));
}

// most of them tell how far the town lies over our copy of it: a house where ours lies 25 further off goes, as a tree
// on the town's own hill does; next to the town's own ground it goes on (a wall by the seam)
TEST(ring_stands_as_far_off_as_most_of_them) {
    rsm::Model house, wall;
    box(house, -8, -8, 8, 8, 0, -30);
    box(wall, -5, -20, 5, 20, 0, -40);
    Over t;
    t.lower(0, 7, 25.0f, 25.0f), t.lower(8, 16, 60.0f, 60.0f);  // the seam's last three columns as they were
    t.put(house, 3.5f, 0.0f), t.put(wall, 18.5f, 0.0f), t.put(wall, 19.5f, 0.0f);
    CHECK(t.stay() == (std::vector<int>{0, 1, 1}));
}
