// The ground filled between two maps in both maps' own, on into it as their makers lay it (core/gap_pictures.hpp,
// 3.0.27-beta.64, F157).
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <vector>

#include "core/gap_pictures.hpp"
#include "core/seam_rim.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

constexpr int kWide = 60, kHigh = 48, kLeft = 22, kRight = 38;  // ours up to kLeft, a gap, a neighbour from kRight on
enum { kRock = 0, kGrass, kSand, kRoad, kBlack };

// kWide x kHigh cells, a picture for each cell by `picture`, laid as the makers lay theirs: a quarter of it across and
// up a cell, side by side with no seam; the gap as fillGaps leaves it - its nearer side's last cell row by row
nearring::Merged gapOf(const std::function<int(int x, int y)>& picture) {
    nearring::Merged m;
    m.g.width = kWide, m.g.height = kHigh, m.g.zoom = 10.0f;
    m.g.textures = {"rock.bmp", "grass.bmp", "sand.bmp", "road.bmp", "BLACK.BMP"};
    m.g.lightmaps.resize(kWide);  // a column's each
    m.ox = 0, m.oy = 0, m.ourWidth = kLeft, m.ourHeight = kHigh;
    m.rects = {{kRight, 0, kWide, kHigh}};
    for (int y = 0; y < kHigh; ++y)
        for (int x = 0; x < kWide; ++x) {
            const bool gap = x >= kLeft && x < kRight;
            const int from = !gap ? x : x < (kLeft + kRight) / 2 ? kLeft - 1 : kRight;
            gnd::Surface s;
            s.texture = int16_t(picture(from, y));
            s.lightmap = uint32_t(from), s.color = 0xFF000000u | uint32_t(from);
            for (int k = 0; k < 4; ++k)
                s.u[k] = float(from % 4 + (k & 1)) / 4.0f, s.v[k] = float(y % 4 + (k >> 1)) / 4.0f;
            gnd::Cell c;
            for (float& h : c.h) h = 0.0f;
            c.top = int32_t(m.g.surfaces.size()), c.front = c.right = -1;
            m.g.surfaces.push_back(s);
            m.g.cells.push_back(c);
            m.owner.push_back(int16_t(gap ? -2 : x < kLeft ? -1 : 0));
            m.theirs.push_back(x < kLeft ? 0 : 1);
            m.filled.push_back(gap ? 1 : 0), m.lent.push_back(gap ? 1 : 0);
        }
    return m;
}
int rockAndGrass(int x, int) { return x < kLeft ? kRock : kGrass; }

gappictures::Told paint(nearring::Merged& m, const std::vector<uint8_t>& ourTaken = {}, uint32_t seed = 7) {
    nearring::layPast(m, ourTaken);
    return gappictures::paint(m, seed);
}

struct Layer {
    int picture = -1;
    float part[4] = {}, u[4] = {}, v[4] = {};  // how much of the drawn colour at each corner is its own
};
// what a cell shows, from its lowest layer up
std::vector<Layer> layersOf(const nearring::Merged& m, int x, int y) {
    std::vector<Layer> out;
    const uint32_t at = uint32_t(y * m.g.width + x);
    const auto add = [&out](const gnd::Surface& s, const float shows[4]) {
        for (Layer& l : out)
            for (int k = 0; k < 4; ++k) l.part[k] *= 1.0f - shows[k];
        Layer l;
        l.picture = s.texture;
        for (int k = 0; k < 4; ++k) l.part[k] = shows[k], l.u[k] = s.u[k], l.v[k] = s.v[k];
        out.push_back(l);
    };
    const float whole[4] = {1, 1, 1, 1};
    add(m.g.surfaces[size_t(m.g.cells[at].top)], whole);
    for (const nearring::Merged::Over& o : m.over)
        if (o.cell == at) add(o.surface, o.shows);
    return out;
}
float partOf(const std::vector<Layer>& layers, int picture, int corner) {
    float part = 0.0f;
    for (const Layer& l : layers) part += l.picture == picture ? l.part[corner] : 0.0f;
    return part;
}
// where along a row half of what is drawn is the neighbour's grass
float halfWay(const nearring::Merged& m, int row) {
    for (int x = kLeft; x < kRight; ++x) {
        const std::vector<Layer> l = layersOf(m, x, row);
        const float a = partOf(l, kGrass, 0), b = partOf(l, kGrass, 1);
        if (a < 0.5f && b >= 0.5f) return float(x) + (0.5f - a) / (b - a);
    }
    return -1.0f;
}
// the most a picture's part at a corner differs between two cells it is of, in the gap's rows under `high`
float mostApart(const nearring::Merged& m, int high, const std::vector<int>& pictures) {
    std::vector<std::vector<Layer>> all;
    for (int y = 0; y < high; ++y)
        for (int x = kLeft; x < kRight; ++x) all.push_back(layersOf(m, x, y));
    const auto at = [&all](int x, int y) -> const std::vector<Layer>& {
        return all[size_t(y) * size_t(kRight - kLeft) + size_t(x - kLeft)];
    };
    float most = 0.0f;
    for (int y = 0; y < high; ++y)
        for (int x = kLeft; x < kRight; ++x)
            for (const int picture : pictures) {
                const auto apart = [&](int nx, int ny, int here, int there) {
                    const float mine = partOf(at(x, y), picture, here), its = partOf(at(nx, ny), picture, there);
                    most = std::max(most, std::fabs(mine - its));
                };
                if (x + 1 < kRight) apart(x + 1, y, 1, 0), apart(x + 1, y, 3, 2);
                if (y + 1 < high) apart(x, y + 1, 2, 0), apart(x, y + 1, 3, 1);
            }
    return most;
}

}  // namespace

TEST(gap_pictures_a_gap_in_both_maps_ground) {
    nearring::Merged m = gapOf(rockAndGrass);
    const nearring::Merged before = m;
    const gappictures::Told told = paint(m);
    CHECK_EQ(told.cells, size_t((kRight - kLeft) * kHigh));
    CHECK(told.over > 0 && told.over == m.over.size());
    for (const nearring::Merged::Over& o : m.over)  // none that does not show
        CHECK(*std::max_element(o.shows, o.shows + 4) > 1.0f / 256.0f);
    for (int y = 0; y < kHigh; ++y)
        for (int x = 0; x < kWide; ++x) {
            const size_t at = size_t(y) * kWide + size_t(x);
            const std::vector<Layer> layers = layersOf(m, x, y);
            if (x < kLeft || x >= kRight) {  // the maps' own as it was
                CHECK_EQ(m.g.cells[at].top, before.g.cells[at].top);
                CHECK_EQ(int(m.filled[at]), 0);
                CHECK_EQ(layers.size(), size_t(1));
                continue;
            }
            CHECK_EQ(int(m.filled[at]), int(nearring::kGapPainted));
            // the light it was given stays
            const gnd::Surface &was = before.g.surfaces[size_t(before.g.cells[at].top)],
                               &now = m.g.surfaces[size_t(m.g.cells[at].top)];
            CHECK_EQ(now.lightmap, was.lightmap);
            CHECK_EQ(now.color, was.color);
            for (const Layer& l : layers)
                for (int k = 0; k < 4; ++k) {  // part by part on from its edge
                    CHECK_EQ(l.u[k], float(x % 4 + (k & 1)) / 4.0f);
                    CHECK_EQ(l.v[k], float(y % 4 + (k >> 1)) / 4.0f);
                }
            for (int k = 0; k < 4; ++k) {
                const int cx = x + (k & 1);
                const float rock = partOf(layers, kRock, k), grass = partOf(layers, kGrass, k);
                CHECK(std::fabs(rock + grass - 1.0f) < 1e-4f);
                if (cx == kLeft) CHECK(rock > 0.999f);  // by each map's edge its own alone
                if (cx == kRight) CHECK(grass > 0.999f);
            }
        }
}

TEST(gap_pictures_the_two_pass_softly_and_the_way_winds) {
    nearring::Merged m = gapOf(rockAndGrass);
    paint(m);
    CHECK(mostApart(m, kHigh, {kRock, kGrass}) < 1e-3f);  // no line anywhere
    float least = 1e9f, most = -1e9f;
    int straight = 0, longest = 0, narrow = 0;
    for (int y = 0; y < kHigh; ++y) {
        const float at = halfWay(m, y);
        CHECK(at > float(kLeft) + 1.0f && at < float(kRight) - 1.0f);
        straight = y && std::fabs(at - halfWay(m, y - 1)) < 0.02f ? straight + 1 : 0;
        longest = std::max(longest, straight);
        least = std::min(least, at), most = std::max(most, at);
        int soft = 0;
        for (int x = kLeft; x < kRight; ++x) {
            const float part = partOf(layersOf(m, x, y), kGrass, 0);
            soft += part > 0.05f && part < 0.95f ? 1 : 0;
        }
        narrow += soft < 3 ? 1 : 0;
        // near its own edge hardly any of the other
        CHECK(partOf(layersOf(m, kLeft + 2, y), kRock, 0) > 0.9f);
        CHECK(partOf(layersOf(m, kRight - 3, y), kGrass, 1) > 0.9f);
    }
    CHECK(most - least > 3.0f);  // of the gap's 16
    CHECK(longest < 5);
    CHECK_EQ(narrow, 0);
    // another map's winds otherwise
    nearring::Merged other = gapOf(rockAndGrass);
    paint(other, {}, 8);
    float apart = 0.0f;
    for (int y = 0; y < kHigh; ++y) apart = std::max(apart, std::fabs(halfWay(m, y) - halfWay(other, y)));
    CHECK(apart > 2.0f);
}

// what runs out of a map goes on into the gap till the other map's ground comes over it; what stands off the edge does
// not come again in it
TEST(gap_pictures_a_road_out_of_a_map_goes_on_into_it) {
    nearring::Merged m = gapOf([](int x, int y) {
        const bool out = y >= 20 && y < 24, along = x >= kLeft - 6 && x < kLeft - 3 && y >= 32;
        return x < kLeft && (out || along) ? int(kRoad) : rockAndGrass(x, y);
    });
    paint(m);
    for (int y = 0; y < kHigh; ++y)
        for (int x = kLeft; x < kRight; ++x) {
            const std::vector<Layer> layers = layersOf(m, x, y);
            for (int k = 0; k < 4; ++k) {
                const float road = partOf(layers, kRoad, k), grass = partOf(layers, kGrass, k);
                CHECK(y >= 20 && y < 24 ? std::fabs(road + grass - 1.0f) < 1e-4f : road == 0.0f);
            }
        }
    CHECK(partOf(layersOf(m, kLeft, 21), kRoad, 0) > 0.999f);
}

// a strip through both maps - a shore, a bed - goes on through the gap between them
TEST(gap_pictures_what_both_maps_have_goes_through) {
    constexpr int kShore = 20;
    nearring::Merged m = gapOf([](int x, int y) { return y < kShore ? int(kSand) : rockAndGrass(x, y); });
    paint(m);
    for (int y = 0; y < kHigh; ++y)
        for (int x = kLeft; x < kRight; ++x)
            for (const Layer& l : layersOf(m, x, y)) CHECK_EQ(l.picture == kSand, y < kShore);
}

// a pit's cells stay as they are; the makers' black is no ground to go on with - the neighbour's goes on up to it
TEST(gap_pictures_pits_and_the_makers_black_as_they_are) {
    nearring::Merged m = gapOf([](int x, int y) { return x < kLeft && y < 36 ? int(kBlack) : rockAndGrass(x, y); });
    m.pit.assign(m.g.cells.size(), 0);
    for (int x = kLeft; x < kRight; ++x) m.pit[size_t(40 * kWide + x)] = 1;
    const nearring::Merged before = m;
    const gappictures::Told told = paint(m);
    CHECK_EQ(told.cells, size_t((kRight - kLeft) * (kHigh - 1)));
    for (int x = kLeft; x < kRight; ++x) {
        const size_t at = size_t(40 * kWide + x);
        CHECK_EQ(m.g.cells[at].top, before.g.cells[at].top);
        CHECK_EQ(layersOf(m, x, 40).size(), size_t(1));
        CHECK_EQ(int(m.filled[at]), 1);
        CHECK_EQ(int(m.filled[at + kWide]), int(nearring::kGapPainted));
        for (int y = 0; y < 40; ++y)
            for (const Layer& l : layersOf(m, x, y)) CHECK(l.picture != kBlack);
        for (int k = 0; k < 4; ++k) CHECK(partOf(layersOf(m, x, 2), kGrass, k) > 0.999f);
    }
}

// no ground of a map at all: the cells as they were; so with nothing told of what lies past the maps
TEST(gap_pictures_black_all_round_as_it_was) {
    nearring::Merged m = gapOf([](int, int) { return int(kBlack); });
    const nearring::Merged before = m;
    CHECK_EQ(paint(m).cells, size_t(0));
    CHECK(m.over.empty() && m.filled == before.filled);
    for (size_t i = 0; i < m.g.cells.size(); ++i) CHECK_EQ(m.g.cells[i].top, before.g.cells[i].top);
    nearring::Merged untold = gapOf(rockAndGrass);
    CHECK_EQ(gappictures::paint(untold, 7).cells, size_t(0));
    CHECK(untold.over.empty() && untold.filled == before.filled);
}

// our cells the land past the edge takes are none to go on with either
TEST(gap_pictures_not_from_our_cells_the_land_takes) {
    nearring::Merged m = gapOf(rockAndGrass);
    paint(m, std::vector<uint8_t>(size_t(kLeft) * size_t(kHigh), 1));
    for (int y = 0; y < kHigh; ++y)
        for (int x = kLeft; x < kRight; ++x)
            for (const Layer& l : layersOf(m, x, y)) CHECK_EQ(l.picture, int(kGrass));
}

// three maps round a gap: no line between the parts filled along the rows and along the columns
TEST(gap_pictures_three_maps_with_no_line) {
    nearring::Merged m = gapOf(rockAndGrass);
    for (int y = 40; y < kHigh; ++y)  // a third map in sand along the gap's north
        for (int x = kLeft; x < kRight; ++x) {
            const size_t at = size_t(y * kWide + x);
            m.owner[at] = 1, m.filled[at] = m.lent[at] = 0;
            gnd::Surface s = m.g.surfaces[size_t(m.g.cells[at].top)];
            s.texture = kSand;
            for (int k = 0; k < 4; ++k) s.u[k] = float(x % 4 + (k & 1)) / 4.0f;
            m.g.cells[at].top = int32_t(m.g.surfaces.size()), m.g.surfaces.push_back(s);
        }
    paint(m);
    CHECK(mostApart(m, 40, {kRock, kGrass, kSand}) < 1e-3f);
    CHECK(partOf(layersOf(m, (kLeft + kRight) / 2, 39), kSand, 2) > 0.999f);
    size_t three = 0;
    for (int y = 0; y < 40; ++y)
        for (int x = kLeft; x < kRight; ++x) {
            const std::vector<Layer> layers = layersOf(m, x, y);
            three += layers.size() == 3 ? 1 : 0;
            for (int k = 0; k < 4; ++k) {
                const float all = partOf(layers, kRock, k) + partOf(layers, kGrass, k) + partOf(layers, kSand, k);
                CHECK(std::fabs(all - 1.0f) < 1e-4f);
            }
        }
    CHECK(three > 20);
}

TEST(gap_pictures_the_heavier_is_what_shows) {
    nearring::Merged m = gapOf(rockAndGrass);
    paint(m);
    const std::vector<uint8_t> none;
    const landrim::Shown shown = nearring::shownOf(m, none);
    int rock = 0, grass = 0;
    for (int y = 0; y < kHigh; ++y)
        for (int x = kLeft; x < kRight; ++x) {
            const std::vector<Layer> layers = layersOf(m, x, y);
            float part = 0.0f;
            for (int k = 0; k < 4; ++k) part += partOf(layers, kGrass, k) / 4.0f;
            landrim::Cell c;
            CHECK(shown(x, y, c));
            if (std::fabs(part - 0.5f) < 0.02f) continue;
            CHECK_EQ(c.texture, part > 0.5f ? int(kGrass) : int(kRock));
            ++(part > 0.5f ? grass : rock);
        }
    CHECK(rock > 200 && grass > 200);
}

// what lies over a cell drawn on it: its own heights and light, no rim of either map there besides
TEST(gap_pictures_drawn_with_the_seams) {
    nearring::Merged m = gapOf(rockAndGrass);
    for (size_t i = 0; i < m.g.cells.size(); ++i)
        for (int k = 0; k < 4; ++k) m.g.cells[i].h[k] = -float((int(i) / kWide + (k >> 1)) % 5);
    paint(m);
    const terrain::Atlas atlas = terrain::lightmapAtlas(m.g);
    seamrim::Options o;
    o.colour = [](int x, int y, int corner) { return uint32_t((x + (corner & 1)) * 256 + y + (corner >> 1)); };
    const terrain::Mesh mesh = seamrim::over(m, m.g, atlas, o);
    size_t quads = 0;
    std::map<std::pair<int, int>, std::set<int>> pictures;
    for (const terrain::Chunk& ch : mesh.chunks)
        for (uint32_t bi = ch.firstBatch; bi < ch.firstBatch + ch.batchCount; ++bi) {
            const terrain::Batch& b = mesh.batches[bi];
            CHECK_EQ(int(b.layer), int(terrain::kRim));
            for (uint32_t q = 0; q < b.vertexCount / 4; ++q) {
                const terrain::Vertex* v = &mesh.vertices[b.firstVertex + q * 4];
                const int x = int(std::lround(v[0].pos[0] / 10.0f + kWide / 2.0f));
                const int y = int(std::lround(v[0].pos[2] / 10.0f + kHigh / 2.0f));
                const uint32_t at = uint32_t(y * kWide + x);
                CHECK(x >= kLeft && x < kRight);
                ++quads, pictures[{x, y}].insert(b.texture);
                const auto it = std::find_if(m.over.begin(), m.over.end(), [&](const nearring::Merged::Over& each) {
                    return each.cell == at && each.surface.texture == b.texture;
                });
                CHECK(it != m.over.end());
                if (it == m.over.end()) continue;
                for (int k = 0; k < 4; ++k) {
                    float lm[2];
                    terrain::lightmapUv(atlas, int(m.g.surfaces[size_t(m.g.cells[at].top)].lightmap), float(k & 1),
                                        float(k >> 1), lm);
                    CHECK(std::fabs(float(v[k].color >> 24) / 255.0f - it->shows[k]) < 0.003f);
                    CHECK_EQ(v[k].color & 0xFFFFFFu, o.colour(x, y, k));
                    CHECK_EQ(v[k].pos[1], m.g.cells[at].h[k]);
                    CHECK_EQ(v[k].uv[0], it->surface.u[k]);
                    CHECK_EQ(v[k].uv[1], it->surface.v[k]);
                    CHECK(v[k].lm[0] == lm[0] && v[k].lm[1] == lm[1]);
                }
            }
        }
    CHECK_EQ(quads, m.over.size());
    CHECK_EQ(pictures.size(), quads);
}

TEST(gap_pictures_no_gap_nothing_done) {
    nearring::Merged m = gapOf(rockAndGrass);
    std::fill(m.filled.begin(), m.filled.end(), uint8_t(0));
    const size_t surfaces = m.g.surfaces.size();
    CHECK_EQ(paint(m).cells, size_t(0));
    CHECK(m.over.empty() && m.g.surfaces.size() == surfaces);
    nearring::Merged none;
    CHECK_EQ(paint(none).cells, size_t(0));
}
