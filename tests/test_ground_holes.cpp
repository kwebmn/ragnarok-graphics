// Small level holes inside a map's ground closed (core/ground_holes.hpp, 3.0.27-beta.66, F160).
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <vector>

#include "core/ground_holes.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

constexpr int kWide = 30, kHigh = 24;
constexpr uint32_t kColour = 0xFF405060u;
enum { kLawn = 0, kFiller };
using Height = std::function<float(int cx, int cy)>;    // a corner's, up is -y
using Shade = std::function<float(float x, float y)>;  // the light at a place, in cells

float level(int, int) { return -50.0f; }
float even(float, float) { return 200.0f; }
size_t at(int x, int y) { return size_t(y * kWide + x); }

// a lawn of four by four cells a picture, each cell a surface and a lightmap of its own
gnd::Ground lawnOf(const Height& height = level, const Shade& shade = even) {
    gnd::Ground g;
    g.width = kWide, g.height = kHigh, g.zoom = 10.0f;
    g.textures = {"lawn.bmp", "BACKSIDE.BMP"};
    for (int y = 0; y < kHigh; ++y)
        for (int x = 0; x < kWide; ++x) {
            gnd::Surface s;
            gnd::Cell c;
            gnd::Lightmap l;
            for (int k = 0; k < 4; ++k) {
                s.u[k] = float((x & 3) + (k & 1)) / 4.0f, s.v[k] = float((y & 3) + (k >> 1)) / 4.0f;
                c.h[k] = height(x + (k & 1), y + (k >> 1));
            }
            for (int t = 0; t < 64; ++t) {
                l.brightness[t] = uint8_t(shade(float(x) + (float(t % 8) - 0.5f) / 6.0f,
                                                float(y) + (float(t / 8) - 0.5f) / 6.0f) + 0.5f);
                l.rgb[t * 3] = 40, l.rgb[t * 3 + 1] = 30, l.rgb[t * 3 + 2] = 20;
            }
            s.texture = kLawn, s.lightmap = uint32_t(at(x, y)), s.color = kColour;
            c.top = int32_t(at(x, y)), c.front = c.right = -1;
            g.surfaces.push_back(s), g.cells.push_back(c), g.lightmaps.push_back(l);
        }
    return g;
}

using Range = std::array<int, 4>;  // x0, y0 up to, not with, x1, y1
bool within(const Range& r, int x, int y) { return x >= r[0] && y >= r[1] && x < r[2] && y < r[3]; }
gnd::Ground open(gnd::Ground g, const std::vector<Range>& ranges) {
    for (const Range& r : ranges)
        for (int y = r[1]; y < r[3]; ++y)
            for (int x = r[0]; x < r[2]; ++x) {
                gnd::Cell& c = g.cells[at(x, y)];
                c.top = -1;
                for (float& v : c.h) v = 900.0f;  // whatever stands in the file there
            }
    return g;
}
const gnd::Surface& topOf(const gnd::Ground& g, int x, int y) {
    static const gnd::Surface none;
    const int32_t top = g.cells[at(x, y)].top;
    return top < 0 ? none : g.surfaces[size_t(top)];
}
// the light's texel of a cell, its outer ones the next cell's as they are drawn; -1 with no ground
int lightAt(const gnd::Ground& g, int x, int y, int tx, int ty) {
    return g.cells[at(x, y)].top < 0 ? -1 : g.lightmaps[topOf(g, x, y).lightmap].brightness[ty * 8 + tx];
}
int drawnAt(const gnd::Ground& g, int x, int y, int tx, int ty) {
    x += tx == 7 ? 1 : tx == 0 ? -1 : 0, y += ty == 7 ? 1 : ty == 0 ? -1 : 0;
    return lightAt(g, x, y, tx == 7 ? 1 : tx == 0 ? 6 : tx, ty == 7 ? 1 : ty == 0 ? 6 : ty);
}

}  // namespace

TEST(ground_holes_under_a_tower_are_closed) {
    const std::vector<Range> holes{{11, 8, 16, 14}, {20, 3, 21, 4}, {21, 12, 29, 20}};  // 30 cells, one, 64
    const gnd::Ground whole = lawnOf();
    gnd::Ground g = open(whole, holes);
    std::vector<groundcolours::GameCell> was{{7, 5}};
    CHECK_EQ(groundholes::mend(g, &was), size_t(30 + 1 + groundholes::kMost));
    size_t told = 1;
    CHECK(was[0].cell == 7 && was[0].color == 5);  // those before them stay
    for (int y = 0; y < kHigh; ++y)
        for (int x = 0; x < kWide; ++x) {
            const gnd::Cell& c = g.cells[at(x, y)];
            CHECK(c.top >= 0 && c.front < 0 && c.right < 0);
            for (const float v : c.h) CHECK_EQ(v, -50.0f);
            const gnd::Surface &s = topOf(g, x, y), &its = topOf(whole, x, y);
            CHECK(s.texture == kLawn && std::equal(s.u, s.u + 4, its.u) && std::equal(s.v, s.v + 4, its.v));
            CHECK_EQ(s.color, kColour);
            if (std::none_of(holes.begin(), holes.end(), [&](const Range& r) { return within(r, x, y); })) continue;
            ++told;
            CHECK(std::any_of(was.begin(), was.end(), [&](const groundcolours::GameCell& w) {
                return w.cell == at(x, y) && w.color == 0xFF000000u;
            }));
        }
    CHECK_EQ(was.size(), told);
    CHECK_EQ(groundholes::mend(g), size_t(0));
    g = open(whole, {{12, 8, 15, 11}});  // walls beside the cells round it, none of them a side of it
    g.cells[at(15, 9)].right = g.cells[at(13, 11)].front = g.cells[at(11, 9)].front = g.cells[at(13, 7)].right = 0;
    CHECK_EQ(groundholes::mend(g), size_t(9));
    g = whole;  // the filler in that part of each four by four cells but by the hole: none of it there
    for (int y = 0; y < kHigh; y += 4)
        for (int x = 3; x < kWide; x += 4)
            if (x != 11 || y != 8) g.surfaces[at(x, y)].texture = kFiller;
    g = open(g, {{11, 8, 12, 9}});
    CHECK_EQ(groundholes::mend(g), size_t(1));
    CHECK_EQ(int(topOf(g, 11, 8).texture), int(kLawn));
}

TEST(ground_holes_left_open) {
    const auto left = [](gnd::Ground g) {
        const gnd::Ground before = g;
        CHECK_EQ(groundholes::mend(g), size_t(0));
        CHECK(g.surfaces.size() == before.surfaces.size() && g.lightmaps.size() == before.lightmaps.size());
        for (size_t i = 0; i < g.cells.size(); ++i) CHECK_EQ(g.cells[i].top, before.cells[i].top);
    };
    left(open(lawnOf(), {{12, 20, 15, kHigh}, {kWide - 1, 5, kWide, 7}}));  // by the map's edge
    left(open(lawnOf(), {{10, 5, 23, 10}}));                                // 65: an abyss
    for (int side = 0; side < 4; ++side) {                                  // a pit, one of its walls drawn
        gnd::Ground g = open(lawnOf(), {{12, 8, 15, 11}});
        static const int kWall[4][2] = {{14, 9}, {11, 9}, {13, 10}, {13, 7}};
        gnd::Cell& c = g.cells[at(kWall[side][0], kWall[side][1])];
        (side < 2 ? c.right : c.front) = 0;
        left(g);
    }
    gnd::Ground g = open(lawnOf(), {{12, 8, 15, 11}});  // by the makers' filler; by their black
    g.surfaces[at(15, 9)].texture = kFiller;
    left(g);
    g = open(lawnOf(), {{12, 8, 15, 11}});
    g.surfaces[at(15, 9)].color = 0xFF000000u;
    left(g);
    left(open(lawnOf(), {{3, 3, 4, 4}, {8, 5, 22, 19}}));  // islands in the sky
}

TEST(ground_holes_on_a_slope) {
    const auto slope = [](int cx, int cy) { return -50.0f - 1.5f * float(cx) + 0.25f * float(cy); };
    gnd::Ground g = open(lawnOf(slope), {{12, 8, 17, 11}});  // 5 by 3: a ledge over it
    CHECK_EQ(groundholes::mend(g), size_t(0));
    g = open(lawnOf(slope), {{12, 8, 16, 12}});  // 4 by 4: 7 from one end to the other
    CHECK_EQ(groundholes::mend(g), size_t(16));
    for (int y = 8; y < 12; ++y)
        for (int x = 12; x < 16; ++x)
            for (int k = 0; k < 4; ++k)
                CHECK(std::fabs(g.cells[at(x, y)].h[k] - slope(x + (k & 1), y + (k >> 1))) < 0.01f);
}

TEST(ground_holes_in_the_light_round_them) {
    const Range hole{11, 8, 17, 14};
    // a light that rises evenly goes on so
    const auto rises = [](float x, float) { return 20.0f + 7.0f * x; };
    gnd::Ground g = open(lawnOf(level, rises), {hole});
    CHECK_EQ(groundholes::mend(g), size_t(36));
    for (int y = hole[1]; y < hole[3]; ++y)
        for (int x = hole[0]; x < hole[2]; ++x)
            for (int t = 0; t < 64; ++t) {
                const float want = rises(float(x) + (float(t % 8) - 0.5f) / 6.0f, 0.0f);
                CHECK(std::fabs(float(lightAt(g, x, y, t % 8, t / 8)) - want) <= 1.0f);
                const uint8_t* rgb = g.lightmaps[topOf(g, x, y).lightmap].rgb + t * 3;
                CHECK(rgb[0] == 40 && rgb[1] == 30 && rgb[2] == 20);
            }
    // a shadow's edge through the cells beside it, dark to the west: once, not in each cell again, and soft
    const auto shadow = [](float x, float) { return x < 13.5f ? 80.0f : 200.0f; };
    g = open(lawnOf(level, shadow), {hole});
    CHECK_EQ(groundholes::mend(g), size_t(36));
    int most = 0, last = 0;
    for (int x = hole[0]; x < hole[2]; ++x)
        for (int tx = 1; tx < 7; ++tx) {
            const int now = lightAt(g, x, 11, tx, 1);
            CHECK(now >= last);
            if (last) most = std::max(most, now - last);
            last = now;
        }
    CHECK(most > 0 && most < 12);
    // every texel past a cell's own is the very one of the next, in the holes and round them
    for (int y = hole[1] - 1; y <= hole[3]; ++y)
        for (int x = hole[0] - 1; x <= hole[2]; ++x)
            for (int t = 0; t < 64; ++t)
                if (t % 8 == 0 || t % 8 == 7 || t / 8 == 0 || t / 8 == 7)
                    CHECK_EQ(lightAt(g, x, y, t % 8, t / 8), drawnAt(g, x, y, t % 8, t / 8));
    // a thin one, half a cell wide, into the hole from the south through the middle of a cell: it fades there
    g = open(lawnOf(level, [](float x, float) { return x > 13.25f && x < 13.75f ? 80.0f : 200.0f; }), {hole});
    CHECK_EQ(groundholes::mend(g), size_t(36));
    for (int tx = 1; tx < 7; ++tx)
        CHECK(std::abs(lightAt(g, 13, hole[1], tx, 1) - lightAt(g, 13, hole[1] - 1, tx, 6)) < 72);
    CHECK(lightAt(g, 13, hole[1] + 1, 3, 3) > 180);
}

TEST(ground_holes_leave_the_rest) {
    // one surface and one lightmap for the whole map, black outside its drawn texels; a surface with no lightmap
    gnd::Ground g = lawnOf();
    for (gnd::Cell& c : g.cells) c.top = 0;
    for (int t = 0; t < 64; ++t)
        if (t % 8 == 0 || t % 8 == 7 || t / 8 == 0 || t / 8 == 7) g.lightmaps[0].brightness[t] = 0;
    g = open(g, {{11, 8, 14, 10}});
    const gnd::Ground before = g;
    CHECK_EQ(groundholes::mend(g), size_t(6));
    CHECK(std::equal(std::begin(g.lightmaps[0].brightness), std::end(g.lightmaps[0].brightness),
                     before.lightmaps[0].brightness));
    for (int y = 0; y < kHigh; ++y)
        for (int x = 0; x < kWide; ++x) {
            const bool rim = within({10, 7, 15, 11}, x, y);
            CHECK_EQ(g.cells[at(x, y)].top == 0, !rim);
            if (rim) CHECK_EQ(lightAt(g, x, y, 3, 3), 200);
        }
    CHECK_EQ(lightAt(g, 10, 8, 7, 3), 200);  // the black by the hole gone, that on the other side the file's
    CHECK_EQ(lightAt(g, 10, 8, 0, 3), 0);
    CHECK_EQ(lightAt(g, 10, 7, 7, 7), 200);  // by its corner alone
    CHECK_EQ(lightAt(g, 10, 7, 7, 3), 0);
    g = open(lawnOf(), {{11, 8, 14, 10}});
    g.surfaces[at(10, 8)].lightmap = 90000;
    CHECK_EQ(groundholes::mend(g), size_t(6));
    CHECK_EQ(lightAt(g, 10, 8, 3, 3), 255);  // lit in whole
}

TEST(ground_holes_dark_in_the_games_look_alone) {
    // the game colours a corner by the cell it is the first one of, black with no ground there: our own ground keeps
    // that from above; the land's look, in the 3D view, has no dark at the foot of a house
    const gnd::Ground file = open(lawnOf(), {{11, 8, 16, 14}});
    gnd::Ground mended = file;
    std::vector<groundcolours::GameCell> was;
    CHECK_EQ(groundholes::mend(mended, &was), size_t(30));
    const terrain::Sun sun;
    const groundcolours::Corners before = groundcolours::cornersOf(file, sun, {}, std::nanf(""));
    groundcolours::Corners now = groundcolours::cornersOf(mended, sun, {}, std::nanf(""));
    CHECK(now.game != before.game);
    groundcolours::gameCells(now, mended, sun, was);
    CHECK(now.game == before.game);
    const size_t row = size_t(kWide + 1), rim = 8 * row + 11;
    CHECK_EQ(now.game[rim], 0xFF000000u);
    CHECK_EQ(now.land[rim], now.land[2 * row + 2]);
}
