// 3.0.27-beta.46 (core/ring_light): the light painted on the near ring's ground eased across its seams - the shadows of
// a neighbour's trees cut off along our edge in a straight line, the healed bands' cells each with one cell's light
#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "core/gnd.hpp"
#include "core/land_light.hpp"
#include "core/near_ring.hpp"
#include "core/ring_light.hpp"
#include "core/sun_shadows.hpp"
#include "core/terrain.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// a w x h ground, each cell its own surface and lightmap as the makers' files have them: the brightness by its place in
// drawn texels (6 a cell); a lightmap's outer texels the next cell's first, at the map's edge black (the makers' own)
gnd::Ground painted(int w, int h, const std::function<int(int X, int Y)>& light) {
    gnd::Ground g;
    g.width = w, g.height = h, g.zoom = 10.0f;
    g.textures = {"grass.bmp"};
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            gnd::Lightmap lm;
            for (int ty = 0; ty < 8; ++ty)
                for (int tx = 0; tx < 8; ++tx) {
                    const int X = i * 6 + tx - 1, Y = j * 6 + ty - 1;
                    const bool out = X < 0 || Y < 0 || X >= w * 6 || Y >= h * 6;
                    lm.brightness[ty * 8 + tx] = uint8_t(out ? 0 : light(X, Y));
                    for (int ch = 0; ch < 3; ++ch) lm.rgb[(ty * 8 + tx) * 3 + ch] = 0;
                }
            gnd::Surface s;
            s.texture = 0;
            s.lightmap = uint32_t(g.lightmaps.size());
            g.lightmaps.push_back(lm);
            gnd::Cell c;
            for (float& v : c.h) v = 0.0f;
            c.top = int32_t(g.surfaces.size());
            c.front = c.right = -1;
            g.surfaces.push_back(s);
            g.cells.push_back(c);
        }
    return g;
}

gnd::Ground even(int w, int h, int light) {
    return painted(w, h, [light](int, int) { return light; });
}

const gnd::Lightmap& mapOf(const nearring::Merged& m, int i, int j) {
    const gnd::Cell& c = m.g.cells[size_t(j) * size_t(m.g.width) + size_t(i)];
    return m.g.lightmaps[m.g.surfaces[size_t(c.top)].lightmap];
}

// the brightness at (fu, fv) of a cell as the card takes it: between the four texels round it (terrain::lightmapUv)
float litAt(const gnd::Lightmap& l, float fu, float fv) {
    const float x = 0.5f + fu * 6.0f, y = 0.5f + fv * 6.0f;
    const int x0 = std::min(int(x), 6), y0 = std::min(int(y), 6);
    const float ax = x - float(x0), ay = y - float(y0);
    const auto t = [&](int a, int b) { return float(l.brightness[b * 8 + a]); };
    const auto row = [&](int b) { return t(x0, b) * (1 - ax) + t(x0 + 1, b) * ax; };
    return row(y0) * (1 - ay) + row(y0 + 1) * ay;
}

float litAt(const nearring::Merged& m, int i, int j, float fu, float fv) { return litAt(mapOf(m, i, j), fu, fv); }

bool has(const nearring::Merged& m, int i, int j) {
    return i >= 0 && j >= 0 && i < m.g.width && j < m.g.height &&
           m.g.cells[size_t(j) * size_t(m.g.width) + size_t(i)].top >= 0;
}

bool isOurs(const nearring::Merged& m, int i, int j) {  // a cell the game draws
    const size_t at = size_t(j) * size_t(m.g.width) + size_t(i);
    return m.owner[at] == -1 && !m.lent[at];
}

// the most two cells side by side differ by along the edge they share; ours' own light a little in (its outer texels
// at the map's edge are the makers' black)
float worstStep(const nearring::Merged& m) {
    float worst = 0.0f;
    for (int j = 0; j < m.g.height; ++j)
        for (int i = 0; i < m.g.width; ++i)
            for (int up = 0; up < 2; ++up) {
                const int ni = i + (up ? 0 : 1), nj = j + (up ? 1 : 0);
                if (!has(m, i, j) || !has(m, ni, nj)) continue;
                const float a = isOurs(m, i, j) ? 11.0f / 12.0f : 1.0f, b = isOurs(m, ni, nj) ? 1.0f / 12.0f : 0.0f;
                for (const float s : {1.0f / 12.0f, 0.4f, 11.0f / 12.0f}) {
                    const float one = up ? litAt(m, i, j, s, a) : litAt(m, i, j, a, s);
                    const float two = up ? litAt(m, ni, nj, s, b) : litAt(m, ni, nj, b, s);
                    worst = std::max(worst, std::fabs(one - two));
                }
            }
    return worst;
}

}  // namespace

TEST(ring_light_a_neighbour_s_meets_ours) {
    const gnd::Ground ours = even(40, 40, 200), east = even(40, 40, 100);
    nearring::Merged m = nearring::merge(ours, {{&east, 80.0f, 0.0f, 0.0f}});
    const nearring::Merged was = m;
    CHECK(ringlight::ease(m).cells > 0);
    const auto same = [&](int i, int j) {  // the surface it had: its own light
        const size_t c = size_t(j) * size_t(m.g.width) + size_t(i);
        return m.g.cells[c].top == was.g.cells[c].top;
    };
    for (int j = 16; j < 24; ++j) {  // past the reach of the ring's other edges
        for (const float fv : {0.1f, 0.5f, 0.9f}) CHECK(std::fabs(litAt(m, 40, j, 0.0f, fv) - 200.0f) <= 2.0f);
        for (int i = 40; i < 48; ++i) CHECK(litAt(m, i, j, 0.5f, 0.5f) > litAt(m, i + 1, j, 0.5f, 0.5f) + 0.4f);
        for (int i = 48; i < 72; ++i) CHECK(same(i, j));
    }
    size_t moved = 0;
    for (int j = 0; j < 40; ++j)
        for (int i = 0; i < 40; ++i) moved += !same(i, j);
    CHECK_EQ(moved, size_t(0));  // ours
    size_t other = 0;  // all the lightmaps there were in their places, their drawn texels as they were
    for (size_t l = 0; l < was.g.lightmaps.size(); ++l)
        for (int ty = 1; ty < 7; ++ty)
            for (int tx = 1; tx < 7; ++tx) {
                const int k = ty * 8 + tx;
                other += was.g.lightmaps[l].brightness[k] != m.g.lightmaps[l].brightness[k];
            }
    CHECK_EQ(other, size_t(0));
    CHECK(worstStep(m) <= 4.0f);
}

TEST(ring_light_a_shadow_off_the_seam_stays) {
    const gnd::Ground ours = even(40, 40, 200);
    const gnd::Ground east =
        painted(40, 40, [](int X, int Y) { return X >= 12 && X < 30 && Y > 100 && Y < 130 ? 100 : 200; });
    nearring::Merged m = nearring::merge(ours, {{&east, 80.0f, 0.0f, 0.0f}});
    const nearring::Merged was = m;
    ringlight::ease(m);
    size_t other = 0;  // the texels drawn (the outer ones by the seam: ours')
    for (int j = 14; j < 26; ++j)
        for (int i = 40; i < 50; ++i)
            for (int ty = 1; ty < 7; ++ty)
                for (int tx = 1; tx < 7; ++tx)
                    other += mapOf(m, i, j).brightness[ty * 8 + tx] != mapOf(was, i, j).brightness[ty * 8 + tx];
    CHECK_EQ(other, size_t(0));
    CHECK_EQ(int(mapOf(was, 40, 20).brightness[3 * 8]), 0);  // the makers' black at their map's edge
    CHECK_EQ(int(mapOf(m, 40, 20).brightness[3 * 8]), 200);  // no thin dark line along the seam
}

// ours' own edge: the makers' black in the outer texels there - a dark line half a texel wide just inside it (11 % of
// our edges by a neighbour on the 74 rings) - the light beside them, where nearly all the cells of that lightmap end
TEST(ring_light_no_dark_line_along_ours_edge) {
    const gnd::Ground east = even(20, 20, 200);
    gnd::Ground ours = even(20, 20, 200);
    const auto lightOf = [](gnd::Ground& g, int i, int j) -> uint32_t& {
        return g.surfaces[size_t(g.cells[size_t(j) * 20 + size_t(i)].top)].lightmap;
    };
    for (int j = 1; j < 10; ++j) lightOf(ours, 19, j) = lightOf(ours, 19, 1);  // one for nine cells of the edge
    lightOf(ours, 10, 5) = lightOf(ours, 19, 1);    // and a cell within the map: half a texel of its light
    lightOf(ours, 10, 12) = lightOf(ours, 19, 12);  // and one for a cell of each: left
    nearring::Merged m = nearring::merge(ours, {{&east, 40.0f, 0.0f, 0.0f}});
    CHECK(litAt(m, 19, 3, 1.0f, 0.5f) <= 101.0f);  // half the makers' black
    ringlight::ease(m);
    for (int j = 1; j < 19; ++j)
        for (const float fv : {0.0f, 0.5f, 1.0f})
            CHECK(litAt(m, 19, j, 1.0f, fv) >= (j == 12 ? 99.0f : 198.0f));
    CHECK_EQ(int(mapOf(m, 0, 3).brightness[3 * 8]), 0);  // by nothing: as it was
}

// ours dark along the seam, theirs light with a shadow two cells in: that shadow no darker for ours' dark beside it
TEST(ring_light_stays_between_the_two) {
    const gnd::Ground ours = even(20, 20, 100);
    const gnd::Ground east =
        painted(20, 20, [](int X, int Y) { return X >= 12 && X < 24 && Y > 30 && Y < 60 ? 100 : 200; });
    nearring::Merged m = nearring::merge(ours, {{&east, 40.0f, 0.0f, 0.0f}});
    CHECK(ringlight::ease(m).cells > 0);
    int least = 255, most = 0;
    for (int j = 0; j < 20; ++j)
        for (int i = 20; i < 40; ++i)
            for (int ty = 1; ty < 7; ++ty)
                for (int tx = 1; tx < 7; ++tx) {
                    const int b = mapOf(m, i, j).brightness[ty * 8 + tx];
                    least = std::min(least, b), most = std::max(most, b);
                }
    CHECK(least >= 97 && most <= 201);  // ours' mean - the land's past the ring - 98: its black outer texels in it
    CHECK(std::fabs(litAt(m, 20, 2, 0.0f, 0.5f) - 100.0f) <= 3.0f);
}

TEST(ring_light_two_neighbours_meet_in_the_middle) {
    const gnd::Ground ours = even(40, 40, 200), east = even(40, 40, 100), corner = even(40, 40, 200);
    nearring::Merged m = nearring::merge(ours, {{&east, 80.0f, 0.0f, 0.0f}, {&corner, 80.0f, 80.0f, 0.0f}});
    CHECK(ringlight::ease(m).cells > 0);
    for (int i = 50; i < 70; ++i) {  // past the reach of ours and of the ring's outer edge: halfway, both alike
        CHECK(std::fabs(litAt(m, i, 39, 0.5f, 1.0f) - 150.0f) <= 3.0f);
        CHECK(std::fabs(litAt(m, i, 40, 0.5f, 0.0f) - 150.0f) <= 3.0f);
    }
    CHECK(std::fabs(litAt(m, 40, 39, 0.0f, 0.5f) - 200.0f) <= 3.0f);  // by ours: ours'
    CHECK(worstStep(m) <= 4.0f);
}

// gef_fild01's west (22.12): our filler healed with the light of the cell beside it, a shadow's edge through it - dark
// and light by turns in each cell of the band
TEST(ring_light_no_ribs_over_healed_cells) {
    const gnd::Ground west = even(20, 20, 200);
    gnd::Ground ours = painted(20, 20, [](int X, int) { return X >= 18 && X < 21 ? 100 : 200; });
    const gnd::Ground file = ours;
    std::vector<uint8_t> healed(400, 0);
    for (int j = 0; j < 20; ++j)
        for (int i = 0; i < 3; ++i) {  // columns 0-2 lit by column 3's lightmap: dark 18-20, light 21-23
            healed[size_t(j) * 20 + size_t(i)] = 1;
            ours.cells[size_t(j) * 20 + size_t(i)].top = ours.cells[size_t(j) * 20 + 3].top;
        }
    nearring::Merged m = nearring::merge(ours, {{&west, -40.0f, 0.0f, 0.0f}}, &healed, &file);
    const auto turns = [&](int j) {  // how much the light goes up and down from their ground to ours'
        float sum = 0.0f, last = litAt(m, 10, j, 0.0f, 0.5f);
        for (int i = 10; i < 23; ++i)
            for (int k = 0; k < 6; ++k) {
                const float now = litAt(m, i, j, (float(k) + 0.5f) / 6.0f, 0.5f);
                sum += std::fabs(now - last), last = now;
            }
        return sum;
    };
    CHECK(turns(10) > 500.0f);
    const ringlight::Eased e = ringlight::ease(m);
    CHECK_EQ(e.lent, size_t(60));
    CHECK(turns(10) < 110.0f);  // down to ours' dark edge once
    CHECK(std::fabs(litAt(m, 22, 10, 1.0f, 0.5f) - 100.0f) <= 3.0f);
}

TEST(ring_light_as_sharp_as_ours_at_the_seam) {
    const gnd::Ground ours = painted(20, 20, [](int, int Y) { return Y < 60 ? 100 : 200; }), east = even(20, 20, 200);
    nearring::Merged m = nearring::merge(ours, {{&east, 40.0f, 0.0f, 0.0f}});
    CHECK(ringlight::ease(m).cells > 0);
    CHECK(litAt(m, 20, 9, 0.0f, 0.85f) <= 106.0f);  // the texels by the shadow's edge, either side of it
    CHECK(litAt(m, 20, 10, 0.0f, 0.15f) >= 194.0f);
    CHECK(litAt(m, 23, 9, 0.5f, 0.5f) > litAt(m, 21, 9, 0.5f, 0.5f));  // and softer and lighter the farther in
}

// [view3d] shadows: ours drawn without its painted shadows - the ring's light there eased to that
TEST(ring_light_beside_ours_without_its_shadows) {
    const gnd::Ground ours = painted(40, 40, [](int X, int) { return X >= 228 ? 100 : 200; }), east = even(40, 40, 200);
    nearring::Merged m = nearring::merge(ours, {{&east, 80.0f, 0.0f, 0.0f}});
    const ringlight::Eased e = ringlight::ease(m, 200);
    CHECK(!e.at.empty() && e.sunless.size() == e.at.size() && std::is_sorted(e.at.begin(), e.at.end()));
    const auto listed = [](const ringlight::Eased& of, const nearring::Merged& in, int i, int j) {
        const gnd::Cell& c = in.g.cells[size_t(j) * size_t(in.g.width) + size_t(i)];
        const auto it = std::lower_bound(of.at.begin(), of.at.end(), in.g.surfaces[size_t(c.top)].lightmap);
        return it != of.at.end() && *it == in.g.surfaces[size_t(c.top)].lightmap ? int(it - of.at.begin()) : -1;
    };
    for (int j = 16; j < 24; ++j) {
        CHECK(litAt(m, 40, j, 0.0f, 0.5f) <= 103.0f);  // painted: ours' shadow goes on
        for (int i = 40; i < 47; ++i) {
            const int k = listed(e, m, i, j);
            CHECK(k >= 0);
            if (k >= 0) CHECK(*std::min_element(e.sunless[size_t(k)].begin(), e.sunless[size_t(k)].end()) >= 198);
        }
    }
    // ours light and theirs dark: one light with ours' shadows and without
    nearring::Merged other = nearring::merge(east, {{&ours, -80.0f, 0.0f, 0.0f}});
    const ringlight::Eased one = ringlight::ease(other, 200);
    for (int j = 16; j < 24; ++j) {
        CHECK(std::fabs(litAt(other, 39, j, 1.0f, 0.5f) - 200.0f) <= 3.0f);
        for (int i = 32; i < 40; ++i) CHECK_EQ(listed(one, other, i, j), -1);
    }
}

// nine maps of nine lights: no two cells of the ring apart along their edge, nor from ours; the land past the ring (its
// light the maps' mean, m.meanLight) met too
TEST(ring_light_no_step_anywhere) {
    std::vector<gnd::Ground> maps;
    for (const int light : {90, 255, 140, 220, 120, 200, 100, 180}) maps.push_back(even(20, 20, light));
    const gnd::Ground ours = even(20, 20, 170);
    std::vector<nearring::Piece> pieces;
    size_t k = 0;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if (dx || dy) pieces.push_back({&maps[k++], float(dx) * 40.0f, float(dy) * 40.0f, 0.0f});
    nearring::Merged m = nearring::merge(ours, pieces);
    CHECK(worstStep(m) > 60.0f);
    CHECK(ringlight::ease(m).cells > 0);
    CHECK(worstStep(m) <= 6.0f);
    const float mean = float(m.g.lightmaps[size_t(m.meanLight)].brightness[0]);
    for (int i = 0; i < 60; ++i) {
        CHECK(std::fabs(litAt(m, i, 0, 0.5f, 0.0f) - mean) <= 3.0f);
        CHECK(std::fabs(litAt(m, i, 59, 0.5f, 1.0f) - mean) <= 3.0f);
    }
}

// 3.0.27-beta.62 (F150): the land past the ring lies in the light of the ground beside it (core/land_light) - so does
// the ring's outer edge, not in the mean of ours'
TEST(ring_light_the_outer_edge_as_the_land_beside_it) {
    const gnd::Ground ours = even(64, 64, 120), east = even(64, 64, 240);
    nearring::Merged m = nearring::merge(ours, {{&east, 128.0f, 0.0f, 0.0f}}), wet = m, was = m;
    const std::vector<float> dry(m.g.cells.size() * 4, std::nanf(""));
    const landlight::Field land = landlight::fieldOf(m, dry, {}, std::nanf(""), 64);
    ringlight::Land by;
    by.field = &land, by.surface = &dry;
    CHECK(ringlight::ease(m, 200, ringlight::kReach, by).cells > 0);
    ringlight::ease(was, 200);
    const int last = m.g.width - 1;
    for (int j = 16; j < 48; ++j) {
        CHECK(std::fabs(litAt(m, last, j, 1.0f, 0.5f) - 240.0f) <= 4.0f);
        CHECK(std::fabs(litAt(was, last, j, 1.0f, 0.5f) - 120.0f) <= 3.0f);
        CHECK(std::fabs(litAt(m, 64, j, 0.0f, 0.5f) - 120.0f) <= 3.0f);  // to ours along our edge as before
    }
    // its cells under the water there: the land's beds are lit in the mean of ours'
    std::vector<float> deep(dry.size(), -5.0f);
    by.surface = &deep;
    ringlight::ease(wet, 200, ringlight::kReach, by);
    CHECK(std::fabs(litAt(wet, last, 30, 1.0f, 0.5f) - 120.0f) <= 3.0f);
}

// ... where ours' painted shadows are taken out ([view3d] shadows): theirs as painted, the lids over our own edge as
// our lit ground; those under our water in the mean of ours', whatever the ground beside them
TEST(ring_light_the_outer_edge_without_ours_shadows) {
    const gnd::Ground file = even(64, 64, 120), east = even(64, 64, 90);
    gnd::Ground ours = file;
    std::vector<uint8_t> lids(64 * 64, 0);
    for (size_t at = 0; at < lids.size(); ++at)  // along our west edge, lit by the cells beside them
        if (at % 64 < 4) lids[at] = 1, ours.cells[at].top = ours.cells[at / 64 * 64 + 4].top;
    const nearring::Merged was = nearring::merge(ours, {{&east, 128.0f, 0.0f, 0.0f}}, &lids, &file);
    const std::vector<float> dry(was.g.cells.size() * 4, std::nanf(""));
    const landlight::Field land = landlight::fieldOf(was, dry, {}, std::nanf(""), 64);
    ringlight::Land by;
    by.field = &land, by.surface = &dry;
    nearring::Merged m = was;
    const ringlight::Eased e = ringlight::ease(m, 200, ringlight::kReach, by);
    const auto sunless = [&](int i, float fu) {
        const size_t c = size_t(30 * m.g.width + i);
        const uint32_t lightmap = m.g.surfaces[size_t(m.g.cells[c].top)].lightmap;
        gnd::Lightmap l = m.g.lightmaps[lightmap];
        if (int(lightmap) <= m.meanLight)  // one of ours': no darker than its lit ground (sun_shadows::sunlessRows)
            for (uint8_t& b : l.brightness) b = std::max(b, uint8_t(200));
        for (size_t k = 0; k < e.at.size(); ++k)
            if (e.at[k] == lightmap) std::copy(e.sunless[k].begin(), e.sunless[k].end(), l.brightness);
        return litAt(l, fu, 0.5f);
    };
    CHECK(std::fabs(sunless(m.g.width - 1, 1.0f) - 90.0f) <= 4.0f);
    CHECK(std::fabs(sunless(0, 0.0f) - 200.0f) <= 4.0f);
    CHECK(std::fabs(litAt(m, 0, 30, 0.0f, 0.5f) - 120.0f) <= 3.0f);
    const landlight::Field bright = landlight::fieldOf(even(64, 64, 240), {}, std::nanf(""), 64);
    by.field = &bright;
    for (const bool under : {false, true}) {
        if (under) by.level = -5.0f;  // up is -y
        m = was;
        ringlight::ease(m, 200, ringlight::kReach, by);
        CHECK(std::fabs(litAt(m, 0, 30, 0.0f, 0.5f) - (under ? 120.0f : 240.0f)) <= 4.0f);
    }
}

// ... and lids farther than kLent cells off every edge wholly in the land's light, nothing beside them to go over to
TEST(ring_light_lids_far_off_every_edge_in_the_land_s_light) {
    const gnd::Ground file = even(64, 64, 120), east = even(64, 64, 120), bright = even(64, 64, 200);
    gnd::Ground ours = file;
    std::vector<uint8_t> lids(64 * 64, 0);
    for (size_t at = 0; at < lids.size(); ++at)
        if (at % 64 < 60) lids[at] = 1, ours.cells[at].top = ours.cells[at / 64 * 64 + 60].top;
    nearring::Merged m = nearring::merge(ours, {{&east, 128.0f, 0.0f, 0.0f}}, &lids, &file);
    const std::vector<float> dry(m.g.cells.size() * 4, std::nanf(""));
    const landlight::Field land = landlight::fieldOf(bright, {}, std::nanf(""), 64);
    ringlight::Land by;
    by.field = &land, by.surface = &dry;
    ringlight::ease(m, 200, ringlight::kReach, by);
    CHECK(std::fabs(litAt(m, 30, 30, 0.5f, 0.5f) - 200.0f) <= 3.0f);
}

// ... and along that edge as the land's light goes over from one ground's to another's, cell by cell without a step
TEST(ring_light_the_outer_edge_softly_along_the_land) {
    const gnd::Ground ours = even(64, 64, 120), east = even(64, 64, 120);
    nearring::Merged m = nearring::merge(ours, {{&east, 128.0f, 0.0f, 0.0f}});
    const std::vector<float> dry(m.g.cells.size() * 4, std::nanf(""));
    const gnd::Ground both = painted(128, 64, [](int, int Y) { return Y < 32 * 6 ? 100 : 240; });
    const landlight::Field land = landlight::fieldOf(both, {}, std::nanf(""), 64);
    ringlight::Land by;
    by.field = &land, by.surface = &dry;
    ringlight::ease(m, 200, ringlight::kReach, by);
    const int last = m.g.width - 1;
    CHECK(litAt(m, last, 20, 1.0f, 0.5f) < 115.0f && litAt(m, last, 44, 1.0f, 0.5f) > 225.0f);
    CHECK(worstStep(m) <= 4.0f);
    float before = litAt(m, last, 20, 1.0f, 0.0f), most = 0.0f;  // nor in stairs, a cell's length each
    for (int k = 0; k < 24 * 6; ++k) {
        const float here = litAt(m, last, 20 + k / 6, 1.0f, (float(k % 6) + 0.5f) / 6.0f);
        most = std::max(most, std::fabs(here - before)), before = here;
    }
    CHECK(most <= 5.0f);
}

// F57: a neighbour's cell wholly in a painted shadow, its lightmap alike to one of ours in a shadow too: where ours'
// are taken out ([view3d] shadows) it was lit with ours - a hole in its shadow
TEST(ring_light_a_neighbour_s_shadow_whole_without_ours) {
    const gnd::Ground ours = painted(40, 40, [](int X, int) { return X >= 60 && X < 120 ? 100 : 200; });
    const gnd::Ground east = painted(40, 40, [](int X, int) { return X >= 80 && X < 160 ? 100 : 200; });
    nearring::Merged m = nearring::merge(ours, {{&east, 80.0f, 0.0f, 0.0f}});
    sun_shadows::Sunless s = sun_shadows::sunlessOf(ours);
    const ringlight::Eased e = ringlight::ease(m, int(s.lit));
    sun_shadows::giveOwn(s, e.at, e.sunless);
    const terrain::Atlas atlas = terrain::lightmapAtlas(m.g);
    std::vector<uint32_t> out(atlas.argb.size());
    sun_shadows::sunlessRows(atlas, s, 0, atlas.height, out.data());
    const auto at = [&](int i, int j, int tx, int ty) {
        const size_t l = m.g.surfaces[size_t(m.g.cells[size_t(j) * size_t(m.g.width) + size_t(i)].top)].lightmap;
        const size_t cols = size_t(atlas.width) / 8;
        return int(out[(l / cols * 8 + size_t(ty)) * size_t(atlas.width) + l % cols * 8 + size_t(tx)] >> 24);
    };
    CHECK_EQ(at(15, 20, 3, 3), 200);  // ours, painted dark: lit
    for (int i = 54; i < 66; ++i) CHECK_EQ(at(i, 20, 3, 3), 100);
}

// 3.0.27-beta.63 (F156; xmas looking north and west: a thin black line over the snow along the map's edge, the land
// past it going on): a map's own ends - its edge, its makers' filler -, their black in the outer texels there
TEST(ring_light_no_dark_line_along_a_map_s_ends) {
    const int w = 6, h = 5;
    gnd::Ground g = painted(w, h, [](int X, int Y) { return 80 + 2 * X + 3 * Y; });
    std::vector<uint8_t> filler(size_t(w) * size_t(h), 0);
    filler[0] = filler[2 * 6 + 3] = 1;            // its makers' cells (0, 0) and (3, 2): black, no ground
    g.cells[4 * 6 + 5].top = -1;                  // and none at all
    g.cells[2 * 6 + 3 + 1].top = g.cells[4].top;  // (4, 2) in the surface of (4, 0), an end's
    const auto blacken = [&](int i, int j, int tx0, int tx1, int ty0, int ty1) {
        gnd::Lightmap& l = g.lightmaps[g.surfaces[size_t(g.cells[size_t(j) * 6 + size_t(i)].top)].lightmap];
        for (int ty = ty0; ty <= ty1; ++ty)
            for (int tx = tx0; tx <= tx1; ++tx) l.brightness[ty * 8 + tx] = 0;
    };
    blacken(2, 2, 7, 7, 0, 7), blacken(3, 1, 0, 7, 7, 7), blacken(3, 3, 0, 7, 0, 0);
    const gnd::Ground file = g;
    const auto of = [](const gnd::Ground& a, int i, int j) -> const gnd::Lightmap& {
        return a.lightmaps[a.surfaces[size_t(a.cells[size_t(j) * 6 + size_t(i)].top)].lightmap];
    };
    CHECK_EQ(ringlight::mendEnds(g, filler), size_t(16 + 4));  // the outermost, and those round the filler
    const auto ground = [&](int i, int j) {
        const size_t at = size_t(j) * 6 + size_t(i);
        return i >= 0 && j >= 0 && i < w && j < h && !filler[at] && file.cells[at].top >= 0;
    };
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            if (i == 5 && j == 4) continue;  // that of no ground
            const gnd::Lightmap &is = of(g, i, j), &was = of(file, i, j);
            for (int ty = 0; ty < 8; ++ty)
                for (int tx = 0; tx < 8; ++tx) {
                    // past an end the drawn texel beside it; elsewhere, the cells' own drawn ones and all: as it was
                    int x = tx, y = ty;
                    if (ground(i, j)) {
                        if (tx == 0 && !ground(i - 1, j)) x = 1;
                        if (tx == 7 && !ground(i + 1, j)) x = 6;
                        if (ty == 0 && !ground(i, j - 1)) y = 1;
                        if (ty == 7 && !ground(i, j + 1)) y = 6;
                    }
                    CHECK_EQ(int(is.brightness[ty * 8 + tx]), int(was.brightness[y * 8 + x]));
                }
        }
    for (size_t l = 0; l < file.lightmaps.size(); ++l)  // the file's own stay: another cell may have them
        CHECK(!std::memcmp(g.lightmaps[l].brightness, file.lightmaps[l].brightness, 64));
    gnd::Ground none;
    CHECK_EQ(ringlight::mendEnds(none, {}), size_t(0));
}

// one lightmap for the cells lit alike, as the makers' file has it; the coloured light likewise
TEST(ring_light_a_map_s_ends_few_lightmaps) {
    gnd::Ground g = even(30, 20, 200);
    for (gnd::Surface& s : g.surfaces) s.lightmap = 0;  // one for them all: its west and south lines black
    for (int k = 0; k < 64; ++k) g.lightmaps[0].rgb[k * 3 + 2] = k % 8 && k / 8 ? 60 : 0;
    g.lightmaps.resize(1);
    CHECK_EQ(ringlight::mendEnds(g, {}), size_t(30 + 19));
    CHECK_EQ(g.lightmaps.size(), size_t(1 + 3));  // the west side's, the south side's, the corner's
    for (int j = 0; j < 20; ++j) {
        const gnd::Lightmap& l = g.lightmaps[g.surfaces[size_t(g.cells[size_t(j) * 30].top)].lightmap];
        for (int ty = 1; ty < 7; ++ty) CHECK(l.brightness[ty * 8] == 200 && l.rgb[ty * 8 * 3 + 2] == 60);
    }
}

TEST(ring_light_ours_alone_nothing_to_do) {
    const gnd::Ground ours = even(20, 20, 200);
    nearring::Merged m = nearring::merge(ours, {});
    CHECK_EQ(ringlight::ease(m).cells, size_t(0));
    nearring::Merged none;
    CHECK_EQ(ringlight::ease(none).cells, size_t(0));
}
