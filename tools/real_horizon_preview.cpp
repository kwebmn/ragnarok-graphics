// 3.0.24-beta.59 (the owner 28.11 on beta.58: «идея правильная но смотрится квадратно», «какая-то дымка, туман всю
// картину портит»; R-GD27VW, R-GARWWB, R-3G7PXB): the real horizon's strip off the player's PC - the same core bake
// (core/real_horizon_bake) over map files kept here, lit as the sky pass's skyPanorama lights it over a day's sky: the
// strip itself and a view from the map's middle, to see what the strip draws apart from the game's own world and haze.
// Usage: real_horizon_preview <worldmap.json> <maps dir> <data dir> <map> <out prefix> [K] [yaw degrees] [width]
//   maps dir: <map>.gnd/.rsw; data dir: the textures and models under the hex of their lower-case names (the mock-up
//   tools' fp/data: "<name>" for data\texture\<name>, "model\<name>" for data\model\<name>)
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include "core/horizon.hpp"
#include "core/horizon_terrain.hpp"
#include "core/png_write.hpp"
#include "core/real_horizon_bake.hpp"
#include "core/view3d.hpp"
#include "core/world_map.hpp"

using namespace uagfx;

namespace {

constexpr float kPi = 3.14159265f;

bool readAll(const std::string& path, std::vector<uint8_t>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return !out.empty();
}

std::string hexOf(std::string s) {
    static const char* const kHex = "0123456789abcdef";
    std::string h;
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
        h += kHex[(static_cast<unsigned char>(c) >> 4) & 15];
        h += kHex[static_cast<unsigned char>(c) & 15];
    }
    return h;
}

realhz::ParallelFor pool(int threads) {
    return [threads](size_t count, const std::function<void(size_t)>& body) {
        std::atomic<size_t> next{0};
        std::vector<std::thread> ts;
        for (int t = 0; t < threads; ++t)
            ts.emplace_back([&] {
                for (size_t i = next++; i < count; i = next++) body(i);
            });
        for (std::thread& t : ts) t.join();
    };
}

horizon::Rgb mixed(const horizon::Rgb& a, const horizon::Rgb& b, float t) {
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

struct Day {
    float toSun[3];  // y up
};

horizon::Rgb skyOf(const float d[3], const Day& day) {
    const view3d::Sky s = view3d::skyOf(0.0f, false);
    const horizon::Rgb hz{s.horizon[0], s.horizon[1], s.horizon[2]};
    const float up = std::max(d[1], 0.0f);
    horizon::Rgb sky = mixed(hz, {0.30f, 0.52f, 0.86f}, std::min(1.0f, std::pow(up / 0.55f, 0.8f)));
    const float sun = std::max(0.0f, d[0] * day.toSun[0] + d[1] * day.toSun[1] + d[2] * day.toSun[2]);
    const float glow = 0.35f * std::pow(sun, 16.0f) + 2.0f * std::pow(sun, 900.0f);
    return {std::min(1.0f, sky.r + glow), std::min(1.0f, sky.g + glow * 0.95f), std::min(1.0f, sky.b + glow * 0.85f)};
}

// The strip's texel at u, v bilinear (u wrapped) - the shader's hzFetch
void fetch(const std::vector<uint8_t>& layer, int w, int h, float u, float v, float out[4]) {
    const float x = u * float(w) - 0.5f, y = v * float(h) - 0.5f;
    const float fx = std::floor(x), fy = std::floor(y), ax = x - fx, ay = y - fy;
    int x0 = int(fx);
    if (x0 < 0) x0 += w;
    const int x1 = x0 + 1 >= w ? 0 : x0 + 1;
    const int y0 = std::clamp(int(fy), 0, h - 1), y1 = std::clamp(int(fy) + 1, 0, h - 1);
    for (int k = 0; k < 4; ++k) {
        const auto at = [&](int xx, int yy) {
            return float(layer[(size_t(yy) * size_t(w) + size_t(xx)) * 4 + size_t(k)]) / 255.0f;
        };
        const float a = at(x0, y0), b = at(x1, y0), c = at(x0, y1), d = at(x1, y1);
        out[k] = (a + (b - a) * ax) + ((c + (d - c) * ax) - (a + (b - a) * ax)) * ay;
    }
}

// skyPanorama's twin: the land lit by the day's sun, hazed into the air, over the sky by its coverage
horizon::Rgb seen(const realhz::Strip& s, const float d[3], const Day& day, float pixelAngle) {
    const horizon::Rgb sky = skyOf(d, day);
    const float rise = d[1];
    const float v = std::min(horizon::rowOfRise(rise), 1.0f - 0.5f / float(s.h));  // under it: its lowest row
    if (v < 0.0f) return sky;
    const float u = horizon::uOf(d[0], d[2]);
    float colour[4], detail[4];
    fetch(s.land, s.w, s.h, u, v, colour);
    if (colour[3] <= 0.002f) return sky;
    fetch(s.light, s.w, s.h, u, v, detail);
    const float across = std::max(2.0f * kPi / float(s.w) / pixelAngle, 1.0f);
    const float cover = std::clamp((colour[3] - 0.5f) * across + 0.5f, 0.0f, 1.0f);
    float n[3] = {detail[0] / colour[3] * 2.0f - 1.0f, 0.0f, detail[1] / colour[3] * 2.0f - 1.0f};
    const float mark = std::clamp((n[0] * n[0] + n[2] * n[2] - 1.2f) / 0.6f, 0.0f, 1.0f);  // 3.0.27-beta.51: the sea's
    const float sea = mark * mark * (3.0f - 2.0f * mark);
    n[0] *= 1.0f - sea, n[2] *= 1.0f - sea;
    n[1] = std::sqrt(std::clamp(1.0f - n[0] * n[0] - n[2] * n[2], 0.0f, 1.0f));
    const horizon::LightSet l = horizon::lightAt(0.0f, day.toSun[1]);
    const float ndl = std::max(0.0f, n[0] * day.toSun[0] + n[1] * day.toSun[1] + n[2] * day.toSun[2]) *
                      std::clamp(detail[2] / colour[3], 0.0f, 1.0f);
    // 3.0.24-beta.59: the shade's light - the sky's blue and a share of the sun's (its light thrown back), the walls
    // as lit as the ground: a wall in shadow about a third of one in the sun, as the game's own (skyPanorama's twin)
    const float amb = 0.75f + 0.25f * n[1];
    const float al[3] = {colour[0] / colour[3], colour[1] / colour[3], colour[2] / colour[3]};
    const horizon::Rgb fill{l.ambient.r * amb + l.sun.r * 0.18f, l.ambient.g * amb + l.sun.g * 0.18f,
                            l.ambient.b * amb + l.sun.b * 0.18f};
    const horizon::Rgb lit{al[0] * (fill.r + l.sun.r * ndl), al[1] * (fill.g + l.sun.g * ndl),
                           al[2] * (fill.b + l.sun.b * ndl)};
    const view3d::Sky vs = view3d::skyOf(0.0f, false);
    const horizon::Rgb air{vs.horizon[0] * 0.80f, vs.horizon[1] * 0.86f, vs.horizon[2] * 0.94f};
    const horizon::Rgb own =
        mixed(horizon::toDisplay(lit), {sky.r * 0.92f, sky.g * 0.92f, sky.b * 0.92f}, 0.55f * sea);
    const horizon::Rgb land = mixed(own, air, std::clamp(detail[3] / colour[3], 0.0f, 1.0f));
    return mixed(sky, land, cover);
}

void put(std::vector<uint8_t>& bgra, size_t at, const horizon::Rgb& c) {
    const auto b = [](float v) { return uint8_t(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f)); };
    bgra[at] = b(c.b), bgra[at + 1] = b(c.g), bgra[at + 2] = b(c.r), bgra[at + 3] = 255;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 6) {
        std::fprintf(stderr, "usage: real_horizon_preview <worldmap.json> <maps dir> <data dir> <map> <out prefix> "
                             "[K] [yaw degrees] [width]\n");
        return 2;
    }
    const std::string sheetPath = argv[1], maps = argv[2], data = argv[3], map = argv[4], out = argv[5];
    const float k = argc > 6 ? float(std::atof(argv[6])) : 4.0f;
    const float yaw = (argc > 7 ? float(std::atof(argv[7])) : 90.0f) * kPi / 180.0f;
    const int width = argc > 8 ? std::atoi(argv[8]) : 8192;
    std::vector<uint8_t> sheetBytes;
    worldmap::Sheet sheet;
    if (!readAll(sheetPath, sheetBytes) || !worldmap::parse(std::string(sheetBytes.begin(), sheetBytes.end()), sheet)) {
        std::fprintf(stderr, "no world sheet in %s\n", sheetPath.c_str());
        return 1;
    }
    int misses = 0;
    const realhz::ReadFile read = [&](const std::string& entry, std::vector<uint8_t>& bytes) {
        std::string e = entry;
        bool ok = false;
        if (e.rfind("data\\texture\\", 0) == 0)
            ok = readAll(data + "/" + hexOf(e.substr(13)), bytes);
        else if (e.rfind("data\\model\\", 0) == 0)
            ok = readAll(data + "/" + hexOf("model\\" + e.substr(11)), bytes);
        else if (e.rfind("data\\", 0) == 0)
            ok = readAll(maps + "/" + e.substr(5), bytes);
        if (!ok && ++misses <= 12) std::fprintf(stderr, "  missing %s\n", entry.c_str());
        return ok;
    };
    realhz::BakeAsk ask;
    ask.map = map;
    ask.k = k;
    ask.w = width, ask.h = width * 384 / 4096;
    ask.haze = horizon::climateOf(horizon::climateRegion(map, "")).haze;
    if (const char* cut = std::getenv("RH_NEARCUT")) ask.nearCut = float(std::atof(cut));  // the near ring's (log)
    ask.worldSea = !std::getenv("RH_NOWORLDSEA");
    realhz::Strip s;
    realhz::BakeStats st;
    const unsigned threads = std::max(1u, std::thread::hardware_concurrency() / 2);
    if (!realhz::bake(sheet, ask, read, nullptr, pool(int(threads)), s, st)) {
        std::fprintf(stderr, "no strip: %d neighbours, %d read\n", st.neighbours, st.read);
        return 1;
    }
    std::printf("%s: %d neighbours (%d read), read %.0f ms, built %.0f ms, drawn %.0f ms, %.0f ms in all; %d files "
                "missing\n",
                map.c_str(), st.neighbours, st.read, st.readMs, st.buildMs, st.drawMs, st.wallMs, misses);
    if (const char* probe = std::getenv("RH_PROBE")) {  // "u,rise": what the strip holds there
        float pu = 0, pr = 0;
        if (std::sscanf(probe, "%f,%f", &pu, &pr) == 2) {
            const int x = int(pu * float(s.w)) % s.w, y = int(horizon::rowOfRise(pr) * float(s.h));
            const size_t at = size_t(y) * size_t(s.w) + size_t(x);
            std::printf("probe %d,%d: depth %.0f land %d %d %d %d light %d %d %d %d\n", x, y, double(s.depth[at]),
                        s.land[at * 4], s.land[at * 4 + 1], s.land[at * 4 + 2], s.land[at * 4 + 3], s.light[at * 4],
                        s.light[at * 4 + 1], s.light[at * 4 + 2], s.light[at * 4 + 3]);
        }
    }
    Day day;
    {
        const float a = yaw + 0.6f, e = 35.0f * kPi / 180.0f;
        day.toSun[0] = std::cos(a) * std::cos(e), day.toSun[1] = std::sin(e), day.toSun[2] = std::sin(a) * std::cos(e);
    }
    // the strip as the sky shows it, a quarter of its size
    {
        const int w = s.w / 4, h = s.h / 4;
        std::vector<uint8_t> img(size_t(w) * size_t(h) * 4);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const float rise = horizon::riseOfRow((float(y) + 0.5f) / float(h));
                const float flat = std::sqrt(1.0f - rise * rise);
                const float a = 2.0f * kPi * (float(x) + 0.5f) / float(w);
                const float d[3] = {flat * std::cos(a), rise, flat * std::sin(a)};
                put(img, (size_t(y) * size_t(w) + size_t(x)) * 4, seen(s, d, day, 2.0f * kPi / float(w)));
            }
        writePng(out + "-strip.png", img.data(), w, h, size_t(w) * 4);
    }
    // its two layers as they are (the land's colour and coverage; the normal's x and z, the shadow, the haze)
    {
        std::vector<uint8_t> land(s.land.size()), light(s.light.size());
        for (size_t i = 0; i + 3 < s.land.size(); i += 4) {
            land[i] = s.land[i + 2], land[i + 1] = s.land[i + 1], land[i + 2] = s.land[i], land[i + 3] = 255;
            light[i] = s.light[i + 2], light[i + 1] = s.light[i + 1], light[i + 2] = s.light[i], light[i + 3] = 255;
        }
        writePng(out + "-land.png", land.data(), s.w, s.h, size_t(s.w) * 4);
        writePng(out + "-light.png", light.data(), s.w, s.h, size_t(s.w) * 4);
    }
    // a view from the map's middle: 1600 x 900, 70 degrees across, the eye a little down
    {
        const int w = 1600, h = 900;
        const float f = 0.5f * float(w) / std::tan(0.5f * 70.0f * kPi / 180.0f), pitch = -2.0f * kPi / 180.0f;
        const float fw[3] = {std::cos(yaw) * std::cos(pitch), std::sin(pitch), std::sin(yaw) * std::cos(pitch)};
        const float rt[3] = {std::sin(yaw), 0.0f, -std::cos(yaw)};
        const float up[3] = {fw[1] * rt[2] - fw[2] * rt[1], fw[2] * rt[0] - fw[0] * rt[2],
                             fw[0] * rt[1] - fw[1] * rt[0]};
        std::vector<uint8_t> img(size_t(w) * size_t(h) * 4);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const float px = float(x) + 0.5f - 0.5f * float(w), py = 0.5f * float(h) - float(y) - 0.5f;
                float d[3] = {fw[0] * f + rt[0] * px + up[0] * py, fw[1] * f + rt[1] * px + up[1] * py,
                              fw[2] * f + rt[2] * px + up[2] * py};
                const float l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                for (float& c : d) c /= l;
                put(img, (size_t(y) * size_t(w) + size_t(x)) * 4, seen(s, d, day, 1.0f / f));
            }
        writePng(out + "-view.png", img.data(), w, h, size_t(w) * 4);
    }
    return 0;
}
