#include "core/exp_sheet.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "core/xbr.hpp"

namespace uagfx::expsheet {
namespace {

// whose digits, as large as whose stand, times what
struct Size {
    bool blue, asJob;
    float times;
};
constexpr Size kSizes[] = {{false, false, 1.5f}, {true, false, 1.5f}, {false, false, 1}, {true, false, 1},
                           {true, true, 1},      {false, false, 0.5f}, {true, true, 0.5f}};
constexpr float kStarWide = 5.5f, kStarHigh = 4.71f;  // of its number's digits
constexpr float kStarSoft = 1.4f;  // ... a little larger than 4 times the file's it is stretched, not made anew
constexpr int kMostWide = 2048;
constexpr float kLeast = 0.2f;  // a smaller unit: no picture to draw on

}  // namespace

spritefile::Image starOf(const spritefile::Image& red, bool job) {
    constexpr uint32_t kRed[] = {0xED6447, 0xBE4330, 0x8F2218, 0xF7A572, 0xF28559};
    constexpr uint32_t kAmber[] = {0xFAA628, 0xCD6C12, 0x7A3608, 0xFFEA96, 0xFFCA5C};
    constexpr uint32_t kBlue[] = {0x3882EA, 0x2052B2, 0x10286A, 0xACE0FF, 0x6EB2FC};
    spritefile::Image out = red;
    for (uint32_t& c : out.argb) {
        if (!(c >> 24)) continue;
        int best = 0, nearest = 1 << 30;
        for (int i = 0; i < int(std::size(kRed)); ++i) {
            int d = 0;
            for (const int shift : {16, 8, 0}) {
                const int part = int(c >> shift & 255) - int(kRed[i] >> shift & 255);
                d += part * part;
            }
            if (d < nearest) nearest = d, best = i;
        }
        c = (c & 0xFF000000u) | (job ? kBlue : kAmber)[best];
    }
    return out;
}

void Sheet::give(Glyphs glyphs, spritefile::Image star) {
    glyphs_ = std::move(glyphs), star_ = std::move(star);
    for (size_t g = 0; g < glyphs_.size(); ++g) dots_[g] = {glyphs_[g].w, glyphs_[g].h};
    unit_ = 0;
    whole_ = false;
}

// Rows of them, each glyph's sizes in a row's order: the digits' pictures of one size stand side by side
void Sheet::lay() {
    parts_.clear();
    int x = 1, y = 1, high = 0, wide = 0;
    const auto put = [&](Part p) {
        if (x > 1 && x + p.w + 1 > kMostWide) x = 1, y += high + 1, high = 0;
        p.x = x, p.y = y;
        x += p.w + 1, high = std::max(high, p.h), wide = std::max(wide, x);
        parts_.push_back(p);
    };
    for (const Size& size : kSizes)
        for (int g = 0; g < expdigits::kGlyphs; ++g) {
            Part p;
            p.glyph = g, p.job = size.blue, p.high = expdigits::restHigh(size.asJob, false) * unit_ * size.times;
            const std::array<int, 2> box = expdigits::sizeOf(g, p.high, dots_);
            p.w = box[0], p.h = box[1];
            put(p);
        }
    if (stars_ && star_.w > 0)
        for (const bool job : {false, true}) {
            Part p;
            p.glyph = expdigits::kGlyphs, p.job = job, p.high = expdigits::restHigh(job, false) * unit_;
            p.w = std::max(1, int(std::lround(kStarWide * p.high)));
            p.h = std::max(1, int(std::lround(kStarHigh * p.high)));
            if (float(p.w) <= kStarSoft * 4 * float(star_.w))
                p.w = std::min(p.w, 4 * star_.w), p.h = std::min(p.h, 4 * star_.h);
            put(p);
        }
    picture_.start(wide, y + high + 1);
    // each glyph's sizes one after another: it is made bright once
    std::stable_sort(parts_.begin(), parts_.end(), [](const Part& a, const Part& b) {
        return std::pair(a.glyph, a.job) < std::pair(b.glyph, b.job);
    });
    next_ = 0;
    brightGlyph_ = -1;
}

void Sheet::paint(const Part& p) {
    const int whose = p.glyph * 2 + (p.job ? 1 : 0);
    if (whose != brightGlyph_) {
        brightGlyph_ = whose;
        if (p.glyph < expdigits::kGlyphs) {
            bright_ = expdigits::bright(glyphs_[size_t(p.glyph)], p.job);
        } else {
            bright_ = starOf(star_, p.job);
            do {  // 16 times only for a very large one: 20 ms of a frame
                bright_.argb = xbr::scale4(bright_.argb.data(), bright_.w, bright_.h);
                bright_.w *= 4, bright_.h *= 4;
            } while (bright_.w < p.w);
        }
    }
    const spritefile::Image made = spritefile::filled(bright_, p.w, p.h);
    for (int row = 0; row < p.h; ++row)
        std::copy_n(made.argb.begin() + ptrdiff_t(row) * p.w, p.w,
                    picture_.px.begin() + ptrdiff_t(p.y + row) * picture_.width + p.x);
    picture_.touch(Rect{p.x, p.y, p.x + p.w, p.y + p.h});
}

bool Sheet::make(float unit, bool stars) {
    if (glyphs_[0].w <= 0 || unit < kLeast) return false;
    if (std::fabs(unit - unit_) > 0.001f || stars != stars_) {
        unit_ = unit, stars_ = stars;
        whole_ = false;
        lay();
        return false;
    }
    if (whole_) return true;
    const auto whose = [](const Part& p) { return std::pair(p.glyph, p.job); };
    for (const auto one = whose(parts_[next_]); next_ < parts_.size() && whose(parts_[next_]) == one; ++next_)
        paint(parts_[next_]);
    if (next_ < parts_.size()) return false;
    bright_ = spritefile::Image{};
    return whole_ = true;
}

// The size it is drawn from: its own pixel for pixel, else the next larger one, else the largest
const Sheet::Part* Sheet::find(int glyph, bool job, float high) const {
    const Part* best = nullptr;
    for (const Part& p : parts_) {
        if (p.glyph != glyph || p.job != job) continue;
        const bool small = best && best->high < high - 0.5f;  // than what is wanted
        if (!best || (small ? p.high > best->high : p.high >= high - 0.5f && p.high < best->high)) best = &p;
    }
    return best;
}

void Sheet::draw(uaui::Triangles& to, const expdigits::Number& n) const {
    if (!whole_ || n.opacity <= 0 || n.high <= 0) return;
    const uint32_t a = uint32_t(std::min(1.0f, n.opacity) * 255 + 0.5f), c = a << 24 | a << 16 | a << 8 | a;
    const float high = std::fabs(n.high - n.rest) < 0.5f ? n.rest : n.high;
    const float w = float(picture_.width), h = float(picture_.height);
    for (const expdigits::Placed& p : expdigits::row(n.value, n.job, n.x, n.y, high, dots_)) {
        const Part* from = find(p.glyph, n.job, high);
        if (!from) continue;
        const int first = int(to.points.size());
        for (const int i : {0, 1, 2, 3})
            to.points.push_back({float(p.x + (i & 1 ? p.w : 0)), float(p.y + (i & 2 ? p.h : 0)), c,
                                 float(from->x + (i & 1 ? from->w : 0)) / w,
                                 float(from->y + (i & 2 ? from->h : 0)) / h});
        to.indices.insert(to.indices.end(), {first, first + 1, first + 2, first + 1, first + 3, first + 2});
    }
}

std::array<expback::Star, 2> Sheet::stars() const {
    std::array<expback::Star, 2> out;
    const float w = float(std::max(1, picture_.width)), h = float(std::max(1, picture_.height));
    for (const Part& p : parts_)
        if (p.glyph == expdigits::kGlyphs)
            out[p.job ? 1 : 0] = {float(p.x) / w, float(p.y) / h, float(p.x + p.w) / w, float(p.y + p.h) / h};
    return out;
}

}  // namespace uagfx::expsheet
