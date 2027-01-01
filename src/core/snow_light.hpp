#pragma once

namespace uagfx::snowlight {

// 3.0.28-beta.1 (the look at the top view over the MCP 27.12): the winter's snow is lit by the picture round a point.
// It was read in twenty-six far-apart pixels for each one of the picture: the dearest part of the living ground's pass
// (0.32 of its 0.46 ms on an RTX 5060 Ti), and a roof's rows of tiles came through as a woven cloth. Now two small
// pictures are made of it first (snow_light_down_ps, snow_light_wide_ps, snow_light_ps) and ground_life_ps reads one
// texel: the light at the point, spread evenly over some five pixels, and the light a fifth of the picture round it.
// How the snow then lies on a leaf, a roof, a turfed bank: the shader's leafFrost, roofHold, turfSnow
struct Size {
    int width = 1, height = 1;
    bool operator==(const Size& o) const { return width == o.width && height == o.height; }
};
Size quarterOf(int width, int height);     // the light at a place: a texel to four by four pixels
Size wideOf(int width, int height);        // the light round it: a texel to eight by eight of those

}  // namespace uagfx::snowlight
