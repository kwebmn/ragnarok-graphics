// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 2): a neighbour's far triangles - its
// ground a quad a cell in its textures' average colours, its models kept by the landmark rule, its water, its place,
// its level (the sea rule) and the landmarks raised by distance
#include <cmath>
#include <string>

#include "core/gnd.hpp"
#include "core/real_horizon.hpp"
#include "core/real_horizon_mesh.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::realhz;

namespace {

// a w x h flat ground at height y, one texture, lightmap brightness 200; cell (vx, vy) void (no top) when vx >= 0
gnd::Ground flat(int w, int h, float y, int vx = -1, int vy = -1) {
    gnd::Ground g;
    g.width = w, g.height = h, g.zoom = 10.0f;
    g.textures = {"grass.bmp"};
    gnd::Lightmap lm;
    for (uint8_t& b : lm.brightness) b = 200;
    for (uint8_t& c : lm.rgb) c = 0;
    g.lightmaps.push_back(lm);
    gnd::Surface s;
    s.texture = 0;
    s.lightmap = 0;
    g.surfaces.push_back(s);
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            gnd::Cell c;
            for (float& v : c.h) v = y;
            c.top = (i == vx && j == vy) ? -1 : 0;
            g.cells.push_back(c);
        }
    return g;
}

bool green(const std::string& name, float rgb[3]) {
    if (name != "grass.bmp") return false;
    rgb[0] = 0.1f, rgb[1] = 0.5f, rgb[2] = 0.1f;
    return true;
}

}  // namespace

TEST(real_horizon_mesh_ground) {
    const FarMesh m = groundOf(flat(4, 4, 0.0f, 1, 2), green);
    CHECK_EQ(m.v.size(), size_t(15 * 4));
    CHECK_EQ(m.i.size(), size_t(30 * 3));
    for (const FarVertex& v : m.v) {
        CHECK(std::fabs(v.normal[1] + 1.0f) < 1e-4f);  // up is -y
        CHECK(std::fabs(v.albedo[1] - 0.5f) < 1e-4f);
        CHECK(std::fabs(v.shadow - 200.0f / 255.0f) < 1e-3f);
    }
    // the cells' places: the ground's middle at 0, a cell 10 units
    float lo = 1e9f, hi = -1e9f;
    for (const FarVertex& v : m.v) lo = std::min(lo, v.pos[0]), hi = std::max(hi, v.pos[0]);
    CHECK(std::fabs(lo + 20.0f) < 1e-4f && std::fabs(hi - 20.0f) < 1e-4f);
}

TEST(real_horizon_mesh_keep) {
    size_t seen = 0;
    CHECK(keepModel(10.0f, 10.0f, true, seen));     // a town: all
    CHECK(keepModel(120.0f, 10.0f, false, seen));   // a field's tall one
    CHECK(keepModel(10.0f, 150.0f, false, seen));   // a field's wide one
    int kept = 0;
    for (int k = 0; k < 16; ++k) kept += keepModel(10.0f, 10.0f, false, seen) ? 1 : 0;
    CHECK_EQ(kept, 2);  // every 8th small one
}

TEST(real_horizon_mesh_water) {
    gnd::Ground g = flat(5, 1, 0.0f);
    for (int i = 1; i <= 3; ++i)
        for (float& v : g.cells[size_t(i)].h) v = 30.0f;  // under the water at 20 (up is -y)
    const FarMesh w = waterOf(g, 20.0f);
    CHECK_EQ(w.v.size(), size_t(4));  // one run, one quad
    CHECK_EQ(w.i.size(), size_t(6));
    for (const FarVertex& v : w.v) CHECK(std::fabs(v.pos[1] - 20.0f) < 1e-4f);
    CHECK(waterOf(flat(5, 1, 0.0f), 20.0f).v.empty());
}

TEST(real_horizon_mesh_raise) {
    FarMesh m;
    FarVertex near{}, far{};
    near.pos[0] = 100.0f * kUnitsPerCell, near.pos[1] = -10.0f;  // 100 cells away, 10 over the median 0
    far.pos[0] = 1000.0f * kUnitsPerCell, far.pos[1] = -10.0f;   // 1000 cells away
    m.v = {near, far};
    raise(m, 0.0f, 0.0f, 0.0f, 4.0f);
    CHECK(std::fabs(m.v[0].pos[1] + 10.0f) < 1e-4f);
    CHECK(std::fabs(m.v[1].pos[1] + 40.0f) < 1e-3f);
    FarMesh under;
    FarVertex below{};
    below.pos[0] = 1000.0f * kUnitsPerCell, below.pos[1] = 5.0f;  // under the median: as it is
    under.v = {below};
    raise(under, 0.0f, 0.0f, 0.0f, 4.0f);
    CHECK(std::fabs(under.v[0].pos[1] - 5.0f) < 1e-4f);
}

TEST(real_horizon_mesh_place_and_level) {
    FarMesh m = groundOf(flat(2, 2, 0.0f), green);
    place(m, 100.0f, -50.0f, 7.0f);
    CHECK(std::fabs(m.v[0].pos[0] - (-10.0f + 100.0f)) < 1e-4f);
    CHECK(std::fabs(m.v[0].pos[1] - 7.0f) < 1e-4f);
    // the sea rule: half its ground under its water - levelled by the water
    gnd::Ground sea = flat(4, 1, 0.0f);
    for (int i = 2; i < 4; ++i)
        for (float& v : sea.cells[size_t(i)].h) v = 50.0f;
    const FarMesh seaGround = groundOf(sea, green);
    CHECK(seaMap(seaGround, 20.0f));
    CHECK(!seaMap(groundOf(flat(4, 1, 0.0f), green), 20.0f));
    const FarMesh ours = groundOf(flat(2, 2, 3.0f), green);
    CHECK(std::fabs(liftOf(seaGround, ours, true, 47.0f, 20.0f) - 27.0f) < 1e-4f);
    CHECK(std::fabs(liftOf(groundOf(flat(2, 2, -6.0f), green), ours, false, 0, 0) - 9.0f) < 1e-4f);
    CHECK(std::fabs(medianHeight(ours) - 3.0f) < 1e-4f);
}

// 3.0.24-beta.58 (task 5): a far map's black cells at its edges (the «outside» the game shows no one) are not land -
// the mock-up's rule: a texture this dark on average is left out
TEST(real_horizon_mesh_void_cells) {
    gnd::Ground g = flat(2, 1, 0.0f);
    g.textures.push_back("black.bmp");
    gnd::Surface dark;
    dark.texture = 1;
    dark.lightmap = 0;
    g.surfaces.push_back(dark);
    g.cells[1].top = 1;
    const auto avg = [](const std::string& name, float rgb[3]) {
        if (name != "black.bmp") return green(name, rgb);
        rgb[0] = rgb[1] = rgb[2] = 0.0004f;
        return true;
    };
    CHECK_EQ(groundOf(g, avg).v.size(), size_t(4));  // the grass cell alone
}
