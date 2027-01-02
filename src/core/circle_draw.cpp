#include "core/circle_draw.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace uagfx::herocircle {
namespace {

constexpr float kTurn = 6.28318531f;

uint32_t colour(uint32_t rgb, float a) {  // multiplied by its alpha
    a = std::clamp(a, 0.0f, 1.0f);
    const auto part = [a](uint32_t c) { return uint32_t(float(c & 255) * a + 0.5f); };
    return uint32_t(a * 255 + 0.5f) << 24 | part(rgb >> 16) << 16 | part(rgb >> 8) << 8 | part(rgb);
}
uint32_t mixed(uint32_t a, uint32_t b, float q) {
    q = std::clamp(q, 0.0f, 1.0f);
    const auto part = [&](int at) {
        const float from = float(a >> at & 255), to = float(b >> at & 255);
        return uint32_t(from + (to - from) * q + 0.5f) << at;
    };
    return part(16) | part(8) | part(0);
}

// The sheet's pictures and plain colours laid about the circle's middle, lengths in units
struct Pen {
    uaui::Triangles& to;
    const Sheet& sheet;
    float x, y, unit;

    int at(float dx, float dy, uint32_t argb, float u, float v) const {
        to.points.push_back({x + dx * unit, y + dy * unit, argb, u, v});
        return int(to.points.size()) - 1;
    }
    int plain(float dx, float dy, uint32_t argb) const {
        const Place& w = sheet.of(Part::White);
        return at(dx, dy, argb, (float(w.x) + float(w.side) / 2) / float(sheet.picture.width),
                  (float(w.y) + float(w.side) / 2) / float(sheet.picture.height));
    }
    // ... of a picture, the colour over its own; (px, py) from the picture's middle in its own units
    int of(Part p, float dx, float dy, uint32_t argb, float px, float py) const {
        const Place& s = sheet.of(p);
        const float half = float(s.side) / 2, k = half / s.reach;
        return at(dx, dy, argb, (float(s.x) + half + px * k) / float(sheet.picture.width),
                  (float(s.y) + half + py * k) / float(sheet.picture.height));
    }
    void three(int a, int b, int c) const { to.indices.insert(to.indices.end(), {a, b, c}); }
    void four(int a, int b, int c, int d) const { three(a, b, c), three(b, d, c); }  // a-b beside c-d

    void whole(Part p, float dx, float dy, float size, uint32_t argb, float turn = 0) const {
        if (!(argb >> 24) || size <= 0) return;
        const float r = sheet.of(p).reach, co = std::cos(turn), si = std::sin(turn);
        int c[4];
        for (int i = 0; i < 4; ++i) {
            const float px = i & 1 ? r : -r, py = i & 2 ? r : -r;
            c[i] = of(p, dx + (px * co - py * si) * size, dy + (px * si + py * co) * size, argb, px, py);
        }
        four(c[0], c[1], c[2], c[3]);
    }

    // A piece of a tube with round ends, from `from` by `turn` clockwise: of the picture `p` (the whole lit ring), or
    // plain (Part::White); its edges fade out over a pixel
    void piece(Part p, float in, float out, float from, float turn, uint32_t argb) const {
        if (turn < 0.01f || !(argb >> 24)) return;
        const bool ring = turn > kTurn - 0.01f;
        if (ring) turn = kTurn;
        const float half = 0.5f / unit, m = (in + out) / 2, h = (out - in) / 2;
        const auto point = [&](float px, float py, uint32_t c) {
            return p == Part::White ? plain(px, py, c) : of(p, px, py, c, px, py);
        };
        const int n = std::max(2, int(std::ceil(turn * out * unit / 6)));
        int before = -1;
        for (int i = 0; i <= n; ++i) {
            const float a = from + turn * float(i) / float(n), co = std::cos(a), si = std::sin(a);
            const int row = int(to.points.size());
            point(co * (in - half), si * (in - half), 0), point(co * (in + half), si * (in + half), argb);
            point(co * (out - half), si * (out - half), argb), point(co * (out + half), si * (out + half), 0);
            if (before >= 0)
                for (int k = 0; k < 3; ++k) four(before + k, before + k + 1, row + k, row + k + 1);
            before = row;
        }
        if (ring) return;
        for (const bool end : {false, true}) {
            const float a = end ? from + turn : from, x0 = std::cos(a) * m, y0 = std::sin(a) * m;
            constexpr int kSides = 8;
            const int middle = point(x0, y0, argb);
            int last = -1;
            for (int i = 0; i <= kSides; ++i) {
                const float b = a + (end ? 0.0f : kTurn / 2) + kTurn / 2 * float(i) / kSides;
                const float co = std::cos(b), si = std::sin(b);
                const int row = point(x0 + co * (h - half), y0 + si * (h - half), argb);
                point(x0 + co * (h + half), y0 + si * (h + half), 0);
                if (last >= 0) three(middle, last, row), four(last, last + 1, row, row + 1);
                last = row;
            }
        }
    }
};

struct Sea {
    uint32_t top, middle, deep, back, line, front;
};
constexpr Sea kGreen{0x3FB95A, 0x1F7F3B, 0x0B3C1A, 0x1D8239, 0xD7FFDD, 0x40BE5C};
constexpr Sea kRed{0xFF5F50, 0xB92A20, 0x4D0E0A, 0xA3251D, 0xFFE2DD, 0xFF4636};
constexpr uint32_t kLost = 0xFFB3A6, kLostBand = 0xFFCFC6;

// The ball's liquid: between its surface and the glass, or another's surface; `of(y)` its colour at a height
struct Liquid {
    const Pen& pen;
    float r, tall;  // the glass'; the waves' height over their own
    double ms;
    static constexpr int kColumns = 36;

    float level(float share) const { return r - 2 * r * share; }
    float top(float share, float px, float phase) const {
        return level(share) + (tall > 0 ? wave(px, ms, phase) * tall : 0);
    }
    template <class Of>
    void body(float share, float phase, std::initializer_list<float> rows, const Of& of, float down = -1e6f) const {
        const float soft = 1 / pen.unit;
        int before = -1;
        const int high = int(rows.size()) + 4;  // over the surface, at it, the rows, the glass, past it
        for (int i = 0; i <= kColumns; ++i) {
            const float px = -r * std::cos(kTurn / 2 * float(i) / kColumns);
            const float end = std::sqrt(std::max(0.0f, r * r - px * px));
            const float from = std::clamp(std::max(top(share, px, phase), down), -end, end);
            const int row = int(pen.to.points.size());
            const float fade = from < end ? soft : 0;  // none of it here: no thin line along the glass either
            pen.plain(px, std::max(-end, from - fade), 0), pen.plain(px, from, of(from));
            for (const float at : rows) {
                const float y = std::clamp(at, from, end);
                pen.plain(px, y, of(y));
            }
            pen.plain(px, end, of(end)), pen.plain(px, end + fade, 0);
            if (before >= 0)
                for (int k = 0; k + 1 < high; ++k) pen.four(before + k, before + k + 1, row + k, row + k + 1);
            before = row;
        }
    }
    void surface(float share, uint32_t argb) const {
        const float y = level(share), reach = std::sqrt(std::max(0.0f, r * r - y * y));
        const float half = 0.45f, soft = 0.5f / pen.unit, firm = std::max(0.0f, half - soft);
        constexpr int kParts = 28;
        int before = -1;
        for (int i = 0; i <= kParts; ++i) {
            const float px = -reach + 2 * reach * float(i) / kParts, at = top(share, px, 0);
            const int row = int(pen.to.points.size());
            pen.plain(px, at - half - soft, 0), pen.plain(px, at - firm, argb);
            pen.plain(px, at + firm, argb), pen.plain(px, at + half + soft, 0);
            if (before >= 0)
                for (int k = 0; k < 3; ++k) pen.four(before + k, before + k + 1, row + k, row + k + 1);
            before = row;
        }
    }
};

void liquid(const Pen& pen, const Shown& s, const Liquid& q, const Sea& sea) {
    if (s.lostShown > 0 && s.lost > s.hp)
        q.body(s.lost, 0, {}, [&](float) { return colour(kLost, 0.8f * s.lostShown); });
    if (s.hp <= 0) return;
    if (s.hp < 0.995f)
        q.body(std::min(1.0f, s.hp + 0.025f), 2.4f, {}, [&](float) { return colour(sea.back, 0.55f); });
    const float top = q.level(s.hp), deep = std::max(0.01f, q.r - top), third = top + 0.3f * deep;
    q.body(s.hp, 0, {third}, [&](float y) {
        const float at = (y - top) / deep;
        return colour(at < 0.3f ? mixed(sea.top, sea.middle, at / 0.3f)
                                : mixed(sea.middle, sea.deep, (at - 0.3f) / 0.7f), 1);
    });
    if (s.hp < 0.995f) q.surface(s.hp, colour(sea.line, 1));
    if (!s.moving) return;
    for (int i = 0; i < 7; ++i) {  // bubbles on their way up
        const double way = s.ms * (0.00022 + 0.00006 * (i % 3)) + i * 0.37;
        const float up = float(way - std::floor(way));
        const float px = (-0.72f + 0.24f * float(i) + 0.03f * float(std::sin(s.ms * 0.002 + i * 2))) * q.r;
        const float y = q.r - up * 2 * q.r, r = 0.55f + 0.3f * float(i % 3);
        const float room = std::sqrt(std::max(0.0f, q.r * q.r - px * px)) - std::fabs(y) - r;
        if (room <= 0 || y < top + 1.5f) continue;
        pen.whole(Part::Dot, px, y, r / 2, colour(0xFFFFFF, 0.3f * std::min(1.0f, room / 2)));
    }
}

void lit(const Pen& pen, Part p, const Tube& t, float share) {
    const float turn = t.turn * std::clamp(share, 0.0f, 1.0f), from = t.back ? t.from + t.turn - turn : t.from;
    pen.piece(p, t.in, t.out, from, turn, 0xFFFFFFFF);
    if (turn < 0.01f || turn > kTurn - 0.01f) return;
    const float a = t.back ? from : from + turn, m = (t.in + t.out) / 2, w = t.out - t.in;  // its front sparks
    pen.whole(Part::Spark, std::cos(a) * m, std::sin(a) * m, 0.8f * w / 3, 0xFFFFFFFF);
}

}  // namespace

float wave(float across, double ms, float phase) {
    return float(std::sin(double(across) * 0.17 + ms * 0.0022 + double(phase)) * 0.8 +
                 std::sin(double(across) * 0.31 - ms * 0.0031 + double(phase)) * 0.5);
}

void draw(const Sheet& sheet, const Figures& figures, const Shown& s, float x, float y, float unit, Drawn& to) {
    to.clear();
    if (sheet.look == CircleLook::Plain || sheet.picture.width <= 0 || !(unit > 0)) return;
    const bool orb = sheet.look == CircleLook::Orb;
    const float hole = holeOf(sheet.look).r;
    const Pen under{to.under, sheet, x, y, unit}, over{to.over, sheet, x, y, unit};
    under.whole(Part::Alarm, 0, 0, 1, colour(0xFFFFFF, s.alarm));
    under.whole(orb && s.low ? Part::GroundLow : Part::Ground, 0, 0, 1, 0xFFFFFFFF);

    const Sea& sea = s.low ? kRed : kGreen;
    const Liquid q{under, hole + 0.3f, s.hp > 0.995f ? 0 : 1 + 3.2f * s.slosh, s.ms};
    if (orb) {
        liquid(under, s, q, sea);
        under.whole(Part::Front, 0, 0, 1, 0xFFFFFFFF);
    } else {
        const Tube t = hpTube(sheet.look);
        if (s.lostShown > 0 && s.lost > s.hp)
            under.piece(Part::White, t.in, t.out, t.from + t.turn * s.hp, t.turn * (s.lost - s.hp),
                        colour(kLostBand, s.lostShown));
        lit(under, s.low ? Part::HpLow : Part::Hp, t, s.hp);
    }
    lit(under, Part::Sp, spTube(sheet.look), s.sp);

    // the light of a blow, a healing, a skill, a new level - over the portrait, behind the character
    const Pen& light = figures.art ? over : under;
    const float round = figures.art && orb ? kOrbArt / hole : 1;
    light.whole(Part::Round, 0, 0, round, colour(0xFF3C2C, 0.42f * s.flash));
    light.whole(Part::Round, 0, 0, round, colour(0x8CFFAA, 0.3f * s.heal));
    light.whole(Part::Round, 0, 0, round, colour(0x78AAFF, 0.3f * s.cast));
    light.whole(Part::Round, 0, 0, round, colour(0xFFCD60, 0.5f * s.gold));
    light.whole(Part::Rays, 0, 0, round, colour(0xFFFFFF, 0.55f * s.gold), s.turn);

    const int all = figures.art ? 1 : figures.counts.all();
    if (figures.side > 0 && all > 0 && figures.picture.width > 0 && figures.unit > 0) {
        const int i = std::clamp(s.picture, 0, all - 1), n = std::max(1, figures.across), side = figures.side;
        const float left = float(i % n * (side + 1)), high = float(i / n * (side + 1));
        const float w = float(figures.picture.width), h = float(figures.picture.height);
        // dot for dot at the size they were made for
        const float half = float(side) / 2 * unit / figures.unit;
        for (int k = 0; k < 4; ++k) {
            const float right = k & 1 ? 1.0f : 0.0f, under = k & 2 ? 1.0f : 0.0f;
            to.person.points.push_back({x + (2 * right - 1) * half, y + (2 * under - 1) * half, 0xFFFFFFFF,
                                        (left + right * float(side)) / w, (high + under * float(side)) / h});
        }
        to.person.indices = {0, 1, 2, 1, 3, 2};
    }
    if (orb && figures.art) over.whole(Part::ArtRim, 0, 0, 1, 0xFFFFFFFF);
    if (orb && !figures.art && s.hp > 0) {  // the liquid before its chest
        const Liquid before{over, hole, q.tall, s.ms};
        before.body(s.hp, 1.3f, {}, [&](float at) { return colour(sea.front, 0.5f * (at - 11) / (hole - 11)); }, 11);
    }
    over.whole(Part::Plate, 0, plateOf(sheet.look).down, s.bump, 0xFFFFFFFF);
}

}  // namespace uagfx::herocircle
