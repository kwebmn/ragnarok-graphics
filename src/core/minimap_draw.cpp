#include "core/minimap_draw.hpp"

#include <algorithm>
#include <cmath>

#include "core/minimap_shapes.hpp"

#if defined(__SSE2__)
#include <emmintrin.h>
#endif

namespace uagfx::minimap {
namespace {

using namespace shapes;
using uaui::Point;

struct XY {
    float x = 0, y = 0;
};
XY operator+(XY a, XY b) { return {a.x + b.x, a.y + b.y}; }
XY operator-(XY a, XY b) { return {a.x - b.x, a.y - b.y}; }
XY operator*(XY a, float k) { return {a.x * k, a.y * k}; }
float dot(XY a, XY b) { return a.x * b.x + a.y * b.y; }
float cross(XY a, XY b) { return a.x * b.y - a.y * b.x; }
float length(XY a) { return std::sqrt(a.x * a.x + a.y * a.y); }

// ---- the map's pixels ----

// 3.0.11-beta.72: two pixels mixed, `t` of 256 the second's share - the four channels at once, two in each half
uint32_t mix(uint32_t a, uint32_t b, uint32_t t) {
    const uint32_t rb = ((a & 0x00FF00FFu) * (256 - t) + (b & 0x00FF00FFu) * t) >> 8;
    const uint32_t ag = ((a >> 8) & 0x00FF00FFu) * (256 - t) + ((b >> 8) & 0x00FF00FFu) * t;
    return (rb & 0x00FF00FFu) | (ag & 0xFF00FF00u);
}

// A premultiplied pixel over the ground (its channels never past its alpha: no carry between them)
uint32_t overGround(uint32_t p, uint32_t ground) {
    const uint32_t a = p >> 24, keep = 256 - a - (a >> 7);
    const uint32_t rb = (((ground & 0x00FF00FFu) * keep) >> 8) & 0x00FF00FFu;
    const uint32_t g = (((ground >> 8) & 0xFFu) * keep) & 0xFF00u;
    return 0xFF000000u | ((p & 0x00FFFFFFu) + rb + g);
}

// Two rows mixed, `t` of 256 the second's share, over the ground: mix and overGround, four pixels at once
void mixRows(uint32_t* out, const uint32_t* a, const uint32_t* b, uint32_t t, uint32_t bare, int n) {
    int x = 0;
#if defined(__SSE2__)
    const __m128i zero = _mm_setzero_si128(), solid = _mm_set1_epi32(int(0xFF000000u)), all = _mm_set1_epi16(256);
    const __m128i ofA = _mm_set1_epi16(short(256 - t)), ofB = _mm_set1_epi16(short(t));
    const __m128i under = _mm_unpacklo_epi8(_mm_set1_epi32(int(bare)), zero);
    const auto two = [&](__m128i pa, __m128i pb) {  // two pixels, 16 bits a channel
        const __m128i p = _mm_srli_epi16(_mm_add_epi16(_mm_mullo_epi16(pa, ofA), _mm_mullo_epi16(pb, ofB)), 8);
        const __m128i alpha = _mm_shufflehi_epi16(_mm_shufflelo_epi16(p, 0xFF), 0xFF);
        const __m128i keep = _mm_sub_epi16(_mm_sub_epi16(all, alpha), _mm_srli_epi16(alpha, 7));
        return _mm_add_epi16(p, _mm_srli_epi16(_mm_mullo_epi16(under, keep), 8));
    };
    for (; x + 4 <= n; x += 4) {
        const __m128i pa = _mm_loadu_si128(reinterpret_cast<const __m128i*>(a + x));
        const __m128i pb = _mm_loadu_si128(reinterpret_cast<const __m128i*>(b + x));
        const __m128i low = two(_mm_unpacklo_epi8(pa, zero), _mm_unpacklo_epi8(pb, zero));
        const __m128i high = two(_mm_unpackhi_epi8(pa, zero), _mm_unpackhi_epi8(pb, zero));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(out + x), _mm_or_si128(_mm_packus_epi16(low, high), solid));
    }
#endif
    for (; x < n; ++x) out[x] = overGround(mix(a[x], b[x], t), bare);
}

// The map's picture at `cellPx` pixels to a cell: w x h pixels of it from (x0, y0) on, whole ones from its north-west
// corner, into `out` (its rows `stride` apart); the ground where it has none. A pixel is the same whenever it is made.
// 3.0.11-beta.57 (R-T942DZ: the minimap painted again at each step, 15.6 ms at 4K): what a column or a row takes from
// the picture worked out once for it. 3.0.11-beta.72: the smallest level with as many pixels a cell as the view shows
void mapPixels(uint32_t* out, int stride, int w, int h, const Scene& sc, float cellPx, int x0, int y0) {
    const uint32_t bare = ground();
    const MapPicture::Level* lv = nullptr;
    if (sc.picture && !sc.picture->levels.empty() && sc.map.w > 0 && sc.map.h > 0 && cellPx > 0) {
        const float need = cellPx * float(sc.map.w);
        for (const MapPicture::Level& l : sc.picture->levels)
            if (!lv || float(l.w) >= need * 0.999f) lv = &l;
    }
    struct Column {
        int x0 = 0, x1 = 0;  // the level's two columns
        uint32_t wx = 0;     // between them, of 256
    };
    static thread_local std::vector<Column> columns;
    columns.clear();
    int left = 0;  // the first of the view's columns over the map: the others follow it
    for (int x = 0; lv && x < w; ++x) {
        const float cx = (float(x0 + x) + 0.5f) / cellPx;
        if (!(cx >= 0 && cx < float(sc.map.w))) continue;
        if (columns.empty()) left = x;
        Column c;
        const float fx = std::clamp(cx / float(sc.map.w) * float(lv->w) - 0.5f, 0.0f, float(lv->w - 1));
        c.x0 = int(fx);
        c.x1 = std::min(c.x0 + 1, lv->w - 1);
        c.wx = std::min(256u, uint32_t((fx - float(c.x0)) * 256.0f + 0.5f));
        columns.push_back(c);
    }
    const int n = int(columns.size());
    // A row of the level between its columns, made once: many of the view's rows lie between the same two. The two are
    // neighbours - an even one and an odd one
    struct Across {
        int row = -1;
        std::vector<uint32_t> px;
    };
    static thread_local Across across[2];
    for (Across& a : across) a.row = -1, a.px.resize(size_t(n));
    const auto rowOf = [&](int y) {
        Across& a = across[y & 1];
        if (a.row != y) {
            a.row = y;
            const uint32_t* from = lv->px.data() + size_t(y) * size_t(lv->w);
            for (int x = 0; x < n; ++x) {
                const Column& c = columns[size_t(x)];
                a.px[size_t(x)] = mix(from[c.x0], from[c.x1], c.wx);
            }
        }
        return a.px.data();
    };
    for (int y = 0; y < h; ++y) {
        uint32_t* row = out + size_t(y) * size_t(stride);
        const float cy = (float(y0 + y) + 0.5f) / cellPx;
        if (!n || !(cy >= 0 && cy < float(sc.map.h))) {
            std::fill(row, row + w, bare);
            continue;
        }
        const float fy = std::clamp(cy / float(sc.map.h) * float(lv->h) - 0.5f, 0.0f, float(lv->h - 1));
        const int ty = int(fy);
        const uint32_t wy = std::min(256u, uint32_t((fy - float(ty)) * 256.0f + 0.5f));
        const uint32_t *top = rowOf(ty), *low = rowOf(std::min(ty + 1, lv->h - 1));
        std::fill(row, row + left, bare);
        // between the four nearest, premultiplied - a see-through one adds nothing: the ground shows there
        mixRows(row + left, top, low, wy, bare, n);
        std::fill(row + left + n, row + w, bare);
    }
}

int wrapped(int v, int n) {
    const int r = v % n;
    return r < 0 ? r + n : r;
}

constexpr int kWhiteSide = 4;  // the sheet's white square: the plain colours are drawn from its middle

}  // namespace

void Sheet::lay(int w, int h) {
    w_ = w, h_ = h, signsH_ = wanted_;
    picture_.start(std::max(w, 256), h + 1 + signsH_);
    made_ = false;
    clearSigns();
}

void Sheet::clearSigns() {
    signs_.clear();
    std::fill(picture_.px.begin() + ptrdiff_t(size_t(h_) * size_t(picture_.width)), picture_.px.end(), 0u);
    for (int y = 0; y < kWhiteSide; ++y) {
        const auto row = picture_.px.begin() + ptrdiff_t(size_t(h_ + 1 + y) * size_t(picture_.width));
        std::fill(row, row + kWhiteSide, 0xFFFFFFFFu);
    }
    shelfX_ = kWhiteSide + 1, shelfY_ = h_ + 1, shelfH_ = kWhiteSide + 1;
    picture_.touch(Rect{0, h_, picture_.width, picture_.height});
}

void Sheet::room() {
    const bool stale = std::any_of(signs_.begin(), signs_.end(), [&](const Kept& k) { return k.round != round_; });
    if (stale) clearSigns();
    else picture_.grow(h_ + 1 + (signsH_ *= 2));
}

uaui::Point Sheet::white(float x, float y, uint32_t argb) const {
    return {x, y, argb, u(kWhiteSide / 2.0f), v(float(h_ + 1) + kWhiteSide / 2.0f)};
}

void Sheet::make(const Scene& sc, int x, int y, int w, int h) {
    for (int a = 0; a < h;) {
        const int ty = wrapped(y + a - atY_, h_), high = std::min(h - a, h_ - ty);
        for (int b = 0; b < w;) {
            const int tx = wrapped(x + b - atX_, w_), wide = std::min(w - b, w_ - tx);
            mapPixels(picture_.px.data() + size_t(ty) * size_t(picture_.width) + size_t(tx), picture_.width, wide, high,
                      sc, of_.cellPx, x + b, y + a);
            picture_.touch(Rect{tx, ty, tx + wide, ty + high});
            b += wide;
        }
        a += high;
    }
}

void Sheet::view(const Scene& sc, float cellPx, int x, int y, int w, int h, bool whole) {
    if (w != w_ || h != h_) lay(w, h);
    const Of of{sc.picture ? sc.picture->serial : 0, cellPx, sc.map.w, sc.map.h, ground()};
    const int dx = x - x_, dy = y - y_;
    const bool other = !made_ || !(of == of_);
    if (!other && !dx && !dy) return;
    of_ = of, x_ = x, y_ = y, made_ = true;
    if (other || whole || std::abs(dx) >= w || std::abs(dy) >= h) {
        atX_ = x, atY_ = y;
        make(sc, x, y, w, h);
        ++wholes_;
        return;
    }
    if (dx) make(sc, dx > 0 ? x + w - dx : x, y, std::abs(dx), h);
    if (dy) make(sc, x, dy > 0 ? y + h - dy : y, w, std::abs(dy));
}

std::vector<Sheet::Part> Sheet::parts() const {
    // a pixel past the square's sides belongs to it too: its corners' soft rim
    struct Side {
        float from, to, by;
    };
    const auto sides = [](int at, int size) {
        const int t = wrapped(at, size);
        std::vector<Side> out{{-1.0f, t ? float(size - t) : float(size + 1), float(t)}};
        if (t) out.push_back({float(size - t), float(size + 1), float(t - size)});
        return out;
    };
    std::vector<Part> out;
    for (const Side& b : sides(y_ - atY_, h_))
        for (const Side& a : sides(x_ - atX_, w_)) out.push_back(Part{a.from, b.from, a.to, b.to, a.by, b.by});
    return out;
}

bool Sheet::sign(const Key& key, int w, int h, float cx, float cy, const std::function<void(panel::Picture&)>& paint,
                 Sign& out) {
    for (Kept& k : signs_)
        if (k.key == key) {
            k.round = round_;
            out = k.sign;
            return true;
        }
    if (shelfX_ + w > picture_.width) shelfX_ = 0, shelfY_ += shelfH_, shelfH_ = 0;
    if (shelfX_ + w > picture_.width || shelfY_ + h > picture_.height) return false;
    panel::Picture p;
    p.width = w, p.height = h;
    p.px.assign(size_t(w) * size_t(h), 0u);
    paint(p);
    out = Sign{shelfX_, shelfY_, w, h, cx, cy};
    for (int y = 0; y < h; ++y)
        std::copy_n(p.px.begin() + ptrdiff_t(size_t(y) * size_t(w)), w,
                    picture_.px.begin() + ptrdiff_t(size_t(out.y + y) * size_t(picture_.width) + size_t(out.x)));
    picture_.touch(Rect{out.x, out.y, out.x + w, out.y + h});
    signs_.push_back(Kept{key, out, round_});
    shelfX_ += w + 1, shelfH_ = std::max(shelfH_, h + 1);
    return true;
}

namespace {

// ---- the triangles ----

uint32_t ink(uint32_t rgb, float a) {  // premultiplied
    const float k = std::clamp(a, 0.0f, 1.0f);
    uint32_t out = uint32_t(k * 255.0f + 0.5f) << 24;
    for (int sh = 0; sh <= 16; sh += 8) out |= uint32_t(float((rgb >> sh) & 0xFF) * k + 0.5f) << sh;
    return out;
}

Point between(const Point& a, const Point& b, float t) {
    Point o{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, 0, a.u + (b.u - a.u) * t, a.v + (b.v - a.v) * t};
    for (int sh = 0; sh <= 24; sh += 8) {
        const float ca = float((a.argb >> sh) & 0xFF), cb = float((b.argb >> sh) & 0xFF);
        o.argb |= uint32_t(ca + (cb - ca) * t + 0.5f) << sh;
    }
    return o;
}

// What of a convex polygon lies where side() is not below 0
template <typename F>
void cut(std::vector<Point>& poly, F side) {
    static thread_local std::vector<Point> out;
    out.clear();
    const size_t n = poly.size();
    for (size_t i = 0; i < n; ++i) {
        const Point &a = poly[i], &b = poly[(i + 1) % n];
        const float sa = side(a), sb = side(b);
        if (sa >= 0) out.push_back(a);
        if ((sa >= 0) != (sb >= 0)) out.push_back(between(a, b, sa / (sa - sb)));
    }
    poly.swap(out);
}

// The square's outline `grow` out of it, its corners' curve in short steps; a square one: its four corners
std::vector<XY> outlineOf(float w, float h, float r, float grow) {
    if (r <= 0) return {{w + grow, h + grow}, {-grow, h + grow}, {-grow, -grow}, {w + grow, -grow}};
    const int steps = std::clamp(int(r / 2.5f) + 1, 3, 12);
    const XY middle[4] = {{w - r, h - r}, {r, h - r}, {r, r}, {w - r, r}};
    std::vector<XY> out;
    for (int c = 0; c < 4; ++c)
        for (int i = 0; i <= steps; ++i) {
            const float a = (float(c) + float(i) / float(steps)) * 1.5707963f;
            out.push_back(middle[c] + XY{std::cos(a), std::sin(a)} * (r + grow));
        }
    return out;
}

// The triangles go into a mesh cut at the square's edge, its corners' curve with it
class Pen {
public:
    Pen(Mesh& to, const Sheet& sheet, float w, float h, float corner)
        : to_(to), sheet_(sheet), w_(w), h_(h), r_(corner), edge_(outlineOf(w, h, corner, 0)) {}

    void poly(std::initializer_list<Point> p) {
        now_.assign(p);
        put();
    }
    void solid(std::initializer_list<std::pair<XY, uint32_t>> p) {  // plain colours
        now_.clear();
        for (const auto& [at, argb] : p) now_.push_back(sheet_.white(at.x, at.y, argb));
        put();
    }
    // A sign, its middle on a pixel's
    void sign(const Sheet::Sign& g, int x, int y) {
        const float x0 = float(x) + 0.5f - g.cx, y0 = float(y) + 0.5f - g.cy;
        const float x1 = x0 + float(g.w), y1 = y0 + float(g.h);
        const float u0 = sheet_.u(float(g.x)), v0 = sheet_.v(float(g.y));
        const float u1 = sheet_.u(float(g.x + g.w)), v1 = sheet_.v(float(g.y + g.h));
        poly({{x0, y0, ~0u, u0, v0}, {x1, y0, ~0u, u1, v0}, {x1, y1, ~0u, u1, v1}, {x0, y1, ~0u, u0, v1}});
    }
    const Sheet& sheet() const { return sheet_; }
    void whole(const std::vector<Point>& p) { push(p); }  // not cut

private:
    void put() {
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (const Point& p : now_)
            x0 = std::min(x0, p.x), x1 = std::max(x1, p.x), y0 = std::min(y0, p.y), y1 = std::max(y1, p.y);
        if (x1 <= 0 || y1 <= 0 || x0 >= w_ || y0 >= h_) return;
        const bool in = x0 >= 0 && y0 >= 0 && x1 <= w_ && y1 <= h_;
        const bool byCorner = r_ > 0 && (x0 < r_ || x1 > w_ - r_) && (y0 < r_ || y1 > h_ - r_);
        if (!in || byCorner)
            for (size_t i = 0; i < edge_.size() && now_.size() >= 3; ++i) {
                const XY a = edge_[i], d = edge_[(i + 1) % edge_.size()] - a;
                cut(now_, [&](const Point& p) { return cross(d, XY{p.x, p.y} - a); });
            }
        push(now_);
    }
    void push(const std::vector<Point>& p) {
        if (p.size() < 3) return;
        const int base = int(to_.points.size());
        to_.points.insert(to_.points.end(), p.begin(), p.end());
        for (int i = 1; i + 1 < int(p.size()); ++i)
            for (const int k : {0, i, i + 1}) to_.indices.push_back(base + k);
    }

    Mesh& to_;
    const Sheet& sheet_;
    float w_, h_, r_;
    std::vector<XY> edge_;
    std::vector<Point> now_;
};

// The map itself: the sheet's pixels in the square, its corners' curve soft by a pixel
void base(Pen& pen, float w, float h, float r) {
    const std::vector<XY> in = outlineOf(w, h, r, r > 0 ? -0.5f : 0.0f), out = outlineOf(w, h, r, r > 0 ? 0.5f : 0.0f);
    std::vector<Point> now;
    for (const Sheet::Part& part : pen.sheet().parts()) {
        const auto put = [&] {
            cut(now, [&](const Point& p) { return p.x - part.x0; });
            if (!now.empty()) cut(now, [&](const Point& p) { return part.x1 - p.x; });
            if (!now.empty()) cut(now, [&](const Point& p) { return p.y - part.y0; });
            if (!now.empty()) cut(now, [&](const Point& p) { return part.y1 - p.y; });
            for (Point& p : now) p.u = pen.sheet().u(p.x + part.du), p.v = pen.sheet().v(p.y + part.dv);
            pen.whole(now);
        };
        now.clear();
        for (const XY& p : in) now.push_back({p.x, p.y, ~0u, 0, 0});
        put();
        for (size_t i = 0; r > 0 && i < in.size(); ++i) {
            const size_t j = (i + 1) % in.size();
            now = {{in[i].x, in[i].y, ~0u, 0, 0}, {in[j].x, in[j].y, ~0u, 0, 0}, {out[j].x, out[j].y, 0, 0, 0},
                   {out[i].x, out[i].y, 0, 0, 0}};
            put();
        }
    }
}

// A round's part from the angle `from` on by `by` (radians): its inside out of `tip`, its rim soft by a pixel
void sector(Pen& pen, XY middle, XY tip, float from, float by, float r, uint32_t argb) {
    const float in = std::max(0.0f, r - 0.5f), out = r + 0.5f;
    const int steps = std::max(1, int(std::fabs(by) * std::sqrt(out) / 0.9f) + 1);
    XY was{};
    for (int i = 0; i <= steps; ++i) {
        const float a = from + by * float(i) / float(steps);
        const XY way{std::cos(a), std::sin(a)};
        if (i) {
            pen.solid({{tip, argb}, {middle + was * in, argb}, {middle + way * in, argb}});
            pen.solid({{middle + was * in, argb}, {middle + way * in, argb}, {middle + way * out, 0},
                       {middle + was * out, 0}});
        }
        was = way;
    }
}

// A line through the points, `width` wide: its sides soft by a pixel, its turns and ends round, nothing drawn twice
void strip(Pen& pen, const std::vector<XY>& p, float width, uint32_t argb) {
    const int legs = int(p.size()) - 1;
    if (legs < 1) return;
    const float in = std::max(0.0f, width / 2 - 0.5f), out = width / 2 + 0.5f;
    struct Leg {
        XY way, side;  // along it, to its one side
        float len;
        XY in[2][2], out[2][2];  // its start's and its end's corners, on that side and on the other
    };
    std::vector<Leg> leg(static_cast<size_t>(legs));
    for (int i = 0; i < legs; ++i) {
        Leg& l = leg[size_t(i)];
        const XY d = p[size_t(i) + 1] - p[size_t(i)];
        l.len = std::max(1e-3f, length(d));
        l.way = d * (1 / l.len);
        l.side = {-l.way.y, l.way.x};
        for (int end = 0; end < 2; ++end)
            for (int k = 0; k < 2; ++k) {
                l.in[end][k] = p[size_t(i + end)] + l.side * (k ? -in : in);
                l.out[end][k] = p[size_t(i + end)] + l.side * (k ? -out : out);
            }
    }
    constexpr float kHalf = 3.14159265f;
    const auto angle = [](XY a) { return std::atan2(a.y, a.x); };
    const auto endAt = [&](XY at, XY side) { sector(pen, at, at, angle(side), kHalf, width / 2, argb); };
    endAt(p.front(), leg.front().side);
    for (int i = 1; i < legs; ++i) {
        Leg &a = leg[size_t(i) - 1], &b = leg[size_t(i)];
        const XY at = p[size_t(i)];
        const float c = dot(a.way, b.way), z = cross(a.way, b.way);
        if (std::fabs(z) < 1e-4f && c > 0) continue;  // straight on
        if (c < -0.5f || out * std::fabs(z) / (1 + c) > std::min(a.len, b.len)) {  // back, or legs too short: two ends
            endAt(at, a.side * -1);
            endAt(at, b.side);
            continue;
        }
        const int k = z > 0 ? 0 : 1;  // the side the turn is to: the legs meet in one corner there
        const XY meet = (a.side + b.side) * ((k ? -1.0f : 1.0f) / (1 + c));
        a.in[1][k] = b.in[0][k] = at + meet * in;
        a.out[1][k] = b.out[0][k] = at + meet * out;
        const XY from = a.side * (k ? 1.0f : -1.0f);  // the other: round
        sector(pen, at, at + meet * in, angle(from), (z > 0 ? 1.0f : -1.0f) * std::acos(std::clamp(c, -1.0f, 1.0f)),
               width / 2, argb);
    }
    endAt(p.back(), leg.back().side * -1);
    for (const Leg& l : leg) {
        pen.solid({{l.in[0][0], argb}, {l.in[1][0], argb}, {l.in[1][1], argb}, {l.in[0][1], argb}});
        for (int k = 0; k < 2; ++k)
            pen.solid({{l.in[0][k], argb}, {l.in[1][k], argb}, {l.out[1][k], 0}, {l.out[0][k], 0}});
    }
}

// A box with round corners filled, soft by a pixel; its edge `edgeW` wide over it (0 none)
void roundBox(Pen& pen, const panel::Box& b, float r, uint32_t fill, uint32_t edge = 0, float edgeW = 0) {
    const auto at = [&](float grow) {
        std::vector<XY> o = outlineOf(b.w, b.h, std::clamp(r, 0.6f, std::min(b.w, b.h) / 2), grow);
        for (XY& p : o) p = p + XY{b.x, b.y};
        return o;
    };
    const std::vector<XY> out = at(0.5f), in = at(-0.5f), under = at(0.5f - edgeW), core = at(-0.5f - edgeW);
    const XY middle{b.x + b.w / 2, b.y + b.h / 2};
    for (size_t i = 0; i < out.size(); ++i) {
        const size_t j = (i + 1) % out.size();
        pen.solid({{middle, fill}, {in[i], fill}, {in[j], fill}});
        pen.solid({{in[i], fill}, {in[j], fill}, {out[j], 0}, {out[i], 0}});
        if (edgeW <= 0) continue;
        pen.solid({{in[i], edge}, {in[j], edge}, {out[j], 0}, {out[i], 0}});
        if (edgeW > 1) pen.solid({{under[i], edge}, {under[j], edge}, {in[j], edge}, {in[i], edge}});
        pen.solid({{core[i], 0}, {core[j], 0}, {under[j], edge}, {under[i], edge}});
    }
}

// ---- the marks ----

// 3.0.11-beta.196 (the tester: «відображення нпц перекриває значок кафри»): the marks in the order they are drawn -
// their kind, the NPCs' dots first, then the warps, the Kafras, the party; the list's order within a kind
std::vector<size_t> drawOrder(const std::vector<Mark>& marks) {
    std::vector<size_t> order(marks.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    const auto rank = [](Glyph g) {  // 3.0.11-beta.201: the guild's under the party's, the server's marks on top
        return g == Glyph::Dot ? 0 : g == Glyph::Warp ? 1 : g == Glyph::Kafra ? 2 : g == Glyph::Guild ? 3
                                                                              : g == Glyph::Member ? 4 : 5;
    };
    std::stable_sort(order.begin(), order.end(),
                     [&](size_t a, size_t b) { return rank(marks[a].glyph) < rank(marks[b].glyph); });
    return order;
}

void paintMark(panel::Picture& out, const Mark& m, float x, float y, float r, float s, float corner, bool classic) {
    switch (m.glyph) {
        case Glyph::Warp:  // a portal: a dark disc, its blue ring, a white heart
            panel::circle(out, x, y, r + 1, kBlack, 0.6f);
            panel::circle(out, x, y, r, kPortal, 0.95f);
            ring(out, x, y, r - 0.8f * s, 1.5f * s, kPortalRing, 1.0f);
            panel::circle(out, x, y, r * 0.3f, kWhite, 1.0f);
            break;
        case Glyph::Kafra:
            if (m.picture && m.picture->width > 0) {  // 3.0.11-beta.196: its face in a round, a pink ring
                panel::circle(out, x, y, r + 1.5f, kBlack, 0.7f);
                panel::circle(out, x, y, r, kDark, 1.0f);
                faceIn(out, *m.picture, x, y, r - 1.2f * s);
                ring(out, x, y, r - 0.6f * s, 1.6f * s, kKafra, 1.0f);
            } else {  // the concept's pink «K»
                panel::roundRect(out, panel::Box{x - r, y - r, 2 * r, 2 * r}, corner, kKafra, 1.0f, kWhite, 0.9f,
                                 std::max(1.0f, s));
            }
            break;
        case Glyph::Dot:
            panel::circle(out, x, y, r + 1.2f, kBlack, 0.8f);
            panel::circle(out, x, y, r, m.rgb, 1.0f);
            break;
        case Glyph::Spot:  // 3.0.11-beta.201: a server's mark - its colour round a white middle, a dark edge
            panel::circle(out, x, y, r + 1.5f, kBlack, 0.75f);
            panel::circle(out, x, y, r, m.rgb, 1.0f);
            panel::circle(out, x, y, r * 0.32f, kWhite, 1.0f);
            break;
        case Glyph::Guild:  // 3.0.11-beta.219: a guild mate - a pink triangle pointing up, a dark edge
            if (classic) {  // 3.0.11-beta.222: a round dot, as the game drew it
                panel::circle(out, x, y, r + 1.2f, kBlack, 0.8f);
                panel::circle(out, x, y, r, kGuildRing, 1.0f);
            } else {
                guildSign(out, x, y, r, s);
            }
            break;
        case Glyph::Member:  // 3.0.11-beta.83: its face in a dark round, a blue ring (a dead one's red)
            if (classic) {
                panel::circle(out, x, y, r * 0.6f + 1.2f, kBlack, 0.8f);
                panel::circle(out, x, y, r * 0.6f, m.dead ? kDeadRing : kMemberRing, 1.0f);
                break;
            }
            panel::circle(out, x, y, r + 1.5f, kBlack, 0.7f);
            panel::circle(out, x, y, r, kDark, 1.0f);
            if (m.picture && m.picture->width > 0) faceIn(out, *m.picture, x, y, r - 1.2f * s);
            ring(out, x, y, r - 0.6f * s, 1.6f * s, m.dead ? kDeadRing : kMemberRing, 1.0f);
            break;
    }
}

uint32_t sumOf(const panel::Picture* p) {  // a face's: painted anew at the same place, it is another sign
    if (!p || p->width <= 0) return 0;
    uint32_t h = uint32_t(p->width) * 2654435761u ^ uint32_t(p->height);
    for (size_t i = 0; i < p->px.size(); i += 5) h = (h ^ p->px[i]) * 16777619u;
    return h | 1u;
}

// The signs' kinds: a mark's look (its glyph, dead, classic) under 64, then the others'
enum : int { kHoverRing = 64, kWaypoint, kPinSign };

struct How {
    float s = 1;        // the scale
    float big = 1;      // the marks' and the way's size by the view (a big one's more)
    float marks = 1;    // the marks' own besides (the minimap's zoom)
    bool thin = false;  // 3.0.24-beta.55: the marks over each other left out
};

// What lies still in the square; false: a sign had no room
bool still(Drawn& d, const Scene& sc, const View& v, const How& how, const Letters& letters) {
    d.still.clear();
    d.sheet.begin(int(64 * std::max(1.0f, how.s * how.big * how.marks)));
    const int x0 = int(std::lround(v.left * v.cellPx)), y0 = int(std::lround((float(sc.map.h) - v.top) * v.cellPx));
    d.sheet.view(sc, v.cellPx, x0, y0, d.w, d.h, d.stretched);
    const float w = float(d.w), h = float(d.h), s = how.s, big = how.big;
    Pen pen(d.still, d.sheet, w, h, d.corner);
    base(pen, w, h, d.corner);
    // a cell's middle in the square: on the map's pixels, so that a mark keeps its place on them as they move
    const auto place = [&](const Cell& c) {
        return XY{(float(c.x) + 0.5f) * v.cellPx - float(x0), (float(sc.map.h - c.y) - 0.5f) * v.cellPx - float(y0)};
    };
    const auto pixel = [](float at) { return int(std::floor(at)); };
    const auto inside = [&](XY p, float r) { return p.x >= -r && p.y >= -r && p.x <= w + r && p.y <= h + r; };
    Sheet::Sign g;
    // a round sign `reach` wide each way
    const auto round = [&](const Sheet::Key& key, float reach, XY at, const auto& paint) {
        const int half = int(reach) + 2, side = 2 * half + 1;
        const float c = float(half) + 0.5f;
        if (!d.sheet.sign(key, side, side, c, c, [&](panel::Picture& p) { paint(p, c); }, g)) return false;
        pen.sign(g, pixel(at.x), pixel(at.y));
        return true;
    };

    for (const ZoneMark& z : sc.zones) {  // 3.0.18-beta.240: a monster zone - a soft red area with its edge
        const XY a = place(Cell{z.cell.x - z.rx, z.cell.y + z.ry}), b = place(Cell{z.cell.x + z.rx, z.cell.y - z.ry});
        const panel::Box box{a.x, a.y, std::max(4.0f, b.x - a.x), std::max(4.0f, b.y - a.y)};
        roundBox(pen, box, std::min(box.w, box.h) / 2, ink(0xE05A4E, 0.16f), ink(0xE05A4E, 0.55f),
                 std::max(1.0f, 1.2f * s));
    }

    const std::vector<bool> shown =
        how.thin ? thinned(sc.marks, v, sc.map, s, big * how.marks) : std::vector<bool>(sc.marks.size(), true);
    for (const size_t i : drawOrder(sc.marks)) {
        if (!shown[i]) continue;
        const Mark& m = sc.marks[i];
        const XY at = place(m.cell);
        float r = radiusOf(m, s) * big * how.marks;  // 3.0.11-beta.201: the minimap's by its zoom
        if (!m.letter.empty() && m.glyph == Glyph::Dot && big > 1) r *= 1.7f;  // 3.0.18-beta.240: room for «$»
        if (!inside(at, r)) continue;
        if (int(i) == sc.hoverMark &&
            !round(Sheet::Key{kHoverRing, 0, 0, r, s}, r + 4 * s, at,
                   [&](panel::Picture& p, float c) { ring(p, c, c, r + 3 * s, 1.6f * s, kWhite, 0.95f); }))
            return false;
        Sheet::Key key{int(m.glyph) | (m.dead ? 8 : 0) | (sc.classicMarks ? 16 : 0), m.rgb, sumOf(m.picture), r, s,
                       3 * s * big};
        if (!round(key, r * 1.25f + 2.1f * s + 1.5f, at, [&](panel::Picture& p, float c) {
                paintMark(p, m, c, c, r, s, key.corner, sc.classicMarks);
                if (m.glyph == Glyph::Kafra && !m.picture && letters)
                    letters(p, Words{panel::Box{c - r, c - r, 2 * r, 2 * r}, "K", kWhite, r * 1.5f, true,
                                     Align::Center});
            }))
            return false;
    }

    if (sc.path.size() > 1) {  // the way: gold over a dark edge
        std::vector<XY> way;
        for (size_t i = 0; i < sc.path.size(); ++i) {
            const XY at = place(sc.path[i]);
            if (!way.empty() && length(at - way.back()) < 1.5f) {  // no legs shorter than a pixel or two
                if (i + 1 == sc.path.size() && way.size() > 1) way.back() = at;
                continue;
            }
            way.push_back(at);
        }
        strip(pen, way, 5.5f * big * s, ink(kBlack, 0.5f));
        strip(pen, way, 3.2f * big * s, ink(kRouteRgb, 1.0f));
    }
    for (const Cell& c : sc.waypoints) {  // 3.0.11-beta.71: the points set on the way - gold dots
        const XY at = place(c);
        const float r = 4.2f * s * big;
        if (inside(at, 0) && !round(Sheet::Key{kWaypoint, 0, 0, r, s}, r + 1.2f, at, [&](panel::Picture& p, float m) {
                panel::circle(p, m, m, r + 1.2f, kBlack, 0.6f);
                panel::circle(p, m, m, r, kRouteRgb, 1.0f);
            }))
            return false;
    }
    if (const XY at = place(sc.pinCell); sc.pin && inside(at, 0)) {
        const float size = 5 * s * big;  // its foot on the cell, its head size * 2.7 above
        const int half = int(size * 0.95f + 1.2f) + 2, foot = int(size * 0.25f) + 2, up = int(size * 2.7f + 1.2f) + 2;
        const float cx = float(half) + 0.5f, cy = float(up) + 0.5f;
        if (!d.sheet.sign(Sheet::Key{kPinSign, 0, 0, size, s}, 2 * half + 1, up + 1 + foot, cx, cy,
                          [&](panel::Picture& p) { pin(p, cx, cy, size); }, g))
            return false;
        pen.sign(g, pixel(at.x), pixel(at.y));
    }
    // the player: where they stand in the view itself - the arrow keeps its place in the middle as the map moves
    cellToPanel(v, sc.map, sc.player, d.px, d.py);
    d.player = sc.showPlayer && inside(XY{d.px, d.py}, 0);
    d.size = 9.5f * s * big;
    return true;
}

// The player: where the camera looks, a soft fan of its view; 3.0.11-beta.71 the arrow the way the character faces
// (the camera's when not known); neither known - a white dot
void player(Pen& pen, const Drawn& d, const Scene& sc) {
    const XY at{d.px, d.py};
    const float size = d.size, half = std::clamp(sc.fanHalf, 0.2f, 1.4f);  // the view: `half` each way
    const auto way = [](float east, float north) {  // north up; none: nothing
        const float len = std::hypot(east, north);
        return len < 1e-4f ? XY{} : XY{east / len, -north / len};
    };
    const XY look = way(sc.lookX, sc.lookY), head = way(sc.headX, sc.headY);
    const bool looks = look.x != 0 || look.y != 0, faces = head.x != 0 || head.y != 0;
    if (!looks && !faces) {
        sector(pen, at, at, 0, 6.2831853f, size * 0.32f + 1.5f, ink(kBlack, 0.85f));
        sector(pen, at, at, 0, 6.2831853f, size * 0.32f, ink(kWhite, 1.0f));
        return;
    }
    if (looks && sc.viewFan) {
        const float reach = size * 3.6f, soft = 2 / reach, mid = std::atan2(look.y, look.x);
        const auto rim = [&](float a, float k) { return at + XY{std::cos(a), std::sin(a)} * (reach * k); };
        const int slices = std::max(2, int((half - soft) * 2 / 0.12f) + 1);
        const uint32_t core = ink(kCone, 0.42f);
        for (int i = 0; i < slices; ++i) {
            const float a = mid - half + soft + (half - soft) * 2 * float(i) / float(slices);
            const float b = mid - half + soft + (half - soft) * 2 * float(i + 1) / float(slices);
            pen.solid({{at, core}, {rim(a, 1), 0}, {rim(b, 1), 0}});
        }
        constexpr int kRings = 5;  // its sides fade out over 2 pixels at the rim
        for (const float side : {-1.0f, 1.0f})
            for (int i = 0; i < kRings; ++i) {
                const float k0 = float(i) / kRings, k1 = float(i + 1) / kRings;
                const float a = mid + side * (half - soft), b = mid + side * half;
                pen.solid({{rim(a, k0), ink(kCone, 0.42f * (1 - k0))}, {rim(a, k1), ink(kCone, 0.42f * (1 - k1))},
                           {rim(b, k1), 0}, {rim(b, k0), 0}});
            }
    }
    // the arrow: a tip ahead, two wings behind it, a notch between them - the way the character faces
    const XY ahead = faces ? head : look, side{-ahead.y, ahead.x};
    const XY point[4] = {ahead * (size * 0.95f), ahead * (size * -0.6f) + side * (size * 0.62f),
                         ahead * (size * -0.22f), ahead * (size * -0.6f) + side * (size * -0.62f)};
    const auto shape = [&](float grow, uint32_t rgb) {
        XY p[4], in[4], out[4];
        for (int i = 0; i < 4; ++i) p[i] = point[i] + point[i] * (grow / std::max(1e-3f, length(point[i])));
        for (int i = 0; i < 4; ++i) {  // its outline half a pixel in and out: the sides moved, their corners with them
            const XY a = p[(i + 3) % 4], b = p[i], c = p[(i + 1) % 4];
            const XY u = (b - a) * (1 / std::max(1e-3f, length(b - a)));
            const XY v = (c - b) * (1 / std::max(1e-3f, length(c - b)));
            const XY nu{u.y, -u.x}, nv{v.y, -v.x};  // out of it: its corners go round with the angle
            const XY meet = (nu + nv) * (0.5f / std::max(0.05f, 1 + dot(nu, nv)));
            in[i] = at + b - meet, out[i] = at + b + meet;
        }
        const uint32_t c = ink(rgb, 1.0f);
        pen.solid({{in[0], c}, {in[1], c}, {in[2], c}});
        pen.solid({{in[0], c}, {in[2], c}, {in[3], c}});
        for (int i = 0; i < 4; ++i)
            pen.solid({{in[i], c}, {in[(i + 1) % 4], c}, {out[(i + 1) % 4], 0}, {out[i], 0}});
    };
    shape(1.6f, kWhite);
    shape(0, kArrow);
}

}  // namespace

void turn(Drawn& d, const Scene& sc) {
    ++d.turned;
    d.turning.clear();
    Pen pen(d.turning, d.sheet, float(d.w), float(d.h), d.corner);
    if (d.player) player(pen, d, sc);
    for (const panel::Box& b : d.labels) roundBox(pen, b, d.labelCorner, ink(kDark, 0.84f));
}

namespace {

void draw(Drawn& d, int w, int h, float corner, const Scene& sc, const View& v, const How& how,
          const std::vector<Label>& labels, const Letters& letters = {}) {
    d.w = std::max(1, w), d.h = std::max(1, h), d.corner = corner;
    d.labels.clear();
    for (const Label& l : labels) d.labels.push_back(l.box);
    d.labelCorner = kLabelCorner * how.s;
    for (int tries = 0; tries < 8 && !still(d, sc, v, how, letters); ++tries) d.sheet.room();
    ++d.made;
    turn(d, sc);
}

}  // namespace

void drawSquare(Drawn& d, const Layout& L, const Scene& sc, const Letters& letters) {
    How how;
    how.s = L.s;
    how.marks = markScale(sc.cells, sc.map, L.s) * L.grow;
    how.thin = true;
    draw(d, int(L.map.w), int(L.map.h), kCorner * L.s, sc, view(sc.map, sc.player, sc.cells, int(L.map.w)), how, {},
         letters);
}

void drawBig(Drawn& d, const Big& b, const Scene& sc) {
    How how;
    how.s = b.s;
    how.big = 1.5f;
    std::vector<Label> labels = bigLabels(b, sc);
    for (Label& l : labels) l.box.x -= b.map.x, l.box.y -= b.map.y;
    draw(d, int(b.map.w), int(b.map.h), 0, sc, bigView(b, sc), how, labels);
}

void drawView(Drawn& d, const MapView& m, const Scene& sc) {
    const View v = viewOf(m, sc.map);
    if (v.cellPx <= 0) {
        d.still.clear(), d.turning.clear();
        ++d.made, ++d.turned;
        return;
    }
    How how;
    how.s = m.s;
    how.big = 1.5f;
    draw(d, m.w, m.h, 0, sc, v, how, viewLabels(m, sc));
}

}  // namespace uagfx::minimap
