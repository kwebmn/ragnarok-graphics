#include "core/trees.hpp"

#include "core/climate.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <ctime>

namespace uagfx::trees {
namespace {

bool startsWith(const std::string& s, const char* p) { return s.compare(0, std::char_traits<char>::length(p), p) == 0; }

float hash(int x, int z, uint32_t salt) {
    uint32_t h = uint32_t(x) * 0x8da6b343u ^ uint32_t(z) * 0xd8163841u ^ salt * 0xcb1ab31fu;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return float(h & 0xffffff) / float(0xffffff);
}

// Value noise 0-1, smooth between the corners of a grid of `cell` units.
float noise(float x, float z, float cell, uint32_t salt) {
    const float fx = x / cell, fz = z / cell;
    const int ix = int(std::floor(fx)), iz = int(std::floor(fz));
    float tx = fx - float(ix), tz = fz - float(iz);
    tx = tx * tx * (3.0f - 2.0f * tx);
    tz = tz * tz * (3.0f - 2.0f * tz);
    const float a = hash(ix, iz, salt), b = hash(ix + 1, iz, salt), c = hash(ix, iz + 1, salt),
                d = hash(ix + 1, iz + 1, salt);
    return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * tz;
}

}  // namespace

Season seasonOf(const std::string& map, int month) {
    if (startsWith(map, "xmas")) return Season::Rime;
    // 3.0.25-beta.4 (the owner 9.12 «делай все»): the crowns in rime in the winter of the map's land, not Lutie's alone
    const climate::Winter winter = climate::of(map);
    if (climate::rimeIn(winter, month)) return Season::Rime;
    if (evergreen(map)) return Season::Green;
    if (climate::bloomIn(winter, month)) return Season::Blossom;  // 3.0.25-beta.7: spring's, by the land
    return month < 9 || month > 11 ? Season::Green : Season::Autumn;
}

bool evergreen(const std::string& map) {
    // 3.0.25-beta.4: Einbroch and Lighthalzen off the list - the climate table's normal winter (and autumn's crowns)
    // 3.0.27-beta.48: the turtles' jungle island; Arunafeltz' guild land, among Veins' fields on the world map
    static const char* const kEvergreen[] = {"moc", "morocc", "ve_", "veins", "cmd", "comodo", "um_", "umbala",
                                             "bra", "dew", "mal", "ayo", "nif", "gl_", "glast", "tur_", "aru",
                                             "jawaii"};  // 3.0.29-beta.34: its palms turned orange
    for (const char* p : kEvergreen)
        if (startsWith(map, p)) return true;
    return false;
}

int monthNow() {
    const std::time_t now = std::time(nullptr);
    const std::tm* t = std::localtime(&now);
    return t ? t->tm_mon + 1 : 1;
}

Shade shadeAt(float x, float z, Season season) {
    Shade s;
    const float light = noise(x, z, 14.0f, 1), hue = noise(x, z, 14.0f, 2), turn = noise(x, z, 11.0f, 3);
    const float b = 0.9f + 0.2f * light;
    // Towards yellow-green or towards blue-green, a little.
    const float warm = hue - 0.5f;
    s.tint[0] = b * (1.0f + 0.10f * warm);
    s.tint[1] = b * (1.0f + 0.03f * std::fabs(warm));
    s.tint[2] = b * (1.0f - 0.14f * warm);
    if (season == Season::Autumn && turn > 0.55f) {
        // 1.24: fewer trees turned, and each only in patches (the shader's leafLight) - whole crowns of one orange
        // looked painted. Golden, the most turned of them orange and red, both softer.
        static const float kGold[3] = {1.22f, 1.02f, 0.50f}, kRed[3] = {1.30f, 0.66f, 0.36f};
        const float k = std::clamp((turn - 0.66f) / 0.2f, 0.0f, 1.0f);
        for (int c = 0; c < 3; ++c) s.autumn[c] = kGold[c] + (kRed[c] - kGold[c]) * k;
        s.autumnAmount = std::clamp((turn - 0.55f) / 0.15f, 0.0f, 1.0f) * 0.85f;
    }
    if (season == Season::Rime) s.rime = 0.45f + 0.25f * light;
    if (season == Season::Blossom && turn > 0.6f) {
        // 3.0.25-beta.7 (the seasons page's 10: «часть крон в цвету — целиком, бело-розовые, не крапинками»): white to
        // pink by the tree's own hue
        static const float kWhite[3] = {1.10f, 1.07f, 1.08f}, kPink[3] = {1.15f, 0.88f, 1.00f};
        const float k = std::clamp((hue - 0.3f) / 0.4f, 0.0f, 1.0f);
        for (int c = 0; c < 3; ++c) s.autumn[c] = kWhite[c] + (kPink[c] - kWhite[c]) * k;
        s.autumnAmount = std::clamp((turn - 0.6f) / 0.1f, 0.0f, 1.0f) * 0.9f + 0.1f;
        s.whole = s.blossom = true;
    }
    if (season == Season::AutumnFull && turn > 0.35f) {
        // 3.0.25-beta.7 (item 11: «каждая крона своим цветом»): most crowns turned whole, each its colour by its hue -
        // yellow, gold, orange, red, copper - the gentlest some green still
        static const float kTurns[5][3] = {{1.24f, 1.08f, 0.46f}, {1.22f, 1.02f, 0.50f}, {1.30f, 0.84f, 0.40f},
                                           {1.30f, 0.62f, 0.36f}, {1.12f, 0.72f, 0.46f}};
        const float at = std::clamp(hue, 0.0f, 0.999f) * 4.0f;
        const int i = int(at);
        const float f = at - float(i);
        for (int c = 0; c < 3; ++c) s.autumn[c] = kTurns[i][c] + (kTurns[i + 1][c] - kTurns[i][c]) * f;
        s.autumnAmount = 0.7f + 0.25f * light;
        s.whole = true;
    }
    return s;
}

const char* word(Season s) {
    switch (s) {
    case Season::Autumn: return "autumn";
    case Season::Rime: return "rime";
    case Season::Blossom: return "blossom";
    case Season::AutumnFull: return "bright autumn";
    default: return "green";
    }
}

float packTurn(const Shade& s) {
    if (s.autumnAmount <= 0.0f) return 0.0f;
    return s.autumnAmount + (s.blossom ? 2.0f : s.whole ? 1.0f : 0.0f);
}

Season shown(Season season, const std::string& map, bool seasonsOn, bool blossom, bool brightAutumn) {
    if (season == Season::Rime) return !seasonsOn && !startsWith(map, "xmas") ? Season::Green : season;
    if (season == Season::Blossom) return seasonsOn && blossom ? season : Season::Green;
    return season == Season::Autumn && seasonsOn && brightAutumn ? Season::AutumnFull : season;
}

float snowCapsOf(float snow) {
    const float t = std::clamp((snow - 0.2f) / 0.4f, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float packRimeAndCaps(float rime, float caps, uint32_t tone) {
    const float steps = std::round(std::clamp(caps, 0.0f, 1.0f) * float(kCapsSteps));
    return std::clamp(rime, 0.0f, 0.99f) + 2.0f * steps + (steps > 0.0f ? 128.0f * float(tone) : 0.0f);
}

bool crownPlace(const uint8_t* vertices, size_t stride, uint32_t count, const float viewToWorld[12],
                const camera::Projection& p, float& x, float& z) {
    const float* m = viewToWorld;
    double sx = 0.0, sz = 0.0;
    uint32_t n = 0;
    for (uint32_t i = 0; i < count; ++i) {
        float v[4];
        std::memcpy(v, vertices + size_t(i) * stride, sizeof v);
        if (!(v[3] > 0.0f)) continue;
        const float vz = 1.0f / v[3], vx = (v[0] - p.cx) * vz / p.f0, vy = (v[1] - p.cy) * vz / p.f1;
        sx += vx * m[0] + vy * m[3] + vz * m[6] + m[9];
        sz += vx * m[2] + vy * m[5] + vz * m[8] + m[11];
        ++n;
    }
    if (!n) return false;
    x = float(sx / n);
    z = float(sz / n);
    return true;
}

float throughLight(float shadowLength, float night) {
    const float low = std::clamp((shadowLength - 0.55f) / 1.05f, 0.0f, 1.0f);  // 0.55 at noon, 1.6 at sunset
    return (0.45f + 0.55f * low) * std::clamp(1.0f - night * 1.5f, 0.0f, 1.0f);
}

}  // namespace uagfx::trees
