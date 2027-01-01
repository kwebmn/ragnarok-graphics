// 3.0.29-beta.63 (the owner 31.12: «там в помещениях и данжах не нравится потолок и стены которые дорисуются»): a
// natural cave's roof (core/cave_shell). Until now the shader's vault: one height field over the whole map, without the
// cave's coloured light, a black band between the slopes' painted tops and it
#include "core/cave_shell.hpp"

#include <algorithm>

#include "shell_site.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace caveshell;

namespace {

const terrain::Sun kSun;

shellsite::Rgb rockOfSlope(float u, float v) {
    const float l = 0.40f + 0.05f * shellsite::grain(int(u * 64), int(v * 64));
    return {l, l * 0.8f, l * 0.75f};
}
shellsite::Rgb sandOfFloor(float u, float v) {
    const float l = 0.55f + 0.03f * shellsite::grain(int(u * 64) + 9, int(v * 64));
    return {l, l * 0.85f, l * 0.45f};
}

// A cave 16 by 16 in a field of 40 by 40: its sandy floor at 0, round it three cells of slope rising 14 each, and past
// them the makers' blackness, 42 up. `falls`: the slopes go down instead, an island over a chasm
struct Cave {
    shellsite::Site site;
    int sand, rock, black;
    explicit Cave(bool falls = false) : site(40, 40) {
        sand = site.picture("sand", sandOfFloor);
        rock = site.picture("rock", rockOfSlope);
        black = site.picture("black", [](float, float) { return shellsite::grey(0.01f); });
        const auto upAt = [&](int x, int y) {
            const int off = std::max({12 - x, x - 28, 12 - y, y - 28, 0});
            return float(std::min(off, 3)) * (falls ? -14.0f : 14.0f);
        };
        for (int y = 0; y < 40; ++y)
            for (int x = 0; x < 40; ++x) {
                const int off = std::max({12 - x, x - 27, 12 - y, y - 27, 0});
                site.floor(x, y, x + 1, y + 1, 0.0f, off == 0 ? sand : off <= 3 ? rock : black, off == 0);
                for (int k = 0; k < 4; ++k) site.cell(x, y).h[k] = -upAt(x + (k & 1), y + (k >> 1));
            }
    }
    Plan plan() const { return caveshell::plan(site.g, site.walk, site.pictures()); }
    terrain::Mesh build(const Plan& p, const Rock& r) const {
        gnd::Ground g = site.g;
        const int white = shellmesh::addWhite(g);
        const terrain::Atlas atlas = terrain::lightmapAtlas(g);
        return caveshell::build(g, p, r, 7, shellmesh::Lights{atlas, white, kSun, {}});
    }
};

size_t cornerAt(const Plan& p, float cellX, float cellY) {
    return size_t(cellY * kFine + 0.5f) * size_t(p.across + 1) + size_t(cellX * kFine + 0.5f);
}

}  // namespace

// it begins on the slopes while their rock is still lit: none of the painted blackness is left to see
TEST(cave_shell_begins_before_the_blackness) {
    const Cave c;
    Plan p = c.plan();
    CHECK(p.known());
    for (int y = 0; y < p.down; ++y)
        for (int x = 0; x < p.across; ++x) {
            const int cx = x / kFine, cy = y / kFine;
            const bool dark = std::max({12 - cx, cx - 27, 12 - cy, cy - 27, 0}) > 3;
            CHECK_EQ(int(p.in[size_t(y) * size_t(p.across) + size_t(x)]), dark ? 0 : 1);
        }
    CHECK(p.rock > 0.25f && p.rock < 0.45f);
    CHECK(p.slopes.size() == 1 && p.slopes[0] == c.rock);
    raise(p, 10.0f, {});
    // on its edge it meets the slope, a step past it lies under the ground
    size_t edge = 0, past = 0;
    for (size_t i = 0; i < p.corner.size(); ++i) {
        edge += p.corner[i] == 1, past += p.corner[i] == 3;
        if (p.corner[i] == 1) CHECK(std::fabs(p.roof[i] - p.ground[i]) < 9.0f);
        if (p.corner[i] == 3) CHECK(p.roof[i] < p.ground[i] - 5.0f);
    }
    CHECK(edge > 100 && past > 100);
}

TEST(cave_shell_rises_over_the_passage) {
    const Cave c;
    Plan p = c.plan();
    raise(p, 10.0f, {});
    for (int y = 14; y < 27; ++y)
        for (int x = 14; x < 27; ++x) {
            const float over = p.roof[cornerAt(p, float(x), float(y))];
            CHECK(over > 24.0f && over < 90.0f);  // room for one's head, and no hall
        }
    // no steps in it: its neighbours are near each other, away from its edge
    for (int y = 30; y < 50; ++y)
        for (int x = 30; x < 50; ++x) {
            const size_t i = size_t(y) * size_t(p.across + 1) + size_t(x);
            CHECK(std::fabs(p.roof[i] - p.roof[i + 1]) < 8.0f);
        }
}

// a pillar that holds it: the roof comes down and takes its painted black head in; whatever else stands there fits
// under
TEST(cave_shell_comes_down_to_its_pillars) {
    const Cave c;
    Plan plain = c.plan();
    raise(plain, 10.0f, {});
    Plan p = c.plan();
    raise(p, 10.0f, {{0.0f, 0.0f, 6.0f, 44.0f, true, false}});
    const size_t middle = cornerAt(p, 20, 20), beside = cornerAt(p, 20, 21), far = cornerAt(p, 26, 26);
    CHECK_EQ(p.roof[middle], 39.0f);
    CHECK(p.roof[beside] > 39.0f && p.roof[beside] < plain.roof[beside]);
    CHECK(std::fabs(p.roof[far] - plain.roof[far]) < 1.5f);
    Plan low = c.plan();  // a rock no one would take for a pillar
    raise(low, 10.0f, {{0.0f, 0.0f, 6.0f, 12.0f, true, false}});
    CHECK_EQ(low.roof[middle], plain.roof[middle]);
    Plan tall = c.plan();
    raise(tall, 10.0f, {{0.0f, 0.0f, 30.0f, 95.0f, false, false}});
    CHECK(tall.roof[middle] > 90.0f);
}

// over a chasm in its middle too, though nothing of it is lit: the makers' blackness there is depth, not the cave's end
TEST(cave_shell_over_a_chasm) {
    Cave c;
    for (int y = 18; y < 22; ++y)
        for (int x = 18; x < 22; ++x) {
            c.site.floor(x, y, x + 1, y + 1, -60.0f, c.black, false);
        }
    const Plan p = c.plan();
    for (int y = 18; y < 22; ++y)
        for (int x = 18; x < 22; ++x) CHECK(p.at(x, y) == 1);
    CHECK_EQ(p.floor[cornerAt(p, 20, 20)], 0.0f);  // measured from the floor round it
}

// its picture: the slopes' rock, of it alone - the floor's sand on the slopes' feet is left out -, without a seam where
// it repeats, and brighter: a light is 1 at most, the makers' slopes are dark
TEST(cave_shell_wears_its_slopes_rock) {
    Cave c;
    // the slope's picture goes over into the floor's sand in its lower half: in the slope's first cell
    c.site.painted[size_t(c.rock)].clear();
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const float u = (float(x) + 0.5f) / 64.0f, v = (float(y) + 0.5f) / 64.0f;
            const shellsite::Rgb at = v < 0.25f ? sandOfFloor(u, v) : rockOfSlope(u, v);
            uint32_t argb = 0xFF000000u;
            for (int q = 0; q < 3; ++q) argb |= uint32_t(at[size_t(q)] * 255.0f) << (16 - 8 * q);
            c.site.painted[size_t(c.rock)].push_back(argb);
        }
    const Plan p = c.plan();
    const Rock r = rockOf(c.site.g, p, c.site.pictures());
    CHECK(r.side >= 64 && r.argb.size() == size_t(r.side) * size_t(r.side));
    CHECK(std::fabs(r.units - float(r.side) / 1.6f) < 0.1f && r.units > 30.0f);  // as fine as on the slopes: 64 over 40
    CHECK(r.gain > 1.0f && r.gain <= 1.8f);
    double inside = 0, across = 0;
    size_t sandy = 0;
    const auto luma = [&](int x, int y) {
        const uint32_t a = r.argb[size_t(y % r.side) * size_t(r.side) + size_t(x % r.side)];
        return double(((a >> 16) & 255u) + ((a >> 8) & 255u) + (a & 255u)) / 765.0;
    };
    for (int y = 0; y < r.side; ++y) {
        for (int x = 0; x + 1 < r.side; ++x) inside += std::fabs(luma(x, y) - luma(x + 1, y)) / (r.side - 1);
        across += std::fabs(luma(r.side - 1, y) - luma(0, y));
    }
    CHECK(across < inside * 1.6);
    for (const uint32_t a : r.argb) {
        const float red = float((a >> 16) & 255u), blue = float(a & 255u);
        sandy += blue < red * 0.6f;
    }
    CHECK(sandy * 50 < r.argb.size());
}

// rock that falls from the floor is rock too: an island over a chasm
TEST(cave_shell_an_islands_rock) {
    const Cave c(true);
    const Plan p = c.plan();
    CHECK(rockOf(c.site.g, p, c.site.pictures()).side > 0);
}

// without a rock to go by it has no roof; with one each face is seen from under it
TEST(cave_shell_is_seen_from_within) {
    const Cave c;
    Plan p = c.plan();
    raise(p, 10.0f, {});
    CHECK(c.build(p, Rock{}).chunks.empty());
    const Rock r = rockOf(c.site.g, p, c.site.pictures());
    const terrain::Mesh m = c.build(p, r);
    CHECK(!m.chunks.empty());
    float over = 0;
    for (const auto& t : shellsite::trianglesOf(m)) {
        CHECK(shellsite::along(t) > 0.0f);
        CHECK(t.normal[1] > 0.0f && t.texture == 7);
        over += std::fabs((t.at[1][0] - t.at[0][0]) * (t.at[2][2] - t.at[0][2]) -
                          (t.at[1][2] - t.at[0][2]) * (t.at[2][0] - t.at[0][0])) / 2.0f;
    }
    CHECK(over > 22.0f * 22.0f * 100.0f);  // the floor, its slopes and a step past them
    // in the light of the floor under it, no black of it
    for (const terrain::Vertex& v : m.vertices) CHECK(((v.color >> 16) & 255u) > 20u);
}

// a map without a cave's floor has none
TEST(cave_shell_none_without_a_floor) {
    Cave c;
    std::fill(c.site.walk.begin(), c.site.walk.end(), uint8_t(0));
    CHECK(!c.plan().known());
}
