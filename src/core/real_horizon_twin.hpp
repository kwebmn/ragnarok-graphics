#pragma once
// 3.0.24-beta.58 (the plan 2026-11-28-real-horizon, task 5): a map off the world sheet (an event map,
// no sheet on this PC) keeps today's invented land - core/horizon_terrain, the CPU twin of the old bake shader, a ray a
// texel into the strip's two layers (no sun shadows: lit). No Windows here.
#include "core/horizon.hpp"
#include "core/real_horizon_raster.hpp"

namespace uagfx::realhz {

void proceduralStrip(Strip& s, const horizon::Climate& c, float mapRadius, int steps, const ParallelFor& run = nullptr);

}  // namespace uagfx::realhz
