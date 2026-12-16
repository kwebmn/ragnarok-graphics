#include "core/world_place.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>

#include "core/json.hpp"

namespace uagfx::worldplace {
namespace {

enum class Side { West, East, South, North, None };

// the edge of a w x h map the cell (x, y) lies within `reach` of - the nearest - or None further in
Side exitOf(int x, int y, int w, int h, int reach) {
    const int d[4] = {x, w - x, y, h - y};
    int best = 0;
    for (int k = 1; k < 4; ++k)
        if (d[k] < d[best]) best = k;
    return d[best] <= reach ? Side(best) : Side::None;
}

// how far the cell (x, y) of a w x h map lies from the edge facing a map it was entered from across `s`
int fromFacing(Side s, int x, int y, int w, int h) {
    switch (s) {
        case Side::South: return h - y;  // we left south: it lies south, we come in at its north edge
        case Side::North: return y;
        case Side::West: return w - x;
        case Side::East: return x;
        default: return 1 << 30;
    }
}

float overlap(float a0, float a1, float b0, float b1) { return std::min(a1, b1) - std::max(a0, b0); }

// the share of a w x h map with its middle at (x, z) that lies over a bw x bh one with its middle at (bx, bz)
float overShare(float x, float z, int w, int h, float bx, float bz, int bw, int bh) {
    const float ox = overlap(x - float(w) * 0.5f, x + float(w) * 0.5f, bx - float(bw) * 0.5f, bx + float(bw) * 0.5f);
    const float oz = overlap(z - float(h) * 0.5f, z + float(h) * 0.5f, bz - float(bh) * 0.5f, bz + float(bh) * 0.5f);
    return ox > 0.0f && oz > 0.0f && w > 0 && h > 0 ? ox * oz / (float(w) * float(h)) : 0.0f;
}

// where a warp from cell (ax, ay) of `at` (its middle where the edges touch: px, pz) to (bx, by) of m puts m: its
// middle where their edges touch (dx, dz) and the landing rule's move from there across that edge (inX, inZ: the
// warp's landing on the warp); false - the warp leads across no edge of at to the facing one of m
bool byWarp(const Map& at, float px, float pz, const Map& m, int ax, int ay, int bx, int by, float& dx, float& dz,
            float& inX, float& inZ) {
    const Side s = exitOf(ax, ay, at.w, at.h, kExitReach);
    if (s == Side::None || fromFacing(s, bx, by, m.w, m.h) > kLandReach) return false;
    // along the edge: the warp's cell beside its landing; across it: the edges touching, the landing on the warp
    const float alongX = px + (float(ax) - float(at.w) * 0.5f) - (float(bx) - float(m.w) * 0.5f);
    const float alongZ = pz + (float(ay) - float(at.h) * 0.5f) - (float(by) - float(m.h) * 0.5f);
    inX = inZ = 0.0f;
    if (s == Side::South || s == Side::North) {
        dx = alongX;
        dz = pz + (s == Side::South ? -1.0f : 1.0f) * float(at.h + m.h) * 0.5f;
        inZ = alongZ - dz;
    } else {
        dz = alongZ;
        dx = px + (s == Side::West ? -1.0f : 1.0f) * float(at.w + m.w) * 0.5f;
        inX = alongX - dx;
    }
    return true;
}

}  // namespace

std::vector<Link> linksOf(const std::string& packJson) {
    std::vector<Link> out;
    json::Value v;
    std::string error;
    if (!json::parse(packJson, v, error)) return out;
    for (const json::Value& r : v["routes"].items()) {  // [map, x, y, dest, dx, dy, kind w|k|s, name, price, flags]
        const std::string from = r[size_t(0)].asString(), to = r[size_t(3)].asString();
        if (r[size_t(6)].asString() != "w" || from.empty() || to.empty() || from == to) continue;
        out.push_back(Link{from, int(r[size_t(1)].asInt()), int(r[size_t(2)].asInt()), to, int(r[size_t(4)].asInt()),
                           int(r[size_t(5)].asInt())});
    }
    return out;
}

void place(const Map& ours, std::vector<Map>& theirs, const std::vector<Link>& links, Rule rule) {
    const size_t n = theirs.size();
    std::vector<uint8_t> placed(n, 0);
    // 3.0.27-beta.8: dx, dz where the edges touch till the end (all asked there), the landing rule's moves after
    for (Map& m : theirs) m.via = 0, m.keep = true, m.inX = m.inZ = 0.0f;
    const auto mapAt = [&](int i) -> const Map& { return i < 0 ? ours : theirs[size_t(i)]; };
    const auto middleOf = [&](int i, float& x, float& z) {
        x = i < 0 ? 0.0f : theirs[size_t(i)].dx;
        z = i < 0 ? 0.0f : theirs[size_t(i)].dz;
    };
    const auto indexOf = [&](const std::string& name) {
        for (size_t i = 0; i < n; ++i)
            if (theirs[i].map == name) return int(i);
        return -1;
    };
    // 1. by the warps, from ours outwards: a map one leads to across an edge of one placed - their edges touching,
    // along it the warp's cell beside its landing
    std::deque<int> todo{-1};
    while (!todo.empty()) {
        const int p = todo.front();
        todo.pop_front();
        const Map& at = mapAt(p);
        float px = 0, pz = 0;
        middleOf(p, px, pz);
        for (const Link& k : links) {
            int q = -1, ax = 0, ay = 0, bx = 0, by = 0;
            if (k.from == at.map)
                q = indexOf(k.to), ax = k.x, ay = k.y, bx = k.tx, by = k.ty;
            else if (k.to == at.map)
                q = indexOf(k.from), ax = k.tx, ay = k.ty, bx = k.x, by = k.y;
            if (q < 0 || placed[size_t(q)]) continue;
            Map& m = theirs[size_t(q)];
            float dx = 0, dz = 0, inX = 0, inZ = 0;
            if (!byWarp(at, px, pz, m, ax, ay, bx, by, dx, dz, inX, inZ)) continue;
            if (std::fabs(dx - m.dx) > kWarpAside || std::fabs(dz - m.dz) > kWarpAside) continue;  // not this edge
            bool over = overShare(dx, dz, m.w, m.h, 0.0f, 0.0f, ours.w, ours.h) > kMostOver;
            for (size_t o = 0; o < n && !over; ++o)
                over = placed[o] && overShare(dx, dz, m.w, m.h, theirs[o].dx, theirs[o].dz, theirs[o].w,
                                              theirs[o].h) > kMostOver;
            if (over) continue;  // where another lies already: the world is not flat here
            m.dx = dx, m.dz = dz, m.via = 2;
            m.inX = (p < 0 ? 0.0f : at.inX) + inX, m.inZ = (p < 0 ? 0.0f : at.inZ) + inZ;  // with the one it is from
            placed[size_t(q)] = 1;
            todo.push_back(q);
        }
    }
    // 2. the others touching the placed maps they lie beside on the sheet: first those beside ours, then the rest by
    // any placed one (a corner's by its two sides' fields), ours' corner when nothing else
    const auto touch = [&](Map& m, int p, bool& xDone, bool& zDone) {
        const Map& b = mapAt(p);
        float bx = 0, bz = 0;
        middleOf(p, bx, bz);
        if (!xDone && overlap(m.t, m.t + m.sh, b.t, b.t + b.sh) > 1.0f) {
            if (std::fabs(m.l - (b.l + b.sw)) <= kSheetSlack)
                m.dx = bx + float(b.w + m.w) * 0.5f, xDone = true;
            else if (std::fabs(m.l + m.sw - b.l) <= kSheetSlack)
                m.dx = bx - float(b.w + m.w) * 0.5f, xDone = true;
            if (xDone) m.inX = p < 0 ? 0.0f : b.inX;  // 3.0.27-beta.8: with the one it touches
        }
        if (!zDone && overlap(m.l, m.l + m.sw, b.l, b.l + b.sw) > 1.0f) {  // the sheet's y down: below it is south
            if (std::fabs(m.t - (b.t + b.sh)) <= kSheetSlack)
                m.dz = bz - float(b.h + m.h) * 0.5f, zDone = true;
            else if (std::fabs(m.t + m.sh - b.t) <= kSheetSlack)
                m.dz = bz + float(b.h + m.h) * 0.5f, zDone = true;
            if (zDone) m.inZ = p < 0 ? 0.0f : b.inZ;
        }
    };
    for (int pass = 0; pass < 2; ++pass)
        for (size_t i = 0; i < n; ++i) {
            if (placed[i]) continue;
            Map& m = theirs[i];
            bool xDone = false, zDone = false;
            touch(m, -1, xDone, zDone);
            for (size_t p = 0; pass == 1 && p < n && !(xDone && zDone); ++p)
                if (placed[p] && p != i) touch(m, int(p), xDone, zDone);
            if (pass == 1 && !xDone && !zDone) {  // a corner of ours on the sheet
                const bool east = std::fabs(m.l - (ours.l + ours.sw)) <= kSheetSlack;
                const bool west = std::fabs(m.l + m.sw - ours.l) <= kSheetSlack;
                const bool south = std::fabs(m.t - (ours.t + ours.sh)) <= kSheetSlack;
                const bool north = std::fabs(m.t + m.sh - ours.t) <= kSheetSlack;
                if ((east || west) && (south || north)) {
                    m.dx = (east ? 1.0f : -1.0f) * float(ours.w + m.w) * 0.5f;
                    m.dz = (north ? 1.0f : -1.0f) * float(ours.h + m.h) * 0.5f;
                    xDone = zDone = true;
                }
            }
            if (xDone || zDone) m.via = 1, placed[i] = 1;
        }
    // 3. kept: by the warps' first, then the touching ones', then the sheet's - none over ours or one kept before it
    for (int via = 2; via >= 0; --via)
        for (size_t i = 0; i < n; ++i) {
            Map& m = theirs[i];
            if (m.via != via) continue;
            m.keep = overShare(m.dx, m.dz, m.w, m.h, 0.0f, 0.0f, ours.w, ours.h) <= kMostOver;
            for (size_t o = 0; o < n && m.keep; ++o)
                if (o != i && theirs[o].keep && (theirs[o].via > via || (theirs[o].via == via && o < i)))
                    m.keep = overShare(m.dx, m.dz, m.w, m.h, theirs[o].dx, theirs[o].dz, theirs[o].w, theirs[o].h) <=
                             kMostOver;
        }
    // 4. 3.0.27-beta.8: the landing rule's moves (Edges: none)
    for (Map& m : theirs) {
        if (rule != Rule::Landing) m.inX = m.inZ = 0.0f;
        m.dx += m.inX, m.dz += m.inZ;
    }
}

void placeNext(const Map& ours, const std::vector<Map>& placed, std::vector<Map>& next,
               const std::vector<Link>& links) {
    const size_t n = next.size();
    for (Map& m : next) m.via = 0, m.keep = true, m.inX = m.inZ = 0.0f;
    std::vector<float> tx(n, 0.0f), tz(n, 0.0f);  // where the edges touch, of those placed
    std::vector<uint8_t> done(n, 0);
    const auto indexOf = [&](const std::string& name) {
        for (size_t i = 0; i < n; ++i)
            if (next[i].map == name) return int(i);
        return -1;
    };
    const auto over = [&](float x, float z, const Map& m) {  // all where the edges touch
        if (overShare(x, z, m.w, m.h, 0.0f, 0.0f, ours.w, ours.h) > kMostOver) return true;
        for (const Map& o : placed)
            if (o.keep && overShare(x, z, m.w, m.h, o.dx - o.inX, o.dz - o.inZ, o.w, o.h) > kMostOver) return true;
        for (size_t o = 0; o < n; ++o)
            if (done[o] && overShare(x, z, m.w, m.h, tx[o], tz[o], next[o].w, next[o].h) > kMostOver) return true;
        return false;
    };
    std::deque<std::pair<bool, size_t>> todo;  // (one of next, its index)
    for (size_t i = 0; i < placed.size(); ++i)
        if (placed[i].keep) todo.push_back({false, i});
    while (!todo.empty()) {
        const auto [ofNext, i] = todo.front();
        todo.pop_front();
        const Map& at = ofNext ? next[i] : placed[i];
        const float px = ofNext ? tx[i] : at.dx - at.inX, pz = ofNext ? tz[i] : at.dz - at.inZ;
        for (const Link& k : links) {
            int q = -1, ax = 0, ay = 0, bx = 0, by = 0;
            if (k.from == at.map)
                q = indexOf(k.to), ax = k.x, ay = k.y, bx = k.tx, by = k.ty;
            else if (k.to == at.map)
                q = indexOf(k.from), ax = k.tx, ay = k.ty, bx = k.x, by = k.y;
            if (q < 0 || done[size_t(q)]) continue;
            Map& m = next[size_t(q)];
            float dx = 0, dz = 0, inX = 0, inZ = 0;
            if (!byWarp(at, px, pz, m, ax, ay, bx, by, dx, dz, inX, inZ)) continue;
            if (std::fabs(dx - m.dx) > kWarpAside || std::fabs(dz - m.dz) > kWarpAside || over(dx, dz, m)) continue;
            tx[size_t(q)] = dx, tz[size_t(q)] = dz;
            m.inX = at.inX + inX, m.inZ = at.inZ + inZ, m.via = 2;
            done[size_t(q)] = 1;
            todo.push_back({true, size_t(q)});
        }
    }
    for (size_t i = 0; i < n; ++i)
        if (done[i]) next[i].dx = tx[i] + next[i].inX, next[i].dz = tz[i] + next[i].inZ;
}

}  // namespace uagfx::worldplace
