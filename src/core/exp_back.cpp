#include "core/exp_back.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "core/ease.hpp"

namespace uagfx::expback {
namespace {

constexpr float kTurn = 6.28318531f;

float mix(float a, float b, float t) { return a + (b - a) * std::clamp(t, 0.0f, 1.0f); }
float clamped(float v) { return std::clamp(v, 0.0f, 1.0f); }

uint32_t premultiplied(uint32_t rgb, float a) {
    a = clamped(a);
    const auto part = [a](uint32_t c) { return uint32_t(float(c & 255) * a + 0.5f); };
    return uint32_t(a * 255 + 0.5f) << 24 | part(rgb >> 16) << 16 | part(rgb >> 8) << 8 | part(rgb);
}

// Points about a middle, wider than high by `across`
struct Pen {
    uaui::Triangles& to;
    float x, y, across;
    int at(float dx, float dy, uint32_t argb) const {
        uaui::Point p;
        p.x = x + dx * across, p.y = y + dy, p.argb = argb;
        to.points.push_back(p);
        return int(to.points.size()) - 1;
    }
    void three(int a, int b, int c) const { to.indices.insert(to.indices.end(), {a, b, c}); }
    void four(int a, int b, int c, int d) const { three(a, b, c), three(b, d, c); }  // a-b beside c-d
};

struct Stop {
    float at;
    uint32_t argb;
};
void disc(const Pen& p, float r, std::initializer_list<Stop> stops) {
    constexpr int kSides = 40;
    int before = p.at(0, 0, stops.begin()->argb);
    bool middle = true;
    for (auto s = stops.begin() + 1; s != stops.end(); ++s) {
        const int ring = int(p.to.points.size());
        for (int i = 0; i < kSides; ++i) {
            const float a = kTurn * float(i) / kSides;
            p.at(std::cos(a) * r * s->at, std::sin(a) * r * s->at, s->argb);
        }
        for (int i = 0; i < kSides; ++i) {
            const int j = (i + 1) % kSides;
            if (middle) p.three(before, ring + i, ring + j);
            else p.four(before + i, before + j, ring + i, ring + j);
        }
        before = ring, middle = false;
    }
}

struct Tones {
    uint32_t core, ray, shade;
};
constexpr Tones kGold{0xFFFCD6, 0xFFD64A, 0xB06400}, kBlue{0xECFCFF, 0x60CEFF, 0x002C6E};

void pictureAt(uaui::Triangles& to, const Star& s, float x, float y, float w, float h, float turn, float bright) {
    if (bright <= 0 || s.u1 <= s.u0) return;
    const uint32_t c = premultiplied(0xFFFFFF, bright);
    const float co = std::cos(turn), si = std::sin(turn);
    const int first = int(to.points.size());
    for (const int i : {0, 1, 2, 3}) {
        const float dx = (i & 1 ? 0.5f : -0.5f) * w, dy = (i & 2 ? 0.5f : -0.5f) * h;
        to.points.push_back({x + dx * co - dy * si, y + dx * si + dy * co, c, i & 1 ? s.u1 : s.u0,
                             i & 2 ? s.v1 : s.v0});
    }
    to.indices.insert(to.indices.end(), {first, first + 1, first + 2, first + 1, first + 3, first + 2});
}

}  // namespace

Burst burst(ExpGainLook look, float s) {
    Burst b;
    const bool flies = look == ExpGainLook::Damage;
    const float from = flies ? 0.05f : 0.17f;  // the number is down by then
    if (s < from) return b;
    const float t = s - from;
    b.size = t < 0.11f ? mix(0.45f, 1.14f, ease::smooth(t / 0.11f)) : mix(1.14f, 1, (t - 0.11f) / 0.1f);
    // out: with the top of the arc behind it; as the numbers leave for the bar, or rise
    const float out = flies                       ? clamped((s - 0.72f) / 0.5f)
                      : look == ExpGainLook::Bar ? clamped((s - 0.75f) / 0.2f)
                                                 : clamped((s - 0.75f) / 0.45f);
    b.size *= 1 + 0.25f * out;
    b.bright = clamped(t / 0.05f) * (1 - out);
    return b;
}

void light(uaui::Triangles& to, const Light& l) {
    if (l.bright <= 0 || l.down <= 0) return;
    const Tones& c = l.blue ? kBlue : kGold;
    const Pen p{to, l.x, l.y, l.across / l.down};
    const float r = l.down, a = l.bright;
    disc(p, 0.98f * r, {{0, premultiplied(c.shade, 0.42f * a)}, {0.55f, premultiplied(c.shade, 0.22f * a)}, {1, 0}});
    constexpr int kRays = 12;
    const Stop along[] = {{0, premultiplied(c.core, a)}, {0.5f, premultiplied(c.ray, 0.92f * a)},
                          {0.8f, premultiplied(c.ray, 0.5f * a)}, {1, 0}};
    for (int i = 0; i < kRays; ++i) {
        const bool lesser = i % 2 != 0;
        const float way = l.turn + kTurn * float(i) / kRays, co = std::cos(way), si = std::sin(way);
        const float reach = r * (lesser ? 0.74f : 1.0f);
        const float wide = std::sin(kTurn / 2 / kRays * (lesser ? 0.6f : 0.95f)) * 0.42f * reach;
        int before = -1;
        for (const Stop& s : along) {
            const float half = wide * s.at, soft = std::max(0.75f, 0.3f * half), d = reach * s.at;
            const float firm = std::max(0.0f, half - soft);
            const int row = int(to.points.size());
            for (const float side : {-half - soft, -firm, firm, half + soft})
                p.at(co * d - si * side, si * d + co * side, std::fabs(side) > half ? 0 : s.argb);
            if (before >= 0)
                for (int k = 0; k < 3; ++k) p.four(before + k, before + k + 1, row + k, row + k + 1);
            before = row;
        }
    }
    disc(p, 0.52f * r, {{0, premultiplied(c.core, 0.95f * a)}, {0.5f, premultiplied(c.ray, 0.55f * a)}, {1, 0}});
}

void ribbon(uaui::Triangles& to, float x, float y, float w, float h, float line, float bright) {
    if (bright <= 0 || w <= 0 || h <= 0) return;
    const auto band = [&](float top, float high, uint32_t rgb, float most, float soft) {
        constexpr int kParts = 16;
        int before = -1;
        for (int i = 0; i <= kParts; ++i) {
            const float q = float(i) / kParts;
            const uint32_t c = premultiplied(rgb, bright * most * ease::smooth(std::min(q, 1 - q) / soft));
            const Pen p{to, x, y, 1};
            const int at = p.at((q - 0.5f) * w, top, c);
            p.at((q - 0.5f) * w, top + high, c);
            if (before >= 0) p.four(before, before + 1, at, at + 1);
            before = at;
        }
    };
    band(-h / 2, h, 0x0E1018, 0.88f, 0.36f);
    band(-h / 2, line, 0xFFD66E, 1, 0.42f);
    band(h / 2 - line, line, 0xFFD66E, 1, 0.42f);
}

void behind(ExpGainBack back, ExpGainLook look, const std::array<expdigits::Number, 2>& now, float dim,
            const std::array<Star, 2>& stars, uaui::Triangles& plain, uaui::Triangles& pictured) {
    if (back == ExpGainBack::None || look == ExpGainLook::Words || dim <= 0) return;
    const bool flies = look == ExpGainLook::Damage;
    // one for both; numbers that fly as damage does leave their star where the monster fell, a ribbon goes with each
    if (back == ExpGainBack::Star || (back == ExpGainBack::Ribbon && !flies)) {
        const expdigits::Number& first = now[0].value > 0 ? now[0] : now[1];
        if (first.value <= 0 || first.since < 0) return;
        const Burst b = burst(look, first.since);
        const bool both = now[0].value > 0 && now[1].value > 0;
        const float y = both ? (now[0].restY + now[1].restY) / 2 : first.restY;
        const float high = first.rest + (both ? now[1].rest : 0);
        const float wide = std::max(now[0].value > 0 ? now[0].wide : 0, now[1].value > 0 ? now[1].wide : 0);
        const float left = flies ? 1 - clamped((first.since - 0.3f) / 0.25f) : 1;  // they are out of it by then
        if (back == ExpGainBack::Star)
            pictureAt(pictured, stars[first.job ? 1 : 0], first.restX, y - 0.1f * first.rest,
                      (1.5f * wide + 0.4f * first.rest) * b.size, 2.5f * high * b.size, -0.03f, b.bright * dim * left);
        else
            ribbon(plain, first.restX, y, 1.85f * wide * mix(0.4f, 1, ease::smooth((first.since - 0.12f) / 0.2f)),
                   high + 0.62f * first.rest, std::max(1.0f, std::round(first.rest / 16)), b.bright * dim);
        return;
    }
    for (const expdigits::Number& n : now) {
        if (n.value <= 0 || n.since < 0) continue;
        const Burst b = burst(look, n.since);
        const float bright = b.bright * dim, x = n.across > 0 ? n.restX : n.x, y = n.across > 0 ? n.restY : n.y;
        if (bright <= 0 || n.rest <= 0) continue;
        // as large as its number while that one still comes down, and no smaller than it at rest
        const float size = b.size * std::max(1.0f, n.across > 0 ? 1.0f : n.high / n.rest);
        if (back == ExpGainBack::Stars) {
            const float w = 1.34f * n.wide + 0.5f * n.rest;
            pictureAt(pictured, stars[n.job ? 1 : 0], x, y - 0.04f * n.rest, w * size,
                      std::max(3.1f * n.rest, 0.56f * w) * size, n.job ? 0.09f : -0.05f, bright);
        } else if (back == ExpGainBack::Rays) {
            const float down = (n.job ? 1.9f : 2.25f) * n.rest * size;
            light(plain, Light{x, y, std::max(1.35f * down, 0.62f * n.wide * size), down,
                               0.5f * n.since + (n.job ? 1.0f : 0.0f), bright, n.job});
        } else {
            const float grown = std::max(1.0f, n.high / n.rest);
            ribbon(plain, x, y, 1.7f * n.wide * grown, 1.5f * n.rest * grown, std::max(1.0f, std::round(n.rest / 16)),
                   bright);
        }
    }
}

float dimmed(const std::vector<Place>& places, size_t i, float apart) {
    constexpr float kOut = 0.15f;
    float left = 1;
    for (size_t j = i + 1; j < places.size(); ++j) {
        const float dx = places[j].x - places[i].x, dy = places[j].y - places[i].y;
        if (places[j].since < 0 || dx * dx + dy * dy >= apart * apart) continue;
        left = std::min(left, places[i].since - places[j].since < kOut ? 0.0f : 1 - clamped(places[j].since / kOut));
    }
    return left;
}

}  // namespace uagfx::expback
