// 3.0.29-beta.64 (found in the live check of beta.63, pay_dun00): where on the screen a torch's light is drawn
// (torch_light_vs, Direct3D 12). Since 2.5 a light to one side of the picture's middle ended in a straight line
#include <algorithm>
#include <cmath>

#include "shader_text.hpp"
#include "test.hpp"

namespace {

float unit(uint32_t& s) { return float((s = s * 1664525u + 1013904223u) >> 8) / 16777216.0f; }

}  // namespace

// every point the light reaches lies within its quad, and the quad is no larger than the cube about the light
TEST(torch_light_drawn_over_all_it_reaches) {
    hlsl::Shader s;
    s.f0 = 940.0f, s.f1 = 935.0f, s.cx = 548.0f, s.cy = 308.0f;
    s.scale = 1.75f, s.jitterX = 0.25f, s.jitterY = -0.125f;
    const auto across = [&](float x, float z) { return (x / z * s.f0 + s.cx) * s.scale + s.jitterX; };
    const auto down = [&](float y, float z) { return (y / z * s.f1 + s.cy) * s.scale + s.jitterY; };
    uint32_t seed = 3;
    int aside = 0;
    for (int n = 0; n < 500; ++n) {
        const float reach = 20.0f + unit(seed) * 80.0f, z = reach + 11.0f + unit(seed) * 300.0f;
        const float x = (unit(seed) - 0.5f) * 2.0f * z, y = (unit(seed) - 0.5f) * 1.2f * z;
        const hlsl::float4 box = s.lightOnScreen({x, y, z, reach});
        aside += std::fabs(x) > reach ? 1 : 0;
        const float slack = 0.02f;
        for (int k = 0; k < 60; ++k) {
            const float turn = unit(seed) * 6.2831853f, up = unit(seed) * 2.0f - 1.0f;
            const float flat = std::sqrt(1.0f - up * up) * reach;
            const float px = x + flat * std::cos(turn), pz = z + flat * std::sin(turn), py = y + up * reach;
            CHECK(across(px, pz) > box.x - slack && across(px, pz) < box.z + slack);
            CHECK(down(py, pz) > box.y - slack && down(py, pz) < box.w + slack);
        }
        float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
        for (int k = 0; k < 8; ++k) {
            const float cz = z + (k & 4 ? reach : -reach);
            const float at[2] = {across(x + (k & 1 ? reach : -reach), cz), down(y + (k & 2 ? reach : -reach), cz)};
            for (int q = 0; q < 2; ++q) lo[q] = std::min(lo[q], at[q]), hi[q] = std::max(hi[q], at[q]);
        }
        CHECK(std::fabs(box.x - lo[0]) < 0.1f && std::fabs(box.y - lo[1]) < 0.1f);
        CHECK(std::fabs(box.z - hi[0]) < 0.1f && std::fabs(box.w - hi[1]) < 0.1f);
    }
    CHECK(aside > 100);  // the ones whose inner edge the near face alone told wrong
}
