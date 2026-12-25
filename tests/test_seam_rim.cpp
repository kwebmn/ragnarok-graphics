// The pictures of the cells by a seam of two maps going on over the other one's ground (core/seam_rim.hpp,
// 3.0.27-beta.53, F108).
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>

#include "core/seam_rim.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

constexpr int kWide = 60, kHigh = 40;

// kWide x kHigh cells, a picture for each place by `picture` (its number in rock, grass, sand, BLACK.BMP), each
// corner's place in it its place in the world; owners by `owner` (ours -1). All flat at 0
nearring::Merged ringOf(const std::function<int(int x, int y)>& picture,
                        const std::function<int(int x, int y)>& owner) {
    nearring::Merged m;
    m.g.width = kWide, m.g.height = kHigh, m.g.zoom = 10.0f;
    m.g.textures = {"rock.bmp", "grass.bmp", "sand.bmp", "BLACK.BMP"};
    m.g.lightmaps.resize(kWide);  // a column's each
    m.ox = 0, m.oy = 0, m.ourWidth = kWide, m.ourHeight = kHigh;
    for (int y = 0; y < kHigh; ++y)
        for (int x = 0; x < kWide; ++x) {
            gnd::Surface s;
            s.texture = int16_t(picture(x, y));
            s.lightmap = uint32_t(x);
            for (int k = 0; k < 4; ++k) s.u[k] = float(x + (k & 1)), s.v[k] = float(y + (k >> 1));
            gnd::Cell c;
            for (float& h : c.h) h = 0.0f;
            c.top = int32_t(m.g.surfaces.size());
            m.g.surfaces.push_back(s);
            m.g.cells.push_back(c);
            m.owner.push_back(int16_t(owner(x, y)));
        }
    return m;
}
// each cell a quarter of its picture across and up, as the makers cut theirs: side by side with no seam
nearring::Merged inParts(nearring::Merged m) {
    for (size_t i = 0; i < m.g.cells.size(); ++i) {
        gnd::Surface& s = m.g.surfaces[size_t(m.g.cells[i].top)];
        for (int k = 0; k < 4; ++k)
            s.u[k] = float(int(i) % kWide % 4 + (k & 1)) / 4.0f, s.v[k] = float(int(i) / kWide % 4 + (k >> 1)) / 4.0f;
    }
    return m;
}
nearring::Merged twoMaps() {  // ours in rock up to column 30, a neighbour in grass from it on
    return ringOf([](int x, int) { return x < 30 ? 0 : 1; }, [](int x, int) { return x < 30 ? -1 : 0; });
}

struct Over {  // a cell the rim lies on
    int picture = -1;
    float shows[4] = {}, u[4] = {}, v[4] = {}, height[4] = {}, lm[4][2] = {};
    uint32_t colour[4] = {};
};
// by the cell (its corners in the ground's order)
std::map<std::pair<int, int>, Over> cellsOf(const terrain::Mesh& mesh) {
    std::map<std::pair<int, int>, Over> cells;
    for (const terrain::Chunk& ch : mesh.chunks)
        for (uint32_t bi = ch.firstBatch; bi < ch.firstBatch + ch.batchCount; ++bi) {
            const terrain::Batch& b = mesh.batches[bi];
            CHECK_EQ(int(b.layer), int(terrain::kRim));
            CHECK_EQ(b.vertexCount % 4, 0u);
            CHECK_EQ(b.indexCount, b.vertexCount / 4 * 6);
            for (uint32_t q = 0; q < b.vertexCount / 4; ++q) {
                const terrain::Vertex* v = &mesh.vertices[b.firstVertex + q * 4];
                Over o;
                o.picture = b.texture;
                for (int k = 0; k < 4; ++k) {
                    o.shows[k] = float(v[k].color >> 24) / 255.0f, o.colour[k] = v[k].color & 0xFFFFFFu;
                    o.u[k] = v[k].uv[0], o.v[k] = v[k].uv[1], o.height[k] = v[k].pos[1];
                    std::copy_n(v[k].lm, 2, o.lm[k]);
                    for (int a = 0; a < 3; ++a) CHECK(v[k].pos[a] >= ch.lo[a] && v[k].pos[a] <= ch.hi[a]);
                }
                const uint32_t* i = &mesh.indices[b.firstIndex + q * 6];  // the ring's ground's own two triangles
                const uint32_t f = q * 4;
                CHECK(i[0] == f && i[1] == f + 1 && i[2] == f + 2 && i[3] == f + 1 && i[4] == f + 3 && i[5] == f + 2);
                const std::pair<int, int> at{int(std::lround(v[0].pos[0] / 10.0f + 0.5f * kWide)),
                                             int(std::lround(v[0].pos[2] / 10.0f + 0.5f * kHigh))};
                CHECK(cells.emplace(at, o).second);  // a cell once
            }
        }
    return cells;
}
terrain::Mesh over(const nearring::Merged& m, const seamrim::Options& o = {}) {
    return seamrim::over(m, m.g, terrain::lightmapAtlas(m.g), o);
}

}  // namespace

// ours over the neighbour's ground: each cell of it ours over the seam mirrored - in its picture, on the neighbour's
// corners, in the neighbour's light -, whole at the seam, dying out within the rim's reach; none over ours
TEST(seam_rim_ours_goes_on_over_the_neighbour) {
    nearring::Merged m = twoMaps();
    for (int y = 0; y < kHigh; ++y)  // the neighbour's ground rises by its own from the second column on
        for (int x = 31; x < kWide; ++x) {
            gnd::Cell& c = m.g.cells[size_t(y) * kWide + size_t(x)];
            c.h[1] = c.h[3] = -3.0f * float(x - 30), c.h[0] = c.h[2] = -3.0f * float(x - 31);
        }
    seamrim::Options o;
    o.colour = [](int x, int y, int k) { return 0xFF000000u | uint32_t(x << 16 | y << 8 | k); };
    const terrain::Atlas atlas = terrain::lightmapAtlas(m.g);
    const auto cells = cellsOf(seamrim::over(m, m.g, atlas, o));
    CHECK(cells.size() > size_t(4 * kHigh) && cells.size() < size_t(landrim::kReach * kHigh));
    for (const auto& [at, c] : cells) {
        const auto [x, y] = at;
        CHECK(x >= 30 && x < 30 + landrim::kReach);
        CHECK_EQ(c.picture, 0);
        for (int k = 0; k < 4; ++k) {
            const int cx = x + (k & 1), cy = y + (k >> 1);
            CHECK_EQ(c.u[k], float(60 - cx));  // column 30 the seam
            CHECK_EQ(c.v[k], float(cy));
            CHECK_EQ(c.height[k], m.g.cells[size_t(y) * kWide + size_t(x)].h[k]);
            CHECK_EQ(c.colour[k], uint32_t(x << 16 | y << 8 | k));
            float lm[2];
            terrain::lightmapUv(atlas, x, float(k & 1), float(k >> 1), lm);
            CHECK(c.lm[k][0] == lm[0] && c.lm[k][1] == lm[1]);
            if (cx == 30) CHECK_EQ(c.shows[k], 1.0f);
        }
        CHECK(c.shows[0] + c.shows[1] + c.shows[2] + c.shows[3] > 0.0f);
        CHECK(c.shows[1] <= c.shows[0]);
    }
}

// 3.0.27-beta.64 (F157): with the maps' ground told past their own (nearring::layPast) it goes on as its makers lay it,
// part by part of the picture - no road off the seam comes back over it, one that runs into it runs on -, as whole at
// the seam and as far as ever, in the light of the ground it lies on
TEST(seam_rim_as_the_makers_lay_it) {
    nearring::Merged m = inParts(ringOf(
        [](int x, int y) { return x >= 30 ? 1 : (x >= 24 && x < 27 && y >= 12) || (y >= 4 && y < 8) ? 2 : 0; },
        [](int x, int) { return x < 30 ? -1 : 0; }));
    const terrain::Atlas atlas = terrain::lightmapAtlas(m.g);
    const auto mirrored = cellsOf(seamrim::over(m, m.g, atlas));
    nearring::layPast(m, {});
    const auto laid = cellsOf(seamrim::over(m, m.g, atlas));
    CHECK_EQ(laid.size(), mirrored.size());
    size_t back = 0;
    for (const auto& [at, c] : mirrored) back += c.picture == 2 && at.second >= 12 ? 1 : 0;
    CHECK(back > 60);  // the road along the seam in the mirror
    for (const auto& [at, c] : laid) {
        const auto [x, y] = at;
        CHECK_EQ(c.picture, y >= 4 && y < 8 ? 2 : 0);
        const auto it = mirrored.find(at);
        CHECK(it != mirrored.end());
        for (int k = 0; k < 4; ++k) {
            CHECK_EQ(c.u[k], float(x % 4 + (k & 1)) / 4.0f);
            CHECK_EQ(c.v[k], float(y % 4 + (k >> 1)) / 4.0f);
            if (it != mirrored.end())
                CHECK(c.shows[k] == it->second.shows[k] && c.lm[k][0] == it->second.lm[k][0] &&
                      c.lm[k][1] == it->second.lm[k][1]);
        }
    }
}

// what lies over a gap's cells (nearring::Merged::over): a cell's one after another, the lowest first - drawn so
// wherever they are in the ground, whatever their pictures; with no seam by them too
TEST(seam_rim_over_a_gap_the_lowest_first) {
    nearring::Merged m = ringOf([](int, int) { return 0; }, [](int, int) { return -2; });
    m.filled.assign(m.g.cells.size(), nearring::kGapPainted);
    const auto lay = [&m](int x, int y, int picture, float shows) {
        nearring::Merged::Over o;
        o.cell = uint32_t(y * kWide + x);
        o.surface = m.g.surfaces[0], o.surface.texture = int16_t(picture);
        std::fill_n(o.shows, 4, shows);
        m.over.push_back(o);
    };
    lay(5, 5, 1, 0.5f), lay(5, 5, 2, 0.25f);  // the one square's lowest in the picture of the highest in the next one
    lay(6, 5, 2, 0.75f), lay(6, 5, 1, 0.5f);
    lay(50, 35, 2, 1.0f);
    const terrain::Mesh mesh = over(m);
    std::map<std::pair<int, int>, std::vector<std::pair<int, int>>> drawn;  // a cell's, as they come: picture, shows
    for (const terrain::Chunk& ch : mesh.chunks) {
        CHECK(ch.hi[0] - ch.lo[0] <= 10.0f * seamrim::kSquare);  // left out by its own square when out of sight
        for (uint32_t bi = ch.firstBatch; bi < ch.firstBatch + ch.batchCount; ++bi) {
            const terrain::Batch& b = mesh.batches[bi];
            for (uint32_t q = 0; q < b.vertexCount / 4; ++q) {
                const terrain::Vertex& v = mesh.vertices[b.firstVertex + q * 4];
                drawn[{int(std::lround(v.pos[0] / 10.0f + 0.5f * kWide)),
                       int(std::lround(v.pos[2] / 10.0f + 0.5f * kHigh))}]
                    .push_back({b.texture, int(v.color >> 24)});
            }
        }
    }
    CHECK_EQ(drawn.size(), size_t(3));
    CHECK((drawn[{5, 5}] == std::vector<std::pair<int, int>>{{1, 128}, {2, 64}}));
    CHECK((drawn[{6, 5}] == std::vector<std::pair<int, int>>{{2, 191}, {1, 128}}));
    CHECK((drawn[{50, 35}] == std::vector<std::pair<int, int>>{{2, 255}}));
}

// where both have one picture, nothing; no neighbours - nothing
TEST(seam_rim_none_where_the_pictures_are_one) {
    nearring::Merged m = ringOf([](int x, int y) { return y < 20 && x < 30 ? 0 : 1; },
                                [](int x, int) { return x < 30 ? -1 : 0; });
    for (const auto& c : cellsOf(over(m))) CHECK(c.first.second < 20 + landrim::kReach && c.second.picture == 0);
    CHECK(over(ringOf([](int, int) { return 1; }, [](int x, int) { return x < 30 ? -1 : 0; })).batches.empty());
    CHECK(over(ringOf([](int x, int) { return x < 30 ? 0 : 1; }, [](int, int) { return -1; })).batches.empty());
    CHECK(over(nearring::Merged{}).batches.empty());
}

// a step between the two maps parts them: no picture goes on over it - by its end the rim dies out along the seam too
TEST(seam_rim_none_over_a_step) {
    nearring::Merged m = twoMaps();
    for (int y = 20; y < kHigh; ++y)
        for (int x = 30; x < kWide; ++x)
            for (float& h : m.g.cells[size_t(y) * kWide + size_t(x)].h) h = -25.0f;
    float at20 = 0.0f, last = 1.0f;
    for (const auto& [at, c] : cellsOf(over(m))) {
        CHECK(at.second < 20 + landrim::kReach);
        if (at.first != 30) continue;
        if (at.second < 20) CHECK_EQ(c.shows[0], 1.0f);
        if (at.second == 20) at20 = c.shows[0];
        if (at.second < 20) continue;
        CHECK(c.shows[2] <= last && last - c.shows[2] < 0.45f);
        last = c.shows[2];
    }
    CHECK_EQ(at20, 1.0f);
    CHECK_EQ(last, 0.0f);
}

// none from under a water nor over it, none over the makers' pits, their filler, what the land takes
TEST(seam_rim_dry_ground_alone) {
    nearring::Merged m = twoMaps();
    std::vector<float> surface(m.g.cells.size() * 4, std::nanf(""));
    for (int y = 0; y < 8; ++y)
        for (int x = 20; x < 30; ++x) std::fill_n(&surface[(size_t(y) * kWide + size_t(x)) * 4], 4, -5.0f);  // ours
    std::fill_n(&surface[(size_t(16) * kWide + 31) * 4], 4, -5.0f);                                        // theirs
    m.pit.assign(m.g.cells.size(), 0), m.pit[size_t(20) * kWide + 32] = 1;
    m.g.surfaces[size_t(m.g.cells[size_t(24) * kWide + 31].top)].texture = 3;
    std::vector<uint8_t> taken(m.g.cells.size(), 0);
    for (int y = 30; y < kHigh; ++y)
        for (int x = 0; x < 30; ++x) taken[size_t(y) * kWide + size_t(x)] = 1;  // ours the land's from row 30 on
    seamrim::Options o;
    o.surface = &surface, o.ourTaken = &taken;
    const auto cells = cellsOf(over(m, o));
    for (int y = 0; y < kHigh; ++y) {
        const auto it = cells.find({30, y});
        if (y >= 8 && y < 30) CHECK(it != cells.end() && it->second.shows[y == 29 ? 0 : 2] == 1.0f);
        if (y < 7 || y > 30) CHECK(it == cells.end() || it->second.shows[y < 7 ? 0 : 2] < 1.0f);
        if (y < 8 - landrim::kReach || y >= 30 + landrim::kReach) CHECK(it == cells.end());
    }
    CHECK(!cells.count({31, 16}) && !cells.count({32, 20}) && !cells.count({31, 24}));
    CHECK(cells.count({31, 17}) && cells.count({32, 21}) && cells.count({31, 25}));
}

// of two neighbours the first's over the next's; both into a gap filled between them
TEST(seam_rim_of_two_neighbours_and_a_gap) {
    nearring::Merged m = ringOf([](int x, int) { return x < 20 ? 0 : x < 40 ? 1 : 2; },
                                [](int x, int) { return x < 20 ? 3 : x < 40 ? 1 : 2; });
    std::map<int, std::set<int>> by;  // the pictures laid, by the ground's under them
    for (const auto& [at, c] : cellsOf(over(m))) by[at.first < 20 ? 0 : at.first < 40 ? 1 : 2].insert(c.picture);
    CHECK((by == std::map<int, std::set<int>>{{0, {1}}, {2, {1}}}));  // map 1's over 2's and 3's
    m = ringOf([](int x, int) { return x < 20 ? 0 : x < 40 ? 1 : 2; },
               [](int x, int) { return x < 20 ? 0 : x < 40 ? -2 : 1; });
    CHECK(over(m).batches.empty());  // nothing there
    m.filled.assign(m.g.cells.size(), 0);
    for (size_t i = 0; i < m.filled.size(); ++i) m.filled[i] = m.owner[i] == -2 ? 1 : 0;
    by.clear();
    for (const auto& [at, c] : cellsOf(over(m))) by[at.first < 30 ? 0 : 1].insert(c.picture);
    CHECK((by == std::map<int, std::set<int>>{{0, {0}}, {1, {2}}}));
}

// a narrow tongue of a map between two others (ra_fild08's south: two rows, its makers' green border): ours over it,
// and what one sees on it - ours - goes on over the third's ground, not the tongue's own picture from under it
TEST(seam_rim_what_one_sees_goes_on) {
    for (const bool told : {false, true}) {  // what its makers would lay on past the tongue is not asked there
        // told: their map wide in its first rows, so that they have shown what they lay beside the tongue's cells
        const auto map = [told](int x, int y) { return x < 30 ? 0 : x < 32 || (told && y < 8) ? 1 : 2; };
        nearring::Merged m = ringOf(map, [&map](int x, int y) { return map(x, y) - 1; });
        if (told) m = inParts(m), nearring::layPast(m, {});
        const auto cells = cellsOf(over(m));
        size_t far = 0;
        for (const auto& [at, c] : cells) {
            if (told && at.second < 8 + landrim::kReach) continue;
            CHECK_EQ(c.picture, 0);
            if (at.first < 32) continue;
            ++far;
            CHECK(c.shows[0] + c.shows[2] > 0.0f && c.shows[1] <= c.shows[0]);
            if (at.first == 32 && !told) CHECK(c.shows[0] == 1.0f && c.u[0] == 28.0f && c.u[1] == 29.0f);  // and back
        }
        CHECK(far > size_t(3 * (told ? kHigh - 8 - landrim::kReach : kHigh)));
    }
}

// the lids over our own filler are ours: they go on over the neighbour, nothing over them
TEST(seam_rim_our_lids_are_ours) {
    nearring::Merged m = twoMaps();
    m.healed.assign(m.g.cells.size(), 0), m.theirs.assign(m.g.cells.size(), 0);
    std::vector<uint8_t> taken(m.g.cells.size(), 0);
    for (int y = 0; y < kHigh; ++y)
        for (int x = 26; x < 30; ++x) {
            const size_t at = size_t(y) * kWide + size_t(x);
            m.healed[at] = m.theirs[at] = taken[at] = 1;
        }
    seamrim::Options o;
    o.ourTaken = &taken;
    const auto cells = cellsOf(over(m, o));
    CHECK(cells.size() > size_t(4 * kHigh));
    for (const auto& c : cells) CHECK(c.first.first >= 30 && c.second.picture == 0);
}
