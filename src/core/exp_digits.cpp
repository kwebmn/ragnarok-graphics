#include "core/exp_digits.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <string>

#include "core/ease.hpp"
#include "core/sharp_frames.hpp"

namespace uagfx::expdigits {
namespace {

constexpr const char* kPlusRows[] = {"...##...", "...##...", "...##...", "########",
                                     "########", "...##...", "...##...", "...##..."};
constexpr const char* kExpRows[] = {"####.#..#.###.", "#....#..#.#..#", "###...##..###.",  //
                                    "#....#..#.#...", "####.#..#.#..."};
constexpr const char* kJobRows[] = {"..##..##..###.", "...#.#..#.#..#", "...#.#..#.###.",  //
                                    "#..#.#..#.#..#", ".##...##..###."};

// the ink's shade down the sign, as the digits' frames have it
constexpr uint32_t kTop = 0xFFFFFFFF, kMiddle = 0xFFEDEDFF, kFoot = 0xFFCECCE0, kRim = 0xFF000000;

template <size_t N>
spritefile::Image drawn(const char* const (&rows)[N]) {
    const int w = int(std::strlen(rows[0])), h = int(N);
    spritefile::Image out;
    out.w = w + 2, out.h = h + 2;
    out.argb.assign(size_t(out.w) * size_t(out.h), 0);
    const auto ink = [&](int x, int y) { return x >= 0 && y >= 0 && x < w && y < h && rows[y][x] == '#'; };
    for (int y = -1; y <= h; ++y)
        for (int x = -1; x <= w; ++x) {
            uint32_t& to = out.argb[size_t(y + 1) * size_t(out.w) + size_t(x + 1)];
            if (ink(x, y))
                to = float(y) < float(h) * 0.45f ? kTop : float(y) < float(h) * 0.75f ? kMiddle : kFoot;
            else if (ink(x - 1, y) || ink(x + 1, y) || ink(x, y - 1) || ink(x, y + 1))
                to = kRim;
        }
    return out;
}

float mix(float a, float b, float t) { return a + (b - a) * std::clamp(t, 0.0f, 1.0f); }
float clamped(float v) { return std::clamp(v, 0.0f, 1.0f); }

// falls into its place a little too deep, then is its size
float falls(float s) {
    if (s < 0.24f) return mix(1.9f, 0.9f, (s / 0.24f) * (s / 0.24f));
    return s < 0.36f ? mix(0.9f, 1.0f, (s - 0.24f) / 0.12f) : 1.0f;
}

// the sizes at rest; the job's line under the character's. 3.0.29-beta.76: on the monster's own place, not over its
// head - the number of the blow that killed flies over them, in sight
constexpr float kBaseHigh = 18.3f, kJobHigh = 13.1f, kBaseUp = 4, kJobUp = -13;
constexpr float kJobLateMs = 120;  // ... and after it
// into the bar: how long they stand, fly; the bar's growth and its flash
constexpr float kStandMs = 750, kFlyMs = 600, kGrowMs = 300, kFlashMs = 700;

// a glyph's face from its top down, its rim: gold, blue
struct Face {
    float at;
    float r, g, b;
};
constexpr Face kGoldFace[] = {{0, 255, 255, 240}, {0.34f, 255, 240, 130}, {0.62f, 255, 206, 44}, {1, 255, 150, 10}};
constexpr Face kBlueFace[] = {{0, 250, 255, 255}, {0.34f, 176, 238, 255}, {0.62f, 96, 204, 255}, {1, 34, 140, 255}};
constexpr Face kGoldRim{0, 74, 30, 0}, kBlueRim{0, 4, 26, 84};

Face faceAt(const Face (&all)[4], float y) {
    size_t i = 1;
    while (i < 3 && y > all[i].at) ++i;
    const float t = clamped((y - all[i - 1].at) / (all[i].at - all[i - 1].at));
    const Face &a = all[i - 1], &b = all[i];
    return Face{y, mix(a.r, b.r, t), mix(a.g, b.g, t), mix(a.b, b.b, t)};
}

}  // namespace

spritefile::Image sign(int glyph) {
    return glyph == kPlus ? drawn(kPlusRows) : glyph == kExp ? drawn(kExpRows) : glyph == kJob ? drawn(kJobRows)
                                                                                                : spritefile::Image{};
}

spritefile::Image enlarged(const spritefile::Image& dots) {
    spritefile::Image out;
    if (dots.w <= 0 || dots.h <= 0 || dots.argb.size() < size_t(dots.w) * size_t(dots.h)) return out;
    const sharpframes::Copy copy = sharpframes::makeCopy(dots.argb.data(), dots.w, dots.h);
    int w = copy.width, h = copy.height;
    for (const std::vector<uint32_t>& level : copy.levels) {  // 16 times, 8, ...: as large as they are ever shown
        if (w <= dots.w * 8 && level.size() == size_t(w) * size_t(h)) {
            out.w = w, out.h = h, out.argb = level;
            return out;
        }
        w /= 2, h /= 2;
    }
    return out;
}

spritefile::Image bright(const spritefile::Image& dots, bool job) {
    spritefile::Image out;
    const spritefile::Image big = enlarged(dots);
    if (big.w <= 0) return out;
    const float dot = float(big.w) / float(dots.w);
    const int pad = int(std::lround(kRimDots * dot));
    out.w = big.w + 2 * pad, out.h = big.h + 2 * pad;
    out.argb.assign(size_t(out.w) * size_t(out.h), 0);
    // the rim: the glyph's shape grown by seven eighths of a dot, its edge a pixel soft
    const float grown = 0.875f * dot;
    const int reach = int(std::ceil(grown + 1));
    std::vector<float> away(out.argb.size(), float(reach + 1) * float(reach + 1));  // squared, from the nearest of it
    for (int y = 0; y < big.h; ++y)
        for (int x = 0; x < big.w; ++x) {
            const auto solid = [&](int i, int j) {
                return i >= 0 && j >= 0 && i < big.w && j < big.h &&
                       big.argb[size_t(j) * size_t(big.w) + size_t(i)] >> 31;
            };
            // its edge alone: what is within lies under it
            if (!solid(x, y) || (solid(x - 1, y) && solid(x + 1, y) && solid(x, y - 1) && solid(x, y + 1))) continue;
            for (int j = std::max(0, y + pad - reach); j <= std::min(out.h - 1, y + pad + reach); ++j)
                for (int i = std::max(0, x + pad - reach); i <= std::min(out.w - 1, x + pad + reach); ++i) {
                    const float dx = float(i - x - pad), dy = float(j - y - pad);
                    float& to = away[size_t(j) * size_t(out.w) + size_t(i)];
                    to = std::min(to, dx * dx + dy * dy);
                }
        }
    const Face rim = job ? kBlueRim : kGoldRim;
    for (int y = 0; y < out.h; ++y) {
        const float down = clamped((float(y - pad) + 0.5f - dot) / std::max(1.0f, float(big.h) - 2 * dot));
        const Face face = faceAt(job ? kBlueFace : kGoldFace, down);
        for (int x = 0; x < out.w; ++x) {
            const size_t at = size_t(y) * size_t(out.w) + size_t(x);
            const int bx = x - pad, by = y - pad;
            const bool within = bx >= 0 && by >= 0 && bx < big.w && by < big.h;
            const uint32_t c = within ? big.argb[size_t(by) * size_t(big.w) + size_t(bx)] : 0;
            const float own = float(c >> 24) / 255;
            // the face is what of the glyph is light: the file's digits are white with a black rim
            const float light = float((c >> 16 & 255) + (c >> 8 & 255) + (c & 255)) / 765;
            const float ink = clamped((light - 0.3f) / 0.35f) * own;
            const float round = clamped(grown + 0.5f - std::sqrt(away[at])), a = std::max(own, round);
            const auto byte = [](float v) { return uint32_t(std::clamp(v + 0.5f, 0.0f, 255.0f)); };
            out.argb[at] = byte(a * 255) << 24 | byte(mix(rim.r, face.r, ink)) << 16 |
                           byte(mix(rim.g, face.g, ink)) << 8 | byte(mix(rim.b, face.b, ink));
        }
    }
    return out;
}

float unitOf(int targetHeight, int percent) {
    constexpr float kPictureHigh = 617;  // of the window they were tuned in, 1097 x 617
    return float(std::max(0, targetHeight)) / kPictureHigh * float(percent) / 100;
}

float restHigh(bool job, bool alone) { return job && !alone ? kJobHigh : kBaseHigh; }

uint64_t landsMs(bool job, bool alone) {
    return kWaitMs + uint64_t((job && !alone ? kJobLateMs : 0.0f) + kStandMs + kFlyMs);
}

Bars bars(const expgain::Tracker& t, uint64_t ms) {
    const expgain::Gain early = t.waiting();
    Bars b;
    b.base = double(early.base), b.job = double(early.job);
    for (const expgain::Floater& f : t.floaters())
        for (const bool job : {false, true}) {
            const long long value = job ? f.job : f.base;
            if (value <= 0) continue;
            const float in = float(int64_t(ms - f.ms - landsMs(job, f.base <= 0 || f.job <= 0)));  // since it came in
            const float left = 1 - clamped(in / kGrowMs);  // quick first, slowing
            (job ? b.job : b.base) += double(value) * double(left * left * left);
            float& lit = job ? b.jobLit : b.baseLit;
            if (in >= 0) lit = std::max(lit, 1 - clamped(in / kFlashMs));
        }
    return b;
}

static float lateOf(ExpGainLook look, bool job, bool alone) {
    return alone || !job ? 0.0f : look == ExpGainLook::Damage ? 200.0f : kJobLateMs;
}

Moment at(ExpGainLook look, bool job, bool alone, float ms) {
    Moment m;
    ms -= float(kWaitMs);
    const float late = lateOf(look, job, alone);
    const float s = (ms - late) / 1000;
    if (s < 0 || look == ExpGainLook::Words) return m;
    const float high = restHigh(job, alone);
    if (look == ExpGainLook::Damage) {  // the game's own steps of 24 ms and its own arc (uaRO.exe FUN_006510b0)
        const float n = s * 1000 / 24;
        if (n > 70) return m;
        m.x = (job ? -1.0f : 1.0f) * (5.7f + 0.857f * n);
        m.y = -4.6f - 1.275f * (2 - n / 30) * n;
        // 3.0.29-beta.76: from 1.7 times, not the game's 2.3 - larger than its damage they hid the place
        m.high = high * mix(1, std::max(1.0f, (5 - 0.24f * n) / 2.2f), 0.55f);
        m.opacity = 1 - clamped((n - 40) / 30);
        return m;
    }
    if (look == ExpGainLook::Bar) {
        const float t = clamped((ms - late - kStandMs) / kFlyMs), way = t * t * (3 - 2 * t);
        if (ms - late >= kStandMs + kFlyMs) return m;  // in the bar
        m.y = -(job && !alone ? kJobUp : kBaseUp);
        m.high = high * falls(s) * mix(1, 0.35f, way);
        m.opacity = std::min({1.0f, clamped(s / 0.05f), 1.1f - 0.8f * way});
        m.across = way, m.down = way * way;  // aside first, then down
        return m;
    }
    const float stood = ms / 1000 - 0.5f, rises = stood > 0 ? 26.3f * stood / 1.3f : 0;  // the two as one
    m.y = -(job && !alone ? kJobUp : kBaseUp) - rises;
    m.high = high * falls(s);
    m.opacity = std::min(clamped(s / 0.05f), clamped((1.8f - s) / 0.55f));
    return m;
}

static float scaleOf(int glyph) { return glyph == kExp || glyph == kJob ? 0.8f : 1.0f; }

std::array<int, 2> sizeOf(int glyph, float high, const Dots& dots) {
    const float dot = high / float(kDigitDots) * scaleOf(glyph);
    const auto side = [&](int of) { return std::max(1, int(std::lround((float(of) + 2 * kRimDots) * dot))); };
    return {side(dots[size_t(glyph)][0]), side(dots[size_t(glyph)][1])};
}

std::vector<Placed> row(long long value, bool job, float x, float y, float high, const Dots& dots) {
    std::vector<Placed> out;
    if (value <= 0 || high <= 0) return out;
    const std::string figures = std::to_string(value);
    // 3.0.29-beta.76: further apart than the file's own digits - none's rim over its neighbour's face
    const float dot = high / float(kDigitDots), lap = -0.15f * dot, thousands = figures.size() > 4 ? 2.5f * dot : 0;
    struct One {
        int glyph;
        float gap;  // before it
    };
    std::vector<One> all{{kPlus, 0}};
    for (size_t i = 0; i < figures.size(); ++i)
        all.push_back({figures[i] - '0', lap + (i && (figures.size() - i) % 3 == 0 ? thousands : 0)});
    all.push_back({job ? kJob : kExp, 0.4f * dot});
    float wide = 0;
    for (const One& o : all) wide += o.gap + float(dots[size_t(o.glyph)][0]) * scaleOf(o.glyph) * dot;
    // whole pixels, each by itself from the number's own corner: it goes up as one
    const float left = std::round(x - wide / 2), top = std::round(y - high / 2);
    float at = 0;
    for (const One& o : all) {
        const float scale = scaleOf(o.glyph), rim = kRimDots * scale * dot;
        const float w = float(dots[size_t(o.glyph)][0]) * scale * dot;
        const float h = float(dots[size_t(o.glyph)][1]) * scale * dot;
        at += o.gap;
        const float down = scale < 1 ? high - h - 0.4f * dot : (high - h) / 2;  // the word at the digits' foot
        Placed p;
        p.glyph = o.glyph;
        p.x = int(left + std::round(at - rim)), p.y = int(top + std::round(down - rim));
        const std::array<int, 2> box = sizeOf(o.glyph, high, dots);
        p.w = box[0], p.h = box[1];
        out.push_back(p);
        at += w;
    }
    return out;
}

std::array<Number, 2> numbers(ExpGainLook look, long long base, long long job, float ms, float x, float y, float unit,
                              const Dots& dots) {
    std::array<Number, 2> out;
    const bool alone = base <= 0 || job <= 0;
    for (Number& n : out) {
        n.job = &n != &out[0];
        n.value = std::max(0LL, n.job ? job : base);
        if (n.value <= 0) continue;
        const Moment m = at(look, n.job, alone, ms);
        n.rest = restHigh(n.job, alone) * unit, n.high = m.high * unit;
        n.x = x + m.x * unit, n.y = y + m.y * unit;
        n.opacity = m.opacity, n.across = m.across, n.down = m.down;
        n.restX = x, n.restY = y - (n.job && !alone ? kJobUp : kBaseUp) * unit;
        n.since = (ms - float(kWaitMs) - lateOf(look, n.job, alone)) / 1000;
        const std::vector<Placed> placed = row(n.value, n.job, 0, 0, n.rest, dots);
        n.wide = placed.empty() ? 0 : float(placed.back().x + placed.back().w - placed.front().x);
        if (look == ExpGainLook::Damage && !alone) {  // two wide numbers out of one place: aside by their own widths
            const float aside = 0.35f * n.wide * ease::smooth(n.since / 0.3f);
            n.x += n.job ? -aside : aside;
            if (n.job) n.y += 0.55f * restHigh(false, false) * unit;
        }
    }
    return out;
}

// Side by side they touch at a number's width; one over another they are apart by its figures' height, in the looks
// that stand by both lines'. Nearer, one lies upon the other for most of its time in sight (measured in every look,
// values of one figure to seven); further apart those of `damage` still meet as they fly aside, as the game's own
// damage does
expgain::Room roomOf(ExpGainLook look, long long base, long long job, float unit, const Dots& dots) {
    static_assert(expgain::kPileMs <= kWaitMs, "a pile's number is whole before it comes into sight");
    const std::array<Number, 2> n = numbers(look, base, job, 0, 0, 0, unit, dots);
    const bool lines = look != ExpGainLook::Damage && base > 0 && job > 0;  // the job's stays under the character's
    return {std::max(n[0].wide, n[1].wide), (lines ? 27.0f : 15.0f) * unit};
}

}  // namespace uagfx::expdigits
