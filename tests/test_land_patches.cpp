// 3.0.27-beta.67 (F161): the land past the edges wears each of its pictures in turned patches (core/land_patches)
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <vector>

#include "core/far_tiles.hpp"
#include "core/land_patches.hpp"
#include "core/outskirts.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {
constexpr float kDry = std::numeric_limits<float>::quiet_NaN();
constexpr int kSide = 120;  // cells looked at
// the kind that shows most at a place
int mostOf(const landpatches::Shares& s) {
    int k = 0;
    for (int i = 1; i < s.n; ++i)
        if (s.share[i] > s.share[k]) k = i;
    return s.n ? k : -1;
}
}  // namespace

// everywhere the shares make one, the kinds in their order, each once, none a sliver; a patch's kind its own always
TEST(land_patches_shares_make_one_in_order) {
    size_t odd = 0, off1 = 0, slivers = 0, others = 0;
    std::map<int32_t, int> kinds;
    for (int y = -kSide; y < kSide; ++y)
        for (int x = -kSide; x < kSide; ++x) {
            const landpatches::Shares s =
                landpatches::at(float(x), float(y), float((x + y) & 15), (x & 7) ? kDry : float(y & 15), 77u);
            float sum = 0.0f;
            odd += s.n < 1 || s.n > landpatches::kMost ? 1 : 0;
            for (int k = 0; k < s.n && k < landpatches::kMost; ++k) {
                sum += s.share[k];
                slivers += s.share[k] < landpatches::kLeast ? 1 : 0;
                odd += k && s.kind[k] <= s.kind[k - 1] ? 1 : 0;
                if (s.kind[k]) others += kinds.emplace(s.patch[k], s.kind[k]).first->second != s.kind[k] ? 1 : 0;
            }
            off1 += std::fabs(sum - 1.0f) > 1e-5f ? 1 : 0;
        }
    CHECK(odd == 0 && off1 == 0 && slivers == 0 && others == 0);
    CHECK(kinds.size() > 300);
}

// by the ground the picture straight, in the makers' own rows; past a bent line none of it so
TEST(land_patches_straight_by_the_ground_alone) {
    size_t near = 0, far = 0, straight = 0, turned = 0;
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) {
            const auto kindAt = [&](float off) { return landpatches::at(float(x), float(y), off, kDry, 5u); };
            const landpatches::Shares by = kindAt(2.0f), past = kindAt(10.0f), line = kindAt(landpatches::kStraight);
            near += by.n == 1 && by.kind[0] == 0 && by.patch[0] == 0 ? 1 : 0;
            far += past.kind[0] != 0 ? 1 : 0;
            straight += line.kind[mostOf(line)] == 0 ? 1 : 0;
            turned += line.kind[mostOf(line)] != 0 ? 1 : 0;
        }
    CHECK(near == size_t(kSide * kSide) && far == size_t(kSide * kSide));
    CHECK(straight > size_t(kSide * kSide / 4) && turned > size_t(kSide * kSide / 4));  // the line itself bent
}

// patches of some eight or nine cells, their borders narrow: most places in one alone
TEST(land_patches_small_with_narrow_borders) {
    size_t alone = 0;
    std::map<int32_t, int> area;
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) {
            const landpatches::Shares s = landpatches::at(float(x), float(y), 50.0f, kDry, 9u);
            alone += s.n == 1 ? 1 : 0;
            ++area[s.patch[mostOf(s)]];
        }
    CHECK(alone > size_t(kSide * kSide) * 6 / 10 && alone < size_t(kSide * kSide) * 9 / 10);
    const size_t cells = size_t(kSide * kSide) / area.size();
    CHECK(cells > 60 && cells < 90);  // 9 x 9 = 81, the ones cut by the sides less
    int largest = 0;
    for (const auto& a : area) largest = std::max(largest, a.second);
    CHECK(largest < 200);
}

// from one into the other softly: a small step along, a small change of each (but where two of a kind meet, seldom)
TEST(land_patches_no_jump_on_the_way) {
    size_t steps = 0, jumps = 0;
    for (int row = 0; row < 48; ++row) {
        std::map<int32_t, float> was;
        for (int k = 0; k < 6000; ++k) {
            const float along = 0.02f * float(k), aside = 5.13f * float(row);
            const landpatches::Shares s = row & 1 ? landpatches::at(along, aside, 50.0f, kDry, uint32_t(row))
                                                  : landpatches::at(aside, along, 50.0f, kDry, uint32_t(row));
            std::map<int32_t, float> is;
            for (int i = 0; i < s.n; ++i) is[s.patch[i]] = s.share[i];
            float most = 0.0f;
            for (const auto& a : is) most = std::max(most, std::fabs(a.second - was[a.first]));
            for (const auto& a : was) most = std::max(most, std::fabs(a.second - is[a.first]));
            if (k) ++steps, jumps += most > 0.12f ? 1 : 0;
            was = is;
        }
    }
    CHECK(jumps < steps / 10000);
}

// no lattice to be seen: the patches' middles in no straight rows or columns, some of them large and some small
TEST(land_patches_in_no_rows_of_their_own) {
    struct Patch {
        double x = 0.0, y = 0.0;
        int cells = 0;
    };
    std::map<int32_t, Patch> patches;
    const int side = 3 * kSide;
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            const landpatches::Shares s = landpatches::at(float(x), float(y), 50.0f, kDry, 31u);
            Patch& p = patches[s.patch[mostOf(s)]];
            p.x += x, p.y += y, ++p.cells;
        }
    // how far off a row's even places the middles lie, each way
    double off[2] = {0.0, 0.0};
    int small = 0, large = 0, all = 0;
    for (const auto& one : patches) {
        const Patch& p = one.second;
        const double at[2] = {p.x / p.cells, p.y / p.cells};
        if (at[0] < 12.0 || at[1] < 12.0 || at[0] > side - 12.0 || at[1] > side - 12.0) continue;
        ++all, small += p.cells < 60 ? 1 : 0, large += p.cells > 100 ? 1 : 0;
        for (int k = 0; k < 2; ++k) {
            const double place = at[k] / landpatches::kWide, from = place - std::floor(place) - 0.5;
            off[k] += from * from;
        }
    }
    CHECK(all > 1000);
    CHECK(std::sqrt(off[0] / all) > 0.12 && std::sqrt(off[1] / all) > 0.12);  // 0.09: in rows
    CHECK(small > all / 10 && large > all / 10);
}

// deep under water straight again: nobody sees it there
TEST(land_patches_none_deep_under_water) {
    size_t deep = 0, shallow = 0;
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) {
            const landpatches::Shares under = landpatches::at(float(x), float(y), 50.0f, 13.0f, 3u);
            deep += under.n == 1 && under.kind[0] == 0 ? 1 : 0;
            shallow += landpatches::at(float(x), float(y), 50.0f, 5.0f, 3u).kind[0] != 0 ? 1 : 0;
        }
    CHECK(deep == size_t(kSide * kSide) && shallow == size_t(kSide * kSide));
}

// a patch turned any way and shifted, never stretched: the picture's parts as far from each other as they are
TEST(land_patches_turned_and_shifted_never_stretched) {
    std::set<int> ways, starts;
    float stretched = 0.0f;
    std::set<int32_t> patches;
    for (int y = -kSide; y < kSide; y += 3)
        for (int x = -kSide; x < kSide; x += 3) {
            const landpatches::Shares s = landpatches::at(float(x), float(y), 50.0f, kDry, 21u);
            for (int k = 0; k < s.n; ++k) patches.insert(s.patch[k]);
        }
    CHECK(patches.size() > 500);
    for (const int32_t p : patches) {
        float u0 = 0.0f, v0 = 0.0f, u1 = 0.25f, v1 = 0.0f, u2 = 0.0f, v2 = 0.25f;
        landpatches::turn(p, u0, v0), landpatches::turn(p, u1, v1), landpatches::turn(p, u2, v2);
        stretched = std::max({stretched, std::fabs(std::hypot(u1 - u0, v1 - v0) - 0.25f),
                              std::fabs(std::hypot(u2 - u0, v2 - v0) - 0.25f),
                              std::fabs((u1 - u0) * (u2 - u0) + (v1 - v0) * (v2 - v0))});
        ways.insert(int(std::floor((std::atan2(v1 - v0, u1 - u0) + 3.1415927f) / 6.2831855f * 15.99f)));
        starts.insert(int(u0 * 4.0f) + 4 * int(v0 * 4.0f));
        CHECK(u0 >= 0.0f && u0 < 1.0f && v0 >= 0.0f && v0 < 1.0f);
        // not mirrored: the light would lie on the other side of its blades
        CHECK((u1 - u0) * (v2 - v0) - (v1 - v0) * (u2 - u0) > 0.0f);
    }
    CHECK(stretched < 1e-4f);
    CHECK(ways.size() == 16 && starts.size() == 16);
}

// another map, other patches; the same map always the same
TEST(land_patches_a_maps_own) {
    size_t same = 0, all = 0, again = 0;
    for (int y = 0; y < kSide; y += 2)
        for (int x = 0; x < kSide; x += 2) {
            const landpatches::Shares a = landpatches::at(float(x), float(y), 50.0f, kDry, 1u);
            const landpatches::Shares b = landpatches::at(float(x), float(y), 50.0f, kDry, 2u);
            const landpatches::Shares c = landpatches::at(float(x), float(y), 50.0f, kDry, 1u);
            ++all, same += a.patch[mostOf(a)] == b.patch[mostOf(b)] ? 1 : 0;
            again += a.n == c.n && a.patch[0] == c.patch[0] && a.share[0] == c.share[0] ? 1 : 0;
        }
    CHECK(same < all * 13 / 20);
    CHECK(again == all);
}

namespace {
// 60 x 60 cells flat, a picture west of column `split`, another east of it, the makers' four cells a tile
gnd::Ground groundOf(int split) {
    gnd::Ground g;
    g.width = g.height = 60, g.zoom = 10.0f;
    g.textures = {"grass.bmp", "sand.bmp"};
    gnd::Lightmap l{};
    for (uint8_t& b : l.brightness) b = 200;
    g.lightmaps.push_back(l);
    for (int t = 0; t < 2; ++t) {
        gnd::Surface s{};
        s.u[1] = s.u[3] = s.v[2] = s.v[3] = 0.25f;
        s.texture = int16_t(t), s.color = 0xFFFFFFFFu;
        g.surfaces.push_back(s);
    }
    for (int k = 0; k < 60 * 60; ++k) {
        gnd::Cell c{};
        c.top = k % 60 < split ? 0 : 1, c.front = c.right = -1;
        g.cells.push_back(c);
    }
    return g;
}
// what a flat triangle of the land wears, in the order the renderer lays it on
struct Layer {
    int texture = -1;
    uint8_t layer = 0;
    std::array<float, 3> alpha{};
    std::array<std::array<float, 2>, 3> uv{};
};
struct Triangle {
    std::array<std::array<float, 2>, 3> at{};  // its corners, cells of the map's grid
    std::vector<Layer> worn;
    float widest() const {  // its longest side along the grid
        float w = 0.0f;
        for (int k = 0; k < 3; ++k)
            for (int c = 0; c < 2; ++c) w = std::max(w, std::fabs(at[k][c] - at[(k + 1) % 3][c]));
        return w;
    }
    float share(int texture, int corner) const {
        float s = 0.0f;
        for (const Layer& l : worn) {
            const float a = l.layer == terrain::kGround ? 1.0f : l.alpha[size_t(corner)];
            s = s * (1.0f - a) + (l.texture == texture ? a : 0.0f);
        }
        return s;
    }
};
using Land = std::map<std::array<float, 9>, Triangle>;
Land landOf(const gnd::Ground& g, const outskirts::Options& o, uint32_t* widestBatch = nullptr) {
    const terrain::Mesh m = outskirts::build(g, terrain::lightmapAtlas(g), terrain::Sun{}, o);
    Land out;
    for (const terrain::Batch& b : m.batches) {
        if (widestBatch) *widestBatch = std::max(*widestBatch, b.vertexCount);
        if (b.layer == terrain::kRim) continue;
        for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
            const terrain::Vertex* v[3];
            std::array<float, 9> key;
            for (uint32_t c = 0; c < 3; ++c) {
                v[c] = &m.vertices[b.firstVertex + m.indices[i + c]];
                std::copy_n(v[c]->pos, 3, key.begin() + 3 * c);
            }
            const float ax = v[1]->pos[0] - v[0]->pos[0], az = v[1]->pos[2] - v[0]->pos[2];
            const float bx = v[2]->pos[0] - v[0]->pos[0], bz = v[2]->pos[2] - v[0]->pos[2];
            if (std::fabs(ax * bz - az * bx) < 1.0f) continue;  // upright: a skirt or a curtain
            Triangle& t = out[key];
            Layer l;
            l.texture = b.texture, l.layer = b.layer;
            for (size_t c = 0; c < 3; ++c) {
                t.at[c] = {v[c]->pos[0] / g.zoom + 30.0f, v[c]->pos[2] / g.zoom + 30.0f};
                l.alpha[c] = float(v[c]->color >> 24) / 255.0f, l.uv[c] = {v[c]->uv[0], v[c]->uv[1]};
            }
            t.worn.push_back(l);
        }
    }
    return out;
}
float offOf(const std::array<float, 2>& p) {  // cells off the ground's rectangle
    return std::hypot(p[0] - std::clamp(p[0], 0.0f, 60.0f), p[1] - std::clamp(p[1], 0.0f, 60.0f));
}
}  // namespace

// a triangle of the land lies in one patch of a picture, never across two: the picture unstretched in every layer; the
// first drawn whole, the rest over it
TEST(land_patches_the_land_in_whole_patches) {
    uint32_t widest = 0;
    const Land land = landOf(groundOf(30), {}, &widest);
    size_t stretched = 0, layers = 0, order = 0, turned = 0, straight = 0;
    for (const auto& one : land) {
        const Triangle& t = one.second;
        for (size_t n = 0; n < t.worn.size(); ++n) {
            const Layer& l = t.worn[n];
            ++layers;
            order += (l.layer == terrain::kGround) != (n == 0) ? 1 : 0;
            for (size_t k = 0; k < 3; ++k) {
                const size_t to = (k + 1) % 3;
                const float cells = std::hypot(t.at[to][0] - t.at[k][0], t.at[to][1] - t.at[k][1]);
                const float shown = std::hypot(l.uv[to][0] - l.uv[k][0], l.uv[to][1] - l.uv[k][1]);
                stretched += std::fabs(shown - 0.25f * cells) > 0.002f * cells ? 1 : 0;
            }
            const float along = std::fabs(l.uv[1][0] - l.uv[0][0] - 0.25f * (t.at[1][0] - t.at[0][0]));
            const float up = std::fabs(l.uv[1][1] - l.uv[0][1] - 0.25f * (t.at[1][1] - t.at[0][1]));
            if (offOf(t.at[0]) > 12.0f) ++(along + up < 0.002f ? straight : turned);
        }
    }
    CHECK(land.size() > 20000 && layers > land.size());
    CHECK(order == 0 && stretched == 0);
    CHECK(turned > 100 * straight);  // past the makers' own rows none of them left
    CHECK(widest < 65536);           // a batch drawn by indices of 16 bits
}

// near the ground each corner shows every patch lying there as much as its share: in all the quads that meet there
TEST(land_patches_each_as_much_as_its_share) {
    outskirts::Options o;
    o.seed = 7u;
    const Land land = landOf(groundOf(60), o);
    size_t corners = 0, soft = 0;
    float most = 0.0f;
    for (const auto& one : land) {
        const Triangle& t = one.second;
        if (t.widest() > 4.5f) continue;
        for (size_t k = 0; k < 3; ++k) {
            const landpatches::Shares s = landpatches::at(t.at[k][0], t.at[k][1], offOf(t.at[k]), kDry, 7u);
            ++corners, soft += s.n > 1 ? 1 : 0;
            for (int i = 0; i < s.n; ++i) {
                float u = 0.25f * t.at[k][0], v = 0.25f * t.at[k][1], shown = 0.0f;
                if (s.kind[i]) landpatches::turn(s.patch[i], u, v);
                for (const Layer& l : t.worn) {
                    const float a = l.layer == terrain::kGround ? 1.0f : l.alpha[k];
                    shown *= 1.0f - a;
                    if (std::hypot(l.uv[k][0] - u, l.uv[k][1] - v) < 0.001f) shown += a;
                }
                most = std::max(most, std::fabs(shown - s.share[i]));
            }
        }
    }
    CHECK(corners > 50000 && soft > corners / 5);
    CHECK(most < 0.02f);
}

// each picture shows as much as it did in one piece, over the same triangles: nothing left out, no border moved
TEST(land_patches_a_picture_shows_as_much_as_before) {
    const gnd::Ground g = groundOf(30);
    outskirts::Options o;
    const Land patched = landOf(g, o);
    o.patches = false;
    const Land whole = landOf(g, o);
    CHECK(patched.size() == whole.size() && whole.size() > 20000);
    size_t missing = 0, corners = 0, mixed = 0;
    float most = 0.0f;
    for (const auto& one : whole) {
        const auto it = patched.find(one.first);
        missing += it == patched.end() ? 1 : 0;
        if (it == patched.end() || one.second.widest() > 4.5f) continue;  // far off a patch of a kind a quad
        for (int k = 0; k < 3; ++k) {
            const float was = one.second.share(0, k), now = it->second.share(0, k);
            ++corners, mixed += was > 0.1f && was < 0.9f ? 1 : 0;
            most = std::max(most, std::fabs(now - was));
        }
    }
    CHECK(missing == 0 && corners > 50000 && mixed > 1000);
    CHECK(most < 0.02f);
}

// by the ground the makers' own rows go on: every tile's place as their cells lay it
TEST(land_patches_by_the_edge_as_the_makers_laid_it) {
    const Land land = landOf(groundOf(60), {});
    size_t by = 0, other = 0;
    for (const auto& one : land)
        for (size_t k = 0; k < 3; ++k) {
            const Triangle& t = one.second;
            if (offOf(t.at[k]) > 2.0f) continue;
            for (const Layer& l : t.worn) {
                if (l.alpha[k] <= 0.0f && l.layer != terrain::kGround) continue;
                ++by;
                const float along = l.uv[k][0] - 0.25f * t.at[k][0], up = l.uv[k][1] - 0.25f * t.at[k][1];
                other += std::fabs(along) + std::fabs(up) > 0.002f ? 1 : 0;
            }
        }
    CHECK(by > 1000 && other == 0);
}

// a next map's own baked picture lies as it is, its place in the chunk's
TEST(land_patches_none_of_a_next_maps_picture) {
    const gnd::Ground g = groundOf(60);
    outskirts::Options o;
    o.farGround = [](int x, int, outskirts::FarPoint& out) {
        if (x < 100) return false;
        out.height = 0.0f, out.share = std::min(1.0f, float(x - 100) / 8.0f), out.light = 1.0f;
        for (float& c : out.albedo) c = 0.5f;
        return true;
    };
    o.farTile = [](int ox, int oy, float dmin) {
        const int chunk = ((ox / outskirts::kChunkCells) & 31) * 32 + ((oy / outskirts::kChunkCells) & 31);
        return outskirts::FarTile{1000 + chunk, fartiles::texelsOfCell(dmin) * outskirts::kChunkCells};
    };
    const Land patched = landOf(g, o);
    o.patches = false;
    const Land whole = landOf(g, o);
    size_t theirs = 0, other = 0;
    for (const auto& one : whole) {
        const auto it = patched.find(one.first);
        if (it == patched.end()) continue;
        for (const Layer& l : one.second.worn) {
            if (l.texture < 1000) continue;
            const auto same = std::find_if(it->second.worn.begin(), it->second.worn.end(),
                                           [&l](const Layer& p) { return p.texture == l.texture; });
            ++theirs, other += same == it->second.worn.end() || same->uv != l.uv ? 1 : 0;
        }
    }
    CHECK(theirs > 1000 && other == 0);
}

// under deep water the picture lies straight, one layer of it as before: nobody sees its rows there
TEST(land_patches_one_layer_under_deep_water) {
    gnd::Ground g = groundOf(60);
    for (gnd::Cell& c : g.cells)
        for (float& h : c.h) h = 40.0f;  // up along -y: the water over it
    outskirts::Options o;
    o.water = true, o.waterLevel = 0.0f;
    size_t layers = 0;
    const Land land = landOf(g, o);
    for (const auto& one : land) layers += one.second.worn.size();
    CHECK(land.size() > 20000 && layers == land.size());
}
