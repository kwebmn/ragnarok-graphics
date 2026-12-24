#include "test.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <string>

#include "core/land_pictures.hpp"

using namespace uagfx;

namespace {

constexpr float kDry = std::numeric_limits<float>::quiet_NaN();  // no water

// a flat ground, each cell in one of `names`
gnd::Ground dressed(int w, int h, const std::vector<std::string>& names,
                    const std::function<int(int x, int y)>& picture, float height = 0.0f) {
    gnd::Ground g;
    g.width = w, g.height = h;
    g.textures = names;
    g.lightmaps.resize(1);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            gnd::Surface s;
            s.texture = int16_t(picture(x, y));
            for (int k = 0; k < 4; ++k) s.u[k] = (k & 1) ? 0.5f : 0.0f, s.v[k] = (k >> 1) ? 0.5f : 0.0f;
            gnd::Cell c;
            c.top = int32_t(g.surfaces.size());
            for (float& at : c.h) at = height;
            g.surfaces.push_back(s), g.cells.push_back(c);
        }
    return g;
}

nearring::Piece piece(const gnd::Ground& g, int east, int north) {  // its middle so many ground cells off ours
    nearring::Piece p;
    p.g = &g, p.dx = float(east * 2), p.dz = float(north * 2);
    return p;
}

std::string nameAt(const nearring::Merged& m, const landpictures::Field& f, int x, int y, bool under = false) {
    const int t = f.at(x, y, under);
    return t >= 0 && size_t(t) < m.g.textures.size() ? m.g.textures[size_t(t)] : "ours";
}

std::vector<uint8_t> plainOf(const nearring::Merged& m) {  // all but the cliffs
    std::vector<uint8_t> out;
    for (const std::string& t : m.g.textures) out.push_back(t.find("cliff") == std::string::npos ? 1 : 0);
    return out;
}

const gnd::Ground& meadow() {
    static const gnd::Ground g = dressed(60, 60, {"grass.bmp"}, [](int, int) { return 0; });
    return g;
}

}  // namespace

// 3.0.27-beta.62 (F152; ve_fild03, hugel's north): past a neighbour's outer edge the land in its picture, past ours -
// also where that one lies but a little farther off - ours' own way
TEST(land_pictures_past_a_neighbour_its_own) {
    const gnd::Ground sand = dressed(200, 200, {"sand.bmp"}, [](int, int) { return 0; });
    const nearring::Merged m = nearring::merge(meadow(), {piece(sand, 130, 0)});  // our x 60 - 259, y -70 - 129
    const landpictures::Field f = landpictures::fieldOf(m, {}, plainOf(m), kDry, 7u);
    CHECK(f.any());
    int other = 0;
    for (int y = -400; y < 460; y += 3)
        for (int x = 261; x < 640; x += 2) other += nameAt(m, f, x, y) != "sand.bmp";
    for (int x = 90; x < 260; ++x) other += nameAt(m, f, x, -71) != "sand.bmp";
    for (int x = 130; x < 260; ++x) other += nameAt(m, f, x, 250) != "sand.bmp";
    CHECK_EQ(other, 0);
    CHECK_EQ(nameAt(m, f, -1, 30), std::string("ours"));
    CHECK_EQ(nameAt(m, f, 20, -2), std::string("ours"));
    CHECK_EQ(nameAt(m, f, -80, 120), std::string("ours"));
    // no neighbour, or none but one hung in the sky: none told
    CHECK(!landpictures::fieldOf(nearring::merge(meadow(), {}), {}, {1}, kDry, 7u).any());
    nearring::Merged up = m;
    up.hung = {1};
    CHECK(!landpictures::fieldOf(up, {}, plainOf(up), kDry, 7u).any());
}

// by the pictures of its cells there, a wider part of the edge the farther off; a cliff's cells for the plain ground
// by them, the inside of the neighbour none
TEST(land_pictures_by_the_edge_round_the_place) {
    const std::vector<std::string> names = {"snow.bmp", "sand.bmp", "cliff.bmp", "paving.bmp"};
    const gnd::Ground both = dressed(200, 200, names, [](int x, int y) {
        if (x > 12 && x < 187 && y > 12 && y < 187) return 3;  // deep inside: a town's
        if (x > 190 && y > 20 && y < 60) return 2;             // cliffs along the edge, by the snow
        return y < 140 ? 0 : 1;
    });
    const nearring::Merged m = nearring::merge(meadow(), {piece(both, 130, 0)});
    const landpictures::Field f = landpictures::fieldOf(m, {}, plainOf(m), kDry, 7u);
    CHECK_EQ(nameAt(m, f, 261, -40), std::string("snow.bmp"));  // past the cliffs
    CHECK_EQ(nameAt(m, f, 262, 100), std::string("sand.bmp"));
    CHECK_EQ(nameAt(m, f, 440, 75), std::string("snow.bmp"));  // past the sand's end: most of that side
    // no plain picture at all: ours' own way
    CHECK(!landpictures::fieldOf(m, {}, std::vector<uint8_t>(m.g.textures.size(), 0), kDry, 7u).any());
}

// its bed's under the water, its dry land's else; none of a kind there: ours' own way
TEST(land_pictures_of_its_beds_apart) {
    gnd::Ground shore = dressed(200, 200, {"sand.bmp", "bed.bmp"}, [](int, int y) { return y < 80 ? 1 : 0; });
    for (int y = 0; y < 80; ++y)
        for (int x = 0; x < 200; ++x)
            for (float& h : shore.cells[size_t(y * 200 + x)].h) h = 30.0f;  // under its water at 10
    const nearring::Merged m = nearring::merge(meadow(), {piece(shore, 130, 0)});
    std::vector<float> surface(m.g.cells.size() * 4, kDry);
    for (size_t at = 0; at < m.g.cells.size(); ++at)
        if (m.g.cells[at].h[0] > 10.0f) std::fill_n(&surface[at * 4], 4, 10.0f);
    const landpictures::Field f = landpictures::fieldOf(m, surface, plainOf(m), kDry, 7u);
    CHECK_EQ(nameAt(m, f, 263, -30, true), std::string("bed.bmp"));
    CHECK_EQ(nameAt(m, f, 263, -30, false), std::string("sand.bmp"));  // the dry land nearest
    CHECK_EQ(nameAt(m, f, 263, 100, false), std::string("sand.bmp"));
    CHECK_EQ(nameAt(m, f, 263, 100, true), std::string("bed.bmp"));
    const landpictures::Field dry = landpictures::fieldOf(m, {}, plainOf(m), kDry, 7u);
    CHECK_EQ(nameAt(m, dry, 263, -30, true), std::string("ours"));
}

// ... ours' bed too, where the round of a place far off reaches our map
TEST(land_pictures_our_bed_is_no_dry_land) {
    gnd::Ground lake = dressed(60, 60, {"bed.bmp"}, [](int, int) { return 0; }, 30.0f);  // under our water at 10
    std::vector<std::string> many;
    for (int k = 0; k < 8; ++k) many.push_back("land" + std::to_string(k) + ".bmp");  // each less than our bed
    const gnd::Ground patches = dressed(200, 200, many, [](int x, int y) { return (x / 4 + y / 4) % 8; });
    const nearring::Merged m = nearring::merge(lake, {piece(patches, 130, 0)});
    const landpictures::Field f = landpictures::fieldOf(m, {}, plainOf(m), 10.0f, 7u);
    CHECK_EQ(nameAt(m, f, 100, -250, false).substr(0, 4), std::string("land"));
    CHECK_EQ(nameAt(m, f, 100, -250, true), std::string("bed.bmp"));
}

// a cliff all along its edge: the plain ground behind it; none of the makers' filler nor of a chasm's floor there
TEST(land_pictures_by_the_ground_behind_a_cliff) {
    const auto by = [](const std::string& edge, bool chasm) {
        const gnd::Ground g = dressed(200, 200, {edge, "sand.bmp"}, [&](int x, int y) {
            return std::min({x, y, 199 - x, 199 - y}) < 16 && (!chasm || (y > 60 && y < 140)) ? 0 : 1;
        });
        nearring::Merged m = nearring::merge(meadow(), {piece(g, 130, 0)});
        m.pit.assign(m.g.cells.size(), 0);
        for (size_t at = 0; at < m.pit.size() && chasm; ++at) {
            const int32_t top = m.g.cells[at].top;
            m.pit[at] = top >= 0 && m.g.textures[size_t(m.g.surfaces[size_t(top)].texture)] == edge;
        }
        const landpictures::Field f = landpictures::fieldOf(m, {}, plainOf(m), kDry, 7u);
        return nameAt(m, f, 264, 30);
    };
    CHECK_EQ(by("cliff.bmp", false), std::string("sand.bmp"));
    CHECK_EQ(by("BLACK.BMP", false), std::string("sand.bmp"));
    CHECK_EQ(by("rock.bmp", true), std::string("sand.bmp"));   // a part of the edge
    CHECK_EQ(by("rock.bmp", false), std::string("rock.bmp"));
}

// one picture under two numbers (nearring::splitFloor names our floors' again): counted together, told by the first
TEST(land_pictures_one_named_twice) {
    const gnd::Ground both = dressed(200, 200, {"sand.bmp", "snow.bmp", "sand.bmp"},
                                     [](int, int y) { return y % 10 < 3 ? 0 : y % 10 < 7 ? 1 : 2; });
    nearring::Merged m = nearring::merge(meadow(), {piece(both, 130, 0)});
    const auto sand = [&m](int t) { return t >= 0 && m.g.textures[size_t(t)] == "sand.bmp"; };
    const int first = int(m.g.textures.size());
    m.g.textures.push_back("sand.bmp");  // every other of its surfaces under it
    size_t k = 0;
    for (gnd::Surface& s : m.g.surfaces)
        if (sand(s.texture) && ++k % 2) s.texture = int16_t(first);
    const landpictures::Field f = landpictures::fieldOf(m, {}, plainOf(m), kDry, 7u);
    CHECK_EQ(nameAt(m, f, 265, 40), std::string("sand.bmp"));
    CHECK(f.at(265, 40, false) < first);
}

// how much of a picture a cell shows: as on the ground
TEST(land_pictures_as_large_as_on_the_ground) {
    const gnd::Ground sand = dressed(200, 200, {"sand.bmp"}, [](int, int) { return 0; });
    const nearring::Merged m = nearring::merge(meadow(), {piece(sand, 130, 0)});
    const landpictures::Field f = landpictures::fieldOf(m, {}, plainOf(m), kDry, 7u);
    CHECK(std::fabs(f.spanOf(1) - 0.5f) < 1e-5f);
    CHECK(f.spanOf(999) == 0.25f && f.spanOf(-1) == 0.25f);
}

// the border between two neighbours' lands in bends, no straight line out; no picture of a third's among them
TEST(land_pictures_two_lands_border_in_bends) {
    const gnd::Ground sand = dressed(200, 200, {"sand.bmp"}, [](int, int) { return 0; });
    const gnd::Ground snow = dressed(200, 200, {"snow.bmp"}, [](int, int) { return 0; });
    const nearring::Merged m = nearring::merge(meadow(), {piece(sand, 130, 100), piece(snow, 130, -100)});
    const landpictures::Field f = landpictures::fieldOf(m, {}, plainOf(m), kDry, 7u);
    int least = 1000, most = -1000, turns = 0, last = 0, lost = 0;
    for (int x = 265; x < 600; ++x) {
        int y = -60;
        while (y < 120 && nameAt(m, f, x, y) == "snow.bmp") ++y;
        lost += y == -60 || y == 120 || nameAt(m, f, x, y) != "sand.bmp";
        least = std::min(least, y), most = std::max(most, y);
        if (x > 265 && y != last) ++turns;
        last = y;
    }
    CHECK_EQ(lost, 0);
    CHECK(least < 26 && most > 34 && turns > 20);
}

// far off in wide bends too: from very high a border straight to the horizon but for its small teeth
TEST(land_pictures_two_lands_border_in_wide_bends_far_off) {
    const gnd::Ground sand = dressed(200, 200, {"sand.bmp"}, [](int, int) { return 0; });
    const gnd::Ground snow = dressed(200, 200, {"snow.bmp"}, [](int, int) { return 0; });
    const nearring::Merged m = nearring::merge(meadow(), {piece(sand, 130, 100), piece(snow, 130, -100)});
    for (const uint32_t seed : {7u, 19u, 101u}) {
        const landpictures::Field f = landpictures::fieldOf(m, {}, plainOf(m), kDry, seed);
        const auto border = [&](int x) {  // the snow's cells up from the south: the middle of its border's teeth
            int cells = 0;
            for (int y = -90; y < 150; ++y) cells += nameAt(m, f, x, y) == "snow.bmp" ? 1 : 0;
            return cells - 90;
        };
        int nearLeast = 1000, nearMost = -1000, least = 1000, most = -1000, lost = 0;
        const auto over = [&](int from, int to, int by, int& low, int& high) {
            for (int x = from; x < to; x += by) low = std::min(low, border(x)), high = std::max(high, border(x));
        };
        over(262, 270, 1, nearLeast, nearMost), over(340, 600, 2, least, most);
        for (int x = 261; x < 600; x += 3)
            for (int y = -160; y < 220; y += 3) lost += nameAt(m, f, x, y) == "ours";
        CHECK(nearLeast > 20 && nearMost < 40);
        CHECK(most - least >= 36 && least > -40 && most < 100);
        CHECK_EQ(lost, 0);
    }
}

// no land in a street's paving or a quay's planks, how many of the edge's cells ever are of it
TEST(land_pictures_no_built_floor) {
    const std::string planks = "\xC7\xCA\xB5\xE5\xB9\xD9\xB4\xDA\\\xC1\xDF\xB1\xB9\xB9\xD9\xB4\xDA" "11.bmp";
    const gnd::Ground quay =
        dressed(200, 200, {planks, "sand.bmp"}, [](int x, int y) { return x > 100 && y == 7 ? 1 : 0; });
    const nearring::Merged m = nearring::merge(meadow(), {piece(quay, 130, 0)});
    const landpictures::Field f = landpictures::fieldOf(m, {}, plainOf(m), kDry, 7u);
    int other = 0;
    for (int y = -70; y < 130; y += 3) other += nameAt(m, f, 264, y) != "sand.bmp";
    CHECK_EQ(other, 0);
}
