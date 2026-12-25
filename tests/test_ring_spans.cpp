// 3.0.27-beta.68 (mjolnir_04 385,172, where players come out of mjolnir_05): the ends of the neighbours' bridges cut by
// the seam (core/ring_spans)
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "core/ring_spans.hpp"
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

void quad(rsm::Model& f, const float (&p)[4][3]) {
    rsm::Face a, b;
    for (int c = 0; c < 3; ++c)
        for (int k = 0; k < 3; ++k) a.pos[c][k] = p[c][k], b.pos[c][k] = p[c + 1][k];
    f.faces.push_back(a), f.faces.push_back(b);
    for (const auto& at : p)
        for (int k = 0; k < 3; ++k) f.lo[k] = std::min(f.lo[k], at[k]), f.hi[k] = std::max(f.hi[k], at[k]);
}

// a block, its top at 0 (up is -y); a level face on it or none; its middle so far off its place, along it and across
rsm::Model block(float length, float high, float wide, bool level = true, float along = 0.0f, float across = 0.0f) {
    rsm::Model f;
    const float x0 = along - length * 0.5f, x1 = along + length * 0.5f;
    const float z0 = across - wide * 0.5f, z1 = across + wide * 0.5f;
    quad(f, {{x0, high, z0}, {x1, high, z0}, {x0, 0, z0}, {x1, 0, z0}});
    quad(f, {{x0, high, z1}, {x1, high, z1}, {x0, 0, z1}, {x1, 0, z1}});
    if (level) quad(f, {{x0, 0, z0}, {x1, 0, z0}, {x0, 0, z1}, {x1, 0, z1}});
    return f;
}

// one whose walk rises from 10 lower at its first end to the last third of it, level on from there
rsm::Model ramp() {
    rsm::Model f = block(40, 3, 20, false);
    const float at[][2] = {{-20, 10}, {-14, 10}, {-6, 0}, {20, 0}};
    for (int k = 0; k < 3; ++k) {
        const float *a = at[k], *b = at[k + 1];
        quad(f, {{a[0], a[1], -10}, {b[0], b[1], -10}, {a[0], a[1], 10}, {b[0], b[1], 10}});
    }
    return f;
}

const char kBridge[] = "\xB4\xD9\xB8\xAE" "02.rsm";      // a bridge
const char kBridgeEnd[] = "\xB4\xD9\xB8\xAE" "01.rsm";   // its end piece
const char kRails[] = "\xB7\xB9\xC0\xCF" "01.rsm";       // rails
const char kWall[] = "\xBA\xAE" "1.rsm", kFence[] = "\xBF\xEF\xC5\xB8\xB8\xAE" "1.rsm";
const char kPost[] = "\xB1\xE2\xB5\xD5" "1.rsm";
const char kLeaves[] = "\xB3\xAA\xB9\xB5\xC0\xD9" "3.rsm";
const char kPlants[] = "\xB3\xAA\xB9\xAB\xC0\xE2\xC3\xCA\xB2\xC9";  // the folder of trees, weeds and flowers
const std::string kTrunk = std::string(kPlants) + "\\\xB3\xAA\xB9\xAB" "01.rsm";
const std::string kBush = std::string(kPlants) + "\\\xB4\xFD\xBA\xD2" "01.rsm";

// ours 20 x 20 cells at 0; the neighbour 60 x 20 east of it, lifted by 7: a gorge, level with ours in the ring (or
// deeper), and from its column 16 on a bank 40 higher; a walk from there to the west, 2 over the bank, its last piece
// over our cells. `north`: the same with the neighbour north of ours, its columns to the north
struct Gorge {
    static constexpr float kLift = 7.0f;
    bool north = false;
    gnd::Ground ours = flat(20, 20, 0.0f), g;
    nearring::Merged m;
    ringslopes::Heights makers;
    ringstands::Place place;
    std::vector<rsw::Model> models;
    std::vector<const rsm::Model*> files;
    std::vector<uint8_t> out;
    std::vector<float> surface;
    std::vector<rsw::Model> own;  // ours, by our own measure
    std::vector<const rsm::Model*> ownFiles;
    rsm::Model piece = block(40, 3, 20), post = block(6, 60, 6);

    explicit Gorge(int bankFrom = 16, float deep = 0.0f, bool toNorth = false) : north(toNorth) {
        g = north ? flat(20, 60, -kLift) : flat(60, 20, -kLift);
        for (size_t at = 0; at < g.cells.size(); ++at)
            for (float& v : g.cells[at].h)
                v = int(north ? at / 20 : at % 60) < bankFrom ? -kLift + deep : -kLift - 40.0f;
        m = nearring::merge(ours, {{&g, north ? 0.0f : 80.0f, north ? 80.0f : 0.0f, kLift}});
        makers = ringslopes::heightsOf(g);
        place.makers = &makers, place.width = g.width, place.height = g.height, place.zoom = 10.0f;
        place.x0 = north ? 0 : 20, place.y0 = north ? 20 : 0, place.index = 0, place.lift = kLift;
    }
    static float x(float column) { return (column - 30.0f) * 10.0f; }  // by the neighbour's own measure
    // a model with its middle at a column, its top so much over the gorge's ground
    size_t put(const rsm::Model& f, float column, float over, const std::string& file, bool cut = false) {
        rsw::Model at;
        at.file = file;
        at.pos[north ? 2 : 0] = x(column), at.pos[1] = -kLift - over, at.pos[north ? 0 : 2] = 5.0f;
        at.rot[1] = north ? 90.0f : 0.0f;
        models.push_back(at), files.push_back(&f), out.push_back(cut);
        return models.size() - 1;
    }
    // the walk: four pieces from the bank (columns 16-20, 12-16, 8-12, 4-8), a fifth over our cells and past them
    void walk(const char* file = kBridge, float over = 42.0f) {
        for (const float column : {18.0f, 14.0f, 10.0f, 6.0f}) put(piece, column, over, file);
        put(piece, 2.0f, over, file, true);
    }
    // one of ours with its middle at a column of the neighbour's (ours end at 0), its top so much over our ground
    void putOurs(const rsm::Model& f, float column, float over, const char* file) {
        rsw::Model at;
        at.file = file;
        at.pos[0] = column * 10.0f + 100.0f, at.pos[1] = -over, at.pos[2] = 5.0f;
        own.push_back(at), ownFiles.push_back(&f);
    }
    ringspans::Ends ends() {
        place.surface = surface.empty() ? nullptr : &surface;
        return ringspans::endsOf(m, place, models, files, out, moved({{}, out}),
                                 {&own, &ownFiles, -400.0f, -kLift, 0.0f});
    }
    // where they go with those ends
    std::vector<ringstands::Change> moved(const ringspans::Ends& e) const {
        std::vector<const rsm::Model*> shown = files;
        for (size_t k = 0; k < shown.size(); ++k)
            if (e.out[k]) shown[k] = nullptr;
        return ringstands::changesOf(m, place, models, shown, {}, {}, e.lands);
    }
    // the height of one's top over the gorge's ground, at a column
    float over(const std::vector<ringstands::Change>& by, size_t k, float column) const {
        return -kLift - (models[k].pos[1] + by[k].at(models[k], x(column), 5.0f));
    }
};

bool near(float a, float b, float by = 0.5f) { return std::fabs(a - b) < by; }

}  // namespace

TEST(ring_spans_a_bridge_comes_down_to_our_ground) {
    for (int which = 0; which < 7; ++which) {
        Gorge w(13, 20.0f);  // its own ground deeper: not to that, under the pieces left out
        w.walk(kBridge, 45.0f);
        if (which == 1) w.models[2].rot[1] = w.models[4].rot[1] = 180.0f;
        const float off = which == 2 ? 30.0f : which == 6 ? -30.0f : 0.0f, aside = off * 0.2f;
        w.piece = block(40, 3, 20, true, off, aside);  // by no matter which place
        for (rsw::Model& at : w.models) at.pos[0] -= off, at.pos[2] -= aside;
        if (which == 3) w.put(w.piece, -2.0f, 45.0f, kBridge, true);  // another one over ours
        for (int y = 0; which == 4 && y < 20; ++y) w.m.g.cells[size_t(y) * 80 + 19].top = -1;  // a gap by the seam
        if (which == 5) w.put(w.piece, 24.0f, 5.0f, kPost);  // a thing no bridge
        const ringspans::Ends e = w.ends();
        CHECK_EQ(e.lands.size(), size_t(2));  // its end, and where its bank holds it: as it lies there now
        if (e.lands.size() != 2) continue;
        CHECK_EQ(e.lands[0].of, 3);
        CHECK(near(e.lands[0].x, w.x(4)) && near(e.lands[0].z, 5.0f));
        CHECK(near(e.lands[1].x, w.x(13)) && near(e.lands[1].z, 5.0f));
        CHECK(e.out == w.out);
        const std::vector<ringstands::Change> by = w.moved(e);
        CHECK(near(w.over(by, 0, 18), 45.0f));      // on its bank as it was
        CHECK(near(w.over(by, 3, 4), 1.5f, 1.0f));  // its end on our ground
        CHECK(near(w.over(by, 1, 12), w.over(by, 2, 12), 1.0f));  // whole
        CHECK(near(w.over(by, 2, 8), w.over(by, 3, 8), 1.0f));
    }
}

// the other way about: by the middle of its end, wherever its place is
TEST(ring_spans_a_bridge_from_the_north) {
    Gorge w(13, 20.0f, true);
    w.piece = block(40, 3, 20, true, 0.0f, 8.0f);
    w.walk(kBridge, 45.0f);
    const ringspans::Ends e = w.ends();
    CHECK_EQ(e.lands.size(), size_t(2));
    if (e.lands.size() != 2) return;
    float a[3] = {-20.0f, 0.0f, 8.0f}, b[3] = {20.0f, 0.0f, 8.0f};
    rsw::placeInMap(w.models[3], a), rsw::placeInMap(w.models[3], b);
    const float* to = a[2] < b[2] ? a : b;
    CHECK(near(to[2], w.x(4)) && !near(to[0], 5.0f, 7.0f));
    CHECK(near(e.lands[0].x, to[0]) && near(e.lands[0].z, to[2]));
    CHECK(near(e.lands[1].x, to[0]) && near(e.lands[1].z, w.x(13)));
    CHECK(near(e.lands[0].down, 43.5f));
}

// nothing under its end so far as it goes on: it stays, and rails keep what hangs over their first post
TEST(ring_spans_over_no_ground_it_stays) {
    for (const char* kind : {kBridge, kRails}) {
        Gorge w;
        w.walk(kind);
        w.put(w.post, 9.0f, 37.7f, kPost);
        for (size_t at = 0; at < w.m.g.cells.size(); ++at)
            if (at % 80 < 20) w.m.g.cells[at].top = -1;
        const ringspans::Ends e = w.ends();
        CHECK_EQ(e.lands.size(), size_t(0));
        CHECK(e.out == w.out);
    }
}

TEST(ring_spans_a_bridge_comes_down_to_our_own_bridge) {
    Gorge w;
    w.walk();
    const rsm::Model up = ramp();
    w.putOurs(w.piece, -4.0f, 30.0f, kBridge), w.putOurs(up, 0.0f, 20.0f, kBridge);  // to the end nearest to it
    w.putOurs(w.piece, -3.9f, 25.0f, kBridge), w.putOurs(w.piece, 24.0f, 5.0f, kBridge);
    const ringspans::Ends e = w.ends();
    CHECK_EQ(e.lands.size(), size_t(2));
    CHECK(near(w.over(w.moved(e), 3, 4), 20.0f, 1.0f));
}

// one of ours that does not go on from it: of another kind, hidden, across it, beside it, too far, a house of its kind
TEST(ring_spans_not_to_another_thing_of_ours) {
    const rsm::Model house = block(40, 30, 36);
    for (int which = 0; which < 6; ++which) {
        Gorge w;
        w.walk();
        w.putOurs(which == 5 ? house : w.piece, which == 4 ? -7.0f : 0.0f, 20.0f, which == 0 ? kRails : kBridge);
        if (which == 1) w.ownFiles[0] = nullptr;
        if (which == 2) w.own[0].rot[1] = 90.0f;
        if (which == 3) w.own[0].pos[2] += 11.0f;
        const ringspans::Ends e = w.ends();
        CHECK_EQ(e.lands.size(), size_t(2));
        CHECK(near(w.over(w.moved(e), 3, 4), 1.5f, 1.0f));
    }
    Gorge w;  // ours without a list of files, as many as they are
    w.walk();
    w.putOurs(w.piece, 0.0f, 20.0f, kBridge);
    w.ownFiles.clear();
    CHECK(near(w.over(w.moved(w.ends()), 3, 4), 1.5f, 1.0f));
}

TEST(ring_spans_an_end_that_lies_there_stays) {
    for (const float over : {7.0f, 9.0f}) {  // 5.5 and 7.5 over where it would lie
        Gorge w(60, 30.0f);
        w.walk(kBridge, over);
        CHECK_EQ(w.ends().lands.size(), over > 8.0f ? size_t(2) : size_t(0));
    }
}

// so short that it would fall by over six tenths of its length: it stays as it is
TEST(ring_spans_a_short_bridge_stays) {
    for (const float over : {47.0f, 52.0f}) {
        Gorge w(60);
        for (const float column : {10.0f, 6.0f}) w.put(w.piece, column, over, kBridge);
        w.put(w.piece, 2.0f, over, kBridge, true);
        const ringspans::Ends e = w.ends();
        CHECK_EQ(e.lands.size(), over < 50.0f ? size_t(2) : size_t(0));
        CHECK(e.out == w.out);
    }
}

// held by nothing: from its far end, as that lies now
TEST(ring_spans_a_bridge_held_by_nothing_keeps_its_far_end) {
    Gorge w(60);
    w.walk();
    const ringspans::Ends e = w.ends();
    CHECK_EQ(e.lands.size(), size_t(2));
    if (e.lands.size() != 2) return;
    CHECK_EQ(e.lands[1].of, 0);
    CHECK(near(e.lands[1].x, w.x(20)));
    const std::vector<ringstands::Change> by = w.moved(e);
    for (size_t k = 0; k < 4; ++k) {  // evenly: 40.5 over four pieces
        CHECK(near(w.over(by, k, 20.0f - 4.0f * float(k)), 42.0f - 10.1f * float(k)));
        CHECK(near(w.over(by, k, 16.0f - 4.0f * float(k)), 31.9f - 10.1f * float(k)));
    }
}

// one piece alone, by both its ends
TEST(ring_spans_one_piece_alone) {
    Gorge w(60);
    w.put(w.piece, 6.0f, 22.0f, kBridge), w.put(w.piece, 2.0f, 22.0f, kBridge, true);
    ringspans::Ends e = w.ends();
    CHECK_EQ(e.lands.size(), size_t(2));
    const std::vector<ringstands::Change> by = w.moved(e);
    CHECK(near(w.over(by, 0, 4), 1.5f, 1.0f));
    CHECK(near(w.over(by, 0, 8), 22.0f, 1.0f));
    e.lands.push_back({-1, 0.0f, 0.0f, 90.0f}), e.lands.push_back({2, 0.0f, 0.0f, 90.0f});  // of none of them
    CHECK(near(w.over(w.moved(e), 0, 8), 22.0f, 1.0f));
}

// its bank under water holds nothing: on to its far end
TEST(ring_spans_the_ground_under_water_holds_nothing) {
    Gorge w;
    w.walk();
    w.place.water = -Gorge::kLift - 45.0f;
    w.surface.assign(w.m.g.cells.size() * 4, -45.0f);
    const ringspans::Ends e = w.ends();
    CHECK_EQ(e.lands.size(), size_t(2));
    if (e.lands.size() == 2) CHECK(near(e.lands[1].x, w.x(20)));
}

// rails on posts go on no further than to the first of them: to the joint by it
TEST(ring_spans_rails_end_at_their_first_post) {
    const struct {
        float post;
        size_t gone;
    } at[] = {{4.5f, 0}, {5.7f, 0}, {6.3f, 1}, {9.7f, 1}, {10.3f, 2}, {13.7f, 2}};
    for (const auto& [post, gone] : at) {
        Gorge w;
        w.walk(kRails);
        w.put(w.post, 15.0f, 37.7f, kPost), w.put(w.post, post, 37.7f, kPost);  // 1.3 under them
        const ringspans::Ends e = w.ends();
        CHECK_EQ(e.lands.size(), size_t(0));
        for (size_t k = 0; k < 4; ++k) CHECK_EQ(int(e.out[k]), int(k >= 4 - gone));
        CHECK_EQ(int(e.out[4]), 1);  // left out by its place
        CHECK_EQ(int(e.out[5]) + int(e.out[6]), 0);
    }
}

// what is no post: leaves, a trunk, a bush, another piece of it; one left out itself, one that goes up past it,
// one that ends lower, one beside it, one that hangs from it, one far off
TEST(ring_spans_what_holds_no_bridge_up) {
    const rsm::Model hook = block(6, 6, 6);
    for (int which = 0; which < 10; ++which) {
        Gorge w;
        w.walk();
        const std::string names[] = {kLeaves, kTrunk, kBush, kBridgeEnd};
        const size_t k = w.put(which == 8 ? hook : w.post, 9.0f, 37.7f, which < 4 ? names[which] : kPost, which == 4);
        if (which == 5) w.models[k].pos[1] -= 40.0f;
        if (which == 6) w.models[k].pos[1] += 9.0f;
        if (which == 7) w.models[k].pos[2] += 12.0f;
        if (which == 8) w.models[k].pos[1] -= 2.0f;
        if (which == 9) w.models[k].pos[0] += 300.0f, w.models[k].pos[2] += 60.0f;
        const ringspans::Ends e = w.ends();
        CHECK_EQ(e.lands.size(), size_t(2));
        CHECK(e.out == w.out);
    }
}

// no deck: a wall, a fence; one with no walk on it, one with a board along it; a beam; a house
TEST(ring_spans_what_is_no_bridge_stays) {
    const rsm::Model bare = block(40, 3, 20, false), beam = block(40, 3, 7), house = block(40, 30, 36);
    rsm::Model board = bare;
    quad(board, {{-20, 0, -3.5f}, {20, 0, -3.5f}, {-20, 0, 3.5f}, {20, 0, 3.5f}});
    for (int which = 0; which < 6; ++which) {
        Gorge w;
        w.piece = which == 2 ? bare : which == 3 ? beam : which == 4 ? board : which == 5 ? house : w.piece;
        w.walk(which == 0 ? kWall : which == 1 ? kFence : kBridge, which == 5 ? 69.0f : 42.0f);
        const ringspans::Ends e = w.ends();
        CHECK_EQ(e.lands.size(), size_t(0));
        CHECK(e.out == w.out);
    }
}

// no end of it: what was left out is of another kind, twice as wide, turned aside, beside it, a house, a short one over
// its end, one whose end lies on a short one; another piece goes on there
TEST(ring_spans_what_does_not_go_on_cuts_nothing) {
    const rsm::Model wide = block(80, 3, 50), house = block(40, 30, 36), tiny = block(20, 3, 20);
    const rsm::Model less = block(30, 3, 20), far = block(60, 3, 20);
    for (int which = 0; which < 8; ++which) {
        Gorge w;
        w.walk();
        rsw::Model cut = w.models.back();
        if (which == 0) cut.file = kRails;
        if (which == 1) w.files[4] = &wide, cut.pos[0] = w.x(0);
        if (which == 2) cut.rot[1] = 90.0f, cut.pos[0] = w.x(3), cut.pos[2] = 20.0f;
        if (which == 3) cut.pos[0] = w.x(6), cut.pos[2] += 20.0f;
        if (which == 4) w.files[4] = &house;
        if (which == 5) w.files[4] = &tiny, cut.pos[0] = w.x(4);
        if (which == 6) w.files[3] = &less, w.models[3].pos[0] = w.x(6.5f), w.files[4] = &far, cut.pos[0] = w.x(3.6f);
        w.models[4] = cut;
        if (which == 7) w.put(w.piece, 2.0f, 42.0f, kBridge);
        w.put(w.piece, 40.0f, 80.0f, kBridge, true), w.put(w.piece, 50.0f, 80.0f, kRails, true);  // of both elsewhere
        const ringspans::Ends e = w.ends();
        CHECK_EQ(e.lands.size(), size_t(0));
        CHECK(e.out == w.out);
    }
}

TEST(ring_spans_without_what_it_asks_nothing_changes) {
    for (int which = 0; which < 6; ++which) {
        Gorge w;
        w.walk();
        std::vector<ringstands::Change> now = w.moved({{}, w.out});
        if (which == 0) w.place.makers = nullptr;
        if (which == 1) w.makers.push_back(w.makers.back());
        if (which == 2) w.files.push_back(nullptr);
        if (which == 3) w.out.push_back(0);
        if (which == 4) now.push_back({});
        if (which == 5) w.out[4] = 0;  // nothing left out
        const ringspans::Ends e = ringspans::endsOf(w.m, w.place, w.models, w.files, w.out, now, {});
        CHECK_EQ(e.lands.size(), size_t(0));
        CHECK(e.out == w.out);
    }
}

// a piece of it left out farther on: what is left between the two is too short to come down
TEST(ring_spans_a_piece_between_two_cuts_stays) {
    Gorge w;
    w.walk();
    w.out[2] = 1;
    const ringspans::Ends e = w.ends();
    CHECK_EQ(e.lands.size(), size_t(0));
    CHECK(e.out == w.out);
}

// one of a second row of it by where its first two meet: from the cut end to the far one, not back along the second row
TEST(ring_spans_no_way_back_along_a_second_row) {
    Gorge w(60);
    for (const float column : {10.0f, 6.0f}) w.put(w.piece, column, 30.0f, kBridge);
    const size_t beside = w.put(w.piece, 7.0f, 30.0f, kBridge);
    w.models[beside].pos[2] += 20.0f;
    w.put(w.piece, 2.0f, 30.0f, kBridge, true);
    std::rotate(w.models.begin(), w.models.begin() + 2, w.models.begin() + 3);  // the one beside is told first
    const ringspans::Ends e = w.ends();
    CHECK_EQ(e.lands.size(), size_t(2));
    if (e.lands.size() != 2) return;
    CHECK_EQ(e.lands[1].of, 1);
    CHECK(near(e.lands[1].x, w.x(12)));
}

// down so far as its end asks, not its middle
TEST(ring_spans_a_ramp_comes_down_by_its_end) {
    Gorge w;
    w.walk();
    const rsm::Model up = ramp();
    w.files[3] = &up;
    const ringspans::Ends e = w.ends();
    CHECK_EQ(e.lands.size(), size_t(2));
    if (e.lands.size() == 2) CHECK(near(e.lands[0].down, 42.0f - 10.0f - 1.5f, 1.0f));
}

// one that goes round and into itself again
TEST(ring_spans_a_round_one_has_an_end) {
    Gorge w(60);
    for (const float column : {6.0f, 2.0f}) w.put(w.piece, column, 42.0f, kBridge, column < 4.0f);
    for (int k = 0; k < 16; ++k) {
        const float turn = float(k) * 22.5f, a = turn * 3.14159265f / 180.0f;
        rsw::Model& at = w.models[w.put(w.piece, 9.8f, 42.0f, kBridge)];
        at.pos[0] += 98.0f * std::sin(a), at.pos[2] += 98.0f * (std::cos(a) - 1.0f), at.rot[1] = turn;
    }
    const ringspans::Ends e = w.ends();
    CHECK_EQ(e.lands.size(), size_t(2));
    if (e.lands.size() == 2) CHECK_EQ(e.lands[0].of, 0);
}

// from where it lies in the ring: its bank there is not where its makers had it
TEST(ring_spans_from_where_its_bank_lies_in_the_ring) {
    Gorge w;
    w.walk();
    std::vector<ringstands::Change> now = w.moved({{}, w.out});
    for (ringstands::Change& c : now) c.down = 25.0f, c.lean[0] = c.lean[1] = 0.0f;
    ringspans::Ends e = ringspans::endsOf(w.m, w.place, w.models, w.files, w.out, now, {});
    CHECK_EQ(e.lands.size(), size_t(2));
    if (e.lands.size() != 2) return;
    CHECK(near(e.lands[0].down, 40.5f));
    CHECK(near(e.lands[1].down, 25.0f));
    for (ringstands::Change& c : now) c.down = 36.0f;  // 4.5 over where it would lie
    CHECK_EQ(ringspans::endsOf(w.m, w.place, w.models, w.files, w.out, now, {}).lands.size(), size_t(0));
    now.assign(now.size(), {});  // not told: they stand as they were
    e = ringspans::endsOf(w.m, w.place, w.models, w.files, w.out, now, {});
    CHECK_EQ(e.lands.size(), size_t(2));
    if (e.lands.size() == 2) CHECK(near(e.lands[1].down, 0.0f));
}

// how far it falls: from its bank as that lies in the ring, not as its makers had it
TEST(ring_spans_as_steep_as_the_ring_has_it) {
    Gorge w;
    w.walk(kBridge, 90.0f);
    for (std::array<float, 4>& c : w.makers)
        for (float& v : c) v -= v < -20.0f ? 48.0f : 0.0f;  // its bank under it
    std::vector<ringstands::Change> now(w.models.size());
    for (const float by : {25.0f, 0.0f}) {  // 63.5 and 88.5 over 120
        for (ringstands::Change& c : now) c.down = by;
        const ringspans::Ends e = ringspans::endsOf(w.m, w.place, w.models, w.files, w.out, now, {});
        CHECK_EQ(e.lands.size(), by > 0.0f ? size_t(2) : size_t(0));
    }
}
