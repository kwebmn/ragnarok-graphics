#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <vector>

#include "core/light_patterns.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

using Pattern = std::function<float(float, float)>;

float meanOf(const Pattern& p, float size, int n) {
    double sum = 0.0;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) sum += p(size * float(x) / float(n), size * float(y) / float(n));
    return float(sum / (double(n) * double(n)));
}

// How like itself the pattern is moved aside by `least` to `most`, any way: 1 a lattice, near 0 none
float likeness(const Pattern& p, float size, int n, float least, float most) {
    std::vector<float> v(size_t(n) * size_t(n));
    double mean = 0.0, spread = 0.0;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            mean += v[size_t(y * n + x)] = p(size * float(x) / float(n), size * float(y) / float(n));
    mean /= double(v.size());
    for (float& a : v) a -= float(mean), spread += double(a) * a;
    spread /= double(v.size());
    const int reach = int(most * float(n) / size);
    float best = -1.0f;
    for (int dy = 0; dy <= reach; ++dy)
        for (int dx = -reach; dx <= reach; ++dx) {
            const float d = std::hypot(float(dx), float(dy)) * size / float(n);
            if (d < least || d > most) continue;
            double sum = 0.0;
            int count = 0;
            for (int y = 0; y + dy < n; y += 3)
                for (int x = std::max(0, -dx); x < n - std::max(0, dx); x += 3, ++count)
                    sum += double(v[size_t(y * n + x)]) * v[size_t((y + dy) * n + x + dx)];
            if (count > 100) best = std::max(best, float(sum / count / spread));
        }
    return best;
}

float soft(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// night_ps's moonBeam, the game's own view's: rows of tiles
float beam(float x, float z) {
    const float u = (x + z) * 0.7071f / 150.0f, v = (z - x) * 0.7071f / 420.0f;
    const float band = soft(-0.1f, 0.6f, std::sin(6.2832f * (u + 0.15f * std::sin(6.2832f * v))));
    return band * soft(-0.8f, 0.2f, std::sin(6.2832f * (1.7f * v + 0.37f * u) + 1.3f));
}

std::string shaders() {
    std::ifstream f(std::string(UAGFX_SOURCE_DIR) + "/src/win/gpu/shaders.cpp", std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

}  // namespace

// 3.0.27-beta.52: the moonlight in the 3D view - patches, no lattice (the old beams' is one: the same again 1558 off)
TEST(light_patterns_the_moonlight_makes_no_lattice) {
    const Pattern glade = [](float x, float z) { return light_patterns::moonGlade(x, z, 3.0f); };
    CHECK(likeness(beam, 6000.0f, 150, 200.0f, 2000.0f) > 0.95f);
    const float like = likeness(glade, 6000.0f, 150, 250.0f, 2000.0f);
    if (like >= 0.35f) std::printf("  the glades %.2f like themselves aside\n", like);
    CHECK(like < 0.35f);
    const float light = meanOf(glade, 9000.0f, 300), before = meanOf(beam, 9000.0f, 300);
    if (std::fabs(light - before) >= 0.05f) std::printf("  the glades %.3f of light, the beams %.3f\n", light, before);
    CHECK(std::fabs(light - before) < 0.05f);  // as bright on the whole
    float most = 0.0f, least = 1.0f;
    for (float x = 0.0f; x < 4000.0f; x += 37.0f) {
        most = std::max(most, glade(x, 0.7f * x));
        least = std::min(least, glade(x, 0.7f * x));
    }
    CHECK(least == 0.0f && most == 1.0f);
}

TEST(light_patterns_the_moonlight_goes_far_off) {
    CHECK(light_patterns::moonGladeShare(0.0f) == 1.0f && light_patterns::moonGladeShare(600.0f) == 1.0f);
    CHECK(light_patterns::moonGladeShare(2000.0f) == 0.0f && light_patterns::moonGladeShare(1.0e4f) == 0.0f);
    CHECK(light_patterns::moonGladeShare(1300.0f) < light_patterns::moonGladeShare(1100.0f));
}

// 3.0.27-beta.52: the light on a shallow bed - a net of lines, not the same again every 35
TEST(light_patterns_the_light_on_the_bed_makes_no_lattice) {
    const Pattern net = [](float x, float z) { return light_patterns::bedLight(x, z, 3.0f, 0.0f); };
    const float like = likeness(net, 90.0f, 180, 4.0f, 45.0f), off = likeness(net, 260.0f, 260, 45.0f, 130.0f);
    if (like >= 0.4f || off >= 0.3f) std::printf("  the net %.2f like itself aside, %.2f far aside\n", like, off);
    CHECK(like < 0.4f && off < 0.3f);
    const float light = meanOf(net, 400.0f, 500);
    if (std::fabs(light - light_patterns::kBedLightMean) >= 0.02f) std::printf("  the net %.3f of light\n", light);
    CHECK(std::fabs(light - light_patterns::kBedLightMean) < 0.02f);  // as the far bed has it
    // lines: most of the bed dimmer than the mean, little of it over twice as bright, none past 2.5 (as it was)
    int dim = 0, bright = 0, all = 0;
    float most = 0.0f;
    for (float x = 0.0f; x < 300.0f; x += 1.3f)
        for (float z = 0.0f; z < 300.0f; z += 1.7f) {
            const float v = net(x, z);
            CHECK(v >= 0.0f);
            most = std::max(most, v);
            dim += v < light, bright += v > 2.0f * light, ++all;
        }
    CHECK(float(dim) > 0.5f * float(all) && float(bright) < 0.2f * float(all));
    CHECK(most > 1.2f && most <= 2.5f);
    // far off the lines are thinner than a pixel: their mean, no shimmer
    CHECK(light_patterns::bedLight(17.0f, 5.0f, 3.0f, 2.0f) == light_patterns::kBedLightMean);
    // it moves on
    CHECK(std::fabs(net(17.0f, 5.0f) - light_patterns::bedLight(17.0f, 5.0f, 4.0f, 0.0f)) > 1e-3f);
}

// the shaders' own are the same numbers
TEST(light_patterns_the_shaders_alike) {
    const std::string s = shaders();
    CHECK(!s.empty());
    for (const char* line : {"float moonGlade(float2 g, float t)", "float bedLight(float2 p, float t, float pixel)",
                             "return smoothstep(0.49, 0.75, 0.65 * valueNoise(p) + 0.35 * valueNoise(p * 2.03 + "
                             "float2(1.7, -0.9)));",
                             "1.0 - smoothstep(600.0, 2000.0, length(v))"}) {
        if (s.find(line) == std::string::npos) std::printf("  not in the shaders: %s\n", line);
        CHECK(s.find(line) != std::string::npos);
    }
}
