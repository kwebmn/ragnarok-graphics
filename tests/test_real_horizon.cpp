// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 1): the real horizon's neighbours - the
// world sheet's tiles within two grid steps, their offsets in cells; the landmarks; the raise by distance
#include <cmath>
#include <string>

#include "core/real_horizon.hpp"
#include "core/world_map.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// a 5x5 grid of 58 px tiles, the middle one "mid", the rest "f<col><row>"; one far tile out of reach
worldmap::Sheet grid() {
    worldmap::Sheet s;
    s.w = 1000, s.h = 1000;
    for (int r = 0; r < 5; ++r)
        for (int c = 0; c < 5; ++c) {
            const std::string n = r == 2 && c == 2 ? "mid" : "f" + std::to_string(c) + std::to_string(r);
            s.world.push_back(worldmap::Tile{n, 100 + c * 58, 100 + r * 58, 58, 58});
        }
    s.world.push_back(worldmap::Tile{"far", 800, 800, 58, 58});
    return s;
}

const realhz::Neighbour* find(const std::vector<realhz::Neighbour>& v, const std::string& m) {
    for (const realhz::Neighbour& n : v)
        if (n.map == m) return &n;
    return nullptr;
}

}  // namespace

TEST(real_horizon_neighbours) {
    const worldmap::Sheet s = grid();
    const std::vector<realhz::Neighbour> v = realhz::neighbours(s, "mid");
    CHECK_EQ(v.size(), size_t(24));
    CHECK(find(v, "far") == nullptr);
    CHECK(find(v, "mid") == nullptr);
    const realhz::Neighbour* east = find(v, "f32");
    CHECK(east != nullptr);
    CHECK(std::fabs(east->dx - 400.0f) < 0.5f && std::fabs(east->dz) < 0.5f);
    const realhz::Neighbour* north = find(v, "f21");  // a row up on the sheet: north, +z
    CHECK(north != nullptr);
    CHECK(std::fabs(north->dx) < 0.5f && std::fabs(north->dz - 400.0f) < 0.5f);
    const realhz::Neighbour* corner = find(v, "f00");
    CHECK(corner != nullptr && corner->dx < -799.0f && corner->dz > 799.0f);
    CHECK(realhz::neighbours(s, "nowhere").empty());
    CHECK_EQ(realhz::neighbours(s, "mid", 1).size(), size_t(8));
}

TEST(real_horizon_raise) {
    CHECK(realhz::raiseOf(100, 4) == 1.0f);
    CHECK(realhz::raiseOf(150, 4) == 1.0f);
    CHECK(std::fabs(realhz::raiseOf(900, 4) - 4.0f) < 1e-4f);
    CHECK(std::fabs(realhz::raiseOf(3000, 4) - 4.0f) < 1e-4f);
    const float mid = realhz::raiseOf(500, 4);
    CHECK(mid > 1.0f && mid < 4.0f);
    CHECK(realhz::raiseOf(500, 4) > realhz::raiseOf(400, 4));
    CHECK(realhz::raiseOf(2000, 1) == 1.0f);
    CHECK(realhz::raiseOf(2000, 0) == 1.0f);  // off
}

TEST(real_horizon_landmark) {
    CHECK(realhz::landmark("geffen"));
    CHECK(realhz::landmark("glast_01"));
    CHECK(realhz::landmark("prontera"));
    CHECK(realhz::landmark("prt_gld"));
    CHECK(!realhz::landmark("gef_fild07"));
    CHECK(!realhz::landmark("yuno_fild04"));
    // 3.0.27-beta.54 (from Geffen's west shore, TestHD 22.12: the firs on the horizon four times as high, pieces of the
    // hanging bridges in the sky): the twelve maps of the Mjolnir mountains are fields by another name
    CHECK(!realhz::landmark("mjolnir_01"));
    CHECK(!realhz::landmark("mjolnir_12"));
    // but every model of theirs drawn as before (a field's small ones are one in eight)
    CHECK(realhz::keepsAll("mjolnir_01") && realhz::keepsAll("geffen"));
    CHECK(!realhz::keepsAll("gef_fild07"));
}
