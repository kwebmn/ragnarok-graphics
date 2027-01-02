#include "core/circle_sheet.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <numeric>
#include <utility>
#include <vector>

namespace uagfx::herocircle {
namespace {

constexpr float kTurn = 6.28318531f;
constexpr float rad(float degrees) { return degrees * kTurn / 360; }

struct Ink {  // straight, each 0..1
    float r = 0, g = 0, b = 0, a = 0;
};
constexpr Ink ink(uint32_t rgb, float a = 1) {
    return {float(rgb >> 16 & 255) / 255, float(rgb >> 8 & 255) / 255, float(rgb & 255) / 255, a};
}
struct Stop {
    float at;
    Ink ink;
};
Ink along(const Stop* stops, size_t n, float t) {
    if (t <= stops[0].at) return stops[0].ink;
    for (size_t i = 1; i < n; ++i) {
        if (t > stops[i].at) continue;
        const Ink &a = stops[i - 1].ink, &b = stops[i].ink;
        const float q = (t - stops[i - 1].at) / std::max(1e-6f, stops[i].at - stops[i - 1].at);
        return {a.r + (b.r - a.r) * q, a.g + (b.g - a.g) * q, a.b + (b.b - a.b) * q, a.a + (b.a - a.a) * q};
    }
    return stops[n - 1].ink;
}
Ink along(std::initializer_list<Stop> stops, float t) { return along(stops.begin(), stops.size(), t); }

// A metal's light going round a middle
using Metal = std::array<uint32_t, 7>;
constexpr Metal kSteel{0xF6F9FE, 0xAEB8C9, 0x485266, 0x99A4B8, 0x3D4659, 0xA9B3C5, 0xF6F9FE};
constexpr Metal kDim{0x9AA5B8, 0x5D687C, 0x262D3A, 0x4F596C, 0x222936, 0x5A6579, 0x9AA5B8};
constexpr Metal kGold{0xFFF8DC, 0xEFCA74, 0x8C5C1E, 0xECC069, 0x7A4D17, 0xE6BD62, 0xFFF8DC};
Ink metal(const Metal& m, float x, float y) {
    float q = (std::atan2(y, x) - rad(-130)) / kTurn;
    q -= std::floor(q);
    return along({{0, ink(m[0])}, {0.13f, ink(m[1])}, {0.35f, ink(m[2])}, {0.5f, ink(m[3])}, {0.65f, ink(m[4])},
                  {0.87f, ink(m[5])}, {1, ink(m[6])}},
                 q);
}

// How far along the light of two circles, one in the other, a place is (the small one's middle 0, `y0` off)
float between(float x, float y, float y0, float r0, float r1) {
    const float v = y - y0, dy = -y0, dr = r1 - r0;
    const float a = dr * dr - dy * dy, b = r0 * dr + v * dy, c = r0 * r0 - x * x - v * v;
    const float d = b * b - a * c;
    return a <= 0 || d < 0 ? 1.0f : (std::sqrt(d) - b) / a;
}

float ring(float x, float y, float r, float w) { return std::fabs(std::hypot(x, y) - r) - w / 2; }
// The distance to a piece of a ring with round ends
float band(float x, float y, float in, float out, float from, float turn) {
    const float m = (in + out) / 2, h = (out - in) / 2;
    if (turn > kTurn - 0.01f) return ring(x, y, m, 2 * h);
    float q = std::atan2(y, x) - from;
    q -= kTurn * std::floor(q / kTurn);
    if (q <= turn) return ring(x, y, m, 2 * h);
    const float end = q - turn < kTurn - q ? from + turn : from;
    return std::hypot(x - std::cos(end) * m, y - std::sin(end) * m) - h;
}

// One of the sheet's squares, its colours multiplied by their alpha
class Canvas {
public:
    Canvas(float reach, float unit)
        : unit_(unit), half_(int(std::ceil(reach * unit)) + 1), side_(2 * half_),
          px_(size_t(side_) * size_t(side_)) {}
    int side() const { return side_; }
    float reach() const { return float(half_) / unit_; }
    float in(float away) const { return std::clamp(0.5f - away * unit_, 0.0f, 1.0f); }  // a pixel's share inside
    float dot() const { return 1 / unit_; }
    // `of(x, y)` laid over what is there, within `most` of (x0, y0)
    template <class Of>
    void lay(float x0, float y0, float most, Of&& of) {
        const auto cell = [&](float v) { return int(std::floor(v * unit_)) + half_; };
        const int left = std::max(0, cell(x0 - most) - 1), right = std::min(side_ - 1, cell(x0 + most) + 1);
        const int top = std::max(0, cell(y0 - most) - 1), bottom = std::min(side_ - 1, cell(y0 + most) + 1);
        for (int j = top; j <= bottom; ++j)
            for (int i = left; i <= right; ++i) {
                const Ink c = of((float(i - half_) + 0.5f) / unit_, (float(j - half_) + 0.5f) / unit_);
                if (c.a <= 0) continue;
                Ink& d = px_[size_t(j) * size_t(side_) + size_t(i)];
                const float k = 1 - c.a;
                d = {c.r * c.a + d.r * k, c.g * c.a + d.g * k, c.b * c.a + d.b * k, c.a + d.a * k};
            }
    }
    void disc(float x0, float y0, float r, Ink c) {
        lay(x0, y0, r, [&](float x, float y) { return Ink{c.r, c.g, c.b, c.a * in(std::hypot(x - x0, y - y0) - r)}; });
    }
    void hoop(float r, float w, const Metal& m) {
        lay(0, 0, r + w, [&](float x, float y) {
            const float a = in(ring(x, y, r, w));
            return a > 0 ? faded(metal(m, x, y), a) : Ink{};
        });
    }
    static Ink faded(Ink c, float by) {
        c.a *= by;
        return c;
    }
    void copy(panel::Picture& to, int x, int y) const {
        const auto part = [](float v) { return uint32_t(std::clamp(v, 0.0f, 1.0f) * 255 + 0.5f); };
        for (int j = 0; j < side_; ++j)
            for (int i = 0; i < side_; ++i) {
                const Ink& c = px_[size_t(j) * size_t(side_) + size_t(i)];
                to.px[size_t(y + j) * size_t(to.width) + size_t(x + i)] =
                    part(c.a) << 24 | part(c.r) << 16 | part(c.g) << 8 | part(c.b);
            }
    }

private:
    float unit_;
    int half_, side_;
    std::vector<Ink> px_;
};

// The shadow it throws on the world
void shade(Canvas& c) {
    const float from = kHalf * 0.86f, to = kHalf * 1.12f;
    c.lay(0, 1, to, [&](float x, float y) {
        return ink(0, 0.5f * std::clamp((to - std::hypot(x, y - 1)) / (to - from), 0.0f, 1.0f));
    });
}
// What a tube runs in: dark, its outer edge in shadow
void channel(Canvas& c, float in, float out, float from = 0, float turn = kTurn) {
    c.lay(0, 0, out, [&](float x, float y) {
        const float a = c.in(band(x, y, in, out, from, turn));
        if (a <= 0) return Ink{};
        return Canvas::faded(along({{0, ink(0x262E3E, 0.9f)}, {0.5f, ink(0x0E121A, 0.94f)}, {1, ink(0x020408, 0.97f)}},
                                   (std::hypot(x, y) - in) / (out - in)),
                             a);
    });
}
// A lit tube as a whole ring, a little wider than it is: its edge is its triangles'
struct Light {
    uint32_t deep, main, bright, edge, line;
};
constexpr Light kGreen{0x15692C, 0x43CC60, 0xB3FBBD, 0x1D8239, 0xD7FFDD};
constexpr Light kRed{0x7A1711, 0xFF5548, 0xFFBDB3, 0xA3251D, 0xFFE2DD};
constexpr Light kBlue{0x1A3A8C, 0x4A86FF, 0xBCD5FF, 0x234FB0, 0xDFEAFF};
void tube(Canvas& c, const Tube& t, const Light& l) {
    const float w = t.out - t.in, more = 1.5f * c.dot();
    c.lay(0, 0, t.out + more, [&](float x, float y) {
        const float r = std::hypot(x, y);
        if (r < t.in - more || r > t.out + more) return Ink{};
        Ink sum;
        for (const float off : {-0.33f, 0.0f, 0.33f}) {  // a pixel is a good part of the tube's width
            const float q = (r + off * c.dot() - t.in) / w;
            Ink at = along({{0, ink(l.deep)}, {0.34f, ink(l.main)}, {0.68f, ink(l.bright)}, {0.86f, ink(l.main)},
                            {1, ink(l.edge)}},
                           q);
            const Ink line = ink(l.line);
            const float a = 0.75f * std::clamp(0.5f - (std::fabs(q - 0.69f) - 0.07f) * w * 3 / c.dot(), 0.0f, 1.0f);
            at = {at.r + (line.r - at.r) * a, at.g + (line.g - at.g) * a, at.b + (line.b - at.b) * a, 1};
            sum.r += at.r / 3, sum.g += at.g / 3, sum.b += at.b / 3;
        }
        sum.a = 1;
        return sum;
    });
}
// The light behind the character where no liquid is
void behind(Canvas& c, float r) {
    c.lay(0, 0, r, [&](float x, float y) {
        const float a = c.in(std::hypot(x, y) - r);
        return a <= 0 ? Ink{}
                      : Canvas::faded(along({{0, ink(0x5B7AA8)}, {0.55f, ink(0x2C3A56)}, {1, ink(0x141B29)}},
                                            (y + r) / (2 * r)),
                                      a);
    });
    c.lay(0, 0, r, [&](float x, float y) {
        const float a = c.in(std::hypot(x, y) - r);
        return ink(0xCEE2FF, 0.55f * a * std::clamp(1 - std::hypot(x, y + r * 0.2f) / (r * 0.95f), 0.0f, 1.0f));
    });
}
void edge(Canvas& c, float r, float most) {
    c.lay(0, 0, r, [&](float x, float y) {
        const float d = std::hypot(x, y);
        return ink(0, most * c.in(d - r) * std::clamp((d / r - 0.74f) / 0.26f, 0.0f, 1.0f));
    });
}

// A stone in gold: the top of two arcs
void gem(Canvas& c, float x0, float y0, float s) {
    const auto away = [](float x, float y, float k) {
        return (std::fabs(x) * 1.25f + std::fabs(y) - 1.25f * k) / std::hypot(1.25f, 1.0f);
    };
    c.lay(x0, y0, 1.25f * s + 1, [&](float x, float y) { return ink(0x4B2E0B, c.in(away(x - x0, y - y0, s))); });
    c.lay(x0, y0, 1.25f * s + 1, [&](float x, float y) {
        return Canvas::faded(metal(kGold, x - x0, y - y0), c.in(std::fabs(away(x - x0, y - y0, s)) - 0.4f));
    });
    const float k = 0.62f * s;
    c.lay(x0, y0, 1.25f * k + 1, [&](float x, float y) {
        const float q = ((x - x0) + (y - y0) + 2 * k) / (4 * k);
        return Canvas::faded(along({{0, ink(0xFFD0C4)}, {0.4f, ink(0xE2412F)}, {1, ink(0x6D0F0A)}}, q),
                             c.in(away(x - x0, y - y0, k)));
    });
}

void ground(Canvas& c, CircleLook look, bool low) {
    shade(c);
    if (look == CircleLook::Orb) {
        c.disc(0, 0, 30.8f, ink(0x0C1018));
        const float r = holeOf(look).r;
        c.lay(0, 0, r + 0.6f, [&](float x, float y) {
            const float t = between(x, y, -9, 2, r);
            const Ink glass = low ? along({{0, ink(0x6A3434)}, {0.6f, ink(0x3A1518)}, {1, ink(0x170607)}}, t)
                                  : along({{0, ink(0x3A4968)}, {0.6f, ink(0x1A2233)}, {1, ink(0x080B12)}}, t);
            return Canvas::faded(glass, c.in(std::hypot(x, y) - r - 0.6f));
        });
        return;
    }
    const float r = holeOf(look).r;
    if (look == CircleLook::Glass) {
        c.disc(0, 0, 30.8f, ink(0x0C1018));
        c.hoop(30.2f, 1.2f, kSteel);
        channel(c, 25, 29.4f);
        channel(c, 21.3f, 24.5f);
        c.hoop(20.9f, 0.8f, kDim);
        behind(c, r);
    } else {
        c.disc(0, 0, kHalf, ink(0x3A2409));
        c.hoop(29.5f, 2.5f, kGold);
        for (int i = 0; i < 48; ++i) {
            const float a = kTurn * (float(i) + 0.5f) / 48, x = std::cos(a) * 29.5f, y = std::sin(a) * 29.5f;
            c.disc(x + 0.18f, y + 0.22f, 0.62f, ink(0x462808, 0.75f));
            c.disc(x, y, 0.5f, ink(0xFFF1BD));
        }
        c.disc(0, 0, 28, ink(0x120C05));
        for (const Tube& t : {hpTube(look), spTube(look)}) channel(c, t.in - 0.3f, t.out + 0.3f, t.from, t.turn);
        c.hoop(22.9f, 1.1f, kGold);
        behind(c, r);
        gem(c, 0, -26, 3.6f);  // all of it within the circle's square
    }
    edge(c, r, 0.6f);
}

// What lies over the ball's liquid: the light behind the character's head, the glass' shade and shine, the rim
void front(Canvas& c) {
    const float r = holeOf(CircleLook::Orb).r;
    c.lay(0, 0, r + 1, [&](float x, float y) {
        return ink(0xE2F0FF, 0.42f * std::clamp(1 - std::hypot(x, y - 1) / 20, 0.0f, 1.0f));
    });
    edge(c, r, 0.62f);
    const float co = std::cos(rad(-28)), si = std::sin(rad(-28));
    c.lay(-8, -16, 14, [&](float x, float y) {
        const float px = x + 8, py = y + 16, ex = (px * co + py * si) / 13, ey = (py * co - px * si) / 7;
        const float inside = c.in((std::hypot(ex, ey) - 1) * 7) * c.in(std::hypot(x, y) - r);
        return ink(0xFFFFFF, 0.55f * inside * std::clamp(1 - std::hypot(x + 9, y + 15) / 15, 0.0f, 1.0f));
    });
    c.lay(0, 0, r, [&](float x, float y) {
        return ink(0xFFFFFF, 0.3f * c.in(band(x, y, r - 2, r - 1, rad(28), rad(50))));
    });
    c.lay(0, 0, 31, [&](float x, float y) {
        const float d = std::hypot(x, y);
        return ink(0x0C1018, c.in(r - d) * c.in(d - 30.8f));
    });
    c.hoop(30.3f, 1, kSteel);
    channel(c, 26.7f, 29.6f);
}

void plate(Canvas& c, CircleLook look) {
    const Plate p = plateOf(look);
    const bool gold = look == CircleLook::Arcs;
    const auto away = [&](float x, float y) {
        x = std::fabs(x), y = std::fabs(y);
        if (!gold) return std::hypot(std::max(0.0f, x - (p.w - p.h) / 2), y) - p.h / 2;  // round ends
        const float nx = p.h / 2, ny = 0.14f * p.w;  // six corners
        return std::max(y - p.h / 2, ((x - p.w / 2) * nx + y * ny) / std::hypot(nx, ny));
    };
    const float w = gold ? 1.3f : 0.9f;
    c.lay(0, 0, p.w / 2 + 1, [&](float x, float y) {
        const Ink fill = gold ? along({{0, ink(0x3B2A12)}, {1, ink(0x150D04)}}, y / p.h + 0.5f) : ink(0x10141C);
        return Canvas::faded(fill, c.in(away(x, y)));
    });
    c.lay(0, 0, p.w / 2 + 1, [&](float x, float y) {
        return Canvas::faded(metal(gold ? kGold : kSteel, x, y), c.in(std::fabs(away(x, y)) - w / 2));
    });
}

void rays(Canvas& c, float r) {
    c.lay(0, 0, r, [&](float x, float y) {
        const float d = std::hypot(x, y), step = kTurn / 12;
        const float q = std::atan2(y, x) / step, off = (q - std::floor(q + 0.5f)) * step;
        return ink(0xFFF4C4, c.in((std::fabs(off) - 0.1f) * d) * c.in(d - r));
    });
}

}  // namespace

Hole holeOf(CircleLook look) {
    if (look == CircleLook::Arcs) return {22.3f, 1.1f, 3};
    return look == CircleLook::Glass ? Hole{20.5f, 1.02f, 2.6f} : Hole{};
}

Tube hpTube(CircleLook look) {
    if (look == CircleLook::Arcs) return {23.9f, 27.3f, rad(118), rad(146)};
    return look == CircleLook::Glass ? Tube{25.3f, 29.1f, rad(-90), kTurn} : Tube{};
}
Tube spTube(CircleLook look) {
    if (look == CircleLook::Arcs) return {23.9f, 27.3f, rad(-84), rad(146), true};
    return look == CircleLook::Glass ? Tube{21.6f, 24.2f, rad(-90), kTurn} : Tube{27, 29.3f, rad(-90), kTurn};
}

Plate plateOf(CircleLook look) {
    if (look == CircleLook::Arcs) return {24.4f, 27, 13.4f};
    return look == CircleLook::Glass ? Plate{24.6f, 24, 12.6f} : Plate{};
}

Sheet paint(CircleLook look, float unit) {
    Sheet s;
    if (look == CircleLook::Plain || !(unit > 0)) return s;
    s.look = look, s.unit = unit;
    const bool orb = look == CircleLook::Orb;
    const float hole = holeOf(look).r;
    std::vector<std::pair<Part, Canvas>> all;
    const auto add = [&](Part p, float reach) -> Canvas& { return all.emplace_back(p, Canvas(reach, unit)).second; };
    ground(add(Part::Ground, 36), look, false);
    if (orb) {
        ground(add(Part::GroundLow, 36), look, true);
        front(add(Part::Front, kHalf));
        add(Part::ArtRim, kOrbArt + 1).hoop(kOrbArt, 0.9f, kSteel);
    } else {
        tube(add(Part::Hp, hpTube(look).out), hpTube(look), kGreen);
        tube(add(Part::HpLow, hpTube(look).out), hpTube(look), kRed);
    }
    tube(add(Part::Sp, spTube(look).out), spTube(look), kBlue);
    plate(add(Part::Plate, plateOf(look).w / 2 + 1), look);
    {
        Canvas& c = add(Part::Alarm, kHalf * 1.16f);
        c.lay(0, 0, kHalf * 1.16f, [&](float x, float y) {
            return ink(0xFF4636, 0.75f * std::clamp((1.16f - std::hypot(x, y) / kHalf) / 0.26f, 0.0f, 1.0f));
        });
    }
    add(Part::Round, hole).disc(0, 0, hole, ink(0xFFFFFF));
    rays(add(Part::Rays, hole), hole);
    add(Part::Spark, 3).lay(0, 0, 3, [](float x, float y) {
        return along({{0, ink(0xFFFFFF, 0.95f)}, {0.35f, ink(0xFFFFFF, 0.4f)}, {1, ink(0xFFFFFF, 0)}},
                     std::hypot(x, y) / 3);
    });
    add(Part::Dot, 2).disc(0, 0, 2, ink(0xFFFFFF));
    add(Part::White, 2).lay(0, 0, 9, [](float, float) { return ink(0xFFFFFF); });

    // The squares in rows, the largest first, a pixel between them
    std::vector<size_t> order(all.size());
    std::iota(order.begin(), order.end(), size_t(0));
    std::stable_sort(order.begin(), order.end(),
                     [&](size_t a, size_t b) { return all[a].second.side() > all[b].second.side(); });
    const int across = 3 * (all[order.front()].second.side() + 1);
    int x = 0, y = 0, high = 0;
    for (const size_t i : order) {
        const Canvas& c = all[i].second;
        if (x + c.side() > across) x = 0, y += high + 1, high = 0;
        s.at[size_t(all[i].first)] = {x, y, c.side(), c.reach()};
        x += c.side() + 1, high = std::max(high, c.side());
    }
    s.picture.width = across, s.picture.height = y + high;
    s.picture.px.assign(size_t(s.picture.width) * size_t(s.picture.height), 0u);
    for (const auto& [part, c] : all) {
        const Place& p = s.at[size_t(part)];
        c.copy(s.picture, p.x, p.y);
    }
    return s;
}

}  // namespace uagfx::herocircle
