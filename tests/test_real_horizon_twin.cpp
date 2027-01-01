// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 5): a map off the world sheet keeps today's
// invented land - the CPU twin of the old bake shader into the same two layers (land near the horizon, none at the top)
#include <cstdio>
#include <vector>

#include "core/horizon.hpp"
#include "core/real_horizon_twin.hpp"
#include "real_horizon_pool.hpp"
#include "shader_text.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::realhz;

TEST(real_horizon_twin_strip) {
    const horizon::Climate c = horizon::climateOf("Prontera");
    Strip a, b;
    begin(a, 128, 16);
    begin(b, 128, 16);
    proceduralStrip(a, c, 1500.0f, 32);
    proceduralStrip(b, c, 1500.0f, 32, hostPool(4));
    CHECK(a.land == b.land);
    CHECK(a.light == b.light);
    int low = 0, top = 0;
    for (int x = 0; x < 128; ++x) {
        low += a.land[(size_t(int(horizon::rowOfRise(0.02f) * 16)) * 128 + size_t(x)) * 4 + 3] > 0 ? 1 : 0;
        top += a.land[size_t(x) * 4 + 3] > 0 ? 1 : 0;
    }
    CHECK(low > 64);  // the land along most of the horizon
    CHECK_EQ(top, 0);  // nothing at rise 0.35
    // 3.0.27-beta.58: all of it land in the sun as the real horizon's layers say it (seaPart, litPart)
    hlsl::Shader s;
    for (size_t at = 0; at < a.light.size(); at += 4) {
        if (a.land[at + 3] < 252) continue;
        const float third = float(a.light[at + 2]) / float(a.land[at + 3]);
        CHECK(s.seaPart(third) < 0.02f && s.litPart(third) > 0.98f);
    }
}

// 3.0.24-beta.156 (R-GHNBP2, malangdo: «горизонт чтото не такой как надо»): the climate strip's rays marched to their
// land - with the weak level's 64 steps the far peaks floated over a band of sky; in each column the land rises from
// the bottom (past the rows that meet the map within its radius) up to its skyline, no land over sky
TEST(real_horizon_twin_no_land_over_sky) {
    for (const char* region : {"", "Comodo"}) {
        Strip s;
        begin(s, 512, 48);
        proceduralStrip(s, horizon::climateOf(region), 950.0f, horizon::kClimateSteps, hostPool(4));
        int floating = 0;
        for (int x = 0; x < s.w; ++x) {
            bool landSeen = false, skyOverLand = false;
            for (int y = s.h - 1; y >= 0; --y) {
                const uint8_t a = s.land[(size_t(y) * size_t(s.w) + size_t(x)) * 4 + 3];
                if (a >= 252) {
                    floating += skyOverLand ? 1 : 0;
                    landSeen = true;
                } else if (a <= 2 && landSeen) {
                    skyOverLand = true;
                }
            }
        }
        if (floating) std::printf("  %s: %d texels of land over sky\n", *region ? region : "the default", floating);
        CHECK_EQ(floating, 0);
    }
}
