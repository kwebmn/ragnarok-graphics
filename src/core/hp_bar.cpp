#include "core/hp_bar.hpp"

#include <algorithm>
#include <cmath>

#include "core/ease.hpp"

namespace uagfx::hpbar {
namespace {

float part(uint64_t ms, uint64_t from, uint64_t whole) {  // 0..1 of `whole` gone since `from`
    return ms <= from ? 0.0f : std::min(1.0f, float(ms - from) / float(whole));
}

struct Rgba {
    float r = 0, g = 0, b = 0, a = 1;
};
constexpr Rgba rgb(uint32_t c, float a = 1) {
    return Rgba{float(c >> 16 & 255), float(c >> 8 & 255), float(c & 255), a};
}
Rgba mix(const Rgba& a, const Rgba& b, float t) {
    return Rgba{a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
}
uint32_t packed(const Rgba& c, float cover = 1) {
    const auto byte = [](float v) { return uint32_t(std::clamp(v + 0.5f, 0.0f, 255.0f)); };
    return byte(c.r) << 24 | byte(c.g) << 16 | byte(c.b) << 8 | byte(c.a * cover * 255);
}

int whole(float v) { return int(std::lround(v)); }

// three tones from the top down: the light edge, the body, the dark foot
struct Tones {
    Rgba top, body, foot;
};
constexpr Tones kHp{rgb(0xA6FFAC), rgb(0x2FE63C), rgb(0x0F9A20)};
constexpr Tones kLow{rgb(0xFFB0A6), rgb(0xF03A30), rgb(0x9B1212)};
constexpr Tones kViolet{rgb(0xE4D0FF), rgb(0xA768FF), rgb(0x5C2EA8)};
constexpr Tones kGold{rgb(0xFFF3B8), rgb(0xFFC22E), rgb(0xA86A08)};
constexpr Tones kSp{rgb(0x9CC6FF), rgb(0x3A7DF0), rgb(0x1B459F)};
constexpr Rgba kGroundTop = rgb(0x14161D), kGroundFoot = rgb(0x343844);
constexpr float kBodyAt = 0.38f;  // the body's tone this far down

Rgba toneAt(const Tones& t, float y) {
    return y < kBodyAt ? mix(t.top, t.body, y / kBodyAt) : mix(t.body, t.foot, (y - kBodyAt) / (1 - kBodyAt));
}

struct Box {
    int x = 0, y = 0, w = 0, h = 0;
};

// How far a round corner of `r` cuts into the row `row` of a box `h` high
float cut(float r, int h, int row) {
    const float down = std::min(float(row) + 0.5f, float(h) - float(row) - 0.5f);
    return down >= r ? 0.0f : r - std::sqrt(std::max(0.0f, r * r - (r - down) * (r - down)));
}

// `colour(y 0..1)` over [x0, x1) of a box with round ends, a row at a time where they cut, in one shaded piece between
template <class Colour>
void span(std::vector<Piece>& to, const Box& b, float r, float x0, float x1, const Colour& colour) {
    r = std::min({r, float(b.w) / 2, float(b.h) / 2});
    x0 = std::max(x0, 0.0f), x1 = std::min(x1, float(b.w));
    const auto put = [&](int row, int rows, float from, float till) {
        const Rgba a = colour((float(row) + 0.5f) / float(b.h));
        const Rgba z = rows > 1 ? colour((float(row + rows) - 0.5f) / float(b.h)) : a;
        // what the ends cover of their pixels
        const int first = int(std::ceil(from - 0.02f)), last = int(std::floor(till + 0.02f));
        if (last > first) to.push_back(Piece{b.x + first, b.y + row, last - first, rows, packed(a), packed(z)});
        const auto edge = [&](int x, float cover) {
            if (cover > 0.04f) to.push_back(Piece{b.x + x, b.y + row, 1, rows, packed(a, cover), packed(z, cover)});
        };
        if (last < first) {
            edge(last, till - from);  // within one pixel
            return;
        }
        edge(first - 1, float(first) - from);
        edge(last, till - float(last));
    };
    const int round = r > 0.5f ? int(std::ceil(r)) : 0;
    for (int row = 0; row < b.h;) {
        const bool cutRow = row < round || row >= b.h - round;
        const int rows = cutRow ? 1 : b.h - 2 * round;
        const float in = cutRow ? cut(r, b.h, row) : 0;
        const float from = std::max(x0, in), till = std::min(x1, float(b.w) - in);
        if (till > from) put(row, rows, from, till);
        row += rows;
    }
}

void fill(std::vector<Piece>& to, const Box& b, float r, const Rgba& top, const Rgba& foot) {
    span(to, b, r, 0, float(b.w), [&](float y) { return mix(top, foot, y); });
}

// a strip: its dark ground, what it holds, what a blow took of it, what a healing gave, its light edge and end
void strip(std::vector<Piece>& to, const Box& b, float r, float share, const Tones& tones, const Now* n) {
    if (b.w <= 0 || b.h <= 0) return;
    fill(to, b, r, kGroundTop, kGroundFoot);
    const float held = share > 0 ? std::max(1.0f, float(whole(float(b.w) * share))) : 0;
    const auto blow = [&] {  // over what is held: a blow at nearly full HP is seen too, in the strip's last two pixels
        if (!n || n->lost <= 0) return;
        const Rgba c = mix(rgb(0xFFFFFF), rgb(0xFFBE46), n->heat);
        const float wide = std::max(2.0f, float(whole(float(b.w) * n->lost)));
        const float from = std::min(held, float(b.w) - 2);
        span(to, b, r, from, from + wide, [&](float) { return c; });
    };
    if (held <= 0) return blow();
    const int split = std::clamp(whole(float(b.h) * kBodyAt), 1, std::max(1, b.h - 1));
    if (r > 0.5f || b.h < 3) {
        span(to, b, r, 0, held, [&](float y) { return toneAt(tones, y); });
    } else {  // two shaded pieces: the light edge down to the body, the body down to the foot
        const auto piece = [&](int row, int rows) {
            to.push_back(Piece{b.x, b.y + row, int(held), rows,
                               packed(toneAt(tones, (float(row) + 0.5f) / float(b.h))),
                               packed(toneAt(tones, (float(row + rows) - 0.5f) / float(b.h)))});
        };
        piece(0, split);
        piece(split, b.h - split);
    }
    blow();
    if (n && n->light > 0 && share > n->gainFrom) {
        const Rgba c = rgb(0xEBFFE1, 0.85f * n->light);
        const float from = float(whole(float(b.w) * n->gainFrom));
        span(to, b, r, std::min(from, held - 1), held, [&](float) { return c; });
    }
    const float in = r > 0.5f ? cut(std::min(r, float(b.h) / 2), b.h, 0) : 0;
    const int lightFrom = int(std::ceil(in)), lightTill = int(std::min(held, std::floor(float(b.w) - in)));
    const int thick = std::max(1, whole(float(b.h) / 9));
    if (lightTill > lightFrom && b.h >= 3)
        to.push_back(Piece{b.x + lightFrom, b.y, lightTill - lightFrom, thick, 0xFFFFFF61, 0xFFFFFF61});
    if (share < 1 && held >= 2)
        span(to, b, r, held - float(thick), held, [](float) { return rgb(0xFFFFFF, 0.7f); });
}

void ticks(std::vector<Piece>& to, const Box& b) {
    const int wide = std::max(1, whole(float(b.w) / 110));
    for (int i = 1; i < 10; ++i)
        to.push_back(Piece{b.x + whole(float(b.w) * float(i) / 10) - wide / 2, b.y, wide, b.h, 0x0000008C, 0x0000008C});
}

// One look's measures in the target's pixels: the frame, the strips in it
struct Shape {
    Box frame, hp, sp;
    float frameRound = 0, stripRound = 0;
};

int lineOf(float unit) { return std::max(1, whole(0.57f * unit)); }
int leastOf(float tall) { return tall > 0 ? int(std::ceil(tall - 0.05f)) : 0; }  // whole pixels, none less than it

// the gauge's own 60 x 9 (HP alone 60 x 5), its lines by `unit`
Shape shapeOf(HpBars look, const Bar& b) {
    const float u = std::max(0.4f, b.unit);
    const bool sp = b.sp >= 0;
    // one pixel each at the game's usual 1.75; the gap inside the edge goes first as the bar gets smaller
    const int line = lineOf(u), gap = std::max(0, whole(0.57f * u - 0.3f));
    Shape s;
    int w = std::max(16, whole(60 * u)), h = std::max(sp ? 8 : 4, whole((sp ? 9.0f : 5.0f) * u));
    const int y = whole(b.top);
    if (look == HpBars::Gold) w += 2 * line, h += 2 * line;
    const int x = whole(b.middle - float(w) / 2);
    if (look == HpBars::Smooth) {  // no common frame: HP's strip, SP's under it, thinner and shorter
        const int hp = std::max({3, whole(5.15f * u), leastOf(b.tall)}), less = std::max(2, whole(4.57f * u));
        s.hp = Box{x, y, w, hp};
        s.frame = Box{x - line, y - line, w + 2 * line, hp + 2 * line};
        if (sp)
            s.sp = Box{x + less, y + hp + line, w - 2 * less,
                       std::max({2, whole(2.86f * u), leastOf(0.6f * b.tall)})};
        s.frameRound = float(s.frame.h) / 2, s.stripRound = float(hp) / 2;
        return s;
    }
    s.frame = Box{x, y - (look == HpBars::Gold ? line : 0), w, h};
    const int in = (look == HpBars::Gold ? 2 * line : line) + gap;
    const int room = s.frame.h - 2 * in;  // the strips' and the gap's
    int hp = sp ? std::max(2, whole(float(room - line) * 0.636f)) : std::max(1, room);
    int under = sp ? std::max(1, room - line - hp) : 0;
    if (b.tall > 0) {
        hp = std::max(hp, leastOf(b.tall));
        if (sp) under = std::max(under, leastOf(0.6f * b.tall));
        s.frame.h = 2 * in + hp + (sp ? line + under : 0);
    }
    s.hp = Box{s.frame.x + in, s.frame.y + in, s.frame.w - 2 * in, hp};
    if (sp) s.sp = Box{s.hp.x, s.hp.y + hp + line, s.hp.w, under};
    s.frameRound = (look == HpBars::Gold ? 2.3f : 1.43f) * u;
    return s;
}

Box inside(const Box& b, int by) { return Box{b.x + by, b.y + by, b.w - 2 * by, b.h - 2 * by}; }

}  // namespace

float share(int now, int most) { return most > 0 && now > 0 ? std::min(1.0f, float(now) / float(most)) : 0.0f; }
bool low(int hp, int most) { return most > 0 && int64_t(hp) * 100 < int64_t(most) * 25; }

bool full(const Gauge& g) { return g.hp >= g.most && (!g.withSp || g.sp >= g.spMost); }

Bar barOf(const Gauge& g, const Now& now, float k, float scale) {
    Bar b;
    b.middle = (float(g.x) + float(g.w) / 2) * k, b.top = float(g.y) * k;
    b.unit = float(g.w) / 60 * k * (scale > 0 ? scale : 1.0f);
    b.hp = now;
    if (g.withSp) b.sp = share(g.sp, g.spMost);
    b.low = low(g.hp, g.most);
    return b;
}

float Motion::lostAt(uint64_t ms) const {
    if (!blowAt_ || was_ <= float(hp_)) return 0;
    return (was_ - float(hp_)) * (1 - ease::smooth(part(ms, blowAt_ + kHoldMs, kDrawInMs)));
}

void Motion::step(int hp, int most, uint64_t ms) {
    hp = std::max(hp, 0);
    if (hp_ < 0 || most <= 0 || most_ <= 0) {
        hp_ = hp, most_ = most;
        was_ = before_ = float(hp);
        blowAt_ = gainAt_ = 0;
        return;
    }
    most_ = most;
    if (hp == hp_) return;
    if (hp < hp_) {  // the part still drawing in goes on with this blow's
        was_ = float(hp_) + lostAt(ms);
        blowAt_ = ms ? ms : 1;
        gainAt_ = 0;
    } else {
        before_ = float(hp_);
        gainAt_ = ms ? ms : 1;
        if (was_ <= float(hp)) blowAt_ = 0;  // healed over what was lost
    }
    hp_ = hp;
}

Now Motion::now(uint64_t ms) const {
    Now n;
    if (hp_ < 0 || most_ <= 0) return n;
    const float most = float(most_);
    n.share = share(hp_, most_);
    n.lost = std::min(lostAt(ms) / most, 1 - n.share + 1e-6f);
    if (lostAt(ms) > 0 && n.lost <= 0) n.lost = 1e-6f;
    if (blowAt_) {
        n.heat = part(ms, blowAt_, kHoldMs);
        n.flash = 1 - part(ms, blowAt_, kFlashMs);
    }
    if (gainAt_) {
        n.gainFrom = std::min(before_ / most, n.share);
        n.light = 1 - part(ms, gainAt_, kLightMs);
    }
    return n;
}

bool Motion::moving(uint64_t ms) const {
    return (blowAt_ && ms < blowAt_ + kHoldMs + kDrawInMs) || (gainAt_ && ms < gainAt_ + kLightMs);
}

int height(HpBars look, float unit, bool sp, float tall) {
    Bar b;
    b.unit = unit, b.sp = sp ? 1.0f : -1.0f, b.tall = tall;
    const Shape s = shapeOf(look, b);
    const int top = std::min(s.frame.y, s.hp.y), line = lineOf(std::max(0.4f, unit));
    return std::max(s.frame.y + s.frame.h, sp ? s.sp.y + s.sp.h + (look == HpBars::Smooth ? line : 0) : 0) - top;
}

float topOver(HpBars look, float bottom, float unit, bool sp, float tall) {
    const int over = look == HpBars::Clean ? 0 : lineOf(std::max(0.4f, unit));  // the frame's line over the gauge's top
    return float(whole(bottom) - height(look, unit, sp, tall) + over);
}

Bar inPlaceOf(HpBars look, float x, float y, float w, float h, float edge) {
    Bar b;
    b.middle = x + w / 2, b.unit = (w + 2 * edge) / 60, b.tall = h;
    b.top = topOver(look, y + h + edge, b.unit, false, b.tall);
    return b;
}

void paint(std::vector<Piece>& to, HpBars look, const Bar& b) {
    if (look == HpBars::Game) return;
    const Shape s = shapeOf(look, b);
    const float flash = std::clamp(b.hp.flash, 0.0f, 1.0f);
    const int line = lineOf(std::max(0.4f, b.unit));
    const Rgba white = rgb(0xFFFFFF);
    const Tones& hp = b.low ? kLow : b.tone == Tone::Violet ? kViolet : b.tone == Tone::Gold ? kGold : kHp;
    if (b.hitting) {
        const int wide = std::max(2, whole(1.9f * b.unit));
        fill(to, inside(s.frame, -wide), s.frameRound + float(wide), rgb(0xFF5A4E), rgb(0xE02A22));
    }
    if (look == HpBars::Smooth) {
        const Rgba edge = mix(rgb(0x06080C, 0.95f), white, flash);
        if (b.sp >= 0) {
            const Box under = inside(s.sp, -line);
            fill(to, under, float(under.h) / 2, rgb(0x06080C, 0.95f), rgb(0x06080C, 0.95f));
            strip(to, s.sp, float(s.sp.h) / 2, b.sp, kSp, nullptr);
        }
        fill(to, s.frame, s.frameRound, edge, edge);
        strip(to, s.hp, s.stripRound, b.hp.share, hp, &b.hp);
        if (b.ticks) ticks(to, s.hp);
        return;
    }
    if (look == HpBars::Gold) {  // as our windows: dark, a gold line round it
        const Rgba dark = rgb(0x08090D), goldTop = rgb(0xF6DC9C), goldFoot = rgb(0x7D5A22);
        fill(to, s.frame, s.frameRound, dark, dark);
        fill(to, inside(s.frame, line), s.frameRound - float(line), mix(goldTop, white, flash),
             mix(goldFoot, white, flash));
        fill(to, inside(s.frame, 2 * line), s.frameRound - 2 * float(line), dark, dark);
    } else {  // as the game's own: its deep blue, a lighter line of it round
        const Rgba edge = mix(rgb(0x4650E6), white, flash), deep = rgb(0x0E1262);
        fill(to, s.frame, s.frameRound, edge, edge);
        fill(to, inside(s.frame, line), s.frameRound - float(line), deep, deep);
    }
    strip(to, s.hp, 0, b.hp.share, hp, &b.hp);
    if (b.sp >= 0) strip(to, s.sp, 0, b.sp, kSp, nullptr);
    if (b.ticks) ticks(to, s.hp);
}

void meshOf(uaui::Triangles& to, const std::vector<Piece>& pieces) {
    const auto premultiplied = [](uint32_t rgba) {
        const uint32_t a = rgba & 255;
        const auto part = [&](int shift) { return ((rgba >> shift & 255) * a + 127) / 255; };
        return a << 24 | part(24) << 16 | part(16) << 8 | part(8);
    };
    for (const Piece& p : pieces) {
        const int first = int(to.points.size());
        const uint32_t top = premultiplied(p.top), bottom = premultiplied(p.bottom);
        for (const int i : {0, 1, 2, 3})
            to.points.push_back(
                {float(p.x + (i & 1 ? p.w : 0)), float(p.y + (i & 2 ? p.h : 0)), i & 2 ? bottom : top, 0, 0});
        to.indices.insert(to.indices.end(), {first, first + 1, first + 2, first + 1, first + 3, first + 2});
    }
}

const Motion& Motions::step(uint32_t whose, int hp, int most, uint64_t ms) {
    Kept& k = all_[whose];
    k.ms = ms;
    k.motion.step(hp, most, ms);
    return k.motion;
}

void Motions::sweep(uint64_t ms) {
    constexpr uint64_t kGoneMs = 250;
    for (auto it = all_.begin(); it != all_.end();) it = ms - it->second.ms > kGoneMs ? all_.erase(it) : std::next(it);
}

}  // namespace uagfx::hpbar
