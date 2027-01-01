// 3.0.25-beta.3 (Reddit 9.12 - a player's remake: «created paths connecting the map portals ... whenever there's a
// Y-shaped intersection, I make the paths more subtle by blending them with the grass»; the owner «бери все»): the paths
// players tread between a map's warps (core/trodden_paths)
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "core/config.hpp"
#include "core/effect_groups.hpp"
#include "core/seasons.hpp"
#include "core/trodden_paths.hpp"
#include "shader_text.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

walkpath::Cells open(int w, int h) {
    walkpath::Cells c;
    c.w = w;
    c.h = h;
    c.walk.assign(size_t(w) * size_t(h), 1);
    return c;
}

int rowMost(const trodden::Mask& m, int y, int x0, int x1) {
    int most = 0;
    for (int x = x0; x <= x1; ++x) most = std::max(most, int(m.at(x, y)));
    return most;
}

}  // namespace

// 3.0.29-beta.66 (the live check of .65): under a set for the card the file's own switches are not looked at - the
// winter a strong card draws on the automatic set has its roads, drifts and waves though the file has no seasons
TEST(trodden_cells_asked_by_the_effects_in_force) {
    EffectSettings file;
    file.preset = EffectPreset::Auto;
    file.seasons = false;
    CHECK(!trodden::cellUse(file).any());  // what the driver asked by
    const trodden::CellUse strong = trodden::cellUse(effect_groups::effective(file, 3));
    CHECK(strong.winter && strong.meadow);
    CHECK(!strong.paths);  // by hand only
    CHECK(!trodden::cellUse(effect_groups::effective(file, 1)).any());  // the weak set has no seasons
    file.preset = EffectPreset::Custom;
    file.seasons = true;
    CHECK(trodden::cellUse(effect_groups::effective(file, 1)).winter);  // every switch as the file has it
}

// Each of the winter's parts brings them by itself: the driver's rule knew of the roads and the paths alone
TEST(trodden_cells_wanted_by_each_part_of_the_winter) {
    EffectSettings none;
    none.seasons = none.seasonSnow = true;
    none.troddenPaths = none.troddenGrass = false;
    none.seasonRoads = none.seasonPaths = none.seasonRoofs = false;
    none.seasonSnowdrifts = none.seasonDriftPosts = none.seasonGrass = false;
    none.seasonRoadSnow = 0;
    none.seasonSnowTone = seasons::kToneWhite;
    CHECK(!trodden::cellUse(none).any());
    const auto with = [&](auto part) {
        EffectSettings e = none;
        part(e);
        return trodden::cellUse(e);
    };
    CHECK(with([](EffectSettings& e) { e.seasonRoads = true; }).winter);
    CHECK(with([](EffectSettings& e) { e.seasonPaths = true; }).winter);
    CHECK(with([](EffectSettings& e) { e.seasonRoofs = true; }).winter);
    CHECK(with([](EffectSettings& e) { e.seasonSnowTone = seasons::kToneSoft; }).winter);
    const trodden::CellUse drifts = with([](EffectSettings& e) { e.seasonRoadSnow = 1; });
    CHECK(drifts.winter && drifts.drifts);
    CHECK(with([](EffectSettings& e) { e.seasonSnowdrifts = true; }).drifts);
    CHECK(with([](EffectSettings& e) { e.seasonDriftPosts = true; }).drifts);
    const trodden::CellUse meadow = with([](EffectSettings& e) { e.seasonGrass = true; });
    CHECK(meadow.meadow && !meadow.winter && meadow.any());
    const trodden::CellUse noSnow = with([](EffectSettings& e) { e.seasonRoads = true, e.seasonSnow = false; });
    CHECK(!noSnow.any());
    const trodden::CellUse noYear = with([](EffectSettings& e) {
        e.seasonRoads = e.seasonGrass = e.seasonSnowdrifts = true;
        e.seasons = false;
    });
    CHECK(!noYear.any());
    CHECK(with([](EffectSettings& e) { e.troddenPaths = true, e.seasons = false; }).paths);
    CHECK(with([](EffectSettings& e) { e.troddenGrass = true, e.seasons = false; }).paths);
}

TEST(trodden_paths_none_without_two_warps) {
    const walkpath::Cells c = open(20, 20);
    const trodden::Mask none = trodden::build(c, {});
    CHECK(none.w == 20 && none.h == 20 && none.tread.size() == size_t(400));
    CHECK(std::all_of(none.tread.begin(), none.tread.end(), [](uint8_t t) { return t == 0; }));
    const trodden::Mask one = trodden::build(c, {{3, 3}});
    CHECK(std::all_of(one.tread.begin(), one.tread.end(), [](uint8_t t) { return t == 0; }));
    // two warps side by side are one way off the map, not a path
    const trodden::Mask close = trodden::build(c, {{3, 3}, {5, 4}});
    CHECK(std::all_of(close.tread.begin(), close.tread.end(), [](uint8_t t) { return t == 0; }));
    CHECK_EQ(int(none.at(-1, 0)), 0);  // off the map
}

TEST(trodden_paths_join_two_warps_across_a_field) {
    const trodden::Mask m = trodden::build(open(40, 40), {{20, 2}, {20, 37}});
    for (int y = 4; y <= 35; ++y) CHECK(rowMost(m, y, 17, 23) >= 128);  // trodden all the way along
    CHECK_EQ(rowMost(m, 20, 0, 12), 0);                                 // the field off it as it was
    CHECK_EQ(rowMost(m, 20, 28, 39), 0);
    CHECK(m.at(20, 20) > m.at(22, 20) && m.at(22, 20) > m.at(24, 20));  // soft to its sides
}

TEST(trodden_paths_go_round_a_wall) {
    walkpath::Cells c = open(40, 40);
    for (int x = 5; x <= 34; ++x) c.walk[size_t(20) * 40 + size_t(x)] = 0;  // a wall across, open at both ends
    const trodden::Mask m = trodden::build(c, {{20, 2}, {20, 37}});
    CHECK_EQ(int(m.at(20, 20)), 0);  // not over the wall's middle
    CHECK(rowMost(m, 20, 0, 4) >= 128 || rowMost(m, 20, 35, 39) >= 128);  // round one of its ends
}

TEST(trodden_paths_skip_a_warp_one_cannot_reach) {
    walkpath::Cells c = open(40, 40);
    for (int x = 0; x < 40; ++x) c.walk[size_t(30) * 40 + size_t(x)] = 0;  // the north cut off
    const trodden::Mask m = trodden::build(c, {{5, 5}, {34, 5}, {20, 36}});
    CHECK(rowMost(m, 5, 10, 29) >= 128);  // the two in the south joined
    CHECK_EQ(rowMost(m, 34, 0, 39), 0);   // none toward the north's
}

TEST(trodden_paths_fork_fainter_than_their_trunk) {
    // one warp in the south, two a little apart in the north: the ways join into a trunk that forks near them
    const trodden::Mask m = trodden::build(open(40, 40), {{20, 2}, {15, 37}, {25, 37}});
    const int trunk = rowMost(m, 12, 0, 39), branch = rowMost(m, 33, 0, 39);
    CHECK(trunk > branch);
    CHECK(branch >= 100);  // the branches still trodden
    int lines = 0;         // one path along the trunk's row, not two side by side
    for (int x = 1; x < 39; ++x)
        if (m.at(x, 12) >= 128 && m.at(x - 1, 12) < 128) ++lines;
    CHECK_EQ(lines, 1);
}

TEST(trodden_paths_keep_to_a_painted_road) {
    // a sand road bends away north and back; the straight way across the grass a little shorter, the road's cheaper
    const walkpath::Cells c = open(60, 40);
    std::vector<uint8_t> road(size_t(60) * 40, 0);
    const auto lay = [&](int x0, int y0, int x1, int y1) {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) road[size_t(y) * 60 + size_t(x)] = 1;
    };
    lay(4, 19, 6, 27);    // up from the west warp
    lay(4, 25, 55, 27);   // along the north
    lay(53, 19, 55, 27);  // down to the east warp
    const trodden::Mask m = trodden::build(c, {{5, 20}, {54, 20}}, road);
    CHECK(std::max({m.at(30, 25), m.at(30, 26), m.at(30, 27)}) >= 128);  // along the road, somewhere on its width
    CHECK_EQ(rowMost(m, 20, 15, 45), 0);  // not across the grass
    const trodden::Mask grass = trodden::build(c, {{5, 20}, {54, 20}});
    CHECK(rowMost(grass, 20, 15, 45) >= 128);  // with no road known: straight across
}

TEST(trodden_paths_wind_across_an_open_field) {
    const trodden::Mask m = trodden::build(open(100, 80), {{3, 40}, {96, 40}});
    int most = 0;  // the farthest the path's middle strays from the straight line
    for (int x = 8; x <= 91; ++x) {
        int at = -1, best = 0;
        for (int y = 0; y < 80; ++y)
            if (m.at(x, y) > best) best = m.at(x, y), at = y;
        CHECK(at >= 0);
        most = std::max(most, std::abs(at - 40));
    }
    CHECK(most >= 2);  // not a ruler's line
    CHECK(most <= 10);  // nor a wander off
    CHECK(trodden::build(open(100, 80), {{3, 40}, {96, 40}}).tread == m.tread);  // the same each time
}

namespace {

trodden::Mask made(int w, int h, uint8_t fill) {
    trodden::Mask m;
    m.w = w;
    m.h = h;
    m.tread.assign(size_t(w) * size_t(h), fill);
    return m;
}

}  // namespace

TEST(trodden_paths_read_at_the_games_world_places) {
    trodden::Mask m = made(10, 6, 0);
    m.tread[size_t(2) * 10 + 4] = 255;  // the cell (4, 2)
    // a cell's middle in the world: ((x + 0.5) - w / 2) * 5, ((y + 0.5) - h / 2) * 5
    CHECK(std::fabs((trodden::treadAt(m, -2.5f, -2.5f)) - (1.0f)) < 1e-4f);
    CHECK(std::fabs((trodden::treadAt(m, 0.0f, -2.5f)) - (0.5f)) < 1e-4f);  // half way to (5, 2)
    CHECK(std::fabs((trodden::treadAt(m, 20.0f, 10.0f)) - (0.0f)) < 1e-4f);
    CHECK(std::fabs((trodden::treadAt(m, -500.0f, 0.0f)) - (0.0f)) < 1e-4f);  // off the map
    CHECK(std::fabs((trodden::treadAt(trodden::Mask{}, 0.0f, 0.0f)) - (0.0f)) < 1e-4f);
}

TEST(trodden_paths_thin_the_grass_unevenly_at_their_edge) {
    CHECK(trodden::thinned(made(40, 40, 255), 3.0f, 7.0f));    // the path's middle: bare
    CHECK(!trodden::thinned(made(40, 40, 0), 3.0f, 7.0f));     // off it: as it grew
    const trodden::Mask edge = made(40, 40, 140);              // 0.55: about its edge
    int bare = 0, total = 0;
    for (int z = -90; z < 90; z += 10)
        for (int x = -90; x < 90; x += 10, ++total) bare += trodden::thinned(edge, float(x) + 5.0f, float(z) + 5.0f);
    CHECK(bare > total / 6 && bare < total * 5 / 6);  // some cells bare, some not
}

TEST(trodden_paths_give_the_card_the_tread_and_the_grounds_height) {
    trodden::Mask m = made(2, 1, 0);
    m.tread[1] = 255;
    groundway::Heights h;
    h.w = 2;
    h.h = 1;
    h.corners = {1, 2, 3, 4, -10, -10, -10, -10};
    const std::vector<float> t = trodden::texels(m, h);
    CHECK_EQ(t.size(), size_t(4));
    CHECK(std::fabs((t[0]) - (0.0f)) < 1e-6f);
    CHECK(std::fabs((t[1]) - (2.5f)) < 1e-6f);  // the corners' mean
    CHECK(std::fabs((t[2]) - (1.0f)) < 1e-6f);
    CHECK(std::fabs((t[3]) - (-10.0f)) < 1e-6f);
    groundway::Heights other;
    other.w = 3;
    other.h = 1;
    other.corners.assign(12, 0.0f);
    CHECK(trodden::texels(m, other).empty());  // another map's
}

namespace {

// the map's cells as the card reads them (ground_life_ps's waysAt, roadSoftAt): their texels in tex1
struct Mark {
    float tread = 0.0f;
    bool road = false;
    float soft = 0.0f;    // the painted roads' soft edge there
    float height = 0.0f;  // the ground's
};
std::vector<Mark> readBack(const std::vector<float>& texels, int w, int h) {
    hlsl::Shader s;
    s.sourceClamp = {float(w), float(h), 0.0f, 0.0f};
    s.tex1.make(w, h);
    for (size_t i = 0; i * 2 < texels.size(); ++i) s.tex1.texels[i] = {texels[i * 2], texels[i * 2 + 1], 0.0f, 0.0f};
    std::vector<Mark> out;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const hlsl::float2 cell{float(x), float(y)};
            const hlsl::float4 here = s.waysAt(cell);
            CHECK(here.w == 1.0f && (here.y == 0.0f || here.y == 1.0f));
            out.push_back({here.x, here.y == 1.0f, s.roadSoftAt(cell), here.z});
        }
    return out;
}

// a map of `w` x `h` cells, flat, its painted roads `road` (1 a road)
std::vector<Mark> marksOf(int w, int h, const std::vector<uint8_t>& road) {
    groundway::Heights g;
    g.w = w;
    g.h = h;
    g.corners.assign(size_t(w) * size_t(h) * 4, 0.0f);
    return readBack(trodden::texels(made(w, h, 0), g, road), w, h);
}

}  // namespace

// 3.0.25-beta.4 (the owner 9.12 «делай все» - the seasons page's 2: the roads under trodden snow): a road the map's
// makers painted (its ground's texture not green) marked on its texel - its tread + 2 (ground_life_ps takes each
// texel's apart before it blends them)
TEST(trodden_paths_mark_the_painted_roads_on_the_card) {
    trodden::Mask m = made(2, 1, 0);
    m.tread[1] = 255;
    groundway::Heights h;
    h.w = 2;
    h.h = 1;
    h.corners = {1, 2, 3, 4, -10, -10, -10, -10};
    const std::vector<float> t = trodden::texels(m, h, {1, 0});
    CHECK_EQ(t.size(), size_t(4));
    const std::vector<Mark> k = readBack(t, 2, 1);
    CHECK(k[0].road && std::fabs(k[0].tread) < 1e-6f && std::fabs(k[0].height - 2.5f) < 1e-6f);  // a road, no tread
    CHECK(!k[1].road && std::fabs(k[1].tread - 1.0f) < 1e-6f && k[1].height == -10.0f);          // trodden, not a road
    const std::vector<float> none = trodden::texels(m, h, {1, 0, 1});  // another size: no roads known
    CHECK(std::fabs(none[0] - 0.0f) < 1e-6f && std::fabs(none[2] - 1.0f) < 1e-6f);
}

// 3.0.25-beta.17 (the desktop check of .16, 10.12: the field road's edge still in its tiles' steps - the packed snow
// cut where the painted ground turns green, a tile's square at a time): each texel carries its painted road's soft
// edge - the roads' cells blurred kRoadSoft cells about - and the shaders pack the snow where it passes kRoadLevel
TEST(trodden_paths_soften_the_painted_roads_edge) {
    const int w = 24, h = 24;
    std::vector<uint8_t> road(size_t(w) * size_t(h), 0);
    for (int y = 0; y < h; ++y)
        for (int x = 9; x < 15; ++x) road[size_t(y * w + x)] = 1;  // 6 cells wide, north to south
    const std::vector<Mark> k = marksOf(w, h, road);
    auto at = [&](int x, int y) { return k[size_t(y * w + x)]; };
    CHECK(at(12, 12).road && at(12, 12).soft > 0.95f);  // its middle
    CHECK(!at(2, 12).road && at(2, 12).soft < 0.02f);   // well off it
    CHECK(at(9, 12).soft > trodden::kRoadLevel);        // its edge's cells over the level, the next under it
    CHECK(at(8, 12).soft < trodden::kRoadLevel);
    CHECK(at(7, 12).soft < at(8, 12).soft && at(8, 12).soft < at(9, 12).soft);  // falling off outward
    CHECK(std::fabs(at(8, 12).soft - at(15, 12).soft) < 0.01f);                // as much on both sides
}

// a road stepping a tile (2 cells) aside every 3 tiles, as the fields' are painted: no cell's soft edge a jump from
// its neighbour's (the painted mark's 0 to 1) - the steps' corners rounded, not squares
TEST(trodden_paths_round_the_painted_roads_steps) {
    const int w = 48, h = 40;
    std::vector<uint8_t> road(size_t(w) * size_t(h), 0);
    for (int x = 0; x < w; ++x)
        for (int y = 6 + (x / 6) * 2; y < 12 + (x / 6) * 2 && y < h; ++y) road[size_t(y * w + x)] = 1;
    const std::vector<Mark> k = marksOf(w, h, road);
    float most = 0.0f;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float here = k[size_t(y * w + x)].soft;
            if (x + 1 < w) most = std::max(most, std::fabs(k[size_t(y * w + x + 1)].soft - here));
            if (y + 1 < h) most = std::max(most, std::fabs(k[size_t((y + 1) * w + x)].soft - here));
        }
    CHECK(most < 0.36f);
    CHECK(most > 0.2f);  // still a road's edge, not a haze
}

// a road a tile wide (2 cells) whole along its length: its middle well over the level (the snow packed all along it,
// not in pieces), two cells off it under
// 3.0.27-beta.51 (F95, prt_fild01 and most fields: a grey-blue band dead straight along the map's edge - their files'
// last row and column walked and black): over the last kRoadEnd cells before the map's edge a road fades into the
// snow - the neighbours beyond have none known, theirs lies fresh (it was as strong at the edge as along its middle)
// 3.0.27-beta.53 (F105): the share itself faded there, and where it passed kRoadLevel the shaders drew a sunk road's
// side - along the whole edge of 20 towns, all of whose ground is streets (Veins, Morroc, Alberta: 396 of Veins' 400
// cells a side). The share runs on to the edge as it is kRoadFrame cells in, the frame's own cells none; the look fades
// (groundway::awayFromEdge)
TEST(trodden_paths_keep_a_narrow_road_to_the_maps_edge) {
    const int w = 24, h = 24;
    std::vector<uint8_t> road(size_t(w) * size_t(h), 0);
    for (int y = 0; y < h; ++y) {
        road[size_t(y * w + 11)] = road[size_t(y * w + 12)] = 1;
        for (int x = 0; x < 2; ++x) road[size_t(y * w + x)] = 1;  // the west edge's: the files' frame
    }
    const std::vector<Mark> k = marksOf(w, h, road);
    auto at = [&](int x, int y) { return k[size_t(y * w + x)]; };
    CHECK(at(11, 12).soft > trodden::kRoadLevel + 0.1f);
    CHECK(at(9, 12).soft < trodden::kRoadLevel);
    for (int x = 0; x < 4; ++x) CHECK(at(x, 12).soft < 0.05f);  // the frame's: no snow packed there
    // no side of a road across it by the map's edges: as much of it there as in its middle
    for (int y = 0; y < h; ++y)
        for (int x = 9; x <= 14; ++x) CHECK(std::fabs(at(x, y).soft - at(x, 12).soft) < 0.01f);
}

// a town's ground is streets whole, to its edges: no side of a road anywhere; a map narrower than two frames too
TEST(trodden_paths_a_towns_streets_have_no_side_by_its_edge) {
    for (const auto& [w, h] : {std::pair{24, 24}, {5, 24}, {1, 1}}) {
        const std::vector<uint8_t> road(size_t(w) * size_t(h), 1);
        for (const Mark& k : marksOf(w, h, road)) CHECK(k.soft > 0.99f);
    }
}

// 3.0.27-beta.53 (F105): Alberta's frame is six .gat cells of black nobody walks, Geffen's and Umbala's four - a
// town's ground taken as streets whole, a road's side ran along the land beside them on every edge: the frame is no
// street, its corners too. Before a street that ends at it the street goes on to the edge; a bare land out to the
// edge (Morroc's sand) stays as it was
TEST(trodden_paths_a_towns_frame_is_no_street) {
    const int w = 40, h = 40, frame = 6;
    walkpath::Cells cells;
    cells.w = w;
    cells.h = h;
    cells.walk.assign(size_t(w) * size_t(h), 1);
    std::vector<uint8_t> bare(size_t(w) * size_t(h), 0);
    auto at = [&](int x, int y) { return size_t(y) * size_t(w) + size_t(x); };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (std::min({x, y, w - 1 - x, h - 1 - y}) < frame) bare[at(x, y)] = 1, cells.walk[at(x, y)] = 0;
    for (int x = 0; x < w; ++x) bare[at(x, h - 1)] = 0;  // the outermost row without ground of its own (Geffen's)
    for (int y = 0; y < h; ++y) cells.walk[at(w - 1, y)] = 1;  // the outermost column walked (Umbala's, Amatsu's)
    for (int y = frame; y < 20; ++y) bare[at(18, y)] = bare[at(19, y)] = 1;  // a street to the south edge
    const std::vector<uint8_t> road = trodden::paintedRoads(bare, cells, true);
    CHECK_EQ(road.size(), bare.size());
    size_t left = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) left += (x < 18 || x > 19) ? road[at(x, y)] : 0;
    CHECK_EQ(left, size_t(0));
    for (int y = 0; y < 20; ++y) CHECK(road[at(18, y)] == 1 && road[at(19, y)] == 1);
    // the sand round a desert town, nobody walking on it either
    std::vector<uint8_t> sand(size_t(w) * size_t(h), 1);
    CHECK(trodden::paintedRoads(sand, cells, true) == sand);
}

// 3.0.27-beta.51 (F95, the winter check of 22.12: El Mes Plateau, Einbroch's and Rachel's fields all «road» - 0.9 of
// their walked ground is rock and sand - under a grey packed snow with dark specks, cut straight along the map's edge):
// a field most of whose walked ground is bare has no painted roads - the land itself is bare; a town's streets as they
// were
TEST(trodden_paths_no_roads_on_a_bare_land) {
    const int w = 20, h = 20;
    walkpath::Cells cells;
    cells.w = w;
    cells.h = h;
    cells.walk.assign(size_t(w) * size_t(h), 1);
    std::vector<uint8_t> bare(size_t(w) * size_t(h), 1);
    for (int i = 0; i < w * 4; ++i) bare[size_t(i)] = 0;  // a fifth of it green
    const std::vector<uint8_t> wild = trodden::paintedRoads(bare, cells, false);
    CHECK_EQ(wild.size(), bare.size());  // known: none
    CHECK_EQ(std::count(wild.begin(), wild.end(), uint8_t(1)), 0);
    CHECK(trodden::paintedRoads(bare, cells, true) == bare);
    // a road across a green field - its walked cells a road
    std::vector<uint8_t> road(size_t(w) * size_t(h), 0);
    for (int y = 0; y < h; ++y)
        for (int x = 8; x < 12; ++x) road[size_t(y * w + x)] = 1;
    CHECK(trodden::paintedRoads(road, cells, false) == road);
    CHECK(trodden::paintedRoads({1, 0}, cells, false).empty());  // another size: none known
}

// in the wild a road is what one walks on: the rock of the cliffs beside it is none (their snow lay packed, the rock
// through it in specks); a post, a rock or a cart on the road leaves no hole in it
TEST(trodden_paths_a_road_is_walked) {
    const int w = 24, h = 24;
    walkpath::Cells cells;
    cells.w = w;
    cells.h = h;
    cells.walk.assign(size_t(w) * size_t(h), 1);
    std::vector<uint8_t> bare(size_t(w) * size_t(h), 0);
    const auto at = [&](int x, int y) { return size_t(y * w + x); };
    for (int y = 0; y < h; ++y) {
        for (int x = 4; x < 10; ++x) bare[at(x, y)] = 1;                             // the road
        for (int x = 10; x < 14; ++x) bare[at(x, y)] = 1, cells.walk[at(x, y)] = 0;  // the cliff's rock by it
    }
    cells.walk[at(6, 6)] = 0;                                                         // a post
    for (int y = 14; y < 16; ++y) for (int x = 6; x < 8; ++x) cells.walk[at(x, y)] = 0;  // a cart, 2 x 2
    const std::vector<uint8_t> road = trodden::paintedRoads(bare, cells, false);
    for (int y = 0; y < h; ++y) {
        for (int x = 4; x < 10; ++x) CHECK_EQ(int(road[at(x, y)]), 1);
        for (int x = 10; x < 14; ++x) CHECK_EQ(int(road[at(x, y)]), 0);
        CHECK_EQ(int(road[at(2, y)]), 0);
    }
    CHECK(trodden::paintedRoads(bare, cells, true) == bare);  // a town's paving under its houses and stalls as it was
}

// the texel's own mark (+ 2: a cell not green, no winter's straw there) as it was, its soft edge by the roads alone
TEST(trodden_paths_mark_the_bare_soften_the_roads) {
    const trodden::Mask m = made(12, 1, 0);
    groundway::Heights g;
    g.w = 12;
    g.h = 1;
    g.corners.assign(48, 0.0f);
    const std::vector<uint8_t> bare(12, 1), none(12, 0);
    const std::vector<float> t = trodden::texels(m, g, bare, &none);
    for (const Mark& k : readBack(t, 12, 1)) CHECK(k.road && k.soft < 1e-6f);
    CHECK(trodden::texels(m, g, bare) == trodden::texels(m, g, bare, &bare));
}

// 3.0.25-beta.15 (the owner 10.12 «при загрузке кстати более белее и потом становится серее»): the map's cells reach
// the card 2-3.5 s after its world shows (MapWorld's bare cells waited for) - the ways they bring (the winter's roads
// packed, the roofs, the paths) eased in from the first frame they are there, not at once; gone with them (a map
// loaded anew), eased in again
TEST(trodden_ways_eased_in_after_the_cells) {
    CHECK(trodden::waysIn(0.0) == 0.0f);
    CHECK(trodden::waysIn(-1.0) == 0.0f);
    CHECK(trodden::waysIn(double(trodden::kWaysEase)) == 1.0f);
    CHECK(trodden::waysIn(100.0) == 1.0f);
    const float half = trodden::waysIn(double(trodden::kWaysEase) / 2.0);
    CHECK(half > 0.3f && half < 0.7f);
    CHECK(trodden::kWaysEase >= 1.0f && trodden::kWaysEase <= 3.0f);
    trodden::WaysClock clock;
    CHECK(clock.at(false, 10.0) == 0.0f);  // no cells yet
    CHECK(clock.at(true, 10.5) == 0.0f);   // the first frame with them
    const float mid = clock.at(true, 10.5 + double(trodden::kWaysEase) / 2.0);
    CHECK(mid > 0.3f && mid < 0.7f);
    CHECK(clock.at(true, 30.0) == 1.0f);
    CHECK(clock.at(false, 31.0) == 0.0f);  // the map loaded anew: its cells gone
    CHECK(clock.at(true, 33.0) == 0.0f);   // and eased in again from their coming
    CHECK(clock.at(true, 33.0 + double(trodden::kWaysEase)) == 1.0f);
}

// 3.0.25-beta.15: the log's «the cells came N s after the map showed» - once, at their coming
TEST(trodden_ways_clock_tells_how_late_the_cells_came) {
    trodden::WaysClock clock;
    clock.at(false, 100.0);  // the map's first frame, no cells
    clock.at(false, 101.0);
    CHECK(!clock.cameNow);
    clock.at(true, 102.8);  // they come
    CHECK(clock.cameNow);
    CHECK(std::fabs(clock.cameAfter - 2.8) < 1e-9);
    clock.at(true, 103.0);
    CHECK(!clock.cameNow);  // told once
    clock.at(false, 200.0);  // a map loaded anew
    clock.at(false, 202.0);
    clock.at(true, 203.5);
    CHECK(clock.cameNow);
    CHECK(std::fabs(clock.cameAfter - 3.5) < 1e-9);
}
