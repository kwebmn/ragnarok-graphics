// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 5): a map off the world sheet keeps today's
// invented land - the CPU twin of the old bake shader into the same two layers (land near the horizon, none at the top)
#include <vector>

#include "core/horizon.hpp"
#include "core/real_horizon_twin.hpp"
#include "real_horizon_pool.hpp"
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
}
