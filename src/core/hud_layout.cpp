#include "core/hud_layout.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace uagfx::hudlayout {
namespace {

const char* const kKeys[kParts] = {"character", "minimap", "buffs",   "tracker", "hotbar",
                                   "target",    "party",   "chat",    "hunt",    "mvp",  // .278, .280
                                   "hotbar2",   "hotbar3", "hotbar_own", "next_step"};  // 3.0.27-beta.15 (idea 12)

float within(float size) { return std::clamp(size, kLeastSize, kMostSize); }

// The nearest line one of a box's edges (or its middle) can move to, nearer than `far`: the shift and the line
struct Best {
    int shift = 0, line = -1, far = 0;
    void take(int from, int to) {
        const int d = to - from;
        if (std::abs(d) < far && (line < 0 || std::abs(d) < std::abs(shift))) {
            shift = d;
            line = to;
        }
    }
};

}  // namespace

const char* keyOf(Part p) { return int(p) < kParts ? kKeys[int(p)] : ""; }

Layout parse(const std::string& text) {
    Layout out;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream words(line);
        std::string key;
        int anchor = 0;
        float dx = 0, dy = 0, size = 1;
        if (!(words >> key >> anchor >> dx >> dy >> size) || anchor < -1 || anchor > 11 || !std::isfinite(dx) ||
            !std::isfinite(dy) || !std::isfinite(size))
            continue;
        for (int i = 0; i < kParts; ++i)
            if (key == kKeys[i]) out[size_t(i)] = Place{anchor >= 0, std::max(anchor, 0), dx, dy, within(size)};
    }
    return out;
}

std::string fileText(const Layout& layout) {
    return "# uaRO interface layout: put it into uaro-graphics\\ui\\layouts and take it in Alt+O\n" + text(layout);
}

Snapped onGrid(const Snapped& at, float step) {
    if (step < 1) return at;
    Snapped out = at;
    const auto line = [step](int v) { return int(std::lround(std::round(float(v) / step) * step)); };
    if (at.guideX < 0) out.x = out.guideX = line(at.x);
    if (at.guideY < 0) out.y = out.guideY = line(at.y);
    return out;
}

Box placeholderOf(Part p, float scale, int targetW, int targetH) {
    // the concept's sizes and places (its pixels, 1920 x 1080): from the screen's edges, `m` apart
    struct Usual {
        int w, h;
        int col, row;  // 0 left / top, 1 middle, 2 right / bottom
        int dx, dy;    // further in from that edge (or down from the middle)
    };
    constexpr int m = 12;
    static const Usual kUsual[kParts] = {
        {300, 96, 0, 0, 0, 0},           // character
        {180, 180, 2, 0, 0, 0},          // minimap
        {180, 40, 2, 0, 0, 188},         // buffs: under the minimap
        {220, 140, 2, 0, 188, 0},        // tracker: left of the minimap
        {480, 56, 1, 2, 0, 0},           // hotbar
        {300, 80, 1, 0, 0, 0},           // target
        {220, 200, 0, 0, 0, 104},        // party: under the character block
        {440, 220, 0, 2, 0, 0},          // chat
        {240, 120, 2, 1, 0, 0},          // hunt
        {300, 80, 1, 0, 0, 88},          // mvp: under the target's card
        {524, 60, 1, 2, 0, 64},          // 3.0.27-beta.15 (idea 12): the second bar over the hotbar
        {524, 60, 1, 2, 0, 128},         // the third over it
        {680, 60, 1, 2, 0, 192},         // the own cells over them
        {250, 150, 2, 0, 0, 240}};       // 3.0.27-beta.89: the newcomer's card, under the buffs
    if (int(p) >= kParts) return Box{};
    const Usual& u = kUsual[int(p)];
    const auto px = [scale](int v) { return int(std::lround(float(v) * scale)); };
    Box b{0, 0, px(u.w), px(u.h)};
    b.x = u.col == 0 ? px(m + u.dx) : u.col == 2 ? targetW - px(m + u.dx) - b.w : (targetW - b.w) / 2;
    b.y = u.row == 0 ? px(m + u.dy) : u.row == 2 ? targetH - px(m + u.dy) - b.h : (targetH - b.h) / 2 + px(u.dy);
    b.x = std::clamp(b.x, 0, std::max(0, targetW - b.w));
    b.y = std::clamp(b.y, 0, std::max(0, targetH - b.h));
    return b;
}

std::string text(const Layout& layout) {
    std::string out;
    for (int i = 0; i < kParts; ++i) {
        const Place& p = layout[size_t(i)];
        if (!p.moved && std::fabs(p.size - 1) < 1e-3f) continue;
        char line[96];
        std::snprintf(line, sizeof line, "%s %d %.1f %.1f %.2f\n", kKeys[i], p.moved ? p.anchor : -1, p.dx, p.dy,
                      p.size);
        out += line;
    }
    return out;
}

void apply(const Place& p, float k, int targetW, int targetH, int w, int h, int& x, int& y, int foot) {
    if (!p.moved || k <= 0) return;
    const bool topKept = p.anchor >= 9;  // 3.0.11-beta.261: the middle row by the part's top
    const float fx = float(p.anchor % 3) * 0.5f, fy = topKept ? 0.5f : float(p.anchor / 3) * 0.5f;
    const float own = topKept ? 0.0f : fy;  // the part's own point: its top, its middle or its bottom
    x = int(std::lround(fx * float(targetW) + p.dx * k - fx * float(w)));
    y = int(std::lround(fy * float(targetH) + p.dy * k - own * float(h)));
    x = std::clamp(x, 0, std::max(0, targetW - w));
    y = std::clamp(y, 0, std::max(0, targetH - foot - h));
}

Place placeOf(const Box& b, float k, int targetW, int targetH, float size) {
    Place p;
    p.moved = true;
    p.size = within(size);
    if (k <= 0 || targetW <= 0 || targetH <= 0) return p;
    const float cx = float(b.x) + float(b.w) / 2, cy = float(b.y) + float(b.h) / 2;
    const int column = cx < float(targetW) / 3 ? 0 : cx < float(targetW) * 2 / 3 ? 1 : 2;
    const int row = cy < float(targetH) / 3 ? 0 : cy < float(targetH) * 2 / 3 ? 1 : 2;
    p.anchor = row == 1 ? 9 + column : column + 3 * row;  // 3.0.11-beta.261: the middle row by the top
    const float fx = float(column) * 0.5f, fy = float(row) * 0.5f, own = row == 1 ? 0.0f : fy;
    p.dx = (float(b.x) + fx * float(b.w) - fx * float(targetW)) / k;
    p.dy = (float(b.y) + own * float(b.h) - fy * float(targetH)) / k;
    return p;
}

Box solidIn(const Box& b, const Box& picture, float k) {
    const auto edge = [within = int(std::ceil(k))](int of, int its) { return std::abs(of - its) <= within ? its : of; };
    const int x = edge(b.x, picture.x), y = edge(b.y, picture.y);
    return Box{x, y, std::max(1, edge(b.x + b.w, picture.x + picture.w) - x),
               std::max(1, edge(b.y + b.h, picture.y + picture.h) - y)};
}

Snapped snap(const Box& m, const std::vector<Box>& others, int targetW, int targetH, int within, int foot) {
    Best bx{0, -1, within}, by{0, -1, within};
    bx.take(m.x, 0);
    bx.take(m.x + m.w, targetW);
    bx.take(m.x + m.w / 2, targetW / 2);
    by.take(m.y, 0);
    by.take(m.y + m.h, targetH - foot);
    by.take(m.y + m.h / 2, targetH / 2);
    for (const Box& o : others) {
        for (const int edge : {o.x, o.x + o.w}) bx.take(m.x, edge);
        for (const int edge : {o.x, o.x + o.w}) bx.take(m.x + m.w, edge);
        for (const int edge : {o.y, o.y + o.h}) by.take(m.y, edge);
        for (const int edge : {o.y, o.y + o.h}) by.take(m.y + m.h, edge);
    }
    return Snapped{m.x + (bx.line >= 0 ? bx.shift : 0), m.y + (by.line >= 0 ? by.shift : 0), bx.line, by.line};
}

static bool meets(const Box& b, const std::vector<Box>& others) {
    for (const Box& o : others)
        if (b.x < o.x + o.w && b.x + b.w > o.x && b.y < o.y + o.h && b.y + b.h > o.y) return true;
    return false;
}

Box clearOf(const Box& moving, const std::vector<Box>& others, int targetW, int targetH, int gap) {
    const auto overlaps = [&](const Box& b) { return meets(b, others); };
    if (!overlaps(moving)) return moving;
    const auto kept = [&](Box b) {
        b.x = std::clamp(b.x, 0, std::max(0, targetW - b.w));
        b.y = std::clamp(b.y, 0, std::max(0, targetH - b.h));
        return b;
    };
    const auto far = [&](const Box& b) {
        return int64_t(b.x - moving.x) * (b.x - moving.x) + int64_t(b.y - moving.y) * (b.y - moving.y);
    };
    // beside each of the others, then beside them again from there: the nearest place clear of them all
    std::vector<Box> tried{moving};
    Box best = moving;
    int64_t bestFar = -1;
    for (int round = 0; round < 3 && bestFar < 0; ++round) {
        std::vector<Box> next;
        for (const Box& from : tried)
            for (const Box& o : others)
                for (const Box& b : {Box{o.x - from.w - gap, from.y, from.w, from.h},
                                     Box{o.x + o.w + gap, from.y, from.w, from.h},
                                     Box{from.x, o.y - from.h - gap, from.w, from.h},
                                     Box{from.x, o.y + o.h + gap, from.w, from.h}}) {
                    const Box c = kept(b);
                    if (!overlaps(c)) {
                        if (bestFar < 0 || far(c) < bestFar) {
                            best = c;
                            bestFar = far(c);
                        }
                    } else if (next.size() < 256) {
                        next.push_back(c);
                    }
                }
        tried = std::move(next);
    }
    return best;
}

Box Aside::at(const Box& usual, const std::vector<Box>& others, int targetW, int targetH, int gap, uint64_t ms) {
    constexpr uint64_t kBackMs = 10000, kAgainMs = 500;
    const bool clear = !meets(usual, others);
    if (!clear) busyAt_ = ms;
    if (clear && (!aside_ || ms - busyAt_ >= kBackMs)) {
        aside_ = false;
        return usual;
    }
    const Box stood{x_, y_, usual.w, usual.h};
    if (aside_ && x_ + usual.w <= targetW && y_ + usual.h <= targetH && !meets(stood, others)) return stood;
    aside_ = false;
    if (ms < againAt_) return usual;
    const Box beside = clearOf(usual, others, targetW, targetH, gap);
    if (meets(beside, others)) {
        againAt_ = ms + kAgainMs;
        return usual;
    }
    aside_ = true, x_ = beside.x, y_ = beside.y;
    return beside;
}

void Aside::standsBy(const Box& p) {
    if (p.x == by_.x && p.y == by_.y && p.w == by_.w && p.h == by_.h) return;
    by_ = p;
    aside_ = false;
    againAt_ = 0;
}

int Room::at(int height) const { return over ? std::max(top, bottom - height) : top; }

Room roomBy(int top, int tall, int need, int gap, int edge, int floor) {
    const Room under{top + tall + gap, floor, false}, over{edge, top - gap, true};
    const int below = under.bottom - under.top;
    return below >= need || below >= over.bottom - over.top ? under : over;
}

float stepped(float size, int steps) {
    const float v = std::round((size + float(steps) * kSizeStep) / kSizeStep) * kSizeStep;
    return within(v);
}

bool dragStarts(float movedPx, float k, uint64_t heldMs) {
    return heldMs >= kHoldMs && k > 0 && movedPx >= kMoveGame * k;
}

Corner cornerOf(int part, const Box& b, int side, int targetW, int targetH, std::optional<bool> held) {
    const int over = side / 3, atRight = b.x + b.w - over, atLeft = b.x + over - side;
    Corner c{part, b, {}, held.value_or(atRight + side > targetW && atLeft >= 0)};
    const auto kept = [side](int v, int end) { return std::clamp(v, 0, std::max(0, end - side)); };
    c.mark = Box{kept(c.left ? atLeft : atRight, targetW), kept(b.y + b.h - over, targetH), side, side};
    return c;
}

static float reachOf(const Box& b, bool left, int x, int y) {
    return std::hypot(float(x - (left ? b.x + b.w : b.x)), float(y - b.y));
}

Pull pullOf(const Box& picture, bool left, float size, int x, int y) {
    return Pull{picture, left, size, reachOf(picture, left, x, y)};
}

Place pulled(const Pull& p, int x, int y, float k, int targetW, int targetH) {
    const float size = stepped(p.size * reachOf(p.box, p.left, x, y) / std::max(1.0f, p.reach), 0);
    const float grow = size / std::max(0.01f, p.size);
    const int w = int(std::lround(float(p.box.w) * grow)), h = int(std::lround(float(p.box.h) * grow));
    return placeOf(Box{p.left ? p.box.x + p.box.w - w : p.box.x, p.box.y, w, h}, k, targetW, targetH, size);
}

int markShown(const std::vector<Corner>& parts, int x, int y, const std::function<bool(int x, int y)>& covered,
              int now) {
    const auto in = [&](const Box& b) { return x >= b.x && y >= b.y && x < b.x + b.w && y < b.y + b.h; };
    const auto seen = [&](const Corner& c) {
        return covered(c.mark.x + c.mark.w / 2, c.mark.y + c.mark.h / 2) ? -1 : c.part;
    };
    for (const Corner& c : parts)
        if (c.part == now && in(c.mark)) return seen(c);
    for (const Corner& c : parts)
        if (in(c.box) || in(c.mark)) return seen(c);
    return -1;
}

}  // namespace uagfx::hudlayout
