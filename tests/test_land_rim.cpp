// The ground's own pictures going on over the land past the map's edge (core/land_rim.hpp, 3.0.27-beta.53 F107).
#include <algorithm>
#include <cmath>
#include <functional>

#include "core/land_rim.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

// a ground 40 x 40 cells, each corner's place in its picture the corner's place in the world; its picture by `picture`
landrim::Shown groundOf(const std::function<int(int x, int y)>& picture) {
    return [picture](int x, int y, landrim::Cell& out) {
        if (x < 0 || y < 0 || x >= 40 || y >= 40) return false;
        out.texture = picture(x, y);
        for (int k = 0; k < 4; ++k) out.u[k] = float(x + (k & 1)), out.v[k] = float(y + (k >> 1));
        return out.texture >= 0;
    };
}
bool off(int x, int y) { return x < 0 || y < 0 || x >= 40 || y >= 40; }
float overEdge(float at) { return at < 0.0f ? -at : at > 40.0f ? 80.0f - at : at; }

}  // namespace

// each of its cells the ground's over the edge, mirrored: at the edge the very place of the picture the ground ends in
TEST(land_rim_mirrors_the_grounds_cells) {
    const landrim::Shown ground = groundOf([](int x, int y) { return x + 100 * y; });
    for (const auto& [ox, oy] : {std::pair{-32, 8}, {40, 8}, {8, -32}, {8, 40}, {-32, -32}, {40, 40}}) {
        const landrim::Rim rim(ground, off, ox, oy, 32);
        CHECK(!rim.quads.empty());
        for (const landrim::Rim::Quad& q : rim.quads) {
            CHECK(off(q.x, q.y) && q.x >= ox && q.y >= oy && q.x < ox + 32 && q.y < oy + 32);
            const float mx = overEdge(float(q.x) + 0.5f), my = overEdge(float(q.y) + 0.5f);
            CHECK_EQ(q.cell.texture, int(mx) + 100 * int(my));
            for (int k = 0; k < 4; ++k) {
                CHECK_EQ(q.cell.u[k], overEdge(float(q.x + (k & 1))));
                CHECK_EQ(q.cell.v[k], overEdge(float(q.y + (k >> 1))));
            }
        }
    }
    CHECK(landrim::Rim(ground, off, -96, 8, 32).quads.empty());  // none far off
    CHECK(landrim::Rim(ground, [](int, int) { return false; }, -32, 8, 32).quads.empty());  // no land there
}

// whole at the edge, dying out softly, none past its reach; how far it goes wandering along the edge
TEST(land_rim_dies_out_softly) {
    const landrim::Rim rim(groundOf([](int, int) { return 3; }), off, -32, 4, 32);
    float least = 1.0f, most = 0.0f;
    for (int y = 4; y <= 36; ++y) {
        CHECK_EQ(rim.shows(0, y), 1.0f);
        for (int x = 0; x > -32; --x) {
            const float a = rim.shows(x, y), b = rim.shows(x - 1, y);
            CHECK(b <= a && a - b < 0.45f && a >= 0.0f);
            if (x <= -landrim::kReach) CHECK_EQ(a, 0.0f);
        }
        CHECK(rim.shows(-1, y) > 0.7f && rim.shows(-3, y) > 0.05f);
        least = std::min(least, rim.shows(-4, y)), most = std::max(most, rim.shows(-4, y));
        if (y > 4) CHECK(std::fabs(rim.shows(-4, y) - rim.shows(-4, y - 1)) < 0.35f);
    }
    CHECK(most - least > 0.2f);
    for (const landrim::Rim::Quad& q : rim.quads) {  // none drawn where none of it shows
        const float all = rim.shows(q.x, q.y) + rim.shows(q.x + 1, q.y) + rim.shows(q.x, q.y + 1) +
                          rim.shows(q.x + 1, q.y + 1);
        CHECK(all > 0.0f);
    }
}

// the same whichever square of the land asks
TEST(land_rim_the_same_from_every_square) {
    const landrim::Shown ground = groundOf([](int x, int y) { return (x / 3 + y / 2) % 5; });
    const landrim::Rim whole(ground, off, -32, -32, 32);
    const landrim::Rim part(ground, off, -16, -16, 16);
    for (int y = -16; y <= 0; ++y)
        for (int x = -16; x <= 0; ++x) CHECK_EQ(whole.shows(x, y), part.shows(x, y));
    size_t same = 0;
    for (const landrim::Rim::Quad& q : part.quads)
        for (const landrim::Rim::Quad& w : whole.quads)
            if (w.x == q.x && w.y == q.y) {
                CHECK_EQ(w.cell.texture, q.cell.texture);
                CHECK(std::equal(w.cell.u, w.cell.u + 4, q.cell.u) && std::equal(w.cell.v, w.cell.v + 4, q.cell.v));
                ++same;
            }
    CHECK_EQ(same, part.quads.size());
}

// the ground's edge wherever it runs: rows by it with none to go on with (a filler's, a pit's) passed over; a cell
// with none to mirror the nearest one again
TEST(land_rim_from_the_grounds_own_edge) {
    const landrim::Shown ground = groundOf([](int x, int y) { return x < 3 || (x == 5 && y > 20) ? -1 : x; });
    const auto land = [](int x, int y) { return off(x, y) || x < 3; };
    const landrim::Rim rim(ground, land, -8, 8, 32);
    CHECK_EQ(rim.shows(3, 12), 1.0f);
    CHECK(rim.shows(0, 12) < 0.95f && rim.shows(0, 12) > 0.05f);
    bool mirrored = false, again = false;
    for (const landrim::Rim::Quad& q : rim.quads) {
        CHECK(q.x < 3);
        if (q.y == 12 && q.x == 0) mirrored = q.cell.texture == 5 && q.cell.u[1] == 5.0f && q.cell.u[0] == 6.0f;
        if (q.y == 25 && q.x == 0) again = q.cell.texture == 3;
    }
    CHECK(mirrored && again);
}

// a cliff standing off the edge does not come back past it as a patch of rock on the plain: the ground between it and
// the edge goes on instead, there and back; one that runs to the edge goes on
TEST(land_rim_no_cliff_from_off_the_edge) {
    const auto cliff = [](int x, int y) {
        const bool off = x >= 6 && x < 9 && y >= 3 && y < 6;             // three cells off the edge at y 0
        const bool slanted = y < 12 && x >= 20 + y / 2 && x < 23 + y / 2;  // to it, aslant
        return off || slanted;
    };
    const landrim::Shown ground = [&cliff](int x, int y, landrim::Cell& out) {
        if (off(x, y)) return false;
        out.cliff = cliff(x, y);
        out.texture = x + 100 * y;
        for (int k = 0; k < 4; ++k) out.u[k] = float(x + (k & 1)), out.v[k] = float(y + (k >> 1));
        return true;
    };
    const landrim::Rim rim(ground, off, 0, -32, 32);
    size_t back = 0, slanted = 0;
    for (const landrim::Rim::Quad& q : rim.quads) {
        const int x = q.cell.texture % 100, y = q.cell.texture / 100, depth = -1 - q.y;
        CHECK(!(x < 12 && cliff(x, y)));
        if (q.x >= 6 && q.x < 9 && depth >= 3) {  // where the cliff would be: rows 2, 1, 0, 0 …
            ++back;
            CHECK_EQ(x, q.x);
            CHECK_EQ(y, depth < 6 ? 5 - depth : depth - 6);
            for (int k = 0; k < 4; ++k) CHECK_EQ(q.cell.v[k], float(y + (depth < 6 ? k >> 1 : 1 - (k >> 1))));
        } else {
            CHECK(x == q.x && y == depth);
            slanted += cliff(x, y);
        }
    }
    CHECK(back > 6 && slanted > 12);
    // the same whichever square asks: the way to the edge may lie off it
    const landrim::Rim part(ground, off, 24, -16, 16);
    size_t same = 0;
    for (const landrim::Rim::Quad& q : part.quads)
        for (const landrim::Rim::Quad& w : rim.quads)
            if (w.x == q.x && w.y == q.y) {
                ++same;
                CHECK_EQ(w.cell.texture, q.cell.texture);
            }
    CHECK(same > 20);
}

// 3.0.27-beta.64 (F157): in the picture told for a cell of the land - its ground's makers' own, by the ground's cell
// nearest to it - with the mirrored cell's light, as whole and as far as ever; where none is told, the mirror's
TEST(land_rim_in_the_picture_told) {
    const landrim::Shown ground = [](int x, int y, landrim::Cell& out) {
        if (off(x, y)) return false;
        out.texture = 1, out.lightmap = x + 100 * y;
        for (int k = 0; k < 4; ++k) out.u[k] = float(x + (k & 1)), out.v[k] = float(y + (k >> 1));
        return true;
    };
    const landrim::Rim::Laid laid = [](int x, int y, int ex, int ey, landrim::Cell& out) {
        CHECK(off(x, y) && !off(ex, ey) && ey == 0 && ex == x);  // south of it, straight over the edge
        if (x >= 20) return false;
        out.texture = 7, out.lightmap = 5;
        for (int k = 0; k < 4; ++k) out.u[k] = 0.25f * float(x + k), out.v[k] = 0.25f * float(y - k);
        return true;
    };
    const landrim::Rim mirrored(ground, off, 4, -32, 32), rim(ground, off, 4, -32, 32, nullptr, laid);
    CHECK_EQ(rim.quads.size(), mirrored.quads.size());
    size_t told = 0;
    for (size_t i = 0; i < rim.quads.size() && i < mirrored.quads.size(); ++i) {
        const landrim::Rim::Quad &q = rim.quads[i], &was = mirrored.quads[i];
        CHECK(q.x == was.x && q.y == was.y && q.turned == was.turned);
        CHECK_EQ(q.cell.lightmap, q.x + 100 * (-1 - q.y));
        for (int k = 0; k < 4; ++k) CHECK_EQ(rim.shows(q.x + (k & 1), q.y + (k >> 1)),
                                             mirrored.shows(q.x + (k & 1), q.y + (k >> 1)));
        CHECK_EQ(q.cell.texture, q.x < 20 ? 7 : 1);
        for (int k = 0; k < 4; ++k) {
            CHECK_EQ(q.cell.u[k], q.x < 20 ? 0.25f * float(q.x + k) : was.cell.u[k]);
            CHECK_EQ(q.cell.v[k], q.x < 20 ? 0.25f * float(q.y - k) : was.cell.v[k]);
        }
        told += q.x < 20 ? 1 : 0;
    }
    CHECK(told > 60 && rim.quads.size() - told > 60);
}

// the light under a picture told: the ground's as far as it lies flat before a cliff, there and back - a rock's shade
// lies on no lawn (louyang's east: a second shadow beside the rock), nor what lies past a hole by the edge
TEST(land_rim_no_shade_of_a_cliff_under_a_picture_told) {
    for (const bool told : {false, true}) {
        const landrim::Shown ground = [](int x, int y, landrim::Cell& out) {
            if (off(x, y) || (x >= 20 && x < 30 && y == 2)) return false;  // a hole in its third row
            out.texture = 1, out.lightmap = x + 100 * y;
            out.cliff = x < 16 && y >= 2;  // a cliff on from the third row, up to the ground's west edge
            return true;
        };
        const landrim::Rim::Laid laid = [](int, int, int, int, landrim::Cell& out) { return out.texture = 7, true; };
        const landrim::Rim rim(ground, off, 4, -32, 32, nullptr, told ? laid : landrim::Rim::Laid{});
        size_t by = 0;
        for (const landrim::Rim::Quad& q : rim.quads) {
            const int depth = -1 - q.y, from = q.cell.lightmap / 100;
            const bool plain = q.x >= 30 || (q.x >= 16 && q.x < 20);
            if (plain) CHECK_EQ(from, depth);
            if (!told || depth < 2 || plain) continue;
            CHECK_EQ(from, depth % 4 < 2 ? depth % 4 : 3 - depth % 4);  // rows 1, 0, 0, 1 …
            ++by;
        }
        CHECK(!told || by > 60);
        if (told) continue;
        size_t cliffs = 0;  // in a mirror with its picture: a cliff that runs to the edge goes on
        for (const landrim::Rim::Quad& q : rim.quads) cliffs += q.x < 16 && q.cell.cliff ? 1 : 0;
        CHECK(cliffs > 20);
    }
}

// a cliffs' picture: most of its cells on the map steep
TEST(land_rim_the_cliffs_pictures) {
    gnd::Ground g;
    g.width = 10, g.height = 3, g.zoom = 10.0f;
    g.textures = {"rock.bmp", "grass.bmp", "none.bmp"};
    for (int i = 0; i < 30; ++i) {
        gnd::Surface s;
        s.texture = int16_t(i < 10 ? 0 : 1);
        g.surfaces.push_back(s);
        gnd::Cell c;
        for (float& h : c.h) h = 0.0f;
        if (i < 7 || i == 12) c.h[1] = c.h[3] = -8.0f;  // seven of ten; one of twenty
        c.top = i;
        g.cells.push_back(c);
    }
    CHECK((landrim::cliffPictures(g) == std::vector<uint8_t>{1, 0, 0}));
    // of several maps in one ground by each alone: a town lays the field's cliffs flat
    std::vector<int16_t> maps(30, 0);
    for (int i = 0; i < 30; ++i) {
        if (i >= 10 && i < 24) g.surfaces[size_t(i)].texture = 0, maps[size_t(i)] = 2;
        if (i >= 24) maps[size_t(i)] = 1;
    }
    CHECK((landrim::cliffPictures(g) == std::vector<uint8_t>{0, 0, 0}));
    CHECK((landrim::cliffPictures(g, maps, 3) == std::vector<uint8_t>{1, 0, 0, 0, 0, 0, 0, 0, 0}));
}
