// 3.0.24-beta.61 (docs/superpowers/plans/2026-11-29-near-ring.md, task 1; the owner 29.11: «Вариант 1: соседи в 3D
// вплотную», «всем»): this map's ground and its neighbours' merged into one - their cells where the world sheet puts
// them, lifted, their textures and lightmaps after ours; ours kept wherever they meet; the seam eased; the ring alone
// for the third mesh, moved to this map's middle
#include <cmath>
#include <string>

#include "core/gnd.hpp"
#include "core/near_ring.hpp"
#include "core/terrain.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// a w x h ground (zoom 10), flat at y, one texture and one lightmap of the given brightness
gnd::Ground flat(int w, int h, float y, const std::string& tex, uint8_t light) {
    gnd::Ground g;
    g.width = w, g.height = h, g.zoom = 10.0f;
    g.textures = {tex};
    gnd::Lightmap lm;
    for (uint8_t& b : lm.brightness) b = light;
    for (uint8_t& c : lm.rgb) c = 0;
    g.lightmaps.push_back(lm);
    gnd::Surface s;
    s.texture = 0;
    s.lightmap = 0;
    g.surfaces.push_back(s);
    for (int k = 0; k < w * h; ++k) {
        gnd::Cell c;
        for (float& v : c.h) v = y;
        c.top = 0;
        g.cells.push_back(c);
    }
    return g;
}

const gnd::Cell& at(const nearring::Merged& m, int i, int j) {
    return m.g.cells[size_t(j) * size_t(m.g.width) + size_t(i)];
}

}  // namespace

TEST(near_ring_merge_places_and_indices) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground east = flat(20, 20, 0.0f, "grass.bmp", 200);  // the same texture, a lightmap alike to ours
    const gnd::Ground north = flat(20, 20, 0.0f, "sand.bmp", 90);
    // east: 40 GAT cells = 20 GND cells right; north: 20 GND cells up; north lifted 6 (up is -y)
    const nearring::Merged m = nearring::merge(ours, {{&east, 40.0f, 0.0f, 0.0f}, {&north, 0.0f, 40.0f, -6.0f}});
    CHECK_EQ(m.g.width, 40);
    CHECK_EQ(m.g.height, 40);
    CHECK(m.ox == 0 && m.oy == 0);
    CHECK_EQ(m.g.textures.size(), size_t(2));  // grass once, sand after it
    CHECK(m.g.textures[0] == "grass.bmp" && m.g.textures[1] == "sand.bmp");
    CHECK_EQ(m.g.lightmaps.size(), size_t(2));  // east's alike to ours: once
    const gnd::Cell& e = at(m, 25, 5);
    CHECK(e.top >= 0 && m.g.surfaces[size_t(e.top)].texture == 0 && m.g.surfaces[size_t(e.top)].lightmap == 0);
    const gnd::Cell& n = at(m, 5, 25);
    CHECK(n.top >= 0 && m.g.surfaces[size_t(n.top)].texture == 1 && m.g.surfaces[size_t(n.top)].lightmap == 1);
    CHECK(std::fabs(n.h[0] + 6.0f) < 1e-4f);
    CHECK(at(m, 25, 25).top < 0);  // the corner no map covers
    CHECK(!m.near[size_t(5) * 40 + 5] && m.near[size_t(5) * 40 + 25] && m.near[size_t(25) * 40 + 5]);
}

TEST(near_ring_merge_ours_and_first_win) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground a = flat(20, 20, -30.0f, "a.bmp", 10);
    const gnd::Ground b = flat(20, 20, -50.0f, "b.bmp", 20);
    // a overlaps ours by 5 cells; b overlaps a by 10
    const nearring::Merged m = nearring::merge(ours, {{&a, 30.0f, 0.0f, 0.0f}, {&b, 50.0f, 0.0f, 0.0f}});
    CHECK(std::fabs(at(m, 17, 5).h[0]) < 1e-4f);         // ours where a overlaps it
    CHECK(std::fabs(at(m, 21, 5).h[0] + 30.0f) < 1e-4f);  // a's
    CHECK(std::fabs(at(m, 29, 5).h[0] + 30.0f) < 1e-4f);  // a's where b overlaps it
    CHECK(std::fabs(at(m, 36, 5).h[0] + 50.0f) < 1e-4f);  // b's beyond
}

TEST(near_ring_stitch_eases_the_seam) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground east = flat(20, 20, -40.0f, "grass.bmp", 200);  // a 40-unit step at the seam
    nearring::Merged m = nearring::merge(ours, {{&east, 40.0f, 0.0f, 0.0f}});
    nearring::stitch(m, 8);
    CHECK(std::fabs(at(m, 20, 5).h[0]) < 1e-4f);           // the seam's corner: ours
    CHECK(at(m, 22, 5).h[0] > -20.0f && at(m, 22, 5).h[0] < 0.0f);  // easing
    CHECK(std::fabs(at(m, 28, 5).h[0] + 40.0f) < 1e-4f);   // 8 cells off: its own
    CHECK(std::fabs(at(m, 5, 5).h[0]) < 1e-4f);            // ours as they were
}

TEST(near_ring_ring_only_and_moved) {
    const gnd::Ground ours = flat(20, 20, 0.0f, "grass.bmp", 200);
    const gnd::Ground west = flat(20, 20, 0.0f, "grass.bmp", 200);
    const nearring::Merged m = nearring::merge(ours, {{&west, -40.0f, 0.0f, 0.0f}});
    CHECK(m.ox == 20 && m.oy == 0);
    const gnd::Ground ring = nearring::ringOnly(m);
    for (int j = 0; j < 20; ++j)
        for (int i = 20; i < 40; ++i) CHECK(ring.cells[size_t(j) * 40 + size_t(i)].top < 0);  // ours gone
    CHECK(ring.cells[5].top >= 0);  // west's kept
    const terrain::Atlas atlas = terrain::lightmapAtlas(ring);
    terrain::Mesh mesh = terrain::build(ring, 1, atlas, nullptr, nullptr, nullptr);
    CHECK(!mesh.vertices.empty());
    nearring::moveToOurs(mesh, m, ours);
    float hi = -1e9f;
    for (const terrain::Vertex& v : mesh.vertices) hi = std::max(hi, v.pos[0]);
    CHECK(std::fabs(hi + 100.0f) < 1e-3f);  // west's east edge at our west edge: x -100
}
