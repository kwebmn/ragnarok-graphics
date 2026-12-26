// A map's ground laid on past its edge as its makers lay it (core/as_laid.hpp, 3.0.27-beta.64, F157).
#include <algorithm>
#include <functional>
#include <map>
#include <vector>

#include "core/as_laid.hpp"
#include "several_threads.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

enum { kGrass = 0, kSand, kRock, kRoad, kBed, kPictures };

struct Tile {  // a quarter of a picture across and up a cell, as the makers cut theirs
    int picture = kGrass, across = 0, up = 0;
    int turn = 0;  // mirrored along x with 1, along y with 2, then its axes changed with 4
    bool operator==(const Tile& o) const {
        return picture == o.picture && across == o.across && up == o.up && turn == o.turn;
    }
};
void wear(gnd::Surface& s, const Tile& t) {
    s.texture = int16_t(t.picture);
    for (int k = 0; k < 4; ++k) {
        const int x = (k ^ t.turn) & 1, y = ((k ^ t.turn) >> 1) & 1;
        s.u[k] = float(t.across + (t.turn & 4 ? y : x)) / 4.0f, s.v[k] = float(t.up + (t.turn & 4 ? x : y)) / 4.0f;
    }
}
using Lay = std::function<Tile(int x, int y)>;
using Height = std::function<float(int cx, int cy)>;  // a corner's, up is -y

int mod(int a, int b) { return (a % b + b) % b; }
Tile inPlace(int picture, int x, int y, int turn = 0) {  // side by side, no seam; the whole picture turned
    const int i = mod(turn & 1 ? 3 - x : x, 4), j = mod(turn & 2 ? 3 - y : y, 4);
    return {picture, turn & 4 ? j : i, turn & 4 ? i : j, turn};
}
float level(int, int) { return 0.0f; }

gnd::Ground groundOf(int w, int h, const Lay& lay, const Height& height = level) {
    gnd::Ground g;
    g.width = w, g.height = h, g.zoom = 10.0f;
    g.textures.resize(kPictures);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            gnd::Surface s;
            wear(s, lay(x, y));
            gnd::Cell c;
            for (int k = 0; k < 4; ++k) c.h[k] = height(x + (k & 1), y + (k >> 1));
            c.top = int32_t(g.surfaces.size()), c.front = c.right = -1;
            g.surfaces.push_back(s), g.cells.push_back(c);
        }
    return g;
}
Tile tileOf(const gnd::Ground& g, int32_t surface) {
    if (surface < 0) return {-1, 0, 0};
    const gnd::Surface& s = g.surfaces[size_t(surface)];
    const auto least = [](const float* of) { return int(*std::min_element(of, of + 4) * 4.0f + 0.5f); };
    Tile t{s.texture, least(s.u), least(s.v)};
    for (gnd::Surface own; t.turn < 7; ++t.turn) {
        wear(own, t);
        if (std::equal(own.u, own.u + 4, s.u) && std::equal(own.v, own.v + 4, s.v)) break;
    }
    return t;
}

// the cells round a ground of w x h within `wide` of it, as they lie by `height`
std::vector<aslaid::Ask> round(int w, int h, int wide, const Height& height = level) {
    std::vector<aslaid::Ask> out;
    for (int y = -wide; y < h + wide; ++y)
        for (int x = -wide; x < w + wide; ++x) {
            if (x >= 0 && y >= 0 && x < w && y < h) continue;
            aslaid::Ask a;
            a.x = x, a.y = y;
            for (int k = 0; k < 4; ++k) a.h[k] = height(x + (k & 1), y + (k >> 1));
            out.push_back(a);
        }
    return out;
}
bool all(size_t) { return true; }
struct Laid {
    std::map<std::pair<int, int>, Tile> tiles;
    const Tile& at(int x, int y) const { return tiles.at({x, y}); }
    int count(int picture) const {
        return int(std::count_if(tiles.begin(), tiles.end(),
                                 [picture](const auto& t) { return t.second.picture == picture; }));
    }
};
Laid layOver(const gnd::Ground& g, const std::vector<aslaid::Ask>& asks) {
    const std::vector<int32_t> over = aslaid::Work(g, 0, 0, g.width, g.height, all).over(asks);
    Laid out;
    CHECK_EQ(over.size(), asks.size());
    for (size_t k = 0; k < over.size() && k < asks.size(); ++k)
        out.tiles[{asks[k].x, asks[k].y}] = tileOf(g, over[k]);
    return out;
}

}  // namespace

TEST(as_laid_a_lawn_goes_on_tile_by_tile) {
    const gnd::Ground g = groundOf(40, 40, [](int x, int y) { return inPlace(kGrass, x, y); });
    for (const auto& [at, tile] : layOver(g, round(40, 40, 7)).tiles)
        CHECK(tile == inPlace(kGrass, at.first, at.second));  // the corners past the four sides too
}

TEST(as_laid_a_road_by_the_edge_does_not_come_back) {
    // three cells of lawn between it and the edge, which a mirror would give it back past
    const gnd::Ground g = groundOf(48, 48, [](int x, int y) {
        return inPlace((y >= 40 && y < 45) || (y >= 14 && y < 19) ? kRoad : kGrass, x, y);
    });
    std::vector<aslaid::Ask> north;
    for (const aslaid::Ask& a : round(48, 48, 10))
        if (a.y >= 48 && a.x >= 0 && a.x < 48) north.push_back(a);
    const Laid laid = layOver(g, north);
    CHECK_EQ(laid.count(kGrass), 480);
    CHECK(laid.at(20, 48) == inPlace(kGrass, 20, 48));
    CHECK(laid.at(21, 57) == inPlace(kGrass, 21, 57));
}

TEST(as_laid_a_road_out_of_the_map_goes_on) {
    const Lay lay = [](int x, int y) { return inPlace(x >= 20 && x < 24 ? kRoad : kGrass, x, y); };
    const Laid laid = layOver(groundOf(48, 48, lay), round(48, 48, 8));
    for (int y = -8; y < 0; ++y)
        for (int x = 0; x < 48; ++x) CHECK(laid.at(x, y) == lay(x, y));
}

TEST(as_laid_a_short_road_goes_on) {
    // of few cells, and in a small map; as often as not there is rock past its last column, by another road
    const Lay lay = [](int x, int y) {
        return inPlace((y >= 20 && y < 24) || (x >= 16 && x < 19 && y >= 28) ? kRoad : kRock, x, y);
    };
    std::vector<aslaid::Ask> east;
    for (const aslaid::Ask& a : round(22, 48, 8))
        if (a.x >= 22 && a.y >= 0 && a.y < 48) east.push_back(a);
    const Laid laid = layOver(groundOf(22, 48, lay), east);
    for (const auto& [at, tile] : laid.tiles)
        CHECK(tile == inPlace(at.second >= 20 && at.second < 24 ? kRoad : kRock, at.first, at.second));
}

TEST(as_laid_a_corners_picture_does_not_creep_along_the_edge) {
    // stripes of lawn and of sand as wide, past one the other; the lawn along the edge, sand in a corner of it alone,
    // and so lawn past the corner: laid cell by cell, each by the last one too, it would go along the whole edge
    const gnd::Ground g = groundOf(64, 60, [](int x, int y) {
        return inPlace(y < 4 ? (x < 4 ? kSand : kGrass) : y / 4 % 2 ? kSand : kGrass, x, y);
    });
    std::vector<aslaid::Ask> south;
    for (const aslaid::Ask& a : round(64, 60, 4))
        if (a.y < 0 && a.x >= 0 && a.x < 64) south.push_back(a);
    const Laid laid = layOver(g, south);
    for (int x = 0; x < 64; ++x) CHECK_EQ(laid.at(x, -1).picture, int(x < 4 ? kGrass : kSand));
}

namespace {

// a cliff four cells wide from `x0` on, its foot to the west: the rock's columns 0-3, sixteen high each
constexpr float kFall = 16.0f;
float cliffAt(int cx, int x0) { return -kFall * float(std::clamp(cx - x0, 0, 4)); }

}  // namespace

TEST(as_laid_no_cliff_on_level_ground) {
    // one within the map, another cut by the edge after its two lower columns are gone, for rows 12-35: the ground
    // past the edge is level there, the lawn past the other rows
    const auto cut = [](int y) { return y >= 12 && y < 36; };
    const gnd::Ground g = groundOf(
        48, 48,
        [&](int x, int y) {
            const bool inner = x >= 20 && x < 24, edge = x < 2 && cut(y);
            return Tile{inner || edge ? kRock : kGrass, inner ? x - 20 : edge ? x + 2 : mod(x, 4), mod(y, 4)};
        },
        [&](int cx, int cy) {
            return cliffAt(cx, 20) + (cy >= 12 && cy <= 36 ? cliffAt(cx, -2) - cliffAt(0, -2) : 0.0f);
        });
    std::vector<aslaid::Ask> west;
    for (const aslaid::Ask& a : round(48, 48, 6))
        if (a.x < 0 && a.y >= 0 && a.y < 48) west.push_back(a);
    const Laid laid = layOver(g, west);
    CHECK_EQ(laid.count(kRock), 0);
    CHECK_EQ(laid.count(kGrass), 6 * 48);
}

TEST(as_laid_a_cut_cliff_does_not_run_out_on_level_ground) {
    // the like by the north edge, only its two upper rows left, and a plain of that rock elsewhere, in other parts of
    // it or in the same mirrored: what the rock does there is no word of what lies at this cliff's foot, which the map
    // has on slopes alone
    for (const bool mirrored : {false, true}) {
        const gnd::Ground g = groundOf(
            64, 48,
            [mirrored](int x, int y) {
                const bool inner = y >= 20 && y < 24 && x < 40, edge = y >= 46 && x >= 12 && x < 36;
                if (x >= 48) return mirrored ? inPlace(kRock, x, y, 1) : Tile{kRock, mod(x, 4) + 4, mod(y, 4)};
                return Tile{inner || edge ? kRock : kGrass, mod(x, 4), inner ? 23 - y : edge ? 49 - y : mod(y, 4)};
            },
            [](int cx, int cy) {
                return (cx <= 40 ? kFall * float(std::clamp(cy - 20, 0, 4)) : 0.0f) +
                       (cx >= 12 && cx <= 36 ? kFall * float(std::clamp(cy - 46, 0, 2)) : 0.0f);
            });
        std::vector<aslaid::Ask> north;
        for (const aslaid::Ask& a : round(64, 48, 8))
            if (a.y >= 48 && a.x >= 0 && a.x < 44) north.push_back(a);
        CHECK_EQ(layOver(g, north).count(kRock), 0);
    }
}

TEST(as_laid_a_cliff_goes_on_down_its_slope) {
    // the same one, its slope going on past the edge to its foot: the two columns missing, then the lawn
    const gnd::Ground g = groundOf(
        48, 48,
        [](int x, int y) {
            const bool inner = x >= 20 && x < 24, edge = x < 2;
            return Tile{inner || edge ? kRock : kGrass, inner ? x - 20 : edge ? x + 2 : mod(x, 4), mod(y, 4)};
        },
        [](int cx, int) { return cliffAt(cx, 20) + cliffAt(cx, -2); });
    std::vector<aslaid::Ask> west;
    for (const aslaid::Ask& a : round(48, 48, 6, [](int cx, int) { return cliffAt(cx, -2); }))
        if (a.x < 0 && a.y >= 0 && a.y < 48) west.push_back(a);
    const Laid laid = layOver(g, west);
    for (int y = 0; y < 48; ++y) {
        CHECK((laid.at(-1, y) == Tile{kRock, 1, mod(y, 4)}));
        CHECK((laid.at(-2, y) == Tile{kRock, 0, mod(y, 4)}));
        for (int x = -6; x < -2; ++x) CHECK_EQ(laid.at(x, y).picture, int(kGrass));
    }
}

TEST(as_laid_a_ledge_amid_the_rock_is_rock) {
    // a mountain all in rock, the ground past its edge level: no level cell of it to learn from, the rock goes on; a
    // lawn deep in it, never beside the rock's foot, does not come out of it
    const Height slope = [](int cx, int cy) { return -12.0f * float((cx + cy) & 1 ? cx : cx + 1); };
    const gnd::Ground g = groundOf(40, 40, [](int x, int y) { return inPlace(kRock, x, y); }, slope);
    const Laid laid = layOver(g, round(40, 40, 4));
    for (const auto& [at, tile] : laid.tiles) CHECK(tile == inPlace(kRock, at.first, at.second));
}

namespace {

Tile inRows(int picture, int, int y) { return {picture, 0, mod(y, 4)}; }  // enough cells to every part of it

// the lawn with patches of sand in it, eight by four from (x, y) on, and three rows of `over` over each
struct Patch { int x, y, over; };
Tile patched(const std::vector<Patch>& patches, int x, int y) {
    for (const Patch& p : patches)
        if (x >= p.x && x < p.x + 8 && y >= p.y && y < p.y + 7) return inRows(y < p.y + 4 ? kSand : p.over, x, y);
    return inRows(kGrass, x, y);
}
// what is laid past the north edge over the patches that end by it at each x
Laid overThePatches(const gnd::Ground& g, const std::vector<int>& at) {
    std::vector<aslaid::Ask> asks;
    for (const int x : at)
        for (int k = 0; k < 8; ++k) asks.push_back({x + k, g.height, {}});
    return layOver(g, asks);
}

}  // namespace

TEST(as_laid_a_field_by_a_town_goes_on_as_the_field) {
    // the town's square lies by the edge, its paving over one patch of the sand's in five, elsewhere: how much of it
    // there is round there says little of what comes over this one
    std::vector<Patch> patches = {{8, 92, kGrass}, {60, 4, kRoad}, {76, 4, kRoad}};
    for (int k = 0; k < 10; ++k) patches.push_back({4 + k % 5 * 16, 20 + k / 5 * 16, kGrass});
    const gnd::Ground g = groundOf(96, 96, [&](int x, int y) {
        return x >= 18 && x < 40 && y >= 74 && y < 90 ? inRows(kRoad, x, y) : patched(patches, x, y);
    });
    CHECK_EQ(overThePatches(g, {8}).count(kGrass), 8);
}

TEST(as_laid_a_paved_place_goes_on_paved) {
    // the same patch in the midst of the paving: over the few there are the lawn as often, but none lies near by
    std::vector<Patch> patches = {{16, 92, kRoad}};
    for (int k = 0; k < 8; ++k) patches.push_back({60 + k % 2 * 16, 4 + k / 2 * 16, k < 5 ? kGrass : kRoad});
    const gnd::Ground g = groundOf(96, 96, [&](int x, int y) {
        const bool patch = x >= 16 && x < 24 && y >= 92;
        return x < 48 && y >= 60 && !patch ? inRows(kRoad, x, y) : patched(patches, x, y);
    });
    CHECK_EQ(overThePatches(g, {16}).count(kRoad), 8);
}

TEST(as_laid_nothing_new_without_need) {
    // over the sand's patches the lawn, here a little more often than more sand, there three times as often: a new
    // picture comes only where it is well likelier than the one that lies there
    for (const int lawns : {9, 12}) {
        std::vector<Patch> patches = {{40, 92, kGrass}};
        for (int k = 0; k < 16; ++k)
            patches.push_back({4 + k % 4 * 24, 4 + k / 4 * 16, k < lawns ? kGrass : kSand});
        const gnd::Ground g = groundOf(96, 96, [&](int x, int y) {  // as much sand by the edge as elsewhere
            return x >= 28 && x < 52 && y >= 76 && y < 78 ? inRows(kSand, x, y) : patched(patches, x, y);
        });
        CHECK_EQ(overThePatches(g, {40}).count(lawns == 9 ? kSand : kGrass), 8);
    }
}

TEST(as_laid_a_lone_cell_gives_way) {
    // a flower bed of three by three in five places, by the edge one cell of its first row alone amid the lawn: what
    // comes past that cell elsewhere never lies in the lawn by itself
    const int beds[5][2] = {{8, 10}, {20, 16}, {34, 9}, {13, 28}, {30, 30}};
    const gnd::Ground g = groundOf(48, 48, [&](int x, int y) {
        for (const auto& b : beds)
            if (x >= b[0] && x < b[0] + 3 && y >= b[1] && y < b[1] + 3) return Tile{kBed, x - b[0], y - b[1]};
        return x == 24 && y == 47 ? Tile{kBed, 1, 0} : inPlace(kGrass, x, y);
    });
    std::vector<aslaid::Ask> north;
    for (const aslaid::Ask& a : round(48, 48, 6))
        if (a.y >= 48 && a.x >= 0 && a.x < 48) north.push_back(a);
    const Laid laid = layOver(g, north);
    CHECK_EQ(laid.count(kBed), 0);
    CHECK_EQ(laid.count(kGrass), 48 * 6);
}

TEST(as_laid_the_deserts_one_skeleton_is_one) {
    // moc_fild15 GAT 2,350: three parts of the sand laid the other way round lie beside a skeleton, and by the edge
    const gnd::Ground g = groundOf(48, 48, [](int x, int y) {
        if (x >= 20 && x < 23 && y >= 20 && y < 23) return Tile{kBed, x - 20, y - 20};
        const int turned = x == 23 ? y - 20 : x == 0 ? y - 30 : -1;
        return turned >= 0 && turned < 3 ? Tile{kSand, 6, turned} : inPlace(kSand, x, y);
    });
    std::vector<aslaid::Ask> west;
    for (const aslaid::Ask& a : round(48, 48, 6))
        if (a.x < 0 && a.y >= 0 && a.y < 48) west.push_back(a);
    CHECK_EQ(layOver(g, west).count(kSand), 48 * 6);
}

TEST(as_laid_the_last_by_the_black_goes_on_as_it_does_turned) {
    // sand in the west, lawn in the east, its last four rows turned as no other: nothing of theirs is past the last,
    // but past the same one as it lies elsewhere there is - without its word the sand would come along from the west
    for (int turn = 1; turn < 8; ++turn) {
        const auto lay = [turn](int x, int y) {
            return x < 24 ? inPlace(kSand, x, y) : inPlace(kGrass, x, y, y >= 44 ? turn : 0);
        };
        std::vector<aslaid::Ask> north;
        for (int y = 48; y < 52; ++y)
            for (int x = 0; x < 48; ++x) north.push_back({x, y, {}});
        const Laid laid = layOver(groundOf(48, 48, lay), north);
        for (const auto& [at, tile] : laid.tiles) CHECK(tile == lay(at.first, at.second));
    }
}

TEST(as_laid_a_picture_that_says_nothing_is_kept) {
    // hu_fild02 GAT 398,398: the hill's light picture ends by the black, its last row in a part found nowhere else;
    // the dark one beside it goes on by itself in four places of nine, by the light one in five
    const Lay lay = [](int x, int y) {
        if (y == 47) return x < 24 ? Tile{kRock, 0, 0} : Tile{kGrass, 1, 0};
        const int k = (x + y * 5) % 27;  // two of the dark four times, one alone, two of the light after each
        return k < 20 ? Tile{k % 5 < 2 ? kRock : kGrass, 0, 0} : Tile{k == 20 ? kRock : kGrass, 0, 0};
    };
    std::vector<aslaid::Ask> north;
    for (int x = 0; x < 48; ++x) north.push_back({x, 48, {}});
    const Laid laid = layOver(groundOf(48, 48, lay), north);
    for (int x = 24; x < 48; ++x) CHECK_EQ(laid.at(x, 48).picture, int(kGrass));
}

TEST(as_laid_two_parts_they_never_laid_side_by_side) {
    // a corner cut out of the map. East of the part to its west lies one part of the sand in fifteen places of
    // sixteen, north of the one to its south another: neither ever by the other's, a third in the rest of both
    const gnd::Ground g = groundOf(48, 48, [](int x, int y) {
        if (x == 39 && y == 40) return Tile{kSand, 0, 0};
        if (x == 40 && y == 39) return Tile{kSand, 1, 0};
        if (y < 24 && y % 2 == 0 && x % 4 < 2)
            return Tile{kSand, x % 4 == 0 ? 0 : (x / 4 + y * 6) % 16 ? 2 : 4, x % 4 == 0 ? 0 : 1};
        if (y >= 24 && x % 2 == 0 && y % 4 < 2)
            return Tile{kSand, y % 4 == 0 ? 1 : (x / 2 + (y / 4 - 6) * 24) % 16 ? 3 : 4, y % 4 == 0 ? 0 : 1};
        return Tile{kGrass, 0, 0};
    });
    const aslaid::Work work(g, 0, 0, 48, 48, [](size_t cell) { return cell % 48 < 40 || cell / 48 < 40; });
    CHECK((tileOf(g, work.over({{40, 40, {}}})[0]) == Tile{kSand, 4, 1}));
}

TEST(as_laid_a_slope_none_lies_on_says_the_same_of_all) {
    // prt_fild08 GAT 19,379: past a stone the lawn lies nine times of ten, a bush once, nowhere else at all. Theirs
    // are all level; where the ground past the edge falls as none of it does, the rare one is no likelier for that
    const gnd::Ground g = groundOf(48, 48, [](int x, int y) {
        const bool stone = y == 47 || (y % 8 == 3 && x % 4 == 1) || (x == 0 && y == 0);
        const bool bush = y % 8 == 4 && x % 4 == 1 && (x / 4 + y / 8 * 12) % 10 == 7;
        return Tile{stone ? kRoad : bush ? kBed : kGrass, 0, 0};
    });
    std::vector<aslaid::Ask> north;
    for (int x = 0; x < 48; ++x) north.push_back({x, 48, {0.0f, 0.0f, 12.0f, 12.0f}});
    CHECK_EQ(layOver(g, north).count(kGrass), 48);
}

TEST(as_laid_the_picture_then_its_part) {
    // sand laid in any of its 32 parts, as it came, a plate of one part among it a cell in nine: each part of the sand
    // is rarer than the plate, the sand is not
    uint32_t seed = 9;
    const gnd::Ground g = groundOf(60, 60, [&](int, int) {
        seed = seed * 1664525u + 1013904223u;
        const int r = int(seed >> 16) % 288;
        return r < 32 ? Tile{kRoad, 0, 0} : Tile{kSand, r % 8, r / 8 % 4};
    });
    const Laid laid = layOver(g, round(60, 60, 6));
    CHECK(laid.count(kSand) > laid.count(kRoad) * 4);
}

TEST(as_laid_as_the_ground_lies) {
    // the lawn's crest goes over into a slope to the east or to the north in turn, each in its own part of the rock:
    // past the edge the one that lies as the slope there
    const Lay lay = [](int x, int y) {
        const bool north = y >= 30 && y < 34 && x < 24, east = x >= 34 && x < 38 && y < 24;
        const bool under = y == 47 || (y == 29 && x < 24);  // a crest's lawn is its own: with the rock past it alone
        const bool over = y == 0 || (y == 34 && x < 24) || (y == 24 && x >= 34 && x < 38);
        return Tile{north || east ? kRock : kGrass, under ? 1 : over ? 2 : 0, north ? 1 : 0};
    };
    const Height height = [](int cx, int cy) {
        return kFall * (cx <= 24 ? float(std::clamp(cy - 30, 0, 4)) : 0.0f) +
               kFall * (cy <= 24 ? float(std::clamp(cx - 34, 0, 4)) : 0.0f);
    };
    const gnd::Ground g = groundOf(48, 48, lay, height);
    std::vector<aslaid::Ask> asks;
    const auto ask = [&asks](int x, int y, bool north) {  // three cells falling to the north, or to the east
        for (int k = 0; k < 3; ++k) {
            aslaid::Ask a;
            a.x = x + k, a.y = y, a.h[3] = kFall, a.h[north ? 2 : 1] = kFall;
            asks.push_back(a);
        }
    };
    ask(28, 48, true), ask(24, -1, false), ask(29, -1, true);  // the last two by the very same lawn
    const Laid laid = layOver(g, asks);
    for (int k = 0; k < 3; ++k) {
        CHECK((laid.at(28 + k, 48) == Tile{kRock, 0, 1}));
        CHECK((laid.at(24 + k, -1) == Tile{kRock, 0, 0}));
        CHECK((laid.at(29 + k, -1) == Tile{kRock, 0, 1}));
    }
}

TEST(as_laid_a_gentle_slope_is_no_cliff) {
    // steps of rock seven high a cell, one row of the lawn five high: as steep to the eye of the rule, but level
    // ground learns from level ground
    const Height height = [](int, int cy) {
        float h = cy > 30 ? 5.0f : 0.0f;
        for (int step = 1; step < 48; step += 4) h += cy > step ? 7.0f : 0.0f;
        return h;
    };
    const gnd::Ground g =
        groundOf(48, 48, [](int, int y) { return Tile{y % 4 == 1 ? kRock : kGrass, 0, 0}; }, height);
    const Laid laid = layOver(g, {{24, 48, {0.0f, 0.0f, 5.0f, 5.0f}}, {28, 48, {0.0f, 0.0f, 7.0f, 7.0f}}});
    CHECK_EQ(laid.at(24, 48).picture, int(kGrass));
    CHECK_EQ(laid.at(28, 48).picture, int(kRock));
}

TEST(as_laid_a_lone_cells_lie_says_little) {
    // cliffs of eight rows going down to the north, past the edge steeper than any of them; the tiles of the lawn that
    // comes over one lie so in eight little holes: the cliff goes on
    const Height height = [](int cx, int cy) {
        const bool hole = cy == 29 && cx >= 5 && cx < 45 && cx % 5 < 2;
        return 12.0f * float(std::clamp(cy - 8, 0, 8) + std::clamp(cy - 40, 0, 8)) + (hole ? 25.0f : 0.0f);
    };
    const gnd::Ground g = groundOf(
        48, 48, [](int x, int y) { return inPlace((y >= 8 && y < 16) || y >= 40 ? kRock : kGrass, x, y); }, height);
    std::vector<aslaid::Ask> asks;
    for (int k = 0; k < 32; ++k) asks.push_back({20 + k % 8, 48 + k / 8, {0.0f, 0.0f, 25.0f, 25.0f}});
    CHECK_EQ(layOver(g, asks).count(kRock), 32);
}

TEST(as_laid_nothing_odd_where_the_strokes_meet) {
    // a lawn laid in strokes of twelve by twelve, each out of step with the next, a flower a cell in seventeen: where
    // two strokes meet past the edge no tile of theirs was seen by both, a flower neither - its few cells say little
    for (uint32_t seed = 0; seed < 12; ++seed) {
        const auto noise = [seed](int x, int y, uint32_t of) {
            uint32_t h = uint32_t(x) * 0x9E3779B1u ^ uint32_t(y) * 0x85EBCA77u ^ (seed + of) * 0xC2B2AE3Du;
            h = (h ^ (h >> 15)) * 0x2C1B3C6Du, h = (h ^ (h >> 12)) * 0x297A2D39u;
            return h ^ (h >> 15);
        };
        const gnd::Ground g = groundOf(48, 48, [&noise](int x, int y) {
            if (noise(x, y, 50) % 1000u < 60u) return Tile{kBed, 0, 0};
            const uint32_t step = noise(x / 12, y / 12, 0);
            return inPlace(kGrass, x + int(step % 4u), y + int(step / 4u % 4u));
        });
        CHECK_EQ(layOver(g, round(48, 48, 6)).count(kBed), 0);
    }
}

TEST(as_laid_what_has_nothing_past_it_says_nothing) {
    // a corner cut out of the map: to its west a stone, east of which stands a post in two places of five and lawn in
    // the others; to its south a slab found nowhere else. The post stands by stones alone, the lawn everywhere: with
    // the slab's word of nothing counted as one the rare post would come
    const gnd::Ground g = groundOf(48, 48, [](int x, int y) {
        if (x == 40 && y == 39) return Tile{kRock, 0, 0};
        const auto stone = [](int cx, int cy) { return (cx % 8 == 3 && cy % 4 == 1) || (cx == 39 && cy == 40); };
        const bool post = stone(x - 1, y) && (x / 8 + y / 4) % 5 < 2;
        return Tile{stone(x, y) ? kRoad : post ? kBed : kGrass, 0, 0};
    });
    const aslaid::Work work(g, 0, 0, 48, 48, [](size_t cell) { return cell % 48 < 40 || cell / 48 < 40; });
    CHECK_EQ(tileOf(g, work.over({{40, 40, {}}})[0]).picture, int(kGrass));
}

TEST(as_laid_nothing_beside_nothing_laid) {
    const gnd::Ground g = groundOf(20, 20, [](int x, int y) { return inPlace(kGrass, x, y); });
    aslaid::Ask by, far;
    by.x = 20, by.y = 5, far.x = 26, far.y = 5;  // nothing between it and the ground is asked
    const std::vector<int32_t> over = aslaid::Work(g, 0, 0, 20, 20, all).over({by, far});
    CHECK(over.size() == 2 && over[0] >= 0 && over[1] == -1);
    const aslaid::Work nobodys(g, 0, 0, 20, 20, [](size_t) { return false; });
    CHECK(nobodys.over({by}) == std::vector<int32_t>{-1});
    CHECK(aslaid::Work(g, 0, 0, 20, 20, all).over({}).empty());
}

TEST(as_laid_one_laid_stays_laid) {
    // three cells past the north edge. The third has a slab found nowhere else to its south and goes by the second
    // alone, a bush first - six stand over such a stone in the lawn; but by the first, a post, the second is a gate, as
    // in four other places, each at the map's east end: nothing is known to come past one
    const gnd::Ground g = groundOf(48, 48, [](int x, int y) {
        // the stones, the post, the gate and the slab
        const auto part = [](int k) { return k < 3 ? Tile{kRoad, k, 0} : Tile{k == 3 ? kRock : kSand, 0, 0}; };
        const bool gate = y % 8 == 2 && y < 34;
        if (gate && x >= 46) return part(x == 46 ? 2 : 3);
        if (y % 8 == 1 && y < 34 && x >= 46) return part(x == 46 ? 0 : 1);
        if (y == 47 && x >= 20 && x < 23) return part(x == 20 ? 0 : x == 21 ? 1 : 4);
        if (x == 10 && y % 8 >= 4 && y % 8 < 6) return y % 8 == 4 ? part(1) : Tile{kBed, 0, 0};
        return Tile{kGrass, 0, 0};
    });
    const Laid laid = layOver(g, {{20, 48, {}}, {21, 48, {}}, {22, 48, {}}});
    CHECK((laid.at(20, 48) == Tile{kRoad, 2, 0}));
    CHECK((laid.at(21, 48) == Tile{kRock, 0, 0}));
    CHECK_EQ(laid.at(22, 48).picture, int(kGrass));
}

TEST(as_laid_by_its_own_map_alone) {
    // two maps in one grid, the other's lawn ends by a road everywhere: not the one's to learn
    const Lay lay = [](int x, int y) { return inPlace(x >= 30 && y % 8 >= 4 ? kRoad : kGrass, x, y); };
    const gnd::Ground g = groundOf(60, 40, lay);
    std::vector<aslaid::Ask> asks;
    for (int y = 0; y < 40; ++y)
        for (int x = 30; x < 38; ++x) asks.push_back({x, y, {}});
    const aslaid::Work work(g, 0, 0, 60, 40, [](size_t cell) { return cell % 60 < 30; });
    const std::vector<int32_t> over = work.over(asks);
    for (size_t k = 0; k < asks.size(); ++k)
        CHECK(tileOf(g, over[k]) == inPlace(kGrass, asks[k].x, asks[k].y));
}

// ---- each map of a ring past its edge ------------------------------------------------------------------------------

namespace {

// the lawn's map up to column `left`, the sand's from `right` on, nothing of either between
struct Two {
    gnd::Ground g;
    std::vector<int16_t> whose;
    std::vector<uint8_t> deep;
};
Two twoMaps(int left, int right, const Height& height = level) {
    Two t;
    t.g = groundOf(100, 40, [&](int x, int y) { return inPlace(x < right ? kGrass : kSand, x, y); }, height);
    for (size_t i = 0; i < t.g.cells.size(); ++i) {
        const int x = int(i % 100);
        t.whose.push_back(int16_t(x < left ? 0 : x >= right ? 1 : -1));
        t.deep.push_back(x >= left && x < right ? 1 : 0);
    }
    return t;
}

}  // namespace

TEST(as_laid_past_the_first_goes_on_over_the_next) {
    const Two t = twoMaps(50, 50);
    const aslaid::Past past(t.g, t.whose, 2, t.deep);
    CHECK_EQ(past.maps(), 2);
    CHECK_EQ(past.whose(49, 3), 0);
    CHECK_EQ(past.whose(50, 3), 1);
    CHECK_EQ(past.whose(-1, 3), -1);
    CHECK_EQ(past.whose(3, 40), -1);
    for (int y = 0; y < 40; ++y)
        for (int d = 1; d <= aslaid::kReach + 1; ++d) {
            float off = -1.0f, back = -1.0f;
            const int32_t lawn = past.at(0, 49 + d, y, &off);
            CHECK_EQ(past.at(1, 50 - d, y, &back), -1);  // but not the other way: how far alone
            CHECK(off == (d > aslaid::kReach ? -1.0f : float(d)) && back == off);
            if (d > aslaid::kReach)
                CHECK_EQ(lawn, -1);
            else
                CHECK(tileOf(t.g, lawn) == inPlace(kGrass, 49 + d, y));
        }
    float off = -1.0f;
    CHECK(past.at(0, 20, 20, &off) == -1 && off == 0.0f);  // on its own ground: none laid, none off
    CHECK(past.at(2, 20, 20) == -1 && past.at(-1, 20, 20) == -1);
}

TEST(as_laid_past_the_rings_end) {
    // no ground of the ring there: on level ground as over the next map's
    const Two t = twoMaps(50, 50);
    const aslaid::Past past(t.g, t.whose, 2, t.deep);
    for (int d = 1; d <= aslaid::kReach; ++d) {
        CHECK(tileOf(t.g, past.at(0, -d, 17)) == inPlace(kGrass, -d, 17));
        CHECK(tileOf(t.g, past.at(1, 77, 39 + d)) == inPlace(kSand, 77, 39 + d));
    }
    CHECK_EQ(past.at(0, -aslaid::kReach - 1, 17), -1);
    float off = 0.0f;
    CHECK(tileOf(t.g, past.at(0, -3, -4, &off)) == inPlace(kGrass, -3, -4));  // round its corner by the straight way
    CHECK_EQ(off, 5.0f);
    CHECK_EQ(past.at(0, -8, -8), -1);
}

TEST(as_laid_past_deeper_into_a_gap) {
    const Two t = twoMaps(30, 64);  // wider than either goes
    const aslaid::Past past(t.g, t.whose, 2, t.deep);
    for (int d = 1; d <= aslaid::kDeep; ++d) {
        CHECK(tileOf(t.g, past.at(0, 29 + d, 11)) == inPlace(kGrass, 29 + d, 11));
        CHECK(tileOf(t.g, past.at(1, 64 - d, 11)) == inPlace(kSand, 64 - d, 11));
    }
    CHECK(past.at(0, 30 + aslaid::kDeep, 11) == -1 && past.at(1, 63 - aslaid::kDeep, 11) == -1);
}

TEST(as_laid_past_the_rings_end_a_slope_dies_out) {
    // ledges of rock along the rows 20, 44 and 68 run out of the map's west side, twelve high: past the ring their
    // slope goes on less and less, in rock while it is one
    const Height ledge = [](int, int cy) { return -12.0f * float((cy > 20) + (cy > 44) + (cy > 68)); };
    const gnd::Ground g =
        groundOf(88, 88, [](int x, int y) { return inPlace(y % 24 == 20 ? kRock : kGrass, x, y); }, ledge);
    const aslaid::Past past(g, std::vector<int16_t>(g.cells.size(), 0), 1, {});
    CHECK_EQ(tileOf(g, past.at(0, -1, 20)).picture, int(kRock));
    CHECK_EQ(tileOf(g, past.at(0, -4, 20)).picture, int(kRock));
    CHECK_EQ(tileOf(g, past.at(0, -10, 20)).picture, int(kGrass));
    for (int d = 1; d <= aslaid::kReach; ++d) {
        CHECK_EQ(tileOf(g, past.at(0, -d, 19)).picture, int(kGrass));
        CHECK_EQ(tileOf(g, past.at(0, -d, 21)).picture, int(kGrass));
    }
}

TEST(as_laid_past_by_its_own_ground_alone) {
    // the sand's map lies over a corner of the lawn's: none of it is the lawn's to learn from, or to go on by
    const auto sands = [](int x, int y) { return x >= 30 && y >= 20; };
    const gnd::Ground g =
        groundOf(60, 40, [&sands](int x, int y) { return inPlace(sands(x, y) ? kSand : kGrass, x, y); });
    std::vector<int16_t> whose;
    for (int i = 0; i < 60 * 40; ++i) whose.push_back(sands(i % 60, i / 60) ? 1 : 0);
    const aslaid::Past past(g, whose, 2, {});
    for (int y = 20; y < 20 + aslaid::kReach; ++y)
        for (int x = 30; x < 30 + aslaid::kReach; ++x)
            CHECK(tileOf(g, past.at(0, x, y)) == inPlace(kGrass, x, y));
}

TEST(as_laid_past_the_rings_end_by_the_outer_side) {
    // a ledge of rock across the map, and a cell of rock by the edge that stands up on its outer side alone: past it
    // the ground lies as that side does. To the east, and to the north
    for (const bool north : {false, true}) {
        const auto along = [north](int x, int y) { return north ? x : y; };
        const gnd::Ground g = groundOf(
            40, 40,
            [&](int x, int y) {
                const bool rock = along(x, y) == 8 || (x + y == 59 && along(x, y) == 20);
                return inPlace(rock ? kRock : kGrass, x, y);
            },
            [&](int cx, int cy) {
                return (along(cx, cy) > 8 ? -12.0f : 0.0f) - (along(cx, cy) == 21 && cx + cy == 61 ? 12.0f : 0.0f);
            });
        const aslaid::Past past(g, std::vector<int16_t>(g.cells.size(), 0), 1, {});
        CHECK_EQ(tileOf(g, north ? past.at(0, 20, 40) : past.at(0, 40, 20)).picture, int(kRock));
        CHECK_EQ(tileOf(g, north ? past.at(0, 18, 40) : past.at(0, 40, 18)).picture, int(kGrass));
    }
}

TEST(as_laid_past_a_map_of_no_cells) {
    const Two t = twoMaps(50, 50);
    const aslaid::Past past(t.g, t.whose, 3, {});  // a third map all under the others
    CHECK_EQ(past.maps(), 3);
    float off = 0.0f;
    CHECK(past.at(2, 50, 20, &off) == -1 && off < 0.0f);
    CHECK(past.at(0, 50, 20) >= 0);
}

// 3.0.27-beta.70 (F167): by several threads, a map each - the very same
TEST(as_laid_past_by_several_threads) {
    const Two t = twoMaps(30, 40);
    const aslaid::Past one(t.g, t.whose, 2, t.deep);
    int rounds = 0;
    for (const parallel::For& run : {backwards(&rounds), parallel::For(hostPool(2))}) {
        const aslaid::Past past(t.g, t.whose, 2, t.deep, run);
        size_t unlike = 0, laid = 0;
        for (int map = 0; map < 2; ++map)
            for (int y = -12; y < t.g.height + 12; ++y)
                for (int x = -12; x < t.g.width + 12; ++x) {
                    float off = -2.0f, was = -2.0f;
                    const int32_t its = past.at(map, x, y, &off), first = one.at(map, x, y, &was);
                    laid += first >= 0 ? 1 : 0;
                    unlike += its != first || off != was ? 1 : 0;
                }
        CHECK(unlike == 0 && laid > 1000);
    }
    CHECK_EQ(rounds, 1);
}
