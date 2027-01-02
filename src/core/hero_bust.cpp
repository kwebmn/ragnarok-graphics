#include "core/hero_bust.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace uagfx::herobust {
namespace {

// What of a frame is kept about the head's middle, in the game's pixels: aside, over it, under it (the chest)
constexpr int kAside = 41, kOver = 51, kUnder = 36;
constexpr int kMostFrames = 8;  // of an action: more of them go by every second, third ...

using Rgba = std::array<float, 5>;  // premultiplied, 0..255; the last: how much of it is the head with its headgear

// The picture of its first layer: where a head's middle is
const spritefile::Layer* firstOf(const Piece& p, size_t action, size_t frame) {
    if (!p.act || action >= p.act->actions.size()) return nullptr;
    const auto& frames = p.act->actions[action];
    if (frames.empty()) return nullptr;
    for (const spritefile::Layer& l : frames[frame % frames.size()].layers)
        if (l.index >= 0) return &l;
    return nullptr;
}
size_t framesOf(const Piece& p, size_t action) {
    return p.act && action < p.act->actions.size() ? p.act->actions[action].size() : 0;
}

bool cellOf(const Figure& f, size_t action, size_t bodyFrame, size_t headFrame, Cell& out, int& headX, int& headY) {
    const bool bodied = framesOf(f.body, action) > 0;
    const spritefile::Layer* middle = firstOf(f.head, action, headFrame);
    if (!middle) return false;
    bool bodyOver = false;
    if (f.layers && bodied) bodyOver = spritefile::bodyOverHead(*f.layers, action, bodyFrame);
    std::vector<spritefile::Part> parts, heads;
    const auto put = [&](std::vector<spritefile::Part>& to, const Piece& p, size_t frame, bool base) {
        const size_t n = framesOf(p, action);
        if (!p.sprite || !n) return;
        spritefile::Part part;
        part.sprite = p.sprite, part.act = p.act, part.action = action, part.frame = frame % n, part.body = base;
        part.bigger = p.bigger;
        to.push_back(part);
    };
    for (const spritefile::HeroLayer layer : spritefile::heroLayers(bodyOver)) {
        using L = spritefile::HeroLayer;
        if (layer == L::Body) {
            put(parts, f.body, bodyFrame, bodied);
            continue;
        }
        const Piece* p = layer == L::Head     ? &f.head
                         : layer == L::Low    ? &f.low
                         : layer == L::Middle ? &f.middle
                         : layer == L::Top    ? &f.top
                                              : nullptr;
        if (!p) continue;
        put(parts, *p, headFrame, layer == L::Head && !bodied);
        put(heads, *p, headFrame, layer == L::Head);
    }
    spritefile::Image whole, head;
    int footX = 0, footY = 0, headFootX = 0, headFootY = 0;
    if (!spritefile::compose(parts, whole, footX, footY, kTimes) ||
        !spritefile::compose(heads, head, headFootX, headFootY, kTimes))
        return false;
    const int hx = headFootX + middle->x * kTimes, hy = headFootY + middle->y * kTimes;  // its middle in `head`
    headX = middle->x, headY = middle->y;
    const auto anchorOf = [&](const Piece& p, size_t frame) -> const std::pair<int, int>* {
        const auto& frames = p.act->actions[action];
        const auto& anchors = frames[frame % frames.size()].anchors;
        return anchors.empty() ? nullptr : &anchors[0];
    };
    if (bodied) {
        const auto *neck = anchorOf(f.body, bodyFrame), *own = anchorOf(f.head, headFrame);
        if (neck && own) headX += neck->first - own->first, headY += neck->second - own->second;
    }
    // what is about the head, no wider than what shows of it
    const int mx = footX + headX * kTimes, my = footY + headY * kTimes;
    int x0 = std::max(0, mx - kAside * kTimes), x1 = std::min(whole.w, mx + kAside * kTimes);
    int y0 = std::max(0, my - kOver * kTimes), y1 = std::min(whole.h, my + kUnder * kTimes);
    int left = x1, right = x0, top = y1, bottom = y0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            if (whole.argb[size_t(y) * size_t(whole.w) + size_t(x)] >> 24)
                left = std::min(left, x), right = std::max(right, x + 1), top = std::min(top, y),
                bottom = std::max(bottom, y + 1);
    if (left >= right || top >= bottom) return false;
    out.left = left - mx, out.top = top - my;
    out.im.w = right - left, out.im.h = bottom - top;
    out.im.argb.resize(size_t(out.im.w) * size_t(out.im.h));
    out.head.assign(out.im.argb.size(), 0);
    for (int y = 0; y < out.im.h; ++y) {
        std::copy_n(whole.argb.begin() + std::ptrdiff_t(size_t(top + y) * size_t(whole.w) + size_t(left)), out.im.w,
                    out.im.argb.begin() + std::ptrdiff_t(size_t(y) * size_t(out.im.w)));
        const int from = hy + out.top + y;
        if (from < 0 || from >= head.h) continue;
        for (int x = std::max(0, -(hx + out.left)); x < std::min(out.im.w, head.w - hx - out.left); ++x)
            out.head[size_t(y) * size_t(out.im.w) + size_t(x)] =
                uint8_t(head.argb[size_t(from) * size_t(head.w) + size_t(hx + out.left + x)] >> 24);
    }
    return true;
}

// The weights a row of `n` pixels is made from another of `from` by: each of the new ones the mean of what it covers,
// its edges kept (Catmull and Rom's); `at` where the new row begins in the old one, `step` its pixels' way in it
struct Taps {
    int first = 0;
    std::vector<float> w;
};
std::vector<Taps> tapsOf(int n, int from, double at, double step) {
    std::vector<Taps> out(static_cast<size_t>(n));
    const double wide = std::max(1.0, step);
    for (int i = 0; i < n; ++i) {
        const double middle = at + (i + 0.5) * step - 0.5;
        const int a = int(std::floor(middle - 2 * wide)), b = int(std::ceil(middle + 2 * wide));
        Taps& t = out[size_t(i)];
        t.first = std::clamp(a, 0, from);
        double sum = 0;
        std::vector<double> w;
        for (int k = a; k <= b; ++k) {
            const double d = std::fabs(k - middle) / wide;
            const double v = d < 1   ? 1.5 * d * d * d - 2.5 * d * d + 1
                             : d < 2 ? -0.5 * d * d * d + 2.5 * d * d - 4 * d + 2
                                     : 0;
            sum += v;  // past its edges there is nothing: those weights count, their pixels are see-through
            if (k >= t.first && k < from) w.push_back(v);
        }
        for (const double v : w) t.w.push_back(float(v / sum));
    }
    return out;
}

// `im` with its corner at (left, top), `k` of the new pixels to one of it, into a square of `side`
std::vector<Rgba> drawn(const spritefile::Image& im, const std::vector<uint8_t>& head, double left, double top,
                        double k, int side) {
    const std::vector<Taps> across = tapsOf(side, im.w, -left / k, 1 / k), down = tapsOf(side, im.h, -top / k, 1 / k);
    std::vector<Rgba> rows(size_t(side) * size_t(im.h), Rgba{}), out(size_t(side) * size_t(side), Rgba{});
    for (int y = 0; y < im.h; ++y)
        for (int x = 0; x < side; ++x) {
            const Taps& t = across[size_t(x)];
            Rgba& d = rows[size_t(y) * size_t(side) + size_t(x)];
            for (size_t i = 0; i < t.w.size(); ++i) {
                const size_t at = size_t(y) * size_t(im.w) + size_t(t.first) + i;
                const uint32_t c = im.argb[at];
                const float a = float(c >> 24) / 255 * t.w[i];
                d[0] += float(c >> 16 & 255) * a, d[1] += float(c >> 8 & 255) * a, d[2] += float(c & 255) * a;
                d[3] += 255 * a;
                if (at < head.size()) d[4] += float(head[at]) * t.w[i];
            }
        }
    for (int y = 0; y < side; ++y) {
        const Taps& t = down[size_t(y)];
        for (size_t i = 0; i < t.w.size(); ++i) {
            const Rgba* row = &rows[(size_t(t.first) + i) * size_t(side)];
            const float w = t.w[i];
            for (int x = 0; x < side; ++x)
                for (size_t c = 0; c < 5; ++c) out[size_t(y) * size_t(side) + size_t(x)][c] += row[x][c] * w;
        }
    }
    for (Rgba& p : out) {  // the kernel's over- and undershoot
        p[3] = std::clamp(p[3], 0.0f, 255.0f);
        for (const size_t c : {0, 1, 2, 4}) p[c] = std::clamp(p[c], 0.0f, p[3]);
    }
    return out;
}

// A shadow: how dark each pixel under `from` is - what `of` it says spread by `spread` pixels, `down` of them lower
std::vector<float> shadowOf(const std::vector<Rgba>& from, size_t of, int side, float spread, int down) {
    const int reach = std::max(1, int(std::ceil(spread * 3)));
    std::vector<float> w(size_t(2 * reach + 1)), rows(from.size(), 0.0f), out(from.size(), 0.0f);
    float sum = 0;
    for (int i = -reach; i <= reach; ++i)
        sum += w[size_t(i + reach)] = std::exp(-float(i) * float(i) / (2 * spread * spread));
    for (float& v : w) v /= sum;
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            const float a = from[size_t(y) * size_t(side) + size_t(x)][of] / 255;
            if (a <= 0) continue;
            for (int i = std::max(-reach, -x); i <= std::min(reach, side - 1 - x); ++i)
                rows[size_t(y) * size_t(side) + size_t(x + i)] += a * w[size_t(i + reach)];
        }
    for (int y = 0; y < side; ++y)
        for (int i = -reach; i <= reach; ++i) {
            const int at = y - down - i;
            if (at < 0 || at >= side) continue;
            for (int x = 0; x < side; ++x)
                out[size_t(y) * size_t(side) + size_t(x)] +=
                    rows[size_t(at) * size_t(side) + size_t(x)] * w[size_t(i + reach)];
        }
    return out;
}

void lay(herocircle::Figures& to, int i) {  // room for `i` squares in rows
    to.across = 6;
    to.picture.width = std::min(i, to.across) * (to.side + 1);
    to.picture.height = (i + to.across - 1) / to.across * (to.side + 1);
    to.picture.px.assign(size_t(to.picture.width) * size_t(to.picture.height), 0u);
}
uint32_t* cornerOf(herocircle::Figures& to, int i) {
    return &to.picture.px[size_t(i / to.across * (to.side + 1)) * size_t(to.picture.width) +
                          size_t(i % to.across * (to.side + 1))];
}
uint32_t packed(const Rgba& p) {
    const auto part = [](float v) { return uint32_t(std::clamp(v, 0.0f, 255.0f) + 0.5f); };
    return part(p[3]) << 24 | part(p[0]) << 16 | part(p[1]) << 8 | part(p[2]);
}

}  // namespace

std::vector<int> usedOf(const spritefile::Sprite& sprite, const spritefile::Act& act) {
    std::vector<int> used;
    for (const size_t action : kActions) {
        if (action >= act.actions.size()) continue;
        for (const spritefile::Frame& f : act.actions[action])
            for (const spritefile::Layer& l : f.layers)
                if (l.type == 0 && l.index >= 0 && size_t(l.index) < sprite.palette.size() &&
                    std::find(used.begin(), used.end(), l.index) == used.end())
                    used.push_back(l.index);
    }
    return used;
}

bool cut(const Figure& figure, Bust& out) {
    out = Bust{};
    int x0 = 0, y0 = 0;  // the head of the first one
    int* const counts[4] = {&out.counts.stand, &out.counts.ready, &out.counts.hurt, &out.counts.cast};
    for (size_t i = 0; i < 4; ++i) {
        const size_t action = kActions[i];
        // standing, the head's frames are its looks about it, the body's its breath: the head's are shown
        const Piece& by = i == 0 || !framesOf(figure.body, action) ? figure.head : figure.body;
        const size_t n = i == 0 ? std::min<size_t>(3, framesOf(by, action)) : framesOf(by, action);
        const size_t step = std::max<size_t>(1, (n + kMostFrames - 1) / kMostFrames);
        for (size_t f = 0; f < n; f += step) {
            Cell c;
            int x = 0, y = 0;
            if (!cellOf(figure, action, i == 0 ? 0 : f, f, c, x, y)) continue;
            if (out.cells.empty()) x0 = x, y0 = y;
            c.dx = std::clamp(0.3f * float(x - x0), -2.2f, 2.2f);
            c.dy = std::clamp(0.3f * float(y - y0), -2.2f, 2.2f);
            int left = 0, right = 0, high = 0;  // of the hats and the hair over the chest
            for (int j = 0; j < std::min(c.im.h, -c.top); ++j)
                for (int k = 0; k < c.im.w; ++k)
                    if (c.head[size_t(j) * size_t(c.im.w) + size_t(k)]) {
                        left = std::min(left, c.left + k), right = std::max(right, c.left + k + 1);
                        high = std::max(high, -(c.top + j));
                    }
            out.left = std::max(out.left, -float(left) / kTimes - c.dx);
            out.right = std::max(out.right, float(right) / kTimes + c.dx);
            out.high = std::max(out.high, float(high) / kTimes - c.dy);
            out.cells.push_back(std::move(c));
            ++*counts[i];
        }
        if (i == 0 && out.cells.empty()) return false;
    }
    return true;
}

herocircle::Figures stand(const Bust& bust, CircleLook look, bool hat, float unit) {
    herocircle::Figures to;
    if (bust.cells.empty() || look == CircleLook::Plain || !(unit > 0)) return to;
    const herocircle::Hole hole = herocircle::holeOf(look);
    // as large as it may be with nothing of it past the circle's own square; a bare head higher than one in a hat
    const float room = herocircle::kHalf - 0.4f;
    const float down = hole.down * std::clamp((bust.high - 13) / 13, 0.1f, 1.0f);
    const float size = std::min({hole.size, (room + down) / std::max(1.0f, bust.high),
                                 room / std::max({1.0f, bust.left, bust.right})});
    to.unit = unit, to.side = 2 * int(std::lround(herocircle::kHalf * unit));
    to.counts = bust.counts;
    const int all = int(bust.cells.size());
    lay(to, all + 1);
    const float k = size * unit / kTimes, half = float(to.side) / 2;
    for (int i = 0; i <= all; ++i) {
        const bool grey = i == all;  // fallen: the first of them once more, without its colours
        const Cell& c = bust.cells[grey ? 0 : size_t(i)];
        const std::vector<Rgba> im =
            drawn(c.im, c.head, double(half + c.dx * size * unit) + double(c.left) * k,
                  double(half + (down + c.dy * size) * unit) + double(c.top) * k, k, to.side);
        const float spread = 1.2f * unit;
        const int lower = int(std::lround(0.8f * unit));
        const std::vector<float> dark = shadowOf(im, 3, to.side, spread, lower);
        const std::vector<float> hatDark = hat ? shadowOf(im, 4, to.side, spread, lower) : std::vector<float>{};
        uint32_t* const row = cornerOf(to, i);
        for (int y = 0; y < to.side; ++y)
            for (int x = 0; x < to.side; ++x) {
                const size_t at = size_t(y) * size_t(to.side) + size_t(x);
                const float px = (float(x) + 0.5f - half) / unit, py = (float(y) + 0.5f - half) / unit;
                // all of it within the hole; over the circle's middle its hat past the hole too, fading out beside it
                const float in = std::clamp((hole.r - std::hypot(px, py)) * unit + 0.5f, 0.0f, 1.0f);
                const float past = hat ? (1 - in) * std::clamp((-1 - py) / 3, 0.0f, 1.0f) : 0;
                if (in <= 0 && past <= 0) continue;
                Rgba p = im[at];
                if (grey) p[0] = p[1] = p[2] = 0.8f * (0.3f * p[0] + 0.59f * p[1] + 0.11f * p[2]);
                const float own = p[3] > 0 ? p[4] / p[3] : 0;  // the hat's part of it
                const float shade = 0.6f * std::min(1.0f, dark[at]) * (255 - p[3]);  // its shadow under it
                const float hats = past > 0 ? 0.6f * std::min(1.0f, hatDark[at]) * (255 - p[4]) : 0;
                for (size_t c = 0; c < 3; ++c) p[c] *= in + past * own;
                p[3] = (p[3] + shade) * in + (p[4] + hats) * past;
                row[size_t(y) * size_t(to.picture.width) + size_t(x)] = packed(p);
            }
    }
    return to;
}

herocircle::Figures portrait(const panel::Picture& art, CircleLook look, float unit) {
    herocircle::Figures to;
    if (art.width <= 0 || art.height <= 0 || look == CircleLook::Plain || !(unit > 0)) return to;
    const bool orb = look == CircleLook::Orb;
    const float r = orb ? herocircle::kOrbArt : herocircle::holeOf(look).r;
    to.unit = unit, to.side = 2 * int(std::lround(herocircle::kHalf * unit));
    to.art = true;
    to.counts.stand = 1;
    lay(to, 1);
    spritefile::Image im;
    im.w = art.width, im.h = art.height, im.argb = art.px;
    const double k = 2.0 * double(r * unit) / art.width, corner = double(to.side) / 2 - double(r * unit);
    const std::vector<Rgba> px = drawn(im, {}, corner, corner, k, to.side);
    uint32_t* const row = cornerOf(to, 0);
    const float middle = float(to.side) / 2;
    for (int y = 0; y < to.side; ++y)
        for (int x = 0; x < to.side; ++x) {
            const float d = std::hypot(float(x) + 0.5f - middle, float(y) + 0.5f - middle) / unit;
            const float in = std::clamp((r - d) * unit + 0.5f, 0.0f, 1.0f);
            if (in <= 0) continue;
            Rgba p = px[size_t(y) * size_t(to.side) + size_t(x)];
            const float lit = 1 - 0.5f * std::clamp((d / r - 0.74f) / 0.26f, 0.0f, 1.0f);  // its edge in shade
            for (size_t c = 0; c < 3; ++c) p[c] *= lit * in;
            p[3] *= in;
            row[size_t(y) * size_t(to.picture.width) + size_t(x)] = packed(p);
        }
    return to;
}

}  // namespace uagfx::herobust
