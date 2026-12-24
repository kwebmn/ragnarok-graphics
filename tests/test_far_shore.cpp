// 3.0.27-beta.58 (F33; gef_fild13's north east from the air: dark notches along the next maps' shores; moc_fild17's
// far lake full of dark holes): a next map's water on over the land drawn under its level (core/far_shore)
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <utility>
#include <vector>

#include "core/far_shore.hpp"
#include "core/near_ring.hpp"
#include "core/outskirts.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

using Heights = std::function<float(int, int)>;  // at a corner, up along -y

gnd::Ground groundWith(int width, int height, const Heights& at) {
    gnd::Ground g;
    g.width = width, g.height = height, g.zoom = 10.0f;
    g.textures = {"grass.bmp"};
    g.lightmaps.push_back(gnd::Lightmap{});
    gnd::Surface s;
    s.texture = 0, s.lightmap = 0;
    for (int k = 0; k < 4; ++k) s.u[k] = float(k & 1), s.v[k] = float(k >> 1);
    g.surfaces.push_back(s);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            gnd::Cell c;
            c.top = 0;
            for (int k = 0; k < 4; ++k) c.h[k] = at(x + (k & 1), y + (k >> 1));
            g.cells.push_back(c);
        }
    return g;
}

// a map of 20 x 20 at -20 with a next map of 540 x 200 past its north edge (its last row by ours), its heights `at`
// (in its own corners), its water at 0; the land as it is drawn and the water's cells by the file
struct Scene {
    gnd::Ground ours, next;
    terrain::Mesh land;
    std::vector<farshore::Sheet> sheets;
};
constexpr int kX0 = -190, kY0 = -200, kWide = 540;  // the next map's first cell in ours, its cells across
size_t cellAt(int i, int j) { return size_t(j) * size_t(kWide) + size_t(i); }
Scene sceneOf(const Heights& at) {
    Scene s;
    s.ours = groundWith(20, 20, [](int, int) { return -20.0f; });
    s.next = groundWith(kWide, 200, at);
    outskirts::Options o;
    o.relief = false;
    o.farGround = [&at](int x, int y, outskirts::FarPoint& p) {
        if (x < kX0 || y < kY0 || x > kX0 + kWide || y > kY0 + 200) return false;
        p.height = at(x - kX0, y - kY0), p.share = 1.0f, p.water = 0.0f;
        return true;
    };
    s.land = outskirts::build(s.ours, terrain::lightmapAtlas(s.ours), terrain::Sun{}, o);
    farshore::Sheet w;
    w.x0 = kX0, w.y0 = kY0, w.width = kWide, w.height = 200, w.level = 0.0f;
    w.wet = nearring::wetOf(s.next, 0.0f, 0.0f);
    s.sheets.push_back(w);
    return s;
}

// the drawn land's height at a place in our cells; NaN none
float landAt(const terrain::Mesh& m, const gnd::Ground& g, float px, float py) {
    for (const terrain::Chunk& ch : m.chunks) {
        if (px < float(ch.cellX) || py < float(ch.cellY) || px > float(ch.cellX + outskirts::kChunkCells) ||
            py > float(ch.cellY + outskirts::kChunkCells))
            continue;
        for (uint32_t bi = ch.firstBatch; bi < ch.firstBatch + ch.batchCount; ++bi) {
            const terrain::Batch& b = m.batches[bi];
            if (b.layer != terrain::kGround) continue;
            for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
                float x[3], y[3], h[3];
                for (uint32_t c = 0; c < 3; ++c) {
                    const float* pos = m.vertices[b.firstVertex + m.indices[i + c]].pos;
                    x[c] = pos[0] / g.zoom + 0.5f * float(g.width);
                    y[c] = pos[2] / g.zoom + 0.5f * float(g.height);
                    h[c] = pos[1];
                }
                const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
                if (std::fabs(area) < 1e-3f) continue;
                const float u = ((x[1] - px) * (y[2] - py) - (x[2] - px) * (y[1] - py)) / area;
                const float v = ((x[2] - px) * (y[0] - py) - (x[0] - px) * (y[2] - py)) / area;
                if (u >= -1e-4f && v >= -1e-4f && u + v <= 1.0001f)
                    return u * h[0] + v * h[1] + (1.0f - u - v) * h[2];
            }
        }
    }
    return std::numeric_limits<float>::quiet_NaN();
}

// the sides of a sheet's cells within [xa, xb) x [ya, yb) of our cells ending over land over a quarter under it
int hangingSides(const Scene& s, int xa, int xb, int ya, int yb) {
    const farshore::Sheet& w = s.sheets[0];
    const auto wet = [&w](int x, int y) {
        const int i = x - w.x0, j = y - w.y0;
        return i >= 0 && j >= 0 && i < w.width && j < w.height && w.wet[size_t(j) * size_t(w.width) + size_t(i)];
    };
    int sides = 0;
    for (int y = ya; y < yb; ++y)
        for (int x = xa; x < xb; ++x)
            for (int d = 0; d < 4 && wet(x, y); ++d) {
                const int nx = x + (d == 0) - (d == 1), ny = y + (d == 2) - (d == 3);
                if (wet(nx, ny)) continue;
                const float h = landAt(s.land, s.ours, 0.5f * float(x + nx + 1), 0.5f * float(y + ny + 1));
                sides += h > w.level + 0.25f ? 1 : 0;
            }
    return sides;
}

}  // namespace

// a lake of 12 deep, its bank 30 over it on a slant, rocks of two cells on its bed the land's wider quads do not
// have: the sheet by the file's cells hung over the land beside the bank and round the rocks
TEST(far_shore_a_sheet_goes_on_to_the_shore_drawn) {
    Scene s = sceneOf([](int x, int y) {
        if (float(y) < 60.0f + 0.4f * float(x)) return -30.0f;
        return x % 11 < 3 && y % 13 < 3 ? -4.0f : 12.0f;  // the rocks
    });
    const size_t before = size_t(std::count(s.sheets[0].wet.begin(), s.sheets[0].wet.end(), uint8_t(1)));
    CHECK(hangingSides(s, -110, 130, -190, -20) > 200);
    const size_t grown = farshore::grow(s.sheets, s.ours, s.land, 0, {});
    CHECK(grown > 500);
    CHECK_EQ(size_t(std::count(s.sheets[0].wet.begin(), s.sheets[0].wet.end(), uint8_t(1))), before + grown);
    CHECK_EQ(hangingSides(s, -110, 130, -190, -20), 0);
    // and none of it on dry land: each grown cell's land has a corner under the level
    const std::vector<uint8_t> file = nearring::wetOf(s.next, 0.0f, 0.0f);
    int dry = 0;
    for (int j = 20; j < 180; ++j)
        for (int i = 80; i < 320; ++i) {
            const size_t at = cellAt(i, j);
            if (!s.sheets[0].wet[at] || file[at]) continue;
            bool under = false;
            for (int k = 0; k < 4; ++k)
                under |= landAt(s.land, s.ours, float(kX0 + i + (k & 1)), float(kY0 + j + (k >> 1))) > 0.0f;
            dry += under ? 0 : 1;
        }
    CHECK_EQ(dry, 0);
}

// a hollow under the water's level beside it (no water in the file: a chasm, a dry bed) stays dry but for as many
// cells as a quad there is wide
TEST(far_shore_no_further_than_a_quad) {
    Scene s = sceneOf([](int, int) { return 12.0f; });
    farshore::Sheet& w = s.sheets[0];
    std::fill(w.wet.begin(), w.wet.end(), uint8_t(0));
    for (int i = 0; i < kWide; ++i) w.wet[cellAt(i, 152)] = 1;  // one row of it, in the middle of a chunk
    CHECK(farshore::grow(s.sheets, s.ours, s.land, 0, {}) > 0);
    const int C = outskirts::kChunkCells;
    const auto chunk = [C](int v) { return (v >= 0 ? v / C : -((C - 1 - v) / C)) * C; };
    for (const auto& [i, wide] : {std::pair<int, int>{195, 2}, {400, 4}, {420, 8}, {515, 16}}) {
        CHECK_EQ(outskirts::quadStepOf(20, 20, outskirts::kRing, chunk(kX0 + i), chunk(kY0 + 152)), wide);
        int rows = 0;
        for (int j = 0; j < 200; ++j) rows += w.wet[cellAt(i, j)];
        CHECK_EQ(rows, 1 + 2 * wide);
    }
}

// neither over the sea's frame, nor another map's sheet, nor past its own map
TEST(far_shore_over_no_other_water) {
    Scene s = sceneOf([](int, int) { return 12.0f; });
    farshore::Sheet& w = s.sheets[0];
    std::fill(w.wet.begin(), w.wet.end(), uint8_t(0));
    for (int j = 0; j < 200; ++j) w.wet[cellAt(200, j)] = 1;  // a column of it
    farshore::Sheet other = w;  // another map from its column 203 on, its own column of water by its edge
    other.x0 = kX0 + 203, other.width = 197, other.level = 2.0f;
    other.wet.assign(size_t(197) * 200, 0);
    for (int j = 0; j < 200; ++j) other.wet[size_t(j) * 197] = 1;
    s.sheets.push_back(other);
    // the frame over the column 198 (two triangles)
    const float x0 = (float(kX0 + 198) - 10.0f) * 10.0f, z0 = (float(kY0) - 10.0f) * 10.0f;
    const float x1 = x0 + 10.0f, z1 = z0 + 2000.0f;
    const std::vector<float> frame = {x0, 1.0f, z0, x1, 1.0f, z0, x0, 1.0f, z1,
                                      x1, 1.0f, z0, x1, 1.0f, z1, x0, 1.0f, z1};
    CHECK(farshore::grow(s.sheets, s.ours, s.land, 0, frame) > 0);
    int overFrame = 0, twice = 0, between = 0;
    for (int j = 1; j < 160; ++j) {  // over quads of 2 cells and more (one a cell by our map)
        overFrame += s.sheets[0].wet[cellAt(198, j)];
        CHECK(s.sheets[0].wet[cellAt(199, j)]);
        for (int i = 201; i < 220; ++i) {
            const bool a = s.sheets[0].wet[cellAt(i, j)];
            const bool b = i >= 203 && s.sheets[1].wet[size_t(j) * 197 + size_t(i - 203)];
            twice += a && b ? 1 : 0;
            if (i < 203) between += a ? 1 : 0;
        }
    }
    CHECK_EQ(overFrame, 0);
    CHECK_EQ(twice, 0);
    CHECK_EQ(between, 2 * 159);  // the other's map begins past them: the first's alone
    // no land there: nothing grown
    Scene bare = sceneOf([](int, int) { return 12.0f; });
    const std::vector<uint8_t> was = bare.sheets[0].wet;
    CHECK_EQ(farshore::grow(bare.sheets, bare.ours, terrain::Mesh{}, 0, {}), size_t(0));
    CHECK(bare.sheets[0].wet == was);
    std::vector<farshore::Sheet> none;
    CHECK_EQ(farshore::grow(none, bare.ours, bare.land, 0, {}), size_t(0));
}

// 3.0.27-beta.58 (TestHD 23.12 from Gonryun and Yuno: plates of water in the sky - the next maps', 47675 cells of it
// round the three maps with no land past their edges; past the land's reach on 166 more): water on the land's cells
// alone, none where no land is drawn at all
TEST(far_shore_no_water_where_no_land_is_drawn) {
    Scene s = sceneOf([](int, int) { return 12.0f; });  // all of it under its water
    const farshore::Sheet was = s.sheets[0];
    const size_t cut = farshore::cut(s.sheets, s.ours, s.land, 0);
    const farshore::Sheet& w = s.sheets[0];
    size_t gone = 0, wrong = 0;
    for (int j = 0; j < 200; j += 3)
        for (int i = 0; i < kWide; i += 5) {
            const bool on = std::isfinite(landAt(s.land, s.ours, float(kX0 + i) + 0.5f, float(kY0 + j) + 0.5f));
            wrong += (w.wet[cellAt(i, j)] != 0) != on ? 1 : 0;
            gone += on ? 0 : 1;
        }
    CHECK_EQ(wrong, size_t(0));
    CHECK(gone > 0 && gone < 67 * 108 / 2);  // the land's reach is a round one: its far corner's cells
    CHECK_EQ(cut, size_t(std::count(was.wet.begin(), was.wet.end(), uint8_t(1)) -
                         std::count(w.wet.begin(), w.wet.end(), uint8_t(1))));
    CHECK(w.wet[cellAt(200, 199)] && w.wet[cellAt(200, 100)] && !w.wet[cellAt(kWide - 1, 0)]);
    CHECK_EQ(farshore::cut(s.sheets, s.ours, s.land, 0), size_t(0));  // nothing left to take
    // a map in the sky: no land past its edges, none of the water
    s.sheets[0] = was;
    CHECK_EQ(farshore::cut(s.sheets, s.ours, terrain::Mesh{}, 0), size_t(kWide * 200));
    CHECK(std::count(s.sheets[0].wet.begin(), s.sheets[0].wet.end(), uint8_t(1)) == 0);
    std::vector<farshore::Sheet> none;
    CHECK_EQ(farshore::cut(none, s.ours, s.land, 0), size_t(0));
}

namespace {

farshore::Sheet sheetAt(int x0, int y0, int width, int height, float level) {
    farshore::Sheet w;
    w.x0 = x0, w.y0 = y0, w.width = width, w.height = height, w.level = level;
    w.wet.assign(size_t(width) * size_t(height), 1);
    return w;
}

}  // namespace

namespace {
// a grid of `across` by `down` corners from (x0, y0) on, a water at `level` on it down to a sea at `sea`(y) by the
// column `x0` over kRunOut columns; further in none told
outskirts::Runs runsFrom(int x0, int y0, int across, int down, float level, const std::function<float(int)>& sea) {
    outskirts::Runs r;
    r.x0 = x0, r.y0 = y0, r.across = across, r.down = down;
    for (int y = 0; y < down; ++y)
        for (int x = 0; x < across; ++x) {
            const float t = float(x) / float(outskirts::kRunOut), part = t * t * (3.0f - 2.0f * t);
            r.top.push_back(t < 1.0f ? sea(y0 + y) + (level - sea(y0 + y)) * part : std::nanf(""));
        }
    return r;
}
}  // namespace

// 3.0.27-beta.59 (F137; yuno_fild11's south east: the next map's river ended 37-43 over the sea past it, a plate of
// water in the air over the dark mouth): the sheet's corners by the very field its ground is laid by
TEST(far_shore_a_river_runs_down_to_the_sea_past_it) {
    const auto sea = [](int y) { return float(y) / 8.0f; };
    std::vector<farshore::Sheet> sheets = {sheetAt(30, 0, 100, 64, -50.0f)};
    const outskirts::Runs runs = runsFrom(30, -10, 40, 90, -50.0f, sea);
    CHECK(farshore::runOut(sheets, runs) > 0);
    const farshore::Sheet& w = sheets[0];
    CHECK_EQ(w.top.size(), size_t(101) * 65);
    if (w.top.size() != size_t(101) * 65) return;
    const auto top = [&w](int i, int j) { return w.top[size_t(j) * 101 + size_t(i)]; };
    int off = 0, moved = 0;
    for (int j = 0; j <= 64; ++j)
        for (int i = 0; i <= 100; ++i) {
            off += std::fabs(top(i, j) - runs.at(30 + i, j, -50.0f)) > 0.001f ? 1 : 0;
            if (i >= outskirts::kRunOut) moved += std::fabs(top(i, j) + 50.0f) > 0.001f ? 1 : 0;
        }
    CHECK_EQ(off, 0);
    CHECK_EQ(moved, 0);  // further in level
    CHECK(std::fabs(top(0, 40) - sea(40)) < 0.001f && std::fabs(top(6, 32) - 0.5f * (sea(32) - 50.0f)) < 0.1f);
    // the sea at its own level by it, none by it, or none at all: level, nothing kept
    std::vector<farshore::Sheet> held = {sheetAt(30, 0, 100, 64, -50.0f)};
    CHECK_EQ(farshore::runOut(held, runsFrom(30, -10, 40, 90, -50.0f, [](int) { return -50.0f; })), size_t(0));
    CHECK_EQ(farshore::runOut(held, runsFrom(-70, -10, 40, 90, -50.0f, sea)), size_t(0));
    CHECK_EQ(farshore::runOut(held, {}), size_t(0));
    CHECK(held[0].top.empty());
}

// its mesh: the cells of the run a quad each at their corners' heights, the rest in one piece at the level
TEST(far_shore_the_run_is_drawn) {
    const gnd::Ground ours = groundWith(20, 20, [](int, int) { return -20.0f; });
    const gnd::Ground next = groundWith(64, 64, [](int, int) { return 30.0f; });
    // the map's south-west corner at the cell (40, -22) of ours
    const nearring::Piece p{&next, (40.0f + 32.0f - 10.0f) * 2.0f, (-22.0f + 32.0f - 10.0f) * 2.0f, -50.0f};
    int fx = 0, fy = 0;
    nearring::firstCellOf(ours, p, fx, fy);
    CHECK_EQ(fx, 40);
    CHECK_EQ(fy, -22);
    std::vector<farshore::Sheet> sheets = {sheetAt(40, -22, 64, 64, -50.0f)};
    CHECK(farshore::runOut(sheets, runsFrom(40, -22, 65, 65, -50.0f, [](int) { return 0.0f; })) > 0);
    if (sheets[0].top.size() != size_t(65) * 65) return;
    const terrain::Mesh m = nearring::waterOf(ours, p, 0.0f, sheets[0].wet, sheets[0].top);
    double cells = 0.0;
    int off = 0, wide = 0;
    for (const terrain::Chunk& ch : m.chunks)
        for (uint32_t bi = ch.firstBatch; bi < ch.firstBatch + ch.batchCount; ++bi) {
            const terrain::Batch& b = m.batches[bi];
            for (uint32_t v = b.firstVertex; v + 4 <= b.firstVertex + b.vertexCount; v += 4) {
                const float w = (m.vertices[v + 1].pos[0] - m.vertices[v].pos[0]) / 10.0f;
                const float h = (m.vertices[v + 2].pos[2] - m.vertices[v].pos[2]) / 10.0f;
                cells += double(w) * double(h);
                bool sloped = false;
                for (uint32_t k = 0; k < 4; ++k) {
                    const terrain::Vertex& c = m.vertices[v + k];
                    const int i = int(std::lround(c.pos[0] / 10.0f + 10.0f)) - 40;
                    const int j = int(std::lround(c.pos[2] / 10.0f + 10.0f)) + 22;
                    const float want = sheets[0].top[size_t(j) * 65 + size_t(i)];
                    off += std::fabs(c.pos[1] - want) > 0.01f || std::fabs(c.plain - want) > 0.01f ? 1 : 0;
                    sloped |= std::fabs(want + 50.0f) > 0.01f;
                }
                wide += sloped && (w > 1.01f || h > 1.01f) ? 1 : 0;
            }
        }
    CHECK_EQ(cells, 64.0 * 64.0);
    CHECK_EQ(off, 0);
    CHECK_EQ(wide, 0);
    CHECK(m.vertices.size() / 4 < size_t(64 * (outskirts::kRunOut + 8)));  // not all of it cell by cell
}

// the shore of a run is its own: the land under the map's level but over the water there stays dry
TEST(far_shore_the_run_has_its_own_shore) {
    Scene s = sceneOf([](int, int) { return 5.0f; });  // the land 5 under the map's water at 0
    farshore::Sheet& w = s.sheets[0];
    std::fill(w.wet.begin(), w.wet.end(), uint8_t(0));
    for (int j = 0; j < 200; ++j) w.wet[cellAt(200, j)] = 1;
    std::vector<farshore::Sheet> flat = s.sheets;
    w.top.assign(size_t(kWide + 1) * 201, 10.0f);  // the water 10 lower all over: 5 under the land
    CHECK(farshore::grow(flat, s.ours, s.land, 0, {}) > 0);
    CHECK_EQ(farshore::grow(s.sheets, s.ours, s.land, 0, {}), size_t(0));
    w.top.assign(size_t(kWide + 1) * 201, 3.0f);  // 3 lower: still over the land
    CHECK(farshore::grow(s.sheets, s.ours, s.land, 0, {}) > 0);
}

// 3.0.27-beta.59 (F137; gef_fild01's north west, lighthalzen's river: the next map's dry land laid down to the bed of
// the ring's lake by it, black pits between two waters): over land laid down so as far as it lies under the water;
// over what lies low by itself no further than the quads there are wide
TEST(far_shore_over_land_laid_under_the_rings_water) {
    Scene s = sceneOf([](int, int y) { return y < 112 ? 6.0f : -30.0f; });
    farshore::Sheet& w = s.sheets[0];
    for (int j = 100; j < 200; ++j)
        for (int i = 0; i < kWide; ++i) w.wet[cellAt(i, j)] = 0;  // dry in the file
    const auto rowsAt = [](const farshore::Sheet& of, int i) {
        int rows = 0;
        while (rows < 200 && of.wet[cellAt(i, rows)]) ++rows;
        return rows;
    };
    std::vector<farshore::Sheet> low = s.sheets, laid = s.sheets;
    farshore::grow(low, s.ours, s.land, 0, {});
    farshore::grow(laid, s.ours, s.land, 0, {}, outskirts::kRing, [](int x, int) { return x < 10; });
    CHECK_EQ(rowsAt(low[0], 180), 104);
    CHECK_EQ(rowsAt(laid[0], 180), 112);
    CHECK_EQ(rowsAt(laid[0], 220), 104);  // none laid down there
}
