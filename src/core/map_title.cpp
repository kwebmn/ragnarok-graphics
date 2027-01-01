#include "core/map_title.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "core/ease.hpp"
#include "core/minimap_shapes.hpp"
#include "core/outdoors.hpp"
#include "core/reference_index.hpp"
#include "core/settings/strings.hpp"

namespace uagfx::maptitle {
namespace {

float clamped(float v) { return std::clamp(v, 0.0f, 1.0f); }
float mix(float a, float b, float t) { return a + (b - a) * t; }
float soon(float t) { return 1 - std::pow(1 - clamped(t), 3.0f); }  // quick first, then slower

const refindex::MapHints* hintsOf(const std::string& map, const refindex::Index* ix) {
    if (!ix) return nullptr;
    const auto it = ix->maps.find(map);
    return it == ix->maps.end() ? nullptr : &it->second;
}

bool flagged(const refindex::MapHints* m, const char* flag) {
    return m && std::find(m->flags.begin(), m->flags.end(), flag) != m->flags.end();
}

Kind kindOf(const std::string& map, const refindex::Index* ix) {
    const refindex::MapHints* m = hintsOf(map, ix);
    if (flagged(m, "gvg_castle")) return Kind::Castle;
    if (flagged(m, "pvp") || map.compare(0, 4, "pvp_") == 0) return Kind::Arena;
    if (town(map) || (ix && refindex::isTown(*ix, map))) return Kind::Town;
    int monsters = 0;
    if (m)
        for (const refindex::MobOnMap& on : m->mobs) monsters += on.count;
    if (fieldMap(map) || (outdoors(map) && monsters > 0)) return Kind::Field;
    // a house with a few chicks in its yard (payon_in02) is a house
    const bool house = map.find("_in") != std::string::npos && monsters <= 10;
    return (monsters > 0 && !house) || map.find("dun") != std::string::npos ? Kind::Dungeon : Kind::Other;
}

// The levels a place is known by: what walks there, its bosses left out (only bosses: theirs)
void levelsOf(Title& t, const refindex::MapHints& m, const refindex::Index& ix) {
    for (const bool bosses : {false, true}) {
        for (const refindex::MobOnMap& on : m.mobs) {
            const auto it = ix.mobs.find(on.id);
            if (it == ix.mobs.end() || it->second.lv <= 0 || it->second.boss != bosses) continue;
            const refindex::Mob::Stats& stats = it->second.stats;
            if (stats.has && !(stats.mode & 1)) continue;  // a plant, an egg, a mushroom: never moves
            t.low = t.low ? std::min(t.low, it->second.lv) : it->second.lv;
            t.high = std::max(t.high, it->second.lv);
        }
        if (t.high) return;
    }
}

// The sign's lines, as the page of 01.01 drew them: from (-12, -10) to (12, 10), up is negative
using Line = std::vector<std::pair<float, float>>;
std::vector<Line> linesOf(Kind kind) {
    const Line ground{{-12, 9}, {12, 9}};
    switch (kind) {
        case Kind::Town:
            return {ground,
                    {{-10, 9}, {-10, -2}, {-7, -7}, {-4, -2}, {-4, 9}},
                    {{-4, 1}, {4, 1}},
                    {{4, 9}, {4, -4}, {7, -10}, {10, -4}, {10, 9}},
                    {{-1.5f, 9}, {-1.5f, 5}, {-1.06f, 3.94f}, {0, 3.5f}, {1.06f, 3.94f}, {1.5f, 5}, {1.5f, 9}}};
        case Kind::Field:
            return {ground,
                    {{-5, 9}, {-5, 3}},
                    {{-11, 3}, {-5, -8}, {1, 3}, {-11, 3}},
                    {{6, 9}, {6, 4}},
                    {{1.5f, 4}, {6, -4}, {10.5f, 4}, {1.5f, 4}}};
        case Kind::Dungeon:
            return {{{-12, 9}, {-8, -3}, {-2, -9}, {5, -7}, {9, 0}, {12, 9}, {-12, 9}},
                    {{-5, 9}, {-5, 3}, {-4.3f, 0.5f}, {-2.5f, -1.3f}, {0, -2}, {2.5f, -1.3f}, {4.3f, 0.5f}, {5, 3},
                     {5, 9}}};
        case Kind::Castle:
            return {ground,
                    {{-9, 9}, {-9, -8}, {-5, -8}, {-5, -5}, {-2, -5}, {-2, -8}, {2, -8}, {2, -5}, {5, -5}, {5, -8},
                     {9, -8}, {9, 9}},
                    {{-3, 9}, {-3, 4}, {-2.1f, 1.9f}, {0, 1}, {2.1f, 1.9f}, {3, 4}, {3, 9}}};
        case Kind::Arena:
            return {{{-9, -9}, {7, 7}}, {{9, -9}, {-7, 7}}, {{2, 8}, {8, 2}}, {{-2, 8}, {-8, 2}}};
        case Kind::Other: break;
    }
    return {{{0, -9}, {6, 0}, {0, 9}, {-6, 0}, {0, -9}}, {{0, -3}, {2, 0}, {0, 3}, {-2, 0}, {0, -3}}};
}

// The letters' pens about `cx`, `gap` between them: their sizes, the whole as wide as `most` at the most
void setLetters(Scene& s, const Sizes& in, float cx, float px, float gapNow, float gap, float most) {
    float ems = 0;
    for (const float em : in.ems) ems += em;
    const float gaps = float(in.ems.empty() ? 0 : in.ems.size() - 1);
    const float wide = ems * px + gap * gaps, less = wide > most && wide > 0 ? std::max(0.4f, most / wide) : 1;
    s.px = px * less;
    float x = cx - (ems * s.px + gapNow * less * gaps) / 2;
    for (const float em : in.ems) {
        s.letters.push_back({x, 1});
        x += em * s.px + gapNow * less;
    }
}

void blurRows(std::vector<float>& v, int w, int h, int r, std::vector<float>& out) {
    const float part = 1.0f / float(2 * r + 1);
    for (int y = 0; y < h; ++y) {
        const float* from = &v[size_t(y) * size_t(w)];
        float sum = 0;
        for (int x = 0; x <= std::min(r, w - 1); ++x) sum += from[x];
        for (int x = 0; x < w; ++x) {
            out[size_t(x) * size_t(h) + size_t(y)] = sum * part;  // turned: the next pass goes down the columns
            if (x + r + 1 < w) sum += from[x + r + 1];
            if (x - r >= 0) sum -= from[x - r];
        }
    }
}

uint32_t premultiplied(float r, float g, float b, float a) {
    const auto byte = [](float v) { return uint32_t(std::clamp(v + 0.5f, 0.0f, 255.0f)); };
    return byte(a * 255) << 24 | byte(r * a) << 16 | byte(g * a) << 8 | byte(b * a);
}

}  // namespace

Title of(const std::string& map, const std::map<std::string, std::string>& names, const refindex::Index* ix) {
    Title t;
    const auto named = names.find(map);
    if (named == names.end()) return t;
    t.name = refindex::shortName(named->second);
    t.kind = kindOf(map, ix);
    if (const refindex::MapHints* m = hintsOf(map, ix); m && (t.kind == Kind::Field || t.kind == Kind::Dungeon))
        levelsOf(t, *m, *ix);
    return t;
}

bool room(const std::string& map, const refindex::Index* ix) {
    const Kind kind = kindOf(map, ix);
    return kind == Kind::Other && !outdoors(map);
}

std::string caption(const Title& t, settings::Lang l) {
    using settings::Text;
    const Text kind = t.kind == Kind::Town      ? Text::MapTitleTown
                      : t.kind == Kind::Field   ? Text::MapTitleField
                      : t.kind == Kind::Dungeon ? Text::MapTitleDungeon
                      : t.kind == Kind::Castle  ? Text::MapTitleCastle
                                                : Text::MapTitleArena;
    if (t.kind == Kind::Other) return "";
    const std::string what = settings::tr(l, kind);
    if (!t.high) return what;
    if (t.low == t.high) return settings::fmt(settings::tr(l, Text::MapTitleLevel), {what, std::to_string(t.low)});
    return settings::fmt(settings::tr(l, Text::MapTitleLevels),
                         {what, std::to_string(t.low), std::to_string(t.high)});
}

bool Watch::due(bool world, bool here, const std::string& map) {
    if (!world) {
        last_.clear(), passed_.clear();
        return false;
    }
    return here && !map.empty() && map != last_ && map != passed_;
}

Scene at(MapTitleLook look, const Sizes& in, float t) {
    Scene s;
    if (look == MapTitleLook::Off || in.w <= 0 || in.h <= 0 || t < 0 || t >= kSeconds) return s;
    const float u = in.h / 720 * in.size, cx = std::round(in.w / 2), gone = kSeconds - t;  // the page's pixel
    const auto open = [&](float seconds) { return in.moves ? soon(t / seconds) : 1.0f; };
    const bool words = in.captionEm > 0;
    const float most = in.w * 0.6f;
    if (look == MapTitleLook::Ribbon) {
        s.alpha = std::min(clamped(t / 0.35f), clamped(gone / 0.8f));
        const float top = std::round(std::max(74 * u, in.clear + 32 * u));
        setLetters(s, in, cx, 42 * u, mix(10, 4, open(0.7f)) * u, 4 * u, most);
        const float half = s.letters.empty() ? 0 : cx - s.letters.front().x;
        const float wide = std::min(std::max(480 * u, half * 1.65f), in.w * 0.49f) * mix(0.55f, 1, open(0.6f));
        s.ribbon = {cx - wide, top, 2 * wide, std::round((words ? 116 : 92) * u)};
        s.hair = std::max(1.0f, std::round(1.5f * u));
        s.signX = cx, s.signY = top, s.signSide = u;
        s.base = std::round(top + 70 * u);
        s.caption = {cx - in.w * 0.45f, top + 80 * u, in.w * 0.9f, 25 * u};
        s.captionPx = 19 * u;
    } else if (look == MapTitleLook::Letters) {
        s.alpha = std::min(clamped(t / 0.5f), clamped(gone / 0.9f));
        setLetters(s, in, cx, 54 * u, mix(14, 5, open(0.9f)) * u, 5 * u, most);
        s.base = std::round(std::max(138 * u, in.clear + 50 * u));
        const float n = float(s.letters.size());
        for (size_t i = 0; i < s.letters.size() && in.moves; ++i)  // the middle ones first
            s.letters[i].alpha = clamped(t / 0.35f - std::fabs(float(i) - n / 2) / n);
        const float wide = 240 * u * open(0.9f);
        s.line = {cx - wide, std::round(s.base + 19 * u), 2 * wide, std::max(1.0f, std::round(2 * u))};
        s.signX = cx, s.signY = s.line.y + s.line.h / 2, s.signSide = u;
        s.caption = {cx - in.w * 0.45f, s.base + 33 * u, in.w * 0.9f, 27 * u};
        s.captionPx = 21 * u;
    } else {
        s.alpha = std::min(clamped(t / 0.25f), clamped(gone / 0.6f));
        const float less = in.nameEm * 30 * u > most ? std::max(0.4f, most / (in.nameEm * 30 * u)) : 1;
        s.px = 30 * u * less, s.captionPx = 18 * u;
        const float inside = std::ceil(std::max(in.nameEm * s.px, in.captionEm * s.captionPx)) + 4 * u;
        const float w = std::round(inside + 112 * u), h = std::round((words ? 82 : 60) * u);
        const float top = std::max(64 * u, in.clear + 12 * u) - 26 * u * (1 - open(0.35f));
        s.ribbon = {std::round(cx - w / 2), std::round(top), w, h};
        s.hair = std::max(1.0f, std::round(1.5f * u));
        s.signX = s.ribbon.x + 46 * u, s.signY = s.ribbon.y + h / 2, s.signSide = 1.7f * u;
        s.words = {s.ribbon.x + 84 * u, s.ribbon.y + 11 * u, inside, 38 * u};
        s.caption = {s.ribbon.x + 84 * u, s.ribbon.y + 47 * u, inside, 24 * u};
    }
    if (!words) s.captionPx = 0;
    return s;
}

void paintFace(const std::vector<uint8_t>& cover, float up, float px, panel::Picture& to) {
    struct Stop {
        float at, r, g, b;
    };
    constexpr Stop kGold[] = {{0, 255, 248, 226}, {0.42f, 246, 213, 135}, {0.56f, 220, 166, 72}, {1, 255, 233, 179}};
    if (cover.size() < size_t(to.width) * size_t(to.height)) return;
    for (int y = 0; y < to.height; ++y) {
        const float t = clamped((0.72f * px - (up - float(y) - 0.5f)) / (0.77f * px));
        size_t i = 1;
        while (i + 1 < std::size(kGold) && t > kGold[i].at) ++i;
        const Stop &a = kGold[i - 1], &b = kGold[i];
        const float k = clamped((t - a.at) / (b.at - a.at));
        for (int x = 0; x < to.width; ++x) {
            const size_t at = size_t(y) * size_t(to.width) + size_t(x);
            to.px[at] = premultiplied(mix(a.r, b.r, k), mix(a.g, b.g, k), mix(a.b, b.b, k), float(cover[at]) / 255);
        }
    }
}

void paintShade(const std::vector<uint8_t>& cover, int w, int h, int pad, float strength, panel::Picture& to) {
    if (w <= 0 || h <= 0 || to.width != w + 2 * pad || to.height != h + 2 * pad ||
        cover.size() < size_t(w) * size_t(h))
        return;
    std::vector<float> v(size_t(to.width) * size_t(to.height), 0.0f), turned(v.size());
    for (int y = 0; y < h; ++y) {
        const uint8_t* from = cover.data() + size_t(y) * size_t(w);
        float* row = v.data() + size_t(y + pad) * size_t(to.width) + pad;
        for (int x = 0; x < w; ++x) row[x] = float(from[x]) / 255;
    }
    const int r = std::max(1, pad / 3);
    for (int pass = 0; pass < 3; ++pass) {
        blurRows(v, to.width, to.height, r, turned);
        blurRows(turned, to.height, to.width, r, v);
    }
    for (size_t i = 0; i < v.size(); ++i) to.px[i] = premultiplied(16, 10, 3, clamped(v[i] * strength));
}

void paintRibbon(panel::Picture& to) {
    for (int x = 0; x < to.width; ++x) {
        const float at = (float(x) + 0.5f) / float(to.width), edge = std::min(at, 1 - at);
        for (int y = 0; y < to.height; ++y)
            to.px[size_t(y) * size_t(to.width) + size_t(x)] =
                premultiplied(10, 12, 18, 0.84f * ease::smooth(0, 0.32f, edge));
    }
}

void paintHair(panel::Picture& to) {
    for (int x = 0; x < to.width; ++x) {
        const float at = (float(x) + 0.5f) / float(to.width), edge = std::min(at, 1 - at);
        for (int y = 0; y < to.height; ++y)
            to.px[size_t(y) * size_t(to.width) + size_t(x)] = premultiplied(224, 181, 90, clamped(edge * 2));
    }
}

void paintSign(Kind kind, float cx, float cy, float scale, panel::Picture& to) {
    const panel::Box all{0, 0, float(to.width), float(to.height)};
    for (const Line& l : linesOf(kind))
        for (size_t i = 1; i < l.size(); ++i)
            minimap::shapes::segment(to, all, cx + l[i - 1].first * scale, cy + l[i - 1].second * scale,
                                     cx + l[i].first * scale, cy + l[i].second * scale, 1.5f * scale, 0xFFE3A3, 1);
}

void paintBadge(Kind kind, float scale, panel::Picture& to) {
    const float middle = float(to.width) / 2;
    panel::circle(to, middle, middle, 23 * scale, 0x12151C, 1);
    minimap::shapes::ring(to, middle, middle, 23 * scale, 1.5f * scale, 0xE0B55A, 1);
    paintSign(kind, middle, middle, 1.15f * scale, to);
}

void paintDiamond(float scale, panel::Picture& to) {
    const float m = float(to.width) / 2;
    const auto one = [&](float r, uint32_t rgb) {
        minimap::shapes::triangles(to, {{m - r, m, m, m - r, m + r, m}, {m - r, m, m + r, m, m, m + r}}, rgb, 1);
    };
    one(8.5f * scale, 0x261604);
    one(5.7f * scale, 0xFFE9B3);
}

}  // namespace uagfx::maptitle
