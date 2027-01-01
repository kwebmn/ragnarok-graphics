#include "core/room_shell.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>

namespace uagfx::roomshell {

using namespace shellmesh;

namespace {

constexpr float kRise = 20.0f;      // ground this much over the floor beside it is no floor: a wall, a block
constexpr float kWallLeast = 15.0f;  // a side this tall at least is a wall
constexpr int kAside = 6;           // cells of ground nobody walks on a room may have past its floor
constexpr int kLeastCells = 4;
constexpr float kOverHead = 28.0f;  // a ceiling over the highest floor
constexpr float kMostTall = 95.0f;

// the side of the cell (x, y) towards k: its face's surface, whether the cell owns it (else the neighbour), how far up
// the two stand along it
struct Edge {
    bool inside = false;  // there is a neighbour
    int face = -1;
    bool own = false;
    float mine[2] = {0, 0}, other[2] = {0, 0};  // up, at the side's first and second corner
    float rise() const { return (other[0] + other[1] - mine[0] - mine[1]) / 2.0f; }
};
Edge edgeOf(const gnd::Ground& g, int x, int y, int k) {
    const Side& s = kSides[k];
    Edge e;
    const gnd::Cell& c = g.cells[size_t(y) * size_t(g.width) + size_t(x)];
    e.mine[0] = -c.h[s.a], e.mine[1] = -c.h[s.b];
    const int nx = x + s.dx, ny = y + s.dy;
    if (nx < 0 || ny < 0 || nx >= g.width || ny >= g.height) return e;
    const gnd::Cell& n = g.cells[size_t(ny) * size_t(g.width) + size_t(nx)];
    e.inside = true;
    e.own = k == 0 || k == 2;
    e.face = k == 0 ? c.right : k == 1 ? n.right : k == 2 ? c.front : n.front;
    e.other[0] = -n.h[s.na], e.other[1] = -n.h[s.nb];
    return e;
}

// ---- which cells are a room's

struct Sets {
    std::vector<int> up;
    int of(int i) {
        while (up[size_t(i)] != i) i = up[size_t(i)] = up[size_t(up[size_t(i)])];
        return i;
    }
    void join(int a, int b) { up[size_t(of(a))] = of(b); }
};

void findRooms(const gnd::Ground& g, const std::vector<uint8_t>& walk, Plan& p) {
    const int w = g.width, h = g.height;
    const size_t cells = size_t(w) * size_t(h);
    const bool told = walk.size() == cells;
    std::vector<uint8_t> shown(cells), walked(cells);
    std::vector<float> up(cells);
    for (size_t i = 0; i < cells; ++i) {
        shown[i] = picturedBy(g, g.cells[i].top) ? 1 : 0;
        walked[i] = told ? uint8_t(walk[i] ? 1 : 0) : shown[i];
        up[i] = upOf(g.cells[i]);
    }
    // the cells one walks on, side by side; then the ground nobody walks on by them, in pieces of one height
    std::vector<int> label(cells, -1);
    std::vector<std::vector<int>> pieces;
    const auto flood = [&](int from, const std::function<bool(int a, int b)>& joined) {
        const int id = int(pieces.size());
        pieces.emplace_back();
        std::vector<int>& mine = pieces.back();
        mine.push_back(from);
        label[size_t(from)] = id;
        for (size_t at = 0; at < mine.size(); ++at) {
            const int i = mine[at], x = i % w, y = i / w;
            for (const Side& s : kSides) {
                const int nx = x + s.dx, ny = y + s.dy;
                if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                const int j = ny * w + nx;
                if (label[size_t(j)] >= 0 || !joined(i, j)) continue;
                label[size_t(j)] = id;
                mine.push_back(j);
            }
        }
        return id;
    };
    for (int i = 0; i < int(cells); ++i)
        if (walked[size_t(i)] && label[size_t(i)] < 0) flood(i, [&](int, int b) { return walked[size_t(b)] != 0; });
    const int floors = int(pieces.size());
    for (int i = 0; i < int(cells); ++i)
        if (!walked[size_t(i)] && shown[size_t(i)] && label[size_t(i)] < 0)
            flood(i, [&](int a, int b) {
                return !walked[size_t(b)] && shown[size_t(b)] && std::fabs(up[size_t(a)] - up[size_t(b)]) <= kRise;
            });
    Sets sets;
    sets.up.resize(pieces.size());
    std::iota(sets.up.begin(), sets.up.end(), 0);
    std::vector<uint8_t> taken(pieces.size(), 0);
    for (int id = 0; id < floors; ++id) {
        size_t seen = 0;
        for (const int i : pieces[size_t(id)]) seen += shown[size_t(i)];
        taken[size_t(id)] = int(pieces[size_t(id)].size()) >= kLeastCells && seen * 3 >= pieces[size_t(id)].size();
    }
    // the pictures one walks on
    std::vector<uint8_t> trodden(g.textures.size(), 0);
    for (size_t i = 0; i < cells; ++i)
        if (walked[i] && shown[i]) trodden[size_t(g.surfaces[size_t(g.cells[i].top)].texture)] = 1;
    std::vector<int> steps(cells, -1);
    for (int id = floors; id < int(pieces.size()); ++id) {
        const std::vector<int>& mine = pieces[size_t(id)];
        std::vector<float> rises;
        std::vector<int> ring;
        std::vector<int> by;
        size_t like = 0;
        for (const int i : mine) {
            like += trodden[size_t(g.surfaces[size_t(g.cells[size_t(i)].top)].texture)];
            const int x = i % w, y = i / w;
            bool beside = false;
            for (const Side& s : kSides) {
                const int nx = x + s.dx, ny = y + s.dy;
                if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                const int j = ny * w + nx, its = label[size_t(j)];
                if (!walked[size_t(j)] || its < 0 || !taken[size_t(its)]) continue;
                rises.push_back(up[size_t(i)] - up[size_t(j)]);
                by.push_back(its);
                beside = true;
            }
            if (beside) steps[size_t(i)] = 1, ring.push_back(i);
        }
        if (rises.empty()) continue;
        std::nth_element(rises.begin(), rises.begin() + ptrdiff_t(rises.size() / 2), rises.end());
        if (rises[rises.size() / 2] > kRise) continue;
        int farthest = 1;
        for (size_t at = 0; at < ring.size(); ++at) {
            const int i = ring[at], x = i % w, y = i / w;
            farthest = std::max(farthest, steps[size_t(i)]);
            for (const Side& s : kSides) {
                const int nx = x + s.dx, ny = y + s.dy;
                if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                const int j = ny * w + nx;
                if (label[size_t(j)] != id || steps[size_t(j)] >= 0) continue;
                steps[size_t(j)] = steps[size_t(i)] + 1;
                ring.push_back(j);
            }
        }
        if (farthest > kAside && like * 2 < mine.size()) continue;  // the makers' rock between the rooms
        taken[size_t(id)] = 1;
        for (const int its : by) sets.join(id, its);
    }
    std::vector<int> numberOf(pieces.size(), 0);
    p.of.assign(cells, 0);
    p.rooms.assign(1, Room{});
    for (size_t i = 0; i < cells; ++i) {
        const int id = label[i];
        if (id < 0 || !taken[size_t(id)]) continue;
        int& number = numberOf[size_t(sets.of(id))];
        if (!number) {
            if (p.rooms.size() > 0xFFFE) break;
            number = int(p.rooms.size());
            p.rooms.emplace_back();
            p.rooms.back().x0 = w, p.rooms.back().y0 = h;
        }
        p.of[i] = uint16_t(number);
        Room& r = p.rooms[size_t(number)];
        const int x = int(i) % w, y = int(i) / w;
        r.x0 = std::min(r.x0, x), r.y0 = std::min(r.y0, y), r.x1 = std::max(r.x1, x + 1), r.y1 = std::max(r.y1, y + 1);
        ++r.cells;
    }
    std::vector<std::vector<float>> heights(p.rooms.size());
    for (size_t i = 0; i < cells; ++i)
        if (p.of[i] && walked[i]) heights[p.of[i]].push_back(up[i]);
    for (size_t n = 1; n < p.rooms.size(); ++n) {
        std::vector<float>& v = heights[n];
        if (v.empty()) continue;
        std::sort(v.begin(), v.end());
        p.rooms[n].floor = v[v.size() / 2], p.rooms[n].high = v[size_t(float(v.size() - 1) * 0.97f)];
    }
}

// what each room is made of: how level its floor is, what stands at its edges, how much rock lies about in it
void measure(const gnd::Ground& g, const std::vector<uint8_t>& walk, const std::vector<uint8_t>& decks, Plan& p) {
    struct Count {
        int walked = 0, level = 0, decks = 0, edges = 0, walls = 0, steep = 0, rim = 0, sloped = 0;
    };
    std::vector<Count> counts(p.rooms.size());
    const bool told = walk.size() == p.of.size();
    const auto tallOf = [&](size_t i) {  // from the lowest of a cell's corners to the highest
        const auto [lo, hi] = std::minmax_element(g.cells[i].h, g.cells[i].h + 4);
        return *hi - *lo;
    };
    for (int y = 0; y < p.height; ++y)
        for (int x = 0; x < p.width; ++x) {
            const size_t i = size_t(y) * size_t(p.width) + size_t(x);
            const int room = p.of[i];
            if (!room) continue;
            Count& c = counts[size_t(room)];
            const bool walked = told ? walk[i] != 0 : picturedBy(g, g.cells[i].top);
            if (walked)
                ++c.walked, c.level += tallOf(i) < 0.3f, c.decks += i < decks.size() && decks[i];
            else
                c.steep += tallOf(i) >= 8.0f && picturedBy(g, g.cells[i].top);
            bool rim = false, slope = false, face = false;  // of the cells one walks on: the last ones
            for (int k = 0; k < 4; ++k) {
                const int nx = x + kSides[k].dx, ny = y + kSides[k].dy;
                const Edge e = edgeOf(g, x, y, k);
                const bool wall = e.inside && e.rise() >= kWallLeast;
                if (p.at(nx, ny) != room) ++c.edges, c.walls += wall && picturedBy(g, e.face);
                if (!walked || !told || !e.inside) continue;
                const size_t n = size_t(ny) * size_t(p.width) + size_t(nx);
                if (walk[n]) continue;
                rim = true, face = face || wall;
                slope = slope || (tallOf(n) >= 6.0f && picturedBy(g, g.cells[n].top));
            }
            c.rim += rim, c.sloped += rim && slope && !face;
        }
    for (size_t n = 1; n < p.rooms.size(); ++n) {
        const Count& c = counts[n];
        Room& r = p.rooms[n];
        r.flat = float(c.level) / float(std::max(c.walked, 1));
        r.decks = float(c.decks) / float(std::max(c.walked, 1));
        r.walled = float(c.walls) / float(std::max(c.edges, 1));
        r.steep = float(c.steep) / float(std::max(r.cells, 1));
        r.sloped = float(c.sloped) / float(std::max(c.rim, 1));
    }
}

// ---- its walls

struct Laid {  // the makers' wall faces of one picture, one band of it
    double faces = 0;  // their heights together, of a picture that lies on the floors too a tenth
    double whole = 0;  // and all of it
    double tall = 0;
    int count = 0;
    std::map<int, int> starts;  // the pieces' u, by 1/256
};
using BandKey = std::array<int, 4>;  // texture; the v of its top and of its foot, a piece's width in u, by 1/256

// where a wall's picture is but wall: under its cornice, over its plinth
void tellBody(const std::vector<float>& small, Wall& wall) {
    constexpr int kParts = 16, kRows = kSmall / kParts;
    std::array<float, kParts> luma{}, spread{};
    for (int b = 0; b < kParts; ++b) {
        const Like like = likeOf(small, 0, b * kRows, kSmall, (b + 1) * kRows);
        luma[size_t(b)] = lumaOf(like.mean), spread[size_t(b)] = like.spread;
    }
    const auto middleOf = [](std::array<float, 6> v) {
        std::sort(v.begin(), v.end());
        return (v[2] + v[3]) / 2.0f;
    };
    std::array<float, 6> l{}, s{}, off{};
    std::copy(luma.begin() + 5, luma.begin() + 11, l.begin());
    std::copy(spread.begin() + 5, spread.begin() + 11, s.begin());
    const float usual = middleOf(l), busy = middleOf(s);
    for (size_t i = 0; i < 6; ++i) off[i] = std::fabs(l[i] - usual);
    const float most = std::max(0.05f, 2.5f * middleOf(off));
    const auto other = [&](int b) {
        return std::fabs(luma[size_t(b)] - usual) > most || spread[size_t(b)] > busy * 1.5f + 0.015f;
    };
    // from its edge inwards: a part like the wall among them is the cornice's own
    int neck = 0, skirt = kParts;
    while (neck < 5 && (other(neck) || (neck < 4 && other(neck + 1)))) ++neck;
    while (skirt > 11 && (other(skirt - 1) || (skirt > 12 && other(skirt - 2)))) --skirt;
    wall.neck = float(neck) / float(kParts), wall.skirt = float(skirt) / float(kParts);
    // no post nor edge drawn down it: one column of it is as another
    std::array<float, 8> column{};
    for (int c = 0; c < 8; ++c) column[size_t(c)] = lumaOf(likeOf(small, c * 6, 15, c * 6 + 6, 33).mean);
    const auto [low, high] = std::minmax_element(column.begin(), column.end());
    wall.even = *high - *low < 0.1f;
    // do its ends join? as a column of texels does the next
    double ends = 0, beside = 0;
    for (int y = 0; y < kSmall; ++y)
        for (int q = 0; q < 3; ++q) {
            const auto texel = [&](int x) { return small[(size_t(y) * kSmall + size_t(x)) * 3 + size_t(q)]; };
            ends += std::fabs(texel(0) - texel(kSmall - 1));
            for (int x = 1; x < kSmall; ++x) beside += std::fabs(texel(x) - texel(x - 1)) / (kSmall - 1);
        }
    wall.joins = ends < beside * 1.7 + 0.01 * kSmall * 3;
}

// a house's rooms have their walls' pictures in common: a piece of one is measured once
class Pieces {
public:
    explicit Pieces(const PictureOf& pictureOf) : pictureOf_(pictureOf) {}
    static constexpr int kTop = 12, kFoot = 42;  // of kSmall: between its cornice and its plinth
    struct Piece {
        bool known = false;  // there is such a picture
        float luma = 0.0f, drawn = 0.0f;
    };
    const Piece& of(const BandKey& k, int u) {
        const auto [it, fresh] = pieces_.try_emplace({k, u});
        Piece& piece = it->second;
        Pixels p;
        if (!fresh || !pictureOf_(k[0], p)) return piece;
        const std::vector<float> small =
            smallOf(p, float(u) / 256.0f, float(k[1]) / 256.0f, float(u + k[3]) / 256.0f, float(k[2]) / 256.0f);
        piece = {true, lumaOf(likeOf(small, 0, kTop, kSmall, kFoot).mean), drawnOn(small, kTop, kFoot)};
        return piece;
    }

private:
    const PictureOf& pictureOf_;
    std::map<std::pair<BandKey, int>, Piece> pieces_;
};

Wall wallOf(const std::map<BandKey, Laid>& laid, const PictureOf& pictureOf, Pieces& pieces) {
    Wall wall;
    if (laid.empty()) return wall;
    // of the bands most of the wall is laid with, the plainest piece as light as they are
    float plainest = 1e9f, usual = 0.5f;
    const BandKey* best = nullptr;
    const Laid* of = nullptr;
    int at = 0;
    const auto drawnAt = [&](const BandKey& k, int u) {
        const Pieces::Piece& piece = pieces.of(k, u);
        if (!piece.known || piece.luma < 0.1f) return 1.0f;  // a picture's black part is no wall
        return piece.drawn + 0.3f * std::max(0.0f, std::fabs(piece.luma - usual) - 0.05f);
    };
    std::vector<std::pair<float, double>> lumas;
    double all = 0;
    for (const auto& [key, l] : laid)
        for (const auto& [u, n] : l.starts)
            if (n * 12 >= l.count && pieces.of(key, u).known) {
                lumas.emplace_back(pieces.of(key, u).luma, l.faces / l.count * n);
                all += lumas.back().second;
            }
    std::sort(lumas.begin(), lumas.end());
    double so = 0;
    for (const auto& [luma, weight] : lumas)
        if ((so += weight) * 2 >= all) {
            usual = luma;
            break;
        }
    const auto pick = [&](double Laid::*weight, float least) {
        double top = 0;
        for (const auto& [key, l] : laid) top = std::max(top, l.*weight);
        for (const auto& [key, l] : laid) {
            if (l.*weight < top * 0.25) continue;
            for (const auto& [u, n] : l.starts) {
                if (n * 12 < l.count) continue;
                const float drawn = drawnAt(key, u);
                if (drawn < std::min(plainest, least)) plainest = drawn, best = &key, of = &l, at = u;
            }
        }
    };
    pick(&Laid::faces, 1e9f);
    // nothing but pictures on its walls (the toy factory's Santas), and plain plates the floors are laid with too:
    // those
    if (plainest > 0.25f) pick(&Laid::whole, plainest * 0.5f);
    Pixels p;
    if (!best || (plainest >= 1.0f && pictureOf((*best)[0], p))) return wall;
    const BandKey& k = *best;
    wall.texture = k[0], wall.top = float(k[1]) / 256.0f, wall.foot = float(k[2]) / 256.0f;
    wall.tall = float(of->tall / of->count);
    // and those as plain beside it
    const auto plain = [&](int u) { return u >= 0 && u + k[3] <= 257 && drawnAt(k, u) <= plainest * 1.12f + 0.004f; };
    int lo = at, hi = at;
    while (plain(lo - k[3])) lo -= k[3];
    while (plain(hi + k[3])) hi += k[3];
    for (int u = lo; u <= hi; u += k[3]) wall.run.push_back({float(u) / 256.0f, float(u + k[3]) / 256.0f});
    if (pictureOf(wall.texture, p))
        tellBody(smallOf(p, wall.run.front()[0], wall.top, wall.run.back()[1], wall.foot), wall);
    return wall;
}

void findWalls(const gnd::Ground& g, const PictureOf& pictureOf, Plan& p) {
    std::vector<std::map<BandKey, Laid>> by(p.rooms.size());
    std::map<BandKey, Laid> all;
    std::vector<std::map<int, int>> tops(p.rooms.size());
    std::vector<std::array<double, 2>> wallLight(p.rooms.size(), {0, 0}), floorLight(p.rooms.size(), {0, 0});
    std::map<int, int> usual;
    std::vector<int> floors(g.textures.size(), 0);  // how many of the rooms' cells are laid with a picture
    int laid = 0;
    for (size_t i = 0; i < p.of.size(); ++i)
        if (p.of[i] && picturedBy(g, g.cells[i].top))
            ++floors[size_t(g.surfaces[size_t(g.cells[i].top)].texture)], ++laid;
    for (int y = 0; y < p.height; ++y)
        for (int x = 0; x < p.width; ++x) {
            const int room = p.at(x, y);
            if (!room) continue;
            for (int k = 0; k < 4; ++k) {
                if (p.at(x + kSides[k].dx, y + kSides[k].dy) == room) continue;
                const Edge e = edgeOf(g, x, y, k);
                if (!e.inside || e.rise() < kWallLeast) continue;
                ++tops[size_t(room)][int(std::lround((e.other[0] + e.other[1]) / 2.0f))];
                if (!picturedBy(g, e.face)) continue;
                ++usual[int(std::lround(e.rise()))];
                const gnd::Surface& f = g.surfaces[size_t(e.face)];
                float glow[3];
                const float bright = lightOn(g, f.lightmap, glow);
                wallLight[size_t(room)][0] += bright + kGlow * lumaOf(glow), ++wallLight[size_t(room)][1];
                // a face's corners 0 and 1 lie on its owner's edge, 2 and 3 on the other's
                const int high = e.own ? 2 : 0, low = e.own ? 0 : 2;
                const BandKey key{f.texture, int(std::lround(f.v[high] * 256)), int(std::lround(f.v[low] * 256)),
                                  int(std::lround(std::fabs(f.u[high + 1] - f.u[high]) * 256))};
                if (key[3] < 8 || std::abs(key[1] - key[2]) < 16) continue;
                const float counts = std::min(e.rise(), 45.0f) * (floors[size_t(f.texture)] * 50 > laid ? 0.1f : 1.0f);
                for (auto* m : {&by[size_t(room)], &all}) {
                    Laid& l = (*m)[key];
                    l.faces += counts, l.whole += std::min(e.rise(), 45.0f), l.tall += e.rise(), ++l.count;
                    ++l.starts[int(std::lround(std::min(f.u[high], f.u[high + 1]) * 256))];
                }
            }
        }
    for (int i = 0; i < p.width * p.height; ++i)
        if (const int room = p.of[size_t(i)]) {
            const float* l = &p.light[size_t(i) * 3];
            floorLight[size_t(room)][0] += lumaOf(l), ++floorLight[size_t(room)][1];
        }
    int tall = 30, most = 0;
    for (const auto& [h, n] : usual)
        if (n > most) most = n, tall = h;
    Pieces pieces(pictureOf);
    const Wall common = wallOf(all, pictureOf, pieces);
    for (size_t n = 1; n < p.rooms.size(); ++n) {
        Room& r = p.rooms[n];
        r.wall = wallOf(by[n], pictureOf, pieces);
        if (r.wall.texture < 0) r.wall = common;
        if (wallLight[n][1] > 0 && floorLight[n][1] > 0 && floorLight[n][0] > 0)
            r.wall.bright = std::clamp(float(wallLight[n][0] / wallLight[n][1] * floorLight[n][1] / floorLight[n][0]),
                                       0.6f, 1.05f);
        else
            r.wall.bright = 0.9f;
        int sum = 0, so = 0;
        for (const auto& [h, c] : tops[n]) sum += float(h) >= r.floor + 18.0f ? c : 0;
        r.top = r.floor + float(tall);
        for (const auto& [h, c] : tops[n]) {
            if (float(h) < r.floor + 18.0f) continue;
            so += c;
            if (so * 10 >= sum * 7) {
                r.top = float(h);
                break;
            }
        }
        r.top = std::max(r.top, r.high + kOverHead);
    }
}

// ---- its ceiling's picture

// planks: lines one way, in a wood's colours or very plain lines; a carpet is brighter, and much is drawn on it
bool planksOf(const std::vector<float>& small) {
    const Like l = likeOf(small);
    const float drawn = drawnOn(small);
    const float high = std::max({l.mean[0], l.mean[1], l.mean[2]}), low = std::min({l.mean[0], l.mean[1], l.mean[2]});
    const float colour = high > 0.01f ? (high - low) / high : 0.0f;
    // a wood's brown: a mat of straw is yellower
    const bool wood = l.mean[0] - l.mean[1] > 0.37f * (l.mean[0] - l.mean[2]) && l.mean[1] > l.mean[2] &&
                      colour >= 0.25f && colour <= 0.65f;
    return wood ? l.lines >= (drawn < 0.18f ? 1.47f : 2.0f) : l.lines >= 3.5f && drawn < 0.20f;
}

// the ceiling as the floor is laid: its commonest picture, each of its places the commonest piece of it there
bool floorPanel(const gnd::Ground& g, const Plan& p, int room, const PictureOf& pictureOf, Panel& out) {
    const Room& r = p.rooms[size_t(room)];
    std::map<int, int> pictures;
    for (int y = r.y0; y < r.y1; ++y)
        for (int x = r.x0; x < r.x1; ++x)
            if (p.at(x, y) == room)
                if (const int t = g.cells[size_t(y) * size_t(g.width) + size_t(x)].top; picturedBy(g, t))
                    ++pictures[g.surfaces[size_t(t)].texture];
    int texture = -1, most = 0;
    for (const auto& [t, n] : pictures)
        if (n > most) most = n, texture = t;
    Pixels picture;
    if (texture < 0 || !pictureOf(texture, picture)) return false;
    std::map<std::array<int, 2>, int> sizes;
    std::map<std::array<int, 8>, int> all;
    const auto keyOf = [&](const gnd::Surface& s) {
        std::array<int, 8> k{};
        for (int e = 0; e < 4; ++e)
            k[size_t(e) * 2] = int(std::lround(s.u[e] * 256)), k[size_t(e) * 2 + 1] = int(std::lround(s.v[e] * 256));
        return k;
    };
    const auto spanOf = [](const float c[4]) {
        return int(std::lround(256 * (std::max({c[0], c[1], c[2], c[3]}) - std::min({c[0], c[1], c[2], c[3]}))));
    };
    const auto each = [&](const std::function<void(int x, int y, const gnd::Surface& s)>& f) {
        for (int y = r.y0; y < r.y1; ++y)
            for (int x = r.x0; x < r.x1; ++x) {
                if (p.at(x, y) != room) continue;
                const int t = g.cells[size_t(y) * size_t(g.width) + size_t(x)].top;
                if (picturedBy(g, t) && g.surfaces[size_t(t)].texture == texture) f(x, y, g.surfaces[size_t(t)]);
            }
    };
    each([&](int, int, const gnd::Surface& s) { ++sizes[{spanOf(s.u), spanOf(s.v)}], ++all[keyOf(s)]; });
    std::array<int, 2> size{256, 256};
    most = 0;
    for (const auto& [k, n] : sizes)
        if (n > most && k[0] >= 16 && k[1] >= 16) most = n, size = k;
    std::array<int, 8> usual{};
    most = 0;
    for (const auto& [k, n] : all)
        if (n > most) most = n, usual = k;
    if (!most) return false;
    const auto repeat = [](int span) { return std::clamp(int(std::lround(256.0f / float(span))), 1, 8); };
    const int side = std::max(repeat(size[0]), repeat(size[1]));
    std::vector<std::map<std::array<int, 8>, int>> places(size_t(side) * size_t(side));
    each([&](int x, int y, const gnd::Surface& s) {
        ++places[size_t(y % side) * size_t(side) + size_t(x % side)][keyOf(s)];
    });
    out = Panel{};
    out.texture = texture, out.across = out.down = side;
    for (const auto& place : places) {
        const std::array<int, 8>* k = &usual;
        int n = 0;
        for (const auto& [key, count] : place)
            if (count > n) n = count, k = &key;
        std::array<float, 8> uv{};
        for (size_t e = 0; e < 8; ++e) uv[e] = float((*k)[e]) / 256.0f;
        out.cells.push_back(uv);
    }
    // is it planks? by its commonest pieces: a carpet's border alone may look like some. A beam's face is then the
    // calmest strip along them
    float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
    const auto pieceOf = [&](const std::array<int, 8>& k) {
        u0 = v0 = 1e9f, u1 = v1 = -1e9f;
        for (size_t e = 0; e < 4; ++e) {
            const float u = float(k[e * 2]) / 256.0f, v = float(k[e * 2 + 1]) / 256.0f;
            u0 = std::min(u0, u), u1 = std::max(u1, u), v0 = std::min(v0, v), v1 = std::max(v1, v);
        }
        return smallOf(picture, u0, v0, u1, v1);
    };
    std::vector<std::pair<int, const std::array<int, 8>*>> pieces;
    for (const auto& [k, n] : all) pieces.push_back({n, &k});
    std::stable_sort(pieces.begin(), pieces.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    int wood = 0, asked = 0;
    for (size_t i = 0; i < std::min<size_t>(pieces.size(), 6); ++i)
        asked += pieces[i].first, wood += planksOf(pieceOf(*pieces[i].second)) ? pieces[i].first : 0;
    out.planks = wood * 10 >= asked * 6;
    if (!out.planks) return true;
    const std::vector<float> small = pieceOf(usual);
    const Like like = likeOf(small);
    constexpr int kStrip = 14;  // of kSmall across: some three units
    float calm = 1e9f;
    int at = 0;
    for (int s = 0; s + kStrip <= kSmall; s += 2) {
        const Like one =
            like.linesDown ? likeOf(small, s, 0, s + kStrip, kSmall) : likeOf(small, 0, s, kSmall, s + kStrip);
        if (one.spread < calm) calm = one.spread, at = s;
    }
    const float from = (float(at) + 0.5f) / float(kSmall), to = (float(at + kStrip) - 0.5f) / float(kSmall);
    for (int edge = 0; edge < 2; ++edge)
        for (int end = 0; end < 2; ++end) {
            const float over = edge ? to : from, along = float(end);
            out.beam[edge][end][0] = like.linesDown ? u0 + (u1 - u0) * over : u0 + (u1 - u0) * along;
            out.beam[edge][end][1] = like.linesDown ? v0 + (v1 - v0) * along : v0 + (v1 - v0) * over;
        }
    return true;
}

bool sameFace(const Wall& a, const Wall& b) {  // whatever the light on them
    return a.texture == b.texture && a.top == b.top && a.foot == b.foot && a.tall == b.tall && a.run == b.run;
}

// plaster: the calmest small piece of its wall's middle, mirrored from cell to cell
bool wallPanel(const Wall& wall, const PictureOf& pictureOf, Panel& out) {
    Pixels picture;
    if (wall.texture < 0 || wall.run.empty() || !pictureOf(wall.texture, picture)) return false;
    const float u0 = wall.run.front()[0], piece = wall.run.front()[1] - u0;
    const float perUnit = (wall.foot - wall.top) / std::max(wall.tall, 1.0f);
    constexpr float kPiece = 6.5f;  // units of the wall laid over a cell
    const float across = piece * kPiece / 10.0f, down = perUnit * kPiece;
    float calm = 1e9f, atU = u0, atV = wall.top;
    const float width = wall.run.back()[1] - u0;
    for (int i = 0; i <= 8; ++i)
        for (int j = 0; j <= 10; ++j) {
            const float u = u0 + (width - across) * float(i) / 8.0f;
            const float v = wall.top + (wall.foot - wall.top) * (0.2f + 0.45f * float(j) / 10.0f);
            const float drawn = drawnOn(smallOf(picture, u, v, u + across, v + down));
            if (drawn < calm) calm = drawn, atU = u, atV = v;
        }
    out = Panel{};
    out.texture = wall.texture, out.across = out.down = 2, out.drawn = calm;
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x) {
            std::array<float, 8> uv{};
            for (int e = 0; e < 4; ++e) {
                uv[size_t(e) * 2] = atU + across * float((e & 1) ^ x);
                uv[size_t(e) * 2 + 1] = atV + down * float((e >> 1) ^ y);
            }
            out.cells.push_back(uv);
        }
    for (int edge = 0; edge < 2; ++edge)
        for (int end = 0; end < 2; ++end)
            out.beam[edge][end][0] = atU + across * (0.1f + 0.8f * float(end)),
            out.beam[edge][end][1] = atV + down * (0.3f + 0.4f * float(edge));
    return true;
}

constexpr float kOff = 0.15f;  // a made wall before the makers' black face at the same place

// a wall from `from` up to the ceiling on the cell's side k; `over`: on top of a wall of the makers'
size_t layWall(Maker& m, const Plan& p, int x, int y, int k, const float from[2], bool over) {
    const Side& s = kSides[k];
    const int room = p.at(x, y);
    const Room& r = p.rooms[size_t(room)];
    const Wall& wall = r.wall;
    // its pieces side by side and back again; one even all over goes on a cell aside from storey to storey
    const auto pieceAt = [&](int storey) {
        const int along = (s.dx ? y : x) + (wall.even ? storey : 0), n = int(wall.run.size());
        // as seen from the room its pieces go from left to right: on two of the four sides the grid goes the other way
        const bool back = s.way == West || s.way == North;
        if (wall.joins) {
            const std::array<float, 2>& piece = wall.run[size_t(back ? n - 1 - along % n : along % n)];
            return std::array<float, 2>{back ? piece[1] : piece[0], back ? piece[0] : piece[1]};
        }
        const int at = along % (2 * n);
        const bool flip = at >= n;
        const std::array<float, 2>& piece = wall.run[size_t(flip ? 2 * n - 1 - at : at)];
        return std::array<float, 2>{flip ? piece[1] : piece[0], flip ? piece[0] : piece[1]};
    };
    // where the wall turns away from the room its end goes on by what it stands before the makers'
    const int tx = s.dx ? 0 : 1, ty = s.dx ? 1 : 0;
    const auto turns = [&](int way) {
        return p.at(x + tx * way, y + ty * way) == room && p.at(x + tx * way + s.dx, y + ty * way + s.dy) == room;
    };
    const float before = turns(-1) ? kOff : 0.0f, after = turns(1) ? kOff : 0.0f;
    float px[2], pz[2];
    for (int e = 0; e < 2; ++e) {
        const int c = e ? s.b : s.a;
        px[e] = m.placeX(float(x + (c & 1))) - float(s.dx) * kOff + float(tx) * (e ? after : -before);
        pz[e] = m.placeZ(float(y + (c >> 1))) - float(s.dy) * kOff + float(ty) * (e ? after : -before);
    }
    // its storeys from the ceiling down: the cornice under the ceiling, then wall alone, and on the floor the picture
    // whole - its own cornice as high as that of the makers' walls beside
    struct Storey {
        float from, to;  // shares of the height, from the top
        float vTop, vLow;
    };
    std::vector<Storey> storeys;
    const float tall = r.top - (from[0] + from[1]) / 2.0f;
    const auto upper = [&](float height, float share0, float share1) {
        const float body = wall.foot - wall.top;
        const float crown = wall.tall * wall.skirt, plain = wall.tall * (wall.skirt - wall.neck);
        if (height <= crown * 1.3f) {
            storeys.push_back({share0, share1, wall.top, wall.top + body * std::min(wall.skirt, height / wall.tall)});
            return;
        }
        const int count = std::max(1, int(std::lround((height - crown) / plain)));
        const float all = crown + plain * float(count);
        float at = 0.0f;
        for (int i = 0; i <= count; ++i) {
            const float h = i ? plain : crown;
            storeys.push_back({share0 + (share1 - share0) * at / all, share0 + (share1 - share0) * (at + h) / all,
                               wall.top + (i ? body * wall.neck : 0.0f), wall.top + body * wall.skirt});
            at += h;
        }
    };
    if (over) {
        upper(tall, 0.0f, 1.0f);
    } else if (tall <= wall.tall * 1.3f) {
        storeys.push_back({0.0f, 1.0f, wall.top, wall.foot});
    } else {
        const float split = (tall - wall.tall) / tall;
        upper(tall - wall.tall, 0.0f, split);
        storeys.push_back({split, 1.0f, wall.top, wall.foot});
    }
    const int corner[2][2] = {{x + (s.a & 1), y + (s.a >> 1)}, {x + (s.b & 1), y + (s.b >> 1)}};
    float light[2][3];
    for (int e = 0; e < 2; ++e) m.lightAt(corner[e][0], corner[e][1], room, light[e], false);
    const float mine = wall.bright * m.slope(s.way);
    for (const Storey& st : storeys) {
        const std::array<float, 2> u = pieceAt(int(&st - storeys.data()));
        float pos[4][3], uv[4][2], rgb[4][3];
        int corners[4][2];
        for (int e = 0; e < 4; ++e) {
            const int end = e & 1;
            const float share = e < 2 ? st.from : st.to;
            pos[e][0] = px[end], pos[e][2] = pz[end];
            pos[e][1] = -(r.top + (from[end] - r.top) * share);
            uv[e][0] = u[size_t(end)], uv[e][1] = e < 2 ? st.vTop : st.vLow;
            corners[e][0] = corner[end][0], corners[e][1] = corner[end][1];
            const float dim = 0.84f + 0.16f * std::min(1.0f, share * 1.6f);
            for (int q = 0; q < 3; ++q) rgb[e][q] = light[end][q] * mine * dim;
        }
        m.face(wall.texture, x, y, Way(s.way), pos, uv, rgb, corners);
    }
    return storeys.size();
}

// a step's side the makers left black or open, in the picture of what lies on it
bool layRiser(Maker& m, const gnd::Ground& g, const Plan& p, int x, int y, int k) {
    const Side& s = kSides[k];
    const int room = p.at(x, y);
    const Edge e = edgeOf(g, x, y, k);
    if (!e.inside || picturedBy(g, e.face) || e.rise() < 0.5f) return false;
    const gnd::Cell& over = g.cells[size_t(y + s.dy) * size_t(g.width) + size_t(x + s.dx)];
    const gnd::Cell& under = g.cells[size_t(y) * size_t(g.width) + size_t(x)];
    const int top = picturedBy(g, over.top) ? over.top : under.top;
    if (!picturedBy(g, top)) return false;
    const gnd::Surface& f = g.surfaces[size_t(top)];
    float u0 = f.u[0], v0 = f.v[0], u1 = f.u[3], v1 = f.v[3];
    const float part = std::min(1.0f, e.rise() / g.zoom);
    const int corner[2][2] = {{x + (s.a & 1), y + (s.a >> 1)}, {x + (s.b & 1), y + (s.b >> 1)}};
    float pos[4][3], uv[4][2], rgb[4][3];
    int corners[4][2];
    for (int i = 0; i < 4; ++i) {
        const int end = i & 1;
        m.lightAt(corner[end][0], corner[end][1], room, rgb[i], false);
        for (float& c : rgb[i]) c *= 0.72f * m.slope(s.way);
        pos[i][0] = m.placeX(float(corner[end][0])) - float(s.dx) * kOff;
        pos[i][1] = -(i < 2 ? e.other[end] : e.mine[end]);
        pos[i][2] = m.placeZ(float(corner[end][1])) - float(s.dy) * kOff;
        uv[i][0] = u0 + (u1 - u0) * float(end), uv[i][1] = v0 + (v1 - v0) * (i < 2 ? 0.0f : part);
        corners[i][0] = corner[end][0], corners[i][1] = corner[end][1];
    }
    m.face(f.texture, x, y, Way(s.way), pos, uv, rgb, corners);
    return true;
}

void layCeiling(Maker& m, const Plan& p, int x, int y) {
    const int room = p.at(x, y);
    const Room& r = p.rooms[size_t(room)];
    const std::array<float, 8>& uvs =
        r.panel.cells[size_t(y % r.panel.down) * size_t(r.panel.across) + size_t(x % r.panel.across)];
    float pos[4][3], uv[4][2], rgb[4][3];
    int corners[4][2];
    for (int e = 0; e < 4; ++e) {
        const int cx = x + (e & 1), cy = y + (e >> 1);
        pos[e][0] = m.placeX(float(cx)), pos[e][1] = -r.top, pos[e][2] = m.placeZ(float(cy));
        uv[e][0] = uvs[size_t(e) * 2], uv[e][1] = uvs[size_t(e) * 2 + 1];
        corners[e][0] = cx, corners[e][1] = cy;
        m.lightAt(cx, cy, room, rgb[e]);
        for (float& c : rgb[e]) c *= r.panel.planks ? 0.66f : 0.68f;
    }
    m.face(r.panel.texture, x, y, Down, pos, uv, rgb, corners);
}

// its beams: across the shorter side of a small room, both ways in a hall
size_t layBeams(Maker& m, const Plan& p, int room) {
    const Room& r = p.rooms[size_t(room)];
    if (r.cells < 6) return 0;
    const int lx = r.x1 - r.x0, ly = r.y1 - r.y0;
    const bool hall = std::min(lx, ly) >= 14, alongZ = lx >= ly;
    const int bay = hall ? 5 : 4;
    const float half = r.panel.planks ? 1.7f : 2.4f, deep = r.panel.planks ? 3.0f : 2.2f;
    const float shade = r.panel.planks ? 0.42f : 0.74f;
    const auto linesOf = [&](int from, int len) {
        std::vector<int> at;
        const int n = std::max(1, int(std::lround(float(len) / float(bay))));
        for (int i = 1; i < n; ++i) at.push_back(from + int(std::lround(float(len) * float(i) / float(n))));
        return at;
    };
    size_t count = 0;
    const auto lay = [&](bool z, int at, int cell, float low) {  // along z (or x) on the line `at`, over its cell
        float ends[2][3];
        int corner[2][2];
        for (int e = 0; e < 2; ++e) {
            corner[e][0] = z ? at : cell + e, corner[e][1] = z ? cell + e : at;
            m.lightAt(corner[e][0], corner[e][1], room, ends[e]);
        }
        // its one side, its foot, its other side
        const float over[3][2] = {{-half, -half}, {-half, half}, {half, half}};
        const float up[3][2] = {{r.top, r.top - low}, {r.top - low, r.top - low}, {r.top - low, r.top}};
        const Way way[3] = {z ? West : South, Down, z ? East : North};
        const float tone[3] = {0.80f, 1.0f, 0.66f};
        for (int f = 0; f < 3; ++f) {
            float pos[4][3], uv[4][2], rgb[4][3];
            int corners[4][2];
            // drawn up as the eye comes to the ceiling: its sides to nothing, its foot behind the ceiling's planks
            const float flush = -r.top - (way[f] == Down ? 0.2f : 0.0f);
            const float drawnTo[4] = {flush, flush, flush, flush};
            for (int e = 0; e < 4; ++e) {
                const int edge = e >> 1, end = e & 1;
                const float a = float(at), c = float(cell + end);
                pos[e][0] = z ? m.placeX(a) + over[f][edge] : m.placeX(c);
                pos[e][1] = -up[f][edge];
                pos[e][2] = z ? m.placeZ(c) : m.placeZ(a) + over[f][edge];
                const int way2 = (cell & 1) ? 1 - end : end;  // mirrored from cell to cell
                uv[e][0] = r.panel.beam[edge][way2][0], uv[e][1] = r.panel.beam[edge][way2][1];
                corners[e][0] = corner[end][0], corners[e][1] = corner[end][1];
                for (int q = 0; q < 3; ++q) rgb[e][q] = ends[end][q] * shade * tone[f];
            }
            m.face(r.panel.texture, z ? at : cell, z ? cell : at, way[f], pos, uv, rgb, corners, drawnTo);
            ++count;
        }
    };
    if (hall || alongZ)
        for (const int at : linesOf(r.x0, lx))
            for (int y = r.y0; y < r.y1; ++y)
                if (p.at(at - 1, y) == room && p.at(at, y) == room) lay(true, at, y, deep);
    if (hall || !alongZ)
        for (const int at : linesOf(r.y0, ly))
            for (int x = r.x0; x < r.x1; ++x)
                if (p.at(x, at - 1) == room && p.at(x, at) == room) lay(false, at, x, deep * 0.92f);
    return count;
}

}  // namespace

bool natural(const Room& r, Site site) {
    const bool houses = site != Site::Dungeon;
    const bool open = r.walled < 0.30f;
    if (open && r.flat < (houses ? 0.70f : 0.96f)) return true;
    // a mine, a hall broken through to a cave: the rock lies about in it. Not where it is but a skirt along built walls
    // (the Kamidal tunnels: level all over, 69-95 % walled)
    if (houses || r.steep < 0.08f) return false;
    return (r.sloped >= 0.15f && (open || r.flat < 0.90f)) || r.panel.drawn > 0.15f;
}

Plan plan(const gnd::Ground& g, const std::vector<uint8_t>& walk, const std::vector<uint8_t>& decks,
          const PictureOf& pictureOf, Site site) {
    Plan p;
    if (g.width <= 0 || g.height <= 0 || g.cells.size() < size_t(g.width) * size_t(g.height)) return p;
    p.width = g.width, p.height = g.height;
    findRooms(g, walk, p);
    if (!p.known()) return p;
    p.regions = p.of;
    measure(g, walk, decks, p);
    findLight(g, p);
    findWalls(g, pictureOf, p);
    enum : uint8_t { kBuilt, kCave, kNone };
    std::vector<uint8_t> kinds(p.rooms.size(), kBuilt);
    bool caves = false, built = false;
    std::vector<size_t> plastered;  // the rooms whose ceiling is of a wall's picture
    const auto plasterOf = [&](size_t n, Panel& out) {  // as another's of the same wall, else found
        const Wall& wall = p.rooms[n].wall;
        for (const size_t other : plastered)
            if (sameFace(p.rooms[other].wall, wall)) return out = p.rooms[other].panel, true;
        if (!wallPanel(wall, pictureOf, out)) return false;
        plastered.push_back(n);
        return true;
    };
    for (size_t n = 1; n < p.rooms.size(); ++n) {
        Room& r = p.rooms[n];
        Panel floor, plaster;
        const bool laid = floorPanel(g, p, int(n), pictureOf, floor);
        if (laid && floor.planks) r.panel = floor;
        else if (plasterOf(n, plaster)) r.panel = plaster;
        else if (laid) r.panel = floor;
        // its floor models one walks on, high over the ground: nothing of its walls is known here
        if (r.decks > 0.5f) kinds[n] = kNone;
        else if (natural(r, site)) kinds[n] = kCave;
        // a great open ground without a wall of its makers': a court
        else if (site == Site::Grounds && r.walled < 0.05f && r.cells > 4000) kinds[n] = kNone;
        // no wall of its makers to go by, no planks: a ceiling of the floor's own picture over nothing is no room
        else if (r.wall.texture < 0 && !r.panel.planks) kinds[n] = kNone;
        caves = caves || kinds[n] == kCave, built = built || kinds[n] == kBuilt;
        if (kinds[n] != kBuilt) r.cells = 0;
    }
    if (caves) p.caves.assign(p.of.size(), 0);
    for (size_t i = 0; i < p.of.size(); ++i) {
        const uint8_t kind = kinds[p.of[i]];
        const bool walked = walk.size() == p.of.size() ? walk[i] != 0 : p.of[i] != 0;
        if (kind == kCave) p.caves[i] = walked ? 1 : 0;
        if (walked && (!p.of[i] || kind == kNone) && picturedBy(g, g.cells[i].top)) ++p.bare;
        if (kind != kBuilt) p.of[i] = 0;
    }
    if (!built) p.rooms.resize(1);
    return p;
}

void leaveOpen(Plan& p, const std::vector<uint8_t>& courts) {
    for (uint16_t& room : p.of)
        if (room && room < courts.size() && courts[room]) p.rooms[room].cells = 0, room = 0, ++p.bare;
}

void rise(Plan& p, float zoom, const std::vector<shellmesh::Thing>& things) {
    std::vector<std::vector<float>> tops(p.rooms.size());
    std::vector<uint8_t> outer(p.rooms.size(), 0);
    for (const shellmesh::Thing& t : things) {
        const int x = int(std::floor(t.x / zoom + 0.5f * float(p.width)));
        const int y = int(std::floor(t.z / zoom + 0.5f * float(p.height)));
        const int room = p.at(x, y);
        if (room && t.top > p.rooms[size_t(room)].top + 4.0f) tops[size_t(room)].push_back(t.top);
        if (t.outer) outer[size_t(room)] = 1;
    }
    leaveOpen(p, outer);
    for (size_t n = 1; n < p.rooms.size(); ++n) {
        Room& r = p.rooms[n];
        const size_t least = size_t(r.cells) / 1500;  // a great hall is not raised for one thing of it
        std::vector<float>& v = tops[n];
        if (v.size() <= least) continue;
        std::sort(v.begin(), v.end(), [](float a, float b) { return a > b; });
        const float side = float(std::min(r.x1 - r.x0, r.y1 - r.y0)) * zoom;
        r.top = std::max(r.top, std::min(v[least] + 0.5f, r.floor + std::clamp(side, 40.0f, kMostTall)));
    }
}

Built build(const gnd::Ground& g, const Plan& p, const Lights& lights) {
    Built b;
    if (!p.known()) return b;
    Maker walls(g, p, lights), ceilings(g, p, lights);
    for (int y = 0; y < p.height; ++y)
        for (int x = 0; x < p.width; ++x) {
            const int room = p.at(x, y);
            if (!room) continue;
            const Room& r = p.rooms[size_t(room)];
            if (r.wall.texture >= 0 && !r.wall.run.empty())
                for (int k = 0; k < 4; ++k) {
                    if (p.at(x + kSides[k].dx, y + kSides[k].dy) == room) {
                        b.risers += layRiser(walls, g, p, x, y, k) ? 1 : 0;
                        continue;
                    }
                    const Edge e = edgeOf(g, x, y, k);
                    const bool over = e.inside && e.rise() > 5.0f && picturedBy(g, e.face);
                    const float* from = over ? e.other : e.mine;
                    if (r.top - (from[0] + from[1]) / 2.0f < 0.6f) continue;
                    (over ? b.over : b.own) += layWall(walls, p, x, y, k, from, over);
                }
            if (r.panel.texture >= 0) layCeiling(ceilings, p, x, y), ++b.panels;
        }
    for (int n = 1; n < int(p.rooms.size()); ++n)
        if (p.rooms[size_t(n)].panel.texture >= 0) b.beams += layBeams(ceilings, p, n);
    b.walls = walls.mesh(&b.wallsOf), b.ceilings = ceilings.mesh(&b.ceilingsOf);
    return b;
}

}  // namespace uagfx::roomshell
