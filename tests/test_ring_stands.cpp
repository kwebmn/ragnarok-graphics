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
    void put(const rsm::Model& f, float column, float y) {
        rsw::Model at;
        at.pos[0] = (column - 30.0f) * 10.0f, at.pos[1] = y, at.pos[2] = 5.0f;
        models.push_back(at), files.push_back(&f);
    }
    std::vector<float> changes() const { return ringstands::changesOf(m, place, models, files, given); }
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

bool near(float a, float b) { return std::fabs(a - b) < 0.05f; }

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
    rsm::Model wall;
    box(wall, -40, -4, 1, 4, 0, -48);  // four cells of the floor, its middle past the step
    Town t;
    t.put(wall, 30.0f, 0.0f);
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
    t.put(trunk, 31.0f, -40.0f);  // on the land behind the step, by its edge
    t.put(crown, 28.0f, -80.0f);  // its middle over the floor
    t.put(trunk, 10.0f, 0.0f);
    t.put(crown, 26.5f, -40.0f);  // that land at its bottom by one side
    t.models[2].pos[0] = t.models[3].pos[0];
    t.lower(0, 29, 5.0f, 5.0f);
    t.lower(30, 59, 35.0f, 35.0f);
    const std::vector<float> d = t.changes();
    CHECK_EQ(d.size(), size_t(4));
    if (d.size() != 4) return;
    CHECK(near(d[0], 35.0f) && near(d[1], 35.0f));
    CHECK(near(d[2], 5.0f) && std::fabs(d[3] - 5.0f) < 3.0f);
}

// a bridge over a gorge, one bank laid down: its pieces evenly from the one's change to the other's, whatever the
// gorge's bottom under them did; what reaches a bank by its end goes with that bank
TEST(ring_stands_a_bridge_evenly) {
    rsm::Model piece;
    box(piece, -26, -10, 26, 10, 0, -6);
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
    box(piece, -26, -10, 26, 10, 0, -6);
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
    box(piece, -26, -10, 26, 10, 0, -6);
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
    box(lantern, -10, -2, 10, 2, 0, -8);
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
    CHECK(d.size() == 3 && near(d[0], 0.0f) && near(d[1], 0.0f) && near(d[2], 35.0f));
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
    const std::vector<float> d = t.changes();
    CHECK_EQ(d.size(), size_t(28));
    if (d.size() != 28) return;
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
