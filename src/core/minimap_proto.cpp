#include "core/minimap_proto.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <vector>

#include "core/minimap_shapes.hpp"

namespace uagfx::minimap {
namespace {

using namespace shapes;

// At scale 1, the target's pixels (3.0.11-beta.31: the concept's v19_town - 200 a side, the bars under it)
constexpr float kRouteOneH = 28;  // 3.0.27-beta.91: a way of one line
constexpr float kSide = 220, kMargin = 10, kGap = 6, kBarH = 30, kRouteH = 46, kLineH = 19, kListPad = 7;
// 3.0.11-beta.127: the round trip's plate - 20 high, its words 58 wide, a graph of 60 bars a pixel each, 12 high
constexpr float kNetH = 20, kNetText = 58, kNetGraphW = 60, kNetGraphH = 12, kNetPad = 8;
constexpr float kClockW = 100;  // 3.0.27-beta.11 (idea 14): «Сервер 21:43» in it
constexpr uint32_t kNetGood = 0x5FD08A, kNetFair = 0xF0A050, kNetBad = 0xFF7D6E, kNetStall = 0xFF5A4E;
constexpr float kButton = 22, kButtonGap = 4;
constexpr float kBigFooter = 44;  // 3.0.11-beta.119: the big map's row of the layers' chips
// The concept's style A: its glass, white over it, its gold, its words' colours
constexpr uint32_t kAccent = 0xC9A55B, kAccent2 = 0xE6CB8A, kText = 0xECEFF5, kMuted = 0x9AA3B5;
uint32_t g_ground = kDarkGround;  // 3.0.24-beta.55: the map's square where it has no picture (setGround)

}  // namespace

void setGround(uint32_t argb) { g_ground = 0xFF000000u | (argb & 0xFFFFFFu); }
uint32_t ground() { return g_ground; }

int dropWarpDots(std::vector<uint32_t>& argb, int width, int height) {
    if (width <= 0 || height <= 0 || argb.size() < size_t(width) * size_t(height)) return 0;
    const auto rgbOf = [](uint32_t c, int& r, int& g, int& b) {
        r = int((c >> 16) & 0xFF), g = int((c >> 8) & 0xFF), b = int(c & 0xFF);
    };
    const auto pure = [&](uint32_t c) {  // opaque: the pictures' dots are (an AI picture's soft edge is not one)
        int r, g, b;
        rgbOf(c, r, g, b);
        return (c >> 24) >= 0xF0 && r >= 200 && g <= 50 && b <= 50;
    };
    const auto reddish = [&](uint32_t c) {
        int r, g, b;
        rgbOf(c, r, g, b);
        return r >= 90 && r - std::max(g, b) >= 50 && std::abs(g - b) <= 24;
    };
    const size_t n = size_t(width) * size_t(height);
    std::vector<uint8_t> fill(n, 0);  // 1 to fill
    std::vector<int> blob(n, -1);
    int dots = 0;
    std::vector<size_t> stack;
    for (size_t i = 0; i < n; ++i) {
        if (blob[i] >= 0 || !pure(argb[i])) continue;
        // a dot: its pure middle by flood, then its soft red edge within 3 pixels
        stack.assign(1, i);
        blob[i] = dots;
        std::vector<size_t> core;
        while (!stack.empty()) {
            const size_t j = stack.back();
            stack.pop_back();
            core.push_back(j);
            const int x = int(j % size_t(width)), y = int(j / size_t(width));
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int u = x + dx, v = y + dy;
                    if (u < 0 || v < 0 || u >= width || v >= height) continue;
                    const size_t k = size_t(v) * size_t(width) + size_t(u);
                    if (blob[k] < 0 && pure(argb[k])) {
                        blob[k] = dots;
                        stack.push_back(k);
                    }
                }
        }
        // its round whole (an enlarged picture's dot is hatched dark red inside): from its middle out past its farthest
        // pure pixel by 2.5, the reddish ones round it by 4 more
        double cx = 0, cy = 0;
        for (const size_t j : core) cx += double(j % size_t(width)), cy += double(j / size_t(width));
        cx = cx / double(core.size()) + 0.5, cy = cy / double(core.size()) + 0.5;
        double radius = 0;
        for (const size_t j : core)
            radius = std::max(radius, std::hypot(double(j % size_t(width)) + 0.5 - cx,
                                                 double(j / size_t(width)) + 0.5 - cy));
        // 3.0.16-beta.6 (R-W9VM29, ama_dun01's «X»: the picture's maze route is drawn in the same pure red - one blob
        // the whole map round, filled from its edges in, 47 s): a dot is round and small - its pure pixels at least
        // half its circle, its radius a 32nd of the picture at most (16 pixels at least); a line kept as drawn
        const double circle = 3.14159265358979 * std::max(1.0, radius * radius);
        if (double(core.size()) < 0.5 * circle || radius > std::max(16.0, double(std::max(width, height)) / 32.0))
            continue;
        const int reach = int(std::ceil(radius + 6.5));
        for (int v = std::max(0, int(cy) - reach); v <= std::min(height - 1, int(cy) + reach); ++v)
            for (int u = std::max(0, int(cx) - reach); u <= std::min(width - 1, int(cx) + reach); ++u) {
                const size_t k = size_t(v) * size_t(width) + size_t(u);
                const double d = std::hypot(double(u) + 0.5 - cx, double(v) + 0.5 - cy);
                if (keyedPink(argb[k])) continue;
                if (d <= radius + 2.5 || (d <= radius + 6.5 && reddish(argb[k]))) fill[k] = 1;
            }
        ++dots;
    }
    if (!dots) return 0;
    // filled ring by ring from its known pixels round it (the key's pink not taken where another colour is near)
    for (bool more = true; more;) {
        more = false;
        std::vector<std::pair<size_t, uint32_t>> ring;
        for (size_t i = 0; i < n; ++i) {
            if (!fill[i]) continue;
            const int x = int(i % size_t(width)), y = int(i / size_t(width));
            int sum[3] = {0, 0, 0}, count = 0, keyed = 0;
            uint32_t key = 0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int u = x + dx, v = y + dy;
                    if ((!dx && !dy) || u < 0 || v < 0 || u >= width || v >= height) continue;
                    const size_t k = size_t(v) * size_t(width) + size_t(u);
                    if (fill[k]) continue;
                    if (keyedPink(argb[k])) {
                        ++keyed;
                        key = argb[k];
                        continue;
                    }
                    int r, g, b;
                    rgbOf(argb[k], r, g, b);
                    sum[0] += r, sum[1] += g, sum[2] += b;
                    ++count;
                }
            if (count)
                ring.emplace_back(i, 0xFF000000u | uint32_t(sum[0] / count) << 16 | uint32_t(sum[1] / count) << 8 |
                                         uint32_t(sum[2] / count));
            else if (keyed)
                ring.emplace_back(i, key);
        }
        for (const auto& [i, c] : ring) {
            argb[i] = c;
            fill[i] = 0;
            more = true;
        }
    }
    return dots;
}

MapPicture wintry(const MapPicture& m, float snow) {
    MapPicture w = m;
    whiten(w, snow);
    return w;
}

void whiten(MapPicture& w, float snow) {
    static std::atomic<uint64_t> serials{uint64_t(1) << 62};  // apart from prepare's; the bigger picture's thread too
    if (snow <= 0.0f) return;
    w.serial = ++serials;
    w.snow = snow;
    const float deep = std::clamp(snow * 1.25f, 0.0f, 1.0f);
    static const float kLit[3] = {237.0f, 241.0f, 244.0f}, kShade[3] = {158.0f, 163.0f, 171.0f};  // r, g, b
    for (MapPicture::Level& level : w.levels)
        for (uint32_t& c : level.px) {
            const uint32_t a = c >> 24;
            if (!a) continue;
            float rgb[3];  // r, g, b, not premultiplied
            for (int k = 0; k < 3; ++k) rgb[k] = float((c >> (16 - 8 * k)) & 0xFF) * 255.0f / float(a);
            const float r = rgb[0], g = rgb[1], b = rgb[2];
            if (b > r + 10.0f && b >= g - 6.0f) continue;  // the water
            const float light = (0.299f * r + 0.587f * g + 0.114f * b) / 255.0f;
            const float lines = std::clamp((light - 0.12f) / 0.1f, 0.0f, 1.0f);  // the darkest kept
            if (lines <= 0.0f) continue;
            const float lit = std::clamp((light - 0.2f) / 0.5f, 0.0f, 1.0f);
            const float amount = deep * lines * (g >= r && g >= b ? 0.92f : 0.72f);  // the grass most
            uint32_t out = a << 24;
            for (int k = 0; k < 3; ++k) {
                const float to = kShade[k] + (kLit[k] - kShade[k]) * lit * lit * (3.0f - 2.0f * lit);
                const float v = std::clamp(rgb[k] + (to - rgb[k]) * amount, 0.0f, 255.0f);
                out |= uint32_t(v * float(a) / 255.0f + 0.5f) << (16 - 8 * k);
            }
            c = out;
        }
}

MapPicture prepare(const std::vector<uint32_t>& given, int width, int height) {
    static uint64_t serials = 0;  // 3.0.23-beta.3 (R-ZUPEYR): each picture its own
    MapPicture m;
    m.serial = ++serials;
    if (width <= 0 || height <= 0 || given.size() < size_t(width) * size_t(height)) return m;
    // 3.0.11-beta.201: the picture's warp dots out (the minimap's rings mark the warps) - on a copy, where it has any
    std::vector<uint32_t> undotted;
    const bool dotted = std::any_of(given.begin(), given.begin() + ptrdiff_t(size_t(width) * size_t(height)),
                                    [](uint32_t c) {
                                        return (c >> 24) >= 0xF0 && ((c >> 16) & 0xFF) >= 200 &&
                                               ((c >> 8) & 0xFF) <= 50 && (c & 0xFF) <= 50;
                                    });
    if (dotted) {
        undotted.assign(given.begin(), given.begin() + ptrdiff_t(size_t(width) * size_t(height)));
        dropWarpDots(undotted, width, height);
    }
    const std::vector<uint32_t>& argb = dotted ? undotted : given;
    MapPicture::Level first{width, height, std::vector<uint32_t>(size_t(width) * size_t(height))};
    std::vector<uint8_t> key(first.px.size());
    for (size_t i = 0; i < key.size(); ++i) key[i] = keyedPink(argb[i]);
    // a lossy upscale's pink fringe (texture_x4.zip: the first ring round the key 98.6 % pinkish, the second 35.8 %,
    // further in 0.1 % - the maps' own colours): pinkish within two pixels of the key
    const auto fringe = [&](int x, int y) {
        for (int v = std::max(0, y - 2); v <= std::min(height - 1, y + 2); ++v)
            for (int u = std::max(0, x - 2); u <= std::min(width - 1, x + 2); ++u)
                if (key[size_t(v) * size_t(width) + size_t(u)]) return true;
        return false;
    };
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {  // the game's pictures opaque but for their key, the AI's soft
            const size_t i = size_t(y) * size_t(width) + size_t(x);
            const uint32_t c = argb[i], a = c >> 24;
            const int r = int((c >> 16) & 0xFF), g = int((c >> 8) & 0xFF), b = int(c & 0xFF);
            if (key[i] || (std::min(r, b) - g > 20 && fringe(x, y))) continue;
            uint32_t p = a << 24;
            for (int sh = 0; sh <= 16; sh += 8) p |= ((((c >> sh) & 0xFF) * a + 127) / 255) << sh;
            first.px[i] = p;
        }
    m.levels.push_back(std::move(first));
    while (m.levels.back().w > 1 || m.levels.back().h > 1) {  // halved down to a pixel: each the average of four
        const MapPicture::Level& up = m.levels.back();
        MapPicture::Level next{std::max(1, up.w / 2), std::max(1, up.h / 2), {}};
        next.px.resize(size_t(next.w) * size_t(next.h));
        for (int y = 0; y < next.h; ++y) {
            const uint32_t* a = up.px.data() + size_t(std::min(2 * y, up.h - 1)) * size_t(up.w);
            const uint32_t* b = up.px.data() + size_t(std::min(2 * y + 1, up.h - 1)) * size_t(up.w);
            for (int x = 0; x < next.w; ++x) {
                const int x0 = std::min(2 * x, up.w - 1), x1 = std::min(2 * x + 1, up.w - 1);
                uint32_t out = 0;
                for (int sh = 0; sh <= 24; sh += 8) {
                    const uint32_t sum = ((a[x0] >> sh) & 0xFF) + ((a[x1] >> sh) & 0xFF) + ((b[x0] >> sh) & 0xFF) +
                                         ((b[x1] >> sh) & 0xFF);
                    out |= ((sum + 2) / 4) << sh;
                }
                next.px[size_t(y) * size_t(next.w) + size_t(x)] = out;
            }
        }
        m.levels.push_back(std::move(next));
    }
    return m;
}

bool blank(const MapPicture& m) {  // 3.0.24-beta.145
    if (m.levels.empty()) return true;
    const MapPicture::Level& l = m.levels.front();
    const size_t seen = size_t(std::count_if(l.px.begin(), l.px.end(), [](uint32_t c) { return (c >> 24) != 0; }));
    return seen * 1000 < l.px.size();
}

namespace {

float markRadius(Glyph g, float s) {
    switch (g) {
        case Glyph::Warp: return 5.5f * s;
        case Glyph::Kafra: return 6 * s;
        case Glyph::Member: return 7 * s;
        case Glyph::Spot: return 5 * s;   // 3.0.11-beta.201
        case Glyph::Guild: return 4.2f * s;
        case Glyph::Dot: break;
    }
    return 2.8f * s;
}

}  // namespace

float radiusOf(const Mark& m, float s) {
    return markRadius(m.glyph == Glyph::Kafra && m.picture ? Glyph::Member : m.glyph, s);
}

std::vector<bool> thinned(const std::vector<Mark>& marks, const View& v, const MapSize& map, float s, float k) {
    std::vector<bool> shown(marks.size(), true);
    struct Kept {
        float x, y, r;
        bool ring;
    };
    std::vector<Kept> kept;
    // the top kinds first (drawOrder's ranks backwards), the exits before the warps inside, then the list's order
    const auto rank = [](Glyph g) {
        return g == Glyph::Dot ? 0 : g == Glyph::Warp ? 1 : g == Glyph::Kafra ? 2 : g == Glyph::Guild ? 3
                                                                          : g == Glyph::Member ? 4 : 5;
    };
    std::vector<size_t> order(marks.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        if (rank(marks[a].glyph) != rank(marks[b].glyph)) return rank(marks[a].glyph) > rank(marks[b].glyph);
        return marks[a].exit && !marks[b].exit;
    });
    for (auto it = order.begin(); it != order.end(); ++it) {
        const Mark& m = marks[*it];
        float x = 0, y = 0;
        cellToPanel(v, map, m.cell, x, y);
        const float r = radiusOf(m, s) * k;
        bool covered = false;
        if (m.glyph == Glyph::Dot || m.glyph == Glyph::Warp)
            for (const Kept& o : kept) {
                if (m.glyph == Glyph::Warp && !o.ring) continue;  // a ring only under another ring
                // 3.0.28-beta.16: no root, and no further once covered - each mark by each of a town's, every picture:
                // hypotf alone was 3-4 % of the game's thread in Prontera and Payon
                const float dx = x - o.x, dy = y - o.y, close = (r + o.r) * 0.9f;
                if (close > 0.0f && dx * dx + dy * dy < close * close) {
                    covered = true;
                    break;
                }
            }
        if (covered) {
            shown[*it] = false;
            continue;
        }
        kept.push_back(Kept{x, y, r, m.glyph == Glyph::Warp});
    }
    return shown;
}

namespace {

// 3.0.11-beta.119: a layer's sign - as its marks look on the map - at (x, y), `r` across; a layer off dimmed and struck
void layerSign(panel::Picture& out, Layer l, float x, float y, float r, float s, bool on,
               const panel::Picture* kafraFace = nullptr) {
    const float k = on ? 1.0f : 0.35f;
    if (l == Layer::Kafra && kafraFace && kafraFace->width > 0) {  // 3.0.11-beta.201: as its marks - the face
        panel::circle(out, x, y, r + 1.0f, kDark, 1.0f);
        faceIn(out, *kafraFace, x, y, r - 0.8f * s);
        ring(out, x, y, r - 0.4f * s, 1.3f * s, kKafra, 1.0f);
        if (!on) {
            panel::circle(out, x, y, r + 1.0f, kDark, 0.6f);
            segment(out, panel::Box{0, 0, float(out.width), float(out.height)}, x - r, y + r, x + r, y - r, 1.8f * s,
                    kMuted, 0.9f);
        }
        return;
    }
    switch (l) {
        case Layer::Warps:
            panel::circle(out, x, y, r, kPortal, 0.95f * k);
            ring(out, x, y, r - 0.8f * s, 1.5f * s, kPortalRing, k);
            panel::circle(out, x, y, r * 0.3f, kWhite, k);
            break;
        case Layer::Npcs:
            panel::circle(out, x, y, r * 0.62f, 0x37B24D, k);
            break;
        case Layer::Kafra:
            panel::roundRect(out, panel::Box{x - r, y - r, 2 * r, 2 * r}, 3 * s, kKafra, k);
            break;
        case Layer::Party:  // 3.0.11-beta.219: the party's ring and a guild mate's triangle - both on this layer
            panel::circle(out, x - r * 0.28f, y, r * 0.78f, kDark, k);
            ring(out, x - r * 0.28f, y, r * 0.78f - 0.6f * s, 1.4f * s, kMemberRing, k);
            if (on) guildSign(out, x + r * 0.45f, y + r * 0.25f, r * 0.42f, s);
            break;
    }
    if (!on) segment(out, panel::Box{0, 0, float(out.width), float(out.height)}, x - r, y + r, x + r, y - r, 1.8f * s,
                     kMuted, 0.9f);
}

// 3.0.11-beta.120: the scheme's sign - a little floor plan: three light squares in an L over a dark one
void schemeSign(panel::Picture& out, float x, float y, float r, bool on) {
    const float k = on ? 1.0f : 0.7f, q = r * 0.62f, g = r * 0.16f;
    panel::roundRect(out, panel::Box{x - r, y - r, 2 * r, 2 * r}, r * 0.25f, kSchemeWall & 0xFFFFFF, k);
    panel::roundRect(out, panel::Box{x - q - g, y - q - g, q, q}, 1.0f, kSchemeReached & 0xFFFFFF, k);
    panel::roundRect(out, panel::Box{x + g, y - q - g, q, q}, 1.0f, kSchemeReached & 0xFFFFFF, k);
    panel::roundRect(out, panel::Box{x - q - g, y + g, q, q}, 1.0f, kSchemeFloor & 0xFFFFFF, k);
}

uint32_t orText(uint32_t rgb) { return rgb ? rgb : kText; }

}  // namespace

bool cellOf(float worldX, float worldZ, int width, int height, int cellSize, Cell& out) {
    if (width <= 0 || height <= 0 || cellSize <= 0 || !std::isfinite(worldX) || !std::isfinite(worldZ)) return false;
    const float x = worldX / float(cellSize) + float(width / 2);
    const float y = worldZ / float(cellSize) + float(height / 2);
    if (!(x >= 0) || !(y >= 0) || x >= float(width) || y >= float(height)) return false;
    out.x = int(x);  // toward zero, as __ftol (positive here)
    out.y = int(y);
    return true;
}

View view(const MapSize& map, const Cell& player, int cells, int size) {
    View v;
    if (cells <= 0 || size <= 0) return v;
    v.cellPx = float(size) / float(cells);
    const float half = float(cells) / 2;
    v.left = std::clamp(float(player.x) + 0.5f - half, 0.0f, std::max(0.0f, float(map.w - cells)));
    v.top = std::clamp(float(player.y) + 0.5f + half, std::min(float(map.h), float(cells)), float(map.h));
    if (cells >= std::max(map.w, map.h)) {  // 3.0.11-beta.31: the whole map - in the square's middle
        v.left = (float(map.w) - float(cells)) / 2;
        v.top = float(map.h) + (float(cells) - float(map.h)) / 2;
    }
    return v;
}

void cellToPanel(const View& v, const MapSize&, const Cell& c, float& px, float& py) {
    px = (float(c.x) + 0.5f - v.left) * v.cellPx;
    py = (v.top - (float(c.y) + 0.5f)) * v.cellPx;
}

bool facingOf(float degrees, float& east, float& north) {
    if (!std::isfinite(degrees) || std::fabs(degrees) > 3600) return false;
    const float r = degrees * 3.14159265f / 180.0f;
    east = std::sin(r);
    north = -std::cos(r);
    return true;
}

namespace {

bool cellUnder(const View& v, const MapSize& map, float px, float py, Cell& out) {
    if (v.cellPx <= 0 || map.w <= 0 || map.h <= 0) return false;
    const int x = int(std::floor(v.left + px / v.cellPx)), y = int(std::floor(v.top - py / v.cellPx));
    if (x < 0 || y < 0 || x >= map.w || y >= map.h) return false;
    out = Cell{x, y};
    return true;
}

}  // namespace

float markScale(int cells, const MapSize& map, float partScale) {
    const int whole = std::max(1, std::max(map.w, map.h));
    const float t = cells >= whole ? 1.0f  // the whole map: as big as they get
                                   : std::clamp((std::log(float(std::max(cells, 1))) - std::log(40.0f)) /
                                                    (std::log(300.0f) - std::log(40.0f)),
                                                0.0f, 1.0f);
    const float plain = 0.85f + 0.45f * t;
    const float grow = std::clamp(1.0f / std::max(partScale, 0.01f), 1.0f, 2.0f);  // .262: a small window's more
    return std::max(0.5f, 1.0f + (plain - 1.0f) * grow);
}

int cellsAt(int step, const MapSize& map) {
    step = std::clamp(step, 0, kZoomSteps - 1);
    const int whole = std::max(1, std::max(map.w, map.h));
    if (step == kZoomSteps - 1) return whole;
    return std::min(kZoomCells[step], whole);  // 3.0.11-beta.187: never farther out than the whole map
}

int zoomStep(int from, int by, const MapSize& map) {
    const int last = kZoomSteps - 1, whole = std::max(1, std::max(map.w, map.h));
    const auto own = [&](int step) { return step == last || kZoomCells[step] < whole; };  // not the whole map again
    int at = std::clamp(from, 0, last);
    if (!own(at)) at = last;
    for (int step = at + (by < 0 ? -1 : 1); by != 0 && step >= 0 && step <= last; step += by < 0 ? -1 : 1)
        if (own(step)) return step;
    return at;
}

std::vector<uint32_t> schemePixels(const walkgrid::Grid& g, const std::vector<uint8_t>* reach, int px, int& width,
                                   int& height) {
    px = std::max(1, px);
    width = g.w * px;
    height = g.h * px;
    std::vector<uint32_t> out(size_t(width) * size_t(height), kSchemeWall);
    // 3.0.29-beta.46: the files mark their last row and column as floor on nearly every map, walls beside them - a
    // light line along the scheme's top and right edges: floor there only where the cell inside is
    const auto floor = [&](int x, int y) {
        if (g.at(x, y) == walkgrid::kWall) return false;
        const int in = x == g.w - 1 ? x - 1 : x, up = y == g.h - 1 ? y - 1 : y;
        return in < 0 || up < 0 || g.at(in, up) != walkgrid::kWall;
    };
    const bool lit = reach && reach->size() == size_t(g.w) * size_t(g.h);
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            if (!floor(x, y)) continue;
            const uint32_t base = lit && (*reach)[size_t(y) * size_t(g.w) + size_t(x)] ? kSchemeReached : kSchemeFloor;
            const bool west = !floor(x - 1, y), east = !floor(x + 1, y);
            const bool north = !floor(x, y + 1), south = !floor(x, y - 1);
            const int top = (g.h - 1 - y) * px, left = x * px;  // north first
            for (int r = 0; r < px; ++r) {
                uint32_t* row = out.data() + size_t(top + r) * size_t(width) + size_t(left);
                for (int c = 0; c < px; ++c) {
                    const bool rim = (west && c == 0) || (east && c == px - 1) || (north && r == 0) ||
                                     (south && r == px - 1);
                    row[c] = rim && px > 1 ? kSchemeEdge : base;
                }
            }
        }
    return out;
}

Layout layout(int targetW, int targetH, float scale, bool route, int listLines, bool net, bool found, float grow,
              bool netRate, bool clock, bool routeOneLine) {
    Layout L;
    const float s = std::max(0.5f, scale);
    L.s = s;
    L.grow = std::clamp(grow, 1.0f, 3.0f);
    const float sb = s * L.grow;  // the buttons' scale
    const float side = std::round(kSide * s), gap = std::round(kGap * s), b = std::round(kButton * sb);
    L.w = int(side);
    L.map = panel::Box{0, 0, side, side};
    const float inset = std::round(6 * sb), bx = inset;  // the buttons: a column in the square's bottom left corner
    L.expand = panel::Box{bx, side - inset - b, b, b};
    L.zoomOut = panel::Box{bx, L.expand.y - std::round(kButtonGap * sb) - b, b, b};
    L.zoomIn = panel::Box{bx, L.zoomOut.y - std::round(kButtonGap * sb) - b, b, b};
    for (int i = 0; i < kLayers; ++i)  // 3.0.11-beta.119: the layers' row in the top left corner
        L.layers[i] = panel::Box{bx + float(i) * (b + std::round(kButtonGap * sb)), inset, b, b};
    L.style = panel::Box{bx + float(kLayers) * (b + std::round(kButtonGap * sb)) + std::round(4 * sb), inset, b, b};
    float y = side + gap;
    const float bar = std::round(kBarH * s);
    L.caption = panel::Box{0, y, side, bar};
    L.fold = panel::Box{side - std::round(26 * s), y + std::round(4 * s), std::round(22 * s), bar - std::round(8 * s)};
    y += bar;
    if (net) {  // 3.0.11-beta.127: the round trip's plate, its own under the bar
        y += std::round(4 * s);
        // 3.0.22-beta.1: with the exchange on its line as wide as the map
        const float w = netRate ? side : std::round((kNetPad + kNetText + 6 + kNetGraphW + kNetPad) * s);
        L.net = panel::Box{0, y, w, std::round(kNetH * s)};
        y += L.net.h;
    }
    if (clock) {  // 3.0.27-beta.11 (idea 14): the clock's plate, at the left under the round trip's
        y += std::round(4 * s);
        L.clock = panel::Box{0, y, std::round(kClockW * s), std::round(kNetH * s)};
        y += L.clock.h;
    }
    if (found) {  // 3.0.11-beta.213: a search's plate, as wide as the map
        y += std::round(4 * s);
        const float h = std::round(kNetH * s);
        L.found = panel::Box{0, y, side, h};
        L.foundClear = panel::Box{side - std::round(26 * s), y + std::round(2 * s), std::round(22 * s),
                                  h - std::round(4 * s)};
        y += h;
    }
    if (route) {
        y += gap;
        L.route = panel::Box{0, y, side, std::round((routeOneLine ? kRouteOneH : kRouteH) * s)};
        L.stop = panel::Box{side - std::round(24 * s), y + std::round(4 * s), std::round(20 * s), std::round(18 * s)};
        y += L.route.h;
    }
    if (listLines > 0) {
        y += gap;
        L.lineH = std::round(kLineH * s);
        L.list = panel::Box{0, y, side, L.lineH * float(listLines) + 2 * std::round(kListPad * s)};
        y += L.list.h;
    }
    L.h = int(std::ceil(y));
    const int m = int(std::lround(kMargin * s));
    L.x = std::max(0, targetW - m - L.w);
    L.y = std::min(m, std::max(0, targetH - L.h));
    return L;
}

std::string clockWords(int minuteOfDay, const std::string& label) {
    const int m = ((minuteOfDay % 1440) + 1440) % 1440;
    char hhmm[8];
    std::snprintf(hhmm, sizeof hhmm, "%02d:%02d", m / 60, m % 60);
    return label.empty() ? std::string(hhmm) : label + " " + hhmm;
}

panel::Box netGraphBox(const Layout& L) {
    if (L.net.w <= 0) return panel::Box{};
    const float s = L.s, w = std::round(kNetGraphW * s), h = std::round(kNetGraphH * s);
    return panel::Box{L.net.x + L.net.w - std::round(kNetPad * s) - w, L.net.y + std::round((L.net.h - h) / 2), w, h};
}

int layerAt(const Layout& L, float x, float y) {
    for (int i = 0; i < kLayers; ++i)
        if (L.layers[i].w > 0 && L.layers[i].contains(x, y)) return i;
    return -1;
}

Part partAt(const Layout& L, float x, float y) {
    if (L.clock.w > 0 && L.clock.contains(x, y)) return Part::Clock;  // 3.0.27-beta.11 (idea 14)
    if (L.foundClear.w > 0 && L.foundClear.contains(x, y)) return Part::FoundClear;  // 3.0.11-beta.213
    if (L.found.w > 0 && L.found.contains(x, y)) return Part::Found;
    if (layerAt(L, x, y) >= 0) return Part::Layer;  // 3.0.11-beta.119: over the map's square
    if (L.style.w > 0 && L.style.contains(x, y)) return Part::Style;  // 3.0.11-beta.120
    for (const auto& [box, part] : {std::pair{L.zoomIn, Part::ZoomIn}, std::pair{L.zoomOut, Part::ZoomOut},
                                    std::pair{L.expand, Part::Expand}, std::pair{L.fold, Part::Fold},
                                    std::pair{L.stop, Part::Stop}, std::pair{L.map, Part::Map},
                                    std::pair{L.caption, Part::Caption}, std::pair{L.route, Part::Route},
                                    std::pair{L.list, Part::List}})
        if (box.w > 0 && box.contains(x, y)) return part;
    return Part::None;
}

int lineAt(const Layout& L, float y) {
    if (L.list.w <= 0 || L.lineH <= 0) return -1;
    const float top = L.list.y + std::round(kListPad * L.s);
    if (y < top) return -1;
    const int i = int((y - top) / L.lineH);
    return float(i) * L.lineH + top < L.list.y + L.list.h ? i : -1;
}

std::vector<Words> frameWords(const Layout& L, const Scene& sc, const Texts& t) {
    std::vector<Words> out;
    const float s = L.s;
    const panel::Box& kafra = L.layers[int(Layer::Kafra)];  // 3.0.11-beta.119: the Kafras' button's «K»
    if (kafra.w > 0 && !sc.kafraFace)  // 3.0.11-beta.201: not over the face
        out.push_back(Words{kafra, "K", sc.layers.on[int(Layer::Kafra)] ? kWhite : kMuted, 8 * s, true,
                            Align::Center});
    const panel::Box& c = L.caption;
    const bool hovered = sc.hoverMark >= 0 && size_t(sc.hoverMark) < sc.marks.size();
    const bool layer = sc.hover == Part::Layer && sc.hoverLayer >= 0 && sc.hoverLayer < kLayers;
    if (sc.hover == Part::Style && !t.style.empty()) {  // 3.0.11-beta.120: the picture's switch names itself
        out.push_back(Words{panel::Box{c.x + 10 * s, c.y, L.fold.x - 4 * s - c.x - 10 * s, c.h}, t.style,
                            sc.scheme ? kAccent2 : kMuted, 12.5f * s, true, Align::Left});
    } else if (layer) {  // 3.0.11-beta.119: a layer's button pointed at names its layer on the bar
        out.push_back(Words{panel::Box{c.x + 10 * s, c.y, L.fold.x - 4 * s - c.x - 10 * s, c.h},
                            t.layers[sc.hoverLayer], sc.layers.on[sc.hoverLayer] ? kAccent2 : kMuted, 12.5f * s, true,
                            Align::Left});
    } else if (hovered) {  // the mark under the pointer names itself on the bar
        out.push_back(Words{panel::Box{c.x + 10 * s, c.y, L.fold.x - 4 * s - c.x - 10 * s, c.h},
                            sc.marks[size_t(sc.hoverMark)].label, kAccent2, 12.5f * s, true, Align::Left});
    } else {
        const float cellW = std::round(62 * s);
        out.push_back(Words{panel::Box{c.x + 10 * s, c.y, L.fold.x - 6 * s - cellW - c.x - 10 * s, c.h}, t.name,
                            kText, 13 * s, true, Align::Left});
        out.push_back(Words{panel::Box{L.fold.x - 4 * s - cellW, c.y, cellW, c.h}, t.cell, kMuted, 12 * s, false,
                            Align::Right});
    }
    out.push_back(Words{L.fold, t.folded ? "+" : "\xE2\x88\x92", sc.hover == Part::Fold ? kText : kMuted, 12 * s, false,
                        Align::Center});
    if (L.found.w > 0 && !t.found.empty()) {  // 3.0.11-beta.213: a search's words and its ✕
        out.push_back(Words{panel::Box{L.found.x + std::round(kNetPad * s), L.found.y,
                                       L.foundClear.x - L.found.x - std::round(kNetPad * s), L.found.h},
                            "\xE2\x80\xA2 " + t.found, kFoundRgb, 11.5f * s, true, Align::Left});  // ◆
        out.push_back(Words{L.foundClear, "\xC3\x97", kText, 11 * s, false, Align::Center});  // ✕
    }
    if (L.clock.w > 0 && !t.clock.empty())  // 3.0.27-beta.11 (idea 14): the clock in the middle of its plate
        out.push_back(Words{L.clock, t.clock, kText, 11.5f * s, true, Align::Center});
    if (L.net.w > 0 && !t.net.empty())  // 3.0.11-beta.127: the round trip on its plate (.122: on the bar)
        out.push_back(Words{panel::Box{L.net.x + std::round(kNetPad * s), L.net.y, std::round(kNetText * s),
                                       std::round(kNetH * s)},
                            "\xE2\x80\xA2 " + t.net, t.netRgb ? t.netRgb : kMuted, 11.5f * s, true, Align::Left});
    if (L.net.w > 0 && !t.net.empty() && !t.netIn.empty()) {  // 3.0.22-beta.1: the exchange on the same line
        const float px = 10.5f * s, gap = std::round(5 * s);
        float x = L.net.x + std::round(kNetPad * s) + panel::wordsWidth("\xE2\x80\xA2 " + t.net, 11.5f * s, true) +
                  std::round(9 * s);
        const auto put = [&](const std::string& text, uint32_t rgb, bool bold) {
            const float width = panel::wordsWidth(text, px, bold);
            out.push_back(Words{panel::Box{x, L.net.y + panel::baselineDrop(11.5f * s, px), width, L.net.h}, text,
                                rgb, px, bold, Align::Left});  // on the round trip's line
            x += width + gap;
        };
        put("\xE2\x86\x93" + t.netIn, kNetInRgb, true);    // ↓ received
        put("\xE2\x86\x91" + t.netOut, kNetOutRgb, true);  // ↑ sent
        if (!t.netUnit.empty()) put(t.netUnit, kMuted, false);
    }
    if (L.route.w > 0 && !t.route.empty()) {
        const panel::Box& r = L.route;
        const float rightW = std::round(48 * s);
        const Line& a = t.route[0];
        out.push_back(Words{panel::Box{r.x + 10 * s, r.y + 5 * s, L.stop.x - rightW - r.x - 14 * s, 18 * s}, a.left,
                            a.leftRgb ? a.leftRgb : kAccent2, 13 * s, true, Align::Left});
        if (!a.right.empty())
            out.push_back(Words{panel::Box{L.stop.x - rightW - 2 * s, r.y + 5 * s, rightW, 18 * s}, a.right, kMuted,
                                11.5f * s, false, Align::Right});
        if (t.route.size() > 1)
            out.push_back(Words{panel::Box{r.x + 10 * s, r.y + 24 * s, r.w - 20 * s, 16 * s}, t.route[1].left, kMuted,
                                12 * s, false, Align::Left});
        out.push_back(Words{L.stop, "\xC3\x97", sc.hover == Part::Stop ? kText : kMuted, 11 * s, false, Align::Center});
    }
    if (L.list.w > 0) {
        const float top = L.list.y + std::round(kListPad * s), split = (L.list.w - 20 * s) * 0.66f;
        for (size_t i = 0; i < t.list.size(); ++i) {
            const Line& l = t.list[i];
            const float y = top + float(i) * L.lineH;
            out.push_back(Words{panel::Box{L.list.x + 10 * s, y, l.right.empty() ? L.list.w - 20 * s : split, L.lineH},
                                l.left, orText(l.leftRgb), 12 * s, l.bold, Align::Left});
            if (!l.right.empty())
                out.push_back(Words{panel::Box{L.list.x + 10 * s + split, y, L.list.w - 20 * s - split, L.lineH},
                                    l.right, l.rightRgb ? l.rightRgb : kMuted, 12 * s, false, Align::Right});
        }
    }
    return out;
}

int markAt(const Layout& L, const Scene& sc, float x, float y) {
    if (!L.map.contains(x, y)) return -1;
    const View v = view(sc.map, sc.player, sc.cells, int(L.map.w));
    int best = -1;
    float bestD = 0;
    // 3.0.24-beta.55: only the marks the square shows (thinned)
    const std::vector<bool> shown = thinned(sc.marks, v, sc.map, L.s, markScale(sc.cells, sc.map, L.s) * L.grow);
    for (size_t i = 0; i < sc.marks.size(); ++i) {
        if (!shown[i]) continue;
        float px = 0, py = 0;
        cellToPanel(v, sc.map, sc.marks[i].cell, px, py);
        const float reach =  // a hand more
            radiusOf(sc.marks[i], L.s) * markScale(sc.cells, sc.map, L.s) * L.grow + 4 * L.s;
        const float d = (px - x) * (px - x) + (py - y) * (py - y);
        if (d <= reach * reach && (best < 0 || d < bestD)) {
            best = int(i);
            bestD = d;
        }
    }
    return best;
}

namespace {

constexpr float kBigMargin = 48, kBigHeader = 46, kBigPad = 14;

}  // namespace

View bigView(const Big& b, const Scene& sc) {
    View v;
    if (sc.map.w <= 0 || sc.map.h <= 0) return v;
    v.cellPx = b.map.w / float(sc.map.w);
    v.left = 0;
    v.top = float(sc.map.h);
    return v;
}

namespace {

// The marks' words over a map lying in `map` as `v` shows it: 3.0.18-beta.240 (the owner 13.11: «подписи только у
// выходов») the exits' always (a Kafra its «K»), the rest's under the pointer
std::vector<Label> labelsOver(const View& v, const panel::Box& map, const Scene& sc, float s) {
    std::vector<Label> out;
    if (v.cellPx <= 0) return out;
    const auto wide = [&](const std::string& t) {  // 3.0.29-beta.46: as the window draws them; not told - about so
        const float known = sc.wide ? sc.wide(t, kLabelPx * s, true) : -1.0f;
        if (known >= 0) return std::ceil(known);
        float w = 0;
        for (const char c : t)
            if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) w += 7.6f * s;
        return w;
    };
    const auto add = [&](size_t i, bool force) {
        const Mark& m = sc.marks[i];
        if (m.label.empty()) return;
        float x = 0, y = 0;
        cellToPanel(v, sc.map, m.cell, x, y);
        if (x < 0 || y < 0 || x > map.w || y > map.h) return;
        x += map.x, y += map.y;
        const float r = radiusOf(m, s) * 1.5f, w = wide(m.label) + 14 * s, h = 22 * s;
        panel::Box box{x + r + 4 * s, y - h / 2, w, h};
        if (box.x + box.w > map.x + map.w) box.x = x - r - 4 * s - w;  // past the right edge: on the left
        box.x = std::clamp(box.x, map.x, std::max(map.x, map.x + map.w - box.w));
        box.y = std::clamp(box.y, map.y, std::max(map.y, map.y + map.h - box.h));
        for (const Label& o : out)
            if (!force && box.x < o.box.x + o.box.w && o.box.x < box.x + box.w && box.y < o.box.y + o.box.h &&
                o.box.y < box.y + box.h)
                return;
        out.push_back(Label{box, m.label, m.glyph == Glyph::Warp ? 0xC7CEFF : m.glyph == Glyph::Kafra ? 0xFFC2E0
                                                                                                       : kText});
    };
    for (size_t i = 0; i < sc.marks.size(); ++i)
        if (sc.marks[i].glyph == Glyph::Warp && sc.marks[i].exit) add(i, false);
    if (sc.hoverMark >= 0 && size_t(sc.hoverMark) < sc.marks.size()) add(size_t(sc.hoverMark), true);
    return out;
}

}  // namespace

std::vector<Label> bigLabels(const Big& b, const Scene& sc) { return labelsOver(bigView(b, sc), b.map, sc, b.s); }

bool cellAt(const Layout& L, const Scene& sc, float x, float y, Cell& out) {
    if (!L.map.contains(x, y)) return false;
    return cellUnder(view(sc.map, sc.player, sc.cells, int(L.map.w)), sc.map, x - L.map.x, y - L.map.y, out);
}

bool bigCellAt(const Big& b, const Scene& sc, float x, float y, Cell& out) {
    if (!b.map.contains(x, y)) return false;
    return cellUnder(bigView(b, sc), sc.map, x - b.map.x, y - b.map.y, out);
}

Big bigLayout(int targetW, int targetH, float scale, const MapSize& map, const float* chipWidths, float styleWidth) {
    Big b;
    const float s = std::max(0.5f, scale);
    b.s = s;
    const float margin = kBigMargin * s, header = std::round(kBigHeader * s), pad = std::round(kBigPad * s);
    const float roomW = float(targetW) - 2 * margin - 2 * pad;
    // 3.0.11-beta.119: the layers' chips in a row under the map, .120: «Схема» after them, a gap more. 3.0.29-beta.47:
    // the card as wide as the row where the map is narrower (Prontera: «Схема» stood outside of it), a row wider than
    // the screen goes on under itself
    constexpr int kChips = kLayers + 1;
    const float gap = std::round(8 * s), chipH = std::round(28 * s);
    float wide[kChips] = {}, at[kChips] = {}, rowW[kChips] = {}, widest = 0;
    int row[kChips] = {}, rows = 1;
    for (int i = 0; chipWidths && i < kChips; ++i) {
        wide[i] = i < kLayers ? chipWidths[i] : styleWidth;
        if (wide[i] <= 0) continue;
        float lead = rowW[rows - 1] > 0 ? (i < kLayers ? gap : 2 * gap) : 0;
        if (lead > 0 && rowW[rows - 1] + lead + wide[i] > roomW) ++rows, lead = 0;
        row[i] = rows - 1;
        at[i] = rowW[rows - 1] + lead;
        rowW[rows - 1] = at[i] + wide[i];
        widest = std::max(widest, rowW[rows - 1]);
    }
    const float footer = chipWidths ? std::round(kBigFooter * s) + float(rows - 1) * (chipH + gap) : 0;
    const float roomH = float(targetH) - 2 * margin - header - pad - footer;
    const float cell = std::max(0.1f, std::min(roomW / float(std::max(1, map.w)), roomH / float(std::max(1, map.h))));
    const float mapW = std::round(float(std::max(1, map.w)) * cell);
    const float mapH = std::round(float(std::max(1, map.h)) * cell);
    b.w = int(std::max(mapW, std::min(widest, roomW)) + 2 * pad);
    b.h = int(header + mapH + (chipWidths ? footer : pad));
    b.x = std::max(0, (targetW - b.w) / 2);
    b.y = std::max(0, (targetH - b.h) / 2);
    b.header = panel::Box{0, 0, float(b.w), header};
    b.close = panel::Box{float(b.w) - std::round(10 * s) - std::round(32 * s), (header - std::round(32 * s)) / 2,
                         std::round(32 * s), std::round(32 * s)};
    b.map = panel::Box{std::round((float(b.w) - mapW) / 2), header, mapW, mapH};
    const float rowsH = float(rows) * chipH + float(rows - 1) * gap;
    for (int i = 0; i < kChips; ++i) {  // each row in the middle under the map
        if (wide[i] <= 0) continue;
        panel::Box& chip = i < kLayers ? b.chips[i] : b.styleChip;
        chip = panel::Box{std::max(pad, (float(b.w) - rowW[row[i]]) / 2) + at[i],
                          header + mapH + (footer - rowsH) / 2 + float(row[i]) * (chipH + gap), wide[i], chipH};
    }
    return b;
}

int bigLayerAt(const Big& b, float x, float y) {
    for (int i = 0; i < kLayers; ++i)
        if (b.chips[i].w > 0 && b.chips[i].contains(x, y)) return i;
    return -1;
}

BigPart bigPartAt(const Big& b, float x, float y) {
    if (b.close.contains(x, y)) return BigPart::Close;
    if (bigLayerAt(b, x, y) >= 0) return BigPart::Layer;  // 3.0.11-beta.119
    if (b.styleChip.w > 0 && b.styleChip.contains(x, y)) return BigPart::Style;  // 3.0.11-beta.120
    if (b.map.contains(x, y)) return BigPart::Map;
    if (x >= 0 && y >= 0 && x < float(b.w) && y < float(b.h)) return BigPart::Header;
    return BigPart::None;
}

std::vector<Words> bigWords(const Big& b, const Scene& sc, const std::string& title, const std::string& cell,
                            const std::string* layerNames, const std::string& styleName) {
    std::vector<Words> out;
    const float s = b.s;
    const float cellW = std::round(110 * s);
    out.push_back(Words{panel::Box{16 * s, 0, b.close.x - 16 * s - cellW - 24 * s, b.header.h}, title, kText, 16 * s,
                        true, Align::Left});
    out.push_back(Words{panel::Box{b.close.x - 12 * s - cellW, 0, cellW, b.header.h}, cell, kMuted, 13 * s, false,
                        Align::Right});
    out.push_back(
        Words{b.close, "\xC3\x97", sc.bigHover == BigPart::Close ? kText : kMuted, 16 * s, false, Align::Center});
    const View v = bigView(b, sc);
    for (const Mark& m : sc.marks) {  // the Kafras' «K» (3.0.11-beta.196: not over a face); .240: «$», «!»
        const bool kafra = m.glyph == Glyph::Kafra && !m.picture;
        if (!kafra && (m.letter.empty() || m.glyph != Glyph::Dot)) continue;
        float x = 0, y = 0;
        cellToPanel(v, sc.map, m.cell, x, y);
        const float r = markRadius(m.glyph, s) * 1.5f * (kafra ? 1.0f : 1.7f);
        out.push_back(Words{panel::Box{b.map.x + x - r, b.map.y + y - r, 2 * r, 2 * r}, kafra ? "K" : m.letter, kWhite,
                            (kafra ? 12 : 11) * s, true, Align::Center});
    }
    for (const Label& l : bigLabels(b, sc))
        out.push_back(Words{l.box, l.text, l.rgb, kLabelPx * s, true, Align::Center});
    for (int i = 0; layerNames && i < kLayers; ++i) {  // 3.0.11-beta.119: the layers' chips
        const panel::Box& c = b.chips[i];
        if (c.w <= 0) continue;
        const bool on = sc.layers.on[i];
        out.push_back(Words{panel::Box{c.x + c.h, c.y, c.w - c.h - 8 * s, c.h}, layerNames[i], on ? kText : kMuted,
                            12 * s, true, Align::Left});
        if (i == int(Layer::Kafra) && !sc.kafraFace)  // 3.0.11-beta.201: not over the face
            out.push_back(Words{panel::Box{c.x + c.h / 2 - 6 * s, c.y + c.h / 2 - 6 * s, 12 * s, 12 * s}, "K",
                                on ? kWhite : kMuted, 9 * s, true, Align::Center});
    }
    if (b.styleChip.w > 0 && !styleName.empty()) {  // 3.0.11-beta.120
        const panel::Box& c = b.styleChip;
        out.push_back(Words{panel::Box{c.x + c.h, c.y, c.w - c.h - 8 * s, c.h}, styleName, sc.scheme ? kText : kMuted,
                            12 * s, true, Align::Left});
    }
    return out;
}

int bigMarkAt(const Big& b, const Scene& sc, float x, float y) {
    if (!b.map.contains(x, y)) return -1;
    const View v = bigView(b, sc);
    int best = -1;
    float bestD = 0;
    for (size_t i = 0; i < sc.marks.size(); ++i) {
        float px = 0, py = 0;
        cellToPanel(v, sc.map, sc.marks[i].cell, px, py);
        px += b.map.x;
        py += b.map.y;
        const float reach = radiusOf(sc.marks[i], b.s) * 1.5f + 5 * b.s;
        const float d = (px - x) * (px - x) + (py - y) * (py - y);
        if (d <= reach * reach && (best < 0 || d < bestD)) {
            best = int(i);
            bestD = d;
        }
    }
    return best;
}

Look next(Look l) {
    switch (l) {
        case Look::Opaque: return Look::Faded;
        case Look::Faded: return Look::Hidden;
        case Look::Hidden: break;
    }
    return Look::Opaque;
}

float opacity(Look l) {
    switch (l) {
        case Look::Opaque: return 1.0f;
        case Look::Faded: return float(0xAA) / float(0xFF);  // the game's see-through minimap: 0xAAFFFFFF
        case Look::Hidden: break;
    }
    return 0.0f;
}

std::vector<NetBar> netBars(const Layout& L, const Scene& sc) {
    std::vector<NetBar> out;
    const panel::Box g = netGraphBox(L);
    if (g.w <= 0 || !sc.netGraph || sc.netGraph->empty()) return out;
    const float s = L.s;
    const std::vector<int>& v = *sc.netGraph;
    int top = 150;  // ms at the graph's top: 150 or the highest
    for (int ms : v) top = std::max(top, ms);
    const float bar = g.w / kNetGraphW;
    const size_t n = std::min(v.size(), size_t(kNetGraphW));
    for (size_t i = 0; i < n; ++i) {
        const int ms = v[v.size() - n + i];
        const float x = g.x + g.w - float(n - i) * bar;
        const float h = ms < 0 ? g.h : std::max(std::max(1.0f, std::round(s)), g.h * float(ms) / float(top));
        const uint32_t rgb = ms < 0 ? kNetStall : ms < 120 ? kNetGood : ms < 250 ? kNetFair : kNetBad;
        out.push_back(NetBar{panel::Box{x, g.y + g.h - h, bar, h}, rgb});
    }
    return out;
}

void paintLayerSign(panel::Picture& out, Layer l, bool on, const panel::Picture* kafraFace, float s) {
    layerSign(out, l, float(out.width) / 2, float(out.height) / 2, 5.5f * s, s, on, kafraFace);
}

void paintSchemeSign(panel::Picture& out) {
    schemeSign(out, float(out.width) / 2, float(out.height) / 2, 5.5f * float(out.width) / 22, true);
}

// 3.0.18-beta.240 (the reference's «одна карта»): the map at any box, zoom and centre
View viewOf(const MapView& m, const MapSize& map) {
    View v;
    if (map.w <= 0 || map.h <= 0 || m.w <= 0 || m.h <= 0) return v;
    const float fit = std::min(float(m.w) / float(map.w), float(m.h) / float(map.h));
    v.cellPx = fit * std::max(1.0f, m.zoom);
    const float halfW = float(m.w) / 2 / v.cellPx, halfH = float(m.h) / 2 / v.cellPx;
    float cx = m.cx < 0 ? float(map.w) / 2 : m.cx, cy = m.cy < 0 ? float(map.h) / 2 : m.cy;
    // kept on the map: a side longer than the view's - its edges inside the view's; a shorter one in its middle
    cx = float(map.w) <= 2 * halfW ? float(map.w) / 2 : std::clamp(cx, halfW, float(map.w) - halfW);
    cy = float(map.h) <= 2 * halfH ? float(map.h) / 2 : std::clamp(cy, halfH, float(map.h) - halfH);
    v.left = cx - halfW;
    v.top = cy + halfH;
    return v;
}

float mapViewMost(bool sharpPicture) { return sharpPicture ? 4.0f : 2.0f; }

namespace {

void keepCentre(MapView& m, const MapSize& map) {  // the centre as the view keeps it (no drifting past the edges)
    if (m.zoom <= 1.0f) {
        m.cx = m.cy = -1;
        return;
    }
    const View v = viewOf(m, map);
    if (v.cellPx <= 0) return;
    m.cx = v.left + float(m.w) / 2 / v.cellPx;
    m.cy = v.top - float(m.h) / 2 / v.cellPx;
}

}  // namespace

std::vector<Label> viewLabels(const MapView& m, const Scene& sc) {
    return labelsOver(viewOf(m, sc.map), panel::Box{0, 0, float(m.w), float(m.h)}, sc, m.s);
}

void zoomMapView(MapView& m, const MapSize& map, float px, float py, float by, float most) {
    const View before = viewOf(m, map);
    if (before.cellPx <= 0) return;
    const float cellX = before.left + px / before.cellPx, cellY = before.top - py / before.cellPx;
    m.zoom = std::clamp(std::max(1.0f, m.zoom) * by, 1.0f, std::max(1.0f, most));
    MapView fitted = m;
    fitted.cx = fitted.cy = -1;
    const View after = viewOf(fitted, map);
    m.cx = cellX - (px - float(m.w) / 2) / after.cellPx;
    m.cy = cellY + (py - float(m.h) / 2) / after.cellPx;
    keepCentre(m, map);
}

void panMapView(MapView& m, const MapSize& map, float dx, float dy) {
    const View v = viewOf(m, map);
    if (v.cellPx <= 0 || m.zoom <= 1.0f) return;
    m.cx = v.left + float(m.w) / 2 / v.cellPx - dx / v.cellPx;
    m.cy = v.top - float(m.h) / 2 / v.cellPx + dy / v.cellPx;
    keepCentre(m, map);
}

std::vector<Words> mapViewWords(const MapView& m, const Scene& sc) {
    std::vector<Words> out;
    const View v = viewOf(m, sc.map);
    if (v.cellPx <= 0) return out;
    for (const Mark& mk : sc.marks) {  // the letters: a Kafra's «K» (not over a face), «$», «!» in their dots
        const std::string letter = mk.glyph == Glyph::Kafra && !mk.picture ? std::string("K") : mk.letter;
        if (letter.empty() || (mk.glyph == Glyph::Kafra && mk.picture)) continue;
        float x = 0, y = 0;
        cellToPanel(v, sc.map, mk.cell, x, y);
        if (x < 0 || y < 0 || x > float(m.w) || y > float(m.h)) continue;
        const float r = radiusOf(mk, m.s) * 1.5f * (mk.glyph == Glyph::Dot ? 1.7f : 1.0f);
        out.push_back(Words{panel::Box{x - r, y - r, 2 * r, 2 * r}, letter, kWhite, 11 * m.s, true, Align::Center});
    }
    for (const Label& l : viewLabels(m, sc))
        out.push_back(Words{l.box, l.text, l.rgb, kLabelPx * m.s, true, Align::Center});
    return out;
}

int mapViewMarkAt(const MapView& m, const Scene& sc, float x, float y) {
    const View v = viewOf(m, sc.map);
    if (v.cellPx <= 0) return -1;
    int best = -1;
    float bestD = 0;
    for (size_t i = 0; i < sc.marks.size(); ++i) {
        float px = 0, py = 0;
        cellToPanel(v, sc.map, sc.marks[i].cell, px, py);
        const float reach = std::max(radiusOf(sc.marks[i], m.s) * 1.5f + 5 * m.s, 12 * m.s);  // the owner's 24 px
        const float d = (px - x) * (px - x) + (py - y) * (py - y);
        if (d <= reach * reach && (best < 0 || d < bestD)) {
            best = int(i);
            bestD = d;
        }
    }
    return best;
}

}  // namespace uagfx::minimap
