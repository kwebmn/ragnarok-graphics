#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "core/game_camera.hpp"
#include "core/gnd.hpp"
#include "core/hills.hpp"
#include "core/map_axes.hpp"
#include "core/outskirts.hpp"
#include "core/own_ground.hpp"
#include "core/view3d.hpp"
#include "core/water.hpp"
#include "shader_text.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.4-beta.10 (the user: «сделай 1», «продолжай делать прототип»): the own ground drawn in place of the game's -
// where the game would put its vertices, in the game's own colours, on past its far plane
namespace {

float gameDepth(const camera::Projection& p, float zd) { return p.farZ * (1.0f - p.nearZ / zd) / (p.farZ - p.nearZ); }

// The camera at `eye` looking along the world's +z, x to the right, y down (as the game's view: up is -y)
own_ground::View straightAhead(float x, float y, float z) {
    const float m[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, x, y, z};
    own_ground::View v;
    CHECK(own_ground::viewOf(m, v));
    return v;
}

}  // namespace

TEST(own_ground_depth_as_the_game_s_and_on_past_its_far_plane) {
    const camera::Projection p = camera::projectionFor(1920, 1080);
    for (float zd : {20.0f, 300.0f, 1000.0f, 1480.0f})
        CHECK(std::fabs(own_ground::depthOf(p, zd) - gameDepth(p, zd)) < 1e-7f);
    // in order all the way out, never 1 (the far cut), the hills 10 units apart at 2000 still apart
    float last = 0.0f;
    for (float zd = 20.0f; zd < 20000.0f; zd += 5.0f) {
        const float z = own_ground::depthOf(p, zd);
        CHECK(z >= last);
        last = z;
    }
    CHECK(own_ground::depthOf(p, 1e7f) < 1.0f);
    CHECK(own_ground::depthOf(p, 2000.0f) < own_ground::depthOf(p, 2010.0f));
    CHECK(own_ground::depthOf(p, 3000.0f) < own_ground::depthOf(p, 3050.0f));
    // no step where the squeeze starts
    const float split = p.farZ - own_ground::kSqueeze;
    CHECK(std::fabs(own_ground::depthOf(p, split - 0.01f) - own_ground::depthOf(p, split + 0.01f)) < 1e-6f);
}

TEST(own_ground_vertices_where_the_game_puts_its_own) {
    const camera::Projection p = camera::projectionFor(1920, 1080);
    const own_ground::View v = straightAhead(0, 0, -400);
    own_ground::Tl2 t;
    const float file[3] = {10.0f, -20.0f, 100.0f};
    CHECK(own_ground::place(v, p, map::Axes{1, 1, 1}, file, t));
    // 500 ahead of the eye: x right of the middle, y above it (y down on the screen as in the world)
    CHECK(std::fabs(t.x - (10.0f / 500.0f * p.f0 + p.cx)) < 1e-3f);
    CHECK(std::fabs(t.y - (-20.0f / 500.0f * p.f1 + p.cy)) < 1e-3f);
    CHECK(std::fabs(t.rhw - 1.0f / 500.0f) < 1e-9f);
    CHECK(std::fabs(t.z - gameDepth(p, 500.0f)) < 1e-7f);
    // the maps' axes turned: the file's x the world's -x
    CHECK(own_ground::place(v, p, map::Axes{-1, 1, 1}, file, t));
    CHECK(std::fabs(t.x - (-10.0f / 500.0f * p.f0 + p.cx)) < 1e-3f);
    // behind the near plane: none
    const float behind[3] = {0.0f, 0.0f, -395.0f};
    CHECK(!own_ground::place(v, p, map::Axes{1, 1, 1}, behind, t));
}

TEST(own_ground_chunks_in_view) {
    const camera::Projection p = camera::projectionFor(1920, 1080);
    const own_ground::View v = straightAhead(0, 0, 0);
    float nearest = 0.0f, farthest = 0.0f;
    const float aheadLo[3] = {-10, -10, 100}, aheadHi[3] = {10, 10, 120};
    CHECK(own_ground::boxInView(v, p, 1920, 1080, aheadLo, aheadHi, 4000.0f, nearest, &farthest));
    CHECK(std::fabs(nearest - 100.0f) < 1e-3f);
    CHECK(std::fabs(farthest - 120.0f) < 1e-3f);  // 3.0.4-beta.14: the own models draw what lies past the far plane
    const float behindLo[3] = {-10, -10, -120}, behindHi[3] = {10, 10, -100};
    CHECK(!own_ground::boxInView(v, p, 1920, 1080, behindLo, behindHi, 4000.0f, nearest));
    const float rightLo[3] = {5000, -10, 100}, rightHi[3] = {5100, 10, 120};  // far off the screen's right
    CHECK(!own_ground::boxInView(v, p, 1920, 1080, rightLo, rightHi, 4000.0f, nearest));
    const float farLo[3] = {-10, -10, 5000}, farHi[3] = {10, 10, 5100};  // past how far it is drawn
    CHECK(!own_ground::boxInView(v, p, 1920, 1080, farLo, farHi, 4000.0f, nearest));
    const float roundLo[3] = {-10, -10, -50}, roundHi[3] = {10, 10, 50};  // round the eye: kept
    CHECK(own_ground::boxInView(v, p, 1920, 1080, roundLo, roundHi, 4000.0f, nearest));
    CHECK(nearest == 0.0f);
    // 3.0.4-beta.12: under the eye and partly behind it, yet off the screen (below its bottom edge) - left out: kept
    // as "round the eye", prt_fild08's chunks under the camera were most of the vertices projected (7262 of 81264 on
    // the screen at zoom 300)
    const float underLo[3] = {-10, 100, -50}, underHi[3] = {10, 120, 50};
    CHECK(!own_ground::boxInView(v, p, 1920, 1080, underLo, underHi, 4000.0f, nearest));
}

// 3.0.27-beta.58 (the review of the sea past the edges: 2514 triangles a map, 1061 before, 8135 at most, each bent, cut
// and put up every picture): one all past one side of the screen left out before that - never one with a point on it
TEST(own_ground_triangle_off_the_screen) {
    const camera::Projection p = camera::projectionFor(1920, 1080);
    const own_ground::Screen screen = own_ground::screenOf(p, 1920, 1080);
    const auto onScreen = [&](const float (&at)[3]) {
        own_ground::Tl2 t;
        return own_ground::placeView(p, at, t) && t.x >= 0 && t.x <= 1920 && t.y >= 0 && t.y <= 1080;
    };
    uint32_t seed = 7;
    const auto next = [&seed](float from, float to) {
        seed = seed * 1664525u + 1013904223u;
        return from + (to - from) * float(seed >> 8) / float(1u << 24);
    };
    size_t shown = 0, hidden = 0, out = 0;
    for (int n = 0; n < 20000; ++n) {
        float c[3][3], middle[3] = {next(-4000, 4000), next(-1500, 1500), next(-2500, 4000)};
        for (auto& corner : c)
            for (int a = 0; a < 3; ++a) corner[a] = middle[a] + next(-400, 400);
        bool any = false;
        for (int i = 0; i <= 12; ++i)
            for (int k = 0; i + k <= 12; ++k) {
                const float s = float(i) / 12.0f, t = float(k) / 12.0f;
                const float at[3] = {c[0][0] + s * (c[1][0] - c[0][0]) + t * (c[2][0] - c[0][0]),
                                     c[0][1] + s * (c[1][1] - c[0][1]) + t * (c[2][1] - c[0][1]),
                                     c[0][2] + s * (c[1][2] - c[0][2]) + t * (c[2][2] - c[0][2])};
                any = any || onScreen(at);
            }
        const bool off = own_ground::offScreen(screen, c);
        CHECK(!(any && off));
        shown += any, hidden += !any, out += off;
    }
    CHECK(shown > 500);
    CHECK(double(out) > 0.9 * double(hidden));  // nearly all of the hidden ones known by it
    // round the whole screen, its three corners off it by three sides: shown
    const float round[3][3] = {{-9000, 3000, 1000}, {9000, 3000, 1000}, {0, -9000, 1000}};
    CHECK(!own_ground::offScreen(screen, round));
}

// and the sheet by squares, a box each: every triangle in one of them, whole and once
TEST(own_ground_seas_squares) {
    std::vector<float> frame;
    for (int y = 0; y < 30; ++y)  // 40 x 30 of them 100 wide, row by row, each at a level of its own
        for (int x = 0; x < 40; ++x) {
            const float at[2] = {-2000.0f + 100.0f * float(x), -1500.0f + 100.0f * float(y)}, level = float(x - 3 * y);
            for (const std::array<float, 2>& c : {std::array<float, 2>{0, 0}, {100, 0}, {0, 100}})
                frame.insert(frame.end(), {at[0] + c[0], level + 0.01f * c[1], at[1] + c[1]});
        }
    const auto sorted = [](const std::vector<float>& of) {
        std::vector<std::array<float, 9>> out(of.size() / 9);
        for (size_t k = 0; k < out.size() * 9; ++k) out[k / 9][k % 9] = of[k];
        std::sort(out.begin(), out.end());
        return out;
    };
    const std::vector<std::array<float, 9>> before = sorted(frame);
    const std::vector<own_ground::SeaBlock> blocks = own_ground::seaBlocksOf(frame, 640.0f);
    CHECK(sorted(frame) == before);
    CHECK_EQ(blocks.size(), size_t(7 * 5));  // 4000 x 3000 by 640, from the sheet's own corner
    size_t next = 0;
    for (const own_ground::SeaBlock& b : blocks) {
        CHECK(b.first == next && b.count > 0);
        next += b.count;
        for (size_t k = size_t(b.first) * 9; k < next * 9 && k < frame.size(); ++k)
            CHECK(frame[k] >= b.lo[k % 3] && frame[k] <= b.hi[k % 3]);
        CHECK(b.hi[0] - b.lo[0] <= 740.0f && b.hi[2] - b.lo[2] <= 740.0f);
    }
    CHECK_EQ(next, before.size());
    std::vector<float> none;
    CHECK(own_ground::seaBlocksOf(none, 640.0f).empty());
}

TEST(own_ground_takes_the_game_s_colours) {
    own_ground::Shading s;
    s.reset(4, 2, 10.0f);  // 4 x 2 cells of 10: corners x -20..20, z -10..10
    CHECK_EQ(s.diffuseAt(0.0f, 0.0f), 0xFFFFFFFFu);  // nothing seen yet: white
    // the game's vertices, a hair off the corners as its own projection leaves them
    s.note(-19.97f, -10.02f, 0xFF808080u, true);
    s.note(-10.0f, -10.0f, 0xFF404040u, true);
    s.note(-20.0f, 0.01f, 0xFF808080u, true);
    s.note(-9.98f, 0.0f, 0xFF404040u, true);
    const uint32_t mid = s.diffuseAt(-15.0f, -5.0f);
    for (int k = 0; k < 24; k += 8) CHECK(std::abs(int((mid >> k) & 0xFF) - 0x60) <= 1);
    CHECK_EQ(mid >> 24, 0xFFu);
    // where the game drew nothing yet: the mean of what it did
    const uint32_t far = s.diffuseAt(15.0f, 5.0f);
    for (int k = 0; k < 24; k += 8) CHECK(std::abs(int((far >> k) & 0xFF) - 0x60) <= 1);
    // a corner drawn anew in another colour: the new one counts, once
    s.note(-20.0f, -10.0f, 0xFF404040u, true);
    s.note(-20.0f, 0.0f, 0xFF404040u, true);
    const uint32_t now = s.diffuseAt(15.0f, 5.0f);
    CHECK(std::abs(int(now & 0xFF) - 0x40) <= 1);
    // off the map: none counted, the nearest edge's
    s.note(500.0f, 500.0f, 0xFF000000u, true);
    CHECK(std::abs(int(s.diffuseAt(15.0f, 5.0f) & 0xFF) - 0x40) <= 1);
}

TEST(own_ground_follows_the_game_s_fog) {
    own_ground::Shading s;
    s.reset(4, 2, 10.0f);
    s.beginFrame();
    s.fit();
    CHECK_EQ(s.specularAt(300.0f) >> 24, 0xFFu);  // no fog seen: none
    // alpha = 280 - zd / 4 by the game's vertices, its colour 0x101010
    s.beginFrame();
    for (float zd : {100.0f, 300.0f, 500.0f}) s.fog(zd, uint32_t(280.0f - zd / 4.0f) << 24 | 0x101010u);
    s.fit();
    CHECK(std::abs(int(s.specularAt(400.0f) >> 24) - 180) <= 1);
    CHECK_EQ(s.specularAt(2000.0f) >> 24, 0u);    // past its end: all fog
    CHECK_EQ(s.specularAt(50.0f) >> 24, 0xFFu);   // before its start: none
    CHECK_EQ(s.specularAt(400.0f) & 0xFFFFFFu, 0x101010u);
    // a frame of the game's without fog
    s.beginFrame();
    for (float zd : {100.0f, 900.0f}) s.fog(zd, 0xFF000000u);
    s.fit();
    CHECK_EQ(s.specularAt(5000.0f) >> 24, 0xFFu);
}

TEST(own_ground_tells_which_corners_changed) {
    // 3.0.4-beta.12: the renderer keeps each chunk's colours and makes them again only round the corners the game gave
    // another colour (their look-ups were most of the pass: 4.4 of its 5.7 ms at zoom 1200 on prt_fild08)
    own_ground::Shading s;
    s.reset(4, 2, 10.0f);
    std::vector<uint32_t> changed, dark;
    bool mean = false;
    s.takeChanged(changed, mean, dark);
    CHECK(changed.empty());
    s.note(-20.0f, -10.0f, 0xFF808080u, true);  // corner (0, 0)
    s.note(-10.0f, -10.0f, 0xFF808080u, true);  // corner (1, 0)
    s.takeChanged(changed, mean, dark);
    CHECK_EQ(changed.size(), size_t(2));
    CHECK(mean);  // the first seen: the mean the unseen ones take moved from white
    CHECK(changed.size() == 2 && changed[0] == 0u && changed[1] == 1u);
    s.note(-20.0f, -10.0f, 0xFF808080u, true);  // the same colour again: nothing
    s.takeChanged(changed, mean, dark);
    CHECK(changed.empty() && !mean);
    // corner (4, 2): its index 2 * 5 + 4; the mean moved by less than a little
    s.note(20.0f, 10.0f, 0xFF828282u, true);
    s.takeChanged(changed, mean, dark);
    CHECK(changed.size() == 1 && changed[0] == 14u && !mean);
}

TEST(own_ground_keeps_what_lies_past_the_far_plane) {
    // 3.0.4-beta.14: a model's triangle across the game's far plane - the game draws it up to the plane, the driver the
    // rest: its part past it, as up to four corners, each the share of the triangle's three it is made of
    float w[4][3];
    const float allPast[3] = {1600.0f, 1700.0f, 1800.0f}, allNear[3] = {100.0f, 200.0f, 300.0f};
    CHECK_EQ(own_ground::pastDepth(allPast, 1500.0f, w), 3);
    CHECK(w[0][0] == 1.0f && w[1][1] == 1.0f && w[2][2] == 1.0f);
    CHECK_EQ(own_ground::pastDepth(allNear, 1500.0f, w), 0);
    // one corner past: its tip, cut where the edges cross 1500
    const float onePast[3] = {1000.0f, 1000.0f, 2000.0f};
    CHECK_EQ(own_ground::pastDepth(onePast, 1500.0f, w), 3);
    for (int k = 0; k < 3; ++k) {
        const float z = w[k][0] * onePast[0] + w[k][1] * onePast[1] + w[k][2] * onePast[2];
        CHECK(z >= 1500.0f - 1e-3f);
        CHECK(std::fabs(w[k][0] + w[k][1] + w[k][2] - 1.0f) < 1e-5f);
    }
    // two past: a four-cornered piece
    const float twoPast[3] = {2000.0f, 1000.0f, 2000.0f};
    CHECK_EQ(own_ground::pastDepth(twoPast, 1500.0f, w), 4);
    for (int k = 0; k < 4; ++k) {
        const float z = w[k][0] * twoPast[0] + w[k][1] * twoPast[1] + w[k][2] * twoPast[2];
        CHECK(z >= 1500.0f - 1e-3f);
    }
}

TEST(own_ground_a_corner_keeps_one_cell_s_colour) {
    // 3.0.4-beta.15 (R-N6FC5V: 7.7 ms a frame, 21 at most - the chunks' colours made anew every picture): the game
    // gives a corner a colour in each of the four cells round it; taken in turn, the corner changed four times a
    // picture. Its own colour is the one of the cell whose first corner it is; the others only fill a corner not seen
    own_ground::Shading s;
    s.reset(4, 2, 10.0f);
    std::vector<uint32_t> changed, dark;
    bool mean = false;
    for (int picture = 0; picture < 3; ++picture) {
        s.note(-10.0f, -10.0f, 0xFF404040u, false);  // corner (1, 0) as the cell (0, 0)'s second corner
        s.note(-10.0f, -10.0f, 0xFF808080u, true);   // the cell (1, 0)'s own first corner
        s.note(-10.0f, -10.0f, 0xFF606060u, false);  // and as another's
        s.takeChanged(changed, mean, dark);
        if (picture > 0) CHECK(changed.empty());  // no change from the second picture on
    }
    CHECK_EQ(s.diffuseAt(-10.0f, -10.0f) & 0xFFu, 0x80u);
    // a corner no cell has first (the map's last row): the first colour seen, kept
    s.note(20.0f, 10.0f, 0xFF202020u, false);
    s.note(20.0f, 10.0f, 0xFF303030u, false);
    CHECK_EQ(s.diffuseAt(20.0f, 10.0f) & 0xFFu, 0x20u);
}

// 3.0.20-beta.38 (the owner's «6,7,8,9», 9 - the frame's work on more threads): the game's ground's fog vertices summed
// in parts (each a run of the frame's ground draws, on any thread) and added in their order make the same fog line
// as taken one by one: the same alpha where it is, the game's colour the last vertex's
TEST(own_ground_fog_summed_in_parts_is_the_fog_one_by_one) {
    own_ground::Shading once, parts;
    once.reset(4, 4, 10.0f);
    parts.reset(4, 4, 10.0f);
    std::vector<own_ground::FogSums> sums(3);
    for (int i = 0; i < 90; ++i) {
        const float zd = 50.0f + 13.0f * float(i);
        const uint32_t alpha = uint32_t(std::max(0, 255 - i * 2)), rgb = 0x102030u + uint32_t(i);
        once.fog(zd, alpha << 24 | rgb);
        sums[size_t(i / 30)].add(zd, alpha << 24 | rgb);
    }
    for (const own_ground::FogSums& f : sums) parts.fogOf(f);
    once.fit();
    parts.fit();
    CHECK(once.fogged() && parts.fogged());
    for (float zd : {0.0f, 300.0f, 900.0f, 1500.0f}) CHECK_EQ(parts.specularAt(zd), once.specularAt(zd));
    own_ground::Shading clear;  // nothing fogged: none
    clear.reset(4, 4, 10.0f);
    own_ground::FogSums none;
    none.add(100.0f, 0xFF000000u | 0x445566u);
    clear.fogOf(none);
    clear.fit();
    CHECK(!clear.fogged() && clear.specularAt(500.0f) == (0xFF000000u | 0x445566u));
}

// 3.0.22-beta.22 (the pits' walls, core/pit_walls): a wall's colour by its floor's corner - as the game draws it once
// seen; not yet: the file's (3.0.27-beta.47), none known: the map's mean
TEST(own_ground_a_pits_walls_colour_by_the_floors_corner) {
    own_ground::Shading s;
    s.reset(4, 4, 10.0f);
    for (int j = 0; j <= 4; ++j)
        for (int i = 0; i <= 4; ++i)
            if (!(i == 4 && j == 4))
                s.note(float(i - 2) * 10.0f, float(j - 2) * 10.0f, i == 1 && j == 1 ? 0xFF404040u : 0xFFE0E0E0u, true);
    CHECK_EQ(s.landColour(1 * 5 + 1), 0xFF404040u);
    CHECK_EQ(s.landColour(4 * 5 + 4), s.meanColour());  // not drawn yet
    CHECK_EQ(s.landColour(999999u), s.meanColour());    // none such
    own_ground::Shading filed;
    filed.reset(4, 4, 10.0f);
    filed.setFile(std::vector<uint32_t>(25, 0xFF000000u), std::vector<uint32_t>(25, 0xFF808080u));
    CHECK_EQ(filed.landColour(4 * 5 + 4), 0xFF808080u);
}

// 3.0.20-beta.42 (the audit of the horizon): a triangle cut at view depths into the pieces between them - for what
// must run straight across a piece: the fog's line, flat nearer than where it begins and past where it ends, and the
// depth squeezed past the far plane. Beta.31's sea, eight triangles from the eye to the horizon, took the fog between
// its corners' clamped ends: half hazed where the land beside it was all haze
TEST(own_ground_a_triangle_cut_at_depths_into_the_pieces_between) {
    const float zd[3] = {10.0f, 1000.0f, 400.0f};
    const float cuts[2] = {100.0f, 500.0f};
    own_ground::DepthPiece pieces[own_ground::kMostDepthPieces];
    const int n = own_ground::cutByDepths(zd, cuts, 2, pieces);
    CHECK(n == 3);
    float area = 0.0f;
    bool bands[3] = {false, false, false};
    for (int k = 0; k < n; ++k) {
        const own_ground::DepthPiece& p = pieces[k];
        CHECK(p.corners >= 3 && p.corners <= own_ground::kMostPieceCorners && p.band >= 0 && p.band <= 2);
        bands[p.band] = true;
        const float lo = p.band == 0 ? -1e30f : cuts[p.band - 1], hi = p.band == 2 ? 1e30f : cuts[p.band];
        for (int c = 0; c < p.corners; ++c) {
            const float sum = p.share[c][0] + p.share[c][1] + p.share[c][2];
            const float z = p.share[c][0] * zd[0] + p.share[c][1] * zd[1] + p.share[c][2] * zd[2];
            CHECK(std::fabs(sum - 1.0f) < 1e-4f && z >= lo - 0.01f && z <= hi + 0.01f);
        }
        // its size among the shares (the triangle's own 0.5 there): a fan round its first corner
        for (int c = 1; c + 1 < p.corners; ++c) {
            const float ax = p.share[c][1] - p.share[0][1], ay = p.share[c][2] - p.share[0][2];
            const float bx = p.share[c + 1][1] - p.share[0][1], by = p.share[c + 1][2] - p.share[0][2];
            area += 0.5f * std::fabs(ax * by - ay * bx);
        }
    }
    CHECK(bands[0] && bands[1] && bands[2]);
    CHECK(std::fabs(area - 0.5f) < 1e-4f);  // all of the triangle, nothing twice
    // none of its depths between the cuts: one piece, the triangle itself, in its band
    const float flat[3] = {200.0f, 300.0f, 250.0f};
    CHECK(own_ground::cutByDepths(flat, cuts, 2, pieces) == 1 && pieces[0].band == 1 && pieces[0].corners == 3);
    CHECK(own_ground::cutByDepths(flat, cuts, 0, pieces) == 1 && pieces[0].band == 0);
}

TEST(own_ground_keeps_room_in_the_game_s_memory) {
    // 3.0.4-beta.20: uaRO.exe is 32-bit and not large address aware - 2 GB for the game, the driver and the card's
    // driver; lighthalzen's own world takes 214 MB as it is read. Less than kKeepFree left: the far models let go,
    // then the smooth ground, then all of it (the game's own ground)
    using own_ground::Room;
    const uint64_t mb = 1ull << 20;
    CHECK(own_ground::roomFor(1024 * mb, 100 * mb, 50 * mb) == Room::Whole);
    CHECK(own_ground::roomFor(300 * mb, 100 * mb, 50 * mb) == Room::NoModels);
    CHECK(own_ground::roomFor(250 * mb, 100 * mb, 50 * mb) == Room::Coarse);
    CHECK(own_ground::roomFor(100 * mb, 100 * mb, 50 * mb) == Room::None);
    CHECK(own_ground::roomFor(own_ground::kKeepFree, 0, 0) == Room::Whole);
}

TEST(own_ground_brings_the_models_colours_learnt_at_most_once_a_second) {
    // 3.0.4-beta.32 (R-Q3W727 «минукта неподвижно стоял ничего не трогал», prontera): 3571 of the minute's 3600
    // pictures were made anew for the colours learnt from the game's models - its cherry trees sway 4-8 degrees, its
    // signs and clock hands turn, each lit anew every picture. The far models stand still: what was learnt reaches
    // them at most every kModelsColoursEvery pictures, the last picture drawn again meanwhile
    using own_ground::kModelsColoursEvery;
    CHECK(!own_ground::modelsColoursDue(5, 5, 600));                       // nothing learnt anew
    CHECK(!own_ground::modelsColoursDue(5, 6, 0));                         // the picture made just now
    CHECK(!own_ground::modelsColoursDue(5, 9, kModelsColoursEvery - 1));  // a moment more
    CHECK(own_ground::modelsColoursDue(5, 6, kModelsColoursEvery));       // its time: made again
    CHECK(kModelsColoursEvery >= 30 && kModelsColoursEvery <= 120);       // half a second to two at 60 a second
}

TEST(own_ground_draws_its_own_from_where_its_depth_is_squeezed) {
    // 3.0.4-beta.22 (R-ZZN7GY «всеравно осталась черная полоса на воде»): past kSqueeze before the far plane the own
    // ground's depth is squeezed below 1 - a point of the game's there (its water, its models up to 1500) lies behind
    // it in depth though nearer: the game's water between 1490 and 1500 hid behind the own bed, the far water began
    // at 1500, a black strip. The own far water and models are drawn from there, their depth the own ground's
    const camera::Projection p = camera::projectionFor(1920, 1080);
    CHECK_EQ(own_ground::ownFrom(p), p.farZ - own_ground::kSqueeze);
    const float a = p.farZ / (p.farZ - p.nearZ), b = p.farZ * p.nearZ / (p.farZ - p.nearZ);
    const float gameWater = a - b / 1495.0f;  // the game's own water at 1495, its bed behind it at 1510
    CHECK(own_ground::depthOf(p, 1510.0f) < gameWater);  // hidden by the bed: not the game's to draw there
    CHECK(own_ground::depthOf(p, 1485.0f) == a - b / 1485.0f);  // nearer, the game's own depth: its water shows
    const float from = own_ground::ownFrom(p);  // where the two meet, one depth on both sides
    CHECK(std::fabs(own_ground::depthOf(p, from - 0.01f) - own_ground::depthOf(p, from + 0.01f)) < 1e-6f);
}

TEST(own_ground_cuts_a_triangle_where_its_depth_is_squeezed) {
    // 3.0.4-beta.23 (R-W7A5XC «на строениях крыша пропала под эту же линию»): a triangle of the own ground across 1490
    // had the game's depth at its near corners and the squeezed one at its far corners, the GPU carrying the depth
    // straight between them - nearer than either: a quay's wall came out in front of the roofs and the water before it.
    // Cut there, each piece one depth: the near side's part as up to four corners
    float n[4][3], f[4][3];
    const float across[3] = {1480.0f, 1500.0f, 1495.0f};
    CHECK_EQ(own_ground::nearDepth(across, 1490.0f, n), 3);   // its near corner and the two cut points
    CHECK_EQ(own_ground::pastDepth(across, 1490.0f, f), 4);   // its two far corners and the same two points
    int shared = 0;
    for (int a = 0; a < 3; ++a) {
        const float zn = n[a][0] * across[0] + n[a][1] * across[1] + n[a][2] * across[2];
        CHECK(zn <= 1490.0f + 1e-3f);
        for (int b = 0; b < 4; ++b)
            shared += std::fabs(n[a][0] - f[b][0]) < 1e-6f && std::fabs(n[a][1] - f[b][1]) < 1e-6f &&
                      std::fabs(n[a][2] - f[b][2]) < 1e-6f;
    }
    CHECK_EQ(shared, 2);  // the cut points the same on both sides: no crack
    const float allNear[3] = {100.0f, 200.0f, 300.0f};
    CHECK_EQ(own_ground::nearDepth(allNear, 1490.0f, n), 3);
    const float allFar[3] = {1600.0f, 1700.0f, 1800.0f};
    CHECK_EQ(own_ground::nearDepth(allFar, 1490.0f, n), 0);
}

TEST(own_ground_colourss_its_corners_once_and_its_points_between_them) {
    // 3.0.4-beta.30: the hills' light a corner of the cells, made once a light (a map's 40 000 corners), each point's
    // between its cell's four - 73 ns a point were the normal and the light at each (the first picture of a map 3 ms
    // dearer), the light between the corners costs a few
    gnd::Ground g;
    g.width = 2, g.height = 1, g.zoom = 10.0f;
    g.cells.resize(2);
    for (gnd::Cell& c : g.cells) c.top = 0;
    g.cells[0].h[0] = g.cells[0].h[2] = 0.0f, g.cells[0].h[1] = g.cells[0].h[3] = -5.0f;  // rising along x
    g.cells[1].h[0] = g.cells[1].h[2] = -5.0f, g.cells[1].h[1] = g.cells[1].h[3] = -5.0f;  // flat on top
    const std::vector<float> n = own_ground::cornerNormals(g);
    const float toSun[3] = {-0.6f, -0.8f, 0.0f};
    const std::vector<float> lights = own_ground::cornerLights(n, toSun, 0.55f, 1.0f);
    CHECK_EQ(lights.size(), size_t(3 * 2));
    for (size_t k = 0; k < lights.size(); ++k)
        CHECK_EQ(lights[k], own_ground::Relief(toSun, 0.55f, 1.0f).at(&n[k * 3]));
    // between: corner (0, 0) of the slope and corner (1, 0) shared by both cells - half way along the first cell
    const float half = own_ground::lightAt(lights, g.width, g.height, g.zoom, -5.0f, -5.0f);
    CHECK(std::fabs(half - 0.5f * (lights[0] + lights[1])) < 1e-5f);
    CHECK(own_ground::lightAt(lights, g.width, g.height, g.zoom, -10.0f, -5.0f) == lights[0]);  // a corner: its own
    CHECK(own_ground::lightAt({}, g.width, g.height, g.zoom, 0.0f, 0.0f) == 1.0f);  // none: no light
}

// 3.0.27-beta.62 (F151): the makers' border falls steeply away by the edge - with the land past the edges over it
// none of its slope in the hills' light of the ground's last corners; a corner of its cells alone flat
TEST(own_ground_corner_normals_without_the_makers_border) {
    gnd::Ground g;
    g.width = 4, g.height = 1, g.zoom = 10.0f;
    g.cells.resize(4);
    for (int x = 0; x < 4; ++x) {
        g.cells[size_t(x)].top = 0;
        for (int k = 0; k < 4; ++k) g.cells[size_t(x)].h[k] = x + (k & 1) > 2 ? 68.0f : 0.0f;
    }
    const std::vector<uint8_t> border = {0, 0, 1, 1};
    const std::vector<float> with = own_ground::cornerNormals(g), n = own_ground::cornerNormals(g, &border);
    CHECK_EQ(n.size(), with.size());
    CHECK(with[2 * 3] > 0.9f);  // the last corner of the ground's own turned aside
    CHECK(n[2 * 3] == 0.0f && n[2 * 3 + 1] == -1.0f && n[2 * 3 + 2] == 0.0f);
    CHECK(n[3 * 3] == 0.0f && n[3 * 3 + 1] == -1.0f);
    CHECK(n[1 * 3 + 1] == with[1 * 3 + 1]);
}

// 3.0.27-beta.47: the same light by a vertex's own normal, for the neighbours' ground and the land past the edges (up
// to 990 000 vertices a map, the light's own part worked out once)
TEST(own_ground_the_hills_light_by_a_vertexs_normal) {
    const float toSun[3] = {1.2f, -1.6f, 0.0f};  // of any length
    const own_ground::Relief half(toSun, 0.55f, 0.6f);
    const auto near = [](float a, float b) { return std::fabs(a - b) < 1e-5f; };
    const float flat[3] = {0.0f, -1.0f, 0.0f}, to[3] = {0.6f, -0.8f, 0.0f}, off[3] = {-0.6f, -0.8f, 0.0f};
    CHECK(near(half.at(flat), 1.0f));
    CHECK(near(half.at(to), 1.0f + (1.0f / 0.91f - 1.0f) * 0.6f));     // 0.55 + 0.45 x 0.8 the flat's
    CHECK(near(half.at(off), 1.0f + (0.676f / 0.91f - 1.0f) * 0.6f));  // 0.55 + 0.45 x 0.28
    const float back[3] = {-1.0f, 0.0f, 0.0f};
    CHECK(near(own_ground::Relief(toSun, 0.0f, 1.0f).at(back), 0.6f));  // 0.6 the least
    // the card's over the game's own ground (hillLight), its corners' normals packed (core/hills): the same
    for (const float* n : {flat, to, off, back}) {
        hlsl::Shader s;
        s.r0 = s.r4 = s.r8 = 1.0f;
        s.sceneDepth.make(2, 2);
        s.sceneDepth.texels.assign(4, hills::pack(n[0], n[2]));
        s.sourceRect = {0.0f, 0.0f, 1.0f, 2.0f + 1024.0f * 2.0f};
        s.sourceClamp = {toSun[0], toSun[1], toSun[2], 0.0f};
        s.footprint = 0.6f, s.sharpen = 0.55f;
        CHECK(std::fabs(s.hillLight({0.5f, 0.0f, 0.5f}) - half.at(n)) < 1e-3f);
    }
    const float none[3] = {0.0f, 0.0f, 0.0f};
    CHECK(own_ground::Relief(none, 0.55f, 1.0f).at(to) == 1.0f);  // no sun
    // on a colour: each channel, 255 at most, its alpha its own
    CHECK_EQ(own_ground::lighted(0x80FF6400u, 1.2f), 0x80FF7800u);
    CHECK_EQ(own_ground::lighted(0xFF6432C8u, 0.5f), 0xFF321964u);
}


// 3.0.5-beta.13: the view's depth of a world place as one row (the seams on the card leave out a cell at the near
// plane by it) - toView's depth, for a camera turned and tilted
TEST(own_ground_depth_row_is_the_views_depth_of_a_place) {
    const float c = std::cos(0.7f), s = std::sin(0.7f), ct = std::cos(-0.6f), st = std::sin(-0.6f);
    // the view's ways in the world: turned about y by 0.7, tilted about its x by -0.6
    const float m[12] = {c, 0, -s, s * st, ct, c * st, s * ct, -st, c * ct, 120.0f, -80.0f, 300.0f};
    own_ground::View v;
    CHECK(own_ground::viewOf(m, v));
    float row[4];
    own_ground::depthRow(v, row);
    for (float x : {-50.0f, 0.0f, 400.0f})
        for (float z : {-200.0f, 10.0f, 900.0f}) {
            const float w[3] = {x, 7.0f, z};
            float view[3];
            own_ground::toView(v, w, view);
            CHECK(std::fabs(w[0] * row[0] + w[1] * row[1] + w[2] * row[2] + row[3] - view[2]) < 1e-3f);
        }
}

// 3.0.7-beta.3 (R-YXZM7Y «посмотри насчет освещения стен»): the game's own walls checked against the light the own
// ground gives them - for the log, the mechanism proved on the player's own maps
TEST(own_ground_checks_the_game_s_walls_against_its_own) {
    // 4 x 2 cells of 10 (x -20..20, z -10..10): cell (1, 0)'s right side lit 0xff4d4d4d, cell (2, 0)'s far side
    // 0xff8c8c8c; 2 a cell, the right side's first
    std::vector<uint32_t> light(4 * 2 * 2, 0u);
    light[(0 * 4 + 1) * 2] = 0xFF4D4D4Du;
    light[(0 * 4 + 2) * 2 + 1] = 0xFF8C8C8Cu;
    own_ground::WallCheck w;
    w.reset(4, 2, 10.0f);
    // its right side: x = 0 (a hair off), z -10..0; the game's colour as ours, a channel 2 apart at most
    const float rightLo[2] = {-0.02f, -10.0f}, rightHi[2] = {0.01f, 0.0f};
    w.note(rightLo, rightHi, 0xFF4E4C4Du, light);
    CHECK(w.seen() == 1 && w.alike() == 1);
    w.note(rightLo, rightHi, 0xFF4D4D4Du, light);  // the same wall again: counted once
    CHECK(w.seen() == 1 && w.alike() == 1);
    // the far side of cell (2, 0): z = 0, x 0..10 - the game's another colour
    const float farLo[2] = {0.0f, -0.01f}, farHi[2] = {10.0f, 0.02f};
    w.note(farLo, farHi, 0xFF4D4D4Du, light);
    CHECK(w.seen() == 2 && w.alike() == 1);
    CHECK_EQ(w.firstApart(), std::string("2,0 far side: the game's ff4d4d4d, ours ff8c8c8c"));
    // a wall the map has none of there, or off the map: not counted
    const float noneLo[2] = {10.0f, 0.0f}, noneHi[2] = {10.0f, 10.0f};
    w.note(noneLo, noneHi, 0xFF000000u, light);
    const float offLo[2] = {500.0f, 500.0f}, offHi[2] = {500.0f, 510.0f};
    w.note(offLo, offHi, 0xFF000000u, light);
    CHECK_EQ(w.seen(), 2u);
    // a new map: all anew
    w.reset(4, 2, 10.0f);
    CHECK(w.seen() == 0 && w.alike() == 0 && w.firstApart().empty());
}

// 3.0.18-beta.5 (the owner: «меня интересует именно засветление стен» - in_sphinx1, moc_pryd05 walls twice as bright):
// the first wall apart tells all its corners as the game gave them, not the first alone
TEST(own_ground_wall_check_tells_the_corners_of_the_first_wall_apart) {
    std::vector<uint32_t> light(4 * 2 * 2, 0u);
    light[(0 * 4 + 2) * 2 + 1] = 0xFF334C4Cu;
    own_ground::WallCheck w;
    w.reset(4, 2, 10.0f);
    const float farLo[2] = {0.0f, -0.01f}, farHi[2] = {10.0f, 0.02f};
    const uint32_t corners[4] = {0xFF162626u, 0xFF162626u, 0xFF334C4Cu, 0xFF000000u};
    w.note(farLo, farHi, corners[0], light, corners, 4);
    CHECK_EQ(w.firstApart(), std::string("2,0 far side: the game's ff162626, ours ff334c4c; its corners ff162626 "
                                         "ff162626 ff334c4c ff000000"));
}

// 3.0.20-beta.80 (the owner: «засветление стен» - «иногда случается, иногда нет»): uaRO.exe draws every surface of its
// ground with its colour times the light's factors of the moment (FUN_004E5E20: 0x7710E4, E8, EC) - under the
// server's night, in a dungeon (pay_dun00 0.58: the game's walls ff3b3b3b, the own ground's ff666666 = 0x66 x 0.58),
// in prt_in (0.82 red and green, 1 blue). The own ground's tops took it from the game's corners; its walls did not
TEST(own_ground_a_wall_in_the_game_s_factors_of_the_moment) {
    const float none[3] = {1.0f, 1.0f, 1.0f}, dungeon[3] = {0.58f, 0.58f, 0.58f}, night[3] = {0.82f, 0.82f, 1.0f};
    CHECK_EQ(own_ground::byFactors(0xFF666666u, none), 0xFF666666u);
    CHECK_EQ(own_ground::byFactors(0xFF666666u, dungeon), 0xFF3B3B3Bu);  // as the game drew pay_dun00's
    CHECK_EQ(own_ground::byFactors(0xFFCCCCFFu, night), 0xFFA7A7FFu);    // prt_in's: the game's ffa7a9ff
    const float brighter[3] = {1.5f, 2.0f, 0.0f};
    CHECK_EQ(own_ground::byFactors(0x80C0A010u, brighter), 0x80FFFF00u);  // whole at 255, its alpha kept
    // the walls' check: the game's colour against ours in the factors it drew with
    std::vector<uint32_t> light(4 * 2 * 2, 0u);
    light[(0 * 4 + 1) * 2] = 0xFF666666u;
    own_ground::WallCheck w;
    w.reset(4, 2, 10.0f);
    const float rightLo[2] = {-0.02f, -10.0f}, rightHi[2] = {0.01f, 0.0f};
    w.note(rightLo, rightHi, 0xFF3B3B3Bu, light, nullptr, 0, dungeon);
    CHECK(w.seen() == 1 && w.alike() == 1);
    // the factors kept for the renderer, as the game's camera is: none known - 1
    float f[3] = {0.0f, 0.0f, 0.0f};
    camera::groundFactors(f);
    CHECK(f[0] == 1.0f && f[1] == 1.0f && f[2] == 1.0f);
    camera::setGroundFactors(night);
    camera::groundFactors(f);
    CHECK(f[0] == 0.82f && f[1] == 0.82f && f[2] == 1.0f);
    camera::setGroundFactors(none);
}

// 3.0.18-beta.189 (R-VHMGXR: the ground washed, the models not): the game's corners' mean told when it jumps
TEST(own_ground_channels_apart) {
    CHECK_EQ(own_ground::channelsApart(0xFF364031u, 0xFF364031u), 0);
    CHECK_EQ(own_ground::channelsApart(0xFF364031u, 0x00364031u), 0);  // alpha not counted
    CHECK_EQ(own_ground::channelsApart(0xFF364031u, 0xFFCE9EA4u), 0xCE - 0x36);
    CHECK_EQ(own_ground::channelsApart(0xFF000010u, 0xFF000000u), 16);
}

// 3.0.19-beta.20 (R-K2JPUU «чтото фпс тупит, скорость не очень»: from the eyes 104 of Morocc's 400 chunks in view,
// 218 012 vertices of the smooth ground made on the processor a frame - 9 ms, up to 25): the smooth ground to where a
// cell is kFinePixels wide (zoom * f1 / 40) - in the game's own view 600 at least, as before; in the 3D view (a level
// look foreshortens the ground further) from kFineNearestWide
TEST(own_ground_smooth_as_far_as_its_cells_are_wide) {
    const auto near = [](float a, float b, float eps) { return std::fabs(a - b) <= eps; };
    CHECK(near(own_ground::fineDepthOf(10.0f, 4686.6f, false), 1171.65f, 0.1f));  // the game's 15 degrees
    CHECK(own_ground::fineDepthOf(10.0f, 2000.0f, false) == 600.0f);               // its nearest, as before
    CHECK(own_ground::fineDepthOf(10.0f, 9000.0f, false) == 1500.0f);
    CHECK(near(own_ground::fineDepthOf(10.0f, 881.2f, true), 220.3f, 0.1f));    // from the eyes, 70 degrees
    CHECK(near(own_ground::fineDepthOf(10.0f, 1068.7f, true), 267.2f, 0.1f));   // behind, 60 degrees
    CHECK(own_ground::fineDepthOf(10.0f, 300.0f, true) == own_ground::kFineNearestWide);
    CHECK(own_ground::fineDepthOf(10.0f, 4686.6f, true) < 1500.0f);
}

// 3.0.19-beta.21 (R-4JGBJS «всеравно тормозит» on .20: from behind 339 of moc_fild10's 500 chunks in view - the own
// ground went 4000 ahead, up to 16 ms a frame on the processor): in the 3D view it ends where its haze has the world
// whole (view3d::kHazeWholePast past the sky's reach) - nothing there to see; the game's own view as far as before
TEST(own_ground_as_far_as_the_3d_haze_lets_one_see) {
    CHECK(own_ground::mostDepthOf(false, 1200.0f) == 4000.0f);
    // 3.0.19-beta.24: just past the 3D view's sight ([view3d] distance), where the haze is whole
    CHECK(own_ground::mostDepthOf(true, 1500.0f) >= view3d::hazeReach(1450.0f, 1500.0f) + view3d::kHazeWholePast);
    CHECK(own_ground::mostDepthOf(true, 1500.0f) <= 1600.0f);
    CHECK(own_ground::mostDepthOf(true, 1000.0f) >= 1000.0f && own_ground::mostDepthOf(true, 1000.0f) <= 1100.0f);
}

// 3.0.24-beta.62 (the near ring): a far model's or water's triangle drawn from `start` on is cut there and where the
// depth is squeezed - no piece runs across either (R-W7A5XC: the game's depth at one corner, the squeezed one at
// another); the neighbours' from just past the near plane
TEST(own_ground_past_cuts_at_start_and_squeeze) {
    float cuts[2] = {0, 0};
    CHECK_EQ(own_ground::pastCuts(1200.0f, 1490.0f, cuts), 2);
    CHECK(cuts[0] == 1200.0f && cuts[1] == 1490.0f);
    CHECK_EQ(own_ground::pastCuts(1490.0f, 1490.0f, cuts), 1);
    CHECK(cuts[0] == 1490.0f);
    CHECK_EQ(own_ground::pastCuts(1600.0f, 1490.0f, cuts), 1);
    CHECK(cuts[0] == 1600.0f);  // past the squeeze already: from its start alone
    // a triangle from 1000 to 1700: the pieces past 1200 - one to the squeeze, one past it - each on one side of both
    const float zd[3] = {1000.0f, 1700.0f, 1700.0f};
    const int count = own_ground::pastCuts(1200.0f, 1490.0f, cuts);
    own_ground::DepthPiece pieces[own_ground::kMostDepthPieces];
    const int made = own_ground::cutByDepths(zd, cuts, count, pieces);
    int kept = 0;
    for (int k = 0; k < made; ++k) {
        if (pieces[k].band < 1) continue;
        ++kept;
        float least = 1e9f, most = -1e9f;
        for (int c = 0; c < pieces[k].corners; ++c) {
            const float z = pieces[k].share[c][0] * zd[0] + pieces[k].share[c][1] * zd[1] +
                            pieces[k].share[c][2] * zd[2];
            least = std::min(least, z), most = std::max(most, z);
        }
        CHECK(least >= 1200.0f - 0.01f);
        CHECK(most <= 1490.0f + 0.01f || least >= 1490.0f - 0.01f);
    }
    CHECK_EQ(kept, 2);
}

// 3.0.24-beta.77 (R-EE2R7D: «the game's ground for the own ground's colours» 1.24 ms a picture): a corner taken - noted
// already, or none there - is one another cell's note (not its own) leaves as it is: the frame's threads leave those
// out before the shading's own turn
TEST(own_ground_shading_a_corner_taken) {
    own_ground::Shading s;
    s.reset(4, 4, 10.0f);  // corner (i, j) at x = (i - 2) * 10, z = (j - 2) * 10
    CHECK(!s.taken(-20.0f, -20.0f));
    CHECK_EQ(s.seen(), 0u);
    s.note(-20.0f, -20.0f, 0xFF808080u, false);
    CHECK(s.taken(-20.0f, -20.0f));
    CHECK_EQ(s.seen(), 1u);
    CHECK(!s.taken(-10.0f, -20.0f));
    CHECK(s.taken(500.0f, 0.0f));  // none there
    s.note(-10.0f, -20.0f, 0u, true);  // no colour: not noted
    CHECK(!s.taken(-10.0f, -20.0f));
}

// 3.0.24-beta.78 (R-8CFYCW «какаято стена за порталом»: a black band at gef_fild07's east edge - the game draws the
// makers' filler cells (BACKSIDE.BMP, its colour #FF000000) black, the ring past the edge took that black from the
// corners learnt): a cell of the filler by a place in it - the cell's corner at its least x and z, as Shading::note
// counts them; outside the map none
TEST(own_ground_a_filler_cell_by_its_place) {
    const int w = 4, h = 3;
    const float zoom = 10.0f;
    std::vector<uint8_t> filler(size_t(w * h), 0);
    filler[size_t(1 * w + 3)] = 1;  // the cell (3, 1): x from 10 to 20, z from -5 to 5
    CHECK(own_ground::fillerAt(filler, w, h, zoom, 10.0f, -5.0f));
    CHECK(own_ground::fillerAt(filler, w, h, zoom, 19.0f, 4.0f));
    CHECK(!own_ground::fillerAt(filler, w, h, zoom, 0.0f, -5.0f));   // the cell (2, 1)
    CHECK(!own_ground::fillerAt(filler, w, h, zoom, 25.0f, 0.0f));   // past the map
    CHECK(!own_ground::fillerAt({}, w, h, zoom, 10.0f, -5.0f));      // none known
}


// 3.0.27-beta.23 (cmd_fild08 on TestHD 17.12: a soft black line along its east band - the game colours a vertex in
// the colour of the cell it is the first corner of, a cell of the land beside the filler took the filler's black at
// its far corners, and the ring's land by the edge took it from there): whose the corner nearest (x, z) is - the
// filler's when it is the first corner (its least x and z, as Shading::note counts them) of a cell of the filler
// 3.0.27-beta.45 (prt_maze01: the game's soft dark edges of its rooms): and what a cell of the filler teaches - its own
// corner and those past the last row or by no ground, that no cell owns; a land cell's corner that one's to teach
TEST(own_ground_whose_corner_a_vertex_colours) {
    using own_ground::Colours;
    const int w = 4, h = 3;
    const float zoom = 10.0f;
    std::vector<uint8_t> filler(size_t(w * h), 0);
    filler[size_t(1 * w + 3)] = 1;  // the cell (3, 1): x from 10 to 20, z from -5 to 5
    const auto land = [&](float x, float z) { return own_ground::coloursOf(filler, w, h, zoom, false, x, z); };
    const auto dark = [&](float x, float z) { return own_ground::coloursOf(filler, w, h, zoom, true, x, z); };
    CHECK(land(10.0f, -5.0f) == Colours::Filler);   // a land cell's vertex on the filler's first corner
    CHECK(land(9.6f, -4.7f) == Colours::Filler);    // a vertex a little off it
    CHECK(land(10.4f, -5.3f) == Colours::Filler);
    CHECK(land(20.0f, -5.0f) == Colours::Filler);   // its east corner: past the map, no cell's - the game's black
    CHECK(land(10.0f, 5.0f) == Colours::Land);      // its north one: the cell (3, 2)'s
    CHECK(land(0.0f, -5.0f) == Colours::Land);      // the cell (2, 1)'s: the land's
    CHECK(land(-25.0f, -20.0f) == Colours::None);   // before the map
    CHECK(land(std::nanf(""), -5.0f) == Colours::None);
    CHECK(own_ground::coloursOf({}, w, h, zoom, false, 10.0f, -5.0f) == Colours::Land);  // no filler known
    CHECK(dark(10.0f, -5.0f) == Colours::Filler);   // its own corner
    CHECK(dark(20.0f, -5.0f) == Colours::Filler);   // past the last column: no cell's
    CHECK(dark(10.0f, 5.0f) == Colours::None);      // the land cell (3, 2)'s
    // 3.0.27-beta.47 (cmd_fild08's north edge, TestHD 22.12: a near-black pit of the land past it - the ground's own
    // last row ends in the game's black, taught as the land's): by no ground at all the same, but a hole the ground
    // closes round: nothing drawn in it, the game's black there the land's own
    filler[size_t(2 * w + 3)] = outskirts::kNoGround;
    CHECK(dark(10.0f, 5.0f) == Colours::Filler);
    CHECK(land(10.0f, 5.0f) == Colours::Filler);
    filler[size_t(2 * w + 3)] = outskirts::kHole;
    CHECK(dark(10.0f, 5.0f) == Colours::Filler);
    CHECK(land(10.0f, 5.0f) == Colours::Land);
}

// 3.0.27-beta.47: the corners' colours worked out from the map's file (groundcolours::cornersOf) - one the game has not
// drawn yet takes the file's by the game's factors of the moment (before: the mean of those seen); one it draws alike
// stays in the file's: the factors moved (the night), the corners out of its sight move with those in it, and nothing
// is told as changed; one it draws another way is the game's own, as ever
TEST(own_ground_corners_from_the_file_till_the_game_draws_another) {
    own_ground::Shading s;
    s.reset(8, 1, 10.0f);  // 8 x 1 cells of 10: corner (i, j) at x = (i - 4) * 10, z = (j - 0.5) * 10
    std::vector<uint32_t> file(18, 0xFF808080u);
    file[1] = 0xFFC08040u;
    s.setFile(file, file);
    const auto at = [&s](int i) { return s.diffuseAt(float(i - 4) * 10.0f, -5.0f); };
    const auto note = [&s](int i, uint32_t c) { s.note(float(i - 4) * 10.0f, -5.0f, c, true); };
    std::vector<uint32_t> changed, dark;
    bool meanMoved = false;
    s.takeChanged(changed, meanMoved, dark);
    CHECK_EQ(at(1), 0xFFC08040u);
    CHECK_EQ(at(5), 0xFF808080u);
    note(1, 0xFFC08040u), note(2, 0xFF81807Fu), note(3, 0xFF404040u);  // the file's, near it (2 at most), another
    s.takeChanged(changed, meanMoved, dark);
    CHECK(changed == (std::vector<uint32_t>{3u}) && !meanMoved && dark.empty());
    CHECK_EQ(at(2), 0xFF808080u);
    CHECK_EQ(at(3), 0xFF404040u);
    CHECK_EQ(at(5), 0xFF808080u);  // not seen: the file's, whatever the others' mean
    CHECK(s.fileSeen() == 3 && s.fileAlike() == 2);
    CHECK(s.fileApart() == "3,0: the game's ff404040, the file's ff808080");
    // the night's factors: every corner of the file's in them at once, cut as the game cuts
    const float night[3] = {0.5f, 0.75f, 0.51f};
    s.setFactors(night);
    CHECK_EQ(at(1), 0xFF606020u);
    CHECK_EQ(at(2), 0xFF406041u);
    CHECK_EQ(at(7), 0xFF406041u);
    CHECK_EQ(at(3), 0xFF404040u);  // the game's own till it draws it again
    note(2, 0xFF406041u), note(3, 0xFF406041u);
    s.takeChanged(changed, meanMoved, dark);
    CHECK(changed == (std::vector<uint32_t>{3u}));  // alike again: the file's
    const float day[3] = {1.0f, 1.0f, 1.0f};
    s.setFactors(day);
    CHECK_EQ(at(3), 0xFF808080u);
    CHECK(s.fileSeen() == 3 && s.fileAlike() == 2);  // each corner told once
    // another map: none of it
    s.reset(8, 1, 10.0f);
    CHECK_EQ(at(5), 0xFFFFFFFFu);
    CHECK(s.fileSeen() == 0 && s.fileApart().empty());
}

// the log's check (alberta 22.12: 17613 of 17697 alike): a corner told by the cell it is the first of alone - another's
// at a step there stands at another height, in another light - and told though it changes nothing
TEST(own_ground_the_files_check_by_a_corners_own_cell) {
    own_ground::Shading s;
    s.reset(8, 1, 10.0f);
    const std::vector<uint32_t> file(size_t(9 * 2), 0xFF808080u);
    s.setFile(file, file);
    const auto note = [&s](int gx, uint32_t c, bool own) { s.note((float(gx) - 4.0f) * 10.0f, -5.0f, c, own); };
    note(2, 0xFF303030u, false);  // the cell beside it, a step up
    CHECK(s.fileSeen() == 0 && s.fileApart().empty());
    note(2, 0xFF808080u, true);
    CHECK(s.fileSeen() == 1 && s.fileAlike() == 1);
    note(3, 0xFF808080u, false);
    note(3, 0xFF808080u, true);  // the same colour again: its own cell's all the same
    CHECK(s.fileSeen() == 2 && s.fileAlike() == 2);
    note(4, 0xFF303030u, true);
    CHECK(s.fileSeen() == 3 && s.fileAlike() == 2);
    CHECK(s.fileApart() == "4,0: the game's ff303030, the file's ff808080");
}

// 3.0.27-beta.45 (prt_maze01, TestHD 22.12: in the game a labyrinth's room fades into the black round it, on our own
// ground it stood lit up to a hard edge - since .23 and .24 the corners the filler's cells own took the land's colour
// everywhere): the game's own colour at such a corner kept apart (noteFiller) - our cells take it while no land is
// drawn past the edges (as it begins; setLandShown), the land's while it is; the land past the edges, the mean and
// the count of the corners seen never know of it
TEST(own_ground_the_filler_keeps_the_games_dark_where_no_land_is_drawn) {
    own_ground::Shading s;
    s.reset(8, 1, 10.0f);  // 8 x 1 cells of 10: corner (i, j) at x = (i - 4) * 10, z = (j - 0.5) * 10
    // the cells 4..7 the filler's: the file's own colours there the game's black, the land's white
    std::vector<uint32_t> game(18, 0xFFFFFFFFu), land(18, 0xFFFFFFFFu);
    for (int j = 0; j <= 1; ++j)
        for (int i = 4; i <= 8; ++i) game[size_t(j * 9 + i)] = 0xFF000000u;
    s.setFile(game, land);
    const auto channel = [](uint32_t c) { return int(c & 0xFF); };
    CHECK(channel(s.diffuseAt(0.0f, -5.0f)) == 0);  // before anything is seen: as the file says the game has it
    for (int j = 0; j <= 1; ++j)
        for (int i = 0; i < 4; ++i) s.note(float(i - 4) * 10.0f, (float(j) - 0.5f) * 10.0f, 0xFFFFFFFFu, true);
    const uint32_t mean = s.meanColour(), seen = s.seen();
    std::vector<uint32_t> changed, dark;
    bool meanMoved = false;
    s.takeChanged(changed, meanMoved, dark);
    CHECK(dark.empty());
    CHECK(!s.taken(0.0f, -5.0f));
    for (int j = 0; j <= 1; ++j) s.noteFiller(0.0f, (float(j) - 0.5f) * 10.0f, 0xFF101010u, false);
    CHECK(s.taken(0.0f, -5.0f));  // known: not worked out again each picture
    CHECK(s.meanColour() == mean && s.seen() == seen);
    // no land past the edges: the last cell of the room from white down to the dark, as the game draws it
    CHECK(std::abs(channel(s.diffuseAt(-5.0f, 0.0f)) - 0x88) <= 2);
    CHECK(channel(s.diffuseAt(-10.0f, 0.0f)) == 0xFF && channel(s.diffuseAt(-0.01f, 0.0f)) <= 0x11);
    CHECK(channel(s.landColour(4)) == 0xFF);  // the land's by it, were it drawn
    s.takeChanged(changed, meanMoved, dark);
    CHECK(changed.empty() && !meanMoved);
    CHECK(dark == (std::vector<uint32_t>{4u, 13u}));  // our own cells round them made again
    // the land drawn past the edges: lit up to them, each corner of the two colours told once
    s.setLandShown(true);
    CHECK(channel(s.diffuseAt(-5.0f, 0.0f)) == 0xFF && channel(s.diffuseAt(20.0f, 0.0f)) == 0xFF);
    s.takeChanged(changed, meanMoved, dark);
    CHECK(changed.empty() && dark.size() == 10);
    s.setLandShown(true);
    s.noteFiller(0.0f, -5.0f, 0xFF181818u, true);  // the cell's own: another - nothing of it seen now
    s.takeChanged(changed, meanMoved, dark);
    CHECK(changed.empty() && dark.empty());
    // and gone again: the game's own, as last noted
    s.setLandShown(false);
    CHECK_EQ(channel(s.diffuseAt(-0.0f, -5.0f)), 0x18);
    s.takeChanged(changed, meanMoved, dark);
    CHECK(dark.size() == 10);
    s.noteFiller(0.0f, -5.0f, 0xFF202020u, false);  // another cell's corner there: the cell's own stays
    CHECK_EQ(channel(s.diffuseAt(-0.0f, -5.0f)), 0x18);
    // a corner the land teaches keeps the land's
    s.note(-10.0f, 5.0f, 0xFFC0C0C0u, true);
    s.noteFiller(-10.0f, 5.0f, 0xFF000000u, false);
    CHECK_EQ(channel(s.diffuseAt(-10.0f, 5.0f)), 0xC0);
    // another map: none of it left
    s.reset(8, 1, 10.0f);
    CHECK(!s.taken(0.0f, -5.0f));
    // no file told (its ground not whole): the mean where nothing is known, as before
    s.note(-40.0f, -5.0f, 0xFF202020u, true);
    CHECK_EQ(channel(s.diffuseAt(20.0f, 0.0f)), 0x20);
}

// 3.0.27-beta.62 (F151, mjolnir_03's west edge: a soft dark line along the grass - the game lights the ground's first
// corners with the black border's slope up to them in it): a corner a cell of the land owns whose two colours in the
// file differ - the land's is what is drawn while the land past the edges is, the game's own while it is not; the
// log's check by the game's
TEST(own_ground_a_corner_the_game_lights_by_the_fillers_slope) {
    own_ground::Shading s;
    s.reset(8, 1, 10.0f);  // corner (i, j) at x = (i - 4) * 10, z = (j - 0.5) * 10
    std::vector<uint32_t> game(18, 0xFFC0C0C0u), land(18, 0xFFC0C0C0u);
    game[2] = game[11] = 0xFF606060u;
    s.setFile(game, land);
    const auto at = [&s](int i) { return s.diffuseAt(float(i - 4) * 10.0f, -5.0f); };
    const auto note = [&s](int i, uint32_t c, bool own) { s.note(float(i - 4) * 10.0f, -5.0f, c, own); };
    s.setLandShown(true);
    std::vector<uint32_t> changed, dark;
    bool meanMoved = false;
    s.takeChanged(changed, meanMoved, dark);
    CHECK_EQ(at(2), 0xFFC0C0C0u);
    note(2, 0xFF202020u, false);  // another cell's at a step: not its light
    CHECK(!s.taken(-20.0f, -5.0f));
    note(2, 0xFF606060u, true), note(3, 0xFFC0C0C0u, true);
    CHECK(s.taken(-20.0f, -5.0f) && s.taken(-10.0f, -5.0f));
    CHECK_EQ(at(2), 0xFFC0C0C0u);  // no dark line where the land goes on past it
    s.takeChanged(changed, meanMoved, dark);
    CHECK(changed.empty() && dark.empty() && !meanMoved);
    CHECK(s.fileSeen() == 2 && s.fileAlike() == 2);
    s.setLandShown(false);  // as the game draws it
    CHECK_EQ(at(2), 0xFF606060u);
    note(2, 0xFF505050u, true);  // the game's own, not the file's
    CHECK_EQ(at(2), 0xFF505050u);
    s.setLandShown(true);
    CHECK_EQ(at(2), 0xFFC0C0C0u);
}

// 3.0.24-beta.78 (the owner: «есть какаято дымка - ее надо убрать», «вдали какието полосы»): the far land bent under
// the horizon - nothing before `from` (the game's own world), past it down by k times the square (down: +y in the
// file's places); k from the eye's height so the land's own horizon lies at `horizon` - the world's end past it
TEST(own_ground_the_far_land_bent_under_the_horizon) {
    const float eye[3] = {100.0f, -150.0f, -40.0f};  // 150 over the ground at y 0 (up is -y)
    const own_ground::Bend b = own_ground::bendFor(eye, 0.0f, 1500.0f, 4000.0f);
    CHECK(b.k > 0.0f);
    CHECK(own_ground::bendDrop(b, eye[0] + 1500.0f, eye[2]) == 0.0f);  // at `from`: none
    CHECK(own_ground::bendDrop(b, eye[0], eye[2] + 900.0f) == 0.0f);
    const float past = own_ground::bendDrop(b, eye[0] + 1600.0f, eye[2]);
    CHECK(std::fabs(past - b.k * 100.0f * 100.0f) < 1e-4f);
    float f[3] = {eye[0], 0.0f, eye[2] + 2500.0f};
    own_ground::bendPlace(b, f);
    CHECK(std::fabs(f[1] - b.k * 1000.0f * 1000.0f) < 1e-3f);  // down along +y
    // the eye's line to the land rises up to the horizon and falls past it: the land's own horizon there
    const auto rise = [&](float d) { return (-own_ground::bendDrop(b, eye[0] + d, eye[2]) - 150.0f) / d; };
    CHECK(rise(4000.0f) > rise(3800.0f));
    CHECK(rise(4000.0f) > rise(4200.0f));
    // the eye under the ground's level or on it: a least height (a bend all the same); no room past `from`: none
    CHECK(own_ground::bendFor(eye, -200.0f, 1500.0f, 4000.0f).k > 0.0f);
    CHECK(own_ground::bendFor(eye, 0.0f, 1500.0f, 1500.0f).k == 0.0f);
    const own_ground::Bend none;
    float g[3] = {5000.0f, 7.0f, 0.0f};
    own_ground::bendPlace(none, g);
    CHECK(g[1] == 7.0f);
}

// 3.0.24-beta.156 (R-GHNBP2, malangdo: «какая то проблема с дальностью прорисовки»): a map with no near ring (off
// the world sheet) reaches out in the 3D view as a ring of maps its size would - two of its sides (a side past its
// edge, from the farthest place in it), no further than its outskirts nor the far depth: its water and land whole, not
// cut at the sight's 1250 (the sea past its edge drawn at every depth, the sky seen in a band between); the world's
// bend on with it (its horizon at the sight's reach lies short of the sight: none)
TEST(own_ground_a_map_with_no_ring_reaches_out_as_a_ring) {
    CHECK(std::fabs(own_ground::loneReach(180, 190, 10.0f) - 3800.0f) < 1e-3f);  // malangdo
    CHECK(std::fabs(own_ground::loneReach(40, 30, 10.0f) - 800.0f) < 1e-3f);     // small: the sight's over it
    CHECK(own_ground::loneReach(400, 400, 10.0f) == own_ground::kMostDepth);
    CHECK(own_ground::loneReach(0, 190, 10.0f) == 0.0f);
    const float eye[3] = {0.0f, -150.0f, 0.0f}, sight = 1200.0f, horizonShare = 0.9f;  // impl.hpp kBendHorizon
    const float base = own_ground::mostDepthOf(true, sight);
    CHECK(own_ground::bendFor(eye, 0.0f, sight, horizonShare * base).k == 0.0f);
    const float reach = std::max(base, own_ground::loneReach(180, 190, 10.0f));
    CHECK(own_ground::bendFor(eye, 0.0f, sight, horizonShare * reach).k > 0.0f);
}

// 3.0.27-beta.99: the sea's tiles of a map drawn without its neighbours stay by the bent sea at every sight
TEST(own_ground_the_bend_of_a_map_alone_is_gentle) {
    const float eye[3] = {0.0f, -300.0f, 0.0f};
    for (const int side : {60, 134, 200, 312, 400})
        for (const float sight : {800.0f, 1200.0f, 1500.0f}) {
            const float reach = own_ground::aloneReach(side, side / 2, 10.0f);
            CHECK(reach >= float(side) * 5.0f);
            const float most = reach + float(side) * 5.0f;  // Renderer::ownMostDepth
            const own_ground::Bend b = own_ground::bendFor(eye, 0.0f, sight, 0.9f * most);
            CHECK(b.k > 0.0f);
            const float half = float(outskirts::kSeaTile) * 10.0f * 0.5f;
            CHECK(b.k * half * half < 5.0f);  // a tile's middle under the sea by its corners
        }
    CHECK(own_ground::aloneReach(0, 10, 10.0f) == 0.0f);
}

// 3.0.24-beta.78: a chunk's box (the file's places) grown down by the most its land drops with the bend - the box's
// test of what is in view keeps a chunk the bend brings into the picture
TEST(own_ground_a_box_grown_by_the_bend) {
    const float eye[3] = {0.0f, -100.0f, 0.0f};
    const own_ground::Bend b = own_ground::bendFor(eye, 0.0f, 1000.0f, 3000.0f);
    float lo[3] = {1900.0f, -50.0f, 0.0f}, hi[3] = {2100.0f, 20.0f, 100.0f};
    own_ground::bendBox(b, lo, hi);
    const float most = own_ground::bendDrop(b, 2100.0f, 100.0f);  // its corner farthest from the eye
    CHECK(std::fabs(hi[1] - (20.0f + most)) < 1e-3f);
    CHECK(lo[1] == -50.0f && lo[0] == 1900.0f && hi[0] == 2100.0f);
    float nlo[3] = {-10.0f, -5.0f, -10.0f}, nhi[3] = {10.0f, 5.0f, 10.0f};  // before `from`: as it was
    own_ground::bendBox(b, nlo, nhi);
    CHECK(nhi[1] == 5.0f);
}

// 3.0.24-beta.82 (the desktop check 29.11, izlude from high up: the far landmarks' strip floated over a band of sky -
// the bent land's horizon lies under the eye's level, the strip at it): how far under the eye's level the bent land's
// own horizon lies (the rise of the eye's line to it, as the sky's -dir.y: its sine), 0 with no bend
TEST(own_ground_the_bent_lands_horizon_under_the_eye) {
    const float eye[3] = {0.0f, -100.0f, 0.0f};  // 100 over the ground at y 0
    const own_ground::Bend flat = own_ground::bendFor(eye, 0.0f, 0.0f, 4000.0f);
    CHECK(std::fabs(own_ground::bendDip(flat) - 0.05f / std::sqrt(1.0f + 0.05f * 0.05f)) < 1e-5f);  // 2h/H
    const float high[3] = {0.0f, -300.0f, 0.0f};
    const own_ground::Bend b = own_ground::bendFor(high, 0.0f, 1200.0f, 4000.0f);
    const float x = (300.0f + own_ground::bendDrop(b, 4000.0f, 0.0f)) / 4000.0f;  // the line to the horizon's land
    CHECK(std::fabs(own_ground::bendDip(b) - x / std::sqrt(1.0f + x * x)) < 1e-5f);
    CHECK(own_ground::bendDip(own_ground::Bend{}) == 0.0f);
}

// 3.0.27-beta.52 (TestHD 22.12, alb2trea and Turtle Island by night: the sea by the horizon bluer than the sea before
// it): whether the eye's way meets the sea drawn past the land - its bed's horizon lies under its own, the sea between
// the two has nothing drawn under it and the night took it for the sky
TEST(own_ground_a_way_meets_the_sea_past_the_land) {
    const float eye[3] = {300.0f, -254.0f, -200.0f}, half[2] = {4000.0f, 4200.0f};
    const own_ground::Bend none;
    hlsl::Shader s;  // night_ps's own
    const auto meetsSea = [&](const own_ground::Bend& b, const float from[3], float level, const float way[3]) {
        s.r9 = from[0], s.r10 = from[1], s.r11 = from[2];
        return s.meetsSea({way[0], way[1], way[2]}, level, {half[0], half[1]}, b.from, b.k);
    };
    // no bend: the ways that come down to it within its frame
    const float down[3] = {1.0f, 0.1f, 0.0f}, shallow[3] = {1.0f, 0.05f, 0.0f};  // at 2540, at 5080
    CHECK(meetsSea(none, eye, 0.0f, down));
    CHECK(!meetsSea(none, eye, 0.0f, shallow));  // its frame ends at 3700 that way
    const float back[3] = {-1.0f, 0.062f, 0.0f};                   // at 4097, the frame's end at 4300 there
    CHECK(meetsSea(none, eye, 0.0f, back));
    const float up[3] = {1.0f, -0.1f, 0.0f}, straight[3] = {0.0f, 1.0f, 0.0f};
    CHECK(!meetsSea(none, eye, 0.0f, up));
    CHECK(meetsSea(none, eye, 0.0f, straight));
    CHECK(!meetsSea(none, eye, -300.0f, down));  // from under the water none
    const float off[3] = {9000.0f, -254.0f, 0.0f};
    CHECK(!meetsSea(none, off, 0.0f, down));  // from past the frame, looking away
    // bent under the horizon: the ways under the sea's own horizon, whatever the frame's end
    const own_ground::Bend b = own_ground::bendFor(eye, 0.0f, 1200.0f, 2835.0f);
    const float t = std::tan(std::asin(own_ground::bendDip(b)));  // down by it a unit along
    const float under[3] = {0.6f, t * 1.004f, 0.8f}, over[3] = {0.6f, t * 0.996f, 0.8f};
    CHECK(meetsSea(b, eye, 0.0f, under));
    CHECK(!meetsSea(b, eye, 0.0f, over));
    // a sea lower than the land has its own horizon lower: at sqrt(from^2 + 314 / k), 3098 off
    CHECK(!meetsSea(b, eye, 60.0f, under));
    const float still[3] = {0.6f, t * 1.157f, 0.8f}, lower[3] = {0.6f, t * 1.164f, 0.8f};
    CHECK(!meetsSea(b, eye, 60.0f, still));
    CHECK(meetsSea(b, eye, 60.0f, lower));
}

// 3.0.27-beta.58 (F119: the sea past the edges goes over to the waters it meets - yuno_fild07's 220 over our lake, 14
// of 161 maps' as level as ours to its end): its level at the end of its frame by the way one looks, for the night
// and the mist over it past its bed; by our own water's one level a band of it by the horizon was taken for the sky
TEST(own_ground_the_seas_level_at_its_end_by_the_way) {
    // a sheet 8000 by 8400 in tiles of 400, its level 20 at its east end and 130 at its west one
    const auto levelAt = [](float x) { return 75.0f - 55.0f * x / 4000.0f; };
    std::vector<float> frame;
    for (int j = 0; j < 21; ++j)
        for (int i = 0; i < 20; ++i) {
            const float x0 = -4000.0f + 400.0f * float(i), z0 = -4200.0f + 400.0f * float(j);
            const float c[6][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 0}, {1, 1}, {0, 1}};
            for (const auto& k : c) {
                const float x = x0 + 400.0f * k[0], z = z0 + 400.0f * k[1];
                frame.insert(frame.end(), {x, levelAt(x), z});
            }
        }
    const own_ground::SeaRim rim = own_ground::seaRimOf(frame);
    CHECK(rim.half[0] == 4000.0f && rim.half[1] == 4200.0f);
    const auto near = [](float a, float b) { return std::fabs(a - b) < 0.5f; };
    const float eye[3] = {0.0f, -60.0f, 0.0f}, aside[3] = {2000.0f, -60.0f, 1000.0f};
    const float east[3] = {1.0f, 0.02f, 0.0f}, west[3] = {-2.0f, 0.02f, 0.0f}, north[3] = {0.0f, 0.0f, 1.0f};
    CHECK(near(own_ground::seaAhead(rim, eye, east, 0.0f), 20.0f));
    CHECK(near(own_ground::seaAhead(rim, eye, west, 0.0f), 130.0f));
    CHECK(near(own_ground::seaAhead(rim, eye, north, 0.0f), 75.0f));
    CHECK(near(own_ground::seaAhead(rim, aside, north, 0.0f), levelAt(2000.0f)));  // where it leaves the frame
    const float corner[3] = {-0.5f, 0.0f, -0.8f};  // by z first: at -2000, -4200 less the eye's
    CHECK(near(own_ground::seaAhead(rim, aside, corner, 0.0f), levelAt(2000.0f - 5200.0f * 0.5f / 0.8f)));
    // none known: ours. No way along the ground (straight down): ours too
    const float down[3] = {0.0f, 1.0f, 0.0f};
    CHECK(own_ground::seaAhead(own_ground::SeaRim{}, eye, east, 17.0f) == 17.0f);
    CHECK(own_ground::seaAhead(rim, eye, down, 17.0f) == 17.0f);
    // across a picture: at its left side, its middle, its right one - by the ways to the horizon there, whatever the
    // camera's pitch (60 across; looking north 30 down: right is east)
    const float s30 = 0.5f, c30 = std::sqrt(3.0f) / 2.0f, wide = 0.57735f;
    const float toWorld[12] = {1, 0, 0, 0, c30, -s30, 0, s30, c30, 0, -60, 0};
    float across[3];
    own_ground::seaAcross(rim, toWorld, -wide, wide, 0.0f, across);
    const float x = 4200.0f * wide * c30;  // the ways to the horizon's row lie flatter than the picture's middle
    CHECK(near(across[0], levelAt(-x)) && near(across[1], 75.0f) && near(across[2], levelAt(x)));
    hlsl::Shader s;  // the shaders' by the columns of a picture (seaLevelAt): its middle's, how much its sides differ
    s.uiPixels = {1920.0f, 1080.0f, 0.0f, 0.0f};
    const hlsl::float3 told{across[1], across[0] - across[1], across[2] - across[1]};
    for (int k = 0; k < 3; ++k) CHECK(near(s.seaLevelAt(960.0f * float(k), told), across[k]));
    CHECK(near(s.seaLevelAt(480.0f, told), 0.5f * (across[0] + across[1])));
}

// 3.0.24-beta.86 (R-B5URTU's left: payon's own border a mossy ridge over its river - the game's filler at -30, our
// lid over it): a face of the game's ground over our edge band (its box, the file's places) - a top whose middle lies
// in a band cell, an upright wall with a band cell on either side of it; the others kept
TEST(own_ground_a_face_over_the_edge_band) {
    const int w = 4, h = 3;
    const float zoom = 10.0f;  // the map from x -20 to 20, z -15 to 15
    std::vector<uint8_t> band(size_t(w * h), 0);
    band[size_t(0 * w + 0)] = 1;  // the cell (0, 0): x -20 .. -10, z -15 .. -5
    const float topLo[2] = {-20.0f, -15.0f}, topHi[2] = {-10.0f, -5.0f};
    CHECK(own_ground::bandFace(band, w, h, zoom, topLo, topHi));
    const float otherLo[2] = {-10.0f, -15.0f}, otherHi[2] = {0.0f, -5.0f};
    CHECK(!own_ground::bandFace(band, w, h, zoom, otherLo, otherHi));
    // an upright wall at x -10 (between cells 0 and 1 of row 0): the band on its west side
    const float wallLo[2] = {-10.2f, -15.0f}, wallHi[2] = {-9.8f, -5.0f};
    CHECK(own_ground::bandFace(band, w, h, zoom, wallLo, wallHi));
    // one at x 0 (between cells 1 and 2): no band either side
    const float farLo[2] = {-0.2f, -15.0f}, farHi[2] = {0.2f, -5.0f};
    CHECK(!own_ground::bandFace(band, w, h, zoom, farLo, farHi));
    // one along x at z -5 (between rows 0 and 1 under cell 0): the band on its south side
    const float alongLo[2] = {-20.0f, -5.2f}, alongHi[2] = {-10.0f, -4.8f};
    CHECK(own_ground::bandFace(band, w, h, zoom, alongLo, alongHi));
    CHECK(!own_ground::bandFace({}, w, h, zoom, topLo, topHi));  // no band known
}

// 3.0.25-beta.31 (hugel's rim, .30's dark line left in the water: the water's mirror took the game's faces over the
// band the picture leaves out): a draw's corners in the faces left out (their first corners' places in the record,
// ascending, four corners each) - 1 each, the others 0
TEST(own_ground_corners_of_faces_left_out) {
    const size_t stride = 40;                                // a corner's bytes
    const std::vector<uint32_t> faces = {400, 1200, 1360};  // the faces from the record's corners 10, 30 and 34
    std::vector<uint8_t> out;
    // a draw of corners 8 .. 39 (from byte 320): the faces' corners 10-13, 30-33, 34-37 in it - 2-5, 22-25, 26-29
    CHECK_EQ(own_ground::cornersLeftOut(faces, 320, 32, stride, out), size_t(12));
    CHECK(out.size() == 32);
    CHECK(!out[0] && !out[1] && out[2] && out[5] && !out[6] && !out[21] && out[22] && out[29] && !out[30]);
    // a draw before them all and one after them: none
    CHECK_EQ(own_ground::cornersLeftOut(faces, 0, 8, stride, out), size_t(0));
    CHECK(out.size() == 8 && std::count(out.begin(), out.end(), uint8_t(1)) == 0);
    CHECK_EQ(own_ground::cornersLeftOut(faces, 1600, 8, stride, out), size_t(0));
    // a face begun before the draw (corners 10-13, the draw from 12): its corners in it alone
    CHECK_EQ(own_ground::cornersLeftOut(faces, 480, 4, stride, out), size_t(2));
    CHECK(out[0] && out[1] && !out[2] && !out[3]);
    CHECK_EQ(own_ground::cornersLeftOut({}, 320, 32, stride, out), size_t(0));  // none left out
    CHECK(out.size() == 32);
}

// 3.0.24-beta.100: a vertex at a whole corner of the map's grid, on its outline or inside (the water over our healed
// lids waves as the game's own)
TEST(own_ground_a_corner_of_our_grid) {
    int gx = -1, gy = -1;
    const float inside[3] = {0.0f, 5.0f, -10.0f};  // a 4 x 4 map of zoom 10
    CHECK(own_ground::gridCorner(inside, 10.0f, 4, 4, gx, gy) && gx == 2 && gy == 1);
    const float onEast[3] = {20.0f, 5.0f, 0.0f};
    CHECK(own_ground::gridCorner(onEast, 10.0f, 4, 4, gx, gy) && gx == 4 && gy == 2);
    const float past[3] = {30.0f, 5.0f, 0.0f};
    CHECK(!own_ground::gridCorner(past, 10.0f, 4, 4, gx, gy));
    const float between[3] = {4.0f, 5.0f, 0.0f};
    CHECK(!own_ground::gridCorner(between, 10.0f, 4, 4, gx, gy));
}

// 3.0.27-beta.33 (TestHD 18.12 over Geffen in the winter: the land past the 3D view's sight green, its snow ending in a
// ring round the eye): the view depth of a depth of the picture, past the game's far plane too - depthOf's squeeze
// undone (the shaders' bedDepth: ground_life_ps's snow on what faces up past the sight); the game's own formula gives
// some farZ for all of it there - one wall facing the eye
TEST(own_ground_the_view_depth_back_from_a_squeezed_depth) {
    const camera::Projection p = camera::projectionFor(1920, 1080);
    hlsl::Shader s;
    s.nearZ = p.nearZ, s.farZ = p.farZ;
    for (float zd : {20.0f, 300.0f, 1000.0f, p.farZ - own_ground::kSqueeze - 1.0f}) {
        const float back = s.bedDepth(own_ground::depthOf(p, zd));
        CHECK(std::fabs(back - zd) < zd * 1e-3f);  // the game's own: as its projection
    }
    for (float zd : {p.farZ + 200.0f, 2000.0f, 3000.0f, 4000.0f}) {
        const float back = s.bedDepth(own_ground::depthOf(p, zd));
        CHECK(std::fabs(back - zd) < zd * 0.01f);  // past it: within the squeeze's precision
        const float d = own_ground::depthOf(p, zd);
        CHECK(s.viewDepth(d) < p.farZ * 1.01f);  // what viewAt read there: at the far plane whatever how far
    }
    // two places 50 apart at 3000 still 50 apart back (what faces up told by its neighbours)
    const float a = s.bedDepth(own_ground::depthOf(p, 3000.0f));
    const float b = s.bedDepth(own_ground::depthOf(p, 3050.0f));
    CHECK(std::fabs((b - a) - 50.0f) < 5.0f);
}

// 3.0.27-beta.34 (TestHD 18.12 over Izlude in the winter on .33: the far land green past some way off, white with
// [view3d] world_bend 0): the snow's water line measured on the far land as it lies - the bend's drop taken back
// (ground_life_ps: Constants.targetSize the bend's from and its k); as bent, land well over the sea lies under its line
TEST(own_ground_the_snow_measures_the_far_land_as_it_lies_not_as_bent) {
    const float eye[3] = {0.0f, -600.0f, 0.0f};  // 600 over the land at 0 (up is -y)
    const own_ground::Bend b = own_ground::bendFor(eye, 0.0f, 1200.0f, 4500.0f);
    CHECK(b.k > 0.0f);
    hlsl::Shader s;
    s.targetSize = {b.from, b.k};
    const float line = water::snowWaterLine(true, 30.0f);  // the sea 30 under the land
    for (float d : {1000.0f, 2000.0f, 3000.0f, 4000.0f}) {
        const float drawn = own_ground::bendDrop(b, d, 0.0f);  // the land d off, bent down
        const float back = s.unbentY({d * 0.6f, drawn, d * -0.8f});
        CHECK(std::fabs(back) < 1e-3f);
        CHECK(s.snowOver(back, line) == 1.0f);  // the snow on it however far
    }
    CHECK(s.snowOver(own_ground::bendDrop(b, 4000.0f, 0.0f), line) == 0.0f);  // what the snow saw
    // the axes' y turned (the file's down the world's up): the drop the other way, taken back the same
    s.targetSize.y = -b.k;
    CHECK(std::fabs(s.unbentY({3000.0f, -own_ground::bendDrop(b, 3000.0f, 0.0f), 0.0f})) < 1e-3f);
    // nothing taken back within the bend's from, nor with no bend
    CHECK(s.unbentY({900.0f, 5.0f, 0.0f}) == 5.0f);
    s.targetSize = {0.0f, 0.0f};
    CHECK(s.unbentY({4000.0f, 5.0f, 0.0f}) == 5.0f);
}
