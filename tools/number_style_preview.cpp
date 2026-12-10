// 3.0.25-beta.25 (RO Classic+ 8 - the owner 10.12 «1, 3,4,5,6,7,8,9»): [display] number_style's looks off the
// player's PC - the game's own digits (이팩트\숫자.spr) and the critical hit's star (msg.spr) through the same core code
// the driver draws them with (core/sharp_frames, core/number_styles): the sharp copy as players have it now, the edged
// copy outlined, and gold; over a picture of the game, as the card would blend them.
// Usage: number_style_preview <game|bold|gold> <frames dir> <background.argb> <out.png> [scale]
//   frames dir: d0.argb .. d9.argb and star.argb; an .argb file: int32 width, int32 height, then ARGB texels
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "core/number_styles.hpp"
#include "core/png_write.hpp"
#include "core/sharp_frames.hpp"

using namespace uagfx;
namespace ns = uagfx::numberstyle;
namespace sf = uagfx::sharpframes;

namespace {

struct Picture {
    int w = 0, h = 0;
    std::vector<uint32_t> argb;
};

bool load(const std::string& path, Picture& p) {
    std::ifstream f(path, std::ios::binary);
    int32_t wh[2] = {};
    if (!f.read(reinterpret_cast<char*>(wh), sizeof wh) || wh[0] <= 0 || wh[1] <= 0) return false;
    p.w = wh[0], p.h = wh[1];
    p.argb.resize(size_t(p.w) * size_t(p.h));
    return bool(f.read(reinterpret_cast<char*>(p.argb.data()), std::streamsize(p.argb.size() * 4)));
}

struct Drawn {
    sf::Copy copy;
    int pad = 0;  // the copy's room each side at level 0 (the edged copy's)
};

uint32_t channel(uint32_t c, int shift) { return (c >> shift) & 0xFF; }

// a level's texel, bilinear, clamped (the card's sampler on the copy)
void sample(const std::vector<uint32_t>& t, int w, int h, float u, float v, float out[4]) {
    const float x = std::clamp(u * float(w) - 0.5f, 0.0f, float(w - 1));
    const float y = std::clamp(v * float(h) - 0.5f, 0.0f, float(h - 1));
    const int x0 = int(x), y0 = int(y), x1 = std::min(x0 + 1, w - 1), y1 = std::min(y0 + 1, h - 1);
    const float fx = x - float(x0), fy = y - float(y0);
    const uint32_t c[4] = {t[size_t(y0) * size_t(w) + size_t(x0)], t[size_t(y0) * size_t(w) + size_t(x1)],
                           t[size_t(y1) * size_t(w) + size_t(x0)], t[size_t(y1) * size_t(w) + size_t(x1)]};
    const float k[4] = {(1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy};
    for (int ch = 0; ch < 4; ++ch) out[ch] = 0;
    for (int i = 0; i < 4; ++i) {
        const float a = float(channel(c[i], 24)) / 255.0f;
        out[0] += k[i] * a * float(channel(c[i], 16));  // premultiplied: the clear texels lend no colour
        out[1] += k[i] * a * float(channel(c[i], 8));
        out[2] += k[i] * a * float(channel(c[i], 0));
        out[3] += k[i] * a;
    }
}

// a TL quad (x, y, z, rhw, diffuse, specular, u, v: 32 bytes a vertex) over the picture, as the card blends it:
// texel times the diffuse (top to bottom as its vertices have it), source alpha over
void blend(Picture& to, const Drawn& d, const uint8_t* v) {
    float xy[4][2];
    uint32_t col[4];
    for (int i = 0; i < 4; ++i) {
        std::memcpy(xy[i], v + i * 32, 8);
        std::memcpy(&col[i], v + i * 32 + 16, 4);
    }
    const float x0 = xy[0][0], y0 = xy[0][1], x1 = xy[3][0], y1 = xy[3][1];
    // the level the card would take: the first no smaller than the quad on the screen
    size_t level = 0;
    int lw = d.copy.width, lh = d.copy.height;
    while (level + 1 < d.copy.levels.size() && float(lw / 2) >= x1 - x0) {
        ++level;
        lw = std::max(1, lw / 2), lh = std::max(1, lh / 2);
    }
    const std::vector<uint32_t>& tex = d.copy.levels[level];
    for (int py = std::max(0, int(std::floor(y0))); py < std::min(to.h, int(std::ceil(y1))); ++py)
        for (int px = std::max(0, int(std::floor(x0))); px < std::min(to.w, int(std::ceil(x1))); ++px) {
            const float u = (float(px) + 0.5f - x0) / (x1 - x0), vv = (float(py) + 0.5f - y0) / (y1 - y0);
            if (u < 0 || u > 1 || vv < 0 || vv > 1) continue;
            float t[4];
            sample(tex, lw, lh, u, vv, t);
            float dif[4];
            for (int ch = 0; ch < 4; ++ch) {
                const int shift = ch == 3 ? 24 : 16 - 8 * ch;
                dif[ch] = (float(channel(col[0], shift)) * (1 - vv) + float(channel(col[2], shift)) * vv) / 255.0f;
            }
            const float a = t[3] * dif[3];
            if (a <= 0) continue;
            uint32_t& dst = to.argb[size_t(py) * size_t(to.w) + size_t(px)];
            uint32_t out = 0xFF000000u;
            for (int ch = 0; ch < 3; ++ch) {
                const int shift = 16 - 8 * ch;
                const float src = t[3] > 0 ? t[ch] / t[3] * dif[ch] : 0;  // the texel's own colour times the diffuse
                const float mixed = src * a + float(channel(dst, shift)) * (1 - a);
                out |= uint32_t(std::clamp(int(std::lround(mixed)), 0, 255)) << shift;
            }
            dst = out;
        }
}

std::vector<uint8_t> quad(float x0, float y0, float x1, float y1, uint32_t diffuse) {
    std::vector<uint8_t> v(4 * 32, 0);
    const float xy[4][2] = {{x0, y0}, {x1, y0}, {x0, y1}, {x1, y1}};
    const float uv[4][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    for (int i = 0; i < 4; ++i) {
        std::memcpy(&v[size_t(i) * 32], xy[i], 8);
        std::memcpy(&v[size_t(i) * 32 + 16], &diffuse, 4);
        std::memcpy(&v[size_t(i) * 32 + 24], uv[i], 8);
    }
    return v;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: %s <game|bold|gold> <frames dir> <background.argb> <out.png> [scale]\n", argv[0]);
        return 2;
    }
    const std::string look = argv[1], dir = argv[2];
    const float scale = argc > 5 ? float(std::atof(argv[5])) : 2.5f;
    const bool styled = look != "game", gold = look == "gold";
    Picture bg, star;
    Picture digit[10];
    if (!load(argv[3], bg) || !load(dir + "/star.argb", star)) return 1;
    Drawn digits[10], starCopy;
    for (int i = 0; i < 10; ++i) {
        if (!load(dir + "/d" + std::to_string(i) + ".argb", digit[i])) return 1;
        Drawn& d = digits[i];
        d.copy = styled ? ns::edgedCopy(digit[i].argb.data(), digit[i].w, digit[i].h, d.pad)
                        : sf::makeCopy(digit[i].argb.data(), digit[i].w, digit[i].h);
        if (d.copy.levels.empty()) return 1;
    }
    starCopy.copy = sf::makeCopy(star.argb.data(), star.w, star.h);
    ns::Stars stars;
    const uint64_t now = 1000;
    // a number as the game lays it: its digits side by side, each a quad of its own, the game's colour on each
    const auto number = [&](const char* text, float cx, float cy, uint32_t colour) {
        const size_t n = std::strlen(text);
        float width = 0;
        for (size_t i = 0; i < n; ++i) width += float(digit[text[i] - '0'].w) * scale;
        float x = cx - width / 2;
        for (size_t i = 0; i < n; ++i) {
            const int k = text[i] - '0';
            const Drawn& d = digits[k];
            const float w = float(digit[k].w) * scale, h = float(digit[k].h) * scale;
            std::vector<uint8_t> v = quad(x, cy - h / 2, x + w, cy + h / 2, colour);
            x += w;
            if (styled) {  // win/sharp_frames' style(): grown by the edge, then gold's crit and colours
                ns::grow(v.data(), 4, 32, float(d.copy.width) / float(d.copy.width - 2 * d.pad),
                         float(d.copy.height) / float(d.copy.height - 2 * d.pad));
                if (gold) {
                    const ns::Box b = ns::boxOf(v.data(), 4, 32);
                    ns::Box s;
                    const bool crit = stars.find((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2, now, s);
                    if (crit) ns::scaleAbout(v.data(), 4, 32, (s.x0 + s.x1) / 2, (s.y0 + s.y1) / 2, ns::kCritScale);
                    ns::Pair p;
                    if (ns::goldOf(ns::kindOf(colour), crit, p)) ns::paint(v.data(), 4, 32, p);
                }
            }
            blend(bg, d, v.data());
        }
    };
    const float W = float(bg.w), H = float(bg.h);
    // a critical hit: its star first, then its digits on it
    const float sw = float(star.w) * scale, sh = float(star.h) * scale;
    const float scx = W * 0.70f, scy = H * 0.34f;
    std::vector<uint8_t> sv = quad(scx - sw / 2, scy - sh / 2, scx + sw / 2, scy + sh / 2, 0xFFFFFFFFu);
    stars.add(ns::boxOf(sv.data(), 4, 32), now);
    blend(bg, starCopy, sv.data());
    number("2468", scx, scy, 0xFFFFFFFFu);
    number("1234", W * 0.27f, H * 0.22f, 0xFFFFFFFFu);  // the character's hit: white
    number("87", W * 0.30f, H * 0.56f, 0xFFFF0000u);    // a hit it took: red
    number("350", W * 0.68f, H * 0.78f, 0xFF00FF00u);   // a heal: green
    return writePng(argv[4], reinterpret_cast<const uint8_t*>(bg.argb.data()), bg.w, bg.h, size_t(bg.w) * 4) ? 0 : 1;
}
