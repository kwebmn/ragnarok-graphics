#include "core/damage_numbers.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace uagfx::dmgnum {

namespace {

uint16_t u16(const uint8_t* p) { return uint16_t(p[0] | (p[1] << 8)); }
uint32_t u32(const uint8_t* p) { return u16(p) | (uint32_t(u16(p + 2)) << 16); }
void put16(std::vector<uint8_t>& b, uint32_t v) {
    b.push_back(uint8_t(v));
    b.push_back(uint8_t(v >> 8));
}
void put32(std::vector<uint8_t>& b, uint32_t v) {
    put16(b, v & 0xFFFF);
    put16(b, v >> 16);
}

constexpr int kDigits = 10;
constexpr int kLetterW = 10, kLetterH = 13;
// The K, as the digits 3-9 are drawn (10 x 13, a clear pixel round): F the fill, O the outline
constexpr const char* kLetter[kLetterH] = {"..........", "..OO..OO..", ".OFFOOFFO.", ".OFFOOFFO.", ".OFFOFFO..",
                                           ".OFFOFFO..", ".OFFFFO...", ".OFFOFFO..", ".OFFOFFO..", ".OFFOOFFO.",
                                           ".OFFOOFFO.", "..OO..OO..", ".........."};
constexpr int kStyleFrame = 4;  // whose outline and fill by row the K takes (10 x 13, a stroke in every row)

// A palette frame's run-length code (SP 2.1): a 0 and how many transparent pixels; any other byte itself
bool unrle(const uint8_t* p, size_t size, size_t pixels, std::vector<uint8_t>& out) {
    out.clear();
    for (size_t i = 0; i < size; ++i) {
        if (p[i] == 0) {
            if (i + 1 >= size) return false;
            out.insert(out.end(), p[++i], 0);
        } else {
            out.push_back(p[i]);
        }
        if (out.size() > pixels) return false;
    }
    return out.size() == pixels;
}

std::vector<uint8_t> rle(const std::vector<uint8_t>& px) {
    std::vector<uint8_t> out;
    for (size_t i = 0; i < px.size();) {
        if (px[i]) {
            out.push_back(px[i++]);
            continue;
        }
        uint32_t n = 0;
        while (i < px.size() && !px[i] && n < 255) ++i, ++n;
        out.push_back(0);
        out.push_back(uint8_t(n));
    }
    return out;
}

// An act's layer: x, y, frame, mirror; then (2.0) colour, x scale, (2.4) y scale, angle, kind, (2.5) width, height
size_t layerSize(uint16_t version) { return 16 + 16 + (version >= 0x204 ? 4 : 0) + (version >= 0x205 ? 8 : 0); }

}  // namespace

Short shorten(int64_t value) {
    if (value < 0) return {};
    if (value < kShortFrom) return {uint32_t(value), false};
    return {uint32_t(std::min<int64_t>(value / 1000, kMostShown)), true};
}

uint32_t gameValue(const Short& s) { return s.letter ? s.shown * 10 : s.shown; }

int digitCount(int64_t value) {
    const int64_t v = std::clamp<int64_t>(value, 0, 999999);
    return v > 99999 ? 6 : v > 9999 ? 5 : v > 999 ? 4 : v > 99 ? 3 : v > 9 ? 2 : 1;
}

DigitsFile digitsFileOf(const char* path) {
    if (!path) return DigitsFile::None;
    std::string p;
    for (const char* c = path; *c && p.size() < 512; ++c)
        p += *c >= 'A' && *c <= 'Z' ? char(*c - 'A' + 'a') : *c == '/' ? '\\' : *c;
    static const std::string kFile = "\xC0\xCC\xC6\xD1\xC6\xAE\\\xBC\xFD\xC0\xDA.";  // 이팩트\숫자.
    const auto is = [&](const char* ext) {
        const std::string f = kFile + ext;
        return p.size() >= f.size() && p.compare(p.size() - f.size(), f.size(), f) == 0 &&
               (p.size() == f.size() || p[p.size() - f.size() - 1] == '\\');
    };
    return is("spr") ? DigitsFile::Sprite : is("act") ? DigitsFile::Act : DigitsFile::None;
}

std::vector<uint8_t> spriteWithLetter(const uint8_t* data, size_t size) {
    if (!data || size < 8 + 1024 || data[0] != 'S' || data[1] != 'P' || u16(data + 2) != 0x201 ||
        u16(data + 4) != kDigits)
        return {};
    const size_t paletteAt = size - 1024;
    size_t p = 8;
    uint8_t outline = 0, fill[kLetterH] = {};
    for (int i = 0; i < kDigits; ++i) {
        if (p + 6 > paletteAt) return {};
        const int w = u16(data + p), h = u16(data + p + 2);
        const size_t coded = u16(data + p + 4);
        if (p + 6 + coded > paletteAt) return {};
        if (i == kStyleFrame) {
            std::vector<uint8_t> px;
            if (w != kLetterW || h != kLetterH || !unrle(data + p + 6, coded, size_t(w) * size_t(h), px)) return {};
            for (int c = 0; c < w && !outline; ++c) outline = px[size_t(w + c)];  // the stroke's top outline
            for (int r = 0; r < h; ++r)
                for (int c = 0; c < w && !fill[r]; ++c)
                    if (const uint8_t v = px[size_t(r * w + c)]; v && v != outline) fill[r] = v;
        }
        p += 6 + coded;
    }
    std::vector<uint8_t> letter(size_t(kLetterW) * kLetterH, 0);
    for (int r = 0; r < kLetterH; ++r)
        for (int c = 0; c < kLetterW; ++c) {
            const char k = kLetter[r][c];
            if (k == '.') continue;
            const uint8_t v = k == 'O' ? outline : fill[r];
            if (!v) return {};  // the style frame has no such colour: not the digits uaRO has
            letter[size_t(r * kLetterW + c)] = v;
        }
    const std::vector<uint8_t> coded = rle(letter);
    std::vector<uint8_t> out;
    out.reserve(size + 6 + coded.size());
    out.insert(out.end(), data, data + 4);
    put16(out, kDigits + 1);
    out.insert(out.end(), data + 6, data + p);
    put16(out, kLetterW);
    put16(out, kLetterH);
    put16(out, uint32_t(coded.size()));
    out.insert(out.end(), coded.begin(), coded.end());
    out.insert(out.end(), data + p, data + size);
    return out;
}

std::vector<uint8_t> actWithLetter(const uint8_t* data, size_t size) {
    if (!data || size < 20 || data[0] != 'A' || data[1] != 'C') return {};
    const uint16_t version = u16(data + 2);
    if (version < 0x200 || version > 0x205 || u16(data + 4) < 1) return {};
    constexpr size_t kCountAt = 16;  // the first action's motions
    if (u32(data + kCountAt) != uint32_t(kDigits)) return {};
    size_t p = kCountAt + 4, lastAt = 0;
    for (int m = 0; m < kDigits; ++m) {
        lastAt = p;
        if (p + 36 > size) return {};
        const uint32_t layers = u32(data + p + 32);
        if (layers > 64) return {};
        p += 36 + size_t(layers) * layerSize(version) + 4;  // the ranges, the layers, the event
        if (p > size) return {};
        if (version >= 0x203) {
            if (p + 4 > size) return {};
            const uint32_t points = u32(data + p);
            if (points > 64) return {};
            p += 4 + 16 * size_t(points);
            if (p > size) return {};
        }
        if (m == kDigits - 1 && (layers < 1 || u32(data + lastAt + 36 + 8) != uint32_t(kDigits - 1))) return {};
    }
    std::vector<uint8_t> out;
    out.reserve(size + (p - lastAt));
    out.insert(out.end(), data, data + kCountAt);
    put32(out, kDigits + 1);
    out.insert(out.end(), data + kCountAt + 4, data + p);
    const size_t letterAt = out.size();
    out.insert(out.end(), data + lastAt, data + p);  // the 9's motion: placed and timed as a digit
    const uint32_t frame = uint32_t(kLetterMotion);
    std::memcpy(out.data() + letterAt + 36 + 8, &frame, 4);
    out.insert(out.end(), data + p, data + size);
    return out;
}

bool moves(int kind) { return kind == kOther || kind == kTaken || kind == kHit; }

Way scatterWay(uint32_t number, int kind) {
    constexpr double kGolden = 2.39996322972865332, kTurn = 6.28318530717958648;
    const double angle = std::fmod(double(number) * kGolden, kTurn);
    const float speed = kind == kTaken ? 0.5f : 0.8f;
    Way w{float(std::cos(angle)) * speed, float(std::sin(angle)) * speed};
    if (std::fabs(w.x) < 0.01f) w.x = w.x < 0 ? -0.01f : 0.01f;
    return w;
}

float heightAt(NumberMotion m, float y0, float frames, float gameY) {
    if (m != NumberMotion::Up && m != NumberMotion::Side) return gameY;
    const float u = std::clamp(frames / kRiseFrames, 0.0f, 1.0f);
    const float eased = 1.0f - (1.0f - u) * (1.0f - u);
    return y0 + kStartLift - (m == NumberMotion::Up ? kUpRise : kSideRise) * eased;
}

uint8_t alphaAt(uint8_t alpha, int percent) {
    const int p = std::clamp(percent, 0, 100);
    return uint8_t((int(alpha) * p + 50) / 100);
}

}  // namespace uagfx::dmgnum
