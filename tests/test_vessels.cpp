// 3.0.24-beta.131 (the owner 1.12: «в море корабли плавать должны, а в озерах лодки», «делай»): the game's ships on
// the open sea round a map and its boats on the map's lakes - where the sea is, a ship's voyage over it, a boat's
// lake, its way about it, the sway
#include <cmath>
#include <string>
#include <vector>

#include "core/gnd.hpp"
#include "core/rsw.hpp"
#include "core/terrain.hpp"
#include "core/vessels.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

constexpr float kPi = 3.14159265f;

// a flat quad of land at height y (up along -y) over x0..x1, z0..z1 of the file's places - its own batch
void quad(terrain::Mesh& m, float x0, float z0, float x1, float z1, float y) {
    terrain::Batch b;
    b.firstVertex = uint32_t(m.vertices.size());
    b.firstIndex = uint32_t(m.indices.size());
    const float corners[4][2] = {{x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}};
    for (const auto& c : corners) {
        terrain::Vertex v{};
        v.pos[0] = c[0], v.pos[1] = y, v.pos[2] = c[1];
        m.vertices.push_back(v);
    }
    for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) m.indices.push_back(i);
    b.vertexCount = 4;
    b.indexCount = 6;
    m.batches.push_back(b);
}

// the sea's frame over x0..x1, z0..z1 at height y: two triangles, x y z a corner
void frameOver(std::vector<float>& f, float x0, float z0, float x1, float z1, float y) {
    for (const float v : {x0, y, z0, x1, y, z0, x1, y, z1, x0, y, z0, x1, y, z1, x0, y, z1}) f.push_back(v);
}

// a 40 x 40 cells map (zoom 10: x and z -200..200), its water at 10; round it the sea's bed 20 under it, but land
// (30 over it) west of the map and an island south of it; the frame over all of it to 2000 off (500 east of the map
// none: the bed there under no water)
vessels::SeaGrid testSea() {
    terrain::Mesh land;
    quad(land, 200, -2000, 2000, 2000, 30);     // east: the bed
    quad(land, -2000, -2000, -200, 2000, -20);  // west: land
    quad(land, -200, -2000, 200, -200, 30);     // north of the map: the bed
    quad(land, -200, 200, 200, 2000, 30);       // south of it: the bed
    quad(land, -40, 400, 40, 480, -10);         // an island in it
    std::vector<float> frame;
    frameOver(frame, -2000, -2000, 1500, 2000, 10);
    return vessels::seaOf(land, frame, 40, 40, 10.0f);
}

// 3.0.24-beta.132 (the owner on .131, R-PJA97A: «горы возле корабля смотрятся не очень. сам корабль возможно имеет
// смысл где-то дальше в море нарисовать» - Izlude's ship in a strait between two cliffs of the land past the edge): a
// sea only in a strait 200 wide between land - the frame over all of it
vessels::SeaGrid straitSea() {
    terrain::Mesh land;
    quad(land, -2000, -2000, 600, 2000, -20);  // land west of the strait (the map in it)
    quad(land, 600, -2000, 800, 2000, 30);     // the strait's bed
    quad(land, 800, -2000, 2000, 2000, -20);   // land east of it
    std::vector<float> frame;
    frameOver(frame, -2000, -2000, 2000, 2000, 10);
    return vessels::seaOf(land, frame, 40, 40, 10.0f);
}

float lineOff(const vessels::Voyage& v, float x, float z) {  // the eye's distance to the voyage's line
    const float dx = v.to[0] - v.from[0], dz = v.to[1] - v.from[1], len = std::hypot(dx, dz);
    return std::fabs((x - v.from[0]) * dz - (z - v.from[1]) * dx) / len;
}

// 3.0.24-beta.133: the open sea round a 60 x 60 cells map (x and z -300..300) past the sides asked - the bed 20 under
// its water at 10 there, land elsewhere; the frame over all
vessels::SeaGrid seaPast(bool east, bool south, bool west, bool north) {
    terrain::Mesh land;
    quad(land, 300, -2000, 2000, 2000, east ? 30.0f : -20.0f);
    quad(land, -2000, -2000, -300, 2000, west ? 30.0f : -20.0f);
    quad(land, -300, -2000, 300, -300, north ? 30.0f : -20.0f);
    quad(land, -300, 300, 300, 2000, south ? 30.0f : -20.0f);
    std::vector<float> frame;
    frameOver(frame, -2000, -2000, 2000, 2000, 10);
    return vessels::seaOf(land, frame, 60, 60, 10.0f);
}

// a 60 x 60 cells ground, dry at 0; `wet` cells 30 deep (its water at 10, waves 1)
gnd::Ground groundWith(const std::vector<std::vector<int>>& boxes) {
    gnd::Ground g;
    g.width = 60, g.height = 60;
    g.cells.resize(3600);
    for (gnd::Cell& c : g.cells) {
        for (float& h : c.h) h = 0.0f;
        c.top = 0;
    }
    for (const std::vector<int>& b : boxes)  // x0 y0 x1 y1, inclusive
        for (int y = b[1]; y <= b[3]; ++y)
            for (int x = b[0]; x <= b[2]; ++x)
                for (float& h : g.cells[size_t(y) * 60 + size_t(x)].h) h = 30.0f;
    return g;
}

}  // namespace

// the game's own models, named as the .rsw names them (CP949)
TEST(vessels_the_games_models) {
    CHECK(std::string(vessels::kShips[0].file) == "\xBE\xCB\xBA\xA3\xB8\xA3\xC5\xB8\\\xB9\xFC\xBC\xB1.rsm");
    CHECK(std::string(vessels::kShips[1].file) ==
          "\xBF\xDC\xBA\xCE\xBC\xD2\xC7\xB0\\\xC0\xCC\xC1\xF6\xB7\xE7\xB5\xE5-\xB9\xE8.rsm");
    CHECK(std::string(vessels::kShips[2].file) == "\xB7\xAF\xBD\xC3\xBE\xC6\\\xB9\xE8.rsm");
    CHECK(std::string(vessels::kBoats[0].file) == "\xBE\xC6\xBF\xE4\xC5\xB8\xBE\xDF\\\xB3\xAA\xB7\xED\xB9\xE8.rsm");
    CHECK(std::string(vessels::kBoats[1].file) == "\xB5\xEE\xB4\xEB\xBC\xB6\\\xC4\xAB\xB4\xA9.rsm");
    CHECK(std::string(vessels::kBoats[2].file) ==
          "\xC7\xD8\xBA\xAF\xB8\xB6\xC0\xBB\\\xC7\xD8\xBA\xAF\xB0\xA1_\xB5\xC0\xB4\xDC\xB9\xE8"
          "1.rsm");
    for (const vessels::Kind& k : vessels::kShips) CHECK(k.speed > 8.0f && k.length > 150.0f && k.draft > 5.0f);
    for (const vessels::Kind& k : vessels::kBoats)
        CHECK(k.speed < k.length && k.length <= 2.0f * vessels::kRoom * 10.0f - 10.0f && k.draft < 5.0f);
}

// each one's bow (its own way at no turn) along the way it goes: the turn as rsw::placeInMap makes it
TEST(vessels_the_bow_along_the_way) {
    const float ways[4][2] = {{1, 0}, {0, 1}, {-0.6f, 0.8f}, {-0.8f, -0.6f}};
    for (const vessels::Kind* set : {vessels::kShips, vessels::kBoats})
        for (int k = 0; k < 3; ++k)
            for (const auto& w : ways) {
                rsw::Model at;
                at.rot[1] = vessels::yawFor(set[k], w[0], w[1]);
                const float b = set[k].bow * kPi / 180.0f;
                float bow[3] = {100.0f * std::cos(b), 0, 100.0f * std::sin(b)};
                float stern[3] = {-bow[0], 0, -bow[2]};
                rsw::placeInMap(at, bow);
                rsw::placeInMap(at, stern);
                const float dx = bow[0] - stern[0], dz = bow[2] - stern[2], len = std::hypot(dx, dz);
                CHECK(std::fabs(dx / len - w[0]) < 1e-3f && std::fabs(dz / len - w[1]) < 1e-3f);
            }
}

// 3.0.24-beta.132 (the owner: «и учти чтобы корабли не врезались»): a model standing in the sea (a neighbour's pier,
// a rock, a moored ship) - its squares no sea and the room round it less; one high over the water (a cliff's top) none
TEST(vessels_models_in_the_sea_are_kept_off) {
    terrain::Mesh models;
    quad(models, 880, -20, 920, 20, 10.0f - 60.0f);       // a rock 60 over the water at (900, 0)
    quad(models, 880, 580, 920, 620, 10.0f - 500.0f);     // something 500 up at (900, 600)
    terrain::Mesh land;
    quad(land, 200, -2000, 2000, 2000, 30);
    quad(land, -2000, -2000, -200, 2000, -20);
    quad(land, -200, -2000, 200, -200, 30);
    quad(land, -200, 200, 200, 2000, 30);
    std::vector<float> frame;
    frameOver(frame, -2000, -2000, 1500, 2000, 10);
    const vessels::SeaGrid with = vessels::seaOf(land, frame, 40, 40, 10.0f, &models);
    const vessels::SeaGrid without = vessels::seaOf(land, frame, 40, 40, 10.0f);
    CHECK(!with.openAt(900.0f, 0.0f) && without.openAt(900.0f, 0.0f));
    CHECK(with.roomAt(900.0f, 250.0f) < vessels::kOffLand && without.roomAt(900.0f, 250.0f) >= vessels::kOffLand);
    CHECK(with.openAt(900.0f, 600.0f));
}

// the open sea: under the frame, over the bed, off the map, off land and the island; a square by the island open, not
// clear (its neighbour is the island's); past the frame none
TEST(vessels_the_open_sea_round_a_map) {
    const vessels::SeaGrid sea = testSea();
    CHECK(sea.openCount() > 0);
    CHECK(sea.openAt(600.0f, 0.0f) && sea.clearAt(600.0f, 0.0f));  // east
    CHECK(sea.openAt(0.0f, -800.0f));                                // north
    CHECK(!sea.openAt(-600.0f, 0.0f));                               // west: land
    CHECK(!sea.openAt(0.0f, 0.0f) && !sea.openAt(150.0f, 150.0f));   // the map's own
    CHECK(!sea.openAt(0.0f, 440.0f));                                // the island
    CHECK(sea.openAt(0.0f, 300.0f) && !sea.clearAt(0.0f, 300.0f));   // beside it
    CHECK(!sea.openAt(1700.0f, 0.0f));                               // past the frame
    CHECK(!sea.openAt(5000.0f, 0.0f) && !sea.clearAt(-5000.0f, 0.0f));  // off the grid
}

// 3.0.27-beta.58 (F119): a sea that isn't level - 10 east of the map, from x 1000 on down to 50 at 2000: a ship at
// the level under it, a shoal 2 under the water there no open sea (26 under our water's level), one 20 under it open
TEST(vessels_the_sea_at_its_own_level) {
    terrain::Mesh land;
    quad(land, 200, -2000, 2000, 2000, 90);
    quad(land, 1560, 960, 1640, 1040, 36);      // the sea at 34 there
    quad(land, 1560, -1040, 1640, -960, 54);
    std::vector<float> frame;
    frameOver(frame, -2000, -2000, 1000, 2000, 10);
    for (const float v : {1000.0f, 10.0f, -2000.0f, 2000.0f, 50.0f, -2000.0f, 2000.0f, 50.0f, 2000.0f,
                          1000.0f, 10.0f, -2000.0f, 2000.0f, 50.0f, 2000.0f, 1000.0f, 10.0f, 2000.0f})
        frame.push_back(v);
    const vessels::SeaGrid sea = vessels::seaOf(land, frame, 40, 40, 10.0f);
    CHECK(std::fabs(sea.levelAt(600.0f, 100.0f) - 10.0f) < 0.01f);
    CHECK(std::fabs(sea.levelAt(1500.0f, 100.0f) - 30.0f) < 0.1f);
    CHECK(std::fabs(sea.levelAt(1533.0f, -700.0f) - 31.32f) < 0.1f);  // between two squares' middles too
    CHECK(!sea.openAt(1600.0f, 1000.0f) && sea.openAt(1600.0f, -1000.0f));
    CHECK(!std::isfinite(sea.levelAt(5000.0f, 0.0f)) && !std::isfinite(vessels::SeaGrid().levelAt(0.0f, 0.0f)));
}

// a voyage: over open squares all the way (clear ones at its looks), from out of sight to out of sight, passing
// kNearest-kFarthest off the eye; the same for the same seed, slot and number; none on a map without a sea
TEST(vessels_a_voyage_over_the_open_sea) {
    const vessels::SeaGrid sea = testSea();
    const float reach = 1600.0f;
    int found = 0;
    for (int64_t n = 0; n < 12; ++n) {
        vessels::Voyage v;
        if (!vessels::voyageOf(sea, 77u, 0, n, 150.0f, 0.0f, reach, 10.0, {}, v)) continue;
        ++found;
        CHECK(v.kind >= 0 && v.kind < vessels::kShipKinds && v.begun == 10.0);
        CHECK(std::hypot(v.from[0] - 150.0f, v.from[1]) > reach - 1.0f);
        CHECK(std::hypot(v.to[0] - 150.0f, v.to[1]) > reach - 1.0f);
        const float off = lineOff(v, 150.0f, 0.0f);
        CHECK(off >= vessels::kNearest - 1.0f && off <= vessels::kFarthest + 1.0f);
        const float len = std::hypot(v.to[0] - v.from[0], v.to[1] - v.from[1]);
        for (float t = 0.0f; t <= len; t += 10.0f) {
            const float x = v.from[0] + (v.to[0] - v.from[0]) * t / len;
            const float z = v.from[1] + (v.to[1] - v.from[1]) * t / len;
            if (std::hypot(x - 150.0f, z) > reach - vessels::kSample) continue;
            CHECK(sea.openAt(x, z));
            CHECK(sea.roomAt(x, z) >= vessels::kOffLand - float(vessels::kSeaStep) * 10.0f);  // between two looks
        }
        vessels::Voyage again;
        CHECK(vessels::voyageOf(sea, 77u, 0, n, 150.0f, 0.0f, reach, 10.0, {}, again));
        CHECK(again.from[0] == v.from[0] && again.to[1] == v.to[1] && again.kind == v.kind);
    }
    CHECK(found >= 6);
    // .132: wide of every land - none through the strait, none past its 100 of room
    const vessels::SeaGrid strait = straitSea();
    CHECK(strait.openAt(700.0f, 0.0f) && strait.roomAt(700.0f, 0.0f) < vessels::kOffLand);
    CHECK(sea.roomAt(900.0f, 0.0f) >= vessels::kOffLand && sea.roomAt(260.0f, 0.0f) < vessels::kOffLand);
    CHECK(sea.roomAt(0.0f, 0.0f) == 0.0f && sea.roomAt(-600.0f, 0.0f) == 0.0f);
    for (int64_t n = 0; n < 12; ++n) {
        vessels::Voyage v;
        CHECK(!vessels::voyageOf(strait, 77u, 0, n, 150.0f, 0.0f, reach, 10.0, {}, v));
    }
    const vessels::SeaGrid none = vessels::seaOf({}, {}, 40, 40, 10.0f);
    vessels::Voyage v;
    CHECK(none.openCount() == 0 && !vessels::voyageOf(none, 77u, 0, 1, 150.0f, 0.0f, reach, 0.0, {}, v));
}

// 3.0.24-beta.132 (the owner: «и не пропадали близко к игроку»): a ship at its voyage's end still in sight sails on
// from there - the least turn that takes it out of sight wide of land, clear of the others; facing the frame's end it
// turns; at anchor (`hold`) it lies at its end, and a voyage by it there meets it
TEST(vessels_a_ship_sails_on_from_where_it_is) {
    const vessels::SeaGrid sea = testSea();
    vessels::Voyage on;
    CHECK(vessels::voyageOn(sea, 1, 900.0f, 0.0f, -kPi / 2.0f, 150.0f, 0.0f, 1600.0f, 50.0, {}, on));
    CHECK(on.kind == 1 && on.from[0] == 900.0f && on.from[1] == 0.0f && on.begun == 50.0 && on.hold == 0.0);
    CHECK(std::hypot(on.to[0] - 150.0f, on.to[1]) > 1600.0f - 1.0f);
    const float heading = std::atan2(on.to[1] - on.from[1], on.to[0] - on.from[0]);
    CHECK(std::fabs(heading + kPi / 2.0f) < 1e-3f);  // straight on: no turn wanted
    const float len = std::hypot(on.to[0] - on.from[0], on.to[1] - on.from[1]);
    for (float t = 0.0f; t + vessels::kSample < len; t += vessels::kSample) {
        const float x = on.from[0] + (on.to[0] - on.from[0]) * t / len;
        const float z = on.from[1] + (on.to[1] - on.from[1]) * t / len;
        CHECK(sea.roomAt(x, z) >= vessels::kOffLand);
    }
    vessels::Voyage turned;  // east, toward the frame's end 600 off: a turn
    CHECK(vessels::voyageOn(sea, 0, 900.0f, 0.0f, 0.0f, 150.0f, 0.0f, 1600.0f, 0.0, {}, turned));
    const float h2 = std::atan2(turned.to[1] - turned.from[1], turned.to[0] - turned.from[0]);
    CHECK(std::fabs(h2) > 0.2f && std::fabs(h2) <= vessels::kTurnStep * float(vessels::kTurnsMost) + 1e-3f);
    vessels::Voyage anchored;
    anchored.kind = 0;
    anchored.from[0] = anchored.to[0] = 900.0f, anchored.from[1] = anchored.to[1] = 0.0f;
    anchored.begun = 0.0, anchored.hold = 600.0;
    vessels::Placed p;
    CHECK(vessels::shipAt(anchored, 300.0, p) && p.pos[0] == 900.0f && p.pos[1] == 0.0f);
    CHECK(!vessels::shipAt(anchored, 601.0, p) && anchored.end() == 600.0);
    vessels::Voyage by = on;  // from the anchored ship's place at once: they meet
    by.begun = 10.0;
    CHECK(!vessels::clear(anchored, by));
    vessels::Voyage none;
    CHECK(!vessels::voyageOn(sea, 0, 900.0f, 0.0f, -kPi / 2.0f, 150.0f, 0.0f, 1600.0f, 10.0, {anchored}, none) ||
          vessels::clear(anchored, none));
    CHECK(!vessels::voyageOn(straitSea(), 0, 700.0f, 0.0f, -kPi / 2.0f, 150.0f, 0.0f, 1600.0f, 0.0, {}, none));
}

// along a voyage at its kind's speed, faded in and out at its ends; two at one place at one time meet, one after the
// other's end does not; a new voyage keeps clear of those sailing
TEST(vessels_ships_go_and_keep_apart) {
    vessels::Voyage a;
    a.kind = 0;
    a.from[0] = 0, a.from[1] = 0, a.to[0] = 1000, a.to[1] = 0;
    a.begun = 100.0;
    CHECK(std::fabs(a.seconds() - 1000.0 / double(vessels::kShips[0].speed)) < 1e-6);
    vessels::Placed p;
    CHECK(!vessels::shipAt(a, 99.0, p) && !vessels::shipAt(a, 100.0 + a.seconds() + 1.0, p));
    CHECK(vessels::shipAt(a, 100.0 + a.seconds() / 2.0, p));
    CHECK(std::fabs(p.pos[0] - 500.0f) < 0.01f && std::fabs(p.pos[1]) < 0.01f && std::fabs(p.heading) < 1e-5f);
    CHECK(p.fade > 0.999f);
    CHECK(vessels::shipAt(a, 100.0 + a.seconds() * 0.01, p) && p.fade < 0.5f);
    vessels::Voyage b = a;
    b.from[0] = 500, b.from[1] = -500, b.to[0] = 500, b.to[1] = 500;  // across it, at the same pace
    CHECK(!vessels::clear(a, b));
    b.begun = a.begun + a.seconds() + 5.0;
    CHECK(vessels::clear(a, b));
    const vessels::SeaGrid sea = testSea();
    for (int64_t n = 0; n < 8; ++n) {
        vessels::Voyage first, second;
        if (!vessels::voyageOf(sea, 5u, 0, n, 150.0f, 0.0f, 1600.0f, 0.0, {}, first)) continue;
        if (vessels::voyageOf(sea, 5u, 1, n, 150.0f, 0.0f, 1600.0f, first.seconds() * 0.3, {first}, second))
            CHECK(vessels::clear(first, second));
    }
}

// the lakes: the closed one with room kRoom off its shores; the narrow river none; the water at the edge the sea's
// where the open sea lies just past it, a lake's elsewhere (3.0.24-beta.133: .131's every body at a sea's map's edge
// left payon's, prt_fild08's and umbala's rivers no boat - the sea drawn in the world sheet's gaps round them); the
// cells kept off and those round them not room
TEST(vessels_the_lakes_of_a_map) {
    const gnd::Ground g = groundWith({{20, 20, 39, 39}, {0, 5, 59, 7}, {40, 44, 59, 59}});
    const vessels::SeaGrid all = seaPast(true, true, true, true), none;
    const std::vector<vessels::Lake> withSea = vessels::lakesOf(g, 10.0f, 1.0f, all, {});
    CHECK(withSea.size() == 1);
    if (withSea.size() == 1) {
        const vessels::Lake& l = withSea[0];
        CHECK(l.cells == 400 && l.x0 == 20 && l.y0 == 20 && l.width == 20 && l.height == 20);
        CHECK(l.roomCells.size() >= 100 && l.roomCells.size() <= 170);
        CHECK(l.inRoom(30.0f, 30.0f) && !l.inRoom(21.5f, 30.0f) && !l.inRoom(30.0f, 38.5f) && !l.inRoom(5.0f, 6.0f));
        CHECK(std::fabs(l.deepest[0] - 30.0f) < 2.0f && std::fabs(l.deepest[1] - 30.0f) < 2.0f);
    }
    const std::vector<vessels::Lake> without = vessels::lakesOf(g, 10.0f, 1.0f, none, {});
    CHECK(without.size() == 2);
    if (without.size() == 2) CHECK(without[0].cells == 400 && without[1].cells == 320);
    // the sea past the north edge alone: the water at the east and south edges a lake's still
    const std::vector<vessels::Lake> north = vessels::lakesOf(g, 10.0f, 1.0f, seaPast(false, false, false, true), {});
    CHECK(north.size() == 2);
    const std::vector<vessels::Lake> east = vessels::lakesOf(g, 10.0f, 1.0f, seaPast(true, false, false, false), {});
    CHECK(east.size() == 1);
    std::vector<uint8_t> off(3600, 0);  // a pier by the west shore: it and the cells round it no room
    for (int y = 29; y <= 30; ++y)
        for (int x = 21; x <= 22; ++x) off[size_t(y) * 60 + size_t(x)] = 1;
    const std::vector<vessels::Lake> kept = vessels::lakesOf(g, 10.0f, 1.0f, all, off);
    CHECK(kept.size() == 1);
    if (kept.size() == 1)
        CHECK(!kept[0].inRoom(24.5f, 29.5f) && !kept[0].inRoom(26.5f, 30.5f) && kept[0].inRoom(33.0f, 33.0f));
    // a puddle with a few cells of room: no boat's
    CHECK(vessels::lakesOf(groundWith({{20, 20, 31, 31}}), 10.0f, 1.0f, none, {}).empty());
    CHECK(vessels::lakesOf(groundWith({{0, 5, 59, 7}}), 10.0f, 1.0f, none, {}).empty());
}

// a boat an hour on an L of a lake: never off its room, under way and at rest by turns, its bow turning no faster than
// kTurn; another seed another way
TEST(vessels_a_boat_keeps_to_its_lake) {
    const gnd::Ground g = groundWith({{10, 10, 49, 24}, {10, 10, 24, 49}});
    const std::vector<vessels::Lake> lakes = vessels::lakesOf(g, 10.0f, 1.0f, vessels::SeaGrid(), {});
    CHECK(lakes.size() == 1);
    if (lakes.size() != 1) return;
    const vessels::Lake& lake = lakes[0];
    vessels::Boat b = vessels::boatOn(lake, 7u);
    CHECK(lake.inRoom(b.at[0], b.at[1]));
    const float dt = 0.05f;
    float went = 0.0f, maxTurn = 0.0f;
    int rests = 0, off = 0;
    bool resting = false;
    float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
    for (int i = 0; i < 72000; ++i) {
        const float was[2] = {b.at[0], b.at[1]}, heading = b.heading;
        vessels::stepBoat(lake, 0.6f, dt, b);
        went += std::hypot(b.at[0] - was[0], b.at[1] - was[1]);
        float turned = std::fabs(b.heading - heading);
        if (turned > kPi) turned = 2.0f * kPi - turned;
        maxTurn = std::max(maxTurn, turned);
        off += lake.inRoom(b.at[0], b.at[1]) ? 0 : 1;
        if (b.rest > 0.0f && !resting) ++rests;
        resting = b.rest > 0.0f;
        for (int k = 0; k < 2; ++k) lo[k] = std::min(lo[k], b.at[k]), hi[k] = std::max(hi[k], b.at[k]);
    }
    CHECK(off == 0);
    CHECK(went > 300.0f && rests >= 10);
    CHECK(maxTurn <= vessels::kTurn * dt + 1e-4f);
    CHECK(hi[0] - lo[0] > 10.0f && hi[1] - lo[1] > 10.0f);  // about the lake, not one spot
    vessels::Boat other = vessels::boatOn(lake, 8u);
    for (int i = 0; i < 600; ++i) vessels::stepBoat(lake, 0.6f, dt, other);
    vessels::Boat same = vessels::boatOn(lake, 7u);
    for (int i = 0; i < 600; ++i) vessels::stepBoat(lake, 0.6f, dt, same);
    CHECK(other.target[0] != same.target[0] || other.target[1] != same.target[1]);
}

// the sway: small, a ship's less than a boat's, smooth
TEST(vessels_the_sway) {
    float most[2][3] = {{0, 0, 0}, {0, 0, 0}};
    for (int ship = 0; ship < 2; ++ship)
        for (int i = 0; i < 4000; ++i) {
            const double t = i * 0.05;
            const vessels::Sway s = vessels::swayOf(ship == 1, t, 3u), n = vessels::swayOf(ship == 1, t + 0.01, 3u);
            most[ship][0] = std::max(most[ship][0], std::fabs(s.heave));
            most[ship][1] = std::max(most[ship][1], std::fabs(s.pitch));
            most[ship][2] = std::max(most[ship][2], std::fabs(s.roll));
            CHECK(std::fabs(n.pitch - s.pitch) < 0.1f && std::fabs(n.roll - s.roll) < 0.1f);  // 10 degrees a second
            CHECK(std::fabs(n.heave - s.heave) < 0.05f);
        }
    CHECK(most[1][1] <= 1.0f && most[1][2] <= 2.0f && most[1][0] <= 1.5f);  // a ship
    CHECK(most[0][1] <= 3.0f && most[0][2] <= 4.0f && most[0][0] <= 1.5f);  // a boat
    CHECK(most[1][2] > 0.5f && most[0][2] > most[1][2]);
}
